/*
  Q Light Controller Plus
  showtreecommand.cpp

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

#include <cmath>
#include <QRegularExpression>
#include <QSet>
#include <QCoreApplication>
#include <QColor>
#include <algorithm>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "colourmatch.h"
#include "fadeshape.h"
#include "fixturegroup.h"
#include "selectionshape.h"
#include "function.h"
#include "fixturerest.h"
#include "fixture.h"
#include "qlcpalette.h"
#include "qlcfile.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "stagepoints.h"
#include "paletteops.h"
#include "timelinecues.h"
#include "timecodesource.h"
#include "timecodecues.h"
#include "cuelistclip.h"
#include "rehearsal.h"
#include "show.h"
#include "doc.h"
#include <QUrl>
#include <QVector>

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

ShowTreeCommand::ShowTreeCommand(Doc *doc, ShowTreeController *controller)
    : m_doc(doc)
    , m_st(controller)
{
}

QString ShowTreeCommand::grammar()
{
    return tr("cue 1.0.1 \"name\" · cue + \"name\" · track | block | cueonly | base · "
              "Towers colour Blue dimmer 45 · Towers USTs … = one layer · Towers, USTs … = a layer each · "
              "US in Steps colour Red (a child layer) · set \"Towers\" SL SR · "
              "Towers aim DS-Edge spread 0 group pairs cross mirror · cue look spread +5 · "
              "cue look colour Red · cue 1.0.5 thru 1.0.8 Towers dimmer 50 · Steps effect Sinelon colour Red · gobo none · "
              "release Towers · untrack Towers · update Towers dimmer 50 · "
              "copy cue 1.0.1 to 1.0.5 · copy Towers colour to 1.0.5 thru 1.0.8 · replace Blue with Navy list · "
              "swap 1.0.2 1.0.5 · swap Towers Steps list · "
              "name \"Hero\" · T1-CW … (a fixture) · function Haze · include 0.0.3 · skip 0.0.3 [thru 0.0.5] · unskip · "
              "mib on|off|show list · nomib 0.0.3 · allowmib · textcolour red [list | 0.0.3] · "
              "timeline play from \"Song 1\" | stop | jump Finale · "
              "record [selected|running|lit] · list \"name\" · section \"name\" · section rename \"new\" · dup · reusable · use BackStage · unlink · "
              "delete 0.0.3 thru 0.0.5 · delete layer Towers · renumber 0.0.3 to 0.0.5 · renumber song · "
              "cd Thriller · cd .. · ls · open · close · move 0.0.3 after 0.0.7 · fade 3 0.0.3 thru 0.0.5 · add USTs to Towers · remove USTs from Towers · "
              "note Wait for the bow · needswork · timecode 00:01:23:10 · called at 1:02.5 · "
              "sub of 4 · inline · detach [list] · convert [apply] · undo — Tab completes every word "
              "(again: the next), ↑ recalls");
}

/****************************************************************************
 * The language: one table, for the parser's words and for `help`
 ****************************************************************************/

const QList<ShowTreeCommand::Word> &ShowTreeCommand::words()
{
    // Each word with its syntax, what it does and examples: `help` reads
    // this, keywords() and attributeWords() come from it, and a test runs
    // every example through the parser. Tab reads the syntax (CommandForm says
    // how one is written): a new word completes from its row alone, and a test
    // walks its examples to see that it does.
    static const QList<Word> table = [] {
        QList<Word> t;
        auto add = [&t](const char *word, const char *group, const char *syntax, const char *what,
                        QStringList examples, QStringList related = {}, QStringList aliases = {},
                        bool attribute = false) {
            Word w;
            w.word = QString::fromUtf8(word);
            w.group = QString::fromUtf8(group);
            w.syntax = QString::fromUtf8(syntax);
            w.what = tr(what);
            w.examples = examples;
            w.related = related;
            w.aliases = aliases;
            w.attribute = attribute;
            t << w;
        };
        // navigate
        add("production", "navigate", "production <production> [current] | production current | production none | "
                                      "production [<production>] rename <new name>",
            "Selects that production, or makes a new one. current makes it the current production: the "
            "one GO, the footer, show control and the Cue Runner play (its main list). none: no current "
            "production (GO plays the show's main cue list as set). rename gives a production its new name: "
            "the one named, else the one selected.",
            { "production \"Corporate Gig\"", "production \"Corporate Gig\" current", "production current",
              "production none", "production rename \"Spring Gala\"" }, { "list", "main", "numbering" });
        add("numbering", "navigate", "numbering show.part.iteration | hundreds | free | none",
            "How the selected production numbers its cues, and so its song sections (its page's Numbering): 1.0.1, "
            "1.2.1; hundreds per song, 100, 101.5; free numbers, with sections you start by hand; or none, no "
            "sections. Nothing plays differently.",
            { "numbering show.part.iteration", "numbering free" }, { "production", "section", "renumber" });
        add("main", "navigate", "main",
            "Makes the selected cue list its production's main list: what GO plays while the production "
            "is current.",
            { "main" }, { "production", "list" });
        add("sub", "subcues", "sub [+] [\"name\"] [follow <seconds> | subgo] | sub of [<cue>]",
            "A new sub-cue of the selected cue (after the selected sub-cue): 4.S1, 4.S2... It starts from "
            "what is on stage before it (4.S1 from cue 4); its changes are cue-only (cue 5 starts from cue "
            "4's own state). Sub GO plays it, or follow <seconds> makes it go on by itself that long after "
            "the one before has faded in. GO plays cue 4's own look by itself; Sub GO then steps 4.S1, 4.S2... "
            "sub of makes the selected cue the last "
            "sub-cue of the cue before it (or of cue <number>), every cue playing as before.",
            { "sub \"Hit\"", "sub + \"Sweep\" follow 0.5", "sub \"Strobe\" subgo" },
            { "follow", "subgo", "cue", "inline" });
        add("inline", "subcues", "inline",
            "The selected sub-cue becomes a main cue of the list, right after its cue: GO plays it (the "
            "tree's Make Main Cue, ⌘[). The sub-cues after it stay. Auto-follow becomes the hold of the "
            "cue before; every cue plays as before (looks carried in where needed). Design mode only.",
            { "inline" }, { "sub", "subgo" });
        add("follow", "subcues", "follow | follow <seconds> | follow go -- then [<cue> [thru <cue>]] [, <cue>…]",
            "The selected sub-cue goes on by itself <seconds> after the sub-cue before has faded in "
            "(Auto-follow; 0 when left out). On a main cue it is the cue's hold: the next cue plays by "
            "itself <seconds> after this one has faded in; follow go waits for GO again.",
            { "follow 0.5", "follow", "follow go" }, { "subgo", "sub", "hold" });
        add("subgo", "subcues", "subgo | subgo off",
            "The selected sub-cue waits for Sub GO (⌥⌘↩). On a cue's hit: Sub GO fires it in its turn, or "
            "(off) skips it.",
            { "subgo" }, { "follow", "sub", "subend" });
        add("subend", "subcues", "subend stop | subend loop",
            "At the end of the selected cue's sub-cues (or the selected sub-cue's cue): stop -- Sub GO at "
            "the last does nothing (the default) -- or loop -- Sub GO at the last goes to S1 again.",
            { "subend loop", "subend stop" }, { "subgo", "follow", "sub" });
        add("hold", "timing", "hold <seconds> | hold go -- then [<cue> [thru <cue>]] [, <cue>…]",
            "The selected cue's hold: the next cue plays by itself <seconds> after this one has faded "
            "in (0 at once). hold go (or inf) waits for GO. The same as follow, for a main cue. Cues named "
            "after it are set instead of the selected one, in one undo step.",
            { "hold 4", "hold go", "hold 4 0.0.3 thru 1.0.1" }, { "follow", "fade" });
        add("link", "timing", "link <cue> | link off",
            "After the selected cue the list goes on to that cue, not the next one: on the GO, or by itself when "
            "the cue is on Auto-follow. link off goes on to the next cue again. Links and loops stay within one "
            "cue list.",
            { "link 12", "link off" }, { "loop", "follow" });
        add("loop", "timing", "loop [<cue> thru <cue>] [<times> | go] | loop off",
            "Cues that play again: from the first cue to the last, <times> times in all, then the list goes on. "
            "go (or no number) loops until GO: the cues go round by themselves (set them to Auto-follow) and a GO "
            "at any of them plays the cue after the last. With no cues named, the loop ends at the selected cue "
            "and starts where it did, or at the first of the cues that Auto-follow into it. loop off, with any cue "
            "of the loop selected, ends it.",
            { "loop 3", "loop go", "loop 1 thru 5", "loop 1 thru 5 3", "loop off" }, { "link", "follow", "hold" });
        add("fade", "timing", "fade <seconds> | fade in <seconds> [out <seconds>] | fade out <seconds> -- then "
                              "[<cue> [thru <cue>]] [, <cue>…]",
            "The selected cue's fade in and fade out in seconds: fade 3 sets both, fade in 1 out 3 each. Cues "
            "named after it are set instead of the selected one, in one undo step.",
            { "fade 3", "fade in 1 out 3", "fade out 2", "fade 3 0.0.3 thru 1.0.1" }, { "hold", "follow", "curve", "delay" });
        add("curve", "timing", "curve smooth|easein|easeout|straight -- then [<cue> [thru <cue>]] [, <cue>…] | "
                               "<groups> <attribute> <value> curve …|cue",
            "How the selected cue's fades run: straight (the same speed all the way, as every cue starts), "
            "smooth (gentle at both ends), easein (starts slowly) or easeout (settles slowly). Cues "
            "named after it are set instead of the selected one. Right after a look it is that look's own; cue goes back to the cue's.",
            { "curve smooth", "curve smooth 0.0.3 thru 1.0.1", "Towers colour Blue curve easein", "Towers colour Blue curve cue" },
            { "fade", "delay" });
        add("delay", "timing", "<groups> <attribute> <value> delay <seconds>",
            "How long that look waits after GO before it fades in; 0 is no wait. A look also takes its own "
            "fade the same way: fade 4, fade in 2 out 1, fade cue, fade atonce. Without a value the look "
            "already there is timed: Towers colour delay 2.",
            { "Towers colour Blue delay 2", "Towers dimmer 80 fade 4 delay 1 curve smooth", "Towers colour delay 0" },
            { "fade", "curve" });
        add("timecode", "timing", "timecode <hours:minutes:seconds:frames> [<cue>] | timecode none [<cue>] | "
                                   "timecode follow [off]",
            "At timecode: the incoming timecode at which the selected cue (or the cue named) goes on, when its "
            "list follows timecode. none takes it away. timecode follow: the selected list follows the incoming "
            "timecode (MTC, Art-Net, LTC); follow off: it stops following.",
            { "timecode 00:01:23:10", "timecode 00:01:23:10 0.0.3", "timecode none", "timecode follow" },
            { "called", "timeline" });
        add("called", "timing", "called [at] <minutes:seconds> | called none -- then [<cue>]",
            "Called at: when Rehearse calls the GO of the selected cue (or the cue named), from the list's first "
            "called GO. none: it is not called.",
            { "called at 1:02.5", "called at 1:02.5 0.0.3", "called none" }, { "timecode", "hold" });
        add("section", "navigate", "section <song> | section [<song>] rename <new name>",
            "Selects that song of the list, by its name or its number, or makes a new one at the end: its first cue "
            "is numbered to the show's scheme (the same as + Section). With no scheme yet it sets Show.Part.Iteration. "
            "rename gives a song its new name: the one named, else the one selected (its row, or a cue in it).",
            { "section \"Everybody Scream\"", "song \"Everybody Scream\"", "section rename \"Opener\"",
              "section \"Opener\" rename \"Finale\"" },
            { "cd", "list", "cue", "name" }, { "song" });
        add("list", "navigate", "list <list> | list [<list>] rename <new name>",
            "Selects that cue list, or makes a new Tracking one in the selected production. rename gives "
            "a cue list its new name: the one named, else the one selected.",
            { "list \"01-Opener\"", "list rename \"01-Finale\"" }, { "cd", "cue", "section", "name" });
        add("cd", "navigate", "cd [<path>]",
            "Goes to a place in the tree, as in a folder: a production, a cue list, a song, a cue by its number, a "
            "layer of it. The prompt says where the line is (/production/list/song/cue): what is selected, so a click "
            "in the tree moves it too. In a song, numbers are "
            "that song's: in song 1, cue 2.3 is 1.2.3, and cue 3 the one that ends in 3 (when only one does). A whole "
            "number, 1.2.3, is the same cue from anywhere, and new cues go in the song. cd .. goes one up, cd / to the "
            "top, cd - back to where the last cd left from, cd alone to the production's main list. A name that isn't "
            "there is looked for further up, so cd and another song's name goes to that song. .. and /… alone are cd too.",
            { "cd ..", "cd /", "cd" }, { "ls", "pwd", "production", "list", "section" });
        add("ls", "navigate", "ls [<path>]",
            "Lists what is where the line is: cue lists, songs, cues and their hits, a cue's layers and what they play. "
            "Click one to have its line. Or what is in the place named; nothing is selected.",
            { "ls", "ls ..", "ls /" }, { "cd", "open", "pwd" });
        add("open", "navigate", "open [<path>]",
            "Opens a row of the tree, one level down: a production shows its cue lists, a list its songs, a song its "
            "cues, a cue its layers (its page lists them too). Alone it opens what the prompt ends in; a name or a "
            "number after it goes there first. A dot is the same: . or . 1.0.2. It only shows rows: nothing on stage "
            "changes.",
            { "open", "open .." }, { "close", "cd", "ls" });
        add("close", "navigate", "close [<path>]",
            "Closes the row that the prompt ends in, or the one named: open the other way. On a layer it closes the "
            "layer's cue.",
            { "close", "close .." }, { "open", "cd", "ls" });
        add("pwd", "navigate", "pwd", "Says where the line is, whole: the prompt cuts a long one short.", { "pwd" }, { "cd", "ls" });
        add("cue", "navigate", "cue <cue> [\"name\"] [track|block|cueonly|default] [base] | "
                                "cue + [\"name\"] [before|after <cue>] [track|block|cueonly|default] [base] | "
                                "cue <cue> rename \"name\" | cue look <attribute> <value>… | "
                                "cue <cue> thru <cue> [, <cue>…] [<command>] | cue <cue>, <cue> [, <cue>…] [<command>]",
            "Selects cue <number>, or makes it in number order. A cue that is there keeps its name (rename gives another), "
            "and a command after its number is done in it; "
            "cue + makes a new cue after the selected one (or before or after the one named), numbered as + Cue does; "
            "cue look sets a look "
            "for the whole cue (it reaches the cue's own layers that don't set it). Two cues or more "
            "(thru, or commas) are selected, or the command after them is done in each: a look on some "
            "groups, a fade, block, skip, delete… A cue that already tracks the same look is left as it is.",
            { "cue 1.0.1 \"Verse\"", "cue + \"Chorus\" block", "cue + after 1.0.4", "cue look colour Blue", "cue look spread +5",
              "cue 0.0.3 thru 0.0.5", "cue 0.0.3 thru 0.0.5 Towers dimmer 50", "cue 0.0.3, 0.0.5 fade 2" },
            { "list", "track", "copy" }, { "new" });
        add("renumber", "navigate", "renumber [<cue>] to <number> | renumber song|level [from <number>] [step <number>] | "
                                    "renumber hits",
            "Gives the selected cue (or the cue named) a new number, which moves it to its place in the list; a "
            "number another cue has is refused. renumber song: the selected cue's song tidied, each part's cues 1, "
            "2, 3… in list order (or from and in steps of what you say); no cue changes song or part. renumber "
            "level: the cues at the selected cue's level (1.0.1, 1.0.2…) the same way. renumber hits: the selected "
            "cue's hits H1, H2, H3… in tree order.",
            { "renumber to 1.0.5", "renumber 0.0.3 to 0.0.5", "renumber song", "renumber song from 10 step 10",
              "renumber level", "renumber hits" },
            { "move", "cue", "section" });
        add("move", "navigate", "move [cue] [<cue> [thru <cue>] [, <cue>…]] before|after <cue> [anyway | points] | "
                                "move layer [<layer>] to <cue> [anyway]",
            "Moves the selected cue (or the cues named) before or after another cue of the list, and numbers it for its "
            "new place. No number free there: it asks. y (or anyway at the end) gives the cues around it other numbers, n (or "
            "points) gives it a point number, as 0.0.3.5, and no other cue changes. move layer takes a layer out of "
            "the selected cue and puts it in another; it asks before it takes the place of one there.",
            { "move after 0.0.3", "move 1.0.1 before 0.0.3", "move 0.0.3 thru 0.0.5 after 1.0.1", "move layer Towers to 1.0.5" },
            { "renumber", "copy", "swap" });
        add("swap", "navigate", "swap [<cue> [with] <cue>] | swap <groups> <groups> [<cue> [thru <cue>]] | swap <groups> <groups> list | "
                                "swap <groups> with <groups>",
            "Two cues trade places: each goes where the other was with its name, layers, times, sub-cues and hits, and "
            "the numbers stay; swap alone does it with the two cues selected. Two groups trade looks in the cues "
            "selected, the cues named or the whole list. Nothing is lost, so it doesn't ask.",
            { "swap 1.0.1 1.0.5", "swap 1.0.1 with 1.0.5", "swap Towers Steps", "swap Towers Steps list" }, { "move", "copy", "replace" });
        // build
        add("layer", "build", "[layer] <groups> [, <groups>…] [in <parent>] <attribute> <value>…",
            "The selected cue's layer on those groups (made if needed; a grey carried-in one is brought "
            "in), then its looks. Names one after another (or joined with +) are ONE layer; a comma "
            "starts another. A group, a set, a fixture, a named layer or a folder path "
            "(Movers/Front/Spots). With layers selected in the tree, start with the attribute "
            "(colour Blue, dimmer 45, release on) and it acts on all of them.",
            { "Towers colour Blue dimmer 45", "Towers USTs dimmer 100", "Towers, USTs dimmer 100",
              "layer Steps colour Red" }, { "in", "set", "colour" });
        add("in", "build", "<groups> in <parent groups> <attribute> <value>…",
            "A child layer: on part of the cue's layer on <parent>. It sets only what it sets; its parent "
            "lights the rest of it, and doesn't light what it sets.",
            { "US in Steps colour Red", "US in Steps dimmer 0" }, { "layer" });
        add("set", "build", "set \"name\" <groups>…",
            "Makes a fixture group of several groups (Towers = SL + SR) to use in any cue. It keeps up "
            "with them: a light added to SL is in Towers too. Typed again, it gets its members again. "
            "Effects run across it as the lights stand on the stage.",
            { "set \"Towers\" SL SR" }, { "layer" });
        add("function", "build", "function <function> [, <function>…]",
            "Functions played as they are (an EFX, an RGB Matrix, a scene with channel values): a layer "
            "each.", { "function Haze" }, { "layer" }, { "fn" });
        add("name", "build", "name \"text\"",
            "Names what is selected: the layer, else the cue, else the song or the cue list whose row it is. "
            "\"\" goes back to a layer's automatic name (its groups). The layer stays the same layer: "
            "tracking is unchanged.",
            { "name \"Hero\"", "name \"\"", "rename \"Hero\"" }, { "layer", "cue", "section", "list" }, { "rename" });
        add("add", "build", "add <groups> [to <layer>]",
            "Puts groups, sets or fixtures into a layer the selected cue has: the layer on the groups named after "
            "to, else the selected layer. It keeps its looks and its tracking.",
            { "add USTs to Towers", "add USTs" }, { "remove", "layer" });
        add("remove", "build", "remove <groups> [from <layer>]",
            "Takes groups, sets or fixtures out of a layer the selected cue has (else the selected layer), never its "
            "last one: delete layer takes the whole layer away.",
            { "remove USTs from Towers", "remove USTs" }, { "add", "delete" });
        add("delete", "build", "delete [cue | layer | song] | delete <cue> [thru <cue>] [, <cue>…] [anyway] | delete layer <layer> [, <layer>…] [anyway] | delete song <song> [anyway]",
            "Deletes the selected layer (else the selected cue), the cues named, or the selected cue's layers on "
            "those groups. delete cue is always the selected cue. On a grey layer, carried in, there is nothing to "
            "delete here: untrack stops it. In Operate it asks first (anyway: it doesn't); in "
            "Design it doesn't ask, and one undo step brings it back. delete song is a song and all its cues -- the one "
            "named, else the one selected -- and always asks first; anyway doesn't.",
            { "delete", "delete 0.0.3", "delete 0.0.3 thru 1.0.1", "delete layer Towers", "delete song 3" },
            { "undo", "remove", "skip" });
        add("note", "build", "note [<cue> | list | song] \"text\"",
            "The note of the selected cue (or of the cue named: then the text is in quotes), in place of the one "
            "it has. note list and note song: the selected cue list's own, or its song's. note \"\" takes it away.",
            { "note Wait for the bow", "note 0.0.3 \"Wait for the bow\"", "note \"\"",
              "note song \"Cold open\"" }, { "needswork", "name" });
        add("target", "build", "target <target> to <mark> | <stage area> | home | off stage",
            "The selected cue moves that stage target there, and it stays until a cue moves it again. A mark is one "
            "of the show's own targets (Podium); the stage areas are USR USC USL, SR C SL and DSR DSC DSL. home puts "
            "it back where it lives. The Show Tree's row for the move reads the same way.",
            { "target Announcer to DSC", "target Announcer to home" }, { "aim", "cue" });
        add("needswork", "build", "needswork [off] [<cue> [thru <cue>]] [, <cue>…]",
            "Marks cues Needs work (the selected one when none is named); off clears it.",
            { "needswork", "needswork 0.0.3", "needswork off" }, { "note" });
        // looks (attributes)
        add("colour", "looks", "<groups> colour <palette>[ <palette>…] | #rrggbb | <gel> | <kelvin>K | none | clear",
            "The Colour look: palettes by name (colours 1, 2…), a gel by its number (L201, R80, G480, "
            "E201, Lee 201) or a white by its temperature (3200K), which each light makes with its own "
            "LEDs, or a hex colour (the palette playing "
            "exactly it is reused, else one is made, named as yours are).",
            { "Towers colour Blue", "Steps colour #33aa55", "Steps colour L201", "USTs colour 3200K" }, { "dimmer", "none" }, { "color" }, true);
        add("dimmer", "looks", "<groups> dimmer <palette> | <0-100>[%] | none | clear",
            "The Dimmer look: a palette by name, or a level (reused, or a palette made for it). As on other desks: at "
            "50 is dimmer 50 (at 5 is 5%), full is 100 and out is 0. +10 and -10 change the level that each light plays in "
            "the cue, and keep the new one.",
            { "Towers dimmer 45", "Towers dimmer Full", "Towers at 50", "Towers full", "Towers out" }, { "colour" },
            { "dim", "level", "at", "@" }, true);
        add("position", "looks", "<groups> position <palette> | none | clear",
            "The Position look: a Pan/Tilt or Aim palette by name.",
            { "Towers position Aim DS-Edge" }, { "aim" }, { "pos" }, true);
        add("aim", "looks", "<groups> aim <target> | <aim palette> | none | clear",
            "Position aimed at a stage target (a point, an area or a line) by name: the Aim palette "
            "pointing there is reused, else one is made. On a line, the lights spread along it.",
            { "Towers aim DS-Edge", "cue look aim DS-Edge" }, { "spread", "group", "cross" }, {}, true);
        add("spread", "looks", "<groups> spread <-5…+5> | none | clear",
            "A line aim's Spread: +5 end to end, 0 all on the centre, below 0 crossed. On the cue it "
            "reaches only layers aiming at a line, as one formation.",
            { "Towers aim DS-Edge spread 0", "cue look spread +5", "Towers spread -2.5" },
            { "aim", "group", "cross" }, {}, true);
        add("group", "looks", "<groups> group each|pairs|threes|fours|halves | none | clear",
            "A line aim's Grouping: which lights move together across the centre.",
            { "Towers group pairs" }, { "spread", "cross" }, { "grouping" }, true);
        add("cross", "looks", "<groups> cross swap|mirror | none | clear",
            "A line aim's Cross, below spread 0: groups swap sides keeping their order, or each group "
            "flips in place.", { "Towers cross mirror" }, { "spread", "group" }, {}, true);
        add("formation", "looks", "<groups> formation <Formation palette> | save [\"name\"] | none | clear",
            "A Formation palette (Spread / Grouping / Cross, any of them) stacked with the layer's Aim: "
            "a layer's own Spread / Grouping / Cross rows still win over it. On the cue it is the cue's "
            "formation, reaching only layers aiming at a line. save keeps the layer's (or the cue's) own "
            "Spread / Grouping / Cross as a new Formation palette it then uses.",
            { "Towers formation \"Pairs crossed\"", "cue look formation \"Pairs crossed\"",
              "Towers formation save \"Pairs crossed\"" },
            { "aim", "spread", "group", "cross" }, {}, true);
        add("gobo", "looks", "<groups> gobo <palette> | none | clear",
            "The Gobo look (by name per fixture type).", { "Towers gobo Breakup", "Towers gobo none" },
            { "zoom", "beam" }, {}, true);
        add("zoom", "looks", "<groups> zoom <palette> | none | clear", "The Zoom look.",
            { "Towers zoom none" }, { "gobo", "beam" }, {}, true);
        add("beam", "looks", "<groups> beam <palette> | none | clear", "The Focus / Frost / Iris look.",
            { "Towers beam clear" }, { "gobo", "zoom" }, { "focus", "frost", "iris" }, true);
        add("shutter", "looks", "<groups> shutter <palette> | none | clear", "The Shutter (and strobe) look.",
            { "Towers shutter none" }, { "dimmer" }, { "strobe" }, true);
        add("effect", "looks", "<groups> effect <palette> [<setting> <value>…] [colour <palette>] [dimmer <palette>] [fade <seconds> | in <s> out <s> | cue | atonce] [delay <s>] [curve <name>] | <groups> effect <setting> <value>… | none | clear",
            "An effect: the show's own, else one of the effect library by its name, which is then in the show "
            "too. A colour or dimmer right after it is the effect's own. On the cue: one effect "
            "across its layers (those setting that effect themselves are left out). fade is how the "
            "effect comes in and goes (cue: with the cue's fades, the default for a new one; atonce: "
            "starts and stops at full); effect <palette> fade 2 alone changes the fades of the effect "
            "already there and keeps its looks. A setting is one of its rows (Speed, Size…; Tab lists them), "
            "for this cue only: palette <effect> speed 2 changes it wherever it plays.",
            { "Steps effect Sinelon colour Red", "cue look effect Sinelon", "Steps effect none",
              "Steps effect Sinelon fade 2", "Steps effect Sinelon fade in 2 out 0.5", "Steps effect Sinelon fade atonce" },
            { "colour" }, { "fx" }, true);
        add("step", "looks", "<groups> step <colour> <colour>… [fade | wave] [time <seconds>] [spread <n>]",
            "Step Between: the layer steps through those colour palettes in order, one a second, each "
            "light a step on from its neighbour (a Palette Steps effect, the colours its own). fade "
            "crossfades, wave rolls them across the group; time is the seconds on each colour; spread 0 "
            "steps them all together.",
            { "Steps step Red Blue", "Steps step Red Blue fade time 2 spread 0" },
            { "effect", "colour" }, {}, true);
        add("none", "looks", "<groups> <attribute> none | off | clear",
            "none (or off): the attribute is off here, whatever it would inherit. clear: takes this "
            "layer's value away, so it inherits again.",
            { "Towers gobo none", "Towers dimmer clear" }, { "colour" }, { "off", "clear" });
        // tracking
        add("track", "tracking", "track | block | cueonly | default -- then [base | <cue> [thru <cue>] [, <cue>…]] | track list | block list",
            "The selected cue's mode: Track (starts from the cue before), Block (from nothing), "
            "Cue-only (its changes don't pass on), default (the list's). Cues named after it are set instead of "
            "the selected one, in one undo step. track list and block list: the selected cue list's own Mode, "
            "Tracking or Non-tracking (each cue plays on its own).",
            { "block", "track", "cue + \"Top\" block", "block 0.0.3 thru 1.0.1", "track list" }, { "base", "release" },
            { "block", "cueonly", "cue-only", "default" });
        add("base", "tracking", "base", "Makes the selected cue the list's base cue: released layers go "
            "back to it.", { "base" }, { "release" });
        add("release", "tracking", "release <layer> [, <layer>…] [on | off] | release on|off",
            "Release After This Cue: the layer plays in the selected cue, then lets go (back to the "
            "base cue, else dark); again turns it off, or say on or off. With several cues selected, in each. A ▣ "
            "layer is named by its function.",
            { "release Towers" }, { "untrack", "base" });
        add("untrack", "tracking", "untrack <layer> [, <layer>…]",
            "Untrack From This Cue: a layer carried into the selected cue never reaches it -- the "
            "cue it is carried from gets the Release, so this cue and the ones after start without "
            "it. With several cues selected, from each.", { "untrack Towers" }, { "release" });
        add("update", "tracking", "update <groups> <attribute> <value>… | update <attribute> <value>…",
            "Changes a value where it was set, not in the selected cue: what the selected cue plays tracks "
            "in from an earlier cue, and that cue's own value changes, so every cue between plays the new "
            "one too. The menu's Update Cue. With a layer selected, update <attribute> <value>. The cue it "
            "changed is said.",
            { "update Towers colour Blue", "update Towers dimmer 50" }, { "track", "untrack" });
        add("skip", "tracking", "skip [<cue> [thru <cue>]] [, <cue>…]",
            "Skips cues (the selected one when none is named): GO, auto-follow and Back pass over them, and "
            "they track as if they weren't in the list. A jump straight to one still plays it. Greyed and "
            "struck through in the tree; unskip puts them back. ⌘/ in the tree toggles the selected cues.",
            { "skip", "skip 0.0.3", "skip 0.0.3 thru 0.0.5", "skip 0.0.3, 0.0.7" }, { "unskip", "track" });
        add("unskip", "tracking", "unskip [<cue> [thru <cue>]] [, <cue>…]",
            "Puts skipped cues back (the selected one when none is named): GO plays them again.",
            { "unskip", "unskip 0.0.3", "unskip 0.0.3 thru 0.0.5" }, { "skip" });
        add("mib", "tracking", "mib [on|off|show [list]]",
            "Move in black for the selected cue list: on or off whatever the show's setting (the MIB "
            "button) says, or show to follow it again. The lead time stays the show's. mib alone says "
            "what it is.",
            { "mib", "mib off list", "mib on list", "mib show list" }, { "nomib", "allowmib" });
        add("nomib", "tracking", "nomib [<cue> [thru <cue>]] [, <cue>…]",
            "Don't move in black into these cues (the selected one when none is named): no head is "
            "pre-positioned for them, whatever the list and the show say -- for a cue whose heads must "
            "be seen moving, or that follows too closely. allowmib takes it away.",
            { "nomib", "nomib 0.0.3", "nomib 0.0.3 thru 0.0.5" }, { "allowmib", "mib" });
        add("allowmib", "tracking", "allowmib [<cue> [thru <cue>]] [, <cue>…]",
            "Takes \"Don't move in black into this cue\" away again: the cue follows its list and the show.",
            { "allowmib", "allowmib 0.0.3" }, { "nomib", "mib" });
        add("timeline", "tracking", "timeline play [<show>] [from <marker>] | timeline stop | "
            "timeline jump <marker> | timeline none | timeline follow [off]",
            "What the selected cue does to the Show timeline as it goes on: play it (from a marker, a song or "
            "a time; the Timeline tab's count-in when one is set), stop it, or jump its playhead to a marker and "
            "play on (a stopped timeline plays from there). none takes it away. timeline follow: the selected "
            "list follows the Show timeline -- its cues with a time go on as the playhead reaches them, the "
            "others wait for GO; follow off: it stops following.",
            { "timeline play from \"Song 1\"", "timeline play \"Main Show\" from 1:23", "timeline stop",
              "timeline jump Finale", "timeline none", "timeline follow" }, { "skip", "mib" });
        add("textcolour", "build", "textcolour <colour>|#rrggbb|none [list | <cue> [thru <cue>] [, <cue>…]]",
            "The colour a cue's text is shown in -- the tree, the Run tab, the VC Cue Runner and Cue List -- "
            "for the cues named (the selected one when none is), or with list for the whole cue list (a "
            "cue's own colour wins). red, orange, yellow, green, cyan, blue, purple, pink or a hex colour, "
            "made readable on the theme; none takes it away. Nothing plays differently.",
            { "textcolour red", "textcolour blue list", "textcolour #33aa55 0.0.3 thru 0.0.5", "textcolour none" },
            { "skip", "name" }, { "textcolor" });
        add("include", "tracking", "include <cue>",
            "Includes that cue's output (as if standing in it); again, takes it out.",
            { "include 0.0.3" }, { "track" });
        // record & copy
        add("record", "record", "record [selected|running|lit]",
            "Record as new cue: what is on stage frozen into a new Block cue after the selected one -- "
            "the selected cue, the list's running cue, or everything lit (your setting, or it asks).",
            { "record", "record running" }, { "dup", "copy" });
        add("try", "record", "try <groups> <attribute> <value>… | try off",
            "Shows a change to the selected cue without recording it: try, then the line as you would type it. On stage "
            "and in the rig views, or only there with Screens only. The cue, the show file and Undo stay as they are. "
            "Another try adds to it. keep records it; Esc, try off or Undo lets it go, and so does another cue, a GO, "
            "Stop All or any change you do record. What shows is what can be tried: looks, levels, effects, and add, "
            "remove, delete layer, untrack, update, include, function, track and block.",
            { "try Towers colour Blue", "try Steps effect Sinelon", "try off" }, { "keep", "record", "undo" });
        add("keep", "record", "keep",
            "Records what you are trying in the cue, as if the lines had been typed without try. One Undo takes it back.",
            { "keep" }, { "try" });
        add("dup", "record", "dup [cue] [<cue> [thru <cue>] [, <cue>…]] [before|after <cue>] [anyway | points] | "
                              "dup [cue] [<cue>] to <cue> [anyway]",
            "Duplicates the selected cue right after it, or every cue selected or named, as ⌘D. "
            "No number free there: it asks, as copy … after … does. "
            "A copy sets every value again; cue + makes a cue that tracks them instead. With a to, "
            "a before or an after, it is copy's.",
            { "dup", "dup 1.0.1 thru 1.0.3", "dup after 1.0.5" }, { "copy", "paste" });
        add("copy", "record",
            "copy [cue] [<cue>] to <cue> [thru <cue>] [anyway] | "
            "copy [cue] [<cue> [thru <cue>] [, <cue>…]] before|after <cue> [anyway | points] | "
            "copy [cue] [<cue> [thru <cue>] [, <cue>…]] to <song> | "
            "copy [cue] [<cue> [thru <cue>] [, <cue>…]] to <list> | copy [layer] <layer> to <cue> [thru <cue>] [anyway] | "
            "copy [layer] <groups> from <cue> [to <cue> [thru <cue>]] [anyway] | "
            "copy [<layer>] <attribute>… to <cue> [thru <cue>] [anyway] | copy <layer> to <groups> [anyway] | "
            "copy list [<list>] to <list> [anyway] | copy list [<list>] to production <production> [anyway] | "
            "copy production [<production>] to <production> [anyway] | copy song [<song>] to <song> [anyway] | "
            "copy song [<song>] to list <list> [anyway] | copy times [<cue>] to <cue> [thru <cue>] [anyway] | "
            "copy [hit] <hit> to <cue> [thru <cue>] | copy [hit] <hit> to <hit> [anyway] | "
            "copy [layer | hit] to <cue> [thru <cue>] [anyway] | copy to <production> | "
            "copy [cue] <cue> [thru <cue>] [, <cue>…] | copy [layer] <layer> [, <layer>…] | copy",
            "Copies one thing onto another: a cue onto a cue, a layer into other cues (or as another group in "
            "this cue), some of its looks, only a cue's times, a hit, a song, a cue list, a production. What isn't there yet is made; what is "
            "there is replaced, and it asks first (y or n; anyway at the end doesn't ask). before or after a cue: new cues "
            "there, one or several (thru, a dash or commas), numbered right after the cue before them. No number free: it asks. "
            "y (or anyway) moves the cues after it up, n (or points) gives the copies point numbers, as 1.0.3.5, and no other cue "
            "changes; Esc leaves it. A cue to a song or a "
            "cue list is a new cue at its end; a name several things have is never guessed. What the prompt "
            "ends in needs no name: copy to 1.0.5. With none of those words: takes what is selected, every cue or layer of it (or cues "
            "by number, or the selected cue's layer on those groups) for paste, as ⌘C in the tree does.",
            { "copy cue 1.0.1 to 1.0.5", "copy 1.0.1 thru 1.0.3 after 1.0.5", "copy after 1.0.5", "copy layer Towers to 1.0.5 thru 1.0.8", "copy Towers colour to 1.0.5",
              "copy Towers to Steps", "copy to 1.0.5", "copy 1.0.1 to \"Finale\"",
              "copy layer Towers from 1.0.1 to 1.0.5", "copy list \"01-Opener\" to \"02-Finale\"",
              "copy production \"Corporate Gig\" to \"Spring Gig\"", "copy song \"Opener\" to \"Finale\"", "copy times 1.0.1 to 1.0.5",
              "copy", "copy 1.0.1 thru 1.0.3" },
            { "paste", "dup", "replace", "move", "swap" });
        add("replace", "record", "replace <palette> with <palette> [<cue> [thru <cue>]] | replace <palette> with <palette> list",
            "Swaps a palette for another of its kind in every look of the cues named (none named: those "
            "selected; list: the whole list, with its sub-cues and its cues' hits). One undo step.",
            { "replace Blue with Navy", "replace Blue with Navy 1.0.1 thru 1.0.9", "replace Blue with Navy list" },
            { "palette", "copy" });
        add("paste", "record", "paste [before|after <cue>] [anyway | points]",
            "Pastes what copy took: cues right after the selected cue (or by the cue named), or layers into the "
            "selected cue. No number free for the cues: it asks, as copy … after … does. One undo step. ⌘V in the tree.",
            { "paste", "paste after 1.0.5" }, { "copy" });
        // reuse (P4)
        add("reusable", "reuse", "reusable [\"name\"]",
            "Make reusable: the selected layer (else the selected cue) goes into the Library as a "
            "reusable layer (cue), named as given (else its own name), and stays its first use. Every use "
            "is live-linked: change one, they all change.",
            { "reusable", "reusable \"BackStage\"" }, { "use", "unlink" });
        add("use", "reuse", "use <reusable>",
            "Puts a reusable in: a reusable layer as a layer of the selected cue, a reusable cue as a new "
            "cue after it. Live-linked to the others.",
            { "use BackStage", "use \"Walk-in\"" }, { "reusable", "unlink" });
        add("unlink", "reuse", "unlink",
            "Unlink here: the selected layer (else cue) stops being a use of its reusable and keeps what "
            "it is now as a plain copy of its own. The other uses stay linked.",
            { "unlink" }, { "reusable", "detach" });
        add("detach", "reuse", "detach | detach list",
            "Detach the selected layer to a plain scene (the cue then plays that scene as it is), or the "
            "selected cue list to a plain chaser: its chaser and collections become ordinary functions "
            "and the list leaves the tree. detach list asks first (anyway: it doesn't).",
            { "detach", "detach list" }, { "unlink" });
        add("convert", "reuse", "convert | convert apply",
            "Convert to tracking: shows what would change in the selected (imported) cue list -- values "
            "that only repeat what tracks in taken out, includes of the cue before made tracking -- then "
            "convert apply does it, one undo step. Every cue plays exactly as before.",
            { "convert", "convert apply" }, { "track" });
        // palettes (R2): the Library's housekeeping, typed
        add("palette", "palettes", "palette <type> [\"name\"] [#rrggbb | <0-100>] [in <folder>] | "
                                   "palette formation [\"name\"] [spread <-5…+5>] "
                                   "[group each|pairs|threes|fours|halves] [cross swap|mirror] [in <folder>] | "
                                   "palette <palette> rename \"name\" | palette <palette> move <folder>|none | "
                                   "palette <palette> dup | palette <palette> delete [anyway] | palette <palette> edit | "
                                   "palette <effect palette> <setting> <value> [<setting> <value>]… | "
                                   "palette folder <folder> [rename \"name\" | delete]",
            "Palettes as the Library keeps them: a new one of a type (colour, dimmer, position, aim, beam, gobo, "
            "zoom, shutter, effect, formation -- a line aim's Spread / Grouping / Cross, any of them, "
            "stacked with any Aim), named, valued and filed if you say so, opened in the Look Editor; a "
            "palette renamed, moved to a folder (folders hold any type), duplicated, deleted (refused while "
            "something uses it, unless anyway -- then every use is cleared with it) or edited; an effect's settings "
            "(speed 2 size 40, runs once) changed in every cue that plays it; folders made, renamed, deleted (what is in one moves "
            "up). One undo step each.",
            { "palette colour \"Amber 2\" #ffb000", "palette formation \"Pairs crossed\" spread 0 group pairs cross mirror", "palette dimmer \"Half\" 50 in \"Levels\"",
              "palette Blue rename \"Navy\"", "palette Blue move \"01-Song\"", "palette Blue dup",
              "palette Blue edit", "palette folder \"01-Song\"", "palette folder \"01-Song\" rename \"02-Song\"" },
            { "colour", "look" }, { "pal" });
        // hits (R3, named Q77): busking states beside the cue lists
        add("hit", "busking", "hit <hit> [in <hit folder> | for cue <cue> | for list] | "
                               "hit folder <hit folder> [rename \"name\" | delete]",
            "Selects that hit of the selected production, or makes it in its Hits section (made too, the "
            "first time); in files it in a folder. for cue 2.3 makes it a hit for that cue: it may fire only "
            "while that cue is live (for list: while the selected list is); the cue has to exist. Then set "
            "its layers as on a cue: Towers colour Blue. A hit never tracks; a VC button fires it. "
            "A cue's hit has a number, 1.1.2.H1: typing it selects the hit, H1 is the selected cue's. It works "
            "where a cue number does (note, rename, delete, renumber 1.1.2.H3 to H1). hit folder makes a folder, "
            "renames it, or deletes it (its hits move up one level). "
            "(look \"name\" still works.)",
            { "hit \"Hit 1\"", "hit \"Blackout Hit\" in \"Stings\"", "hit \"Slam\" for cue 2.3", "hit 1.1.2.H1",
              "hit folder \"Stings\"" },
            { "vcpage", "adopt" });
        add("look", "busking", "look <hit> [in <hit folder>]",
            "The old name for hit: the same command.",
            { "look \"Hit 1\"" }, { "hit" });
        add("vcpage", "busking", "vcpage",
            "Make VC page: a frame on the Virtual Console with one button per hit of the selected hit's "
            "folder (else every hit), captioned with its name, coloured by its first colour.",
            { "vcpage" }, { "hit" });
        add("adopt", "busking", "adopt <function>",
            "Adopt as a hit: a scene (say a Build one) becomes a hit of the selected production -- its "
            "groups and palettes a layer, or else the scene played as it is. The scene stays.",
            { "adopt Haze" }, { "hit" });
        // W3: the Workbench
        add("wb", "navigate", "wb [<cue>]",
            "Opens the selected cue (or its layer, or a hit) in the Workbench, docked in place of the "
            "page: its layers and what tracks in, each value's editor at full height. With a number, that cue "
            "of the list. ↩ Show Tree comes back. Double-click and ✎ Workbench do the same.",
            { "wb", "wb 1.0.1" }, { "cue" }, { "workbench" });
        // undo
        add("undo", "undo", "undo [<number>] | redo [<number>]", "Undoes (redoes) the last change: to the tree, or to a "
            "palette (made, renamed, filed, deleted) -- whichever came last. undo 3 takes back the last three.",
            { "undo", "undo 3", "redo" }, {}, { "redo" });
        add("help", "help", "help [<word>] | ?", "This: every word, or one word's syntax and examples.",
            { "help", "help spread", "?" }, {}, { "?" });
        add("clear", "help", "clear", "Empties what the command line shows: its answer, and this help. The show, and "
            "the lines run before, stay. So does a question waiting for its answer. After a look it takes the look "
            "away: Towers dimmer clear.",
            { "clear" }, { "help", "none" }, { "cls" });
        t += pageWords();
        return t;
    }();
    return table;
}

const ShowTreeCommand::Word *ShowTreeCommand::word(const QString &w)
{
    // A word before another's alias: clear is one, and none's too.
    const QString lw = w.trimmed().toLower();
    const Word *also = nullptr;
    for (const Word &e : words())
    {
        if (e.word == lw)
            return &e;
        if (also == nullptr && e.aliases.contains(lw))
            also = &e;
    }
    return also;
}

static int editDistance(const QString &a, const QString &b)
{
    QVector<int> prev(b.length() + 1), cur(b.length() + 1);
    for (int j = 0; j <= b.length(); ++j)
        prev[j] = j;
    for (int i = 1; i <= a.length(); ++i)
    {
        cur[0] = i;
        for (int j = 1; j <= b.length(); ++j)
            cur[j] = qMin(qMin(prev[j] + 1, cur[j - 1] + 1), prev[j - 1] + (a.at(i - 1) == b.at(j - 1) ? 0 : 1));
        prev = cur;
    }
    return prev[b.length()];
}

QString ShowTreeCommand::nearestWord(const QString &typed, bool attributesOnly)
{
    const QString t = typed.trimmed().toLower();
    if (t.length() < 2)
        return QString();
    QString best;
    int bestD = t.length() <= 3 ? 2 : 3;        // two letters of three off is another word
    for (const Word &e : words())
    {
        if (attributesOnly && !e.attribute)
            continue;
        for (const QString &cand : QStringList(e.word) + e.aliases)
        {
            if (cand.length() < 2)
                continue;
            int d = editDistance(t, cand);
            if (cand.startsWith(t) && t.length() >= 3)
                d = qMin(d, 1);
            if (d < bestD)
            {
                bestD = d;
                best = e.word;
            }
        }
    }
    return best;
}

QString ShowTreeCommand::helpText(const QString &w)
{
    auto esc = [](const QString &x) { return x.toHtmlEscaped(); };
    auto example = [&esc](const QString &x) {
        return QStringLiteral("<a href=\"ex:%1\"><code>%2</code></a>").arg(QString::fromUtf8(QUrl::toPercentEncoding(x)),
                                                                           esc(x));
    };
    if (!w.trimmed().isEmpty())
    {
        const Word *e = word(w);
        if (e == nullptr)
        {
            const QString closest = nearestWord(w);
            return closest.isEmpty() ? tr("No word “%1”. Type <code>help</code> for them all.").arg(esc(w.trimmed()))
                                  : tr("No word “%1”. Did you mean <b>%2</b>? %3")
                                    .arg(esc(w.trimmed()), closest, example(QStringLiteral("help ") + closest));
        }
        QString out = QStringLiteral("<b>%1</b>").arg(esc(e->word));
        if (!e->aliases.isEmpty())
            out += tr(" (also %1)").arg(esc(e->aliases.join(QStringLiteral(", "))));
        out += QStringLiteral("<br><code>%1</code><br>%2").arg(esc(e->syntax), esc(e->what));
        QStringList ex;
        for (const QString &x : e->examples)
            ex << example(x);
        out += tr("<br>Examples: %1").arg(ex.join(QStringLiteral(" · ")));
        if (!e->related.isEmpty())
        {
            QStringList rel;
            for (const QString &r : e->related)
                rel << example(QStringLiteral("help ") + r).replace(QStringLiteral("<code>help "), QStringLiteral("<code>"));
            out += tr("<br>See also: %1").arg(rel.join(QStringLiteral(", ")));
        }
        return out;
    }
    const QList<QPair<QString, QString>> groups = {
        { "navigate", tr("Navigate") }, { "build", tr("Build") }, { "looks", tr("Looks") },
        { "tracking", tr("Tracking") }, { "record", tr("Record and copy") },
        { "reuse", tr("Reuse, detach, convert") }, { "palettes", tr("Palettes") },
        { "timing", tr("Fades and follow") }, { "busking", tr("Hits (busking)") }, { "subcues", tr("Sub-cues") }, { "undo", tr("Undo") },
        { "help", tr("Help") } };
    QString out = tr("Every word (<code>help &lt;word&gt;</code> for one, with examples; Tab completes). Names need "
                     "quotes only when they could be read as more than a name:");
    for (const auto &g : groups)
    {
        out += QStringLiteral("<br><b>%1</b>").arg(g.second);
        for (const Word &e : words())
            if (e.group == g.first)
                out += QStringLiteral("<br>&nbsp;&nbsp;<a href=\"ex:help%20%1\"><code>%1</code></a> — %2")
                       .arg(esc(e.word), esc(e.what.section(QLatin1Char('.'), 0, 0)));
    }
    return out;
}

bool ShowTreeCommand::showTreeOnlyWord(const QString &word)
{
    // What needs a cue, a cue list, a production or the run. `palette`,
    // `set`, the attribute words, `layer`, `undo`, `redo` and `help` are
    // not here: they mean something in Build.
    static const QStringList only {
        "cd", "ls", "pwd", "open", "close", "song", "production", "main", "sub", "inline", "follow", "subgo", "subend", "hold", "link", "loop", "fade", "curve", "delay", "section", "list", "cue", "track", "block", "cueonly", "cue-only",
        "default", "base", "release", "untrack", "update", "skip", "unskip", "mib", "nomib", "allowmib", "textcolour", "textcolor", "include",
        "timeline", "try", "keep",
        "record", "dup", "copy", "replace", "swap", "paste", "cut", "reusable", "use", "unlink", "detach", "convert", "hit", "look",
        "vcpage", "adopt", "wb", "workbench", "numbering", "name", "rename", "function", "fn", "new", "go",
        "add", "remove", "delete", "note", "target", "needswork", "renumber", "move", "timecode", "called" };
    return only.contains(word.toLower()) || isPageWord(word);
}

QStringList ShowTreeCommand::keywords()
{
    // The words a command starts with: the table's (less the attributes
    // and "in", which come after a group), "look" after cue, "block" and
    // the other modes.
    QStringList out;
    for (const Word &w : words())
    {
        if (w.attribute || w.word == QLatin1String("in") || w.word == QLatin1String("delay")
            || w.word == QLatin1String("none"))
            continue;
        out << w.word;
        for (const QString &a : w.aliases)
            if (a != QLatin1String("cue-only") && a != QLatin1String("new") && a != QLatin1String("fn")
                && a != QLatin1String("pal"))
                out << a;
    }
    return out;
}

QStringList ShowTreeCommand::attributeWords()
{
    // What Tab offers; attributeKey() also takes the aliases (color, dim,
    // level, pos, focus, frost, iris, strobe, fx).
    QStringList out;
    for (const Word &w : words())
        if (w.attribute)
            out << w.word;
    return out;
}

/** A level with no word for it: full, out, +10, -10. */
static bool isBareLevel(const QString &word)
{
    static const QRegularExpression level(QStringLiteral("^(full|out|[+-]\\d{1,3}%?)$"), QRegularExpression::CaseInsensitiveOption);
    return level.match(word).hasMatch();
}

bool ShowTreeCommand::isLevelStep(const QString &word)
{
    return isBareLevel(word) && !word.at(0).isLetter();
}

/** A number as typed: seconds, mostly. toDouble() also reads "nan" and "inf",
 *  and a slip of the key makes a time of years, which is no longer a number of
 *  ms: neither is one here. A day is the longest. */
static double typedNumber(const QString &word, bool *ok)
{
    const double v = word.toDouble(ok);
    if (std::isfinite(v) && std::fabs(v) <= 86400.0)
        return v;
    *ok = false;
    return 0.0;
}

/** "3/5", as two times are typed elsewhere: 3 in, 5 out. */
static bool twoTimes(const QString &word, double *in, double *out)
{
    static const QRegularExpression times(QStringLiteral("^(\\d+(?:\\.\\d+)?)/(\\d+(?:\\.\\d+)?)$"));
    const QRegularExpressionMatch m = times.match(word);
    if (!m.hasMatch())
        return false;
    bool ok = false, okToo = false;
    *in = typedNumber(m.captured(1), &ok);
    *out = typedNumber(m.captured(2), &okToo);
    return ok && okToo;
}

/** @a line with the @ of "@50" a word of its own. */
static QString atApart(const QString &line)
{
    static const QRegularExpression at(QStringLiteral("(^|\\s)@(?=[\\d+-])"));
    QString out;
    const QStringList parts = line.split(QLatin1Char('"'));     // every other one is in quotes
    for (int i = 0; i < parts.count(); ++i)
    {
        if (i > 0)
            out += QLatin1Char('"');
        out += i % 2 == 0 ? QString(parts.at(i)).replace(at, QStringLiteral("\\1@ ")) : parts.at(i);
    }
    return out;
}

/** A look's own timing, typed right after it. */
static bool isTimingWord(const QString &word)
{
    const QString w = word.toLower();
    return w == QLatin1String("fade") || w == QLatin1String("delay") || w == QLatin1String("curve");
}

static QString updateTimingText()
{
    return QCoreApplication::translate("ShowTreeCommand", "update changes a value. Its own fade, delay or curve is typed "
                                                          "in the cue that sets it.");
}

static QString buildTimingText(const QString &word)
{
    if (word.compare(QLatin1String("fade"), Qt::CaseInsensitive) == 0)
        return QCoreApplication::translate("ShowTreeCommand", "A fade is a Show Tree cue's setting (an effect fades with "
                                                              "its cue); in Build the effect designer has the effect's own.");
    return QCoreApplication::translate("ShowTreeCommand", "Delays and curves are typed on a Show Tree cue; in Build they "
                                                          "are under Fade Settings in the look's editor.");
}


/** smooth, easein, easeout, straight; with @p look also cue. */
int ShowTreeCommand::curveShape(const QString &word, bool look)
{
    const QString w = word.toLower();
    if (look && w == QLatin1String("cue"))
        return FadeShape::Inherit;
    if (w == QLatin1String("linear"))
        return FadeShape::Linear;
    if (w == QLatin1String("scurve") || w == QLatin1String("s-curve"))
        return FadeShape::SCurve;
    for (int s = FadeShape::Linear; s <= FadeShape::EaseOut; ++s)
        if (w == FadeShape::toString(s).toLower())
            return s;
    return NoCurve;
}

QString ShowTreeCommand::attributeKey(const QString &word)
{
    const QString w = word.toLower();
    if (w == QLatin1String("colour") || w == QLatin1String("color"))
        return KeyColour;
    if (w == QLatin1String("dimmer") || w == QLatin1String("dim") || w == QLatin1String("level")
        || w == QLatin1String("at") || w == QLatin1String("@"))
        return KeyDimmer;
    if (w == QLatin1String("position") || w == QLatin1String("pos") || w == QLatin1String("aim"))
        return KeyPosition;
    if (w == QLatin1String("spread"))
        return KeySpread;
    if (w == QLatin1String("group") || w == QLatin1String("grouping"))
        return KeyGrouping;
    if (w == QLatin1String("cross"))
        return KeyCross;
    if (w == QLatin1String("formation"))
        return KeyFormation;
    if (w == QLatin1String("gobo"))
        return KeyGobo;
    if (w == QLatin1String("zoom"))
        return KeyZoom;
    if (w == QLatin1String("beam") || w == QLatin1String("focus") || w == QLatin1String("frost")
        || w == QLatin1String("iris"))
        return KeyBeam;
    if (w == QLatin1String("shutter") || w == QLatin1String("strobe"))
        return KeyShutter;
    if (w == QLatin1String("effect") || w == QLatin1String("fx"))
        return KeyEffectPrefix;
    if (w == QLatin1String("step"))
        return stepWordKey();
    return QString();
}

/* `step` (Step Between, G2): a word of the looks, not a look's key -- it
   makes an effect look (Palette Steps) and the colours its own. */
const QString &ShowTreeCommand::stepWordKey()
{
    static const QString key = QStringLiteral("Step Between");
    return key;
}

QStringList ShowTreeCommand::groupNames() const
{
    QStringList out;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (!g->name().isEmpty() && !out.contains(g->name(), Qt::CaseInsensitive))
            out << g->name();
    return out;
}

QStringList ShowTreeCommand::setNames() const
{
    QStringList out;
    for (const GroupSet &gs : m_st->groupSets())
        if (gs.stage == 0 && !gs.name.isEmpty() && !out.contains(gs.name, Qt::CaseInsensitive))
            out << gs.name;
    return out;
}

QHash<QString, quint32> ShowTreeCommand::stageGroups() const
{
    QHash<QString, quint32> out;
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return out;
    // Those with lights in them (ShowTreeController::stageLights()), each
    // light looked at once: Tab asks at every key.
    QSet<quint32> lit;
    for (const Fixture *f : m_doc->fixtures())
        if (FixtureRest::behaviour(f) == Fixture::LightBehaviour)
            for (quint32 g = mp->stageGroupOf(f->id()); g != 0 && !lit.contains(g); g = mp->group(g).parentGroupId)
                lit.insert(g);
    for (const MonitorProperties::MonitorGroup &g : mp->groups())
    {
        // Two of one name (a house left and right "Truss"): the first.
        const QString n = g.name.trimmed().toLower();
        if (!n.isEmpty() && lit.contains(g.id) && (!out.contains(n) || out.value(n) > g.id))
            out.insert(n, g.id);
    }
    return out;
}

QStringList ShowTreeCommand::stageGroupNames() const
{
    QStringList out;
    const QHash<QString, quint32> ids = stageGroups();
    for (quint32 id : ids)
        out << m_doc->monitorProperties()->group(id).name.trimmed();
    out.sort(Qt::CaseInsensitive);
    return out;
}

FixtureGroup *ShowTreeCommand::makeGroup(FixtureGroup *grp, const QString &name, const Target &of)
{
    FixtureGroup *made = nullptr;
    if (grp == nullptr)
    {
        made = new FixtureGroup(m_doc);
        made->setName(name);
        if (!m_doc->addFixtureGroup(made))
        {
            delete made;
            return nullptr;
        }
        grp = made;
    }
    grp->setFollows(of.groups);
    const QList<quint32> want = m_st->targetFixtures(of);
    for (quint32 f : grp->fixtureList())
        if (!want.contains(f))
            grp->resignFixture(f);
    for (quint32 f : want)
        if (!grp->fixtureList().contains(f))
            grp->assignFixture(f);
    if (grp->fixtureList().isEmpty())
    {
        if (made != nullptr)
            m_doc->deleteFixtureGroup(made->id());
        return nullptr;
    }
    // A new one runs its effects as its lights stand; laid out by hand since, it keeps that.
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (made != nullptr && mp != nullptr
        && std::any_of(want.begin(), want.end(), [mp](quint32 f) { return mp->containsFixture(f); }))
        made->setPlotView(mp->seenFromFront(want) ? FixtureGroup::PlotFront : FixtureGroup::PlotAbove);
    return grp;
}

QStringList ShowTreeCommand::stageTargetNames() const
{
    QStringList out;
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return out;
    for (const StageTarget *t : mp->stageTargets())
        if (!t->name().isEmpty() && !out.contains(t->name(), Qt::CaseInsensitive))
            out << t->name();
    return out;
}

QStringList ShowTreeCommand::targetNames() const
{
    if (m_targets != nullptr)
        return *m_targets;
    QStringList out;
    QSet<QString> have;
    auto add = [&out, &have](const QString &name) {
        const QString low = name.toLower();
        if (low.isEmpty() || have.contains(low))
            return;
        have.insert(low);
        out << name;
    };
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        add(g->name());
    for (const QString &n : setNames())
        add(n);
    for (const FixtureGroup *g : m_doc->fixtureGroups())
    {
        const QString path = g->path();
        if (g->name().isEmpty() || path.isEmpty())
            continue;
        add((path.endsWith(QLatin1Char('/')) ? path : path + QLatin1Char('/')) + g->name());
    }
    for (const Fixture *f : m_doc->fixtures())
        add(f->name());
    for (const QString &n : stageGroupNames())
        add(n);
    const QHash<QString, quint32> shorts = groupShortNames();
    for (auto it = shorts.constBegin(); it != shorts.constEnd(); ++it)
        if (const FixtureGroup *g = m_doc->fixtureGroup(it.value()))
            add(g->name().section(QStringLiteral(" · "), -1).trimmed());
    return out;
}

QHash<QString, quint32> ShowTreeCommand::groupShortNames() const
{
    QHash<QString, quint32> out;
    QSet<QString> twice;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
    {
        if (!g->name().contains(QStringLiteral(" · ")))
            continue;
        const QString s = g->name().section(QStringLiteral(" · "), -1).trimmed().toLower();
        if (s.isEmpty())
            continue;
        if (out.contains(s))
            twice.insert(s);
        out.insert(s, g->id());
    }
    for (const QString &s : twice)
        out.remove(s);
    if (out.isEmpty())
        return out;
    // Never instead of something that is called that.
    auto taken = [](const QString &n, QHash<QString, quint32> &shorts) { shorts.remove(n.toLower()); };
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        taken(g->name(), out);
    for (const QString &n : setNames())
        taken(n, out);
    for (const QString &n : stageGroupNames())
        taken(n, out);
    for (const Fixture *f : m_doc->fixtures())
        taken(f->name(), out);
    return out;
}

QStringList ShowTreeCommand::colourMacroNames() const
{
    // The slots of every colour ring/macro a Colour look can set (QLCPalette::
    // colourSlotChannels()): its named colours, its chases, "off".
    QStringList out;
    QSet<const QLCChannel *> seen;
    for (const Fixture *f : m_doc->fixtures())
    {
        const QLCFixtureMode *mode = f->fixtureMode();
        if (mode == nullptr)
            continue;
        QList<quint32> chans = QLCPalette::colourSlotChannels(f, -1);
        for (int h = 0; h < f->heads(); ++h)
            chans << QLCPalette::colourSlotChannels(f, h);
        for (quint32 c : chans)
        {
            const QLCChannel *ch = mode->channel(c);
            if (ch == nullptr || seen.contains(ch))
                continue;
            seen.insert(ch);
            for (const QLCCapability *cap : ch->capabilities())
                if (!cap->name().trimmed().isEmpty() && !out.contains(cap->name().trimmed(), Qt::CaseInsensitive))
                    out << cap->name().trimmed();
        }
    }
    return out;
}

quint32 ShowTreeCommand::macroPalette(const QString &slot, QList<quint32> *madeNew)
{
    for (const QLCPalette *p : m_doc->palettes())
        if (p->type() == QLCPalette::Color && !m_st->isInlinePalette(p->id())
            && QLCPalette::sameGoboName(p->colourMacro(), slot))
            return p->id();

    // Its colour, for the fixtures that mix theirs: the slot's own, else its
    // first colour ("Red/Yellow-Chase": red), else white.
    QColor rgb;
    for (const Fixture *f : m_doc->fixtures())
    {
        const QLCFixtureMode *mode = f->fixtureMode();
        for (quint32 c = 0; mode != nullptr && !rgb.isValid() && c < quint32(mode->channels().size()); ++c)
            if (const QLCChannel *ch = mode->channel(c))
                for (const QLCCapability *cap : ch->capabilities())
                    if (QLCPalette::sameGoboName(cap->name(), slot))
                        rgb = QLCPalette::capabilityColour(cap);
        if (rgb.isValid())
            break;
    }
    if (!rgb.isValid())
        rgb = QColor::fromString(slot.section(QRegularExpression(QStringLiteral("[/\\-+ ]")), 0, 0).trimmed().toLower());
    if (!rgb.isValid())
        rgb = QColor(Qt::white);

    const QVariantList v { QLCPalette::colorToString(rgb, QColor(Qt::black)) };
    const quint32 pid = m_st->createNamedPalette(QLCPalette::Color, v);
    QLCPalette *p = m_doc->palette(pid);
    if (p == nullptr)
        return QLCPalette::invalidId();
    p->setColourMacro(slot);
    QString name = slot;
    for (int n = 2; ; ++n)
    {
        bool taken = false;
        for (const QLCPalette *o : m_doc->palettes())
            if (o != p && o->type() == QLCPalette::Color && o->name().compare(name, Qt::CaseInsensitive) == 0)
                taken = true;
        if (!taken)
            break;
        name = QStringLiteral("%1 (%2)").arg(slot).arg(n);
    }
    p->setName(name);
    if (madeNew != nullptr)
        *madeNew << pid;
    return pid;
}

quint32 ShowTreeCommand::gelPalette(const QString &source, QList<quint32> *madeNew)
{
    for (const QLCPalette *p : m_doc->palettes())
        if (p->type() == QLCPalette::Color && !m_st->isInlinePalette(p->id())
            && p->colourSource().compare(source, Qt::CaseInsensitive) == 0)
            return p->id();

    QString label;
    const ColourMatch::XY xy = ColourMatch::parseSource(source, nullptr, &label);
    if (!xy.isValid())
        return QLCPalette::invalidId();
    const QVariantList v { QLCPalette::colorToString(ColourMatch::xyToRgb(xy), QColor(Qt::black)) };
    const quint32 pid = m_st->createNamedPalette(QLCPalette::Color, v);
    QLCPalette *p = m_doc->palette(pid);
    if (p == nullptr)
        return QLCPalette::invalidId();
    p->setColourSource(source);
    QString name = label;
    for (int n = 2; ; ++n)
    {
        bool taken = false;
        for (const QLCPalette *o : m_doc->palettes())
            if (o != p && o->type() == QLCPalette::Color && o->name().compare(name, Qt::CaseInsensitive) == 0)
                taken = true;
        if (!taken)
            break;
        name = QStringLiteral("%1 (%2)").arg(label).arg(n);
    }
    p->setName(name);
    if (madeNew != nullptr)
        *madeNew << pid;
    return pid;
}

QStringList ShowTreeCommand::functionNames() const
{
    // What the Library lists under Functions: never the tree's own.
    QStringList out;
    QSet<QString> have;
    for (const Function *f : m_doc->functions())
    {
        const QString low = f->name().toLower();
        if (low.isEmpty() || have.contains(low) || m_st->isGenerated(f->id()))
            continue;
        have.insert(low);
        out << f->name();
    }
    return out;
}

QStringList ShowTreeCommand::listNames(const Context &context) const
{
    // The selected production's lists first.
    QStringList out;
    for (const Production &p : m_st->productions())
        if (p.id == context.production)
            for (const CueList &l : p.lists)
                if (!l.name.isEmpty() && !out.contains(l.name, Qt::CaseInsensitive))
                    out << l.name;
    for (const Production &p : m_st->productions())
        for (const CueList &l : p.lists)
            if (!l.name.isEmpty() && !out.contains(l.name, Qt::CaseInsensitive))
                out << l.name;
    return out;
}

QStringList ShowTreeCommand::paletteNames(const QString &key) const
{
    // Named palettes only: a one-off value is never in All (D21).
    QStringList out;
    for (const QLCPalette *p : m_doc->palettes())
    {
        if (m_st->isInlinePalette(p->id()) || p->name().isEmpty())
            continue;
        const QString pk = m_st->keyForPalette(p->id());
        if ((key == KeyEffectPrefix ? isEffectKey(pk) : pk == key)
            && !out.contains(p->name(), Qt::CaseInsensitive))
            out << p->name();
    }
    return out;
}

QStringList ShowTreeCommand::reusableNames() const
{
    QStringList out;
    for (const ReusableLayer &r : m_st->reusableLayers())
        if (!r.name.isEmpty() && !out.contains(r.name, Qt::CaseInsensitive))
            out << r.name;
    for (const ReusableCue &r : m_st->reusableCues())
        if (!r.name.isEmpty() && !out.contains(r.name, Qt::CaseInsensitive))
            out << r.name;
    return out;
}

QStringList ShowTreeCommand::allPaletteNames() const
{
    QStringList out;
    const PaletteOps *ops = m_doc->paletteOps();
    for (const QLCPalette *p : m_doc->palettes())
        if (!p->name().isEmpty() && ops->isManaged(p->id()) && !out.contains(p->name(), Qt::CaseInsensitive))
            out << p->name();
    return out;
}

QStringList ShowTreeCommand::paletteFolders() const
{
    return m_doc->paletteOps()->folders();
}

QStringList ShowTreeCommand::lookNames(const Context &context) const
{
    QStringList out;
    const CueList *l = m_st->cueList(m_st->looksSection(productionIn(context)));
    if (l != nullptr)
        for (const Cue &c : l->cues)
            if (!c.name.isEmpty() && !out.contains(c.name, Qt::CaseInsensitive))
                out << c.name;
    return out;
}

/** With no cue list selected, the one a cue number is read in: the
    production's main list (else its first with cues); no production either:
    the list that runs, else the first with cues. */
static quint32 listWithout(const ShowTreeController *st, quint32 production)
{
    auto of = [](const Production &p) {
        quint32 id = invalidId();
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues() && !l.cues.isEmpty() && (id == invalidId() || l.id == p.mainCueList()))
                id = l.id;
        return id;
    };
    if (const Production *p = st->production(production))
        return of(*p);
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues() && st->runningCue(l.id) != invalidId())
                return l.id;
    for (const Production &p : st->productions())
        if (of(p) != invalidId())
            return of(p);
    return invalidId();
}

/* The cue that ends the innermost loop cue @p cueId plays in (itself, when
   it is the last); invalid: it is in none. */
static quint32 loopEndAround(const CueList &list, quint32 cueId)
{
    const int at = list.indexOf(cueId);
    quint32 end = ShowTree::invalidId();
    int span = 0;
    for (int i = at; at >= 0 && i < list.cues.count(); ++i)
    {
        const Cue &c = list.cues.at(i);
        const int from = c.isLoop() ? list.indexOf(c.link) : -1;
        if (from >= 0 && from <= at && (end == ShowTree::invalidId() || i - from < span))
        {
            end = c.id;
            span = i - from;
        }
    }
    return end;
}

/** The cue whose hits a bare "H1" means: the selected cue, a selected hit's,
    else the one on stage; and in @a listId the list a cue number is read in. */
static quint32 hitCueOf(const ShowTreeController *st, const ShowTreeCommand::Context &context, quint32 *listId)
{
    quint32 cue = context.cue;
    *listId = context.list;
    if (st->isLooks(*listId))
        *listId = st->mainList(context.production);
    if (st->cueList(*listId) == nullptr)
        *listId = listWithout(st, context.production);
    if (cue != invalidId() && st->isLook(cue))
    {
        quint32 at = invalidId();
        const HitScope scope = st->hitScope(cue, &at);
        cue = scope == HitScope::Cue ? at : invalidId();
        if (scope == HitScope::List)
            *listId = at;
        else if (const CueList *l = st->listOfCue(cue))
            *listId = l->id;
    }
    if (cue == invalidId())
        cue = st->runningCue(*listId);
    return cue;
}

quint32 ShowTreeCommand::hitCueOf(const Context &context, quint32 *listId) const
{
    return ::hitCueOf(m_st, context, listId);
}

quint32 ShowTreeCommand::hitOfCode(const QString &code, const Context &context, QString *why) const
{
    quint32 listId = invalidId();
    const quint32 cue = hitCueOf(context, &listId);
    // 2.3.H1 in song 1: the H1 of 1.2.3.
    const int h = int(code.lastIndexOf(QLatin1Char('.')));
    const CueList *list = m_st->cueList(listId);
    if (h < 0 || list == nullptr)
        return m_st->hitOfCode(code, listId, cue);
    const QString number = numberHere(code.left(h), *list, context, why);
    return number.isEmpty() ? invalidId() : m_st->hitOfCode(number + code.mid(h), listId, cue);
}

QStringList ShowTreeCommand::copiedLists(const Context &context) const
{
    QStringList out;
    for (const QString &name : listNames(context))
        for (const Production &p : m_st->productions())
            for (const CueList &l : p.lists)
                if (!l.looks && !l.isSubCues() && l.name == name && !out.contains(name))
                    out << name;
    return out;
}

QStringList ShowTreeCommand::hitCodes(const Context &context) const
{
    quint32 listId = invalidId();
    const quint32 here = hitCueOf(context, &listId);
    QStringList out;
    if (here != invalidId())
        for (quint32 h : m_st->hitsAt(HitScope::Cue, here))
            out << m_st->hitNumber(h);
    QStringList all;
    for (quint32 h : m_st->allHits())
    {
        const QString code = m_st->hitCode(h);
        if (!code.isEmpty() && m_st->hitOfCode(code, listId, invalidId()) == h)
            all << code;
    }
    std::sort(all.begin(), all.end(), [](const QString &a, const QString &b) {
        const int ia = int(a.lastIndexOf(QLatin1Char('.'))), ib = int(b.lastIndexOf(QLatin1Char('.')));
        const int c = compareCueNumbers(a.left(ia), b.left(ib));
        return c != 0 ? c < 0 : a.mid(ia + 2).toInt() < b.mid(ib + 2).toInt();
    });
    return out + all;
}

QStringList ShowTreeCommand::lookFolderNames(const Context &context) const
{
    return m_st->lookFolders(m_st->looksSection(context.production));
}

int ShowTreeCommand::paletteTypeWord(const QString &word)
{
    const QString w = word.toLower();
    if (w == QLatin1String("colour") || w == QLatin1String("color"))
        return QLCPalette::Color;
    if (w == QLatin1String("dimmer") || w == QLatin1String("intensity"))
        return QLCPalette::Dimmer;
    if (w == QLatin1String("position") || w == QLatin1String("pantilt"))
        return QLCPalette::PanTilt;
    if (w == QLatin1String("aim"))
        return QLCPalette::Aim;
    if (w == QLatin1String("beam"))
        return QLCPalette::Beam;
    if (w == QLatin1String("gobo"))
        return QLCPalette::Gobo;
    if (w == QLatin1String("zoom"))
        return QLCPalette::Zoom;
    if (w == QLatin1String("shutter"))
        return QLCPalette::Shutter;
    // Not strobe: strobing is an effect (UX-87). A palette kept from an
    // older show is one by its name.
    if (w == QLatin1String("effect"))
        return QLCPalette::Effect;
    if (w == QLatin1String("formation"))
        return QLCPalette::Formation;
    return QLCPalette::Undefined;
}

QStringList ShowTreeCommand::paletteTypeWords()
{
    return { "colour", "dimmer", "position", "aim", "beam", "gobo", "zoom", "shutter", "effect", "formation" };
}

quint32 ShowTreeCommand::productionIn(const Context &context) const
{
    quint32 id = context.production;
    if (m_st->production(id) == nullptr)
        m_st->cueList(listOfNumbers(context), &id);
    return id;
}

quint32 ShowTreeCommand::listOfNumbers(const Context &context) const
{
    quint32 id = invalidId();
    hitCueOf(context, &id);
    return id;
}

QList<ShowTreeCommand::Numbered> ShowTreeCommand::numberedCues(const Context &context) const
{
    QList<Numbered> out;
    const CueList *list = m_st->cueList(listOfNumbers(context));
    const CueList *main = list != nullptr && list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
    if (main == nullptr)
        return out;
    // As cueRange() finds a number: the selected list's cue, the main
    // list's, a sub-cue of another.
    auto numbers = [this](const CueList *l) {
        QStringList of;
        for (int i = 0; i < l->cues.count(); ++i)
            of << m_st->cueNumber(*l, i);
        return of;
    };
    const QStringList mains = numbers(main), subs = list == main ? QStringList() : numbers(list);
    const QSet<QString> first(subs.begin(), subs.end());
    QSet<QString> taken(mains.begin(), mains.end());
    taken += first;
    for (int i = 0; i < mains.count(); ++i)
    {
        if (!first.contains(mains.at(i)))
            out << Numbered { mains.at(i), main, i, i };
        const CueList *under = m_st->cueList(m_st->subCueList(main->cues.at(i).id));
        if (under == nullptr)
            continue;
        const QStringList of = numbers(under);
        for (int k = 0; k < of.count(); ++k)
            if (under == list || !taken.contains(of.at(k)))
            {
                taken.insert(of.at(k));
                out << Numbered { of.at(k), under, k, i };
            }
    }
    return out;
}

QStringList ShowTreeCommand::cueNumbers(const Context &context) const
{
    QStringList out;
    for (const Numbered &n : numberedCues(context))
        out << n.number;
    return out;
}

bool ShowTreeCommand::namesACue(const QString &line, const CueList &list, const Context &context) const
{
    static const QRegularExpression quoted(QStringLiteral("\"[^\"]*\"?"));
    QString bare = line;
    bare = dashAsThru(bare.replace(quoted, QStringLiteral(" "))).replace(QLatin1Char(','), QLatin1Char(' '));
    Context in;
    in.list = list.id;
    const QStringList numbers = cueNumbers(in);
    const QStringList tokens = bare.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::any_of(tokens.begin(), tokens.end(), [&](const QString &t) {
        // One of several, or of another song: a cue, though not which.
        const QString number = isCueCode(t) ? numberHere(t, list, context, nullptr) : QString();
        return isCueCode(t) && (number.isEmpty() || std::any_of(numbers.begin(), numbers.end(), [&number](const QString &n) {
            return answersTo(n, number);
        }));
    });
}

/** Token @a at is the word cue before a number: `move cue 1.0.1 after …`
 *  says what it is. */
static bool saysCue(const QStringList &tokens, int at)
{
    const QString next = tokens.value(at + 1);
    return tokens.at(at).compare(QLatin1String("cue"), Qt::CaseInsensitive) == 0
           && (isCueCode(next) || ShowTreeController::isHitCode(next));
}

QString ShowTreeCommand::cueRange(const QString &verb, const QString &rest, const CueList *list,
                                  const Context &ctx, QList<quint32> *cues) const
{
    // Or by its name, as copy and cd take it: skip Verse.
    const QString numbers = namesAsNumbers(rest, ctx);
    QString spaced = dashAsThru(numbers.isEmpty() ? rest : numbers);
    spaced.replace(QLatin1Char(','), QStringLiteral(" , "));
    const QStringList tokens = spaced.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    // A cue by number: in the selected list, its main list (from a
    // sub-cue), or a sub-cue of it ("4.S2", or "4.2" with no cue 4.2).
    const CueList *main = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
    // From a hit: the cues of the list it is for, before the hits' own places.
    if (list->looks)
        if (const CueList *cues = m_st->cueList(listOfNumbers(ctx)))
            main = cues->isSubCues() ? m_st->listOfCue(cues->subOf) : cues;
    QString unclear;            // a number that could be several cues, or another song's
    auto find = [&](const QString &typed, const CueList **in, quint32 like) -> int {
        if (ShowTreeController::isHitCode(typed))
        {
            const quint32 hit = hitOfCode(typed, ctx, &unclear);    // "1.1.2.H1", "H1"
            *in = hit == invalidId() ? nullptr : m_st->listOfCue(hit);
            return *in == nullptr ? -1 : (*in)->indexOf(hit);
        }
        // In a song: 2.3 is its 1.2.3.
        const QString num = main == nullptr ? typed : numberHere(typed, *main, ctx, &unclear, false, like);
        if (num.isEmpty())
            return -1;
        for (const CueList *l : { list->looks ? main : list, list->looks ? list : main })
        {
            if (l == nullptr)
                continue;
            for (int k = 0; k < l->cues.count(); ++k)
                if (answersTo(m_st->cueNumber(*l, k), num))
                {
                    *in = l;
                    return k;
                }
        }
        if (main != nullptr)
            for (const Production &p : m_st->productions())
                for (const CueList &sl : p.lists)
                    if (sl.isSubCues() && main->indexOf(sl.subOf) >= 0)
                        for (int k = 0; k < sl.cues.count(); ++k)
                            if (answersTo(m_st->cueNumber(sl, k), num))
                            {
                                *in = &sl;
                                return k;
                            }
        return -1;
    };
    auto noCue = [&](const QString &typed) {
        return main == nullptr ? tr("There is no cue %1.").arg(typed)
                               : tr("There is no cue %1 in “%2”.").arg(typed, main->name);
    };
    // copy thru 1.0.4, copy 1.0.2 thru: with cues of the list.
    auto goesBetween = [&](const QString &first) {
        const CueList *by = main == nullptr ? list : main;
        const QString a = !first.isEmpty() || by->cues.isEmpty() ? first : numbersOf(*by, { by->cues.first().id });
        const QString b = by->cues.isEmpty() ? QString() : numbersOf(*by, { by->cues.last().id });
        return tr("thru goes between two cues: %1 %2 thru %3.")
            .arg(verb, a.isEmpty() ? QStringLiteral("1.0.2") : a, b.isEmpty() || b == a ? QStringLiteral("1.0.4") : b);
    };
    for (int t = 0; t < tokens.count(); ++t)
    {
        const QString &tok = tokens.at(t);
        if (tok == QLatin1String(",") || saysCue(tokens, t))
            continue;
        if (tok.compare(QLatin1String("thru"), Qt::CaseInsensitive) == 0)
            return goesBetween(cues->isEmpty() ? QString() : numbersOf(*m_st->listOfCue(cues->last()), { cues->last() }));
        const CueList *in = nullptr;
        const int from = find(tok, &in, invalidId());
        if (from < 0 && !unclear.isEmpty())
            return unclear;
        if (from < 0)
            return ShowTreeController::isHitCode(tok) ? tr("%1: no hit %2").arg(verb, tok.toUpper())
                                                      : noCue(tok);
        int to = from;
        if (t + 1 < tokens.count()
            && tokens.at(t + 1).compare(QLatin1String("thru"), Qt::CaseInsensitive) == 0)
        {
            const CueList *in2 = nullptr;
            if (t + 2 >= tokens.count())
                return goesBetween(tok);
            to = find(tokens.at(t + 2), &in2, in->cues.at(from).id);
            if (to < 0 && !unclear.isEmpty())
                return unclear;
            if (to < 0)
                return noCue(tokens.at(t + 2));
            if (in2 != in)
                return tr("%1 thru %2: both have to be cues of one list, or sub-cues of one cue.").arg(tok, tokens.at(t + 2));
            if (in->looks && !m_st->sameHitPlace(in->cues.at(from).id, in->cues.at(to).id))
                return tr("%1 <hit> thru <hit>: both hits of one cue").arg(verb);
            t += 2;
        }
        for (int k = qMin(from, to); k <= qMax(from, to); ++k)
            // H1 thru H3: the hits of that cue only, whatever is between them in the section.
            if (!cues->contains(in->cues.at(k).id)
                && (!in->looks || m_st->sameHitPlace(in->cues.at(from).id, in->cues.at(k).id)))
                *cues << in->cues.at(k).id;
    }
    if (tokens.isEmpty())
    {
        if (ctx.cue == invalidId() || list->indexOf(ctx.cue) < 0)
            return tr("Select a cue first (or: %1 0.0.3).").arg(verb);
        *cues = selectedCues(ctx);
    }
    return QString();
}

QList<quint32> ShowTreeCommand::selectedCues(const Context &ctx)
{
    if (ctx.cues.contains(ctx.cue))
        return ctx.cues;
    return ctx.cue == invalidId() ? QList<quint32>() : QList<quint32> { ctx.cue };
}

QList<QPair<quint32, quint32>> ShowTreeCommand::selectedLayers(const Context &ctx)
{
    if (!ctx.layers.isEmpty())
        return ctx.layers;
    return ctx.layer == invalidId() ? QList<QPair<quint32, quint32>>()
                                    : QList<QPair<quint32, quint32>> { qMakePair(ctx.cue, ctx.layer) };
}

/****************************************************************************
 * Running a command
 ****************************************************************************/

namespace
{

/** Reads a command word by word; names may hold spaces. */
struct Reader
{
    QString src;
    int i = 0;

    void ws()
    {
        while (i < src.length() && src.at(i) == QLatin1Char(' '))
            ++i;
    }
    bool atEnd()
    {
        ws();
        return i >= src.length();
    }
    QString peek()
    {
        ws();
        int j = i;
        while (j < src.length() && src.at(j) != QLatin1Char(' '))
            ++j;
        return src.mid(i, j - i);
    }
    QString word()
    {
        const QString w = peek();
        i += w.length();
        return w;
    }
    /** A "quoted" string, or a null QString. */
    QString quoted()
    {
        ws();
        if (i >= src.length() || src.at(i) != QLatin1Char('"'))
            return QString();
        const int j = src.indexOf(QLatin1Char('"'), i + 1);
        const QString s = src.mid(i + 1, (j < 0 ? src.length() : j) - i - 1);
        i = j < 0 ? src.length() : j + 1;
        return s.isNull() ? QStringLiteral("") : s;
    }
    /** The longest of @a names the text goes on with (whole words; a '+'
     *  or ',' also ends one), or quoted; empty: none. */
    QString name(const QStringList &names)
    {
        ws();
        if (i < src.length() && src.at(i) == QLatin1Char('"'))
        {
            const int save = i;
            const QString q = quoted();
            for (const QString &n : names)
                if (n.compare(q, Qt::CaseInsensitive) == 0)
                    return n;
            i = save;
            return QString();
        }
        const QString rest = src.mid(i);
        QString best;
        for (const QString &n : names)
        {
            if (n.isEmpty() || !rest.startsWith(n, Qt::CaseInsensitive))
                continue;
            if (rest.length() > n.length() && rest.at(n.length()) != QLatin1Char(' ')
                && rest.at(n.length()) != QLatin1Char('+') && rest.at(n.length()) != QLatin1Char(','))
                continue;
            if (n.length() > best.length())
                best = n;
        }
        i += best.length();
        return best;
    }
    /** A name, quotes optional: quoted, or one of @a known when @a tail (or
     *  nothing) follows it, or the words up to the first place where @a tail
     *  reads all of what is left (else all of them). Null: no name there. */
    QString freeName(const std::function<bool(Reader)> &tail, const QStringList &known = QStringList())
    {
        ws();
        if (i < src.length() && src.at(i) == QLatin1Char('"'))
            return quoted();
        const int start = i;
        if (!known.isEmpty())
        {
            const QString n = name(known);
            if (!n.isEmpty() && (atEnd() || tail(*this)))
                return n;
            i = start;
        }
        while (!atEnd() && !tail(*this))
            word();
        const QString n = src.mid(start, i - start).trimmed();
        return n.isEmpty() ? QString() : n;
    }
    /** All that is left, quotes optional: a name nothing can follow. Null:
     *  nothing, or something after the closing quote (atEnd() is false). */
    QString restName()
    {
        const QString q = quoted();
        if (!q.isNull())
            return atEnd() ? q : QString();
        const QString n = src.mid(i).trimmed();
        i = int(src.length());
        return n.isEmpty() ? QString() : n;
    }
    /** A '+' joining two names into one layer (as a space does). */
    bool plus()
    {
        return symbol(QLatin1Char('+'));
    }
    /** A ',' ending one layer's names: the next name starts another. */
    bool comma()
    {
        return symbol(QLatin1Char(','));
    }
    bool symbol(QChar c)
    {
        ws();
        if (i < src.length() && src.at(i) == c)
        {
            ++i;
            return true;
        }
        return false;
    }
};

/* A gel or temperature at the reader ("L201", "Lee 201", "3200K"), read
   and returned in its canonical form; else empty, with nothing read. */
QString readGelOrKelvin(Reader &r)
{
    // One word ("L201", "R80", "3200K") or two ("Lee 201", "3200 K").
    const int at = r.i;
    const QString first = r.word();
    QString canonical;
    if (ColourMatch::parseSource(first, &canonical).isValid())
        return canonical;
    const QString second = r.word();
    if (!second.isEmpty()
        && ColourMatch::parseSource(first + QLatin1Char(' ') + second, &canonical).isValid())
        return canonical;
    r.i = at;
    return QString();
}

} // namespace

namespace
{
ShowTreeCommand::LevelGate &levelGate()
{
    static ShowTreeCommand::LevelGate gate;
    return gate;
}
}

bool ShowTreeCommand::startsWithTarget(const QString &line) const
{
    Reader r;
    r.src = line.trimmed();
    const QString first = r.peek();
    const QString name = r.name(targetNames());
    // `dim 2` alone is a level, though a group is called "Dim 2".
    return !name.isEmpty() && (!r.atEnd() || name.compare(first, Qt::CaseInsensitive) == 0);
}

void ShowTreeCommand::setLevelGate(const LevelGate &gate)
{
    levelGate() = gate;
}

bool ShowTreeCommand::levelHides(const QString &word)
{
    return levelGate() && !levelGate()(word, nullptr).isEmpty();
}

QString ShowTreeCommand::nameAt(const QString &text, int *at, const QStringList &names)
{
    Reader r;
    r.src = text;
    r.i = *at;
    const QString n = r.name(names);
    if (!n.isEmpty())
        *at = r.i;
    return n;
}

int ShowTreeCommand::typoDistance(const QString &a, const QString &b)
{
    const int n = int(a.length()), m = int(b.length());
    QVector<QVector<int>> d(n + 1, QVector<int>(m + 1));
    for (int i = 0; i <= n; ++i)
        d[i][0] = i;
    for (int j = 0; j <= m; ++j)
        d[0][j] = j;
    for (int i = 1; i <= n; ++i)
        for (int j = 1; j <= m; ++j)
        {
            const int cost = a.at(i - 1) == b.at(j - 1) ? 0 : 1;
            d[i][j] = qMin(qMin(d[i - 1][j] + 1, d[i][j - 1] + 1), d[i - 1][j - 1] + cost);
            if (i > 1 && j > 1 && a.at(i - 1) == b.at(j - 2) && a.at(i - 2) == b.at(j - 1))
                d[i][j] = qMin(d[i][j], d[i - 2][j - 2] + 1);
        }
    return d[n][m];
}

// Is what is left of @a t a folder and nothing else: in quotes, one of
// @a known, or one word? (After a name without quotes: more words than that
// could be the name going on, "Cut in the dark".)
static bool plainFolder(Reader t, const QStringList &known)
{
    if (t.atEnd())
        return false;
    if (!t.quoted().isNull())
        return t.atEnd();
    const int start = t.i;
    if (!t.name(known).isEmpty() && t.atEnd())
        return true;
    t.i = start;
    t.word();
    return t.atEnd();
}

/* Names need no quotes where what is typed can only be the name. These say
   where it could be something else, and how to type it. */

QString ShowTreeCommand::quoteHint(const QString &before, const QString &name)
{
    QString bare = name;
    bare.remove(QLatin1Char('"'));
    return tr("“%1” could be more than a name. If it is the name, put it in quotes: %2")
        .arg(name, QStringLiteral("%1 \"%2\"").arg(before.trimmed(), bare.simplified()));
}

int ShowTreeCommand::lookAt(const QString &text) const
{
    Reader r;
    r.src = text;
    static const QRegularExpression level(QStringLiteral("^\\d{1,3}%?$"));
    while (!r.atEnd())
    {
        const int at = r.i;
        const QString kw = r.word();
        const QString key = attributeKey(kw);
        if (key.isEmpty() || r.atEnd() || (at > 0 && kw.compare(QLatin1String("at"), Qt::CaseInsensitive) == 0))
            continue;                               // "Meet at 8" is a name
        const QString next = r.peek().toLower();
        if (next == QLatin1String("none") || next == QLatin1String("off") || next == QLatin1String("clear")
            || next.startsWith(QLatin1Char('#')) || next.startsWith(QLatin1Char('"')))
            return at;
        if (isLineParamKey(key))
        {
            if (!ShowTreeController::lineParamValue(key, next).isEmpty())
                return at;
            continue;
        }
        if (key == KeyDimmer && level.match(next).hasMatch())
            return at;
        Reader value = r;
        QStringList values = paletteNames(key);
        if (key == KeyColour)
            values += colourMacroNames();
        else if (key == KeyPosition)
            values += stageTargetNames();
        if (!value.name(values).isEmpty())
            return at;
    }
    return -1;
}

bool ShowTreeCommand::readsAsLook(const QString &name) const
{
    if (lookAt(name) >= 0)
        return true;
    // `cue 3 Towers blue`, `cue 3 Towers 45`: lights, then a palette or a level.
    Reader r;
    r.src = name;
    const QStringList lights = targetNames();
    bool any = false;
    while (!r.name(lights).isEmpty())
        any = true;
    static const QRegularExpression level(QStringLiteral("^(\\d{1,3}%?|at|@)$"), QRegularExpression::CaseInsensitiveOption);
    return any && !r.atEnd() && (level.match(r.peek()).hasMatch() || !r.name(allPaletteNames()).isEmpty());
}

bool ShowTreeCommand::readsAsCommand(const QString &name) const
{
    // `cue 2 dup`, `cue 2 fade 3`, `cue 2 colour Blue`, `cue 2 lyer Cyc`,
    // `cue 2 blok`: another command's words, or a slip of one.
    if (name.contains(QLatin1Char('"')) || name.startsWith(QLatin1Char('+')) || name.startsWith(QLatin1Char(','))
        || readsAsLook(name))
        return true;
    const QString first = name.section(QLatin1Char(' '), 0, 0).toLower();
    const QString rest = name.section(QLatin1Char(' '), 1).trimmed();
    if (rest.isEmpty())
    {
        if (word(first) != nullptr)
            return true;
        for (const char *mode : { "track", "block", "cueonly", "default" })
            if (first.length() >= 4 && typoDistance(first, QString::fromLatin1(mode)) <= 1)
                return true;
        return false;
    }
    // 2, 1.0.5, 1.1.1.S1, and two times: 3/5.
    static const QRegularExpression number(QStringLiteral("^(?:%1|\\d+(?:[./]\\d+)*)$").arg(cueCodePattern()));
    if (QStringList({ "fade", "curve", "delay", "hold", "follow", "link", "loop", "skip", "unskip", "include", "thru" }).contains(first)
        && number.match(rest.section(QLatin1Char(' '), -1)).hasMatch())
        return true;
    if (typoDistance(first, QStringLiteral("layer")) <= 1)
    {
        Reader r;
        r.src = rest;
        return !r.name(targetNames()).isEmpty();
    }
    return false;
}

/** Where @a word stands on its own in @a text, outside quotes. */
QList<int> ShowTreeCommand::wordPlaces(const QString &text, const QString &word)
{
    QList<int> out;
    bool quoted = false;
    for (int i = 0; i < text.length(); ++i)
    {
        if (text.at(i) == QLatin1Char('"'))
            quoted = !quoted;
        else if (!quoted && (i == 0 || text.at(i - 1) == QLatin1Char(' '))
                 && text.mid(i, word.length()).compare(word, Qt::CaseInsensitive) == 0
                 && (i + word.length() == text.length() || text.at(i + word.length()) == QLatin1Char(' ')))
            out << i;
    }
    return out;
}

/** The last word of @a text taken off it when it is @a word. */
bool ShowTreeCommand::takeLast(QString *text, const QString &word)
{
    const QList<int> at = wordPlaces(*text, word);
    if (at.isEmpty() || at.last() + word.length() != text->length())
        return false;
    *text = text->left(at.last()).trimmed();
    return true;
}

/** @a text without the quotes around all of it. */
static QString bareName(const QString &text)
{
    const QString t = text.trimmed();
    if (t.length() >= 2 && t.startsWith(QLatin1Char('"')) && t.indexOf(QLatin1Char('"'), 1) == t.length() - 1)
        return t.mid(1, t.length() - 2).trimmed();
    return t;
}

bool ShowTreeCommand::readsAsCues(const QString &text)
{
    QString spaced = dashAsThru(text);
    spaced.replace(QLatin1Char(','), QLatin1Char(' '));
    const QStringList tokens = spaced.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (int i = 0; i < tokens.count(); ++i)
        if (!isCueCode(tokens.at(i)) && !ShowTreeController::isHitCode(tokens.at(i))
            && tokens.at(i).compare(QLatin1String("thru"), Qt::CaseInsensitive) != 0 && !saysCue(tokens, i))
            return false;
    return !tokens.isEmpty();
}

ShowTreeCommand::Result ShowTreeCommand::run(const QString &line, const Context &context)
{
    m_namedCues.clear();
    // The answer to the line before, which asked before replacing something,
    // or before other cues get another number: y does that line, as it was
    // typed; n leaves it, or does it with point numbers where the question
    // says so; any other line leaves it.
    if (isAsking() && context.build == nullptr)
    {
        const Asked was = m_asked;
        const QString word = line.trimmed().toLower();
        m_asked = Asked();
        int choice = 0;
        for (int i = 0; i < was.choices.count(); ++i)
            if (word == QString::number(i + 1) || word == was.choices.at(i).toLower())
                choice = i + 1;
        if (choice > 0)
        {
            m_choice = choice;
            Result res = run(was.line, was.context);
            m_choice = 0;
            res.answer = true;
            return res;
        }
        const bool yes = word == QLatin1String("y") || word == QLatin1String("yes");
        if (yes && !was.choices.isEmpty())
        {
            // Which one? isn't yes or no.
            m_asked = was;
            Result res;
            res.context = context;
            res.message = res.question = was.question;
            res.choices = was.choices;
            res.keepSelection = res.answer = true;
            return res;
        }
        if (yes || word == QLatin1String("n") || word == QLatin1String("no"))
        {
            Result res;
            if (!yes && was.either)
                res = run(was.line + QStringLiteral(" points"), was.context);
            else if (yes)
            {
                // Something else there by now: asked again, as it is now.
                m_answered = was.question;
                res = run(was.line, was.context);
                m_answered.clear();
            }
            else
                res = leaveIt(context);
            res.answer = true;
            return res;
        }
    }

    // Another system's word: ours, to run with Enter.
    if (Result other; context.build == nullptr && otherWord(line, context, &other))
        return other;

    // The numbers in it are read where it was typed, whatever it selects on
    // its way.
    Context here = inNumbers(line, context);
    here.typedIn = dirOf(context);
    here.hasTypedIn = true;
    Result res;
    {
        // In Operate the first line that changes a cue asks, once. A yes to
        // the question of its own that a line had counts too.
        if (m_answered == editQuestion() && !m_answered.isEmpty())
            m_st->allowOperateEdits();
        const ShowTreeController::TypedEdits typed(m_st);
        res = runParsed(line, here);
        if (typed.refused() && res.question.isEmpty())
        {
            res = Result();
            res.question = res.message = editQuestion();
            res.keepSelection = true;
            res.context = context;
        }
    }
    res.context.typedIn = Dir();
    res.context.hasTypedIn = false;
    if (res.context.cue != context.cue && res.context.cue != invalidId())
        res.context.section.clear();
    if (res.context.production != invalidId())
        res.context.top = false;
    if (res.ok)
        return res;
    if (!res.question.isEmpty())
    {
        m_asked.line = line;
        m_asked.context = context;
        m_asked.question = res.question;
        m_asked.either = res.either;
        m_asked.choices = res.choices;
        return res;
    }
    // Which failures are the grammar's ("Don't know “x”", "Expected an
    // attribute…", "Unknown word…") and which are the show's (no such cue).
    auto lead = [](const QString &format) { return format.left(format.indexOf(QLatin1String("%1"))); };
    for (const QString &prefix : { lead(tr("Don't know “%1”.")), lead(tr("Unknown word “%1” (track, block, cueonly, default, base)")),
                                   QStringLiteral("Expected an attribute") })
        if (!prefix.isEmpty() && res.message.startsWith(prefix))
            res.unparsed = true;
    return res;
}

ShowTreeCommand::Result ShowTreeCommand::leaveIt(const Context &context)
{
    m_asked = Asked();
    Result res;
    res.ok = true;
    res.answer = true;
    res.keepSelection = true;
    res.context = context;
    res.message = tr("Left as it was: nothing changed.");
    return res;
}

ShowTreeCommand::Context ShowTreeCommand::inNumbers(const QString &line, const Context &context) const
{
    // copy cue 1.0.1 to 1.0.5, with nothing selected: the numbers say where.
    const CueList *here = m_st->cueList(context.list);
    if (context.build != nullptr || (here != nullptr && !here->looks))
        return context;
    const QStringList words = line.toLower().simplified().split(QLatin1Char(' '));
    const QString first = words.first(), second = words.value(1);
    // renumber level from 10 step 5: the whole list, of the one selected.
    if (first == QLatin1String("renumber") && (second == QLatin1String("song") || second == QLatin1String("level")))
        return context;
    // Those that take a name, or a number that isn't a cue's; a hit
    // selected stays where it is but for the cue it says.
    static const QStringList names { "list", "production", "section", "song", "main", "hit", "look", "name", "rename", "set",
                                     "palette", "pal", "numbering", "help" };
    if (here == nullptr ? names.contains(first) : first != QLatin1String("cue"))
        return context;
    quint32 production = invalidId();
    const CueList *in = m_st->cueList(listOfNumbers(context), &production);
    if (in == nullptr || !namesACue(line, *in, context))
        return context;
    Context out = context;
    out.list = in->id;
    out.production = production;
    return out;
}

bool ShowTreeCommand::isClear(const QString &line)
{
    const QString word = line.trimmed();
    return word.compare(QLatin1String("clear"), Qt::CaseInsensitive) == 0
           || word.compare(QLatin1String("cls"), Qt::CaseInsensitive) == 0;
}

ShowTreeCommand::Result ShowTreeCommand::runParsed(const QString &line, const Context &context)
{
    Result res;
    res.context = context;
    Reader r;
    r.src = atApart(line.trimmed());
    if (r.src.isEmpty())
    {
        res.message = tr("Type a command; Tab completes names.");
        return res;
    }

    // "hit" is the busking word now (Q77); "look" still works.
    const QString w0 = r.peek().toLower() == QLatin1String("hit") ? QStringLiteral("look") : r.peek().toLower();
    if (w0 == QLatin1String("help") || w0 == QLatin1String("?"))
    {
        // The language, from the table the parser's words come from.
        r.word();
        const QString what = r.src.mid(r.i).trimmed();
        res.ok = true;
        res.help = helpText(what);
        res.message = what.isEmpty() ? tr("help: every word (Esc closes)") : tr("help %1").arg(what);
        return res;
    }
    if (isClear(line))
    {
        // The view empties what it shows; here there is nothing to do.
        res.ok = res.keepSelection = true;
        return res;
    }
    // cd, ls, pwd, open, close: where the line is. `..` and `/Fall` are a
    // cd's too, `.` is an open's.
    if (context.build == nullptr && runPath(line, context, &res))
        return res;
    if (levelGate())
    {
        // A word the show's level hides answers with the level's words,
        // never "don't know" and never silence (WORKSPACE_LEVELS.md §4).
        QString sentence;
        const QString key = levelGate()(w0, &sentence);
        if (!key.isEmpty())
        {
            res.message = sentence;
            res.levelKey = key;
            return res;
        }
    }
    if (w0 == QLatin1String("undo") || w0 == QLatin1String("redo"))
    {
        // One history: the tree's steps and the palettes' (P-D14).
        const bool undo = w0 == QLatin1String("undo");
        r.word();
        bool number = true;
        const int steps = r.atEnd() ? 1 : r.word().toInt(&number);
        if (!number || steps < 1 || !r.atEnd())
        {
            res.message = undo ? tr("undo, or undo 3 for the last three changes") : tr("redo, or redo 3 for three changes");
            return res;
        }
        QStringList what;
        while (what.count() < steps)
        {
            const QString step = undo ? m_st->sharedUndoText() : m_st->sharedRedoText();
            if (!(undo ? m_st->undoShared() : m_st->redoShared()))
                break;
            what << step;
        }
        res.ok = !what.isEmpty();
        if (!res.ok)
            res.message = undo ? tr("Nothing to undo") : tr("Nothing to redo");
        else if (steps == 1)
            res.message = (undo ? tr("Undid: %1") : tr("Redid: %1")).arg(what.first());
        else
        {
            const QString said = what.count() > 4 ? QStringList(what.mid(0, 3)).join(QStringLiteral(", ")) + QStringLiteral("…")
                                                  : what.join(QStringLiteral(", "));
            res.message = (undo ? tr("Undid %1 changes: %2") : tr("Redid %1 changes: %2")).arg(what.count()).arg(said);
            if (what.count() < steps)
                res.message += undo ? tr(". There is nothing more to undo.") : tr(". There is nothing more to redo.");
        }
        return res;
    }

    if (runTry(line, context, &res))
        return res;

    // W6: Build's command bar. The words that act on a cue, a list or the
    // run are the Show Tree's: said so, nothing changed.
    const bool buildMode = context.build != nullptr;
    if (buildMode && showTreeOnlyWord(w0))
    {
        res.message = tr("“%1” is Show Tree only: the Build tab edits the scene loaded in the Workbench. "
                         "Type help for the words that work here.").arg(r.peek());
        return res;
    }

    if (w0 == QLatin1String("wb") || w0 == QLatin1String("workbench"))
    {
        // W3: the view docks the Workbench; here only which cue.
        r.word();
        const QString number = r.src.mid(r.i).trimmed();
        if (!number.isEmpty())
        {
            const CueList *l = m_st->cueList(context.list);
            QList<quint32> cues;
            const QString why = l == nullptr ? tr("Select a cue list first.") : cueRange(w0, number, l, context, &cues);
            if (!why.isEmpty())
            {
                res.message = why;
                return res;
            }
            res.context.cue = cues.first();
            res.context.cues.clear();
            res.context.list = m_st->listOfCue(cues.first())->id;
            res.context.layer = invalidId();
        }
        if (m_st->cue(res.context.cue) == nullptr)
        {
            res.message = tr("Select a cue first (or: wb 1.0.1).");
            return res;
        }
        res.ok = true;
        res.openWorkbench = true;
        res.keepSelection = true;
        res.layer = res.context.layer;
        res.message = tr("In the Workbench: ↩ Show Tree comes back");
        return res;
    }
    if (w0 == QLatin1String("palette") || w0 == QLatin1String("pal"))
        return runPalette(r.src, context);
    if (w0 == QLatin1String("replay"))
    {
        // Nothing is changed: the selected cue, layer or hit plays again.
        r.word();
        if (!r.atEnd())
            res.message = tr("replay -- then nothing more");
        else if (m_st->cue(context.cue) == nullptr)
            res.message = tr("Select a cue first.");
        else if (m_replayer)
            res.message = m_replayer(context.layer != invalidId());
        else if (!m_st->replay(context.cue, context.layer, &res.message) && res.message.isEmpty())
            res.message = tr("There is nothing to replay.");
        res.ok = res.message.isEmpty();
        if (res.ok)
            res.message = tr("✓ replay");
        res.keepSelection = true;
        return res;
    }
    if (w0 == QLatin1String("deselect") || w0 == QLatin1String("unpick"))
    {
        // The lights picked on the plot or in a rig view, let go by the view.
        r.word();
        if (buildMode)
            res.message = tr("“%1” is Show Tree only: it lets go of the lights picked.").arg(w0);
        else if (!r.atEnd())
            res.message = tr("%1 -- then nothing more").arg(w0);
        else if (context.lights.isEmpty())
            res.message = tr("No lights are picked on the plot or in the Rig Overview.");
        else
        {
            res.ok = res.letGo = true;
            res.message = tr("✓ let go of %1").arg(SelectionShape::resolve(m_doc, context.lights).words(m_doc));
        }
        res.keepSelection = true;
        return res;
    }
    // cue 1.0.5 thru 1.0.8 …: the words after it, in each of those cues.
    if (!buildMode && runOnCues(r.src, context, &res))
        return res;
    // cue 1.0.5 fade 3, cue Verse fade 3: that one cue.
    if (!buildMode && runOnCue(r.src, context, &res))
        return res;
    {
        // A cue's hit by its number: 1.1.2.H1, hit H1, cue 1.1.2.H1 rename "Ahhh".
        Reader t = r;
        if (w0 == QLatin1String("look") || w0 == QLatin1String("cue"))
            t.word();
        const QString code = t.word();
        if (!buildMode && ShowTreeController::isHitCode(code))
        {
            const quint32 hit = hitOfCode(code, context, &res.message);
            if (!res.message.isEmpty())
                return res;
            // No such number, but a hit of that very name (hit h1): that one.
            if (hit != invalidId() || w0 != QLatin1String("look")
                || !lookNames(context).contains(code, Qt::CaseInsensitive))
                return runHitCode(t.src.mid(t.i).trimmed(), code, hit, context);
        }
    }
    if (w0 == QLatin1String("look") || w0 == QLatin1String("vcpage") || w0 == QLatin1String("adopt"))
        return runLook(r.src, context);

    Context ctx = context;
    QString error;

    // In Operate these ask first (askFirst()); `anyway` at the end: no asking.
    bool unasked = false;
    if (QStringList({ "delete", "main", "detach", "starthere", "renumber" }).contains(w0))
        unasked = takeLast(&r.src, QStringLiteral("anyway"));
    else if (w0 == QLatin1String("production"))
        for (const char *last : { " current anyway", " none anyway" })
            if (r.src.endsWith(QLatin1String(last), Qt::CaseInsensitive))
                unasked = takeLast(&r.src, QStringLiteral("anyway"));
    auto asked = [&](const QString &question) {
        if (!askFirst(question, unasked, &res))
            return false;
        if (!buildMode)
            m_st->endBatch(false);
        return true;
    };

    if (w0 == QLatin1String("record"))
    {
        // One edit of its own (Record is one undo step); what it records is
        // said, or the setting / a dialog picks when the choices differ.
        r.word();
        const QString what = r.word();
        const CueList *l = m_st->cueList(ctx.list);
        if (const int n = int(selectedCues(ctx).count()); n > 1)
        {
            res.message = oneAtATimeText(w0, n);
            return res;
        }
        if (l == nullptr || l->indexOf(ctx.cue) < 0)
        {
            res.message = tr("Select a cue first (or: cue 1.0.0 \"name\").");
            return res;
        }
        using RS = ShowTreeController::RecordSource;
        RS src = RS::Selected;
        if (!what.isEmpty())
        {
            if (!ShowTreeController::stringToRecordSource(what, &src) || !r.atEnd())
            {
                res.message = tr("record · record selected · record running · record lit");
                return res;
            }
            if (src != RS::Selected && !m_st->canRecord(ctx.cue, src))
            {
                res.message = src == RS::Running ? tr("Nothing of this cue list is running.")
                                                 : tr("Nothing is lit.");
                return res;
            }
        }
        else
        {
            const QList<RS> choices = m_st->recordChoices(ctx.cue);
            if (choices.count() == 1)
                src = choices.first();
            else if (choices.count() > 1 && m_recordChooser)
            {
                if (!m_recordChooser(ctx.cue, choices, &src))
                {
                    res.message = tr("Not recorded.");
                    return res;
                }
            }
            else if (choices.count() > 1)
                src = choices.first();
        }
        const quint32 id = m_st->recordCue(ctx.cue, src);
        if (id == invalidId())
        {
            res.message = tr("Couldn't record.");
            return res;
        }
        ctx.cue = id;
        res.ok = true;
        res.message = QStringLiteral("✓ record %1").arg(ShowTreeController::recordSourceToString(src));
        res.context = ctx;
        return res;
    }

    // Values typed as a level or a hex: the palettes they came to (reused
    // or new), to say so.
    QList<quint32> valuePalettes, madeNew;
    /* A value this line already typed: the palette it came to, reused, not
       made again ("Steps, StepTops colour #ff6600" sets it on each layer in
       turn, and findPalette() does not see one made inside this batch). */
    QHash<QString, quint32> typedHere;
    if (!buildMode)
        m_st->beginBatch(r.src);
    QString buildError;
    quint32 groupMade = FixtureGroup::invalidId();      // by `set`, one undo step with the line
    QByteArray groupBefore;
    QString bothKinds;      // a typed name a Fixture Group and a Stage Group both have

    // [<name>] rename <new name>, at the reader: the words after `section`
    // or `list`. False: not that form (the reader is where it was).
    auto renameForm = [&r](QString *from, QString *to) -> bool {
        const int save = r.i;
        const QString q = r.quoted();
        *from = q;
        if (q.isNull())
        {
            static const QRegularExpression renameWord(QStringLiteral("(^|\\s)rename(\\s|$)"),
                                                       QRegularExpression::CaseInsensitiveOption);
            const QString rest = r.src.mid(r.i);
            const QRegularExpressionMatch m = renameWord.match(rest);
            if (!m.hasMatch())
                return false;
            const QString before = rest.left(m.capturedStart()).trimmed();
            if (!before.isEmpty())
                *from = before;
            r.i += int(m.capturedEnd());
        }
        else if (r.peek().toLower() == QLatin1String("rename"))
            r.word();
        else
        {
            r.i = save;
            return false;
        }
        *to = r.restName();
        return true;
    };
    // The song (section) called @a name, or (null) the one selected, renamed.
    auto renameSection = [&](const QString &name, const QString &to) -> QString {
        const CueList *l = m_st->cueList(ctx.list);
        if (l != nullptr && l->isSubCues())
            l = m_st->listOfCue(l->subOf);
        if (l == nullptr)
            return tr("Select a cue list first (or: list \"name\").");
        const quint32 listId = l->id;
        const QList<Section> hits = songsCalled(listId, name, ctx);
        if (hits.isEmpty())
            return name.isNull() ? tr("Select a song or a cue in it first (or: section \"Old\" rename \"New\").")
                                 : tr("No song “%1” in this list.").arg(name);
        if (hits.count() > 1)
            return tr("%1 songs are called “%2”: select one, then section rename \"New\".")
                .arg(hits.count()).arg(name);
        const QString was = ShowTree::sectionTitle(hits.first());
        if (hits.first().name == to.trimmed())
            return tr("It is called that already.");
        if (!m_st->setSectionName(listId, hits.first(), to))
            return tr("Couldn't rename “%1”.").arg(was);
        res.message = to.trimmed().isEmpty() ? tr("“%1” has no name now").arg(was)
                                             : tr("“%1” is “%2”").arg(was, to.trimmed());
        res.keepSelection = true;
        return QString();
    };
    auto renameList = [&](quint32 id, const QString &to) -> QString {
        const CueList *l = m_st->cueList(id);
        if (l != nullptr && l->isSubCues())
            l = m_st->listOfCue(l->subOf);
        if (l == nullptr || l->looks)
            return tr("Select a cue list first (or: list \"Old\" rename \"New\").");
        const QString was = l->name;
        if (to.trimmed().isEmpty())
            return tr("A cue list needs a name: list rename \"New\".");
        if (was == to.trimmed())
            return tr("It is called that already.");
        if (!m_st->renameNode(l->id, to.trimmed()))
            return tr("Couldn't rename “%1”.").arg(was);
        res.message = tr("“%1” is “%2”").arg(was, to.trimmed());
        res.keepSelection = true;
        return QString();
    };

    // The words after a cue's name: its modes, to the end of the line.
    auto modesOnly = [](Reader t) {
        while (!t.atEnd())
            if (!QStringList({ "track", "block", "cueonly", "cue-only", "default", "base" }).contains(t.word().toLower()))
                return false;
        return true;
    };
    // A name without quotes that could be more than one: nothing done.
    auto clash = [&](const QString &before, const QString &name) {
        if (!buildMode)
            m_st->endBatch(false);
        res.message = quoteHint(before, name);
        res.needsQuotes = true;
        return res;
    };

    // The selected cue's mode words, after "cue …" or on their own.
    auto modeWords = [&]() -> QString {
        while (!r.atEnd())
        {
            const QString w = r.peek().toLower();
            if (w == QLatin1String("track") || w == QLatin1String("block")
                || w == QLatin1String("cueonly") || w == QLatin1String("cue-only")
                || w == QLatin1String("default"))
            {
                r.word();
                const CueMode mode = w == QLatin1String("track") ? CueMode::Track
                                     : w == QLatin1String("block") ? CueMode::Block
                                     : w == QLatin1String("default") ? CueMode::ListDefault
                                     : CueMode::CueOnly;
                m_st->setCueMode(ctx.cue, mode);
            }
            else if (w == QLatin1String("base"))
            {
                r.word();
                m_st->setBaseCue(ctx.list, ctx.cue);
            }
            else
            {
                return tr("Unknown word “%1” (track, block, cueonly, default, base)").arg(w);
            }
        }
        return QString();
    };

    // Groups named one after another (or joined with '+') make ONE layer,
    // as a drop of several does; a ',' starts another layer, as an ⌥-drop
    // makes one per group.
    auto targets = [&]() {
        QList<Target> out;
        QStringList names = targetNames();
        const QHash<QString, quint32> stages = stageGroups();
        // "stage Fountain SR", "fixture Fountain SR": which of the two is meant.
        const QString stageWord = QStringLiteral("stage "), fixtureWord = QStringLiteral("fixture ");
        for (const QString &n : stageGroupNames())
            names << stageWord + n;
        for (const FixtureGroup *g : m_doc->fixtureGroups())
            if (stages.contains(g->name().trimmed().toLower()))
                names << fixtureWord + g->name();
        // A named layer of the selected cue, by its name: its groups.
        QHash<QString, Target> layerNames;
        if (const Cue *c = m_st->cue(ctx.cue))
            for (const Layer &l : c->layers)
                if (!l.name.isEmpty() && !l.target.isOpaque() && !names.contains(l.name, Qt::CaseInsensitive))
                {
                    names << l.name;
                    layerNames.insert(l.name.toLower(), l.target);
                }
        Target t;
        auto addStage = [&](quint32 stageGroup) {
            if (buildMode)
            {
                // A scene lists its lights: those the Stage Group has now.
                for (quint32 f : m_st->stageLights(stageGroup))
                    if (!t.fixtures.contains(f))
                        t.fixtures << f;
                return;
            }
            const quint32 pick = m_st->pickStageGroup(stageGroup);
            if (pick != invalidId() && !t.sets.contains(pick))
                t.sets << pick;
        };
        const QStringList plain = targetNames();
        auto addName = [&](QString n) {
            bool kindSaid = false;
            if (!plain.contains(n, Qt::CaseInsensitive))
            {
                if (n.startsWith(stageWord, Qt::CaseInsensitive)
                    && stages.contains(n.mid(stageWord.length()).toLower()))
                {
                    addStage(stages.value(n.mid(stageWord.length()).toLower()));
                    return;
                }
                if (n.startsWith(fixtureWord, Qt::CaseInsensitive))
                {
                    n = n.mid(fixtureWord.length());
                    kindSaid = true;
                }
            }
            if (layerNames.contains(n.toLower()))
            {
                const Target lt = layerNames.value(n.toLower());
                for (quint32 g : lt.groups)
                    if (!t.groups.contains(g))
                        t.groups << g;
                for (quint32 f : lt.fixtures)
                    if (!t.fixtures.contains(f))
                        t.fixtures << f;
                for (quint32 set : lt.sets)
                    if (!t.sets.contains(set))
                        t.sets << set;
                return;
            }
            // The first group of that name (by id, as Doc lists them), then
            // one by its folder path, then a fixture.
            for (const FixtureGroup *g : m_doc->fixtureGroups())
                if (g->name().compare(n, Qt::CaseInsensitive) == 0)
                {
                    // Both kinds have it: asked, unless they are the same lights.
                    if (!kindSaid && stages.contains(n.trimmed().toLower()))
                    {
                        const QList<quint32> theirs = m_st->stageLights(stages.value(n.trimmed().toLower()));
                        const QList<quint32> ours = g->fixtureList();
                        if (QSet<quint32>(theirs.begin(), theirs.end()) != QSet<quint32>(ours.begin(), ours.end()))
                            bothKinds = g->name();
                    }
                    if (!t.groups.contains(g->id()))
                        t.groups << g->id();
                    return;
                }
            for (const FixtureGroup *g : m_doc->fixtureGroups())
            {
                QString full = g->path();
                if (full.isEmpty())
                    continue;
                if (!full.endsWith(QLatin1Char('/')))
                    full += QLatin1Char('/');
                if ((full + g->name()).compare(n, Qt::CaseInsensitive) == 0)
                {
                    if (!t.groups.contains(g->id()))
                        t.groups << g->id();
                    return;
                }
            }
            for (const GroupSet &gs : m_st->groupSets())
                if (gs.stage == 0 && gs.name.compare(n, Qt::CaseInsensitive) == 0)
                {
                    if (!t.sets.contains(gs.id))
                        t.sets << gs.id;
                    return;
                }
            if (stages.contains(n.toLower()))
            {
                addStage(stages.value(n.toLower()));
                return;
            }
            for (const Fixture *f : m_doc->fixtures())
                if (f->name().compare(n, Qt::CaseInsensitive) == 0)
                {
                    if (!t.fixtures.contains(f->id()))
                        t.fixtures << f->id();
                    return;
                }
            // "Ring" for the one "Mover · Ring" (groupShortNames()).
            const quint32 sg = groupShortNames().value(n.toLower(), FixtureGroup::invalidId());
            if (sg != FixtureGroup::invalidId() && !t.groups.contains(sg))
                t.groups << sg;
        };
        for (;;)
        {
            const int save = r.i;
            const bool comma = r.comma();
            if (comma && !t.isEmpty())
            {
                out << t;
                t = Target();
            }
            if (!comma)
                r.plus();
            QString n = r.name(names);
            if (n.isEmpty())
            {
                // stage "Fountain SR"
                const QString which = r.word().toLower() + QLatin1Char(' ');
                if (which == stageWord || which == fixtureWord)
                    if (const QString q = r.quoted(); !q.isNull() && names.contains(which + q, Qt::CaseInsensitive))
                        n = which + q;
            }
            if (n.isEmpty())
            {
                r.i = save;
                break;
            }
            addName(n);
        }
        if (!t.isEmpty())
            out << t;
        return out;
    };

    // The selected cue's own layer on @a t: there, or made (a carried-in
    // one is brought into the cue).
    auto layerOn = [&](const Target &t) -> quint32 {
        if (buildMode)
        {
            // Build: no layer made; the target is the scene's to take.
            if (!context.build->targets.contains(t))
                context.build->targets << t;
            return 0;
        }
        if (const Cue *c = m_st->cue(ctx.cue))
            for (const Layer &l : c->layers)
                if (l.target == t)
                    return l.id;
        return m_st->addLayer(ctx.cue, t);
    };

    // A typed level's palette: the one that plays exactly that, else a new
    // named one (D11/D21 as changed 2026-10-17): adjusting it later adjusts
    // every cue that uses it.
    auto levelPalette = [&](int percent) -> quint32 {
        const QVariantList v { qRound(percent * 255.0 / 100.0) };
        const QString typed = QStringLiteral("Dimmer:%1").arg(percent);
        quint32 pid = typedHere.value(typed, QLCPalette::invalidId());
        if (pid == QLCPalette::invalidId())
            pid = m_st->findPalette(QLCPalette::Dimmer, v, ctx.list, ctx.recentPalettes);
        if (pid == QLCPalette::invalidId())
        {
            pid = m_st->createNamedPalette(QLCPalette::Dimmer, v);
            madeNew << pid;
        }
        typedHere.insert(typed, pid);
        valuePalettes << pid;
        return pid;
    };
    // +10, -10 on @a layers of the cue (none: the cue's own level): from what
    // each played before this line, so that a range raises every cue by 10 and
    // not a cue that tracks by 20. A level is what is kept, never the step.
    QHash<quint32, QList<ResolvedCue>> played;
    auto stepLevel = [&](int by, const QList<quint32> &layers) -> QString {
        const CueList *now = m_st->cueList(ctx.list);
        const int at = now == nullptr ? -1 : now->indexOf(ctx.cue);
        if (at < 0)
            return tr("Select a cue first.");
        if (!played.contains(ctx.list))
            played.insert(ctx.list, m_st->resolved(*now));
        const ResolvedCue was = played.value(ctx.list).at(at);
        auto stepped = [&](const Look *look, quint32 *pid) {
            const QLCPalette *p = look == nullptr || look->none || look->palettes.count() != 1
                                      ? nullptr : m_doc->palette(look->palettes.first());
            if (p == nullptr || p->type() != QLCPalette::Dimmer)
                return false;
            *pid = levelPalette(qBound(0, qRound(p->intValue1() * 100.0 / 255.0) + by, 100));
            return *pid != QLCPalette::invalidId();
        };
        auto put = [&](const Look *own, quint32 pid) {
            Look look = m_st->lookForPalette(pid);
            if (own != nullptr && !own->none)       // its own times stay
            {
                look = *own;
                look.palettes = { pid };
            }
            return look;
        };
        const QString none = tr("%1 has no level in this cue to change by %2: type one, dimmer 50.");
        const QString step = (by < 0 ? QString() : QStringLiteral("+")) + QString::number(by);
        quint32 pid = QLCPalette::invalidId();
        if (layers.isEmpty())
        {
            const Look *own = m_st->cue(ctx.cue)->look(KeyDimmer);
            if (!stepped(own, &pid))
                return none.arg(tr("The cue itself"), step);
            m_st->setCueLook(ctx.cue, put(own, pid));
            return QString();
        }
        for (quint32 lid : layers)
        {
            const Layer *layer = m_st->cue(ctx.cue)->layer(lid);
            if (layer == nullptr)
                continue;
            const ResolvedLayer *plays = was.layer(layer->target);
            const Look level = plays == nullptr ? Look() : plays->values.value(KeyDimmer).look;
            if (!stepped(&level, &pid))
                return none.arg(m_st->targetLabel(layer->target), step);
            m_st->setLayerLook(ctx.cue, lid, put(m_st->cue(ctx.cue)->layer(lid)->look(KeyDimmer), pid));
        }
        return QString();
    };

    // `update`: what it changes, not in this cue but in the cue whose value
    // it plays; the cues it changed, and why not.
    QList<Target> updating;
    QStringList updatedIn;
    QString updateError;

    // attribute value, attribute value… on @a layers (none: the cue's looks)
    QSet<quint32> ownEffects;       // the cue's own copies of an effect this line made
    auto assigns = [&](const QList<quint32> &layers) -> QString {
        // The effect a layer plays under @a key: its palette (invalid: none).
        auto playing = [&](quint32 lid, const QString &key) -> quint32 {
            const CueList *now = m_st->cueList(ctx.list);
            const int at = now == nullptr ? -1 : now->indexOf(ctx.cue);
            const Cue *c = m_st->cue(ctx.cue);
            const Layer *l = c == nullptr ? nullptr : c->layer(lid);
            if (at < 0 || l == nullptr)
                return QLCPalette::invalidId();
            const QList<ResolvedCue> rc = m_st->resolved(*now);
            const ResolvedLayer *rl = rc.at(at).layer(l->target);
            if (rl == nullptr || !rl->values.contains(key))
                return QLCPalette::invalidId();
            const Look on = rl->values.value(key).look;
            return on.none || on.palettes.isEmpty() ? QLCPalette::invalidId() : on.palettes.first();
        };
        // Steps effect Sinelon speed 3, where Sinelon plays with settings of
        // its own: they stay, as its looks do when only its timing is typed.
        auto playsAlready = [&](quint32 pid, const QString &key) -> bool {
            if (!m_effectSettings.names || !m_effectSettings.source || layers.isEmpty()
                || Reader(r).name(effectSettingNames(pid)).isEmpty())
                return false;
            return std::all_of(layers.begin(), layers.end(), [&](quint32 lid) {
                const quint32 now = playing(lid, key);
                return now != QLCPalette::invalidId() && m_effectSettings.source(now) == pid;
            });
        };
        // An effect's own name, where the cue has a copy of it.
        auto nameOf = [&](quint32 effect) -> QString {
            const QLCPalette *p = m_doc->palette(m_effectSettings.source ? m_effectSettings.source(effect) : effect);
            return p == nullptr ? QString() : p->name();
        };
        // speed 2 size 40…: the settings of the effect under @a key (empty:
        // the one playing on the layers that has them). @a known: what it
        // has. Returns why not; nothing read when the next word isn't one.
        auto effectSettings = [&](const QString &key, QStringList *known) -> QString {
            if (!m_effectSettings.names || !m_effectSettings.set)
                return QString();
            QString on = key;
            quint32 pid = QLCPalette::invalidId();
            if (on.isEmpty())
            {
                QStringList with;       // the effects playing there that have it
                QList<quint32> without;
                for (quint32 lid : layers)
                    for (const QLCPalette *have : m_doc->palettes())
                    {
                        const QString k = m_st->keyForPalette(have->id());
                        if (!isEffectKey(k) || playing(lid, k) != have->id())
                            continue;
                        if (Reader(r).name(effectSettingNames(have->id())).isEmpty())
                        {
                            if (!without.contains(have->id()))
                                without << have->id();
                            continue;
                        }
                        if (!with.contains(k))
                            with << k;
                        pid = have->id();
                    }
                if (with.count() > 1)
                    return tr("Two effects play there: name the one, as in effect <name> %1 …").arg(r.peek());
                if (with.isEmpty())
                    return without.count() != 1 || r.atEnd() ? QString()
                           : tr("No effect or setting “%1”. “%2” has: %3.")
                                 .arg(r.peek(), nameOf(without.first()), effectSettingNames(without.first()).join(QStringLiteral(", ")));
                on = with.first();
            }
            else if (!layers.isEmpty())
                pid = playing(layers.first(), on);
            *known = pid == QLCPalette::invalidId() ? QStringList() : effectSettingNames(pid);
            for (;;)
            {
                const QString name = r.name(*known), more = name.isEmpty() ? r.peek() : QString();
                // Not one of its settings, nor what else may follow an effect.
                if (!known->isEmpty() && !more.isEmpty() && attributeKey(more).isEmpty() && !isBareLevel(more) && !isTimingWord(more))
                    return tr("“%1” has no setting “%2”. It has: %3.").arg(nameOf(pid), more, known->join(QStringLiteral(", ")));
                if (name.isEmpty())
                    return QString();
                if (buildMode)
                    return tr("An effect's settings are the Look Editor's in Build.");
                if (!updating.isEmpty())
                    return tr("update: not an effect's settings. palette <effect> %1 … changes it everywhere.")
                               .arg(name.toLower());
                QString value = m_effectSettings.values ? r.name(m_effectSettings.values(pid, name)) : QString();
                if (value.isEmpty())
                    value = r.quoted();
                if (value.isEmpty())
                    value = r.word();
                for (quint32 lid : layers)
                {
                    QString said;
                    const QString why = m_effectSettings.set(ctx.cue, lid, on, name, value, &ownEffects, &said);
                    if (!why.isEmpty())
                        return why;
                }
            }
        };
        QString effect;         // the effect just set: a colour/dimmer after it is its own
        QString timed;          // the look just set: a fade / delay / curve after it is its own
        static const int KeepFade = -3;     // a fade the line doesn't name: as it is
        int n = 0;
        auto setLook = [&](const Look &look) {
            timed = look.none || look.palettes.isEmpty() || look.key == KeyFormation ? QString() : look.key;
            if (buildMode)
            {
                // Build holds palettes: a scene's looks. A value that is
                // not one (a line aim's spread, none) is the cue's.
                if (look.none || look.palettes.isEmpty())
                    buildError = tr("Build sets palettes: that value is a Show Tree cue's. Type a palette's name.");
                for (quint32 pid : look.palettes)
                    if (!context.build->palettes.contains(pid))
                        context.build->palettes << pid;
                return;
            }
            if (!updating.isEmpty())
            {
                if (updateError.isEmpty())
                    updateError = updateValue(ctx, updating, look, &updatedIn);
                return;
            }
            if (layers.isEmpty())
                m_st->setCueLook(ctx.cue, look);
            for (quint32 lid : layers)
                m_st->setLayerLook(ctx.cue, lid, look);
        };
        while (!r.atEnd())
        {
            if (!buildError.isEmpty())
                return buildError;
            if (!updateError.isEmpty())
                return updateError;
            const QString kw = r.word();
            if (isTimingWord(kw) && buildMode)
                return buildTimingText(kw);
            if (isTimingWord(kw) && !updating.isEmpty())
                return updateTimingText();
            // What the timing words change: the look just set, on each layer
            // (or the cue) that has it. False: none does.
            auto retime = [&](const std::function<void(Look &)> &change) -> bool {
                bool found = false;
                const Cue *c = m_st->cue(ctx.cue);
                const Look *have = layers.isEmpty() && c != nullptr ? c->look(timed) : nullptr;
                if (have != nullptr && !have->none)
                {
                    Look l = *have;
                    change(l);
                    m_st->setCueLook(ctx.cue, l);
                    found = true;
                }
                for (quint32 lid : layers)
                {
                    c = m_st->cue(ctx.cue);
                    const Layer *layer = c == nullptr ? nullptr : c->layer(lid);
                    have = layer == nullptr ? nullptr : layer->look(timed);
                    if (have == nullptr || have->none)
                        continue;
                    Look l = *have;
                    change(l);
                    m_st->setLayerLook(ctx.cue, lid, l);
                    found = true;
                }
                return found;
            };
            if (isTimingWord(kw) && timed.isEmpty())
                return kw.compare(QLatin1String("fade"), Qt::CaseInsensitive) == 0
                           ? tr("fade goes right after a look: Towers colour Blue fade 2, Steps effect Sinelon fade 2")
                       : kw.compare(QLatin1String("delay"), Qt::CaseInsensitive) == 0
                           ? tr("delay goes right after a look: Towers colour Blue delay 1")
                           : tr("curve goes right after a look: Towers colour Blue curve smooth. "
                                "curve smooth on its own is the cue's.");
            if (kw.compare(QLatin1String("delay"), Qt::CaseInsensitive) == 0)
            {
                // delay 1.5: from GO until the look starts to fade in.
                bool ok = false;
                const double s = typedNumber(r.word(), &ok);
                if (!ok || s < 0.0 || s > 600.0)
                    return tr("delay takes seconds, 0 to 600.");
                if (!retime([s](Look &l) { l.delay = uint(qRound(s * 1000.0)); }))
                    return tr("No %1 is set there.").arg(keyLabel(timed).toLower());
                ++n;
                continue;
            }
            if (kw.compare(QLatin1String("curve"), Qt::CaseInsensitive) == 0)
            {
                const QString w = r.word();
                const int shape = curveShape(w, true);
                if (shape == NoCurve)
                    return tr("curve smooth | easein | easeout | straight | cue, got “%1”.").arg(w);
                if (!retime([shape](Look &l) { l.fadeShape = shape; }))
                    return tr("No %1 is set there.").arg(keyLabel(timed).toLower());
                ++n;
                continue;
            }
            if (kw.compare(QLatin1String("fade"), Qt::CaseInsensitive) == 0)
            {
                // The look's own fades (right after it, or after an effect's
                // own looks): fade 2 | fade in 2 out 1 | fade cue | fade atonce.
                int fadeIn = KeepFade;
                int fadeOut = KeepFade;
                int words = 0;
                for (;; ++words)
                {
                    const QString w = r.peek().toLower();
                    bool ok = false;
                    if (w == QLatin1String("cue") || w == QLatin1String("follow"))
                    {
                        r.word();
                        fadeIn = fadeOut = Look::FadeFollowCue;
                    }
                    else if (w == QLatin1String("atonce") || w == QLatin1String("snap") || w == QLatin1String("none"))
                    {
                        r.word();
                        fadeIn = fadeOut = Look::FadeSnap;
                    }
                    else if (w == QLatin1String("in") || w == QLatin1String("out"))
                    {
                        r.word();
                        const double s = typedNumber(r.word(), &ok);
                        if (!ok || s < 0.0 || s > 600.0)
                            return tr("fade %1 takes seconds, 0 to 600.").arg(w);
                        (w == QLatin1String("in") ? fadeIn : fadeOut) = qRound(s * 1000.0);
                    }
                    else if (double in = 0, out = 0; twoTimes(w, &in, &out))
                    {
                        r.word();
                        if (in > 600.0 || out > 600.0)
                            return tr("A fade is 0 to 600 seconds.");
                        fadeIn = qRound(in * 1000.0);
                        fadeOut = qRound(out * 1000.0);
                    }
                    else if (typedNumber(w, &ok) >= 0.0 && ok)
                    {
                        const double s = r.word().toDouble();
                        if (s > 600.0)
                            return tr("A fade is 0 to 600 seconds.");
                        fadeIn = fadeOut = qRound(s * 1000.0);
                    }
                    else
                    {
                        break;
                    }
                }
                if (words == 0)
                    return tr("fade <seconds> | in <seconds> out <seconds> | cue | atonce");
                if (!retime([&](Look &l) {
                        if (fadeIn != KeepFade)
                            l.fadeIn = fadeIn;
                        if (fadeOut != KeepFade)
                            l.fadeOut = fadeOut;
                    }))
                    return tr("No %1 is set there.").arg(keyLabel(timed).toLower());
                ++n;
                continue;
            }
            if (isBareLevel(kw))
                r.i -= int(kw.length());            // Towers full, Towers +10: the level itself
            const QString key = isBareLevel(kw) ? KeyDimmer : attributeKey(kw);
            if (key.isEmpty())
            {
                const QString closest = nearestWord(kw, true);
                return tr("Expected an attribute (colour, dimmer, position, aim, spread, group, cross, gobo, "
                          "zoom, beam, shutter, effect), got “%1”.%2").arg(kw)
                       .arg(closest.isEmpty() ? QString() : tr(" Did you mean “%1”? Type help %1.").arg(closest));
            }
            if (key == stepWordKey())
            {
                // step Red Blue Amber [fade | wave] [time 2] [spread 0]
                if (buildMode)
                    return tr("step is a Show Tree cue's: in Build, select two or more colour palettes in "
                              "the Library and right-click Step Between.");
                QList<quint32> colours;
                QMap<QString, double> params;
                for (;;)
                {
                    const QString name = r.name(paletteNames(KeyColour));
                    if (name.isEmpty())
                        break;
                    for (const QLCPalette *have : m_doc->palettes())
                        if (have->name().compare(name, Qt::CaseInsensitive) == 0
                            && m_st->keyForPalette(have->id()) == KeyColour && !m_st->isInlinePalette(have->id()))
                        {
                            colours << have->id();
                            break;
                        }
                }
                for (;;)
                {
                    const QString w = r.peek().toLower();
                    if (w == QLatin1String("fade") || w == QLatin1String("wave"))
                    {
                        r.word();
                        params.insert(QStringLiteral("how"), w == QLatin1String("fade") ? 1 : 2);
                    }
                    else if (w == QLatin1String("time") || w == QLatin1String("spread"))
                    {
                        r.word();
                        bool ok = false;
                        const QString v = r.word();
                        const double d = typedNumber(v, &ok);
                        if (!ok || d < 0.0 || (w == QLatin1String("time") && (d < 0.05 || d > 60.0))
                            || (w == QLatin1String("spread") && d > 8.0))
                            return w == QLatin1String("time") ? tr("time 0.05 … 60 (seconds on each colour), got “%1”.").arg(v)
                                                              : tr("spread 0 … 8 (steps from one light to the next), got “%1”.").arg(v);
                        params.insert(w == QLatin1String("time") ? QStringLiteral("stepTime") : QStringLiteral("spread"), d);
                    }
                    else
                        break;
                }
                QString why;
                if (colours.count() < 2)
                    return r.atEnd() || colours.isEmpty()
                           ? tr("step needs two or more colour palettes: Steps step Red Blue. Tab lists them.")
                           : tr("No colour palette “%1”. Tab lists them.").arg(r.peek());
                const Look look = m_st->stepBetweenLook(colours, params, &why);
                if (look.key.isEmpty())
                    return why;
                setLook(look);
                effect.clear();
                ++n;
                continue;
            }
            const QString next = r.peek().toLower();

            if (next == QLatin1String("none") || next == QLatin1String("off")
                || next == QLatin1String("clear"))
            {
                r.word();
                const bool clear = next == QLatin1String("clear");
                QStringList keys { key };
                if (key == KeyEffectPrefix)
                {
                    // Every effect that plays there (each kind is a key).
                    keys.clear();
                    // Read afresh: an edit before this one replaced the tree.
                    const CueList *now = m_st->cueList(ctx.list);
                    const QList<ResolvedCue> rc = now == nullptr ? QList<ResolvedCue>() : m_st->resolved(*now);
                    const int at = now == nullptr ? -1 : now->indexOf(ctx.cue);
                    const Cue *c = m_st->cue(ctx.cue);
                    if (at >= 0 && c != nullptr)
                    {
                        for (const Target &t : std::as_const(updating))
                            if (const ResolvedLayer *rl = rc.at(at).layer(t))
                                for (const QString &k : rl->values.keys())
                                    if (isEffectKey(k) && !keys.contains(k))
                                        keys << k;
                        if (layers.isEmpty() && updating.isEmpty())
                        {
                            for (const Look &l : c->looks)
                                if (isEffectKey(l.key))
                                    keys << l.key;
                        }
                        for (quint32 lid : layers)
                            if (const Layer *l = c->layer(lid))
                                if (const ResolvedLayer *rl = rc.at(at).layer(l->target))
                                    for (const QString &k : rl->values.keys())
                                        if (isEffectKey(k) && !keys.contains(k))
                                            keys << k;
                    }
                }
                for (const QString &k : keys)
                {
                    Look l;
                    l.key = k;
                    l.none = !clear;
                    setLook(l);
                }
                effect.clear();
                ++n;
                continue;
            }

            if (key == KeyFormation && next == QLatin1String("save"))
            {
                // formation save ["Name"]: the Spread / Grouping / Cross set on
                // this layer (or the cue) kept as a Formation palette it then uses.
                r.word();
                if (!updating.isEmpty())
                    return tr("formation save: in the cue that sets it, without update.");
                // Its name, up to the next look on the line.
                const QString nm = r.freeName([this](Reader t) { return lookAt(t.src.mid(t.i)) == 0; });
                if (layers.size() > 1)
                    return tr("formation save: one layer at a time (it makes one palette).");
                QString why;
                if (m_st->saveAsFormation(ctx.cue, layers.isEmpty() ? invalidId() : layers.first(), nm, &why)
                    == QLCPalette::invalidId())
                    return why;
                effect.clear();
                timed.clear();
                ++n;
                continue;
            }

            if (isLineParamKey(key))
            {
                // A line aim's Spread / Grouping / Cross (§3B, D16): a value,
                // set on its own; a cue's reaches only line aims (D18).
                const QString w = r.word();
                const Look l = ShowTreeController::lineParamLook(key, w);
                if (l.value.isEmpty())
                    return key == KeySpread ? tr("spread -5 … +5 (0: all on the line's centre), got “%1”.").arg(w)
                           : key == KeyGrouping ? tr("group each | pairs | threes | fours | halves, got “%1”.").arg(w)
                           : tr("cross swap | mirror, got “%1”.").arg(w);
                setLook(l);
                effect.clear();
                ++n;
                continue;
            }
            if (kw.compare(QLatin1String("aim"), Qt::CaseInsensitive) == 0)
            {
                // Aim at a target (a line, a point, an area) by its name, or
                // an Aim palette by name: the palette pointing there is
                // reused, else one is made.
                quint32 pid = QLCPalette::invalidId();
                const QString pal = r.name(paletteNames(KeyPosition));
                if (!pal.isEmpty())
                {
                    for (const QLCPalette *have : m_doc->palettes())
                        if (have->name().compare(pal, Qt::CaseInsensitive) == 0
                            && m_st->keyForPalette(have->id()) == KeyPosition && !m_st->isInlinePalette(have->id()))
                            pid = have->id();
                }
                else
                {
                    const QString tn = r.name(stageTargetNames());
                    if (tn.isEmpty())
                        return tr("aim <target>: no target or Aim palette “%1”. Tab lists them.").arg(r.peek());
                    if (const MonitorProperties *mp = m_doc->monitorProperties())
                        for (const StageTarget *t : mp->stageTargets())
                            if (t->name().compare(tn, Qt::CaseInsensitive) == 0)
                            {
                                pid = m_st->aimPaletteFor(t->id());
                                break;
                            }
                }
                if (pid == QLCPalette::invalidId())
                    return tr("Couldn't aim there.");
                setLook(m_st->lookForPalette(pid));
                effect.clear();
                ++n;
                continue;
            }

            if (key == KeyEffectPrefix)
            {
                // The show's own, else the library's: that one is made here.
                // A setting of the effect playing there (effect speed 2) is
                // never taken for the library's.
                const int start = r.i;
                QString name = r.name(effectNames());
                if (!name.isEmpty() && !paletteNames(KeyEffectPrefix).contains(name, Qt::CaseInsensitive))
                {
                    Reader setting = r;
                    setting.i = start;
                    if (setting.name(effectSettingsIn(ctx)).isEmpty())
                    {
                        // One, however many cues and lights the line is on.
                        const QString typed = QStringLiteral("Effect:") + name.toLower();
                        const quint32 made = typedHere.contains(typed) ? typedHere.value(typed) : effectFromLibrary(name);
                        if (made == QLCPalette::invalidId())
                            return tr("Couldn't make the effect “%1”.").arg(name);
                        typedHere.insert(typed, made);
                        madeNew << made;
                        valuePalettes << made;
                    }
                    else
                    {
                        r.i = start;
                        name.clear();
                    }
                }
                if (name.isEmpty())
                {
                    // Steps effect speed 2: a setting of the one playing there.
                    QStringList known;
                    const QString why = effectSettings(QString(), &known);
                    if (why.isEmpty() && known.isEmpty())
                        return tr("No effect “%1”. Tab lists them.").arg(r.peek());
                    if (!why.isEmpty())
                        return why;
                    ++n;
                    continue;
                }
                const QLCPalette *p = nullptr;
                for (const QLCPalette *have : m_doc->palettes())
                    if (have->name().compare(name, Qt::CaseInsensitive) == 0
                        && isEffectKey(m_st->keyForPalette(have->id()))
                        && (!m_st->isInlinePalette(have->id()) || madeNew.contains(have->id())))
                        p = have;
                const Look look = m_st->lookForPalette(p->id());
                if (buildMode && isTimingWord(r.peek()))
                    return buildTimingText(r.peek());
                if (isTimingWord(r.peek()) && !updating.isEmpty())
                    return updateTimingText();
                if (isTimingWord(r.peek()))
                {
                    // Only its timing: an effect already playing there keeps
                    // its own looks; one only inherited is brought in as it
                    // plays; else it is new.
                    if (layers.isEmpty())
                    {
                        const Cue *c = m_st->cue(ctx.cue);
                        const Look *have = c == nullptr ? nullptr : c->look(look.key);
                        if (have == nullptr || have->none)
                            m_st->setCueLook(ctx.cue, look);
                    }
                    for (quint32 lid : layers)
                    {
                        const Cue *c = m_st->cue(ctx.cue);
                        const Layer *layer = c == nullptr ? nullptr : c->layer(lid);
                        if (layer == nullptr)
                            continue;
                        const Look *have = layer->look(look.key);
                        if (have != nullptr && !have->none)
                            continue;
                        Look start = look;
                        const CueList *now = m_st->cueList(ctx.list);
                        const int at = now == nullptr ? -1 : now->indexOf(ctx.cue);
                        if (at >= 0)
                        {
                            const QList<ResolvedCue> rc = m_st->resolved(*now);
                            const ResolvedLayer *rl = rc.at(at).layer(layer->target);
                            if (rl != nullptr && rl->values.contains(look.key) && !rl->values.value(look.key).look.none)
                                start = rl->values.value(look.key).look;
                        }
                        m_st->setLayerLook(ctx.cue, lid, start);
                    }
                }
                else if (!playsAlready(p->id(), look.key))
                {
                    setLook(look);
                }
                QStringList known;
                const QString why = effectSettings(look.key, &known);
                if (!why.isEmpty())
                    return why;
                effect = timed = look.key;
                ++n;
                continue;
            }

            if (key == KeyDimmer && isLevelStep(r.peek()))
            {
                // +10: from the level each layer plays here, kept as a level.
                const QString by = r.word();
                if (buildMode || !updating.isEmpty() || !effect.isEmpty())
                    return tr("%1 changes the level that lights play in a cue. Here, type the level: dimmer 50.").arg(by);
                const QString why = stepLevel(QString(by).remove(QLatin1Char('%')).toInt(), layers);
                if (!why.isEmpty())
                    return why;
                timed = key;
                ++n;
                continue;
            }
            // A value: a palette by name, a level (45, 45%) or a colour (#33aa55).
            quint32 pid = QLCPalette::invalidId();
            const QString name = r.name(paletteNames(key));
            if (name.isEmpty() && isTimingWord(next) && key != KeyFormation)
            {
                // Towers colour delay 1: the timing of the colour already there.
                timed = key;
                effect.clear();
                continue;
            }
            if (!name.isEmpty())
            {
                for (const QLCPalette *have : m_doc->palettes())
                    if (have->name().compare(name, Qt::CaseInsensitive) == 0
                        && m_st->keyForPalette(have->id()) == key && !m_st->isInlinePalette(have->id()))
                        pid = have->id();
            }
            else
            {
                static const QRegularExpression level(QStringLiteral("^(\\d{1,3})%?$"));
                static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
                const QString w = r.peek();
                const bool bare = key == KeyDimmer && isBareLevel(w);
                const QRegularExpressionMatch m = level.match(!bare ? w : w.toLower() == QLatin1String("full") ? QStringLiteral("100")
                                                                                                             : QStringLiteral("0"));
                QString macroName, gelSource;
                if (key == KeyDimmer && m.hasMatch() && m.captured(1).toInt() <= 100)
                {
                    r.word();
                    pid = levelPalette(m.captured(1).toInt());
                }
                else if (key == KeyColour && hex.match(w).hasMatch())
                {
                    r.word();
                    const QVariantList v { QLCPalette::colorToString(QColor(w), QColor(Qt::black)) };
                    const QString typed = QStringLiteral("Color:") + w.toLower();
                    pid = typedHere.value(typed, QLCPalette::invalidId());
                    if (pid == QLCPalette::invalidId())
                        pid = m_st->findPalette(QLCPalette::Color, v, ctx.list, ctx.recentPalettes);
                    if (pid == QLCPalette::invalidId())
                    {
                        pid = m_st->createNamedPalette(QLCPalette::Color, v);
                        madeNew << pid;
                    }
                    typedHere.insert(typed, pid);
                    valuePalettes << pid;
                }
                else if (key == KeyColour && !(gelSource = readGelOrKelvin(r)).isEmpty())
                {
                    // A gel ("L201", "Lee 201", "R80") or a white by its
                    // temperature ("3200K"): the palette that is it, else a
                    // new one named so. Each light makes it with its own LEDs.
                    pid = gelPalette(gelSource, &madeNew);
                    if (pid == QLCPalette::invalidId())
                        return tr("Couldn't make that value.");
                    valuePalettes << pid;
                }
                else if (key == KeyColour && !(macroName = r.name(colourMacroNames())).isEmpty())
                {
                    // A slot of a colour ring by name ("Red/Yellow-Chase"):
                    // the palette that plays it, else a new one named so.
                    pid = macroPalette(macroName, &madeNew);
                    if (pid == QLCPalette::invalidId())
                        return tr("Couldn't make that value.");
                    valuePalettes << pid;
                }
                else
                {
                    static const QRegularExpression level(QStringLiteral("^\\d+(\\.\\d+)?%?$"));
                    if (key == KeyDimmer && level.match(w).hasMatch())
                        return tr("A level is 0 to 100, not %1.").arg(w);
                    return tr("No %1 palette “%2”. Tab lists them.").arg(keyLabel(key).toLower(), w);
                }
            }
            if (pid == QLCPalette::invalidId())
                return tr("Couldn't make that value.");

            if (buildMode && !effect.isEmpty() && (key == KeyColour || key == KeyDimmer))
                return tr("An effect's own colour or dimmer is set in the effect designer in Build.");
            if (!effect.isEmpty() && (key == KeyColour || key == KeyDimmer))
            {
                // After an effect: that effect's own look (inside it only).
                const Cue *c = m_st->cue(ctx.cue);
                for (const Target &t : std::as_const(updating))
                {
                    const CueList *now = m_st->cueList(ctx.list);
                    const int at = now == nullptr ? -1 : now->indexOf(ctx.cue);
                    const QList<ResolvedCue> rc = at < 0 ? QList<ResolvedCue>() : m_st->resolved(*now);
                    const ResolvedLayer *rl = at < 0 ? nullptr : rc.at(at).layer(t);
                    if (rl == nullptr || !rl->values.contains(effect))
                        continue;
                    Look l = rl->values.value(effect).look;
                    l.own << pid;
                    if (updateError.isEmpty())
                        updateError = updateValue(ctx, { t }, l, &updatedIn);
                }
                if (layers.isEmpty() && updating.isEmpty())
                {
                    const Look *have = c == nullptr ? nullptr : c->look(effect);
                    if (have != nullptr)
                    {
                        Look l = *have;
                        l.own << pid;
                        m_st->setCueLook(ctx.cue, l);
                    }
                }
                for (quint32 lid : layers)
                {
                    c = m_st->cue(ctx.cue);
                    const Layer *layer = c == nullptr ? nullptr : c->layer(lid);
                    const Look *have = layer == nullptr ? nullptr : layer->look(effect);
                    if (have == nullptr)
                        continue;
                    Look l = *have;
                    l.own << pid;
                    m_st->setLayerLook(ctx.cue, lid, l);
                }
            }
            else
            {
                Look l = m_st->lookForPalette(pid);
                if (l.key.isEmpty())
                    return tr("That palette sets nothing the tree knows.");
                setLook(l);
                effect.clear();
            }
            ++n;
        }
        if (!buildError.isEmpty())
            return buildError;
        if (!updateError.isEmpty())
            return updateError;
        return n == 0 ? tr("Nothing to set.") : QString();
    };

    const CueList *list = m_st->cueList(ctx.list);

    // How a message names cues: "1.0.3 Verse", or "3 cues".
    auto cueText = [&](quint32 id) -> QString {
        const CueList *l = m_st->listOfCue(id);
        return l == nullptr ? QString() : m_st->cueLabel(*l, l->indexOf(id));
    };
    auto cuesText = [&](const QList<quint32> &ids) -> QString {
        return ids.count() == 1 ? cueText(ids.first()) : tr("%1 cues").arg(ids.count());
    };

    // Where a copied layer goes: after the layer selected (a child's parent),
    // else the cue's end.
    auto placeAfter = [&]() -> quint32 {
        const Cue *c = m_st->cue(ctx.cue);
        const Layer *l = c == nullptr || ctx.layer == invalidId() ? nullptr : c->layer(ctx.layer);
        return l == nullptr ? invalidId() : l->parent != invalidId() ? l->parent : l->id;
    };

    // @a one, in every cue selected or named (from here in the line each
    // time), else in the selected cue.
    auto inCues = [&](const std::function<QString()> &one) -> QString {
        const QList<quint32> on = buildMode ? QList<quint32>() : selectedCues(ctx);
        if (on.count() < 2)
            return one();
        const int start = r.i;
        QString said;
        const QString why = onEachCue(on, &ctx, [&]() { r.i = start; return one(); }, &said);
        if (!why.isEmpty())
            return why;
        res.message = QStringLiteral("%1 %2").arg(r.src, said);
        res.layer = invalidId();
        res.keepSelection = true;
        return QString();
    };

    // `note`, `timecode`…, with several cues selected or named.
    auto oneAtATime = [&](int count) -> QString {
        return oneAtATimeText(w0, count);
    };

    // The selected cue's own layers named: a layer each side of a ',', by its
    // groups, its name, or the function it plays.
    auto ownLayers = [&](QString *why) -> QList<quint32> {
        QList<quint32> out;
        const Cue *c = m_st->cue(ctx.cue);
        if (c == nullptr)
        {
            *why = tr("Select a cue first.");
            return out;
        }
        QHash<QString, quint32> byName;
        for (const Layer &l : c->layers)
        {
            const Function *f = l.target.isOpaque() ? m_doc->function(l.target.function) : nullptr;
            if (f != nullptr)
                byName.insert(f->name().toLower(), l.id);
            if (!l.name.isEmpty())
                byName.insert(l.name.toLower(), l.id);
        }
        for (;;)
        {
            r.comma();
            const QString nm = r.name(byName.keys());
            if (!nm.isEmpty())
            {
                out << byName.value(nm);
                continue;
            }
            const QList<Target> ts = targets();
            if (ts.isEmpty())
                break;
            for (const Target &t : ts)
            {
                quint32 id = invalidId();
                for (const Layer &l : c->layers)
                    if (l.target == t && (id == invalidId() || l.id == ctx.layer))
                        id = l.id;          // two on the same groups: the selected one
                if (id == invalidId())
                {
                    *why = tr("%1 has no layer of its own on %2.").arg(cueText(ctx.cue), m_st->targetLabel(t));
                    return {};
                }
                out << id;
            }
        }
        if (!r.atEnd() || out.isEmpty())
            *why = tr("No layer “%1” in the selected cue.").arg(r.src.mid(r.i).trimmed());
        return why->isEmpty() ? out : QList<quint32>();
    };

    // copy … to …: one thing onto another (Onto). Read as the line can be
    // read; false: it is the copy that paste follows, nothing was read.
    const Context typedIn = ctx;
    /* A name in the line, read by @a read with the reader on @a text only. */
    auto readIn = [&r](const QString &text, const std::function<void()> &read) {
        const Reader was = r;
        r = Reader();
        r.src = text;
        read();
        r = was;
    };
    auto groupsIn = [&](const QString &text, QList<Target> *out) -> bool {
        bool all = false;
        readIn(text, [&]() {
            *out = targets();
            all = !out->isEmpty() && r.atEnd();
        });
        return all;
    };
    /* "Towers", "Towers colour", "cue look colour", "colour": the source's
       layers (none named: those selected) and which of their looks. */
    auto layersIn = [&](QString text, Onto *o, bool *cueLook) -> QString {
        const QString whole = text;
        *cueLook = text.compare(QLatin1String("cue look"), Qt::CaseInsensitive) == 0
                   || text.startsWith(QLatin1String("cue look "), Qt::CaseInsensitive);
        if (*cueLook)
            text = text.mid(8).trimmed();
        for (;;)
        {
            if (text.isEmpty())
                break;
            if (!*cueLook)
            {
                QString why;
                QList<quint32> ids;
                readIn(text, [&]() { ids = ownLayers(&why); });
                if (why.isEmpty())
                {
                    o->layers = ids;
                    break;
                }
            }
            const QString last = text.section(QLatin1Char(' '), -1);
            const QString key = attributeKey(last);
            if (key.isEmpty() || key == stepWordKey())
            {
                QList<Target> ts;
                if (*cueLook || !groupsIn(text, &ts))
                    return tr("Don't know “%1”.").arg(text);
                // Lights, but no layer of the cue's own: where it comes from.
                const quint32 cue = ctx.cue;
                const CueList *in = m_st->listOfCue(cue);
                for (const Target &t : std::as_const(ts))
                {
                    const Cue *c = m_st->cue(cue);
                    if (in == nullptr || std::any_of(c->layers.begin(), c->layers.end(),
                                                     [&t](const Layer &l) { return l.target == t; }))
                        continue;
                    const QString none = tr("%1 has no layer of its own on %2.").arg(cueText(cue), m_st->targetLabel(t));
                    const QList<ResolvedCue> on = m_st->resolved(*in);
                    const ResolvedLayer *l = on.at(in->indexOf(cue)).layer(t);
                    const CueList *was = l == nullptr ? nullptr : m_st->listOfCue(l->fromCue);
                    if (was == nullptr || l->fromCue == cue)
                        return none;
                    const QString number = m_st->cueNumber(*was, was->indexOf(l->fromCue));
                    return tr("%1 It tracks in from %2: copy layer %3 from %2 to …").arg(none, number, text);
                }
                return tr("Don't know “%1”.").arg(text);
            }
            o->keys.prepend(key);
            text = text.left(text.length() - last.length()).trimmed();
        }
        if (o->layers.isEmpty() && !*cueLook)
        {
            // None named: the layers selected.
            for (const QPair<quint32, quint32> &ref : std::as_const(ctx.layers))
                if (ref.first == ctx.cue)
                    o->layers << ref.second;
            if (o->layers.isEmpty() && ctx.layer != invalidId())
                o->layers << ctx.layer;
            if (o->layers.isEmpty())
                return tr("Select a layer first, or name it: copy layer Towers to 1.0.5.");
        }
        // An aim goes with what shapes it: its spread, grouping and cross.
        if (o->keys.contains(KeyPosition))
            o->keys << KeyFormation << KeySpread << KeyGrouping << KeyCross;
        if (!o->keys.isEmpty() || *cueLook)
        {
            const Cue *c = m_st->cue(ctx.cue);
            QStringList has;
            bool any = false;
            auto look = [&](const QList<Look> &looks) {
                for (const Look &l : looks)
                    any |= ShowTreeController::isLookOf(l, o->keys);
                has << looksWords(looks);
            };
            for (const Layer &l : c->layers)
                if (o->layers.contains(l.id))
                    look(l.looks);
            if (*cueLook)
                look(c->looks);
            has.removeAll(QString());
            if (!any)
            {
                const QString what = *cueLook ? tr("The cue look of %1").arg(cueText(ctx.cue)) : layersWords(ctx.cue, o->layers);
                return o->keys.isEmpty() || has.isEmpty()
                           ? tr("%1 sets nothing.").arg(what)
                           : tr("%1 has no %2: it has %3.").arg(what, whole.section(QLatin1Char(' '), -1),
                                                                has.join(QStringLiteral(", ")));
            }
        }
        return QString();
    };
    // One reading: @a left onto @a right. @a known: what is left of `to` is
    // there, so its answer is the one to give when no reading works.
    auto readOntoAt = [&](QString left, QString right, Onto *o, bool *known) -> QString {
        const QStringList kinds({ "cue", "layer", "list", "production", "song", "section", "times", "hit" });
        // copy /Fall/Set 1/Thriller/1.0.2 to …: as if that were selected; the
        // numbers after the to are still read where the line is typed.
        if (bareName(left).startsWith(QLatin1Char('/')))
        {
            Dir src;
            QString why;
            if (!findDir(bareName(left), dirOf(typedIn), &src, &why))
                return why;
            *known = true;
            ctx = contextAt(src);
            ctx.typedIn = dirOf(typedIn);
            left.clear();
        }
        QString kind = left.section(QLatin1Char(' '), 0, 0).toLower();
        QList<Target> group;
        if (!kinds.contains(kind) || left.startsWith(QLatin1String("cue look"), Qt::CaseInsensitive)
            || (kinds.indexOf(kind) > 3 && groupsIn(left, &group)))     // a group called Song Wash
            kind.clear();
        else
            left = left.mid(kind.length()).trimmed();
        const bool times = kind == QLatin1String("times");
        if (times)
            kind = QStringLiteral("cue");
        const bool said = !kind.isEmpty();
        // from 1.0.2: another cue than the one selected.
        const QList<int> froms = wordPlaces(left, QStringLiteral("from"));
        QString from;
        if (!froms.isEmpty() && readsAsCues(left.mid(froms.last() + 4)))
        {
            from = left.mid(froms.last() + 4).trimmed();
            left = left.left(froms.last()).trimmed();
        }
        const QString toKind = right.section(QLatin1Char(' '), 0, 0).toLower();
        const bool toCues = readsAsCues(toKind == QLatin1String("cue") ? right.mid(3) : right);
        const bool haveCue = ctx.cue != invalidId() && m_st->cue(ctx.cue) != nullptr;
        const bool haveList = m_st->cueList(ctx.list) != nullptr;
        if (kind.isEmpty() && left.isEmpty())
            // copy to …: what the prompt ends in.
            kind = !from.isEmpty() ? QStringLiteral("cue")
                   : ctx.layer != invalidId() || !ctx.layers.isEmpty() ? QStringLiteral("layer")
                   : haveCue ? QStringLiteral("cue")
                   : haveList && !ctx.section.isEmpty() ? QStringLiteral("song")
                   : haveList || toKind == QLatin1String("list") ? QStringLiteral("list") : QStringLiteral("production");
        else if (kind.isEmpty() && readsAsCues(left))
            kind = QStringLiteral("cue");

        // A cue list or a production, by its name.
        auto listCalled = [&](const QString &name, const QList<quint32> &first) {
            quint32 found = invalidId();
            int rank = 99;
            for (const Production &p : m_st->productions())
                for (const CueList &l : p.lists)
                {
                    if (l.looks || l.isSubCues() || l.name.compare(name, Qt::CaseInsensitive) != 0)
                        continue;
                    const int at = first.contains(p.id) ? int(first.indexOf(p.id)) : 50;
                    if (at < rank)
                    {
                        rank = at;
                        found = l.id;
                    }
                }
            return found;
        };
        auto productionCalled = [&](const QString &name) {
            for (const Production &p : m_st->productions())
                if (p.name.compare(name, Qt::CaseInsensitive) == 0)
                    return p.id;
            return invalidId();
        };
        const QString name = bareName(left);
        // copy … to /Fall/Set 2, to ..: that place, wherever the line is typed.
        const bool toPath = bareName(right).startsWith(QLatin1Char('/')) || bareName(right).startsWith(QLatin1String(".."));
        auto findPlace = [&](Dir *to) {
            QString why;
            findDir(bareName(right), dirOf(typedIn), to, &why);
            return why;
        };
        if (kind.isEmpty() && !toCues)
        {
            const bool isSong = !name.isEmpty() && !songsCalled(listOfNumbers(ctx), name, ctx).isEmpty();
            const bool isList = listCalled(name, { ctx.production }) != invalidId();
            const bool isProduction = productionCalled(name) != invalidId();
            QList<Target> ts;
            QString why;
            QList<quint32> own;
            readIn(left, [&]() { own = ownLayers(&why); });
            const bool layerToGroups = !own.isEmpty() && groupsIn(right, &ts);
            if (isList && isProduction && !layerToGroups)
            {
                *known = true;
                res.needsQuotes = true;
                return tr("“%1” is a cue list and a production: type copy list … or copy production ….").arg(name);
            }
            if (isSong && (isList || isProduction) && !layerToGroups)
            {
                *known = true;
                res.needsQuotes = true;
                return (isList ? tr("“%1” is a song and a cue list: type copy song … or copy list ….")
                               : tr("“%1” is a song and a production: type copy song … or copy production ….")).arg(name);
            }
            if (own.isEmpty() && isSong)
                kind = QStringLiteral("song");
            else if (!layerToGroups && (isList || isProduction))
                kind = isList ? QStringLiteral("list") : QStringLiteral("production");
        }
        if (kind == QLatin1String("list"))
        {
            o->kind = Onto::List;
            o->list = name.isEmpty() ? ctx.list : listCalled(name, { ctx.production });
            quint32 home = invalidId();
            const CueList *l = m_st->cueList(o->list, &home);
            if (l != nullptr && l->isSubCues())
                l = m_st->listOfCue(l->subOf);
            if (l == nullptr || l->looks)
                return name.isEmpty() ? tr("Select a cue list first (or: copy list \"Act 1\" to \"Act 2\").")
                                      : tr("No cue list “%1”.").arg(name);
            o->list = l->id;
            *known = true;
            QString to = right;
            o->production = home;
            Dir place;
            if (toPath)
            {
                const QString why = findPlace(&place);
                if (!why.isEmpty())
                    return why;
                if (place.isTop() || !place.song.isEmpty() || !place.cues.isEmpty() || m_st->isLooks(place.list))
                    return tr("A cue list goes onto a cue list, or into a production.");
                if (place.list == o->list)
                    return tr("That is the same cue list.");
                if (const CueList *onto = m_st->cueList(place.list))
                {
                    o->onto = onto->id;
                    o->production = place.production;
                    o->name = onto->name;
                    return QString();
                }
            }
            // to Spring: the production of that name, when no list has it.
            const QString bare = bareName(right);
            const quint32 called = toKind == QLatin1String("list") ? invalidId() : productionCalled(bare);
            if (called != invalidId() && listCalled(bare, { home, ctx.production }) != invalidId())
            {
                res.needsQuotes = true;
                return tr("“%1” is a cue list and a production: type to list … or to production ….").arg(bare);
            }
            if (toKind == QLatin1String("production") || place.production != invalidId() || called != invalidId())
            {
                // Into another production, by the name it has.
                const QString in = place.production != invalidId() ? m_st->production(place.production)->name
                                   : called != invalidId() ? bare : bareName(right.mid(toKind.length()));
                o->production = place.production != invalidId() ? place.production
                                : in.isEmpty() ? invalidId() : productionCalled(in);
                if (o->production == invalidId())
                    return in.isEmpty() ? tr("copy list \"Act 1\" to production \"Spring\"")
                                        : tr("No production “%1”.").arg(in);
                if (o->production == home)
                    return tr("%1 is in %2 already.").arg(l->name, m_st->production(home)->name);
                o->name = l->name;
                for (const CueList &have : m_st->production(o->production)->lists)
                    if (!have.looks && !have.isSubCues() && have.name.compare(l->name, Qt::CaseInsensitive) == 0)
                        o->onto = have.id;
                return QString();
            }
            if (toKind == QLatin1String("list"))
                to = right.mid(toKind.length());
            o->name = bareName(to);
            if (o->name.isEmpty() || (!said && toCues))
                return tr("copy list \"Act 1\" to \"Act 2\" · … to production \"Spring\"");
            o->onto = listCalled(o->name, { home, ctx.production });
            if (o->onto == o->list)
                return tr("That is the same cue list.");
            return QString();
        }
        if (kind == QLatin1String("production"))
        {
            o->kind = Onto::Productions;
            o->production = name.isEmpty() ? ctx.production : productionCalled(name);
            if (m_st->production(o->production) == nullptr)
                return name.isEmpty() ? tr("Select a production first (or: copy production \"Fall\" to \"Spring\").")
                                      : tr("No production “%1”.").arg(name);
            *known = true;
            o->name = bareName(toKind == QLatin1String("production") ? right.mid(toKind.length()) : right);
            if (o->name.isEmpty())
                return tr("copy production \"Fall\" to \"Spring\"");
            if (toPath)
            {
                Dir place;
                const QString why = findPlace(&place);
                if (!why.isEmpty())
                    return why;
                if (place.isTop() || place.list != invalidId())
                    return tr("copy production \"Fall\" to \"Spring\"");
                o->name = m_st->production(place.production)->name;
            }
            o->onto = productionCalled(o->name);
            if (o->onto == o->production)
                return tr("That is the same production.");
            return QString();
        }

        // Cues and layers: numbers are read in the selected list (a hit
        // selected: the list its cue is in).
        const CueList *in = m_st->cueList(listOfNumbers(typedIn));
        if (in == nullptr)
            return tr("Select a cue list first (or: list \"name\").");
        if (kind == QLatin1String("song") || kind == QLatin1String("section"))
        {
            // copy song "Opener" to "Finale" | to list "Act 2".
            o->kind = Onto::Songs;
            if (in->isSubCues())
                in = m_st->listOfCue(in->subOf);
            const CueList *has = m_st->cueList(listOfNumbers(ctx));     // the one it is in
            if (has != nullptr && has->isSubCues())
                has = m_st->listOfCue(has->subOf);
            if (has == nullptr)
                has = in;
            const QString usage = tr("copy song \"Opener\" to \"Finale\" · … to list \"Act 2\"");
            const QList<Section> songs = songsCalled(has->id, name.isEmpty() ? QString() : name, ctx);
            if (songs.isEmpty())
                return name.isEmpty() ? tr("Select a song or a cue in it first (or: copy song \"Opener\" to \"Finale\").")
                                      : tr("No song “%1” in %2.").arg(name, has->name);
            *known = true;
            if (songs.count() > 1)
                return tr("%1 songs are called “%2”: select the one to copy, then copy song to …").arg(songs.count()).arg(name);
            o->song = songs.first();
            o->list = has->id;
            o->onto = in->id;
            const bool said = toKind == QLatin1String("list") || toKind == QLatin1String("song")
                              || toKind == QLatin1String("section");
            const QString to = bareName(said ? right.mid(toKind.length()) : right);
            if (to.isEmpty())
                return usage;
            // Into another list, by the name it has: list "Act 2"; or that name
            // alone, of a list of this production, when no song here has it.
            const quint32 typedProduction = dirOf(typedIn).production;
            quint32 into = toKind == QLatin1String("list") || !said ? listCalled(to, { typedProduction }) : invalidId();
            if (toKind == QLatin1String("list") && into == invalidId())
                return tr("No cue list “%1”.").arg(to);
            quint32 home = invalidId();
            if (!said && m_st->cueList(into, &home) != nullptr && home != typedProduction)
                into = invalidId();
            if (!said && into != invalidId() && !songsCalled(in->id, to, typedIn).isEmpty())
            {
                res.needsQuotes = true;
                return tr("“%1” is a song and a cue list: type to song … or to list ….").arg(to);
            }
            if (toPath)
            {
                Dir place;
                const QString why = findPlace(&place);
                if (!why.isEmpty())
                    return why;
                if (place.list == invalidId() || !place.cues.isEmpty() || m_st->isLooks(place.list))
                    return tr("A song goes onto a song, or into a cue list.");
                into = place.list;
                if (sectionOf(place, &o->over))
                {
                    o->onto = into;
                    o->name = o->over.name;
                    return o->onto == o->list && sectionId(o->over) == sectionId(o->song) ? tr("That is the same song.")
                                                                                          : QString();
                }
            }
            if (into != invalidId())
            {
                o->onto = into;
                if (o->onto == o->list)
                    return tr("%1 is in %2 already: give the copy a name, copy song … to \"Finale\".")
                        .arg(sectionTitle(o->song), has->name);
                o->name = o->song.name;
            }
            else
                o->name = to;
            const QList<Section> there = o->name.isEmpty() ? QList<Section>() : songsCalled(o->onto, o->name, typedIn);
            if (there.count() > 1)
                return tr("%1 songs are called “%2”: say which by its number, copy song … to %3.")
                    .arg(there.count()).arg(o->name, there.first().key);
            if (!there.isEmpty())
                o->over = there.first();
            if (o->onto == o->list && !there.isEmpty() && sectionId(o->over) == sectionId(o->song))
                return tr("That is the same song.");
            static const QRegularExpression number(QStringLiteral("^[\\d.]+$"));
            if (there.isEmpty() && number.match(o->name).hasMatch())
                return tr("No song %1. A new one needs a name: copy song … to \"Finale\".").arg(o->name);
            return QString();
        }
        const quint32 here = typedIn.cue;
        bool named = false;             // the hit is
        // To a name: a song, a cue list, a cue by its name, a path.
        const bool byName = !right.isEmpty() && !toCues;
        Dir place;
        bool nothing = false;           // is called that
        const QString noPlace = byName ? placeCalled(right, typedIn, &place, &nothing) : QString();
        const bool into = byName && !times && noPlace.isEmpty() && place.cues.isEmpty()
                          && (kind == QLatin1String("cue") || kind == QLatin1String("hit"));
        if (kind == QLatin1String("hit"))
        {
            // copy hit "Stab" to 1.1.4: by its name; by its number it is a cue.
            kind = QStringLiteral("cue");
            if (!left.isEmpty() && !readsAsCues(left))
            {
                QList<quint32> called, own;
                for (quint32 h : m_st->allHits())
                {
                    quint32 p = invalidId();
                    m_st->cueList(m_st->listOfCue(h)->id, &p);
                    if (p != productionIn(ctx) || m_st->cue(h)->name.compare(name, Qt::CaseInsensitive) != 0)
                        continue;
                    called << h;
                    quint32 at = invalidId();
                    if (m_st->hitScope(h, &at) == HitScope::Cue && at == ctx.cue)
                        own << h;
                }
                if (!own.isEmpty())
                    called = own;               // the selected cue's own first
                if (called.isEmpty())
                    return tr("No hit “%1”.").arg(name);
                *known = true;
                if (called.count() > 1)
                    return tr("%1 hits are called “%2”: use the number, copy %3 to …")
                        .arg(called.count()).arg(name, m_st->hitCode(called.first()));
                ctx.cue = called.first();
                ctx.layer = invalidId();
                ctx.layers.clear();
                left.clear();
                named = true;
            }
        }
        const bool byNumber = kind == QLatin1String("cue") && !left.isEmpty();
        // Several cues, and a cue takes one: put them in between instead.
        auto severalTo = [&](const QString &cues) {
            const QString there = toKind == QLatin1String("cue") ? right.mid(3).trimmed() : right;
            if (times)
                return tr("One cue at a time: copy times 1.0.2 to %1.").arg(there);
            if (kind != QLatin1String("cue"))
                return tr("One cue at a time: copy layer Towers from 1.0.2 to %1.").arg(there);
            // After the one named, or (a number that is free) the one before it.
            QString by = dashAsThru(there).section(QLatin1Char(' '), 0, 0).section(QLatin1Char(','), 0, 0);
            const CueList *main = in->isSubCues() ? m_st->listOfCue(in->subOf) : in;
            const QString whole = main == nullptr ? QString() : numberHere(by, *main, ctx, nullptr);
            if (!whole.isEmpty() && indexOfNumber(*main, whole) < 0)
                for (int k = 0; k < main->cues.count() && compareCueNumbers(m_st->cueNumber(*main, k), whole) < 0; ++k)
                    by = m_st->cueNumber(*main, k);
            Dir is;
            bool nothing = false;
            const bool noSuch = !readsAsCues(there) && !placeCalled(there, typedIn, &is, &nothing).isEmpty() && nothing;
            if (noSuch)
                by = main == nullptr || main->cues.isEmpty() ? QStringLiteral("1.0.5") : numbersOf(*main, { main->cues.last().id });
            const QString all = QStringLiteral("%1 %2 after %3").arg(w0, cues, by).simplified();
            if (noSuch)
                return tr("No song or cue list is called “%1”. Several cues go to one of those, or in between others: %2.")
                    .arg(there, all);
            if (!cues.isEmpty())
                return tr("One cue at a time goes onto a cue: copy %1 to %2. Several go in between: %3.")
                    .arg(dashAsThru(cues).section(QLatin1Char(' '), 0, 0).remove(QLatin1Char(',')), there, all);
            const CueList *own = m_st->listOfCue(ctx.cue);
            return tr("%1 cues are selected, and one goes onto a cue: copy %2 to %3. All of them go in between: %4.")
                .arg(selectedCues(ctx).count()).arg(own == nullptr ? QString() : numbersOf(*own, { ctx.cue }), there, all);
        };
        if (byNumber || !from.isEmpty())
        {
            if (byNumber && !from.isEmpty())
                return tr("copy cue 1.0.2 to 1.0.5");
            if (byNumber && !readsAsCues(left))
                return tr("Don't know “%1”.").arg(left);
            QList<quint32> one;
            const QString why = cueRange(w0, byNumber ? left : from, in, ctx, &one);
            if (!why.isEmpty())
                return why;
            if (one.count() != 1 && !into)
                return severalTo(byNumber ? left : from);
            ctx.cue = one.first();
            ctx.cues = one;
            ctx.layer = invalidId();
            ctx.layers.clear();
        }
        if (m_st->cue(ctx.cue) == nullptr)
            return tr("Select a cue first (or: copy cue 1.0.2 to 1.0.5).");
        // What is copied is one cue's: several selected, which?
        if (!byNumber && from.isEmpty() && !named && !into && selectedCues(ctx).count() > 1)
        {
            *known = true;
            return kind == QLatin1String("cue") && !times
                       ? severalTo(QString())
                       : tr("%1 cues are selected, and it takes one to copy from: add from 1.0.2 before the to, or select just one.")
                             .arg(selectedCues(ctx).count());
        }
        o->cue = ctx.cue;

        // Which cues: those there, and (a whole cue only) new numbers.
        auto cuesTo = [&](QString text) -> QString {
            text = dashAsThru(text).replace(QLatin1Char(','), QStringLiteral(" , "));
            const QStringList tokens = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            QStringList there;
            const CueList *main = in->isSubCues() ? m_st->listOfCue(in->subOf) : in;
            for (int k = 0; k < tokens.count(); ++k)
            {
                QString t = tokens.at(k);
                const bool alone = tokens.value(k + 1).compare(QLatin1String("thru"), Qt::CaseInsensitive) != 0
                                   && tokens.value(k - 1).compare(QLatin1String("thru"), Qt::CaseInsensitive) != 0;
                QList<quint32> got;
                if (alone && isCueNumber(t) && main != nullptr)
                {
                    // In a song, to 5: 1.0.5, there or to be made.
                    QString why;
                    t = numberHere(t, *main, ctx, &why, o->kind == Onto::Cues, o->cue);
                    if (t.isEmpty())
                        return why;
                }
                if (o->kind == Onto::Cues && alone && isCueNumber(t) && !cueRange(w0, t, in, ctx, &got).isEmpty())
                {
                    if (!o->numbers.contains(t))
                        o->numbers << t;
                    o->numbersIn = main == nullptr ? invalidId() : main->id;
                }
                else
                    there << t;
            }
            there.removeAll(QStringLiteral(","));
            QString why = there.isEmpty() ? QString()
                                          : cueRange(w0, there.join(QLatin1Char(' ')), in, ctx, &o->cues);
            if (!why.isEmpty() && o->kind != Onto::Cues && !why.contains(QLatin1String("thru <cue>: both")))
                why += QStringLiteral(". ") + tr("cue <number> makes it.");
            return why;
        };

        if (kind == QLatin1String("cue"))
        {
            const bool hit = m_st->isLook(o->cue);
            o->kind = times ? Onto::Times : hit ? Onto::Hits : Onto::Cues;
            *known = true;
            if (nothing && !times && !hit)
            {
                // "to the end of the list" is no name.
                if (!right.startsWith(QLatin1Char('"')) && classifyFailure(line, typedIn).kind == Failure::Language)
                    return tr("Don't know “%1”.").arg(right);
                QList<Target> lights;
                if (groupsIn(right, &lights))
                    return tr("%1 is lights: a cue goes to a cue, a song or a cue list.").arg(bareName(right));
                o->kind = Onto::Named;
                o->name = bareName(right);
                return QString();
            }
            if (!noPlace.isEmpty())
                return noPlace;
            if (!place.layers.isEmpty())
                return tr("%1 is a layer: a cue goes to a cue, a song or a cue list.").arg(path(place));
            if (into)
            {
                o->kind = Onto::Into;
                o->place = place;
                o->cues = named ? QList<quint32>({ o->cue }) : selectedCues(ctx);
                const auto hits = std::count_if(o->cues.begin(), o->cues.end(), [this](quint32 id) { return m_st->isLook(id); });
                if (hits > 0 && hits != o->cues.count())
                    return tr("Cues, or hits: not both in one line.");
                const bool ofShow = place.list == invalidId() || m_st->isLooks(place.list);
                const Production *p = m_st->production(place.production);
                if (hits > 0)
                    return p == nullptr ? tr("A hit goes to a cue, a song, a cue list or a production.") : QString();
                if (!ofShow)
                    return QString();
                for (const CueList &l : p == nullptr || m_st->isLooks(place.list) ? QList<CueList>() : p->lists)
                    if (!l.looks && !l.isSubCues())
                        return tr("%1 is a production: say which of its cue lists, to %2.").arg(p->name, path(Dir { p->id, l.id }));
                return tr("A cue goes to a cue, a song or a cue list.");
            }
            if (byName && place.cues.isEmpty())
                return tr("Times go to cues: copy times 1.0.2 to 1.0.5 thru 1.0.8.");
            const QString why = toCues ? cuesTo(toKind == QLatin1String("cue") ? right.mid(3) : right) : QString();
            if (!why.isEmpty())
                return why;
            if (byName)
                o->cues = place.cues;                   // a cue by its name, or a path to it
            if (right.isEmpty())
                o->cues = selectedCues(typedIn);        // copy from 1.0.2: onto those selected
            o->cues.removeAll(o->cue);
            if (o->cues.isEmpty() && o->numbers.isEmpty())
                return hit ? tr("That is the same hit.") : tr("That is the same cue.");
            int hits = 0;
            for (quint32 id : std::as_const(o->cues))
                hits += m_st->isLook(id) ? 1 : 0;
            if (times || hits == 0)
                return QString();
            if (!hit)
                return tr("A cue can't be copied onto a hit.");
            if (hits != o->cues.count())
                return tr("To cues, or onto hits: not both in one line.");
            o->kind = Onto::Cues;               // a hit onto a hit
            return QString();
        }

        bool cueLook = false;
        const QString why = layersIn(left, o, &cueLook);
        if (!why.isEmpty())
        {
            *known = !why.startsWith(tr("Don't know “%1”.").left(10));
            return why;
        }
        *known = true;
        o->kind = !o->keys.isEmpty() || cueLook ? Onto::Looks : Onto::Layers;
        if (right.isEmpty())
            o->cues = selectedCues(typedIn);    // copy Towers from 1.0.2: into those selected
        else if (toCues)
        {
            const QString no = cuesTo(toKind == QLatin1String("cue") ? right.mid(3) : right);
            if (!no.isEmpty())
                return no;
        }
        else
        {
            // copy Towers to Steps: one group like another, in this cue; to
            // Chorus: into the cue of that name.
            const bool toLayer = toKind == QLatin1String("layer") && groupsIn(right.mid(5).trimmed(), &o->targets);
            const bool toGroups = !cueLook && (toLayer || groupsIn(right, &o->targets));
            const bool toCue = !toLayer && noPlace.isEmpty() && place.layers.isEmpty() && place.cues.count() == 1
                               && !m_st->isLook(place.cues.first());
            if (toGroups && toCue)
            {
                res.needsQuotes = true;
                return tr("“%1” is lights and a cue: type to layer %1 or to %2.")
                    .arg(bareName(right), numbersOf(*m_st->listOfCue(place.cues.first()), place.cues));
            }
            if (toCue)
            {
                o->cues = place.cues;
                o->cues.removeAll(o->cue);
                return o->cues.isEmpty() ? tr("That is the cue it is in.") : QString();
            }
            if (!toGroups)
                return nothing ? tr("No lights and no cue are called “%1”.").arg(bareName(right))
                       : !noPlace.isEmpty() ? noPlace : tr("A layer goes in a cue: copy layer Towers to 1.0.5.");
            if (o->layers.count() != 1)
                return tr("One layer at a time: copy layer Towers to Steps.");
            const Layer *l = m_st->cue(o->cue)->layer(o->layers.first());
            if (l->looks.isEmpty())
                return tr("%1 sets nothing.").arg(layersWords(o->cue, o->layers));
            o->kind = Onto::Groups;
            o->cues = { here };
            if (here == o->cue)
                o->targets.removeAll(l->target);
            if (o->targets.isEmpty())
                return tr("That is the same layer.");
            if (m_st->cue(here) == nullptr)
                return tr("Select a cue first.");
            return QString();
        }
        o->cues.removeAll(o->cue);
        if (o->cues.isEmpty())
            return tr("That is the cue it is in.");
        return QString();
    };
    // move layer Towers to 1.0.5: one layer, one place; it leaves its own.
    const bool moves = w0 == QLatin1String("move");
    auto movable = [&](Onto *o) -> QString {
        if (o->kind != Onto::Layers && o->kind != Onto::Groups)
            return tr("move takes whole layers: move layer Towers to 1.0.5. For one look: copy Towers colour to 1.0.5.");
        if ((o->kind == Onto::Groups ? o->targets.count() : o->cues.count()) != 1)
            return tr("To one place: move layer Towers to 1.0.5. For several: copy layer Towers to …");
        o->move = true;
        return QString();
    };
    bool anyway = false;
    auto readOnto = [&](Onto *out) -> bool {
        Reader at = r;
        at.word();
        QString text = at.src.mid(at.i).trimmed();
        const bool sure = takeLast(&text, QStringLiteral("anyway"));
        QList<QPair<QString, QString>> sides;
        for (const int k : wordPlaces(text, QStringLiteral("to")))
            sides << qMakePair(text.left(k).trimmed(), text.mid(k + 2).trimmed());
        // copy layer Towers from 1.0.2: to the cue selected.
        if (sides.isEmpty())
            for (const int k : wordPlaces(text, QStringLiteral("from")))
                if (readsAsCues(text.mid(k + 4)))
                    sides << qMakePair(text, QString());
        if (sides.isEmpty())
            return false;
        // copy layer Back to Front: a group's name has the word in it.
        if (text.startsWith(QLatin1String("layer "), Qt::CaseInsensitive))
        {
            QString why;
            readIn(text.mid(6), [&]() { ownLayers(&why); });
            if (why.isEmpty())
                return false;
        }
        QStringList whys;
        QString best;
        int read = 0;
        for (const QPair<QString, QString> &side : std::as_const(sides))
        {
            Onto o;
            bool known = false;
            const QString both = bothKinds;
            QString why = side.second.isEmpty() && sides.first().first != text
                              ? tr("copy … to …: a cue, a layer, a song, a hit, a cue list or a production")
                              : readOntoAt(side.first, side.second, &o, &known);
            if (why.isEmpty() && moves)
                why = movable(&o);
            ctx = typedIn;
            if (why.isEmpty())
            {
                ++read;
                *out = o;
                continue;
            }
            bothKinds = both;
            whys << why;
            if (known && best.isEmpty())
                best = why;
        }
        if (read > 1)
        {
            res.needsQuotes = true;
            error = tr("That can be read more than one way: put the names in quotes, copy \"…\" to \"…\".");
        }
        else if (read == 0)
            error = best.isEmpty() ? whys.first() : best;
        anyway = sure;
        return true;
    };

    auto sameGroups = [](const QList<quint32> &a, const QList<quint32> &b) {
        return QSet<quint32>(a.begin(), a.end()) == QSet<quint32>(b.begin(), b.end());
    };
    // A list's cues, their sub-cues and their hits.
    auto everyCueOf = [this](const CueList &in) -> QList<quint32> {
        QList<quint32> cues;
        for (const Cue &c : in.cues)
        {
            cues << c.id;
            if (const CueList *subs = m_st->cueList(m_st->subCueList(c.id)))
                for (const Cue &sub : subs->cues)
                    cues << sub.id;
            cues << m_st->hitsAt(HitScope::Cue, c.id);
        }
        return cues;
    };
    // copy 1.2.1 thru 1.2.2 after 1.3.1, dup, paste, move … before|after: cues
    // put in between others.
    auto isLights = [&](const QString &text) {
        QList<Target> lights;
        QString why;
        bool own = false;
        readIn(text, [&]() { own = !ownLayers(&why).isEmpty(); });
        const bool is = own || groupsIn(text, &lights);
        bothKinds.clear();
        return is;
    };
    Put put;
    Onto onto;
    // copy Verse thru Chorus to Encore: as the numbers it reads.
    if (!buildMode && (w0 == QLatin1String("copy") || w0 == QLatin1String("dup")))
    {
        const int to = wordPlaces(r.src, QStringLiteral("to")).value(0, -1);
        const QString from = r.src.left(qMax(0, to)).section(QLatin1Char(' '), 1).trimmed();
        // copy times to …, copy cue look to …: words before names.
        static const QRegularExpression keyword(QStringLiteral("^(cue\\s+)?(look|layers?|hit|times|song|list|production)\\b"),
                                             QRegularExpression::CaseInsensitiveOption);
        const QString numbers = from.isEmpty() || keyword.match(from).hasMatch() || isLights(from) ? QString()
                                                                                               : namesAsNumbers(from, ctx);
        if (!numbers.isEmpty())
            r.src = w0 + QLatin1Char(' ') + numbers + QLatin1Char(' ') + r.src.mid(to);
    }
    const bool puts = !buildMode && readPut(w0, r.src.mid(r.src.indexOf(QLatin1Char(' ')) < 0 ? int(r.src.length())
                                                              : int(r.src.indexOf(QLatin1Char(' ')))),
                                            list, ctx, isLights, &put, &error);
    const bool copies = w0 == QLatin1String("copy") || w0 == QLatin1String("dup")
                        || (moves && line.section(QLatin1Char(' '), 1, 1, QString::SectionSkipEmpty)
                                             .compare(QLatin1String("layer"), Qt::CaseInsensitive) == 0);
    if (puts)
    {
        r.i = int(r.src.length());
        if (error.isEmpty())
            error = putIn(put, &res, &ctx);
        if (!res.question.isEmpty())
        {
            m_st->endBatch(false);
            return res;
        }
    }
    else if (copies && !buildMode && readOnto(&onto))
    {
        r.i = int(r.src.length());
        if (error.isEmpty() && bothKinds.isEmpty())
        {
            const QString question = ontoQuestion(onto);
            if (!question.isEmpty() && !anyway && question != m_answered)
            {
                m_st->endBatch(false);
                res.question = question;
                res.message = question;
                res.keepSelection = true;
                return res;
            }
            error = ontoDo(onto, &res, &ctx);
        }
    }
    else if (w0 == QLatin1String("replace") && !buildMode)
    {
        // replace <palette> with <palette> [<cue> [thru <cue>] [, …] | list]:
        // the palette in every look of those cues (none named: the selected
        // one). One undo step.
        r.word();
        const QString usage = tr("replace <palette> with <palette> [<cue> [thru <cue>] | list]");
        const QStringList all = allPaletteNames();
        const QString from = r.name(all);
        const QString with = from.isEmpty() ? QString() : r.word().toLower();
        const QString to = with == QLatin1String("with") ? r.name(all) : QString();
        QSet<quint32> gone;
        quint32 now = QLCPalette::invalidId();
        if (from.isEmpty() || (with == QLatin1String("with") && to.isEmpty() && !r.atEnd()))
            error = r.atEnd() ? usage : tr("Don't know “%1”.").arg(r.src.mid(r.i).trimmed());
        else if (to.isEmpty())
            error = usage;
        else
        {
            // Of the same kind: a colour takes a colour's place. The same
            // name may be a colour and a gobo.
            const PaletteOps *ops = m_doc->paletteOps();
            QStringList was, is;
            for (const QLCPalette *b : m_doc->palettes())
            {
                if (!ops->isManaged(b->id()) || b->name().compare(to, Qt::CaseInsensitive) != 0)
                    continue;
                const QString key = m_st->keyForPalette(b->id());
                is << keyLabel(key);
                for (const QLCPalette *a : m_doc->palettes())
                    if (a->id() != b->id() && ops->isManaged(a->id()) && a->name().compare(from, Qt::CaseInsensitive) == 0
                        && m_st->keyForPalette(a->id()) == key && (gone.isEmpty() || now == b->id()))
                    {
                        gone.insert(a->id());
                        now = b->id();
                    }
            }
            for (const QLCPalette *a : m_doc->palettes())
                if (ops->isManaged(a->id()) && a->name().compare(from, Qt::CaseInsensitive) == 0)
                    was << keyLabel(m_st->keyForPalette(a->id()));
            if (gone.isEmpty())
                error = from.compare(to, Qt::CaseInsensitive) == 0
                            ? tr("That is the same palette.")
                            : tr("“%1” is %2 and “%3” is %4: replace a palette with one of its kind.")
                                  .arg(from, was.value(0), to, is.value(0));
        }
        QList<quint32> cues;
        QString where;
        if (error.isEmpty())
        {
            quint32 listId = invalidId();
            hitCueOf(ctx, &listId);
            const CueList *in = m_st->cueList(listId);
            QString rest = r.src.mid(r.i).trimmed();
            r.i = int(r.src.length());
            if (rest.startsWith(QLatin1String("in "), Qt::CaseInsensitive))
                rest = rest.mid(3).trimmed();
            if (in != nullptr && in->isSubCues() && rest.compare(QLatin1String("list"), Qt::CaseInsensitive) == 0)
                in = m_st->listOfCue(in->subOf);
            if (in == nullptr)
                error = tr("Select a cue list first (or: list \"name\").");
            else if (rest.compare(QLatin1String("list"), Qt::CaseInsensitive) == 0)
            {
                cues = everyCueOf(*in);
                where = in->name;
            }
            else if (!rest.isEmpty() && !readsAsCues(rest))
                error = tr("Don't know “%1”.").arg(rest);
            else if (rest.isEmpty())
            {
                if (m_st->cue(ctx.cue) == nullptr)
                    error = tr("Select a cue first, or say where: replace %1 with %2 list.").arg(from, to);
                else
                    cues = selectedCues(ctx);
            }
            else
                error = cueRange(w0, rest, in, ctx, &cues);
            if (error.isEmpty() && where.isEmpty())
                where = cuesWords(cues);
        }
        if (error.isEmpty())
        {
            int in = 0;
            const int looks = m_st->replacePalettes(cues, gone, now, &in);
            if (looks == 0)
                error = tr("“%1” isn't used in %2.").arg(from, where);
            else
                res.message = tr("%1 is %2 now in %3 of %4").arg(from, to, looks == 1 ? tr("1 look") : tr("%1 looks").arg(looks),
                                                                 cues.count() > 1 && in == 1 ? tr("1 cue")
                                                                 : cues.count() > 1 ? tr("%1 cues").arg(in) : where);
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("swap") && !buildMode)
    {
        // swap <cue> <cue> | swap <groups> [with] <groups> [<cue> [thru <cue>] | list];
        // swap: the two cues selected.
        r.word();
        const QString text = r.src.mid(r.i).trimmed();
        r.i = int(r.src.length());
        const QString usage = tr("swap 1.0.2 1.0.5 | swap Towers Steps [<cue> [thru <cue>] | list]");
        quint32 listId = invalidId();
        hitCueOf(ctx, &listId);
        const CueList *in = m_st->cueList(listId);
        QStringList tokens = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        auto between = [](const QString &w) {
            return w.compare(QLatin1String("with"), Qt::CaseInsensitive) == 0
                   || w.compare(QLatin1String("and"), Qt::CaseInsensitive) == 0;
        };
        QStringList two = tokens;
        for (int k = int(two.count()) - 2; k >= 0; --k)
            if (saysCue(two, k))
                two.removeAt(k);
        if (two.count() == 3 && between(two.at(1)))
            two.removeAt(1);
        const bool selected = tokens.isEmpty() && selectedCues(ctx).count() == 2;
        if (in == nullptr)
            error = tr("Select a cue list first (or: list \"name\").");
        else if (tokens.count() < 2 && !selected)
            error = usage;
        else if (selected || (two.count() == 2 && readsAsCues(two.join(QLatin1Char(' ')))))
        {
            QList<quint32> cues;
            if (selected)
                cues = selectedCues(ctx);
            else
                error = cueRange(w0, two.join(QLatin1Char(' ')), in, ctx, &cues);
            if (error.isEmpty() && cues.count() != 2)
                error = tr("That is the same cue.");
            else if (error.isEmpty() && (m_st->isLook(cues.first()) || m_st->isLook(cues.last())))
                error = tr("swap is for cues and groups. A cue's hits: renumber %1 to H2.").arg(m_st->hitCode(
                    m_st->isLook(cues.first()) ? cues.first() : cues.last()));
            else if (error.isEmpty() && m_st->listOfCue(cues.first()) != m_st->listOfCue(cues.last()))
                error = tr("Two cues of one list, or two sub-cues of one cue.");
            else if (error.isEmpty())
            {
                QString why;
                if (!m_st->swapCues(cues.first(), cues.last(), &why))
                    error = why.isEmpty() ? tr("Couldn't swap them.") : why;
                else
                    res.message = tr("swapped: %1 and %2").arg(cueWords(cues.first()), cueWords(cues.last()));
            }
        }
        else
        {
            // Where one name ends and the next begins, and whether what is
            // left names cues: every way it can be read; two ways need `with`.
            struct Way
            {
                Target a, b;
                QString where;
            };
            QList<Way> ways;
            for (int end = int(tokens.count()); end >= 2; --end)
            {
                const QString where = tokens.mid(end).join(QLatin1Char(' '));
                if (!where.isEmpty() && where.compare(QLatin1String("list"), Qt::CaseInsensitive) != 0 && !readsAsCues(where))
                    continue;
                for (int k = 1; k < end; ++k)
                {
                    const bool said = between(tokens.at(k)) && k + 1 < end;
                    QList<Target> a, b;
                    if (!groupsIn(tokens.mid(0, k).join(QLatin1Char(' ')), &a) || a.count() != 1
                        || !groupsIn(tokens.mid(said ? k + 1 : k, end - (said ? k + 1 : k)).join(QLatin1Char(' ')), &b)
                        || b.count() != 1)
                        continue;
                    ways << Way { a.first(), b.first(), where };
                }
            }
            if (ways.isEmpty())
                error = tr("Don't know “%1”.").arg(text) + QLatin1Char(' ') + usage;
            else if (ways.count() > 1)
            {
                res.needsQuotes = true;
                error = tr("Which two? Put with between them: swap Towers with Steps.");
            }
            else if (ways.first().a == ways.first().b)
                error = tr("Those are the same lights.");
            else
            {
                const Way &way = ways.first();
                QList<quint32> cues;
                QString where;
                if (way.where.compare(QLatin1String("list"), Qt::CaseInsensitive) == 0)
                {
                    if (in->isSubCues())
                        in = m_st->listOfCue(in->subOf);
                    cues = everyCueOf(*in);
                    where = in->name;
                }
                else
                {
                    if (way.where.isEmpty() && m_st->cue(ctx.cue) != nullptr)
                        cues = selectedCues(ctx);       // a hit too
                    else
                        error = cueRange(w0, way.where, in, ctx, &cues);
                    where = cuesWords(cues);
                }
                const QString a = m_st->targetLabel(way.a), b = m_st->targetLabel(way.b);
                const int changed = error.isEmpty() ? m_st->swapTargets(cues, way.a, way.b) : 0;
                if (error.isEmpty() && changed == 0)
                    error = tr("No layer of its own on %1 or %2 in %3.").arg(a, b, where);
                else if (error.isEmpty())
                    res.message = tr("swapped %1 and %2 in %3").arg(a, b, cues.count() == 1 || changed == cues.count()
                                                                             ? where : tr("%1 cues of %2").arg(changed).arg(where));
            }
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("set"))
    {
        // set "Towers" SL SR: a fixture group of them, which keeps up with
        // them -- or, one of that name made so (or an older show's set)
        // already there, its members again. Usable by name from then on.
        r.word();
        QString nm = r.quoted();
        if (nm.isNull() && !r.atEnd())
        {
            // No quotes: a set there is, else the first words after which
            // all the rest are groups (`set Side Towers SL SR`); one word
            // when none are, for the answer.
            auto groupsOnly = [&](Reader rest) {
                const int save = r.i;
                r.i = rest.i;
                const bool any = !targets().isEmpty() && r.atEnd();
                r.i = save;
                return any;
            };
            const int save = r.i;
            nm = r.name(setNames());
            if (nm.isEmpty() || !groupsOnly(r))
            {
                r.i = save;
                nm = r.word();
                const int one = r.i;
                while (!r.atEnd() && !groupsOnly(r))
                    r.word();
                if (r.atEnd())
                    r.i = one;
                else
                    nm = r.src.mid(save, r.i - save).trimmed();
            }
        }
        const QList<Target> ts = targets();
        Target all;
        for (const Target &t : ts)
        {
            Target ex = m_st->expandTarget(t);
            for (quint32 g : ex.groups)
                if (!all.groups.contains(g))
                    all.groups << g;
            for (quint32 f : ex.fixtures)
                if (!all.fixtures.contains(f))
                    all.fixtures << f;
        }
        quint32 have = invalidId();
        for (const GroupSet &gs : m_st->groupSets())
            if (gs.stage == 0 && gs.name.compare(nm, Qt::CaseInsensitive) == 0)
                have = gs.id;
        FixtureGroup *grp = nullptr;
        for (FixtureGroup *g : m_doc->fixtureGroups())
            if (grp == nullptr && g->name().compare(nm, Qt::CaseInsensitive) == 0)
                grp = g;
        if (nm.trimmed().isEmpty() || (all.groups.isEmpty() && all.fixtures.isEmpty()))
            error = tr("set \"name\" <groups> -- e.g. set \"Towers\" SL SR");
        else if (!bothKinds.isEmpty())
            ;       // said below
        else if (!r.atEnd())
            error = tr("Don't know “%1”.").arg(r.peek());
        else if (have != invalidId())
        {
            if (!m_st->setGroupSetMembers(have, all.groups, all.fixtures))
                error = tr("%1 already has those members.").arg(nm);
        }
        else if (grp != nullptr && grp->follows().isEmpty())
            error = tr("There is a fixture group “%1” already, with lights of its own. Use another name.").arg(grp->name());
        else if (grp != nullptr && all.groups.contains(grp->id()))
            error = tr("%1 can't be made of itself.").arg(grp->name());
        else if (grp != nullptr && sameGroups(all.groups, grp->follows())
                 && std::all_of(all.fixtures.begin(), all.fixtures.end(),
                                [grp](quint32 f) { return grp->fixtureList().contains(f); }))
            error = tr("%1 already has those members.").arg(nm);
        else
        {
            groupBefore = ShowTreeController::groupXml(grp);
            const FixtureGroup *made = makeGroup(grp, nm.trimmed(), all);
            if (made == nullptr)
                error = tr("Couldn't make the fixture group.");
            else
                groupMade = made->id();
            if (made != nullptr)
                res.message = grp != nullptr ? tr("fixture group “%1” has those members now").arg(made->name())
                                             : tr("made fixture group “%1”").arg(made->name());
        }
    }
    else if (w0 == QLatin1String("name") || w0 == QLatin1String("rename"))
    {
        // name "Hero": what is selected -- the layer, else the cue, else the
        // song or the cue list whose row it is; "" goes back to a layer's
        // automatic name (its groups). Identity is kept.
        r.word();
        QString nm = r.quoted();
        if (nm.isNull())
        {
            nm = r.src.mid(r.i).trimmed();
            if (nm.isEmpty())           // rename "" says so on purpose
                error = tr("%1 \"New name\". To take the name away: %1 \"\".").arg(w0);
        }
        else if (!r.atEnd())
            error = tr("name \"…\" -- then nothing more");
        const quint32 node = ctx.layer != invalidId() ? ctx.layer : ctx.cue;
        if (error.isEmpty() && ctx.layer == invalidId() && selectedCues(ctx).count() > 1)
            error = oneAtATime(int(selectedCues(ctx).count()));
        else if (error.isEmpty() && node == invalidId() && !ctx.section.isEmpty())
            error = renameSection(QString(), nm);
        else if (error.isEmpty() && node == invalidId() && m_st->cueList(ctx.list) != nullptr
                 && !m_st->isLooks(ctx.list))
            error = renameList(ctx.list, nm);
        else if (error.isEmpty() && node == invalidId())
            error = tr("Select a layer, a cue, a song or a cue list to name.");
        else if (error.isEmpty() && !m_st->renameNode(node, nm.trimmed()))
            error = tr("It is called that already.");
        if (error.isEmpty() && ctx.layer != invalidId())
            res.layer = ctx.layer;
    }
    else if (w0 == QLatin1String("production"))
    {
        // production "name" [current] | production current | production none
        // production ["Old"] rename "New" -- unless one is called all of it.
        r.word();
        auto called = [this](const QString &name) {
            for (const Production &p : m_st->productions())
                if (p.name.compare(name, Qt::CaseInsensitive) == 0)
                    return p.id;
            return invalidId();
        };
        QString from, to;
        const bool renames = called(r.src.mid(r.i).trimmed()) == invalidId() && renameForm(&from, &to);
        const bool inQuotes = !renames && r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        QString nm = renames ? QString() : r.quoted();
        bool makeCurrent = false, none = false;
        if (renames)
        {
            const quint32 id = from.isNull() ? ctx.production : called(from);
            const Production *p = m_st->production(id);
            const QString was = p == nullptr ? QString() : p->name;
            if (to.isNull())
                error = tr("production [\"Old\"] rename \"New\"");
            else if (p == nullptr)
                error = from.isNull() ? tr("Select a production first (or: production \"Old\" rename \"New\").")
                                      : tr("No production “%1” to rename.").arg(from);
            else if (to.trimmed().isEmpty())
                error = tr("A production needs a name: production rename \"New\".");
            else if (was == to.trimmed())
                error = tr("It is called that already.");
            else if (!m_st->renameNode(id, to.trimmed()))
                error = tr("Couldn't rename “%1”.").arg(was);
            else
                res.message = tr("%1 is now “%2”").arg(was, to.trimmed());
            res.keepSelection = true;
        }
        else if (nm.isNull())
        {
            const QString rest = r.src.mid(r.i).trimmed();
            if (rest.compare(QLatin1String("current"), Qt::CaseInsensitive) == 0)
                makeCurrent = true;
            else if (rest.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0)
                none = true;
            else if (rest.endsWith(QLatin1String(" current"), Qt::CaseInsensitive))
            {
                nm = rest.left(rest.length() - 8).trimmed();
                makeCurrent = true;
            }
            else
                nm = rest;
            r.i = int(r.src.length());
        }
        else
        {
            const QString rest = r.src.mid(r.i).trimmed();
            if (rest.compare(QLatin1String("current"), Qt::CaseInsensitive) == 0)
                makeCurrent = true;
            else if (!rest.isEmpty())
                error = tr("production \"name\" [current]");
            r.i = int(r.src.length());
        }
        if (renames)
            ;                                   // done, or said why not
        else if (none)
        {
            if (asked(currentProductionQuestion(invalidId())))
                return res;
            m_st->setCurrentProduction(invalidId());
            res.message = tr("No current production: GO plays the main cue list as it is set.");
        }
        else if (error.isEmpty())
        {
            if (!nm.isEmpty())
            {
                quint32 have = invalidId();
                for (const Production &p : m_st->productions())
                    if (have == invalidId() && p.name.compare(nm, Qt::CaseInsensitive) == 0)
                        have = p.id;
                if (have == invalidId())
                {
                    QStringList others;
                    for (const Production &p : m_st->productions())
                        others << p.name;
                    if (!inQuotes && askFirst(nearQuestion(tr("production"), nm, others), false, &res))
                    {
                        m_st->endBatch(false);
                        return res;
                    }
                    have = m_st->addProduction(nm, Numbering::ShowPartIteration);
                    res.message = tr("New production %1.").arg(nm);
                }
                ctx.production = have;
                ctx.list = invalidId();
                ctx.cue = invalidId();
                ctx.section.clear();
            }
            if (makeCurrent)
            {
                if (m_st->production(ctx.production) == nullptr)
                    error = tr("Select a production first (production \"name\").");
                else
                {
                    if (asked(currentProductionQuestion(ctx.production)))
                        return res;
                    m_st->setCurrentProduction(ctx.production);
                    res.message = tr("%1 is the current production.").arg(m_st->production(ctx.production)->name);
                }
            }
            else if (nm.isEmpty())
                error = tr("production \"name\" [current] | production current | production none");
        }
    }
    else if (w0 == QLatin1String("numbering"))
    {
        // numbering show.part.iteration | hundreds | free | none: the production's.
        r.word();
        const QString how = r.word().toLower();
        const Numbering to = how == QLatin1String("show.part.iteration") ? Numbering::ShowPartIteration
                             : how == QLatin1String("hundreds") ? Numbering::Hundreds
                             : how == QLatin1String("free") || how == QLatin1String("manual") ? Numbering::Manual
                                                                                              : Numbering::None;
        const Production *p = m_st->production(ctx.production);
        if ((to == Numbering::None && how != QLatin1String("none")) || !r.atEnd())
            error = tr("numbering show.part.iteration | hundreds | free | none");
        else if (p == nullptr)
            error = tr("Select a production first (production \"name\").");
        else if (!m_st->setNumbering(p->id, to))
            res.message = tr("%1 is numbered so already").arg(m_st->production(ctx.production)->name);
        else
            res.message = tr("%1: numbering %2").arg(m_st->production(ctx.production)->name,
                                                     how == QLatin1String("manual") ? QStringLiteral("free") : how);
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("main"))
    {
        r.word();
        if (!r.atEnd())
            error = tr("main -- then nothing more");
        else if (m_st->cueList(ctx.list) == nullptr || m_st->isLooks(ctx.list))
            error = tr("Select a cue list first (or: list \"name\").");
        else if (asked(mainListQuestion(ctx.list)))
            return res;
        else
            m_st->setMainList(ctx.list);
    }
    else if (w0 == QLatin1String("list"))
    {
        r.word();
        auto listCalled = [&](const QString &called) {
            quint32 found = invalidId();
            for (const Production &p : m_st->productions())
                for (const CueList &l : p.lists)
                    if (l.name.compare(called, Qt::CaseInsensitive) == 0
                        && (found == invalidId() || p.id == ctx.production))
                        found = l.id;
            return found;
        };
        // list ["Old"] rename "New" -- unless a list is called all of it.
        QString from, to;
        const bool renames = listCalled(r.src.mid(r.i).trimmed()) == invalidId() && renameForm(&from, &to);
        QString nm = renames ? from : r.quoted();
        const bool inQuotes = !nm.isNull();
        if (nm.isNull())
            nm = r.src.mid(r.i).trimmed();
        const quint32 have = nm.isEmpty() ? invalidId() : listCalled(nm);
        if (renames)
        {
            if (to.isNull())
                error = tr("list [\"Old\"] rename \"New\"");
            else if (!from.isNull() && have == invalidId())
                error = tr("No cue list “%1” to rename.").arg(from);
            else
                error = renameList(from.isNull() ? ctx.list : have, to);
        }
        else if (nm.isEmpty())
            error = tr("list \"name\" · list \"Old\" rename \"New\"");
        else if (have != invalidId())
        {
            // There already: select it.
            quint32 prod = invalidId();
            m_st->cueList(have, &prod);
            ctx.production = prod;
            ctx.list = have;
            ctx.cue = invalidId();
            ctx.section.clear();
        }
        else if (m_st->production(ctx.production) == nullptr)
            error = tr("Select a production first (+ Production).");
        else
        {
            QStringList others;
            for (const Production &p : m_st->productions())
                for (const CueList &l : p.lists)
                    if (!l.looks && !l.isSubCues())
                        others << l.name;
            if (!inQuotes && askFirst(nearQuestion(tr("cue list"), nm, others), false, &res))
            {
                m_st->endBatch(false);
                return res;
            }
            ctx.list = m_st->addCueList(ctx.production, nm, ListMode::Tracking);
            if (ctx.list != invalidId())
                res.message = tr("New cue list %1.").arg(nm);
            ctx.cue = invalidId();
            ctx.section.clear();
        }
    }
    else if (list == nullptr && !buildMode
             && (ctx.cue != invalidId() || (w0 != QLatin1String("song") && w0 != QLatin1String("section"))))
    {
        error = tr("Select a cue list first (or: list \"name\").");
    }
    else if (w0 == QLatin1String("convert"))
    {
        // Convert to tracking (§7): the plan first, `convert apply` does it.
        r.word();
        const QString what = r.word().toLower();
        if (!what.isEmpty() && what != QLatin1String("apply"))
            error = tr("convert · convert apply");
        else
        {
            ShowTreeController::ConvertPlan plan = m_st->planConvertToTracking(ctx.list);
            if (!plan.ok)
                error = plan.why;
            else if (what.isEmpty())
            {
                QString html = tr("<b>Convert %1 to tracking</b> — every cue plays as it does now:").arg(list->name.toHtmlEscaped());
                for (const QString &c : plan.changes)
                    html += QStringLiteral("<br>&nbsp;&nbsp;") + c.toHtmlEscaped();
                html += tr("<br><a href=\"ex:convert apply\"><code>convert apply</code></a> does it (one undo step).");
                res.help = html;
                res.message = tr("%1 cue(s) track, %2 value(s) and %3 layer(s) only repeated what tracks in; "
                                 "convert apply does it").arg(plan.tracking).arg(plan.looksRemoved).arg(plan.layersRemoved);
                res.keepSelection = true;
            }
            else if (!m_st->convertToTracking(ctx.list, &plan))
                error = plan.why.isEmpty() ? tr("Couldn't convert.") : plan.why;
            else
                res.message = tr("converted: %1 cue(s) track, %2 value(s) and %3 layer(s) taken out, %4 include(s) "
                                 "made tracking").arg(plan.tracking).arg(plan.looksRemoved).arg(plan.layersRemoved)
                              .arg(plan.includesRemoved);
        }
    }
    else if (w0 == QLatin1String("detach") && r.src.mid(r.i).trimmed().toLower() == QLatin1String("detach list"))
    {
        r.word();
        r.word();
        const QString nm = list->name;
        if (askFirst(tr("Detach %1? Its chaser and its cues' collections become ordinary functions, and the list leaves the Show "
                        "Tree.").arg(nm), unasked, &res))
        {
            m_st->endBatch(false);
            return res;
        }
        if (m_st->detachList(ctx.list) == invalidId())
            error = tr("Couldn't detach %1.").arg(nm);
        else
        {
            res.message = tr("%1 is a plain chaser now (Functions → %2)").arg(nm, nm);
            ctx.list = invalidId();
            ctx.cue = invalidId();
        }
    }
    else if (w0 == QLatin1String("textcolour") || w0 == QLatin1String("textcolor"))
    {
        // textcolour <colour>|#rrggbb|none [list | <cue> [thru <cue>] [, <cue>…]]:
        // the text colour of the cues named (else the selected one), or of
        // the list. One undo step.
        r.word();
        const QString word = r.word();
        QString hex;
        QStringList names;
        for (const TextColour &c : textColours())
            names << c.name.toLower();
        if (word.isEmpty() || !parseTextColour(word, &hex))
            error = tr("textcolour %1|#rrggbb|none [list | <cue> [thru <cue>]]").arg(names.join(QLatin1Char('|')));
        else
        {
            const QString rest = r.src.mid(r.i).trimmed();
            r.i = int(r.src.length());
            const QString shown = hex.isEmpty() ? tr("no colour") : textColourName(hex);
            if (rest.compare(QLatin1String("list"), Qt::CaseInsensitive) == 0)
            {
                // From a sub-cue: its main list.
                const CueList *target = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
                if (target == nullptr || !m_st->setListColour(target->id, hex))
                    res.message = tr("already %1").arg(shown);
                else
                    res.message = tr("%1: %2").arg(target->name, shown);
            }
            else
            {
                QList<quint32> cues;
                error = cueRange(w0, rest, list, ctx, &cues);
                if (error.isEmpty() && !m_st->setCuesColour(cues, hex))
                    res.message = tr("already %1").arg(shown);
                else if (error.isEmpty())
                    res.message = tr("%1: %2").arg(cues.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(cues.count()),
                                                   shown);
            }
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("skip") || w0 == QLatin1String("unskip"))
    {
        // skip [<cue> [thru <cue>]] [, <cue>…]: the cues named (a range in
        // list order), else the selected one. One undo step.
        r.word();
        const bool skip = w0 == QLatin1String("skip");
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        error = cueRange(w0, rest, list, ctx, &cues);
        if (error.isEmpty() && !m_st->setCuesSkipped(cues, skip))
            res.message = skip ? tr("already skipped") : tr("not skipped");
        else if (error.isEmpty())
            res.message = (skip ? tr("skipped %1: GO passes over") : tr("unskipped %1"))
                          .arg(cues.count() == 1 ? QStringLiteral("1 cue") : tr("%1 cues").arg(cues.count()));
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("nomib") || w0 == QLatin1String("allowmib"))
    {
        // nomib [<cue> [thru <cue>]] [, <cue>…] (Q38): don't move in black
        // into the cues named, else the selected one. One undo step.
        r.word();
        const bool no = w0 == QLatin1String("nomib");
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        error = cueRange(w0, rest, list, ctx, &cues);
        const QString n = cues.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(cues.count());
        if (error.isEmpty() && !m_st->setCuesNoMoveInBlack(cues, no))
            res.message = no ? tr("already no move in black") : tr("already moves in black as its list does");
        else if (error.isEmpty())
            res.message = no ? tr("%1: no move in black into it").arg(n)
                             : tr("%1: moves in black as its list does").arg(n);
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("delete") && deletesSong(line, ctx))
    {
        // delete song [<song>] [anyway], or `delete` with a song's row
        // selected: the song and its cues, asked first, as ⌫ on its row.
        r.i = int(r.src.length());
        const QString question = deleteSong(line, &ctx, &res, &error);
        if (!question.isEmpty())
        {
            m_st->endBatch(false);
            res.question = question;
            res.message = question;
            res.keepSelection = true;
            return res;
        }
    }
    else if (w0 == QLatin1String("delete"))
    {
        // delete | delete cue | delete <cue> [thru <cue>] [, …] | delete
        // layer [<groups>, …]. As ⌫ in the tree: it asks only in Operate,
        // undo brings it back.
        r.word();
        const QString what = r.peek().toLower();
        const bool cueWord = what == QLatin1String("cue"), layerWord = what == QLatin1String("layer");
        if (cueWord || layerWord)
            r.word();
        QList<QPair<quint32, quint32>> refs;        // layers to go
        QList<quint32> cues;                        // or cues (or both, both selected)
        bool onlyRow = false;                       // or a target's move
        if (r.atEnd() && !cueWord && !layerWord && !ctx.onRow.isEmpty() && selectedLayers(ctx).isEmpty())
        {
            // A grey layer's row, or a target's move: never its whole cue.
            if (ctx.moveTarget == invalidId())
                error = tr("%1 is carried into this cue from an earlier one, so there is nothing of it here to delete. To stop it "
                           "here: untrack. To delete the cue: delete cue.").arg(ctx.onRow);
            else if (asked(operateQuestion(tr("delete the move %1").arg(ctx.onRow))))
                return res;
            else if (!m_st->deleteTargetMoves(ctx.cue, { ctx.moveTarget }))
                error = tr("Couldn't delete that.");
            else
                res.message = tr("deleted the move %1").arg(ctx.onRow);
            onlyRow = true;
        }
        else if (r.atEnd() && !cueWord)
        {
            refs = selectedLayers(ctx);
            if (!ctx.lights.isEmpty())
            {
                // Lights picked: their layer, or the cue it is in?
                refs.clear();
                Target on;
                for (quint32 id : selectedCues(ctx))
                    if (const quint32 l = layerOnLights(ctx.lights, id, &on); l != invalidId())
                        refs << qMakePair(id, l);
                const QString lights = refs.isEmpty() ? SelectionShape::resolve(m_doc, ctx.lights).words(m_doc)
                                                      : lightsWords(on);
                const QString from = cuesText(selectedCues(ctx));
                if (layerWord && refs.isEmpty())
                    error = tr("There is no layer on %1 in %2.").arg(lights, from);
                else if (refs.isEmpty())
                {
                    if (askFirst(tr("%1 has no layer on %2. Delete all of %1?").arg(from, lights), unasked, &res))
                        error = res.question;
                }
                else if (!layerWord && m_choice == 0)
                {
                    res.question = tr("Delete %1, or only its layer on %2?").arg(from, lights);
                    res.choices = QStringList { selectedCues(ctx).count() == 1 && !m_st->isLook(ctx.cue) ? tr("cue %1").arg(from) : from,
                                                tr("the layer") };
                    error = res.question;
                }
                else if (!layerWord && m_choice == 1)
                    refs.clear();
            }
            else if (!layerWord && !refs.isEmpty())
                cues = ctx.cues;        // cues and layers selected together: both
            if (refs.isEmpty() && layerWord && ctx.lights.isEmpty())
                error = tr("Select a layer first (or: delete layer <groups>).");
        }
        else if (!r.atEnd() && !cueWord && (layerWord || (!r.peek().at(0).isDigit()
                                                          && !ShowTreeController::isHitCode(r.peek()))))
        {
            // A layer of the cue, else a cue by its name: delete Verse.
            const int at = r.i;
            const QString numbers = layerWord ? QString() : namesAsNumbers(r.src.mid(at), ctx);
            const QList<quint32> ids = ownLayers(&error);
            for (quint32 id : ids)
                refs << qMakePair(ctx.cue, id);
            if (!error.isEmpty() && !numbers.isEmpty())
            {
                error.clear();
                refs.clear();
                r.i = at;
            }
        }
        if (error.isEmpty() && refs.isEmpty() && !onlyRow)
        {
            error = cueRange(w0, r.src.mid(r.i), list, ctx, &cues);
            r.i = int(r.src.length());
        }
        if (error.isEmpty() && asked(deleteQuestion(cues, refs)))
            return res;
        if (error.isEmpty() && !refs.isEmpty())
        {
            int gone = 0;
            for (const QPair<quint32, quint32> &ref : refs)
            {
                // A child layer may have gone with its parent already.
                const Cue *c = m_st->cue(ref.first);
                if (c != nullptr && c->layer(ref.second) != nullptr && m_st->removeLayer(ref.first, ref.second))
                    ++gone;
            }
            if (gone == 0)
                error = tr("Couldn't delete that.");
            res.message = refs.count() == 1 ? tr("deleted the layer") : tr("deleted %1 layers").arg(refs.count());
            ctx.layer = invalidId();
            ctx.layers.clear();
        }
        if (error.isEmpty() && !cues.isEmpty())
        {
            res.message = res.message.isEmpty() ? tr("deleted %1").arg(cuesText(cues))
                                                : res.message + QStringLiteral(", ") + cuesText(cues);
            // The selection stays, no cue as well; its own cue going, the next
            // one left (else the one before) -- a sub-cue's cue when all of its go.
            QList<quint32> order;
            int at = -1;
            const quint32 upCue = list->isSubCues() ? list->subOf : invalidId();
            for (const Cue &c : list->cues)
                order << c.id;
            at = int(order.indexOf(ctx.cue));
            const CueList *up = upCue == invalidId() ? nullptr : m_st->listOfCue(upCue);
            const quint32 upId = up == nullptr ? invalidId() : up->id;
            QList<quint32> upOrder;
            if (up != nullptr)
                for (const Cue &c : up->cues)
                    upOrder << c.id;
            for (quint32 id : cues)
                if (m_st->cue(id) != nullptr)
                    m_st->removeCue(id);
            auto left = [&](const QList<quint32> &ids, int from) -> quint32 {
                for (int k = qMax(0, from); k < ids.count(); ++k)
                    if (!cues.contains(ids.at(k)))
                        return ids.at(k);
                for (int k = from - 1; k >= 0; --k)
                    if (!cues.contains(ids.at(k)))
                        return ids.at(k);
                return invalidId();
            };
            const bool stays = ctx.cue == invalidId() ? m_st->cueList(ctx.list) != nullptr
                                                      : at >= 0 && !cues.contains(ctx.cue) && !cues.contains(upCue);
            if (!stays)
            {
                quint32 to = cues.contains(upCue) ? invalidId() : left(order, at);
                if (to == invalidId() && upId != invalidId())
                    to = left(upOrder, int(upOrder.indexOf(upCue)));
                ctx.cue = to;
                ctx.layer = invalidId();
                ctx.layers.clear();
                if (upId != invalidId() && (to == invalidId() || upOrder.contains(to)))
                    ctx.list = upId;
            }
            res.keepSelection = stays;
        }
    }
    else if (w0 == QLatin1String("renumber"))
    {
        // renumber [<cue>] to <number> | renumber song|level [from <n>] [step <n>]
        // renumber hits
        r.word();
        const QString what = r.peek().toLower();
        if (what == QLatin1String("hits"))
        {
            r.word();
            const Cue *c = m_st->cue(ctx.cue);
            const quint32 cueId = c != nullptr && list->looks && c->scope == HitScope::Cue ? c->scopeOf : ctx.cue;
            if (!r.atEnd())
                error = tr("renumber hits -- then nothing more");
            else if (c == nullptr || (list->looks && cueId == ctx.cue))
                error = tr("Select a cue, or one of its hits, first.");
            else if (!m_st->renumberHits(cueId))
                error = m_st->hitsAt(HitScope::Cue, cueId).isEmpty() ? tr("%1 has no hits.").arg(cueText(cueId))
                                                         : tr("Its hits are numbered so already.");
            else
                res.message = tr("%1: its hits are H1, H2, H3…").arg(cueText(cueId));
            res.keepSelection = true;
        }
        else if (what == QLatin1String("song") || what == QLatin1String("level"))
        {
            r.word();
            const bool level = what == QLatin1String("level");
            int start = !level && m_st->listNumbering(list->id) == Numbering::Hundreds ? 0 : 1, step = 1;
            while (!r.atEnd() && error.isEmpty())
            {
                const QString w = r.word().toLower();
                bool ok = false;
                const int n = r.word().toInt(&ok);
                const bool from = w == QLatin1String("from");
                if (!ok || n < (from ? 0 : 1) || (!from && w != QLatin1String("step")))
                    error = tr("renumber %1 [from <number>] [step <number>]").arg(what);
                else
                    (from ? start : step) = n;
            }
            const quint32 cueId = list->isSubCues() && !level ? list->subOf : ctx.cue;
            const CueList *main = cueId == invalidId() ? list : m_st->listOfCue(cueId);
            // The song whose row is selected, else the selected cue's.
            Section song;
            bool found = false;
            if (main != nullptr && !ctx.section.isEmpty())
            {
                for (const Section &sec : m_st->sections(main->id))
                    if (!found && ShowTree::sectionId(sec) == ctx.section)
                    {
                        song = sec;
                        found = true;
                    }
            }
            else if (main != nullptr)
                found = m_st->sectionOfCue(cueId, &song);
            QString why;
            if (!error.isEmpty())
                ;
            else if (level && (cueId == invalidId() || list->looks))
                error = tr("Select a cue first: its level is renumbered.");
            else if (level)
            {
                const int n = int(m_st->renumberLevelPlan(cueId, start, step, &why).count());
                if (n > 0 && asked(listeningQuestion(n)))
                    return res;
                if (n == 0 || !m_st->renumberLevel(cueId, start, step, &why))
                    error = why.isEmpty() ? tr("The level is numbered so already.") : why;
                else
                    res.message = tr("%1's level: %2 numbers changed").arg(cueText(cueId)).arg(n);
            }
            else if (!found)
                error = tr("Select a song or a cue in it first.");
            else
            {
                const int n = int(m_st->renumberSongPlan(main->id, song, start, step, true, &why).count());
                if (n > 0 && asked(listeningQuestion(n)))
                    return res;
                if (n == 0 || !m_st->renumberSong(main->id, song, start, step, true, &why))
                    error = why.isEmpty() ? tr("The song is numbered so already.") : why;
                else
                    res.message = tr("%1: %2 numbers changed").arg(sectionTitle(song)).arg(n);
            }
            res.keepSelection = true;
        }
        else
        {
            QString rest = r.src.mid(r.i).trimmed();
            r.i = int(r.src.length());
            static const QRegularExpression form(QStringLiteral("^(?:(%1(?:\\.H\\d+)?|H\\d+)\\s+)?to\\s+(\\S+)$").arg(cueCodePattern()),
                                                 QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch m = form.match(rest);
            QList<quint32> cues;
            if (!m.hasMatch())
                error = tr("renumber [<cue>] to <number> | renumber song");
            else
                error = cueRange(w0, m.captured(1), list, ctx, &cues);
            if (error.isEmpty() && cues.count() > 1)
                error = oneAtATime(cues.count());
            if (error.isEmpty() && m_st->isLook(cues.first()))
            {
                // renumber 1.1.2.H3 to H1 (or to 1.1.2.H1): its number at its cue.
                const quint32 hit = cues.first();
                const QString was = cueText(hit);
                const QString own = m_st->hitCode(hit);
                const QString to = m.captured(2);
                const int h = int(to.lastIndexOf(QLatin1Char('H'), -1, Qt::CaseInsensitive));
                QString why;
                if (own.isEmpty())
                    error = tr("Only a cue's hit has a number: this one goes by its name.");
                else if (!ShowTreeController::isHitCode(to)
                         || (h > 0 && to.left(h) != own.left(own.lastIndexOf(QLatin1Char('H')))))
                    error = tr("A hit's number is H1, H2…: renumber %1 to H%2").arg(own).arg(m_st->cue(hit)->hitNo + 1);
                else if (to.mid(h + 1).toInt() == m_st->cue(hit)->hitNo)
                    error = tr("It has that number already.");
                else if (!m_st->setHitNumber(hit, to.mid(h + 1).toInt(), &why))
                    error = why;
                else
                    res.message = tr("%1 is now %2").arg(was, cueText(hit));
                res.keepSelection = true;
            }
            else if (error.isEmpty())
            {
                Cue cue = *m_st->cue(cues.first());
                const QString was = cueText(cue.id);
                cue.number = m.captured(2);
                // Sub-cue 4.S2 keeps only its own part, 2 (to 4.S5, 4.5 or 5).
                const CueList *in = m_st->listOfCue(cue.id);
                const quint32 inId = in->id;
                QString why;
                // In a song, to 5: 1.0.2 is 1.0.5 then.
                if (!in->isSubCues())
                {
                    const QString to = numberHere(cue.number, *in, ctx, &why, true, cue.id);
                    cue.number = to.isEmpty() ? cue.number : to;
                }
                else
                    cue.number = m_st->ownNumber(cue.id, cue.number);
                if (!why.isEmpty())
                    error = why;
                else if (cue.number == m_st->cue(cue.id)->number)
                    error = tr("It has that number already.");
                else if (!m_st->setCue(cue, &why))
                    error = why.isEmpty() ? tr("Couldn't renumber it.") : why;
                else
                {
                    res.message = tr("%1 is now %2").arg(was, cueText(cue.id));
                    ctx.list = inId;
                    ctx.cue = cue.id;
                    ctx.layer = invalidId();
                }
            }
        }
    }
    else if (w0 == QLatin1String("move"))
    {
        r.i = int(r.src.length());
        error = tr("move 1.0.3 after 1.0.7, move 1.0.3 thru 1.0.5 before 1.0.2 · move layer Towers to 1.0.5");
    }
    else if (w0 == QLatin1String("note"))
    {
        // note text | note <cue> "text" | note "": the cue's own note.
        r.word();
        const QString rest = r.src.mid(r.i).trimmed();
        r.i = int(r.src.length());
        static const QRegularExpression form(QStringLiteral("^(%1(?:\\.[Hh]\\d+)?|[Hh]\\d+)\\s+\"(.*)\"$").arg(cueCodePattern()));
        const QRegularExpressionMatch m = form.match(rest);
        // note list "text" | note song "text": the list's own, or its song's.
        static const QRegularExpression ofList(QStringLiteral("^(list|song)\\s+\"(.*)\"$"),
                                               QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch of = ofList.match(rest);
        QString text = m.hasMatch() ? m.captured(2) : of.hasMatch() ? of.captured(2) : rest;
        if (!m.hasMatch() && !of.hasMatch() && text.length() >= 2 && text.startsWith(QLatin1Char('"')) && text.endsWith(QLatin1Char('"')))
            text = text.mid(1, text.length() - 2);
        QList<quint32> cues;
        // note 2 dancers enter, with a cue 2: its note, or this one's?
        static const QRegularExpression maybe(QStringLiteral("^(%1(?:\\.[Hh]\\d+)?|[Hh]\\d+)\\s+([^\"].*)$").arg(cueCodePattern()));
        const QRegularExpressionMatch two = maybe.match(rest);
        if (two.hasMatch() && cueRange(w0, two.captured(1), list, ctx, &cues).isEmpty())
        {
            error = tr("Is %1 the cue, or part of the note? Use quotes: note %1 \"%2\", or note \"%3\"")
                .arg(two.captured(1), two.captured(2), rest);
            res.needsQuotes = true;
        }
        else if (rest.isEmpty())
            error = tr("note <text> | note <cue> \"text\" | note \"\" takes it away");
        else if (!of.hasMatch())
            error = cueRange(w0, m.hasMatch() ? m.captured(1) : QString(), list, ctx, &cues);
        if (error.isEmpty() && cues.count() > 1)
            error = oneAtATime(cues.count());
        if (error.isEmpty() && of.hasMatch())
        {
            const CueList *l = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
            const bool ofSong = of.captured(1).toLower() == QLatin1String("song");
            const QList<Section> song = ofSong && !l->looks ? songsCalled(l->id, QString(), ctx) : QList<Section>();
            if (l->looks)
                error = tr("Select a cue list first (or: list \"name\").");
            else if (ofSong && song.isEmpty())
                error = tr("Select a song or a cue in it first.");
            else
            {
                const QString name = ofSong ? sectionTitle(song.first()) : l->name;
                if (ofSong)
                    m_st->setSectionNote(l->id, song.first(), text);
                else
                    m_st->setListNote(l->id, text);
                res.message = text.trimmed().isEmpty() ? tr("no note on %1").arg(name) : tr("note on %1").arg(name);
            }
        }
        else if (error.isEmpty())
        {
            Cue cue = *m_st->cue(cues.first());
            const bool same = cue.note == text;
            cue.note = text;
            if (!same)
                m_st->setCue(cue);
            res.message = text.isEmpty() ? tr("no note on %1").arg(cueText(cue.id)) : tr("note on %1").arg(cueText(cue.id));
        }
        res.keepSelection = true;
    }
    else if (selectedCues(ctx).count() > 1
             && (QStringList({ "target", "link", "include", "use", "add", "remove" }).contains(w0)
                 || (w0 == QLatin1String("loop") && !r.src.contains(QLatin1String(" thru "), Qt::CaseInsensitive))
                 || (w0 == QLatin1String("reusable") && ctx.layer == invalidId())
                 || (w0 == QLatin1String("timeline") && r.src.section(QLatin1Char(' '), 1, 1).compare(QLatin1String("follow"),
                                                                                              Qt::CaseInsensitive) != 0)
                 || (w0 == QLatin1String("sub") && r.src.simplified().section(QLatin1Char(' '), 1, 1).toLower() != QLatin1String("of"))))
    {
        // One cue's by nature: never quietly just one of those selected.
        error = oneAtATime(int(selectedCues(ctx).count()));
    }
    else if (w0 == QLatin1String("target"))
    {
        // target <name> to <mark | area | home | off stage>, in the selected cue.
        r.word();
        const QString rest = r.src.mid(r.i).trimmed();
        r.i = int(r.src.length());
        const MonitorProperties *mp = m_doc->monitorProperties();
        struct Reading { quint32 target; QString place; StagePoints::Point point; };
        QList<Reading> readings;
        QString who, where;             // a name that is there, for what is wrong
        static const QRegularExpression toWord(QStringLiteral("\\sto(?:\\s+|$)"), QRegularExpression::CaseInsensitiveOption);
        auto bare = [](QString s) {
            s = s.trimmed();
            return s.length() >= 2 && s.startsWith(QLatin1Char('"')) && s.endsWith(QLatin1Char('"')) ? s.mid(1, s.length() - 2) : s;
        };
        // "to" can be in a name too: every place it could split the line.
        for (auto it = toWord.globalMatch(rest); it.hasNext();)
        {
            const QRegularExpressionMatch m = it.next();
            const QString name = bare(rest.left(m.capturedStart())), place = bare(rest.mid(m.capturedEnd()));
            const bool quotedPlace = place != rest.mid(m.capturedEnd()).trimmed();
            for (const StageTarget *t : mp->stageTargets())
            {
                if (t->name().trimmed().compare(name, Qt::CaseInsensitive) != 0)
                    continue;
                who = t->name();
                where = place;
                bool isPoint = false;
                for (const StagePoints::Point &p : StagePoints::all(mp, t->id()))
                    if (p.name.compare(place, Qt::CaseInsensitive) == 0)
                    {
                        readings << Reading{ t->id(), p.name, p };
                        isPoint = true;
                    }
                static const QStringList off { "off stage", "offstage", "off" };
                if (!isPoint && !quotedPlace && place.compare(QLatin1String("home"), Qt::CaseInsensitive) == 0)
                    readings << Reading{ t->id(), QStringLiteral("home"), {} };
                else if (!isPoint && !quotedPlace && off.contains(place.toLower()))
                    readings << Reading{ t->id(), QStringLiteral("off stage"), {} };
            }
        }
        const CueList *in = m_st->listOfCue(ctx.cue);
        if (in == nullptr)
            error = tr("Select a cue first.");
        else if (in->looks)
            error = tr("A hit doesn't move targets. Select a cue.");
        else if (readings.isEmpty() && who.isEmpty())
        {
            QStringList names;
            for (const StageTarget *t : mp->stageTargets())
                names << t->name();
            names.sort(Qt::CaseInsensitive);
            const QRegularExpressionMatch m = toWord.match(rest);
            if (!m.hasMatch() || names.isEmpty())
                error = names.isEmpty() ? tr("This show has no stage targets yet.")
                                        : tr("target <name> to <place>, for example target %1 to DSC").arg(names.first());
            else
                error = tr("No stage target called %1. There are: %2.").arg(bare(rest.left(m.capturedStart())),
                                                                            names.join(QStringLiteral(", ")));
        }
        else if (readings.isEmpty())
        {
            QStringList names;
            for (const StagePoints::Point &p : StagePoints::all(mp))
                if (p.name.compare(who, Qt::CaseInsensitive) != 0)
                    names << p.name;
            error = where.isEmpty() ? tr("Where to? %1, home or off stage.").arg(names.join(QStringLiteral(", ")))
                                    : tr("No place called %1. There are: %2, home and off stage.")
                                          .arg(where, names.join(QStringLiteral(", ")));
        }
        else if (readings.size() > 1)
        {
            // Two targets of one name can't be told apart by quotes.
            const QString one = mp->stageTarget(readings.first().target)->name();
            const QString other = mp->stageTarget(readings.last().target)->name();
            if (one.compare(other, Qt::CaseInsensitive) == 0)
                error = tr("More than one place in the show is called that: rename one of them first.");
            else
            {
                error = tr("Which one? Use quotes: target \"%1\" to \"%2\", or target \"%3\" to \"%4\"")
                            .arg(one, readings.first().place, other, readings.last().place);
                res.needsQuotes = true;
            }
        }
        else
        {
            const Reading &go = readings.first();
            const quint32 id = go.target;
            const quint32 cueId = ctx.cue;
            const bool moved = !go.point.name.isEmpty() ? m_st->moveTargetTo(cueId, id, go.point.pos)
                               : go.place == QLatin1String("home") ? m_st->sendTargetsHome(cueId, { id })
                                                                   : m_st->sendTargetOffStage(cueId, id);
            const QString did = m_st->targetMoveText(
                id, ShowTreeController::targetState(mp->stageTarget(id), m_st->cueBlocking(cueId)));
            res.message = moved ? tr("%1 in %2: %3").arg(did, cueText(cueId), m_st->targetMoveReachText(cueId, { id }))
                                : tr("%1 already: nothing changed").arg(did);
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("needswork"))
    {
        r.word();
        const bool on = r.peek().toLower() != QLatin1String("off");
        if (!on)
            r.word();
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        error = cueRange(w0, rest, list, ctx, &cues);
        if (error.isEmpty())
        {
            m_st->setCuesNeedsWork(cues, on);
            res.message = on ? tr("Needs work: %1").arg(cuesText(cues)) : tr("Needs work cleared: %1").arg(cuesText(cues));
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("timecode") || w0 == QLatin1String("called"))
    {
        // timecode <hh:mm:ss:ff>|none [<cue>] · called [at] <m:ss.s>|none [<cue>]
        r.word();
        const bool tc = w0 == QLatin1String("timecode");
        if (!tc && r.peek().toLower() == QLatin1String("at"))
            r.word();
        const QString time = r.word();
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        const bool follows = tc && time.compare(QLatin1String("follow"), Qt::CaseInsensitive) == 0;
        const QString off = rest.trimmed().toLower();
        const CueList *main = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
        if (follows && !off.isEmpty() && off != QLatin1String("off") && off != QLatin1String("on"))
            error = tr("timecode follow [off]");
        else if (follows && main->looks)
            error = tr("Select a cue list first (or: list \"name\").");
        else if (follows)
        {
            const quint32 id = main->id;
            const QString name = main->name;
            const bool on = off != QLatin1String("off");
            const bool clock = on && m_st->setListTimecodeClock(id, TimecodeClock::Incoming);
            const bool changed = m_st->setListFollowTimecode(id, on);
            res.message = on ? (clock || changed ? tr("%1 follows the incoming timecode: cues with a time go on at it")
                                                 : tr("%1 already follows the incoming timecode")).arg(name)
                             : (changed ? tr("%1: every cue waits for GO") : tr("%1 already waits for GO")).arg(name);
        }
        const int fps = m_doc->timecodeSource() != nullptr ? m_doc->timecodeSource()->fps() : 30;
        qint32 ms = -1;
        const bool none = time.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0;
        QList<quint32> cues;
        if (follows)
            ;                                   // done, or said why not
        else if (!none && !(tc ? TimecodeCues::parse(time, fps, &ms) : Rehearsal::parseTime(time, &ms)))
            error = tc ? tr("timecode <hh:mm:ss:ff> | none [<cue>] | follow [off], for example timecode 00:01:23:10")
                       : tr("called at <m:ss.s> | none [<cue>], for example called at 1:02.5");
        else
            error = cueRange(w0, rest, list, ctx, &cues);
        if (error.isEmpty() && cues.count() > 1)
            error = oneAtATime(cues.count());
        const CueList *in = error.isEmpty() && !follows ? m_st->listOfCue(cues.first()) : nullptr;
        if (in != nullptr && (in->looks || in->isSubCues()))
            error = tr("Only a cue list's own cues have a time (not a hit or a sub-cue).");
        if (error.isEmpty() && !follows)
        {
            const quint32 id = cues.first();
            const bool listFollows = in->followTimecode;    // in: gone after the edit
            if (tc)
                m_st->setCueTimecode(id, ms);
            else
                m_st->setCueCalledAt(id, ms);
            if (none)
                res.message = tc ? tr("%1: no timecode").arg(cueText(id)) : tr("%1: not called").arg(cueText(id));
            else if (tc)
                res.message = tr("%1 at timecode %2").arg(cueText(id), TimecodeCues::format(ms, fps));
            else
                res.message = tr("%1 called at %2").arg(cueText(id), CueListClip::formatTime(ms));
            if (tc && !none && !listFollows)
                res.message += tr(" — the list doesn't follow timecode yet (timecode follow)");
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("add") || w0 == QLatin1String("remove"))
    {
        // add <groups> [to <layer>] · remove <groups> [from <layer>]
        r.word();
        const bool adding = w0 == QLatin1String("add");
        Target all;
        for (const Target &t : targets())
        {
            all.groups += t.groups;
            all.sets += t.sets;
            all.fixtures += t.fixtures;
        }
        quint32 lid = invalidId();
        const Cue *c = m_st->cue(ctx.cue);
        if (all.isEmpty())
            error = r.atEnd() ? (adding ? tr("add <groups> [to <layer>]") : tr("remove <groups> [from <layer>]"))
                              : tr("No group, set or fixture “%1”. Tab lists them.").arg(r.peek());
        else if (c == nullptr)
            error = tr("Select a cue first.");
        else if (r.atEnd())
        {
            lid = ctx.layer;
            if (lid == invalidId())
                error = adding ? tr("Select a layer first (or: add <groups> to <layer>).")
                               : tr("Select a layer first (or: remove <groups> from <layer>).");
        }
        else if (r.peek().toLower() != (adding ? QLatin1String("to") : QLatin1String("from")))
            error = tr("Don't know “%1”.").arg(r.peek());
        else
        {
            r.word();
            const QList<quint32> ids = ownLayers(&error);
            if (error.isEmpty() && ids.count() != 1)
                error = tr("Name one layer.");
            if (error.isEmpty())
                lid = ids.first();
        }
        const Layer *l = error.isEmpty() ? c->layer(lid) : nullptr;
        if (error.isEmpty() && (l == nullptr || l->target.isOpaque()))
            error = tr("That layer has no groups: it plays a function.");
        if (error.isEmpty() && adding)
        {
            if (!m_st->addToLayer(ctx.cue, lid, all.groups, all.fixtures, all.sets))
                error = l->parent != invalidId() ? tr("Couldn't add that: a child layer stays inside its parent.")
                                                 : tr("The layer has that already.");
        }
        else if (error.isEmpty())
        {
            Target t = l->target;
            const QString name = m_st->targetLabel(all);
            for (quint32 g : all.groups)
                t.groups.removeAll(g);
            for (quint32 s : all.sets)
                t.sets.removeAll(s);
            for (quint32 f : all.fixtures)
                t.fixtures.removeAll(f);
            if (t == l->target)
                error = tr("%1 is not in that layer by name.").arg(name);
            else if (t.isEmpty())
                error = tr("That would leave the layer empty: delete layer takes it away.");
            else if (!m_st->setLayerTarget(ctx.cue, lid, t, tr("Remove %1 from layer").arg(name)))
                error = tr("Couldn't remove that: a child layer is on it.");
        }
        if (error.isEmpty())
            res.layer = lid;
    }
    else if (w0 == QLatin1String("timeline"))
    {
        /* timeline play ["<show>"] [from <place>] | stop | jump <place> |
           none | follow [off]: the selected cue's timeline action (main
           cues), or the list following the Show timeline. One undo step. */
        r.word();
        const QString what = r.word().toLower();
        const CueList *target = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
        const Cue *c = m_st->cue(ctx.cue);
        const QString usage = tr("timeline play [\"<show>\"] [from <marker>] · timeline stop · timeline jump <marker> · "
                                 "timeline none · timeline follow [off]");
        auto unquote = [](QString t) {
            t = t.trimmed();
            if (t.length() >= 2 && t.startsWith(QLatin1Char('"')) && t.endsWith(QLatin1Char('"')))
                t = t.mid(1, t.length() - 2).trimmed();
            return t;
        };
        if (what == QLatin1String("follow"))
        {
            const QString off = r.word().toLower();
            if (target == nullptr || target->looks || !r.atEnd()
                || (!off.isEmpty() && off != QLatin1String("off") && off != QLatin1String("on")))
                error = target == nullptr || target->looks ? tr("A Hits section has no timeline.") : usage;
            else if (off == QLatin1String("off"))
            {
                if (!m_st->setListFollowTimecode(target->id, false))
                    res.message = tr("%1 already waits for GO").arg(target->name);
                else
                    res.message = tr("%1: every cue waits for GO").arg(target->name);
            }
            else
            {
                const bool clock = m_st->setListTimecodeClock(target->id, TimecodeClock::Timeline);
                const bool follow = m_st->setListFollowTimecode(target->id, true);
                res.message = clock || follow ? tr("%1 follows the Show timeline: cues with a time go on at it")
                                                .arg(target->name)
                                              : tr("%1 already follows the Show timeline").arg(target->name);
            }
        }
        else if (what != QLatin1String("play") && what != QLatin1String("stop") && what != QLatin1String("jump")
                 && what != QLatin1String("none") && what != QLatin1String("clear"))
            error = usage;
        else if (c == nullptr || list->looks || list->isSubCues())
            error = list->looks ? tr("A hit has no timeline action.")
                  : list->isSubCues() ? tr("A sub-cue has no timeline action: give it to its cue.")
                                      : tr("Select a cue first.");
        else if (what == QLatin1String("stop") || what == QLatin1String("none") || what == QLatin1String("clear"))
        {
            const bool stop = what == QLatin1String("stop");
            if (!r.atEnd())
                error = usage;
            else if (!m_st->setCueTimelineAction(c->id, stop ? TimelineAction::Stop : TimelineAction::None))
                res.message = stop ? tr("already stops the timeline") : tr("no timeline action");
            else
                res.message = stop ? tr("cue %1 stops the timeline").arg(m_st->cueNumber(*list, list->indexOf(c->id)))
                                   : tr("cue %1: no timeline action").arg(m_st->cueNumber(*list, list->indexOf(c->id)));
        }
        else
        {
            const bool play = what == QLatin1String("play");
            QString rest = r.src.mid(r.i).trimmed();
            r.i = int(r.src.length());
            if (!play && rest.startsWith(QLatin1String("to "), Qt::CaseInsensitive))
                rest = rest.mid(3).trimmed();
            // play ["<show>"] [from <place>]: a Show by name first.
            quint32 showId = invalidId();
            QString place = rest;
            if (play)
            {
                static const QRegularExpression fromWord(QStringLiteral("(^|\\s)from(\\s|$)"),
                                                         QRegularExpression::CaseInsensitiveOption);
                const QRegularExpressionMatch m = fromWord.match(rest);
                const QString head = unquote(m.hasMatch() ? rest.left(m.capturedStart()) : rest);
                place = m.hasMatch() ? rest.mid(m.capturedEnd()) : QString();
                if (!head.isEmpty())
                {
                    for (Function *f : m_doc->functionsByType(Function::ShowType))
                        if (f->name().compare(head, Qt::CaseInsensitive) == 0)
                            showId = f->id();
                    // Not a Show: `timeline play Song 1` is a place.
                    if (showId == invalidId() && !m.hasMatch())
                        place = head;
                    else if (showId == invalidId())
                        error = tr("No Show “%1”.").arg(head);
                }
            }
            place = unquote(place);
            if (error.isEmpty() && !play && place.isEmpty())
                error = tr("timeline jump <marker | song | time>");
            if (error.isEmpty())
            {
                // Checked now when the Show is known: a place it doesn't have.
                TimelineCues *tc = m_doc->timelineCues();
                QString why;
                Show *show = tc != nullptr ? tc->showFor(showId) : nullptr;
                quint32 ms = 0;
                if (show != nullptr && !TimelineCues::resolvePlace(show, place, &ms, &why))
                    error = why.left(1).toUpper() + why.mid(1) + QLatin1Char('.');
            }
            if (error.isEmpty())
            {
                const TimelineAction a = play ? TimelineAction::Play : TimelineAction::Jump;
                if (!m_st->setCueTimelineAction(c->id, a, showId, place))
                    res.message = tr("no change");
                else
                {
                    Cue shown = *m_st->cue(c->id);
                    res.message = m_doc->timelineCues() != nullptr ? m_doc->timelineCues()->describe(shown)
                                                                   : QString();
                }
            }
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("mib"))
    {
        // mib on|off|show [list] (Q38): the list's move in black. From a
        // sub-cue: its main list. One undo step.
        r.word();
        const QString what = r.word().toLower();
        const QString tail = r.word().toLower();
        const CueList *target = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
        auto said = [this](const CueList *l) {
            const MoveInBlack m = m_st->listMoveInBlack(l->id);
            const bool show = m_st->showMoveInBlack();
            return m == MoveInBlack::On ? tr("%1: move in black On (the show's is %2)")
                                          .arg(l->name, show ? tr("on") : tr("off"))
                 : m == MoveInBlack::Off ? tr("%1: move in black Off (the show's is %2)")
                                           .arg(l->name, show ? tr("on") : tr("off"))
                 : tr("%1: move in black as the show's (%2)").arg(l->name, show ? tr("on") : tr("off"));
        };
        if (target == nullptr || target->looks)
            error = tr("A Hits section has no move in black.");
        else if (what.isEmpty())
            res.message = said(target);
        else if ((what != QLatin1String("on") && what != QLatin1String("off") && what != QLatin1String("show")
                  && what != QLatin1String("default"))
                 || (!tail.isEmpty() && tail != QLatin1String("list")) || !r.atEnd())
            error = tr("mib on|off|show [list]");
        else
        {
            const MoveInBlack m = what == QLatin1String("on") ? MoveInBlack::On
                                : what == QLatin1String("off") ? MoveInBlack::Off : MoveInBlack::Show;
            m_st->setListMoveInBlack(target->id, m);
            res.message = said(target);
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("cue"))
    {
        r.word();
        QString w1 = r.peek().toLower();
        if (w1 != QLatin1String("look"))
            ctx.cues.clear();       // it names its cue
        static const QRegularExpression number(QStringLiteral("^%1$").arg(cueCodePattern()));
        if (w1 == QLatin1String("look"))
        {
            r.word();
            error = ctx.cue == invalidId() ? tr("Select a cue first.") : inCues([&]() { return assigns({}); });
        }
        else if (w1 == QLatin1String("+") || w1 == QLatin1String("new"))
        {
            r.word();
            const QString before = r.src.left(r.i);
            // cue + after 1.0.4, cue + "Verse" before 1.0.4: there, as copy
            // and move take it.
            NewCueAt to;
            QString left = r.src.mid(r.i);
            error = takeNewCuePlace(&left, before, ctx, &to);
            if (!error.isEmpty())
            {
                res.needsQuotes = true;             // the answer is whole
                r.i = int(r.src.length());
            }
            else if (to.anchor != invalidId())
            {
                r.src = before + QLatin1Char(' ') + left;
                list = m_st->listOfCue(to.anchor);
                ctx.list = list->id;
                ctx.cue = to.anchor;
                ctx.section.clear();
            }
            const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
            const QString nm = r.freeName(modesOnly);
            if (!inQuotes && !nm.isNull() && (readsAsLook(nm) || nm.contains(QLatin1Char('"'))))
                return clash(before, nm);
            // From a sub-cue: the next main cue after its cue (sub makes
            // another sub-cue).
            if (list->isSubCues())
                if (const CueList *main = m_st->listOfCue(list->subOf))
                {
                    ctx.cue = list->subOf;
                    ctx.list = main->id;
                    list = main;
                }
            // With a song selected, at its end, as + Cue there.
            int at = ctx.cue == invalidId() ? int(list->cues.count()) - 1 : list->indexOf(ctx.cue);
            Section song;
            if (ctx.cue == invalidId() && dirOf(ctx).list == list->id && sectionOf(dirOf(ctx), &song))
                at = song.last;
            const quint32 empty = m_st->emptySongCue(ctx.list, at);
            const QString by = to.anchor == invalidId() ? QString() : cueText(to.anchor);
            if (error.isEmpty() && to.word == QLatin1String("before"))
            {
                // In that one's song, by a number that changes no other cue.
                const ShowTreeController::Insertion in =
                    m_st->pasteInsertion(1, to.anchor, false, ShowTreeController::MakeRoom, &error);
                const QString number = (in.others.isEmpty() ? in.numbers : in.points).value(0);
                if (number.isEmpty() && error.isEmpty())
                    error = tr("No number is free before %1: renumber song makes room.").arg(by);
                if (error.isEmpty())
                    ctx.cue = m_st->addCueNumbered(ctx.list, number, nm);
            }
            else if (error.isEmpty())
                ctx.cue = m_st->addCue(ctx.list, at, nm);
            if (error.isEmpty())
                error = ctx.cue == invalidId() ? tr("Couldn't add a cue.") : modeWords();
            if (error.isEmpty() && ctx.cue == empty && to.word != QLatin1String("before"))
                res.message = tr("cue %1 is the song's first: the empty one it came with").arg(cueWords(ctx.cue));
            else if (error.isEmpty())
                res.message = to.word.isEmpty() ? tr("New cue %1").arg(cueText(ctx.cue))
                              : (to.word == QLatin1String("after") ? tr("New cue %1, after %2") : tr("New cue %1, before %2"))
                                    .arg(cueText(ctx.cue), by);
        }
        else if (number.match(w1).hasMatch())
        {
            r.word();
            // cue 2 "name", cue 2 rename "name": quotes only for a name that
            // reads as a command (`cue 2 dup`, `cue 2 colour Blue`).
            const bool renames = r.peek().toLower() == QLatin1String("rename");
            if (renames)
                r.word();
            const QString before = r.src.left(r.i);
            const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
            const QString nm = renames ? r.restName() : r.freeName(modesOnly);
            // cue 1.0.9 after 1.0.4: its number is its place already.
            static const QRegularExpression place(QStringLiteral("^(?:after|before)\\s+(.*)$"), QRegularExpression::CaseInsensitiveOption);
            if (const QRegularExpressionMatch m = place.match(nm); !inQuotes && !renames && m.hasMatch() && readsAsCues(m.captured(1)))
            {
                QList<quint32> there;
                m_st->endBatch(false);
                res.message = (cueRange(w0, w1, list, ctx, &there).isEmpty() ? tr("To put cue %1 there: move %1 %2.")
                                                                             : tr("A cue's number is its place: cue %1, or cue + %2."))
                                  .arg(w1, nm);
                res.needsQuotes = true;
                return res;
            }
            if (!inQuotes && !renames && !nm.isNull() && readsAsCommand(nm))
            {
                clash(before, nm);
                QList<quint32> there;
                if (!cueRange(w0, w1, list, ctx, &there).isEmpty())     // nothing to do it on
                    res.message.prepend(tr("There is no cue %1 here.").arg(w1) + QLatin1Char(' '));
                return res;
            }
            // In a song: 2.3 is its 1.2.3, there or to be made.
            QString why;
            const QString given = w1;
            w1 = numberHere(w1, *list, ctx, &why, !renames);
            int idx = indexOfNumber(*list, w1);
            // A sub-cue by its number ("4.S2", or "4.2" when no cue has it).
            quint32 subId = invalidId(), subList = invalidId();
            {
                const CueList *main = list;
                if (list->isSubCues())
                    main = m_st->listOfCue(list->subOf);
                if (main != nullptr && main != list)
                    idx = indexOfNumber(*main, w1);
                if (main != nullptr && idx < 0)
                    for (const Production &p : m_st->productions())
                        for (const CueList &s : p.lists)
                            if (s.isSubCues() && main->indexOf(s.subOf) >= 0)
                                for (int k = 0; k < s.cues.count(); ++k)
                                    if (answersTo(m_st->cueNumber(s, k), w1))
                                    {
                                        subId = s.cues.at(k).id;
                                        subList = s.id;
                                    }
                if (main != nullptr && main != list)
                {
                    ctx.list = main->id;
                    list = main;
                }
            }
            QString was;                    // the name an existing cue had
            if (!why.isEmpty())
                error = why;
            else if (renames && (nm.isNull() || (subId == invalidId() && idx < 0)))
                error = nm.isNull() ? tr("cue <number> rename \"New\"") : tr("No cue %1 in this list.").arg(w1);
            else if (subId != invalidId())
            {
                was = m_st->cue(subId)->name;
                ctx.list = subList;
                ctx.cue = subId;
                if (!nm.isNull() && nm != m_st->cue(subId)->name)
                    m_st->renameNode(subId, nm);
            }
            else if (idx < 0 && isSubCueCode(w1))
                error = tr("No sub-cue %1 in this list. On its cue, sub \"name\" makes one.").arg(w1);
            else if (idx < 0)
            {
                const quint32 empty = m_st->emptySongCue(ctx.list, w1);
                const QString old = empty == invalidId() ? QString() : cueWords(empty);
                ctx.cue = m_st->addCueNumbered(ctx.list, w1, nm);
                if (ctx.cue != invalidId() && ctx.cue == empty)
                    res.message = tr("cue %1 is the song's first, in place of the empty %2").arg(cueWords(ctx.cue), old);
                else
                    res.message = tr("New cue %1").arg(cueText(ctx.cue));
            }
            else
            {
                ctx.cue = list->cues.at(idx).id;
                was = list->cues.at(idx).name;
                if (!nm.isNull() && nm != was)
                    m_st->renameNode(ctx.cue, nm);
            }
            // A cue there is, renamed without quotes: said, with what it was.
            if (error.isEmpty() && !inQuotes && !nm.isNull() && !was.isEmpty() && was != nm)
                res.message = tr("cue %1 “%2” is “%3”").arg(w1, was, nm);
            else if (error.isEmpty() && w1 != given && res.message.isEmpty())       // which one that was
                res.message = QStringLiteral("cue %1").arg(w1 + r.src.mid(r.src.indexOf(given) + given.length()));
            if (error.isEmpty())
                error = ctx.cue == invalidId() ? tr("Couldn't add cue %1.").arg(w1) : modeWords();
        }
        else
        {
            error = r.atEnd() ? tr("cue <number> \"name\" · cue + \"name\" · cue look <attribute> <value>")
                              : tr("No cue is called “%1”. To make one: cue + \"%1\".").arg(bareName(r.src.mid(r.i)));
        }
    }
    else if (QStringList({ "track", "block", "cueonly", "cue-only", "default", "base" }).contains(w0))
    {
        // block 1.0.1 thru 1.0.8: the cues named, else the selected one.
        const int afterWord = r.i;
        r.word();
        const bool named = !r.atEnd() && r.peek().at(0).isDigit() && w0 != QLatin1String("base");
        // None named, several selected: all of them (a list has one base cue).
        const bool several = r.atEnd() && w0 != QLatin1String("base") && selectedCues(ctx).count() > 1;
        const QString rest = r.src.mid(r.i);
        r.i = afterWord;
        if (rest.trimmed().compare(QLatin1String("list"), Qt::CaseInsensitive) == 0
            && (w0 == QLatin1String("track") || w0 == QLatin1String("block")))
        {
            // track list | block list: the list's own Mode.
            const CueList *l = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
            const quint32 id = l->id;
            const QString name = l->name;
            const bool track = w0 == QLatin1String("track");
            r.i = int(r.src.length());
            if (l->looks)
                error = tr("Select a cue list first (or: list \"name\").");
            else if (!m_st->setListMode(id, track ? ListMode::Tracking : ListMode::NonTracking))
                res.message = (track ? tr("%1 tracks already") : tr("%1 is Non-tracking already")).arg(name);
            else
                res.message = (track ? tr("%1 tracks: a cue carries on what it doesn't change")
                                     : tr("%1 is Non-tracking: each cue plays on its own")).arg(name);
            res.keepSelection = true;
        }
        else if (named || several)
        {
            const CueMode mode = w0 == QLatin1String("track") ? CueMode::Track
                                 : w0 == QLatin1String("block") ? CueMode::Block
                                 : w0 == QLatin1String("default") ? CueMode::ListDefault : CueMode::CueOnly;
            QList<quint32> cues;
            error = cueRange(w0, rest, list, ctx, &cues);
            for (quint32 id : cues)
                if (error.isEmpty() && m_st->isSubCue(id))
                    error = tr("%1 is a sub-cue: only the list's own cues have a mode.").arg(cueText(id));
            for (quint32 id : cues)
                if (error.isEmpty())
                    m_st->setCueMode(id, mode);
            r.i = int(r.src.length());
            res.message = tr("%1: %2").arg(w0, cuesText(cues));
            res.keepSelection = true;
        }
        else
            error = ctx.cue == invalidId() ? tr("Select a cue first.") : modeWords();
    }
    // section needs only a list: + Section starts an empty list's first song.
    // hold, follow, fade, curve and loop may name their cues; copy 1.0.2 does.
    else if (!buildMode && (ctx.cue == invalidId() || list->indexOf(ctx.cue) < 0)
             && w0 != QLatin1String("section") && w0 != QLatin1String("song") && w0 != QLatin1String("hold")
             && w0 != QLatin1String("follow") && w0 != QLatin1String("fade") && w0 != QLatin1String("curve")
             && w0 != QLatin1String("loop")
             && w0 != QLatin1String("copy"))
    {
        error = tr("Select a cue first (or: cue 1.0.0 \"name\").");
    }
    else if (w0 == QLatin1String("inline"))
    {
        // inline: the selected sub-cue becomes a cue of the list, after its
        // cue (the sub-cues after it stay).
        r.word();
        QString msg;
        if (!r.atEnd())
            error = tr("inline -- then nothing more");
        else if (!m_st->isSubCue(ctx.cue))
            error = tr("Select a sub-cue first: inline makes it a cue of the list.");
        else if (!m_st->makeInlineCues(selectedCues(ctx), &msg))
            error = msg;
        else
        {
            if (const CueList *l = m_st->listOfCue(ctx.cue))
                ctx.list = l->id;
            res.message = msg;
        }
    }
    else if (w0 == QLatin1String("sub")
             && r.src.mid(r.i).simplified().section(QLatin1Char(' '), 1, 1).toLower() == QLatin1String("of"))
    {
        // sub of [<number>]: the selected cue becomes the last sub-cue of
        // cue <number> (left out: the cue before it).
        r.word();
        r.word();
        quint32 parent = invalidId();
        QString msg;
        // Several selected and no cue named: the 2nd on go under the first,
        // as Make Sub-cues does.
        QList<quint32> under = selectedCues(ctx);
        if (r.atEnd() && under.count() > 1)
            parent = under.takeFirst();
        if (!r.atEnd())
        {
            const QString num = r.word();
            QString why;
            const int idx = r.atEnd() && list != nullptr ? indexOfNumber(*list, numberHere(num, *list, ctx, &why)) : -1;
            if (!r.atEnd())
                error = tr("sub of [<cue number>]. For a sub-cue called that: sub \"%1\"")
                            .arg(r.src.section(QLatin1Char(' '), 1).simplified());
            else if (idx < 0)
                error = !why.isEmpty() ? why : tr("No cue %1 in this list.").arg(num);
            else
                parent = list->cues.at(idx).id;
        }
        if (error.isEmpty())
        {
            if (!m_st->makeSubCues(under, parent, &msg))
                error = msg;
            else
            {
                if (const CueList *l = m_st->listOfCue(ctx.cue))
                    ctx.list = l->id;
                res.message = msg;
            }
        }
    }
    else if (w0 == QLatin1String("sub"))
    {
        // sub [+] ["name"] [follow <s> | subgo]: after the selected sub-cue,
        // else at the end of the selected cue's.
        r.word();
        if (r.peek() == QLatin1String("+") || r.peek().toLower() == QLatin1String("new"))
            r.word();
        const QString before = r.src.left(r.i);
        const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        auto goesOn = [](Reader t) {            // follow [<s>] | subgo, to the end
            const QString w = t.word().toLower();
            bool ok = true;
            if (w == QLatin1String("follow") && !t.atEnd())
                typedNumber(t.word(), &ok);
            return ok && t.atEnd() && (w == QLatin1String("follow") || w == QLatin1String("subgo"));
        };
        const QString nm = r.freeName(goesOn);
        static const QRegularExpression goesOnWord(QStringLiteral("\\s(follow|subgo)(\\s|$)"),
                                                   QRegularExpression::CaseInsensitiveOption);
        if (!inQuotes && !nm.isNull()
            && (readsAsLook(nm) || nm.contains(QLatin1Char('"')) || goesOnWord.match(nm).hasMatch()))
            return clash(before, nm);
        quint32 parent = ctx.cue, after = invalidId();
        if (m_st->isSubCue(ctx.cue, &parent))
            after = ctx.cue;
        QString why;
        const quint32 id = m_st->addSubCue(parent, nm.isNull() ? QString() : nm, after, &why);
        if (id == invalidId())
            error = why;
        else
        {
            ctx.list = m_st->subCueList(parent);
            ctx.cue = id;
            ctx.layer = invalidId();
            const QString w = r.word().toLower();
            if (w == QLatin1String("follow"))
            {
                bool ok = true;
                const QString secs = r.atEnd() ? QStringLiteral("0") : r.word();
                const double s = typedNumber(secs, &ok);
                if (!ok || s < 0 || !r.atEnd())
                    error = tr("follow <seconds>");
                else
                    m_st->setSubCueFollow(id, true, uint(qRound(s * 1000)));
            }
            else if (w == QLatin1String("subgo") && r.atEnd())
                ;   // the default
            else if (!w.isEmpty())
                error = tr("sub [+] [\"name\"] [follow <seconds> | subgo]");
        }
    }
    else if (w0 == QLatin1String("hold") || ((w0 == QLatin1String("follow")) && !m_st->isSubCue(ctx.cue)))
    {
        // A main cue's hold: the next cue follows by itself after it (Auto-follow),
        // or waits for GO.
        r.word();
        const QString arg = r.atEnd() ? QStringLiteral("0") : r.word();
        bool ok = true;
        const double secs = typedNumber(arg, &ok);
        const bool go = arg.compare(QLatin1String("go"), Qt::CaseInsensitive) == 0
                        || arg.compare(QLatin1String("inf"), Qt::CaseInsensitive) == 0
                        || arg == QStringLiteral("∞");
        const bool named = !r.atEnd();
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        if (!go && (!ok || secs < 0))
            error = w0 == QLatin1String("hold") ? tr("hold <seconds> | hold go") : tr("follow <seconds> | follow go");
        else
            error = cueRange(w0, rest, list, ctx, &cues);
        for (quint32 id : cues)
            if (error.isEmpty() && (named || cues.count() > 1) && m_st->isSubCue(id))
                error = tr("%1 is a sub-cue: select it, then follow <seconds> | subgo.").arg(cueText(id));
        if (error.isEmpty())
        {
            for (quint32 id : cues)
            {
                Cue cue = *m_st->cue(id);
                const uint hold = go ? Function::infiniteSpeed() : uint(qRound(secs * 1000));
                if (cue.hold == hold)
                    continue;
                cue.hold = hold;
                m_st->setCue(cue);
            }
            if (list->looks)
                res.message = tr("%1 holds %2 s, then fades out.").arg(cuesText(cues))
                                  .arg(ShowTreeController::hitHoldMs(*m_st->cue(cues.first())) / 1000.0);
            else
                res.message = go ? tr("%1: waits for GO.").arg(cuesText(cues))
                                 : tr("%1: the next cue follows by itself after %2 s.").arg(cuesText(cues)).arg(secs);
            res.keepSelection = named || cues.count() > 1;
        }
    }
    else if (w0 == QLatin1String("link") || w0 == QLatin1String("loop"))
    {
        // Link and Loop (docs/design/CUE_LINK_LOOP.md). One undo step.
        r.word();
        const bool loop = w0 == QLatin1String("loop");
        const QString usage = loop ? tr("loop [<cue> thru <cue>] [<times> | go] | loop off") : tr("link <cue> | link off");
        QStringList tokens = dashAsThru(r.src.mid(r.i)).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        r.i = int(r.src.length());
        quint32 last = ctx.cue, first = invalidId();
        int times = loop ? Cue::LoopUntilGo : Cue::LoopNone;
        const bool off = tokens.count() == 1 && tokens.first().compare(QLatin1String("off"), Qt::CaseInsensitive) == 0;
        const Cue *c = m_st->cue(ctx.cue);
        if (list == nullptr)
            error = tr("Select a cue first.");
        else if (loop && tokens.count() >= 3 && tokens.at(1).compare(QLatin1String("thru"), Qt::CaseInsensitive) == 0)
        {
            QList<quint32> cues;
            error = cueRange(w0, tokens.mid(0, 3).join(QLatin1Char(' ')), list, ctx, &cues);
            if (error.isEmpty())
            {
                first = cues.first();
                last = cues.last();
            }
            tokens = tokens.mid(3);
        }
        else if (c == nullptr)
            error = tr("Select a cue first.");
        else if (!loop && !off)
        {
            QList<quint32> cues;
            if (tokens.count() != 1)
                error = usage;
            else
                error = cueRange(w0, tokens.first(), list, ctx, &cues);
            if (error.isEmpty())
                first = cues.first();
            tokens.clear();
        }
        else if (loop && !off)
        {
            // Where it started already, else the cues that run on into it.
            first = c->link != invalidId() ? c->link : m_st->loopStartFor(ctx.cue);
            if (first == invalidId())
                error = tr("Say which cues loop (loop 1 thru 5 3): no cue runs on into this one by itself.");
        }
        if (error.isEmpty() && loop && !off && !tokens.isEmpty())
        {
            bool ok = false;
            const int n = tokens.first().toInt(&ok);
            if (tokens.count() > 1 || (!ok && tokens.first().compare(QLatin1String("go"), Qt::CaseInsensitive) != 0))
                error = usage;
            else if (ok && (n < 2 || n > Cue::LoopMax))
                error = tr("A loop plays 2 to %1 times, or until GO.").arg(Cue::LoopMax);
            else if (ok)
                times = n;
        }
        // loop off on any cue of a loop ends that loop: it is kept on its last cue.
        const quint32 around = error.isEmpty() && loop && off ? loopEndAround(*list, ctx.cue) : invalidId();
        if (around != invalidId())
            last = around;
        else if (error.isEmpty() && off && c != nullptr && c->link != invalidId() && c->isLoop() != loop)
            error = loop ? tr("This cue has a link, not a loop: link off.") : tr("This cue loops: loop off.");
        if (error.isEmpty())
        {
            QString why;
            const CueList *in = m_st->listOfCue(last);
            const quint32 began = around == invalidId() ? invalidId() : m_st->cue(around)->link;
            m_st->setCueLink(last, off ? invalidId() : first, off ? Cue::LoopNone : times, &why);
            error = why;
            if (error.isEmpty() && in != nullptr)
            {
                in = m_st->listOfCue(last);
                const QString from = m_st->cueNumber(*in, in->indexOf(last));
                const QString to = off ? QString() : m_st->cueNumber(*in, in->indexOf(first));
                res.message = began != invalidId()
                                  ? tr("Cues %1 to %2 don't loop any more: cue %2 goes on to the next cue.")
                                        .arg(m_st->cueNumber(*in, in->indexOf(began)), from)
                              : off && loop ? tr("Cue %1 isn't in a loop: it goes on to the next cue.").arg(from)
                              : off ? tr("Cue %1 goes on to the next cue.").arg(from)
                              : !loop ? tr("Cue %1 goes on to cue %2.").arg(from, to)
                              : times == Cue::LoopUntilGo ? tr("Cues %1 to %2 loop until GO.").arg(to, from)
                                                          : tr("Cues %1 to %2 play %3 times.").arg(to, from).arg(times);
                QStringList waits;
                for (quint32 id : m_st->loopCuesOnGo(last))
                    waits << m_st->cueNumber(*in, in->indexOf(id));
                if (!waits.isEmpty())
                    res.message += QLatin1Char(' ') + tr("It stops at %1, which waits for GO: hold <seconds> there.")
                                                          .arg(waits.join(QStringLiteral(", ")));
            }
        }
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("fade"))
    {
        // fade <s> | fade in <s> [out <s>] | fade out <s> [in <s>]
        r.word();
        // … then the cues it is for (none named: the selected one).
        uint fadeIn = 0, fadeOut = 0;
        bool setIn = false, setOut = false, bad = false;
        auto number = [&](uint *into) {
            bool ok = true;
            const double v = r.atEnd() ? -1.0 : typedNumber(r.word(), &ok);
            if (!ok || v < 0)
                bad = true;
            else
                *into = uint(qRound(v * 1000));
        };
        if (double in = 0, out = 0; twoTimes(r.peek(), &in, &out))
        {
            r.word();
            fadeIn = uint(qRound(in * 1000));
            fadeOut = uint(qRound(out * 1000));
            setIn = setOut = true;
        }
        else if (!r.atEnd() && r.peek().toLower() != QLatin1String("in") && r.peek().toLower() != QLatin1String("out"))
        {
            number(&fadeIn);
            fadeOut = fadeIn;
            setIn = setOut = true;
        }
        while (!bad && !r.atEnd())
        {
            const QString w = r.peek().toLower();
            if (w != QLatin1String("in") && w != QLatin1String("out"))
                break;
            r.word();
            number(w == QLatin1String("in") ? &fadeIn : &fadeOut);
            (w == QLatin1String("in") ? setIn : setOut) = true;
        }
        const bool named = !r.atEnd();
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        static const QRegularExpression aTime(QStringLiteral("^\\d+(\\.\\d)?$"));
        if (bad || (!setIn && !setOut))
            error = tr("fade <seconds> | fade in <seconds> out <seconds>");
        else if (setIn && setOut && fadeIn == fadeOut && aTime.match(rest.trimmed()).hasMatch()
                 && numberHere(rest.trimmed(), *list, ctx, nullptr) != rest.trimmed())
        {
            // fade 3 5 in a song: two times, or the cue that 5 is there?
            const QString first = QString::number(fadeIn / 1000.0), second = rest.trimmed();
            const QString cue = numberHere(second, *list, ctx, nullptr);
            error = cue.isEmpty() ? tr("For two times: fade in %1 out %2. For a cue, its whole number: fade %1 1.0.2.").arg(first, second)
                                  : tr("For two times: fade in %1 out %2. For cue %3: fade %1 %3.").arg(first, second, cue);
        }
        else
            error = cueRange(w0, rest, list, ctx, &cues);
        if (error.isEmpty())
        {
            for (quint32 id : cues)
            {
                const Cue *c = m_st->cue(id);
                Cue cue = *c;
                if (setIn)
                    cue.fadeIn = fadeIn;
                if (setOut)
                    cue.fadeOut = fadeOut;
                if (cue.fadeIn != c->fadeIn || cue.fadeOut != c->fadeOut)
                    m_st->setCue(cue);
            }
            QStringList what;
            if (setIn)
                what << tr("fade in %1 s").arg(fadeIn / 1000.0);
            if (setOut)
                what << tr("fade out %1 s").arg(fadeOut / 1000.0);
            res.message = tr("%1: %2").arg(cuesText(cues), what.join(QStringLiteral(", ")));
            res.keepSelection = named || cues.count() > 1;
        }
    }
    else if (w0 == QLatin1String("curve"))
    {
        // curve smooth | easein | easeout | straight, then as skip's cues:
        // the curve of their fades. One undo step.
        r.word();
        const int shape = curveShape(r.word(), false);
        const bool named = !r.atEnd();
        const QString rest = r.src.mid(r.i);
        r.i = int(r.src.length());
        QList<quint32> cues;
        if (shape == NoCurve)
            error = tr("curve smooth | easein | easeout | straight");
        else
            error = cueRange(w0, rest, list, ctx, &cues);
        if (error.isEmpty())
        {
            m_st->setCuesFadeShape(cues, shape);
            res.message = tr("%1: fade curve %2").arg(cuesText(cues), FadeShape::label(shape));
            res.keepSelection = named || cues.count() > 1;
        }
    }
    else if (w0 == QLatin1String("section") || w0 == QLatin1String("song"))
    {
        // song "name" (or section): that song of the list, selected; none
        // called so: a new one at the end (+ Section).
        // song ["Old"] rename "New": that song, else the selected one.
        r.word();
        const bool bare = !r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        QString from, to;
        const bool renames = renameForm(&from, &to);
        QString nm = renames ? from : r.quoted();
        if (renames)
            error = to.isNull() ? tr("%1 [\"Old\"] rename \"New\"").arg(w0) : renameSection(from, to);
        else if (nm.isNull())
            nm = r.src.mid(r.i).trimmed();
        else if (!r.atEnd())
            error = tr("%1 \"name\" · %1 \"Old\" rename \"New\"").arg(w0);
        // One there is, by its name or its number.
        const CueList *of = m_st->cueList(listOfNumbers(ctx));
        if (of != nullptr && of->isSubCues())
            of = m_st->listOfCue(of->subOf);
        const QList<Section> called = renames || !error.isEmpty() || nm.isEmpty() || of == nullptr
                                          ? QList<Section>() : songsCalled(of->id, nm, ctx);
        if (renames)
            ;                                   // done, or said why not
        else if (called.count() > 1)
            error = tr("%1 songs are called “%2”: use the number, %3 %4.")
                        .arg(called.count()).arg(nm, w0, called.first().key);
        else if (called.count() == 1)
        {
            ctx.list = of->id;
            m_st->cueList(of->id, &ctx.production);
            ctx.section = sectionId(called.first());
            leftFor(dirOf(ctx), Dir { ctx.production, ctx.list, ctx.section });     // from where it was typed
            ctx.cue = ctx.layer = invalidId();
            ctx.layers.clear();
            res.wentTo = true;
            res.message = QStringLiteral("%1: %2").arg(sectionTitle(called.first()), dirWords({ ctx.production, ctx.list, ctx.section }));
        }
        else if (error.isEmpty() && bare && isCueNumber(nm))
            error = tr("There is no song %1 here. To make one called that: %2 \"%1\".").arg(nm, w0);
        else if (error.isEmpty() && nm.isEmpty() && w0 == QLatin1String("song"))
            error = tr("song \"name\" · song \"Old\" rename \"New\"");
        else if (error.isEmpty() && ctx.list == invalidId())
            error = tr("Select a cue list first.");
        else if (error.isEmpty())
        {
            QStringList others;
            if (of != nullptr)
                for (const Section &sec : m_st->sections(of->id))
                    others << sec.name;
            if (bare && askFirst(nearQuestion(w0, nm, others), false, &res))
            {
                m_st->endBatch(false);
                return res;
            }
            const quint32 id = m_st->addSection(ctx.list, nm);
            if (id == invalidId())
                error = tr("A section needs a cue list of cues (not a hits list or a sub-cue list).");
            else
            {
                ctx.cue = id;
                ctx.layer = invalidId();
                res.message = (w0 == QLatin1String("song") ? tr("New song %1.") : tr("New section %1.")).arg(nm);
            }
        }
    }
    else if (w0 == QLatin1String("subend"))
    {
        r.word();
        const QString how = r.atEnd() ? QString() : r.word().toLower();
        quint32 parent = ctx.cue;
        m_st->isSubCue(ctx.cue, &parent);
        if ((how != QLatin1String("stop") && how != QLatin1String("loop")) || !r.atEnd())
            error = tr("subend stop | subend loop");
        else if (m_st->subCueList(parent) == invalidId())
            error = tr("Select a cue with sub-cues first (sub \"name\" makes one).");
        else
            m_st->setSubCueLoop(parent, how == QLatin1String("loop"));
    }
    else if (w0 == QLatin1String("follow") || w0 == QLatin1String("subgo"))
    {
        r.word();
        const QList<quint32> subs = selectedCues(ctx);
        if (w0 == QLatin1String("subgo") && std::all_of(subs.begin(), subs.end(), [this](quint32 id) {
                return m_st->isLook(id); }) && !subs.isEmpty())
        {
            // On a cue's hit: Sub GO fires it in its turn, or skips it.
            const QString how = r.word().toLower();
            if ((!how.isEmpty() && how != QLatin1String("on") && how != QLatin1String("off")) || !r.atEnd())
                error = tr("subgo [off]");
            else
                m_st->setHitsOnSubGo(subs, how != QLatin1String("off"));
            res.message = how == QLatin1String("off") ? tr("Sub GO skips %1").arg(cueRunText(subs))
                                                      : tr("Sub GO fires %1 in turn").arg(cueRunText(subs));
        }
        else if (!m_st->isSubCue(ctx.cue))
            error = tr("Select a sub-cue first (sub \"name\" makes one).");
        else if (!std::all_of(subs.begin(), subs.end(), [this](quint32 id) { return m_st->isSubCue(id); }))
            error = tr("Some of the cues selected are not sub-cues: select only sub-cues, or only cues.");
        else if (w0 == QLatin1String("subgo"))
        {
            if (!r.atEnd())
                error = tr("subgo -- then nothing more");
            else
                for (quint32 id : subs)
                    m_st->setSubCueFollow(id, false, 0);
        }
        else
        {
            bool ok = true;
            const QString secs = r.atEnd() ? QStringLiteral("0") : r.word();
            const double s = typedNumber(secs, &ok);
            if (!ok || s < 0 || !r.atEnd())
                error = tr("follow <seconds>");
            else
                for (quint32 id : subs)
                    m_st->setSubCueFollow(id, true, uint(qRound(s * 1000)));
        }
        res.keepSelection = subs.count() > 1;
    }
    else if (w0 == QLatin1String("reusable"))
    {
        // Make reusable: the selected layer, else the cue.
        r.word();
        QString nm = r.quoted();
        if (nm.isNull())
            nm = r.src.mid(r.i).trimmed();
        QString why;
        const quint32 id = ctx.layer != invalidId() ? m_st->makeLayerReusable(ctx.cue, ctx.layer, nm, &why)
                                                    : m_st->makeCueReusable(ctx.cue, nm, &why);
        if (id == invalidId())
            error = why;
        else
        {
            res.message = tr("%1 is reusable (Library → All → Reusable)").arg(m_st->reusableName(id));
            res.layer = ctx.layer;
        }
    }
    else if (w0 == QLatin1String("use"))
    {
        r.word();
        const QString nm = r.name(reusableNames());
        quint32 rid = invalidId();
        for (const ReusableLayer &x : m_st->reusableLayers())
            if (rid == invalidId() && x.name.compare(nm, Qt::CaseInsensitive) == 0)
                rid = x.id;
        bool isCue = false;
        for (const ReusableCue &x : m_st->reusableCues())
            if (rid == invalidId() && x.name.compare(nm, Qt::CaseInsensitive) == 0)
            {
                rid = x.id;
                isCue = true;
            }
        if (nm.isEmpty() || rid == invalidId())
            error = tr("use <reusable>: no reusable “%1”. Tab lists them.").arg(r.peek());
        else if (!r.atEnd())
            error = tr("Don't know “%1”.").arg(r.peek());
        else if (isCue)
        {
            const quint32 id = m_st->insertReusableCue(ctx.list, list->indexOf(ctx.cue), rid);
            if (id == invalidId())
                error = tr("Couldn't put %1 in.").arg(nm);
            else
                ctx.cue = id;
        }
        else
        {
            const quint32 id = m_st->insertReusableLayer(ctx.cue, rid);
            if (id == invalidId())
                error = tr("Couldn't put %1 in.").arg(nm);
            else
                res.layer = id;
        }
    }
    else if (w0 == QLatin1String("unlink"))
    {
        r.word();
        const Cue *c = list->cue(ctx.cue);
        const Layer *l = ctx.layer == invalidId() ? nullptr : c->layer(ctx.layer);
        if (!r.atEnd())
            error = tr("unlink -- then nothing more");
        else if (l != nullptr && l->reusable != invalidId())
        {
            m_st->unlinkLayer(ctx.cue, ctx.layer);
            res.layer = ctx.layer;
        }
        else if (l == nullptr && c->reusable != invalidId())
            m_st->unlinkCue(ctx.cue);
        else
            error = tr("The selected %1 isn't a use of a reusable.").arg(l != nullptr ? tr("layer") : tr("cue"));
    }
    else if (w0 == QLatin1String("detach"))
    {
        r.word();
        if (!r.atEnd())
            error = tr("detach · detach list");
        else if (ctx.layer == invalidId())
            error = tr("Select a layer to detach (or: detach list).");
        else if (m_st->detachLayer(ctx.cue, ctx.layer) == invalidId())
            error = tr("Couldn't detach that layer.");
        else
            res.layer = ctx.layer;
    }
    else if (w0 == QLatin1String("copy"))
    {
        // copy | copy <cues> | copy layer <groups>: for paste (and ⌘V).
        r.word();
        QString what = r.src.mid(r.i).trimmed();
        r.i = int(r.src.length());
        const QString kind = what.section(QLatin1Char(' '), 0, 0).toLower();
        const QString named = kind == QLatin1String("cue") || kind == QLatin1String("cues") ? what.mid(kind.length()).trimmed() : what;
        Clipboard clip;
        if (what.isEmpty())
        {
            // As ⌘C: the cues selected, else the layers selected.
            if (ctx.cues.isEmpty())
                clip.layers = selectedLayers(ctx);
            if (clip.layers.isEmpty())
                clip.cues = m_st->cuesToCopy(selectedCues(ctx));
            res.keepSelection = true;
        }
        else if (named.isEmpty() || readsAsCues(dashAsThru(named, true)))
            error = cueRange(w0, dashAsThru(named, true), list, ctx, &clip.cues);
        else if (kind == QLatin1String("layer") || isLights(what))
        {
            const QString layers = kind == QLatin1String("layer") ? what.mid(5).trimmed() : what;
            QString why;
            if (layers.isEmpty())
                clip.layers = selectedLayers(ctx);
            else
                readIn(layers, [&]() {
                    for (quint32 id : ownLayers(&why))
                        clip.layers << qMakePair(ctx.cue, id);
                });
            error = !why.isEmpty() ? why : clip.layers.isEmpty() ? tr("Select a layer first, or name it: copy layer Towers.") : QString();
        }
        else
        {
            // A cue by its name; a song, a list…: where to, too.
            Dir place;
            bool nothing = false;
            const QString no = placeCalled(what, ctx, &place, &nothing);
            const QString numbers = no.isEmpty() ? QString() : namesAsNumbers(what, ctx);
            if (no.isEmpty() && !place.cues.isEmpty() && place.layers.isEmpty())
                clip.cues = place.cues;
            else if (!numbers.isEmpty())
                error = cueRange(w0, numbers, list, ctx, &clip.cues);
            else if (no.isEmpty() && place.layers.isEmpty())
                error = tr("Say where it goes: copy %1 to \"New Name\".").arg(what);
            else if (nothing || no.isEmpty())
                error = tr("Don't know “%1”.").arg(what) + QLatin1Char(' ')
                        + tr("For paste: copy 1.0.2, copy 1.0.2 thru 1.0.4, copy layer Towers. Or say where: copy 1.0.2 after 1.0.5.");
            else
                error = no;
        }
        if (error.isEmpty() && clip.isEmpty())
            error = tr("Select a cue first, or name it: copy 1.0.2.");
        if (error.isEmpty())
        {
            clipboard = clip;
            const int n = int(clip.cues.count() + clip.layers.count());
            const QString it = !clip.cues.isEmpty() ? cuesWords(clip.cues)
                               : n == 1             ? layersWords(clip.layers.first().first, { clip.layers.first().second })
                                                    : tr("%1 layers").arg(n);
            res.message = (clip.cues.isEmpty() ? (n == 1 ? tr("copied %1; paste puts it in the selected cue")
                                                         : tr("copied %1; paste puts them in the selected cue"))
                                               : (n == 1 ? tr("copied %1; paste puts it after the selected cue")
                                                         : tr("copied %1; paste puts them after the selected cue"))).arg(it);
        }
    }
    else if (w0 == QLatin1String("paste"))
    {
        r.word();
        if (clipboard.isEmpty())
            error = tr("Nothing copied yet (copy, or ⌘C in the tree).");
        else if (clipboard.cues.isEmpty() && clipboard.layers.isEmpty())
            error = tr("A copied song, list, production or reusable cue is pasted in the tree (⌘V).");
        else
        {
            QString why;
            const bool move = clipboard.cut;
            // As ⌘V: after the layer selected, else at the cue's end.
            const quint32 after = placeAfter();
            const QList<quint32> made = move ? m_st->moveLayers(clipboard.layers, ctx.cue, after, &why)
                                             : m_st->pasteLayers(clipboard.layers, ctx.cue, after);
            if (made.isEmpty())
                error = why.isEmpty() ? tr("Couldn't paste here.") : why;
            else
            {
                res.layer = made.last();
                if (move)
                    clipboard = Clipboard();    // moved: nothing left to paste
            }
        }
    }
    else if (w0 == QLatin1String("include"))
    {
        r.word();
        const QString num = r.word();
        QString unclear;
        const int idx = indexOfNumber(*list, numberHere(num, *list, ctx, &unclear));
        if (idx < 0)
            error = !unclear.isEmpty() ? unclear : tr("include <cue number>: no cue %1").arg(num);
        else if (!r.atEnd())
            error = notAfter(tr("include %1").arg(num), r.src.mid(r.i).trimmed());
        else
        {
            const quint32 inc = list->cues.at(idx).id;
            const Cue *c = list->cue(ctx.cue);
            QString why;
            if (c->includes.contains(inc))
                m_st->removeInclude(ctx.cue, inc);
            else if (!m_st->addInclude(ctx.cue, inc, &why))
                error = tr("Can't include %1: %2").arg(num, why);
        }
    }
    else if (w0 == QLatin1String("function") || w0 == QLatin1String("fn"))
    {
        // Functions played as they are: an opaque layer each.
        r.word();
        const QStringList names = functionNames();
        error = inCues([&]() -> QString {
        int n = 0;
        for (;;)
        {
            const int save = r.i;
            if (!r.comma())
                r.plus();
            const QString nm = r.name(names);
            if (nm.isEmpty())
            {
                r.i = save;
                break;
            }
            for (const Function *f : m_doc->functions())
                if (f->name().compare(nm, Qt::CaseInsensitive) == 0 && !m_st->isGenerated(f->id()))
                {
                    Target t;
                    t.function = f->id();
                    const quint32 lid = layerOn(t);
                    if (lid != invalidId())
                        res.layer = lid;
                    ++n;
                    break;
                }
        }
        if (n == 0)
            return tr("function <name>: no function “%1”. Tab lists them.").arg(r.peek());
        if (!r.atEnd())
            return tr("function <name>, <name>… -- then nothing more (“%1”)").arg(r.peek());
        return QString();
        });
    }
    else if (w0 == QLatin1String("release") && !ctx.layers.isEmpty()
             && QStringList({ "on", "off", "" }).contains(r.src.mid(r.i + 7).trimmed().toLower()))
    {
        // Several layers selected: release on (or off) on all of them.
        r.word();
        const bool on = r.word().toLower() != QLatin1String("off");
        for (const QPair<quint32, quint32> &ref : ctx.layers)
            m_st->setLayerRelease(ref.first, ref.second, on);
        res.keepSelection = true;
    }
    else if (!ctx.lights.isEmpty() && !buildMode && w0 == QLatin1String("release")
             && QStringList({ "on", "off", "" }).contains(r.src.mid(r.i + 7).trimmed().toLower()))
    {
        // Lights picked on the plot or in a rig view: release (or off) on
        // their layer.
        r.word();
        const bool on = r.word().toLower() != QLatin1String("off");
        Target t;
        error = inCues([&]() -> QString {
            t = targetOfLights(ctx.lights, ctx, &res);
            if (!res.question.isEmpty())
                return res.question;
            m_st->setTargetRelease(ctx.cue, t, on);
            return QString();
        });
        res.message = tr("%1 on %2").arg(r.src, lightsWords(t));
        res.asGroup.clear();
        res.keepSelection = true;
    }
    else if (!ctx.lights.isEmpty() && !buildMode && (!attributeKey(w0).isEmpty() || isBareLevel(w0))
             && !startsWithTarget(r.src))
    {
        // `colour Blue`, `dimmer 45`… with lights picked there: on them in
        // the selected cue, as one layer (showtreecommandlights.cpp).
        Target t;
        error = inCues([&]() -> QString {
            t = targetOfLights(ctx.lights, ctx, &res);
            if (!res.question.isEmpty())
                return res.question;
            const quint32 lid = layerOn(t);
            return lid == invalidId() ? tr("Couldn't make a layer on %1.").arg(lightsWords(t)) : assigns({ lid });
        });
        const QString more = res.message.startsWith(r.src) ? res.message.mid(r.src.length())
                             : res.message.isEmpty() ? QString() : QStringLiteral(" — ") + res.message;
        res.message = tr("%1 on %2").arg(r.src, lightsWords(t)) + more;
        res.keepSelection = true;
    }
    else if (isBareLevel(w0) && !isLevelStep(w0) && !buildMode && ctx.layers.isEmpty() && !startsWithTarget(r.src))
    {
        error = tr("Say which lights: Towers %1.").arg(w0);
    }
    else if ((!attributeKey(w0).isEmpty() || isBareLevel(w0)) && (buildMode || !ctx.layers.isEmpty() || !ctx.cues.isEmpty())
             && !startsWithTarget(r.src))
    {
        // `colour Blue`, `dimmer 45`… with several layers selected: on all
        // of them, cue by cue, one undo step. In Build: the scene loaded.
        if (buildMode)
        {
            error = assigns({ 0 });
            res.keepSelection = true;
        }
        QList<quint32> cues;
        for (const QPair<quint32, quint32> &ref : ctx.layers)
            if (!cues.contains(ref.first))
                cues << ref.first;
        // Cues selected, no layer: their cue looks, as a palette dropped there.
        if (!buildMode && cues.isEmpty())
        {
            const QString line = r.src;
            error = inCues([&]() { return assigns({}); });
            // Meant for a layer, it is on every light of the cue: said.
            if (error.isEmpty() && res.message.isEmpty())
                res.message = tr("%1 on the whole cue").arg(line);
        }
        const int start = r.i;
        const quint32 keepCue = ctx.cue;
        for (quint32 cid : cues)
        {
            QList<quint32> ls;
            for (const QPair<quint32, quint32> &ref : ctx.layers)
                if (ref.first == cid)
                    ls << ref.second;
            r.i = start;
            ctx.cue = cid;
            error = assigns(ls);
            if (!error.isEmpty())
                break;
        }
        ctx.cue = keepCue;
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("release"))
    {
        // In every cue selected; with no on or off, the other of what the
        // first one is.
        r.word();
        int want = -1;
        QString what;
        error = inCues([&]() -> QString {
        // A ▣ function layer of the cue, by its function's name (or the
        // layer's own): Release on / off on it, as on a group's.
        const int afterWord = r.i;
        QList<Target> fts;
        {
            const QStringList fnames = functionNames();
            for (;;)
            {
                const int save = r.i;
                if (!fts.isEmpty() && !r.comma())
                    r.plus();
                const QString nm = r.name(fnames);
                if (nm.isEmpty())
                {
                    r.i = save;
                    break;
                }
                bool found = false;
                if (const Cue *c = m_st->cue(ctx.cue))
                    for (const Layer &l : c->layers)
                    {
                        const Function *f = l.target.isOpaque() ? m_doc->function(l.target.function) : nullptr;
                        if (f != nullptr && (f->name().compare(nm, Qt::CaseInsensitive) == 0
                                             || l.name.compare(nm, Qt::CaseInsensitive) == 0))
                        {
                            fts << l.target;
                            found = true;
                            break;
                        }
                    }
                if (!found)
                {
                    fts.clear();
                    break;
                }
            }
        }
        if (fts.isEmpty() || !r.atEnd())
        {
            fts.clear();
            r.i = afterWord;
        }
        const int beforeGroups = r.i;
        const QList<Target> ts = fts.isEmpty() ? targets() : fts;
        if (ts.isEmpty())
            return tr("release <groups or function> [on | off]");
        QStringList names;
        for (const Target &t : ts)
            names << m_st->targetLabel(t);
        what = names.join(QStringLiteral(", "));
        const QString typed = r.src.mid(beforeGroups, r.i - beforeGroups).trimmed();
        const QString onOff = r.peek().toLower();
        if (onOff == QLatin1String("on") || onOff == QLatin1String("off"))
        {
            r.word();
            want = onOff == QLatin1String("on") ? 1 : 0;
        }
        if (!r.atEnd())
            return notAfter(tr("release %1").arg(typed), r.src.mid(r.i).trimmed());
        for (const Target &t : ts)
        {
            bool now = false;
            if (const Cue *c = m_st->cue(ctx.cue))
                for (const Layer &l : c->layers)
                    if (l.target == t)
                        now = l.release;
            if (want < 0)
                want = now ? 0 : 1;
            m_st->setTargetRelease(ctx.cue, t, want == 1);
        }
        return QString();
        });
        if (error.isEmpty() && res.message.isEmpty())
            res.message = (want == 1 ? tr("%1: Release on in %2") : tr("%1: Release off in %2"))
                              .arg(what, cueText(ctx.cue));
        else if (error.isEmpty())
            res.message += want == 1 ? tr(": Release on") : tr(": Release off");
    }
    else if (isPageSetting(w0))
    {
        // The cue page's settings, tidy, cut (showtreecommandpage.cpp).
        r.word();
        const QString rest = r.src.mid(r.i).trimmed();
        r.i = int(r.src.length());
        error = runPageSetting(w0, rest, list, ctx, &res.message);
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("bring") || w0 == QLatin1String("starthere"))
    {
        // The menu's Bring Into This Cue and Start Here Instead, on the
        // layers carried into the selected cue.
        r.word();
        const QList<Target> ts = targets();
        const bool bring = w0 == QLatin1String("bring");
        if (ctx.cues.count() > 1)
            error = oneAtATime(int(ctx.cues.count()));
        else if (ts.isEmpty() || !r.atEnd())
            error = r.atEnd() ? tr("%1 <groups>").arg(w0) : tr("Don't know “%1”.").arg(r.peek());
        if (error.isEmpty() && !bring)
        {
            QStringList what;
            QList<quint32> lose;
            for (const Target &t : ts)
                if (const ShowTreeController::TrackOp op = m_st->startHerePlan(ctx.cue, t); op.ok)
                {
                    what << m_st->targetLabel(t);
                    for (quint32 id : op.lose)
                        if (!lose.contains(id))
                            lose << id;
                }
            if (!what.isEmpty() && asked(tr("Start %1 in %2 instead? %3 will no longer have it.")
                                             .arg(what.join(QStringLiteral(", ")), cueText(ctx.cue), cueRunText(lose))))
                return res;
        }
        QList<quint32> lost;
        for (const Target &t : ts)
        {
            QString why;
            QList<quint32> from;
            if (error.isEmpty() && !(bring ? m_st->bringIntoCue(ctx.cue, t, &why)
                                           : m_st->startLayerHere(ctx.cue, t, &why, &from)))
                error = why;
            for (quint32 id : std::as_const(from))
                if (!lost.contains(id))
                    lost << id;
            if (const Cue *c = m_st->cue(ctx.cue))
                for (const Layer &l : c->layers)
                    if (l.target == t)
                        res.layer = l.id;
        }
        if (error.isEmpty() && !bring && !lost.isEmpty())
            res.message = tr("%1; no longer in %2").arg(r.src, cueRunText(lost));
    }
    else if (w0 == QLatin1String("split") || w0 == QLatin1String("merge"))
    {
        // split · split Towers USTs · merge · merge Towers, USTs: the layers
        // named, else those selected.
        r.word();
        const bool splits = w0 == QLatin1String("split");
        QList<QPair<quint32, quint32>> refs;
        QString why;
        if (r.atEnd())
            refs = selectedLayers(ctx);
        else
            for (quint32 lid : ownLayers(&why))
                refs << qMakePair(ctx.cue, lid);
        if (!why.isEmpty())
            error = why;
        else if (refs.isEmpty())
            error = splits ? tr("Select a layer first (or: split <groups>).")
                           : tr("Select the layers first (or: merge <groups>, <groups>).");
        else if (splits)
        {
            int made = 0;
            for (const QPair<quint32, quint32> &ref : std::as_const(refs))
            {
                QList<quint32> into;
                if (!m_st->splitLayer(ref.first, ref.second, &into, &why))
                {
                    error = why;
                    break;
                }
                made += int(into.count());
                if (!into.isEmpty())
                    res.layer = into.first();
            }
            res.message = tr("split into %1 layers").arg(made);
            res.keepSelection = refs.count() > 1;
        }
        else if (refs.count() < 2)
            error = tr("Merge takes two layers or more: select them, or merge Towers, USTs.");
        else if (!std::all_of(refs.begin(), refs.end(), [&refs](const QPair<quint32, quint32> &ref) {
                     return ref.first == refs.first().first; }))
            error = tr("Merge takes the layers of one cue.");
        else
        {
            QList<quint32> ids;
            for (const QPair<quint32, quint32> &ref : std::as_const(refs))
                ids << ref.second;
            ctx.cue = refs.first().first;
            res.layer = m_st->mergeLayers(ctx.cue, ids, &why);
            if (res.layer == invalidId())
                error = why;
            res.message = tr("merged %1 layers").arg(refs.count());
        }
        ctx.layers.clear();
        ctx.layer = res.layer;
    }
    else if (w0 == QLatin1String("update"))
    {
        // update Towers dimmer Half (with a layer selected, update dimmer
        // Half): changed in the cue that set what this cue plays -- the
        // menu's Update Cue 1.0.2.
        r.word();
        const int afterWord = r.i;
        updating = targets();
        if (updating.isEmpty() && !attributeKey(r.peek()).isEmpty())
        {
            r.i = afterWord;
            for (const QPair<quint32, quint32> &ref : selectedLayers(ctx))
                if (const Cue *c = m_st->cue(ref.first); c != nullptr && ref.first == ctx.cue)
                    if (const Layer *l = c->layer(ref.second))
                        updating << l->target;
        }
        if (selectedCues(ctx).count() > 1)
            error = oneAtATime(selectedCues(ctx).count());
        else if (ctx.cue == invalidId())
            error = tr("Select a cue first.");
        else if (updating.isEmpty() || r.atEnd())
            error = tr("update <groups> <attribute> <value> (or, with a layer selected, update <attribute> <value>)");
        else
            error = assigns({});
        if (error.isEmpty())
            res.message = tr("%1: changed in %2, where it was set").arg(r.src, updatedIn.join(QStringLiteral(", ")));
        res.keepSelection = true;
    }
    else if (w0 == QLatin1String("untrack"))
    {
        // Untrack From This Cue: each layer named, carried into the cue,
        // gets its Release on the cue it is carried from -- one step.
        // In every cue selected.
        r.word();
        const QList<Target> ts = targets();
        const QList<quint32> on = selectedCues(ctx);
        if (ts.isEmpty())
            error = tr("untrack <groups>: a layer carried into the cue (a grey row)");
        else if (!r.atEnd())
            error = notAfter(r.src.left(r.i).trimmed(), r.src.mid(r.i).trimmed());
        else if (on.isEmpty())
            error = tr("Select a cue first.");
        else
        {
            QList<QPair<quint32, Target>> refs;
            for (quint32 cue : on)
                for (const Target &t : ts)
                    refs << qMakePair(cue, t);
            if (on.count() > 1)
            {
                res.message = tr("%1 in %2").arg(r.src, cueRunText(on));
                res.keepSelection = true;
            }
            QString why;
            if (!m_st->untrackLayers(refs, &why))
                error = why;
        }
    }
    else
    {
        if (w0 == QLatin1String("layer"))
            r.word();
        error = inCues([&]() -> QString {
            QString error;
            QList<Target> ts = targets();
            if (r.peek().toLower() != QLatin1String("in") && namedAsGroup(&ts, ctx, &res))
            {
                // Lights named one by one, and just a group's: said so.
                if (!res.question.isEmpty())
                    return res.question;
                res.message = r.atEnd() ? lightsWords(ts.first())
                                        : tr("%1 on %2").arg(r.src.mid(r.i).trimmed(), lightsWords(ts.first()));
            }
            if (ts.isEmpty())
            {
                const Word *known = word(r.peek());
                const QString closest = known != nullptr ? QString() : nearestWord(r.peek());
                if (known != nullptr && known->word == QLatin1String("delay"))
                    error = tr("delay goes right after a look: Towers colour Blue delay 1");
                else if (known != nullptr)
                    error = tr("“%1” doesn't start a line: %2").arg(r.peek(), known->syntax);
                else
                    error = tr("Don't know “%1”.%2 Type help for every word.")
                            .arg(r.peek(), closest.isEmpty() ? QString() : tr(" Did you mean “%1”? (help %1)").arg(closest));
            }
            else
            {
                QList<quint32> layers;
                if (r.peek().toLower() == QLatin1String("in") && buildMode)
                {
                    error = tr("“in” makes a child layer of a Show Tree cue: Show Tree only.");
                }
                else if (r.peek().toLower() == QLatin1String("in"))
                {
                    // US in Steps …: child layers of the cue's Steps layer (§3.5).
                    r.word();
                    const QList<Target> up = targets();
                    if (up.count() != 1)
                        error = tr("… in <one layer's groups>: the parent layer");
                    quint32 parent = invalidId();
                    if (error.isEmpty())
                    {
                        if (const Cue *c = m_st->cue(ctx.cue))
                            for (const Layer &l : c->layers)
                                if (l.target == up.first())
                                    parent = l.id;
                        if (parent == invalidId())
                            parent = m_st->addLayer(ctx.cue, up.first());
                    }
                    for (const Target &t : ts)
                    {
                        if (!error.isEmpty())
                            break;
                        quint32 lid = invalidId();
                        if (const Cue *c = m_st->cue(ctx.cue))
                            for (const Layer &l : c->layers)
                                if (l.parent == parent && l.target == t)
                                    lid = l.id;
                        QString why;
                        if (lid == invalidId())
                            lid = m_st->addChildLayer(ctx.cue, parent, t, &why);
                        if (lid == invalidId())
                            error = why;
                        else
                            layers << lid;
                    }
                }
                else
                    for (const Target &t : ts)
                    {
                        const quint32 lid = layerOn(t);
                        if (lid != invalidId())
                            layers << lid;
                    }
                if (!error.isEmpty())
                    return error;
                if (!r.atEnd())
                    error = assigns(layers);
                if (!layers.isEmpty())
                    res.layer = layers.last();
            }
            return error;
        });
    }

    if (!bothKinds.isEmpty())
        error = tr("“%1” is a Fixture Group and a Stage Group, with different lights. "
                   "Type fixture \"%1\" or stage \"%1\".").arg(bothKinds);
    if (!buildMode)
        m_st->endBatch(error.isEmpty());
    if (groupMade != FixtureGroup::invalidId())
        m_st->noteGroupStep(groupMade, groupBefore, r.src);
    if (!error.isEmpty())
    {
        res.message = error;
        res.layer = invalidId();
        return res;
    }
    res.ok = true;
    res.message = res.message.isEmpty() ? QStringLiteral("✓ %1").arg(r.src)
                                        : QStringLiteral("✓ %1").arg(res.message);
    QStringList said;
    QList<quint32> saidOf;      // a value set on a layer each is said once
    for (quint32 pid : valuePalettes)
    {
        if (saidOf.contains(pid))
            continue;
        saidOf << pid;
        if (const QLCPalette *p = m_doc->palette(pid))
            said << (!madeNew.contains(pid) ? tr("reused “%1”").arg(p->name())
                     : p->path().isEmpty() ? tr("new palette “%1”").arg(p->name())
                                           : tr("new palette “%1” in %2").arg(p->name(), p->path()));
    }
    if (!said.isEmpty())
        res.message += QStringLiteral(" — ") + said.join(QStringLiteral(", "));
    // Several cues selected stay the ones a next line acts on only while the
    // selection stays.
    if ((!res.keepSelection || ctx.cue != context.cue) && !puts)    // puts: the new ones
        ctx.cues.clear();
    res.context = ctx;
    return res;
}

/****************************************************************************
 * Palettes (R2) and looks (R3)
 ****************************************************************************/

ShowTreeCommand::Result ShowTreeCommand::runPalette(const QString &line, const Context &context)
{
    // Each one PaletteOps step: one undo step, on the history the tab's
    // Undo shares with the tree.
    Result res;
    res.context = context;
    Reader r;
    r.src = line.trimmed();
    r.word();
    PaletteOps *ops = m_doc->paletteOps();

    auto fail = [&res](const QString &why) {
        res.message = why;
        return res;
    };
    auto clash = [&res](const QString &before, const QString &name) {
        res.message = quoteHint(before, name);
        res.needsQuotes = true;
        return res;
    };

    const QString w1 = r.peek().toLower();
    if (w1.isEmpty())
        return fail(tr("palette <type> \"name\" · palette <name> rename|move|dup|delete|edit · "
                       "palette folder \"name\""));

    if (w1 == QLatin1String("folder"))
    {
        r.word();
        const QString folder = PaletteOps::cleanFolder(r.freeName([](Reader t) {
            const QString op = t.word().toLower();
            return op == QLatin1String("delete") ? t.atEnd() : op == QLatin1String("rename") || op == QLatin1String("name");
        }, paletteFolders()));
        if (folder.isEmpty())
            return fail(tr("palette folder \"name\" [rename \"new\" | delete]"));
        const QString op = r.word().toLower();
        if (op.isEmpty())
        {
            if (!ops->addFolder(folder))
                return fail(tr("There is a folder “%1” already.").arg(folder));
            res.message = tr("new folder “%1”").arg(folder);
        }
        else if (op == QLatin1String("rename") || op == QLatin1String("name"))
        {
            const QString to = r.restName();
            if (to.isNull())
                return fail(tr("palette folder \"name\" rename \"new\" -- then nothing more"));
            if (!ops->renameFolder(folder, to))
                return fail(tr("Couldn't rename “%1” to “%2”.").arg(folder, to));
            res.message = tr("folder “%1” is “%2”").arg(folder, to);
        }
        else if (op == QLatin1String("delete"))
        {
            const int n = ops->folderCount(folder);
            if (!ops->removeFolder(folder))
                return fail(tr("No folder “%1”.").arg(folder));
            res.message = tr("folder “%1” deleted; %2 palette(s) moved up").arg(folder).arg(n);
        }
        else
            return fail(tr("palette folder \"name\" [rename \"new\" | delete]"));
        if (!r.atEnd())
            return fail(tr("Don't know “%1”.").arg(r.peek()));
        res.ok = true;
        res.message = QStringLiteral("✓ %1").arg(res.message);
        res.keepSelection = true;
        return res;
    }

    const QLCPalette::PaletteType type = QLCPalette::PaletteType(paletteTypeWord(w1));
    if (type != QLCPalette::Undefined)
    {
        // A new palette: palette <type> ["name"] [value] [in <folder>].
        r.word();
        QVariantList values;
        static const QRegularExpression level(QStringLiteral("^(\\d{1,3})%?$"));
        static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
        const QString before = r.src.left(r.i);
        const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        auto isValue = [type](const QString &v) {
            return type == QLCPalette::Dimmer ? level.match(v).hasMatch() && level.match(v).captured(1).toInt() <= 100
                                              : type == QLCPalette::Color && hex.match(v).hasMatch();
        };
        // [value | settings] [in <folder>], to the end of the line.
        auto rest = [&](Reader t) {
            if (isValue(t.peek()))
                t.word();
            while (type == QLCPalette::Formation && isLineParamKey(attributeKey(t.peek())))
            {
                const QString key = attributeKey(t.word());
                if (ShowTreeController::lineParamValue(key, t.word()).isEmpty())
                    return false;
            }
            return t.atEnd() || (t.word().toLower() == QLatin1String("in") && plainFolder(t, paletteFolders()));
        };
        // A value first: the name is made from it.
        const QString name = isValue(r.peek()) ? QString() : r.freeName(rest);
        if (!inQuotes && !name.isNull())
        {
            static const QRegularExpression inWord(QStringLiteral("\\S\\s+in\\s+\\S"), QRegularExpression::CaseInsensitiveOption);
            bool more = name.contains(QLatin1Char('"')) || name.contains(QLatin1Char('#')) || inWord.match(name).hasMatch()
                        || (type == QLCPalette::Dimmer && level.match(name.section(QLatin1Char(' '), -1)).hasMatch());
            // A setting's word with something after it: `Pairs spread 9`.
            const QStringList nameWords = name.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            for (int k = 0; type == QLCPalette::Formation && k + 1 < nameWords.count(); ++k)
                more = more || isLineParamKey(attributeKey(nameWords.at(k)));
            if (more)
                return clash(before, name);
        }
        const QString v = r.peek();
        if (type == QLCPalette::Dimmer && level.match(v).hasMatch() && level.match(v).captured(1).toInt() <= 100)
        {
            r.word();
            values << qRound(level.match(v).captured(1).toInt() * 255.0 / 100.0);
        }
        else if (type == QLCPalette::Color && hex.match(v).hasMatch())
        {
            r.word();
            values << QLCPalette::colorToString(QColor(v), QColor(Qt::black));
        }
        // A Formation's settings (Q197): spread <-5…+5> group <…> cross <…>,
        // any of them, in any order.
        QList<Look> formation;
        while (type == QLCPalette::Formation && !r.atEnd())
        {
            const QString key = attributeKey(r.peek());
            if (!isLineParamKey(key))
                break;
            r.word();
            const QString word = r.word();
            const QString val = ShowTreeController::lineParamValue(key, word);
            if (val.isEmpty())
                return fail(key == KeySpread ? tr("spread -5 … +5 (0: all on the line's centre), got “%1”.").arg(word)
                            : key == KeyGrouping ? tr("group each | pairs | threes | fours | halves, got “%1”.").arg(word)
                                                 : tr("cross swap | mirror, got “%1”.").arg(word));
            formation << ShowTreeController::lineParamLook(key, val);
        }
        QString path = m_st->suggestPaletteFolder(type);
        if (r.peek().toLower() == QLatin1String("in"))
        {
            r.word();
            const QString folder = PaletteOps::cleanFolder(r.restName());
            if (folder.isEmpty())
                return fail(tr("… in \"folder\""));
            path = PaletteOps::pathForFolder(folder);
        }
        if (!r.atEnd() && !inQuotes && name.isNull())
            return clash(before, r.src.mid(before.length()).trimmed());     // `palette dimmer 50 percent`
        if (!r.atEnd())
            return fail(tr("palette %1 \"name\" %2 [in \"folder\"] -- don't know “%3”")
                        .arg(w1, type == QLCPalette::Dimmer ? QStringLiteral("[0-100]")
                                 : type == QLCPalette::Color ? QStringLiteral("[#rrggbb]")
                                 : type == QLCPalette::Formation ? QStringLiteral("[spread <-5…+5>] [group <…>] [cross swap|mirror]")
                                 : QString(), r.peek()));
        QString nm = name.isNull() ? QString() : name.trimmed();
        if (nm.isEmpty())
            nm = values.isEmpty() ? ops->newName(type) : m_st->suggestPaletteName(type, values);
        for (const QLCPalette *have : m_doc->palettes())
            if (have->type() == type && have->name().compare(nm, Qt::CaseInsensitive) == 0)
                return fail(tr("There is a %1 palette “%2” already.").arg(w1, have->name()));
        bool fromLibrary = false;
        const quint32 id = ops->create(type, path, nm, values, [&](QLCPalette *p) {
            if (type == QLCPalette::Effect)
                fromLibrary = setLibraryEffect(p, nm);
            for (const Look &l : formation)
                ShowTreeController::applyFormationLook(p, l);
        });
        if (id == QLCPalette::invalidId())
            return fail(tr("Couldn't make the palette."));
        const QString folder = PaletteOps::folderOf(m_doc->palette(id));
        res.ok = true;
        res.editPalette = id;
        res.keepSelection = true;
        res.message = folder.isEmpty() ? tr("✓ new %1 palette “%2”").arg(w1, nm)
                                       : tr("✓ new %1 palette “%2” in %3").arg(w1, nm, folder);
        if (type == QLCPalette::Effect && !fromLibrary)
            res.message += tr(". It plays nothing yet: pick its effect in its editor. A name from the effect library makes "
                              "that effect.");
        // Read from a name without quotes: the level is said.
        if (type == QLCPalette::Dimmer && !values.isEmpty() && !name.isNull() && !inQuotes)
            res.message += tr(", at %1").arg(v);
        return res;
    }

    // An existing palette by name, then what to do with it.
    const QString name = r.name(allPaletteNames());
    if (name.isEmpty() && w1 == QLatin1String("strobe"))
        return fail(tr("Strobing is an effect, not a palette type: on the layer's Effect row, ⋯ ▸ Design a New Effect…, "
                       "then Strobe."));
    if (name.isEmpty())
        return fail(tr("No palette “%1”; palette <type> \"name\" makes one. Tab lists them.").arg(r.peek()));
    quint32 pid = QLCPalette::invalidId();
    QList<QLCPalette *> pl = m_doc->palettes();
    std::sort(pl.begin(), pl.end(), [](const QLCPalette *a, const QLCPalette *b) { return a->id() < b->id(); });
    for (const QLCPalette *have : pl)
        if (pid == QLCPalette::invalidId() && ops->isManaged(have->id())
            && have->name().compare(name, Qt::CaseInsensitive) == 0)
            pid = have->id();
    const int afterName = r.i;
    const QString op = r.word().toLower();
    res.keepSelection = true;
    if (op.isEmpty() || op == QLatin1String("edit"))
    {
        if (!r.atEnd())
            return fail(tr("Don't know “%1”.").arg(r.peek()));
        res.ok = true;
        res.editPalette = pid;
        res.message = tr("✓ editing “%1”").arg(name);
        return res;
    }
    if (op == QLatin1String("rename") || op == QLatin1String("name"))
    {
        QString to = r.quoted();
        if (to.isNull())
            to = r.src.mid(r.i).trimmed();
        else if (!r.atEnd())
            return fail(tr("palette <name> rename \"new\" -- then nothing more"));
        if (!ops->rename(pid, to))
            return fail(to.trimmed().isEmpty() ? tr("rename \"new name\"") : tr("It is called that already."));
        res.message = tr("“%1” is “%2”").arg(name, to.trimmed());
    }
    else if (op == QLatin1String("move") || op == QLatin1String("in"))
    {
        const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        QString folder = r.restName();
        if (folder.isNull() && r.atEnd())
            return fail(tr("palette <name> move \"folder\" | none"));
        if (!inQuotes && folder.toLower() == QLatin1String("none"))
            folder.clear();
        if (!r.atEnd())
            return fail(tr("palette <name> move \"folder\" | none -- then nothing more"));
        if (!ops->move({ pid }, folder))
            return fail(tr("“%1” is there already.").arg(name));
        res.message = folder.isEmpty() ? tr("“%1” in no folder").arg(name)
                                       : tr("“%1” in %2").arg(name, PaletteOps::cleanFolder(folder));
    }
    else if (op == QLatin1String("dup") || op == QLatin1String("duplicate"))
    {
        const quint32 id = ops->duplicate(pid);
        if (id == QLCPalette::invalidId())
            return fail(tr("Couldn't duplicate “%1”.").arg(name));
        res.editPalette = id;
        res.message = tr("“%1”").arg(m_doc->palette(id)->name());
    }
    else if (op == QLatin1String("delete"))
    {
        const bool more = !r.atEnd(), anyway = r.word().toLower() == QLatin1String("anyway");
        if (more != anyway || !r.atEnd())
            return fail(tr("palette <name> delete [anyway] -- then nothing more"));
        const QList<PaletteOps::Use> uses = ops->usage(pid);
        if (!uses.isEmpty() && !anyway)
            return fail(tr("“%1” is used by %2. To delete it and clear those uses: palette %3 delete anyway")
                        .arg(name, PaletteOps::usageSummary(uses), typed(name, name.contains(QLatin1Char(' ')))));
        if (context.build == nullptr && askFirst(operateQuestion(tr("delete the palette %1").arg(name)), anyway, &res))
            return res;
        if (!ops->remove({ pid }))
            return fail(tr("Couldn't delete “%1”.").arg(name));
        res.message = uses.isEmpty() ? tr("deleted “%1”").arg(name)
                                     : tr("deleted “%1”, cleared from %2").arg(name, PaletteOps::usageSummary(uses));
    }
    else if (m_doc->palette(pid)->type() == QLCPalette::Effect && m_effectSettings.names && m_effectSettings.setEverywhere)
    {
        // palette Sinelon speed 2 size 40: the effect's settings, for every
        // cue that plays it.
        const QStringList known = m_effectSettings.names(pid);
        r.i = afterName;
        QStringList parts;
        while (!r.atEnd())
        {
            const QString setting = r.name(known);
            if (setting.isEmpty())
                return fail(tr("“%1” has no setting “%2”. It has: %3.").arg(name, r.peek(), known.join(QStringLiteral(", "))));
            QString value = m_effectSettings.values ? r.name(m_effectSettings.values(pid, setting)) : QString();
            if (value.isEmpty())
                value = r.quoted();
            if (value.isEmpty())
                value = r.word();
            QString said;
            const QString why = m_effectSettings.setEverywhere(pid, setting, value, &said);
            if (!why.isEmpty())
                return fail(why);
            parts << said;
        }
        const QList<PaletteOps::Use> uses = ops->usage(pid);
        res.message = tr("“%1” %2").arg(name, parts.join(QStringLiteral(", ")));
        if (!uses.isEmpty())
            res.message += tr(", wherever it plays: %1").arg(PaletteOps::usageSummary(uses));
    }
    else
        return fail(tr("palette <name> rename \"new\" | move <folder> | dup | delete | edit"));
    res.ok = true;
    res.message = QStringLiteral("✓ %1").arg(res.message);
    return res;
}

ShowTreeCommand::Result ShowTreeCommand::runHitCode(const QString &rest, const QString &code, quint32 hit,
                                                    const Context &context)
{
    Result res;
    res.context = context;
    if (hit == invalidId())
    {
        res.message = tr("No hit %1.").arg(code.toUpper());
        return res;
    }
    Reader r;
    r.src = rest;
    const bool renames = r.peek().toLower() == QLatin1String("rename");
    if (renames)
        r.word();
    const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
    const QString name = renames || inQuotes ? r.restName() : QString();
    if (!r.atEnd() || (renames && name.isNull()))
    {
        res.message = tr("%1 [rename] \"name\"").arg(code.toUpper());
        return res;
    }
    const QString was = m_st->hitCode(hit);
    if (!name.isNull() && name != m_st->cue(hit)->name)
        m_st->renameNode(hit, name);
    const CueList *l = m_st->listOfCue(hit);
    res.context.list = l->id;
    m_st->cueList(l->id, &res.context.production);
    res.context.cue = hit;
    res.context.layer = invalidId();
    res.ok = true;
    res.message = QStringLiteral("✓ %1").arg(tr("hit %1").arg(m_st->cueLabel(*l, l->indexOf(hit))));
    return res;
}

QString ShowTreeCommand::runHitFolder(const QString &rest, quint32 section, const QStringList &folders, QString *said)
{
    // hit folder "name" [rename "new" | delete]
    Reader r;
    r.src = rest;
    const QString usage = tr("hit folder \"name\" [rename \"new\" | delete]");
    const QString folder = PaletteOps::cleanFolder(r.freeName([](Reader t) {
        const QString op = t.word().toLower();
        return op == QLatin1String("delete") ? t.atEnd() : op == QLatin1String("rename");
    }, folders));
    if (folder.isEmpty())
        return usage;
    if (section == invalidId())
        return tr("No hits yet: hit \"name\" makes one.");
    QString have = folder;
    for (const QString &f : folders)
        if (f.compare(folder, Qt::CaseInsensitive) == 0)
            have = f;
    const bool there = folders.contains(have);
    const QString op = r.word().toLower();
    if (op.isEmpty())
    {
        if (there || !m_st->addLookFolder(section, folder))
            return tr("There is a folder “%1” already.").arg(have);
        *said = tr("new folder “%1”").arg(folder);
        return QString();
    }
    if (op != QLatin1String("rename") && (op != QLatin1String("delete") || !r.atEnd()))
        return usage;
    const QString to = op == QLatin1String("rename") ? r.restName() : QString();
    if (op == QLatin1String("rename") && to.isNull())
        return usage;
    if (!there)
        return tr("No folder “%1”.").arg(folder);
    if (op == QLatin1String("rename"))
    {
        if (!m_st->renameLookFolder(section, have, to))
            return tr("Couldn't rename “%1” to “%2”.").arg(have, to);
        *said = tr("folder “%1” is “%2”").arg(have, to);
    }
    else
    {
        if (!m_st->removeLookFolder(section, have))
            return tr("Couldn't delete “%1”.").arg(have);
        *said = tr("folder “%1” deleted; what was in it moved up").arg(have);
    }
    return QString();
}

ShowTreeCommand::Result ShowTreeCommand::runLook(const QString &line, const Context &context)
{
    Result res;
    res.context = context;
    Context &ctx = res.context;
    Reader r;
    r.src = line.trimmed();
    QString w0 = r.word().toLower();
    if (w0 == QLatin1String("hit"))   // Q77: the busking word; "look" still works
        w0 = QStringLiteral("look");
    auto fail = [&res, &context](const QString &why) {
        res.message = why;
        res.context = context;
        return res;
    };
    if (m_st->production(ctx.production) == nullptr)
        return fail(tr("Select a production first (+ Production)."));
    const quint32 section = m_st->looksSection(ctx.production);

    if (w0 == QLatin1String("look"))
    {
        const QString before = r.src.left(r.i);
        const bool inQuotes = r.src.mid(r.i).trimmed().startsWith(QLatin1Char('"'));
        const QStringList folders = lookFolderNames(ctx);
        if (r.peek().toLower() == QLatin1String("folder") && !inQuotes
            && !lookNames(ctx).contains(r.src.mid(r.i).trimmed(), Qt::CaseInsensitive))
        {
            const QString why = runHitFolder(r.src.mid(r.i).trimmed().mid(6), section, folders, &res.message);
            if (!why.isEmpty())
                return fail(why);
            res.ok = true;
            res.message = QStringLiteral("✓ %1").arg(res.message);
            res.keepSelection = true;
            return res;
        }
        auto place = [](Reader t) {             // for cue … | for list
            if (t.word().toLower() != QLatin1String("for"))
                return false;
            const QString what = t.word().toLower();
            return what == QLatin1String("cue") || (what == QLatin1String("list") && t.atEnd());
        };
        const QString name = r.freeName([&](Reader t) {
            if (place(t))
                return true;
            return t.word().toLower() == QLatin1String("in") && plainFolder(t, folders);
        }, lookNames(ctx));
        static const QRegularExpression inWord(QStringLiteral("\\S\\s+in\\s+\\S"), QRegularExpression::CaseInsensitiveOption);
        if (!inQuotes && !name.isNull() && !lookNames(ctx).contains(name, Qt::CaseInsensitive)
            && (name.contains(QLatin1Char('"')) || inWord.match(name).hasMatch() || readsAsLook(name)))
        {
            res.needsQuotes = true;
            return fail(quoteHint(before, name));
        }
        if (name.trimmed().isEmpty())
            return fail(tr("hit \"name\" [in \"folder\"]"));
        QString folder;
        bool folderGiven = false;
        if (r.peek().toLower() == QLatin1String("in"))
        {
            r.word();
            folder = r.freeName(place, folders);
            folderGiven = true;
        }
        if (r.peek().toLower() == QLatin1String("for"))
        {
            // hit "name" for cue 2.3 | for list: a hit that fires only while that cue (list) is live.
            r.word();
            const QString what = r.word().toLower();
            const QString usage = tr("hit \"name\" for cue <number> | for list");
            if (folderGiven)
                return fail(tr("A hit for a cue or list stays with it, in no folder: leave out “in”."));
            HitScope scope = HitScope::List;
            quint32 place = invalidId();
            QString where;
            if (what == QLatin1String("cue"))
            {
                const QString num = r.word();
                if (num.isEmpty() || !r.atEnd())
                    return fail(usage);
                scope = HitScope::Cue;
                const CueList *list = m_st->cueList(ctx.list);
                if (list == nullptr || list->looks)
                    return fail(tr("Select a cue list first: the cue number is read in it."));
                const CueList *main = list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
                QString why;
                const QString number = numberHere(num, *list, ctx, &why);
                if (number.isEmpty())
                    return fail(why);
                for (const CueList *l : { list, main })
                    for (int k = 0; l != nullptr && place == invalidId() && k < l->cues.count(); ++k)
                        if (answersTo(m_st->cueNumber(*l, k), number))
                            place = l->cues.at(k).id;
                if (place == invalidId())
                    return fail(tr("No cue %1 in %2: a hit for a cue needs the cue to exist.")
                                    .arg(num, list->name));
                where = tr("cue %1").arg(num);
            }
            else if (what == QLatin1String("list"))
            {
                if (!r.atEnd())
                    return fail(usage);
                const CueList *list = m_st->cueList(ctx.list);
                if (list == nullptr || list->looks || list->isSubCues())
                    return fail(tr("Select a cue list first: the hit is for that list."));
                place = list->id;
                where = tr("list %1").arg(list->name);
            }
            else
                return fail(usage);
            quint32 have = invalidId();
            for (quint32 h : m_st->hitsAt(scope, place))
                if (have == invalidId() && m_st->cue(h) != nullptr
                    && m_st->cue(h)->name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
                    have = h;
            const bool existed = have != invalidId();
            if (!existed)
                have = m_st->addHit(scope, place, name.trimmed());
            if (have == invalidId())
                return fail(tr("Couldn't make the hit."));
            ctx.list = m_st->looksSection(ctx.production);
            ctx.cue = have;
            ctx.layer = invalidId();
            res.message = existed ? tr("hit “%1” for %2").arg(name.trimmed(), where)
                                  : tr("new hit “%1” for %2").arg(name.trimmed(), where);
            res.ok = true;
            res.message = QStringLiteral("✓ %1").arg(res.message);
            return res;
        }
        if (!r.atEnd())
            return fail(tr("hit \"name\" [in \"folder\" | for cue <number> | for list] -- don't know “%1”")
                            .arg(r.peek()));
        quint32 have = invalidId();
        if (const CueList *l = m_st->cueList(section))
            for (const Cue &c : l->cues)
                if (have == invalidId() && c.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
                    have = c.id;
        if (have != invalidId())
        {
            if (folderGiven)
                m_st->setLookFolder({ have }, folder);
            ctx.list = section;
            ctx.cue = have;
            ctx.layer = invalidId();
            res.message = tr("hit “%1”").arg(name.trimmed());
        }
        else
        {
            // After the selected look, else at the end.
            const quint32 after = m_st->isLook(ctx.cue) ? ctx.cue : invalidId();
            if (!folderGiven && after != invalidId())
                if (const Cue *c = m_st->cue(after))
                    folder = c->folder;
            const quint32 id = m_st->addLook(ctx.production, name.trimmed(), folder, after);
            if (id == invalidId())
                return fail(tr("Couldn't make the hit."));
            ctx.list = m_st->looksSection(ctx.production);
            ctx.cue = id;
            ctx.layer = invalidId();
            res.message = folderGiven && !folder.isEmpty() ? tr("new hit “%1” in %2").arg(name.trimmed(), folder)
                                                           : tr("new hit “%1”").arg(name.trimmed());
        }
    }
    else if (w0 == QLatin1String("vcpage"))
    {
        if (!r.atEnd())
            return fail(tr("vcpage -- then nothing more"));
        if (section == invalidId() || m_st->looksIn(section, QString()).isEmpty())
            return fail(tr("No hits yet: hit \"name\" makes one."));
        QString folder;
        if (m_st->isLook(ctx.cue))
            if (const Cue *c = m_st->cue(ctx.cue))
                folder = c->folder;
        if (!m_vcPageMaker)
            return fail(tr("No Virtual Console here."));
        QString msg;
        if (!m_vcPageMaker(section, folder, m_st->isLook(ctx.cue) ? ctx.cue : invalidId(), &msg))
            return fail(msg.isEmpty() ? tr("Couldn't make the VC page.") : msg);
        res.message = msg;
        res.keepSelection = true;
    }
    else
    {
        // adopt <scene>
        const QString name = r.name(functionNames());
        if (name.isEmpty())
            return fail(tr("adopt <scene>: no function “%1”. Tab lists them.").arg(r.peek()));
        if (!r.atEnd())
            return fail(tr("adopt <scene> -- then nothing more"));
        quint32 fid = invalidId();
        for (const Function *f : m_doc->functions())
            if (fid == invalidId() && !m_st->isGenerated(f->id()) && f->name().compare(name, Qt::CaseInsensitive) == 0)
                fid = f->id();
        QString why;
        const quint32 id = m_st->adoptAsLook(ctx.production, fid, &why);
        if (id == invalidId())
            return fail(why);
        ctx.list = m_st->looksSection(ctx.production);
        ctx.cue = id;
        ctx.layer = invalidId();
        res.message = why.isEmpty() ? tr("“%1” is a hit").arg(name)
                                    : tr("“%1” is a hit, played as it is (%2)").arg(name, why);
    }
    res.ok = true;
    res.message = QStringLiteral("✓ %1").arg(res.message);
    return res;
}

/****************************************************************************
 * What may come next in a line of looks (the commands: CommandForm)
 ****************************************************************************/

QStringList ShowTreeCommand::effectSettingNames(quint32 palette) const
{
    // Not one that reads as something else after an effect (`spread`, which
    // is the layer's own; `fade`): palette <effect> spread sets that one.
    QStringList out;
    if (m_effectSettings.names)
        for (const QString &n : m_effectSettings.names(palette))
        {
            const QString first = n.section(QLatin1Char(' '), 0, 0);
            if (attributeKey(first).isEmpty() && !isTimingWord(first))
                out << n;
        }
    return out;
}

QStringList ShowTreeCommand::effectSettingsIn(const Context &context) const
{
    QStringList out;
    const CueList *list = m_effectSettings.names ? m_st->cueList(context.list) : nullptr;
    const int at = list == nullptr ? -1 : list->indexOf(context.cue);
    if (at < 0)
        return out;
    const QList<ResolvedCue> resolved = m_st->resolved(*list);
    for (const ResolvedLayer &l : resolved.at(at).layers)
        for (auto it = l.values.constBegin(); it != l.values.constEnd(); ++it)
            if (isEffectKey(it.key()) && !it.value().look.none && !it.value().look.palettes.isEmpty())
                for (const QString &n : effectSettingNames(it.value().look.palettes.first()))
                    if (!out.contains(n, Qt::CaseInsensitive))
                        out << n;
    return out;
}

bool ShowTreeCommand::looksNext(const QString &head, const Context &context, QStringList *out, int from) const
{
    // Read @a head as run() would, word by word, and say what may come next.
    // A head that doesn't read (a misspelt name) offers nothing.
    out->clear();
    Reader r;
    r.src = head;
    const QStringList none({ "none", "off", "clear" });

    // attribute value, attribute value… to the end.
    auto assigns = [&]() -> bool {
        bool afterLook = false;        // a look that can have its own timing came just before
        for (;;)
        {
            if (r.atEnd())
            {
                *out = attributeWords();
                if (afterLook)
                    *out << QStringLiteral("fade") << QStringLiteral("delay") << QStringLiteral("curve");
                return true;
            }
            const QString kw = r.word();
            if (afterLook && kw.compare(QLatin1String("delay"), Qt::CaseInsensitive) == 0)
            {
                if (r.atEnd())
                {
                    *out = QStringList({ "0", "0.5", "1", "2" });
                    return true;
                }
                bool ok = false;
                typedNumber(r.word(), &ok);
                if (!ok)
                    return false;
                continue;
            }
            if (afterLook && kw.compare(QLatin1String("curve"), Qt::CaseInsensitive) == 0)
            {
                if (r.atEnd())
                {
                    *out = QStringList({ "smooth", "easein", "easeout", "straight", "cue" });
                    return true;
                }
                if (curveShape(r.word(), true) == NoCurve)
                    return false;
                continue;
            }
            if (afterLook && kw.compare(QLatin1String("fade"), Qt::CaseInsensitive) == 0)
            {
                // fade 2 | in 2 out 1 | cue | atonce
                if (r.atEnd())
                {
                    *out = QStringList({ "cue", "atonce", "in", "out", "1", "2" });
                    return true;
                }
                bool any = false;
                QStringList ways({ "in", "out" });
                for (;;)
                {
                    const QString w = r.peek().toLower();
                    bool ok = false;
                    if (w == QLatin1String("in") || w == QLatin1String("out"))
                    {
                        r.word();
                        if (r.atEnd())
                        {
                            *out = QStringList({ "0.5", "1", "2" });
                            return true;
                        }
                        typedNumber(r.word(), &ok);
                        if (!ok)
                            return false;
                        ways.removeAll(w);
                        if (r.atEnd())
                        {
                            // The other way's time, or on with the line.
                            *out = ways + attributeWords() + QStringList({ "delay", "curve" });
                            return true;
                        }
                    }
                    else if (w == QLatin1String("cue") || w == QLatin1String("follow") || w == QLatin1String("atonce")
                             || w == QLatin1String("snap") || w == QLatin1String("none"))
                    {
                        r.word();
                    }
                    else if (double in = 0, out = 0; (typedNumber(w, &ok) >= 0.0 && ok) || twoTimes(w, &in, &out))
                    {
                        r.word();
                    }
                    else
                    {
                        break;
                    }
                    any = true;
                }
                if (!any)
                    return false;
                continue;
            }
            if (isBareLevel(kw))
            {
                afterLook = true;
                continue;
            }
            const QString key = attributeKey(kw);
            if (key.isEmpty())
                return false;
            if (key == stepWordKey())
            {
                // step <colour> <colour>… [fade | wave] [time <s>] [spread <n>]
                afterLook = true;       // it is an effect: a delay, a curve
                int colours = 0;
                while (!r.atEnd() && !r.name(paletteNames(KeyColour)).isEmpty())
                    ++colours;
                for (;;)
                {
                    if (r.atEnd())
                    {
                        *out = paletteNames(KeyColour);
                        if (colours >= 2)
                            *out += QStringList({ "fade", "wave", "time", "spread", "delay", "curve" }) + attributeWords();
                        return true;
                    }
                    const QString w = r.peek().toLower();
                    if (w == QLatin1String("fade") || w == QLatin1String("wave"))
                        r.word();
                    else if (w == QLatin1String("time") || w == QLatin1String("spread"))
                    {
                        r.word();
                        if (r.atEnd())
                        {
                            *out = w == QLatin1String("time") ? QStringList({ "0.5", "1", "2" })
                                                              : QStringList({ "0", "1", "2" });
                            return true;
                        }
                        bool ok = false;
                        typedNumber(r.word(), &ok);
                        if (!ok)
                            return false;
                    }
                    else
                        break;
                }
                if (colours < 2)
                    return false;
                continue;
            }
            afterLook = key != KeyFormation && !isLineParamKey(key);
            const bool aim = kw.compare(QLatin1String("aim"), Qt::CaseInsensitive) == 0;
            // The plain words its value may be (swap, pairs, none): the table's.
            const QStringList plain = form(word(kw)).valueWords() + QStringList({ "off" });
            if (r.atEnd())
            {
                if (key == KeySpread)
                    *out = QStringList({ "-5", "-2.5", "0", "+2.5", "+5" });
                else if (aim)
                    *out = stageTargetNames() + paletteNames(key);
                else if (!isLineParamKey(key))
                    *out = key == KeyEffectPrefix ? effectNames() : paletteNames(key);
                // Palettes, then a ring's slots no palette is named for.
                if (key == KeyColour)
                    for (const QString &m : colourMacroNames())
                        if (!out->contains(m, Qt::CaseInsensitive))
                            *out << m;
                if (key == KeyEffectPrefix)
                    *out += effectSettingsIn(context);
                *out += plain;
                return true;
            }
            const QString next = r.peek().toLower();
            if (none.contains(next))
            {
                r.word();
                afterLook = false;
                continue;
            }
            if (key == KeyFormation && next == QLatin1String("save"))
            {
                r.word();
                r.quoted();
                continue;
            }
            if (isLineParamKey(key))
            {
                if (ShowTreeController::lineParamValue(key, r.word()).isEmpty())
                    return false;
                continue;
            }
            if (aim && !r.name(stageTargetNames()).isEmpty())
                continue;
            const bool named = !r.name(key == KeyEffectPrefix ? effectNames() : paletteNames(key)).isEmpty();
            if (key == KeyEffectPrefix && m_effectSettings.names)
            {
                // Its settings, after its name or straight after effect.
                QStringList known;
                for (const QLCPalette *p : m_doc->palettes())
                    if (isEffectKey(m_st->keyForPalette(p->id())))
                        for (const QString &n : effectSettingNames(p->id()))
                            if (!known.contains(n, Qt::CaseInsensitive))
                                known << n;
                bool any = named;
                for (;;)
                {
                    if (r.atEnd() && any)
                    {
                        *out = effectSettingsIn(context) + attributeWords()
                               + QStringList({ "fade", "delay", "curve" });
                        return true;
                    }
                    const QString setting = r.name(known);
                    if (setting.isEmpty())
                        break;
                    any = true;
                    QStringList choices;
                    for (const QLCPalette *p : m_doc->palettes())
                        if (m_effectSettings.values && isEffectKey(m_st->keyForPalette(p->id())))
                            for (const QString &v : m_effectSettings.values(p->id(), setting))
                                if (!choices.contains(v, Qt::CaseInsensitive))
                                    choices << v;
                    if (r.atEnd())
                    {
                        *out = choices;
                        return true;
                    }
                    if (r.name(choices).isEmpty() && r.quoted().isEmpty())
                        r.word();
                }
                if (any)
                    continue;
            }
            if (named)
                continue;
            if (key == KeyDimmer && isBareLevel(next))
            {
                r.word();
                continue;
            }
            if (key == KeyColour && !r.name(colourMacroNames()).isEmpty())
                continue;
            if (key == KeyColour && !readGelOrKelvin(r).isEmpty())
                continue;
            if (afterLook && key != KeyEffectPrefix && isTimingWord(next))
                continue;       // the look already there
            if (plain.contains(next))
            {
                r.word();
                continue;
            }
            static const QRegularExpression value(QStringLiteral("^(\\d{1,3}%?|#[0-9a-fA-F]{6})$"));
            if (key == KeyEffectPrefix || !value.match(next).hasMatch())
                return false;
            r.word();
        }
    };
    // Names one after another (or joined by '+', or ',' for another layer).
    std::function<bool(const QStringList &)> names;
    names = [&](const QStringList &all) -> bool {
        bool joined = false;
        int n = 0;
        for (;;)
        {
            if (r.atEnd())
            {
                *out = all;
                if (!joined && n > 0)
                    *out += attributeWords() + QStringList({ "at", "full", "out", "in" });
                return true;
            }
            const int save = r.i;
            joined = r.comma() || r.plus();
            if (joined && r.atEnd())
                continue;
            if (r.name(all).isEmpty())
            {
                r.i = save;
                break;
            }
            joined = false;
            ++n;
        }
        if (n > 0 && r.peek().toLower() == QLatin1String("in"))
        {
            // … in <parent>: a child layer, then its looks.
            r.word();
            return names(all);
        }
        return n > 0 && assigns();
    };
    // `cue look …`, a line in Build, the layers selected: from a look on.
    if (from >= 0)
    {
        r.i = from;
        return assigns();
    }
    if (r.peek().toLower() == QLatin1String("layer"))
        r.word();
    QStringList targets = targetNames();
    // Named layers of the selected cue complete too.
    if (const Cue *c = m_st->cue(context.cue))
        for (const Layer &l : c->layers)
            if (!l.name.isEmpty() && !l.target.isOpaque() && !targets.contains(l.name, Qt::CaseInsensitive))
                targets << l.name;
    return names(targets);
}

/****************************************************************************
 * Spell-check
 ****************************************************************************/

QStringList ShowTreeCommand::lineWords(const QString &line)
{
    QStringList toks;
    QString cur;
    bool quoted = false, any = false;
    for (const QChar c : line.trimmed())
    {
        if (c == QLatin1Char('"'))
        {
            quoted = !quoted;
            any = true;
        }
        else if (c == QLatin1Char(' ') && !quoted)
        {
            if (any)
                toks << cur;
            cur.clear();
            any = false;
        }
        else
        {
            cur += c;
            any = true;
        }
    }
    if (any)
        toks << cur;
    return toks;
}

QString ShowTreeCommand::suggest(const QString &line, const Context &context) const
{
    QString path;
    if (context.build == nullptr && pathStart(line, &path) >= 0)
        return pathFix(line, context);
    QStringList toks = lineWords(line);
    if (toks.isEmpty())
        return QString();
    bool changed = false;
    // "go 1.2.3", "goto 1.2.3": a cue by number is `cue 1.2.3`.
    static const QRegularExpression cueNumber(QStringLiteral("^[0-9]+(\\.[0-9]+)*$"));
    if (toks.count() >= 2 && QStringList({ "go", "goto", "jump" }).contains(toks.first().toLower())
        && cueNumber.match(toks.at(1)).hasMatch())
    {
        toks[0] = QStringLiteral("cue");
        changed = true;
    }

    auto hasLetter = [](const QString &s) {
        for (const QChar c : s)
            if (c.isLetter())
                return true;
        return false;
    };

    QString head;
    int i = 0;
    while (i < toks.count())
    {
        QStringList cands;
        candidates(head, context, &cands);
        // A line may start with an attribute (`dimmer 50`: the selected
        // layers), which Tab doesn't offer first.
        if (head.isEmpty())
            for (const Word &w : words())
                if (w.attribute)
                    cands << w.word << w.aliases;
        // Nor the other words for one: dim for dimmer.
        static const QRegularExpression level(QStringLiteral("^(\\d+%?|[+-]\\d+|full|out)$"),
                                              QRegularExpression::CaseInsensitiveOption);
        QStringList whole = cands;
        for (const Word &w : words())
            if (w.attribute && !head.isEmpty() && cands.contains(w.word))
                whole << w.aliases;
        if (i + 1 >= toks.count() || !level.match(toks.at(i + 1)).hasMatch())
            whole.removeAll(QStringLiteral("at"));      // "AT W AL" is a name, "at 50" a level
        const int most = qMin(4, int(toks.count()) - i);

        // A word that already stands there, whole (the longest run of
        // words first: "AT W ALL").
        int exactWords = 0;
        for (int k = most; k >= 1 && exactWords == 0; --k)
        {
            const QString chunk = toks.mid(i, k).join(QLatin1Char(' '));
            for (const QString &c : whole)
                if (c.compare(chunk, Qt::CaseInsensitive) == 0)
                {
                    exactWords = k;
                    break;
                }
        }
        if (exactWords > 0)
        {
            head += typed(toks.mid(i, exactWords).join(QLatin1Char(' ')), false) + QLatin1Char(' ');
            i += exactWords;
            continue;
        }

        // Lanterns off, where an attribute could be: out (not a light of
        // that beginning). Steps Blue: the palette, with its attribute.
        const bool looks = !head.isEmpty() && cands.contains(QStringLiteral("out"), Qt::CaseInsensitive);
        if (looks && toks.at(i).compare(QLatin1String("off"), Qt::CaseInsensitive) == 0)
        {
            head += QStringLiteral("out ");
            ++i;
            changed = true;
            continue;
        }
        int paletteWords = 0;
        for (int k = most; looks && k >= 1 && paletteWords == 0; --k)
        {
            const QString chunk = toks.mid(i, k).join(QLatin1Char(' '));
            QStringList ways;               // Blue, a colour and a beam: no telling
            for (const QLCPalette *p : m_doc->palettes())
                if (p->name().compare(chunk, Qt::CaseInsensitive) == 0 && !m_st->isInlinePalette(p->id()))
                    if (const QString word = typedAttribute(m_st->keyForPalette(p->id())); !word.isEmpty())
                        if (const QString way = word + QLatin1Char(' ') + typed(p->name(), false); !ways.contains(way))
                            ways << way;
            if (ways.count() == 1)
            {
                head += ways.first() + QLatin1Char(' ');
                paletteWords = k;
            }
        }
        if (paletteWords > 0)
        {
            i += paletteWords;
            changed = true;
            continue;
        }

        // Else the nearest that could: a small edit distance, or the one
        // word the typed part begins. Numbers and values are left alone.
        int bestD = 99, bestK = 0, prefixK = 0;
        QString best, prefix;
        for (int k = 1; k <= qMin(3, most); ++k)
        {
            const QString chunk = toks.mid(i, k).join(QLatin1Char(' '));
            // A number is never put right, a sub-cue's and a hit's (S4, H3) too.
            if (chunk.length() < 3 || !hasLetter(chunk) || isCueCode(chunk) || ShowTreeController::isHitCode(chunk))
                continue;
            const QString t = chunk.toLower();
            const int limit = t.length() >= 8 ? 2 : 1;
            QStringList begun;
            for (const QString &c : cands)
            {
                if (!hasLetter(c))
                    continue;
                const QString lc = c.toLower();
                if (lc.startsWith(t) && !begun.contains(c))
                    begun << c;
                const int d = typoDistance(t, lc);
                if (d <= limit && (d < bestD || (d == bestD && k > bestK)))
                {
                    bestD = d;
                    bestK = k;
                    best = c;
                }
            }
            if (begun.count() == 1 && prefixK == 0)
            {
                prefixK = k;
                prefix = begun.first();
            }
        }
        if (bestK == 0 && prefixK > 0)
        {
            bestK = prefixK;
            best = prefix;
        }
        if (bestK > 0)
        {
            head += typed(best, false) + QLatin1Char(' ');
            i += bestK;
            changed = true;
            continue;
        }
        head += toks.at(i).contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\" ").arg(toks.at(i))
                                                       : toks.at(i) + QLatin1Char(' ');
        ++i;
    }
    const QString out = head.trimmed();
    return changed && out.compare(line.trimmed(), Qt::CaseSensitive) != 0 ? out : QString();
}

/****************************************************************************
 * Typo or language: what a failed line reads as
 ****************************************************************************/

// The command line's own words, lower case: every word of the table and its
// aliases, the words its syntax lines spell out (thru, each, on, off,
// apply…; placeholders and quoted examples left out), the attribute
// aliases and the Show Tree words.
static const QSet<QString> &grammarWords()
{
    static const QSet<QString> set = [] {
        QSet<QString> s;
        static const QRegularExpression placeholder(QStringLiteral("<[^>]*>|\"[^\"]*\""));
        static const QRegularExpression word(QStringLiteral("[a-z][a-z-]*"));
        for (const ShowTreeCommand::Word &w : ShowTreeCommand::words())
        {
            s.insert(w.word.toLower());
            for (const QString &a : w.aliases)
                if (a != QLatin1String("at"))           // "blue at the chorus" is plain words
                    s.insert(a.toLower());
            QString syntax = w.syntax.toLower();
            syntax.remove(placeholder);
            QRegularExpressionMatchIterator it = word.globalMatch(syntax);
            while (it.hasNext())
                s.insert(it.next().captured(0));
        }
        for (const char *w : { "color", "dim", "level", "pos", "focus", "frost", "iris", "strobe", "fx", "redo",
                               "go", "cut", "workbench", "textcolor", "cue-only", "grouping", "help", "thru" })
            s.insert(QString::fromLatin1(w));
        return s;
    }();
    return set;
}

// Words that make a line read as language when the grammar doesn't own them.
static const QSet<QString> &languageWords()
{
    static const QSet<QString> set {
        "the", "a", "an", "to", "for", "with", "and", "or", "but", "of", "from", "into", "onto", "over",
        "under", "after", "before", "during", "while", "when", "whenever", "then", "than", "so", "that",
        "this", "these", "those", "it", "its", "it's", "them", "they", "their", "there", "here", "me", "my",
        "i", "i'm", "you", "your", "we", "us", "our", "please", "pls", "can", "could", "would", "should",
        "will", "make", "let", "lets", "let's", "all", "every", "everything", "everyone", "anything",
        "something", "nothing", "some", "any", "more", "less", "bit", "little", "very", "really", "just",
        "also", "too", "like", "want", "need", "nice", "now", "again", "same", "other", "another", "by",
        "as", "at", "up", "down", "about", "between", "until", "till", "is", "are", "was", "were", "be",
        "been", "do", "does", "did", "have", "has", "had", "not", "no", "don't", "dont", "isn't", "why",
        "what", "what's", "whats", "how", "which", "where", "who", "whose", "seconds", "second", "secs",
        "minutes", "minute", "percent", "half", "slowly", "quickly", "slow", "fast", "brighter",
        "darker", "warmer", "cooler", "if", "only", "both", "next", "last", "first", "one", "ones" };
    return set;
}

// A first word that asks: the line is a question.
static bool questionWord(const QString &w)
{
    static const QSet<QString> set { "why", "what", "what's", "whats", "how", "which", "where", "who",
                                     "whose", "when", "is", "are", "was", "were", "does", "do", "did",
                                     "can", "could", "should", "would", "will", "has", "have", "explain",
                                     "tell" };
    return set.contains(w);
}

// A number, a cue number, a time, a level or a colour: a value, not a word.
static bool valueToken(const QString &t)
{
    static const QRegularExpression value(
        QStringLiteral("^([+-]?[0-9]+([.,][0-9]+)*(%|s|ms)?|#[0-9a-fA-F]{6}|[,+@/()*=-]+)$"));
    return value.match(t).hasMatch();
}

ShowTreeCommand::Failure ShowTreeCommand::classifyFailure(const QString &line, const Context &context,
                                                          bool unparsed) const
{
    Failure f;
    QString path;
    if (context.build == nullptr && pathStart(line, &path) >= 0)
    {
        // A place that isn't there: never language, whatever it is called.
        // But "open the curtain" is no place's name: it reads as it does.
        f.kind = Failure::Typo;
        f.fix = pathFix(line, context);
        if (!f.fix.isEmpty() || (path != QLatin1String("open") && path != QLatin1String("close")))
            return f;
        f = Failure();
    }
    QString text = line.trimmed();
    if (text.endsWith(QLatin1Char('?')))
    {
        f.question = true;
        text.chop(1);
    }
    // Commas and "+" join targets ("Towers,Steps"): words either side.
    text.replace(QLatin1Char(','), QStringLiteral(" , "));
    const QStringList toks = lineWords(text);

    // The show's names, whole (a name of several words counts once).
    QStringList names = targetNames() + functionNames() + allPaletteNames() + listNames(context)
                        + colourMacroNames() + reusableNames() + stageTargetNames() + setNames()
                        + lookNames(context) + paletteFolders() + groupShortNames().keys();
    for (const Production &p : m_st->productions())
        names << p.name;
    QSet<QString> whole;
    QSet<QString> single;           // the names' words alike, for near misses
    for (const QString &n : names)
    {
        const QString l = n.toLower();
        if (l.isEmpty())
            continue;
        whole.insert(l);
        if (!l.contains(QLatin1Char(' ')))
            single.insert(l);
    }
    const QSet<QString> &grammar = grammarWords();
    const QSet<QString> &lang = languageWords();

    auto hasLetter = [](const QString &s) {
        for (const QChar c : s)
            if (c.isLetter())
                return true;
        return false;
    };
    auto nearMissOf = [&](const QString &t) {
        if (t.length() < 3)
            return false;
        const int limit = t.length() >= 8 ? 2 : 1;
        for (const QSet<QString> *set : { &grammar, static_cast<const QSet<QString> *>(&single) })
            for (const QString &c : *set)
                if (qAbs(int(c.length()) - int(t.length())) <= limit && typoDistance(t, c) <= limit)
                    return true;
        return false;
    };

    int i = 0;
    while (i < toks.count())
    {
        const QString t = toks.at(i).toLower();
        if (!hasLetter(t) || valueToken(t))
        {
            ++i;
            continue;
        }
        // A name of several words, typed whole ("AT W ALL", "FOH 3").
        int run = 0;
        for (int k = qMin(4, int(toks.count()) - i); k >= 2 && run == 0; --k)
            if (whole.contains(toks.mid(i, k).join(QLatin1Char(' ')).toLower()))
                run = k;
        if (run > 0)
        {
            ++f.words;
            ++f.known;
            i += run;
            continue;
        }
        // ...or a typo away from one ("AT W AL").
        for (int k = qMin(4, int(toks.count()) - i); k >= 2 && run == 0; --k)
        {
            const QString chunk = toks.mid(i, k).join(QLatin1Char(' ')).toLower();
            const int limit = chunk.length() >= 8 ? 2 : 1;
            for (const QString &w : whole)
                if (w.contains(QLatin1Char(' ')) && qAbs(int(w.length()) - int(chunk.length())) <= limit
                    && typoDistance(chunk, w) <= limit)
                {
                    run = k;
                    break;
                }
        }
        if (run > 0)
        {
            ++f.words;
            ++f.nearMiss;
            i += run;
            continue;
        }
        ++f.words;
        if (i == 0 && questionWord(t) && !grammar.contains(t))
            f.question = true;
        if (lang.contains(t) && !grammar.contains(t))
            ++f.language;
        else if (grammar.contains(t) || whole.contains(t) || t.startsWith(QLatin1Char('#')))
            ++f.known;
        else if (nearMissOf(t))
            ++f.nearMiss;
        else
            ++f.unknown;
        ++i;
    }

    f.fix = suggest(line, context);
    const int foreign = f.language + f.unknown;
    if ((f.question && f.words >= 2) || f.language >= 2 || (f.language >= 1 && f.unknown >= 1) || foreign >= 3
        || (f.words >= 6 && foreign * 2 >= f.words))
        f.kind = Failure::Language;
    else if (foreign == 0 || (!unparsed && f.language == 0))
        f.kind = Failure::Typo;
    else
        f.kind = Failure::Unsure;
    return f;
}
