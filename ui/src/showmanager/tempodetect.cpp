/*
  Q Light Controller Plus
  tempodetect.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QCoreApplication>
#include <QThreadPool>
#include <QFileInfo>
#include <QDateTime>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <map>

#include "tempodetect.h"
#include "waveformpeaks.h"
#include "audiodecoder.h"

namespace
{
/** The tempos looked at */
const double kMinBpm = 50.0;
const double kMaxBpm = 220.0;
/** The tempo people tap, and how wide (octaves) the prior around it is */
const double kPriorBpm = 120.0;
const double kPriorWidth = 0.9;
/** A beat's onset within this many frames (30 ms) is on the beat */
const int kOnBeatFrames = 6;
/** The share of onset strength on the beats that makes a tempo steady */
const double kSteadyShare = 0.45;
/** At least this many onsets on the beats, and this much audio (frames) */
const int kMinOnBeat = 8;
const int kMinFrames = 3 * TempoDetector::FramesPerSecond;
const double kPi = 3.14159265358979323846;
/** Below this (dBFS) a frame is silent: a lead-in to skip */
const float kSilentDb = -50.0f;
/** A log power floor (about -70 dB), so silence and dither are no onsets */
const double kPowerFloor = 1e-7;

double framesToBpm(double frames)
{
    return 60.0 * TempoDetector::FramesPerSecond / frames;
}

double bpmToFrames(double bpm)
{
    return 60.0 * TempoDetector::FramesPerSecond / bpm;
}

/** The fold of @p o at period @p P: each frame's strength added to the bin
 *  of its phase (one frame wide). Returns the sharpest peak's share of the
 *  whole (each bin with its two neighbours) and that peak's phase. */
double foldScore(const std::vector<float> &o, double P, double *phase)
{
    const int bins = int(std::ceil(P));
    std::vector<double> fold(size_t(bins), 0.0);
    double ph = 0.0;
    double total = 0.0;
    for (size_t n = 0; n < o.size(); n++)
    {
        const int b = std::min(bins - 1, int(ph));
        fold[size_t(b)] += o[n];
        total += o[n];
        ph += 1.0;
        if (ph >= P)
            ph -= P;
    }
    if (total <= 0.0)
        return 0.0;

    int best = 0;
    double bestSum = -1.0;
    for (int b = 0; b < bins; b++)
    {
        const double s = fold[size_t((b + bins - 1) % bins)] + fold[size_t(b)]
                       + fold[size_t((b + 1) % bins)];
        if (s > bestSum)
        {
            bestSum = s;
            best = b;
        }
    }
    if (phase != nullptr)
    {
        // the centroid of the peak and its neighbours, in frames
        double w = 0.0, m = 0.0;
        for (int d = -1; d <= 1; d++)
        {
            const double v = fold[size_t((best + d + bins) % bins)];
            w += v;
            m += v * (best + d);
        }
        double p = (w > 0.0) ? m / w : best;
        while (p < 0.0)
            p += P;
        while (p >= P)
            p -= P;
        *phase = p;
    }
    return bestSum / total;
}

/** Frames from @p frame to the nearest beat of the grid (-P/2..P/2) */
double beatOffset(int frame, double phase, double P)
{
    double d = std::fmod(double(frame) - phase, P);
    if (d < 0)
        d += P;
    if (d > P / 2.0)
        d -= P;
    return d;
}

/** The period near @p P0 (frames) whose fold of the whole song is the
 *  sharpest: 3 % either side in steps of 0.02 frames, then a hundredth of
 *  that around the best, taking the middle of the best plateau */
double refinePeriod(const std::vector<float> &o, double P0)
{
    double coarse = P0;
    double best = -1.0;
    for (double P = P0 * 0.97; P <= P0 * 1.03; P += 0.02)
    {
        const double s = foldScore(o, P, nullptr);
        if (s > best)
        {
            best = s;
            coarse = P;
        }
    }
    std::vector<std::pair<double, double> > fine;
    best = -1.0;
    for (double P = coarse - 0.03; P <= coarse + 0.03; P += 0.001)
    {
        const double s = foldScore(o, P, nullptr);
        fine.push_back(std::make_pair(P, s));
        best = std::max(best, s);
    }
    double sumP = 0.0;
    int nP = 0;
    for (const auto &f : fine)
        if (f.second >= best * 0.999)
        {
            sumP += f.first;
            nP++;
        }
    return (nP > 0) ? sumP / nP : coarse;
}

/** The strongest frame within @p r of @p at */
float localMax(const std::vector<float> &o, double at, int r)
{
    const int c = int(std::lround(at));
    float m = 0.0f;
    for (int n = c - r; n <= c + r; n++)
        if (n >= 0 && n < int(o.size()))
            m = std::max(m, o[size_t(n)]);
    return m;
}
}

/*****************************************************************************
 * The onset envelope
 *****************************************************************************/

TempoDetector::TempoDetector(int sampleRate)
    : m_rate(std::max(1, sampleRate))
    , m_samples(0)
    , m_frameStart(0)
{
    m_frameLen = double(m_rate) / FramesPerSecond;
    m_nextFrame = m_frameLen;
    static const double cutoffs[3] = { 150.0, 600.0, 2400.0 };
    for (int i = 0; i < 3; i++)
    {
        m_lp[i] = 0.0;
        m_coef[i] = 1.0 - std::exp(-2.0 * kPi * cutoffs[i] / double(m_rate));
    }
    for (int b = 0; b < 4; b++)
    {
        m_energy[b] = 0.0;
        // from silence: a sound in the first frame is an onset (a count-in's
        // first click at the file's very start)
        m_hist[b].push_back(std::log(kPowerFloor));
    }
}

void TempoDetector::feed(const float *samples, qint64 count)
{
    for (qint64 i = 0; i < count; i++)
    {
        const double x = samples[i];
        m_lp[0] += m_coef[0] * (x - m_lp[0]);
        m_lp[1] += m_coef[1] * (x - m_lp[1]);
        m_lp[2] += m_coef[2] * (x - m_lp[2]);
        const double band[4] = { m_lp[0], m_lp[1] - m_lp[0], m_lp[2] - m_lp[1], x - m_lp[2] };
        for (int b = 0; b < 4; b++)
            m_energy[b] += band[b] * band[b];
        if (double(++m_samples) >= m_nextFrame)
            endFrame();
    }
}

void TempoDetector::endFrame()
{
    const double len = double(std::max<qint64>(1, m_samples - m_frameStart));
    double flux = 0.0;
    double low = 0.0;
    double power = 0.0;
    for (int b = 0; b < 4; b++)
        power += m_energy[b] / len;
    m_level.push_back(float(10.0 * std::log10(power + 1e-12)));
    for (int b = 0; b < 4; b++)
    {
        const double level = std::log(kPowerFloor + m_energy[b] / len);
        std::vector<double> &h = m_hist[b];
        if (h.empty() == false)
        {
            const double before = *std::max_element(h.begin(), h.end());
            const double rise = std::max(0.0, level - before);
            flux += rise;
            if (b == 0)
                low = rise;
        }
        h.push_back(level);
        if (h.size() > 4)
            h.erase(h.begin());
        m_energy[b] = 0.0;
    }
    m_onset.push_back(float(flux));
    m_low.push_back(float(low));
    m_frameStart = m_samples;
    m_nextFrame += m_frameLen;
}

void TempoDetector::markLeadIn(TempoResult *r) const
{
    // Nothing above about -50 dBFS before the first downbeat (its onset's
    // own frames aside): a lead-in of silence (an encoder's padding, a gap
    // left before the song) the clip can skip.
    r->silentLeadIn = false;
    if (r->steady == false || r->downbeatMs < 5)
        return;
    const long end = long(double(r->downbeatMs) * FramesPerSecond / 1000.0) - 2;
    float loudest = -200.0f;
    for (long n = 0; n < end && n < long(m_level.size()); n++)
        loudest = std::max(loudest, m_level[size_t(n)]);
    r->silentLeadIn = loudest < kSilentDb;
}

/*****************************************************************************
 * The tempo of an envelope
 *****************************************************************************/

namespace
{
/** The tempo estimate's windows: 8 s every 2 s */
const int kTempoWindow = 8 * TempoDetector::FramesPerSecond;
const int kTempoHop = 2 * TempoDetector::FramesPerSecond;
/** The tempos a song is heard at, at most (an octave's choice never goes
 *  past them) */
const double kPlausibleMin = 60.0;
const double kPlausibleMax = 200.0;
/** The octave: what is heard half way between the beats, against the beats.
 *  As strong: the beat is twice as fast (a click counted every other beat);
 *  weak: half as fast (eighth notes taken for beats, above kHalveFrom);
 *  next to nothing: half as fast whatever the tempo. */
const double kFasterShare = 0.85;
const double kSlowerShare = 0.55;
const double kEmptyShare = 0.15;
const double kHalveFrom = 160.0;
/** The first downbeat moves off the first beat for a bar position this
 *  many times as loud (a pickup); 1.5 moved it onto a loud backbeat */
const double kBarAccent = 2.0;
/** A meter: its accents' correlation at least this, and this much over the
 *  other meters' */
const double kMeterClear = 0.25;
const double kMeterMargin = 0.15;

double prior(double bpm)
{
    const double oct = std::log2(bpm / kPriorBpm) / kPriorWidth;
    return std::exp(-0.5 * oct * oct);
}

/** Each window's autocorrelation (of its zero-mean envelope, over its own
 *  energy, so a quiet verse counts as a loud chorus), averaged; lags
 *  0..@p maxLag */
std::vector<double> meanAutocorrelation(const std::vector<float> &o, int maxLag)
{
    const int N = int(o.size());
    const int W = std::min(N, kTempoWindow);
    std::vector<double> acc(size_t(maxLag + 1), 0.0);
    if (W < 2)
        return acc;
    std::vector<double> x(size_t(W), 0.0);
    int windows = 0;
    for (int s = 0; s + W <= N; s += kTempoHop)
    {
        double mean = 0.0;
        for (int n = 0; n < W; n++)
            mean += o[size_t(s + n)];
        mean /= W;
        double r0 = 0.0;
        for (int n = 0; n < W; n++)
        {
            // lightly smoothed (a beat's onset spreads over a frame or two)
            const double a = o[size_t(s + std::max(0, n - 1))];
            const double c = o[size_t(s + n)];
            const double b = o[size_t(s + std::min(W - 1, n + 1))];
            x[size_t(n)] = (a + 2.0 * c + b) / 4.0 - mean;
            r0 += x[size_t(n)] * x[size_t(n)];
        }
        if (r0 <= 1e-9)
            continue;
        for (int L = 1; L <= maxLag && L < W; L++)
        {
            double t = 0.0;
            for (int n = 0; n + L < W; n++)
                t += x[size_t(n)] * x[size_t(n + L)];
            acc[size_t(L)] += t / r0 * double(W) / double(W - L);
        }
        windows++;
    }
    if (windows > 0)
        for (double &v : acc)
            v /= windows;
    return acc;
}

/** What is heard half way between the beats of period @p P, against the
 *  beats (0..1 or so): each 8 s folded at its own period near P, the
 *  beat's bin and the one half a period away, over the fold's mean */
double halfBeatShare(const std::vector<float> &o, double P)
{
    const int N = int(o.size());
    const int W = std::min(N, kTempoWindow);
    if (W < 2 * P)
        return 0.0;
    double on = 0.0, mid = 0.0;
    for (int s = 0; s + W <= N; s += W)
    {
        const std::vector<float> sub(o.begin() + s, o.begin() + s + W);
        const double Pw = refinePeriod(sub, P);
        const int bins = int(std::ceil(Pw));
        std::vector<double> fold(size_t(bins), 0.0);
        double ph = 0.0, total = 0.0;
        for (int n = 0; n < W; n++)
        {
            fold[size_t(std::min(bins - 1, int(ph)))] += sub[size_t(n)];
            total += sub[size_t(n)];
            ph += 1.0;
            if (ph >= Pw)
                ph -= Pw;
        }
        if (total <= 0.0)
            continue;
        auto three = [&](int b) {
            return fold[size_t((b + bins - 1) % bins)] + fold[size_t(b % bins)]
                   + fold[size_t((b + 1) % bins)];
        };
        int best = 0;
        for (int b = 1; b < bins; b++)
            if (three(b) > three(best))
                best = b;
        const double floor3 = 3.0 * total / bins;
        on += std::max(0.0, three(best) - floor3);
        mid += std::max(0.0, three(best + int(std::lround(Pw / 2.0))) - floor3);
    }
    return (on > 0.0) ? mid / on : 0.0;
}
}

double TempoDetector::findTempo(const std::vector<float> &o)
{
    const int N = int(o.size());
    if (N < kMinFrames)
        return 0.0;
    const int lagMin = int(std::floor(bpmToFrames(kMaxBpm)));
    const int lagMax = int(std::ceil(bpmToFrames(kMinBpm)));
    const std::vector<double> A = meanAutocorrelation(o, 2 * lagMax + 2);
    auto smooth = [&](int L) {
        if (L < 1 || L + 1 >= int(A.size()))
            return 0.0;
        return A[size_t(L - 1)] * 0.5 + A[size_t(L)] + A[size_t(L + 1)] * 0.5;
    };
    // a beat is heard again a beat later, and a bar of two later
    auto score = [&](int L) { return (smooth(L) + 0.5 * smooth(2 * L)) * prior(framesToBpm(L)); };
    int bestL = -1;
    double best = 0.0;
    for (int L = lagMin; L <= lagMax; L++)
    {
        const double sc = score(L);
        if (sc > best)
        {
            best = sc;
            bestL = L;
        }
    }
    if (bestL < 0)
        return 0.0;
    // between the lags (a parabola through the peak)
    double P = bestL;
    {
        const double a = score(bestL - 1), b = best, c = score(bestL + 1);
        const double d = a - 2.0 * b + c;
        if (d < 0.0)
            P += std::max(-0.5, std::min(0.5, 0.5 * (a - c) / d));
    }
    P = refinePeriod(o, P);

    // The octave: eighths taken for beats go half as fast, ...
    for (int i = 0; i < 2; i++)
    {
        if (framesToBpm(2.0 * P) < kPlausibleMin)
            break;
        const double share = halfBeatShare(o, 2.0 * P);
        if (share < kEmptyShare || (framesToBpm(P) > kHalveFrom && share < kSlowerShare))
            P = refinePeriod(o, 2.0 * P);
        else
            break;
    }
    // ... a click counted every other beat twice as fast.
    for (int i = 0; i < 2; i++)
    {
        if (framesToBpm(P / 2.0) > kPlausibleMax)
            break;
        if (halfBeatShare(o, P) >= kFasterShare)
            P = refinePeriod(o, P / 2.0);
        else
            break;
    }
    return framesToBpm(P);
}

TempoResult TempoDetector::analyseWhole(const std::vector<float> &o, int beatsPerBar,
                                        const std::vector<float> *low)
{
    return fitWhole(o, beatsPerBar, 0.0, low, nullptr);
}

namespace
{
/** The bar position (0..beatsPerBar-1) after beat @p k0 whose beats in
 *  @p env are clearly the loudest: 0 (a song's beat mostly comes in on a
 *  downbeat) unless another is kBarAccent times as loud. @p at gives a
 *  beat's frame; none before @p skipBefore or past the envelope. */
int loudestPosition(const std::vector<float> &env, int beatsPerBar, long k0, long kEnd,
                    const std::function<double(long)> &at, int skipBefore, double *total)
{
    std::vector<double> accent(size_t(beatsPerBar), 0.0);
    std::vector<int> counted(size_t(beatsPerBar), 0);
    *total = 0.0;
    for (long k = k0; k <= kEnd; k++)
    {
        const double t = at(k);
        if (t < skipBefore || t >= double(env.size()))
            continue;
        const size_t j = size_t((k - k0) % beatsPerBar);
        const double v = localMax(env, t, 2);
        accent[j] += v;
        *total += v;
        counted[j]++;
    }
    int bar = 0;
    for (int j = 0; j < beatsPerBar; j++)
    {
        if (counted[size_t(j)] > 0)
            accent[size_t(j)] /= counted[size_t(j)];
        if (accent[size_t(j)] > accent[size_t(bar)] * kBarAccent)
            bar = j;
    }
    return bar;
}

/** The beats in a bar the song's accents repeat on: each beat's strength
 *  (in the kick when there is one) against the 12 around it, correlated
 *  with itself 2, 3 and 4 beats on. 3 when the accents come back every 3
 *  beats clearly more than every 2 or 4 (a waltz: oom-pah-pah); else 0 (the
 *  count asked for), also with too few beats to tell. */
int meterOf(const std::vector<float> &o, const std::vector<float> *low, long k0, long kEnd,
            const std::function<double(long)> &at, int skipBefore)
{
    const std::vector<float> *env = &o;
    if (low != nullptr && low->size() == o.size())
    {
        double lo = 0.0, all = 0.0;
        for (long k = k0; k <= kEnd; k++)
        {
            const double t = at(k);
            if (t < skipBefore || t >= double(o.size()))
                continue;
            lo += localMax(*low, t, 2);
            all += localMax(o, t, 2);
        }
        if (all > 0.0 && lo >= 0.1 * all)
            env = low;
    }
    std::vector<double> a;
    for (long k = k0; k <= kEnd; k++)
    {
        const double t = at(k);
        if (t < skipBefore || t >= double(o.size()))
            continue;
        a.push_back(localMax(*env, t, 2));
    }
    if (a.size() < 24)
        return 0;
    // Each beat against the 12 around it (a chorus louder than a verse is
    // no accent), then its correlation with itself
    std::vector<double> d(a.size(), 0.0);
    for (size_t i = 0; i < a.size(); i++)
    {
        const size_t from = (i >= 6) ? i - 6 : 0;
        const size_t to = std::min(a.size(), i + 7);
        double m = 0.0;
        for (size_t j = from; j < to; j++)
            m += a[j];
        d[i] = a[i] - m / double(to - from);
    }
    a = d;
    double r0 = 0.0;
    for (double v : a)
        r0 += v * v;
    if (r0 <= 0.0)
        return 0;
    auto r = [&](size_t lag) {
        double t = 0.0;
        for (size_t i = 0; i + lag < a.size(); i++)
            t += a[i] * a[i + lag];
        return t / r0 * double(a.size()) / double(a.size() - lag);
    };
    const double r2 = r(2), r3 = r(3), r4 = r(4);
    if (r3 > kMeterClear && r3 > r2 + kMeterMargin && r3 > r4 + kMeterMargin)
        return 3;
    // Not every 3: the count asked for (4/4 songs seldom show their 4 as
    // clearly as a waltz shows its 3)
    return 0;
}

/** The first downbeat's bar position: the loudest (loudestPosition()), and
 *  when the beats have a kick or a bass under them (@p low, the band under
 *  150 Hz), only where the low band says so too -- a snare on 2 and 4 is
 *  often louder than the kick on 1. */
int barPosition(const std::vector<float> &o, const std::vector<float> *low, int beatsPerBar,
                long k0, long kEnd, const std::function<double(long)> &at, int skipBefore)
{
    double all = 0.0, lo = 0.0;
    const int bar = loudestPosition(o, beatsPerBar, k0, kEnd, at, skipBefore, &all);
    if (bar == 0 || low == nullptr || low->size() != o.size())
        return bar;
    const int lowBar = loudestPosition(*low, beatsPerBar, k0, kEnd, at, skipBefore, &lo);
    if (all > 0.0 && lo >= 0.1 * all && lowBar != bar)
        return 0;
    return bar;
}
}

TempoResult TempoDetector::fitWhole(const std::vector<float> &o, int beatsPerBar, double period,
                                    const std::vector<float> *low, int *onBeat)
{
    TempoResult res;
    if (onBeat != nullptr)
        *onBeat = 0;
    const int N = int(o.size());
    if (N < kMinFrames)
        return res;
    beatsPerBar = std::max(1, std::min(beatsPerBar, 16));

    // The strong onsets: local peaks above a quarter of the loud ones.
    std::vector<int> peaks;
    std::vector<float> peakValues;
    for (int n = 1; n + 1 < N; n++)
        if (o[size_t(n)] > o[size_t(n - 1)] && o[size_t(n)] >= o[size_t(n + 1)] && o[size_t(n)] > 0.0f)
        {
            peaks.push_back(n);
            peakValues.push_back(o[size_t(n)]);
        }
    if (int(peaks.size()) < kMinOnBeat)
        return res;
    std::vector<float> sorted = peakValues;
    std::sort(sorted.begin(), sorted.end());
    const float loud = sorted[size_t(double(sorted.size() - 1) * 0.9)];
    const float threshold = std::max(1e-3f, 0.25f * loud);

    // The tempo: the song's own, or near the one asked for
    double P = 0.0;
    if (period > 0.0)
        P = refinePeriod(o, period);
    else
    {
        const double bpm = findTempo(o);
        if (bpm <= 0.0)
            return res;
        P = bpmToFrames(bpm);
    }
    double phase = 0.0;
    foldScore(o, P, &phase);

    // Steady: the strong onsets' strength on the beats.
    double on = 0.0, all = 0.0;
    int onCount = 0;
    int firstStrong = -1;
    for (size_t i = 0; i < peaks.size(); i++)
    {
        if (peakValues[i] < threshold)
            continue;
        if (firstStrong < 0)
            firstStrong = peaks[i];
        const double d = beatOffset(peaks[i], phase, P);
        all += peakValues[i];
        if (std::fabs(d) <= kOnBeatFrames)
        {
            on += peakValues[i];
            onCount++;
        }
    }
    if (onBeat != nullptr)
        *onBeat = onCount;
    res.confidence = (all > 0.0) ? on / all : 0.0;
    res.bpm = framesToBpm(P);
    if (res.confidence < kSteadyShare || onCount < kMinOnBeat || firstStrong < 0)
        return res;

    // The first downbeat: the beat at the first strong onset, moved to the
    // bar position whose beats are clearly the loudest.
    int k0 = int(std::lround((double(firstStrong) - phase) / P));
    if (phase + k0 * P < -kOnBeatFrames)
        k0++;
    const long kEnd = long(std::floor((N - 1 - phase) / P));
    auto beatAt = [&](long k) { return phase + double(k) * P; };
    res.beatsPerBar = meterOf(o, low, k0, kEnd, beatAt, -kOnBeatFrames);
    const int bar = barPosition(o, low, res.beatsPerBar > 0 ? res.beatsPerBar : beatsPerBar,
                                k0, kEnd, beatAt, -kOnBeatFrames);
    const double downbeat = phase + (k0 + bar) * P;
    res.downbeatMs = qint32(std::lround(downbeat * 1000.0 / FramesPerSecond));
    {
        // how far the strong onsets on the beats are from them
        std::vector<double> off;
        for (size_t i = 0; i < peaks.size(); i++)
        {
            const double d = std::fabs(beatOffset(peaks[i], phase, P));
            if (peakValues[i] >= threshold && d <= kOnBeatFrames)
                off.push_back(d);
        }
        std::sort(off.begin(), off.end());
        if (off.empty() == false)
            res.gridMs = off[off.size() / 2] * 1000.0 / FramesPerSecond;
    }
    res.steady = true;
    return res;
}

/*****************************************************************************
 * The tempo map of an envelope
 *****************************************************************************/

namespace
{
/** Beats in a tracked bar (whatever the song's bar is) */
const int kChunkBeats = 4;
/** A bar's beat is clear from this strength (its comb over the mean), and
 *  moves the tempo fully from kFullStrength */
const double kClearStrength = 2.0;
const double kFullStrength = 5.0;
/** How far a bar's period may move from the one before (4 %, in 0.5 %) */
const double kPeriodRange = 0.04;
const double kPeriodStep = 0.005;
/** The anchor: windows of 8 s every 2 s */
const int kAnchorFrames = 8 * TempoDetector::FramesPerSecond;
const int kAnchorHop = 2 * TempoDetector::FramesPerSecond;
/** The anchor's confidence at least (the tracking checks the rest) */
const double kAnchorConfidence = 0.3;
/** A steady part: three clear bars in a row at each end, and at least
 *  kMinLockedChunks bars, half of all its bars, on the beat followed
 *  (locked: moved less than kLockedShift frames, 30 ms). Clicks at random
 *  make a clear bar now and then, but seldom one on the beat before. */
const double kLockedShift = 6.0;
const int kMinLockedChunks = 6;
const double kMinLockedShare = 0.5;
/** Or: at least kMinClearChunks clear bars, kMinClearShare of its bars, with
 *  half their beats within kLooseResidual frames (20 ms) of the tempo map,
 *  spanning at least kMinClearSpan of the song */
const int kMinClearChunks = 12;
const double kMinClearShare = 0.6;
const double kLooseResidual = 4.0;
/** ... over at least this share of the song */
const double kMinClearSpan = 0.4;
/** A tempo map bend: at least this many beats from another and from the
 *  ends, worth this much weighted squared error (frames²), and moving the
 *  tempo at least this much */
const double kBendSpacing = 8.0;
const double kBendGain = 200.0;
const double kBendMinChange = 0.006;
const int kMaxBends = 64;
/** A beat's onset for where the steady beat starts: within 20 ms (a band
 *  plays a little ahead and behind) */
const int kEntryRadius = 4;
/** The envelope's first frames (15 ms) are its own start, not the song's */
const int kStartFrames = 3;
/** A count-in's beat: the second half of it at least this much (dB) under
 *  the music's (clicks die away; the music sounds on between its beats) */
const double kCountInDrop = 12.0;
/** ... and quiet (dBFS): a click track rings out to near silence, where an
 *  intro played on a drum alone does not */
const double kCountInQuiet = -40.0;
/** A count-in is at most this many beats (four bars of 4) */
const int kMaxCountInBeats = 16;

/** The envelope at fractional frame @p t, smoothed over five frames */
double onsetAt(const std::vector<float> &o, double t)
{
    double s = 0.0, w = 0.0;
    for (int d = -2; d <= 2; d++)
    {
        const double tt = t + d;
        const double fl = std::floor(tt);
        const long a = long(fl);
        const double f = tt - fl;
        double v = 0.0;
        if (a >= 0 && a + 1 < long(o.size()))
            v = o[size_t(a)] * (1.0 - f) + o[size_t(a + 1)] * f;
        const double ww = 3 - std::abs(d);
        s += v * ww;
        w += ww;
    }
    return s / w;
}

/** The shift (within @p range frames) and the period (within kPeriodRange
 *  of @p P) that put kChunkBeats beats from @p T on the strongest onsets,
 *  and how clear that is: the comb there over its mean across a period */
void fitChunk(const std::vector<float> &o, double T, double P, double range,
              double *shift, double *period, double *strength)
{
    double best = -1.0;
    *shift = 0.0;
    *period = P;
    const int steps = int(std::lround(kPeriodRange / kPeriodStep));
    for (int e = -steps; e <= steps; e++)
    {
        const double Pc = P * (1.0 + e * kPeriodStep);
        for (double dl = -range; dl <= range + 1e-9; dl += 0.25)
        {
            double s = 0.0;
            for (int k = 0; k < kChunkBeats; k++)
                s += onsetAt(o, T + k * Pc + dl);
            if (s > best)
            {
                best = s;
                *shift = dl;
                *period = Pc;
            }
        }
    }
    double total = 0.0;
    int n = 0;
    for (double dl = -P / 2.0; dl < P / 2.0; dl += 1.0, n++)
        for (int k = 0; k < kChunkBeats; k++)
            total += onsetAt(o, T + k * P + dl);
    const double mean = (n > 0) ? total / n : 0.0;
    *strength = (mean > 0.0) ? best / mean - 1.0 : 0.0;
}

/** A beat's time (frames) as seen in one bar, weighted by its clearness */
struct BeatSeen
{
    double k;
    double t;
    double w;
};

/** Beat time against beat number as one continuous line bent at @p bends:
 *  the weighted least squares fit of @p seen. Returns the error. */
double fitLine(const std::vector<BeatSeen> &seen, const std::vector<double> &bends,
               std::vector<double> *coef)
{
    const int K = int(bends.size()) + 2;
    std::vector<double> A(size_t(K * K), 0.0), b(size_t(K), 0.0), f(size_t(K), 0.0);
    auto basis = [&](double x)
    {
        f[0] = 1.0;
        f[1] = x;
        for (size_t q = 0; q < bends.size(); q++)
            f[2 + q] = std::max(0.0, x - bends[q]);
    };
    for (const BeatSeen &s : seen)
    {
        basis(s.k);
        for (int r = 0; r < K; r++)
        {
            b[size_t(r)] += s.w * f[size_t(r)] * s.t;
            for (int c = 0; c < K; c++)
                A[size_t(r * K + c)] += s.w * f[size_t(r)] * f[size_t(c)];
        }
    }
    for (int r = 0; r < K; r++)
        A[size_t(r * K + r)] += 1e-9;
    // Gauss-Jordan with partial pivoting
    std::vector<double> x = b;
    for (int c = 0; c < K; c++)
    {
        int pv = c;
        for (int r = c + 1; r < K; r++)
            if (std::fabs(A[size_t(r * K + c)]) > std::fabs(A[size_t(pv * K + c)]))
                pv = r;
        for (int q = 0; q < K; q++)
            std::swap(A[size_t(c * K + q)], A[size_t(pv * K + q)]);
        std::swap(x[size_t(c)], x[size_t(pv)]);
        const double d = A[size_t(c * K + c)];
        if (std::fabs(d) < 1e-12)
            continue;
        for (int r = 0; r < K; r++)
        {
            if (r == c)
                continue;
            const double fc = A[size_t(r * K + c)] / d;
            if (fc == 0.0)
                continue;
            for (int q = 0; q < K; q++)
                A[size_t(r * K + q)] -= fc * A[size_t(c * K + q)];
            x[size_t(r)] -= fc * x[size_t(c)];
        }
    }
    for (int c = 0; c < K; c++)
    {
        const double d = A[size_t(c * K + c)];
        x[size_t(c)] = (std::fabs(d) < 1e-12) ? 0.0 : x[size_t(c)] / d;
    }
    double err = 0.0;
    for (const BeatSeen &s : seen)
    {
        basis(s.k);
        double y = 0.0;
        for (int r = 0; r < K; r++)
            y += x[size_t(r)] * f[size_t(r)];
        err += s.w * (s.t - y) * (s.t - y);
    }
    *coef = x;
    return err;
}

/** The beat the music comes in on after a count-in at beat @p kEntry, or
 *  @p kEntry when there is none. A count-in's beats are clicks that die
 *  away: the second half of each beat (its mean power in @p level, dBFS per
 *  frame) is quiet and kCountInDrop under the music's, whose sound carries
 *  on between its beats. The music: the first of four beats in a row that
 *  are not, within kMaxCountInBeats of the entry. @p countFrom: the
 *  count-in's first click -- the entry, or an earlier beat with an onset
 *  (in @p onset) whose beats up to the music are all quiet ones. */
long countInEnd(const std::vector<float> &level, const std::vector<float> &onset,
                const std::function<double(long)> &at, long kEntry, long kLast, long *countFrom)
{
    *countFrom = kEntry;
    if (kLast < kEntry + 3 * kChunkBeats)
        return kEntry;
    // each beat's second half: its mean power, dB
    auto gap = [&](long k) -> double
    {
        const double t0 = at(k), t1 = at(k + 1);
        const long a = std::max(0L, long(std::ceil(t0 + 0.4 * (t1 - t0))));
        const long b = std::min(long(level.size()), long(std::floor(t0 + 0.9 * (t1 - t0))));
        if (b <= a)
            return 0.0;         // nothing to hear: no count-in's beat
        double p = 0.0;
        for (long n = a; n < b; n++)
            p += std::pow(10.0, double(level[size_t(n)]) / 10.0);
        return 10.0 * std::log10(p / double(b - a) + 1e-12);
    };
    std::vector<double> gaps;
    for (long k = kEntry; k < kLast; k++)
        gaps.push_back(gap(k));
    std::vector<double> sorted = gaps;
    std::sort(sorted.begin(), sorted.end());
    const double music = sorted[sorted.size() / 2];
    auto quiet = [&](double g) { return g < music - kCountInDrop && g < kCountInQuiet; };
    if (quiet(gaps[0]) == false)
        return kEntry;
    long kMusic = kEntry;
    for (long k = kEntry + 1; k <= kEntry + kMaxCountInBeats && k + 3 < kLast; k++)
    {
        if (quiet(gaps[size_t(k - kEntry)]))
            continue;
        if (quiet(gaps[size_t(k + 1 - kEntry)]) || quiet(gaps[size_t(k + 2 - kEntry)])
            || quiet(gaps[size_t(k + 3 - kEntry)]))
            return kEntry;      // no music that carries on: not a count-in
        kMusic = k;
        break;
    }
    if (kMusic == kEntry)
        return kEntry;
    // Its clicks: at least two, a third as strong as its loudest at least.
    // Its first click: back from the entry over quiet beats (a silent one
    // between clicks too: "1 . 3 ."), the earliest such click in the file.
    auto clickAt = [&](long k) { return double(localMax(onset, std::max(0.0, at(k)), 2)); };
    double loudest = 0.0;
    for (long k = kEntry; k < kMusic; k++)
        loudest = std::max(loudest, clickAt(k));
    long first = kEntry;
    for (long k = kEntry - 1; k >= kMusic - kMaxCountInBeats && at(k) >= -1.0; k--)
    {
        if (quiet(gap(k)) == false)
            break;
        loudest = std::max(loudest, clickAt(k));
        first = k;
    }
    int clicks = 0;
    for (long k = first; k < kMusic; k++)
        if (clickAt(k) >= 0.3 * loudest && loudest > 0.0)
        {
            if (clicks++ == 0)
                *countFrom = k;
        }
    if (clicks < 2)
    {
        *countFrom = kEntry;
        return kEntry;          // a silent beat or one sound: no count-in
    }
    return kMusic;
}

double lineAt(const std::vector<double> &bends, const std::vector<double> &coef, double k)
{
    double y = coef[0] + coef[1] * k;
    for (size_t q = 0; q < bends.size(); q++)
        y += coef[2 + q] * std::max(0.0, k - bends[q]);
    return y;
}
}

TempoResult TempoDetector::analyse(const std::vector<float> &onset, int beatsPerBar,
                                   const std::vector<float> *low, const std::vector<float> *level)
{
    TempoResult res = analyseMap(onset, beatsPerBar, low, level);
    if (res.steady)
        return res;
    // Too short to follow bar by bar (or no steady part found): one tempo
    // for the whole song, if it has one.
    TempoResult whole = analyseWhole(onset, beatsPerBar, low);
    if (whole.steady)
    {
        TempoPoint p;
        p.ms = whole.downbeatMs;
        p.bpm = whole.bpm;
        whole.points.append(p);
    }
    return whole;
}

TempoResult TempoDetector::analyseMap(const std::vector<float> &onset, int beatsPerBar,
                                      const std::vector<float> *low, const std::vector<float> *level)
{
    TempoResult res;
    const int N = int(onset.size());
    if (N < kMinFrames)
        return res;
    // The first frames rise from nothing whatever the song does: no onset.
    std::vector<float> o = onset;
    for (int n = 0; n < kStartFrames && n < N; n++)
        o[size_t(n)] = 0.0f;
    beatsPerBar = std::max(1, std::min(beatsPerBar, 16));

    // 1. The song's tempo, and the anchor: the 8 s (the whole of a shorter
    // song) whose beat at that tempo is the clearest. Only a stretch with
    // a beat's worth of onsets on it counts: a quiet one with a handful
    // is all "on the beat".
    const double songBpm = findTempo(o);
    if (songBpm <= 0.0)
        return res;
    TempoResult anchor;
    int anchorAt = 0;
    int anchorLen = std::min(N, kAnchorFrames);
    double anchorScore = 0.0;
    for (int s = 0; s + anchorLen <= N; s += kAnchorHop)
    {
        const std::vector<float> sub(o.begin() + s, o.begin() + s + anchorLen);
        int onCount = 0;
        const TempoResult r = fitWhole(sub, beatsPerBar, bpmToFrames(songBpm), nullptr, &onCount);
        const double sc = r.confidence * std::min(1.0, double(onCount) / (2.0 * kMinOnBeat));
        if (r.bpm > 0 && onCount >= kMinOnBeat && sc > anchorScore)
        {
            anchor = r;
            anchorAt = s;
            anchorScore = sc;
        }
    }
    res.bpm = anchor.bpm;
    res.confidence = anchor.confidence;
    if (anchor.bpm <= 0 || anchor.confidence < kAnchorConfidence)
        return res;
    const double P0 = bpmToFrames(anchor.bpm);
    double phase = 0.0;
    {
        const std::vector<float> sub(o.begin() + anchorAt, o.begin() + anchorAt + anchorLen);
        foldScore(sub, P0, &phase);
    }
    const double anchorT = anchorAt + phase;

    // 2. Follow the beat a bar at a time from the anchor, both ways.
    const double minP = std::max(bpmToFrames(kMaxBpm), P0 * 0.75);
    const double maxP = std::min(bpmToFrames(kMinBpm), P0 * 1.33);
    std::vector<BeatSeen> seen;
    std::map<long, double> clear;      // a clear bar's first beat -> strength
    std::map<long, double> locked;     // and those on the beat followed
    for (int dir = 1; dir >= -1; dir -= 2)
    {
        double P = P0;
        long k = (dir > 0) ? 0 : -kChunkBeats;
        double T = anchorT + k * P;
        while (T + (kChunkBeats - 1) * P > 0 && T < N)
        {
            double sh = 0.0, Pc = P, st = 0.0;
            fitChunk(o, T, P, std::min(P / 4.0, 12.0), &sh, &Pc, &st);
            // Its beats with an onset (at least half the comb's mean)
            double comb = 0.0;
            for (int q = 0; q < kChunkBeats; q++)
                comb += onsetAt(o, T + sh + q * Pc);
            bool onset[kChunkBeats];
            int hits = 0;
            for (int q = 0; q < kChunkBeats; q++)
            {
                onset[q] = onsetAt(o, T + sh + q * Pc) >= 0.5 * comb / kChunkBeats;
                hits += onset[q] ? 1 : 0;
            }
            if (st >= kClearStrength && hits >= 2)
            {
                // the beats it saw (one with no onset, or outside the
                // song, says nothing about where the beat is)
                for (int q = 0; q < kChunkBeats; q++)
                {
                    const double t = T + sh + q * Pc;
                    if (onset[q] == false || t < 0.0 || t >= N)
                        continue;
                    BeatSeen b;
                    b.k = double(k + q);
                    b.t = t;
                    b.w = st;
                    seen.push_back(b);
                }
                clear[k] = st;
                // on the beat followed, with an onset on most of its beats
                if (std::fabs(sh) < kLockedShift && hits >= kChunkBeats - 1)
                    locked[k] = st;
                T += sh;
                // its period, when most of its beats show it
                const double pull = (hits < kChunkBeats - 1) ? 0.0
                                  : 0.5 * std::min(1.0, (st - kClearStrength) / (kFullStrength - kClearStrength));
                P = std::max(minP, std::min(maxP, (1.0 - pull) * P + pull * Pc));
            }
            T += dir * kChunkBeats * P;
            k += dir * kChunkBeats;
        }
    }

    // 3. The steady part: three clear bars in a row at each end, and half
    // the bars between locked -- or, a band that plays a little ahead and
    // behind (a live drummer, soft attacks), most of them clear and their
    // beats on one line (checked once it is fitted).
    std::vector<long> ks;
    for (const auto &c : clear)
        ks.push_back(c.first);
    long kFirst = LONG_MIN, kLast = LONG_MIN;
    for (size_t i = 0; i + 2 < ks.size(); i++)
        if (ks[i + 1] == ks[i] + kChunkBeats && ks[i + 2] == ks[i] + 2 * kChunkBeats)
        {
            kFirst = ks[i];
            break;
        }
    for (size_t i = ks.size(); i-- > 2; )
        if (ks[i - 1] == ks[i] - kChunkBeats && ks[i - 2] == ks[i] - 2 * kChunkBeats)
        {
            kLast = ks[i] + kChunkBeats - 1;
            break;
        }
    if (kFirst == LONG_MIN || kLast == LONG_MIN || kLast < kFirst + 3 * kChunkBeats - 1)
        return res;
    bool lockedSteady = false;
    {
        int lockedIn = 0, clearIn = 0;
        for (const auto &c : locked)
            if (c.first >= kFirst && c.first <= kLast)
                lockedIn++;
        for (const auto &c : clear)
            if (c.first >= kFirst && c.first <= kLast)
                clearIn++;
        const double chunks = double(kLast + 1 - kFirst) / kChunkBeats;
        lockedSteady = lockedIn >= kMinLockedChunks && lockedIn >= kMinLockedShare * chunks;
        // (over much of the song: a count-in's clicks before a song with
        // no beat of its own are no steady part)
        const bool clearSteady = clearIn >= kMinClearChunks && clearIn >= kMinClearShare * chunks
                && chunks * kChunkBeats * P0 >= kMinClearSpan * N;
        if (lockedSteady == false && clearSteady == false)
            return res;
    }
    std::vector<BeatSeen> span;
    for (const BeatSeen &b : seen)
        if (b.k >= kFirst && b.k <= kLast)
            span.push_back(b);
    std::sort(span.begin(), span.end(), [](const BeatSeen &a, const BeatSeen &b) { return a.k < b.k; });

    // 4. The tempo map: the fewest bends that fit.
    std::vector<double> bends, coef;
    double err = fitLine(span, bends, &coef);
    std::vector<double> candidates;
    for (const auto &c : clear)
        if (c.first >= kFirst + kBendSpacing && c.first <= kLast + 1 - kBendSpacing)
            candidates.push_back(double(c.first));
    for (int it = 0; it < kMaxBends; it++)
    {
        double bestErr = err, bestBend = 0.0;
        bool found = false;
        std::vector<double> c2;
        for (double c : candidates)
        {
            bool tooClose = false;
            for (double b : bends)
                tooClose = tooClose || std::fabs(b - c) < kBendSpacing;
            if (tooClose)
                continue;
            std::vector<double> trial = bends;
            trial.push_back(c);
            std::sort(trial.begin(), trial.end());
            const double e = fitLine(span, trial, &c2);
            if (e < bestErr)
            {
                bestErr = e;
                bestBend = c;
                found = true;
            }
        }
        if (found == false || err - bestErr < kBendGain)
            break;
        bends.push_back(bestBend);
        std::sort(bends.begin(), bends.end());
        err = fitLine(span, bends, &coef);
    }
    // Bends that hardly move the tempo go: one steady tempo is one point.
    while (bends.empty() == false)
    {
        int weakest = -1;
        double change = 1e9;
        double slope = coef[1];
        for (size_t q = 0; q < bends.size(); q++)
        {
            const double after = slope + coef[2 + q];
            const double c = (slope != 0.0) ? std::fabs(after / slope - 1.0) : 1e9;
            if (c < change)
            {
                change = c;
                weakest = int(q);
            }
            slope = after;
        }
        if (change >= kBendMinChange)
            break;
        bends.erase(bends.begin() + weakest);
        err = fitLine(span, bends, &coef);
    }
    if (coef.size() < 2 || coef[1] <= 0.0)
        return res;
    if (lockedSteady == false)
    {
        // most beats seen within kLooseResidual of the line
        std::vector<double> off;
        for (const BeatSeen &b : span)
            off.push_back(std::fabs(b.t - lineAt(bends, coef, b.k)));
        std::sort(off.begin(), off.end());
        if (off.empty() || off[off.size() / 2] > kLooseResidual)
            return res;
    }

    // 5. Where the steady beat starts: its first beat with an onset, going
    // back into a bar too short to show the beat (the song's first beats).
    const long kStart = kFirst - (kChunkBeats - 1);
    std::vector<double> onBeat;
    for (long k = kStart; k <= kLast; k++)
        onBeat.push_back(localMax(o, lineAt(bends, coef, double(k)), kEntryRadius));
    std::vector<double> sortedOn(onBeat.begin() + (kFirst - kStart), onBeat.end());
    std::sort(sortedOn.begin(), sortedOn.end());
    const double medianOn = sortedOn[sortedOn.size() / 2];
    auto entryOk = [&](long k)
    {
        return lineAt(bends, coef, double(k)) >= 0.0 && onBeat[size_t(k - kStart)] >= 0.3 * medianOn;
    };
    long kEntry = kFirst;
    if (entryOk(kEntry))
    {
        while (kEntry > kStart && entryOk(kEntry - 1))
            kEntry--;
    }
    else
    {
        while (kEntry < kLast && entryOk(kEntry) == false)
            kEntry++;
    }
    // A beat right at the file's start (its first frames show no onset in
    // o): when the raw envelope has one there -- a click on the first
    // sample; silence there is a lead-in, never bar 1 a beat early
    {
        const double before = lineAt(bends, coef, double(kEntry - 1));
        if (before >= -1.0 && before < kStartFrames
            && localMax(onset, std::max(0.0, before), 2) >= 0.3 * medianOn)
            kEntry--;
    }
    // A count-in in half notes ("1 . 2 . 1 2 3 4", bench 1.1c): a strong
    // onset two beats before, the beat between silent -- bar 1 is there.
    // At the file's very start it is the raw envelope's (zeroed above).
    for (;;)
    {
        const double t = lineAt(bends, coef, double(kEntry - 2));
        double v = 0.0;
        if (t >= -1.0 && t < kStartFrames)
            v = localMax(onset, std::max(0.0, t), 2);
        else if (t >= kStartFrames)
            v = localMax(o, t, kEntryRadius);
        if (v < medianOn || localMax(o, lineAt(bends, coef, double(kEntry - 1)), 2) >= 0.3 * medianOn)
            break;
        kEntry -= 2;
    }

    // 6. The first downbeat: the entry, moved to the bar position whose
    // beats are clearly the loudest (in the kick, when there is one: a
    // snare on 2 and 4 is often louder than the kick on 1). After a
    // count-in: the first beat of the music, the count-in its pickup bars
    // (bench 2026-12-04: "1 . 3 . | 1 2 3 4 | {Start}" -- bar 1 is Start).
    auto beatAt = [&](long k) { return lineAt(bends, coef, double(k)); };
    long kCount = kEntry;
    const long kMusic = (level != nullptr && level->size() == onset.size())
                      ? countInEnd(*level, onset, beatAt, kEntry, kLast, &kCount) : kEntry;
    // the map from the count-in's first click: it is on the song's beat
    kEntry = std::min(kEntry, kCount);
    res.beatsPerBar = meterOf(o, low, kMusic, kLast, beatAt, kStartFrames);
    long kDown = kMusic;
    if (kMusic == kEntry)
        kDown += barPosition(o, low, res.beatsPerBar > 0 ? res.beatsPerBar : beatsPerBar,
                             kEntry, kLast, beatAt, kStartFrames);
    else
        res.countInMs = qint32(std::lround(std::max(0.0, beatAt(kCount)) * 1000.0 / FramesPerSecond));

    // The points: the steady start, then each bend, at its beat.
    auto toMs = [](double frames) { return qint32(std::lround(frames * 1000.0 / FramesPerSecond)); };
    auto bpmAfter = [&](double k) { return framesToBpm(lineAt(bends, coef, k + 1.0) - lineAt(bends, coef, k)); };
    TempoPoint first;
    first.ms = toMs(lineAt(bends, coef, double(kEntry)));
    first.bpm = bpmAfter(double(kEntry));
    res.points.append(first);
    for (double b : bends)
    {
        if (b <= double(kEntry))
        {
            res.points[0].bpm = bpmAfter(double(kEntry));
            continue;
        }
        TempoPoint p;
        p.ms = toMs(lineAt(bends, coef, b));
        p.bpm = bpmAfter(b);
        res.points.append(p);
    }
    res.steadyFromMs = first.ms;
    const double downFrames = lineAt(bends, coef, double(kDown));
    res.downbeatMs = toMs(downFrames);
    res.bpm = bpmAfter(double(kDown));

    // How much of the strong onsets' strength in the steady part is on its
    // beats (as analyseWhole's confidence)
    {
        const double from = lineAt(bends, coef, double(kEntry)) - 2.0;
        const double to = lineAt(bends, coef, double(kLast)) + 2.0;
        double on = 0.0, all = 0.0;
        for (int n = std::max(1, int(from)); n + 1 < N && n <= int(to); n++)
        {
            if (!(o[size_t(n)] > o[size_t(n - 1)] && o[size_t(n)] >= o[size_t(n + 1)]))
                continue;
            if (o[size_t(n)] < 0.25 * medianOn)
                continue;
            all += o[size_t(n)];
            // the nearest beat: the line is monotonic, search near n
            double kk = double(kEntry) + (n - from) / std::max(1.0, (to - from)) * double(kLast - kEntry);
            for (int it = 0; it < 4; it++)
                kk += (n - lineAt(bends, coef, kk)) / std::max(1.0, bpmToFrames(bpmAfter(std::floor(kk))));
            const double d = n - lineAt(bends, coef, std::round(kk));
            if (std::fabs(d) <= kOnBeatFrames)
                on += o[size_t(n)];
        }
        res.confidence = (all > 0.0) ? on / all : 0.0;
    }
    {
        // how far the beats seen in the steady part are from the map
        std::vector<double> off;
        for (const BeatSeen &b : span)
            off.push_back(std::fabs(b.t - lineAt(bends, coef, b.k)));
        std::sort(off.begin(), off.end());
        if (off.empty() == false)
            res.gridMs = off[off.size() / 2] * 1000.0 / FramesPerSecond;
    }
    res.steady = true;
    return res;
}

TempoResult TempoDetector::detect(const float *samples, qint64 count, int sampleRate, int beatsPerBar)
{
    TempoDetector d(sampleRate);
    d.feed(samples, count);
    TempoResult r = analyse(d.envelope(), beatsPerBar, &d.lowEnvelope(), &d.levels());
    d.markLeadIn(&r);
    return r;
}

TempoResult TempoDetector::detect(AudioDecoder *decoder, int beatsPerBar, const std::atomic_bool *cancel)
{
    if (decoder == nullptr)
        return TempoResult();

    const AudioParameters ap = decoder->audioParameters();
    const int ch = ap.channels();
    const int ss = ap.sampleSize();
    const int rate = int(ap.sampleRate());
    if (ch < 1 || ss < 1 || rate < FramesPerSecond)
        return TempoResult();

    const int frameBytes = ch * ss;
    TempoDetector det(rate);
    decoder->seek(0);

    QByteArray buf(frameBytes * 4096, 0);
    std::vector<float> mono;
    mono.reserve(4096);
    int have = 0;
    for (;;)
    {
        if (cancel != nullptr && cancel->load())
            return TempoResult();
        const qint64 n = decoder->read(buf.data() + have, buf.size() - have);
        if (n <= 0)
            break;
        have += int(n);
        const int frames = have / frameBytes;
        const char *p = buf.constData();
        mono.resize(size_t(frames));
        for (int f = 0; f < frames; f++)
        {
            int sum = 0;
            for (int c = 0; c < ch; c++, p += ss)
                sum += WaveformPeaks::sample16(p, ap.format());
            mono[size_t(f)] = float(sum) / float(32768 * ch);
        }
        det.feed(mono.data(), frames);
        const int used = frames * frameBytes;
        std::memmove(buf.data(), buf.constData() + used, size_t(have - used));
        have -= used;
    }
    TempoResult r = analyse(det.envelope(), beatsPerBar, &det.lowEnvelope(), &det.levels());
    det.markLeadIn(&r);
    return r;
}

/*****************************************************************************
 * The service
 *****************************************************************************/

TempoService::TempoService(QObject *parent)
    : QObject(parent)
    , m_cancel(false)
    , m_runs(0)
{
    qRegisterMetaType<TempoResult>();
}

TempoService::~TempoService()
{
    m_cancel.store(true);
    if (QThreadPool *pool = QThreadPool::globalInstance())
        pool->waitForDone();
}

TempoService *TempoService::instance()
{
    static TempoService *s = nullptr;
    if (s == nullptr)
        s = new TempoService(QCoreApplication::instance());
    return s;
}

bool TempoService::pending(const QString &path) const
{
    const auto it = m_entries.constFind(path);
    return it != m_entries.constEnd() && it->pending;
}

bool TempoService::known(const QString &path, int beatsPerBar, TempoResult *result) const
{
    const auto it = m_entries.constFind(path);
    if (it == m_entries.constEnd() || it->done == false || it->beatsPerBar != beatsPerBar)
        return false;
    const QFileInfo fi(path);
    if (fi.size() != it->size || fi.lastModified().toMSecsSinceEpoch() != it->mtime)
        return false;
    if (result != nullptr)
        *result = it->result;
    return true;
}

bool TempoService::request(const QString &path, int beatsPerBar, const DecoderFactory &makeDecoder)
{
    const QFileInfo fi(path);
    if (path.isEmpty() || fi.exists() == false)
        return false;
    const qint64 size = fi.size();
    const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();

    Entry &e = m_entries[path];
    if (e.size == size && e.mtime == mtime && e.beatsPerBar == beatsPerBar)
    {
        if (e.pending)
            return true;
        if (e.done)
        {
            QMetaObject::invokeMethod(this, "detected", Qt::QueuedConnection,
                                      Q_ARG(QString, path), Q_ARG(TempoResult, e.result));
            return true;
        }
    }

    AudioDecoder *decoder = makeDecoder ? makeDecoder() : nullptr;
    if (decoder == nullptr)
        return false;

    e = Entry();
    e.size = size;
    e.mtime = mtime;
    e.beatsPerBar = beatsPerBar;
    e.pending = true;
    m_runs++;
    QThreadPool::globalInstance()->start(QRunnable::create([this, decoder, path, size, mtime, beatsPerBar]()
    {
        const TempoResult r = TempoDetector::detect(decoder, beatsPerBar, &m_cancel);
        delete decoder;
        if (m_cancel.load())
            return;
        QMetaObject::invokeMethod(this, "slotDone", Qt::QueuedConnection,
                                  Q_ARG(QString, path), Q_ARG(qint64, size), Q_ARG(qint64, mtime),
                                  Q_ARG(int, beatsPerBar), Q_ARG(TempoResult, r));
    }));
    return true;
}

void TempoService::slotDone(const QString &path, qint64 size, qint64 mtime, int beatsPerBar,
                            const TempoResult &result)
{
    auto it = m_entries.find(path);
    if (it == m_entries.end() || it->size != size || it->mtime != mtime
        || it->beatsPerBar != beatsPerBar)
        return;     // the file (or the bar) changed while this one ran
    it->pending = false;
    it->done = true;
    it->result = result;
    emit detected(path, result);
}
