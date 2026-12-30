/*
  Q Light Controller Plus
  showtreecommandpage.cpp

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

/* The cue page's settings and the layer menu's actions, typed: blocking,
   fast, mix, anchor, venuefocus, call, override, bring, starthere, split,
   merge, cut, tidy, replay (docs/dev/UX_RULES.md UX-92). Each takes the cues
   named after it, else every cue selected in the tree. */

#include <QRegularExpression>
#include <QCoreApplication>

#include "monitorproperties.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "qlcpalette.h"
#include "crewcalls.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text, const char *comment = nullptr, int n = -1)
{
    return QCoreApplication::translate("ShowTreeCommand", text, comment, n);
}

QList<ShowTreeCommand::Word> ShowTreeCommand::pageWords()
{
    QList<Word> t;
    auto add = [&t](const char *word, const char *group, const char *syntax, const char *what,
                    const QStringList &examples, const QStringList &related = {}) {
        Word w;
        w.word = QString::fromUtf8(word);
        w.group = QString::fromUtf8(group);
        w.syntax = QString::fromUtf8(syntax);
        w.what = tr(what);
        w.examples = examples;
        w.related = related;
        t << w;
    };
    add("blocking", "build", "blocking <blocking> | default | track -- then [<cue> [thru <cue>]] [, <cue>…]",
        "Where the stage targets stand from this cue on: one of the show's blockings, Default, or track (the "
        "cue before's). The cue page's Blocking.",
        { "blocking default", "blocking track 0.0.3" }, { "target" });
    add("fast", "timing", "fast [off] [<cue> [thru <cue>]] [, <cue>…]",
        "Fast: Next GO Never Held. No double-GO guard after the cue, for one the next is called right on top of.",
        { "fast", "fast 0.0.3 thru 0.0.5", "fast off" }, { "follow", "skip" });
    add("mix", "tracking", "mix [off] [<cue> [thru <cue>]] [, <cue>…]",
        "Overlapping layers mix (as a chaser): where layers share fixtures they all play and the highest level "
        "wins. Off: the most specific layer wins.",
        { "mix", "mix off 0.0.3" }, { "layer" });
    add("anchor", "timing", "anchor [off] [<cue>] [, <cue>…]",
        "Makes the cue a timecode anchor: the cues after it in its section count from its time, so moving it "
        "moves them.",
        { "anchor", "anchor off 0.0.3" }, { "timecode" });
    add("venuefocus", "build", "venuefocus [off] [<cue> [thru <cue>]] [, <cue>…]",
        "Makes this a venue focus cue: GO on it gets the show's focus calls ready.",
        { "venuefocus", "venuefocus off 0.0.3" }, { "target" });
    add("call", "build", "call <station> standby \"text\" [go \"text\"] | call <station> go \"text\" | "
                         "call <station> none -- then [<cue> [thru <cue>]] [, <cue>…]",
        "What a crew station's phone says at the cue: its standby, and its GO. The part you don't type stays "
        "as it was; none takes the call away.",
        { "call House standby \"House to half\" go \"House\"", "call House none 0.0.3" }, { "note" });
    add("override", "busking", "override [off] [<hit>] [, <hit>…]",
        "The hit wins over everything the show plays on its channels, intensity too.",
        { "override", "override off H1" }, { "hit" });
    add("bring", "tracking", "bring <layer> [, <layer>…]",
        "Bring Into This Cue: the cue holds the layer it carries in, with the same values. Nothing changes on "
        "stage, and the cues after it track from here.",
        { "bring Towers" }, { "starthere", "untrack" });
    add("starthere", "tracking", "starthere <layer> [, <layer>…]",
        "Start Here Instead: this cue sets the layer it carries in, and the cues before it no longer have it.",
        { "starthere Towers" }, { "bring", "untrack" });
    add("split", "build", "split [<layer>]",
        "Split Layer: one layer per group, each with the same looks. The layers selected, or the one named.",
        { "split", "split Towers" }, { "merge", "layer" });
    add("merge", "build", "merge [<layer>, <layer> [, <layer>…]]",
        "Merge Layers: one layer on all their groups. The layers selected, or those named. Refused when it would "
        "change what a cue plays.",
        { "merge", "merge Towers, USTs" }, { "split", "layer" });
    add("cut", "record", "cut",
        "Cuts the selected layers: paste moves them into another cue. As ⌘X in the tree.",
        { "cut" }, { "paste", "copy" });
    add("tidy", "tracking", "tidy",
        "Tidy Repeats: takes out every value of the list that only sets again what tracks in, so a later change "
        "reaches the cues after it. Every cue plays as before.",
        { "tidy" }, { "track", "convert" });
    add("replay", "record", "replay",
        "Plays the selected cue, layer or hit again on stage, from the look before it, with its fades and "
        "effects. For editing: in Operate, GO plays the cues.",
        { "replay" }, { "fade" });
    add("deselect", "navigate", "deselect | unpick",
        "Lets go of the lights picked on the plot or in the Rig Overview, which the prompt shows after the cue "
        "(1.2.1 · USTs). With them picked, a line that starts with a look (colour Blue, full) is about those lights "
        "in that cue. Esc in an empty line lets go of them too.",
        { "deselect" }, { "colour", "cd" });
    t.last().aliases << QStringLiteral("unpick");
    return t;
}

/** The first word of @a rest, taken off it. */
static QString take(QString *rest)
{
    const QString all = rest->trimmed();
    const QString first = all.section(QLatin1Char(' '), 0, 0);
    *rest = all.mid(first.length()).trimmed();
    return first;
}

/** One of @a names at the start of @a rest (quoted, or the longest that the
 *  words read), taken off it; empty: none. */
static QString takeName(QString *rest, const QStringList &names)
{
    const QString all = rest->trimmed();
    QString best;
    int used = 0;
    for (const QString &n : names)
    {
        if (n.isEmpty() || n.length() <= best.length())
            continue;
        const QString inQuotes = QLatin1Char('"') + n + QLatin1Char('"');
        for (const QString &way : { inQuotes, n })
            if (all.startsWith(way, Qt::CaseInsensitive)
                && (all.length() == way.length() || all.at(way.length()) == QLatin1Char(' ')))
            {
                best = n;
                used = int(way.length());
                break;
            }
    }
    if (used > 0)
        *rest = all.mid(used).trimmed();
    return best;
}

/** `off` at the start of @a rest, taken off it (`on` too, which is what no
 *  word at all means). */
static bool takeOnOff(QString *rest)
{
    QString after = *rest;
    const QString w = take(&after).toLower();
    if (w == QLatin1String("on") || w == QLatin1String("off"))
        *rest = after;
    return w != QLatin1String("off");
}

QStringList ShowTreeCommand::blockingNames() const
{
    QStringList names;
    for (const MonitorProperties::BlockingSet &b : m_doc->monitorProperties()->blockingSets())
        names << b.name;
    return names;
}

QStringList ShowTreeCommand::stationNames() const
{
    QStringList names;
    if (m_doc->crewCalls() != nullptr)
        for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
            names << s.name;
    return names;
}

/** The words that take cues after them. */
static bool takesCues(const QString &word)
{
    static const QStringList words { "blocking", "fast", "mix", "anchor", "venuefocus", "call", "override" };
    return words.contains(word);
}

bool ShowTreeCommand::isPageWord(const QString &word)
{
    static const QStringList names = [] {
        QStringList out;
        for (const Word &w : pageWords())
            out << w.word;
        return out;
    }();
    return names.contains(word.toLower());
}

bool ShowTreeCommand::isPageSetting(const QString &word)
{
    return takesCues(word.toLower()) || word.compare(QLatin1String("tidy"), Qt::CaseInsensitive) == 0
           || word.compare(QLatin1String("cut"), Qt::CaseInsensitive) == 0;
}

QString ShowTreeCommand::effectSettingAt(const QString &head, quint32 *palette) const
{
    // palette Phaser speed 2 …: the effect, and the setting typed last.
    QString rest = head.trimmed().section(QLatin1Char(' '), 1);
    const QString name = takeName(&rest, paletteNames(KeyEffectPrefix));
    *palette = QLCPalette::invalidId();
    for (const QLCPalette *p : m_doc->palettes())
        if (!name.isEmpty() && p->name().compare(name, Qt::CaseInsensitive) == 0
            && isEffectKey(m_st->keyForPalette(p->id())) && !m_st->isInlinePalette(p->id()))
            *palette = p->id();
    QString last;
    if (*palette != QLCPalette::invalidId() && m_effectSettings.names)
        for (const QString &n : m_effectSettings.names(*palette))
            if (n.length() > last.length()
                && (rest.compare(n, Qt::CaseInsensitive) == 0
                    || rest.endsWith(QLatin1Char(' ') + n, Qt::CaseInsensitive)))
                last = n;
    return last;
}

QString ShowTreeCommand::runCall(QString rest, const CueList *list, const Context &ctx, QString *said)
{
    const QStringList names = stationNames();
    if (names.isEmpty())
        return tr("The show has no crew station yet. Name them in Settings ▸ Crew & Phones.");
    const QString name = takeName(&rest, names);
    if (name.isEmpty())
        return tr("No crew station “%1”. There are: %2.").arg(rest.section(QLatin1Char(' '), 0, 0),
                                                              names.join(QStringLiteral(", ")));
    quint32 station = 0;
    for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
        if (s.name == name)
            station = s.id;

    // standby "…", go "…": in quotes, so cues can follow. Without them, the
    // rest of the line is the text.
    QString standby, go;        // null: as it was
    bool none = false;
    static const QRegularExpression part(QStringLiteral("^(standby|go)\\s+(?:\"([^\"]*)\"?|(\\S.*))$"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression quoted(QStringLiteral("^(standby|go)\\s+\"([^\"]*)\"\\s*"),
                                           QRegularExpression::CaseInsensitiveOption);
    if (rest.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0
        || rest.startsWith(QLatin1String("none "), Qt::CaseInsensitive))
    {
        none = true;
        take(&rest);
    }
    else
        for (;;)
        {
            QRegularExpressionMatch m = quoted.match(rest);
            const bool more = m.hasMatch();
            if (!more)
                m = part.match(rest);
            if (!m.hasMatch())
                break;
            const QString text = (more || m.capturedStart(2) >= 0 ? m.captured(2) : m.captured(3)).simplified();
            (m.captured(1).toLower() == QLatin1String("go") ? go : standby)
                = text.left(CrewCall::kMaxWords).isNull() ? QStringLiteral("") : text.left(CrewCall::kMaxWords);
            rest = more ? rest.mid(m.capturedLength()) : QString();
        }
    if (!none && standby.isNull() && go.isNull())
        return tr("call %1 standby \"text\" go \"text\" (or: none)").arg(name);

    QList<quint32> cues;
    const QString why = cueRange(QStringLiteral("call"), rest, list, ctx, &cues);
    if (!why.isEmpty())
        return why;
    bool any = false;
    for (quint32 id : std::as_const(cues))
    {
        const CueList *in = m_st->listOfCue(id);
        if (in == nullptr || in->looks || in->isSubCues())
            return tr("Only a cue list's own cues call the crew (not a hit or a sub-cue).");
        CrewCall now;
        for (const CrewCall &c : m_st->cueCalls(id))
            if (c.station == station)
                now = c;
        any = m_st->setCueCall(id, station, none ? QString() : standby.isNull() ? now.standby : standby,
                               none ? QString() : go.isNull() ? now.go : go) || any;
    }
    const QString where = cueRunText(cues);
    *said = !any ? tr("%1: nothing to change in %2").arg(name, where)
            : none ? tr("%1 has no call in %2").arg(name, where)
                   : tr("%1 is called in %2").arg(name, where);
    return QString();
}

QString ShowTreeCommand::runPageSetting(const QString &word, QString rest, const CueList *list, const Context &ctx,
                                        QString *said)
{
    if (word == QLatin1String("cut"))
    {
        const QList<QPair<quint32, quint32>> layers = selectedLayers(ctx);
        if (!rest.isEmpty())
            return tr("cut -- then nothing more");
        if (layers.isEmpty() || !ctx.cues.isEmpty())
            return tr("Cut takes layers: select them first. Move a cue with move, or copy and paste it.");
        clipboard = Clipboard();
        clipboard.layers = layers;
        clipboard.cut = true;
        *said = tr("cut %1: paste moves them into the selected cue")
                    .arg(layers.count() == 1 ? tr("1 layer") : tr("%1 layers").arg(layers.count()));
        return QString();
    }
    if (word == QLatin1String("tidy"))
    {
        const CueList *of = list != nullptr && list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
        if (!rest.isEmpty())
            return tr("tidy -- then nothing more");
        if (of == nullptr || of->looks)
            return tr("Select a cue list first.");
        const QString name = of->name;
        ShowTreeController::TidyPlan done;
        if (!m_st->tidyRepeats(of->id, &done))
            return done.why;
        *said = tr("%1 tidied: %2 taken out, in %3; it plays as before")
                    .arg(name, done.looksRemoved == 1 ? tr("1 repeat") : tr("%1 repeats").arg(done.looksRemoved),
                         done.cues == 1 ? tr("1 cue") : tr("%1 cues").arg(done.cues));
        if (!done.kept.isEmpty())
            *said += tr(". %1 kept: taking them out would change what plays").arg(done.kept.count());
        return QString();
    }
    if (word == QLatin1String("call"))
        return runCall(rest, list, ctx, said);

    // The rest are settings: a value, then the cues.
    quint32 set = invalidId();
    QString value;
    bool on = true;
    if (word == QLatin1String("blocking"))
    {
        const QStringList names = blockingNames();
        value = takeName(&rest, names + QStringList({ "default", "track" }));
        if (value.isEmpty())
            return rest.isEmpty() ? tr("blocking <name> | default | track")
                                  : tr("No blocking “%1”. %2").arg(rest,
                                        names.isEmpty() ? tr("The show has none: save one from the cue page.")
                                                        : tr("There are: %1.").arg(names.join(QStringLiteral(", "))));
        for (const MonitorProperties::BlockingSet &b : m_doc->monitorProperties()->blockingSets())
            if (b.name == value)
                set = b.id;
        if (set == invalidId() && value == QLatin1String("default"))
            set = MonitorProperties::defaultBlocking();
    }
    else
        on = takeOnOff(&rest);

    QList<quint32> cues;
    const QString why = cueRange(word, rest, list, ctx, &cues);
    if (!why.isEmpty())
        return why;
    // What each kind of cue can have.
    const bool hits = word == QLatin1String("override");
    const bool main = word == QLatin1String("fast") || word == QLatin1String("anchor");
    for (quint32 id : std::as_const(cues))
    {
        const CueList *in = m_st->listOfCue(id);
        if (hits && (in == nullptr || !in->looks))
            return tr("override is for hits: select one, or name it (override H1).");
        if (hits && m_doc->mode() == Doc::Operate)
            return tr("Changes can't be made in Operate mode");
        if (!hits && in != nullptr && (in->looks || (main && in->isSubCues())))
            return main ? tr("%1 is for a cue list's own cues (not a hit or a sub-cue).").arg(word)
                        : tr("%1 is for cues, not hits.").arg(word);
    }

    const QString where = cueRunText(cues);
    bool changed = false;
    if (word == QLatin1String("blocking"))
    {
        changed = m_st->setCuesBlocking(cues, set);
        *said = value == QLatin1String("track") && set == invalidId()
                    ? tr("blocking of %1: as the cue before").arg(where)
                    : tr("blocking of %1: %2").arg(where, value == QLatin1String("default") ? tr("Default") : value);
    }
    else if (word == QLatin1String("fast"))
    {
        changed = m_st->setCuesFast(cues, on);
        *said = on ? tr("%1 fast: the next GO is never held").arg(where) : tr("%1 not fast").arg(where);
    }
    else if (word == QLatin1String("mix"))
    {
        for (quint32 id : std::as_const(cues))
            changed = m_st->setCueMixOverlap(id, on) || changed;
        *said = on ? tr("%1: overlapping layers mix").arg(where)
                   : tr("%1: the most specific layer wins").arg(where);
    }
    else if (word == QLatin1String("anchor"))
    {
        for (quint32 id : std::as_const(cues))
            changed = m_st->setCueTimecodeAnchor(id, on) || changed;
        *said = on ? tr("%1: a timecode anchor").arg(where) : tr("%1: no timecode anchor").arg(where);
    }
    else if (word == QLatin1String("venuefocus"))
    {
        changed = m_st->setCuesFocusCall(cues, on);
        *said = on ? tr("%1: a venue focus cue").arg(where) : tr("%1: not a venue focus cue").arg(where);
    }
    else if (hits)
    {
        changed = m_st->setHitsOverride(cues, on);
        *said = on ? tr("%1 wins over everything the show plays").arg(where)
                   : tr("%1 is a plain hit").arg(where);
    }
    if (!changed)
        *said += tr(" (already so)");
    return QString();
}
