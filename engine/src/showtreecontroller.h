/*
  Q Light Controller Plus
  showtreecontroller.h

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

#ifndef SHOWTREECONTROLLER_H
#define SHOWTREECONTROLLER_H

#include <functional>
#include <vector>
#include <QStringList>
#include <QPointer>
#include <QObject>
#include <QHash>
#include <QMap>
#include <QSet>

#include "qlcengine_export.h"
#include "functionparent.h"
#include "showtreemodel.h"
#include <algorithm>
#include "stagetarget.h"
#include "showtreenotes.h"
#include "qlcpalette.h"
#include "palettefade.h"
#include "scenevalue.h"
#include "showclock.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QTimer;
class Scene;
class Function;
class Doc;
class FixtureGroup;

#define KXMLQLCShowTree QStringLiteral("ShowTree")

/** @addtogroup engine Engine
 * @{
 */

/**
 * The Show Tree's productions, and the functions they bake to
 * (docs/design/SHOW_TREE_DESIGN.md §4): a cue list is a Chaser, a cue a Collection
 * holding its complete output, a resolved layer a generated Scene --
 * one per distinct layer, shared by every cue where it is the same, so it
 * plays on across GO (ChaserRunner's hand-over).
 *
 * Every edit goes through edit(): one undo step, then a re-bake. A bake is
 * deterministic from the tree, so undo is "put the tree back and bake".
 *
 * Owned by Doc (Doc::showTree()); Doc only forwards load/save/clear.
 */
class QLC_ENGINE_EXPORT ShowTreeController final : public QObject
{
    Q_OBJECT

public:
    explicit ShowTreeController(Doc *doc);
    ~ShowTreeController();

    /************************************************************************
     * The tree
     ************************************************************************/
public:
    const QList<ShowTree::Production> &productions() const { return m_productions; }
    const ShowTree::Production *production(quint32 id) const;
    /** The production and list a list id belongs to (null: none). Valid
        until the next edit: an edit replaces the tree's lists. */
    const ShowTree::CueList *cueList(quint32 listId, quint32 *productionId = nullptr) const;
    /** The list a cue belongs to. */
    const ShowTree::CueList *listOfCue(quint32 cueId) const;
    const ShowTree::Cue *cue(quint32 cueId) const;

    /** A new node id (production, list, cue, layer): unique in the show. */
    quint32 newId();

    /** @a list resolved (ShowTree::resolve) with this show's palettes:
     *  a Position look aims at a line when its Aim palette's target is a
     *  line (D18). Everything that reads the cascade goes through this. */
    QList<ShowTree::ResolvedCue> resolved(const ShowTree::CueList &list) const;
    /** Whether @a look (a Position) aims at a line target. */
    bool isLineAim(const ShowTree::Look &look) const;
    ShowTree::LineAimTest lineAimTest() const;
    /** What a Formation palette sets, as line parameter looks (Q197):
     *  formationLooks() of the show's palette. */
    ShowTree::FormationRows formationRows() const;
    /** The line parameter looks Formation @a palette sets (KeySpread,
     *  KeyGrouping, KeyCross with their row values); empty for anything
     *  else. */
    static QList<ShowTree::Look> formationLooks(const QLCPalette *palette);
    /** "spread 0, pairs, mirror": what Formation @a palette sets, as a
     *  person reads it ("sets nothing" for none). */
    static QString formationSummary(const QLCPalette *palette);
    /** Set what line parameter look @a look (KeySpread / KeyGrouping /
     *  KeyCross, a row value; empty value: unset) says on Formation
     *  @a palette. No undo step: the caller's. False: it doesn't read. */
    static bool applyFormationLook(QLCPalette *palette, const ShowTree::Look &look);
    /** An Aim look's line params @a params with line parameter looks
     *  @a rows applied over them, as a line aim's layer plays them
     *  (lineAimPalette()): for a preview of a Formation on a line. */
    static QMap<QString, double> lineParamsWith(const QMap<QString, double> &params,
                                                const QList<ShowTree::Look> &rows);
    /** The Aim palette a line aim at stage target @a targetId reuses: the
     *  first named (not one-off) Aim palette pointing there; invalid: none. */
    quint32 namedAimPalette(quint32 targetId) const;
    /** Set Formation @a paletteId's @a key (KeySpread / KeyGrouping /
     *  KeyCross) to row value @a value (empty: unset it) as one palette
     *  undo step, then bake: every cue that uses it changes. False: no
     *  such Formation, or @a value doesn't read. */
    bool setFormationValue(quint32 paletteId, const QString &key, const QString &value);
    /** The Spread / Grouping / Cross rows set on layer @a layerId of cue
     *  @a cueId (@a layerId invalid: on the cue itself), with the Formation
     *  palette linked there (if any) underneath: what Save as Formation
     *  keeps. Empty: nothing is set. */
    QList<ShowTree::Look> formationToSave(quint32 cueId, quint32 layerId) const;
    /** "Pairs crossed": a name for a Formation that sets @a rows. */
    static QString formationNameFor(const QList<ShowTree::Look> &rows);
    /** Save formationToSave() as a new Formation palette named @a name (made
     *  unique), link the layer (or the cue) to it and clear its own rows:
     *  ONE undo step, palette included. The palette's id; invalid with
     *  *@a why filled: nothing set, or no such layer. */
    quint32 saveAsFormation(quint32 cueId, quint32 layerId, const QString &name, QString *why = nullptr);

    /************************************************************************
     * Productions (P5): which one is current -- what GO, the footer, VC
     * and show control play -- its main list and timecode source
     ************************************************************************/
public:
    /** The current production (invalid: none -- GO plays the show's main
     *  cue list, whatever it is). Saved with the show, not an undo step:
     *  what GO plays is the operator's choice, not an edit. */
    quint32 currentProduction() const { return m_current; }
    /** Make @a productionId current: its main list's chaser becomes the
     *  show's main cue list (ShowControl), so the footer GO, ⌘↩, show
     *  control and every Cue Runner following "the current production" play
     *  it, and its timecode source is followed. Invalid: none. A running
     *  list is not stopped. False: no such production. */
    bool setCurrentProduction(quint32 productionId);
    /** The list a production plays while current: its main list if that is
     *  still one of its cue lists, else its first (invalid: none). Never a
     *  Looks section or a sub-cue list. */
    quint32 mainList(quint32 productionId) const;
    /** Make @a listId its production's main list: one undo step. When the
     *  production is current, GO plays it from now on. */
    bool setMainList(quint32 listId);
    /** A production's timecode source while current: a universe, -1 any,
     *  -2 the show's own (Doc's TimecodeSource setting). One undo step. */
    bool setProductionTimecode(quint32 productionId, qint32 universe);
    /** The production whose cue list plays as chaser @a chaserId (invalid:
     *  none, or not a tree chaser). @a listId: that list. */
    quint32 productionOfChaser(quint32 chaserId, quint32 *listId = nullptr) const;
    /** The cue lists of a production that play (no Looks, no sub-cues), in
     *  order. */
    QList<quint32> playableLists(quint32 productionId) const;

signals:
    /** A song's number was edited onto another song's: both sections are
     *  kept, and this says so (key of the number). */
    void sectionNumberClash(const QStringList &keys);
    /** The current production (or its main list) changed. */
    void currentProductionChanged();

private slots:
    void slotMainCueListChanged(quint32 chaserId);

private:
    /** After a bake or an edit: the current production's main list's chaser
     *  is the show's main cue list. */
    void syncCurrentProduction();
    /** Doc's timecode source follows the current production's. */
    void applyProductionTimecode();
    quint32 m_current = 0xFFFFFFFF;
    bool m_settingMain = false;
    /** Production -> its main list as picked outside the tree (a chaser
     *  editor's "Main cue list", an import): the operator's choice, not an
     *  undo step, so an undo or redo of a tree edit keeps it (it would
     *  otherwise put back the snapshot's main list, and GO the old list).
     *  A main list set in the tree (an undo step) takes its place. */
    QHash<quint32, quint32> m_outsideMain;

    /************************************************************************
     * Sub-cues (P6, §3C, D9, D25): a cue's sub-cues 4.S1, 4.S2... are a list of
     * their own (CueList::subOf), so every cue operation works on them
     ************************************************************************/
public:
    /** Cue @a cueId's list of sub-cues (invalid: it has none). */
    quint32 subCueList(quint32 cueId) const;
    /** The cues of @a list in order, each with its sub-cues right after it:
     *  how a flat list of cues shows them. */
    QList<quint32> cuesWithSubCues(const ShowTree::CueList &list) const;
    /** Whether @a cueId is a sub-cue; @a parentCue: its cue. */
    bool isSubCue(quint32 cueId, quint32 *parentCue = nullptr) const;
    /** A new sub-cue of cue @a cueId after sub-cue @a afterId (invalid: at
     *  the end), numbered <cue>.<n> (D23 under the cue). Its list is made
     *  in the same undo step when the cue has none. Refused (invalid, @a
     *  why) for a look, a sub-cue (one level) or a cue that isn't there. */
    quint32 addSubCue(quint32 cueId, const QString &name, quint32 afterId = ShowTree::invalidId(),
                      QString *why = nullptr);
    /** A sub-cue's advance: Auto-follow @a wait ms after the one before has
     *  faded in, or (false) on Sub GO. One undo step. */
    bool setSubCueFollow(quint32 subCueId, bool follow, uint wait);
    /** A cue's sub-cues "At the end" (0.7): Loop to S1 (@a loop) or Stop.
     *  @a cueId is the cue or any of its sub-cues. One undo step; false when
     *  it has no sub-cues or nothing changed. */
    bool setSubCueLoop(quint32 cueId, bool loop);
    /** Whether cue @a cueId's (or a sub-cue's cue's) sub-cues loop. */
    bool subCueLoop(quint32 cueId) const;
    /** Cue @a cueId (or a sub-cue's cue) plays its first sub-cue with GO:
     *  an older show's cue kept on the rule before 0.7 (CueList::firstWithGo). */
    bool subCuesFirstWithGo(quint32 cueId) const;
    /** "Make 4 a step of its own" (0.7) on such a cue: its first sub-cue is
     *  folded into it -- its layers and looks, its fades (the ones GO used)
     *  -- so GO plays by itself what it played before, and Sub GO starts at
     *  the sub-cue after. Every cue is checked to play as before (looks
     *  carried in where the cue after needs them). Refused, with @a message
     *  why, when the sub-cue has hits or triggers of its own, is on the
     *  calling script, is or is in a reusable, or any cue would play
     *  differently. One undo step, Design mode only; @a message says what
     *  changed. */
    bool makeCueOwnStep(quint32 cueId, QString *message = nullptr);
    /** Run once after a show is loaded (Doc::loadXML): each cue's sub-cues
     *  read from before 0.7 (CueList::fromOlderShow), when GO played the
     *  first sub-cue, are made to play the same at every press under "a cue
     *  is a cue": a first sub-cue that only stood for the cue's own look is
     *  dropped; one with content of its own is folded into the cue
     *  (makeCueOwnStep()'s fold) when that is clean; otherwise the cue keeps
     *  the old rule (firstWithGo) and a note on it says so. Each change gets
     *  a note on the cue. 0.7's own, saved again by 0.6.1, keep the cue's
     *  look and every sub-cue as they are, with nothing to note. No undo step; bakes when anything changed.
     *  Returns how many cues were looked at. */
    int migrateSubCues();
    /** The cue's number as show control reads it: its own, else its
     *  position; a sub-cue's "4.S1" (its cue's and its own). */
    QString cueNumber(const ShowTree::CueList &list, int index) const;
    /** The full numbers of the sub-cues of @a list's cues ("4.S1", "4.2"):
     *  taken, so a new cue never gets one (D23). In @a ps. */
    static QStringList takenNumbers(const QList<ShowTree::Production> &ps, const ShowTree::CueList &list);
    /** How many of @a listId's cues have sub-cues. */
    int subCueListsOf(quint32 listId) const;

    /** Make Main Cues (0.4; was Make Inline Cue): sub-cues @a subCueIds
     *  (of one cue) become cues of its list, right after the cue, in order;
     *  GO steps through them. Only those move (2026-11-12): the others stay
     *  sub-cues of the cue, and when some stay after them the cue waits for
     *  GO (hold) so Sub GO still reaches them. Advance: Auto-follow after N
     *  s is the hold of the cue before ("auto after N s"), Sub GO is GO (an
     *  older show's firstWithGo cue: its first sub-cue played with GO, so
     *  the cue goes on to it at once, hold 0, when none stay).
     *  Ids are kept; numbers too when free, else numbered as + Cue does.
     *  Every cue plays as before: they play as the list's cues if that
     *  matches, else Cue-only, each including the one before (a sub-cue's
     *  rule), with looks carried in where that still differs. One undo
     *  step, Design mode only. False (and @a message why) when nothing
     *  changed; @a message says what happened otherwise. */
    bool makeInlineCues(const QList<quint32> &subCueIds, QString *message = nullptr);
    /** Make Sub-cue (0.4): cues @a cueIds become the last sub-cues of
     *  @a parentId (invalid: the cue before the first; the tree's Make
     *  Sub-cues passes the first of several selected), in order, their own
     *  sub-cues coming along after each (an older show's first, which
     *  played with GO, auto-following at once). Reached by GO: Sub GO; by the cue's hold:
     *  Auto-follow after that wait (0: the cue went on at once). GO plays
     *  the cue's own look by itself (0.7), so no sub-cue stands for it.
     *  Every cue plays as before: what a cue started from is carried
     *  in as looks where the two rules differ, else refused. Refused for the
     *  base cue, a timecode, focus-call or (Manual) section-head cue, an
     *  included cue, and under a skipped cue. One undo step, Design only. */
    bool makeSubCues(const QList<quint32> &cueIds, quint32 parentId = ShowTree::invalidId(),
                     QString *message = nullptr);

private:
    /** "g:12" as a person reads it: the group's or fixture's name. */
    QString unitText(const QString &unit) const;
    /** Carry looks into @a work's cues (with @a carry) until every cue of
     *  production @a pi plays as it does now (@a pair: a new cue -> the cue
     *  whose step it plays). */
    bool carryUntilSame(QList<ShowTree::Production> &work, int pi, const QHash<quint32, quint32> &pair,
                        bool carry, QList<quint32> *carriedInto, QString *why);
    bool reusablesKept(const QList<ShowTree::Production> &work, int pi, const QList<quint32> &cues,
                       QString *why) const;
    /** The fold of makeCueOwnStep() and migrateSubCues() on @a work (a
     *  copy of the tree): cue @a parentId's first playable sub-cue goes into
     *  it, checked against the tree as it is. False and @a why when it
     *  isn't clean; @a folded: the sub-cue's number and name, as was. */
    bool foldFirstSubCue(QList<ShowTree::Production> &work, int pi, quint32 parentId, QString *why,
                         QString *folded, QList<quint32> *carriedInto);

public:

    /************************************************************************
     * The cue runner (P7, §6B): what it reads of the tree
     ************************************************************************/
public:
    /** The cue (or sub-cue) step @a step (and sub-cue @a subStep, -1:
     *  none) of a list's chaser plays (invalid: none). */
    quint32 cueOfStep(quint32 listId, int step, int subStep = -1) const;
    /** Design: cue (or sub-cue) @a cueId was picked in the tree, so its
     *  stopped list starts there on GO (ShowControl::pickPlace()). */
    void startListAt(quint32 cueId);
    /** Cue @a cueId resolved as it plays (tracked, included, its own; a
     *  sub-cue from its cue). False: no such cue. */
    bool resolvedCue(quint32 cueId, ShowTree::ResolvedCue *out) const;
    /** Cue @a cueId's own layers in the order the Show Tree lists them
     *  under it: each top layer followed by its child layers (§3.5), as
     *  the tree nests them. The boards' strips go in this order. Empty: no
     *  such cue. */
    QList<quint32> ownLayerOrder(quint32 cueId) const;
    /** What changes on stage going from cue @a fromCue to cue @a toCue
     *  (§6B "what changes"): per layer, only the attributes that differ --
     *  "Towers → Red, spread +5, gobo Breakup; BackStage in → Green,
     *  Intensity 45%; USTs out". @a fromCue invalid: from dark. Empty: no
     *  change (or no such cue). */
    QString changeLine(quint32 fromCue, quint32 toCue) const;
    /** The Teaching log's line for a GO or Back that took the stage from
     *  @a fromCue (invalid: from dark) to @a toCue, in crew words: "GO →
     *  cue 2.1 'Verse lights' (fade 3 s): Backs → Red; Fronts tracked".
     *  @a verb is "GO", "Back", "Sub GO"... Built on the main thread when
     *  the command arrives, from the resolved cue; never per frame. */
    QString goLogLine(const QString &verb, quint32 fromCue, quint32 toCue) const;
    /** The same for a hit fired from a Virtual Console button. */
    QString hitLogLine(quint32 hitId) const;

    /************************************************************************
     * Group sets (the Library's "Make set", §1)
     ************************************************************************/
public:
    const QList<ShowTree::GroupSet> &groupSets() const { return m_groupSets; }
    const ShowTree::GroupSet *groupSet(quint32 id) const;
    /** Make set: a named set of groups (and fixtures), e.g. Towers = SL +
     *  SR. One undo step. A name the show already has gets " (2)". */
    quint32 addGroupSet(const QString &name, const QList<quint32> &groups,
                        const QList<quint32> &fixtures = QList<quint32>());
    /** Its members: every layer on the set follows (it stays the same
     *  layer, so tracking is kept). One undo step. */
    bool setGroupSetMembers(quint32 setId, const QList<quint32> &groups,
                            const QList<quint32> &fixtures = QList<quint32>());
    bool renameGroupSet(quint32 setId, const QString &name);
    /** Refused (@a why names the cues) while a layer uses it. */
    bool removeGroupSet(quint32 setId, QString *why = nullptr);
    /** The cues and reusables with a layer on set @a setId, for people. */
    QStringList usersOfSet(quint32 setId) const;

    /** Set @a setId made fixture group @a groupId everywhere the show uses
     *  it -- layers, what they carry on from, reusables -- and the set
     *  taken out, in one undo step (the group stays in the show on undo).
     *  Refused (@a why) where a cue has a layer on that group already. */
    bool replaceGroupSet(quint32 setId, quint32 groupId, QString *why = nullptr);
    /** The cues, for people, where a layer on @a target runs an effect
     *  (@a effects) or fans its lights (@a fans): in them, lighting the
     *  same lights in another order looks different. */
    QStringList orderedUses(const ShowTree::Target &target, bool effects, bool fans) const;

    /** A Stage Group that cues use, whose lights are now others than theirs. */
    struct StageChange
    {
        quint32 set = 0;                ///< the pick (a GroupSet with a stage)
        QString name;
        QStringList uses;               ///< usersOfSet()
        QList<quint32> before;          ///< the lights the cues have
        QList<quint32> arrived, left;   ///< of the show's fixtures
    };
    enum StageAnswer
    {
        FollowThem,         ///< the cues change with the plot
        KeepOldLights,      ///< those cues get a fixture group of the lights they had
        AskLater            ///< not now (a drag is on): ask again shortly
    };
    /** Asked before a change on the plot reaches the cues, in Design (the
     *  one place, whichever plot action it was). None set: they follow. */
    void setStageAsker(const std::function<StageAnswer(const QList<StageChange> &)> &asker) { m_stageAsker = asker; }

    /** What a cue lights when it picks Stage Group @a stageGroupId (a
     *  MonitorProperties group): the lights in it, in the groups inside it
     *  and on its features. Never a hazard, machinery, a one-shot or a
     *  switch: @a leftOut gets those, for the layer to say. */
    QList<quint32> stageLights(quint32 stageGroupId, QList<quint32> *leftOut = nullptr) const;
    /** The id to put in Target::sets for a layer on that Stage Group, made
     *  when there is none; invalid when it has no lights. It follows the
     *  plot: its lights arrive and leave with the group's. */
    quint32 pickStageGroup(quint32 stageGroupId);
    /** Which way an effect on @a target is laid out over a picked Stage
     *  Group; NoPlotView when it picks none. */
    FixtureGroup::PlotView stagePickView(const ShowTree::Target &target) const;

    /** @a target with its sets replaced by their members (groups, then
     *  fixtures), once each, in order: what a generated scene plays. */
    ShowTree::Target expandTarget(const ShowTree::Target &target) const;
    /** Every fixture @a target lights (sets and groups expanded), once. */
    QList<quint32> targetFixtures(const ShowTree::Target &target) const;

    /************************************************************************
     * Child layers (§3.5)
     ************************************************************************/
public:
    /** A child layer of layer @a parentId on @a target, which must be part
     *  of the parent's (a member of its set, a sub-group, some of its
     *  fixtures): put after the parent's other children. It sets only what
     *  it sets; the parent lights the rest of it, and doesn't light what it
     *  sets (no show-through). One undo step. Refused (@a why) when the
     *  target isn't inside the parent's. */
    quint32 addChildLayer(quint32 cueId, quint32 parentId, const ShowTree::Target &target,
                          QString *why = nullptr);
    /** Whether @a inner lights only fixtures @a outer lights. */
    bool targetContains(const ShowTree::Target &outer, const ShowTree::Target &inner) const;
    /** The layers of the cue under layer @a layerId, at any depth. */
    QList<quint32> childLayers(quint32 cueId, quint32 layerId) const;

    /************************************************************************
     * Line aims (§3B): Position aimed at a line, with Spread / Grouping /
     * Cross as keys of their own (D16)
     ************************************************************************/
public:
    /** A look setting a line parameter: @a key KeySpread ("-5".."5"),
     *  KeyGrouping (each, pairs, threes, fours, halves) or KeyCross (swap,
     *  mirror). Empty look (key only): @a value doesn't read. */
    static ShowTree::Look lineParamLook(const QString &key, const QString &value);
    /** "+2.5" -> "2.5"; "pair" -> "pairs"; "mirror" -> "mirror". Empty: no. */
    static QString lineParamValue(const QString &key, const QString &word);
    /** What a person reads for a line parameter value: "+2.5", "Pairs",
     *  "Each group flips (mirror)". */
    static QString lineParamText(const QString &key, const QString &value);
    /** The Aim palette pointing at stage target @a targetId (a line, a point,
     *  an area): a named one already pointing there with nothing else set
     *  is reused (the palette reuse rule), else one is made, named after the
     *  target, in the show's Aim palette folder. Invalid: no such target. */
    quint32 aimPaletteFor(quint32 targetId);
    /** The generated scene layer @a target plays in cue @a cueId (after the
     *  last bake, or as the show was opened: learnLayerScenes(); invalid:
     *  none), for the order strip. */
    quint32 layerScene(quint32 cueId, const ShowTree::Target &target) const;
    /** Whether @a sceneId is the generated scene of some cue's layer (not a
     *  hit's or a scene of the show's own). */
    bool isLayerScene(quint32 sceneId) const;
    /** A show opened plays its functions as saved, with no bake: which
     *  generated scene each cue's layer plays is found again by what the
     *  scene plays (the bake's own match), so layerScene() -- and what
     *  asks it: whether a GO only tracks an effect through, Why is it on,
     *  the Workbench -- answers before the first edit as after it.
     *  Where a layer's effect takes its lights' own levels from is worked
     *  out again too (linkEffectBases(): it is never saved).
     *  Nothing is made or changed. Doc::loadXML() calls it with @a fresh
     *  once the whole show is read (a map learnt earlier in the load, by
     *  a listener asking layerScene(), is thrown away); layerScene() too,
     *  the first time, if nothing did. */
    void learnLayerScenes(bool fresh = false) const;
    /** Where an effect takes its lights' own levels from, in the scenes that
     *  are no longer the tree's (a detached list or layer, a cloned cue):
     *  never saved, so Doc::loadXML() calls it as a show opens; the bake
     *  and plainCopy() too. Nothing is made or changed. */
    void linkPlainEffectBases();
    /** The layers @a target's @a key is ONE effect / ONE formation with in
     *  cue @a cueId (itself included; fewer than two: on its own). */
    QList<ShowTree::Target> spanMembers(quint32 cueId, const ShowTree::Target &target,
                                        const QString &key) const;

    /************************************************************************
     * Editing: each is one undo step, and bakes
     ************************************************************************/
public:
    /** Run @a change on the tree as one undo step named @a label, then bake.
     *  @a change returns false to leave everything as it was. */
    bool edit(const QString &label, const std::function<bool(QList<ShowTree::Production> &)> &change);

    /** A new production. It becomes the current one -- what GO plays --
     *  when nothing else has GO: no production is current and the show's
     *  main cue list isn't another chaser. So a first production plays
     *  without a trip to Make current, and adding one never takes GO from
     *  a production (or a plain chaser) the operator chose.
     *  @a numbering: how its cues are numbered (and so its song sections).
     *  What a person makes (+ Production, `production "x"`) passes
     *  ShowPartIteration, the default for songs; code that builds a show
     *  from parts keeps None. */
    quint32 addProduction(const QString &name, ShowTree::Numbering numbering = ShowTree::Numbering::None);
    /** A new cue list: **Tracking**, the point of the tab -- the same from
     *  + Cue list and from `list "name"`. Only an imported chaser starts
     *  Non-tracking (D12, importChaser()), so it plays as it did. */
    quint32 addCueList(quint32 productionId, const QString &name,
                       ShowTree::ListMode mode = ShowTree::ListMode::Tracking);
    /** Q215: a deep copy of cue list @a listId (its cues, sub-cues, hits
     *  scoped to nothing else, layers, tracking, blocking, notes, sections)
     *  into production @a toProductionId, named "<name> (copy)" -- or, with
     *  @a nameAsIs (a paste into another production), as it was when the
     *  name is free there. One undo step; the new list's id, or invalid.
     *  Decided (can change): a use of a reusable layer or cue keeps using
     *  the SAME reusable -- it is shared, not deep-copied. @a name: called
     *  that instead (a name no list there has). */
    quint32 pasteCueList(quint32 listId, quint32 toProductionId, bool nameAsIs, const QString &name = QString());
    /** Whether the copy @a madeId of list @a listId doesn't follow timecode
     *  though the original does: in one production both would take a GO at
     *  each time. Its cues keep their times. */
    bool leftTimecode(quint32 listId, quint32 madeId) const;
    /** Duplicate: pasteCueList() into the list's own production. */
    quint32 duplicateCueList(quint32 listId);
    /** A deep copy of production @a productionId (every list, its Looks
     *  section and hits, running order, script, numbering), "<name> (copy)",
     *  not current. One undo step; its id, or invalid. Used for both
     *  Duplicate and Paste. Songs off (songPlaces()): a song's hit is copied
     *  as a hit of its list, counted in @a songHits. @a name: called that
     *  instead (a name no production has). */
    quint32 pasteProduction(quint32 productionId, int *songHits = nullptr, const QString &name = QString());
    /** A copy of cue list @a listId in place of what cue list @a toListId
     *  has: its cues, sub-cues, songs and calling script. The list keeps its
     *  name, its note and its place, and plays from the same chaser, so what
     *  plays it (GO, a Virtual Console cue list, the timeline) plays the
     *  copy. Its cues' own hits go to the new cue of the same number, else up
     *  to the production. One undo step. False (@a why): a list that is
     *  running is not written over. */
    bool copyCueListOnto(quint32 listId, quint32 toListId, QString *why = nullptr);
    /** The same for production @a toProductionId, which keeps its name and,
     *  if it is the current one, stays so. Its main list plays the copy's
     *  main list, a list or hit of a name both have plays the copy's. */
    bool copyProductionOnto(quint32 productionId, quint32 toProductionId, QString *why = nullptr);
    /** A copy of reusable cue @a reusableId in the library, "<name> (copy)"
     *  (its layers' own reusables stay shared). One undo step. Duplicate and
     *  Paste both. */
    quint32 duplicateReusableCue(quint32 reusableId);
    /** A new cue after @a afterIndex (-1: at the top), numbered per D23.
     *  After a new song's empty first cue, that one (emptySongCue()). */
    quint32 addCue(quint32 listId, int afterIndex, const QString &name);
    bool removeCue(quint32 cueId);
    /** Cue @a cueId to @a toIndex: moveCues() onto the cue there (after it
     *  when moving down), so it is renumbered for its new place. */
    bool moveCue(quint32 cueId, int toIndex);
    /** Its own fields; layers and looks kept as given. A new number must be
     *  free (checkCueNumber()) and moves the cue to its place in number
     *  order: a list's order is always its numbers' order. */
    bool setCue(const ShowTree::Cue &cue, QString *why = nullptr);

    /**********************************************************************
     * Order and numbers (docs/features/show-tree.md "Reordering and
     * numbering"): a list's order is its cues' number order.
     **********************************************************************/
    /** Whether cue @a cueId may be numbered @a number: digits and dots, not
     *  another cue's in its list, and not a sub-cue's ("4.1" is sub-cue 4.S1
     *  under cue 4) -- nor may its own sub-cues land on a cue's number. */
    bool checkCueNumber(quint32 cueId, const QString &number, QString *why = nullptr) const;
    /** The number to save for cue @a cueId when @a typed is what a person
     *  gave it: a sub-cue keeps its own part, 5, of S5, 4.S5 or 4.5. */
    QString ownNumber(quint32 cueId, const QString &typed) const;
    /** Cues put in between others -- copied, pasted, duplicated, moved --
     *  take the numbers right after the cue they follow. How, where those
     *  are taken: */
    enum InsertNumbers
    {
        PointNumbers,           //!< no other cue changes: point cues, 1.3.1.5 (D23, as + Cue)
        MakeRoom                //!< the cues after them move up, each only as far as it must
    };
    struct Renumbered
    {
        quint32 cue;
        QString from;           //!< as show control knows it ("4", "4.S1")
        QString to;
    };
    /** What putting cues in does to the numbers. */
    struct Insertion
    {
        QStringList numbers;        //!< those the cues put in get, in their order; empty: refused
        /** The other cues that get another number (MakeRoom), in list order.
         *  They stay in their song and part; their point cues, sub-cues and
         *  everything that points at them follow. */
        QList<Renumbered> others;
        QStringList points;         //!< with others: what @a numbers would be under PointNumbers (empty: none fits)
    };
    /** What moving cues @a cueIds (one list), as a block in their order,
     *  before (or @a after) cue @a anchorCueId does: nothing is changed.
     *  Empty when refused (@a why: no number fits -- Renumber this level --
     *  or the move changes nothing). */
    Insertion moveInsertion(const QList<quint32> &cueIds, quint32 anchorCueId, bool after, InsertNumbers how,
                            QString *why = nullptr) const;
    /** The same of @a count copies put in there (pasteCues()). */
    Insertion pasteInsertion(int count, quint32 anchorCueId, bool after, InsertNumbers how,
                             QString *why = nullptr) const;
    /** Both in @a productions, not the show's. */
    static Insertion moveInsertionIn(QList<ShowTree::Production> productions, const QList<quint32> &cueIds,
                                     quint32 anchorCueId, bool after, InsertNumbers how, QString *why = nullptr);
    static Insertion pasteInsertionIn(QList<ShowTree::Production> productions, int count, quint32 anchorCueId, bool after,
                                      InsertNumbers how, QString *why = nullptr);
    /** The numbers moveCues() gives them: moveInsertion() with PointNumbers. */
    QStringList moveNumbers(const QList<quint32> &cueIds, quint32 anchorCueId, bool after,
                            QString *why = nullptr) const;
    /** Move and renumber them so (one undo step, "Move cue"). A Looks
     *  section's looks just move: they have no numbers to keep in order. */
    bool moveCues(const QList<quint32> &cueIds, quint32 anchorCueId, bool after, QString *why = nullptr,
                  InsertNumbers how = PointNumbers, Insertion *done = nullptr);
    /** The same on @a productions, not the show's: what such a move gives. */
    static bool moveCuesIn(QList<ShowTree::Production> &productions, const QList<quint32> &cueIds,
                           quint32 anchorCueId, bool after, InsertNumbers how = PointNumbers);

    /** Renumber this level: the cues at cue @a cueId's level (its number's
     *  part count and everything before the last part the same) become
     *  @a start, @a start + @a step... in list order, in the last place;
     *  a deeper (point) cue under one of them keeps its own places under
     *  its new number (1.0.2.5 -> 1.0.3.5 when 1.0.2 becomes 1.0.3), and
     *  sub-cues follow their cue. Lists every number that changes, sub-cues
     *  too (what show control fires); empty with @a why when refused. */
    QList<Renumbered> renumberLevelPlan(quint32 cueId, int start = 1, int step = 1,
                                        QString *why = nullptr) const;
    bool renumberLevel(quint32 cueId, int start = 1, int step = 1, QString *why = nullptr);
    /** Renumber Song... (2026-11-12): song @a song of list @a listId (found
     *  by its first cue, else its key) tidied part by part under the show's
     *  scheme -- {S}.{P}.{II}: each part's cues @a start, @a start + @a step...
     *  in list order in the last place, S and P kept (no cue changes song or
     *  part); Hundreds: key + start, key + start + step... within the
     *  hundred. A point cue (1.0.3.5, a promoted sub-cue's) becomes a cue
     *  of its own with @a wholePoints, else keeps its point under its cue's
     *  new number; sub-cues follow their cue; a cue with fewer places (the
     *  song's "1") stays. Refused (@a why) under Manual or None, on a number
     *  a cue outside the song has, or out of order with it. One undo step,
     *  "Renumber song". */
    QList<Renumbered> renumberSongPlan(quint32 listId, const ShowTree::Section &song, int start = 1, int step = 1,
                                       bool wholePoints = true, QString *why = nullptr) const;
    bool renumberSong(quint32 listId, const ShowTree::Section &song, int start = 1, int step = 1,
                      bool wholePoints = true, QString *why = nullptr);
private:
    /** addCue() and addCueNumbered() in a new song: its empty first cue
     *  @a cueId is the new one, numbered @a number (empty: as it is). */
    quint32 useEmptySongCue(quint32 listId, quint32 cueId, const QString &number, const QString &name);
    /** Run @a op (a move or renumber in cue @a cueId's list) keeping what
     *  show control has LOADed on the list's chaser on the same cue. */
    bool keepingStandby(quint32 cueId, const std::function<bool()> &op);
    /** Put @a cues in @a list (one of @a ps) at index @a at and number them;
     *  @a before: they go before the cue there, else after the one before it. */
    static bool insertCues(QList<ShowTree::Production> &ps, ShowTree::CueList *list, const QList<ShowTree::Cue> &cues,
                           int at, bool before, InsertNumbers how, Insertion *done, QString *why);

    /************************************************************************
     * Song sections and the numbering scheme (Q190)
     ************************************************************************/
public:
    /** How production @a productionId numbers its cues, and so its song
     *  sections (ShowTree::Numbering). */
    ShowTree::Numbering numbering(quint32 productionId) const;
    bool setNumbering(quint32 productionId, ShowTree::Numbering numbering);
    /** The numbering list @a listId's sections follow (None for a Looks
     *  section or sub-cues). */
    ShowTree::Numbering listNumbering(quint32 listId) const;
    /** The song sections of list @a listId, in order (ShowTree::sectionsOf). */
    QList<ShowTree::Section> sections(quint32 listId) const;
    /** The section cue @a cueId is in (false: none). */
    bool sectionOfCue(quint32 cueId, ShowTree::Section *out) const;
    /** Name @a section of list @a listId ("Everybody Scream"; empty: no
     *  name). One undo step. */
    bool setSectionName(quint32 listId, const ShowTree::Section &section, const QString &name);
    /** + Section: under a scheme, a new cue at the end numbered to the next
     *  section ("4.0.1"), the section named @a name; under Manual, a
     *  section begins at cue @a atCue (invalid: at a new cue at the end).
     *  The section's first cue (invalid: none made). One undo step. */
    quint32 addSection(quint32 listId, const QString &name, quint32 atCue = 0xFFFFFFFF);
    /** The empty cue a new song came with (Cue::newSong), when a cue added
     *  after the cue at @a afterIndex of list @a listId -- or numbered
     *  @a number -- would be the first one added to that song: that cue is
     *  it then, and keeps its id. Invalid when the song has another cue, or
     *  when anything is in this one: a layer, a look, a name, a note, a
     *  time, a call, a sub-cue, a hit, a place on the script. */
    quint32 emptySongCue(quint32 listId, int afterIndex) const;
    quint32 emptySongCue(quint32 listId, const QString &number) const;
    /** Song @a section of list @a listId goes: its cues with their
     *  sub-cues, its name and note, its place in the running order. One
     *  undo step, "Delete song". Hits stay, as with a cue deleted: a song's
     *  in its cue list, a cue's in the production. */
    bool removeSong(quint32 listId, const ShowTree::Section &section);
    /** Manual: the section that begins at @a headCue is no longer one (its
     *  cues join the section before). */
    bool removeSection(quint32 listId, quint32 headCue);
    /** A new cue at the top of @a section, numbered to the scheme. */
    quint32 addCueInSection(quint32 listId, const ShowTree::Section &section, const QString &name);
    /** "Block at section start": the section's first cue is Block (it
     *  starts from nothing), or back to the list's default. */
    bool setSectionBlock(quint32 listId, const ShowTree::Section &section, bool block);
    bool sectionBlocks(quint32 listId, const ShowTree::Section &section) const;
    /** Tonight's running order (0.3.1 ro): production @a productionId's
     *  songs in the order the Run and GO play them, and the ones left out
     *  tonight -- no cue is renumbered or moved. The sections of its main
     *  list, resolved (ShowTree::resolveRunningOrder); @a sectionsOut (if
     *  given) gets each song's section, number order. Empty with no scheme. */
    QList<ShowTree::RunningSong> runningOrder(quint32 productionId, QList<ShowTree::Section> *sectionsOut = nullptr) const;
    /** Whether the order differs from number order (a song moved or left out). */
    bool hasRunningOrder(quint32 productionId) const;
    /** Play the songs in @a order (one undo step, "Running order"); one equal
     *  to number order with nothing left out is stored as none. The chaser's
     *  steps follow it. */
    bool setRunningOrder(quint32 productionId, const QList<ShowTree::RunningSong> &order);
    /** Back to number order, every song in. */
    bool resetRunningOrder(quint32 productionId);
    /************************************************************************
     * The calling script (0.5): a cue list's lyrics or script, with cues
     * placed on the lines where the stage manager calls them. Each cue list
     * has a script of its own (a main list and a band list each call from
     * theirs); @a listId invalid is the production's main list's.
     ************************************************************************/
public:
    enum class ScriptMark { Go, Standby };
    /** The calling script of cue list @a listId of production
     *  @a productionId (invalid: its main list), its anchors only those of
     *  cues that are still there (a deleted cue leaves no marker; undo
     *  brings it back). Empty: no script, or no such list. */
    ShowTree::CallingScript callingScript(quint32 productionId, quint32 listId = 0xFFFFFFFF) const;
    /** The cue lists of the production a script can go with, main list
     *  first, then the others in their order (not the Looks section or
     *  sub-cues). */
    QList<quint32> scriptLists(quint32 productionId) const;
    /** Set the script's text (and title), one undo step "Calling script".
     *  Line ends are made '\n'. Cues placed after the changed place move
     *  with their words (text put in right where a cue is called moves it
     *  along too); those inside it go to its start. */
    bool setScriptText(quint32 productionId, const QString &text, const QString &title = QString(),
                       quint32 listId = 0xFFFFFFFF);
    /** The text as typed in the view, with where its cues are now
     *  (@a anchors: offsets in @a text, kept on their words edit by edit
     *  while it was typed). A cue placed on the script but not in
     *  @a anchors moves as setScriptText() moves it. One undo step
     *  "Calling script". */
    bool setScriptTextWithAnchors(quint32 productionId, const QString &text,
                                  const QList<ShowTree::ScriptAnchor> &anchors, quint32 listId = 0xFFFFFFFF);
    /** Where cues placed on text @a before are once it reads @a after (one
     *  edit, typed or saved): before the changed place a cue stays; after
     *  it -- or right where text was only put in -- it moves with its
     *  words; inside what was replaced, to its start. The view keeps cues
     *  on their words by it as the text is typed. */
    static QList<ShowTree::ScriptAnchor> anchorsAfterEdit(const QList<ShowTree::ScriptAnchor> &anchors,
                                                          const QString &before, const QString &after);
    /** Read a plain text or Markdown file as the script (UTF-8). */
    bool importScript(quint32 productionId, const QString &path, QString *error = nullptr,
                      quint32 listId = 0xFFFFFFFF);
    /** Call cue @a cueId's GO (or standby) at character @a offset of the
     *  script; moves it if it was already placed. Refused for a cue not in
     *  the production, or an offset outside the text. One undo step. */
    bool anchorCue(quint32 productionId, quint32 cueId, int offset, ScriptMark mark = ScriptMark::Go,
                   quint32 listId = 0xFFFFFFFF);
    /** Take the cue's marker off (one mark, or both when @a both). */
    bool unanchorCue(quint32 productionId, quint32 cueId, ScriptMark mark, bool both = false,
                     quint32 listId = 0xFFFFFFFF);
    /** No script. One undo step. */
    bool clearScript(quint32 productionId, quint32 listId = 0xFFFFFFFF);

    /* Cues from the script (0.4.9, board Q237): the script's stage
       directions -- its SCENE: and LIGHTING: lines -- proposed as cues,
       previewed, then made in one undo step, each called on its line. */

    /** A stage direction: a line that begins SCENE:, LIGHTING:, LIGHTS: or
     *  LIGHT: (any case; spaces before the colon, and the zero-width spaces
     *  a Google Docs export leaves, allowed). */
    struct ScriptDirection
    {
        int line = -1;                  //!< the line, from 0
        int offset = -1;                //!< where its GO is called: the keyword's first letter
        QString kind;                   //!< "SCENE", "LIGHTING", upper case
        QString text;                   //!< what follows the colon, spaces tidied
    };
    /** The script's stage directions, top to bottom (one with nothing
     *  after its colon is no direction). */
    static QList<ScriptDirection> scriptDirections(const QString &text);
    /** A line that may be a song's title: a Markdown "#" line, or one in
     *  capitals (two letters or more, no lower case, no colon). Its text
     *  without the "#"s, else empty. */
    static QString scriptTitleLine(const QString &line);
    /** The cue name a direction suggests: its first phrase (up to a comma,
     *  a full stop, a bracket, a dash...), at most 32 characters, cut at a
     *  word. */
    static QString scriptCueName(const QString &direction);

    /** A cue proposed for a stage direction. */
    struct ScriptCue
    {
        ScriptDirection direction;
        QString number;                 //!< the number it gets; empty: none (skipped, left out)
        QString name;                   //!< scriptCueName()
        QString song;                   //!< its song section's key ("1"); empty: no scheme
        QString songTitle;              //!< the song as the list or the script names it
        bool newSong = false;           //!< the list has no name for the song: the script's title names it
        quint32 cuedBy = 0xFFFFFFFF;    //!< the line already has a cue's GO: that cue (skipped)
        QString cuedAs;                 //!< "1.0.2 Ahhs"
        bool leftOut = false;           //!< unticked
        bool noRoom = false;            //!< no number fits between the cues around it
        bool made() const { return !number.isEmpty(); }
    };
    /** The cues list @a listId's script (a cue list of production
     *  @a productionId) proposes for it, one per stage direction, top to
     *  bottom. Lines in @a leaveOut (unticked) and lines whose words
     *  already have a cue's GO get no number. Numbered to the production's
     *  scheme: under {S}.{P}.{II} each goes in its song -- the one the
     *  script is in at that line: a line that is a song section's name or
     *  title, a title line followed by a LIGHTING: line (a song the list
     *  has no name for: the next number), or a cue already called on an
     *  earlier line -- after the cue called before it in that song, else
     *  in front of the first called after it, else after the song's last
     *  cue, by D23's rule (numberInSection()). A cue not on the script yet
     *  is taken to come right after the one before it in number order, so
     *  a new cue goes after it too. Without a scheme, after the cue called
     *  before it, else at the end. Changes nothing. */
    QList<ScriptCue> proposeScriptCues(quint32 productionId, quint32 listId,
                                       const QSet<int> &leaveOut = QSet<int>()) const;
    /** Make them: the proposed cues with a number, in list @a listId, each
     *  with the direction as its note and its GO called at the start of its
     *  line; a song the list has no name for named from the script. One
     *  undo step, "Cues from the script". The new cues' ids, script order
     *  (empty: nothing made, @a message says why; else what was made and
     *  what was skipped). */
    QList<quint32> makeScriptCues(quint32 productionId, quint32 listId, const QSet<int> &leaveOut = QSet<int>(),
                                  QString *message = nullptr);

    /** The cues of list @a listId in the order it plays: list indexes, one
     *  per chaser step (the identity without a running order). */
    QList<int> playOrderOf(quint32 listId, QList<bool> *skipped = nullptr) const;
    /** Merge lists into one… (ShowTree::mergeLists): one undo step. False
     *  (@a why): nothing merged. */
    bool mergeLists(quint32 productionId, const QList<quint32> &listIds, ShowTree::MergeReport *report = nullptr,
                    QString *why = nullptr);
public:
    quint32 addLayer(quint32 cueId, const ShowTree::Target &target, const QString &name = QString());
    bool removeLayer(quint32 cueId, quint32 layerId);
    bool setLayerLook(quint32 cueId, quint32 layerId, const ShowTree::Look &look);
    bool setCueLook(quint32 cueId, const ShowTree::Look &look);
    /** Set a look on the cue's own layer for @a target -- made one first if
     *  the layer is only carried in (tracked, included): one undo step. */
    bool setTargetLook(quint32 cueId, const ShowTree::Target &target, const ShowTree::Look &look);
    bool setLayerRelease(quint32 cueId, quint32 layerId, bool release);
    /** Give a layer another target (groups and fixtures): one undo step.
     *  The layer stays the same layer -- a layer it carried on from (tracked,
     *  included) keeps giving it its values, and the same layer set again in
     *  the following cues it tracks into is changed with it, so nothing
     *  lights the old target beside the new one. */
    bool setLayerTarget(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                        const QString &label = QString());
    /** Add groups / fixtures to a layer's target (dropped onto it). */
    bool addToLayer(quint32 cueId, quint32 layerId, const QList<quint32> &groups,
                    const QList<quint32> &fixtures, const QList<quint32> &sets = QList<quint32>());
    /** Take a group (or a fixture) out of a layer's target; never its last. */
    bool removeGroupFromLayer(quint32 cueId, quint32 layerId, quint32 groupId);
    bool removeFixtureFromLayer(quint32 cueId, quint32 layerId, quint32 fixtureId);
    bool setListMode(quint32 listId, ShowTree::ListMode mode);
    bool setBaseCue(quint32 listId, quint32 cueId);
    bool setCueMode(quint32 cueId, ShowTree::CueMode mode);
    /** Skip cues (Cue::skip), or put them back: GO, auto-follow and Back
     *  pass over a skipped cue, and it tracks as if it weren't in the list;
     *  a jump to it still plays it. Cues of a Looks section are left
     *  alone. One undo step for them all ("Skip cue" / "Unskip cue");
     *  false when none changed. */
    bool setCuesSkipped(const QList<quint32> &cueIds, bool skip);
    bool isCueSkipped(quint32 cueId) const;
    /** The text colour of cues (Cue::colour: "#rrggbb", "" none -- they
     *  take their list's again) or of a cue list (CueList::colour): how
     *  they read in the tree, the Run tab and the VC, nothing more. One
     *  undo step ("Cue colour" / "Cue list colour"); false when none
     *  changed. */
    bool setCuesColour(const QList<quint32> &cueIds, const QString &colour);
    bool setListColour(quint32 listId, const QString &colour);
    /** The colour cue @a cueId's text is shown in: its own, else its
     *  list's -- a sub-cue's, else its cue's -- ("" none: the theme's). */
    QString cueColour(quint32 cueId) const;
    QString listColour(quint32 listId) const;

    /** Automatic move-in-black per cue list and per cue (Q38). The show's
     *  setting (ProgrammerController::isAutoMoveInBlack) is the default; a
     *  list may say On or Off whatever the show says (CueList::moveInBlack,
     *  a sub-cue list: its cue's list's), and a cue may say "Don't move in
     *  black into this cue" (Cue::noMoveInBlack), which wins. Lead time
     *  stays the show's. Each set is one undo step ("Move in black: On" /
     *  "Don't move in black into cue"); false when nothing changed (a
     *  Looks section has neither). */
    bool setListMoveInBlack(quint32 listId, ShowTree::MoveInBlack mode);
    ShowTree::MoveInBlack listMoveInBlack(quint32 listId) const;
    bool setCuesNoMoveInBlack(const QList<quint32> &cueIds, bool no);
    bool isCueNoMoveInBlack(quint32 cueId) const;

    /** Blocking (docs/design/BLOCKING.md, Q211): set cues @a cueIds to
     *  blocking set @a set (0: Default; invalid: track the cue before's).
     *  One undo step; false when none changed (hits have no blocking). */
    bool setCuesBlocking(const QList<quint32> &cueIds, quint32 set);
    /** The cue's own blocking (invalid: it tracks). */
    quint32 cueOwnBlocking(quint32 cueId) const;
    /** The blocking cue @a cueId plays with: its own, else the nearest cue
     *  before it in its list that has one (skipped cues passed over), else
     *  for a sub-cue its cue's, else Default (0). Invalid for a hit or an
     *  unknown cue. */
    quint32 cueBlocking(quint32 cueId) const;
    /** Whether cue @a cueId plays with another blocking than the cue
     *  before it (the tree's flag). */
    bool cueChangesBlocking(quint32 cueId) const;
    /** cueBlocking() of every cue of @a list, in one pass (the bake). */
    QVector<quint32> listBlockings(const ShowTree::CueList &list) const;

    /************************************************************************
     * Target moves (docs/design/BLOCKING.md, "Moves in a cue"): what a cue's
     * blocking does to each target, read and edited one target at a time.
     * Stored in the blocking sets as ever, so a show plays as it did.
     ************************************************************************/
    struct TargetMove
    {
        quint32 target = 0xFFFFFFFF;
        bool own = true;                //!< this cue moves it; else it tracks in
        quint32 fromCue = 0xFFFFFFFF;   //!< the cue that moved it (own: this one)
        int cues = 0;                   //!< tracked: the nth cue since fromCue
        quint32 startCue = 0xFFFFFFFF;  //!< own: the cue that put it where it starts (invalid: its home)
        bool home = false;              //!< own only: back to where Default has it
        bool offStage = false;
        bool held = false;              //!< a prop in someone's hand
        quint32 blocking = 0;           //!< read where it is in this set
    };
    /** Cue @a cueId's moves: its own first, then what tracks in. */
    QList<TargetMove> cueTargetMoves(quint32 cueId) const;
    /** What tracks into cue @a cueId: the set of the cue before it. */
    quint32 blockingBefore(quint32 cueId) const;
    /** The same for the cue at @a index of @a list, whose listBlockings() are
     *  @a blockings: for a walk of the whole list. */
    quint32 blockingBefore(const ShowTree::CueList &list, int index, const QVector<quint32> &blockings) const;
    /** The cues, in show order, that a move of target @a targetId recorded
     *  in cue @a cueId changes: the cue, its sub-cues and the cues after it,
     *  up to one that moves that target itself or is set to Default. An
     *  invalid target: up to the first cue set to Default. */
    QList<quint32> targetMoveReach(quint32 cueId, quint32 targetId = 0xFFFFFFFF) const;
    /** ... in words, for the cues moving any of @a targets (none: any
     *  target) changes: "changes 16 cues, 1.1.2 to 6.0.1". */
    QString targetMoveReachText(quint32 cueId, const QList<quint32> &targets = {}) const;
    /** "1.1.2 Solo Start", wherever the cue is; empty when there is none. */
    QString cueTitle(quint32 cueId) const;
    /** Record where targets stand from cue @a cueId on (StageTarget::Blocked
     *  against Default; an empty one is home). Cues before it, and cues after
     *  one that moves the target itself, play as they did: a blocking set
     *  they share is copied for this cue first. One undo step; false when
     *  nothing changes. */
    bool recordTargetMoves(quint32 cueId, const QHash<quint32, StageTarget::Blocked> &states,
                           const QString &label = QString());
    /** Cue @a cueId's move of target @a targetId to @a at (world metres):
     *  what recordTargetMoves() takes. It keeps its height over whatever it
     *  then stands on, and is on stage and in nobody's hand. */
    StageTarget::Blocked targetStateAt(quint32 cueId, quint32 targetId, const QVector3D &at) const;
    /** Target @a targetId goes to @a at from cue @a cueId on: one step. */
    bool moveTargetTo(quint32 cueId, quint32 targetId, const QVector3D &at);
    /** Target @a targetId's home goes to @a at, for every cue that leaves it
     *  there, as a drag on the plot does (StageTarget::moveHome()): one step. */
    bool moveTargetHome(quint32 targetId, const QVector3D &at);
    /** ... goes off stage, until a cue moves it back on. */
    bool sendTargetOffStage(quint32 cueId, quint32 targetId);
    /** A move in the words the command line takes it in: "Target Announcer
     *  to DSC" (StagePoints::placeText()), "... to home", "... to off stage",
     *  "Target Cane to Bob's hand". */
    QString targetMoveText(quint32 targetId, const StageTarget::Blocked &state) const;
    /** ... where it is then: "DSC". */
    QString targetPlaceText(quint32 targetId, const StageTarget::Blocked &state) const;
    /** The cues that make @a moves, (target, blocking set), in show order:
     *  "Announcer in 1.1.2". */
    QStringList cuesMoving(const QList<QPair<quint32, quint32>> &moves) const;
    /** Targets @a ids go home in cue @a cueId, and stay there. */
    bool sendTargetsHome(quint32 cueId, const QList<quint32> &ids);
    /** Cue @a cueId no longer moves targets @a ids: they track in again. */
    bool deleteTargetMoves(quint32 cueId, const QList<quint32> &ids);
    /** Record Moves in Cue: while on, a drag of a target on the plot (and the
     *  stick on an Aim look, in Design) is recorded in the cue in edit; off,
     *  it moves the target's home. On only by asking, in Design with a cue in
     *  edit; it ends with that cue (another picked, deleted) and with Design.
     *  Never saved. False when it can't be turned on. */
    bool setRecordingMoves(bool on);
    bool isRecordingMoves() const { return m_movesCue != 0xFFFFFFFF; }
    /** The cue moves are recorded in, else invalid. */
    quint32 movesCue() const { return m_movesCue; }
    /** What target @a t's override in set @a set says beyond Default,
     *  nothing (empty) when it stands where Default has it. */
    static StageTarget::Blocked targetState(const StageTarget *t, quint32 set);
    static bool sameTargetState(const StageTarget::Blocked &a, const StageTarget::Blocked &b);
    /** Where target @a targetId stands @a fraction (0 to 1) of the way from
     *  where it comes from (the cue before, or home) to where cue @a cueId
     *  has it: what recordTargetMoves() stores. Its place, line and size go
     *  part way; who holds it, and off stage, are the cue's from the first
     *  step on. */
    StageTarget::Blocked targetMoveAt(quint32 cueId, quint32 targetId, qreal fraction) const;
    /** Show target @a targetId part way (targetMoveAt()) in the preview of
     *  cue @a cueId: the plot, the rig view and every light aimed at it
     *  follow; nothing in the show changes. 1 lets go of it. Design only,
     *  for a move of the cue in preview; false for anything else. It ends
     *  with another cue, with the preview or Design, when a run takes the
     *  stage, and when that target is moved or its move recorded. */
    bool setPreviewTargetMove(quint32 cueId, quint32 targetId, qreal fraction);
    /** ... or stand it at @a state (a drag of its track's end), until
     *  recordTargetMoves() stores one or clearPreviewTargetMoves(). */
    bool setPreviewTargetState(quint32 cueId, quint32 targetId, const StageTarget::Blocked &state);
    /** How far target @a targetId goes in cue @a cueId's preview; 1 as recorded. */
    qreal previewTargetMove(quint32 cueId, quint32 targetId) const;
    void clearPreviewTargetMoves();
    /** Cue @a cueId's layers, in order, with a look aimed at target @a targetId
     *  (in the layer, or in one of its child layers). */
    QList<quint32> layersAimedAt(quint32 cueId, quint32 targetId) const;
    /** The targets layer @a layerId of cue @a cueId (and its child layers) aims at. */
    QSet<quint32> targetsAimedAt(quint32 cueId, quint32 layerId) const;
    /** ... and those a follow spot in it is on (none without one). */
    QSet<quint32> targetsFollowedBy(quint32 cueId, quint32 layerId) const;
    /** The names of cue @a cueId's layers whose lights go where target
     *  @a targetId does, or where a prop in its hand does. Empty: a move of
     *  it changes the stage and no light. */
    QStringList targetFollowers(quint32 cueId, quint32 targetId) const;

    /** "Cue N at 00:01:23:10": @a ms (-1: none) is the incoming timecode
     *  at which a list that follows timecode goes to the cue
     *  (Cue::timecode, TimecodeCues). One undo step; false when nothing
     *  changes (no such cue, a Looks section or sub-cue, the same time). */
    bool setCueTimecode(quint32 cueId, qint32 ms);
    /** Rehearse a list: when cue @a cueId's GO is due, @a ms after the
     *  list's first called GO (Cue::calledAt; -1: not called). One undo
     *  step; false when nothing changes (no such cue, a Looks section or
     *  sub-cue, the same time). */
    bool setCueCalledAt(quint32 cueId, qint32 ms);
    /** List @a listId's whole calling reference at once (a run kept from
     *  Rehearsal mode): each cue in @a times gets its time, every other
     *  cue of the list none. One undo step, named @a what (empty: "Keep
     *  calling times"); false when nothing changes. */
    bool setListCalledAt(quint32 listId, const QHash<quint32, qint32> &times, const QString &what = QString());
    /** Whether list @a listId follows timecode (CueList::followTimecode).
     *  Switched on in Operate -- or touched, already on -- it arms the
     *  list's timecode link for Show only (listTimecodeArm()). */
    bool setListFollowTimecode(quint32 listId, bool follow);
    /** Where list @a listId's timecode comes from (CueList::timecodeClock):
     *  the incoming timecode, or the Show timeline's playhead
     *  (TimelineCues). One undo step; false when nothing changes. */
    bool setListTimecodeClock(quint32 listId, ShowTree::TimecodeClock clock);
    /** What cue @a cueId does to the Show timeline as it goes on
     *  (Cue::timelineAction): Play Show @a show (invalid: the one playing,
     *  else the only one) from @a at, Stop it, or Jump to @a at. None
     *  clears it. One undo step; false when nothing changes (no such cue,
     *  a hit or a sub-cue, the same). */
    bool setCueTimelineAction(quint32 cueId, ShowTree::TimelineAction action,
                              quint32 show = 0xFFFFFFFF, const QString &at = QString());
    /** Show only (R7-7): the stamp list @a listId's timecode link was armed
     *  with (Follow timecode switched on in Operate), or 0: loaded with
     *  the show, switched on in Design, or never. The GOs timecode takes on
     *  it (TimecodeCues) are stamped with it; All Off leaves it old. */
    quint32 listTimecodeArm(quint32 listId) const { return m_tcArm.value(listId, 0); }

    /************************************************************************
     * Timecode anchors (Q198, engine/src/showtreetimecode.cpp)
     *
     * A song section has a start on the timecode and its cues count from
     * it; any cue can be an anchor the cues after it in its section count
     * from. Cue::timecode stays the resolved time, so the runtime is
     * unchanged. A new time set on a cue (setCueTimecode()) counts from its
     * section when the section has a start; an older show's absolute times
     * stay until convertToSectionTimes().
     *
     * For views (the timeline): timecodeAnchors() and Section::start
     * (sections()), re-read on timecodeAnchorsChanged().
     ************************************************************************/
public:
    /** List @a listId's section starts and anchor cues, in list order. */
    QList<ShowTree::TimecodeAnchor> timecodeAnchors(quint32 listId) const;
    /** Where @a section of list @a listId starts on the timecode (ms; -1: none). */
    qint32 sectionStart(quint32 listId, const ShowTree::Section &section) const;
    /** @a section starts at @a ms (-1: none): its cues timed from it follow;
     *  with @a laterFollow every later section and cue moves by as much.
     *  One undo step. */
    bool setSectionStart(quint32 listId, const ShowTree::Section &section, qint32 ms, bool laterFollow = false);
    /** Several sections' starts (section index in sections(), ms) as one undo
     *  step named @a label -- the Logic marker import. A section getting its
     *  first start keeps its cues where they are, counting from it now. */
    bool setSectionStarts(quint32 listId, const QList<QPair<int, qint32>> &starts, const QString &label);
    /** Cue @a cueId an anchor or not: every cue stays where it is. One undo step. */
    bool setCueTimecodeAnchor(quint32 cueId, bool anchor);
    bool isCueTimecodeAnchor(quint32 cueId) const;
    /** How many cues of list @a listId have absolute times a section could hold. */
    int absoluteTimedCues(quint32 listId) const;
    /** Convert to section times (offered, not forced): one undo step. */
    bool convertToSectionTimes(quint32 listId, int *converted = nullptr);
    /** Ripple: insert (@a deltaMs > 0) or remove time at cue @a cueId -- it
     *  and everything after move. One undo step. */
    bool rippleTimecode(quint32 cueId, qint32 deltaMs);
    /** Stretch @a section to @a lengthMs: its cues spread in proportion,
     *  everything after moves. One undo step; @a why when it can't. */
    bool stretchSection(quint32 listId, const ShowTree::Section &section, qint32 lengthMs, QString *why = nullptr);
    /** What cue @a cueId's time counts from ("Chorus 2", "cue 3.4") and
     *  where that is; false for a time of its own. */
    bool cueTimecodeBase(quint32 cueId, QString *from, qint32 *baseMs = nullptr) const;
signals:
    /** List @a listId's section starts or anchors changed (moved, added,
     *  removed, or the cues that follow them). */
    void timecodeAnchorsChanged(quint32 listId);
private:
    void checkTimecodeAnchors();
    static void resolveAllTimecodes(QList<ShowTree::Production> &ps);
    QHash<quint32, QList<ShowTree::TimecodeAnchor>> m_anchors;
public:
    /** A focus-call cue (docs/design/FOCUS_REFINE_DESIGN.md section 7): GO arms the
     *  show's focus calls, the controller's Start begins them. One undo
     *  step; false when nothing changed (a Looks section has none). */
    bool setCuesFocusCall(const QList<quint32> &cueIds, bool on);
    bool isCueFocusCall(quint32 cueId) const;
    /** "Needs work" (Q192): a mark for later work, set from the stage
     *  (walking the show with the pad) or the cue page. One undo step;
     *  false when nothing changed. */
    bool setCuesNeedsWork(const QList<quint32> &cueIds, bool on);
    bool isCueNeedsWork(quint32 cueId) const;
    /** The curve cues @a cueIds' fades follow, in and out (FadeShape::Shape;
     *  Linear: straight, the default). One undo step. */
    bool setCuesFadeShape(const QList<quint32> &cueIds, int shape);
    /** Fast (Q328): no double-GO guard after the cue, so the next GO is
     *  never held (ShowControl::run(), rule 1). A main list's cues only.
     *  One undo step; false when nothing changed. */
    bool setCuesFast(const QList<quint32> &cueIds, bool on);
    bool isCueFast(quint32 cueId) const;
    /** Link and Loop (Cue::link, Cue::loop): after cue @a cueId, cue @a to --
     *  every time (@a loop Cue::LoopNone), or the cues from @a to to it
     *  @a loop times in all, or until GO (Cue::LoopUntilGo). @a to invalid:
     *  neither, the next cue. One undo step; false when nothing changed or
     *  it can't be, @a why saying why (only a main cue, to another cue of
     *  its list, a loop to one before it). */
    bool setCueLink(quint32 cueId, quint32 to, int loop, QString *why = nullptr);
    /** Where a loop ending at cue @a cueId would start: the first of the cues
     *  that run on into it by themselves (Auto-follow), one after the other.
     *  Invalid: the cue before it waits for GO, or there is none. */
    quint32 loopStartFor(quint32 cueId) const;
    /** What the row says: "\u2192 12", "\u21ba from 1 \u00d73", "\u21ba from 1
     *  until GO"; empty: neither. */
    QString cueLinkText(quint32 cueId) const;
    /** The cues of the loop ending at @a cueId, when it runs until GO, that
     *  wait for GO themselves: it stops there, and that GO leaves it. */
    QList<quint32> loopCuesOnGo(quint32 cueId) const;
    /** Board Q402: "Spotter may resume" on cues @a cueIds (Cue::
     *  spotterResume): a Burst hazard they fire may fire again on a fresh
     *  press of Hazard hold after a let-go mid-cue. One undo step; false
     *  when nothing changed. Not on a look. */
    bool setCuesSpotterResume(const QList<quint32> &cueIds, bool on);
    bool isCueSpotterResume(quint32 cueId) const;
    /** Crew calls (docs/design/CREW_CALLS.md): set station @a station's
     *  call on cue @a cueId to @a standby / @a go (both empty: removed).
     *  One per station; a new one goes after the others. One undo step;
     *  false when nothing changed, and on a look. */
    bool setCueCall(quint32 cueId, quint32 station, const QString &standby, const QString &go);
    /** Cue @a cueId's whole list of calls at once (the Calls… dialog's OK):
     *  one undo step; a station twice keeps the first. */
    bool setCueCalls(quint32 cueId, const QList<ShowTree::CrewCall> &calls);
    QList<ShowTree::CrewCall> cueCalls(quint32 cueId) const;
    /** Board Q404 B: the Burst limit of cues @a cueIds, ms (0.1 s to
     *  10 min). One undo step; false when nothing changed. Not on a look. */
    bool setCuesBurstLimit(const QList<quint32> &cueIds, uint ms);
    /** A cue's Burst limit, ms (the default for none) */
    uint cueBurstLimit(quint32 cueId) const;
    /** The cues marked Needs work, in tree order. */
    QList<quint32> needsWorkCues() const;
    /** The show's own setting, read from Doc's programmer (false: none). */
    bool showMoveInBlack() const;
    /** Whether heads move in black into cue @a cueId: the cue's flag, else
     *  its list's setting, else @a showDefault (ShowTree::effectiveMoveInBlack). */
    bool moveInBlackInto(quint32 cueId, bool showDefault) const;
    bool moveInBlackInto(quint32 cueId) const { return moveInBlackInto(cueId, showMoveInBlack()); }
    /** The list's setting as it plays: its own, else @a showDefault. */
    bool listMovesInBlack(quint32 listId, bool showDefault) const;
    /** Any list or cue that says other than the show (for the MIB button's
     *  tooltip); @a lists / @a cues: how many of each. */
    bool hasMoveInBlackOverrides(int *lists = nullptr, int *cues = nullptr) const;
    /** Any cue list set to On: the planner has to look ahead even while
     *  the show's setting is off. */
    bool anyListMoveInBlackOn() const;
    /** For the planner (MarkPlanner): whether to move in black into what
     *  fires next -- step @a step of chaser @a chaserId (a running list),
     *  else function @a functionId (a Show's next item: a cue's collection
     *  or a list's chaser). Not a tree cue or list: @a showDefault. */
    bool moveInBlackForNext(quint32 chaserId, int step, quint32 functionId, bool showDefault) const;

    /** Layers of the cue on fixtures in common: the lower wins what both
     *  set (false, the tree's rule), or they mix as a chaser's collection
     *  does (true, how an import keeps them). One undo step. */
    bool setCueMixOverlap(quint32 cueId, bool mix);

    /** Release (or carry) the layer on @a target in cue @a cueId -- made the
     *  cue's own first if it is only carried in: one undo step. */
    bool setTargetRelease(quint32 cueId, const ShowTree::Target &target, bool release);

    /** Untrack From This Cue (Q222): the layer on @a target carried into
     *  cue @a cueId (the grey row) never reaches it -- Release is set on the
     *  cue it is carried from (the nearest played cue before it), so that
     *  cue still plays it and this cue and the ones after start without it.
     *  The plan says whether it can, why not, and which cue gets the
     *  Release. Release After This Cue is setTargetRelease on @a cueId. */
    struct UntrackPlan
    {
        bool ok = false;
        QString why;                        //!< not ok: the reason, one line
        quint32 carrier = 0xFFFFFFFF;       //!< the cue that gets the Release
    };
    UntrackPlan untrackPlan(quint32 cueId, const ShowTree::Target &target) const;
    /** Untrack the layers (cue, target) -- one undo step for all of them.
     *  False (@a why: the first refusal) when none could be untracked. */
    bool untrackLayers(const QList<QPair<quint32, ShowTree::Target>> &layers, QString *why = nullptr);
    bool untrackLayer(quint32 cueId, const ShowTree::Target &target, QString *why = nullptr)
    {
        return untrackLayers({ qMakePair(cueId, target) }, why);
    }

    /** How long a layer carried into a cue has been tracking (Q222), from
     *  what the list resolves to (nothing per frame: the tree passes the
     *  resolution it already built). */
    struct TrackSpan
    {
        quint32 setIn = 0xFFFFFFFF;         //!< the cue that last set it
        int cues = 0;                       //!< cues since then, this one counted (0: not tracked)
        quint32 endsAfter = 0xFFFFFFFF;     //!< a later cue that releases it, else invalid
    };
    /** @a resolved: the resolution of @a cueId's list (empty: resolved here). */
    TrackSpan trackSpan(quint32 cueId, const ShowTree::Target &target,
                        const QList<ShowTree::ResolvedCue> &resolved = QList<ShowTree::ResolvedCue>()) const;

    /** What Bring Into This Cue / Start Here Instead would do with the
     *  layer on @a target carried into cue @a cueId (the grey row): whether
     *  it can, why not, and what it takes (docs/features/show-tree.md,
     *  "Bring a tracked layer into this cue"). */
    struct TrackOp
    {
        bool ok = false;
        QString why;                        //!< not ok: the reason, one line
        /** Start Here: the cue that sets the layer now (the original) and
         *  every cue from it up to this one, which no longer have the
         *  layer, in list order (this cue not among them). */
        quint32 from = 0xFFFFFFFF;
        QList<quint32> lose;
        /** What the cue will hold (the carried values, one look per row),
         *  and where it goes among the cue's own layers. */
        ShowTree::Layer layer;
        bool front = true;
        /** Bring Into on a child layer whose parent the cue doesn't hold:
         *  @a parentLayer comes in too (at @a parentFront), @a layer right
         *  after it, in the same step. */
        bool withParent = false;
        ShowTree::Layer parentLayer;
        bool parentFront = true;
        /** The layers each cue in @a lose has on the target, to take out. */
        QList<int> range;                   //!< list indexes (internal)
    };
    TrackOp bringIntoPlan(quint32 cueId, const ShowTree::Target &target) const;
    TrackOp startHerePlan(quint32 cueId, const ShowTree::Target &target) const;
    /** Bring Into This Cue: the cue now holds the layer with exactly the
     *  values it carried in, so every cue plays as before and the cues
     *  that tracked it track from here. One undo step; false (@a why):
     *  refused, nothing changed. */
    bool bringIntoCue(quint32 cueId, const ShowTree::Target &target, QString *why = nullptr);
    /** Start Here Instead: the cue that sets the layer and the cues
     *  between it and this one no longer have it; this cue sets it with
     *  the carried values and the later cues track from here. One undo
     *  step; @a lost (if given) the cues that lost it. */
    bool startLayerHere(quint32 cueId, const ShowTree::Target &target, QString *why = nullptr,
                        QList<quint32> *lost = nullptr);

    /** Includes (D8): add one at the end, take one out, or move one to
     *  @a toIndex in the cue's include order (later wins). An include that
     *  would loop is refused (ShowTree::canInclude); @a why says why. */
    bool addInclude(quint32 cueId, quint32 includedId, QString *why = nullptr);
    bool removeInclude(quint32 cueId, quint32 includedId);
    bool moveInclude(quint32 cueId, quint32 includedId, int toIndex);

    /** A new cue numbered @a number (D23 is not asked: the number is
     *  given), put in number order. Invalid when the number is taken. In a
     *  new song, its empty first cue takes the number (emptySongCue()). */
    quint32 addCueNumbered(quint32 listId, const QString &number, const QString &name);
    /** Of cues @a cueIds, those to copy: a hit or a sub-cue whose cue is
     *  among them isn't copied as a cue of its own: it comes along (a run picked in the
     *  tree with one of them open picks those rows too). */
    QList<quint32> cuesToCopy(const QList<quint32> &cueIds) const;
    /** A copy of cue @a cueId after it (its own layers, looks, mode,
     *  includes and fades; never the base), numbered per D23. As every copy
     *  of a cue: with its sub-cues and its hits, and not its timecode, what
     *  it does to the Timeline or its link, which are the original's. Songs off
     *  (songPlaces()): a song's hit is copied as a hit of its list, and
     *  @a songHit says so. */
    quint32 duplicateCue(quint32 cueId, bool *songHit = nullptr);
    /** Paste copies of cues @a cueIds (any list, in the order given) as a
     *  run right after (@a after false: before) cue @a anchorCueId, numbered
     *  for that place as @a how says (@a done: what that did to the
     *  numbers): their own layers (the same
     *  targets, so they track as any cue's own), looks, mode, timing, note,
     *  name and overlap; includes only within the same list; never the
     *  base flag. One undo step. The new cue ids (empty: nothing pasted).
     *  Songs off (songPlaces()): a song's hit is pasted as a hit of its
     *  list, counted in @a songHits. */
    QList<quint32> pasteCues(const QList<quint32> &cueIds, quint32 anchorCueId, int *songHits = nullptr,
                             bool after = true, InsertNumbers how = PointNumbers, Insertion *done = nullptr);
    /** Copies of cues @a cueIds, as pasteCues() makes them, at the end of
     *  song @a song of list @a listId, numbered in that song; of the list
     *  when @a song is none (first < 0). The new cue ids. */
    QList<quint32> copyCuesInto(const QList<quint32> &cueIds, quint32 listId,
                                const ShowTree::Section &song = ShowTree::Section());
    /** Paste copies of layers (cue, layer pairs) into cue @a toCueId: one
     *  undo step. A layer on a target the cue already has sets its looks
     *  there instead (one layer per target). A child keeps its parent when
     *  the parent comes too, or the cue has a layer on the parent's target.
     *  The layers pasted (or set). */
    QList<quint32> pasteLayers(const QList<QPair<quint32, quint32>> &layers, quint32 toCueId,
                               quint32 afterLayerId = 0xFFFFFFFF);
    /************************************************************************
     * One thing onto another (typed `copy … to …`, `replace … with …`). Each
     * is one undo step and never asks: what would be written over is asked
     * about by who calls it (ShowTreeCommand, for the line and the menus).
     ************************************************************************/
    /** A copy of cue @a cueId (as duplicateCue()) as cue @a number of list
     *  @a listId, in number order. Invalid: the number is taken, or a hit. */
    quint32 copyCueToNumber(quint32 cueId, quint32 listId, const QString &number);
    /** What cue @a cueId puts on stage and its times, in place of what cues
     *  @a toCueIds have: layers, cue looks, includes (of the same list),
     *  mode, fades, hold, blocking and how its hazards may fire. Each keeps
     *  its number, name, note and colour, and what calls it (link, timecode,
     *  crew calls, timeline). The sub-cues of cue @a cueId take the place of
     *  its own, when there are any; its hits come too (putAlong()). A hit onto a hit:
     *  the same, with its hold and whether it overrides; where it lives and
     *  its button stay. */
    bool copyCueOnto(quint32 cueId, const QList<quint32> &toCueIds);
    /** The hits at cue @a toCueId that a copy of cue @a cueId onto it writes
     *  over: those that read as one of its own. @a subs: at their sub-cues too. */
    QList<quint32> hitsTaken(quint32 cueId, quint32 toCueId, bool subs = true) const;
    /** ... for song @a song of list @a listId onto song @a over of list
     *  @a toListId (copySong()); both songs empty: the whole lists. */
    QList<quint32> hitsTaken(quint32 listId, const ShowTree::Section &song, quint32 toListId,
                             const ShowTree::Section &over) const;
    /** The layer of cue @a toCueId that a copy of layer @a layerId of cue
     *  @a cueId takes the place of: the one on the same groups, under the
     *  layer on the same parent's groups. Invalid: none. */
    quint32 layerInPlaceOf(quint32 cueId, quint32 layerId, quint32 toCueId) const;
    /** Copies of layers @a layerIds of cue @a cueId, with their child
     *  layers, in each of cues @a toCueIds: in the place of
     *  layerInPlaceOf() and what was under it, else at the end. The layers
     *  there (empty: nothing copied); @a copiedAs: each layer and its copy
     *  (in the last cue). */
    QList<quint32> copyLayersOnto(quint32 cueId, const QList<quint32> &layerIds, const QList<quint32> &toCueIds,
                                  QHash<quint32, quint32> *copiedAs = nullptr);
    /** Looks of layer @a layerId of cue @a cueId (invalid: the cue's own
     *  looks) -- those of @a keys (KeyEffectPrefix: every effect), or all of
     *  them when empty -- set on the same layer of each of cues @a toCueIds,
     *  or on its layers on @a targets when given; a layer a cue doesn't have
     *  is made. What else those layers set stays, unless @a keys is empty. */
    bool copyLooksOnto(quint32 cueId, quint32 layerId, const QStringList &keys, const QList<quint32> &toCueIds,
                       const QList<ShowTree::Target> &targets = QList<ShowTree::Target>());
    /** The times of cue @a cueId -- both fades and their curve, its hold (a
     *  sub-cue: how it goes on) -- on cues @a toCueIds, and nothing else. */
    bool copyTimesOnto(quint32 cueId, const QList<quint32> &toCueIds);
    /** Song @a song of list @a listId copied to list @a toListId: every cue
     *  with its sub-cues, numbered into the song's place there. In place of
     *  the cues of song @a over (which keeps its number, name, start and
     *  note), or with @a over empty as a new last song called @a name.
     *  Cues timed from the song's start are timed from the other's; other
     *  timecode and called times are the original's and are left out, as
     *  are the hits of the song itself; its cues' come. The song's first
     *  cue; invalid: @a why says. */
    quint32 copySong(quint32 listId, const ShowTree::Section &song, quint32 toListId, const ShowTree::Section &over,
                     const QString &name, QString *why = nullptr);
    /** Whether the copy of cue @a c of song @a song has its timecode: only in
     *  place of a song (@a over) with a start of its own to count from. */
    static bool keepsItsTime(const ShowTree::Cue &c, const ShowTree::Section &song, const ShowTree::Section &over);
    /** Cues @a a and @a b of one list trade places: each is all the other
     *  was -- its name, note, colour, layers, times, sub-cues and hits --
     *  where the other was. The numbers stay, with what belongs to the
     *  place: link and loop, timecode, called time, the running order. */
    bool swapCues(quint32 a, quint32 b, QString *why = nullptr);
    /** In cues @a cueIds, every layer on @a a is on @a b and the other way
     *  round. How many cues changed. */
    int swapTargets(const QList<quint32> &cueIds, const ShowTree::Target &a, const ShowTree::Target &b);
    /** Whether look @a look is one of @a keys, as copyLooksOnto() reads them. */
    static bool isLookOf(const ShowTree::Look &look, const QStringList &keys);
    /** Palette @a to in place of palettes @a from in every look of cues
     *  @a cueIds (layers, cue looks and effects' own colours). How many looks
     *  changed, and in @a cues how many cues. */
    int replacePalettes(const QList<quint32> &cueIds, const QSet<quint32> &from, quint32 to, int *cues = nullptr);
    /** @a afterLayerId of pasteLayers / moveLayers: before the cue's first
     *  layer (an invalid id: at the end). */
    static const quint32 layerFirst = 0xFFFFFFFE;
    /** Move layers (cue, layer pairs) to cue @a toCueId -- after layer
     *  @a afterLayerId (and its children), else at the end -- or reorder
     *  them within their cue: one undo step. Children go with their
     *  parent. They keep their ids, looks, name and reusable link; a layer
     *  on a target the cue already has joins that layer; a hit takes no
     *  Release; what a layer carried on from is not carried to another cue.
     *  The layers now there (empty: nothing moved; @a why says when it
     *  was refused). */
    QList<quint32> moveLayers(const QList<QPair<quint32, quint32>> &layers, quint32 toCueId,
                              quint32 afterLayerId = 0xFFFFFFFF, QString *why = nullptr);
    /** Record as new cue (D22): what cue @a cueId puts on stage -- tracked,
     *  included and its own, resolved -- frozen into a new Block cue after
     *  it, numbered per D23. Every layer becomes the new cue's own with the
     *  values it has there. */
    quint32 recordCue(quint32 cueId);

    /** What Record as new cue records (D22, open question 9): */
    enum class RecordSource
    {
        Selected,   //!< the selected cue's resolved stage (what Design previews)
        Running,    //!< the current cue of the selected cue's list, running for real
        Lit         //!< everything on stage: every list running for real, the
                    //!< Design preview on top, and any other scene / EFX / RGB
                    //!< matrix running (as opaque function layers)
    };
    static QString recordSourceToString(RecordSource source);   //!< "selected", "running", "lit"
    static bool stringToRecordSource(const QString &str, RecordSource *source);

    /** Record @a source as a new Block cue after cue @a cueId (numbered per
     *  D23), one undo step. Invalid when @a source isn't available (nothing
     *  running) or the list is gone. */
    quint32 recordCue(quint32 cueId, RecordSource source);
    /** The layers @a source would record with cue @a cueId selected;
     *  @a available false when there is nothing of that kind (no list
     *  running). */
    QList<ShowTree::Layer> recordLayers(quint32 cueId, RecordSource source, bool *available = nullptr) const;
    /** The choices that are meaningful now, in order: available, putting
     *  something on stage, and each different from the ones before it (the
     *  running cue when it is the selected one is not offered twice). One
     *  or none: nothing to ask. */
    QList<RecordSource> recordChoices(quint32 cueId) const;
    /** Whether @a source may be recorded now: it is available and puts
     *  something on stage (it may be the same as another choice). */
    bool canRecord(quint32 cueId, RecordSource source) const;
    /** The cue a list's chaser is playing now, running for real (invalid:
     *  not running). */
    quint32 runningCue(quint32 listId) const;

    /************************************************************************
     * Busking over the cues (docs/features/busk-vs-cued.md)
     *
     * Build's scenes, chasers and effects are the busking path; the Show
     * Tree is the cued path. They share fixtures, so a busk function that
     * lights what a cue lights fights it: the later start wins the channel.
     * Guided, never fenced: these only say so.
     ************************************************************************/
public:
    /** One busk function and the first cue it fights (cue lists that play the
     *  show: not hits, not sub-cues), and the fixtures they share. */
    struct BuskFight
    {
        quint32 function = 0xFFFFFFFF;
        quint32 listId = 0xFFFFFFFF;
        quint32 cueId = 0xFFFFFFFF;     //!< the first cue of the list that fights it
        QList<quint32> fixtures;        //!< shared with that list's cues, sorted
        int cues = 0;                   //!< how many cues of the list fight it
    };
    /** Every fixture Build function @a functionId lights (a scene's, an
     *  EFX's, a matrix's group; a chaser's or collection's members'). */
    QSet<quint32> buskFixtures(quint32 functionId) const;
    /** For each of @a functions, each cue list it fights. */
    QList<BuskFight> buskFights(const QSet<quint32> &functions) const;
    /** The Build functions running now: visible, not a cue list's own chaser
     *  (the tree's generated ones are hidden). */
    QSet<quint32> runningBuskFunctions() const;
    /** Whether a running busk function lights what the running cue of a list
     *  lights: the list, its cue and the shared fixtures. */
    bool buskOverRunningCue(BuskFight *out) const;
    /** Stop list @a listId's chaser, leaving the stage to what else runs
     *  (the busk look). False when it was not running. */
    bool parkList(quint32 listId);

    /** Split a layer on several groups into one layer per group (and one on
     *  its fixtures), each with its looks: one undo step. The layer keeps
     *  tracking as before -- the pieces carry on from what it carried on
     *  from, and where the same layer is set again in the following cues it
     *  tracks into, it is split there too. Refused (@a why) when it would
     *  change what any cue plays. */
    bool splitLayer(quint32 cueId, quint32 layerId, QList<quint32> *made = nullptr, QString *why = nullptr);
    /** Merge layers of one cue into one layer on all their groups: one undo
     *  step. Refused (@a why) when they set an attribute differently
     *  ("Towers sets Colour Blue, USTs Red"), one is released and another
     *  not, or the merge would change what any cue plays (a following cue
     *  sets one of them on its own). The same layers set again in the
     *  following cues they track into are merged there too. Returns the
     *  merged layer (invalid: refused). */
    quint32 mergeLayers(quint32 cueId, const QList<quint32> &layerIds, QString *why = nullptr);
    /** Merge @a layerIds into layer @a into of the same cue (a drag onto its
     *  row): as mergeLayers(), but the merged layer keeps @a into's place and
     *  name. */
    quint32 mergeLayersInto(quint32 cueId, quint32 into, const QList<quint32> &layerIds, QString *why = nullptr);
    /** Whether mergeLayersInto() would do it; @a why it wouldn't. Changes
     *  nothing. */
    bool canMergeLayersInto(quint32 cueId, quint32 into, const QList<quint32> &layerIds,
                            QString *why = nullptr) const;
    /** What a person reads for a stage unit ("g:12" -> the group's name). */
    QString unitLabel(const QString &unit) const;

    /** Where the value of @a key on @a target in cue @a cueId was set (D22):
     *  the cue, and the layer there (invalid: the cue's own look). False
     *  when it is set in this cue itself, or nowhere. Follows tracking,
     *  includes and the base back to the cue that sets it. */
    bool valueSource(quint32 cueId, const ShowTree::Target &target, const QString &key,
                     quint32 *sourceCue, quint32 *sourceLayer = nullptr) const;
    /** "Update cue 1.0.0" (D22): set @a look where the value @a target has
     *  in cue @a cueId was set, so the change tracks on from there. One
     *  undo step. False when it is this cue's own value. */
    bool updateSource(quint32 cueId, const ShowTree::Target &target, const ShowTree::Look &look);

    /** Several edits as one undo step (a command line command): edits made
     *  between beginBatch() and endBatch() are applied at once but bake and
     *  record undo only at the end. endBatch(false) puts everything back. */
    void beginBatch(const QString &label);
    void endBatch(bool keep);
    bool inBatch() const { return m_batchDepth > 0; }
    /** While the show is changed a piece at a time with the event loop turning
     *  (Remap Fixtures): the cues on a group that changed wait for the end. */
    void holdGroupBakes(bool hold) { m_groupBakeHeld = hold; }
    /** A command changed something outside the tree (a configuration
     *  import: universes and patches): the batch still records its step,
     *  and the caller attaches the outside part with attachToLastStep()
     *  once endBatch(true) has. No-op outside a batch. */
    void noteChangeOutsideTree() { if (m_batchDepth > 0) m_batchChanged = true; }

    /** The cues whose Collection the last bake changed (what they play),
     *  in tree order: the re-bake chain of the last edit, as it came out. */
    QList<quint32> lastBakeChanged() const { return m_lastChanged; }

    /** What the cues of a list use, with counts (Library "In this cue
     *  list", D20): palettes (cue and layer looks, an effect's own), groups,
     *  fixtures and functions (opaque layers). */
    struct Usage
    {
        QHash<quint32, int> palettes;
        QHash<quint32, int> groups;
        QHash<quint32, int> fixtures;
        QHash<quint32, int> functions;
        QHash<quint32, int> sets;
    };
    Usage usageInList(quint32 listId) const;
    /** The same over one song section of the list (Library "In this song"):
     *  its cues (index first..last) and their sub-cues. */
    Usage usageInSection(quint32 listId, const ShowTree::Section &section) const;
private:
    Usage usageOfCues(const ShowTree::CueList &list, int first, int last) const;
public:
    bool renameNode(quint32 nodeId, const QString &name);
    bool removeCueList(quint32 listId);
    bool removeProduction(quint32 productionId);

    /************************************************************************
     * Reusable layers and cues (P4): Make reusable, uses, Unlink here
     ************************************************************************/
public:
    const QList<ShowTree::ReusableLayer> &reusableLayers() const { return m_reusableLayers; }
    const QList<ShowTree::ReusableCue> &reusableCues() const { return m_reusableCues; }
    const ShowTree::ReusableLayer *reusableLayer(quint32 id) const;
    const ShowTree::ReusableCue *reusableCue(quint32 id) const;
    /** The name of reusable @a id (a layer or a cue); empty: none. */
    QString reusableName(quint32 id) const;

    /** Make reusable (§1): the layer's name, target and looks become a
     *  reusable layer in the Library named @a name (empty: the layer's
     *  name, else its groups'), and the layer its first use. Every use
     *  stays live-linked: an edit to any of them is an edit to all. One
     *  undo step. Refused (invalid, @a why) for a child layer, a layer
     *  already reusable, or a layer of a reusable cue's use. */
    quint32 makeLayerReusable(quint32 cueId, quint32 layerId, const QString &name = QString(),
                              QString *why = nullptr);
    /** Make reusable for a cue: its name, mode, overlap, cue looks and
     *  layers become a reusable cue (a "Blackout", a "Walk-in"), the cue
     *  its first use. Number, timing, note and includes stay each use's
     *  own. One undo step. */
    quint32 makeCueReusable(quint32 cueId, const QString &name = QString(), QString *why = nullptr);
    /** A reusable cue made as @a def says, with no use yet (the standard
     *  house cues, docs/design/VENUE_ROLES_DATUM.md section 3.3): its id and
     *  its layers' ids are new. One undo step; invalid for an empty name. */
    quint32 addReusableCue(const ShowTree::ReusableCue &def);
    /** A use of reusable layer @a reusableId in cue @a cueId (a new layer,
     *  linked). One undo step. Invalid: no such cue or reusable. */
    quint32 insertReusableLayer(quint32 cueId, quint32 reusableId);
    /** A use of reusable cue @a reusableId as a new cue of list @a listId
     *  after @a afterIndex (-1: at the top), numbered per D23, starting
     *  with the reusable's timing. One undo step. */
    quint32 insertReusableCue(quint32 listId, int afterIndex, quint32 reusableId);
    /** Unlink here: this use becomes a plain local copy, as it is now; the
     *  other uses stay linked. One undo step. */
    bool unlinkLayer(quint32 cueId, quint32 layerId);
    bool unlinkCue(quint32 cueId);
    /** Rename a reusable: every use takes the name. One undo step. */
    bool renameReusable(quint32 reusableId, const QString &name);

    /** One use of a reusable: its list, cue and (a layer's) layer. */
    struct ReusableUse
    {
        quint32 list = 0xFFFFFFFF;
        quint32 cue = 0xFFFFFFFF;
        quint32 layer = 0xFFFFFFFF;     //!< invalid for a reusable cue's use
        QString label;                  //!< "Full Show 0.0.3 Announcer" (+ " — BackStage")
    };
    /** Every use of reusable @a reusableId, in tree order. */
    QList<ReusableUse> reusableUses(quint32 reusableId) const;
    /** Whether every use of reusable @a reusableId has the same effect
     *  fades. A show saved before they were shared (0.4.12) may have uses
     *  that differ: each then keeps its own, as saved, and the rest of the
     *  reusable stays linked (Show Review CUE-18). */
    bool reusableFadesShared(quint32 reusableId) const;
    /** Make the effect fades of reusable @a reusableId's uses one: every
     *  use takes the first use's (tree order). One undo step; false when
     *  they are shared already. */
    bool shareReusableFades(quint32 reusableId);
    /** Delete a reusable. While it is used it is refused (@a why names the
     *  uses), unless @a unlinkUses: then every use becomes a plain copy as
     *  it is, and the reusable goes -- one undo step. */
    bool removeReusable(quint32 reusableId, bool unlinkUses = false, QString *why = nullptr);

    /************************************************************************
     * The Looks section (docs/design/PROGRAMMING_ROLE_DESIGN.md §4.1, P-D5..P-D7, R3):
     * busking looks beside a production's cue lists. A look is a cue of the
     * production's Looks list (CueList::looks) -- the same layers, rows and
     * cascade, never tracking -- baked to a Collection of its own that VC
     * buttons fire like any function.
     ************************************************************************/
public:
    /** Production @a productionId's Looks section (invalid: none yet). */
    quint32 looksSection(quint32 productionId) const;
    /** Make it (one undo step); its id, or the one already there. */
    quint32 addLooksSection(quint32 productionId);
    bool isLooks(quint32 listId) const;
    /** Whether cue @a cueId is a look (of a Looks section). */
    bool isLook(quint32 cueId) const;
    /** A new look in production @a productionId's Looks section (made
     *  first, in the same undo step, when there is none), after look
     *  @a afterId (invalid: at the end), filed in @a folder. One undo step. */
    quint32 addLook(quint32 productionId, const QString &name, const QString &folder = QString(),
                    quint32 afterId = ShowTree::invalidId());
    /** File looks @a lookIds in @a folder ("": none). One undo step. */
    bool setLookFolder(const QList<quint32> &lookIds, const QString &folder);
    /** A folder with no look in it yet (New folder). One undo step. */
    bool addLookFolder(quint32 listId, const QString &folder);
    /** Every folder of a Looks section ("Hits", "Hits/Big"), parents too,
     *  sorted. */
    QStringList lookFolders(quint32 listId) const;
    /** Rename folder @a folder (its last part) to @a name: its looks and
     *  folders under it follow. One undo step. */
    bool renameLookFolder(quint32 listId, const QString &folder, const QString &name);
    /** Delete folder @a folder: what is in it moves up one level. One undo
     *  step. */
    bool removeLookFolder(quint32 listId, const QString &folder);
    /** The looks in @a folder and under it ("": every look), in order. */
    QList<quint32> looksIn(quint32 listId, const QString &folder) const;
    /** Make VC page (open 22): the VC frame it made for Looks section
     *  @a listId's @a folder ("": all), so a second Make VC page updates it
     *  instead of adding another (invalid: none yet). Saved with the show,
     *  not an undo step (the Virtual Console has its own). */
    quint32 lookVcFrame(quint32 listId, const QString &folder) const;
    /** The buttons it made there (VC widget ids): only these are ever
     *  removed, when their look is gone. */
    QList<quint32> lookVcButtons(quint32 listId, const QString &folder) const;
    void setLookVcFrame(quint32 listId, const QString &folder, quint32 frameId,
                        const QList<quint32> &buttons = QList<quint32>());
    /** What a VC button fires for look @a lookId: its Collection (invalid:
     *  not baked yet). */
    quint32 lookFunction(quint32 lookId) const;
    /** The look whose Collection is @a functionId (invalid: none). */
    quint32 lookOfFunction(quint32 functionId) const;
    /** Adopt as look (P-D16): scene @a functionId as a new look of
     *  production @a productionId -- its targets and palettes as a layer
     *  when it reads as one (as an import does), else the scene played as
     *  it is (an opaque layer). The scene stays. One undo step; the new
     *  look (invalid, @a why: refused). */
    quint32 adoptAsLook(quint32 productionId, quint32 functionId, QString *why = nullptr);
    /** Copy to look (§4.1): what cue @a cueId puts on stage -- tracked,
     *  included and its own, resolved -- frozen into a new look of its
     *  production, named after the cue. No live link. One undo step. */
    quint32 copyCueToLook(quint32 cueId);

    /************************************************************************
     * Scoped hits (Q154, 0.3.1; docs/features/show-tree.md "Hits"): a hit
     * lives under a cue, a cue list, a production (its Hits section) or
     * the top of the tree (global), and is armed -- may fire -- while that
     * place is live. It stays a look of its production's Hits section
     * (CueList::looks) whatever its place, so it plays, bakes and is fired
     * exactly as before. Arming is worked out per GO, cue change, list
     * start or stop and production switch, never per frame.
     ************************************************************************/
public:
    /** Hit @a hitId's place (Production when it is no hit); @a scopeOf:
     *  its cue list (List, Section) or cue (invalid for a production or
     *  global hit); @a scopeKey: its song's key (Section, Q422; else empty). */
    ShowTree::HitScope hitScope(quint32 hitId, quint32 *scopeOf = nullptr, QString *scopeKey = nullptr) const;
    /** A new hit at a place: under cue @a placeId (Cue), cue list
     *  @a placeId (List), in production @a placeId's Hits section
     *  (Production), or global (@a placeId: the production to keep it in;
     *  invalid: the current production, else the first). Its production's
     *  Hits section is made first when it has none, in the same undo
     *  step. One undo step; the new hit (invalid: no such place). */
    quint32 addHit(ShowTree::HitScope scope, quint32 placeId, const QString &name = QString(),
                   const QString &songKey = QString());
    /** Move hits @a hitIds to a place (as addHit()): one undo step. A hit
     *  moved into another production goes to that production's Hits
     *  section; only a production's own hits keep a folder. False (@a why)
     *  when the place is no place for a hit, or nothing moves. */
    bool setHitScope(const QList<quint32> &hitIds, ShowTree::HitScope scope, quint32 placeId,
                     QString *why = nullptr, const QString &songKey = QString());
    /** Copies of hits @a hitIds at a place (⌥-drag): one undo step. */
    QList<quint32> copyHitsTo(const QList<quint32> &hitIds, ShowTree::HitScope scope, quint32 placeId,
                              const QString &songKey = QString());
    /** The hits living exactly at a place (Global: every global hit), in
     *  their sections' order. Section: list @a placeId's song @a songKey
     *  (empty: every song of the list). */
    QList<quint32> hitsAt(ShowTree::HitScope scope, quint32 placeId, const QString &songKey = QString()) const;
    /** The hits Sub GO fires on cue @a cueId when it has no sub-cues: those
     *  living exactly at that cue, in tree order (armed or not). */
    QList<quint32> subGoHits(quint32 cueId) const { return hitsAt(ShowTree::HitScope::Cue, cueId); }
    /** subGoHits() that Sub GO takes in turn: those chosen on the cue's page
     *  (ShowTree::Cue::subGo; every hit unless one was unticked). */
    QList<quint32> subGoChosenHits(quint32 cueId) const;
    /** Whether Sub GO takes hit @a hitId in its turn (a hit's own flag:
     *  true unless unticked; false for anything not a hit). */
    bool isHitOnSubGo(quint32 hitId) const;
    /** Choose whether Sub GO takes hits @a hitIds in their cue's turn
     *  (ShowTree::Cue::subGo). One undo step; false when none changed. */
    bool setHitsOnSubGo(const QList<quint32> &hitIds, bool on);
    /** What Sub GO does on cue @a cueId, for its page: "Sub GO: fires its
     *  sub-cues", "Sub GO: fires hit Stab", "Sub GO: fires Stab, Ooh in
     *  turn", "Sub GO: no hits chosen, it does nothing here"; empty when
     *  the cue has neither sub-cues nor hits. */
    QString subGoText(quint32 cueId) const;
    /** For hit @a hitId's page: "Sub GO fires this while cue 1.2 is live"
     *  ("Sub GO skips this on cue 1.2" when unticked on the cue's page),
     *  empty when Sub GO never fires it (not a cue's hit, or the cue has
     *  sub-cues, which Sub GO steps instead). */
    QString hitSubGoText(quint32 hitId) const;
    /** Hit @a hitId on a button or in a sentence where its cue is plain: a
     *  cue's hit "H1 Ahhh" ("H1" with no name), any other its name, or
     *  "Hit 4" when it has none (never an empty string). */
    QString hitName(quint32 hitId) const;

    /* A cue's hits are numbered (ShowTree::Cue::hitNo): "1.1.2.H1" is hit 1
       of cue 1.1.2, "H1" the same said where the cue is known. The H keeps
       it apart from sub-cue 1.1.2.S1. A number stays its hit's; a hit moved
       to another cue takes the next one there. */

    /** "H1"; empty for a hit that is not a cue's (it goes by its name). */
    QString hitNumber(quint32 hitId) const;
    /** "1.1.2.H1"; empty as hitNumber(). */
    QString hitCode(quint32 hitId) const;
    /** Whether @a text is written as a hit's number: "1.1.2.H1", "h1". */
    static bool isHitCode(const QString &text);
    /** The hit @a code names: "1.1.2.H1" in cue list @a listId (or one of its
     *  sub-cues), "H1" at cue @a cueId. Invalid: there is none. */
    quint32 hitOfCode(const QString &code, quint32 listId, quint32 cueId) const;
    /** Give a cue's hit another number there (1 or more). False (@a why) when
     *  it is no cue's hit or another hit of the cue has it. One undo step. */
    bool setHitNumber(quint32 hitId, int number, QString *why = nullptr);
    /** Number cue @a cueId's hits 1, 2, 3 in tree order. One undo step;
     *  false when they read so already. */
    bool renumberHits(quint32 cueId);
    /** Where hit @a hitId lives, as a sentence ends: "in cue 2.3 Chorus",
     *  "in cue list Main", "in DanceHysteria", "everywhere". */
    QString hitPlace(quint32 hitId) const;
    /** Said once after a paste or a duplicate turned @a count song hits
     *  into hits of their cue list (songPlaces() off); empty for none. */
    static QString songHitsAsListNote(int count);
    /** Whether the place is live now (as above); Section: song @a songKey
     *  of list @a placeId (isSongLive()). */
    bool isHitPlaceLive(ShowTree::HitScope scope, quint32 placeId, const QString &songKey = QString()) const;

    /* Songs as places (board Q422; docs/design/CONTROL_MAP_PLACES.md A1): a
       song is a section of a cue list (sectionsOf()), named by the list and
       its sectionId() -- "2", "200", or "#<head cue id>" under Manual. */

    /** Whether list @a listId has a song @a key now. */
    bool songExists(quint32 listId, const QString &key) const;
    /** Whether song @a key of list @a listId is live: the list's live cue
     *  (runningCue()) is in it, and the song is not left out tonight (its
     *  production's running order). */
    bool isSongLive(quint32 listId, const QString &key) const;
    /** The song cue @a cueId is in: its list (a sub-cue's: its cue's) and
     *  key. False: in none. */
    bool songOfCue(quint32 cueId, quint32 *listId, QString *key) const;
    /** A song in words, as a sentence ends: "in song 2 Everybody Scream",
     *  "in song 200", "in song Intro" (Manual); "in a song that is gone". */
    QString songPlace(quint32 listId, const QString &key) const;
    /** Whether hit @a hitId may fire now: its place is live. */
    bool isHitArmed(quint32 hitId) const;
    /** Every hit of the show (a look of a production's Hits section), in tree order. */
    QList<quint32> allHits() const;
    /** Of @a hitIds (a VC button's), the one to fire now: the armed one
     *  with the narrowest place (cue > list > production > global); the
     *  first given among equals. Invalid: none is armed. */
    quint32 armedHit(const QList<quint32> &hitIds) const;
    /** Of @a hitIds, every armed one with the narrowest place (more than
     *  one: they share a place -- a button steps through them or fires
     *  them together, Q157), in the order given. */
    QList<quint32> armedTier(const QList<quint32> &hitIds) const;
    /** Whether hits @a a and @a b live at the same place. */
    bool sameHitPlace(quint32 a, quint32 b) const;
    /** Whether hit @a narrow overrides hit @a wide on a button holding
     *  both (Q157): its place is narrower and inside @a wide's -- a cue of
     *  @a wide's list, a cue or list of its production, anything for a
     *  global hit -- so where @a narrow is armed it fires instead. */
    bool hitOverrides(quint32 narrow, quint32 wide) const;
    /** Hit @a hitId's colour: its look's first Colour palette as it plays
     *  (what Make VC Page paints a button with, and the Run tab's hit
     *  strip). Invalid when the hit has no colour. */
    QColor hitColour(quint32 hitId) const;
    /** The armed hits, narrowest place first: cue, song, list, production,
     *  everywhere (tree order within a place). The Run tab's hit strip. */
    QList<quint32> armedHitsNarrowFirst() const;

    /** Make hits @a hitIds override hits (or plain ones again): an
     *  override wins over everything the show plays on its channels,
     *  intensity too, and fades back to what plays then when let go
     *  (ShowTree::Cue::override). One undo step; false when none changed. */
    bool setHitsOverride(const QList<quint32> &hitIds, bool on);
    bool isOverrideHit(quint32 hitId) const;
    /** What the Blind view shows for cue @a cueId: its levels (cueLevels()),
     *  and over them every override hit live on stage now -- they would win
     *  over the cue too. A hit not fired is not drawn. */
    QHash<quint32, QByteArray> blindLevels(quint32 cueId) const;

signals:
    /** What is armed may have changed: a cue list started, stopped or went
     *  to another cue, the current production changed. Queued from the
     *  MasterTimer; on the main thread. */
    void hitArmingChanged();

private slots:
    void slotListStepChanged();
private:
    /** A tree list's chaser started or stopped: follow its steps. */
    void noteListRuntime(quint32 chaserId);
public:

    /************************************************************************
     * Detach a cue list to a plain chaser (D13 for lists, P4)
     ************************************************************************/
public:
    /** The list's generated Chaser and its cue Collections become the
     *  show's own, ordinary unlocked functions (shown in the Functions
     *  window, where they are) and the list leaves the tree. The scenes
     *  they play that no other list plays go with them; one another list
     *  still plays stays the tree's (locked) until the tree lets go of it,
     *  then it is handed over too, never deleted. One-off palettes they
     *  play become ordinary palettes. One undo step: undo puts the list
     *  back on the same functions. The chaser (invalid: refused). */
    quint32 detachList(quint32 listId);

    /************************************************************************
     * Convert to tracking (§7, P4)
     ************************************************************************/
public:
    /** What Convert to tracking… would do to a list: the list as it would
     *  be, and what changes, as a person reads it. */
    struct ConvertPlan
    {
        bool ok = false;
        QString why;                        //!< not ok: why not
        ShowTree::CueList list;             //!< the list after
        QStringList changes;                //!< "0.0.4 SHOUT: tracks from 0.0.3 (include taken out)"
        int tracking = 0;                   //!< cues that now track
        int blocks = 0;                     //!< cues kept Block (they'd change otherwise)
        int looksRemoved = 0;               //!< values that only repeated what tracks in
        int layersRemoved = 0;              //!< layers left with nothing of their own
        int includesRemoved = 0;            //!< "includes the cue before" made tracking
        int releases = 0;                   //!< Release set so a layer doesn't track on
        int mixCleared = 0;                 //!< Mix cues now on the single rule (output the same)
        int cueOnly = 0;                    //!< cues made Cue-only (removes repetition)
        /** Mix cues left mixing: the single rule would change their output
         *  ("0.0.4 SHOUT: StepTops and Steps both set Colour on 2 fixtures"). */
        QStringList mixKept;
    };
    /** What cue @a index would put out if it ran alone, statically: per
     *  fixture and channel (fixture << 32 | channel), its scenes' palettes
     *  as Scene::write lays them (left-out fixtures, the look's dimmer on a
     *  fixture with no dimmer), merged as a Collection plays them (HTP on
     *  intensity, else the later scene), opaque functions by CueOutput.
     *  Effects are dynamic and not in it: @a effects, when given, gets
     *  each effect palette's played fixtures instead, to compare. */
    QHash<quint64, uchar> staticCueOutput(const ShowTree::CueList &list,
                                          const QList<ShowTree::ResolvedCue> &resolved, int index,
                                          QStringList *effects = nullptr) const;
    /** Plan Convert to tracking for an imported (non-tracking) list (§7):
     *  each cue tracks where it then plays exactly as before (else it stays
     *  Block); an include of the cue before becomes tracking; a layer that
     *  the next cue doesn't light is released there; a value equal to what
     *  tracks in is taken out (a layer left with nothing is taken out, if it
     *  overlaps no other). What every cue puts on stage is unchanged, checked
     *  cue by cue. Reusable uses are left as they are. Nothing is changed. */
    ConvertPlan planConvertToTracking(quint32 listId) const;
    /** Apply the plan: one undo step. False: nothing to do, or refused. */
    bool convertToTracking(quint32 listId, ConvertPlan *plan = nullptr);

    /************************************************************************
     * Repeats: values set again to what tracks in (F4, Tidy Repeats)
     ************************************************************************/
public:
    /** "= tracked": in cue @a index of @a list (resolved as @a resolved,
     *  from resolved()), per own layer id, the attribute keys the layer
     *  sets to exactly the value that tracks in from the cue it starts
     *  from. Set again, a later change to the cue that set it stops at
     *  this cue instead of tracking on. None in a cue that doesn't track
     *  (Block, the first cue, a hit), on a reusable layer or cue or an
     *  opaque layer, for a key the cue's own looks set, or where what
     *  tracks in is one effect or formation with other layers. Pure model
     *  reading: cheap enough for the tree. */
    QHash<quint32, QStringList> repeatedLooks(const ShowTree::CueList &list,
                                              const QList<ShowTree::ResolvedCue> &resolved, int index) const;
    /** How many "= tracked" values list @a listId holds, every cue. */
    int repeatedLookCount(quint32 listId) const;
    /** A copy right after cue @a cueId would only set again what a new cue
     *  there (+ Cue) tracks: one cue of a tracking list with values of its
     *  own, that passes on all it shows. */
    bool copyOnlyRepeats(quint32 cueId) const;

    /** What Tidy Repeats would do to a list. */
    struct TidyPlan
    {
        bool ok = false;
        QString why;                        //!< not ok: why not
        ShowTree::CueList list;             //!< the list after
        QStringList changes;                //!< "2.0.2 Ahhs: Steps Colour, Dimmer — tracks in, taken out"
        int looksRemoved = 0;               //!< "= tracked" values taken out
        int layersRemoved = 0;              //!< layers left with nothing of their own, taken out
        int cues = 0;                       //!< cues changed
        /** "= tracked" values kept: taking them out would change what a
         *  cue plays (checked as Convert to tracking checks). */
        QStringList kept;
    };
    /** Plan Tidy Repeats for list @a listId: every "= tracked" value
     *  (repeatedLooks()) is taken out where every cue then plays exactly
     *  what it played -- the same stage and the same generated scenes,
     *  checked as Convert to tracking checks; an unnamed layer left with
     *  nothing of its own (no Release, no child) goes too. Nothing else
     *  changes: no cue's mode, no include, no Release. Nothing is changed. */
    TidyPlan planTidyRepeats(quint32 listId) const;
    /** Apply the plan: one undo step. False: nothing to do, or refused. */
    bool tidyRepeats(quint32 listId, TidyPlan *plan = nullptr);

    /************************************************************************
     * Looks and palettes
     ************************************************************************/
public:
    /** The attribute key a palette sets ("Colour", "Effect.Color"...). */
    QString keyForPalette(quint32 paletteId) const;
    /** An effect palette's kind: "Color", "Dimmer", "Position", "Beam" or
     *  "Other", from its script's fixture types. */
    QString effectKind(const QLCPalette *palette) const;
    /** A look that sets @a paletteId on its attribute. */
    ShowTree::Look lookForPalette(quint32 paletteId) const;

    /** A one-off value (D11, D21): an unnamed palette owned by the tree,
     *  hidden from the palette tree. Returns its id. */
    quint32 createInlinePalette(QLCPalette::PaletteType type, const QVariantList &values,
                                const QString &label);
    /** What a one-off is named (D21): its value (oneOffValue()) and where it
     *  was made, "30% · 1.0.1 Verse Towers": the cue's label, then @a layerId's
     *  name, else @a target's, else "cue". The name follows its cue
     *  (followCueLabels()). A value stored from a board or by Edit Live is
     *  named the same way as one picked on the cue page. */
    QString oneOffName(const QString &value, quint32 cueId, quint32 layerId,
                       const ShowTree::Target &target = ShowTree::Target()) const;
    /** @a values of @a type in a person's words: "30%", "Orange-ish",
     *  "Pan 270° Tilt 135°", "Zoom 25°", "Focus 40%". @a fanTo: the other end
     *  of a fan ("30% to 80%"). */
    static QString oneOffValue(QLCPalette::PaletteType type, const QVariantList &values,
                               const QVariant &fanTo = QVariant());
    bool isInlinePalette(quint32 paletteId) const { return m_inlinePalettes.contains(paletteId); }
    /** Step Between (G2, docs/design/G2_PALETTE_STEPS.md): a look that
     *  steps through @a colours (Colour palettes, in order, two or more):
     *  a new one-off Palette Steps effect with @a params set (the script's
     *  defaults otherwise), the colours its own. Empty key (and @a why
     *  says why) when they aren't two or more colour palettes. Makes the
     *  effect palette only: the caller puts the look on a cue or layer. */
    ShowTree::Look stepBetweenLook(const QList<quint32> &colours,
                                   const QMap<QString, double> &params = QMap<QString, double>(),
                                   QString *why = nullptr);
    /** A one-off is one place's (a cue's looks, a layer, a reusable with
     *  all its uses): an older show where a duplicate or a paste left one
     *  in several places gets a copy of it in each place after the first,
     *  so editing one no longer edits the others. Returns how many copies
     *  were made. Run once after a show is loaded (Doc::loadXML); no undo
     *  step. Every edit keeps it so (edit()). */
    int splitSharedOneOffs();
    /** The web editor's mark (docs/design/WEB_EDITOR.md): the show was
     *  loaded from a <ShowTree EditedBy="web">, whose cues, layers, looks
     *  or palette values were changed in a browser, which never writes the
     *  functions the tree generates. Set by loadXML() and cleared by
     *  rebuildWebEdits(); still set after a load means the show was not
     *  rebuilt (a damaged file: Doc::loadXML does not bake it), and a save
     *  then keeps the mark, so the next open rebuilds it. */
    bool webEdited() const { return m_webEdited; }
    /** Run once after a show is loaded (Doc::loadXML, when every fixture,
     *  group, palette and function is read): a tree with the web mark is
     *  baked afresh -- no plan kept, every palette read as loaded -- so its
     *  generated functions play what the tree now says; the mark is
     *  dropped and the show is modified. Not for a damaged file (Doc::
     *  loadXML checks). No undo step: the functions as
     *  saved never played this tree, so there is nothing to go back to.
     *  Returns whether it baked. */
    bool rebuildWebEdits();
    /** Whether the show as loaded had its web edits rebuilt
     *  (rebuildWebEdits()), until the next load or clear: the app says so,
     *  and keeps the show modified after opening it. */
    bool webEditsRebuilt() const { return m_webEditsRebuilt; }
    /** A copy is a copy (UX-69): a copy of function @a fid that is the
     *  show's own and all its own, for Function Manager ▸ Clone and Build's
     *  Duplicate. Visible and not generated, whatever @a fid is; a scene
     *  plays its own copy of each one-off it plays; a collection or chaser
     *  plays plain copies of the tree's functions it holds; a Sequence its
     *  own copy of its bound scene. Added to the Doc under @a fid's name;
     *  every function made goes into @a made, the copy first. */
    Function *plainCopy(quint32 fid, QList<quint32> *made = nullptr);
    /** @a scene, a copy made outside the tree's edits, plays its own copy
     *  of every one-off it plays. Returns how many were copied. */
    int ownCopyOneOffs(Scene *scene);
    /** Make an inline palette an ordinary named one (Make reusable): one
     *  undo step (D22) -- undo makes it a one-off again, as it was. */
    bool makeReusable(quint32 paletteId, const QString &name, const QString &path);
    /** Make reusable in one click: named and filed as the show's own
     *  palettes of that type are (suggestPaletteName/-Folder). */
    bool makeReusable(quint32 paletteId);
    /** The same for several one-offs at once (a row's colours 1, 2...):
     *  one undo step. */
    bool makeReusable(const QList<quint32> &paletteIds);
    /** The name an effect one-off gets when it is made reusable: the
     *  effect and the group it runs on, "Fire Spread Lanterns" (not the
     *  one-off's "Fire Spread · 2.0.2 Ahhs Lanterns", nor "Effect (2)"),
     *  never one another effect palette has. Empty: not an effect. */
    QString suggestEffectName(quint32 paletteId) const;

    /** A named palette of @a type that plays exactly @a values (a Dimmer
     *  level 0..255, a Colour string), to reuse instead of making another
     *  (D11/D21 as changed 2026-10-17): first one already used in list
     *  @a listId (most used, then lowest id), then the most recent of
     *  @a recent, then any (by name, then id). One-off (inline) palettes and
     *  fanned ones never match. Dimmer and Colour only. Invalid: none. */
    quint32 findPalette(QLCPalette::PaletteType type, const QVariantList &values,
                        quint32 listId = ShowTree::invalidId(),
                        const QList<quint32> &recent = QList<quint32>()) const;
    /** A name for a new palette of @a type playing @a values, learned from
     *  the show's named palettes of that type: one whose name holds its own
     *  value ("Intensity 45%" at 115, "Colour #ff0000") gives the pattern
     *  ("Intensity 30%"); else Dimmer "Dimmer 30%", Colour the colour's
     *  name ("Red", "Sea Green") as palettes named by colour are, or its
     *  hex. Never a name already taken by that type. */
    QString suggestPaletteName(QLCPalette::PaletteType type, const QVariantList &values) const;
    /** Where the show keeps named palettes of @a type: their most common
     *  folder ("Palettes/Dimmer"); "Palettes/<Type>" when there are none. */
    QString suggestPaletteFolder(QLCPalette::PaletteType type) const;
    /** A new named, reusable palette, named and filed per the show's own
     *  pattern. In a batch (a command) it is made reusable only when the
     *  command succeeds: a failed one leaves no palette behind. */
    quint32 createNamedPalette(QLCPalette::PaletteType type, const QVariantList &values);

    /** How many of @a target's fixtures a look of @a key can reach ("applies
     *  to 4 of 8 fixtures", §3A): @a reach of @a total. */
    void lookReach(const ShowTree::Target &target, const QString &key, int *reach, int *total) const;
    /** The target's fixtures a look of @a key can't reach (they ignore it). */
    QList<quint32> lookMisses(const ShowTree::Target &target, const QString &key) const;
    /** The same for @a look itself: a Gobo look by name reaches only the
     *  fixtures whose wheel has that gobo (or one picked for their type). */
    void lookReach(const ShowTree::Target &target, const ShowTree::Look &look, int *reach, int *total) const;
    QList<quint32> lookMisses(const ShowTree::Target &target, const ShowTree::Look &look) const;
    /** A Gobo look by name that is ambiguous on some of @a target's fixture
     *  types (several slots match, so it is not guessed): one entry per
     *  type, "Model: Dots Shake / Dots Rotating". Empty: none. */
    QStringList lookAmbiguities(const ShowTree::Target &target, const ShowTree::Look &look) const;

    /** What a person reads for @a target: its groups' and fixtures' names,
     *  or the function's. */
    QString targetLabel(const ShowTree::Target &target) const;
    /** Some of @a whole's lights by name ("Spots", "Spots + Par 1"): its own
     *  groups first. Empty when it takes more than two names; the caller
     *  counts them instead. */
    QString partLabel(const ShowTree::Target &whole, const QList<quint32> &part) const;
    /** What a layer on @a target holds, with counts: "TrussC-RGB (8) ·
     *  TrussW-RGB (8) — 16 fixtures"; a set "Towers: SL (2) · SR (2) — 4
     *  fixtures"; a function layer "plays Haze". */
    QString targetContents(const ShowTree::Target &target) const;
    /** "0.0.4 SHOUT" */
    QString cueLabel(const ShowTree::CueList &list, int index) const;

    /************************************************************************
     * Undo
     ************************************************************************/
public:
    /** The undo steps, oldest first (ChangeJournal). */
    struct StepInfo
    {
        quint64 stamp = 0;
        QString label;
    };
    QList<StepInfo> undoSteps() const;
    /** Whether the step @a stamp can still be undone. */
    bool hasUndoStep(quint64 stamp) const
    { return std::any_of(m_undo.cbegin(), m_undo.cend(), [stamp](const Snapshot &s) { return s.stamp == stamp; }); }
    /** Whether the next redo() is the step @a stamp. */
    bool redoIs(quint64 stamp) const { return !m_redo.isEmpty() && m_redo.last().stamp == stamp; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    /** How many tree steps the undo history holds: a live preview (a
     *  picker) notes it before its first edit. */
    int undoDepth() const { return int(m_undo.size()); }
    /** Take the history back to @a depth (undoing what was done since) and
     *  forget the redo: a previewed value that was cancelled. */
    void undoTo(int depth);
    /** Make every step since @a depth one step, labelled @a label (what a
     *  picker's many live edits come to when it is applied). */
    void squashSince(int depth, const QString &label);
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString undoText() const;
    QString redoText() const;
    bool undo();
    bool redo();
    void clearUndo();
    /** Fixture group @a groupId was made (@a before empty), or changed from
     *  @a before (groupXml()): with the last undo step, or as a step of its
     *  own called @a ownStep. Undone, a group made since stays if something
     *  outside the tree has taken it up. */
    void noteGroupStep(quint32 groupId, const QByteArray &before, const QString &ownStep = QString());
    static QByteArray groupXml(FixtureGroup *group);
    /** Something outside the tree that the last undo step also changed --
     *  the VC buttons an import re-pointed (W0): @a apply(true) once the
     *  step is undone, @a apply(false) once it is redone, so it stays one
     *  step. Several attach in order (undone last first). @a beforeTree:
     *  it was changed before the step's tree change (Restore original
     *  points VC back at the chaser before the list's goes), so undo runs
     *  it after the tree is back, redo before. False when there is no step
     *  to attach it to. */
    bool attachToLastStep(const std::function<void(bool undone)> &apply, bool beforeTree = false);
    void clearRedo() { m_redo.clear(); }
    /** The steps taken since undoStamp() was @a stamp become one step named
     *  @a label (Upgrade this show: several imports and captures, one
     *  undo). Undo takes them back last first, each with what it changed
     *  outside the tree; redo does them again in order. False when no
     *  step was taken since. */
    bool groupStepsSince(quint64 stamp, const QString &label);
    /** When the top undo / redo step was taken (0: none), comparable with
     *  the palette stack's (PaletteOps::nextUndoStamp()). */
    quint64 undoStamp() const { return m_undo.isEmpty() ? 0 : m_undo.last().stamp; }
    quint64 redoStamp() const { return m_redo.isEmpty() ? 0 : m_redo.last().stamp; }

    /** The tab's Undo / Redo (P-D14): the tree's steps and the palette
     *  steps (PaletteOps: + Palette, rename, folders, delete -- from the
     *  Library, the command line or the Programming tab) are one history;
     *  undo takes back whichever was done last, redo puts back whichever
     *  was undone last. */
    bool undoShared();

    /************************************************************************
     * Editing in Operate (UX-49): any way of editing a cue by hand asks
     * once, then nothing more until Operate is left. Design and Rehearsal
     * don't ask. Boards, the web and the app's own changes are never held up
     * by the question; what each of those may do is its own rule.
     ************************************************************************/
    /** The question, and what follows it. */
    static QString operateEditQuestion();
    static QString operateEditDetails();
    /** What didn't happen, and why, when that was answered with no */
    static QString operateEditsRefused();
    /** The window's way to ask (true: yes). None: never asked. */
    void setOperateEditAsker(const std::function<bool()> &asker) { m_editAsker = asker; }
    /** Yes was said, to this question or to another about an edit here. */
    void allowOperateEdits();
    /** Ask now, before an edit by hand; false: leave it. */
    bool askToEdit();
    /** While one lives, an edit is one typed: it is refused and the command
     *  line asks (typedEditRefused()). */
    class QLC_ENGINE_EXPORT TypedEdits
    {
    public:
        explicit TypedEdits(ShowTreeController *st);
        ~TypedEdits();
        bool refused() const { return m_st->m_typedRefused; }

    private:
        Q_DISABLE_COPY(TypedEdits)
        ShowTreeController *m_st;
    };
    /** While one lives nothing asks: a board's key, the app's own work. */
    class QLC_ENGINE_EXPORT NeverAsk
    {
    public:
        explicit NeverAsk(ShowTreeController *st);
        ~NeverAsk();

    private:
        Q_DISABLE_COPY(NeverAsk)
        ShowTreeController *m_st;
    };
    bool redoShared();
    bool canUndoShared() const;
    bool canRedoShared() const;
    QString sharedUndoText() const;
    QString sharedRedoText() const;

    /** Deleting palettes (open 26, PaletteOps::remove): take @a paletteIds
     *  off every look of the tree -- cue looks, layers, the Looks
     *  sections, reusable layers and cues; a look left without a palette
     *  goes (its key is unset, not None) -- then run @a deleteThem and
     *  bake once. No undo step of its own: the palette step carries
     *  outsideUndoState() from either side. False: the tree had none
     *  (@a deleteThem has still run). */
    bool removePaletteUses(const QList<quint32> &paletteIds, const std::function<void()> &deleteThem);
    /** The tree as another stack's undo step keeps it: an undo snapshot
     *  plus the generated scenes and Collections as they are, so undoing
     *  that step brings back the very functions (and ids) it had. */
    QByteArray outsideUndoState() const;
    /** Put back outsideUndoState(): generated functions gone since are
     *  made again with their ids, then the tree is restored and baked. */
    void restoreOutsideUndoState(const QByteArray &state);

    /************************************************************************
     * Try: a change to the cue in edit, shown and not recorded
     * (showtreetry.cpp)
     ************************************************************************/
public:
    /** Show cue @a cueId as it would be after @a change (edits of the tree,
     *  as for a batch; false: refused), and leave the tree, its history and
     *  the file as they are: the cue in preview, and Blind, play scenes made
     *  for it. In place of what was tried before. False: nothing is tried
     *  that wasn't; @a same (when given): the cue would play the same. */
    bool tryChange(quint32 cueId, const std::function<bool()> &change, bool *same = nullptr);
    /** Let it go: the cue plays as recorded. So does any edit or undo, another
     *  cue in edit, a GO, STOP ALL and a change of mode. */
    void dropTry();
    bool isTrying() const { return m_tryCue != 0xFFFFFFFF; }
    /** The cue it is tried on (invalid: nothing is tried). */
    quint32 triedCue() const { return m_tryCue; }
    /** Counts what was tried: another number, another try. */
    quint64 tryStamp() const { return m_tryStamp; }
    /** tryChange() runs its change: nothing may be edited in place. */
    bool isReadingTry() const { return m_readingTry; }
    /** Made only to show a try: never saved. */
    bool isTried(quint32 functionId) const { return m_tryScenes.contains(functionId); }
    bool isTriedPalette(quint32 paletteId) const { return m_tryPalettes.contains(paletteId); }
    /** The functions cue @a cueId plays in edit: as tried, else as recorded. */
    QList<quint32> cueFunctions(quint32 cueId) const;

signals:
    /** Something is tried, something else is, or nothing any more. */
    void tryChanged();

private:
    /** dropTry(); @a sync false: the caller brings the preview in line. */
    void endTry(bool sync);
    /** The scenes of the last try, but for @a keep, go at the next bake. */
    void retireTried(const QList<quint32> &keep = QList<quint32>());
    /** After a bake: what is gone, or the show's now, is no try's. */
    void forgetTried(const QSet<quint32> &bakedScenes);
    quint32 m_tryCue = 0xFFFFFFFF;
    quint64 m_tryStamp = 0;
    bool m_readingTry = false;
    QList<quint32> m_tryFunctions;      //!< what the cue plays, in layer order
    QHash<QString, quint32> m_tryLayerScenes;
    QSet<quint32> m_tryScenes;          //!< made for a try and still there
    QSet<quint32> m_tryPalettes;

private:
    /** The blocking each cue of the show plays with, hits left out. */
    QHash<quint32, quint32> allCueBlockings() const;
    /** Part of edit(): @a work has its cues in another order, or copies
     *  (@a from: cue -> the cue whose moves it has now). Each cue keeps the
     *  target moves that are its own and no others (BLOCKING.md, "Moves in a
     *  cue"). What that did to the blocking sets, as a step of its own; empty
     *  when nothing. */
    std::function<void(bool undone)> keepTargetMoves(QList<ShowTree::Production> &work,
                                                     const QHash<quint32, quint32> &from);
    /** ... @a from of the next edit(). */
    QHash<quint32, quint32> m_movesFrom;
    /** Part of edit(): the notes on a layer go where it went, another cue or
     *  the layer it was merged into (m_layerNotesTo). True when one did. */
    bool followLayerNotes(const QList<ShowTree::Production> &work);
    /** Set inside an edit(): a layer that is gone -> the one that has what it set. */
    QHash<quint32, quint32> m_layerNotesTo;
    /** New cue @a at of @a list takes the fades of the cue before it. */
    static void takeFadesBefore(ShowTree::CueList &list, int at);
    /** @a c is a copy: what calls the original stays the original's. Its time
     *  (two cues at one time: only the later goes) and what it does to the
     *  Timeline (GO on the copy would start the song again). */
    static void leaveItsTime(ShowTree::Cue &c);

    /** What cues bring along when they are copied (owner 2026-12-29): their
     *  sub-cues, and the hits at them and at those. Made before the edit()
     *  that puts it there with putAlong(). */
    struct Along
    {
        quint32 production = 0xFFFFFFFF;    //!< where the copies are
        quint32 section = 0xFFFFFFFF;       //!< the id of its Hits section, should it have none
        QList<ShowTree::CueList> subs;      //!< CueList::subOf: the copy
        QList<ShowTree::Cue> hits;          //!< Cue::scopeOf: the copy, or a sub-cue of it
    };
    /** Of copies @a copies (cue -> its copy, new or there already) in list
     *  @a toListId. Sub-cues are one level: a copy that is a sub-cue has
     *  none. One there already keeps the ids of its sub-cues, by number, so
     *  what is on stage and what points at them stays. */
    Along alongWith(const QList<QPair<quint32, quint32>> &copies, quint32 toListId);
    /** The hits at cues @a cues (cue -> its copy), added to @a along. */
    void hitsAlong(const QHash<quint32, quint32> &cues, Along *along);
    /** Put it there. A hit a cue there has by the same name (or, with none,
     *  the same number) becomes the copy's: it keeps its number and what
     *  fires it, so copying twice doesn't make two. */
    static void putAlong(QList<ShowTree::Production> &ps, const Along &along);
    /** A cue's own moves to where the target stood already (a copy beside its
     *  cue): the set alone can't tell them from what tracks. Not saved. */
    QHash<quint32, QHash<quint32, StageTarget::Blocked>> m_saidMoves;
    struct Snapshot
    {
        QString label;
        QByteArray xml;
        quint64 stamp = 0;
        /** What the step changed outside the tree (attachToLastStep):
         *  after its tree change, and before it. */
        std::function<void(bool undone)> outside;
        std::function<void(bool undone)> outsideBefore;
        /** A step made of several (groupStepsSince()), in the order they
         *  were done; its own xml is unused. */
        std::vector<Snapshot> parts;
    };
    QByteArray snapshotXml() const;
    void restoreSnapshot(const QByteArray &xml);
    /** Undo / redo one step (a group: its parts, last first / in order);
     *  the step that takes it back. */
    Snapshot undoStep(const Snapshot &s);
    Snapshot redoStep(const Snapshot &s);

    QList<Snapshot> m_undo;
    QList<Snapshot> m_redo;
    static const int kUndoLimit = 200;

    /************************************************************************
     * Baking
     ************************************************************************/
public:
    /** Bake every production into functions; drop what's no longer used.
     *  Deterministic: the same tree always gives the same functions.
     *  Incremental: a cue is planned again only when what it resolves to,
     *  or the rig under it, changed since the last bake; the result is
     *  the same as planning every cue (ShowTreePlay_Test::
     *  incrementalBakeMatchesAFullBake). */
    void bake();
    /** Bake once, when this event is over (back in Design, if it is not now):
     *  a deleted light put back is in its cues again. */
    void bakeForRig();
    /** How many cues the last bake() planned afresh (the rest kept their
     *  plans): for tests and the perf guard. */
    int lastBakePlanned() const { return m_lastBakePlanned; }
    /** Forget every cue's plan: the next bake() plans them all again. */
    void forgetPlans();

    /** Whether @a functionId was generated by the tree (and so is locked,
     *  D13). */
    bool isGenerated(quint32 functionId) const;
    /** For a generated function: the cue (or list) it plays, "Cue 0.0.4
     *  SHOUT in Full Show"; empty otherwise. Delete/usage dialogs name cues,
     *  not generated scenes. */
    QString describeGenerated(quint32 functionId) const;

    /** The ordered palette list a resolved layer's scene plays (the look
     *  stack: base looks, then effects each with its own). */
    static QList<quint32> scenePalettes(const ShowTree::ResolvedLayer &layer);

    /** Detach a generated scene: a plain copy the tree then plays as an
     *  opaque function layer in @a cueId in place of @a layerId (D13).
     *  One undo step: undo puts the layer back and deletes the copy (redo
     *  brings it back as it was). */
    quint32 detachLayer(quint32 cueId, quint32 layerId);

    /** D13, said wherever a generated function would be edited or deleted
     *  outside the tree: "Made by the Show Tree — edit it there." */
    static QString lockedText();
    /** Where generated function @a functionId is in the tree: its cue list
     *  (@a listId); for a cue's Collection the cue; for a layer's Scene the
     *  first cue where it is a layer of the cue's own (@a layerId: that
     *  layer -- what Detach detaches), else the first cue playing it. False
     *  when it isn't generated or no longer in the tree. */
    bool generatedNode(quint32 functionId, quint32 *listId, quint32 *cueId = nullptr,
                       quint32 *layerId = nullptr) const;

    /** Whether effect palette @a paletteId on layer scene @a sceneId is
     *  only TRACKED through in the cue playing it -- carried in, not set
     *  there -- so its run carries on (a Once that is done stays done).
     *  @a viaFunction: the cue collection that started the scene; invalid:
     *  any running cue collection that plays it. False when no cue plays
     *  it, or a cue sets it (its own, a cue look): that starts it afresh. */
    bool effectOnlyTracked(quint32 sceneId, quint32 paletteId, quint32 viaFunction) const;

    /** Presses don't track (docs/features/stage-targets.md "Candles"): per
     *  cue of @a list, what the cue's press guard sets -- (fixture << 32 |
     *  channel) -> value, Presses::Key -- on the channels with a press
     *  (QLCCapability::isPress(), the IR candle remote's Dim and Brighten).
     *  The bake plays it as a generated scene after the cue's layers, so it
     *  wins those channels however the cue is reached (GO, Back, a jump):
     *
     *  - a cue whose own layer sets the channel plays that, newly
     *    programmed here: no guard, unless a carried-in layer would press
     *    there too (then the guard holds the own value);
     *  - else a carried-in (tracked, included, base) value plays as it
     *    tracks, except a press, which goes to 0, nothing -- and so does a
     *    state older than a press set since (the press was released, but it
     *    is the last thing the cue sent there);
     *  - a cue where nothing sets the channel sends 0, so a Window change
     *    can't restart a press left on the wire.
     *
     *  Only in a list that presses that channel somewhere, so a show with no
     *  press -- every show before this -- bakes as it did. A Looks section
     *  (a hit is pressed by hand) and sub-cues have none. Empty hashes: no
     *  guard in that cue. */
    QList<QHash<quint64, uchar>> pressGuards(const ShowTree::CueList &list) const;

private:
    QList<QHash<quint64, uchar>> pressGuards(const ShowTree::CueList &list,
                                             const QList<ShowTree::ResolvedCue> &resolved,
                                             const QSet<quint64> &pressChannels) const;
    /** A press guard's values as the bake finds it again ("12:0=0,..."). */
    static QString pressGuardSignature(const QHash<quint64, uchar> &values);

    /** One generated scene a cue plays: what a resolved layer bakes to,
     *  with what it leaves out for a lower layer (§3.5) and what it lays out
     *  over with others (D10, D17). */
    struct ScenePlan
    {
        int layer = -1;                     //!< in the resolved cue's layers
        ShowTree::Target target;            //!< sets expanded
        /** How an effect is laid out over a Stage Group's lights. */
        FixtureGroup::PlotView view = FixtureGroup::NoPlotView;
        QList<quint32> palettes;
        QHash<quint32, QList<quint32> > excluded;
        QHash<quint32, QList<quint32> > spanGroups;
        QHash<quint32, QList<quint32> > spanFixtures;
        /** Per attribute key: the layers (indexes) it is one with. */
        QHash<QString, QList<int> > spanMembers;
        /** A look's own timing (Scene::setPaletteFade; an effect's
         *  Scene::FadeFollow: the cue's). None: an effect snaps, any
         *  other look fades with its cue. */
        QHash<quint32, PaletteFade> fades;
        QString signature() const;
    };
    /** The scenes cue @a index of @a list plays, from @a resolved. A line
     *  aim with its own parameters plays an inline Aim palette made for
     *  them: made when @a create, else only found. */
    QList<ScenePlan> planCue(const ShowTree::CueList &list, const QList<ShowTree::ResolvedCue> &resolved,
                             int index, bool create);
    /** planCue(create) for bake(), kept per cue: planned again only when
     *  what the cue resolves to (its layers, the order of the cues its
     *  values come from, its mixing) or the rig under it (fixtures,
     *  groups, group sets, palettes) changed since. @a order: each cue
     *  id's index in @a list. */
    QList<ScenePlan> bakePlan(const ShowTree::CueList &list, const QList<ShowTree::ResolvedCue> &resolved,
                              int index, const QHash<quint32, int> &order);
    static void fillScene(Scene *scene, const ScenePlan &plan);
    /** Tells each baked scene with an effect where the lights its looks
     *  leave out take their level (Scene::addBaseScene). @a sceneAt: the
     *  scene of each plan's layer. */
    void linkEffectBases(const QList<ScenePlan> &plans, const QHash<int, quint32> &sceneAt);
    struct PlanCacheEntry
    {
        QList<ShowTree::ResolvedLayer> layers;
        QVector<int> recency;           //!< the ranks of the cues its values come from
        bool mix = false;
        quint64 world = 0;
        QList<ScenePlan> plans;
    };
    /** Per cue id: what bake() planned it to play, and from what. */
    QHash<quint32, PlanCacheEntry> m_planCache;
    /** Bumped whenever the rig under the plans changes (fixtures, groups,
     *  palettes, group sets): every plan made before is planned again. */
    quint64 m_planWorld = 1;
    /** What the show's Formation palettes set, as of the last bake that
     *  followed one (formationSignature()). */
    QByteArray m_formationSignature;
    QByteArray formationSignature() const;
    QList<ShowTree::GroupSet> m_planGroupSets;

    /** The lights of @a group, wherever they are in its grid. */
    static QByteArray groupLights(const FixtureGroup *group);
    /** Whether a cue's layer is on the group, by itself or in a set. */
    bool isGroupInCues(quint32 groupId) const;
    /** Group @a groupId came, went or changed: bake once if its lights did
     *  and a cue is on it (in Design; from Operate, when Design is back). */
    void followGroupLights(quint32 groupId);
    void bakeForGroups();
    QHash<quint32, QByteArray> m_groupLights;
    bool m_groupBakeDue = false;
    bool m_groupBakeHeld = false;
    QTimer *m_groupBakeTimer = nullptr;
    int m_lastBakePlanned = 0;
    /** What an expanded target lights: its fixtures, and per fixture the
     *  heads (units) -- kept while the rig stays the same (m_planWorld). */
    struct TargetUnits
    {
        QList<quint32> fixtures;
        QHash<quint32, QList<qint64>> units;
    };
    const TargetUnits &targetUnits(const ShowTree::Target &expanded);
    QHash<QByteArray, TargetUnits> m_targetUnits;
    quint64 m_targetUnitsWorld = 0;
    QList<ScenePlan> planCue(const ShowTree::CueList &list, const QList<ShowTree::ResolvedCue> &resolved,
                             int index) const;
    /** The Aim palette a line aim with @a layer's Spread / Grouping / Cross
     *  plays (@a basePid itself when they are its own). */
    quint32 lineAimPalette(quint32 basePid, const ShowTree::ResolvedLayer &layer, bool create);
    QString sceneSignature(const Scene *scene) const;
    static QString sceneSignature(const ShowTree::Target &target, const QList<quint32> &palettes);
    void deleteUnused(const QSet<quint32> &keep, QSet<quint32> &generated);
    void dropUnusedInlinePalettes();
    /** After an edit (@a work, and the reusables as they are now): a
     *  one-off now in more than one place (a duplicate, a paste, a copy, an
     *  unlink, a value brought into a cue) stays with the places that had
     *  it before (@a before*; none: the first) and every other place gets
     *  its own copy, remapped in its looks. Returns the copies made. */
    int ownOneOffs(QList<ShowTree::Production> &work, const QList<ShowTree::Production> *before,
                   const QList<ShowTree::ReusableLayer> *beforeLayers,
                   const QList<ShowTree::ReusableCue> *beforeCues);
    /** A one-off's name says where it was made ("44% · 1.1.1 Music Start
     *  AT-W-ALL"): after an edit, the one-offs of a cue whose label changed
     *  (renumber, rename, Move) and the copies ownOneOffs made for a new
     *  cue take that cue's label, in the same undo step. @a old is the
     *  tree before the edit. A name a person never saw this way, or an old
     *  show's, is left alone until its cue is edited. */
    void followCueLabels(const QList<ShowTree::Production> &old);
    /** Copy -> original of the one-offs ownOneOffs just made (read and
     *  cleared by followCueLabels). */
    QHash<quint32, quint32> m_cloneOf;
    /** A new one-off as @a paletteId is (an effect's bound one-offs copied
     *  too), recorded in @a made (original -> copy). */
    quint32 cloneOneOff(quint32 paletteId, QHash<quint32, quint32> &made);
    /** New ids for copied layers, their parents following. */
    void freshLayerIds(QList<ShowTree::Layer> &layers);
    /** pasteCues() into list @a destId by cue @a anchorCueId (invalid: into
     *  an empty list). */
    QList<quint32> pasteCuesInto(const QList<quint32> &cueIds, quint32 destId, quint32 anchorCueId, bool after,
                                 InsertNumbers how, Insertion *done, int *songHits);
    Function *plainCopy(quint32 fid, QList<quint32> *made, int depth);

    QSet<quint32> m_generatedScenes;
    QSet<quint32> m_generatedCollections;
    QSet<quint32> m_generatedChasers;
    /** "listId\nfolder" -> the VC frame Make VC page made (open 22). */
    QHash<QString, quint32> m_lookVcFrames;
    QHash<QString, QList<quint32>> m_lookVcButtons;
    QSet<quint32> m_inlinePalettes;
    /** One-offs made reusable here (and palettes a command made): an undo
     *  snapshot carries them as they are, so redo can name them again. */
    QSet<quint32> m_madeReusable;
    /** Scenes Detach made: an undo snapshot carries them as they are, and
     *  restoring one made before a detach deletes that detach's scene. */
    QSet<quint32> m_detached;
    /** The detached scenes the snapshot being restored holds. */
    QSet<quint32> m_snapshotDetached;
    /** A function an undo step's outside change had to make again under
     *  another id (its own was taken meanwhile by a bake): every snapshot
     *  restored from then on plays it there on its ▣ layers, where the old
     *  id is gone or a generated function's. */
    void remapSnapshotFunction(quint32 from, quint32 to);
    QHash<quint32, quint32> m_snapshotRemap;
    /** Put an undo step (@a before: the state before it) on the stack. */
    void pushUndo(const QString &label, const QByteArray &before);
    bool applyReusable(quint32 paletteId, const QString &name, const QString &path);
    /** What a one-off would be named and filed as, made reusable now. */
    void reusableName(quint32 paletteId, QString *name, QString *path);
    /** What a generated function plays, for describeGenerated(). */
    QHash<quint32, QString> m_generatedLabels;
    /** After a bake: "cue|target signature" -> its scene; and -> key ->
     *  the targets it is one span with. */
    QHash<QString, quint32> m_layerScenes;
    QHash<QString, QHash<QString, QList<ShowTree::Target> > > m_spanMembers;
    /** m_layerScenes is for the tree as it stands: filled by bake() or
     *  learnLayerScenes() since the last load or clear. */
    mutable bool m_layerScenesKnown = false;

    /************************************************************************
     * Preview (Design mode): the selected cue on the rig
     ************************************************************************/
public:
    /** Why a wanted preview is (not) on the rig. */
    enum class PreviewState
    {
        Off,            //!< nothing wanted
        Playing,        //!< the wanted cue plays
        NotDesign,      //!< Live (Operate) mode: edits are blind until GO
        Dark,           //!< the cue plays nothing
        Held            //!< a run took the stage (GO): off until Play
    };

    /** Play cue @a cueId on the rig as a preview, as the Programming tab
     *  does with its canvas: Design mode only. In Design what is in edit is
     *  what shows: also over a list running for real (the cue's own or
     *  another), which keeps going underneath and is what remains when the
     *  preview stops; the preview's scenes win on the channels they play
     *  (Scene::setEditOverride). In Live the running list owns the stage
     *  and nothing previews (NotDesign). The cue's members
     *  (its generated scenes and opaque functions) run under previewParent(),
     *  so a scene two previewed cues share keeps running when the preview
     *  moves on, and every bake re-takes the preview at once: an edit shows
     *  on the rig immediately. Another cue switches the preview.
     *  A hit plays over the cue under it (cueUnderHit()), as it does when
     *  fired: what that cue plays and tracks stays up. */
    void previewCue(quint32 cueId);
    /** The cue hit @a hitId is shown over: the cue it lives under (or that
     *  cue's sub-cue, when that was up), else the cue that was up when it
     *  was picked -- the last one picked, or what a list plays when a GO
     *  took the stage since. Invalid: not a hit, or no cue was up. */
    quint32 cueUnderHit(quint32 hitId) const;
    /** cueUnderHit() of the previewed hit (invalid: a cue previews, or the
     *  hit plays alone: Solo, no cue was up). */
    quint32 previewUnderCue() const;
    /** The hit in edit is not on stage by being in edit: only fired
     *  (firedHits()), or in Solo. */
    bool previewsUnfiredHit() const;
    /** Stop the preview (leaving the tab, nothing selected). */
    void stopPreview();
    /** The cue the preview was asked for (invalid: none). */
    quint32 previewedCue() const { return m_previewCue; }
    /** Solo (Q192, walking the show): while cue @a cueId previews, only
     *  layer @a layerId of it plays -- the scenes its resolved layer and
     *  that layer's child layers bake to, as the cue bakes them (a light
     *  an upper layer takes stays dark). Invalid @a layerId: the whole
     *  cue again -- of a hit, the whole hit without the cue under it.
     *  Design only, as the preview. */
    void setPreviewSolo(quint32 cueId, quint32 layerId);
    /** The layer soloed (invalid: none, the whole cue plays). */
    quint32 previewSoloLayer() const { return m_soloLayer; }
    /** The cue its layer is soloed in (previewSoloLayer()). */
    quint32 previewSoloCue() const { return m_soloCue; }
    /** Mute, Solo's opposite (the board's MUTE in Show Tree mode): while
     *  cue @a cueId previews, layer @a layerId of it -- and its child
     *  layers -- is left out, so the cue is seen without it (@a on), or
     *  is back (@a on false). Several layers may be muted; muting a layer
     *  of another cue lets go of the first cue's. Nothing in the show
     *  changes and nothing is stored. Design only, as the preview. */
    void setPreviewMute(quint32 cueId, quint32 layerId, bool on);
    /** Unmute every layer. */
    void clearPreviewMutes();
    /** Layer @a layerId of cue @a cueId is muted in the preview. */
    bool isPreviewMuted(quint32 cueId, quint32 layerId) const
    { return cueId == m_muteCue && m_muteLayers.contains(layerId); }
    /** The layers muted (of previewMuteCue()). */
    QSet<quint32> previewMutedLayers() const { return m_muteLayers; }
    quint32 previewMuteCue() const { return m_muteCue; }
    PreviewState previewState() const { return m_previewState; }
    /** What the preview runs now. */
    QList<quint32> previewFunctions() const { return m_previewRunning; }
    /** The names of the cue lists running for real (their chaser runs). */
    QStringList listsRunning() const;
    /** The Workbench's own Solo (TreeCueStack) plays @a function alone --
     *  invalid: nothing yet -- or stopped (@a on false). While it plays,
     *  a list running for real is kept off stage as for the preview
     *  (runHeldOffStage()), and the machinery held as cue @a cueId has it
     *  (Solo isolates lights, it never moves a curtain).
     *  @a name: the layer's, as the row says it. */
    void setSoloPlaying(bool on, quint32 function = 0xFFFFFFFF, quint32 cueId = 0xFFFFFFFF,
                        const QString &name = QString());
    /** The Workbench's Solo has the stage, the scene it plays (invalid: no
     *  layer picked) and that layer's name, for what is on view. */
    bool soloPlaying() const { return m_soloPlaying; }
    quint32 soloFunction() const { return m_soloFunction; }
    QString soloName() const { return m_soloName; }
    /** Where cue @a cueId leaves each patched machine (curtains, drops,
     *  relays): what it sets, else the last cue before it to. One that no
     *  cue has set by then is left out. */
    QHash<quint32, QByteArray> machineryLevels(quint32 cueId) const;
    /** The show is what is on stage, not an edit: Operate, or a list running
     *  that took the stage back from the preview (a GO). */
    bool runHasStage() const;
    /** Design, while the preview or a Solo has the stage over a cue list
     *  running for real: what is in edit is ALL that shows. The run keeps
     *  going, unseen (its faders write nothing, its effects draw nothing),
     *  and comes back when the preview stops or the next GO takes the
     *  stage -- an edit that takes light away, an empty cue or hit, a Solo
     *  show on the rig as they are, not the run's look under them. */
    bool runHeldOffStage() const { return !m_runMuted.isEmpty(); }
    /** The parent preview functions run under: stopping it never stops
     *  anything a chaser, a VC widget or another tab started. */
    static FunctionParent previewParent();

    /** RC8, "GO holds previews": a GO, Back or Sub GO from anywhere, or a
     *  cue list starting for real, takes the stage. The preview stops and
     *  is held -- selecting a cue keeps it off stage -- until Play
     *  (resumePreview()) or, with no list running, the next cue selected.
     *  stageTakenForRun() asks the Workbench, Solo and the editors' Test
     *  plays to stop theirs too. Returns what was stopped, for the notice
     *  ("the Show Tree preview"...); empty when nothing was playing. Simple
     *  Desk, the VC, Focus/Refine and the programmer are not previews and
     *  keep running. UI thread. */
    QStringList takeStageForRun();
    /** Play: the held preview comes back, over the run (the edit wins on
     *  the channels it plays), until the next GO. */
    void resumePreview();

    /** Replay (Design): the stage goes back to the end of the cue before,
     *  tracking included, and cue @a cueId -- the one in preview -- plays
     *  from there with its fades, transitions and effects, as at a GO.
     *  @a layerId: only that layer (and its child layers) is taken back and
     *  played, the rest of the cue stays up; a layer carried in plays from
     *  where it was set. A hit plays over the cue under it, which stays
     *  up; a list's first cue starts from nothing.
     *  A preview all the way: no list steps, and the machinery and the
     *  hazards stay held as for any preview. False, with @a why, when there
     *  is nothing to replay. In showtreereplay.cpp. */
    bool replay(quint32 cueId, quint32 layerId = 0xFFFFFFFF, QString *why = nullptr);
    /** A board asks for Replay (the Update Cue key pressed without Shift):
     *  the cue in edit, by the Show Tree's own button when it is there
     *  (replayAsked()). False, with @a why, in Operate or with no cue. */
    bool askReplay(QString *why = nullptr);
    /** The key's light: a press would replay something now -- in Design, a
     *  cue (or hit) in edit that changes something. */
    bool canReplay() const;
    /** Refire by itself (Design; on unless turned off, this computer's
     *  setting): once a change stops for kAutoReplayMs, an effect that ends
     *  (Once, N times) plays again from its start over the look that is up,
     *  and a new fade time replays the cue in preview. A looping effect is
     *  never started again: it takes the change as it runs. */
    static bool autoReplay();
    void setAutoReplay(bool on);
    static constexpr int kAutoReplayMs = 500;
    /** An edit now is followed by a refire: on, and in Design. */
    bool refiresEdits() const;
    /** The runner's: effect look @a paletteId, playing now, was edited. */
    void effectEdited(quint32 paletteId);
    /** From the press until the cue's last fade is over. */
    bool isReplaying() const { return m_replayStage != ReplayStage::None; }
    /** How long the look before is on stage first, at least: a cue with no
     *  fade is still seen to come in. */
    static constexpr int kReplayBackMs = 400;
    bool previewHeld() const { return m_previewHeld; }

    /** Everything was just stopped (STOP ALL, ALL OFF, Fade and stop): the
     *  preview goes with it and stays off. A refresh of the selection
     *  (previewCue(): the Workbench's, the tab coming back, an edit baked)
     *  brings nothing back; what lets go is asking for the stage -- a cue
     *  picked (pickCue()), Play (resumePreview()), a GO -- or the mode
     *  changing. Nothing in Operate, where nothing previews. Call it once
     *  the functions were told to stop. UI thread. */
    void holdForStop();
    /** Rehearsal mode: the show has the stage, as in Operate, and a cue
     *  clicked never takes it (his rule 2026-12-23, "in design only"). Play
     *  (resumePreview()) still shows the cue in edit; the next cue clicked
     *  ends that and the show is on stage again. */
    bool picksStayOffStage() const;
    /** Rehearsal: cue @a cueId selected, not the one shown by Play -- or
     *  with a Solo playing -- the preview is held again. */
    void holdPicksOffStage(quint32 cueId);
    /** What is held stays held whatever is selected: until a pick, Play or
     *  GO after STOP ALL; until Play in Rehearsal; while a list runs after
     *  its GO. */
    bool previewStaysHeld() const;
    /** Stopped, and nothing asked for the stage since (holdForStop()). */
    bool stopHeld() const { return m_stopHeld; }

    /** Live / blind (docs/design/LIVE_BLIND.md): the user picked cue
     *  @a cueId -- a click in the tree, the Workbench following it, a cue
     *  clicked in the Run in Design. The latest action wins: a hold by a
     *  run lets go and, in Design, the cue plays (previewCue()). A refresh
     *  of the same selection (a rebuild, the tab coming back) is not a
     *  pick and calls previewCue(), which keeps the hold. */
    void pickCue(quint32 cueId);
    /** The cue last picked or previewed for editing -- what a Blind rig
     *  view shows. Kept when the preview stops (leaving the tab); invalid
     *  when none, or it was deleted. */
    quint32 editedCue() const;
    /** The cue in edit without playing it (Screens only, C): the Blind rig
     *  views follow it, the stage keeps what it had. */
    void markEdited(quint32 cueId) { setEditedCue(cueId); }
    /** What cue @a cueId puts on stage, as levels: fixture id -> one byte
     *  per channel (0 where it sets nothing). Its scenes' own values and
     *  static looks, intensities HTP between scenes and the rest the later
     *  scene's; effects and other functions are not drawn (their base
     *  only). For a Blind rig view; UI thread. */
    QHash<quint32, QByteArray> cueLevels(quint32 cueId) const;
    /** While one lives (on the thread that made it), resolvedCue(),
     *  cueLevels(cueId) and cueVirtualDimmers() each work a cue out once and
     *  answer again from that: for a reader that asks the same many times
     *  over and changes nothing in between (a board's refresh: on a show
     *  the February one's size every strip's lamp and line resolved the
     *  whole list again, 760 ms a turn, show copy walk 12-23). Nests. */
    class QLC_ENGINE_EXPORT ReadCache
    {
    public:
        explicit ReadCache(const ShowTreeController *st);
        ~ReadCache();
        ReadCache(const ReadCache &) = delete;
        ReadCache &operator=(const ReadCache &) = delete;
    private:
        const ShowTreeController *m_st;
    };

    /** cueLevels() of @a fixtures only: the same bytes for each of them,
     *  none for any other. A scene of the cue that sets none of them is
     *  never worked out, so asking about a few (the curtains, the hazards)
     *  costs what their own scenes cost, not every look of the cue. */
    QHash<quint32, QByteArray> cueLevels(quint32 cueId, const QSet<quint32> &fixtures) const;
    /** What scenes @a scenes put on @a fixtures together, laid as
     *  cueLevels() lays a cue's (a function that is no scene adds nothing).
     *  UI thread. */
    QHash<quint32, QByteArray> sceneLevels(const QList<quint32> &scenes, const QSet<quint32> &fixtures) const;
    /** A fixture's virtual dimmer in a cue (docs/design/VIRTUAL_DIMMER.md):
     *  the level its look's Dimmer gives it (0-255; 255 with none) and its
     *  colour emitters at full, before that level dims them. */
    struct VirtualDimmer
    {
        int level = 255;
        QHash<quint32, uchar> full;     //!< emitter channel -> value at full
    };
    /** Each fixture with no dimmer that cue @a cueId lights a colour on:
     *  its virtual dimmer there (as cueLevels() lays them; the highest
     *  level where two scenes light it). UI thread. */
    QHash<quint32, VirtualDimmer> cueVirtualDimmers(quint32 cueId) const;
    /** How many times cueLevels() has worked a cue out (a cost, counted
     *  for tests) */
    int cueLevelsWorkedOut() const { return m_cueLevelsWorkedOut; }
    /** How many scenes cueLevels() has worked out, both forms (a cost,
     *  counted for tests) */
    int sceneLevelsWorkedOut() const { return m_sceneLevelsWorkedOut; }
    /** How many times resolved() has resolved a list (a cost, counted for
     *  tests) */
    int listsResolved() const { return m_listsResolved; }

    /** A key or a board fires hit @a hitId in Design while the preview has
     *  the stage: the hit plays over the cue in edit, as a preview too --
     *  the machinery stays where it is, hazards stay off. (Started for real
     *  it would run underneath, where the edit hides it.) The hit in preview
     *  itself plays again from its start. False: no preview is on stage, so
     *  the caller fires it for real. Let go of by stopping its function
     *  (lookFunction()), or by the preview moving to another cue. */
    bool fireHitOverPreview(quint32 hitId);
    /** The key that fired @a hitId is let go of (its caller stops the hit's
     *  function): a hit still waiting to play again doesn't stay on. */
    void releaseFiredHit(quint32 hitId);
    /** The hits fired over the preview now, the newest last.
     *  previewChanged() when one starts or ends. */
    QList<quint32> firedHits() const { return m_firedHits; }
    /** The board's MUTE on a hit's strip (Design, as a layer's Mute: the
     *  preview's, nothing stored): hit @a hitId cut at once when it plays,
     *  and while muted a press fires nothing. Unmuted (@a on false): it
     *  fires again. previewChanged(). */
    void setPreviewHitMuted(quint32 hitId, bool on);
    bool isPreviewHitMuted(quint32 hitId) const { return m_mutedHits.contains(hitId); }
    /** The hit plays now (fired over the preview, or for real). */
    bool isHitRunning(quint32 hitId) const;
    /** Hit @a hitId stopped now in Design, whoever fired it (the board's
     *  MUTE, SOLO again). */
    void cutHit(quint32 hitId);

    /** The preview has the stage (Design, not Screens only, no GO took it). */
    bool isPreviewOnStage() const;
    /** What Fire Hit takes in turn. In Design, over the cue in preview: its
     *  hits (a sub-cue's: its cue's), else its song's, its list's, the
     *  production's, the Hits Everywhere; a hit in preview: that one. In
     *  Operate and after a GO: the armed hits (armedTier()). */
    QList<quint32> hitsToFire() const;
    /** The one a press fires now, and taken: the next press has the one
     *  after it. Another cue in edit, or a Replay, starts at H1 again.
     *  hitTurnChanged() when a press takes it or the turn starts again;
     *  previewChanged() when another cue (or a hit) is picked. */
    quint32 nextHitToFire() const;
    void hitTurnTaken();
    void restartHitTurn();
    /** Why there is none, in words. */
    QString noHitText() const;

    /* The hit buttons (HitButtons, owner 2026-12-24): one button, one hit. */
    /** What the button with job @a job (HitButtons::cueHit(), showHit())
     *  fires now. In Design, over the cue in preview: that cue's hit of the
     *  number, or the show's hit of the number that its cue plays under. In
     *  Operate and after a GO: the armed one (isHitArmed()). Invalid when
     *  there is none: never another hit in its place. */
    quint32 hitOnButton(int job) const;
    /** Why hitOnButton() has none, in words: "Cue 1.1.2 has no hit H3". */
    QString noHitOnButtonText(int job) const;
    /** The job of the button that fires hit @a hitId: its number at its cue,
     *  or the number a hit of the show keeps (ShowTree::Cue::hitButton). */
    int hitButtonJob(quint32 hitId) const;
    /** Hit @a hitId played while something is held (Fire Hit's key, the
     *  hit's button on the cue page): over the cue in preview, else for
     *  real. The release lets go -- a Runs Once effect plays to its end
     *  first, and a tap stays long enough to be seen (kHitTapMs). */
    bool pressHit(quint32 hitId);
    void releaseHit(quint32 hitId);
    /** Hit @a hitId, on already, was let go of: it plays to its end. */
    void playOutHit(quint32 hitId);
    bool isHitPlayingOut(quint32 hitId) const { return m_releasedHits.contains(hitId); }
    bool isHitOn(quint32 hitId) const;
    /** A tap of a Momentary key plays @a hitId to its end: it has an effect
     *  that runs once (or N times) and stops nothing dangerous late
     *  (owner 2026-12-23; hitStopsAtRelease()). */
    bool hitPlaysToEnd(quint32 hitId) const;
    /** @a hitId reaches a hazard, a laser, fog, machinery or a switch:
     *  letting go of its key always stops it at once. */
    bool hitStopsAtRelease(quint32 hitId) const;
    static constexpr int kHitTapMs = 200;

    /** A hit ends by itself (owner 2026-12-23: "a hit should have a
     *  lifetime"): it fades in, stays its Hold, plays a Runs Once effect to
     *  its end and a wave for one cycle at least, then fades out. A control
     *  that is held keeps it up past that, until it is let go of. A hit that
     *  hitStopsAtRelease() keeps its own rules: what started it stops it.
     *  Where hit @a hitId's Hold is not set: 0. */
    static uint hitHoldMs(const ShowTree::Cue &hit);
    /** How long @a hitId is up at least, its fade in included (its Runs
     *  Once effects aside: those end when they end). */
    uint hitLifeMs(quint32 hitId) const;
    /** @a who (a control) holds @a hitId up, until letHit(). Pressed while
     *  the hit is on, its time starts again. */
    void holdHit(quint32 hitId, const QString &who);
    void letHit(quint32 hitId, const QString &who);
    /** @a who lets go of every hit it holds. */
    void letHits(const QString &who);
    /** Function @a fid is a hit that plays out once let go of (a Flash
     *  button's release): lifeStep() stops it, not the caller. */
    bool hitPlaysOut(quint32 fid);
    /** @a hitId has a Hold, and is on until it is over. */
    bool hitHoldLeft(quint32 hitId) const;

signals:
    /** The preview started, stopped or moved to another cue. */
    void previewChanged();
    /** holdForStop() (@a on, each time), or what lets it go. */
    void stopHeldChanged(bool on);
    /** Replay pressed: cue (or hit) @a cueId, or its layer @a layerId
     *  (invalid: all of it), goes back and plays again. */
    void replayed(quint32 cueId, quint32 layerId);
    void autoReplayChanged(bool on);
    void replayAsked();
    /** editedCue() changed. */
    void editedCueChanged();
    /** Record Moves in Cue went on or off. */
    void recordingMovesChanged();
    /** Fire Hit's turn moved on (hitTurnTaken()) or started again
     *  (restartHitTurn()): nextHitToFire() may be another hit. */
    void hitTurnChanged();
    /** setPreviewTargetMove() showed a target elsewhere, or let go of it. */
    void previewTargetMovesChanged();
    /** A run took the stage (takeStageForRun()): whatever previews stops
     *  and holds; a listener that stopped something appends what to
     *  @a held (non-null; direct connections only). */
    void stageTakenForRun(QStringList *held);

private slots:
    void slotModeChanged();
    void slotTimerFunctionStarted(quint32 fid);
    void slotTimerFunctionStopped(quint32 fid);

private:
    friend class TrackBack_Test;
    friend class SteppedShow;
    /** Bring what runs in line with the wanted cue (after a bake, a mode
     *  change, the list starting or stopping). */
    void syncPreview();

    /** fireHitOverPreview(): its own parent, so letting go of the hit never
     *  stops what the preview plays. */
    static FunctionParent firedHitParent();
    /** Start @a hitId over the preview (its functions are not running). */
    void startFiredHit(quint32 hitId);
    /** Bring the fired hits in line with the preview: over another cue, or
     *  over none, they are let go of. */
    void syncFiredHits();
    /** Function @a fid stopped: a fired hit's, or one of its looks. */
    void firedHitStopped(quint32 fid);
    /** Let go of the edit's hold on the fired looks nothing in edit plays
     *  any more; @a stopped: one that has just ended (0xFFFFFFFF: none). */
    void releaseFiredLooks(quint32 stopped);
    QList<quint32> m_firedHits;
    QSet<quint32> m_mutedHits;          //!< setPreviewHitMuted(): Design only, never saved
    /** The scenes the fired hits put above the show (setEditOverride). */
    QSet<quint32> m_firedLooks;
    /** The cue the hits were fired over. */
    quint32 m_firedOver = 0xFFFFFFFF;
    /** The hit in preview, stopping to play again; and what waits for it. */
    quint32 m_refireHit = 0xFFFFFFFF;
    bool m_refireHeld = false;
    void startRefire(quint32 hitId);
    void refireStep();
    QTimer *m_refireTimer = nullptr;
    /** hitsToFire() as the turn counts in it, over which cue, and where it is. */
    QList<quint32> m_turnHits;
    quint32 m_turnCue = 0xFFFFFFFF;
    int m_turn = 0;
    int hitTurnIn(const QList<quint32> &hits) const;
    /** When each pressed hit was pressed (ms on m_pressClock), until it is let go of. */
    QHash<quint32, qint64> m_pressedHits;
    QSet<quint32> m_releasedHits;       ///< released, on until its effect or kHitTapMs is over
    ShowClock m_pressClock;
    QTimer *m_releaseTimer = nullptr;
    void releaseStep();
    void letGoOfHit(quint32 hitId);
    /** The hits running, each with when its time began (on its collection's
     *  own clock); not those the lifetime leaves alone. */
    QHash<quint32, quint32> m_hitLives;
    QHash<quint32, QSet<QString>> m_hitHolds;   ///< holdHit(): who holds it
    QTimer *m_lifeTimer = nullptr;
    bool hitStarted(quint32 fid);
    void hitStopped(quint32 fid);
    /** Its time starts again, on already. */
    void hitAgain(quint32 hitId);
    /** @a hitId is not over yet, held or not. */
    bool isHitLiving(quint32 hitId) const;
    void lifeStep();
    /** Hit @a hitId from its start, as a tap on its key plays it. */
    bool replayHit(quint32 hitId);
    /** What the hit in edit plays, as checkCueTimes() last saw it. */
    QString m_hitSignature;

    quint32 m_previewCue = 0xFFFFFFFF;
    /** The cue (never a hit) last up in Design: what a hit picked next
     *  plays over (cueUnderHit()). Invalid once a run took the stage. */
    quint32 m_upCue = 0xFFFFFFFF;
    /** setPreviewSolo(): the cue and its layer soloed. */
    quint32 m_soloCue = 0xFFFFFFFF;
    quint32 m_soloLayer = 0xFFFFFFFF;
    /** What of @a want (cue @a cueId's functions) its solo layer plays. */
    QList<quint32> soloFunctions(quint32 cueId, const QList<quint32> &want) const;
    /** setPreviewMute(): the cue and its layers muted. */
    quint32 m_muteCue = 0xFFFFFFFF;
    QSet<quint32> m_muteLayers;
    /** The functions layer @a layerId of cue @a cueId and its child layers
     *  bake to; @a found false when it is not a layer of the cue. */
    QSet<quint32> layerFunctions(quint32 cueId, quint32 layerId, bool *found) const;
    /** editedCue(). */
    quint32 m_editedCue = 0xFFFFFFFF;
    quint32 m_movesCue = 0xFFFFFFFF;    //!< movesCue()
    /** setPreviewTargetMove(): the cue, and how far each target goes. */
    quint32 m_partCue = 0xFFFFFFFF;
    struct PartMove
    {
        qreal fraction = 1;
        bool dragged = false;           //!< at @c state, not a fraction of the move
        StageTarget::Blocked state;
    };
    QHash<quint32, PartMove> m_partMoves;
    /** The move of @a t in cue @a cueId is its own, and that cue previews in Design. */
    bool mayPreviewMove(quint32 cueId, const StageTarget *t) const;
    /** The cue that put @a t in @a state, going back from cue @a cueId (not
     *  itself); @a n: how many cues back. Invalid: none. */
    quint32 cueThatMoved(quint32 cueId, const StageTarget *t, const StageTarget::Blocked &state, int *n) const;
    QTimer *m_partTimer = nullptr;      //!< tells the views, once for a fast fader
    /** syncPreview(): show the part moves again, or let go of them. */
    void syncPartMoves();
    /** Targets @a ids moved in the preview: lights re-aim now, views soon. */
    void partMoved(const QSet<quint32> &ids);
    void setEditedCue(quint32 cueId);
    /** A run took the stage: the preview stays off until Play. */
    bool m_previewHeld = false;
    bool m_stopHeld = false;                //!< holdForStop()
    void releaseStopHold();
    PreviewState m_previewState = PreviewState::Off;
    QList<quint32> m_previewRunning;
    /** replay(): the look before is up, then the cue plays. */
    enum class ReplayStage { None, Back, Forward };
    ReplayStage m_replayStage = ReplayStage::None;
    quint32 m_replayCue = 0xFFFFFFFF;
    uint m_replayFadeIn = 0;
    uint m_replayFadeOut = 0;
    int m_replayFadeShape = 0;
    uint m_replayBaseFadeOut = 0;       //!< the look before goes over its own cue's fade out
    QList<quint32> m_replayBase;        //!< what is on stage before
    QSet<quint32> m_replaySet;          //!< what plays from its start
    QSet<quint32> m_replaySnapped;      //!< Scene::setSnap() on
    QSet<quint32> m_replayFaded;        //!< started with the cue's fades
    ShowClock m_replayClock;
    int m_replayForwardMs = 0;
    bool m_replayOff = false;           //!< what replays was off at the last look
    QTimer *m_replayTimer = nullptr;
    /** Refire by itself: what changed since the last one. */
    QTimer *m_settleTimer = nullptr;
    ShowClock m_settleClock;            // since the last change
    QSet<quint32> m_settleEffects;      //!< effect looks edited
    bool m_settleCue = false;           //!< the cue's times were
    quint32 m_timesCue = 0xFFFFFFFF;    //!< whose m_times are
    QHash<QString, QList<qint64>> m_times;
    /** The fade times cue @a cueId and its layers' looks play with. */
    QHash<QString, QList<qint64>> cueTimes(quint32 cueId) const;
    /** The tree changed, or another cue is in preview: a time of the cue
     *  that was there before and is another now asks for a replay. */
    void checkCueTimes();
    void armRefire();
    void slotSettled();
    /** The cue GO would leave to come to @a cueId (its last sub-cue, if it
     *  has any; the parent, for a first sub-cue); invalid: none. */
    quint32 cueBefore(quint32 cueId) const;
    void slotReplayTick();
    /** Done, or something else took the preview: back to a plain one. */
    void endReplay();
    /** syncPreview()'s: what it wants while a replay runs. */
    void replayWant(PreviewState state, QList<quint32> *want);
    /** syncPreview()'s: start and stop one of its functions. */
    void startPreviewed(Function *f);
    void stopPreviewed(Function *f);
    /** Hold (or let go of) the running lists' cues off stage, as
     *  runHeldOffStage() says (Universe::setFunctionsHeld,
     *  EffectScriptRunner::setScenesOffStage). UI thread; nothing per tick. */
    void syncRunHold();
    /** Q350: the preview on stage in Design holds the stage machinery
     *  where it is (OutputRuleKeeper::holdMachineryForEdit()) and tells it
     *  where the cue in edit puts it; anything else lets it go. */
    void syncMachineryHold(PreviewState state);
    /** How long a held curtain takes to go back to what plays when no cue
     *  says (a cue with no fade): its usual travel, never a jump */
    static constexpr int kMachineryGlideMs = 2000;
    /** Where cue @p cueId leaves fixture @p fixtureId, tracked: its own
     *  levels there, else the nearest cue before it in its list that sets
     *  it (LTP: a curtain stays where it was sent); a sub-cue then goes on
     *  to its cue, a hit to the cue under it. Empty: none does. */
    QByteArray trackedFixtureLevels(quint32 cueId, quint32 fixtureId) const;
    /** The same for several fixtures at once: each cue's levels worked out
     *  once, walking back only as far as the last of them needs */
    QHash<quint32, QByteArray> trackedFixtureLevels(quint32 cueId, const QList<quint32> &fixtureIds) const;
    /** The cue the machinery is held for; how long its release takes (-1:
     *  that cue's fade; a GO sets the fade of the cue it plays) */
    quint32 m_machineryCue = 0xFFFFFFFF;
    mutable int m_cueLevelsWorkedOut = 0;
    mutable int m_sceneLevelsWorkedOut = 0;
    mutable int m_listsResolved = 0;
    /** ReadCache: how deep, on which thread, and what it has worked out */
    mutable int m_readCacheDepth = 0;
    mutable const void *m_readCacheThread = nullptr;
    mutable QHash<quint32, QList<ShowTree::ResolvedCue>> m_readResolved;
    mutable QHash<quint32, QHash<quint32, QByteArray>> m_readLevels;
    mutable QHash<quint32, QHash<quint32, VirtualDimmer>> m_readDimmers;
    bool readCached() const;
    int m_machineryGlide = -1;
    QSet<quint32> m_runMuted;
    bool m_soloPlaying = false;
    quint32 m_soloFunction = 0xFFFFFFFF;
    QString m_soloName;
    quint32 m_soloPlayingCue = 0xFFFFFFFF;
    /** Sweeps, by a bake, the generated scenes the preview let go of. */
    QTimer *m_sweepTimer = nullptr;
    /** Brings every picked Stage Group up to the plot; true if one differs. */
    bool refreshStagePicks();
    /** Bakes again when one did (Design only). */
    void followStageGroups();
    /** What followStageGroups() is about to change in cues. */
    QList<StageChange> pendingStageChanges() const;
    void keepStageLights(const StageChange &change);
    std::function<StageAnswer(const QList<StageChange> &)> m_stageAsker;
    bool m_askingStage = false;
    QTimer *m_stagePickTimer = nullptr;

    /************************************************************************
     * Import (§7)
     ************************************************************************/
public:
    struct ImportReport
    {
        quint32 production = 0xFFFFFFFF;
        quint32 list = 0xFFFFFFFF;
        int cues = 0;
        int layers = 0;             //!< scenes read into layers
        int opaqueLayers = 0;       //!< functions kept as they are
        int includes = 0;
        int generatedScenes = 0;    //!< distinct scenes the list bakes to
        QStringList opaqueReasons;  //!< "BackStage: has raw channel values"
        /** Cues where two scenes set the same target: the chaser ran both
         *  (intensity HTP); the tree keeps the later one's values. */
        QStringList htpConflicts;
        /** Cues made to mix (Cue::mixOverlap) because an include at full
         *  beside the cue's own scenes would, under the tree's rule, play
         *  differently from the chaser: one line each, with how many
         *  channels the rule would change. Their two-scene conflicts are
         *  not in @a htpConflicts (they play as the chaser did). */
        QStringList mixedIncludes;
        QStringList notes;
        /** The same-output check (W0), as Convert's: what each cue would
         *  put out statically against the chaser's step. Cues checked,
         *  channels that differ in all, and one line per cue that does. */
        int checkedCues = 0;
        int differChannels = 0;
        QStringList differCues;
        /** W5: collections inside a step that are no step themselves, read
         *  into the cue's layers (@a flattened) or left out because they
         *  play nothing (@a dropped); one line each in @a flattenNotes. */
        int flattened = 0;
        int dropped = 0;
        QStringList flattenNotes;
        /** W5, Import in place: the originals filed under Imported/…, and
         *  the Show timelines that played the chaser and play the list now. */
        int filed = 0;
        QStringList timelines;
        /** The same function (a scene, a nested collection's member, an
         *  effect) or the cue before's collection in consecutive steps: set
         *  in the first cue, tracked through the rest, released where it
         *  stops (trackRepeats). Cues that track, layers and includes no
         *  longer repeated, releases made; one line per cue that tracks. */
        int trackingCues = 0;
        int trackedLayers = 0;
        int trackedIncludes = 0;
        int trackReleases = 0;
        QStringList trackNotes;
    };

    /** Import @a chaserId as a cue list in a new production (D12): each
     *  step a cue, each scene of targets + palettes a layer, a collection
     *  that is another step's an include, anything else an opaque function
     *  layer. Non-tracking, so it plays as the chaser did. The original is
     *  untouched. One undo step. */
    ImportReport importChaser(quint32 chaserId);

    /** Read @a scene as a layer; false (and @a why) when it can't be read
     *  without changing what it plays. */
    bool sceneToLayer(const Scene *scene, ShowTree::Layer *layer, QString *why) const;

    /** Whether two look stacks play the same: the same colours in the same
     *  order, the same other static looks, the same effects in the same
     *  order each with the same own looks. */
    bool playsTheSame(const QList<quint32> &a, const QList<quint32> &b) const;

    /** The import's same-output check (W0): each cue of @a listId against
     *  step i of @a chaserId, statically -- every channel the step's scenes
     *  set (a Collection's members as it runs them: HTP on intensity, else
     *  the later one), against staticCueOutput(). Effects (EFX, RGB Matrix,
     *  effect palettes) are left out on both sides; fade times too. The
     *  number of channels that differ; @a lines gets a line per cue that
     *  differs, @a checked the cues compared. */
    int importDifferences(quint32 chaserId, quint32 listId, QStringList *lines = nullptr,
                          int *checked = nullptr) const;
    /** The same for a list that isn't in the tree (yet): a planned import. */
    int importDifferences(quint32 chaserId, const ShowTree::CueList &list, QStringList *lines = nullptr,
                          int *checked = nullptr) const;

private:
    /** What importChaser() makes of @a chaserId, without changing anything:
     *  the list (its node ids from @a nextId) and the report, the
     *  same-output check not yet run. False: not a chaser. */
    bool buildImport(quint32 chaserId, ShowTree::CueList *list, ImportReport *report,
                     const std::function<quint32()> &nextId) const;
    /** The import's tracking reading: a layer made from the same function
     *  (@a origin: layer id -> function) as one the cue before puts on
     *  stage, or an include of what the cue before already plays, is set
     *  only where it starts and tracks on; what the cue before plays that
     *  this cue doesn't is released there. Cue by cue, each kept only
     *  where every cue still plays exactly what it did (else the cue
     *  stays Block and repeats it). The list is made Tracking when any
     *  cue tracks; the first cue stays Block. */
    void trackRepeats(ShowTree::CueList &list, const QHash<quint32, quint32> &origin, ImportReport &report,
                      const std::function<quint32()> &nextId) const;

    /************************************************************************
     * The bridge (W5): an old show into the tree -- and back
     ************************************************************************/
public:
    /** What a chaser is used as (docs/design/WORKFLOW_DESIGN.md §3.2, §3.5). */
    enum class ChaserKind
    {
        CueList,    //!< manual: waits for GO, notes, cue numbers, show control, a VC Cue List
        Effect      //!< loops on its own: strobes, chases, sweeps -- stays a function
    };
    struct ChaserClass
    {
        ChaserKind kind = ChaserKind::Effect;
        QStringList why;            //!< "waits for GO on 7 of 7 steps", "loops every 0.5 s"
    };
    /** Tell a cue-list chaser from an effect chaser, by how it runs: any
     *  step waiting for GO, a note or cue number, a cue-list number, the
     *  show's main cue list or a VC Cue List playing it (@a vcCueList: the
     *  UI knows) make a cue list; a chaser that only loops on its own,
     *  timed, is an effect. */
    ChaserClass classifyChaser(quint32 chaserId, bool vcCueList = false) const;
    /** The chasers an old show could convert: its own (not the tree's, not
     *  already imported in place), by name. */
    QList<quint32> convertibleChasers() const;
    /** Why chaser @a chaserId can't be sent to the Show Tree (Build's Send
     *  to Show Tree…): not a chaser, the tree's own, or imported in place
     *  already. Empty: it can. */
    QString whyNotSend(quint32 chaserId) const;
    /** What Import would make of @a chaserId, without changing anything:
     *  the report with its same-output check (and the list, @a list). */
    ImportReport planImport(quint32 chaserId, ShowTree::CueList *list = nullptr) const;

    /** Import in place (W5): importChaser(), then fileOriginals() in the
     *  same undo step. What fires the chaser is the UI's to move
     *  (ImportSheet::planRepoint), attached to that step too. */
    ImportReport importInPlace(quint32 chaserId);
    /** File what list @a listId was imported from: its source chaser, and
     *  the collections and scenes only it uses that the list doesn't play
     *  as they are, under "Imported/<chaser> (originals)" -- each one's
     *  folder kept in the list (Restore original puts them back), the list
     *  marked in place. A Show timeline that played the chaser plays the
     *  list from now on. Part of the last undo step (call it right after
     *  the import). The number filed (0: nothing, or not an import). */
    int fileOriginals(quint32 listId);
    /** What fileOriginals() would file, without changing anything; the
     *  Show timelines it would point at the list in @a timelines. */
    QList<quint32> originalsOf(quint32 listId, QList<quint32> *timelines = nullptr) const;
    /** The timelines the last fileOriginals() pointed at the list. */
    QList<quint32> lastTimelines() const { return m_lastTimelines; }
    /** "Imported/Full Show (originals)" */
    static QString originalsFolder(const QString &chaserName);
    /** The in-place list that filed @a functionId (invalid: none). */
    quint32 importedInto(quint32 functionId) const;
    /** An original Import in place keeps for Restore original that the
     *  list doesn't play (Q141): its source chaser, and what only that
     *  chaser plays and no cue plays as it is -- what Capture into palettes
     *  left behind too, filed or not. Its in-place list (invalid: not an
     *  original); @a cueId: the cue that stands for it (by the step's cue
     *  number, else its position; invalid: none, or the chaser itself).
     *  View only: editing it would not change what plays. */
    quint32 originalFor(quint32 functionId, quint32 *cueId = nullptr) const;
    /** "Original from the import, kept for Restore original." */
    static QString originalText();
    /** Where an original's show is edited: "The show plays the Show
     *  Tree's cue list X; edit cue 6.1 Backout there." Empty: not one. */
    QString originalWhere(quint32 functionId) const;
    /** Why @a functionId is edited in the tree, not where it is: lockedText()
     *  for a generated function, originalText() and originalWhere() for an
     *  original. Empty: neither (it is the user's to edit). */
    QString lockedTextFor(quint32 functionId) const;
    /** Generated, or an original kept for Restore original. */
    bool isLocked(quint32 functionId) const;
    /** Whether Restore original can run on @a listId (@a why: not). */
    bool canRestoreOriginal(quint32 listId, QString *why = nullptr) const;
    /** Restore original: the list (its production too, when it has no
     *  other list) leaves the tree and the originals go back to their
     *  folders. Edits made to the list since go with it. One undo step;
     *  what fires the list is the UI's to move back (attachToLastStep). */
    bool restoreOriginal(quint32 listId, QString *why = nullptr);

    /** Capture into palettes (W5): a scene of raw channel values read as
     *  layers of groups / fixtures + palettes, checked channel for
     *  channel. The scene itself is never changed. */
    struct CapturePalette
    {
        QLCPalette::PaletteType type = QLCPalette::Undefined;
        QVariantList values;
        quint32 reuse = 0xFFFFFFFF;     //!< a named palette that plays it already
        QString name;                   //!< the reused one's, or the new one's
    };
    struct CaptureLayer
    {
        ShowTree::Target target;
        QMap<QString, int> looks;       //!< key -> index in CapturePlan::palettes
    };
    struct CapturePlan
    {
        bool ok = false;
        QString why;                    //!< not ok: why not
        quint32 scene = 0xFFFFFFFF;
        QList<CapturePalette> palettes;
        QList<CaptureLayer> layers;
        int capturedChannels = 0;
        /** What no palette plays exactly: kept raw, in a scene of their own
         *  ("Wash-Red (rest)") played beside the new layers. */
        QList<SceneValue> leftovers;
        QStringList leftoverLines;      //!< "LM70 #1: Effects 255"
        /** Where the tree plays the scene as it is: (list, cue). */
        QList<QPair<quint32, quint32>> uses;
        // After captureIntoPalettes():
        int captured = 0;               //!< uses now playing the layers
        QStringList kept;               //!< uses left raw, and why
        int differChannels = 0;         //!< in the cues captured: 0 by construction
        QList<quint32> made;            //!< new palettes
        quint32 rest = 0xFFFFFFFF;      //!< the leftovers' scene
    };
    /** Plan Capture into palettes for raw scene @a sceneId: per fixture,
     *  the Dimmer, Colour, Position and Gobo looks that put out exactly its
     *  values (an intensity channel a look sets to 0 that the scene leaves
     *  alone adds nothing); palettes reused by value, else named as the
     *  show names its own; fixtures with the same looks one layer (a group
     *  when one has exactly them). Nothing is changed. */
    CapturePlan planCapture(quint32 sceneId) const;
    /** Apply it where the tree plays the scene as it is: each such layer
     *  becomes the plan's layers (+ the rest as a raw scene), kept only
     *  where every cue of its list then puts out what it did (else that
     *  use stays raw, said in @a plan->kept). One undo step. False:
     *  nothing captured. */
    bool captureIntoPalettes(quint32 sceneId, CapturePlan *plan = nullptr);

private:
    QList<quint32> m_lastTimelines;
    /** What of @a list's source chaser only the chaser plays and the tree
     *  doesn't play as it is (originalsOf(), originalFor()); the Show
     *  timelines that play the chaser in @a timelines. */
    QSet<quint32> unplayedOriginals(const ShowTree::CueList &list, QSet<quint32> *timelines) const;
    /** m_originals brought up to date. */
    void refreshOriginals() const;
    /** originalFor(): function -> (its in-place list, its cue). */
    mutable QHash<quint32, QPair<quint32, quint32>> m_originals;
    mutable QList<quint32> m_originalsKey;
    mutable bool m_originalsStale = true;

    /************************************************************************
     * Load & save
     ************************************************************************/
public:
    bool loadXML(QXmlStreamReader &root);
    void saveXML(QXmlStreamWriter *doc) const;
    void reset();

private slots:
    void slotFunctionRemoved(quint32 fid);
    void slotPaletteRemoved(quint32 pid);

signals:
    /** The tree changed (an edit, undo, load). */
    void changed();
    /** One undo step was made (not an undo or a redo of one), from @a before:
     *  after changed(). What a line would have said it is read from the two
     *  (ShowTreeCommand::typedChange()). */
    void edited(const QList<ShowTree::Production> &before);

private:
    void loadState(QXmlStreamReader &root, bool snapshot);
    void saveState(QXmlStreamWriter *doc, bool snapshot) const;

    ShowTree::Cue *findCue(quint32 cueId, ShowTree::CueList **list = nullptr);

    /** After an edit (@a before, @a after): a use of a reusable that the
     *  edit changed gives the reusable its content, and every other use
     *  takes it (P4). Uses the edit didn't touch take the reusable's. */
    void syncReusables(const QList<ShowTree::Production> &before, QList<ShowTree::Production> &after);
    QList<ShowTree::ReusableLayer> m_reusableLayers;
    QList<ShowTree::ReusableCue> m_reusableCues;
    QList<ShowTree::ReusableLayer> m_batchReusableLayers;
    QList<ShowTree::ReusableCue> m_batchReusableCues;
    /** Functions a list Detach handed over (chaser, collections, scenes):
     *  an undo past it takes them back, a redo hands them over again. */
    QSet<quint32> m_detachedLists;
    QSet<quint32> m_snapshotDetachedLists;
    bool m_snapshotHasDetachedLists = false;
    /** Hand generated function @a id over to the show (no longer the tree's). */
    void handOver(quint32 id);
    /** handOver() but its one-offs: releaseOneOffs() once for all. */
    void handOverOnly(quint32 id);
    /** Scenes @a ids, handed over, make the one-offs they play the show's
     *  palettes: the same ones where the tree (@a after, and the scenes it
     *  still generates) no longer plays them, else their own copies. */
    void releaseOneOffs(const QList<quint32> &ids, const QList<ShowTree::Production> &after);
    /** Detach (open 19): a scene of @a collectionId another list still
     *  plays is copied, and the copy put in its place, so the detached
     *  chaser is its own from the start. The copies' ids into @a made. */
    void copySharedScenes(quint32 collectionId, QList<quint32> *made);
    /** After a snapshot is read: take back what a list Detach handed over
     *  that the snapshot's state didn't have, hand over what it did. */
    void applyDetachedLists();
    /** Whether a function the tree didn't generate plays generated @a id. */
    bool usedOutsideTree(quint32 id);

    /** Run @a change on the group sets as one undo step, then bake. */
    bool editSets(const QString &label, const std::function<bool(QList<ShowTree::GroupSet> &)> &change);
    QList<ShowTree::GroupSet> m_groupSets;
    QList<ShowTree::GroupSet> m_batchSets;

    /** Named palettes a command made: reusable once it succeeds. */
    QList<quint32> m_batchNamed;
    /** Fixture groups made or changed in the batch (noteGroupStep): one
     *  undoes (true) or redoes (false) each. */
    QList<std::function<void(bool undone)>> m_batchGroups;
    int m_batchDepth = 0;
    friend class ShowTreeByHand;
    bool mayEdit();
    std::function<bool()> m_editAsker;
    int m_byHand = 0;                  //!< in a call made through a ShowTreeByHand
    int m_neverAsk = 0;                //!< NeverAsk
    int m_typedEdits = 0;              //!< TypedEdits
    bool m_typedRefused = false;
    bool m_operateEdits = false;       //!< yes was said, until Operate is left
    bool m_askingToEdit = false;
    bool m_editRefused = false;        //!< no was said: for the rest of this click
    QString m_batchLabel;
    QByteArray m_batchBefore;
    QList<ShowTree::Production> m_batchProductions;
    bool m_batchChanged = false;
    QList<quint32> m_lastChanged;

    /************************************************************************
     * Notes beside the tree (Q212, showtreenotes.cpp)
     ************************************************************************/
public:
    /** The notes on @a kind @a target, newest first (a cue's own note, from
     *  before notes had dates, last). */
    QList<ShowTree::Note> notes(ShowTree::NoteKind kind, quint32 target) const;
    /** What the Notes pane shows for a cue and a printout of it should
     *  too: the notes on the cue itself (its own note among them), then
     *  those on its layers, each group newest first. */
    QList<ShowTree::Note> notesOfCue(quint32 cueId) const;
    /** Every note on something that is still there, newest first. */
    QList<ShowTree::Note> allNotes() const;
    const ShowTree::Note *note(quint32 noteId) const;
    /** How many notes @a kind @a target has, and how many are open. */
    int noteCount(ShowTree::NoteKind kind, quint32 target, int *open = nullptr) const;
    /** The newest note on @a kind @a target (null: none). */
    const ShowTree::Note *latestNote(ShowTree::NoteKind kind, quint32 target) const;
    /** Whether a note's item is still there (a deleted cue's notes are kept
     *  for its undo, and not saved). */
    bool noteTargetExists(const ShowTree::Note &note) const;
    /** The notes on layers go to the ones copied from them (@a to: layer ->
     *  copy), when the layers themselves are about to go. Part of a batch. */
    void moveLayerNotes(const QHash<quint32, quint32> &to);
    /** Plain-text notes on a show (list) or one of its song sections: the
     *  first entry of the Notes pane, kept in step both ways, one undo
     *  step. Empty text clears it. */
    bool setListNote(quint32 listId, const QString &text);
    bool setSectionNote(quint32 listId, const ShowTree::Section &section, const QString &text);
    /** What a person reads for a note's item: "Cue 1.0.2 Opener", "Layer
     *  Towers (cue 1.0.2)", "List Main", "Palette Blue". */
    QString noteTargetLabel(const ShowTree::Note &note) const;
    /** A new note on @a kind @a target (a layer: in cue @a layerCue; any
     *  other: ignored), open, dated now, by @a author (empty: the "Your
     *  name" setting, else the account). One undo step. Invalid: no such
     *  item, or nothing to say (no text and no view). */
    quint32 addNote(ShowTree::NoteKind kind, quint32 target, const QString &text,
                    const ShowTree::NoteView &view = ShowTree::NoteView(),
                    quint32 layerCue = 0xFFFFFFFF, const QString &author = QString());
    /** Edit, tick, snapshot or remove a note: one undo step each; false when
     *  nothing changed. A cue's own note entry edits the cue's note. */
    bool setNoteText(quint32 noteId, const QString &text);
    bool setNoteDone(quint32 noteId, bool done);
    bool setNoteView(quint32 noteId, const ShowTree::NoteView &view);
    bool removeNote(quint32 noteId);
    /** Keep a snapshot's picture (JPEG or PNG bytes): its id, the same for
     *  the same bytes. Pictures are kept apart from the undo steps (they
     *  never change), and only those a note uses are saved. */
    QString addNoteImage(const QByteArray &bytes);
    QByteArray noteImage(const QString &id) const;
    /** The bytes the saved show's pictures take (base64 adds a third). */
    qint64 noteImageBytes() const;
    /** Past this, the notes pane warns that the pictures make the show
     *  file big (4 MB). */
    static qint64 noteImageWarnBytes() { return qint64(4) * 1024 * 1024; }

signals:
    /** A note was added, edited, ticked or removed (also on undo/redo,
     *  with changed()). */
    void notesChanged();

private:
    /** Run @a change on the notes (and the tree, for a cue note or Needs
     *  work) as one undo step; bakes only when a cue's note changed. */
    bool editNotes(const QString &label,
                   const std::function<bool(QList<ShowTree::Note> &, QList<ShowTree::Production> &)> &change);
    /** A cue's note and its entry, Needs work and the open notes, kept in
     *  step after an edit of the tree (and on load): a cue note with no
     *  entry gets one, Needs work with no open note gets one, an open note
     *  sets Needs work. */
    void syncCueNotes(QList<ShowTree::Production> &ps);
    /** After a notes edit: Needs work is "has an open note". */
    void syncNeedsWork(QList<ShowTree::Production> &ps) const;
    void saveNotes(QXmlStreamWriter *doc, bool snapshot) const;
    void loadNotes(QXmlStreamReader &root);
    void loadNoteImage(QXmlStreamReader &root);
    QList<ShowTree::Note> m_notes;
    /** After an edit: a section whose cues' first-level number changed takes
     *  its name, start and note to the new key (same undo step). Returns the
     *  keys that already had a head: both kept. */
    QStringList rekeySections(const QList<ShowTree::Production> &old, QList<ShowTree::Production> &work);
    /** After an edit (Q422): a hit in a song follows its song as the song's
     *  name does (rekeySections(): the song's first cue now has another
     *  key), and a song that is gone (its cues, its list's numbering, its
     *  Manual head) takes its hits up to the list -- the list gone, to the
     *  production. Same undo step. */
    static void followSongHits(const QList<ShowTree::Production> &old, QList<ShowTree::Production> &work);
    /** Every cue's hit has a number of its own there (ShowTree::Cue::hitNo):
     *  those of @a old keep theirs, a new one that has none, or another's,
     *  takes the next. The hits that are not a cue's are numbered the same
     *  way per Hits section, for the "Hit 4" one without a name goes by. */
    static void numberHits(const QList<ShowTree::Production> &old, QList<ShowTree::Production> &work);
    /** Every hit that is not a cue's keeps a button number of its own
     *  (ShowTree::Cue::hitButton): one that has it from before stays, a new
     *  one takes the lowest that no hit live beside it has. */
    static void numberHitButtons(const QList<ShowTree::Production> &old, QList<ShowTree::Production> &work);
    void remapLegacySectionNotes();
    /** Clashing keys of edits not yet announced (a batch tells at its end). */
    QStringList m_clashKeys;
    void flushClashes();
    void writeOwnNote(QList<ShowTree::Production> &ps, const ShowTree::Note &n, const QString &text);
    int sectionOfNote(const ShowTree::Note &n) const;
    QList<ShowTree::Note> m_batchNotes;
    QHash<QString, QByteArray> m_noteImages;

private:
    /** The merges above: what the change does to the tree, with its undo
     *  label. @a keepFirst: the first layer's place and name. @a into: each
     *  layer that goes and the one it went into, once the change has run.
     *  False: refused before it was tried. */
    bool mergeChange(quint32 cueId, const QList<quint32> &layerIds, bool keepFirst, QString *label,
                     std::function<bool(QList<ShowTree::Production> &, QString *)> *change, QString *why,
                     QHash<quint32, quint32> *into = nullptr) const;
    quint32 mergeAs(quint32 cueId, const QList<quint32> &layerIds, bool keepFirst, QString *why);
    Doc *m_doc;
    /** listTimecodeArm() */
    QHash<quint32, quint32> m_tcArm;
    QList<ShowTree::Production> m_productions;
    quint32 m_nextId = 1;
    bool m_baking = false;
    bool m_webEdited = false;          //!< webEdited()
    /** Name @a f, a function bake() made. A show read with its sub-cues'
     *  functions named as before 0.7's S ("4.1-Stomp") keeps those names
     *  until something in it is changed: a bake comes with no edit too (a
     *  refused line, a try let go of), and would change the show unsaid. */
    void nameGenerated(Function *f, const QString &name);
    bool m_namesAsRead = false;        //!< read, and nothing changed since
    bool m_webEditsRebuilt = false;    //!< webEditsRebuilt()
};

/**
 * The Show Tree, as the parts of the window hold it that a person edits cues
 * in: a pointer that says so for as long as each call made through it runs,
 * so that the controller can ask first in Operate (operateEditQuestion())
 * whichever of the calls it is.
 */
class ShowTreeByHand
{
public:
    ShowTreeByHand(ShowTreeController *st = nullptr) : m_st(st) {}

    class Call
    {
    public:
        explicit Call(ShowTreeController *st) : m_st(st) { if (st != nullptr) ++st->m_byHand; }
        ~Call() { if (!m_st.isNull()) --m_st->m_byHand; }
        ShowTreeController *operator->() const { return m_st.data(); }

    private:
        Q_DISABLE_COPY(Call)
        QPointer<ShowTreeController> m_st;
    };
    Call operator->() const { return Call(m_st.data()); }
    operator ShowTreeController *() const { return m_st.data(); }
    ShowTreeController *data() const { return m_st.data(); }
    bool isNull() const { return m_st.isNull(); }

private:
    QPointer<ShowTreeController> m_st;
};

/** @} */

#endif
