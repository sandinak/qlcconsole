/*
  Q Light Controller Plus
  sequenceitem.h

  Copyright (C) Massimo Callegari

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

#ifndef SEQUENCEITEM_H
#define SEQUENCEITEM_H

#include <QGraphicsItem>
#include <QObject>
#include <QAction>
#include <QFont>
#include <QSet>

#include "showitem.h"
#include "chaser.h"

/** @addtogroup ui_functions
 * @{
 */

/**
 *
 * Sequence Item. Clickable and draggable object identifying a chaser in sequence mode
 *
 */
class SequenceItem final : public ShowItem
{
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    SequenceItem(Chaser *seq, ShowFunction *func);

    /** @reimp */
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    /** @reimp */
    void setTimeScale(int val) override;

    /** @reimp */
    void setDuration(quint32 msec, bool stretch) override;

    /** @reimp */
    QString functionName() const override;

    void setSelectedStep(int idx);

    /** Return a pointer to a Chaser Function associated to this item */
    Chaser *getChaser() const;

    /** Whether this block plays a chaser the Show Tree generated: its steps
     *  are the tree's (the next bake would throw an edit away), so the
     *  timeline refuses step edits. The block itself still moves. */
    bool stepsLocked() const;

    /** The text of the last refused step edit ("This is the cue list ...
     *  edit its cues there."); empty when none was refused. */
    QString lastRefusal() const { return m_lastRefusal; }

    /** @reimp — deletes the cues picked in it */
    QAction *ownRemoval(QMenu *menu) override;

protected:
    /** @reimp — keep the chase name in a compact top strip so it doesn't clash
     *  with the per-cue labels drawn in the body. */
    QRectF nameRect() const override;
    bool nameSingleLine() const override { return true; }

    /** @reimp */
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *) override;
    /** @reimp — the cues picked in it: their timing */
    void addOwnEntries(QMenu *menu) override;

    /** Drag a step boundary to retime individual cues. When the press is on an
     *  interior step divider we resize that step's hold; otherwise we defer to
     *  the base ShowItem (whole-item move / outer stretch). */
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

protected slots:
    void slotSequenceChanged(quint32);

private:
    /** Say why a step edit did nothing (a tooltip at the pointer); true
     *  when the chaser is locked and the caller must stop. */
    bool refuseLockedEdit();

    QString m_lastRefusal;

    /** Calculate sequence width for paint() and boundingRect() */
    void calculateWidth();

    /** The effective hold (duration) of step @p idx, honouring Common mode. */
    quint32 effectiveStepDuration(int idx) const;

    /** On-timeline display width (ms) of step @p idx: effectiveStepDuration(),
     *  but a nominal value for manual-GO (infinite) / un-timed (0) steps so each
     *  cue stays visible + draggable. Used by paint/calculateWidth/boundaries. */
    quint32 stepDisplayMs(int idx) const;

    /** Index of the step whose RIGHT divider sits within a few px of localX, or
     *  -1. Excludes the final divider (that's the item's stretch handle). */
    int stepBoundaryAt(qreal localX) const;

    /** Index of the cue (step) whose body contains localX, or -1. */
    int cueAt(qreal localX) const;

    /** The cue's NAME: the fired function/scene name, else "Cue N". */
    QString cueLabel(int idx) const;

    /** Rich-text tooltip for cue @p idx: chase name, cue name, timing, and the
     *  step note (description) at the bottom if present. */
    QString cueTooltip(int idx) const;

    /** Ensure per-step durations are the source of truth (switch a Common-mode
     *  chaser to PerStep, stamping each step with its current effective hold),
     *  so retiming one cue doesn't move the others. */
    void ensurePerStepDurations();

    /** Snapshot every step's current display duration (px-stable drag math). */
    void snapshotDurations();
    /** Write @p ms into step @p idx's duration (clamped to a 0.1 s minimum). */
    void setStepDuration(int idx, qint64 ms);

private:
    /** Reference to the actual Chaser Function which holds the sequence steps */
    Chaser *m_chaser;

    /** index of the selected step: the multi-select ANCHOR (Shift extends a range
     *  from here) and the primary selection for single-cue edits. -1 if none. */
    int m_selectedStep;

    /** Multi-selected cue indices (for group delete / move / scale). Always kept
     *  in sync so that m_selectedStep, when >= 0, is also a member. */
    QSet<int> m_selectedSteps;

    /** Update the cue selection for a click on cue @p idx with @p mods:
     *  plain = just this cue; Shift = range from the anchor; Ctrl/Cmd = toggle. */
    void selectCue(int idx, Qt::KeyboardModifiers mods);

    /** True if cue @p idx is part of the current (multi-)selection. */
    bool isCueSelected(int idx) const;

    /** Delete every selected cue from the chaser (confirmed). Rebuilds width. */
    void deleteSelectedCues();

    /** Scale the durations of the selected cues by @p factor (group stretch). */
    void scaleSelectedCues(double factor);

    /** If the selection is a solid interior run [lo..hi] (a cue on each side to
     *  absorb the slide), report its bounds. Used to enable a group MOVE drag. */
    bool selectionContiguousInterior(int &lo, int &hi) const;

    /** Ensure per-step fade in/out are the source of truth (switch Common/Default
     *  fade modes to PerStep, seeding each step) so a dragged fade sticks. */
    void ensurePerStepFades();

    /** Geometry (scene-x) of cue @p idx: its start and end. */
    void cueBounds(int idx, float &startX, float &endX) const;

    /** True while the pointer is over this item — shows the grab-hint arrows. */
    bool m_hovered = false;

    /** In-block cue drag state. */
    enum CueDrag { CueNone = 0, CueRoll, CueSlip, CueFadeIn, CueFadeOut, CueGroupMove };
    CueDrag m_cueDrag;           // active in-block edit (else defer to ShowItem)
    int m_cueDragIdx;            // roll: left cue index; slip/fade: cue index
    int m_groupLo = -1;          // CueGroupMove: first selected cue
    int m_groupHi = -1;          // CueGroupMove: last selected cue
    qreal m_cueDragPressX;       // scene-x at press
    quint32 m_cueDragOrigFade;   // the dragged fade's value at press (relative drag)
    QList<quint32> m_cueOrigDur; // per-step durations captured at press
};

/** @} */

#endif
