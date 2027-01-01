/*
  Q Light Controller Plus
  patchlock.cpp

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

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QLineEdit>
#include <QBoxLayout>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QToolBar>
#include <QWidgetAction>
#include <QToolButton>
#include <QAction>
#include <QEvent>
#include <QApplication>

#include "patchlock.h"
#include "showoperate.h"
#include "showsettingsdialog.h"

namespace
{
const char *kLockedProp = "patchLockSaved";       // the control's state before we greyed it
const char *kTipProp = "patchLockTip";
const char *kEditProp = "patchLockEdit";          // a view's edit triggers before
const char *kDragProp = "patchLockDrag";
const char *kWatchedProp = "patchLockWatched";   // an action whose enabling we follow

/* Controls that only change what is shown, not the patch. */
bool isViewOnly(const QObject *o)
{
    static const QStringList names = {
        QStringLiteral("connectionsShowUnused"), QStringLiteral("connectionsByUniverse"),
        QStringLiteral("connectionsColumns"), QStringLiteral("connectionsTest"),
        QStringLiteral("patchLockKeep") };
    return names.contains(o->objectName()) || o->property("patchLockKeep").toBool();
}

/* A menu item that reads, not edits. */
bool menuItemIsReadOnly(const QAction *a)
{
    static const QStringList starts = {
        QStringLiteral("Collapse"), QStringLiteral("Expand"), QStringLiteral("Patch List"),
        QStringLiteral("Check Mapping"), QStringLiteral("Test Controller"),
        QStringLiteral("Select"), QStringLiteral("Find"), QStringLiteral("Locate"),
        QStringLiteral("Show"), QStringLiteral("Copy"), QStringLiteral("View") };
    const QString t = QString(a->text()).remove(QLatin1Char('&')).trimmed();
    for (const QString &s : starts)
        if (t.startsWith(s))
            return true;
    return false;
}

/* ...and one that looks or checks: greyed in Operate, not by the show's lock. */
bool menuItemChecks(const QAction *a)
{
    static const QStringList starts = {
        QStringLiteral("Fixture Properties"), QStringLiteral("Test Fixture"), QStringLiteral("Reset"),
        QStringLiteral("Export"), QStringLiteral("Rescan") };
    const QString t = QString(a->text()).remove(QLatin1Char('&')).trimmed();
    for (const QString &s : starts)
        if (t.startsWith(s))
            return true;
    return false;
}

/* Which page a widget belongs to, for the application-wide menu filter. */
QList<PatchLock *> &all()
{
    static QList<PatchLock *> l;
    return l;
}

class MenuGuard : public QObject
{
public:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if ((e->type() != QEvent::Show && e->type() != QEvent::EnabledChange) || !o->isWidgetType())
            return false;
        QWidget *w = static_cast<QWidget *>(o);
        if (e->type() == QEvent::EnabledChange)
        {
            for (PatchLock *l : all())
                l->lockEnabled(w);
            return false;
        }
        const bool isMenu = qobject_cast<QMenu *>(w) != nullptr;
        for (PatchLock *l : all())
            if (l->isLocked())
            {
                if (isMenu)
                    l->lockMenu(w);
                else
                    l->lockLate(w);      // a control made after the page was locked
            }
        return false;
    }
};
}

PatchLock::PatchLock(QWidget *page, Doc *doc)
    : QObject(page)
    , m_page(page)
    , m_doc(doc)
    , m_bar(new QWidget(page))
    , m_design(nullptr)
    , m_unlock(nullptr)
    , m_lockAction(nullptr)
    , m_text(nullptr)
    , m_locked(false)
    , m_operate(false)
    , m_applying(false)
{
    setObjectName(QStringLiteral("patchLock"));
    m_bar->setObjectName(QStringLiteral("patchLockBar"));
    m_bar->setProperty("patchLockKeep", true);
    m_bar->setAutoFillBackground(true);
    QPalette pal = m_bar->palette();
    pal.setColor(QPalette::Window, QColor(0x5a, 0x45, 0x10));
    pal.setColor(QPalette::WindowText, QColor(0xff, 0xf0, 0xc8));
    m_bar->setPalette(pal);
    QHBoxLayout *lay = new QHBoxLayout(m_bar);
    lay->setContentsMargins(8, 2, 8, 2);
    m_text = new QLabel(m_bar);
    m_text->setObjectName(QStringLiteral("patchLockText"));
    m_text->setForegroundRole(QPalette::WindowText);
    // Its own, not the bar's: under the app's style sheet a label doesn't
    // inherit one, and the text was the theme's black on the bar's brown.
    m_text->setPalette(pal);
    lay->addWidget(m_text, 1);
    m_design = new QPushButton(tr("Design"), m_bar);
    m_design->setObjectName(QStringLiteral("patchLockDesign"));
    m_design->setToolTip(tr("Go to Design mode (asks for the show's PIN if Settings ▸ Operate & PIN says so)."));
    connect(m_design, &QPushButton::clicked, this, &PatchLock::designRequested);
    lay->addWidget(m_design);
    m_unlock = new QPushButton(tr("Unlock"), m_bar);
    m_unlock->setObjectName(QStringLiteral("patchLockUnlock"));
    m_unlock->setToolTip(tr("Unlock this show's connections and fixtures until you lock them again "
                            "(asks for the show's PIN when it has one)."));
    connect(m_unlock, &QPushButton::clicked, this, [this]() {
        ShowSettingsDialog::unlockPatch(m_doc, m_page);
    });
    lay->addWidget(m_unlock);
    m_bar->hide();

    m_lockAction = new QAction(QIcon(QStringLiteral(":/lock.png")), tr("Lock"), this);
    m_lockAction->setObjectName(QStringLiteral("patchLockAction"));
    m_lockAction->setToolTip(tr("Lock this show's connections and fixtures, so they don't change by "
                                "mistake. Saved with the show; Unlock is at the top of both tabs."));
    connect(m_lockAction, &QAction::triggered, this, [this]() {
        if (m_doc != nullptr && m_doc->operateSettings() != nullptr)
            m_doc->operateSettings()->setLockPatch(true);
    });

    if (QBoxLayout *box = qobject_cast<QBoxLayout *>(page->layout()))
        box->insertWidget(0, m_bar);

    page->setProperty("patchLock", QVariant::fromValue(static_cast<QObject *>(this)));
    all() << this;
    connect(this, &QObject::destroyed, this, [this]() { all().removeAll(this); });
    static MenuGuard *guard = nullptr;
    if (guard == nullptr)
    {
        guard = new MenuGuard;
        qApp->installEventFilter(guard);
    }
    if (doc != nullptr)
    {
        connect(doc, &Doc::modeChanged, this, [this]() { refresh(); });
        connect(doc, &Doc::rehearsalModeChanged, this, [this]() { refresh(); });
        connect(doc->operateSettings(), &ShowOperate::settingsChanged, this, [this]() {
            const bool was = m_locked;
            refresh();
            if (m_locked != was)
                emit showLockChanged();
        });
    }
}

PatchLock *PatchLock::attach(QWidget *page, Doc *doc)
{
    if (page == nullptr)
        return nullptr;
    if (PatchLock *have = of(page))
        return have;
    PatchLock *l = new PatchLock(page, doc);
    l->refresh();
    return l;
}

PatchLock *PatchLock::of(const QWidget *page)
{
    return page == nullptr ? nullptr
                           : qobject_cast<PatchLock *>(page->property("patchLock").value<QObject *>());
}

bool PatchLock::lockedAt(const QWidget *w)
{
    for (; w != nullptr; w = w->parentWidget())
        if (const PatchLock *l = of(w))
            return l->isLocked();
    return false;
}

bool PatchLock::isPatchLocked(const Doc *doc)
{
    return doc != nullptr && (doc->mode() == Doc::Operate
                              || (doc->operateSettings() != nullptr && doc->operateSettings()->lockPatch()));
}

QString PatchLock::showSentence()
{
    return tr("This show's connections and fixtures are locked. Unlock to change them");
}

QString PatchLock::sentence(bool rehearsal)
{
    return rehearsal ? tr("Rehearsal: the patch is locked. Design to change it")
                     : tr("Operate: the patch is locked. Design to change it");
}

QString PatchLock::reason() const
{
    return m_operate ? sentence(m_rehearsal) : showSentence();
}

QIcon PatchLock::lockedIcon(const QIcon &icon)
{
    QIcon out;
    for (const QSize &sz : { QSize(16, 16), QSize(24, 24), QSize(32, 32), QSize(48, 48) })
    {
        QPixmap pm = icon.pixmap(sz);
        if (pm.isNull())
            continue;
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const int w = pm.width() / 2;
        const QRectF body(pm.width() - w, pm.height() - w * 0.62, w * 0.9, w * 0.55);
        p.setPen(QPen(Qt::black, qMax(1.0, w / 8.0)));
        p.setBrush(QColor(0xf0, 0xb0, 0x20));
        p.drawRect(body);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(body.left() + body.width() * 0.2, body.top() - body.height() * 0.8,
                         body.width() * 0.6, body.height() * 1.2), 0, 180 * 16);
        out.addPixmap(pm);
    }
    return out.isNull() ? icon : out;
}

bool PatchLock::isLocked() const
{
    return m_locked;
}

void PatchLock::refresh()
{
    const bool operate = m_doc != nullptr && m_doc->mode() == Doc::Operate;
    const bool rehearsal = m_doc != nullptr && m_doc->isRehearsalMode();
    const bool locked = isPatchLocked(m_doc);
    /* Off, or from Operate's lock to the show's: what the lock that held had
       greyed comes back first (m_operate still says which: they keep
       different things). Rehearsal to Operate or back: the tooltips are
       said again in its name. */
    if (m_locked && (!locked || operate != m_operate || rehearsal != m_rehearsal))
        applyTo(false);
    m_locked = locked;
    m_operate = operate;
    m_rehearsal = rehearsal;
    m_text->setText(QString::fromUtf8("\xF0\x9F\x94\x92 ") + reason());
    m_design->setVisible(operate);
    m_unlock->setVisible(!operate);
    m_bar->setVisible(locked);
    m_lockAction->setVisible(!locked);
    applyTo(locked);
}

bool PatchLock::isKept(const QObject *o) const
{
    return o == m_lockAction || isViewOnly(o) || (!m_operate && o->property("patchLockKeepDesign").toBool());
}

bool PatchLock::isReadOnlyItem(const QAction *a) const
{
    return isKept(a) || menuItemIsReadOnly(a) || (!m_operate && menuItemChecks(a));
}

void PatchLock::applyTo(bool locked)
{
    if (m_page == nullptr)
        return;
    QScopedValueRollback<bool> applying(m_applying, true);
    const QList<QWidget *> widgets = m_page->findChildren<QWidget *>();
    for (QWidget *w : widgets)
        lockOne(w, locked);
    // The actions (toolbar buttons, menus and shortcuts follow them).
    const QList<QAction *> actions = m_page->findChildren<QAction *>();
    for (QAction *a : actions)
        lockAction(a, locked);
}

void PatchLock::lockAction(QAction *a, bool locked)
{
    if (a->isSeparator() || a->menu() != nullptr || isReadOnlyItem(a))
        return;
    /* A toolbar's holder of a widget: the widget is greyed itself (lockOne).
       A hidden one reads as disabled, and would come back so. */
    if (qobject_cast<QWidgetAction *>(a) != nullptr)
        return;
    if (locked && !a->property(kWatchedProp).toBool())
    {
        /* The page enables it as its selection changes: greyed again, and on
           once the lock is off. */
        a->setProperty(kWatchedProp, true);
        connect(a, &QAction::enabledChanged, this, [this, a](bool on) {
            if (!on || !m_locked || m_applying || isReadOnlyItem(a) || !a->property(kLockedProp).isValid())
                return;
            QScopedValueRollback<bool> applying(m_applying, true);
            a->setProperty(kLockedProp, true);
            a->setEnabled(false);
        });
    }
    if (locked)
    {
        if (!a->property(kLockedProp).isValid())
        {
            a->setProperty(kLockedProp, a->isEnabled());
            a->setProperty(kTipProp, a->toolTip());
        }
        a->setEnabled(false);
        a->setToolTip(reason());
    }
    else if (a->property(kLockedProp).isValid())
    {
        const bool was = a->property(kLockedProp).toBool();
        const QString t = a->property(kTipProp).toString();
        a->setProperty(kLockedProp, QVariant());
        a->setProperty(kTipProp, QVariant());
        a->setToolTip(t);
        // Design's own state wins (the page set it): only a lock-time enabled
        // action that is still off comes back.
        if (was && !a->isEnabled())
            a->setEnabled(true);
    }
}

/* One control, idempotent: what it was is kept in a property and put back
   in Design. */
void PatchLock::lockOne(QWidget *w, bool locked)
{
    if (w == nullptr)
        return;
    const QString tip = reason();
    auto lock = [&](QObject *o, bool wasEnabled, const QString &oldTip, auto setEnabled, auto setTip) {
        if (locked)
        {
            if (!o->property(kLockedProp).isValid())
            {
                o->setProperty(kLockedProp, wasEnabled);
                o->setProperty(kTipProp, oldTip);
            }
            setEnabled(false);
            setTip(tip);
        }
        else if (o->property(kLockedProp).isValid())
        {
            const bool was = o->property(kLockedProp).toBool();
            const QString t = o->property(kTipProp).toString();
            o->setProperty(kLockedProp, QVariant());
            o->setProperty(kTipProp, QVariant());
            setTip(t);
            setEnabled(was);
        }
    };

    for (QObject *p = w; p != nullptr; p = p->parent())
        if (p == m_bar)
            return;
    if (isKept(w))
        return;
    QWidget *par = w->parentWidget();
    if (qobject_cast<QAbstractButton *>(w) != nullptr || qobject_cast<QAbstractSpinBox *>(w) != nullptr
        || qobject_cast<QComboBox *>(w) != nullptr || qobject_cast<QLineEdit *>(w) != nullptr)
    {
        // A tool button of a toolbar is its action's (below); a spin box's or
        // combo's own line edit goes with it.
        if (QToolButton *tbtn = qobject_cast<QToolButton *>(w))
            if (tbtn->defaultAction() != nullptr)
                return;
        if (qobject_cast<QLineEdit *>(w) != nullptr
            && (qobject_cast<QAbstractSpinBox *>(par) != nullptr || qobject_cast<QComboBox *>(par) != nullptr))
            return;
        /* Its own state, not its box's: one in a box the level greys (Student)
           would come back greyed for good. */
        lock(w, !w->testAttribute(Qt::WA_ForceDisabled), w->toolTip(),
             [w](bool on) { w->setEnabled(on); }, [w](const QString &t) { w->setToolTip(t); });
    }
    else if (QAbstractItemView *v = qobject_cast<QAbstractItemView *>(w))
    {
        if (locked)
        {
            if (!v->property(kEditProp).isValid())
            {
                v->setProperty(kEditProp, int(v->editTriggers()));
                v->setProperty(kDragProp, int(v->dragDropMode()));
            }
            v->setEditTriggers(QAbstractItemView::NoEditTriggers);
            v->setDragDropMode(QAbstractItemView::NoDragDrop);
        }
        else if (v->property(kEditProp).isValid())
        {
            v->setEditTriggers(QAbstractItemView::EditTriggers(v->property(kEditProp).toInt()));
            v->setDragDropMode(QAbstractItemView::DragDropMode(v->property(kDragProp).toInt()));
            v->setProperty(kEditProp, QVariant());
            v->setProperty(kDragProp, QVariant());
        }
    }
}

/* A menu opened on the page: its editing items greyed, the sentence as their
   tooltip. Invoked by the application-wide filter as the menu shows. */
void PatchLock::lockMenu(QObject *o)
{
    QMenu *menu = qobject_cast<QMenu *>(o);
    if (menu == nullptr || m_page == nullptr || !m_locked)
        return;
    QWidget *pw = menu->parentWidget();
    if (pw == nullptr || (pw != m_page && !m_page->isAncestorOf(pw)))
        return;
    const QString tip = reason();
    const QList<QAction *> actions = menu->actions();
    for (QAction *a : actions)
    {
        if (a->isSeparator() || isReadOnlyItem(a))
            continue;
        a->setEnabled(false);
        a->setToolTip(tip);
    }
}

void PatchLock::lockLate(QWidget *w)
{
    QWidget *pw = w->parentWidget();
    if (m_page == nullptr || !m_locked || pw == nullptr || (w != m_page && !m_page->isAncestorOf(w)))
        return;
    QScopedValueRollback<bool> applying(m_applying, true);
    lockOne(w, true);
}

void PatchLock::lockEnabled(QWidget *w)
{
    // Only one we greyed: enabled by the page since.
    if (!m_locked || m_applying || !w->isEnabled() || !w->property(kLockedProp).isValid()
        || m_page == nullptr || !m_page->isAncestorOf(w))
        return;
    QScopedValueRollback<bool> applying(m_applying, true);
    w->setProperty(kLockedProp, true);
    w->setEnabled(false);
}
