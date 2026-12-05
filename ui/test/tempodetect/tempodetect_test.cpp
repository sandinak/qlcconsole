/*
  Q Light Controller Plus - Unit test
  tempodetect_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QTemporaryDir>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QThread>
#include <QTreeWidget>
#include <QDir>
#include <QPluginLoader>
#include <QFileInfo>

#include <atomic>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <random>
#include <vector>

#include "tempodetect.h"
#include "songtempodialog.h"
#include "audiodecoder.h"
#include "tempodetect_test.h"

/* ------------------------------------------------------------------------
 * Synthesised songs (44.1 kHz mono, -1..1)
 * ---------------------------------------------------------------------- */

static const int kRate = 44100;
static const double kPi = 3.14159265358979323846;
/** The thread the last decoder read on */
static std::atomic<Qt::HANDLE> s_readThread(nullptr);

static void addTone(std::vector<float> &s, double t, double freq, double amp)
{
    const long at = long(t * kRate);
    for (long i = 0; i < long(0.03 * kRate) && at + i < long(s.size()); i++)
    {
        const double u = double(i) / kRate;
        s[size_t(at + i)] += float(amp * std::exp(-u / 0.006) * std::sin(2 * kPi * freq * u));
    }
}

static void addKick(std::vector<float> &s, double t, double amp)
{
    const long at = long(t * kRate);
    double ph = 0;
    for (long i = 0; i < long(0.25 * kRate) && at + i < long(s.size()); i++)
    {
        const double u = double(i) / kRate;
        ph += 2 * kPi * (50 + 90 * std::exp(-u / 0.03)) / kRate;
        s[size_t(at + i)] += float(amp * std::exp(-u / 0.08) * std::sin(ph));
    }
}

static void addNoise(std::vector<float> &s, double t, double len, double decay, double amp,
                     bool high, std::mt19937 &rng)
{
    std::uniform_real_distribution<float> uni(-1.f, 1.f);
    const long at = long(t * kRate);
    float prev = 0;
    for (long i = 0; i < long(len * kRate) && at + i < long(s.size()); i++)
    {
        const float n = uni(rng);
        const float v = high ? (n - prev) * 0.5f : n;     // a hat: the noise's top
        prev = n;
        s[size_t(at + i)] += float(amp * std::exp(-double(i) / kRate / decay)) * v;
    }
}

enum Kind { ClickTrack = 0, SimpleBeat };

/** A click on every beat (the bar's first higher and louder), or a kick on 1
 *  and 3, a snare on 2 and 4 and hats on the eighths over a quiet pad and
 *  hiss; the first beat at @p lead seconds */
static std::vector<float> song(Kind kind, double bpm, double lead, double secs)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(7);
    const double beat = 60.0 / bpm;
    if (kind == SimpleBeat)
    {
        std::normal_distribution<float> hiss(0.f, 0.003f);
        for (size_t i = 0; i < s.size(); i++)
            s[i] += float(0.05 * std::sin(2 * kPi * 110.0 * double(i) / kRate)) + hiss(rng);
    }
    int k = 0;
    for (double t = lead; t < secs - 0.3; t += beat, k++)
    {
        if (kind == ClickTrack)
            addTone(s, t, k % 4 == 0 ? 1500.0 : 1000.0, k % 4 == 0 ? 0.8 : 0.45);
        else
        {
            if (k % 2 == 0)
                addKick(s, t, 0.8);
            else
            {
                addNoise(s, t, 0.15, 0.05, 0.4, false, rng);
                addTone(s, t, 200.0, 0.3);
            }
            addNoise(s, t, 0.04, 0.01, 0.15, true, rng);
            addNoise(s, t + beat / 2, 0.04, 0.01, 0.12, true, rng);
        }
    }
    return s;
}

/** Kick on 1 and 3, snare on 2 and 4, hats on the eighths at @p beats
 *  (seconds) over a quiet pad and hiss from the start; @p intro clicks at
 *  random (0.3 to 0.9 s apart) before the first beat: an intro with no
 *  steady beat */
static std::vector<float> songOnBeats(const std::vector<double> &beats, double secs, bool intro)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(5);
    std::normal_distribution<float> hiss(0.f, 0.003f);
    for (size_t i = 0; i < s.size(); i++)
        s[i] += float(0.05 * std::sin(2 * kPi * 110.0 * double(i) / kRate)) + hiss(rng);
    if (intro)
    {
        std::uniform_real_distribution<double> gap(0.3, 0.9);
        for (double t = 0.5; t < beats.front() - 0.5; t += gap(rng))
            addTone(s, t, 700.0, 0.25);
    }
    for (size_t k = 0; k < beats.size(); k++)
    {
        const double t = beats[k];
        const double beat = (k + 1 < beats.size()) ? beats[k + 1] - t : beats[k] - beats[k - 1];
        if (k % 2 == 0)
            addKick(s, t, 0.8);
        else
        {
            addNoise(s, t, 0.15, 0.05, 0.4, false, rng);
            addTone(s, t, 200.0, 0.3);
        }
        addNoise(s, t, 0.04, 0.01, 0.15, true, rng);
        addNoise(s, t + beat / 2, 0.04, 0.01, 0.12, true, rng);
    }
    return s;
}

/** Pop: a kick on 1 and 3 (and the "and" of 3), a snare louder than the
 *  kick on 2 and 4, hats on every sixteenth (the eighths louder) and a bass
 *  note on each beat; the first beat at @p lead seconds */
static std::vector<float> pop(double bpm, double lead, double secs)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(3);
    const double beat = 60.0 / bpm;
    int k = 0;
    for (double t = lead; t < secs - 0.3; t += beat, k++)
    {
        if (k % 4 == 0 || k % 4 == 2)
            addKick(s, t, 0.7);
        if (k % 4 == 2)
            addKick(s, t + beat / 2, 0.5);
        if (k % 2 == 1)
        {
            addNoise(s, t, 0.18, 0.06, 0.9, false, rng);
            addTone(s, t, 220.0, 0.3);
        }
        for (int q = 0; q < 4; q++)
            addNoise(s, t + q * beat / 4, 0.03, 0.008, q % 2 == 0 ? 0.2 : 0.12, true, rng);
        addTone(s, t, 82.0, 0.25);
    }
    return s;
}

/** A band a little ahead and behind: each hit off by a normal spread of
 *  @p jitter seconds; a kick on 1 and 3, a snare on 2 and 4, hats between */
static std::vector<float> looseBand(double bpm, double lead, double secs, double jitter)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(9);
    std::normal_distribution<double> off(0.0, jitter);
    const double beat = 60.0 / bpm;
    int k = 0;
    for (double t = lead; t < secs - 0.3; t += beat, k++)
    {
        const double tt = t + off(rng);
        if (k % 2 == 0)
            addKick(s, tt, 0.5);
        else
            addNoise(s, tt, 0.2, 0.08, 0.3, false, rng);
        addNoise(s, t + beat / 2 + off(rng), 0.05, 0.02, 0.1, true, rng);
        addTone(s, tt, 110.0, 0.15);
    }
    return s;
}

/** A waltz: a kick (and a low note) on 1, a lighter chord on 2 and 3, a
 *  hat between; the first beat at @p lead seconds */
static std::vector<float> waltz(double bpm, double lead, double secs)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(4);
    const double beat = 60.0 / bpm;
    int k = 0;
    for (double t = lead; t < secs - 0.3; t += beat, k++)
    {
        if (k % 3 == 0)
        {
            addKick(s, t, 0.8);
            addTone(s, t, 98.0, 0.3);
        }
        else
        {
            addNoise(s, t, 0.08, 0.03, 0.25, false, rng);
            addTone(s, t, 392.0, 0.2);
        }
        addNoise(s, t + beat / 2, 0.03, 0.01, 0.08, true, rng);
    }
    return s;
}

/** Each beat's error (ms) of @p map against @p truth (seconds): the map's
 *  nearest beat; median and largest of their sizes */
static void beatErrors(const TempoMap &map, const std::vector<double> &truth, double *median, double *largest)
{
    std::vector<double> err;
    for (double t : truth)
    {
        const double ms = t * 1000.0;
        const double b = std::round(map.beatAt(ms));
        err.push_back(std::fabs(map.msAtBeat(b) - ms));
    }
    std::sort(err.begin(), err.end());
    *median = err[err.size() / 2];
    *largest = err.back();
}

/** Clicks 0.3 to 0.9 s apart at random: no steady tempo */
static std::vector<float> rubato(double secs, unsigned seed)
{
    std::vector<float> s(size_t(secs * kRate), 0.f);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> gap(0.3, 0.9);
    for (double t = 0.37; t < secs - 0.3; t += gap(rng))
        addTone(s, t, 1000.0, 0.6);
    return s;
}

/** Serves @p samples as 16 bit stereo, as a file's decoder does; a read
 *  sets @p cancelAfter's flag once that many bytes went out */
class SamplesDecoder : public AudioDecoder
{
public:
    explicit SamplesDecoder(const std::vector<float> &samples, int *made = nullptr)
        : m_samples(samples)
    {
        configure(kRate, 2, PCM_S16LE);
        if (made != nullptr)
            (*made)++;
    }
    AudioDecoder *createCopy() override { return nullptr; }
    int priority() const override { return 0; }
    QStringList supportedFormats() override { return QStringList(); }
    bool initialize(const QString &) override { return true; }
    qint64 totalTime() override { return qint64(m_samples.size()) * 1000 / kRate; }
    void seek(qint64) override { m_pos = 0; }
    int bitrate() override { return 0; }
    qint64 read(char *data, qint64 maxSize) override
    {
        s_readThread.store(QThread::currentThreadId());
        if (m_cancel != nullptr && m_pos > m_cancelAfter)
            m_cancel->store(true);
        qint64 n = 0;
        while (n + 4 <= maxSize && m_pos < qint64(m_samples.size()))
        {
            const qint16 v = qint16(qBound(-32767.0f, m_samples[size_t(m_pos)] * 32767.0f, 32767.0f));
            std::memcpy(data + n, &v, 2);
            std::memcpy(data + n + 2, &v, 2);
            n += 4;
            m_pos++;
        }
        return n;
    }
    std::atomic_bool *m_cancel = nullptr;
    qint64 m_cancelAfter = 0;

private:
    std::vector<float> m_samples;
    qint64 m_pos = 0;
};

static QString makeFile(const QTemporaryDir &dir, const QString &name)
{
    const QString p = dir.filePath(name);
    QFile f(p);
    if (f.open(QIODevice::WriteOnly) == false)
        qFatal("can not write the temp file");
    f.write("song");
    return p;
}

/* ------------------------------------------------------------------------
 * Tests
 * ---------------------------------------------------------------------- */

void TempoDetect_Test::findsTheTempoAndTheFirstDownbeat_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<double>("bpm");
    for (int kind : { ClickTrack, SimpleBeat })
        for (double bpm : { 92.0, 120.0, 128.0, 140.0 })
            QTest::newRow(qPrintable(QString("%1 %2").arg(kind == ClickTrack ? "click" : "beat").arg(bpm)))
                << kind << bpm;
}

void TempoDetect_Test::findsTheTempoAndTheFirstDownbeat()
{
    QFETCH(int, kind);
    QFETCH(double, bpm);
    const double lead = 0.37;
    SamplesDecoder decoder(song(Kind(kind), bpm, lead, 60.0));
    const TempoResult r = TempoDetector::detect(&decoder, 4);

    QString flag;
    if (std::fabs(r.bpm - bpm / 2) <= 1.0)
        flag = QStringLiteral(" HALF");
    else if (std::fabs(r.bpm - bpm * 2) <= 1.0)
        flag = QStringLiteral(" DOUBLE");
    const qint32 downErr = r.downbeatMs - qint32(lead * 1000);
    qInfo("| %-5s | %6.2f | %7.2f%s | %+4.2f | %5d | %+3d | %.2f |",
          kind == ClickTrack ? "click" : "beat", bpm, r.bpm, qPrintable(flag), r.bpm - bpm,
          r.downbeatMs, downErr, r.confidence);

    QVERIFY(r.steady);
    QVERIFY2(flag.isEmpty(), qPrintable(QString("found %1 BPM for %2:%3").arg(r.bpm).arg(bpm).arg(flag)));
    QVERIFY2(std::fabs(r.bpm - bpm) <= 1.0, qPrintable(QString::number(r.bpm)));
    QVERIFY2(std::abs(downErr) <= 30, qPrintable(QString::number(r.downbeatMs)));
}

void TempoDetect_Test::aPopSongIsHeardAtItsTempo_data()
{
    QTest::addColumn<double>("bpm");
    for (double bpm : { 96.0, 100.0, 105.0, 126.0 })
        QTest::newRow(qPrintable(QString::number(bpm))) << bpm;
}

void TempoDetect_Test::aPopSongIsHeardAtItsTempo()
{
    QFETCH(double, bpm);
    const double lead = 0.81;
    SamplesDecoder decoder(pop(bpm, lead, 60.0));
    const TempoResult r = TempoDetector::detect(&decoder, 4);
    qInfo("pop %.0f: found %.2f BPM, bar 1 at %d ms, the grid %.1f ms off, confidence %.2f",
          bpm, r.bpm, r.downbeatMs, r.gridMs, r.confidence);
    QVERIFY(r.steady);
    QVERIFY2(std::fabs(r.bpm - 2 * bpm) > 1.0, qPrintable(QString("twice the tempo: %1").arg(r.bpm)));
    QVERIFY2(std::fabs(r.bpm - bpm) <= 0.5, qPrintable(QString::number(r.bpm)));
    QVERIFY2(std::abs(r.downbeatMs - qint32(lead * 1000)) <= 30, qPrintable(QString::number(r.downbeatMs)));
    QVERIFY2(r.gridMs >= 0 && r.gridMs <= 10.0, qPrintable(QString::number(r.gridMs)));
}

void TempoDetect_Test::aLooseBandIsSteadyFromItsFirstBeat()
{
    for (double bpm : { 96.0, 105.0, 124.0 })
    {
        SamplesDecoder decoder(looseBand(bpm, 0.5, 120.0, 0.008));
        const TempoResult r = TempoDetector::detect(&decoder, 4);
        qInfo("loose %.0f: found %.2f BPM, bar 1 at %d ms, the grid %.1f ms off",
              bpm, r.bpm, r.downbeatMs, r.gridMs);
        QVERIFY2(r.steady, qPrintable(QString::number(bpm)));
        QVERIFY2(std::fabs(r.bpm - bpm) <= 0.5, qPrintable(QString("%1: %2").arg(bpm).arg(r.bpm)));
        QVERIFY2(std::abs(r.downbeatMs - 500) <= 30,
                 qPrintable(QString("%1: bar 1 at %2 ms").arg(bpm).arg(r.downbeatMs)));
    }
}

void TempoDetect_Test::aCountInIsPickupBarsBeforeBarOne_data()
{
    QTest::addColumn<double>("bpm");
    QTest::addColumn<double>("lead");
    QTest::addColumn<QString>("clicks");
    // his bench song (02-LetsDance-clickin, 116.5 BPM): "1 . 3 . | 1 2 3 4 | {Start}"
    for (double bpm : { 100.0, 116.5, 126.0 })
        QTest::newRow(qPrintable(QString("1.3. 1234 at %1").arg(bpm))) << bpm << 0.0 << "0 2 4 5 6 7";
    QTest::newRow("after 0.25 s of silence") << 116.5 << 0.25 << "0 2 4 5 6 7";
    QTest::newRow("one bar, 1 2 3 4") << 120.0 << 0.0 << "0 1 2 3";
}

void TempoDetect_Test::aCountInIsPickupBarsBeforeBarOne()
{
    QFETCH(double, bpm);
    QFETCH(double, lead);
    QFETCH(QString, clicks);
    const double beat = 60.0 / bpm;
    QList<int> ks;
    for (const QString &k : clicks.split(' '))
        ks << k.toInt();
    const int count = ks.last() + 1;                     // the count-in's beats
    const double start = lead + count * beat;            // {Start}: the music's downbeat
    std::vector<float> s = pop(bpm, start, 60.0);
    for (int k : ks)
        addTone(s, lead + k * beat, k % 4 == 0 ? 1500.0 : 1000.0, 0.8);
    SamplesDecoder decoder(s);
    const TempoResult r = TempoDetector::detect(&decoder, 4);
    const TempoMap map(r.points, r.downbeatMs);
    qInfo("count-in %.1f: found %.2f BPM, bar 1 at %d ms (the music at %.0f), the count-in from %d ms, "
          "its first click on beat %.2f", bpm, r.bpm, r.downbeatMs, start * 1000.0, r.countInMs,
          map.beatAt(lead * 1000.0));
    QVERIFY(r.steady);
    QVERIFY2(std::fabs(r.bpm - bpm) <= 0.5, qPrintable(QString::number(r.bpm)));
    // bar 1 beat 1 is where the music comes in, not the count-in's first click
    QVERIFY2(std::fabs(r.downbeatMs - start * 1000.0) <= 10.0, qPrintable(QString::number(r.downbeatMs)));
    // the count-in is found, and counted back from bar 1 as pickup bars
    QVERIFY2(std::fabs(r.countInMs - lead * 1000.0) <= 10.0, qPrintable(QString::number(r.countInMs)));
    QVERIFY2(std::fabs(map.beatAt(lead * 1000.0) + count) <= 0.03,
             qPrintable(QString::number(map.beatAt(lead * 1000.0))));
    // nothing before the music is silence to skip
    QVERIFY(!r.silentLeadIn);
}

void TempoDetect_Test::aSongWithNoCountInHasNone()
{
    // the song from its first beat (its silent lead-in is no count-in)
    SamplesDecoder decoder(pop(120, 0.5, 40.0));
    const TempoResult r = TempoDetector::detect(&decoder, 4);
    QVERIFY(r.steady);
    QCOMPARE(r.countInMs, -1);
    QVERIFY2(std::abs(r.downbeatMs - 500) <= 30, qPrintable(QString::number(r.downbeatMs)));
}

/** Every sample of @p d from where it stands, as mono -1..1 (16 bit decoders) */
static std::vector<float> readMono(AudioDecoder *d, qint64 maxFrames = -1)
{
    const AudioParameters ap = d->audioParameters();
    const int ch = qMax(1, ap.channels());
    const int ss = qMax(1, ap.sampleSize());
    std::vector<float> out;
    QByteArray buf(ch * ss * 4096, 0);
    int have = 0;
    for (;;)
    {
        const qint64 n = d->read(buf.data() + have, buf.size() - have);
        if (n <= 0)
            break;
        have += int(n);
        const int frames = have / (ch * ss);
        const char *p = buf.constData();
        for (int f = 0; f < frames; f++)
        {
            double sum = 0;
            for (int c = 0; c < ch; c++, p += ss)
            {
                qint16 v;
                std::memcpy(&v, p, 2);
                sum += v;
            }
            out.push_back(float(sum / (32768.0 * ch)));
        }
        const int used = frames * ch * ss;
        std::memmove(buf.data(), buf.constData() + used, size_t(have - used));
        have -= used;
        if (maxFrames > 0 && qint64(out.size()) >= maxFrames)
            break;
    }
    return out;
}

/** |x| smoothed to 1 ms steps */
static std::vector<double> msEnvelope(const std::vector<float> &s, int rate, qint64 from, qint64 count)
{
    const int per = qMax(1, rate / 1000);
    std::vector<double> e;
    for (qint64 i = from; i + per <= from + count && i + per <= qint64(s.size()); i += per)
    {
        double m = 0;
        for (int j = 0; j < per; j++)
            m = std::max(m, double(std::fabs(s[size_t(i + j)])));
        e.push_back(m);
    }
    return e;
}

void TempoDetect_Test::theBenchSongsProbe()
{
    const QString list = qEnvironmentVariable("QLC_TEMPO_SONGS");
    if (list.isEmpty())
        QSKIP("a bench probe: QLC_TEMPO_SONGS=\"song.mp3|other.mp3\"");
    QStringList report;
    auto say = [&report](const QString &line) { qInfo("%s", qPrintable(line)); report << line; };

    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 8 && dir.exists("plugins/Audio") == false; i++)
        dir.cdUp();
    QVERIFY2(dir.cd("plugins/Audio"), "no plugins/Audio in the build");

    for (const QString &path : list.split(QLatin1Char('|'), Qt::SkipEmptyParts))
    {
        say(QStringLiteral("== %1").arg(QFileInfo(path).fileName()));
        for (const QString &plug : dir.entryList(QDir::Files))
        {
            QPluginLoader loader(dir.absoluteFilePath(plug));
            AudioDecoder *proto = qobject_cast<AudioDecoder *>(loader.instance());
            if (proto == nullptr)
                continue;
            auto openDecoder = [&]() -> AudioDecoder * {
                proto->initialize(QString());
                AudioDecoder *d = qobject_cast<AudioDecoder *>(proto->createCopy());
                if (d != nullptr && d->initialize(path) == false)
                {
                    delete d;
                    d = nullptr;
                }
                return d;
            };
            AudioDecoder *d = openDecoder();
            if (d == nullptr)
            {
                say(QStringLiteral("  %1: can't read it").arg(plug));
                continue;
            }
            const AudioParameters ap = d->audioParameters();
            say(QStringLiteral("  %1: %2 Hz, %3 ch, format %4, total %5 ms")
                    .arg(plug).arg(ap.sampleRate()).arg(ap.channels()).arg(int(ap.format()))
                    .arg(d->totalTime()));
            const int rate = int(ap.sampleRate());
            const TempoResult r = TempoDetector::detect(d, 4);
            say(QStringLiteral("  found: steady %1, %2 BPM, bar 1 at %3 ms, steady from %4 ms, "
                               "%5 points, %6 beats a bar (0: the count asked), grid %7 ms, "
                               "silent lead-in %8, confidence %9, count-in from %10 ms")
                    .arg(int(r.steady)).arg(r.bpm, 0, 'f', 2).arg(r.downbeatMs).arg(r.steadyFromMs)
                    .arg(r.points.count()).arg(r.beatsPerBar).arg(r.gridMs, 0, 'f', 1)
                    .arg(int(r.silentLeadIn)).arg(r.confidence, 0, 'f', 2).arg(r.countInMs));
            QStringList pts;
            for (const TempoPoint &p : r.points)
                pts << QStringLiteral("%1:%2").arg(p.ms).arg(p.bpm, 0, 'f', 2);
            say(QStringLiteral("  points: %1").arg(pts.join(QLatin1Char(' '))));

            // The first strong onsets, each on the map's beat count
            d->seek(0);
            const std::vector<float> all = readMono(d);
            TempoDetector det(rate);
            det.feed(all.data(), qint64(all.size()));
            const std::vector<float> &env = det.envelope();
            const std::vector<float> &low = det.lowEnvelope();
            {
                // without the frames' levels: no count-in looked for (the
                // detection before bar 1 moved past a count-in)
                const TempoResult before = TempoDetector::analyse(env, 4, &low);
                say(QStringLiteral("  without a count-in: bar 1 at %1 ms, %2 BPM")
                        .arg(before.downbeatMs).arg(before.bpm, 0, 'f', 2));
            }
            const TempoMap map(r.points, r.downbeatMs);
            std::vector<float> sorted(env.begin(), env.end());
            std::sort(sorted.begin(), sorted.end());
            const float loud = sorted.empty() ? 0.f : sorted[size_t(double(sorted.size() - 1) * 0.98)];
            int shown = 0;
            for (size_t n = 1; n + 1 < env.size() && n < size_t(12 * TempoDetector::FramesPerSecond) && shown < 24; n++)
                if (env[n] > env[n - 1] && env[n] >= env[n + 1] && env[n] >= 0.35f * loud)
                {
                    const double ms = double(n) * 1000.0 / TempoDetector::FramesPerSecond;
                    const double b = map.isValid() ? map.beatAt(ms) : 0.0;
                    say(QStringLiteral("    onset %1 ms  strength %2 low %3  beat %4 (bar %5 beat %6)")
                            .arg(ms, 7, 'f', 0).arg(env[n], 5, 'f', 1).arg(low[n], 5, 'f', 1)
                            .arg(b, 6, 'f', 2)
                            .arg(int(std::floor(std::round(b) / 4.0)) + 1)
                            .arg(int(std::round(b)) - 4 * int(std::floor(std::round(b) / 4.0)) + 1));
                    shown++;
                }

            // A seek against the same audio read from the start
            for (qint64 pos : { 1000, 4000, 30000, 90000 })
            {
                AudioDecoder *s = openDecoder();
                if (s == nullptr)
                    continue;
                s->seek(pos);
                const std::vector<float> part = readMono(s, qint64(rate) * 3);
                delete s;
                const std::vector<double> a = msEnvelope(all, rate, 0, qint64(all.size()));
                const std::vector<double> b = msEnvelope(part, rate, 0, qint64(part.size()));
                int bestLag = 0;
                double best = -1;
                for (int lag = -1500; lag <= 1500; lag++)
                {
                    double c = 0;
                    for (size_t i = 0; i < b.size() && i < 2500; i++)
                    {
                        const qint64 j = pos + lag + qint64(i);
                        if (j >= 0 && j < qint64(a.size()))
                            c += a[size_t(j)] * b[i];
                    }
                    if (c > best)
                    {
                        best = c;
                        bestLag = lag;
                    }
                }
                say(QStringLiteral("    seek(%1 ms) reads the audio at %2 ms (%3 ms off)")
                        .arg(pos).arg(pos + bestLag).arg(bestLag));
            }
            delete d;
        }
    }
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty() == false)
    {
        QFile f(QDir(shots).filePath(QStringLiteral("tempo-probe.txt")));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.write(report.join(QLatin1Char('\n')).toUtf8() + '\n');
    }
}

void TempoDetect_Test::aWaltzIsHeardInThree()
{
    for (double bpm : { 90.0, 120.0, 150.0, 180.0 })
    {
        SamplesDecoder decoder(waltz(bpm, 0.6, 60.0));
        const TempoResult r = TempoDetector::detect(&decoder, 4);
        qInfo("waltz %.0f: %.2f BPM, %d beats a bar, bar 1 at %d ms", bpm, r.bpm, r.beatsPerBar, r.downbeatMs);
        QVERIFY2(r.steady, qPrintable(QString::number(bpm)));
        QVERIFY2(std::fabs(r.bpm - bpm) <= 0.5, qPrintable(QString("%1: %2").arg(bpm).arg(r.bpm)));
        QCOMPARE(r.beatsPerBar, 3);
        QVERIFY2(std::abs(r.downbeatMs - 600) <= 30, qPrintable(QString("%1: bar 1 at %2").arg(bpm).arg(r.downbeatMs)));
    }
    for (double bpm : { 100.0, 120.0 })
    {
        SamplesDecoder decoder(pop(bpm, 0.81, 60.0));
        QVERIFY(TempoDetector::detect(&decoder, 4).beatsPerBar != 3);
    }
}

void TempoDetect_Test::aSilentLeadInIsFound()
{
    SamplesDecoder silentFirst(pop(120, 0.81, 30.0));      // nothing before 0.81 s
    TempoResult r = TempoDetector::detect(&silentFirst, 4);
    QVERIFY(r.steady);
    QVERIFY2(std::abs(r.downbeatMs - 810) <= 30, qPrintable(QString::number(r.downbeatMs)));
    QVERIFY(r.silentLeadIn);
    SamplesDecoder padFirst(song(SimpleBeat, 120, 0.37, 30.0));   // a pad and hiss from 0
    r = TempoDetector::detect(&padFirst, 4);
    QVERIFY(r.steady);
    QVERIFY(!r.silentLeadIn);
}

void TempoDetect_Test::rubatoAndSilenceHaveNoSteadyTempo()
{
    for (unsigned seed : { 11u, 12u, 13u })
    {
        SamplesDecoder d(rubato(60.0, seed));
        const TempoResult r = TempoDetector::detect(&d, 4);
        QVERIFY2(!r.steady, qPrintable(QString("seed %1: %2 BPM at %3").arg(seed).arg(r.bpm).arg(r.confidence)));
    }
    SamplesDecoder silent(std::vector<float>(size_t(30 * kRate), 0.f));
    QVERIFY(!TempoDetector::detect(&silent, 4).steady);
    SamplesDecoder brief(song(ClickTrack, 120, 0.37, 2.0));     // two seconds
    QVERIFY(!TempoDetector::detect(&brief, 4).steady);
    QVERIFY(!TempoDetector::detect(static_cast<AudioDecoder *>(nullptr), 4).steady);
}

void TempoDetect_Test::aSongThatDriftsGetsATempoMap()
{
    // 16 s of pad, then 100 BPM for 20 s, up to 112 over 24 s, 112 for 20 s
    std::vector<double> beats;
    double t = 16.0, bpm = 100.0;
    while (t < 36.0) { beats.push_back(t); t += 60.0 / bpm; }
    while (t < 60.0) { bpm = 100.0 + 12.0 * (t - 36.0) / 24.0; beats.push_back(t); t += 60.0 / bpm; }
    while (t < 80.0) { beats.push_back(t); t += 60.0 / 112.0; }
    SamplesDecoder decoder(songOnBeats(beats, 82.0, false));
    const TempoResult r = TempoDetector::detect(&decoder, 4);
    QVERIFY(r.steady);
    QVERIFY2(r.points.count() >= 2, qPrintable(QString::number(r.points.count())));
    const TempoMap map(r.points, r.downbeatMs);
    double median = 0, largest = 0;
    beatErrors(map, beats, &median, &largest);
    qInfo("drift: %d points, %.1f..%.1f BPM, beats off by %.1f ms (median), %.1f ms (most)",
          int(r.points.count()), map.minBpm(), map.maxBpm(), median, largest);
    QVERIFY2(std::fabs(map.bpmAt(20000) - 100.0) <= 1.0, qPrintable(QString::number(map.bpmAt(20000))));
    QVERIFY2(std::fabs(map.bpmAt(75000) - 112.0) <= 1.0, qPrintable(QString::number(map.bpmAt(75000))));
    QVERIFY2(median <= 6.0 && largest <= 30.0, qPrintable(QString("%1 / %2 ms").arg(median).arg(largest)));
    // the beat starts after the pad: free before it; bar 1 where it starts
    QVERIFY2(std::abs(r.steadyFromMs - 16000) <= 30, qPrintable(QString::number(r.steadyFromMs)));
    QVERIFY2(std::abs(r.downbeatMs - 16000) <= 30, qPrintable(QString::number(r.downbeatMs)));
}

void TempoDetect_Test::anIntroWithNoBeatIsFree()
{
    // 24 s of notes at random over the pad (no drums), then 120 BPM: one
    // tempo, from where the beat comes in; the intro counts on it
    std::vector<double> beats;
    for (double t = 24.0; t < 70.0; t += 0.5)
        beats.push_back(t);
    SamplesDecoder decoder(songOnBeats(beats, 72.0, true));
    const TempoResult r = TempoDetector::detect(&decoder, 4);
    QVERIFY(r.steady);
    QCOMPARE(r.points.count(), 1);
    QVERIFY2(std::fabs(r.points.first().bpm - 120.0) <= 0.2, qPrintable(QString::number(r.points.first().bpm)));
    QVERIFY2(std::abs(r.steadyFromMs - 24000) <= 30, qPrintable(QString::number(r.steadyFromMs)));
    QVERIFY2(std::abs(r.downbeatMs - 24000) <= 30, qPrintable(QString::number(r.downbeatMs)));
    const TempoMap map(r.points, r.downbeatMs);
    double median = 0, largest = 0;
    beatErrors(map, beats, &median, &largest);
    QVERIFY2(median <= 5.0 && largest <= 15.0, qPrintable(QString("%1 / %2 ms").arg(median).arg(largest)));
    QVERIFY2(std::fabs(map.beatAt(20000) + 8.0) < 0.01,   // the intro: two bars before bar 1
             qPrintable(QString::number(map.beatAt(20000))));
}

void TempoDetect_Test::aCancelledDetectionFindsNothing()
{
    std::atomic_bool cancel(false);
    SamplesDecoder d(song(ClickTrack, 120, 0.37, 30.0));
    d.m_cancel = &cancel;
    d.m_cancelAfter = kRate * 5;                          // five seconds in
    QVERIFY(!TempoDetector::detect(&d, 4, &cancel).steady);
    QVERIFY(cancel.load());

    SamplesDecoder whole(song(ClickTrack, 120, 0.37, 30.0));
    QVERIFY(TempoDetector::detect(&whole, 4).steady);   // the same song, not cancelled
}

void TempoDetect_Test::theServiceRunsOnceAndRemembers()
{
    QTemporaryDir dir;
    const QString path = makeFile(dir, "song.wav");
    const std::vector<float> samples = song(ClickTrack, 128, 0.37, 20.0);
    int made = 0;
    auto factory = [&]() -> AudioDecoder * { return new SamplesDecoder(samples, &made); };

    TempoService *svc = TempoService::instance();
    QSignalSpy spy(svc, &TempoService::detected);
    const int runs = svc->runs();
    QVERIFY(svc->request(path, 4, factory));
    QVERIFY(svc->pending(path));
    QVERIFY(svc->request(path, 4, factory));             // already running: not twice
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 20000);
    QCOMPARE(svc->runs(), runs + 1);
    QCOMPARE(made, 1);
    QVERIFY(s_readThread.load() != QThread::currentThreadId());   // decoded off the GUI thread
    QVERIFY(!svc->pending(path));
    const TempoResult r = spy.at(0).at(1).value<TempoResult>();
    QCOMPARE(spy.at(0).at(0).toString(), path);
    QVERIFY(r.steady);
    QVERIFY(std::fabs(r.bpm - 128.0) <= 1.0);

    // Asked again: the answer it found, no second run.
    QVERIFY(svc->request(path, 4, factory));
    QTRY_COMPARE(spy.count(), 2);
    QCOMPARE(svc->runs(), runs + 1);
    QCOMPARE(made, 1);

    // A file that can't be read says so.
    QVERIFY(!svc->request(dir.filePath("missing.wav"), 4, factory));
    QVERIFY(!svc->request(path + ".other", 4, []() -> AudioDecoder * { return nullptr; }));
}

void TempoDetect_Test::theDialogTapsHalvesDoublesAndFinds()
{
    QTemporaryDir dir;
    const QString path = makeFile(dir, "dialog-song.wav");
    const std::vector<float> samples = song(SimpleBeat, 92, 0.37, 20.0);
    SongTempoDialog dialog(path, [&]() -> AudioDecoder * { return new SamplesDecoder(samples); },
                           4, 120, 1500, nullptr);
    dialog.setTempo(0, 0, ShowFunction::TempoUnknown);
    QDoubleSpinBox *bpm = dialog.findChild<QDoubleSpinBox *>("tempoBpm");
    QDoubleSpinBox *down = dialog.findChild<QDoubleSpinBox *>("tempoDownbeat");
    QPushButton *half = dialog.findChild<QPushButton *>("tempoHalf");
    QPushButton *twice = dialog.findChild<QPushButton *>("tempoDouble");
    QPushButton *here = dialog.findChild<QPushButton *>("tempoDownbeatHere");
    QPushButton *find = dialog.findChild<QPushButton *>("tempoDetect");
    QLabel *status = dialog.findChild<QLabel *>("tempoStatus");
    QVERIFY(bpm && down && half && twice && here && find && status);
    QVERIFY(status->text().startsWith("Not looked at yet"));

    for (qint64 t : { 10000, 10500, 11000, 11500 })
        dialog.tap(t);
    QCOMPARE(bpm->value(), 120.0);
    QCOMPARE(dialog.source(), ShowFunction::TempoManual);
    QVERIFY(status->text().startsWith("Set by hand"));
    dialog.tap(20000);                                    // a long pause starts again
    dialog.tap(20600);
    QCOMPARE(bpm->value(), 100.0);

    QTest::mouseClick(half, Qt::LeftButton);
    QCOMPARE(bpm->value(), 50.0);
    QTest::mouseClick(twice, Qt::LeftButton);
    QTest::mouseClick(twice, Qt::LeftButton);
    QCOMPARE(bpm->value(), 200.0);
    QTest::mouseClick(here, Qt::LeftButton);              // the playhead is 1.5 s into the song
    QCOMPARE(dialog.downbeatMs(), 1500);
    QCOMPARE(dialog.source(), ShowFunction::TempoManual);

    // Found in the audio: it replaces the one set by hand.
    QTest::mouseClick(find, Qt::LeftButton);
    QVERIFY(status->text().startsWith("Finding"));
    QVERIFY(!find->isEnabled());
    QTRY_COMPARE_WITH_TIMEOUT(dialog.source(), ShowFunction::TempoDetected, 20000);
    QVERIFY2(std::fabs(bpm->value() - 92.0) <= 1.0, qPrintable(QString::number(bpm->value())));
    QVERIFY2(std::abs(dialog.downbeatMs() - 370) <= 30, qPrintable(QString::number(dialog.downbeatMs())));
    QVERIFY(status->text().startsWith("Found in the audio: 92"));
    // the beat grid: where it starts and how close it lands (1.1d)
    QVERIFY2(status->text().contains(QStringLiteral("The beat grid starts there (bar 1 beat 1 at %1)")
                                         .arg(QStringLiteral("0:00.%1").arg(dialog.downbeatMs(), 3, 10, QLatin1Char('0')))),
             qPrintable(status->text()));
    QVERIFY2(status->text().contains("lands on the song's beats within"), qPrintable(status->text()));
    // the beats in a bar: the show's unless set (3 for a waltz)
    QComboBox *meter = dialog.findChild<QComboBox *>("tempoMeter");
    QVERIFY(meter != nullptr);
    QCOMPARE(dialog.meter(), 0);
    dialog.setMeter(3);
    QCOMPARE(dialog.meter(), 3);
    QCOMPARE(meter->currentText(), QStringLiteral("3 beats (3/4)"));
    dialog.setMeter(0);
    QVERIFY(find->isEnabled());

    // No tempo: the show's.
    bpm->setValue(0);
    QCOMPARE(dialog.source(), ShowFunction::TempoNone);
    QVERIFY(status->text().contains("the show's tempo (120 BPM)"));
}

void TempoDetect_Test::theDialogShowsAndEditsTheTempoMap()
{
    QTemporaryDir dir;
    const QString path = makeFile(dir, "map-song.wav");
    const std::vector<float> samples = song(SimpleBeat, 92, 0.37, 20.0);
    // the playhead 30 s into the song
    SongTempoDialog dialog(path, [&]() -> AudioDecoder * { return new SamplesDecoder(samples); },
                           4, 120, 30000, nullptr);
    dialog.setTempo(120, 2000, ShowFunction::TempoDetected);
    QVector<TempoPoint> pts;
    TempoPoint a, b;
    a.ms = 2000; a.bpm = 120;
    b.ms = 20000; b.bpm = 128;
    pts << a << b;
    dialog.setTempoMap(pts, 2000);
    QDoubleSpinBox *bpm = dialog.findChild<QDoubleSpinBox *>("tempoBpm");
    QTreeWidget *list = dialog.findChild<QTreeWidget *>("tempoMap");
    QPushButton *add = dialog.findChild<QPushButton *>("tempoPointAdd");
    QPushButton *remove = dialog.findChild<QPushButton *>("tempoPointRemove");
    QPushButton *half = dialog.findChild<QPushButton *>("tempoHalf");
    QPushButton *find = dialog.findChild<QPushButton *>("tempoDetect");
    QLabel *status = dialog.findChild<QLabel *>("tempoStatus");
    QVERIFY(bpm && list && add && remove && half && find && status);

    // The map: the intro with no steady beat, then each point
    QCOMPARE(list->topLevelItemCount(), 3);
    QCOMPARE(list->topLevelItem(0)->text(1), QStringLiteral("Free"));
    QCOMPARE(list->topLevelItem(1)->text(0), QStringLiteral("0:02.000"));
    QCOMPARE(list->topLevelItem(2)->text(1), QStringLiteral("128.00 BPM"));
    QCOMPARE(list->topLevelItem(2)->text(2), QStringLiteral("found"));
    QVERIFY2(status->text().contains("No steady beat before 0:02.000"), qPrintable(status->text()));
    QVERIFY2(status->text().contains("between 120.0 and 128.0 BPM"), qPrintable(status->text()));
    QCOMPARE(dialog.currentPoint(), 0);                     // the one bar 1 plays at
    QCOMPARE(bpm->value(), 120.0);
    QVERIFY(add->isEnabled());

    // Pick the second point: the Tempo field is its tempo, typed by hand
    list->setCurrentItem(list->topLevelItem(2));
    QCOMPARE(dialog.currentPoint(), 1);
    QCOMPARE(bpm->value(), 128.0);
    bpm->setValue(130);
    QCOMPARE(dialog.points()[1].bpm, 130.0);
    QVERIFY(dialog.points()[1].manual);
    QCOMPARE(list->topLevelItem(2)->text(2), QStringLiteral("by hand"));
    QCOMPARE(dialog.bpm(), 120.0);                          // bar 1's tempo is unchanged
    QCOMPARE(dialog.source(), ShowFunction::TempoManual);

    // Add at Playhead: a point set by hand at the tempo playing there
    QTest::mouseClick(add, Qt::LeftButton);
    QCOMPARE(dialog.points().count(), 3);
    QCOMPARE(dialog.points()[2].ms, 30000);
    QCOMPARE(dialog.points()[2].bpm, 130.0);
    QVERIFY(dialog.points()[2].manual);
    QCOMPARE(dialog.currentPoint(), 2);
    bpm->setValue(140);
    QCOMPARE(dialog.points()[2].bpm, 140.0);
    QCOMPARE(list->topLevelItemCount(), 4);

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty() == false)
    {
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QVERIFY(dialog.grab().save(QDir(shots).filePath("song-tempo-map.png")));
        dialog.hide();
    }

    // Remove takes the picked one away
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(dialog.points().count(), 2);
    QCOMPARE(dialog.currentPoint(), 1);

    // Found in the audio: the map found, the point set by hand stays
    QTest::mouseClick(find, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(dialog.source(), ShowFunction::TempoDetected, 20000);
    QVERIFY2(std::fabs(dialog.bpm() - 92.0) <= 1.0, qPrintable(QString::number(dialog.bpm())));
    QCOMPARE(dialog.points().count(), 2);
    QVERIFY(!dialog.points()[0].manual);
    QCOMPARE(dialog.points()[1].ms, 20000);
    QCOMPARE(dialog.points()[1].bpm, 130.0);
    QVERIFY(dialog.points()[1].manual);
    QVERIFY(status->text().startsWith("Found in the audio: 92"));

    // Half: the whole map (the beat was counted twice as fast)
    const double first = dialog.points()[0].bpm;
    QTest::mouseClick(half, Qt::LeftButton);
    QVERIFY(std::fabs(dialog.points()[0].bpm - first / 2.0) < 0.01);
    QCOMPARE(dialog.points()[1].bpm, 65.0);

    // No tempo: no map
    bpm->setValue(0);
    QVERIFY(dialog.points().isEmpty());
    QCOMPARE(dialog.source(), ShowFunction::TempoNone);
}

QTEST_MAIN(TempoDetect_Test)
