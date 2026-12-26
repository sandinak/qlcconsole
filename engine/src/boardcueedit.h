/*
  Q Light Controller Plus
  boardcueedit.h

  Copyright (C) Branson Matheson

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

#ifndef BOARDCUEEDIT_H
#define BOARDCUEEDIT_H

#include <QObject>
#include <QString>
#include <functional>

#include "showtreemodel.h"
#include "qlcengine_export.h"

class RefineSession;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A board writes into a cue (docs/features/control-surfaces.md, "Record
 * into a cue from a board"): the encoders follow the layer open in the Show
 * Tree, and what they turn stays pending -- on stage over the cue, not in
 * the show -- until the board's **Record into Cue** keeps it in that cue
 * (its own values) or **Update Cue** keeps it where the cue's values come
 * from (the cue it tracks them from). Each keep is one Show Tree step.
 *
 * The pending values are a RefineSession of the board's own (Layer scope,
 * no blink, no voice: the footer says what happened), so a board and a
 * pad's Focus this cue never share unkept work: while either has some, the
 * other is refused and told why.
 *
 * Design only (the surface rules, rule 8: editing never happens in Operate
 * from a surface): going into Operate lets the pending changes go, said; a
 * Record or Update pressed in Operate is refused, said.
 *
 * GUI thread. The rig sees the pending values through the session's
 * OutputLayer, guarded as every Refine write is.
 */
class QLC_ENGINE_EXPORT BoardCueEdit final : public QObject
{
    Q_OBJECT

public:
    explicit BoardCueEdit(Doc *doc, QObject *parent = nullptr);
    ~BoardCueEdit() override;

    /** The layer open in the Show Tree now: cue @p cueId, the layer on
     *  @p target (an own layer or one carried in). An invalid cue: none
     *  (a cue row, a list, another tab). Pending changes stay with the cue
     *  they were made on. */
    void setOpenLayer(quint32 cueId, const ShowTree::Target &target);
    void clearOpenLayer() { setOpenLayer(ShowTree::invalidId(), ShowTree::Target()); }
    quint32 openCue() const { return m_openCue; }
    ShowTree::Target openTarget() const { return m_openTarget; }

    /** An encoder of the bank turned on the open layer: @p detents steps
     *  (fine: the push held). Intensity, Pan / Tilt, Zoom, Focus, and the
     *  colour and gobo palettes in steps. False, said (said()), when it
     *  cannot: no layer open, another cue has changes not kept, a pad is
     *  focusing, Operate, or the layer has nothing of that kind. Pan and
     *  Tilt aim the light picked on a board inside the layer (its own
     *  position, as a game pad's sticks do; BoardTransport::aimTarget()),
     *  else the whole layer, and speed up while turned quickly. */
    bool turn(int bank, int slot, int detents, bool fine);

    /** A board's fader on one fixture of the open layer (the open-layer
     *  faders, docs/design/SURFACE_STATE_COLOURS.md §3): its level set to
     *  @p level (0-255), pending as a turn's is; Record keeps it as that
     *  fixture's exception (a child layer). The encoders stay on the whole
     *  layer. False, said: as turn(), or not a fixture of the layer, or
     *  a layer only tracked in (store it in this cue first). */
    bool setFixtureLevel(quint32 fixtureId, int level);
    /** The level pending for @p fixtureId (0-255); false: none. */
    bool pendingFixtureLevel(quint32 fixtureId, int *level) const;
    /** A colour part (0-5: R G B W A UV) of the open layer -- or, with
     *  @p fixtureId, of that one light (its exception) -- set to @p value
     *  (0-255), pending as a turn's is. False, said: as setFixtureLevel().
     *  @p from: the six parts as the board shows them (RefineSession::
     *  setColourPart()). */
    bool setColourPart(quint32 fixtureId, int part, int value, const QList<int> &from = QList<int>());
    /** The part pending for @p fixtureId (0-255); false: none. */
    bool pendingColourPart(quint32 fixtureId, int part, int *value) const;
    /** A game pad's sticks aiming from the board (docs/features/
     *  control-surfaces.md, "Aim with a game pad"): the open layer's pan and
     *  tilt -- or, with @p fixtureId, that one light's (its exception) --
     *  moved by @p dPan, @p dTilt degrees, pending as a turn's is. False,
     *  @p why: as setFixtureLevel(). Says nothing itself (the caller says a
     *  refusal once per push). */
    bool aim(quint32 fixtureId, float dPan, float dTilt, QString *why = nullptr);

    /** What one light's V-Pot turns inside a layer (the X-Touch's AUX /
     *  BUSES families, docs/features/control-surfaces.md "Each light's
     *  V-Pot"): its pan, tilt, a colour part, zoom, focus or gobo. */
    enum LightPart { Pan = 0, Tilt, Red, Green, Blue, White, Amber, UV, Zoom, Focus, Gobo };
    /** Light @p fixtureId's @p part turned @p detents steps, pending as a
     *  turn's is (its exception: Record keeps it as that light's own).
     *  Pan and Tilt speed up turned quickly, as turn()'s do. A colour part
     *  steps from @p shownColour (the six parts as the board shows them).
     *  False, @p why: as setFixtureLevel(), or the light has no such part. */
    bool turnLight(quint32 fixtureId, LightPart part, int detents, const QList<int> &shownColour = QList<int>(),
                   QString *why = nullptr);
    /** The whole layer @p target of cue @p cueId turned @p detents steps
     *  of @p part, before a board goes into it (a strip's V-Pot at the cue's
     *  layers, owner 12-24): pan, tilt, zoom, focus and gobo as the layer's
     *  own (pan and tilt an offset, so each light keeps where it is from the
     *  others); a colour part moves each light from its own @p shownColour
     *  (fixture id -> its six parts as the board shows them) by the same
     *  amount: the layer's one colour when they all show the same, else
     *  each light's own. The layer open from the tree stays the open one. */
    bool turnLayer(quint32 cueId, const ShowTree::Target &target, LightPart part, int detents,
                   const QHash<quint32, QList<int>> &shownColour = QHash<quint32, QList<int>>(),
                   QString *why = nullptr);

    /** Record into Cue: keep the pending changes in their cue, its own
     *  values. One Show Tree step. False, @p why: nothing pending,
     *  Operate. */
    bool record(QString *why = nullptr);
    /** Update Cue: keep them where the cue's values come from (on a layer
     *  only carried in, the cue it tracks it from; on the cue's own layer,
     *  as Record). One Show Tree step. */
    bool update(QString *why = nullptr);
    /** Let the pending changes go (the stage back to the cue). */
    void drop();
    /** The emergency stop (E9, PadRun::stopStruck()): the pending changes
     *  go with it, quietly (the stop speaks for itself); no turn takes the
     *  rig again until the stop is over. */
    void endForStop();

    bool hasPending() const;
    int pendingCount() const;
    /** The cue the pending changes are on (invalid: none pending). */
    quint32 pendingCue() const;
    /** "1 change", "3 changes" */
    static QString changes(int n);
    /** "2.0.1 Curtain" */
    QString cueText(quint32 cueId) const;
    /** What the Show Tree's encoder line says after "Encoders — <bank>":
     *  the layer the encoders turn, what is pending and where. Empty: no
     *  layer open and nothing pending. */
    QString line() const;

    /** Asked before the board starts on a cue: false, with the reason,
     *  while a pad's Focus this cue has work not kept
     *  (ProgrammerController's). */
    void setStartGuard(const std::function<bool(QString *)> &guard) { m_startGuard = guard; }

    /** Its session, for tests and the pad's guard. Never null. */
    RefineSession *session() const { return m_session; }

    /** The coarse and fine steps of a detent: a level in 0-255, degrees of
     *  pan / tilt, degrees of zoom, focus in 0-255. */
    static float levelStep(bool fine) { return fine ? 1.0f : 5.0f; }
    static float degreeStep(bool fine) { return fine ? 0.1f : 1.0f; }
    static int focusStep(bool fine) { return fine ? 1 : 5; }
    /** How much faster a Pan / Tilt encoder steps while it is turned
     *  quickly (detents under kAccelMs apart, coarse only): up to this. */
    static constexpr float kMaxAccel = 8.0f;
    static constexpr int kAccelMs = 80;
    /** The clock the acceleration reads (ms); tests set their own. */
    void setClock(const std::function<qint64()> &clock) { m_clock = clock; }

signals:
    /** What the pending changes, the open layer or the line changed. */
    void changed();
    /** A line for the footer: a refusal, what a keep did. */
    void said(const QString &text);
    /** A light was aimed from a board's V-Pot (the one-time game pad tip). */
    void aimedFromBoard();

private:
    bool begin(QString *why);
    bool keep(bool atSource, QString *why);
    void say(const QString &text);
    /** How fast a Pan / Tilt detent steps now (1 to kMaxAccel): faster
     *  while the same control (@p key) turns quickly, coarse only. */
    float accelFor(int key, bool fine);
    /** One light of the open layer picked for an edit, quietly; false,
     *  @p why: tracked in, not in the layer. */
    bool pickQuietly(quint32 fixtureId, QString *why);

private:
    Doc *m_doc;
    RefineSession *m_session = nullptr;
    quint32 m_openCue;
    ShowTree::Target m_openTarget;
    /** Its own start's lines are not the operator's (they are the pad's
     *  "Focusing cue 4…"): quiet while it starts. */
    bool m_quiet = false;
    std::function<bool(QString *)> m_startGuard;
    std::function<qint64()> m_clock;
    // Pan / Tilt acceleration (turn()): the last encoder turned, when, and how fast now.
    int m_accelSlot = -1;
    qint64 m_accelAt = 0;
    float m_accel = 1.0f;
};

/** @} */

#endif
