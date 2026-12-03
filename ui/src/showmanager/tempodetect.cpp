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
#include <cmath>
#include <cstring>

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
        m_energy[b] = 0.0;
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
    for (int b = 0; b < 4; b++)
    {
        const double level = std::log(kPowerFloor + m_energy[b] / len);
        std::vector<double> &h = m_hist[b];
        if (h.empty() == false)
        {
            const double before = *std::max_element(h.begin(), h.end());
            flux += std::max(0.0, level - before);
        }
        h.push_back(level);
        if (h.size() > 4)
            h.erase(h.begin());
        m_energy[b] = 0.0;
    }
    m_onset.push_back(float(flux));
    m_frameStart = m_samples;
    m_nextFrame += m_frameLen;
}

/*****************************************************************************
 * The tempo of an envelope
 *****************************************************************************/

TempoResult TempoDetector::analyse(const std::vector<float> &o, int beatsPerBar)
{
    TempoResult res;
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

    // The tempo: the autocorrelation (of a lightly smoothed, zero-mean
    // envelope) under the prior.
    double mean = 0.0;
    for (float v : o)
        mean += v;
    mean /= N;
    std::vector<double> x(size_t(N), 0.0);
    for (int n = 0; n < N; n++)
    {
        const double a = o[size_t(std::max(0, n - 1))];
        const double c = o[size_t(n)];
        const double b = o[size_t(std::min(N - 1, n + 1))];
        x[size_t(n)] = (a + 2.0 * c + b) / 4.0 - mean;
    }
    const int lagMin = int(std::floor(bpmToFrames(kMaxBpm)));
    const int lagMax = std::min(N / 2, int(std::ceil(bpmToFrames(kMinBpm))));
    if (lagMax <= lagMin + 2)
        return res;
    std::vector<double> r(size_t(lagMax + 2), 0.0);
    for (int L = lagMin - 1; L <= lagMax + 1; L++)
    {
        double s = 0.0;
        for (int n = 0; n + L < N; n++)
            s += x[size_t(n)] * x[size_t(n + L)];
        r[size_t(L)] = s / double(N - L);
    }
    int bestLag = -1;
    double bestScore = 0.0;
    for (int L = lagMin; L <= lagMax; L++)
    {
        const double rs = r[size_t(L - 1)] * 0.5 + r[size_t(L)] + r[size_t(L + 1)] * 0.5;
        const double oct = std::log2(framesToBpm(L) / kPriorBpm) / kPriorWidth;
        const double score = rs * std::exp(-0.5 * oct * oct);
        if (score > bestScore)
        {
            bestScore = score;
            bestLag = L;
        }
    }
    if (bestLag < 0)
        return res;

    // Refine by folding the whole song around the best lag.
    const double bestP = bestLag;
    double P = refinePeriod(o, bestP);
    double phase = 0.0;
    foldScore(o, P, &phase);

    // Twice as fast? When the onsets half way between the beats are
    // nearly as strong as those on them, the beat is the half (a click at
    // 174 BPM also fits 87). Off-beat hats are weaker and stay off-beats.
    if (framesToBpm(P / 2.0) <= kMaxBpm)
    {
        double onS = 0.0, offS = 0.0;
        for (size_t i = 0; i < peaks.size(); i++)
        {
            if (peakValues[i] < threshold)
                continue;
            const double d = beatOffset(peaks[i], phase, P);
            if (std::fabs(d) <= kOnBeatFrames)
                onS += peakValues[i];
            else if (std::fabs(std::fabs(d) - P / 2.0) <= kOnBeatFrames)
                offS += peakValues[i];
        }
        if (onS > 0.0 && offS >= 0.6 * onS)
        {
            P = refinePeriod(o, P / 2.0);
            foldScore(o, P, &phase);
        }
    }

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
    res.confidence = (all > 0.0) ? on / all : 0.0;
    res.bpm = framesToBpm(P);
    if (res.confidence < kSteadyShare || onCount < kMinOnBeat || firstStrong < 0)
        return res;

    // The first downbeat: the beat at the first strong onset, moved to the
    // bar position whose beats are clearly the loudest.
    int k0 = int(std::lround((double(firstStrong) - phase) / P));
    if (phase + k0 * P < -kOnBeatFrames)
        k0++;
    std::vector<double> accent(size_t(beatsPerBar), 0.0);
    std::vector<int> counted(size_t(beatsPerBar), 0);
    for (int k = k0; phase + k * P < N; k++)
    {
        const int j = (k - k0) % beatsPerBar;
        accent[size_t(j)] += localMax(o, phase + k * P, 2);
        counted[size_t(j)]++;
    }
    int bar = 0;
    for (int j = 0; j < beatsPerBar; j++)
    {
        if (counted[size_t(j)] > 0)
            accent[size_t(j)] /= counted[size_t(j)];
        if (accent[size_t(j)] > accent[size_t(bar)] * 1.5)
            bar = j;
    }
    const double downbeat = phase + (k0 + bar) * P;
    res.downbeatMs = qint32(std::lround(downbeat * 1000.0 / FramesPerSecond));
    res.steady = true;
    return res;
}

TempoResult TempoDetector::detect(const float *samples, qint64 count, int sampleRate, int beatsPerBar)
{
    TempoDetector d(sampleRate);
    d.feed(samples, count);
    return analyse(d.envelope(), beatsPerBar);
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
    return analyse(det.envelope(), beatsPerBar);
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
