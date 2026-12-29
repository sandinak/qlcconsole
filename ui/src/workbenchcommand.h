/*
  Q Light Controller Plus
  workbenchcommand.h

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

#ifndef WORKBENCHCOMMAND_H
#define WORKBENCHCOMMAND_H

#include <QStringList>
#include <QWidget>
#include <QPointer>
#include <functional>

#include "showtreecommand.h"

class OperationRegistry;
class QTextBrowser;
class QToolButton;
class QLineEdit;
class QMimeData;
class QLabel;
class Doc;
class QAbstractItemView;
class CommandCompleter;
class CommandClicks;
class CommandKeys;
class AiCommandLine;

/** @addtogroup ui_functions
 * @{
 */

/**
 * The command bar in Build (docs/design/WORKFLOW_DESIGN.md W6): the Show
 * Tree's command line, through the same Operation Registry, with a Build
 * context -- the scene loaded in the Workbench (or the layer selected in
 * it) instead of a cue.
 *
 * A looks line (`Towers colour Blue dimmer 50`, `dimmer 50`, `effect
 * Sinelon`) is parsed by ShowTreeCommand with Context::build set: it
 * records the groups, fixtures and palettes the words meant and changes no
 * cue. This bar then adds them to the scene as a drop of them on the layer
 * would, which is one undo step on the shared history. `palette …`,
 * `undo`, `help`, the registry's questions and AI Assist's `? question` run
 * as they do in the tree; the words that need a cue (cue, list, record,
 * GO…) answer "Show Tree only".
 */
class BuildCommandBar : public QWidget
{
    Q_OBJECT

public:
    /** What the bar needs from Build. */
    struct Host
    {
        /** The scene the Workbench edits now (invalid: none). */
        std::function<quint32()> sceneId;
        /** Add @a mime's groups, fixtures and palettes to scene @a scene:
         *  the drop on it, one undo step. */
        std::function<bool(const QMimeData *mime, quint32 scene)> addToScene;
        /** The Library's Recent palettes, newest first. */
        std::function<QList<quint32>()> recentPalettes;
        /** A drop's palettes, groups and sets become Recent. */
        std::function<void(const QMimeData *mime)> noteRecent;
        /** The Workbench is lent to the Show Tree (nothing loaded here). */
        std::function<bool()> workbenchLent;
        /** `palette … edit`, a palette just made: show it in Build. */
        std::function<void(quint32 paletteId)> showPalette;
        /** The list ↑ ↓ in the line move: Build's own, as it shows now. */
        std::function<QAbstractItemView *()> list;
    };

    BuildCommandBar(Doc *doc, const Host &host, QWidget *parent = nullptr);
    ~BuildCommandBar();

    QLineEdit *line() const { return m_line; }
    /** Tab, and the list of choices over the line. */
    CommandCompleter *completer() const { return m_completer; }
    /** Clicks in Build's lists, and a board's SELECT, into a half-typed
     *  line (UX-92). */
    CommandClicks *clicks() const { return m_clicks; }
    OperationRegistry *operations() const { return m_operations; }
    /** The message over the line (the last result). */
    QString message() const;
    /** The help pane's text (rich text); empty when not shown. */
    QString helpHtml() const;
    bool isHelpShown() const;
    /** Every word with examples: the ? button, ? typed first, F1. */
    void setHelpShown(bool shown);
    /** A letter typed in @a list goes in the line (in Design), as one typed
     *  in the Show Tree's tree does. */
    void takeLetters(QAbstractItemView *list);
    void focusLine();

    /** Run one line, as Return does. True: it worked (the line clears). */
    bool runLine(const QString &line);
    /** ⌘Z (not @a undo: ⇧⌘Z) in the line took back @a what; empty: there
     *  was nothing. The message says so, as `undo` typed does. */
    void sayUndone(bool undo, const QString &what);

    /** The mime a looks line's groups, fixtures, sets and palettes make --
     *  what a drop of them is. The caller owns it; null: nothing. */
    static QMimeData *mimeFor(const ShowTreeCommand::BuildEdit &edit);

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void setMessage(const QString &text, bool ok);
    /** `clear`, ⌃L: nothing over the line but what waits for an answer. */
    void clearOutput();
    /** Where a line runs: Build, @a edit taking what it means. */
    ShowTreeCommand::Context context(ShowTreeCommand::BuildEdit *edit) const;

    Doc *m_doc;
    Host m_host;
    ShowTreeCommand *m_commander = nullptr;
    OperationRegistry *m_operations = nullptr;
    QLineEdit *m_line = nullptr;
    QLabel *m_message = nullptr;
    QToolButton *m_helpButton = nullptr;
    QTextBrowser *m_help = nullptr;
    CommandCompleter *m_completer = nullptr;
    CommandClicks *m_clicks = nullptr;
    CommandKeys *m_keys = nullptr;
    QList<QObject *> m_letters;             //!< takeLetters()
    ShowTreeCommand::BuildEdit m_tabEdit;   //!< Tab's own: nothing is put in it
    /* AI Assist in the line (null without QLC_AI_ASSIST). Declared either
       way: QLC_AI_ASSIST is the ui library's own define, so a test built
       without it saw a smaller class, and the bar it made on its stack was
       written past -- glibc's "double free or corruption" in layoutsanity
       on Linux (gate 043j). */
    AiCommandLine *m_ai = nullptr;
    /** "Did you mean": what was typed, and the fix put in its place (Esc
     *  puts it back). */
    QString m_suggestedFrom;
    QString m_suggestedLine;
};

/** @} */

#endif
