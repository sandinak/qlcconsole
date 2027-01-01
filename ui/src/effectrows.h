/*
  Q Light Controller Plus
  effectrows.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef EFFECTROWS_H
#define EFFECTROWS_H

#include <QCoreApplication>
#include <QColor>
#include <QHash>
#include <QList>
#include <QString>

#include <functional>

#include "effectscript.h"
#include "showtreemodel.h"

class QLCPalette;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The rows under an effect on a Show Tree layer page, as a line aim's
 * Spread / Grouping / Cross sit under its Position: what the effect runs on
 * (by group, with how many of them can run it), what it moves, its colours,
 * and each of its settings with where the value comes from -- this cue's
 * own, the effect palette's, its preset's, the script's default, carried
 * in from an earlier cue. So a person sees what they are about to adjust.
 *
 * A setting set here (setParam()) is this cue's own: an effect that is the
 * cue's own one-off changes in place; a shared effect palette, or one
 * carried in, is copied into a one-off for this cue first -- the palette
 * and its other cues keep theirs. One undo step either way.
 */
class EffectRows
{
    Q_DECLARE_TR_FUNCTIONS(EffectRows)

public:
    struct Row
    {
        QString id;             //!< "runsOn", "moves", "colours", "runs", "keepsUp", or the param's name
        QString label;          //!< "Runs on", "Chase speed"
        QString text;           //!< "Towers · 12 fixtures", "3"
        QString origin;         //!< empty: this cue's own; else where it comes from
        QString tip;
        bool inherited = false; //!< grey and italic
        /** A script parameter that can be set here (numbers and lists). */
        bool editable = false;
        EffectScript::ParamDef def;
        double value = 0.0;
        /** The script's cycle rate (effect.cycleParam: "Cycles per second"). */
        bool cycleRate = false;
        /** Why it doesn't count now (another of its settings decides --
         *  "Set by Framing: Waist Up", EffectScript activeWhen); empty: it
         *  does. Shown greyed with this, as the Look Editor shows it. */
        QString inactive;
        /** "scope": the shared effect palette a change can go to
         *  (Everywhere); "fork": the palette this one-off was forked from;
         *  "frontBehind": the effect's two colours, in order (up to two),
         *  called colourNames (Fire Spread's Front and Behind, Ring's Ring
         *  and Tail); "startsFrom": the stage target (none: noTarget). */
        QList<quint32> palettes;
        QStringList colourNames;
        quint32 targetId = 0xFFFFFFFF;
        /** "startsFrom", "thrownFrom": what having no target is called
         *  ("Centre stage" for a spread, "Nobody" for the person Catch
         *  follows, "Above the target" for a ball nobody throws). */
        QString noTarget;
        /** "frontBehind": the colours are the layer's, not the effect's own. */
        bool fromLayer = false;
    };

    /** Where a setting changed on the layer page goes. */
    enum Scope
    {
        ThisCue,    //!< this cue's own (a shared palette is forked first)
        Everywhere  //!< the shared effect palette itself, every cue playing it
    };

    /** The rows under effect @p v (an Effect look, resolved) on @p layer.
     *  @p carried: where the look itself comes from when it is not this
     *  cue's own ("tracked from 1 One"; empty: own). @p span: the layers it
     *  is ONE effect with (D10; fewer than two: just this one). @p cueId:
     *  the cue it is resolved in, for what the target ties it to there (the
     *  follow spot on it; under a follow spot, the effects that start from
     *  whoever it is on). */
    static QList<Row> rows(Doc *doc, const ShowTree::ResolvedLayer &layer, const QString &key,
                           const ShowTree::ResolvedValue &v, const QString &carried,
                           const QList<ShowTree::Target> &span, quint32 cueId = ShowTree::invalidId());

    /** The targets the follow spots of cue @p cueId are on, each with the
     *  layer that follows it: "Spots". An effect that starts from one of
     *  them goes where that person goes. */
    static QHash<quint32, QString> followedTargets(Doc *doc, quint32 cueId);

    /** "Runs on" alone (the cue page's cue-level effects): "Left + Right ·
     *  4 fixtures", or "Spots · 8 fixtures (Front Pars hold still and keep
     *  the colour and level)" where only some can. With
     *  @p fixtureTypes "freerotate" (Free Spin) the rest are those with no
     *  free rotation; with "fixed" (Catch), those that can point: "Pars ·
     *  4 fixtures (Spots can point: caught, not catching)", and the ones
     *  the plot has no place for, which never catch. With "light" (Throw),
     *  who does what: "10 moving lights follow it, 46 fixed lights answer
     *  it", and the ones that are no light. */
    static QString runsOnText(Doc *doc, const QString &key, const QList<ShowTree::Target> &targets,
                              const QStringList &fixtureTypes = QStringList());

    /** The effect palette a look plays (null: none). */
    static QLCPalette *effectPalette(Doc *doc, const ShowTree::Look &look);

    /** What a person reads for @p value of @p def: an enum's name, a length
     *  in Settings ▸ Units, "rev" for a "(0=fwd, 1=rev)" switch, a number. */
    static QString valueText(const EffectScript::ParamDef &def, double value);
    /** The label a person reads for @p def: its description up to any
     *  "(...)", else its name. */
    static QString paramLabel(const EffectScript::ParamDef &def);

    /** Set parameter @p param of effect @p key on layer @p layerId (a
     *  carried-in @p target when invalid) in cue @p cueId to @p value
     *  (@p clear: back to the script's / preset's default). It becomes
     *  this cue's own: see the class note. One undo step; false when there
     *  is no such effect there or nothing changed. */
    static bool setParam(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                         const QString &key, const QString &param, double value, bool clear = false,
                         Scope scope = ThisCue, const QString &mergeKey = QString());

    /** The effect palette that plays effect @p key on layer @p layerId (a
     *  carried-in @p target when invalid) in cue @p cueId (null: none). */
    static QLCPalette *playing(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                               const QString &key);

    /** The effect palette a change to effect @p key here goes to in
     *  @p scope: the one playing when it changes in place (this cue's own
     *  one-off; a shared palette Everywhere), else a copy for this cue made
     *  now, with nothing changed yet (@p forked true; one undo step) -- what
     *  a live slider plays while it moves. Invalid: no effect there. */
    static quint32 paletteToChange(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                                   const QString &key, Scope scope, bool *forked = nullptr);

    /** The shared effect palette one-off @p p was forked from (a setting
     *  changed for one cue: setParam()), when it is still in the show;
     *  invalid: not a fork. */
    static quint32 forkSource(Doc *doc, const QLCPalette *p);
    /** The one-offs forked from effect palette @p paletteId that something
     *  still plays, by id. */
    static QList<quint32> forksOf(Doc *doc, quint32 paletteId);
    /** Fold the fork that plays effect @p key here back into the palette it
     *  was forked from: its settings become the palette's (every cue
     *  playing the palette plays them) and this cue plays the palette
     *  again. One undo step. False: not a fork, or nothing to do. */
    static bool foldBack(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                         const QString &key);
    /** Whether foldBack() can act here: a fork set in this cue (not one
     *  only carried in from the cue that sets it). */
    static bool canFoldBack(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                            const QString &key);

    /** Set the effect's first (@p slot 0: Front, Ring) or second (1:
     *  Behind, Tail) colour here to @p colour: the effect's own Colour looks (the layer's taken over
     *  first when it has none of its own), a palette playing exactly that
     *  reused, else a one-off. An effect with a Fire / Front and Behind
     *  switch is put on Front and Behind (in @p scope). False: no change. */
    static bool setFrontBehind(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                               const QString &key, int slot, const QColor &colour, Scope scope = ThisCue);

    /** Where an effect that spreads out from a point starts here: aim the
     *  layer at stage target @p stageTargetId (an Aim look, reused or made
     *  as `aim <target>` does), or at centre stage (invalid: no Aim look
     *  here). One undo step; false: no change. */
    static bool setStartsFrom(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                              quint32 stageTargetId);

    /** Who throws a Throw's ball here: stage target @p stageTargetId
     *  (invalid: nobody, it drops from above where it lands). The effect's
     *  own setting, so @p scope as setParam()'s. One undo step; false: no
     *  such effect here, or no change. */
    static bool setThrownFrom(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                              const QString &key, quint32 stageTargetId, Scope scope = ThisCue);

private:
    static QString lightsText(Doc *doc, const QList<ShowTree::Target> &targets);
    /** The rows only a Throw has, before its settings: From and To. */
    static void flightRows(Doc *doc, const ShowTree::ResolvedLayer &layer, quint32 cueId,
                           const QLCPalette *p, const QString &fromPalette, QList<Row> &out);
    /** How fast the moving lights here can follow it; no text: none do. */
    static Row keepsUpRow(Doc *doc, const ShowTree::ResolvedLayer &layer, const QList<ShowTree::Target> &targets,
                          const QLCPalette *p);
    /** Change effect @p key here with @p change, on this cue's own copy or
     *  in place, by @p scope: what setParam() and setThrownFrom() share. */
    static bool changeEffect(Doc *doc, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                             const QString &key, const QString &label, Scope scope, const QString &mergeKey,
                             const std::function<void(QLCPalette *)> &change);
};

/** @} */

#endif
