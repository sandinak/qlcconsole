/*
  Q Light Controller Plus - Unit test
  cuelistclip_test.h

  Cue lists on the Shows timeline (docs/design/TIMELINE_SHOWTREE.md P1/P2):
  the side panel's Show Tree group, the cue-list clip drawn from and
  editing the Show Tree's cue times, and the timeline's playhead as the
  clock the list follows.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef CUELISTCLIP_TEST_H
#define CUELISTCLIP_TEST_H

#include <QObject>
#include <QList>
#include <QString>

class CueListItem;
class ShowManager;
class Track;
class Show;
class Doc;

class CueListClip_Test : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** The side panel lists the Show Tree's productions and cue lists in a
     *  group above the functions; a list's row is its chaser (it drags as
     *  one); a list renamed in the tree is renamed there. */
    void theSidePanelListsTheShowTree();
    /** A cue list dropped on a track is a cue-list clip: CueTimes on its
     *  ShowFunction, drawn by a CueListItem, the list following the
     *  timeline's clock; untimed cues spaced from the drop point (one undo
     *  step); a timed list sits at its times whatever the drop point; a
     *  second drop of the same list is refused with the reason; saved and
     *  loaded as CueTimes="1". */
    void droppingAListMakesAClip();
    /** Dragging a tick sets that cue's time in the tree; the Shows tab's
     *  Undo takes it back, then the drop before it. */
    void draggingATickSetsTheCueTimeAndUndoRestoresIt();
    /** A section's left edge sets the section's start (its cues follow);
     *  with Shift the later sections follow too. */
    void draggingASectionEdgeSetsItsStart();
    /** Dragging the clip moves every cue of the list, one undo step. */
    void draggingTheClipShiftsTheList();
    /** An edit in the Show Tree redraws the clip: a cue's new time moves
     *  its tick, a ripple moves the clip. */
    void anEditInTheTreeRedrawsTheClip();
    /** Playing the Show fires the list's cues at their times, in order,
     *  through the one GO path (RouteTimecode). */
    void playingTheShowFiresTheCuesAtTheirTimes();
    /** The list's generated chaser stays protected: the ShowRunner never
     *  starts it for a clip, a list clipped on another Show doesn't follow
     *  this one's playhead, and an old chaser block of it still refuses
     *  step edits (P0). */
    void theGeneratedChaserStaysProtected();
    /** Each tick's tooltip names its kind: counted from its section,
     *  an anchor, skipped tonight, or a time of its own. */
    void eachTickSaysItsKind();
    /** UX shots (QLC_SHOT_DIR): the side panel's Show Tree group and a
     *  cue-list clip under a song, at three sizes. */
    void shots();
    /** UX shots (QLC_SHOT_DIR), round 2: a clip with a skipped cue's grey
     *  tick and the GO-only count (1024x640), and the refusal of a second
     *  drop of the same list with its message on screen. */
    void shotsSkippedAndRefused();

private:
    quint32 makeList(const QString &name, int cues, const QList<int> &timesMs = QList<int>());
    /** "Everybody Scream": three sections with starts, cues counted from
     *  them, cue 2.0.2 an anchor; @a skipIndex skipped, @a untimedIndex
     *  without a time (-1: none). */
    quint32 makeSong(int skipIndex = -1, int untimedIndex = -1);
    quint32 chaserOf(quint32 list) const;
    CueListItem *clipItem() const;
    void tick(int n = 1);
    void press(CueListItem *item, qreal x, qreal y, Qt::KeyboardModifiers mods = Qt::NoModifier,
               qreal toX = -1);

    Doc *m_doc = nullptr;
    Show *m_show = nullptr;
    Track *m_cuesTrack = nullptr;
    ShowManager *m_manager = nullptr;
    quint32 m_prod = 0;
    QList<quint32> m_cues;
    struct Call { QString cue; quint32 chaser; int route; qint64 at; };
    QList<Call> m_calls;
};

#endif
