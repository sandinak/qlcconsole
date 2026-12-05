/*
  Q Light Controller Plus
  tempodetect.h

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

#ifndef TEMPODETECT_H
#define TEMPODETECT_H

#include <QObject>
#include <QString>
#include <QHash>
#include <QMetaType>

#include <atomic>
#include <functional>
#include <vector>

#include "qlcui_export.h"
#include "showsongtempo.h"

class AudioDecoder;

/** @addtogroup ui_functions
 * @{
 */

/** What the tempo detection found in a song */
struct TempoResult
{
    /** A steady tempo was found (else bpm and downbeat mean nothing) */
    bool steady = false;
    /** Beats per minute */
    double bpm = 0;
    /** The first downbeat (bar 1, beat 1), ms from the file's start */
    qint32 downbeatMs = 0;
    /** How much of the song's onset strength sits on the beat grid, 0..1 */
    double confidence = 0;
    /** The tempo map (ms from the file's start -> BPM, each until the
     *  next): the first point where the steady beat starts, one more where
     *  the tempo moves. Empty when not steady. */
    QVector<TempoPoint> points;
    /** Where the steady beat starts, ms (before it: an intro with no steady
     *  beat, counted on the first tempo) */
    qint32 steadyFromMs = 0;
    /** How far the song's beats are from the grid (the map and the first
     *  downbeat), ms: the median over the steady part. -1: not known. */
    double gridMs = -1;
    /** The beats in its bar heard in the audio (3: a waltz; 4), from which
     *  beats are accented every so many; 0: not clear (the count asked for
     *  is used) */
    int beatsPerBar = 0;
    /** The audio before the first downbeat is silent (a lead-in to skip) */
    bool silentLeadIn = false;
    /** A count-in before the music (clicks with silence between them, "1 . 3
     *  . | 1 2 3 4"): where its first click is, ms; -1: none. Bar 1 is then
     *  the music's first downbeat and the count-in its pickup bars (bar 0,
     *  bar -1 ...), on the same beat grid. */
    qint32 countInMs = -1;
};
Q_DECLARE_METATYPE(TempoResult)

/**
 * The tempo map of a song and where its first downbeat falls, from the
 * decoded audio (the same decoders as the waveform and the playback). Our
 * own code:
 *
 * 1. An onset strength envelope at 200 frames a second (5 ms): the mono mix
 *    split into four bands by one-pole filters, each band's log power per
 *    frame, and the sum of each band's rise over the highest of its last
 *    four frames (so a low note's ripple is not an onset).
 * 2. The song's tempo (findTempo()): each 8 s stretch's autocorrelation,
 *    averaged, scored at each lag with its double (the bar) under a log-
 *    normal prior around 120 BPM (50..220), refined by folding the song;
 *    then the octave by what is heard half way between the beats: next to
 *    nothing, or weak above 160 BPM (eighth notes taken for beats), half as
 *    fast; as strong as the beats (a click counted every other beat), twice
 *    as fast -- within 60..200. An anchor: the 8 s stretch whose beat at
 *    that tempo is clearest (with a beat's worth of onsets on it), and its
 *    phase.
 * 3. The beat followed from the anchor to both ends a bar (four beats) at a
 *    time: the shift and the period (within 4 %) that put the bar's beats on
 *    the strongest onsets. A bar with no clear beat (a break, an intro) is
 *    passed on the tempo it had; a clear one moves it (the stronger, the
 *    more), so a song that drifts is followed.
 * 4. The steady part: from the first three clear bars in a row to the last
 *    three, with half its bars on the beat followed (moved under 30 ms, an
 *    onset on three of four beats) -- or, for a band a little ahead and
 *    behind, 60 % of its bars clear over 40 % of the song with half their
 *    beats within 20 ms of the map. Before it is an intro with no steady
 *    beat (marked free, counted on the first tempo); none: no steady tempo.
 * 5. The tempo map: the beat times as a continuous line of beat number
 *    against time with as few bends as fit (a bend where the tempo moves;
 *    those that move it less than 0.6 % dropped), weighted by each bar's
 *    clearness, so the bars never jump at a change.
 * 6. The first downbeat: the first beat of the steady part with an onset
 *    (within 20 ms), moved to the bar position whose beats are twice as
 *    loud only when the low band (the kick) agrees -- a snare on 2 and 4 is
 *    often louder than the kick on 1. A count-in (beats whose second half is
 *    near silence against the music's, up to four bars of them) is no part
 *    of the song: bar 1 is the first beat after it, where the music comes
 *    in, and the count-in counts back from it as pickup bars. How far the
 *    beats are from the grid (gridMs) is kept for the Song Tempo dialog.
 * 7. A song too short to follow bar by bar (or with no steady part): one
 *    tempo for the whole of it, if it has one (analyseWhole()).
 *
 * Runs anywhere (no Qt event loop); the TempoService runs it on the global
 * thread pool, never on the GUI thread.
 */
class QLC_UI_EXPORT TempoDetector
{
public:
    /** Onset envelope frames per second */
    static const int FramesPerSecond = 200;

    explicit TempoDetector(int sampleRate);

    /** Feed mono samples (-1..1) in order */
    void feed(const float *samples, qint64 count);
    /** The onset envelope so far */
    const std::vector<float> &envelope() const { return m_onset; }
    /** The low band's (under 150 Hz: the kick, the bass) onsets so far */
    const std::vector<float> &lowEnvelope() const { return m_low; }
    /** Each frame's level so far, dBFS */
    const std::vector<float> &levels() const { return m_level; }

    /** The tempo map of an onset envelope (FramesPerSecond), counting
     *  @p beatsPerBar beats in a bar for the downbeat; @p low (the low
     *  band's onsets, optional) tells the bar's first beat, @p level (each
     *  frame's level, dBFS, optional) a count-in before the music */
    static TempoResult analyse(const std::vector<float> &onset, int beatsPerBar = 4,
                               const std::vector<float> *low = nullptr,
                               const std::vector<float> *level = nullptr);
    /** One tempo for a whole envelope: the song's tempo (findTempo()) and
     *  its confidence; steady and the downbeat as analyse() did before the
     *  map */
    static TempoResult analyseWhole(const std::vector<float> &onset, int beatsPerBar = 4,
                                    const std::vector<float> *low = nullptr);

    /** The song's tempo from its onset envelope, BPM (0: none): the
     *  autocorrelation of each 8 s, averaged, with each lag's double (the
     *  bar) under a prior around 120 BPM; then the octave by what is heard
     *  between the beats (eighths taken for beats go half as fast, a click
     *  counted every other beat twice as fast) */
    static double findTempo(const std::vector<float> &onset);

    /** Mono samples at @p sampleRate, start to end */
    static TempoResult detect(const float *samples, qint64 count, int sampleRate,
                              int beatsPerBar = 4);

    /** A whole file through @p decoder (read from its start). A set
     *  @p cancel stops early (not steady). */
    static TempoResult detect(AudioDecoder *decoder, int beatsPerBar = 4,
                              const std::atomic_bool *cancel = nullptr);

private:
    /** analyse() bar by bar; not steady when it can't follow the song */
    static TempoResult analyseMap(const std::vector<float> &onset, int beatsPerBar,
                                  const std::vector<float> *low, const std::vector<float> *level);
    /** analyseWhole() at a period near @p period frames (0: findTempo()'s);
     *  @p onBeat: how many strong onsets fell on its beats */
    static TempoResult fitWhole(const std::vector<float> &onset, int beatsPerBar, double period,
                                const std::vector<float> *low, int *onBeat);
    void endFrame();

    int m_rate;
    /** samples in the current frame, and the frame boundary (fractional) */
    qint64 m_samples;
    qint64 m_frameStart;
    double m_nextFrame;
    double m_frameLen;
    double m_lp[3];
    double m_coef[3];
    double m_energy[4];
    /** each band's last four log powers */
    std::vector<double> m_hist[4];
    std::vector<float> m_onset;
    std::vector<float> m_low;
    /** each frame's level, dBFS */
    std::vector<float> m_level;
public:
    /** Mark @p r's silentLeadIn from the levels fed */
    void markLeadIn(TempoResult *r) const;
};

/**
 * Finds songs' tempos on the global thread pool: one detection per file at
 * a time, the result remembered by path (size and modification time) for
 * the session. detected() is emitted on the GUI thread.
 */
class QLC_UI_EXPORT TempoService : public QObject
{
    Q_OBJECT

public:
    typedef std::function<AudioDecoder *()> DecoderFactory;

    static TempoService *instance();
    ~TempoService();

    /** Start finding @p path's tempo, unless it is known (then detected()
     *  is emitted at once, queued) or already running. False: the file can
     *  not be read. */
    bool request(const QString &path, int beatsPerBar, const DecoderFactory &makeDecoder);

    /** True while @p path is being analysed */
    bool pending(const QString &path) const;

    /** What was found in @p path (unchanged since) counting @p beatsPerBar,
     *  if it has been looked at this session */
    bool known(const QString &path, int beatsPerBar, TempoResult *result) const;

    /** How many detections ran (tests) */
    int runs() const { return m_runs; }

signals:
    void detected(const QString &path, const TempoResult &result);

private slots:
    void slotDone(const QString &path, qint64 size, qint64 mtime, int beatsPerBar,
                  const TempoResult &result);

private:
    explicit TempoService(QObject *parent = nullptr);

    struct Entry
    {
        qint64 size = -1;
        qint64 mtime = -1;
        int beatsPerBar = 4;
        bool pending = false;
        bool done = false;
        TempoResult result;
    };
    QHash<QString, Entry> m_entries;
    std::atomic_bool m_cancel;
    int m_runs;
};

/** @} */

#endif
