/*
  Q Light Controller Plus
  showtreecommand.h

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

#ifndef SHOWTREECOMMAND_H
#define SHOWTREECOMMAND_H

#include <QStringList>
#include <QHash>
#include <QString>
#include <functional>

#include "qlcengine_export.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "commandform.h"

class Doc;
class Function;
class FixtureGroup;
class QLCPalette;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The Show Tree's optional command line (docs/design/SHOW_TREE_DESIGN.md §6C, D24):
 * a few words for what the mouse does, calling the same
 * ShowTreeController operations. Each command is one undo step; a command
 * that fails part way leaves the tree as it was.
 *
 *   cue 1.0.1 "Verse"            select cue 1.0.1, or make it
 *   cue + "Verse"                a new cue after the selected one (D23)
 *   track | block | cueonly | default | base     the selected cue's mode
 *   Towers colour Blue dimmer 45 a layer on Towers, then its looks; a value
 *                                typed reuses the palette that plays exactly
 *                                that, else makes one named as the show's are
 *   Towers Steps colour Red      ONE layer on both groups (as a drop is);
 *   Towers+Steps colour Red      the same
 *   Towers, Steps colour Red     a layer EACH (as an ⌥-drop is)
 *   cue look colour Red          a cue look
 *   Steps effect Sinelon colour Red              an effect with its own colour
 *   Towers gobo none             None: off here
 *   T1-CW colour Red             a fixture by name works as a group does;
 *   Movers/Front/Spots …         a group also by its folder path
 *   function Haze look           a function played as it is (opaque layer)
 *   release Towers               toggle Release on the cue's Towers layer (ends after it)
 *   untrack Towers               a carried-in Towers ends before the cue (Q222)
 *   include 0.0.3                include a cue (again: take it out)
 *   skip 0.0.3 [thru 0.0.5] [, 0.0.7]   skip cues (none named: the selected
 *                                one): GO passes over; unskip puts back
 *   mib on|off|show [list]       the list's move in black (show: the show's)
 *   nomib 0.0.3 [thru 0.0.5]     don't move in black into those cues (none
 *                                named: the selected one); allowmib undoes
 *   record [selected|running|lit]   Record as new cue: the setting says
 *                                which when the choices differ (or asks)
 *   list "01-Opener"             select that cue list, or make it
 *   song "Everybody Scream"      select that song, or make it (section)
 *   cd <path> · cd .. · ls · pwd where the line is, as a path: production,
 *                                cue list, song, cue, layer
 *                                (showtreecommandpath.cpp)
 *   set "Towers" SL SR           a group set (Make set), or its members again
 *   US in Steps colour Red       a child layer of the cue's Steps layer (§3.5)
 *   Towers aim DS-Edge spread 0 group pairs cross mirror
 *                                a line aim and its parameters (§3B)
 *   cue look spread +5           a cue's Spread: line aims only (D18)
 *   name "Hero"                  name the selected layer (or cue); "" = automatic
 *   reusable ["name"]            Make reusable: the selected layer (else cue)
 *   use BackStage                a reusable layer in the cue / a reusable cue after it
 *   unlink                       Unlink here: a plain copy of its own
 *   copy [cue 1.0.2] to 1.0.5    one thing onto another: a cue, a layer
 *   copy layer Towers to 1.0.5 thru 1.0.8        (from 1.0.2: another cue's),
 *   copy Towers colour to 1.0.5  some of its looks,
 *   copy Towers to Steps         one group like another,
 *   copy list "Act 1" to "Act 2" · copy production "Fall" to "Spring"
 *                                what isn't there is made; what is there is
 *                                replaced, asked first (Result::question: y
 *                                or n is the next line; `anyway` at the end
 *                                doesn't ask). Without a `to`: for paste
 *   replace Blue with Navy [<cues> | list]       a palette in every look there
 *   detach · detach list         a layer to a plain scene; the list to a plain chaser
 *   convert · convert apply      Convert to tracking: the plan, then do it
 *   palette colour "Amber 2" #ffb000 [in "01-Song"]   a new palette (R2)
 *   palette "Amber 2" rename "Amber" · move "01-Song" · dup · delete · edit
 *   palette folder "01-Song" [rename "02-Song" | delete]
 *   section ["Old"] rename "New" · list ["Old"] rename "New" · rename "New"
 *
 * Names need no quotes where what is typed can only be the name (`cue + Big
 * chorus block`); where it could be more, the line is refused and says how
 * to quote it. A new word reads a name with Reader::freeName() (something
 * may follow it) or Reader::restName() (nothing may).
 *   look "Hit 1" [in "Hits"]     select that busking look, or make it (R3)
 *   vcpage                       Make VC page: a button per look
 *   adopt "Old Scene"            Adopt as look: a scene becomes a look
 *   wb [<cue number>]           the selected cue (or layer), or that cue, in the
 *                                Workbench, docked in the tab (W3)
 *   delete · delete 0.0.3 thru 0.0.5 · delete layer Towers   the selected layer
 *                                (else cue), cues, or the cue's layers
 *   renumber 0.0.3 to 0.0.5 · renumber song [from 1] [step 1]
 *   move 0.0.3 after 0.0.7       as a drag: numbered to fit its new place
 *   fade 3 0.0.3 thru 0.0.5      hold, track, block, cueonly, default too: the
 *                                cues named, not the selected one
 *   target Announcer to DSC      the cue moves that stage target there: a mark
 *                                of the show, a stage area, home or off stage
 *   note Wait for the bow · needswork [off] [0.0.3 …]
 *   timecode 00:01:23:10 [0.0.3] · called at 1:02.5 [0.0.3]
 *   add USTs [to Towers] · remove USTs [from Towers]   a layer's groups
 *   dup · undo · redo
 *
 * Names are the Library's (groups, fixtures, palettes, functions), matched
 * whole and ignoring case; quote one with spaces ("AT W ALL") or let Tab
 * complete it -- Tab completes every word the grammar takes there.
 */
class QLC_ENGINE_EXPORT ShowTreeCommand
{
public:
    ShowTreeCommand(Doc *doc, ShowTreeController *controller);

    /** Build's command bar (W6): what a looks line came to, recorded
     *  instead of written to a cue. The groups and fixtures it named and the
     *  palettes its values meant (reused, or made) -- Build adds them to the
     *  scene it has loaded, as a drop of them would. */
    struct BuildEdit
    {
        QList<ShowTree::Target> targets;
        QList<quint32> palettes;
    };

    /** Where the line can be in the tree, as a folder of a path. A place:
     *  the top of it (no production), a production, a cue list (or the
     *  production's Hits), a song of a list. In it, a row or several: cues
     *  (sub-cues, hits), and in those, layers. */
    struct Dir
    {
        quint32 production = 0xFFFFFFFF;
        quint32 list = 0xFFFFFFFF;
        QString song = QString();   //!< ShowTree::sectionId(); empty: none
        QList<quint32> cues = QList<quint32>();
        QList<QPair<quint32, quint32>> layers = QList<QPair<quint32, quint32>>();   //!< (cue, layer), each of one of @a cues

        bool isTop() const { return production == 0xFFFFFFFF && cues.isEmpty(); }
        /** The production, list and song its rows are in. */
        Dir place() const { return Dir { production, list, song }; }
        bool operator==(const Dir &o) const
        {
            return production == o.production && list == o.list && song == o.song && cues == o.cues && layers == o.layers;
        }
        bool operator!=(const Dir &o) const { return !(*this == o); }
    };

    /** Where the command runs: the selected production, list and cue. */
    struct Context
    {
        /** Non-null: the line runs in Build (docs/design/WORKFLOW_DESIGN.md
         *  W6). Words of the Show Tree alone (cue, list, record, include…)
         *  answer "Show Tree only"; a looks line fills this in and changes
         *  no cue. */
        BuildEdit *build = nullptr;
        quint32 production = 0xFFFFFFFF;
        quint32 list = 0xFFFFFFFF;
        quint32 cue = 0xFFFFFFFF;
        /** The layer selected in the cue (invalid: none): what `name` names. */
        quint32 layer = 0xFFFFFFFF;
        /** The song section whose row is selected (ShowTree::sectionId();
         *  empty: none): what `section rename` and `name` name. With a cue
         *  selected `section rename` names the song that cue is in. */
        QString section;
        /** The layers selected in the tree, (cue, layer):
         *  a command starting with an attribute (`colour Blue`, `dimmer 45`)
         *  or `release on|off` acts on all of them. */
        QList<QPair<quint32, quint32>> layers;
        /** The cues (or hits) selected in the tree, in tree order: a command
         *  that names none (`skip`, `fade 3`, `delete`, `copy`, `dup`…) acts on
         *  all of them, as the right-click menu does. Counts only while the
         *  selected cue (@a cue) is one of them. */
        QList<quint32> cues;
        /** The Library's Recent palettes, newest first: a typed value
         *  reuses one of these before any other (after In this cue list). */
        QList<quint32> recentPalettes;
        /** Nothing in a production is selected: @a production is only the one
         *  there is, and the line is at the top of the tree. */
        bool top = false;
        /** The row selected is not the cue's own: a grey layer, carried in
         *  from an earlier cue, or a target's move ("Singer → DSC"), by the
         *  name it has. `delete` alone is about it, never the whole cue.
         *  @a moveTarget: the target, when the move is the cue's own. */
        QString onRow;
        quint32 moveTarget = 0xFFFFFFFF;
        /** Lights picked away from the tree (the plot, a rig view), which the
         *  prompt names after the cue ("1.2.1 · USTs>"): a line that starts
         *  with an attribute, `release` and a bare `delete` are about them in
         *  the selected cue, as one layer. No layer is selected with them. */
        QList<quint32> lights;
        /** Lights picked, or named one by one, stay just those lights where
         *  they are all of a group's too (Result::asGroup). */
        bool justLights = false;
        /** While a line runs: where it was typed (dirOf()), whatever the
         *  line itself has selected since. */
        Dir typedIn;
        bool hasTypedIn = false;
    };

    struct Result
    {
        bool ok = false;
        QString message;
        /** `help`: the text to show (rich text; an example is a link
         *  "ex:<command>"). Empty for other commands. */
        QString help;
        /** Where the command leaves the selection. */
        Context context;
        /** The layer it set last (invalid: none), to select. */
        quint32 layer = 0xFFFFFFFF;
        /** It acted on the layers selected: leave the selection as it is. */
        bool keepSelection = false;
        /** `deselect`: the lights picked are let go. */
        bool letGo = false;
        /** `cd`: select the rows of @a context: its layers, else its cues,
         *  else its song, its list, its production (none: nothing selected). */
        bool wentTo = false;
        /** `open`, `close`: the rows of @a foldAt are opened, so that what is
         *  below them shows, or closed (at the top: every production's). The
         *  view's to do, once it is where @a wentTo says. */
        enum Fold { AsItIs, Opened, Closed } fold = AsItIs;
        Dir foldAt = Dir();
        /** A palette to open in the Look Editor (`palette … edit`, a new
         *  palette); invalid: none. */
        quint32 editPalette = 0xFFFFFFFF;
        /** `wb`: open the cue in context (and the layer, if one) in the
         *  Workbench (W3) -- the view's to do. */
        bool openWorkbench = false;
        /** The line failed because it isn't in the grammar -- a word it
         *  doesn't know, an attribute that isn't one -- not because a name
         *  or a cue it names isn't there. The one command line's fallback
         *  (suggest(), then AI Assist) starts from these. */
        bool unparsed = false;
        /** Nothing ran: a name typed without quotes could be more than a
         *  name. The message has the line to type; no spell-check, no AI. */
        bool needsQuotes = false;
        /** Nothing ran: this line does what was probably meant. The view puts
         *  it in the line, under the message; Enter runs it. */
        QString offer;
        /** Not ok, nothing run: the line would replace something, and this
         *  is what it asks ("Replace 1.0.5 Chorus? It has 4 layers…"; also
         *  the message). `y` as the next line does it, `n` or any other
         *  line leaves it; the line with `anyway` at its end doesn't ask. */
        QString question;
        /** With question: `n` does something too (the copies take point
         *  numbers); leaveIt() is what leaves everything as it was. */
        bool either = false;
        /** The question isn't yes or no: what it takes, each by its words or
         *  its number from 1 (`n` leaves it). */
        QStringList choices;
        /** `try`: the cue in context is to be seen, so on stage if it may. */
        bool tried = false;
        /** The line only answered the question before it (y, n): not a line
         *  to recall. */
        bool answer = false;
        /** Lights picked or named one by one that are just a group's went on
         *  the cue as that group, so what the group gets later follows: its
         *  name, and how many lights. Context::justLights does it the other
         *  way. Empty: they didn't. */
        QString asGroup;
        int asGroupLights = 0;
        /** The line's word is hidden at the show's level (the UI's gate):
         *  the registry key. The message says so; nothing ran. */
        QString levelKey;
    };

    /** The UI's workspace level, as a gate on a line's first word: it
     *  returns the registry key of the level that shows the word (empty:
     *  shown) and the sentence to say ("`mib` is a Standard-level
     *  command."). The engine knows no levels; the UI installs this. */
    typedef std::function<QString(const QString &word, QString *sentence)> LevelGate;
    static void setLevelGate(const LevelGate &gate);
    /** Is @a word hidden at the show's level (setLevelGate())? */
    static bool levelHides(const QString &word);

    Result run(const QString &line, const Context &context);
    /** A line asked its question (Result::question) and has no answer yet. */
    bool isAsking() const { return !m_asked.line.isEmpty(); }
    /** How many answers it takes by number, from 1; 0: y or n. */
    int choices() const { return int(m_asked.choices.count()); }
    /** What is tried, as it was typed: "Towers colour Blue, Steps dimmer 20";
     *  empty: nothing. */
    QString triedText() const { return hasTried() ? m_tried.lines.join(QStringLiteral(", ")) : QString(); }
    /** The question goes: the line it was about is not run. */
    void dropQuestion() { m_asked = Asked(); }
    void setShowControlListens(const std::function<bool()> &listens) { m_showControlListens = listens; }
    /** What it asks, "Delete cue 1.0.5?"; empty: nothing. */
    QString question() const { return m_asked.question; }
    /** Neither: nothing is done, and the answer says so (Esc). */
    Result leaveIt(const Context &context);

    // Cues put in between others (showtreecommandput.cpp).
    /** No whole number is free there: "Make room after 1.3.1?", and what each
     *  way does. */
    struct Room
    {
        QString question;
        QString make;           //!< "1.3.2 becomes 1.3.3, and the copy is 1.3.2."
        QString points;         //!< "the copy is 1.3.1.5, and no other cue changes."; empty: none fits
    };
    /** Do copies of @a cues (@a verb: paste, dup) after @a anchor need others
     *  to make room? */
    bool needsRoom(const QString &verb, const QList<quint32> &cues, quint32 anchor, Room *room) const;
    /** What a copy of @a cues doesn't take: "not its link, its timecode and
     *  what it does to the Timeline"; empty when all of it goes. @a to is one of the
     *  copies: as a sub-cue it has no sub-cues, as a hit no hits either.
     *  @a onto: in place of cues there, which keep their own time and
     *  Timeline action, as their name. */
    QString leftBehind(const QList<quint32> &cues, quint32 to, bool onto = false) const;
    /** ... and the copy @a madeId of cue list @a listId: "not the
     *  list's own hit; it doesn't follow timecode, Main does". Its cues'
     *  hits come. */
    QString leftOfList(quint32 listId, quint32 madeId) const;
    /** ... and a copy of song @a song of list @a listId, asked before it is
     *  made: "not the song's own hit and its timecode". @a over: the song it
     *  goes in place of, or none (first -1), as copySong(). */
    QString leftOfSong(quint32 listId, const ShowTree::Section &song, const ShowTree::Section &over) const;
    /** "1.3.2", "1.3.2 and 1.3.3", "1.3.2 thru 1.3.6": neighbours. */
    static QString runOf(const QStringList &numbers);
    /** "1.3.2 becomes 1.3.4", "1.3.2 thru 1.3.9 become 1.3.4 thru 1.3.11 (8
     *  cues)" -- or, @a done, "1.3.2 is now 1.3.4". */
    static QString changesOf(const QList<ShowTreeController::Renumbered> &others, bool done);

    /** A dash between two cue numbers ("1.2.1-1.2.4", or a long one) is the
     *  word thru: everything that reads cues reads it so. A name with a dash
     *  is no cue number and stays ("T1-CW", "01-Opener"). @a open: also one
     *  whose second number is still being typed, at the end ("1.2.1-1."). */
    static QString dashAsThru(const QString &cues, bool open = false);

    // Where the line is, as a path (showtreecommandpath.cpp).
    /** Where @a context is: the rows selected (its layers, or its cues) and
     *  the song they are in, or the song, list or production row. A line's
     *  cue numbers are read in that song, so what the prompt shows is what it
     *  acts on. Cues of several songs: the list. */
    Dir dirOf(const Context &context) const;
    /** Its names from the top down: "Fall", "Set 1", "Thriller", "1.0.2",
     *  "Towers"; several cues are one name, "1.0.2 thru 1.0.4" or "9 cues". */
    QStringList pathNames(const Dir &dir) const;
    /** "/Fall/Set 1/Thriller/1.0.2"; "/": the top. */
    QString path(const Dir &dir) const;
    /** The places in @a dir, in the tree's order. */
    QList<Dir> dirsIn(const Dir &dir) const;
    /** The rows in @a dir, in the tree's order: of a song (or a list that has
     *  none) its cues, their sub-cues and hits; of a list or a production the
     *  hits that are its own; of a cue its layers, sub-cues and hits.
     *  @a everySong: of a list, the cues of its songs too. */
    QList<Dir> rowsIn(const Dir &dir, bool everySong = false) const;
    /** The cues in @a in, sub-cues too and no hits: of a song, of a list with
     *  its songs, of every list there. Of a cue, its sub-cues. */
    QList<Dir> cuesIn(const Dir &in) const;
    /** Where @a path goes from @a from: names split by '/', ".." for the
     *  one above, a '/' first for the top. A name that isn't in @a from is
     *  looked for beside it, then further up (a song from another song). A
     *  cue goes by its number, as `cue` reads it there, or by its name where
     *  no place is called that: this song's, else this list's, else any.
     *  False: none, or several; @a why says so, and @a fix (when given) is the
     *  path that was probably meant. With @a nothing (true: nothing is called
     *  that) a cue's name counts only down a path: the caller looks for the
     *  others itself, as a copy does. */
    bool findDir(const QString &path, const Dir &from, Dir *dir, QString *why, QString *fix = nullptr,
                 bool *nothing = nullptr) const;

    /** The words that name layer @a layerId of cue @a cueId in a line typed
     *  with that cue selected ("Towers", "Towers Steps", "Haze"); empty:
     *  none do. For a menu to run the line a person could have typed. */
    QString layerWords(quint32 cueId, quint32 layerId) const;
    /** The attribute word that names a look's @a key ("colour"; empty: none). */
    static QString attributeWord(const QString &key);

    // The line that would have done it, for what the mouse did (UX-92), in
    // showtreecommandtyped.cpp. Each is empty where no line would do just
    // the same.
    /** Groups, group sets, Stage Groups and fixtures as one layer's names. */
    QString typedTarget(const ShowTree::Target &target) const;
    /** "dimmer Half", "gobo none", "effect Sinelon colour Red fade 2" */
    QString typedLook(const ShowTree::Look &look) const;
    /** "colour Blue": the palette as a line sets it. */
    QString typedPalette(quint32 paletteId) const;
    /** A look's own fade, delay and curve: "fade 2 delay 1", "fade cue" */
    static QString typedTiming(const ShowTree::Look &look);
    /** What of it differs from @a was's. */
    static QString typedTiming(const ShowTree::Look &now, const ShowTree::Look &was);
    /** "smooth": a FadeShape as `curve` takes it. */
    static QString typedCurve(int shape);
    /** "1.0.5 thru 1.0.8, 1.1.0" */
    QString typedCues(const QList<quint32> &cues) const;
    /** The line that makes the change from @a before (the tree before an
     *  undo step, ShowTreeController::edited()) to the tree as it is, typed
     *  with @a context selected: "skip 1.0.5 thru 1.0.8", "Towers dimmer
     *  Half", "move 1.0.3 after 1.0.7". Empty where no one line says all of
     *  it. In showtreecommandchange.cpp. */
    QString typedChange(const QList<ShowTree::Production> &before, const Context &context) const;
    /** Of @a cues (ShowTreeController::lastBakeChanged()), those the change
     *  from @a before only reached: there before it, and the same themselves
     *  -- they track from what changed, include it or use its palette. Not
     *  the cues it was made on, nor the ones it made. Same file. */
    QList<quint32> cuesReached(const QList<ShowTree::Production> &before, const QList<quint32> &cues) const;
    /** The cues the last line gave a look to, one by one (`cue 2 thru 4
     *  Towers…`): also those it left as they track it already. Empty: a line
     *  that did something else. */
    QList<quint32> namedCues() const { return m_namedCues; }
    /** A name as a line takes it, in quotes where it needs them among @a known. */
    static QString typedName(const QString &name, const QStringList &known = QStringList());

    /** The one command line's spell-check (no AI, nothing run): @a line with
     *  its misspelt words put right -- a word of the grammar, a cue number's
     *  or list's name, a group, fixture, palette or function of the show --
     *  as the word that could stand there (candidates()) nearest what was
     *  typed (a small edit distance, or the one word it begins). Empty when
     *  nothing is near or nothing would change. Deterministic. */
    QString suggest(const QString &line, const Context &context) const;

    /** What a line that failed reads as: the one command line picks the
     *  spell-check or AI Assist from this. Deterministic, nothing run. */
    struct Failure
    {
        enum Kind
        {
            /** The command line's own words, the show's names and values,
             *  with near misses at most: a typo (fix: the line put right)
             *  or, fix empty, the parser's answer stands ("no cue 9.9").
             *  Never AI. */
            Typo,
            /** Reads as language: a question, two or more function words
             *  ("the", "for", "please"), several words that are neither
             *  the grammar's nor the show's. AI Assist's (Design, on). */
            Language,
            /** Between the two (one word that is nobody's: a verb outside
             *  the grammar, a name the show hasn't): AI Assist when on,
             *  with fix (if any) offered as a link; else the local fix. */
            Unsure
        };
        Kind kind = Unsure;
        /** suggest(): the line with its near misses put right (empty: none). */
        QString fix;
        /** The line's words with letters, and what each counted as (values
         *  -- numbers, cue numbers, #rrggbb, 50% -- are not words). */
        int words = 0;
        int known = 0;          //!< a grammar word or a name of the show
        int nearMiss = 0;       //!< a small typo away from one of those
        int language = 0;       //!< a function or question word outside the grammar
        int unknown = 0;        //!< none of these
        bool question = false;  //!< a question: "why …", "… ?"
    };
    /** Classify @a line, which failed. @a unparsed is the run's
     *  Result::unparsed (false: the grammar took every word and a name or
     *  a cue it named isn't there -- the parser's answer, unless the line
     *  reads as language). */
    Failure classifyFailure(const QString &line, const Context &context, bool unparsed = true) const;

    /** Is @a word (the first word of a line) one that only means something
     *  with a cue to act on -- cue, list, record, include, skip, mib, GO...?
     *  Build answers "Show Tree only" to these. */
    static bool showTreeOnlyWord(const QString &word);

    /** What a choice is: its icon in the list, and what a click in the tree
     *  can put in the line (placed()). */
    enum ChoiceKind
    {
        WordChoice,         //!< a word of the command line
        AttributeChoice,    //!< colour, dimmer…
        CueChoice,
        HitChoice,
        LayerChoice,        //!< a layer of the selected cue: its name, or its groups
        GroupChoice,
        StageGroupChoice,
        FixtureChoice,
        PaletteChoice,
        FunctionChoice,
        ReusableChoice,
        ListChoice,
        ProductionChoice,
        SongChoice,
        FolderChoice,
        PlaceChoice,        //!< a stage target, a mark
        ValueChoice         //!< a slot of a colour ring
    };
    /** One thing that may stand where the line is being typed. */
    struct Choice
    {
        ChoiceKind kind = WordChoice;
        QString name;       //!< as it is matched and shown
        QString text;       //!< as it goes in the line (quoted where it must be)
        QString shown;      //!< as a list shows it, where that isn't @a name: a path's last part
        /** A few words on it: a cue's name, what a layer plays, "now Blue". */
        QString meaning;
        quint32 id = 0xFFFFFFFF;
        QString lights;     //!< a layer's (ShowTree::Target::signature())
        /** Of the selected cue: a layer it has, a palette on the layer now. */
        bool here = false;
        bool set = false;   //!< a group set, not a group: @a id is the set's

        /** The same thing: by its number, or, where it has none, its name. */
        bool isSame(const Choice &other) const;
    };
    struct Word;
    /** What Tab has for a line, likeliest first. */
    struct Offer
    {
        QString head;           //!< the line before the word being typed
        QString partial;        //!< that word so far
        bool quoted = false;    //!< begun with a quote
        /** Names that begin with what is typed, then those that have it
         *  further in ("wash": Truss wash); with neither, a slip of a key
         *  away. Within each: the selected cue's own first, then what was
         *  picked lately or is used in the list, then the rest by name. */
        QList<Choice> choices;
        int begin = 0;          //!< how many of them begin with what is typed
        bool sure = false;      //!< the first is plainly the one meant of several
        /** What can be typed that no list has ("a level, 0 to 100"); empty:
         *  nothing. */
        QString typeIn;
        /** Nothing is listed, though something has to be named here: why
         *  ("Select a cue first: it is one of its layers."). Else, with no
         *  cue list selected, the one whose cues these are. */
        QString note;
        /** The word the line is at; null: none. */
        const Word *word = nullptr;
        /** How the line goes on: the word's syntax, less the ways to say it
         *  that what is typed already rules out. */
        QString syntax;
        bool reads = false;     //!< the head is one the line takes

        /** The line with choice @a index in it. */
        QString with(int index) const;
        /** The same, ready for what follows: a space after it. */
        QString whole(int index) const;
        /** One choice only fits: Tab puts it in whole, with a space. */
        bool one() const;
    };
    /** What may come next in @a line for the show and the selection:
     *  candidates(), less what can't be there (a layer the cue hasn't, a
     *  word the level hides), ranked, each with what it means. */
    Offer offer(const QString &line, const Context &context) const;
    /** @a line with item @a id of @a kind put in -- after what is typed, or
     *  in place of the word half typed -- as a click on it in the tree or
     *  the Library means it. Empty: it can't stand there. */
    QString placed(const QString &line, ChoiceKind kind, quint32 id, const Context &context) const;
    QString placed(const QString &line, const Choice &what, const Context &context) const;
    /** All that placed() could put in @a line: what a click can say there.
     *  @a reads (when given): the line, or the line less its last word, is
     *  one the grammar takes. */
    QList<Choice> placeable(const QString &line, const Context &context, bool *reads = nullptr) const;

    /** Tab: @a line with its last word completed as far as it is the same
     *  in every word that begins so (or whole, when one only fits);
     *  @a options lists what fits (up to ten). A name with spaces completes
     *  as it can be typed; one begun with a quote is closed. */
    QString complete(const QString &line, const Context &context, QStringList *options = nullptr) const;
    /** Tab pressed in the command line: complete() the first time; pressed
     *  again on what it gave, the next of several matches in turn (and
     *  round; @a step -1, ⇧Tab: the one before). @a options: every match;
     *  @a current: the one shown (-1: the common part). */
    QString tab(const QString &line, const Context &context, QStringList *options = nullptr,
                int *current = nullptr, int step = 1);
    /** The list was closed: the next Tab starts afresh. */
    void endTab() { m_tabCycles = false; }
    /** What tab() offered last: the list over the line shows it. */
    const Offer &tabOffer() const { return m_tab; }
    /** The words that may come after @a head (a whole number of words);
     *  false when @a head doesn't parse. What a command takes is read from
     *  its row in words() (CommandForm); a line of looks, from the show. */
    bool candidates(const QString &head, const Context &context, QStringList *out) const;

    /** @a line is `clear` (or `cls`) and nothing else: the view empties what
     *  its command line shows, whatever is waiting there stays, and it isn't
     *  run. (`dimmer clear` is a look's.) */
    static bool isClear(const QString &line);

    /** The grammar in five lines: what AI Assist is told of it. */
    static QString grammar();

    /** What the command line and the tree's own keys and menus ask in Operate
     *  before they do it; empty: in Design, or it changes nothing. */
    /** "In Operate: @a what?"; empty in Design. */
    QString operateQuestion(const QString &what) const;
    QString deleteQuestion(const QList<quint32> &cues, const QList<QPair<quint32, quint32>> &layers) const;
    QString mainListQuestion(quint32 listId) const;
    QString currentProductionQuestion(quint32 productionId) const;

    /** One word of the language, as `help` explains it -- the table the
     *  parser's words come from (keywords(), attributeWords()), so help
     *  can't drift from the grammar. */
    struct Word
    {
        QString word;
        QStringList aliases;
        QString group;          //!< navigate, build, looks, tracking, record, undo, help
        bool attribute = false; //!< after a target: an attribute word
        QString syntax;         //!< as CommandForm says: Tab reads it
        QString what;
        QStringList examples;   //!< each a whole command that parses
        QStringList related;
    };
    static const QList<Word> &words();
    /** The entry for @a word (or an alias); null: none. */
    static const Word *word(const QString &word);
    /** `help`: every word, grouped, a line each; `help <word>`: its syntax,
     *  what it does, examples (links "ex:…") and related words. Rich text. */
    static QString helpText(const QString &word = QString());
    /** The word nearest @a typed (a misspelling, a prefix): empty when none
     *  is near. For "did you mean". */
    static QString nearestWord(const QString &typed, bool attributesOnly = false);

    /** What ⌘C / `copy` holds: cues, or layers (cue, layer). Shared by the
     *  tab's keys and the command line. */
    struct Clipboard
    {
        QList<quint32> cues;
        QList<QPair<quint32, quint32>> layers;
        /** Q215: a cue list, a production or a reusable cue (one of them). */
        quint32 list = 0xFFFFFFFF;
        quint32 production = 0xFFFFFFFF;
        quint32 reusableCue = 0xFFFFFFFF;
        /** Songs, each its cue list and its ShowTree::sectionId() there. */
        QList<QPair<quint32, QString>> songs;
        /** ⌘X: the layers are moved by the paste, not copied. */
        bool cut = false;
        bool isEmpty() const
        {
            return cues.isEmpty() && layers.isEmpty() && list == 0xFFFFFFFF && production == 0xFFFFFFFF
                   && reusableCue == 0xFFFFFFFF && songs.isEmpty();
        }
    };
    Clipboard clipboard;
    /** The songs copied as new last songs of cue list @a listId, named as
     *  they were (" (copy)" when a song there has the name): copy song … to
     *  list …, for ⌘V and ⌘D. One undo step. The cue lists' keys of the
     *  songs made; none, with @a said why, else @a said what was made and
     *  what a copy hasn't got. */
    QStringList pasteSongs(const QList<QPair<quint32, QString>> &songs, quint32 listId, QString *said);
    /** What deleting @a songs of cue list @a listId asks first, typed or by
     *  hand: "Delete song 3 “Finale” and its 5 cues?" @a details: what goes
     *  with them and what stays (empty: nothing more to say). */
    QString songsQuestion(quint32 listId, const QList<ShowTree::Section> &songs, QString *details) const;

    /** How a bare "record" picks what to record when the choices differ
     *  (@a choices: ShowTreeController::recordChoices, two or more): the
     *  view's setting, or its dialog. Returns false to cancel. Without one,
     *  the first choice (the selected cue). */
    typedef std::function<bool(quint32 cueId, const QList<ShowTreeController::RecordSource> &choices,
                               ShowTreeController::RecordSource *chosen)> RecordChooser;
    void setRecordChooser(const RecordChooser &chooser) { m_recordChooser = chooser; }

    /** `vcpage`: Make VC page for the looks of Looks section @a listId in
     *  @a folder ("": all of them) -- the VC is the UI's. Returns false
     *  (and @a message why) when nothing was made. */
    typedef std::function<bool(quint32 listId, const QString &folder, quint32 hitId, QString *message)> VcPageMaker;
    void setVcPageMaker(const VcPageMaker &maker) { m_vcPageMaker = maker; }

    /** An effect's own settings (Speed, Size, Direction…) by the names its
     *  rows show: `Steps effect speed 2`, `palette Sinelon speed 2`. They are
     *  the script's, shown and read as the rows do, so the view's
     *  (EffectTyped). Each set() returns why not ("" ok), @a said what the
     *  setting is now ("Speed 2"). Without them, no setting is typed. */
    struct EffectSettings
    {
        /** The settings of effect palette @a palette that can be typed. */
        std::function<QStringList(quint32 palette)> names;
        /** What setting @a name can be, when it is a list ("left", "right"). */
        std::function<QStringList(quint32 palette, const QString &name)> values;
        /** In the cue, on the layer: this cue's own from then on. @a made:
         *  the one-off palettes this line has made so far. */
        std::function<QString(quint32 cue, quint32 layer, const QString &key, const QString &name,
                              const QString &value, QSet<quint32> *made, QString *said)> set;
        /** On the palette, for every cue that plays it. */
        std::function<QString(quint32 palette, const QString &name, const QString &value, QString *said)> setEverywhere;
        /** The settings @a now has and @a was hasn't, as typed ("speed 2 size
         *  40"); empty: they differ in what can't be. */
        std::function<QString(quint32 was, quint32 now)> typed;
        /** The palette of the show that @a palette came from, else itself. */
        std::function<quint32(quint32 palette)> source;
    };
    void setEffectSettings(const EffectSettings &settings) { m_effectSettings = settings; }

public:
    /** `replay`: the view's own Replay, of the row selected (@a layerOnly: the
     *  layer alone); returns why not ("" ok). Without it, the engine's. */
    void setReplayer(const std::function<QString(bool layerOnly)> &replayer) { m_replayer = replayer; }

    /** A group made per head type is named "<fixtures> · <type>" ("Mover ·
     *  Ring"): its type alone ("Ring") names it too, when one group only
     *  ends so and nothing else is called that. Short name (lower case) ->
     *  group id. */
    QHash<QString, quint32> groupShortNames() const;
    /** The named slots of the show's colour rings/macros ("Blue",
     *  "Red/Yellow-Chase", "off"): a colour value by name. */
    QStringList colourMacroNames() const;

private:
    /** "“x” could be more than a name…": @a before and the name in quotes. */
    static QString quoteHint(const QString &before, const QString &name);
    /** Where in @a text an attribute and a value it takes stand (`colour
     *  Blue`, `spread 5`); -1: nowhere. */
    int lookAt(const QString &text) const;
    /** Does @a name, typed without quotes, hold a look for lights (`colour
     *  Blue`, `Towers blue`)? */
    bool readsAsLook(const QString &name) const;
    /** Does @a name, typed without quotes after a cue's number, read as a
     *  command meant for that cue? */
    bool readsAsCommand(const QString &name) const;
    Result runParsed(const QString &line, const Context &context);
    /** @a context for @a line: with no cue list selected, a line that says
     *  a cue by its number is in the list it is read in (listOfNumbers()). */
    Context inNumbers(const QString &line, const Context &context) const;
    /** Edit distance where swapping two neighbours ("recrod") costs one. */
    static int typoDistance(const QString &a, const QString &b);
    /** The line's words (a quoted name is one word, quotes kept off). */
    static QStringList lineWords(const QString &line);
    /** The longest of @a names at @a at in @a text (as a line reads it);
     *  @a at is moved past it. Empty: none. */
    static QString nameAt(const QString &text, int *at, const QStringList &names);

    // Tab (showtreecompletion.cpp).
    struct Place;
    struct Names;
    struct Reading;
    enum Match { Begins, Anywhere, Slips };
    Names namesFor(const Context &context) const;
    Place placeOf(const QString &head, const Context &context, const Names &show, const Reading &reading) const;
    Offer offerAt(const QString &head, const QString &partial, const Context &context, const Names &show,
                  Match match) const;
    /** offer(), its words as @a line has them. */
    Offer offerWords(const QString &line, const Context &context, const Names &show) const;
    /** offer() for a cd or ls line, its path from @a from on. */
    Offer offerPath(const QString &line, int from, const QString &word, const Context &context, const Names &show) const;
    /** What may stand where @a line is, or in place of its last word. */
    QList<Offer> offersIn(const QString &line, const Context &context, const Names &show) const;
    static QString typeIn(const Place &place, const Reading &reading);
    static QString nothingFor(const Reading &reading, const Place &place);
    /** The cue lists `copy list` takes: no hits, no sub-cues. */
    QStringList copiedLists(const Context &context) const;
    /** What candidates() finds, with what each name is. */
    bool read(const QString &head, const Context &context, Reading *out) const;
    /** candidates() for a line of looks; from character @a from on it is
     *  attributes and values only (`cue look …`; -1: groups first). */
    bool looksNext(const QString &head, const Context &context, QStringList *out, int from = -1) const;
    /** What of the show fits a <slot> of a command's form. */
    CommandForm::Slot fitting(const QString &slot, const Context &context, ChoiceKind *kind) const;
    static const CommandForm &form(const Word *word);
    static QString completed(const Offer &offer, const QString &line);
    ShowTree::Target targetOf(const QStringList &typed, const Names &names) const;
    QString layerText(const ShowTree::Target &target, const QString &name) const;
    QString layerWords(const ShowTree::ResolvedLayer &layer) const;
    QString lookWords(const ShowTree::Look &look) const;
    QString nameWords(ChoiceKind kind, const QString &name, const Context &context, const Names &show, quint32 *id) const;
    const Function *functionNamed(const QString &name, const Names &show) const;
    /** A match as it goes in the line: quoted when it must be. */
    static QString typed(const QString &name, bool quoted);

    /** `copy … to …` (showtreecommandcopy.cpp): one thing, as the line
     *  names it, and what it goes onto. */
    struct Onto
    {
        enum Kind
        {
            Cues,           //!< cue @a cue onto @a cues, and as new cues @a numbers
            Layers,         //!< @a layers of @a cue into @a cues
            Looks,          //!< looks @a keys of @a layers (none: the cue's own) in @a cues
            Groups,         //!< looks @a keys (empty: all) of a layer of @a cue on @a targets in cue @a cues
            Times,          //!< only the times of cue @a cue on @a cues
            Hits,           //!< hit @a cue as a hit of cues @a cues too
            Into,           //!< cues (or hits) @a cues as new ones at the end of @a place, a song or a list
            Named,          //!< cue @a cue as a new cue @a name after it
            Songs,          //!< song @a song of @a list onto @a over, else as @a name in list @a onto
            List,           //!< cue list @a list onto @a onto, else into @a production as @a name
            Productions     //!< production @a production onto @a onto, else a new one @a name
        };
        Kind kind = Cues;
        quint32 cue = 0xFFFFFFFF;
        QList<quint32> layers;
        QStringList keys;
        QList<quint32> cues;
        QStringList numbers;
        quint32 numbersIn = 0xFFFFFFFF;     //!< the list the new cues go in
        QList<ShowTree::Target> targets;
        quint32 list = 0xFFFFFFFF;
        quint32 production = 0xFFFFFFFF;
        quint32 onto = 0xFFFFFFFF;
        QString name;
        ShowTree::Section song, over;
        Dir place;
        bool move = false;                  //!< the layers leave @a cue
    };
    /** Cues put in between others: copy, dup, paste or move … before|after a
     *  cue (showtreecommandput.cpp). */
    struct Put
    {
        QString verb;                       //!< copy, dup, paste, move
        QList<quint32> cues;                //!< in the order they go in
        quint32 anchor = 0xFFFFFFFF;        //!< the cue they go by
        bool after = true;
        bool named = false;                 //!< the line says which cues, or by which
        /** No whole numbers free there: ask, `anyway` (the cues after make
         *  room) or `points` (1.3.1.5; no other cue changes). */
        enum Room { Ask, Make, Points } room = Ask;
        /** copy 1.2.1 thru 1.2.2 to 1.4.1: the numbers they take, all free. */
        QStringList numbers;
    };
    /** Read @a text, what follows @a verb, into @a put. False: it isn't that
     *  form. @a why: it is, and why it can't be done. @a isLights: a name is
     *  a group's, a fixture's or a layer's. */
    bool readPut(const QString &verb, QString text, const ShowTree::CueList *list, const Context &ctx,
                 const std::function<bool(const QString &)> &isLights, Put *put, QString *why) const;
    /** The cue @a by names, a number, a name or a path, that something goes
     *  @a word (before, after) of. False: @a why, for the line @a typed
     *  before that word. */
    bool cueToGoBy(const QString &by, const QString &word, const QString &typed, const Context &ctx, quint32 *anchor,
                   QString *why) const;
    /** Where `cue + [<name>] before|after <cue> [<name>]` puts it. */
    struct NewCueAt
    {
        quint32 anchor = 0xFFFFFFFF;        //!< invalid: the line doesn't say
        QString word;                       //!< before, after
    };
    /** Takes the place out of @a rest, what follows `cue +` (@a verb): its
     *  name and modes are left. Empty, or why it can't go there. */
    QString takeNewCuePlace(QString *rest, const QString &verb, const Context &ctx, NewCueAt *to) const;
    /** `copy <several cues> to <a number that is free>` (@a text, from the
     *  verb on), into @a put. */
    bool readPutAt(const QString &text, const ShowTree::CueList *list, const Context &ctx, Put *put, QString *why) const;
    /** Verse, or Verse thru Chorus, 1.0.4 as numbers; empty where it isn't
     *  only cues, or has no name in it. */
    QString namesAsNumbers(const QString &text, const Context &ctx) const;
    /** The cues @a text names, a number, a name or a path; empty with @a why. */
    QList<quint32> putCuesNamed(const QString &verb, QString text, const QString &where, const ShowTree::CueList *list,
                                const Context &ctx, const std::function<bool(const QString &)> &isLights,
                                QString *why) const;
    /** Do it, or (Result::question) ask who makes room. Why not, else empty. */
    QString putIn(const Put &put, Result *res, Context *ctx);
    QString putAt(const Put &put, const QString &from, Result *res);
    /** Is @a head, whole words, cues put in between others? For Tab: what
     *  `anyway` and `points` do there, each empty where it is no choice. */
    bool roomWords(const QString &head, const Context &ctx, QString *anyway, QString *points) const;
    Room roomOf(const Put &put, const ShowTreeController::Insertion &in) const;
    /** What it asks when the cues after have to make room. */
    QString roomQuestion(const Put &put, const ShowTreeController::Insertion &in) const;
    /** Where @a word stands in @a text, outside quotes. */
    static QList<int> wordPlaces(const QString &text, const QString &word);
    /** Takes @a word off the end of @a text. */
    static bool takeLast(QString *text, const QString &word);
    // showtreecommandpath.cpp
    static Dir dirAbove(const Dir &dir);
    /** A cue's (a sub-cue's, a hit's: where it fires). */
    Dir dirOfCue(quint32 cueId) const;
    /** Of the rows @a cues, or @a layers of them. */
    Dir dirOfRows(const QList<quint32> &cues, const QList<QPair<quint32, quint32>> &layers) const;
    /** The selection @a dir is. */
    Context contextAt(const Dir &dir) const;
    /** Is @a dir still there? Its rows that are, where they are now; none of
     *  them: the place they were in. */
    bool dirNow(Dir *dir) const;
    QString dirName(const Dir &dir) const;
    /** What is in it: "7 songs, 29 cues, 0.0.1 to 6.2.4", "Chorus · 2 layers". */
    QString dirWords(const Dir &dir) const;
    /** The names @a dir can be typed by: its own, a song's number too. */
    QStringList dirNames(const Dir &dir) const;
    bool sectionOf(const Dir &dir, ShowTree::Section *section) const;
    /** The cues @a typed is where the line is: "1.0.2", in a song "2" or "2
     *  thru 4", "H1". False: it is no cue's number, or none is there; @a why
     *  when it could be several. */
    bool cuesNumbered(const QString &typed, const Dir &from, Dir *dir, QString *why) const;
    /** Has the song @a dir is in a cue that @a typed is short for? */
    bool songHas(const QString &typed, const Dir &dir) const;
    /** The numbers that name @a cues of @a list, as a line takes them from
     *  anywhere: "1.0.2 thru 1.0.4, 1.0.7"; hits by theirs, "1.0.2.H1". Empty:
     *  one of them has none. */
    QString numbersOf(const ShowTree::CueList &list, const QList<quint32> &cues) const;
    /** `cd`, `ls`, `pwd`, `open`, `close` (and `..`, `/…` or `.` alone).
     *  False: not one of them. */
    bool runPath(const QString &line, const Context &context, Result *res);
    /** `open` or `close` of @a to, typed at @a here. */
    void runFold(bool open, const Dir &here, Dir to, const Context &context, Result *res);
    /** What opening @a dir shows; empty: nothing is below it. */
    QString belowWords(const Dir &dir) const;
    /** `ls`: what is in @a dir, each a link that puts its line in. */
    QString listing(const Dir &dir, const Context &context) const;
    /** Where the path of a cd, ls, open or close line begins, and its @a
     *  word; -1: another command. */
    int pathStart(const QString &line, QString *word) const;
    /** The cd or ls line that was probably meant by @a line; empty: none. */
    QString pathFix(const QString &line, const Context &context) const;
    /** A place or a row as `cd` takes it, for Tab. */
    struct PathName
    {
        QString name;           //!< "Thriller", "..", "Set 1/Thriller", "/Fall", "1.0.2"
        QString last;           //!< its own name, the last of those
        Dir dir;
        bool more = false;      //!< there are places in it
        bool above = false;     //!< ".." or "/"
    };
    /** What may stand where @a typed is a path begun in @a from: the places,
     *  then the rows. @a everyCue: any cue of the list, not only those near
     *  (one clicked). */
    QList<PathName> pathsFrom(const QString &typed, const Dir &from, bool everyCue = false) const;
    /** A path half typed, as pathsFrom() writes one. */
    QString pathTyped(const QString &path, const Dir &from) const;
    /** The cue number @a typed means where the line is: in a song, a number
     *  without the song's own part is a cue of that song ("2.3" in song 1:
     *  1.2.3; "5" in song 200: 205), and so is its last part alone when only
     *  one cue ends so. Any other number is as typed. Empty: it could be
     *  more than one, or only a cue outside the song has it; @a why says how
     *  to type it. @a making: a cue may be made of it. @a like: a last part
     *  alone is of the part this cue is in (3 of 1.0.2 thru 3: 1.0.3). */
    QString numberHere(const QString &typed, const ShowTree::CueList &list, const Context &context, QString *why,
                       bool making = false, quint32 like = 0xFFFFFFFF) const;
    /** The number of a cue as every song reads it: "1.1.0" for a 1.1 among 1.0.5s. */
    QString fullNumber(const ShowTree::CueList &list, int index) const;
    /** Those of all its cues; of the one at @a only. */
    QStringList fullNumbers(const ShowTree::CueList &list, int only = -1) const;
    /** The short ways to type cue number @a number in song @a song. */
    static QStringList shortNumbers(const QString &number, const QString &song, ShowTree::Numbering numbering, int parts);
    /** How many parts the numbers of @a list have: 3 where most are as 1.0.5,
     *  2 where all are as 1.5. A list numbered 1, 2, 2.5, 3 has 1: there a
     *  number is whole as it is, whatever song it is typed in. */
    int numberParts(const ShowTree::CueList &list) const;

    /** The songs of list @a listId called @a name (its name, "2", or as its
     *  row reads); null: the one selected. The selected one, of several alike. */
    QList<ShowTree::Section> songsCalled(quint32 listId, const QString &name, const Context &context) const;
    /** Whether `delete …` (@a line) is of a song: it says so, or its row is
     *  what is selected. deleteSong() does it: the question it asks first
     *  (empty: it is done, or @a error says why not). */
    bool deletesSong(const QString &line, const Context &context) const;
    QString deleteSong(const QString &line, Context *ctx, Result *res, QString *error);
    /** What `copy … to` @a typed names, when it isn't cue numbers: what `cd`
     *  finds by it from there (a song, a list, a path), or a cue by its name,
     *  those of the song first; `song …`, `list …`, `cue …` say which. Returns
     *  why not: more than one fits, or @a nothing does. */
    QString placeCalled(const QString &typed, const Context &context, Dir *to, bool *nothing) const;
    /** What @a onto would replace, as a question; empty: nothing. */
    QString ontoQuestion(const Onto &onto) const;
    /** Does it: @a res gets its message, @a ctx where it leaves the
     *  selection. Returns why not ("" ok). */
    QString ontoDo(const Onto &onto, Result *res, Context *ctx);
    /** What the copy of cue @a from as cue @a to doesn't have of it:
     *  leftBehind(), and layers that only track into it. */
    QString ontoLeft(quint32 from, quint32 to, bool onto = false) const;
    QString cueWords(quint32 cueId) const;
    QString cuesWords(const QList<quint32> &cues) const;
    QString layersWords(quint32 cueId, const QList<quint32> &layers) const;
    /** "Colour and Dimmer": the kinds of @a looks (those of @a keys). */
    static QString looksWords(const QList<ShowTree::Look> &looks, const QStringList &keys = QStringList());

    QStringList groupNames() const;
    QStringList setNames() const;
    /** The Stage Groups with lights in them, by lower-case name, and their
     *  names as written. */
    QHash<QString, quint32> stageGroups() const;
    QStringList stageGroupNames() const;
    /** Fixture group @a grp (null: a new one) named @a name, made of @a of's
     *  groups, which it follows, and its fixtures. */
    FixtureGroup *makeGroup(FixtureGroup *grp, const QString &name, const ShowTree::Target &of);
    /** Stage targets (points, areas, lines) by name: what `aim` takes. */
    QStringList stageTargetNames() const;
    /** Groups (and, for those in a folder, "Movers/Front/Spots"), then
     *  fixtures: every name a layer can be made on. */
    QStringList targetNames() const;
    /** The Colour palette that plays ring slot @p slot by name, else a new
     *  one named so (added to @p madeNew). */
    quint32 macroPalette(const QString &slot, QList<quint32> *madeNew);
    /** The Colour palette that is gel/temperature @p source, else a new one
     *  named after it ("L201 Full C.T. Blue", "3200 K"; @p madeNew). */
    quint32 gelPalette(const QString &source, QList<quint32> *madeNew);
    QStringList functionNames() const;
    QStringList listNames(const Context &context) const;
    QStringList paletteNames(const QString &key) const;
    /** Every named palette the Library manages, any type: what `palette`
     *  takes. */
    QStringList allPaletteNames() const;
    /** The palette folders ("01-Song"), and the selected production's look
     *  names / folders. */
    QStringList paletteFolders() const;
    QStringList lookNames(const Context &context) const;
    /** The hits' numbers for Tab: the selected cue's "H1", then every cue's of the list, "1.1.2.H1" */
    QStringList hitCodes(const Context &context) const;
    /** The hit @a code names in @a context (ShowTreeController::hitOfCode()): "1.1.2.H1" in the
     *  selected list, "H1" at the selected cue (a selected hit's own; none: the cue on stage). */
    quint32 hitOfCode(const QString &code, const Context &context, QString *why = nullptr) const;
    QStringList lookFolderNames(const Context &context) const;
    /** "colour" -> QLCPalette::Color for `palette <type>`; Undefined: no. */
    static int paletteTypeWord(const QString &word);
    static QStringList paletteTypeWords();
    /** `palette …` and `look …`: palette housekeeping and the Looks
     *  section (R2, R3). */
    Result runPalette(const QString &line, const Context &context);
    /** A hit by its number, @a code: selects @a hit (invalid: says there is none); @a rest renames it. */
    Result runHitCode(const QString &rest, const QString &code, quint32 hit, const Context &context);
    /** `hit folder` + @a rest, in hits section @a section (its @a folders):
     *  makes, renames or deletes one. What was wrong, or "" and what it did
     *  in @a said. */
    QString runHitFolder(const QString &rest, quint32 section, const QStringList &folders, QString *said);
    Result runLook(const QString &line, const Context &context);
    /** The list a cue's number is read in: the one selected; from a hit or
     *  its folder, its cue's (else the main one); none selected: the
     *  production's main list -- no production either: the list that runs,
     *  else the first with cues. */
    quint32 listOfNumbers(const Context &context) const;
    /** The cue a bare "H1" is of, and in @a listId listOfNumbers(). */
    quint32 hitCueOf(const Context &context, quint32 *listId) const;
    /** The production selected; none: the one listOfNumbers()'s list is in. */
    quint32 productionIn(const Context &context) const;
    /** @a line names a cue there is, by its number (a name in quotes isn't one). */
    bool namesACue(const QString &line, const ShowTree::CueList &list, const Context &context) const;
    /** A cue by its number, as cueRange() finds it. */
    struct Numbered
    {
        QString number;
        const ShowTree::CueList *list;
        int index;              //!< in that list
        int main;               //!< the main list's cue it is, or is a sub-cue of
    };
    /** Every cue a number can name (listOfNumbers()): the main list's in order,
     *  each with its sub-cues after it. */
    QList<Numbered> numberedCues(const Context &context) const;
    QStringList cueNumbers(const Context &context) const;
    /** `<cue> [thru <cue>] [, <cue>…]` (@a rest) for @a verb: the cues named
     *  -- in @a list, its main list, or a sub-cue of it -- in list order,
     *  else the selected ones (selectedCues()). Returns why not ("" ok). */
    QString cueRange(const QString &verb, const QString &rest, const ShowTree::CueList *list,
                     const Context &ctx, QList<quint32> *cues) const;
    /** Is @a text only cue numbers ("1.0.5 thru 1.0.8, 2.1", "H1")? */
    static bool readsAsCues(const QString &text);
    /** @a line starts with a group's (set's, fixture's) name, though its first
     *  word could be an attribute ("Dim 2 colour Blue"). */
    bool startsWithTarget(const QString &line) const;
    /** The cues a command that names none acts on: every one selected in the
     *  tree, else the selected cue. */
    static QList<quint32> selectedCues(const Context &ctx);
    /** The layers it acts on: every one selected, else the selected layer. */
    static QList<QPair<quint32, quint32>> selectedLayers(const Context &ctx);

    // Several cues at once and `update`: showtreecommandcues.cpp
    /** `cue <cue> thru <cue> [, <cue>…] …` (@a line): what follows, done in
     *  each of those cues; nothing follows: they are selected
     *  (Result::context.cues). False: not such a line, @a res untouched. */
    bool runOnCues(const QString &line, const Context &context, Result *res);
    /** `cue <cue> <command>` (@a line), the cue by its number or its name:
     *  the command, done in that cue, which is selected. An existing cue's
     *  name is never changed by it: rename or quotes do that. False: not such
     *  a line, @a res untouched. */
    bool runOnCue(const QString &line, const Context &context, Result *res);
    /** The cues called what @a text starts with (this song's, else the
     *  list's); @a rest is what follows the name. */
    QList<quint32> cuesCalled(const QString &text, const Context &context, QString *rest) const;

    /** @a line starts with what a shell or another desk calls it (rm, time,
     *  label): @a res offers ours, or says where the button is (go, stop).
     *  False: it doesn't, or that is the name of lights in the show. */
    bool otherWord(const QString &line, const Context &context, Result *res) const;
    /** The effect library: every effect and preset the browser lists. */
    QStringList libraryEffectNames() const;
    /** The show's own effects, then the library's it hasn't used yet. */
    QStringList effectNames() const;
    /** Make @a p run the library's effect or preset @a name. */
    bool setLibraryEffect(QLCPalette *p, const QString &name) const;
    /** A new effect of the show, running the library's @a name. */
    quint32 effectFromLibrary(const QString &name);
    /** ShowTreeController::operateEditQuestion(), as a line says it. */
    static QString editQuestion();
    /** Whether other gear fires cues by their numbers now (OSC, MSC): the
     *  view says (setShowControlListens()). */
    QString listeningQuestion(int cues) const;
    /** @a what (a command) with @a more typed after it that it doesn't take:
     *  how it is done in another cue, when that is a cue. */
    QString notAfter(const QString &what, const QString &more) const;
    static QString oneAtATimeText(const QString &word, int count);
    std::function<bool()> m_showControlListens;
    /** "+10", "-10": a change of level. */
    static bool isLevelStep(const QString &word);

    // try, keep: showtreecommandtry.cpp
    /** `try <line>`, `try off`, `keep`. False: @a line is none of them. */
    bool runTry(const QString &line, const Context &context, Result *res);
    /** What is said of @a line, one that try takes; else why it doesn't. */
    QString whyNotTried(const QString &line, const Context &context) const;
    /** The line in `try <line>`; empty: it is no such line, or none yet. */
    QString triedLine(const QString &head) const;

    // Sure? (showtreecommandsure.cpp)
    /** @a res asks @a question: true, and nothing is to be done. False: there
     *  is none, `y` answered it, or @a anyway was typed. */
    bool askFirst(const QString &question, bool anyway, Result *res) const;
    /** @a name, not there, is a slip of one of @a names: is a new @a kind
     *  meant? Empty: it isn't. */
    static QString nearQuestion(const QString &kind, const QString &name, const QStringList &names);

    /** Do @a one in each of @a cues, with @a ctx on that cue. A cue that
     *  plays the same without it (it tracks it from the one before) is left
     *  as it was. @a said: where it was set and where it tracks on to.
     *  Returns why not ("" ok). */
    QString onEachCue(const QList<quint32> &cues, Context *ctx, const std::function<QString()> &one, QString *said);
    /** Would onEachCue() leave one of @a cues of @a list as it was, making
     *  them what they are in @a now? */
    bool oneTracksItAlready(ShowTree::CueList list, const ShowTree::CueList &now, const QList<quint32> &cues) const;
    /** For Tab: @a head is `cue <cue> thru <cue> [, <cue>…]` and what is typed
     *  of the command after it, in @a rest as a line of its own, with
     *  @a on those cues. False: it isn't, or the cues aren't all there yet. */
    bool afterCues(const QString &head, const Context &context, QString *rest, Context *on) const;
    /** The words that may follow the cues @a head names. */
    QStringList wordsAfterCues(const QString &head) const;
    /** "1.0.5 thru 1.0.8, 1.1.0" */
    QString cueRunText(const QList<quint32> &cues) const;
    /** `update`: @a look on @a targets, in the cue whose value the selected
     *  cue plays (its own label added to @a where). Returns why not. */
    QString updateValue(const Context &ctx, const QList<ShowTree::Target> &targets, const ShowTree::Look &look,
                        QStringList *where);

    // The cue page's settings and the layer menu's actions: showtreecommandpage.cpp
    /** words()' rows for them. */
    static QList<Word> pageWords();
    static bool isPageWord(const QString &word);
    /** One that runPageSetting() runs (not the layers' own: bring, starthere,
     *  split, merge; nor replay). */
    static bool isPageSetting(const QString &word);
    /** For Tab after `palette <effect> …`: @a palette is the effect, and the
     *  setting whose value comes next (empty: a setting does). */
    QString effectSettingAt(const QString &head, quint32 *palette) const;
    /** @a word, with @a rest of the line after it. @a said: what it did.
     *  Returns why not ("" ok). */
    QString runPageSetting(const QString &word, QString rest, const ShowTree::CueList *list, const Context &ctx,
                           QString *said);
    /** `call <station> …` (@a rest). */
    QString runCall(QString rest, const ShowTree::CueList *list, const Context &ctx, QString *said);
    QStringList blockingNames() const;
    /** The settings of effect palette @a palette that can follow an effect. */
    QStringList effectSettingNames(quint32 palette) const;
    /** Those of the effects playing in the selected cue. */
    QStringList effectSettingsIn(const Context &context) const;
    QStringList stationNames() const;
    /** attributeKey()'s other way: "colour" for a colour look's key. */
    static QString typedAttribute(const QString &key);
    /** "dimmer 45", "colour #33aa55": a palette by its value alone. */
    static QString typedValue(const QLCPalette *palette, const QString &key);
    static QString typedTextColour(const QString &hex);
    struct CueWords;
    /** typedChange()'s parts. Each makes on its @a made what it could say;
     *  empty (or false): no line says it. @a selected: typed on the
     *  selected cue only. */
    QString typedLooks(const QList<ShowTree::Look> &was, const QList<ShowTree::Look> &now,
                       QList<ShowTree::Look> *made) const;
    QString typedLayers(const ShowTree::Cue &was, const ShowTree::Cue &now, const Context &context,
                        QList<ShowTree::Layer> *made, bool *selected) const;
    bool typedCue(const ShowTree::CueList &list, const ShowTree::Cue &was, const ShowTree::Cue &now,
                  const Context &context, ShowTree::Cue *made, QList<CueWords> *said) const;
    QString typedCall(const QList<ShowTree::CrewCall> &was, const QList<ShowTree::CrewCall> &now) const;
    bool typedSong(const ShowTree::CueList &was, const ShowTree::CueList &now, const QList<quint32> &added,
                   const Context &context, ShowTree::CueList *made, QString *line) const;
    QString typedNewCues(const QList<ShowTree::Production> &before, const ShowTree::CueList &was,
                         const ShowTree::CueList &now, const QList<quint32> &added) const;
    bool typedMove(const QList<ShowTree::Production> &before, const ShowTree::CueList &was,
                   const ShowTree::CueList &now, ShowTree::CueList *made, QString *line) const;
    /** `curve <word>`; NoCurve: not one. @a look: "cue" too, the look's own. */
    static constexpr int NoCurve = -2;
    static int curveShape(const QString &word, bool look);
    /** Reusable layers and cues by name: what `use` takes. */
    QStringList reusableNames() const;
    static QStringList keywords();
    static QStringList attributeWords();
    /** "colour" -> ShowTree::KeyColour; empty: not an attribute. */
    static QString attributeKey(const QString &word);
    /** What attributeKey() gives `step` (Step Between): a word, not a look's key. */
    static const QString &stepWordKey();

    Doc *m_doc;
    ShowTreeController *m_st;
    RecordChooser m_recordChooser;
    VcPageMaker m_vcPageMaker;
    EffectSettings m_effectSettings;
    std::function<QString(bool)> m_replayer;

    // The line that asked before it replaces something, waiting for y or n.
    struct Asked
    {
        QString line;
        Context context;
        QString question;
        bool either = false;
        QStringList choices;
    };
    QList<quint32> m_namedCues;
    Asked m_asked;
    /** What a choice picked, while its line runs (0: none). */
    int m_choice = 0;

    // Lights, not a name, as one layer's (showtreecommandlights.cpp).
    /** The layer @a lights are: a group, where they are just what it holds;
     *  groups and the lights left over; or just lights. A layer the cue has on
     *  just these comes first. Two groups of just these: as answered before,
     *  else @a res has the question and the target is empty. */
    ShowTree::Target targetOfLights(const QList<quint32> &lights, const Context &context, Result *res);
    /** Fixtures named one by one that are together just a group's: one layer
     *  on it, not one each. False: they aren't, or the cue has those layers
     *  already. */
    bool namedAsGroup(QList<ShowTree::Target> *targets, const Context &context, Result *res);
    /** The cue's own layer on just @a lights (invalid: none). */
    quint32 layerOnLights(const QList<quint32> &lights, quint32 cue, ShowTree::Target *target = nullptr) const;
    /** @a target in the prompt's words: "USTs", "Towers + 2 lights". */
    QString lightsWords(const ShowTree::Target &target) const;
    bool m_sure = false;        //!< asked already, or nothing is recorded: askFirst() doesn't
    /** The lines tried, and where each was typed: `keep` runs them. */
    struct Tried
    {
        QStringList lines;
        QList<Context> at;
        quint64 stamp = 0;      //!< ShowTreeController::tryStamp() of them
    };
    Tried m_tried;
    bool hasTried() const { return m_st->isTrying() && m_tried.stamp == m_st->tryStamp(); }
    /** Where the last `cd` or `song` left from: `cd -` goes back there. */
    Dir m_dirBefore;
    bool m_hasDirBefore = false;
    void leftFor(const Dir &from, const Dir &to);
    QString m_answered;     // the question a `y` answered, while its line runs

    /** targetNames() while Tab reads one line from several starts. */
    mutable const QStringList *m_targets = nullptr;
    // Tab pressed again: the next match.
    Offer m_tab;
    QString m_tabLast;
    bool m_tabCycles = false;
    int m_tabIndex = -1;
};

/** @} */

#endif
