/*
  Q Light Controller Plus
  show.h

  Copyright (c) Massimo Callegari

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

#ifndef SHOW_H
#define SHOW_H

#include <QMutex>
#include <atomic>
#include <QList>
#include <QSet>
#include <QMap>
#include <QColor>

#include "function.h"
#include "track.h"
#include "showsongtempo.h"

#include <QStringList>

class QXmlStreamReader;
class ShowRunner;

/** A timeline section marker: a labelled, coloured [start, end] region.
 *  Optionally links a MANUAL cue list (a Chaser) that covers this off-clock
 *  section, so the run-of-show knows which GO stack to fire here — the timecode
 *  ↔ manual-cue seam. cueListId == Function::invalidId() means "no link". */
struct ShowMarker
{
    quint32 end;
    QString label;
    QColor color;
    quint32 cueListId;
    /** "Stop Here": playback stops on the marker's start, Play carries on */
    bool stopHere;
    /** "Follow cue": the Function whose first clip on the timeline this
     *  marker keeps its offset from (invalidId = free). followOffset is the
     *  marker's start minus that clip's start, in ms (may be negative). */
    quint32 followFunction;
    qint64 followOffset;
    ShowMarker(quint32 e = 0, const QString &l = QString(), const QColor &c = QColor(),
               quint32 cue = Function::invalidId(), bool stop = false)
        : end(e), label(l), color(c), cueListId(cue), stopHere(stop),
          followFunction(Function::invalidId()), followOffset(0) {}
};

/** @addtogroup engine_functions Functions
 * @{
 */

class QLC_ENGINE_EXPORT Show final : public Function
{
    Q_OBJECT
    Q_DISABLE_COPY(Show)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    Show(Doc* doc);
    virtual ~Show();

    /** @reimp */
    QIcon getIcon() const override;

    /** @reimp — the show's OFFICIAL length: the configured duration when set,
     *  else the end of the last cue (contentDuration()). */
    quint32 totalDuration() override;

    /** Raw end of the last placed function (the auto length). */
    quint32 contentDuration();

    /** Explicit show length in ms; 0 = auto (tracks contentDuration()). Persisted.
     *  Governs park-at-end and clamps playback — content past it is not run. */
    void setConfiguredDuration(quint32 ms);
    quint32 configuredDuration() const;

    /*********************************************************************
     * Copying
     *********************************************************************/
public:
    /** @reimp */
    Function* createCopy(Doc* doc, bool addToDoc = true) override;

    /** Copy the contents for this function from another function. The
     *  copy is a duplicate: each item's function is copied into the Doc
     *  ("Copy of ...") and the tracks are added to this show's own. */
    bool copyFrom(const Function* function) override;

    /** Make this show exactly @p show, as an undo snapshot needs: its tracks
     *  replace this show's, with the same track and item ids, and the items
     *  play the same functions -- nothing is copied into the Doc. */
    bool copyExactlyFrom(const Show *show);

    /*********************************************************************
     * Time division
     *********************************************************************/
public:
    enum TimeDivision
    {
        Time = 0,
        BPM_4_4,
        BPM_3_4,
        BPM_2_4,
        Invalid
    };
    Q_ENUM(TimeDivision)

    /** Set the show time division type (Time, BPM) */
    void setTimeDivision(Show::TimeDivision type, int BPM);

    Show::TimeDivision timeDivisionType();
    void setTimeDivisionType(Show::TimeDivision type);
    int beatsDivision();

    int timeDivisionBPM();
    void setTimeDivisionBPM(int BPM);

    static QString tempoToString(Show::TimeDivision type);
    static Show::TimeDivision stringToTempo(QString tempo);

private:
    TimeDivision m_timeDivisionType;
    int m_timeDivisionBPM;

    /*********************************************************************
     * Tracks
     *********************************************************************/
public:
    /**
     * Add a track to this show. If the track is already a
     * member of the show, this call fails.
     *
     * @param id The track to add
     * @return true if successful, otherwise false
     */
    bool addTrack(Track *track, quint32 id = Track::invalidId());

    /**
     * Remove a track from this show. If the track is not a
     * member of the show, this call fails.
     *
     * @param id The track to remove
     * @return true if successful, otherwise false
     */
    bool removeTrack(quint32 id);

    /** Get a track by id */
    Track *track(quint32 id) const;

    /** Get a reference to a Track from the provided Scene ID */
    Track *getTrackFromSceneID(quint32 id);

    /** Get a reference to a Track from the provided ShowFunction ID */
    Track *getTrackFromShowFunctionID(quint32 id);

    /** Get the number of tracks in the Show */
    int getTracksCount();

    /** Keep @a track's intensity attribute ("<name>-<id>") named after
     *  the track, after its name changed */
    void trackRenamed(Track *track);

    /** Move a track ID up or down */
    void moveTrack(Track *track, int direction);

    /** Get a list of available tracks */
    QList <Track*> tracks() const;

    /** The tracks holding a video clip whose play mode keeps it off the
     *  audience screen (Build, Train: board Q444 B), in track order. Show
     *  Review (FILE-08) and the switch to Operate name them. */
    QList<Track *> videoTracksOffScreen() const;

    /** Set a track's intensity submaster (0..1) and, if the show is running,
     *  apply it live to that track's output. Persists on the Track, and the
     *  track's attribute follows it: Track::intensity() is the one value
     *  (adjustAttribute() on the attribute sets it too), so the level set
     *  last, before Start or during the show, is what plays. */
    void setTrackIntensity(quint32 trackId, qreal fraction);

private:
    /** The attribute index of @a track (its place in m_tracks), or -1 */
    int trackAttributeIndex(Track *track) const;

    /** Create a new track ID */
    quint32 createTrackId();

protected:
    /** Map of the available tracks coupled by ID */
    QMap <quint32,Track*> m_tracks;

    /** Guards m_tracks: the ShowRunner walks tracks() every frame on the timer
     *  thread while the UI adds/removes/moves on the main thread. Recursive so a
     *  locked accessor can call another. */
    mutable QRecursiveMutex m_tracksMutex;

    /** Latest assigned track ID */
    quint32 m_latestTrackId;

    /*********************************************************************
     * Show Functions
     *********************************************************************/
public:
    /** Get a unique ID for the creation of a new ShowFunction */
    quint32 getLatestShowFunctionId();

    /** Get a reference to a ShowFunction from the provided uinique ID */
    ShowFunction *showFunction(quint32 id);

protected:
    /** Latest assigned unique ShowFunction ID */
    quint32 m_latestShowFunctionID;

    /*********************************************************************
     * Markers (timeline section labels)
     *********************************************************************/
public:
    /** Add or update a section marker spanning [start, end] ms with a label
     *  and colour, keyed by its start time. An empty label removes it. An
     *  existing marker's linked cue list is PRESERVED across relabel/recolour
     *  edits (use setMarkerCueList to change the link). */
    void setMarker(quint32 start, quint32 end, const QString &label,
                   const QColor &color = QColor());

    /** Link (or clear, with invalidId) the manual cue list covering the marker
     *  at @p start. No-op if there is no marker there. */
    void setMarkerCueList(quint32 start, quint32 cueListId);

    /** The cue list linked to the marker at @p start, or invalidId if none. */
    quint32 markerCueList(quint32 start) const;

    /** Remove the marker whose start time is the given value, if any. */
    void removeMarker(quint32 start);

    /** "Stop Here" on the marker at @p start: playback stops (the show is
     *  stopped) with the playhead on it. No-op if there is no marker there. */
    void setMarkerStopHere(quint32 start, bool on);
    bool markerStopHere(quint32 start) const;

    /** The first Stop Here marker with @p after < start <= @p upTo, in @p at.
     *  Thread-safe: the runner asks it each tick. */
    bool stopHereBetween(quint32 after, quint32 upTo, quint32 *at) const;

    /** Replace the marker at @p start with @p marker whole (every field,
     *  the follow binding included): undo snapshots and moves use it. */
    void setMarkerData(quint32 start, const ShowMarker &marker);

    /** Start time of the first clip of Function @p functionId on any track;
     *  false when none is placed. */
    bool firstClipStart(quint32 functionId, quint32 *start) const;

    /** "Follow cue": bind the marker at @p start to Function @p functionId's
     *  first clip, keeping its current offset from it. False (and no change)
     *  when there is no such marker or no clip of that Function. */
    bool setMarkerFollow(quint32 start, quint32 functionId);

    /** "Unbind": the marker stays where it is. */
    void clearMarkerFollow(quint32 start);

    /** Move every bound marker to its clip's start + offset (its length kept).
     *  A marker whose Function has no clip left is unbound where it is; their
     *  labels go to @p unbound. Returns how many markers moved or unbound. */
    int syncFollowedMarkers(QStringList *unbound = nullptr);

    /** All markers as start(ms) -> ShowMarker, sorted by start. */
    QMap<quint32, ShowMarker> markers() const;

private:
    QMap<quint32, ShowMarker> m_markers;
    /** The Stop Here markers' starts, sorted, for the runner's thread */
    QList<quint32> m_stopHereTimes;
    mutable QMutex m_stopHereMutex;
    void refreshStopHere();

    /*********************************************************************
     * Song tempos
     *********************************************************************/
public:
    /** Every item with a song tempo (ShowFunction::hasTempo), by start;
     *  where two overlap, the later one starts where it does */
    QList<ShowSongTempo> songTempos() const;
    /** The same for any items (a view's) */
    static QList<ShowSongTempo> songTemposOf(const QList<ShowFunction *> &items);
    /** The song under @p ms in @p songs, else null (the show's tempo) */
    static const ShowSongTempo *songTempoAt(const QList<ShowSongTempo> &songs, quint32 ms);
    /** A song's tempo changed: a show that is a timeline now tells the
     *  speed masters that follow it (SpeedMasters::timelineSongs); a
     *  stopped or stopping one does nothing */
    void songTemposChanged();

private:
    void tellSpeedMastersTimeline();

    /*********************************************************************
     * Save & Load
     *********************************************************************/
public:
    /** Save function's contents to an XML document */
    bool saveXML(QXmlStreamWriter *doc) const override;

    /** Load function's contents from an XML document */
    bool loadXML(QXmlStreamReader &root) override;

    /** @reimp */
    void postLoad() override;

public:
    /** @reimp */
    bool contains(quint32 functionId) const override;

    /** @reimp */
    QList<quint32> components() const override;

    /*********************************************************************
     * Running
     *********************************************************************/
public:
    /** @reimp */
    void preRun(MasterTimer* timer) override;

    /** @reimp */
    void setPause(bool enable) override;

    /** @reimp */
    void write(MasterTimer* timer, QList<Universe*> universes) override;

    /** @reimp */
    void postRun(MasterTimer* timer, QList<Universe*> universes) override;

    /*********************************************************************
     * Timecode follow (e.g. MIDI Time Code)
     *********************************************************************/
public:
    /** Enable/disable following an external absolute timecode. Persisted so
     *  a show remembers whether it is timecode-driven. */
    void setTimecodeFollow(bool enable);
    bool timecodeFollow() const;
    /** Show only (R6-8): the live session the timecode link was armed in
     *  -- Follow switched on by the operator in Operate -- or 0 (loaded
     *  with the show, switched on in Design, or never). What timecode
     *  starts (the show, a section's linked cue list) is stamped with it
     *  (GenericFader::StampScope): the show only in that session. */
    quint32 timecodeArmEpoch() const { return m_timecodeArmEpoch.load(std::memory_order_relaxed); }

    /** The transport's cycle (A-B repeat, docs/design/TIMELINE_TRANSPORT.md):
     *  while @p on and @p endMs > @p startMs, the runner sends the playhead
     *  back to @p startMs when it reaches @p endMs, songs and cues together.
     *  Never while following timecode. Runtime-only, not saved. Thread-safe. */
    void setCycle(bool on, quint32 startMs, quint32 endMs);
    /** True when the cycle is on and its range is usable; fills the range. */
    bool cycle(quint32 *startMs = nullptr, quint32 *endMs = nullptr) const;

    /** A running show's playhead to @p ms (the transport's go to start):
     *  the runner relocates on the timer thread, songs and cues together.
     *  No-op when the show is not running. */
    void seekRunning(quint32 ms);

    /** Clips about to be deleted: a run of this show lets go of them. Between
     *  frames (Track::removeShowFunction() and removeTrack() call it). */
    void letGoOfClips(const QList<ShowFunction *> &clips);

    /** Push the current external absolute position (ms) to the runner. */
    void setExternalTime(quint32 ms);

    /** Current playhead position in ms while running (0 if not running).
     *  Used by the move-in-black look-ahead to find the next cue's lead time. */
    quint32 runningTime() const;

    /** Suspend/resume timeline OUTPUT while keeping the playhead position
     *  (Operate-mode VC takeover). Runtime-only, not persisted. */
    void setTimelineSuspended(bool enable);
    bool isTimelineSuspended() const;

    /** Timecode value (ms) that maps to timeline position 0. Incoming timecode
     *  is offset by this, so a show Logic drives at SMPTE 01:00:00:00 lines up
     *  with a 0-based timeline. Persisted. */
    void setTimecodeOffset(quint32 ms);
    quint32 timecodeOffset() const;

protected slots:
    /** Called whenever one of this function's child functions stops */
    void slotChildStopped(quint32 fid);

    /** The Doc deletes a function: the run under way, if any, lets go of it */
    void slotFunctionRemoved(quint32 fid);

signals:
    void timeChanged(quint32);
    void showFinished();
    /** Playback reached a Stop Here marker at @p ms and the show stopped there */
    void stoppedHere(quint32 ms);

protected:
    ShowRunner *m_runner;
    /** Guards m_runner's lifetime: the UI thread (setTrackIntensity /
     *  adjustAttribute / setExternalTime / setPause / setTimecodeFollow /
     *  setTimelineSuspended) reads it while the timer thread creates/deletes it
     *  in preRun/postRun. write() shares the timer thread with pre/postRun so it
     *  needs no lock. mutable: const isTimelineSuspended() must lock it too. */
    mutable QMutex m_runnerMutex;

    /** OutputRuleKeeper::stopAllCount() when this run started: another
     *  one at its end means a STOP ALL or a Fade and stop ended it. Timer thread only. */
    quint32 m_stopAtStart = 0;
    /** Number of currently running children */
    QSet <quint32> m_runningChildren;
    /** Whether this show follows an external timecode (persisted) */
    bool m_timecodeFollow;
    /** setCycle(): read by the runner on the timer thread each frame */
    std::atomic<bool> m_cycleOn { false };
    std::atomic<quint32> m_cycleStart { 0 };
    std::atomic<quint32> m_cycleEnd { 0 };
    /** timecodeArmEpoch() */
    std::atomic<quint32> m_timecodeArmEpoch { 0 };
    /** Timecode-to-timeline offset in ms (persisted) */
    quint32 m_timecodeOffset;
    /** Explicit show length in ms; 0 = auto-fit content (persisted) */
    quint32 m_configuredDuration;

    /*************************************************************************
     * Attributes
     *************************************************************************/
public:
    /** @reimp */
    int adjustAttribute(qreal fraction, int attributeId = 0) override;
};

/** @} */

#endif
