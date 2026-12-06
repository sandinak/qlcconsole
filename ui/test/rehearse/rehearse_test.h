/*
  Q Light Controller Plus - Unit test
  rehearse_test.h

  Rehearse (board Q445 A; docs/features/shows.md "Rehearse"): the Shows
  tab plays a laid-out Show, calls each cue of its cue-list clips ahead
  (Standby, then GO), holds real output and show control, and scores the
  student's GO -- from a key, a board or a pad, through the one GO path --
  early, on time, late or missed, with a report at the end.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef REHEARSE_TEST_H
#define REHEARSE_TEST_H

#include <QObject>
#include <QList>
#include <QString>

class ShowManager;
class Rehearsal;
class Track;
class Show;
class Doc;

class Rehearse_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** The calls are the timed, not skipped cues of every cue-list clip
     *  on the Show, in time order; a list not clipped is not called */
    void theCallsAreTheClipsCues();
    /** A Show with Train tracks (Q444 B) calls only their clips; with
     *  none, every track's */
    void trainTracksAreTheOnesCalled();
    /** Standby comes standbyMs before a cue, GO at its time, Missed when
     *  missedMs pass with no GO */
    void standbyThenGoThenMissed();
    /** A GO from a key, a pad and a board is scored on time / early /
     *  late against the cue on standby; one with nothing on standby is a
     *  stray GO; Back is refused and counted */
    void eachGoIsScored();
    /** In a rehearsal a GO is scored, not sent: the run handler never sees
     *  it and the list does not move; ALL OFF and Stop still act; after the
     *  rehearsal a GO goes through as before */
    void aGoIsScoredNotSent();
    /** Real output is held for the whole rehearsal and the hold ends with
     *  it, a Teaching show's staying; show control out is held too */
    void outputAndShowControlAreHeldThenRestored();
    /** The report names the student, the show, the cue list and each
     *  cue's result; the CSV has the same, and saves */
    void theReportPerStudent();
    /** Play ▾ ▸ Rehearse… on the Shows tab: the bar shows the calls, Space
     *  is GO (not Play), End Rehearse stops the show, gives the keys and
     *  output back and opens the report */
    void rehearseFromTheShowsTab();
    /** Rehearse says why it can't start: no clip, following timecode,
     *  Operate */
    void itSaysWhyItCannotStart();
    /** Spoken calls, when asked for, use the operator voice */
    void theCallsCanBeSpoken();

    /** Safety review of 6e55a0d51, blocker 1: the clock's GOs run no list
     *  for real in a rehearsal, so after End nothing is left on stage */
    void theRigIsClearAfterEnd();
    /** Blocker 2: a change of mode (to Operate) mid-rehearsal ends it */
    void aChangeOfModeEndsIt();
    /** Delta re-review (a): the engine's own end on a mode change stops
     *  the Show behind the hold and lets output go last, not by the order
     *  the slots were connected */
    void theEngineEndsItOnAModeChangeShowFirst();
    /** Delta re-review (b): a list not in the rehearsal (following MTC)
     *  keeps following its clock; a rehearsed list's clock GO is parked */
    void aListNotRehearsedKeepsFollowingTimecode();
    /** Should-fix 3 and 4: a command off the UI thread is answered as one
     *  on it (a rehearsed list never moved, another never taken), and a
     *  rehearsal ended while GOs arrive on another thread is safe */
    void aGoOffTheUiThreadIsTakenAlike();
    /** Should-fix 5: hazards are parked -- disarmed, nothing arms */
    void hazardsAreParked();

    /** Shots (QLC_SHOT_DIR): the Shows tab rehearsing (Standby, GO) and
     *  the report, at 1024x640, 1280x800 and 1470x956; the start dialog */
    void shots();

private:
    quint32 makeList(const QString &name, const QStringList &names, const QList<int> &timesMs);
    quint32 chaserOf(quint32 list) const;
    void clip(quint32 list, Track *track = nullptr);
    void tick(int n = 1);

    Doc *m_doc = nullptr;
    ShowManager *m_manager = nullptr;
    Show *m_show = nullptr;
    Track *m_cuesTrack = nullptr;
    quint32 m_prod = 0;
    QList<quint32> m_cues;
    int m_handled = 0;
};

#endif
