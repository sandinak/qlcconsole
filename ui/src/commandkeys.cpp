/*
  Q Light Controller Plus - qlcconsole
  commandkeys.cpp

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

#include <QScopedValueRollback>
#include <QAbstractItemView>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QPainter>
#include <QSettings>
#include <QLabel>
#include <QList>

#include "commandcompleter.h"
#include "commandkeys.h"
#include "apputil.h"

static const QLatin1String kSetting("commandLine/keys");
/** Earlier commands kept: a rehearsal week of them. */
static const int kMostHistory = 300;

namespace
{
/** vi's cursor: a block over the character, in the line's own colours turned
 *  round. Painted here, so that the tint of a half-typed command and a style
 *  sheet on the line leave it as it is. */
class Block final : public QLabel
{
public:
    explicit Block(QLineEdit *line) : QLabel(line) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        const QWidget *line = parentWidget();
        QPainter p(this);
        p.fillRect(rect(), line->palette().color(QPalette::Text));
        p.setFont(line->font());
        p.setPen(line->palette().color(QPalette::Base));
        p.drawText(0, p.fontMetrics().ascent(), text());
    }
};

/** What the last ⌃W, ⌃U, ⌃K or vi's d took: ⌃Y and p put it back, in either
 *  line. */
QString s_cut;

/** Every line's, to say it when the setting changes. */
QList<CommandKeys *> &all()
{
    static QList<CommandKeys *> s_all;
    return s_all;
}

/** vi's words: letters and digits together, other marks together; with @a big
 *  everything between two spaces. 0: a space. */
int wordKind(QChar c, bool big)
{
    if (c.isSpace())
        return 0;
    return big || c.isLetterOrNumber() || c == QLatin1Char('_') ? 1 : 2;
}

int wordForward(const QString &text, int at, bool big)
{
    const int n = int(text.length());
    if (at >= n)
        return n;
    const int kind = wordKind(text.at(at), big);
    while (kind != 0 && at < n && wordKind(text.at(at), big) == kind)
        ++at;
    while (at < n && text.at(at).isSpace())
        ++at;
    return at;
}

int wordEnd(const QString &text, int at, bool big)
{
    const int n = int(text.length());
    ++at;
    while (at < n && text.at(at).isSpace())
        ++at;
    if (at >= n)
        return qMax(0, n - 1);
    const int kind = wordKind(text.at(at), big);
    while (at + 1 < n && wordKind(text.at(at + 1), big) == kind)
        ++at;
    return at;
}

int wordBack(const QString &text, int at, bool big)
{
    while (at > 0 && text.at(at - 1).isSpace())
        --at;
    if (at == 0)
        return 0;
    const int kind = wordKind(text.at(at - 1), big);
    while (at > 0 && wordKind(text.at(at - 1), big) == kind)
        --at;
    return at;
}
}

/****************************************************************************
 * The setting
 ****************************************************************************/

CommandKeys::Styles CommandKeys::defaultStyles()
{
#ifdef Q_OS_MACOS
    return Emacs;
#else
    return Standard;
#endif
}

CommandKeys::Styles CommandKeys::styles()
{
    // "vi" is what it was when it was one or the other: it had both.
    const QString name = QSettings().value(kSetting).toString();
    if (name == QLatin1String("vi"))
        return Emacs | Vi;
    if (name == QLatin1String("vi only"))
        return Vi;
    if (name == QLatin1String("emacs"))
        return Emacs;
    if (name == QLatin1String("standard"))
        return Standard;
    return defaultStyles();
}

void CommandKeys::setStyles(Styles styles)
{
    QSettings().setValue(kSetting, styles.testFlag(Vi)
                                       ? (styles.testFlag(Emacs) ? QStringLiteral("vi") : QStringLiteral("vi only"))
                                       : styles.testFlag(Emacs) ? QStringLiteral("emacs") : QStringLiteral("standard"));
    for (CommandKeys *keys : std::as_const(all()))
    {
        keys->m_normal = false;
        keys->viForget();
        keys->showMode();
    }
}

Qt::KeyboardModifier CommandKeys::control()
{
#ifdef Q_OS_MACOS
    return Qt::MetaModifier;
#else
    return Qt::ControlModifier;
#endif
}

QString CommandKeys::recallTip()
{
    auto key = [](Qt::Modifier mod, Qt::Key arrow) { return QKeySequence(mod | arrow).toString(QKeySequence::NativeText); };
    return tr("%1 and %2, or %3 and %4, bring back earlier commands.")
            .arg(key(Qt::ALT, Qt::Key_Up), key(Qt::ALT, Qt::Key_Down), key(Qt::SHIFT, Qt::Key_Up), key(Qt::SHIFT, Qt::Key_Down));
}

CommandKeys::CommandKeys(QLineEdit *line, CommandCompleter *completer, QObject *parent)
    : QObject(parent)
    , m_line(line)
    , m_completer(completer)
{
    all() << this;
    m_mode = new QLabel(line->parentWidget());
    m_mode->setObjectName(QStringLiteral("commandKeysMode"));
    m_mode->setToolTip(tr("The command line has vi's keys too (Settings ▸ Editing). Esc: normal mode, where letters are "
                          "commands. i or a: typing again."));
    AppUtil::setThemedText(m_mode);
    m_block = new Block(line);
    m_block->setObjectName(QStringLiteral("commandKeysBlock"));
    m_block->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_block->hide();

    connect(line, &QLineEdit::textChanged, this, [this]() {
        setRefused(false);
        // Put there by something else (a click in the tree, a paste, the line
        // ran): what comes next is typed.
        if (m_normal && !m_own)
        {
            m_normal = false;
            viForget();
            showMode();
        }
        placeBlock();
    });
    // Not all of it any more, by a key or the mouse in it: it is being put
    // right. (Left, it is all unselected.)
    connect(line, &QLineEdit::selectionChanged, this, [this]() {
        if (m_refused && m_line->hasFocus() && m_line->selectedText() != m_line->text())
            setRefused(false);
    });
    connect(line, &QLineEdit::cursorPositionChanged, this, [this]() {
        if (m_normal && !m_own)
            viClamp();
        placeBlock();
    });
    connect(line, &QLineEdit::returnPressed, this, [this]() {
        m_normal = false;
        m_insertAt = -1;
        viForget();
        showMode();
    });
    line->installEventFilter(this);
    showMode();
}

CommandKeys::~CommandKeys()
{
    all().removeAll(this);
}

/****************************************************************************
 * Keys
 ****************************************************************************/

bool CommandKeys::isControl(const QKeyEvent *ev) const
{
    const Qt::KeyboardModifiers mods = ev->modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
    if ((mods & ~Qt::KeyboardModifiers(Qt::ShiftModifier)) != control())
        return false;
    const bool shift = mods & Qt::ShiftModifier;
    if (ev->key() == Qt::Key_BracketLeft)
        return !shift && styles().testFlag(Vi);
    if (!styles().testFlag(Emacs))
        return false;
    switch (ev->key())
    {
        case Qt::Key_A: case Qt::Key_B: case Qt::Key_D: case Qt::Key_E: case Qt::Key_F: case Qt::Key_H:
        case Qt::Key_K: case Qt::Key_L: case Qt::Key_N: case Qt::Key_P: case Qt::Key_R: case Qt::Key_T:
        case Qt::Key_U: case Qt::Key_W: case Qt::Key_Y:
            return !shift;
        case Qt::Key_C:
            // Copy, where ⌃ is the key that copies.
            return !shift && control() == Qt::MetaModifier;
        case Qt::Key_Underscore:
            return true;
        default:
            return false;
    }
}

bool CommandKeys::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_line)
        switch (ev->type())
        {
            case QEvent::ShortcutOverride:
                // The line's while it has the keyboard, whatever the window
                // does with it elsewhere (Ctrl+W, Ctrl+N).
                if (isControl(static_cast<QKeyEvent *>(ev)))
                {
                    ev->accept();
                    return true;
                }
                // ⌘Z, which any text field keeps to itself, goes to the
                // window when there is no typing here to undo.
                if (isShows(static_cast<QKeyEvent *>(ev)))
                {
                    ev->ignore();
                    return true;
                }
                break;
            case QEvent::FocusOut:
            {
                // Left for something else, not for another window or a menu.
                const Qt::FocusReason why = static_cast<QFocusEvent *>(ev)->reason();
                if (why != Qt::ActiveWindowFocusReason && why != Qt::PopupFocusReason
                    && why != Qt::MenuBarFocusReason)
                {
                    m_normal = false;
                    m_insertAt = -1;
                    viForget();
                    showMode();
                }
                m_cutLast = false;
                [[fallthrough]];
            }
            case QEvent::FocusIn:
                if (m_refused && ev->type() == QEvent::FocusIn)
                {
                    if (static_cast<QFocusEvent *>(ev)->reason() == Qt::MouseFocusReason)
                        setRefused(false);
                    else
                        m_line->selectAll();
                }
                [[fallthrough]];
            case QEvent::Paint:         // it has scrolled by then
            case QEvent::Resize:
                if (m_normal || (m_block != nullptr && m_block->isVisible()))
                    QMetaObject::invokeMethod(this, &CommandKeys::placeBlock, Qt::QueuedConnection);
                break;
            default:
                break;
        }
    return QObject::eventFilter(obj, ev);
}

bool CommandKeys::isShows(const QKeyEvent *ev) const
{
    // Not a held key: it would run on from the typing into the show.
    if (!m_line->text().isEmpty() || ev->isAutoRepeat())
        return false;
    return (ev->matches(QKeySequence::Undo) && !m_line->isUndoAvailable())
           || (ev->matches(QKeySequence::Redo) && !m_line->isRedoAvailable());
}

bool CommandKeys::keyPress(QKeyEvent *ev)
{
    if (m_line.isNull())
        return false;
    const int key = ev->key();
    if (key == Qt::Key_Control || key == Qt::Key_Meta || key == Qt::Key_Shift || key == Qt::Key_Alt
        || key == Qt::Key_AltGr || key == Qt::Key_CapsLock)
        return false;                   // on the way to one of these
    const bool cutBefore = m_cutLast;
    m_cutLast = false;
    const QScopedValueRollback<bool> own(m_own, true);
    const Qt::KeyboardModifiers mods = ev->modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
    const bool plain = (mods & ~Qt::KeyboardModifiers(Qt::ShiftModifier)) == Qt::NoModifier;

    if (isControl(ev))
    {
        viForget();
        controlKey(key, cutBefore);
        if (m_normal)
            viClamp();
        return true;
    }
    if (key == Qt::Key_Up || key == Qt::Key_Down)
    {
        // Tab's list has them while there is something in it to go through.
        if (plain && isOffering())
            return false;
        if (mods == Qt::AltModifier || mods == Qt::ShiftModifier || (!m_list && plain))
        {
            viForget();
            return recall(key == Qt::Key_Up ? -1 : 1);
        }
    }
    if (toList(ev))
        return true;
    if (!styles().testFlag(Vi))
        return false;

    if (key == Qt::Key_Escape)
    {
        // With Tab's list open, one Esc does both: the list closes, the line
        // stays as it reads.
        if (m_completer == nullptr || !m_completer->isOpen())
            return false;
        m_completer->close();
        viNormal();
        return true;
    }
    if (!m_normal)
        return false;
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab)
    {
        // Completing is typing: after the word the cursor is on.
        const QString text = m_line->text();
        int at = m_line->cursorPosition();
        while (at < text.length() && !text.at(at).isSpace())
            ++at;
        viForget();
        viInsert(at);
        m_insertAt = -1;
        return false;
    }
    if (ev->matches(QKeySequence::Undo) || ev->matches(QKeySequence::Redo))
    {
        viForget();
        viKey(ev->matches(QKeySequence::Undo) ? QLatin1Char('u') : QChar(0x12));
        return true;
    }
    if (plain && key == Qt::Key_Backspace)
    {
        viKey(QLatin1Char('h'));
        return true;
    }
    if (plain && key == Qt::Key_Delete)
    {
        viKey(QLatin1Char('x'));
        return true;
    }
    // A letter, however this keyboard types it (AltGr is Ctrl+Alt).
    const QString typed = ev->text();
    const bool letter = !typed.isEmpty() && typed.at(0).isPrint();
    if (letter && ((mods & (Qt::ControlModifier | Qt::MetaModifier)) == Qt::NoModifier
                   || (control() == Qt::ControlModifier
                       && (mods & (Qt::ControlModifier | Qt::AltModifier)) == (Qt::ControlModifier | Qt::AltModifier))))
    {
        viKey(typed.at(0));
        return true;
    }
    viForget();
    return false;
}

void CommandKeys::setList(const std::function<QAbstractItemView *()> &list)
{
    m_list = list;
}

bool CommandKeys::isOffering() const
{
    return m_completer != nullptr && m_completer->isOpen() && !m_completer->offer().choices.isEmpty();
}

/** @a ev again, for another widget. */
static void handOn(const QKeyEvent *ev, QWidget *to)
{
    QKeyEvent copy(ev->type(), ev->key(), ev->modifiers(), ev->nativeScanCode(), ev->nativeVirtualKey(),
                   ev->nativeModifiers(), ev->text(), ev->isAutoRepeat(), quint16(ev->count()));
    QCoreApplication::sendEvent(to, &copy);
}

bool CommandKeys::toList(QKeyEvent *ev)
{
    if (!m_list)
        return false;
    const Qt::KeyboardModifiers mods = ev->modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
    switch (ev->key())
    {
        case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_PageUp: case Qt::Key_PageDown:
            if (mods != Qt::NoModifier && mods != Qt::ShiftModifier)
                return false;
            break;
        case Qt::Key_Left: case Qt::Key_Right:
            // Open and close a row. With something typed they are the cursor's.
            if (mods != Qt::NoModifier || !m_line->text().isEmpty()
                || (m_completer != nullptr && m_completer->isOpen()))
                return false;
            break;
        default:
            return false;
    }
    viForget();
    if (ev->key() == Qt::Key_Left && m_fold && m_fold())
        return true;
    if (QAbstractItemView *list = m_list())
    {
        handOn(ev, list);
        emit listMoved();
    }
    return true;
}

static const char kLettersTo[] = "commandLineKeys";

void CommandKeys::takeLettersOf(QWidget *list)
{
    list->setProperty(kLettersTo, QVariant::fromValue<QObject *>(this));
}

bool CommandKeys::letterGoesInLine(QWidget *focus, QKeyEvent *ev)
{
    const CommandKeys *keys = focus == nullptr ? nullptr : qobject_cast<CommandKeys *>(focus->property(kLettersTo).value<QObject *>());
    return keys != nullptr && keys->types(ev);
}

bool CommandKeys::types(QKeyEvent *ev) const
{
    if (m_line.isNull() || !m_line->isVisible() || !m_line->isEnabled() || m_line->isReadOnly())
        return false;
    const QString typed = ev->text();
    if (typed.isEmpty() || !typed.at(0).isPrint())
        return false;
    // ⌘C is the list's; AltGr, which types a character, is Ctrl+Alt.
    const Qt::KeyboardModifiers mods = ev->modifiers();
    const Qt::KeyboardModifiers held = mods & (Qt::ControlModifier | Qt::MetaModifier);
    if (held != Qt::NoModifier && (held != Qt::ControlModifier || !(mods & Qt::AltModifier)))
        return false;
    // No line begins with a space.
    return !typed.at(0).isSpace() || !(m_line->text().isEmpty() || m_refused);
}

bool CommandKeys::listKey(QKeyEvent *ev)
{
    if (m_line.isNull() || !m_line->isVisible() || !m_line->isEnabled() || m_line->isReadOnly())
        return false;
    const Qt::KeyboardModifiers mods = ev->modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
    const bool earlier = mods == Qt::AltModifier && (ev->key() == Qt::Key_Up || ev->key() == Qt::Key_Down);
    if (!earlier && !types(ev))
        return false;
    // On from where it was, not over what was marked in it; over one that
    // didn't run.
    if (m_line->hasSelectedText() && !m_refused)
        m_line->end(false);
    focusLine(m_line);
    handOn(ev, m_line);
    return true;
}

void CommandKeys::focusLine(QLineEdit *line, Qt::FocusReason why)
{
    if (!line->window()->isActiveWindow())
        line->window()->activateWindow();
    line->setFocus(why);
}

bool CommandKeys::escape()
{
    if (m_line.isNull() || !styles().testFlag(Vi))
        return false;
    if (!m_normal)
    {
        viNormal();
        return true;
    }
    const bool halfTyped = !m_letters.isEmpty();
    viForget();
    return halfTyped;
}

void CommandKeys::press(Qt::Key key)
{
    QKeyEvent ev(QEvent::KeyPress, key, Qt::NoModifier);
    QCoreApplication::sendEvent(m_line, &ev);
}

bool CommandKeys::controlKey(int key, bool cutBefore)
{
    const QString text = m_line->text();
    const int at = m_line->cursorPosition();
    const int n = int(text.length());
    switch (key)
    {
        case Qt::Key_A:
            m_line->home(false);
            break;
        case Qt::Key_E:
            m_line->end(false);
            break;
        case Qt::Key_B:
            m_line->setCursorPosition(qMax(0, at - 1));
            break;
        case Qt::Key_F:
            m_line->setCursorPosition(qMin(n, at + 1));
            break;
        case Qt::Key_H:
            m_line->backspace();
            break;
        case Qt::Key_D:
            if (at < n || m_line->hasSelectedText())
                m_line->del();
            break;
        case Qt::Key_K:
            cut(at, n, cutBefore ? After : Alone);
            break;
        case Qt::Key_U:
        case Qt::Key_C:
            // All of it, as zsh has it: "clear that line".
            cut(0, n, cutBefore ? Before : Alone);
            m_at = -1;
            break;
        case Qt::Key_W:
        {
            int from = at;
            while (from > 0 && text.at(from - 1).isSpace())
                --from;
            while (from > 0 && !text.at(from - 1).isSpace())
                --from;
            cut(from, at, cutBefore ? Before : Alone);
            break;
        }
        case Qt::Key_Y:
            if (!s_cut.isEmpty())
                m_line->insert(s_cut);
            break;
        case Qt::Key_T:
        {
            // The two around the cursor change places; at the end, the last two.
            const int to = qMin(at, n - 1);
            if (to < 1)
                break;
            replace(to - 1, to + 1, QString(text.at(to)) + text.at(to - 1));
            break;
        }
        case Qt::Key_Underscore:
            m_line->undo();
            m_line->deselect();
            break;
        case Qt::Key_R:
            searchBack();
            break;
        case Qt::Key_L:
            emit clearAsked();
            break;
        case Qt::Key_P:
        case Qt::Key_N:
            if (isOffering())
                press(key == Qt::Key_P ? Qt::Key_Up : Qt::Key_Down);
            else
                recall(key == Qt::Key_P ? -1 : 1);
            break;
        case Qt::Key_BracketLeft:
            press(Qt::Key_Escape);
            break;
        default:
            return false;
    }
    return true;
}

/****************************************************************************
 * The line
 ****************************************************************************/

void CommandKeys::replace(int from, int to, const QString &with)
{
    if (from == to)
        m_line->setCursorPosition(from);
    else
        m_line->setSelection(from, to - from);
    if (!with.isEmpty())
        m_line->insert(with);
    else if (from != to)
        m_line->del();
}

void CommandKeys::put(const QString &text)
{
    if (text != m_line->text())
        replace(0, int(m_line->text().length()), text);
    m_put = text;
    // vi's is at the start of a line it goes back to.
    m_line->setCursorPosition(m_normal ? 0 : int(text.length()));
}

void CommandKeys::cut(int from, int to, Join join)
{
    const QString text = m_line->text().mid(from, to - from);
    m_cutLast = true;
    if (text.isEmpty())
        return;
    s_cut = join == Before ? text + s_cut : join == After ? s_cut + text : text;
    replace(from, to, QString());
}

/****************************************************************************
 * The lines that ran
 ****************************************************************************/

void CommandKeys::keepHistory(const QString &setting)
{
    m_historySetting = setting;
    m_history = QSettings().value(setting).toStringList();
}

void CommandKeys::ran(const QString &line, bool keep)
{
    if (keep && !line.trimmed().isEmpty() && (m_history.isEmpty() || m_history.last() != line))
    {
        m_history << line;
        if (m_history.count() > kMostHistory)
            m_history.removeFirst();
        if (!m_historySetting.isEmpty())
            QSettings().setValue(m_historySetting, m_history);
    }
    m_at = -1;
    m_draft.clear();
    m_needle.clear();
}

void CommandKeys::refused()
{
    if (m_line.isNull() || m_line->text().isEmpty())
        return;
    m_line->selectAll();
    setRefused(true);
}

void CommandKeys::setRefused(bool refused)
{
    if (refused == m_refused)
        return;
    m_refused = refused;
    emit refusedChanged();
}

bool CommandKeys::recall(int by)
{
    if (m_history.isEmpty())
        return false;
    const QString now = m_line->text();
    if (now.isEmpty())
        m_at = -1;                      // cleared: from the last one again
    if (m_at < 0 || now != m_put)
        m_draft = now;                  // half typed: ↓ has it back
    m_needle.clear();
    const int count = int(m_history.count());
    if (by < 0)
    {
        // One that didn't run is in the line already.
        const bool last = m_at < 0 && count > 1 && m_history.last() == now;
        m_at = m_at < 0 ? count - (last ? 2 : 1) : qMax(0, m_at - 1);
    }
    else if (m_at < 0)
        return true;
    else
        m_at = m_at + 1 < count ? m_at + 1 : -1;
    put(m_at < 0 ? m_draft : m_history.at(m_at));
    return true;
}

void CommandKeys::searchBack()
{
    const QString now = m_line->text();
    int from = m_at;
    if (m_at < 0 || now != m_put || m_needle.isEmpty())
    {
        m_needle = now.trimmed();
        m_draft = now;
        from = int(m_history.count());
    }
    for (int i = from - 1; i >= 0; --i)
        if (m_history.at(i) != now && m_history.at(i).contains(m_needle, Qt::CaseInsensitive))
        {
            m_at = i;
            put(m_history.at(i));
            return;
        }
    emit said(m_needle.isEmpty() ? tr("No earlier command.") : tr("No earlier command has “%1”.").arg(m_needle));
}

/****************************************************************************
 * vi
 ****************************************************************************/

void CommandKeys::viForget()
{
    m_letters.clear();
    m_count = m_opCount = 0;
    m_op = m_wants = QChar();
}

void CommandKeys::viClamp()
{
    const int n = int(m_line->text().length());
    if (n > 0 && m_line->cursorPosition() >= n && !m_line->hasSelectedText())
        m_line->setCursorPosition(n - 1);
}

void CommandKeys::viNormal()
{
    const QScopedValueRollback<bool> own(m_own, true);
    const QString text = m_line->text();
    const int at = m_line->cursorPosition();
    if (m_insertAt >= 0 && !m_repeating)
    {
        // What was typed since the command, for `.`: what is new between the
        // two sides of where it began.
        const QString before = m_insertIn.left(m_insertAt), after = m_insertIn.mid(m_insertAt);
        m_inserted = text.length() >= m_insertIn.length() && text.startsWith(before) && text.endsWith(after)
                         ? text.mid(m_insertAt, text.length() - m_insertIn.length())
                         : QString();
    }
    m_insertAt = -1;
    viForget();
    m_normal = true;
    m_line->deselect();
    m_line->setCursorPosition(qMax(0, at - 1));
    showMode();
}

void CommandKeys::viInsert(int at)
{
    m_normal = false;
    m_line->setCursorPosition(at);
    m_insertAt = at;
    m_insertIn = m_line->text();
    showMode();
}

void CommandKeys::viKey(QChar c)
{
    m_letters += c;
    const Outcome outcome = viCommand(c);
    if (outcome == More)
        return;
    if (outcome == Changed && !m_repeating)
    {
        m_change = m_letters;
        m_inserted.clear();
    }
    viForget();
    if (m_normal)
        viClamp();
}

void CommandKeys::viRepeat()
{
    const QString change = m_change;
    viForget();
    const QScopedValueRollback<bool> repeating(m_repeating, true);
    for (const QChar c : change)
        viKey(c);
    if (!m_normal)
    {
        if (!m_inserted.isEmpty())
            m_line->insert(m_inserted);
        viNormal();
    }
}

CommandKeys::Motion CommandKeys::viMotion(QChar c, int count) const
{
    const QString text = m_line->text();
    const int n = int(text.length());
    const int at = m_line->cursorPosition();
    const bool big = c.isUpper();
    Motion m;
    switch (c.unicode())
    {
        case 'h':
            m.to = qMax(0, at - count);
            break;
        case 'l':
        case ' ':
            m.to = qMin(n, at + count);
            break;
        case '0':
            m.to = 0;
            break;
        case '^':
            for (m.to = 0; m.to < n && text.at(m.to).isSpace();)
                ++m.to;
            break;
        case '$':
            m.to = n;
            break;
        case 'w':
        case 'W':
            for (m.to = at; count > 0; --count)
                m.to = wordForward(text, m.to, big);
            break;
        case 'b':
        case 'B':
            for (m.to = at; count > 0; --count)
                m.to = wordBack(text, m.to, big);
            break;
        case 'e':
        case 'E':
            for (m.to = at; count > 0; --count)
                m.to = wordEnd(text, m.to, big);
            m.inclusive = n > 0;
            break;
        case ';':
            return m_find.isNull() ? m : viFind(m_find, m_findWhat, count, true);
        case ',':
            return m_find.isNull() ? m : viFind(m_find.isLower() ? m_find.toUpper() : m_find.toLower(), m_findWhat,
                                                count, true);
        default:
            break;
    }
    return m;
}

CommandKeys::Motion CommandKeys::viFind(QChar how, QChar what, int count, bool again) const
{
    const QString text = m_line->text();
    const bool onward = how.isLower();
    const bool till = how.toLower() == QLatin1Char('t');
    int to = m_line->cursorPosition();
    // Again after a t: past the one the cursor stands before.
    if (till && again)
        to += onward ? 1 : -1;
    for (; count > 0; --count)
    {
        const int from = to + (onward ? 1 : -1);
        to = from < 0 ? -1 : int(onward ? text.indexOf(what, from) : text.lastIndexOf(what, from));
        if (to < 0)
            return Motion();
    }
    Motion m;
    m.to = !till ? to : onward ? to - 1 : to + 1;
    m.inclusive = onward;
    return m;
}

QPair<int, int> CommandKeys::viObject(QChar around, QChar c) const
{
    const QString text = m_line->text();
    const int n = int(text.length());
    const int at = m_line->cursorPosition();
    const bool more = around == QLatin1Char('a');
    if (c.toLower() == QLatin1Char('w') && at < n)
    {
        const bool big = c.isUpper();
        const int kind = wordKind(text.at(at), big);
        int from = at, to = at;
        while (from > 0 && wordKind(text.at(from - 1), big) == kind)
            --from;
        while (to < n && wordKind(text.at(to), big) == kind)
            ++to;
        if (more)
        {
            // The space after it goes too; at the end of the line, the one before.
            const int word = to;
            while (to < n && text.at(to).isSpace())
                ++to;
            while (to == word && from > 0 && text.at(from - 1).isSpace())
                --from;
        }
        return qMakePair(from, to);
    }
    if (c == QLatin1Char('"'))
        for (int from = int(text.indexOf(c)); from >= 0;)
        {
            const int to = int(text.indexOf(c, from + 1));
            if (to < 0)
                break;
            if (at <= to)
                return more ? qMakePair(from, to + 1) : qMakePair(from + 1, to);
            from = int(text.indexOf(c, to + 1));
        }
    return qMakePair(-1, -1);
}

CommandKeys::Outcome CommandKeys::viOperate(QChar op, int from, int to)
{
    if (from > to)
        qSwap(from, to);
    to = qMin(to, int(m_line->text().length()));
    if (op == QLatin1Char('y'))
    {
        if (to > from)
            s_cut = m_line->text().mid(from, to - from);
        m_line->setCursorPosition(from);
        return Moved;
    }
    cut(from, to);
    m_cutLast = false;                  // each has its own
    if (op == QLatin1Char('c'))
        viInsert(from);
    else
        m_line->setCursorPosition(from);
    return Changed;
}

CommandKeys::Outcome CommandKeys::viCommand(QChar c)
{
    const QString text = m_line->text();
    const int n = int(text.length());
    const int at = m_line->cursorPosition();

    // The character an f, a t, an r or a text object was waiting for.
    if (!m_wants.isNull())
    {
        const QChar wants = m_wants;
        const int count = qMax(1, m_count) * qMax(1, m_opCount);
        m_wants = QChar();
        if (wants == QLatin1Char('r'))
        {
            if (at + count > n)
                return Moved;
            replace(at, at + count, QString(count, c));
            m_line->setCursorPosition(at + count - 1);
            return Changed;
        }
        if (wants == QLatin1Char('i') || wants == QLatin1Char('a'))
        {
            const QPair<int, int> what = viObject(wants, c);
            return what.first < 0 ? Moved : viOperate(m_op, what.first, what.second);
        }
        m_find = wants;
        m_findWhat = c;
        const Motion m = viFind(wants, c, count, false);
        if (m.to < 0)
            return Moved;
        if (!m_op.isNull())
            return viOperate(m_op, at, m.to + (m.inclusive ? 1 : 0));
        m_line->setCursorPosition(m.to);
        return Moved;
    }

    if (c.isDigit() && (c != QLatin1Char('0') || m_count > 0))
    {
        m_count = qMin(999, m_count * 10 + c.digitValue());
        return More;
    }
    if (QStringLiteral("fFtT").contains(c))
    {
        m_wants = c;
        return More;
    }
    const int count = qMax(1, m_count) * qMax(1, m_opCount);

    if (!m_op.isNull())
    {
        if (c == m_op)                  // dd, cc, yy: the line
            return viOperate(m_op, 0, n);
        if (c == QLatin1Char('i') || c == QLatin1Char('a'))
        {
            m_wants = c;
            return More;
        }
        // cw is ce: the space after the word stays.
        QChar how = c;
        if (m_op == QLatin1Char('c') && c.toLower() == QLatin1Char('w') && at < n && !text.at(at).isSpace())
        {
            // On the last letter of a word, e would go on to the next one.
            const bool big = c.isUpper();
            const bool last = at + 1 >= n || wordKind(text.at(at + 1), big) != wordKind(text.at(at), big);
            if (last && count == 1)
                return viOperate(m_op, at, at + 1);
            how = big ? QLatin1Char('E') : QLatin1Char('e');
        }
        const Motion m = viMotion(how, count);
        return m.to < 0 ? Moved : viOperate(m_op, at, m.to + (m.inclusive ? 1 : 0));
    }

    const Motion m = viMotion(c, count);
    if (m.to >= 0)
    {
        m_line->setCursorPosition(m.to);
        return Moved;
    }
    switch (c.unicode())
    {
        case 'd':
        case 'c':
        case 'y':
            m_op = c;
            m_opCount = m_count;
            m_count = 0;
            return More;
        case 'r':
            m_wants = c;
            return More;
        case 'i':
            viInsert(at);
            return Changed;
        case 'a':
            viInsert(qMin(n, at + 1));
            return Changed;
        case 'I':
            viInsert(qMax(0, viMotion(QLatin1Char('^'), 1).to));
            return Changed;
        case 'A':
            viInsert(n);
            return Changed;
        case 'x':
            return n == 0 ? Moved : viOperate(QLatin1Char('d'), at, at + count);
        case 'X':
            return at == 0 ? Moved : viOperate(QLatin1Char('d'), qMax(0, at - count), at);
        case 's':
            return viOperate(QLatin1Char('c'), at, at + count);
        case 'S':
            return viOperate(QLatin1Char('c'), 0, n);
        case 'C':
            return viOperate(QLatin1Char('c'), at, n);
        case 'D':
            return viOperate(QLatin1Char('d'), at, n);
        case 'Y':
            return viOperate(QLatin1Char('y'), 0, n);
        case 'p':
        case 'P':
        {
            if (s_cut.isEmpty())
                return Moved;
            const int to = c == QLatin1Char('P') ? at : qMin(n, at + 1);
            const QString all = s_cut.repeated(qMin(count, 99));
            replace(to, to, all);
            m_line->setCursorPosition(to + int(all.length()) - 1);
            return Changed;
        }
        case '~':
        {
            if (n == 0)
                return Moved;
            const int to = qMin(n, at + count);
            QString other = text.mid(at, to - at);
            for (QChar &ch : other)
                ch = ch.isUpper() ? ch.toLower() : ch.toUpper();
            replace(at, to, other);
            return Changed;
        }
        case 'u':
        case 0x12:                      // ⇧⌘Z
            for (int i = 0; i < count; ++i)
                c == QLatin1Char('u') ? m_line->undo() : m_line->redo();
            m_line->deselect();
            return Moved;
        case '.':
            viRepeat();
            return Moved;
        case 'k':
        case '-':
        case 'j':
        case '+':
            for (int i = 0; i < count; ++i)
                recall(c == QLatin1Char('k') || c == QLatin1Char('-') ? -1 : 1);
            return Moved;
        default:
            return Moved;
    }
}

/****************************************************************************
 * What shows
 ****************************************************************************/

QLabel *CommandKeys::modeLabel() const
{
    return m_mode;
}

void CommandKeys::showMode()
{
    if (m_mode != nullptr)
    {
        const QString normal = tr("vi: normal"), insert = tr("vi: insert");
        m_mode->setText(m_normal ? normal : insert);
        // The line doesn't change its width with the mode.
        const QFontMetrics fm(m_mode->font());
        m_mode->setMinimumWidth(qMax(fm.horizontalAdvance(normal), fm.horizontalAdvance(insert)) + 2);
        m_mode->setVisible(styles().testFlag(Vi));
    }
    placeBlock();
}

void CommandKeys::placeBlock()
{
    if (m_block.isNull() || m_line.isNull())
        return;
    if (!m_normal || !m_line->hasFocus())
    {
        m_block->hide();
        return;
    }
    const QString text = m_line->text();
    const int at = m_line->cursorPosition();
    const QString on = at < text.length() ? QString(text.at(at)) : QStringLiteral(" ");
    // The line's own cursor: Qt gives it 5 px to spare on the left.
    const QRect cursor = m_line->inputMethodQuery(Qt::ImCursorRectangle).toRect();
    const QFontMetrics fm(m_line->font());
    const QRect block(cursor.left() + 5, cursor.top(), qMax(4, fm.horizontalAdvance(on)), cursor.height());
    m_block->setText(on);
    if (m_block->geometry() != block)
        m_block->setGeometry(block);
    m_block->show();
}
