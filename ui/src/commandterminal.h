/*
  Q Light Controller Plus - qlcconsole
  commandterminal.h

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


#ifndef COMMANDTERMINAL_H
#define COMMANDTERMINAL_H

#include <functional>
#include <QStringList>
#include <QWidget>
#include <QColor>
#include <QList>

#include "qlcui_export.h"

class QAction;
class QTextBrowser;
class CommandMessage;
class KeyboardFrame;
class CommandPrompt;
class CommandRecord;
class QToolButton;
class QHBoxLayout;
class QVBoxLayout;
class QLineEdit;
class QLabel;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Show Tree's command line, in its two forms: a single line with its
 * answer over it, and opened, a terminal: a title with the whole path, what was
 * typed and answered before with a scroll bar, and the same line at its foot
 * (the owner, 2026-12-29). The line, its keys, its lists and its commands are
 * the same widgets in both, so a line half typed, the help or an answer on its
 * way stays when it opens or folds.
 *
 * It keeps the record also while it is folded: opened, it has what was done
 * before. ShowTreeView says what a line answered (the message and the help, as
 * they were), and where the terminal goes is UnderPanes'.
 */
class QLC_UI_EXPORT CommandTerminal final : public QWidget
{
    Q_OBJECT

public:
    explicit CommandTerminal(QWidget *parent);

    CommandPrompt *prompt() const { return m_prompt; }
    QLineEdit *line() const { return m_line; }
    CommandMessage *message() const { return m_message; }
    /** Every word with examples, and AI Assist's answers: over the line. */
    QTextBrowser *help() const { return m_help; }
    /** @a html, the help's words, in the pane. What else is put there is an
     *  answer (AI Assist's), and goes in the record in its turn. */
    void setHelp(const QString &html);
    /** The pane is closed; an answer in it goes in the record. */
    void closeHelp();
    /** The answer in the pane, if there is one, goes in the record under the
     *  line that asked. Not a proposal, which waits there for its yes or no.
     *  Before AI Assist takes it away. */
    void keepAnswer();
    /** @a waiting: what is in the pane is no answer yet, it is on its way. */
    void setWaiting(const std::function<bool()> &waiting) { m_waiting = waiting; }
    QToolButton *helpButton() const { return m_helpButton; }
    /** What was typed and answered, oldest first. */
    QTextBrowser *record() const;
    /** @a widget beside the line (vi's mode). */
    void addBesideLine(QWidget *widget);
    /** @a strip over the line, and under the title of the terminal wherever that
     *  is, in the theme's own colours. It takes the strip. */
    void addOverLine(QWidget *strip);

    /** The terminal, or the single line. */
    void setOpen(bool open);
    bool isOpen() const { return m_open; }
    /** How high it is with @a lines of the record over its line. */
    int heightFor(int lines) const;
    QSize minimumSizeHint() const override;

    /** Where the line is, from the top down: the prompt's and the title's.
     *  @a title: as the title says them, where the tree may be out of sight
     *  (a cue by its name too). */
    void setPath(const QStringList &names, const QStringList &title = {});

    /** @a typed is run: it goes in the record at its prompt, and what the
     *  message says next is its answer. */
    void ran(const QString &typed);
    /** The answer in the message goes in the record, and the row is free. */
    void settle();
    /** A long answer (help, ls), as a page: in the record under its line. */
    void addPage(const QString &html);
    /** What clear does: nothing is left to see. */
    void clearRecord();
    /** The record as it reads. */
    QString recordText() const;

    /** A line clicked, in the record or the help, goes in the line. */
    void lend(const QString &line);
    /** Esc: the line has what it had before that click. false: nothing was
     *  clicked, or the line was changed since. */
    bool takeBack();

    /************************************************************************
     * Settings ▸ Editing ▸ Command Line, on this computer
     ************************************************************************/

    /** The lines it opens to. */
    static int lines();
    static void setLines(int lines);
    static const int DefaultLines;
    /** The prompt says all of the path, not its last part. */
    static bool wholePrompt();
    static void setWholePrompt(bool whole);
    /** The open terminal's colours: the theme's, or a screen's of old. The
     *  single line is the theme's always, and so is all of it in Red Shift. */
    enum Look { Theme, Green, Amber };
    static Look look();
    static void setLook(Look look);
    /** Where it opens to: the page keeps its height, or the tree does, or
     *  neither gives any. The title's menu sets it. */
    enum Place { UnderTree, UnderPage, OwnWindow };
    static Place place();
    static void setPlace(Place place);

    /** The colours of the terminal: the page's own are on @a paper at 4.5:1. */
    struct Colours
    {
        QColor paper;       //!< the ground
        QColor ink;         //!< what is typed
        QColor said;        //!< the answers
        QColor prompt;
        QColor error;
        QColor link;
        QColor title;       //!< the title's ground
        QColor mark;        //!< under what is selected in it
    };
    const Colours &colours() const { return m_colours; }

signals:
    /** The arrow on the line, or on the title. */
    void openAsked(bool open);
    /** A part of the title's path was clicked: so many levels up. */
    void upAsked(int levels);
    /** An example of the help, or a line typed before: into the line. */
    void typeAsked(const QString &line);
    /** The lines it opens to were set. */
    void linesChanged();
    /** Another place was picked. */
    void placeChanged();

protected:
    void changeEvent(QEvent *ev) override;
    void resizeEvent(QResizeEvent *ev) override;
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    /** What one row of the record is. */
    struct Entry
    {
        enum Kind { Typed, Answer, Page };
        Kind kind;
        QString text;
        QString prompt;     //!< Typed: as it read then
        bool error = false;
    };
    void readSettings();
    QString lastTyped() const;
    void add(const Entry &entry);
    void write(const Entry &entry);
    void rewrite();
    void linkClicked(const QString &link);
    void colour();
    void ground();
    void fitTitle();
    static void settingsChanged(void (CommandTerminal::*alsoSay)() = nullptr);

    KeyboardFrame *m_frame = nullptr;
    KeyboardFrame *m_lineFrame = nullptr;
    QVBoxLayout *m_column = nullptr;
    QWidget *m_title = nullptr;
    QHBoxLayout *m_titleRow = nullptr;
    QLabel *m_titlePath = nullptr;
    QToolButton *m_more = nullptr;
    QList<QAction *> m_places;
    QToolButton *m_fold = nullptr;
    QWidget *m_space = nullptr;
    CommandRecord *m_record = nullptr;
    QTextBrowser *m_help = nullptr;
    QList<QWidget *> m_strips;          //!< addOverLine()
    CommandMessage *m_message = nullptr;
    QHBoxLayout *m_lineRow = nullptr;
    CommandPrompt *m_prompt = nullptr;
    QLineEdit *m_line = nullptr;
    QToolButton *m_openButton = nullptr;
    QToolButton *m_helpButton = nullptr;
    QStringList m_names;                //!< as the title says them
    QList<Entry> m_entries;
    Colours m_colours;
    bool m_open = false;
    /** The pane has the help, not an answer. */
    bool m_helpWords = false;
    /** The answer in the pane is in the record already. */
    bool m_answerKept = false;
    std::function<bool()> m_waiting;
    /** The message is the answer to a line typed. */
    bool m_answering = false;
    bool m_colouring = false;
    QString m_lent;             //!< the line clicked, until it's changed
    QString m_lentOver;         //!< and what the line had before it
};

/** @} */

#endif
