/*
  Q Light Controller Plus
  showtreecompletion.cpp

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

/* Tab on the command line. ShowTreeCommand::candidates() says what the
   grammar takes after a head; this says which of it fits the show and the
   selection, likeliest first, and what each choice means. */

#include <QScopedValueRollback>
#include <QCoreApplication>
#include <QSet>
#include <QHash>
#include <algorithm>

#include "monitorproperties.h"
#include "naturalcompare.h"
#include "fixturegroup.h"
#include "paletteops.h"
#include "qlcpalette.h"
#include "timelinecues.h"
#include "stagetarget.h"
#include "stagepoints.h"
#include "function.h"
#include "show.h"
#include "fixture.h"
#include "doc.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

/** Where a word stands: what came before it, read once for every choice. */
struct ShowTreeCommand::Place
{
    QStringList tokens;         //!< the head's words, lower case (a quoted name is one)
    QString first;              //!< the first ("hit" for look); empty: a line's start
    QString last;               //!< the one just before
    QString key;                //!< the attribute whose value comes next; empty: none
    QString attribute;          //!< its word, as typed
    bool joined = false;        //!< after a ',' or a '+': another name
    bool cueLayers = false;     //!< a layer the cue has must be named
    bool lights = false;        //!< groups and fixtures may stand here
    QSet<QString> used;         //!< names (this layer's) and attributes typed already
    Target target;              //!< the lights typed so far (or the layer selected)
    bool haveCue = false;       //!< Names::cue may be asked
};

/** A head read once: what may come after it. */
struct ShowTreeCommand::Reading
{
    bool reads = false;
    QStringList names;                  //!< all of them, as candidates() gives them
    QSet<QString> words;                //!< those that are a command's own words
    QStringList places;                 //!< the slots open here ("cue", "seconds")
    QHash<QString, ChoiceKind> kinds;   //!< a slot's own names (a cue list, a song), by lower-case name
    QStringList forms;                  //!< the ways the command goes on from here
    Place place;
};

/** The show's names, read once per Tab (the word is tried from several
 *  starts of the line). */
struct ShowTreeCommand::Names
{
    struct Light
    {
        ChoiceKind kind = GroupChoice;
        quint32 id = 0xFFFFFFFF;
        bool path = false;      //!< a group by its folder path
        bool set = false;       //!< an older show's set
    };
    QStringList lights;                 //!< targetNames()
    QHash<QString, Light> light;        //!< by lower-case name
    bool haveCue = false;
    ResolvedCue cue;                    //!< the selected cue as it plays
    bool everyCue = false;              //!< cd, ls: any cue of the list, for a click

    mutable QHash<QString, Reading> readings;
    mutable QHash<QString, const Function *> functions;     //!< by lower-case name, once asked for
};

static bool madeByName(const QString &slot);
static bool fitsShow(const QString &slot);

/****************************************************************************
 * What a word means
 ****************************************************************************/

/** What the word table says of a command, cut to its first clause: "Record
 *  as new cue", "Selects cue <number>, or makes it in number order". */
static QString firstClause(const QString &what)
{
    int end = int(what.length());
    for (const char *stop : { ". ", ": ", " (", "; ", " -- " })
    {
        const int at = int(what.indexOf(QLatin1String(stop)));
        if (at > 0)
            end = qMin(end, at);
    }
    QString out = what.left(end).trimmed();
    if (out.endsWith(QLatin1Char('.')))
        out.chop(1);
    return out;
}

/** The small words after a command: "<command> <word>", or the word. */
static QString smallWordMeaning(const QString &command, const QString &word)
{
    static const QHash<QString, const char *> meanings {
        { "cue look", "A look for the whole cue" },
        { "cue +", "A new cue after the selected one" },
        { "cue rename", "Gives it another name" },
        { "track", "Starts from the cue before it" },
        { "block", "Starts from nothing" },
        { "cueonly", "Its changes don't pass on" },
        { "default", "The list's own mode" },
        { "base", "What released layers go back to" },
        { "record selected", "The selected cue, as a new cue" },
        { "record running", "The cue on stage, as a new cue" },
        { "record lit", "Everything lit now, as a new cue" },
        { "copy cue", "Cues, by number" },
        { "copy layer", "A layer of the selected cue" },
        { "copy list", "A cue list, all of it" },
        { "copy production", "A production, all of it" },
        { "copy song", "A song's cues" },
        { "copy times", "Only a cue's fades and hold" },
        { "copy hit", "A hit, to another cue" },
        { "copy from", "The cue it comes from" },
        { "dup cue", "A cue, by number" },
        { "move layer", "A layer, to another cue" },
        { "replace list", "In the whole cue list" },
        { "swap list", "In the whole cue list" },
        { "swap with", "Between names of several words" },
        { "anyway", "Replaces what is there, doesn't ask" },
        { "delete cue", "The selected cue" },
        { "delete layer", "A layer of the selected cue" },
        { "thru", "To another cue, and all between" },
        { "with", "What comes in its place" },
        { "to", "Where it goes" },
        { "add to", "The layer they go into" },
        { "remove from", "The layer they come out of" },
        { "before", "In front of that cue" },
        { "after", "Behind that cue" },
        { "in", "A child layer, on part of that layer" },
        { "palette in", "The folder it goes in" },
        { "hit in", "The folder it goes in" },
        { "hit for", "The cue or the list it is for" },
        { "hit cue", "One cue's hit" },
        { "hit list", "The selected cue list's hit" },
        { "fade in", "Only the fade in" },
        { "fade out", "Only the fade out" },
        { "hold go", "Waits for GO" },
        { "follow go", "Waits for GO" },
        { "loop go", "Until GO" },
        { "loop off", "No loop" },
        { "link off", "The next cue again" },
        { "needswork off", "Clears the mark" },
        { "release on", "On the layers selected" },
        { "release off", "Not on the layers selected" },
        { "mib on", "Whatever the show says" },
        { "mib off", "Whatever the show says" },
        { "mib show", "As the show says" },
        { "mib list", "The selected cue list" },
        { "textcolour list", "The whole cue list" },
        { "textcolour none", "No colour of its own" },
        { "timeline play", "Plays it as the cue goes" },
        { "timeline stop", "Stops it as the cue goes" },
        { "timeline jump", "To a marker, and plays on" },
        { "timeline none", "The cue leaves it alone" },
        { "timeline follow", "This list follows its playhead" },
        { "timeline off", "Stops following" },
        { "timecode none", "No timecode" },
        { "called none", "Not called" },
        { "subend stop", "Sub GO does nothing more" },
        { "subend loop", "Back to its first sub-cue" },
        { "sub of", "Makes the selected cue a sub-cue" },
        { "convert apply", "Does it" },
        { "detach list", "The selected list, to a plain chaser" },
        { "none", "Off here, whatever tracks in" },
        { "clear", "Takes this layer's value away" },
        { "rename", "Gives it another name" },
        { "renumber song", "The song's cues, 1, 2, 3…" },
        { "renumber from", "The first number" },
        { "renumber step", "How far apart" },
        { "palette folder", "A palette folder" },
        { "move", "Files it in a folder" },
        { "dup", "A copy of it" },
        { "delete", "Deletes it" },
        { "edit", "Opens it in the Look Editor" },
        { "anyway", "Also where it is used" },
        { "current", "GO plays this production" },
        { "production none", "No current production" },
        { "smooth", "Gentle at both ends" },
        { "easein", "Starts slowly" },
        { "easeout", "Settles slowly" },
        { "straight", "The same speed all the way" },
        { "each", "Every light by itself" },
        { "swap", "Groups swap sides" },
        { "mirror", "Each group flips in place" },
        { "home", "Back where it lives" },
        { "off stage", "Out of sight" },
        { "colour", "A palette, a gel or #rrggbb" },
        { "dimmer", "A level, 0 to 100, or a palette" },
        { "effect", "An effect by name" },
        { "aim", "Point them at a stage target" },
        { "position", "A Position palette" },
        { "gobo", "A Gobo palette" },
        { "zoom", "A Zoom palette" },
        { "beam", "Focus, frost or iris" },
        { "shutter", "Open, closed or strobe" },
        { "step", "Step through several colours" },
        { "formation", "A saved spread, grouping and cross" },
        { "spread", "How far a line aim is spread" },
        { "group", "Which lights move together" },
        { "cross", "Lights cross the centre" },
        { "fade", "Its own fade time" },
        { "delay", "Its wait after GO" },
        { "curve", "How its fade runs" },
        { "cue", "The cue's own" },
        { "atonce", "No fade" },
        { "wave", "Rolls them across the group" },
        { "time", "Seconds on each colour" },
        { "from", "Where it starts" },
        { "off", "Takes it away" },
        { "blocking default", "The stage as it is set up" },
        { "blocking track", "As in the cue before" },
        { "call standby", "What its phone says to stand by" },
        { "call go", "What it says at the GO" },
        { "call none", "No call for that station" },
        { "subgo off", "Sub GO passes it over" },
    };
    const char *text = meanings.value(command + QLatin1Char(' ') + word, nullptr);
    if (text == nullptr)
        text = meanings.value(word, nullptr);
    return text == nullptr ? QString() : tr(text);
}

/** `copy list A to …` may make one: what is copied is there, and so is what
 *  it goes into (`to production …`, `copy song … to list …`). */
static bool copiesToNew(const QString &place, const QStringList &tokens)
{
    return place != QLatin1String("hit") && tokens.contains(QLatin1String("to"))
           && (tokens.last() != place || tokens.value(1) == place);
}

/** What can be typed at @a p that no list has: a level, seconds, a name. */
QString ShowTreeCommand::typeIn(const Place &p, const Reading &reading)
{
    if (p.key == KeyDimmer)
        return tr("a level, 0 to 100");
    if (p.key == KeyColour && p.attribute != stepWordKey())
        return tr("#ffb000, a gel (L201) or 3200K");
    if (p.key == KeySpread)
        return tr("-5 to +5");
    if (!p.key.isEmpty())
        return QString();
    // A command's: its form says it (<seconds>, "name").
    QStringList say;
    for (const QString &place : reading.places)
    {
        QString s;
        if (place.startsWith(QLatin1Char('"')))
            s = place == QLatin1String("\"text\"") ? tr("the text") : tr("a name");
        else if (place == QLatin1String("cue"))
            s = p.first == QLatin1String("cue") ? tr("a new cue's number") : QString();
        else if (place == QLatin1String("number"))
            s = p.first == QLatin1String("undo") || p.first == QLatin1String("redo") ? tr("how many changes (Enter alone: one)")
                                                                                      : tr("a number");
        else if (place == QLatin1String("seconds") || place == QLatin1String("s"))
            s = tr("seconds");
        else if (place == QLatin1String("times"))
            s = tr("how many times");
        else if (place == QLatin1String("0-100"))
            s = tr("0 to 100");
        else if (place == QLatin1String("marker") || place == QLatin1String("show"))
            s = tr("a marker, or a time (1:23)");
        else if (madeByName(place) && (p.first != QLatin1String("copy") || copiesToNew(place, p.tokens)))
            s = tr("a new name");
        else if (!fitsShow(place))
            s = place;
        if (!s.isEmpty() && !say.contains(s))
            say << s;
    }
    if (!say.isEmpty() || !reading.places.isEmpty())
        return say.join(QStringLiteral(", "));
    // In a line of looks.
    if (p.last == QLatin1String("delay") || p.last == QLatin1String("time") || p.last == QLatin1String("fade")
        || ((p.last == QLatin1String("in") || p.last == QLatin1String("out")) && p.tokens.contains(QLatin1String("fade"))))
        return tr("seconds");
    if (p.last == QLatin1String("save"))
        return tr("a name");
    return QString();
}

/****************************************************************************
 * What may come next: the command's form, else a line of looks
 ****************************************************************************/

/** Slots a name that isn't there yet makes one for (`list <list>`). */
static bool madeByName(const QString &slot)
{
    static const QSet<QString> made { "list", "production", "song", "hit", "folder", "hit folder" };
    return made.contains(slot);
}

/** Why nothing is listed where something has to be named. */
QString ShowTreeCommand::nothingFor(const Reading &reading, const Place &p)
{
    auto needs = [&reading](const char *slot) { return reading.places.contains(QLatin1String(slot)); };
    if (needs("layer"))
        return p.haveCue ? tr("The selected cue has no layer of its own.") : tr("Select a cue first: it is a layer of that one.");
    if (needs("path"))
        return tr("There is nothing further in there.");
    if (needs("cue"))
        return tr("There is no other cue yet.");
    if (needs("hit"))
        return tr("There are no hits yet.");
    if (needs("song"))
        return tr("No song has a name yet.");
    if (needs("list"))
        return tr("There is no cue list yet.");
    if (needs("production"))
        return tr("There is no production yet.");
    return tr("There is nothing to name here yet.");
}

/** Slots the show has names for: ShowTreeCommand::fitting() lists them. */
static bool fitsShow(const QString &slot)
{
    static const QSet<QString> known { "path", "cue", "groups", "parent", "fixture", "layer", "palette", "type", "attribute",
                                       "function", "list", "production", "song", "reusable", "hit", "folder", "hit folder",
                                       "target", "mark", "stage area", "marker", "show", "colour", "word",
                                       "blocking", "station", "setting" };
    return known.contains(slot) || slot.endsWith(QLatin1String(" palette"));
}

const CommandForm &ShowTreeCommand::form(const Word *word)
{
    static const QHash<QString, CommandForm> forms = [] {
        QHash<QString, CommandForm> out;
        for (const Word &w : words())
            out.insert(w.word, CommandForm(w.syntax, w.word, w.aliases));
        return out;
    }();
    static const CommandForm none;
    const auto it = word == nullptr ? forms.constEnd() : forms.constFind(word->word);
    return it == forms.constEnd() ? none : it.value();
}

CommandForm::Slot ShowTreeCommand::fitting(const QString &slot, const Context &context, ChoiceKind *kind) const
{
    CommandForm::Slot s;
    *kind = WordChoice;                 // offerAt() sees what it is by its name
    s.listed = fitsShow(slot);
    s.free = !s.listed || madeByName(slot);
    if (slot == QLatin1String("cue"))
    {
        s.names = cueNumbers(context);
        s.free = true;                  // `cue 9.0.1` makes it
    }
    else if (slot == QLatin1String("groups") || slot == QLatin1String("parent") || slot == QLatin1String("fixture"))
        s.names = targetNames();
    else if (slot == QLatin1String("layer"))
    {
        // The selected cue's: by its name, its groups, its function.
        s.names = targetNames();
        if (const Cue *c = m_st->cue(context.cue))
            for (const Layer &l : c->layers)
            {
                const Function *f = l.target.isOpaque() ? m_doc->function(l.target.function) : nullptr;
                if (f != nullptr)
                    s.names << f->name();
                if (!l.name.isEmpty())
                    s.names << l.name;
            }
    }
    else if (slot == QLatin1String("palette"))
        s.names = allPaletteNames();
    else if (slot.endsWith(QLatin1String(" palette")))
        s.names = paletteNames(attributeKey(slot.chopped(8)));
    else if (slot == QLatin1String("type"))
        s.names = paletteTypeWords();
    else if (slot == QLatin1String("attribute"))
        s.names = attributeWords();
    else if (slot == QLatin1String("function"))
    {
        *kind = FunctionChoice;
        s.names = functionNames();
    }
    else if (slot == QLatin1String("list"))
    {
        *kind = ListChoice;
        s.names = listNames(context);
    }
    else if (slot == QLatin1String("production"))
    {
        *kind = ProductionChoice;
        for (const Production &p : m_st->productions())
            s.names << p.name;
    }
    else if (slot == QLatin1String("song"))
    {
        *kind = SongChoice;
        const CueList *l = m_st->cueList(context.list);
        if (l == nullptr || l->looks)
            l = m_st->cueList(listOfNumbers(context));
        if (l != nullptr && l->isSubCues())
            l = m_st->listOfCue(l->subOf);
        if (l != nullptr)
            for (const Section &sec : m_st->sections(l->id))
                if (!sec.name.isEmpty() && !s.names.contains(sec.name, Qt::CaseInsensitive))
                    s.names << sec.name;
    }
    else if (slot == QLatin1String("path"))
    {
        s.free = true;                  // further down, or from the top: offerAt()
        for (const PathName &p : pathsFrom(QString(), dirOf(context)))
            s.names << p.name;
    }
    else if (slot == QLatin1String("reusable"))
    {
        *kind = ReusableChoice;
        s.names = reusableNames();
    }
    else if (slot == QLatin1String("hit"))
    {
        *kind = HitChoice;
        s.names = hitCodes(context) + lookNames(context);
    }
    else if (slot == QLatin1String("folder") || slot == QLatin1String("hit folder"))
    {
        *kind = FolderChoice;
        s.names = slot == QLatin1String("folder") ? paletteFolders() : lookFolderNames(context);
    }
    else if (slot == QLatin1String("target") || slot == QLatin1String("mark") || slot == QLatin1String("stage area"))
    {
        *kind = PlaceChoice;
        const MonitorProperties *mp = m_doc->monitorProperties();
        QStringList targets;
        for (const StageTarget *t : mp->stageTargets())
            targets << t->name();
        if (slot == QLatin1String("target"))
            targets.sort(Qt::CaseInsensitive);
        if (slot != QLatin1String("stage area"))
            s.names = targets;
        else
            for (const StagePoints::Point &p : StagePoints::all(mp))
                if (!targets.contains(p.name))
                    s.names << p.name;
    }
    else if (slot == QLatin1String("show"))
    {
        *kind = FunctionChoice;
        s.free = true;                  // `timeline play Song 1`: a marker of the show's own
        for (const Function *f : m_doc->functionsByType(Function::ShowType))
            s.names << f->name();
    }
    else if (slot == QLatin1String("marker"))
    {
        *kind = PlaceChoice;
        s.free = true;                  // a time, too
        if (const TimelineCues *tc = m_doc->timelineCues())
            if (const Show *show = tc->showFor(invalidId()))
                for (const ShowMarker &m : show->markers())
                    s.names << m.label;
    }
    else if (slot == QLatin1String("blocking"))
    {
        *kind = PlaceChoice;
        s.names = blockingNames();
    }
    else if (slot == QLatin1String("station"))
    {
        *kind = PlaceChoice;
        s.names = stationNames();
    }
    else if (slot == QLatin1String("colour"))
        for (const TextColour &t : textColours())
            s.names << t.name.toLower();
    else if (slot == QLatin1String("word"))
        for (const Word &w : words())
            s.names << w.word;
    return s;
}

bool ShowTreeCommand::read(const QString &head, const Context &context, Reading *out) const
{
    // cue 1.0.5 thru 1.0.8, then a command as if they were selected.
    QString rest;
    Context on;
    if (context.build == nullptr && afterCues(head, context, &rest, &on))
    {
        if (!rest.isEmpty())
            return read(rest, on, out);
        const QStringList then = wordsAfterCues(head);
        out->names = then + attributeWords() + targetNames();
        out->words = QSet<QString>(then.begin(), then.end());
        out->forms = QStringList { word(QStringLiteral("cue"))->syntax.section(QStringLiteral(" | "), -2) };
        return out->reads = true;
    }
    // try Towers colour …: as the line it tries.
    if (const QString tried = context.build == nullptr ? triedLine(head) : QString(); !tried.isEmpty())
        return read(tried, context, out);
    // A line may start with an attribute: for the layers selected, or the
    // scene loaded in Build.
    const bool onSelection = context.build != nullptr || !context.layers.isEmpty();
    const QString first = head.trimmed().section(QLatin1Char(' '), 0, 0).toLower();
    if (first.isEmpty())
    {
        out->names = keywords() + targetNames();
        if (const Cue *c = m_st->cue(context.cue))
            for (const Layer &l : c->layers)
                if (!l.name.isEmpty() && !l.target.isOpaque() && !out->names.contains(l.name, Qt::CaseInsensitive))
                    out->names << l.name;
        if (onSelection)
            out->names += attributeWords();
        return out->reads = true;
    }
    if (onSelection && !attributeKey(first).isEmpty() && !targetNames().contains(first, Qt::CaseInsensitive))
        return out->reads = looksNext(head, context, &out->names, 0);
    const Word *w = word(first);
    if (w == nullptr || !form(w).isValid())
        return out->reads = looksNext(head, context, &out->names);

    CommandForm::Next next;
    QHash<QString, CommandForm::Slot> slot;
    QHash<QString, ChoiceKind> kindOf;
    // As the forms name them: <cue number> is <cue>.
    auto fits = [&](const QString &name) {
        ChoiceKind kind = WordChoice;
        CommandForm::Slot s = fitting(name, context, &kind);
        if (name == QLatin1String("setting") || name == QLatin1String("value"))
        {
            // palette Phaser speed 2: that effect's.
            quint32 effect = QLCPalette::invalidId();
            const QString setting = effectSettingAt(head, &effect);
            if (effect != QLCPalette::invalidId() && name == QLatin1String("setting") && m_effectSettings.names)
                s.names = m_effectSettings.names(effect);
            else if (!setting.isEmpty() && m_effectSettings.values)
                s.names = m_effectSettings.values(effect, setting);
        }
        // move cue 1.0.1 after …: said, though it needn't be.
        static const QStringList cueSaid { "copy", "dup", "move", "swap", "replace", "delete", "skip", "unskip" };
        if (name == QLatin1String("cue") && cueSaid.contains(w->word))
            s.lead = QStringLiteral("cue");
        // Hits and sub-cues are lists of the tree's own: no list to copy.
        if (name == QLatin1String("list") && w->word == QLatin1String("copy"))
            s.names = copiedLists(context);
        // A hit is copied, or copied onto: there already, both.
        if (name == QLatin1String("hit") && w->word == QLatin1String("copy"))
            s.free = false;
        slot.insert(name, s);
        kindOf.insert(name, kind);
        return s;
    };
    QStringList looks;
    // Two of a word's forms may go on with looks (update's): what either takes.
    auto looksAt = [&](int at) {
        QStringList here;
        const bool reads = looksNext(head, context, &here, at);
        for (const QString &n : std::as_const(here))
            if (reads && !looks.contains(n))
                looks << n;
        return reads;
    };
    out->reads = form(w).read(head, fits, looksAt, &next);
    if (!out->reads)
        return false;
    // cue + after …: a cue there is, though the new one may be called "after".
    static const QRegularExpression newCueAt(QStringLiteral("^cue\\s*\\+(?:.*\\s)?(?:before|after)(\\s.*)?$"),
                                             QRegularExpression::CaseInsensitiveOption);
    if (const QRegularExpressionMatch m = newCueAt.match(head.trimmed()); m.hasMatch())
    {
        if (m.captured(1).isEmpty() && next.places.contains(QStringLiteral("cue")))
            next.words.clear();
        next.words.removeAll(QStringLiteral("before"));
        next.words.removeAll(QStringLiteral("after"));
    }
    out->places = next.places;
    out->forms = next.forms;
    out->words = QSet<QString>(next.words.begin(), next.words.end());
    out->names = next.words;
    for (const QString &place : std::as_const(next.places))
    {
        const QStringList names = slot.contains(place) ? slot.value(place).names : fits(place).names;
        for (const QString &n : names)
        {
            if (!out->names.contains(n))
                out->names << n;
            if (kindOf.value(place) != WordChoice && !out->kinds.contains(n.toLower()))
                out->kinds.insert(n.toLower(), kindOf.value(place));
        }
    }
    out->names += looks;
    return true;
}

bool ShowTreeCommand::candidates(const QString &head, const Context &context, QStringList *out) const
{
    Reading reading;
    const bool reads = read(head, context, &reading);
    *out = reading.names;
    return reads;
}

/****************************************************************************
 * Where the word stands
 ****************************************************************************/

/** The layer as it is typed: its own name, else its groups, sets and
 *  fixtures one after another. */
QString ShowTreeCommand::layerText(const Target &target, const QString &name) const
{
    if (target.isOpaque())
    {
        const Function *f = m_doc->function(target.function);
        return f == nullptr ? QString() : typed(f->name(), false);
    }
    if (!name.isEmpty())
        return typed(name, false);
    QStringList names;
    for (quint32 id : target.groups)
        if (const FixtureGroup *g = m_doc->fixtureGroup(id))
            names << typed(g->name(), false);
    for (quint32 id : target.sets)
        for (const GroupSet &gs : m_st->groupSets())
            if (gs.id == id)
                names << typed(gs.name, false);
    for (quint32 id : target.fixtures)
        if (const Fixture *f = m_doc->fixture(id))
            names << typed(f->name(), false);
    return names.join(QLatin1Char(' '));
}

ShowTreeCommand::Names ShowTreeCommand::namesFor(const Context &context) const
{
    // Which light a name is, as a line reads it: a group, one by its path,
    // a set, a Stage Group, a fixture, "Ring" for "Mover · Ring".
    Names n;
    n.lights = targetNames();
    auto add = [&n](const QString &name, const Names::Light &l) {
        const QString key = name.toLower();
        if (!key.isEmpty() && !n.light.contains(key))
            n.light.insert(key, l);
    };
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        add(g->name(), { GroupChoice, g->id() });
    for (const FixtureGroup *g : m_doc->fixtureGroups())
    {
        QString path = g->path();
        if (path.isEmpty())
            continue;
        if (!path.endsWith(QLatin1Char('/')))
            path += QLatin1Char('/');
        add(path + g->name(), { GroupChoice, g->id(), true });
    }
    for (const GroupSet &gs : m_st->groupSets())
        if (gs.stage == 0)
            add(gs.name, { GroupChoice, gs.id, false, true });
    const QHash<QString, quint32> stages = stageGroups();
    for (auto it = stages.constBegin(); it != stages.constEnd(); ++it)
        add(it.key(), { StageGroupChoice, it.value() });
    for (const Fixture *f : m_doc->fixtures())
        add(f->name(), { FixtureChoice, f->id() });
    const QHash<QString, quint32> shorts = groupShortNames();
    for (auto it = shorts.constBegin(); it != shorts.constEnd(); ++it)
        add(it.key(), { GroupChoice, it.value() });
    n.haveCue = context.cue != invalidId() && m_st->resolvedCue(context.cue, &n.cue);
    return n;
}

/** The lights @a typed mean together, as a layer on them would have. */
Target ShowTreeCommand::targetOf(const QStringList &typed, const Names &names) const
{
    Target t;
    for (const QString &n : typed)
    {
        const auto it = names.light.constFind(n.toLower());
        if (it != names.light.constEnd())
        {
            if (it->kind == FixtureChoice)
                t.fixtures << it->id;
            else if (it->kind == StageGroupChoice)
                t.fixtures += m_st->stageLights(it->id);
            else if (it->set)
                t.sets << it->id;
            else
                t.groups << it->id;
            continue;
        }
        // A named layer of the cue.
        for (const ResolvedLayer &l : names.cue.layers)
            if (!l.name.isEmpty() && !l.target.isOpaque() && l.name.compare(n, Qt::CaseInsensitive) == 0)
            {
                t.groups += l.target.groups;
                t.fixtures += l.target.fixtures;
                t.sets += l.target.sets;
                break;
            }
    }
    return t;
}

ShowTreeCommand::Place ShowTreeCommand::placeOf(const QString &head, const Context &context, const Names &show,
                                                const Reading &reading) const
{
    QString rest;
    Context on;
    if (context.build == nullptr && afterCues(head, context, &rest, &on))
        return placeOf(rest, on, show, reading);
    if (const QString tried = context.build == nullptr ? triedLine(head) : QString(); !tried.isEmpty())
        return placeOf(tried, context, show, reading);
    Place p;
    QStringList targets = show.lights;
    for (const ResolvedLayer &l : show.cue.layers)
        if (!l.name.isEmpty())
            targets << l.name;
    const QString text = head.trimmed();
    p.joined = text.endsWith(QLatin1Char(',')) || text.endsWith(QLatin1Char('+'));
    QString spaced = text;
    spaced.replace(QLatin1Char(','), QStringLiteral(" , "));
    p.tokens = lineWords(spaced);
    for (QString &t : p.tokens)
        t = t.toLower();
    if (!p.tokens.isEmpty())
    {
        p.first = p.tokens.first() == QLatin1String("look") ? QStringLiteral("hit") : p.tokens.first();
        p.last = p.tokens.last();
    }

    // The attribute whose value is next: in a line of looks, not a slot of a
    // command's form. A group may be called "Zoom".
    const bool command = word(p.first) != nullptr && form(word(p.first)).isValid();
    const bool looks = !p.tokens.isEmpty() && reading.places.isEmpty() && reading.words.isEmpty();
    if (looks && !text.endsWith(QLatin1Char('"')) && !attributeKey(p.last).isEmpty()
        && !(p.tokens.count() == 1 && targets.contains(p.last, Qt::CaseInsensitive)))
    {
        p.key = attributeKey(p.last) == stepWordKey() ? KeyColour : attributeKey(p.last);
        p.attribute = attributeKey(p.last) == stepWordKey() ? stepWordKey() : p.last;
    }

    // Lights: a line of looks, or a command that takes some.
    const bool looksLine = looks && !command;
    p.cueLayers = reading.places.contains(QLatin1String("layer"))
                  || (p.first == QLatin1String("remove") && reading.places.contains(QLatin1String("groups")));
    p.lights = p.tokens.isEmpty() || looksLine || p.cueLayers || reading.places.contains(QLatin1String("groups"))
               || reading.places.contains(QLatin1String("parent")) || reading.places.contains(QLatin1String("fixture"));
    const bool cueLook = p.first == QLatin1String("cue") && p.tokens.value(1) == QLatin1String("look");
    if (p.lights || !p.key.isEmpty() || cueLook)
        p.haveCue = show.haveCue;

    // The names typed for this layer (after the last ',' and any "in"),
    // and the attributes that have a value already.
    if (!p.tokens.isEmpty())
    {
        int i = command ? int(p.tokens.first().length()) : 0;
        QStringList names;
        while (i < text.length())
        {
            if (text.at(i) == QLatin1Char(' ') || text.at(i) == QLatin1Char('+'))
            {
                ++i;
                continue;
            }
            if (text.at(i) == QLatin1Char(','))
            {
                names.clear();
                ++i;
                continue;
            }
            const QString n = nameAt(text, &i, targets);
            if (n.isEmpty())
            {
                const int end = int(text.indexOf(QLatin1Char(' '), i));
                const QString w = text.mid(i, end < 0 ? -1 : end - i).toLower();
                if (w != QLatin1String("layer") && w != QLatin1String("cue") && w != QLatin1String("to")
                    && w != QLatin1String("from"))
                    break;              // the looks, or a name that isn't one
                i += int(w.length());
                names.clear();
                continue;
            }
            names << n;
            p.used.insert(n.toLower());
        }
        if (!names.isEmpty() && (looksLine || p.first == QLatin1String("copy") || p.first == QLatin1String("update")))
            p.target = targetOf(names, show);
    }
    if (looksLine || cueLook)
        for (const QString &t : p.tokens)
            if (!attributeKey(t).isEmpty())
                p.used.insert(t);
    // On the layers selected: what the first of them has.
    if (p.target.isEmpty() && !context.layers.isEmpty() && !cueLook)
        if (const Cue *c = m_st->cue(context.layers.first().first))
            if (const Layer *l = c->layer(context.layers.first().second))
                p.target = l->target;
    return p;
}

/****************************************************************************
 * The choices
 ****************************************************************************/

/** What @a look is, in words: "Blue", "none", "+2.5". */
QString ShowTreeCommand::lookWords(const Look &look) const
{
    if (look.none)
        return tr("none");
    if (!look.value.isEmpty())
        return isLineParamKey(look.key) ? ShowTreeController::lineParamText(look.key, look.value) : look.value;
    QStringList names;
    for (quint32 id : look.palettes)
        if (const QLCPalette *p = m_doc->palette(id))
            names << p->name();
    return names.join(QStringLiteral(" + "));
}

/** What a layer plays: "Colour Blue, Dimmer Half". */
QString ShowTreeCommand::layerWords(const ResolvedLayer &layer) const
{
    QStringList out;
    for (const Look &l : layer.playedLooks())
    {
        const QString v = lookWords(l);
        if (!v.isEmpty())
            out << QStringLiteral("%1 %2").arg(keyLabel(l.key), v);
    }
    return out.join(QStringLiteral(", "));
}

ShowTreeCommand::Offer ShowTreeCommand::offerAt(const QString &head, const QString &partial, const Context &context,
                                                const Names &show, Match match) const
{
    Offer offer;
    offer.head = head;
    offer.partial = partial;
    auto known = show.readings.constFind(head);
    if (known == show.readings.constEnd())
    {
        Reading fresh;
        if (read(head, context, &fresh))
            fresh.place = placeOf(head, context, show, fresh);
        known = show.readings.insert(head, fresh);
    }
    if (!known->reads)
        return offer;
    const Reading reading = known.value();
    const Place &p = reading.place;
    offer.reads = true;
    offer.typeIn = typeIn(p, reading);

    // The word whose syntax says how the line goes on.
    if (!p.key.isEmpty())
        offer.word = word(p.attribute == stepWordKey() ? QStringLiteral("step") : p.attribute);
    for (int i = int(p.tokens.count()) - 1; i > 0 && offer.word == nullptr && !p.target.isEmpty(); --i)
        if (!attributeKey(p.tokens.at(i)).isEmpty() && !show.light.contains(p.tokens.at(i)))
            offer.word = word(p.tokens.at(i));
    if (offer.word == nullptr && !p.first.isEmpty())
        offer.word = show.light.contains(p.first) || word(p.first) == nullptr
                         ? word(QStringLiteral("layer")) : word(p.first);

    offer.syntax = !reading.forms.isEmpty() ? reading.forms.join(QStringLiteral(" | "))
                   : offer.word == nullptr ? QString() : offer.word->syntax;

    // How well a name fits what was typed: 0 it begins so, 1 a word in it
    // does, 2 it is in there, -1 it doesn't.
    auto fit = [&partial](const QString &name) {
        if (name.startsWith(partial, Qt::CaseInsensitive))
            return 0;
        int best = -1;
        for (int at = int(name.indexOf(partial, 1, Qt::CaseInsensitive)); at > 0;
             at = int(name.indexOf(partial, at + 1, Qt::CaseInsensitive)))
        {
            if (!name.at(at - 1).isLetterOrNumber())
                return 1;
            best = 2;
        }
        return partial.length() >= 2 ? best : -1;
    };
    /* A slip of a key or two ("twoers"), once nothing fits as typed. */
    const int slips = partial.length() >= 8 ? 2 : 1;
    auto slip = [&partial, slips](const QString &name) {
        return partial.length() >= 3 && qAbs(int(name.length() - partial.length())) <= slips
               && typoDistance(partial.toLower(), name.toLower()) <= slips;
    };

    struct Row
    {
        Choice c;
        int fit = 0;
        int rank = 0;               // what it is, likeliest first
        int order = 0;              // among those: the order given (else by name)
    };
    QList<Row> rows;
    QSet<QString> have;
    auto fits = [&](const QString &name) {
        const int f = match == Slips ? (slip(name) ? 3 : -1) : fit(name);
        return match == Begins && f > 0 ? -1 : f;
    };
    auto put = [&](Choice c, int rank, int order = 0, int as = -1) {
        const QString id = c.name.toLower();
        if (have.contains(id))
            return;
        const int f = as >= 0 ? as : fits(c.name);
        if (f < 0)
            return;
        if (c.name.compare(partial, Qt::CaseInsensitive) == 0)
            rank = -1;              // typed whole
        have.insert(id);
        if (c.text.isEmpty())
            c.text = typed(c.name, false);
        rows << Row { c, f, rank, order };
    };

    // --- The selected cue's layers, where lights stand.
    const bool bare = p.tokens.isEmpty();
    const bool carried = p.first == QLatin1String("untrack") || p.first == QLatin1String("bring")
                         || p.first == QLatin1String("starthere");
    const bool swaps = p.first == QLatin1String("swap");
    if (p.lights && p.haveCue && p.key.isEmpty()
        && (bare || p.cueLayers || p.joined || swaps || p.last == QLatin1String("layer"))
        && p.first != QLatin1String("set") && !(p.first == QLatin1String("add") && !p.cueLayers))
    {
        int order = 0;
        for (const ResolvedLayer &l : show.cue.layers)
        {
            if (l.target.isOpaque() && (!p.cueLayers || carried
                                        || p.first == QLatin1String("add") || p.first == QLatin1String("remove")))
                continue;
            // untrack, bring, starthere: only what is carried in.
            if (carried && l.own)
                continue;
            // copy, delete, add, remove, swap: a layer of the cue's own.
            if ((p.cueLayers || swaps) && !l.own && !carried && p.first != QLatin1String("release"))
                continue;
            Choice c;
            c.kind = LayerChoice;
            c.id = l.layerId;
            c.here = true;
            const Cue *own = m_st->cue(context.cue);
            const Layer *layer = own == nullptr ? nullptr : own->layer(l.layerId);
            const QString called = layer == nullptr ? QString() : layer->name;
            // By its name, or when that isn't what is typed by its groups.
            c.text = layerText(l.target, called.isEmpty() || fits(called) >= 0 ? called : QString());
            c.name = c.text;
            c.name.remove(QLatin1Char('"'));
            if (c.name.isEmpty() || p.used.contains(c.name.toLower()))
                continue;
            // Several groups are one choice until the first is typed whole.
            const int parts = int(l.target.groups.count() + l.target.sets.count() + l.target.fixtures.count());
            if (parts > 1 && partial.contains(QLatin1Char(' ')) && (layer == nullptr || layer->name.isEmpty()))
                continue;
            const QString plays = layerWords(l);
            const CueList *list = m_st->listOfCue(context.cue);
            const int from = list == nullptr || l.own ? -1 : list->indexOf(l.fromCue);
            c.lights = l.target.signature();
            c.meaning = !plays.isEmpty() ? plays : l.target.isOpaque() ? tr("▣ function") : tr("in this cue");
            if (from >= 0)
                c.meaning = tr("%1 (from %2)").arg(c.meaning, m_st->cueNumber(*list, from));
            put(c, 1, order++);
        }
    }

    // --- What the grammar takes here.
    const CueList *list = m_st->cueList(listOfNumbers(context));
    QSet<QString> attributes;
    for (const QString &a : attributeWords())
        attributes.insert(a);
    QSet<QString> lightNames;
    if (p.lights && p.key.isEmpty())
        lightNames = QSet<QString>(show.lights.begin(), show.lights.end());
    const bool afterLights = !p.target.isEmpty() && p.key.isEmpty() && !p.joined;

    // The palettes of the value's kind: now on the layer, picked lately,
    // used in this cue list.
    const ResolvedLayer *now = nullptr;
    if (p.haveCue && !p.target.isEmpty())
        now = show.cue.layer(p.target);
    else if (p.haveCue && p.first == QLatin1String("copy") && p.tokens.count() == 1)
        // copy colour to …: a look of the layer selected.
        if (const Layer *on = m_st->cue(context.cue)->layer(context.layer != invalidId() ? context.layer : context.layers.value(0).second))
            now = show.cue.layer(on->target);
    QSet<quint32> playing, inList;
    if (!p.key.isEmpty() || p.first == QLatin1String("palette") || p.first == QLatin1String("pal")
        || p.first == QLatin1String("replace"))
    {
        if (now != nullptr)
            for (auto it = now->values.constBegin(); it != now->values.constEnd(); ++it)
                if (it.key() == p.key || (p.key == KeyEffectPrefix && isEffectKey(it.key())))
                    playing += QSet<quint32>(it.value().look.palettes.begin(), it.value().look.palettes.end());
        auto use = [&inList](const QList<Look> &looks) {
            for (const Look &l : looks)
            {
                inList += QSet<quint32>(l.palettes.begin(), l.palettes.end());
                inList += QSet<quint32>(l.own.begin(), l.own.end());
            }
        };
        if (list != nullptr)
            for (const Cue &c : list->cues)
            {
                use(c.looks);
                for (const Layer &l : c.layers)
                    use(l.looks);
            }
    }
    QHash<QString, const QLCPalette *> palettes;
    const bool wantPalettes = !p.key.isEmpty() || !p.lights;
    if (wantPalettes)
        for (const QLCPalette *pal : m_doc->palettes())
        {
            if (m_st->isInlinePalette(pal->id()) || pal->name().isEmpty())
                continue;
            const QString pk = m_st->keyForPalette(pal->id());
            if (p.key.isEmpty() || pk == p.key || (p.key == KeyEffectPrefix && isEffectKey(pk)))
                if (!palettes.contains(pal->name().toLower()))
                    palettes.insert(pal->name().toLower(), pal);
        }
    // One palette for another: of the kind of the one named.
    const QLCPalette *instead = p.first == QLatin1String("replace") && p.last == QLatin1String("with")
                                    ? palettes.value(head.trimmed().mid(int(p.first.length())).chopped(4)
                                                         .remove(QLatin1Char('"')).trimmed().toLower()) : nullptr;
    auto paletteChoice = [&](const QLCPalette *pal) {
        if (instead != nullptr && (pal == instead || pal->type() != instead->type()))
            return;
        Choice c;
        c.kind = PaletteChoice;
        c.name = pal->name();
        c.id = pal->id();
        c.here = playing.contains(pal->id());
        QStringList say;
        if (c.here)
            say << tr("on it now");
        if (p.key.isEmpty())
            say << QLCPalette::typeToString(pal->type());
        else if (pal->type() == QLCPalette::Dimmer)
            say << tr("%1%").arg(qRound(pal->intValue1() * 100.0 / 255.0));
        else if (pal->type() == QLCPalette::Color && pal->rgbValue().isValid())
            say << pal->rgbValue().name(QColor::HexRgb);
        if (!pal->path().isEmpty())
            say << pal->path();
        c.meaning = say.join(QStringLiteral(" · "));
        const int recent = int(context.recentPalettes.indexOf(pal->id()));
        if (recent >= 0)
            put(c, 2, recent);
        else
            put(c, inList.contains(pal->id()) ? 3 : 4);
    };

    // Cues: the selected one and those after it, then the ones before; each
    // with its sub-cues, where the word takes one.
    static const QStringList subsToo { "cue", "copy", "dup", "delete", "swap", "skip", "unskip", "replace", "fade", "hold",
                                       "note" };
    const bool wantCues = reading.places.contains(QLatin1String("cue"));
    const QList<Numbered> numbered = wantCues ? numberedCues(context) : QList<Numbered>();
    const int cues = int(numbered.count());
    quint32 onList = invalidId();
    const quint32 here = hitCueOf(context, &onList);
    const CueList *mainList = list != nullptr && list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
    const QList<Section> songs = cues > 0 && mainList != nullptr ? m_st->sections(mainList->id) : QList<Section>();
    // In a song: its cues before any other's, by their short numbers too.
    const Dir in = cues > 0 ? dirOf(context) : Dir();
    const QString inSong = mainList != nullptr && in.list == mainList->id ? in.song : QString();
    const Numbering numbering = inSong.isEmpty() ? Numbering::None : m_st->listNumbering(mainList->id);
    const int parts = inSong.isEmpty() ? 0 : numberParts(*mainList);
    QSet<int> ofSong;
    for (const Section &s : songs)
        if (!inSong.isEmpty() && sectionId(s) == inSong)
            for (int i = s.first; i <= s.last; ++i)
                ofSong.insert(i);
    int firstCue = -1;
    QHash<QString, int> cueAt;
    for (int i = 0; i < cues; ++i)
    {
        cueAt.insert(numbered.at(i).number, i);
        if (numbered.at(i).list->cues.at(numbered.at(i).index).id == here)
            firstCue = i;
    }
    for (int i = 0; i < cues && firstCue < 0; ++i)
        if (ofSong.isEmpty() || ofSong.contains(numbered.at(i).main))
            firstCue = i;
    // The cue a number typed before means here ("3 thru" in a song).
    auto cueTyped = [&](const QString &t) {
        if (!isCueCode(t))
            return -1;
        const QString full = mainList == nullptr ? t : numberHere(t, *mainList, context, nullptr);
        for (const QString &n : { t.toUpper(), full })
            if (cueAt.contains(n))
                return cueAt.value(n);
        for (int i = 0; i < cues && !full.isEmpty(); ++i)       // 4.1, with no such cue: 4.S1
            if (numbered.at(i).list->isSubCues() && answersTo(numbered.at(i).number, full))
                return i;
        return -1;
    };
    const int thruFrom = p.last == QLatin1String("thru") ? cueTyped(p.tokens.value(p.tokens.count() - 2)) : -1;
    // Not onto itself: the cues named already, else the one selected.
    QSet<quint32> notThese;
    if (cues > 0 && QStringList({ "copy", "dup", "swap", "move" }).contains(p.first))
    {
        // A copy may go right after the cue it is of: only one with no name
        // leaves that out (dup alone does it).
        const bool between = p.first != QLatin1String("move")
                             && (p.last == QLatin1String("before") || p.last == QLatin1String("after"));
        bool said = false;
        for (const QString &t : p.tokens)
            if (cueTyped(t) >= 0)
            {
                const Numbered &n = numbered.at(cueTyped(t));
                said = true;
                if (!between)
                    notThese.insert(n.list->cues.at(n.index).id);
            }
        const bool goes = p.tokens.contains(QLatin1String("to")) || p.last == QLatin1String("before")
                          || p.last == QLatin1String("after");
        const bool ofCue = p.tokens.value(1) != QLatin1String("hit") && !ShowTreeController::isHitCode(p.tokens.value(1))
                           && !m_st->isLook(context.cue);
        if (goes && ofCue && !said)
        {
            notThese.insert(context.cue);
            if (p.first == QLatin1String("move"))
                notThese += QSet<quint32>(context.cues.begin(), context.cues.end());
        }
    }

    // Cues put in between: anyway and points only where the cues after have
    // to make room, and then what each does.
    QString roomAnyway, roomPoints;
    const bool puts = context.build == nullptr
                      && QStringList({ "copy", "dup", "paste", "move" }).contains(p.first)
                      && (reading.words.contains(QStringLiteral("points")))
                      && roomWords(head, context, &roomAnyway, &roomPoints);
    // Only cues go in between, not a hit or a layer.
    const bool goesBetween = p.first == QLatin1String("paste") ? !clipboard.cues.isEmpty()
                             : p.tokens.count() > 2 || (p.tokens.count() == 2 && p.last != QLatin1String("cue"))
                                   || (m_st->cue(context.cue) != nullptr && !m_st->isLook(context.cue)
                                       && (p.first != QLatin1String("copy") || (context.layer == invalidId() && context.layers.isEmpty())));

    // copy times to …, move cue after …: what is selected needs no name.
    // Those words come only while there is one, behind those to name.
    static const QStringList copied { "cue", "times", "layer", "hit", "list", "song", "production" };
    const QString ofKind = p.tokens.count() == 2 && copied.contains(p.last) ? p.last : QString();
    const bool unnamed = (p.tokens.count() == 1 || !ofKind.isEmpty())
                         && QStringList({ "copy", "dup", "move" }).contains(p.first);
    const bool layerIsOn = context.layer != invalidId() || !context.layers.isEmpty();
    const bool isThere = ofKind == QLatin1String("layer") ? layerIsOn
                         : ofKind == QLatin1String("hit") ? m_st->isLook(context.cue)
                         : ofKind == QLatin1String("list") ? mainList != nullptr && m_st->cueList(context.list) == list
                         : ofKind == QLatin1String("production") ? m_st->production(context.production) != nullptr
                         : ofKind == QLatin1String("song") ? list != nullptr && !songsCalled(list->id, QString(), context).isEmpty()
                         : m_st->cue(context.cue) != nullptr && (p.first != QLatin1String("move") || !m_st->isLook(context.cue));
    // The name of what a copy that names nothing is of.
    auto selectedName = [&](ChoiceKind kind) -> QString {
        if (kind == ProductionChoice)
            return m_st->production(context.production) == nullptr ? QString() : m_st->production(context.production)->name;
        if (kind == ListChoice)
            return mainList == nullptr || m_st->cueList(context.list) == nullptr ? QString() : mainList->name;
        const QList<Section> on = kind == SongChoice && mainList != nullptr ? songsCalled(mainList->id, QString(), context)
                                                                             : QList<Section>();
        return on.isEmpty() ? QString() : on.first().name;
    };

    // copy … to: what it is a copy of, and the kinds of thing that takes it. A
    // song and a cue list take cues; a layer goes to cues, and to lights.
    const int toAt = int(p.tokens.indexOf(QLatin1String("to")));
    QString copyOf;
    if ((p.first == QLatin1String("copy") || p.first == QLatin1String("dup")) && toAt > 0)
    {
        const QString said = p.tokens.value(1);
        copyOf = copied.contains(said) ? said
                 : isCueCode(said) ? QStringLiteral("cue")
                 : ShowTreeController::isHitCode(said) ? QStringLiteral("hit")
                 : toAt > 1 || layerIsOn ? QStringLiteral("layer")
                 : m_st->cue(context.cue) != nullptr ? (m_st->isLook(context.cue) ? QStringLiteral("hit") : QStringLiteral("cue"))
                 : m_st->cueList(context.list) == nullptr ? QStringLiteral("production")
                 : !context.section.isEmpty() ? QStringLiteral("song") : QStringLiteral("list");
    }
    auto takesIt = [&](ChoiceKind kind) {
        if (copyOf.isEmpty() || p.last != QLatin1String("to"))
            return true;                // to list …: said
        const QString to = kind == CueChoice ? QStringLiteral("cue") : kind == SongChoice ? QStringLiteral("song")
                           : kind == ListChoice ? QStringLiteral("list")
                           : kind == ProductionChoice ? QStringLiteral("production") : QString();
        if (to.isEmpty() || to == copyOf)
            return true;
        if (copyOf == QLatin1String("cue") || copyOf == QLatin1String("hit"))
            return to != QLatin1String("production");
        if (copyOf == QLatin1String("layer") || copyOf == QLatin1String("times"))
            return to == QLatin1String("cue");
        // Of what the prompt ends in: a song into a list, a list into a production.
        return toAt == 1 && ((copyOf == QLatin1String("song") && to == QLatin1String("list"))
                             || (copyOf == QLatin1String("list") && to == QLatin1String("production")));
    };

    // cd, ls: the places from here, as pathsFrom() has them.
    bool numberTyped = false;
    const bool wantPath = reading.places.contains(QLatin1String("path"));
    if (wantPath)
    {
        int order = 0;
        const Dir from = dirOf(context);
        const QString begun = partial.mid(partial.lastIndexOf(QLatin1Char('/')) + 1);
        // Where Enter goes with what is typed: that one first.
        Dir enter;
        const bool enters = !partial.isEmpty() && match != Slips && findDir(partial, from, &enter, nullptr);
        const Numbering counts = m_st->listNumbering(from.list);
        const int most = m_st->cueList(from.list) == nullptr ? 0 : numberParts(*m_st->cueList(from.list));
        for (const PathName &way : pathsFrom(partial, from, show.everyCue))
        {
            Choice c;
            c.name = way.name;
            c.text = way.more && way.name != QLatin1String("/") ? way.name + QLatin1Char('/') : way.name;
            // /Fall/Set 1/ and Tab: Thriller, the rest is in the line.
            const int typedTo = int(partial.lastIndexOf(QLatin1Char('/'))) + 1;
            if (!way.above && typedTo > 0 && way.name.length() == typedTo + way.last.length())
                c.shown = way.last;
            const Dir &d = way.dir;
            const bool song = d.cues.isEmpty() && !d.song.isEmpty();
            if (way.above)
                c.kind = WordChoice;                // a click means the row, not the way up
            else if (!d.layers.isEmpty())
            {
                c.kind = LayerChoice;
                c.id = d.layers.first().second;
            }
            else if (!d.cues.isEmpty())
            {
                c.kind = m_st->isLook(d.cues.first()) ? HitChoice : CueChoice;
                c.id = d.cues.first();
            }
            else if (song)
                c.kind = SongChoice;
            else
            {
                c.kind = d.list != invalidId() ? ListChoice : ProductionChoice;
                c.id = d.list != invalidId() ? d.list : d.production;
            }
            const bool numbered = song && !d.song.startsWith(QLatin1Char('#'));
            // By a number: cd 2, a cue's as a line takes it there, or a song's.
            const bool here = enters && enter == d && !way.above;
            bool number = here, whole = false;
            if (isCueNumber(begun) && match != Slips && !way.above)
            {
                QStringList numbers;
                if (c.kind == CueChoice && d.song == from.song && !from.song.isEmpty())
                    numbers = shortNumbers(way.last, d.song, counts, most);
                else if (numbered && begun == partial)
                    numbers << d.song;
                for (const QString &n : std::as_const(numbers))
                {
                    number = number || n.startsWith(begun);
                    whole = whole || n == begun;
                }
                numberTyped = numberTyped || here;
            }
            int fit = number ? 0 : fits(c.name);
            // A cue by its name; its number goes in the line.
            const Cue *cue = fit < 0 && c.kind == CueChoice ? m_st->cue(c.id) : nullptr;
            if (cue != nullptr && !cue->name.isEmpty())
                fit = fits(way.name.chopped(way.last.length()) + cue->name);
            if (fit < 0 || have.contains(c.name.toLower()))
                continue;
            have.insert(c.name.toLower());
            QStringList say;
            if (way.above)
                say << (d.isTop() ? tr("the top") : dirName(d));
            else if (numbered && way.last != d.song)
                say << tr("song %1").arg(d.song);
            say << dirWords(d);
            c.meaning = say.join(QStringLiteral(" · "));
            whole = whole || c.name.compare(partial, Qt::CaseInsensitive) == 0;
            // In a song a number is a cue's before it is a song's.
            const int rank = here ? 0 : whole ? (song && !from.song.isEmpty() && isCueNumber(begun) ? 2 : 1) : 3;
            rows << Row { c, fit, rank, order++ };
        }
    }

    static const QStringList everyday { "cue", "record", "copy", "paste", "fade", "hold", "release", "delete", "move",
                                        "track", "block", "cueonly", "name", "undo", "help" };
    static const QStringList usual { "colour", "dimmer", "effect", "aim", "position", "gobo", "zoom", "beam",
                                     "shutter", "step", "formation", "spread", "group", "cross" };
    int given = 0;
    QSet<QString> library;                  // effects the show hasn't used yet
    if (p.key == KeyEffectPrefix)
        for (const QString &n : libraryEffectNames())
            library.insert(n.toLower());
    for (const QString &n : reading.names)
    {
        ++given;
        if (wantPath)
            continue;
        const bool aCue = cueAt.contains(n) && reading.places.contains(QLatin1String("cue"));
        if (!aCue && fits(n) < 0)
            continue;
        const QString low = n.toLower();
        const bool lower = n == low;            // the grammar's own words are lower case
        Choice c;
        c.name = n;

        // A value's: a palette, a ring's slot, none and clear.
        if (!p.key.isEmpty())
        {
            if (const QLCPalette *pal = palettes.value(low))
            {
                paletteChoice(pal);
                continue;
            }
            if (lower && (low == QLatin1String("none") || low == QLatin1String("off") || low == QLatin1String("clear")))
            {
                // off is none by another word; clear has something to clear.
                if (context.build != nullptr || (low == QLatin1String("off") && fit(QStringLiteral("none")) == 0))
                    continue;
                const bool own = now != nullptr && now->values.contains(p.key)
                                 && now->values.value(p.key).origin == Origin::Own;
                if (low == QLatin1String("clear") && !p.target.isEmpty() && p.haveCue && !own
                    && p.key != KeyEffectPrefix)
                    continue;
                c.meaning = smallWordMeaning(QString(), low == QLatin1String("off") ? QStringLiteral("none") : low);
                put(c, 9, given);
                continue;
            }
            if (p.attribute == QLatin1String("aim"))
            {
                c.kind = PlaceChoice;
                c.meaning = tr("stage target");
                put(c, 1, given);
                continue;
            }
            if (library.contains(low))
            {
                c.kind = PaletteChoice;
                c.meaning = tr("an effect of the library, not in the show yet");
                put(c, 6, given);
                continue;
            }
            c.kind = p.key == KeyColour ? ValueChoice : WordChoice;
            c.meaning = p.key == KeyColour ? tr("a slot of a colour ring")
                        : p.key == KeyEffectPrefix ? tr("a setting of the effect here") : smallWordMeaning(p.attribute, low);
            put(c, 5, given);
            continue;
        }

        // Cues, by number, with their names.
        if (aCue)
        {
            const int i = cueAt.value(n);
            const Numbered &at = numbered.at(i);
            if (!takesIt(CueChoice))
                continue;
            if (thruFrom >= 0 && (i <= thruFrom || at.list != numbered.at(thruFrom).list))
                continue;               // thru goes on to a later cue
            if (at.list->isSubCues() && at.list != list && !subsToo.contains(p.first))
                continue;
            const Cue &cue = at.list->cues.at(at.index);
            if (notThese.contains(cue.id))
                continue;
            // By its number from the front, or by its name or its song's
            // (`cue verse`); "1" is not the 1 inside 0.0.10.
            // A sub-cue's old form, 1.0.2.1, finds 1.0.2.S1.
            int as = n.startsWith(partial, Qt::CaseInsensitive) ? 0
                     : at.list->isSubCues() && plainCueNumber(n).startsWith(partial) ? 1 : -1;
            // In song 1, 2.3 is 1.2.3.
            const bool ours = ofSong.contains(at.main);
            if (as < 0 && ours && !at.list->isSubCues() && !partial.isEmpty())
                for (const QString &s : shortNumbers(n, inSong, numbering, parts))
                    as = s.startsWith(partial) ? 0 : as;
            c.kind = CueChoice;
            c.id = cue.id;
            c.here = cue.id == context.cue;
            QStringList say;
            if (!cue.name.isEmpty())
                say << cue.name;
            for (const Section &s : songs)
                if (at.main >= s.first && at.main <= s.last && !s.name.isEmpty())
                    say << s.name;
            if (as < 0 && match == Anywhere && partial.length() >= 2 && fit(say.join(QLatin1Char(' '))) >= 0)
                as = 2;
            if (as < 0)
                continue;
            if (c.here)
                say << tr("selected");
            c.meaning = say.join(QStringLiteral(" · "));
            // swap, and where a copy goes: before every light there is. copy
            // alone: last, a number that is begun finds them.
            const bool copies = p.first == QLatin1String("copy");
            put(c, swaps || (copies && p.tokens.contains(QLatin1String("to"))) ? 2 : copies && p.tokens.count() == 1 ? 9 : 5,
                (ofSong.isEmpty() || ours ? 0 : 2 * cues) + (i >= firstCue ? i - firstCue : cues + i), as);
            continue;
        }

        // The command's own words, in the order its form has them.
        if (reading.words.contains(n))
        {
            if (n == QLatin1String("thru") && p.tokens.value(p.tokens.count() - 2) == QLatin1String("thru"))
                continue;               // 3 thru 5 goes no further
            if (p.first == QLatin1String("release") && context.layers.isEmpty())
                continue;               // on, off: for the layers selected
            const bool goesOn = n == QLatin1String("to") || n == QLatin1String("before") || n == QLatin1String("after");
            if (unnamed && goesOn && !isThere)
                continue;
            if (n != QLatin1String("to") && goesOn && !goesBetween)
                continue;
            const bool room = puts && (n == QLatin1String("anyway") || n == QLatin1String("points"));
            const QString does = n == QLatin1String("points") ? roomPoints : roomAnyway;
            if (room && does.isEmpty())
                continue;
            c.meaning = room ? does : smallWordMeaning(p.first, n);
            if (c.meaning.isEmpty() && word(n) != nullptr)
                c.meaning = firstClause(word(n)->what);
            // After what there is to name, where that is a few things.
            // Doesn't ask: last, behind every place it can go.
            // swap 1.0.1 with 1.0.5: it needn't be said between two cues.
            put(c, n == QLatin1String("anyway") || n == QLatin1String("points") || (n == QLatin1String("with") && wantCues && cueAt.contains(p.last))
                       || (goesOn && (!ofKind.isEmpty() || (unnamed && p.first == QLatin1String("copy")))) ? 8
                   : n == QLatin1String("to") && (p.first == QLatin1String("copy") || p.first == QLatin1String("dup")) && !unnamed ? 0
                   : p.cueLayers || reading.places.contains(QLatin1String("type")) ? 2 : 1, given);
            continue;
        }
        // Its slots: a cue list, a song, a hit, a folder.
        const auto kind = reading.kinds.constFind(low);
        if (kind != reading.kinds.constEnd() && (!p.cueLayers || kind.value() == HitChoice))
        {
            c.kind = kind.value();
            if (!takesIt(c.kind))
                continue;
            c.meaning = c.kind != PlaceChoice ? nameWords(c.kind, n, context, show, &c.id)
                        : reading.places.contains(QLatin1String("marker")) ? tr("a marker")
                        : reading.places.contains(QLatin1String("station")) ? tr("a crew station")
                        : reading.places.contains(QLatin1String("blocking")) ? tr("a blocking") : tr("on the stage");
            // In the show's own order; not the one that is copied, nor what
            // it is in already.
            const bool copies = p.first == QLatin1String("copy") && p.tokens.contains(QLatin1String("to"));
            const QString said = QLatin1Char(' ') + head.simplified().remove(QLatin1Char('"')) + QLatin1Char(' ');
            const QString from = said.left(said.lastIndexOf(QLatin1String(" to "), -1, Qt::CaseInsensitive)).trimmed();
            const bool sayNone = from.count(QLatin1Char(' ')) == 0
                                 || (from.count(QLatin1Char(' ')) == 1 && copied.contains(from.section(QLatin1Char(' '), 1).toLower()));
            auto isNamed = [&](const QString &name, ChoiceKind of) {
                const bool cueOf = copyOf == QLatin1String("cue") || copyOf == QLatin1String("hit");
                if (copies && cueOf)            // a cue: not to the list it is in
                    return of == ListChoice && mainList != nullptr && mainList->name.compare(name, Qt::CaseInsensitive) == 0;
                if (copies && sayNone)
                    return selectedName(of).compare(name, Qt::CaseInsensitive) == 0;
                if (!copies)
                    return said.contains(QLatin1Char(' ') + name + QLatin1Char(' '), Qt::CaseInsensitive);
                return from.section(QLatin1Char(' '), 1).compare(name, Qt::CaseInsensitive) == 0
                       || from.section(QLatin1Char(' '), 2).compare(name, Qt::CaseInsensitive) == 0;
            };
            bool named = isNamed(n, c.kind);
            if (copies && c.kind == ListChoice && p.tokens.value(1) == QLatin1String("song"))
                named = mainList != nullptr && mainList->name.compare(n, Qt::CaseInsensitive) == 0;
            else if (copies && c.kind == ProductionChoice && p.tokens.value(1) == QLatin1String("list"))
            {
                const Production *in = m_st->production(c.id);
                named = in != nullptr && std::any_of(in->lists.begin(), in->lists.end(), [&](const CueList &l) {
                    return !l.looks && !l.isSubCues() && isNamed(l.name, ListChoice);
                });
            }
            if (copies && named)
                continue;
            put(c, named ? 7 : p.cueLayers || copies ? 3 : 2, given);
            continue;
        }
        if (reading.places.contains(QLatin1String("word")))
        {
            c.meaning = word(n) == nullptr ? QString() : firstClause(word(n)->what);
            put(c, 1, given);
            continue;
        }
        if (reading.places.contains(QLatin1String("type")) && lower && paletteTypeWord(n) != QLCPalette::Undefined)
        {
            c.meaning = tr("a new %1 palette").arg(QLCPalette::typeToString(QLCPalette::PaletteType(paletteTypeWord(n))));
            put(c, 1, given);
            continue;
        }

        // An attribute, after lights or for the layers selected.
        if (lower && attributes.contains(n) && (!bare || !lightNames.contains(n)))
        {
            const QString key = attributeKey(n);
            if (p.first == QLatin1String("copy") && p.tokens.contains(n))
                continue;               // copy Towers colour …: that one is copied
            c.kind = AttributeChoice;
            const int at = int(usual.indexOf(n));
            int rank = bare ? 0 : p.used.contains(n) ? 6 : 1;
            const Look *cueLook = nullptr;
            if (p.first == QLatin1String("cue"))
                if (const Cue *cue = m_st->cue(context.cue))
                    cueLook = cue->look(key);
            QString value;
            if (cueLook != nullptr)
                value = lookWords(*cueLook);
            else if (now != nullptr)
                for (auto it = now->values.constBegin(); it != now->values.constEnd() && value.isEmpty(); ++it)
                    if (it.key() == key || (key == KeyEffectPrefix && isEffectKey(it.key())))
                        value = lookWords(it.value().look);
            if (unnamed && p.first == QLatin1String("copy"))
            {
                if (!layerIsOn || value.isEmpty())
                    continue;
                rank = 4;
            }
            c.meaning = value.isEmpty() ? smallWordMeaning(QString(), n) : tr("now %1").arg(value);
            if (isLineParamKey(key))
            {
                // Only an aim at a line has these.
                const bool aims = p.tokens.contains(QLatin1String("aim")) || p.first == QLatin1String("cue")
                                  || (now != nullptr && now->values.contains(KeyPosition)
                                      && m_st->isLineAim(now->values.value(KeyPosition).look));
                if (context.build != nullptr)
                    continue;
                if (!aims)
                {
                    rank = 7;
                    c.meaning = tr("needs an aim at a line");
                }
            }
            else if (!p.target.isEmpty() && key != KeyEffectPrefix && key != stepWordKey() && key != KeyFormation)
            {
                int reach = 0, total = 0;
                m_st->lookReach(p.target, key, &reach, &total);
                if (total > 0 && reach == 0)
                {
                    rank = 7;
                    c.meaning = tr("these lights have none");
                }
            }
            put(c, rank, at < 0 ? given + 100 : at);
            continue;
        }

        // Lights.
        if (lightNames.contains(n) && !(lower && word(n) != nullptr))
        {
            if (p.cueLayers || p.used.contains(low))
                continue;               // only the cue's own layers; named already
            const Names::Light l = show.light.value(low);
            c.kind = l.kind;
            c.id = l.id;
            c.set = l.set;
            const int rank = afterLights || !bare ? 3 : partial.isEmpty() ? 4 : 2;
            if (l.kind == FixtureChoice)
            {
                if (const Fixture *f = m_doc->fixture(l.id))
                    c.meaning = tr("fixture · %1.%2").arg(f->universe() + 1).arg(f->address() + 1);
                put(c, 5);
            }
            else if (l.kind == StageGroupChoice || l.set)
            {
                c.meaning = l.set ? tr("set") : tr("stage group");
                put(c, rank);
            }
            else
            {
                const FixtureGroup *g = m_doc->fixtureGroup(l.id);
                if (l.path && g != nullptr && fits(g->name()) >= 0)
                    continue;           // it's there by its own name
                const int lights = g == nullptr ? 0 : int(g->fixtureList().count());
                c.meaning = lights == 1 ? tr("1 light") : tr("%1 lights").arg(lights);
                if (g != nullptr && !g->path().isEmpty() && !l.path)
                    c.meaning += QStringLiteral(" · ") + g->path();
                // Its folder path is another way to say it: after the names.
                put(c, l.path ? 5 : rank);
            }
            continue;
        }

        // The command words, at a line's start.
        if (bare)
        {
            if (context.build != nullptr && showTreeOnlyWord(n))
                continue;
            if (levelHides(n))
                continue;
            const Word *w = word(n);
            // Two spellings of one word are one choice.
            if (w != nullptr && w->word != n && w->word.left(6) == n.left(6) && fit(w->word) == 0)
                continue;
            // The four modes are one word of the table: each says its own.
            const bool mode = w != nullptr && w->word == QLatin1String("track");
            c.meaning = mode ? smallWordMeaning(QString(), n) : w == nullptr ? QString() : firstClause(w->what);
            const int at = int(everyday.indexOf(n));
            put(c, partial.isEmpty() ? 2 : 3, at < 0 ? given + 100 : at);
            continue;
        }

        // A look's small words: in, fade, delay, curve, its fade's cue.
        const QString small = lower ? smallWordMeaning(p.first, n) : QString();
        if (!small.isEmpty() && !p.tokens.isEmpty() && reading.places.isEmpty())
        {
            if (context.build != nullptr && !p.target.isEmpty()
                && QStringList({ "in", "fade", "delay", "curve" }).contains(n))
                continue;               // a cue's, not a scene's
            c.meaning = small;
            // Its own times come behind the next attribute.
            put(c, !p.target.isEmpty() ? 2 : 1, given);
            continue;
        }
        if (p.cueLayers)
            continue;                   // a function the cue doesn't have
        if (const Function *f = functionNamed(n, show))
        {
            c.kind = FunctionChoice;
            c.id = f->id();
            c.meaning = Function::typeToString(f->type());
            put(c, 4);
            continue;
        }
        if (const QLCPalette *pal = palettes.value(low))
        {
            paletteChoice(pal);
            continue;
        }
        put(c, 4, given);
    }

    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.fit != b.fit)
            return a.fit < b.fit;
        if (a.rank != b.rank)
            return a.rank < b.rank;
        if (a.order != b.order)
            return a.order < b.order;
        return naturalCompare(a.c.name, b.c.name) < 0;
    });
    for (const Row &r : rows)
    {
        if (r.fit == 0)
            ++offer.begin;
        offer.choices << r.c;
    }
    if (partial.isEmpty() && rows.isEmpty() && offer.typeIn.isEmpty() && !reading.places.isEmpty())
        offer.note = nothingFor(reading, p);
    else if (m_st->cueList(context.list) == nullptr && list != nullptr
             && std::any_of(rows.begin(), rows.end(), [](const Row &r) { return r.c.kind == CueChoice; }))
        offer.note = tr("Cues of “%1”.").arg(list->name);
    // "Towers c": colour, not a group that happens to begin with a c; "colour
    // bl": the palette Blue, not a ring's Blue/Purple.
    if (offer.begin > 1 && !partial.isEmpty())
    {
        const Row &a = rows.at(0);
        const Row &b = rows.at(1);
        offer.sure = numberTyped || (a.c.kind == AttributeChoice && a.rank == 1 && !bare && b.c.kind != AttributeChoice && !b.c.here)
                     || (a.c.kind == PaletteChoice && b.c.kind == ValueChoice);
    }
    return offer;
}

const Function *ShowTreeCommand::functionNamed(const QString &name, const Names &show) const
{
    if (show.functions.isEmpty())
        for (const Function *f : m_doc->functions())
            if (!show.functions.contains(f->name().toLower()) && !m_st->isGenerated(f->id()))
                show.functions.insert(f->name().toLower(), f);
    return show.functions.value(name.toLower(), nullptr);
}

/** What @a name, one of a command's own (a cue list, a song, a hit), is;
 *  @a id its id. */
QString ShowTreeCommand::nameWords(ChoiceKind kind, const QString &name, const Context &context, const Names &show,
                                   quint32 *id) const
{
    auto same = [&name](const QString &n) { return n.compare(name, Qt::CaseInsensitive) == 0; };
    switch (kind)
    {
        case ListChoice:
            for (const Production &p : m_st->productions())
                for (const CueList &l : p.lists)
                    if (same(l.name) && (*id == invalidId() || p.id == context.production))
                        *id = l.id;
            if (const CueList *l = m_st->cueList(*id))
                return l->cues.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(l->cues.count());
            break;
        case ProductionChoice:
            for (const Production &p : m_st->productions())
                if (same(p.name))
                {
                    *id = p.id;
                    return p.lists.count() == 1 ? tr("1 cue list") : tr("%1 cue lists").arg(p.lists.count());
                }
            break;
        case SongChoice:
            if (const CueList *l = m_st->cueList(context.list))
                for (const Section &s : m_st->sections(l->id))
                    if (same(s.name) && s.first >= 0)
                        return tr("from cue %1").arg(m_st->cueNumber(*l, s.first));
            break;
        case ReusableChoice:
            for (const ReusableLayer &r : m_st->reusableLayers())
                if (same(r.name))
                {
                    *id = r.id;
                    return tr("a layer on %1").arg(m_st->targetLabel(r.target));
                }
            for (const ReusableCue &r : m_st->reusableCues())
                if (same(r.name))
                {
                    *id = r.id;
                    return tr("a cue");
                }
            break;
        case FunctionChoice:
            if (const Function *f = functionNamed(name, show))
            {
                *id = f->id();
                return Function::typeToString(f->type());
            }
            break;
        case HitChoice:
            *id = ShowTreeController::isHitCode(name) ? hitOfCode(name, context) : invalidId();
            if (const Cue *hit = m_st->cue(*id))
                return hit->name;
            if (const CueList *l = m_st->cueList(m_st->looksSection(context.production)))
                for (const Cue &c : l->cues)
                    if (same(c.name))
                    {
                        *id = c.id;
                        return c.folder.isEmpty() ? tr("hit") : tr("hit in %1").arg(c.folder);
                    }
            break;
        case FolderChoice:
            return tr("folder");
        default:
            break;
    }
    return QString();
}

ShowTreeCommand::Offer ShowTreeCommand::offerPath(const QString &line, int from, const QString &word, const Context &context,
                                                  const Names &show) const
{
    const ShowTreeController::ReadCache once(m_st);
    const QString typedPath = pathTyped(line.mid(from), dirOf(context));
    const QString head = word + QLatin1Char(' ');
    Offer o;
    for (Match match : { Begins, Anywhere, Slips })
        if (o.choices.isEmpty())
            o = offerAt(head, typedPath, context, show, match);
    if (o.begin > 0 && !typedPath.isEmpty())
        o = offerAt(head, typedPath, context, show, Anywhere);
    // `..` and `/Fall` stay as they were typed, with no word before them.
    o.head = line.left(from);
    const QString before = line.left(from).trimmed();
    if (before.compare(word, Qt::CaseInsensitive) == 0 || before == QLatin1String("."))
        o.head = line.left(from) + QLatin1Char(' ');
    return o;
}

ShowTreeCommand::Offer ShowTreeCommand::offer(const QString &line, const Context &context) const
{
    const Names show = namesFor(context);
    const QScopedValueRollback<const QStringList *> once(m_targets, &show.lights);

    // cd, ls: all that follows is one path, spaces and all.
    QString pathWord;
    const int from = context.build != nullptr ? -1 : pathStart(line, &pathWord);
    if (from >= 0 && pathWord != QLatin1String("pwd") && line.mid(from).trimmed() != QLatin1String("-")
        && from < line.length())
        return offerPath(line, from, pathWord, context, show);

    // copy 1.2.1-1.2.2 …, copy 1.2.1-: a dash between cue numbers is thru,
    // and stays as it was typed. A name that begins so comes first.
    const Offer as = offerWords(line, context, show);
    const QString said = context.build != nullptr ? line : dashAsThru(line, true);
    if (said == line || (as.begin > 0 && !as.partial.isEmpty()))
        return as;
    Offer o = offerWords(said, context, show);
    if (!o.reads || o.choices.isEmpty() || !line.endsWith(o.partial))
        return as;
    o.head = line.left(line.length() - o.partial.length());
    return o;
}

ShowTreeCommand::Offer ShowTreeCommand::offerWords(const QString &line, const Context &context, const Names &show) const
{
    // A name begun with a quote: everything after it is the word.
    if (line.count(QLatin1Char('"')) % 2 == 1)
    {
        const int q = int(line.lastIndexOf(QLatin1Char('"')));
        Offer o = offerAt(line.left(q), line.mid(q + 1), context, show, Anywhere);
        o.quoted = true;
        for (Choice &c : o.choices)
            if (c.kind != LayerChoice)
                c.text = typed(c.name, true);
        return o;
    }

    // The word may hold spaces ("AT W" of "AT W ALL"): try it from each
    // word start back from the end, the longest first; the first whose head
    // reads and that something begins with wins, then one that is somewhere
    // in a name ("wash" of "Truss wash"), then a slip of the keys.
    QList<int> starts;
    for (int i = int(line.length()); i >= 0 && starts.count() < 6; --i)
    {
        if (i == 0 || line.at(i - 1) == QLatin1Char(' ') || line.at(i - 1) == QLatin1Char(',')
            || line.at(i - 1) == QLatin1Char('+'))
            starts.prepend(i);
    }
    Offer nothing;                      // where a word would stand, had one fitted
    nothing.head = line;
    // A word ended ("USTs effect "): what comes after it, before a name that
    // goes on from there ("Effect Mode").
    if (!line.isEmpty() && starts.last() == line.length())
    {
        const Offer o = offerAt(line, QString(), context, show, Begins);
        if (o.reads)
            return o;
    }
    for (Match match : { Begins, Anywhere, Slips })
        for (int start : std::as_const(starts))
        {
            const QString part = line.mid(start);
            if (part.contains(QLatin1Char('"')) || part.startsWith(QLatin1Char(' '))
                || (part.isEmpty() && match != Begins) || (match == Slips && part.endsWith(QLatin1Char(' '))))
                continue;
            Offer o = offerAt(line.left(start), part, context, show, match);
            if (o.reads)
                nothing = o;
            if (o.choices.isEmpty())
                continue;
            // The others it is in, behind those that begin with it.
            return match == Begins && !part.isEmpty() ? offerAt(o.head, part, context, show, Anywhere) : o;
        }
    nothing.choices.clear();
    return nothing;
}

/****************************************************************************
 * Tab
 ****************************************************************************/

QString ShowTreeCommand::typed(const QString &name, bool quoted)
{
    // As the reader takes it: whole, unless a ',' or '+' in it would split it.
    if (quoted || name.contains(QLatin1Char(',')) || (name.contains(QLatin1Char('+')) && name.length() > 1))
        return QStringLiteral("\"%1\"").arg(name);
    return name;
}

bool ShowTreeCommand::Offer::one() const
{
    // Nothing typed yet: the only thing there is, unless something that no
    // list has may be typed there too.
    if (partial.isEmpty())
        return choices.count() == 1 && typeIn.isEmpty() && !head.isEmpty();
    return begin == 1 || sure || (begin == 0 && choices.count() == 1);
}

QString ShowTreeCommand::Offer::with(int index) const
{
    return head + choices.at(index).text;
}

QString ShowTreeCommand::Offer::whole(int index) const
{
    // A place with more in it ends in a '/': what is in there goes on from it.
    const QString line = with(index);
    return line.endsWith(QLatin1Char('/')) ? line : line + QLatin1Char(' ');
}

QString ShowTreeCommand::completed(const Offer &o, const QString &line)
{
    if (o.one())
        return o.whole(0);
    if (o.partial.isEmpty() || o.choices.isEmpty())
        return line;                // listed only
    // The part every name that begins so shares (spelt as the first has it).
    if (o.begin == 0)
        return line;
    QString common = o.choices.first().name;
    for (int i = 1; i < o.begin; ++i)
        while (!o.choices.at(i).name.startsWith(common, Qt::CaseInsensitive))
            common.chop(1);
    // One fits by its number, not by how it begins: listed only.
    if (common.length() <= o.partial.length() || !common.startsWith(o.partial, Qt::CaseInsensitive))
        return line;
    return o.head + (o.quoted ? QStringLiteral("\"") : QString()) + common;
}

QString ShowTreeCommand::complete(const QString &line, const Context &context, QStringList *options) const
{
    const Offer o = offer(line, context);
    if (options != nullptr)
    {
        options->clear();
        for (const Choice &c : o.choices.mid(0, 10))
            *options << c.name;
    }
    return completed(o, line);
}

QString ShowTreeCommand::tab(const QString &line, const Context &context, QStringList *options, int *current, int step)
{
    auto say = [&]() {
        if (options != nullptr)
        {
            options->clear();
            for (const Choice &c : m_tab.choices)
                *options << c.name;
        }
        if (current != nullptr)
            *current = m_tabIndex;
    };
    const int count = int(m_tab.choices.count());
    if (line == m_tabLast && m_tabCycles)
    {
        // Again on what Tab gave: the next match, round and round.
        m_tabIndex = m_tabIndex < 0 ? (step > 0 ? 0 : count - 1) : (m_tabIndex + step + count) % count;
        m_tabLast = m_tab.with(m_tabIndex);
        say();
        return m_tabLast;
    }
    m_tab = offer(line, context);
    m_tabIndex = -1;
    m_tabLast = completed(m_tab, line);
    // One went in whole: Tab again starts on the next word.
    m_tabCycles = m_tab.choices.count() > 1 && !m_tab.one();
    say();
    return m_tabLast;
}

/* After what is typed when it reads as it is ("copy cue 1.0.2 to"), else in
   place of the word half typed ("copy cue 1.0.2 to 1."). */
static QStringList placesIn(const QString &line)
{
    const QString whole = line.trimmed().isEmpty() ? QString() : line.trimmed() + QLatin1Char(' ');
    QStringList heads { whole };
    const int cut = qMax(line.lastIndexOf(QLatin1Char(' ')),
                         qMax(line.lastIndexOf(QLatin1Char(',')), line.lastIndexOf(QLatin1Char('+'))));
    if (cut + 1 < line.length())
        heads << line.left(cut + 1);
    return heads;
}

bool ShowTreeCommand::Choice::isSame(const Choice &other) const
{
    return kind == other.kind && id == other.id && set == other.set
           && (id != invalidId() || name.compare(other.name, Qt::CaseInsensitive) == 0
               || (!shown.isEmpty() && shown.compare(other.name, Qt::CaseInsensitive) == 0));
}

QString ShowTreeCommand::placed(const QString &line, ChoiceKind kind, quint32 id, const Context &context) const
{
    Choice what;
    what.kind = kind;
    what.id = id;
    return placed(line, what, context);
}

QString ShowTreeCommand::placed(const QString &line, const Choice &what, const Context &context) const
{
    const Names show = namesFor(context);
    const QScopedValueRollback<const QStringList *> once(m_targets, &show.lights);
    for (const Offer &o : offersIn(line, context, show))
        for (int i = 0; i < o.choices.count(); ++i)
            if (o.choices.at(i).isSame(what))
                return o.whole(i);
    return QString();
}

QList<ShowTreeCommand::Offer> ShowTreeCommand::offersIn(const QString &line, const Context &context, const Names &show) const
{
    QList<Offer> out;
    // cd, ls: a path is one word, spaces and all; what is clicked goes in
    // after its last '/', else in place of what is typed.
    QString word;
    const int from = context.build != nullptr ? -1 : pathStart(line, &word);
    if (from >= 0 && word != QLatin1String("pwd"))
    {
        const QString upTo = line.left(from + int(line.mid(from).lastIndexOf(QLatin1Char('/'))) + 1);
        Names any = show;
        any.everyCue = true;
        out << offerPath(upTo.endsWith(QLatin1Char('/')) ? upTo : upTo.trimmed() + QLatin1Char(' '), from, word, context, any);
        return out;
    }
    const QString said = context.build != nullptr ? line : dashAsThru(line, true);
    for (const QString &head : placesIn(said))
    {
        out << offerAt(head, QString(), context, show, Begins);
        if (said == line)
            continue;
        // 1.2.1-1.2.2 stays as it was typed; after 1.2.1- comes the other.
        const bool open = said.endsWith(QLatin1Char(' ')) && !line.endsWith(QLatin1Char(' '));
        out.last().head = head.length() <= said.trimmed().length() ? line.left(line.length() - (said.length() - head.length()))
                          : open ? line : line.trimmed() + QLatin1Char(' ');
    }
    // delete, move: a layer goes in with the word it needs.
    for (int i = 0, n = int(out.count()); i < n; ++i)
        for (const Choice &c : out.at(i).choices)
            if (c.kind == WordChoice && c.name == QLatin1String("layer"))
            {
                const QString head = out.at(i).head + QStringLiteral("layer ");
                out << offerAt(head, QString(), context, show, Begins);
                break;
            }
    return out;
}

QList<ShowTreeCommand::Choice> ShowTreeCommand::placeable(const QString &line, const Context &context, bool *reads) const
{
    const Names show = namesFor(context);
    const QScopedValueRollback<const QStringList *> once(m_targets, &show.lights);
    QList<Choice> out;
    bool any = false;
    for (const Offer &o : offersIn(line, context, show))
    {
        any = any || o.reads;
        out += o.choices;
    }
    if (reads != nullptr)
        *reads = any;
    return out;
}
