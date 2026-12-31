/*
  Q Light Controller Plus
  keytriggers.cpp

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

#include <QAbstractSpinBox>
#include <QKeySequenceEdit>
#include <QPlainTextEdit>
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>
#include <QShortcut>
#include <QDialog>
#include <QAction>

#include "virtualconsole/vcaudiotriggers.h"
#include "virtualconsole/virtualconsole.h"
#include "virtualconsole/vcframepageshortcut.h"
#include "virtualconsole/vcspeeddialpreset.h"
#include "virtualconsole/vcmatrixcontrol.h"
#include "virtualconsole/vcxypadpreset.h"
#include "virtualconsole/vcspeeddial.h"
#include "virtualconsole/vccuerunner.h"
#include "virtualconsole/vccuelist.h"
#include "virtualconsole/vcbutton.h"
#include "virtualconsole/vcslider.h"
#include "virtualconsole/vcmatrix.h"
#include "virtualconsole/vcxypad.h"
#include "virtualconsole/vcframe.h"
#include "virtualconsole/vcclock.h"
#include "showtreeview.h"
#include "keytriggers.h"
#include "commandkeys.h"
#include "controlmap.h"
#include "blackoutkeyguard.h"
#include "doc.h"

namespace
{
/** Where the keyboard is the editor's (class names, so nothing here needs
 *  their headers). */
const char *const kEditors[] = {
    "Workbench", "ProgrammingManager", "LookEditor", "SceneEditor", "EFXEditor", "ChaserEditor",
    "RGBMatrixEditor", "CollectionEditor", "ScriptEditor", "FunctionManager", "ShowManager",
    "FixtureManager", "SimpleDesk"
};

quint32 channelOf(const QKeySequence &seq)
{
    return seq.count() == 1 ? ControlMap::keyChannel(seq[0].key(), seq[0].keyboardModifiers()) : 0;
}

QString plainText(QString text)
{
    text.remove(QLatin1Char('&'));
    text.remove(QStringLiteral("…"));
    return text.trimmed();
}
}

KeyTriggers::KeyTriggers(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    setObjectName(QStringLiteral("keyTriggers"));
    connect(m_doc->controlMap(), &ControlMap::bindingsChanged, this, &KeyTriggers::update);
    update();
}

KeyTriggers::~KeyTriggers()
{
    if (m_watching && qApp != nullptr)
        qApp->removeEventFilter(this);
}

void KeyTriggers::update()
{
    const bool want = m_doc->controlMap()->hasKeyBindings();
    if (want == m_watching || qApp == nullptr)
        return;
    if (want)
        qApp->installEventFilter(this);
    else
        qApp->removeEventFilter(this);
    m_watching = want;
    if (!want)
        m_held.clear();
}

QList<QKeySequence> KeyTriggers::vcKeys(VCWidget *w)
{
    QList<QKeySequence> keys;
    if (VCButton *b = qobject_cast<VCButton *>(w))
        keys << b->keySequence();
    else if (VCCueList *l = qobject_cast<VCCueList *>(w))
        keys << l->nextKeySequence() << l->previousKeySequence() << l->playbackKeySequence()
             << l->stopKeySequence();
    else if (VCFrame *f = qobject_cast<VCFrame *>(w))
    {
        keys << f->enableKeySequence() << f->nextPageKeySequence() << f->previousPageKeySequence();
        for (const VCFramePageShortcut *page : f->shortcuts())
            keys << page->m_keySequence;
    }
    else if (VCSlider *s = qobject_cast<VCSlider *>(w))
        keys << s->overrideResetKeySequence() << s->playbackFlashKeySequence();
    else if (VCSpeedDial *d = qobject_cast<VCSpeedDial *>(w))
    {
        keys << d->tapKeySequence() << d->multKeySequence() << d->divKeySequence()
             << d->multDivResetKeySequence() << d->applyKeySequence();
        for (const VCSpeedDialPreset *preset : d->presets())
            keys << preset->m_keySequence;
    }
    else if (VCClock *c = qobject_cast<VCClock *>(w))
        keys << c->playKeySequence() << c->resetKeySequence();
    else if (VCAudioTriggers *a = qobject_cast<VCAudioTriggers *>(w))
        keys << a->keySequence();
    else if (VCMatrix *m = qobject_cast<VCMatrix *>(w))
        for (const VCMatrixControl *control : m->customControls())
            keys << control->m_keySequence;
    else if (VCXYPad *x = qobject_cast<VCXYPad *>(w))
        for (const VCXYPadPreset *preset : x->presets())
            keys << preset->m_keySequence;
    else if (VCCueRunner *r = qobject_cast<VCCueRunner *>(w))
        for (int i = 0; i < int(VCCueRunner::ActionCount); ++i)
            keys << r->keySequence(VCCueRunner::Action(i));
    return keys;
}

QKeySequence KeyTriggers::vcSequence(int key, Qt::KeyboardModifiers modifiers)
{
    /* No widget's key has ⌘ (Ctrl): the dialog that gives them drops it. A
       press with it was matched without it, so ⌘X ran what X does. */
    if (modifiers.testFlag(Qt::ControlModifier))
    {
#if defined(Q_OS_MACOS)
        return QKeySequence();
#else
        // AltGr comes as Ctrl+Alt: a letter typed with it is still one.
        if (!modifiers.testFlag(Qt::AltModifier))
            return QKeySequence();
#endif
    }
    return QKeySequence(QKeyCombination(modifiers & ~Qt::ControlModifier, Qt::Key(key)));
}

quint32 KeyTriggers::physicalKey(const QKeyEvent *event)
{
    if (event->nativeScanCode() != 0)
        return event->nativeScanCode() | 0x80000000u;
    if (event->nativeVirtualKey() != 0)
        return event->nativeVirtualKey() | 0x40000000u;
    return quint32(event->key());
}

QString KeyTriggers::focusBlocks(QWidget *focus)
{
    if (QApplication::activePopupWidget() != nullptr)
        return tr("a menu is open");
    if (QApplication::activeModalWidget() != nullptr
        || qobject_cast<QDialog *>(QApplication::activeWindow()) != nullptr)
        return tr("a dialog is open");
    for (QWidget *w = focus; w != nullptr; w = w->parentWidget())
    {
        if (qobject_cast<QLineEdit *>(w) != nullptr || qobject_cast<QAbstractSpinBox *>(w) != nullptr
            || qobject_cast<QTextEdit *>(w) != nullptr || qobject_cast<QPlainTextEdit *>(w) != nullptr
            || qobject_cast<QKeySequenceEdit *>(w) != nullptr)
            return tr("a text field has the keyboard");
        if (QComboBox *c = qobject_cast<QComboBox *>(w))
            if (c->isEditable())
                return tr("a text field has the keyboard");
        if (qobject_cast<QDialog *>(w) != nullptr)
            return tr("a dialog is open");
        if (w->inherits("VirtualConsole"))
            return tr("the Virtual Console has the keyboard");
        for (const char *editor : kEditors)
            if (w->inherits(editor))
                return tr("an editor has the keyboard");
    }
    return QString();
}

namespace
{
/** What the app already uses a key for (KeyTriggers::refusal() and
 *  appUse() say it in their own words). */
struct KeyUse
{
    enum Kind { Free, NoKey, DialogKey, EditKey, Shortcut, VCKey } kind = Free;
    QString what;       //!< Shortcut: the action's text; VCKey: the widget's type
    QString caption;    //!< VCKey: the widget's caption
};

KeyUse keyUse(quint32 channel)
{
    KeyUse use;
    if (channel == 0)
    {
        use.kind = KeyUse::NoKey;
        return use;
    }
    const QKeyCombination combo = QKeyCombination::fromCombined(int(channel));
    const Qt::KeyboardModifiers mods = combo.keyboardModifiers();

    // The dialog's own keys (and every dialog's): they work the dialog.
    if (mods == Qt::NoModifier || mods == Qt::ShiftModifier)
    {
        switch (combo.key())
        {
            case Qt::Key_Escape: case Qt::Key_Tab: case Qt::Key_Backtab: case Qt::Key_Return:
            case Qt::Key_Enter: case Qt::Key_Space: case Qt::Key_Up: case Qt::Key_Down:
            case Qt::Key_Left: case Qt::Key_Right:
                use.kind = KeyUse::DialogKey;
                return use;
            default:
                break;
        }
    }
    // The edit keys (docs/features/shortcuts.md), handled by the lists
    // themselves rather than by a menu shortcut.
    static const QList<QKeyCombination> editKeys = {
        Qt::Key_Backspace, Qt::Key_Delete, Qt::Key_F1, Qt::Key_F2, Qt::SHIFT | Qt::Key_F1,
        Qt::Key_Colon, Qt::Key_Slash, Qt::SHIFT | Qt::Key_Colon,
        Qt::CTRL | Qt::Key_C, Qt::CTRL | Qt::Key_V, Qt::CTRL | Qt::Key_X, Qt::CTRL | Qt::Key_D,
        Qt::CTRL | Qt::Key_F, Qt::CTRL | Qt::Key_A, Qt::CTRL | Qt::Key_Z,
        Qt::CTRL | Qt::SHIFT | Qt::Key_Z, Qt::CTRL | Qt::Key_W, Qt::CTRL | Qt::Key_Slash
    };
    for (const QKeyCombination &k : editKeys)
        if (quint32(k.toCombined()) == channel)
        {
            use.kind = KeyUse::EditKey;
            return use;
        }

    // A menu shortcut, or any other registered one.
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget *top : tops)
    {
        QList<QAction *> actions = top->actions();
        actions += top->findChildren<QAction *>();
        for (QAction *a : std::as_const(actions))
            for (const QKeySequence &seq : a->shortcuts())
                if (channelOf(seq) == channel)
                {
                    use.kind = KeyUse::Shortcut;
                    use.what = plainText(a->text());
                    return use;
                }
        for (QShortcut *sc : top->findChildren<QShortcut *>())
            for (const QKeySequence &seq : sc->keys())
                if (channelOf(seq) == channel)
                {
                    use.kind = KeyUse::Shortcut;
                    return use;
                }
    }

    // A Virtual Console widget's key, as a press there is matched.
    if (VirtualConsole *vc = VirtualConsole::instance())
    {
        const quint32 pressed = channelOf(KeyTriggers::vcSequence(combo.key(), mods));
        for (VCWidget *w : vc->findChildren<VCWidget *>())
            for (const QKeySequence &seq : KeyTriggers::vcKeys(w))
            {
                const quint32 c = channelOf(seq);
                if (c != 0 && (c == channel || c == pressed))
                {
                    use.kind = KeyUse::VCKey;
                    use.what = VCWidget::typeToString(w->type());
                    use.caption = w->caption();
                    return use;
                }
            }
    }
    return use;
}
}

QString KeyTriggers::refusal(quint32 channel, bool *dialogKey)
{
    if (dialogKey != nullptr)
        *dialogKey = false;
    const KeyUse use = keyUse(channel);
    const QString name = ControlMap::keyName(channel);
    switch (use.kind)
    {
        case KeyUse::Free:
            break;
        case KeyUse::NoKey:
            return tr("Hold the modifiers and press a key.");
        case KeyUse::DialogKey:
            if (dialogKey != nullptr)
                *dialogKey = true;
            return tr("%1 works this dialog (and every list and dialog), so it can't be a trigger.")
                    .arg(name);
        case KeyUse::EditKey:
            return tr("%1 is one of the app's edit keys (Delete, Rename, Copy, Help…), so it can't be "
                      "a trigger.").arg(name);
        case KeyUse::Shortcut:
            return use.what.isEmpty() ? tr("%1 is already a shortcut of the app.").arg(name)
                                      : tr("%1 is already the shortcut for %2.").arg(name, use.what);
        case KeyUse::VCKey:
            return tr("%1 is already used by Virtual Console %2 \"%3\".").arg(name, use.what, use.caption);
    }
    return QString();
}

QString KeyTriggers::appUse(quint32 channel, QString *where)
{
    const KeyUse use = keyUse(channel);
    if (where != nullptr)
        *where = use.kind == KeyUse::VCKey ? tr("Virtual Console") : tr("the app's keys");
    switch (use.kind)
    {
        case KeyUse::Free:
        case KeyUse::NoKey:
            break;
        case KeyUse::DialogKey:
            return tr("working every list and dialog");
        case KeyUse::EditKey:
            return tr("an edit key (Delete, Rename, Copy, Help…)");
        case KeyUse::Shortcut:
            return use.what.isEmpty() ? tr("a shortcut of the app") : tr("the shortcut for %1").arg(use.what);
        case KeyUse::VCKey:
            return tr("%1 \"%2\"").arg(use.what, use.caption);
    }
    return QString();
}

bool KeyTriggers::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();
    if (type == QEvent::ApplicationStateChange)
    {
        // The keyboard went elsewhere: no release will come.
        if (QGuiApplication::applicationState() != Qt::ApplicationActive)
        {
            m_held.clear();
            m_doc->controlMap()->releaseKeys();
            // A VC Blackout button's key too (Q369 review): its release went elsewhere.
            m_doc->controlMap()->blackoutGuard()->releaseComputerKeys();
        }
        return false;
    }
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease)
        return false;
    // Once per key: to the widget it is for (it is offered to each parent
    // in turn as it propagates).
    QWidget *target = QApplication::focusWidget();
    if (target == nullptr)
        target = QApplication::activeWindow();
    if (watched != target)
        return false;

    QKeyEvent *ke = static_cast<QKeyEvent *>(event);
    const quint32 physical = physicalKey(ke);
    ControlMap *cm = m_doc->controlMap();
    if (type == QEvent::KeyRelease)
    {
        if (ke->isAutoRepeat())
            return m_held.contains(physical);
        if (!m_held.contains(physical))
            return false;
        cm->handleKey(m_held.take(physical), false);
        return true;
    }

    const quint32 channel = ControlMap::keyChannel(ke->key(), ke->modifiers());
    if (ke->isAutoRepeat())
        return m_held.contains(physical) || (channel != 0 && cm->isKeyDown(channel));
    if (channel == 0 || !cm->isBound(ControlMap::KeyboardUniverse, channel))
        return false;
    if (!focusBlocks(QApplication::focusWidget()).isEmpty())
        return false;
    // Building, a letter typed in the tree starts a command, whichever hit
    // has it as its key; F keys and boards fire.
    QWidget *in = QApplication::focusWidget();
    const ShowTreeView *tree = ShowTreeView::instance();
    if (m_doc->mode() == Doc::Design && (CommandKeys::letterGoesInLine(in, ke) || (tree != nullptr && tree->wantsLetterOf(in, ke))))
        return false;
    if (!cm->handleKey(channel, true))
        return false;
    m_held.insert(physical, channel);
    return true;
}
