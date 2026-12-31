/*
  Q Light Controller Plus - qlcconsole
  commandkeys.h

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

#ifndef COMMANDKEYS_H
#define COMMANDKEYS_H

#include <functional>
#include <QStringList>
#include <QPointer>
#include <QObject>

#include "qlcui_export.h"

class QAbstractItemView;
class CommandCompleter;
class QKeyEvent;
class QLineEdit;
class QLabel;

/** @addtogroup ui UI
 * @{
 */

/**
 * The keys that edit a command line as a shell's do: the lines run before (⌥↑
 * ⌥↓, ⇧↑ ⇧↓, ⌃P ⌃N, ⌃R), the emacs keys (⌃A ⌃E ⌃U ⌃W ⌃K ⌃Y…) and vi's insert and
 * normal modes, both at once if wanted. The Show Tree's line and Build's use
 * one each; which keys is one setting for both (Settings ▸ Editing).
 *
 * The line and the list it works on (setList()) share the rest of the
 * keyboard, so nobody has to know which of them has it: ↑ ↓ always move the
 * list's selection, and a letter always goes in the line (listKey()).
 *
 * Its owner gives it each key press before the completer (keyPress()), and Esc
 * once more after whatever Esc is offered for on the screen (escape()): "Esc
 * puts back what you typed" is true in vi too.
 *
 * What these keys cut goes to a store of their own, one for both lines, never
 * to the clipboard. Every change is typed over, so ⌘Z in the line takes it
 * back.
 */
class QLC_UI_EXPORT CommandKeys final : public QObject
{
    Q_OBJECT

public:
    /** On top of this computer's own keys in a text field (Standard): one,
     *  the other or both. */
    enum Style { Standard = 0, Emacs = 1, Vi = 2 };
    Q_DECLARE_FLAGS(Styles, Style)

    static Styles styles();
    static void setStyles(Styles styles);
    /** Emacs on a Mac, where ⌃ is free (⌘ copies and pastes); Standard
     *  elsewhere, where Ctrl+A selects everything and Ctrl+W closes. Not vi:
     *  Esc would leave who doesn't know it with letters that type nothing. */
    static Styles defaultStyles();
    /** The key marked Ctrl, as Qt has it: Meta on a Mac. */
    static Qt::KeyboardModifier control();
    /** "⌥↑ and ⌥↓, or ⇧↑ and ⇧↓, bring back earlier commands.", with this computer's keys:
     *  the end of a line's tooltip. */
    static QString recallTip();

    CommandKeys(QLineEdit *line, CommandCompleter *completer, QObject *parent = nullptr);
    ~CommandKeys();

    /** The list the line works on, asked for at each key: ↑ ↓ and PgUp PgDn
     *  (these with ⇧ too) in the line are its, and so are ← → while nothing is
     *  typed. ⇧↑ ⇧↓ are the earlier lines' here, and select several in the
     *  list itself. Without one ↑ ↓ bring the earlier lines back. */
    void setList(const std::function<QAbstractItemView *()> &list);
    /** Asked first at a ← that would be the list's. True: @a fold has done all
     *  that it does there, and it goes no further up. */
    void setFold(const std::function<bool()> &fold) { m_fold = fold; }
    /** A key pressed in the list, or in one beside it, that it has no use of
     *  its own for: a letter goes in the line, which takes the keyboard, and
     *  ⌥↑ ⌥↓ bring back a line there. True: done with it. The caller keeps it
     *  to Design: in Operate a letter may be a key that fires something. */
    bool listKey(QKeyEvent *ev);
    /** The keyboard to @a line, in a window of its own too. */
    static void focusLine(QLineEdit *line, Qt::FocusReason why = Qt::OtherFocusReason);
    /** @a list hands its letters on by listKey(). In Design a letter or a
     *  number typed there is the line's even when a hit has it as its key
     *  (KeyTriggers asks letterGoesInLine()). */
    void takeLettersOf(QWidget *list);
    static bool letterGoesInLine(QWidget *focus, QKeyEvent *ev);

    /** A key in the line. True: done with it. */
    bool keyPress(QKeyEvent *ev);
    /** Esc, when nothing on the screen has a use for it: vi's normal mode.
     *  False: it isn't vi's either (it goes back to the tree). */
    bool escape();

    /** @a line ran: the first that ↑ brings back. Not @a keep: it isn't one to
     *  run again (a y or n), only the end of looking through them. */
    void ran(const QString &line, bool keep = true);
    const QStringList &history() const { return m_history; }
    /** The line in it didn't run: it stays there, all of it selected, so the
     *  next one typed takes its place, from the list too. A key or a click that
     *  moves the cursor in it goes on with it. */
    void refused();
    /** It stands there still, as it was refused: nothing is half typed. */
    bool isRefused() const { return m_refused; }
    /** Keeps them on this computer from now on, under @a setting, and has the
     *  ones that are there: as a shell's, they outlive the app. */
    void keepHistory(const QString &setting);

    /** vi's normal mode: letters are commands. */
    bool isNormal() const { return m_normal; }
    /** Says which mode vi is in, for beside the line; hidden without vi. */
    QLabel *modeLabel() const;

signals:
    /** Words for the line's message: ⌃R found nothing. */
    void said(const QString &text);
    /** ⌃L: empty what the line shows, as `clear` does. What is typed stays. */
    void clearAsked();
    /** A key in the line moved the list, which hasn't the keyboard: a screen
     *  reader doesn't say so by itself. */
    void listMoved();
    /** isRefused() changed. */
    void refusedChanged();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    /** What a letter came to. */
    enum Outcome { More, Moved, Changed };
    struct Motion
    {
        int to = -1;                //!< -1: there is none
        bool inclusive = false;     //!< the character it lands on goes too
    };

    void setRefused(bool refused);
    /** ⌃ and @a ev's key are the line's to have. */
    bool isControl(const QKeyEvent *ev) const;
    /** @a ev is undo (or redo) in an empty line with no typing to undo: the
     *  show's last change, then. The host empties a line that ran with
     *  setText(), which leaves none. */
    bool isShows(const QKeyEvent *ev) const;
    bool controlKey(int key, bool cutBefore);
    /** Tab's list is open, with something in it to go through. */
    bool isOffering() const;
    /** @a ev is the list's (setList()): it has had it. */
    bool toList(QKeyEvent *ev);
    /** Press @a key in the line, as if it was typed. */
    void press(Qt::Key key);

    /** The line before (-1) or after (1) in the ones that ran. */
    bool recall(int by);
    void searchBack();
    /** @a text in the line, as typed over. */
    void put(const QString &text);
    void replace(int from, int to, const QString &with);
    enum Join { Alone, Before, After };
    void cut(int from, int to, Join join = Alone);

    void viKey(QChar c);
    Outcome viCommand(QChar c);
    Motion viMotion(QChar c, int count) const;
    /** f, F, t, T (@a how) to the @a count'th @a what; @a again: ; or , */
    Motion viFind(QChar how, QChar what, int count, bool again) const;
    /** iw, aW, i"…: from, to (-1: none). */
    QPair<int, int> viObject(QChar around, QChar c) const;
    Outcome viOperate(QChar op, int from, int to);
    void viRepeat();
    void viInsert(int at);
    void viNormal();
    /** The letters typed so far come to nothing. */
    void viForget();
    /** In normal mode the cursor is on a character, never past the last. */
    void viClamp();

    void showMode();
    /** The block over the character vi's cursor is on. */
    void placeBlock();

private:
    /** @a ev types something that the line, as it is, would take. */
    bool types(QKeyEvent *ev) const;
    QPointer<QLineEdit> m_line;
    QPointer<CommandCompleter> m_completer;
    QPointer<QLabel> m_mode;
    QPointer<QLabel> m_block;
    std::function<QAbstractItemView *()> m_list;
    std::function<bool()> m_fold;

    QStringList m_history;
    QString m_historySetting;
    int m_at = -1;                  //!< the one in the line (-1: none)
    QString m_put;                  //!< the line as it was put there
    QString m_draft;                //!< what was being typed before: ↓ past the last
    QString m_needle;               //!< what ⌃R looks for
    bool m_refused = false;         //!< the line didn't run

    bool m_cutLast = false;         //!< the key before this one cut: the next adds to it
    bool m_own = false;             //!< the change to the line is this one's

    // vi
    bool m_normal = false;
    QString m_letters;              //!< of the command being typed
    int m_count = 0;
    int m_opCount = 0;
    QChar m_op;                     //!< d, c, y waiting for how far
    QChar m_wants;                  //!< f, t, r, i… waiting for its character
    QChar m_find, m_findWhat;       //!< for ; and ,
    QString m_change;               //!< the last command that changed the line, for .
    QString m_inserted;             //!< and what was typed after it
    bool m_repeating = false;
    int m_insertAt = -1;            //!< where that typing began (-1: not after a command)
    QString m_insertIn;             //!< the line then
};

Q_DECLARE_OPERATORS_FOR_FLAGS(CommandKeys::Styles)

/** @} */

#endif
