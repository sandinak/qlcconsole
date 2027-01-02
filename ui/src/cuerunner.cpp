/*
  Q Light Controller Plus
  cuerunner.cpp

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

#include <QTreeWidgetItem>
#include <QProgressBar>
#include <QTreeWidget>
#include <QHeaderView>
#include <QToolButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QComboBox>
#include <QShortcut>
#include <QToolTip>
#include <QTextLayout>
#include <QPainter>
#include <QPointer>
#include <QScrollArea>
#include <QSettings>
#include <QScrollBar>
#include <QPushButton>
#include <QLineEdit>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QFrame>
#include <QPlainTextEdit>
#include <QAction>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QInputDialog>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QGuiApplication>
#include <QApplication>
#include <QTime>
#include <QLocale>
#include <climits>
#include <QTimer>
#include <QSet>

#include <functional>
#include <algorithm>

#include "apputil.h"
#include "showfeatures.h"
#include "app.h"
#include "stagemachines.h"
#include "showtreecontroller.h"
#include "timecodesource.h"
#include "timecodecues.h"
#include "timelinecues.h"
#include "chaserrunner.h"
#include "focuscallsdialog.h"
#include "treefold.h"
#include "venuecorrections.h"
#include "focuscalls.h"
#include "focusmenu.h"
#include "showmanager/rehearsebar.h"
#include "listrehearse.h"
#include "shownoteslist.h"
#include "rehearsalrun.h"
#include "rehearsal.h"
#include "programmercontroller.h"
#include "focuscallcue.h"
#include "padrun.h"
#include "controllerjobs.h"
#include "cuerunner.h"
#include "cutlabel.h"
#include "crewcalls.h"
#include "readycheckpanel.h"
#include "controlsurfaceswindow.h"
#include "showsettingsdialog.h"
#include "showoperate.h"
#include "showwebaccess.h"
#include "deskrecord.h"
#include "fixture.h"
#include "outputrulekeeper.h"
#include "hazardpanel.h"
#include "hazardviz.h"
#include "cuelistfollow.h"
#include "editlivechip.h"
#include "showlevel.h"
#include "editlive.h"
#include "surfacepages.h"
#include "controlmap.h"
#include "groupmasterstrip.h"
#include "teachingsettings.h"
#include "teachingtips.h"
#include "teachinglog.h"
#include "flowlayout.h"
#include "virtualconsole.h"
#include "vcbutton.h"
#include "usedby.h"
#include "cueresume.h"
#include "stagepane.h"
#include "monitor.h"
#include "statecolours.h"
#include "blindstyle.h"
#include "readylight.h"
#include "preshowcheck.h"
#include "inputoutputmap.h"
#include "chaser.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
enum { RoleStep = Qt::UserRole, RoleSub = Qt::UserRole + 1, RoleCue = Qt::UserRole + 2,
       RoleColour = Qt::UserRole + 3, RoleSection = Qt::UserRole + 4, RoleSectionKey = Qt::UserRole + 5 };
/* The stage picture on Run above Student level: a window this big, and
   whether it is on (this computer's). */
#define SETTINGS_RUN_STAGE "cuerunner/stagepicture"
static const int kStageWidth = 1600;
static const int kStageHeight = 850;

enum { ColState = 0, ColCue, ColName, ColTiming, ColNote, ColCalls };

QString seconds(uint ms)
{
    return QStringLiteral("%1s").arg(ms / 1000.0);
}
} // namespace

static QPointer<QAction> s_upgradeAction;
static QPointer<QAction> s_stopAllAction;
static QPointer<QAction> s_blackoutAction;

void CueRunner::setSafetyActions(QAction *stopAll, QAction *blackout)
{
    s_stopAllAction = stopAll;
    s_blackoutAction = blackout;
}

void CueRunner::setUpgradeAction(QAction *action)
{
    s_upgradeAction = action;
}

bool CueRunner::runCommand(Doc *doc, const ShowControl::Request &request, ShowControl::Route route)
{
    return doc != nullptr && doc->showControl()->run(request, route);
}

Chaser *CueRunner::chaserOf(Doc *doc, quint32 listId)
{
    if (doc == nullptr)
        return nullptr;
    if (listId != invalidId())
    {
        const ShowTree::CueList *l = doc->showTree()->cueList(listId);
        return l == nullptr ? nullptr : qobject_cast<Chaser *>(doc->function(l->chaser));
    }
    return doc->showControl()->cueList(QString());
}

Chaser *CueRunner::runTabChaser(Doc *doc)
{
    return doc == nullptr ? nullptr : chaserOf(doc, doc->controlMap()->runTabList());
}

bool CueRunner::canGo(Doc *doc, const Chaser *chaser)
{
    return doc != nullptr && chaser != nullptr && doc->showControl()->standbyStep(chaser) >= 0;
}

bool CueRunner::canBack(const Chaser *chaser)
{
    return chaser != nullptr && chaser->isRunning();
}

bool CueRunner::runTabCommand(Doc *doc, ShowControl::Command command)
{
    Chaser *ch = runTabChaser(doc);
    if (ch == nullptr)
        return false;
    ShowControl::Request r;
    r.command = command;
    r.chaser = ch->id();
    return runCommand(doc, r, ShowControl::RouteRunTab);
}

QAction *CueRunner::upgradeAction()
{
    return s_upgradeAction.data();
}

bool CueRunner::isEmptyStateShown() const
{
    return m_empty != nullptr && !m_empty->isHidden();
}

bool CueRunner::isResumeOfferShown() const
{
    return m_resumeBar != nullptr && isMessageShown(m_resumeBar);
}

QString CueRunner::resumeOfferText() const
{
    return isResumeOfferShown() ? m_resumeText->text() : QString();
}

void CueRunner::refreshResume()
{
    if (m_resumeBar == nullptr)
        return;
    CueResume *resume = CueResume::of(m_doc);
    if (resume != nullptr && m_resumeFollowed.data() != resume)
    {
        m_resumeFollowed = resume;
        connect(resume, &CueResume::offerChanged, this, &CueRunner::refreshResume);
    }
    /* Operate only: Design isn't for running the show, and a click there
       plays what it picks. The words are worked out again each time, so a
       cue deleted since is said, never loaded. */
    const bool shown = resume != nullptr && resume->offerShown();
    if (shown)
    {
        const QString text = resume->offerText();
        if (m_resumeText->text() != text)
            m_resumeText->setText(text);
        m_resumeText->setToolTip(resume->offerDetail());
        m_resumeLoad->setVisible(resume->loadableCount() > 0);
    }
    if (shown != isResumeOfferShown())
        setMessageShown(m_resumeBar, shown);
}

QPointer<QAction> CueRunner::s_modeAction;
QPointer<QAction> CueRunner::s_blindAction;

void CueRunner::setShowActions(QAction *mode, QAction *blind)
{
    s_modeAction = mode;
    s_blindAction = blind;
}

CueRunner::CueRunner(Doc *doc, Size size, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_size(size)
    , m_follow(invalidId())
    , m_timer(new QTimer(this))
{
    setObjectName(QStringLiteral("cueRunner"));
    setProperty("helpTopic", QStringLiteral("show-tree.md#the-run-tab"));
    buildLayout();
    // Another show, other spotters: nobody has dropped yet.
    connect(m_doc, &Doc::cleared, this, [this]() { refreshHazards(); });
    connect(m_doc, &Doc::cleared, this, [this]() { m_remotes.forget(); refreshRemotes(); });

    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, &CueRunner::refresh);
    ShowTreeController *st = m_doc->showTree();
    connect(st, &ShowTreeController::changed, this, [this]() {
        m_cueHazards.clear();
        m_subHitsList = invalidId();
        m_listHasSubHits = false;
    });
    connect(m_doc, &Doc::functionChanged, this, [this]() { m_cueHazards.clear(); });
    connect(m_doc, &Doc::fixtureChanged, this, [this]() { m_cueHazards.clear(); });
    connect(st, &ShowTreeController::changed, this, [this]() {
        m_treeDirty = true;
        fillFollowBox();     // a production or list added, renamed or removed
    });
    connect(st, &ShowTreeController::currentProductionChanged, this, [this]() {
        m_treeDirty = true;
        fillFollowBox();
        refresh();
    });
    connect(m_doc->showControl(), &ShowControl::mainCueListChanged, this, [this]() { m_treeDirty = true; });
    connect(m_doc->showControl(), &ShowControl::commandHandled, this, [this]() { refresh(); });
    // The Run tab's list is the show's (saved with it; the pad plays it too).
    if (m_size == Full)
    {
        m_follow = m_doc->controlMap()->runTabList();
        connect(m_doc->controlMap(), &ControlMap::runTabListChanged, this, [this](quint32 listId) {
            setFollow(listId);
        });
        fillFollowBox();
    }
    refresh();
}

CueRunner::~CueRunner()
{
    releaseGuests();
    // What a hit button holds on does not outlive the Run tab.
    for (const QPointer<VCButton> &proxy : std::as_const(m_hitProxies))
        letGoProxy(proxy);
    delete m_hitHome;
}

void CueRunner::releaseGuests()
{
    // The window's notice line, lent to the message row (App::keepViewNoticeRoom()): not ours to delete.
    if (m_messages == nullptr)
        return;
    for (QWidget *w : m_messages->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (w->property("runRowGuest").toBool())
        {
            m_messages->layout()->removeWidget(w);
            w->hide();
            w->setParent(nullptr);
        }
}

bool CueRunner::isMessageShown(const QWidget *w) const
{
    if (w == nullptr)
        return false;
    return w->parentWidget() == m_messages && m_messages != nullptr ? w->property("wanted").toBool() : !w->isHidden();
}

void CueRunner::setMessageShown(QWidget *w, bool on)
{
    if (w == nullptr)
        return;
    w->setProperty("wanted", on);
    if (!on)
    {
        w->setProperty("folded", false);
        w->setProperty("cut", false);
    }
    if (w->isHidden() == on)
        w->setVisible(on);
    scheduleFitMessages();
}

void CueRunner::scheduleFitMessages()
{
    if (m_messages == nullptr || m_fitMessagesPending)
        return;
    m_fitMessagesPending = true;
    QMetaObject::invokeMethod(this, [this]() { fitMessages(); }, Qt::QueuedConnection);
}

int CueRunner::messagePriority(const QWidget *w) const
{
    // Safety first: a GO held (about the very button), a controller unplugged (the amber notice).
    if (w == m_goHeld)
        return 0;
    if (w->objectName() == QLatin1String("viewNotice"))
        return w->styleSheet().contains(QLatin1String("#f5a623")) ? 1
               : w->property("aboutFiles").toBool() ? 5 : 4;
    // What STOP ALL, a Stop, a Back or a Blackout just did, and the way back.
    if (w == m_recoverBar)
        return 2;
    // Then the crash offer, whose buttons need their sentence.
    if (w == m_resumeBar)
        return 3;
    return 4;
}

QString CueRunner::messageText(const QWidget *w)
{
    QStringList out;
    if (const QLabel *l = qobject_cast<const QLabel *>(w))
        out << l->text();
    for (const QLabel *l : w->findChildren<QLabel *>())
        if (!l->text().isEmpty() && !l->isHidden())
            out << l->text();
    return out.join(QLatin1Char(' '));
}

void CueRunner::fitMessages()
{
    m_fitMessagesPending = false;
    if (m_messages == nullptr)
        return;
    QBoxLayout *lay = static_cast<QBoxLayout *>(m_messages->layout());
    QList<QWidget *> wanted;
    QList<QWidget *> items;
    for (int i = 0; i < lay->count(); ++i)
    {
        QWidget *w = lay->itemAt(i)->widget();
        if (w == nullptr || w == m_messagesMore || w == m_messagesQuiet)
            continue;
        items << w;
        /* No stretch: a stretch shares the room by its factor, under what a
           message asks; without, each gets at least its whole width. */
        if (lay->stretch(i) != 0)
            lay->setStretch(i, 0);
        if (w->property("wanted").toBool())
            wanted << w;
    }
    std::stable_sort(wanted.begin(), wanted.end(), [this](const QWidget *a, const QWidget *b) {
        return messagePriority(a) < messagePriority(b);
    });
    /* Each shown whole or not at all, by priority, the row's height and place
       the same either way -- but the most urgent is always there: with no
       room for it whole it ends in "…", its buttons whole, and all of it on
       hover and under More (STOP ALL's line was only "+2 More"). */
    const int room = m_messages->width();
    const int gap = lay->spacing();
    int total = 0;
    for (QWidget *w : std::as_const(wanted))
        total += w->sizeHint().width() + (total > 0 ? gap : 0);
    QSet<QWidget *> shown;
    QWidget *cut = nullptr;
    if (total <= room)
        shown = QSet<QWidget *>(wanted.begin(), wanted.end());
    else
    {
        const int left = room - m_messagesMore->width() - gap;
        int used = 0;
        for (QWidget *w : std::as_const(wanted))
        {
            const int need = w->sizeHint().width() + (used > 0 ? gap : 0);
            // Strictly by priority: one that does not fit folds all after it.
            if (used + need > left)
            {
                // Its buttons and a few words of it, or it says nothing.
                if (shown.isEmpty()
                    && left >= w->minimumSizeHint().width() + 24 * m_messagesMore->fontMetrics().averageCharWidth())
                {
                    cut = w;
                    shown << w;
                }
                break;
            }
            shown << w;
            used += need;
        }
    }
    m_fittingMessages = true;
    QStringList folded, foldedText;
    for (QWidget *w : std::as_const(items))
    {
        const bool want = w->property("wanted").toBool();
        const bool on = shown.contains(w);
        w->setProperty("folded", want && !on);
        w->setProperty("cut", w == cut);
        if (w->isHidden() == on)
            w->setVisible(on);
        if (want && !on)
        {
            folded << w->objectName();
            foldedText << messageText(w);
        }
    }
    if (cut != nullptr)
        foldedText.prepend(messageText(cut));
    m_messagesMore->setText(folded.isEmpty() ? tr("More…") : tr("+%1 More").arg(folded.size()));
    m_messagesMore->setProperty("folded", folded);
    m_messagesMore->setToolTip(foldedText.join(QLatin1Char('\n')));
    m_messagesMore->setVisible(!folded.isEmpty() || cut != nullptr);
    m_messagesQuiet->setVisible(wanted.isEmpty());
    m_fittingMessages = false;
    // The open panel follows: what is folded now, where the list is now.
    if (!m_morePanel.isNull() && m_morePanel->isVisible())
    {
        if (folded.isEmpty() && cut == nullptr)
            closeMorePanel();
        else
            fillMorePanel();
    }
}

void CueRunner::closeMorePanel()
{
    if (!m_morePanel.isNull())
        m_morePanel->hide();
}

void CueRunner::toggleMorePanel()
{
    if (m_messages == nullptr)
        return;
    if (!m_morePanel.isNull() && m_morePanel->isVisible())
    {
        closeMorePanel();
        return;
    }
    if (m_morePanel.isNull())
    {
        QFrame *panel = new QFrame(this);
        panel->setObjectName(QStringLiteral("crMessagesMorePanel"));
        panel->setAutoFillBackground(true);
        panel->setAttribute(Qt::WA_StyledBackground, true);
        // Opaque: a style sheet's border drops autoFillBackground, and the list showed through.
        panel->setStyleSheet(QStringLiteral("QFrame#crMessagesMorePanel { border: 2px solid #d08a1c; "
                                            "border-radius: 6px; background-color: palette(window); }"));
        QVBoxLayout *pv = new QVBoxLayout(panel);
        pv->setContentsMargins(8, 6, 8, 8);
        pv->setSpacing(6);
        QHBoxLayout *head = new QHBoxLayout();
        QLabel *title = new QLabel(tr("More Messages"), panel);
        title->setObjectName(QStringLiteral("crMoreTitle"));
        title->setFont(m_messagesMore->font());
        head->addWidget(title, 1);
        QToolButton *close = new QToolButton(panel);
        close->setObjectName(QStringLiteral("crMoreClose"));
        close->setText(QStringLiteral("×"));
        close->setToolTip(tr("Close (Esc)"));
        close->setFocusPolicy(Qt::NoFocus);
        connect(close, &QToolButton::clicked, this, &CueRunner::closeMorePanel);
        head->addWidget(close);
        pv->addLayout(head);
        QScrollArea *scroll = new QScrollArea(panel);
        scroll->setObjectName(QStringLiteral("crMoreScroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->viewport()->setAutoFillBackground(true);
        scroll->viewport()->setBackgroundRole(QPalette::Window);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        pv->addWidget(scroll, 1);
        // Esc closes it, only while it shows (a hidden widget's shortcut never fires).
        QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), panel, nullptr, nullptr, Qt::WindowShortcut);
        connect(esc, &QShortcut::activated, this, &CueRunner::closeMorePanel);
        m_morePanel = panel;
    }
    fillMorePanel();
    m_morePanel->show();
    m_morePanel->raise();
}

void CueRunner::fillMorePanel()
{
    if (m_morePanel.isNull() || m_messages == nullptr)
        return;
    QScrollArea *scroll = m_morePanel->findChild<QScrollArea *>(QStringLiteral("crMoreScroll"));
    if (scroll == nullptr)
        return;
    QWidget *content = new QWidget();
    content->setObjectName(QStringLiteral("crMoreContent"));
    content->setAutoFillBackground(true);
    content->setBackgroundRole(QPalette::Window);
    QVBoxLayout *v = new QVBoxLayout(content);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    // In the row's order of importance: a controller unplugged first, then the crash offer, the rest.
    // The one cut short on the row is here whole, first.
    QList<QWidget *> folded;
    for (QWidget *w : m_messages->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (w->property("folded").toBool() || w->property("cut").toBool())
            folded << w;
    std::stable_sort(folded.begin(), folded.end(), [this](const QWidget *a, const QWidget *b) {
        return messagePriority(a) < messagePriority(b);
    });
    // One size for every button here, whatever the row's own use.
    QFont buttonFont = m_messagesMore->font();
    for (QWidget *w : std::as_const(folded))
    {
        QFrame *item = new QFrame(content);
        item->setObjectName(QStringLiteral("crMoreItem"));
        item->setProperty("message", w->objectName());
        item->setStyleSheet(QStringLiteral("QFrame#crMoreItem { border: 1px solid #d08a1c; border-radius: 6px; }"));
        QVBoxLayout *iv = new QVBoxLayout(item);
        iv->setContentsMargins(10, 6, 10, 6);
        const QString text = messageText(w);
        if (!text.isEmpty())
        {
            QLabel *say = new QLabel(text, item);
            say->setObjectName(QStringLiteral("crMoreText"));
            say->setFont(m_messagesMore->font());
            say->setWordWrap(true);
            say->setToolTip(w->toolTip());
            iv->addWidget(say);
        }
        // Its buttons, as on the row, each clicking the row's own.
        QList<QAbstractButton *> buttons;
        if (QAbstractButton *self = qobject_cast<QAbstractButton *>(w))
            buttons << self;
        for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
            if (!b->isHidden())
                buttons << b;
        if (!buttons.isEmpty())
        {
            QHBoxLayout *bh = new QHBoxLayout();
            bh->addStretch(1);
            for (QAbstractButton *b : std::as_const(buttons))
            {
                const QString name = b->text() == QStringLiteral("×") ? tr("Dismiss") : b->text();
                QPushButton *mirror = new QPushButton(name, item);
                mirror->setObjectName(b->objectName().isEmpty() ? QStringLiteral("crMoreButton")
                                                                : b->objectName() + QStringLiteral("More"));
                mirror->setProperty("moreButton", true);
                mirror->setFont(buttonFont);
                mirror->setToolTip(b->toolTip());
                mirror->setFocusPolicy(Qt::NoFocus);
                QPointer<QAbstractButton> guard(b);
                connect(mirror, &QPushButton::clicked, this, [this, guard]() {
                    closeMorePanel();
                    if (!guard.isNull())
                        guard->click();
                });
                bh->addWidget(mirror);
            }
            iv->addLayout(bh);
        }
        v->addWidget(item);
    }
    v->addStretch(1);
    scroll->setWidget(content);   // deletes the last one
    m_moreContent = content;

    /* Over the cue list only: under the message row, left of the group
       masters and above NOW/NEXT and the transport. Never over GO, so it
       is not modal and a click on GO is GO; what does not fit scrolls. */
    QWidget *list = (m_tree != nullptr && m_tree->isVisible()) ? static_cast<QWidget *>(m_tree)
                  : (m_empty != nullptr && m_empty->isVisible()) ? m_empty : static_cast<QWidget *>(m_tree);
    QRect area = list != nullptr ? QRect(list->mapTo(this, QPoint(0, 0)), list->size()) : rect();
    const int width = qMin(area.width(), 640);
    QLayout *pl = m_morePanel->layout();
    const QMargins pm = pl->contentsMargins();
    const int inner = width - pm.left() - pm.right() - scroll->verticalScrollBar()->sizeHint().width();
    // Measured as drawn: style sheets polished (buttons' padding), the layouts current.
    content->ensurePolished();
    for (QWidget *w : content->findChildren<QWidget *>())
        w->ensurePolished();
    for (QLayout *l : content->findChildren<QLayout *>())
        l->invalidate();
    v->invalidate();
    const int head = pl->itemAt(0)->sizeHint().height();
    const int body = content->hasHeightForWidth() ? content->heightForWidth(inner)
                   : v->hasHeightForWidth() ? v->totalHeightForWidth(inner) : v->totalSizeHint().height();
    const int want = pm.top() + head + pl->spacing() + body + pm.bottom() + 2 * v->spacing();
    m_morePanel->setGeometry(area.x(), area.y(), width, qMax(qMin(area.height(), want), qMin(area.height(), 80)));
}

void CueRunner::letGoProxy(VCButton *proxy)
{
    if (proxy == nullptr)
        return;
    proxy->setProperty("stripHeld", false);
    proxy->letGo();
}

void CueRunner::styleSectionRow(QTreeWidgetItem *item, const Section &section, const QFont &font)
{
    if (item == nullptr)
        return;
    item->setFirstColumnSpanned(true);
    item->setText(ColState, sectionTitle(section));
    QFont f = font;
    f.setBold(true);
    item->setFont(ColState, f);
    item->setFlags(Qt::ItemIsEnabled);
}

QString CueRunner::sizeToString(Size size)
{
    switch (size)
    {
        case Full: return QStringLiteral("Full");
        case List: return QStringLiteral("List");
        default: return QStringLiteral("Compact");
    }
}

CueRunner::Size CueRunner::stringToSize(const QString &str)
{
    if (str == QLatin1String("Full"))
        return Full;
    if (str == QLatin1String("List"))
        return List;
    return Compact;
}

/****************************************************************************
 * Layout
 ****************************************************************************/

/* A label that wraps to at most maxLines() lines and elides the rest (the
   whole text in its tooltip) instead of growing the runner. */
class CueRunnerLabel final : public QLabel
{
public:
    explicit CueRunnerLabel(QWidget *parent) : QLabel(parent)
    {
        // Elides on purpose (the whole text comes up on hover): not a cut-off
        // for the layout checks (layoutsanity_test, the UX walker).
        setProperty("layoutSanityElides", true);
    }

    int maxLines() const { return m_maxLines; }
    void setMaxLines(int lines)
    {
        if (lines == m_maxLines)
            return;
        m_maxLines = qMax(1, lines);
        updateGeometry();
        update();
    }
    /** How many lines the text takes at @a width (up to @a limit). */
    int linesAt(int width, int limit) const
    {
        if (width <= 0 || text().isEmpty())
            return 1;
        QTextLayout tl(text(), font());
        tl.beginLayout();
        int n = 0;
        for (QTextLine line = tl.createLine(); line.isValid() && n < limit; line = tl.createLine())
        {
            line.setLineWidth(width);
            ++n;
        }
        tl.endLayout();
        return qMax(1, n);
    }

    QSize sizeHint() const override
    {
        const int w = contentsRect().width() > 0 ? contentsRect().width() : 80;
        const int lines = m_maxLines > 1 ? linesAt(w, m_maxLines) : 1;
        return QSize(80, lines * fontMetrics().lineSpacing() + contentsMargins().top() + contentsMargins().bottom());
    }
    QSize minimumSizeHint() const override
    {
        return QSize(fontMetrics().horizontalAdvance(QStringLiteral("…")), sizeHint().height());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, foregroundRole()));
        p.setFont(font());
        const QRect r = contentsRect();
        const QFontMetrics fm = fontMetrics();
        if (m_maxLines <= 1)
        {
            p.drawText(r, int(alignment()) | Qt::TextSingleLine, fm.elidedText(text(), Qt::ElideRight, r.width()));
            return;
        }
        // Wrap; the last line that fits takes the rest, elided.
        QTextLayout tl(text(), font());
        tl.beginLayout();
        int y = r.top();
        int n = 0;
        for (QTextLine line = tl.createLine(); line.isValid(); line = tl.createLine())
        {
            line.setLineWidth(r.width());
            if (++n == m_maxLines || y + 2 * fm.lineSpacing() > r.bottom() + 1)
            {
                const QString rest = text().mid(line.textStart());
                p.drawText(QRect(r.left(), y, r.width(), fm.lineSpacing()), Qt::AlignLeft | Qt::TextSingleLine,
                           fm.elidedText(rest, Qt::ElideRight, r.width()));
                break;
            }
            p.drawText(QRect(r.left(), y, r.width(), fm.lineSpacing()), Qt::AlignLeft | Qt::TextSingleLine,
                       text().mid(line.textStart(), line.textLength()));
            y += fm.lineSpacing();
        }
        tl.endLayout();
    }
    bool event(QEvent *ev) override
    {
        if (ev->type() == QEvent::ToolTip
            && fontMetrics().horizontalAdvance(text()) > contentsRect().width() * m_maxLines)
        {
            QToolTip::showText(static_cast<QHelpEvent *>(ev)->globalPos(), text(), this);
            return true;
        }
        return QLabel::event(ev);
    }

private:
    int m_maxLines = 1;
};

/* The header's ready light (ReadyLight paints it). "No outputs: preview
   only · 3 to check" gives way in a narrow window, ending in "…" (whole in
   its tooltip); READY, CHECK n and STAGE AT RISK are never cut. */
class CueRunnerReadyBadge final : public QLabel
{
public:
    explicit CueRunnerReadyBadge(QWidget *parent) : QLabel(parent)
    {
        setProperty("layoutSanityElides", true);
    }
    /* As wide as the window allows, never as what else the header happens to
       say: the badge is the header's last, so if it gave way to the timecode
       or the pad's state, LIVE and Phone GO would move with it. */
    QSize sizeHint() const override
    {
        QSize s = QLabel::sizeHint();
        if (givesWay() && parentWidget() != nullptr)
            s.setWidth(qMin(s.width(), qMax(minimumSizeHint().width(), parentWidget()->width() / 5)));
        return s;
    }
    QSize minimumSizeHint() const override
    {
        QSize s = QLabel::minimumSizeHint();
        if (givesWay())
            s.setWidth(qMin(s.width(), Padding + fontMetrics().horizontalAdvance(QStringLiteral("No outputs…"))));
        return s;
    }

protected:
    void paintEvent(QPaintEvent *ev) override
    {
        if (!givesWay() || width() >= QLabel::minimumSizeHint().width())
        {
            QLabel::paintEvent(ev);
            return;
        }
        QPainter p(this);
        drawFrame(&p);
        const int room = width() - Padding;
        style()->drawItemText(&p, QRect(Padding / 2, 0, room, height()), Qt::AlignLeft | Qt::AlignVCenter, palette(),
                              isEnabled(), fontMetrics().elidedText(text(), Qt::ElideRight, room), foregroundRole());
    }

private:
    enum { Padding = 20 };      // ReadyLight::badgeStyle()'s, both sides, with its line
    static bool givesWay()
    {
        return ReadyLight::instance() != nullptr
               && ReadyLight::instance()->shownVerdict() == ReadyLight::PreviewOnly;
    }
};

/* A handle inside the runner: a bar between the info and the buttons
   (dragged up and down) or between GO and Sub GO (left and right). */
/** The frame round the Run tab while Pad Run has a state (armed, stopped,
 *  focus). Its own child widget, painted here, so clearing it repaints on
 *  every platform (a CueRunner stylesheet border was left on screen by
 *  Cocoa after it was cleared). Never takes the mouse or the focus. */
class CueRunnerFrame final : public QWidget
{
public:
    explicit CueRunnerFrame(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("crPadFrame"));
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(parent->rect());
    }
    static constexpr int Thickness = 5;
    void setColour(const QColor &c)
    {
        m_colour = c;
        setVisible(c.isValid());
        if (c.isValid())
            raise();
        update();
    }
    QColor colour() const { return m_colour; }
protected:
    void paintEvent(QPaintEvent *) override
    {
        if (!m_colour.isValid())
            return;
        QPainter p(this);
        p.fillRect(0, 0, width(), Thickness, m_colour);
        p.fillRect(0, height() - Thickness, width(), Thickness, m_colour);
        p.fillRect(0, 0, Thickness, height(), m_colour);
        p.fillRect(width() - Thickness, 0, Thickness, height(), m_colour);
    }
private:
    QColor m_colour;
};

/** The cue list, without Qt's type-ahead: a letter typed on it went to the
 *  next cue that starts with it, and Enter or Load then took that cue. A cue
 *  is picked by a click, the arrows or its number, never by a letter. */
class CueTree final : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;
    void keyboardSearch(const QString &) override {}
};

/** Which list the runner plays: picked in its open list, never on the closed
 *  box, which keeps the keyboard after a pick. There a letter, an arrow,
 *  Home, End, a Page key and (off the Mac) the wheel each went to another
 *  list at once, and GO played it. Those keys are the cue list's instead. */
class FollowBox final : public QComboBox
{
public:
    using QComboBox::QComboBox;
    /** The cue list its keys go to. */
    std::function<QWidget *()> cues;

protected:
    void keyPressEvent(QKeyEvent *ev) override
    {
        bool moves = false;
        switch (ev->key())
        {
            case Qt::Key_Down:
                moves = !ev->modifiers().testFlag(Qt::AltModifier);     // Alt+Down opens it
                break;
            case Qt::Key_Up:
            case Qt::Key_Home:
            case Qt::Key_End:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
                moves = true;
                break;
            default:
                moves = ev->key() != Qt::Key_Space && !ev->text().isEmpty() && ev->text().at(0).isPrint();
                break;
        }
        if (!moves)
        {
            QComboBox::keyPressEvent(ev);
            return;
        }
        if (QWidget *list = cues ? cues() : nullptr)
        {
            list->setFocus();
            QCoreApplication::sendEvent(list, ev);
        }
        ev->accept();
    }
    void wheelEvent(QWheelEvent *ev) override { ev->ignore(); }
};

class CueRunnerHandle final : public QWidget
{
public:
    CueRunnerHandle(Qt::Orientation drag, QWidget *parent)
        : QWidget(parent)
        , m_drag(drag)
    {
        if (drag == Qt::Vertical)
        {
            setFixedHeight(kThickness);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            setCursor(Qt::SplitVCursor);
        }
        else
        {
            setFixedWidth(kThickness);
            setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
            setCursor(Qt::SplitHCursor);
        }
    }

    static const int kThickness = 8;
    /** Called with how far it moved since the press, in pixels. */
    std::function<void()> pressed;
    std::function<void(int)> dragged;

protected:
    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() != Qt::LeftButton)
            return QWidget::mousePressEvent(ev);
        m_from = ev->globalPosition().toPoint();
        m_dragging = true;
        if (pressed)
            pressed();
        ev->accept();
    }
    void mouseMoveEvent(QMouseEvent *ev) override
    {
        if (!m_dragging)
            return QWidget::mouseMoveEvent(ev);
        const QPoint d = ev->globalPosition().toPoint() - m_from;
        if (dragged)
            dragged(m_drag == Qt::Vertical ? d.y() : d.x());
        ev->accept();
    }
    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        m_dragging = false;
        ev->accept();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor c = palette().color(underMouse() || m_dragging ? QPalette::Highlight : QPalette::Mid);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        // A short grip in the middle: three dots.
        const QPointF mid = QRectF(rect()).center();
        for (int i = -1; i <= 1; ++i)
        {
            const QPointF at = m_drag == Qt::Vertical ? mid + QPointF(i * 7, 0) : mid + QPointF(0, i * 7);
            p.drawEllipse(at, 1.6, 1.6);
        }
        QColor line = c;
        line.setAlpha(90);
        p.setPen(QPen(line, 1, Qt::DashLine));
        if (m_drag == Qt::Vertical)
            p.drawLine(QPointF(0, mid.y()), QPointF(width(), mid.y()));
        else
            p.drawLine(QPointF(mid.x(), 0), QPointF(mid.x(), height()));
    }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }

private:
    Qt::Orientation m_drag;
    QPoint m_from;
    bool m_dragging = false;
};

/* R1: the list paints state, not selection. The cue on stage is a band in
   the Live fill with its own text colour; the cue GO plays is outlined in
   Standby; in Operate the row only picked (a click there never loads) is a
   dashed Muted outline with "picked · Enter loads", never the theme's
   selection fill -- the brightest thing on the list was a stray click's. */
class CueStateDelegate final : public QStyledItemDelegate
{
public:
    CueStateDelegate(QTreeWidget *tree, std::function<bool()> operate)
        : QStyledItemDelegate(tree), m_tree(tree), m_operate(std::move(operate)) {}

    enum RowState { Plain, OnStage, Standby };
    static RowState rowState(const QModelIndex &index)
    {
        return rowStateOf(index.sibling(index.row(), ColState).data().toString());
    }
    /** What a State cell's words make of its row */
    static RowState rowStateOf(const QString &st)
    {
        if (st.startsWith(QStringLiteral("\u25b6")))       // ▶
            return OnStage;
        if (st.startsWith(QStringLiteral("\u25b7")) || st == CueRunner::tr("NEXT"))   // ▷ STANDBY
            return Standby;
        return Plain;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const bool section = index.sibling(index.row(), ColCue).data(RoleSection).toBool();
        const RowState state = section ? Plain : rowState(index);
        const bool operate = m_operate && m_operate();
        const bool picked = (opt.state & QStyle::State_Selected) && state != OnStage;
        if (state == OnStage)
        {
            const QColor fill = StateColours::fill(StateColours::Live, m_tree->palette());
            const QColor ink = StateColours::onFill(StateColours::Live, m_tree->palette());
            p->fillRect(opt.rect, fill);
            opt.backgroundBrush = fill;
            opt.palette.setColor(QPalette::Text, ink);
            opt.palette.setColor(QPalette::HighlightedText, ink);
            opt.palette.setColor(QPalette::Highlight, fill);
            opt.state &= ~QStyle::State_Selected;
        }
        else if (picked && operate)
        {
            opt.state &= ~QStyle::State_Selected;
            if (index.column() == ColState && opt.text.isEmpty())
            {
                opt.text = CueRunner::tr("picked · Enter loads");
                opt.palette.setColor(QPalette::Text, StateColours::text(StateColours::Muted, m_tree->palette()));
            }
        }
        const QWidget *w = opt.widget;
        QStyle *style = w != nullptr ? w->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);

        if (state == Standby)
            edges(p, opt.rect, index, QPen(StateColours::text(StateColours::Standby, m_tree->palette()), 2));
        else if (picked && operate)
            edges(p, opt.rect, index, QPen(StateColours::text(StateColours::Muted, m_tree->palette()), 1, Qt::DashLine));
    }

private:
    /* One outline round the row, drawn a cell at a time: top and bottom on
       each, the left on the first column shown, the right on the last. */
    void edges(QPainter *p, const QRect &r, const QModelIndex &index, const QPen &pen) const
    {
        p->save();
        p->setPen(pen);
        const qreal in = pen.widthF() / 2.0;
        const QRectF rf = QRectF(r).adjusted(0, in, 0, -in);
        p->drawLine(QPointF(rf.left(), rf.top()), QPointF(rf.right() + 1, rf.top()));
        p->drawLine(QPointF(rf.left(), rf.bottom()), QPointF(rf.right() + 1, rf.bottom()));
        const QHeaderView *h = m_tree->header();
        int first = -1, last = -1;
        for (int v = 0; v < h->count(); ++v)
        {
            const int c = h->logicalIndex(v);
            if (h->isSectionHidden(c))
                continue;
            if (first < 0)
                first = c;
            last = c;
        }
        if (index.column() == first)
            p->drawLine(QPointF(r.left() + in, rf.top()), QPointF(r.left() + in, rf.bottom()));
        if (index.column() == last)
            p->drawLine(QPointF(r.right() + 1 - in, rf.top()), QPointF(r.right() + 1 - in, rf.bottom()));
        p->restore();
    }

    QTreeWidget *m_tree;
    std::function<bool()> m_operate;
};

namespace
{
int pixelSize(const QFont &f)
{
    return QFontInfo(f).pixelSize();
}

/* The Load box (cue number over Load): as wide as "Load 12.3.45" when there
   is room, down to "Load" when there is not (a Run tab of 700 px with Linux's
   wider fonts); the button cuts a long number in the middle. */
class LoadBox : public QWidget
{
public:
    explicit LoadBox(QWidget *parent) : QWidget(parent) {}
    int wide = 0;
    int narrow = 0;
    QSize sizeHint() const override { return QSize(wide, QWidget::sizeHint().height()); }
    QSize minimumSizeHint() const override { return QSize(narrow, QWidget::minimumSizeHint().height()); }
};

/* A label's ink. Inside a button Qt draws it with the button's own role
   (black on GO's green in a light theme), so both roles are set. */
void setInk(QLabel *l, const QColor &ink)
{
    QPalette p = l->palette();
    p.setColor(QPalette::WindowText, ink);
    p.setColor(QPalette::ButtonText, ink);
    l->setPalette(p);
}

void setPixelSize(QWidget *w, int px, bool bold)
{
    QFont f = w->font();
    if (f.pixelSize() == px && f.bold() == bold)
        return;
    f.setPixelSize(px);
    f.setBold(bold);
    w->setFont(f);
}
} // namespace

void CueRunner::buildLayout()
{
    if (m_size == Full)
        buildFullLayout();
    else
        buildPanelLayout();
    fillFollowBox();
}

QToolButton *CueRunner::makeButton(const QString &text, const QString &tip, const char *name)
{
    QToolButton *b = new QToolButton(this);
    b->setText(text);
    b->setToolTip(tip);
    b->setObjectName(QLatin1String(name));
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    return b;
}

void CueRunner::makeButtons()
{
    m_go = makeButton(tr("GO"), tr("GO (⌘↩, Space in the Run tab): the loaded cue, else the next"), "crGo");
    m_go->setStyleSheet(QStringLiteral("QToolButton { background: #2e7d32; color: white; border-radius: 4px; }"
                                       "QToolButton:disabled { background: #5d7f5f; color: #c8d6c9; }"));
    m_subGo = makeButton(tr("Sub GO"), tr("Sub GO (⌥⌘↩): the next sub-cue of the cue playing"), "crSubGo");
    m_subBack = makeButton(tr("Sub Back"), tr("Sub Back (⌥⌘⇧↩): the previous sub-cue"), "crSubBack");
    m_back = makeButton(tr("Back"), backTip(), "crBack");
    m_pause = makeButton(tr("Pause"), tr("Pause / Resume: holds the fade and an auto-follow's wait"), "crPause");
    // This computer's Stop All key (never Ctrl+Shift+Esc on Windows).
    m_stop = makeButton(tr("Stop"), tr("Stop this list (%1 stops everything)")
                        .arg(App::stopAllShortcut().toString(QKeySequence::NativeText)), "crStop");
    // Teaching show: the terms a button names, defined on hover.
    TeachingTips::attach(m_doc, m_go, m_go->toolTip(), { QStringLiteral("go"), QStringLiteral("standby") });
    TeachingTips::attach(m_doc, m_subGo, m_subGo->toolTip(), { QStringLiteral("sub-cue") });
    TeachingTips::attach(m_doc, m_back, m_back->toolTip(), { QStringLiteral("back") });
    connect(m_go, &QToolButton::clicked, this, &CueRunner::go);
    /* On the press (a Flash hit Sub GO fires plays while it is held); the
       release lets that hit go. A cue's sub-cues step on the press too. */
    connect(m_subGo, &QToolButton::pressed, this, &CueRunner::subGo);
    connect(m_subGo, &QToolButton::released, this, [this]() {
        m_doc->showControl()->subGoRelease(m_size == Full ? ShowControl::RouteRunTab : ShowControl::RouteVcRunner);
    });
    connect(m_subBack, &QToolButton::clicked, this, &CueRunner::subBack);
    connect(m_back, &QToolButton::clicked, this, [this]() {
        if (QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier))
            toStart();
        else if (canBack(chaser()))
            back();
        else
            emit said(tr("Nothing is playing to go back from. Shift + Back goes to the beginning."));
    });
    connect(m_pause, &QToolButton::clicked, this, &CueRunner::pauseResume);
    connect(m_stop, &QToolButton::clicked, this, &CueRunner::stopPressed);
    // Not a widget: it outlives a rebuild (setSize), so made once.
    if (m_stopArm == nullptr)
    {
        m_stopArm = new QTimer(this);
        m_stopArm->setSingleShot(true);
        m_stopArm->setInterval(kStopArmMs);
        connect(m_stopArm, &QTimer::timeout, this, &CueRunner::disarmStop);
        connect(m_doc, &Doc::modeChanged, this, &CueRunner::disarmStop);
    }
    else
        m_stopArm->stop();
}

void CueRunner::makeFollowBox()
{
    FollowBox *box = new FollowBox(this);
    box->cues = [this]() { return m_tree; };
    m_followBox = box;
    m_followBox->setObjectName(QStringLiteral("crFollow"));
    m_followBox->setToolTip(m_size == Full
        ? tr("Which cue list the Run tab, its GO and the game controller's GO play: the current production's "
             "main list (what the footer GO and show control play), or one list of any production. Saved with "
             "the show; the controller cannot change it.")
        : tr("Which cue list this runner plays: the current production's main list (what "
             "the footer GO and show control play), or one list of any production"));
    connect(m_followBox, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        setFollow(m_followBox->itemData(index).toUInt());
    });
}

void CueRunner::foldCues()
{
    // What plays and what GO plays next stay in sight: their song stays open.
    QSet<QTreeWidgetItem *> keep;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if (!(*it)->text(ColState).isEmpty())
            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                keep.insert(p);
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->childCount() > 0 && !keep.contains(*it))
            (*it)->setExpanded(false);
}

void CueRunner::makeTree()
{
    m_tree = new CueTree(this);
    m_tree->setObjectName(QStringLiteral("crCues"));
    m_scrollFollow = new CueListFollow(m_tree);
    m_tree->setHeaderLabels({ QString(), tr("Cue"), tr("Name"), tr("Timing"), tr("Note"), tr("Calls") });
    /* Crew calls (docs/design/CREW_CALLS.md): who is called in each cue,
       and on the NEXT cue whether each stood by. Only with crew stations. */
    m_tree->headerItem()->setToolTip(ColCalls, tr("What this cue asks of people: H and the spotters its hazards need, then the "
                                                  "crew calls. On the NEXT cue: ✓ = standing by (the "
                                                  "station acknowledged on its phone), no ack, or no phone. "
                                                  "A missing ack never holds GO."));
    m_tree->setColumnHidden(ColCalls, !callsShown());
    // Its whole words, however narrow the window: the name column gives way (UX-36).
    m_tree->header()->setStretchLastSection(false);     // the Name column takes the room, not Calls
    m_tree->header()->setSectionResizeMode(ColCalls, QHeaderView::ResizeToContents);
    m_tree->setRootIsDecorated(true);
    /* ⊞ ⊟ in the head of the state column, which has no words: the bar over
       the list has no room to spare in a small window, and nothing in it may
       move for them. */
    QHBoxLayout *stateHead = new QHBoxLayout(m_tree->header());
    stateHead->setContentsMargins(2, 0, 0, 0);
    stateHead->addWidget(new TreeFoldButtons(m_tree, m_tree->header(), TreeFoldButtons::Action(),
                                             [this]() { foldCues(); }), 0, Qt::AlignLeft | Qt::AlignVCenter);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->header()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    m_tree->setToolTip(m_size == Full
        ? tr("Operate: click a cue to pick it; Enter, Load or a double-click puts it on STANDBY (what GO "
             "plays), and so does a cue number typed and Enter. Design: a click loads it and shows it, and a "
             "double-click jumps to it now (a sub-cue: its cue first).")
        : tr("Click a cue: LOAD it (it becomes STANDBY, what GO plays). Double-click: in Design, jump to "
             "it now (a sub-cue: its cue first); in Operate, LOAD it too."));
    {
        // Teaching show: the column heads define their words on hover.
        auto heads = [this]() {
            m_tree->headerItem()->setToolTip(ColCue, TeachingTips::tip(m_doc, QString(), { QStringLiteral("cue") }));
            m_tree->headerItem()->setToolTip(ColTiming, TeachingTips::tip(m_doc, QString(),
                { QStringLiteral("fade"), QStringLiteral("hold"), QStringLiteral("follow") }));
        };
        heads();
        connect(m_doc->teachingSettings(), &TeachingSettings::teachingChanged, m_tree, heads);
    }
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        /* The Run tab in Operate (Q441): a click only picks the row -- a
           stray click mid-show never changes what the next GO plays.
           Enter or Load puts it on standby. */
        if (!clickLoads())
        {
            refreshLoadButton();
            return;
        }
        loadRow(rowCue(item));
    });
    if (m_size == Full)
    {
        m_tree->setItemDelegate(new CueStateDelegate(m_tree, [this]() { return m_doc->mode() == Doc::Operate; }));
        m_tree->installEventFilter(this);
        connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &CueRunner::refreshLoadButton);
        connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshLoadButton, Qt::UniqueConnection);
        // Into the show: the cue the first GO plays is on the screen.
        connect(m_doc, &Doc::modeChanged, m_tree, [this]() {
            m_showStandby = m_doc->mode() == Doc::Operate;
        });
    }
    // Its columns fitted as it is sized, on the Virtual Console too, until a hand sizes one.
    m_tree->viewport()->installEventFilter(this);
    connect(m_tree->header(), &QHeaderView::sectionResized, this, [this]() {
        // A hand on the heads, not on the widget's corner or the window's.
        m_columnsDragged = m_columnsDragged || (QGuiApplication::mouseButtons().testFlag(Qt::LeftButton)
                                                && m_tree->header()->viewport()->underMouse());
    });
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        /* UX review M1: in Operate a double-click (a double-tap, a nervous
           second click) only puts the cue on STANDBY, as Enter does -- the
           stage changes on GO, never on a click. Design keeps the jump, and
           so does Rehearsal mode ("go to 12", REHEARSAL_MODE.md B). */
        if (m_doc->isLocked())
        {
            loadRow(rowCue(item));
            return;
        }
        jump(rowCue(item));
    });
}

/* The state column fits its longest word, bold, on a sub-cue's row: a
   lesson has students read "▷ STANDBY", so it mustn't end in "…" (Q115). */
void CueRunner::fitStateColumn()
{
    if (m_tree == nullptr)
        return;
    QFont bold = m_tree->font();
    bold.setBold(true);
    const QFontMetrics fm(bold);
    int text = 0;
    for (const QString &s : { tr("▷ STANDBY"), tr("SUB NEXT"), tr("NEXT"), tr("▶ %1%").arg(100) })
        text = qMax(text, fm.horizontalAdvance(s));
    const int margin = m_tree->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, m_tree) + 1;
    const int width = 2 * m_tree->indentation() + text + 2 * margin + fm.averageCharWidth();
    if (m_tree->header()->sectionSize(ColState) < width)
        m_tree->header()->resizeSection(ColState, width);
}

/* A crew station's or a remote's state on a badge: none of them is a
   hazard's, so none takes a hazard's colour. */
static StateRows::Row remoteRow(const RemoteStatus::Remote &r, const QPalette &page)
{
    StateRows::Row row;
    row.name = r.name;
    row.word = RemoteStatus::word(r);
    row.ink = page.color(QPalette::WindowText);
    switch (r.state)
    {
        case RemoteStatus::Here:
            break;
        case RemoteStatus::StandingBy:
            row.fill = page.color(QPalette::Mid);
            row.ink = StateColours::contrast(Qt::white, row.fill) > StateColours::contrast(Qt::black, row.fill)
                          ? QColor(Qt::white) : QColor(Qt::black);
            break;
        case RemoteStatus::NotHere:
            row.ink = StateColours::text(StateColours::Muted, page);
            break;
        case RemoteStatus::Wanted:
        case RemoteStatus::DroppedPhone:
            row.fill = StateColours::fill(StateColours::Warn);
            row.ink = StateColours::onFill(StateColours::Warn);
            break;
        case RemoteStatus::DroppedDevice:
            row.fill = StateColours::fill(StateColours::Risk);
            row.ink = StateColours::onFill(StateColours::Risk);
            break;
    }
    return row;
}

/* The crew's stations, a row each; every other remote on one line, and one
   that has dropped by name (the owner, 2026-12-23: "and any other remote
   control status as well during the run"). */
void CueRunner::refreshRemotes()
{
    if (m_crewRows == nullptr)
        return;
    const ReadyCheck *rc = m_doc->readyCheck();
    const bool asking = rc != nullptr && rc->isOn();
    QList<StateRows::Row> crew, other;
    QStringList here, away;
    for (const RemoteStatus::Remote &r : m_remotes.read(m_doc))
    {
        StateRows::Row row = remoteRow(r, palette());
        if (r.crew)
        {
            row.id = r.station;
            if (asking)
            {
                const ReadyCheck::State in = rc->state(ReadyCheck::Crew, r.station);
                row.mark = in == ReadyCheck::InPlace || in == ReadyCheck::ByHand ? StateRows::Row::InPlace
                                                                                 : StateRows::Row::NotInPlace;
            }
            crew << row;
        }
        else if (r.state == RemoteStatus::DroppedPhone || r.state == RemoteStatus::DroppedDevice)
        {
            row.tip = r.state == RemoteStatus::DroppedDevice ? tr("It was here and has gone: its keys do nothing.")
                                                             : tr("It was here and has gone.");
            other << row;
        }
        else
            (r.state == RemoteStatus::NotHere ? away : here)
                << (r.count > 1 ? QStringLiteral("%1 ×%2").arg(r.name).arg(r.count) : r.name);
    }
    if (!here.isEmpty() || !away.isEmpty())
    {
        StateRows::Row all;
        all.name = tr("Remotes");
        all.word = away.isEmpty() ? tr("%1 HERE").arg(here.size())
                   : here.isEmpty() ? tr("%1 NOT HERE").arg(away.size())
                                    : tr("%1 HERE, %2 NOT").arg(here.size()).arg(away.size());
        all.ink = here.isEmpty() ? StateColours::text(StateColours::Muted, palette())
                                 : palette().color(QPalette::WindowText);
        QStringList tip;
        if (!here.isEmpty())
            tip << tr("Here: %1").arg(here.join(QStringLiteral(", ")));
        if (!away.isEmpty())
            tip << tr("Not here: %1").arg(away.join(QStringLiteral(", ")));
        tip << tr("What works this show besides this window: control surfaces, game controllers, the phone Run "
                  "page and the focus remote. None of them holds GO.");
        all.tip = tip.join(QLatin1Char('\n'));
        other << all;
    }
    m_crewRows->setRows(crew);
    m_remoteRows->setRows(other);
    fitSide();
}

/* Too long for its pane: "…" at the end, never cut mid-word; the whole line
   is its tooltip. */
void CueRunner::elideNextHazards()
{
    const QString whole = m_nextHazards->toolTip();
    const int room = m_nextHazards->width() - 2 * 7;    // a badge's padding and border (HazardViz::lookStyle())
    m_nextHazards->ensurePolished();
    m_nextHazards->setText(m_nextHazards->isVisible()
                               ? m_nextHazards->fontMetrics().elidedText(whole, Qt::ElideRight, room) : whole);
}

/* The name is what an operator reads: it gets the room its longest name in
   view asks for before the columns beside it get theirs. */
void CueRunner::fitColumns()
{
    if (m_tree == nullptr || m_columnsDragged)
        return;
    QHeaderView *h = m_tree->header();
    const QAbstractItemView *rows = m_tree;     // QTreeView hides sizeHintForColumn()
    const QList<int> spare { ColNote, ColTiming, ColCue };
    int others = 0;
    QHash<int, int> width;
    for (int c = 0; c < h->count(); ++c)
        if (c != ColName && !h->isSectionHidden(c))
        {
            width.insert(c, spare.contains(c) ? h->defaultSectionSize() : h->sectionSize(c));
            others += width.value(c);
        }
    const int room = m_tree->viewport()->width();
    const int longest = rows->sizeHintForColumn(ColName);
    auto giveTo = [&](int c, int name, int least) {
        const int give = qBound(0, name - (room - others), qMax(0, width.value(c) - least));
        width[c] -= give;
        others -= give;
    };
    // First the room their own words leave empty.
    for (int c : spare)
        if (!h->isSectionHidden(c))
            giveTo(c, longest, qMax(h->sectionSizeHint(c), rows->sizeHintForColumn(c)));
    // Then the note's words, and the timing's, down to their heads (whole on
    // hover), for a name of up to half the list. Whom to call is never cut.
    for (int c : { int(ColNote), int(ColTiming) })
        if (!h->isSectionHidden(c))
            giveTo(c, qMin(longest, room / 2), h->sectionSizeHint(c));
    for (int c : spare)
        if (!h->isSectionHidden(c) && h->sectionSize(c) != width.value(c))
            h->resizeSection(c, width.value(c));
}

/* What the next cue does with the show's hazards, under its name, before
   the GO: the panel in the side column follows them by itself. */
void CueRunner::refreshHazards()
{
    if (m_hazards == nullptr)
        return;
    m_hazards->refresh();
}

void CueRunner::refreshNextHazards()
{
    if (m_nextHazards == nullptr)
        return;
    const HazardPanel::Next next = HazardPanel::next(m_doc);
    QString style;
    switch (next.look)
    {
        case HazardViz::LookCount: style = StateColours::textStyle(StateColours::Muted); break;
        // A sentence, not a badge: amber words, no outline round them.
        case HazardViz::LookWaiting: style = StateColours::textStyle(StateColours::Warn, true); break;
        default: style = HazardViz::lookStyle(next.look); break;
    }
    m_nextHazards->setToolTip(next.text);
    m_nextHazards->setStyleSheet(QStringLiteral("QLabel#crNextHazards { %1 }").arg(style));
    elideNextHazards();
    m_nextHazards->setVisible(!next.text.isEmpty());
}

/* The side column at the width of STOP ALL and Blackout over it, there
   while it has something to say. Every hazard and every spotter stays on
   it: short of height the details go first, then the rows pair up, and only
   past that does it scroll. */
void CueRunner::fitSide()
{
    if (m_side == nullptr || m_safety == nullptr)
        return;
    /* As wide as what is in it needs, or the rows' badges are cut off at the
       right (macOS's buttons are wider than STOP ALL and Blackout there).
       With room for its scroll bar, there or not: one that comes takes it
       from the rows, and STOP ALL must not move for it. */
    const int need = m_side->widget()->minimumSizeHint().width() + m_side->verticalScrollBar()->sizeHint().width();
    const int strip = qMax(qMax(m_safety->minimumSizeHint().width(), need), qMin(420, width() * 22 / 100));
    if (m_safety->width() != strip || m_safety->minimumWidth() != strip)
        m_safety->setFixedWidth(strip);
    m_side->setFixedWidth(strip);
    m_hazards->setVisible(m_hazards->hasHazards());
    const bool any = m_hazards->hasHazards() || !m_crewRows->rows().isEmpty() || !m_remoteRows->rows().isEmpty()
                     || !m_parkedBox->isHidden();
    m_side->setVisible(any);
    if (!any)
        return;
    const int gap = m_side->widget()->layout()->spacing();
    int fixed = 0;
    for (QWidget *w : { static_cast<QWidget *>(m_readyCheck), m_parkedBox })
        if (!w->isHidden())
            fixed += (w->hasHeightForWidth() ? w->heightForWidth(strip) : w->sizeHint().height()) + gap;
    StateRows::Level level = StateRows::Full;
    for (int l = StateRows::Full; l < StateRows::LevelCount; ++l)
    {
        level = StateRows::Level(l);
        int h = fixed + (m_hazards->isHidden() ? 0 : m_hazards->heightAt(level) + gap);
        for (const StateRows *rows : { m_crewRows, m_remoteRows })
            if (!rows->rows().isEmpty())
                h += rows->heightAt(level) + gap;
        if (h <= m_side->height())
            break;
    }
    m_hazards->setLevel(level);
    m_crewRows->setLevel(level);
    m_remoteRows->setLevel(level);
}

void CueRunner::refreshParked()
{
    if (m_parkedBox == nullptr)
        return;
    const ProgrammerController *pc = m_doc->programmer();
    QList<quint32> ids = pc != nullptr ? pc->parkedFixtures() : QList<quint32>();
    std::sort(ids.begin(), ids.end());
    m_parked->clear();
    for (quint32 id : ids)
        if (const Fixture *fx = m_doc->fixture(id))
        {
            QListWidgetItem *it = new QListWidgetItem(fx->name(), m_parked);
            it->setData(Qt::UserRole, id);
        }
    m_parkedBox->setVisible(m_parked->count() > 0);
    fitSide();
}

/* The Run tab: big targets, the list, every button. */
void CueRunner::buildFullLayout()
{
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 8, 8, 8);
    v->setSpacing(6);

    QFont big = font();
    big.setPointSizeF(big.pointSizeF() * 1.6);
    QFont huge = font();
    huge.setPointSizeF(huge.pointSizeF() * 2.6);
    huge.setBold(true);
    QFont hf = big;
    hf.setBold(true);

    // Header: production · list, the timecode, LIVE / DESIGN.
    QHBoxLayout *head = new QHBoxLayout();
    m_header = new QLabel(this);
    m_header->setObjectName(QStringLiteral("crHeader"));
    m_header->setFont(hf);
    // Never what widens the Run tab: the header's buttons come first (a
    // 700-pixel Run tab with Linux's wider fonts); the full name is the tooltip.
    m_header->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_header->setMinimumWidth(0);
    head->addWidget(m_header, 1);
    makeFollowBox();
    head->addWidget(m_followBox);
    m_timecode = new QLabel(this);
    m_timecode->setObjectName(QStringLiteral("crTimecode"));
    m_timecode->setFont(big);
    m_timecode->setToolTip(tr("The timecode the current production follows (its source, else the show's)"));
    head->addWidget(m_timecode);
    /* Pre-show: Venue focus -- the show's focus calls on the controller,
       corrections saved for this venue (docs/design/FOCUS_REFINE_DESIGN.md). Greyed,
       with why, while there is nothing to focus (board Q146). */
    m_focusCallsBtn = new QToolButton(this);
    m_focusCallsBtn->setObjectName(QStringLiteral("crFocusCalls"));
    m_focusCallsBtn->setText(tr("Venue Focus\342\200\246"));
    connect(m_focusCallsBtn, &QToolButton::clicked, this, [this]() {
        FocusCallsDialog::startVenueFocus(m_doc, window());
    });
    head->addWidget(m_focusCallsBtn);
    connect(m_doc->programmer()->focusCalls(), &FocusCalls::changed, this, &CueRunner::refreshFocusCalls);
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &CueRunner::refreshFocusCalls);
    connect(m_doc->programmer()->venueCorrections(), &VenueCorrections::activeVenueChanged,
            this, &CueRunner::refreshFocusCalls);
    refreshFocusCalls();
    /* Rehearse a list on its own (REHEARSAL_MODE.md A): its cues called
       at their kept times or timecode, each GO scored, output held. Greyed
       with why (the tooltip) when the list has no timing; a click says so. */
    m_rehearseBtn = new QToolButton(this);
    m_rehearseBtn->setObjectName(QStringLiteral("crRehearse"));
    m_rehearseBtn->setProperty("helpTopic", QStringLiteral("shows.md#rehearse-a-cue-list"));
    connect(m_rehearseBtn, &QToolButton::clicked, this, [this]() { rehearseList(); });
    connect(m_doc->showTree(), &ShowTreeController::changed, this, &CueRunner::refreshRehearse);
    connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshRehearse);
    connect(m_doc, &Doc::rehearsalModeChanged, this, &CueRunner::refreshRehearse);
    connect(this, &CueRunner::followChanged, this, &CueRunner::refreshRehearse);
    connect(StateColours::instance(), &StateColours::changed, this, [this]() {
        refreshRehearse();
        refresh();                      // the mode chip's own colour
    });
    head->addWidget(m_rehearseBtn);
    refreshRehearse();
    /* Rehearsal mode keeps each list's run (when each GO was pressed);
       Keep Timing makes the followed list's the times Rehearse calls. */
    m_run = new RehearsalRun(m_doc, this);
    m_keepTimingBtn = new QToolButton(this);
    m_keepTimingBtn->setObjectName(QStringLiteral("crKeepTiming"));
    m_keepTimingBtn->setProperty("helpTopic", QStringLiteral("shows.md#rehearse-a-cue-list"));
    connect(m_keepTimingBtn, &QToolButton::clicked, this, [this]() {
        const int n = m_run->count(listId());
        if (m_run->keep(listId()))
            emit said(tr("Kept %n cue time(s) from this run: Rehearse\342\200\246 now calls them.", "", n));
        else
            emit said(tr("Run the list in Rehearsal mode first: two GOs or more are kept as its timing."));
        refreshKeepTiming();
    });
    connect(m_run, &RehearsalRun::changed, this, &CueRunner::refreshKeepTiming);
    connect(m_doc, &Doc::rehearsalModeChanged, this, &CueRunner::refreshKeepTiming);
    connect(this, &CueRunner::followChanged, this, &CueRunner::refreshKeepTiming);
    head->addWidget(m_keepTimingBtn);
    refreshKeepTiming();
    /* Rehearsal mode over: the notes it took are a filter in the notes
       list ("This rehearsal"), picked there the first time. */
    connect(m_doc, &Doc::rehearsalModeChanged, this, [this](bool on) {
        if (on || m_doc->showTree() == nullptr)
            return;
        int n = 0;
        for (const ShowTree::Note &note : m_doc->showTree()->allNotes())
            if (ShowNotesList::inLastRehearsal(m_doc, note))
                ++n;
        if (n > 0)
            emit said(tr("%n note(s) from this rehearsal: All Notes\342\200\246 on the Show Tree's notes "
                         "lists them under This rehearsal.", "", n));
    });
    // N: a note on the live cue, in Rehearsal mode (the designer's notes).
    QShortcut *noteKey = new QShortcut(QKeySequence(Qt::Key_N), this);
    noteKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(noteKey, &QShortcut::activated, this, [this]() {
        if (m_doc->isRehearsalMode())
            noteLiveCue();
    });
    /* The pad's Run role (0.4): the game controller runs the show -- armed
       (LB + RB), LT held and A is GO -- through the same one GO path as the
       keys. This computer's choice (the App keeps it); its state shows
       here, from PadRun's one source. */
    m_padRunBtn = new QToolButton(this);
    m_padRunBtn->setObjectName(QStringLiteral("crPadRun"));
    m_padRunBtn->setCheckable(true);
    connect(m_padRunBtn, &QToolButton::toggled, this, [this](bool on) {
        m_doc->programmer()->padRun()->setEnabled(on);
    });
    connect(m_doc->programmer()->padRun(), &PadRun::stateChanged, this, &CueRunner::refreshPadRun);
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &CueRunner::refreshPadRun);
    connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged,
            this, &CueRunner::refreshPadRun);
    // The keys under the buttons: with the pad there, its role, its tools and its jobs.
    connect(m_doc->programmer()->padRun(), &PadRun::stateChanged, this, &CueRunner::refreshPadKeys,
            Qt::UniqueConnection);
    connect(m_doc->programmer()->padRun(), &PadRun::holderChanged, this, &CueRunner::refreshPadKeys,
            Qt::UniqueConnection);
    connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged, this, &CueRunner::refreshPadKeys,
            Qt::UniqueConnection);
    if (ControllerJobs *jobs = m_doc->programmer()->controllerJobs())
        connect(jobs, &ControllerJobs::jobsChanged, this, &CueRunner::refreshPadKeys, Qt::UniqueConnection);
    head->addWidget(m_padRunBtn);
    refreshPadRun();
    /* Phone GO (board Q441): the show's "Allow GO from the phone Run page"
       (Settings ▸ Crew & Phones, greyed in Operate), here in both modes. On in
       Operate asks the show's PIN; off never asks. */
    m_phoneGoBtn = new QToolButton(this);
    m_phoneGoBtn->setObjectName(QStringLiteral("crPhoneGo"));
    m_phoneGoBtn->setCheckable(true);
    m_phoneGoBtn->setProperty("helpTopic", QStringLiteral("other-improvements.md#the-run-page-phone-and-tablet"));
    connect(m_phoneGoBtn, &QToolButton::clicked, this, [this](bool on) {
        ShowSettingsDialog::setPhoneGo(m_doc, window(), on);
        refreshPhoneGo();
    });
    connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, m_phoneGoBtn, [this]() { refreshPhoneGo(); });
    head->addWidget(m_phoneGoBtn);
    refreshPhoneGo();
    /* Edit Live (Q337-Q339): the board's page controls trim the running
       cue; the footer's red chip lists the trims and stores them. Asks
       the show's PIN when it has one. Shown in Operate with a paged board. */
    m_editLiveBtn = new QToolButton(this);
    m_editLiveBtn->setObjectName(QStringLiteral("crEditLive"));
    m_editLiveBtn->setText(tr("Edit Live"));
    m_editLiveBtn->setCheckable(true);
    m_editLiveBtn->setProperty("helpTopic", QStringLiteral("edit-live.md"));
    connect(m_editLiveBtn, &QToolButton::toggled, this, [this](bool on) {
        EditLive *el = m_doc->controlMap()->editLive();
        if (on && !ShowLevel::shown(EditLiveChip::levelKey()))
            ShowLevel::instance()->offer(EditLiveChip::levelKey());   // the line, with the Switch
        else if (on)
            EditLiveChip::turnOn(m_doc, window());
        else
            el->setOn(false);
        refreshEditLive();
    });
    if (EditLive *el = m_doc->controlMap()->editLive())
        connect(el, &EditLive::onChanged, this, &CueRunner::refreshEditLive);
    // Shown only with a board that has pages (as the footer's chip).
    connect(m_doc->controlMap()->surfacePages(), &SurfacePages::setsChanged, this, &CueRunner::refreshEditLive);
    connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshEditLive);
    // Rehearsal mode on or off is Operate either way: what changes is the
    // lock (Stop once, click loads, the chip's word).
    connect(m_doc, &Doc::rehearsalModeChanged, this, [this]() {
        disarmStop();
        if (m_size == Full)
            refreshLoadButton();
        refreshEditLive();
        refresh();
    });
    head->addWidget(m_editLiveBtn);
    // The stage picture, on a window with room for one (syncStagePane()).
    m_stageBtn = new QToolButton(this);
    m_stageBtn->setObjectName(QStringLiteral("crStagePicture"));
    m_stageBtn->setText(tr("Stage Picture"));
    m_stageBtn->setToolTip(tr("Show the live stage beside the cue list. Turn it off if this computer runs hot or slow: "
                              "nothing about the show changes."));
    m_stageBtn->setCheckable(true);
    m_stageBtn->setFocusPolicy(Qt::NoFocus);
    m_stageBtn->hide();
    connect(m_stageBtn, &QToolButton::clicked, this, [this](bool on) {
        QSettings().setValue(QStringLiteral(SETTINGS_RUN_STAGE), on);
        syncStagePane();
    });
    head->addWidget(m_stageBtn);
    /* Standard and up (it edits the show live): greyed at Student, saying
       the level on its face, as the footer's chip. Not bound to ShowLevel's
       greying, which disables the button so a click never lands (the
       chip's build-4910 bug): it greys itself, stays clickable, and a
       click offers the Switch (refreshEditLive(), the toggle above). */
    refreshEditLive();
    connect(ShowLevel::instance(), &ShowLevel::changed, this, &CueRunner::refreshEditLive);
    m_mode = new QLabel(this);
    m_mode->setObjectName(QStringLiteral("crMode"));
    m_mode->setFont(hf);
    m_mode->installEventFilter(this);       // a click is the mode button's
    head->addWidget(m_mode);
    m_blind = new QLabel(this);
    m_blind->setObjectName(QStringLiteral("crBlind"));
    m_blind->setFont(hf);
    m_blind->installEventFilter(this);
    m_blind->hide();
    head->addWidget(m_blind);
    /* R2: one "is the show ready?" light, the footer's own -- READY, CHECK n,
       STAGE AT RISK; a click opens Before the House Opens. */
    m_ready = new CueRunnerReadyBadge(this);
    m_ready->setObjectName(QStringLiteral("crReady"));
    m_ready->setFont(hf);
    m_ready->setCursor(Qt::PointingHandCursor);
    m_ready->installEventFilter(this);
    m_ready->hide();     // until the app's light is there (refreshGlance())
    head->addWidget(m_ready);
    /* Nothing that comes and goes at run time moves another control: the
       header's buttons line up from the right, so the ones that appear,
       hide or change their words while the show runs (the timecode chip
       as its source comes and goes, the Pad button with the pad's state,
       Edit Live from Operate) sit leftmost, next to the name, and the
       follow box and the steady buttons keep their place. */
    for (QWidget *w : { static_cast<QWidget *>(m_blind),
                        static_cast<QWidget *>(m_timecode), static_cast<QWidget *>(m_padRunBtn),
                        static_cast<QWidget *>(m_editLiveBtn), static_cast<QWidget *>(m_followBox),
                        static_cast<QWidget *>(m_focusCallsBtn), static_cast<QWidget *>(m_keepTimingBtn),
                        static_cast<QWidget *>(m_rehearseBtn),
                        static_cast<QWidget *>(m_phoneGoBtn),
                        static_cast<QWidget *>(m_mode), static_cast<QWidget *>(m_ready) })
    {
        head->removeWidget(w);
        head->addWidget(w);
    }
    v->addLayout(head);
    m_head = head;

    /* The message row (fix/060-run-tab-stable-layout): always there, one
       height, empty while there is nothing to say. A message that comes or
       goes -- a GO held, the crash offer, venue focus waiting, what the
       pad's hit buttons play -- never moves GO, the list or a group master under
       the operator's click. The focus call's Start sits at the row's left
       end and the crash offer's buttons at its right, so one message never
       moves another's button either. */
    m_messages = new QWidget(this);
    m_messages->setObjectName(QStringLiteral("crMessages"));
    QHBoxLayout *msg = new QHBoxLayout(m_messages);
    msg->setContentsMargins(0, 0, 0, 0);
    msg->setSpacing(6);
    // In a row of its own: BLIND stands at its right end when the header is
    // too narrow for it (placeBlind()).
    m_blindRow = new QHBoxLayout();
    m_blindRow->addWidget(m_messages, 1);
    v->addLayout(m_blindRow);
    m_messages->installEventFilter(this);
    /* More messages than the row holds: the most important in full (a GO
       held or a controller unplugged, then the crash offer, then the rest),
       the others folded here -- listed on hover and on click, with their
       buttons. At the row's left end, one width, so it moves nothing. */
    m_messagesMore = new QToolButton(m_messages);
    m_messagesMore->setObjectName(QStringLiteral("crMessagesMore"));
    m_messagesMore->setFont(hf);
    m_messagesMore->setFocusPolicy(Qt::NoFocus);
    m_messagesMore->setStyleSheet(QStringLiteral("QToolButton#crMessagesMore { color: #d08a1c; "
                                                 "border: 2px solid #d08a1c; border-radius: 6px; padding: 2px 8px; }"));
    m_messagesMore->setText(tr("+%1 More").arg(9));
    m_messagesMore->setFixedWidth(m_messagesMore->sizeHint().width());
    connect(m_messagesMore, &QToolButton::clicked, this, &CueRunner::toggleMorePanel);
    m_messagesMore->hide();
    msg->addWidget(m_messagesMore, 0, Qt::AlignVCenter);
    // Quiet: the row says so, dimly, so it reads as a place, not a gap.
    m_messagesQuiet = new QLabel(tr("No messages"), m_messages);
    m_messagesQuiet->setObjectName(QStringLiteral("crMessagesQuiet"));
    AppUtil::setThemedText(m_messagesQuiet);
    m_messagesQuiet->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_messagesQuiet->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    msg->addWidget(m_messagesQuiet, 1);

    /* The double-GO guard's hold (ShowControl::run(), rule 2), in the
       message row: whose GO was taken and that the second was held,
       in the words the footer, the phone page and the pad say. Gone once
       ShowControl::heldNotice() is. */
    m_goHeld = new CutLabel(this);
    m_goHeld->setObjectName(QStringLiteral("crGoHeld"));
    m_goHeld->setFont(hf);
    m_goHeld->setWordWrap(true);
    m_goHeld->setProperty("helpTopic", QStringLiteral("show-control.md#two-gos-at-once"));
    m_goHeld->setStyleSheet(QStringLiteral("QLabel#crGoHeld { color: #d08a1c; border: 2px solid #d08a1c; "
                                           "border-radius: 6px; padding: 4px 10px; }"));
    m_goHeld->setToolTip(tr("Two GOs a moment apart on one cue list: the first plays, the second is held. "
                            "Behind? Keep pressing GO: the third press and each one after it go through "
                            "(Settings ▸ This Show ▸ Double-GO guard)."));
    m_goHeld->hide();
    msg->addWidget(m_goHeld, 1);
    connect(m_doc->showControl(), &ShowControl::commandHeld, this, &CueRunner::refreshGoHeld);

    /* After a crash (crash-resume-cue): the cue each list was on, offered
       back as standby -- one click LOADs it, nothing plays, the next GO
       goes on. Operate only; the phone and the pad never see it (the
       screen decides). The buttons take no focus: Space stays GO. */
    {
        m_resumeBar = new QFrame(this);
        m_resumeBar->setObjectName(QStringLiteral("crResume"));
        m_resumeBar->setProperty("helpTopic", QStringLiteral("show-control.md#after-a-crash"));
        m_resumeBar->setStyleSheet(QStringLiteral("QFrame#crResume { border: 2px solid #d08a1c; "
                                                  "border-radius: 6px; }"));
        QHBoxLayout *rh = new QHBoxLayout(m_resumeBar);
        rh->setContentsMargins(10, 6, 10, 6);
        m_resumeText = new CutLabel(m_resumeBar);
        m_resumeText->setObjectName(QStringLiteral("crResumeText"));
        m_resumeText->setFont(hf);
        m_resumeText->setWordWrap(true);
        rh->addWidget(m_resumeText, 1);
        m_resumeLoad = new QPushButton(tr("Load as Standby"), m_resumeBar);
        m_resumeLoad->setObjectName(QStringLiteral("crResumeLoad"));
        m_resumeLoad->setFont(big);
        m_resumeLoad->setFocusPolicy(Qt::NoFocus);
        m_resumeLoad->setToolTip(tr("LOAD the cue it was on: it waits on standby, nothing plays and the "
                                    "stage stays as it is. The next GO plays it."));
        connect(m_resumeLoad, &QPushButton::clicked, this, [this]() {
            if (CueResume *r = CueResume::of(m_doc))
                r->accept();
            refresh();
        });
        rh->addWidget(m_resumeLoad);
        m_resumeDismiss = new QPushButton(tr("Dismiss"), m_resumeBar);
        m_resumeDismiss->setObjectName(QStringLiteral("crResumeDismiss"));
        m_resumeDismiss->setFont(big);
        m_resumeDismiss->setFocusPolicy(Qt::NoFocus);
        m_resumeDismiss->setToolTip(tr("Forget it: GO starts from the cue on standby as usual"));
        connect(m_resumeDismiss, &QPushButton::clicked, this, [this]() {
            if (CueResume *r = CueResume::of(m_doc))
                r->dismiss();
            refreshResume();
        });
        rh->addWidget(m_resumeDismiss);
        m_resumeBar->hide();
        msg->addWidget(m_resumeBar, 1);
        connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshResume);
    }

    /* R3: the recovery strip, in the message row (Operate only): what a
       Stop, a Back, Stop All or a Blackout just did, and the way back. Its
       buttons take no focus, so Space stays GO; nothing plays until GO. */
    {
        m_recoverBar = new QFrame(this);
        m_recoverBar->setObjectName(QStringLiteral("crRecover"));
        m_recoverBar->setProperty("helpTopic", QStringLiteral("show-control.md#the-way-back"));
        QHBoxLayout *rh = new QHBoxLayout(m_recoverBar);
        rh->setContentsMargins(10, 4, 10, 4);
        m_recoverText = new CutLabel(m_recoverBar);
        m_recoverText->setObjectName(QStringLiteral("crRecoverText"));
        m_recoverText->setFont(hf);
        rh->addWidget(m_recoverText, 1);
        m_recoverAct = new QPushButton(m_recoverBar);
        m_recoverAct->setObjectName(QStringLiteral("crRecoverAct"));
        m_recoverAct->setFont(big);
        m_recoverAct->setFocusPolicy(Qt::NoFocus);
        connect(m_recoverAct, &QPushButton::clicked, this, [this]() {
            if (m_recovery == RecoverBlackout)
            {
                if (s_blackoutAction != nullptr && s_blackoutAction->isChecked())
                    s_blackoutAction->trigger();
                else if (m_doc->inputOutputMap()->blackout())
                    m_doc->inputOutputMap()->setBlackout(false);
            }
            else if (m_recovery == RecoverStopDesign)
                showStoppedCue();
            else if (!m_recoverCue.isEmpty())
                load(m_recoverCue);
            clearRecovery();
            refresh();
        });
        rh->addWidget(m_recoverAct);
        m_recoverDismiss = new QPushButton(tr("Dismiss"), m_recoverBar);
        m_recoverDismiss->setObjectName(QStringLiteral("crRecoverDismiss"));
        m_recoverDismiss->setFont(big);
        m_recoverDismiss->setFocusPolicy(Qt::NoFocus);
        m_recoverDismiss->setToolTip(tr("Forget it: GO goes on from the cue on standby as usual"));
        connect(m_recoverDismiss, &QPushButton::clicked, this, [this]() { clearRecovery(); });
        rh->addWidget(m_recoverDismiss);
        m_recoverBar->hide();
        msg->addWidget(m_recoverBar, 1);
        connect(m_doc->showControl(), &ShowControl::cueTaken, this,
                [this](ShowControl::Command c, quint32 chaser, int fromStep, int, int step, int) {
                    onCueTaken(int(c), chaser, fromStep, step);
                }, Qt::QueuedConnection);
        connect(m_doc->showControl(), &ShowControl::cueListStopped, this, &CueRunner::onListStopped,
                Qt::QueuedConnection);
        connect(m_doc->inputOutputMap(), &InputOutputMap::blackoutChanged, this, &CueRunner::onBlackoutChanged,
                Qt::QueuedConnection);
        connect(m_doc, &Doc::modeChanged, this, [this]() {
            if (m_doc->mode() != Doc::Operate)
                clearRecovery();
        });
        // Design: stopped until a cue is clicked, shown or run.
        connect(m_doc->showTree(), &ShowTreeController::stopHeldChanged, this, &CueRunner::onStopHeld);
    }

    /* R1: the Run tab at a glance. Two panes over the list, readable from
       across the booth: ON STAGE in the Live fill, the cue in large type and
       its fade; STANDBY outlined in the Standby colour, what GO plays, its
       timing and the stage manager's note. A compact window drops the list
       first, never the panes or GO. */
    QVBoxLayout *onStageLay = nullptr;
    QVBoxLayout *standbyLay = nullptr;
    QHBoxLayout *glanceRow = nullptr;
    {
        QWidget *glance = new QWidget(this);
        glance->setObjectName(QStringLiteral("crGlance"));
        QHBoxLayout *gl = new QHBoxLayout(glance);
        gl->setContentsMargins(0, 0, 0, 0);
        gl->setSpacing(12);
        QFont cap = font();
        cap.setBold(true);
        cap.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
        // The cue's name: large, a size under GO's own word.
        QFont glanceFont = font();
        glanceFont.setPointSizeF(glanceFont.pointSizeF() * 2.0);
        glanceFont.setBold(true);
        auto pane = [&](const char *name, QLabel **caption, QLabel **title) {
            QFrame *f = new QFrame(glance);
            f->setObjectName(QLatin1String(name));
            f->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            QVBoxLayout *l = new QVBoxLayout(f);
            l->setContentsMargins(14, 2, 14, 2);
            l->setSpacing(0);
            *caption = new QLabel(f);
            (*caption)->setObjectName(QLatin1String(name) + QStringLiteral("Caption"));
            (*caption)->setFont(cap);
            l->addWidget(*caption);
            *title = new QLabel(f);
            (*title)->setObjectName(QLatin1String(name) + QStringLiteral("Name"));
            (*title)->setTextFormat(Qt::PlainText);     // a cue's name is its name
            (*title)->setFont(glanceFont);
            (*title)->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            (*title)->setMinimumWidth(1);
            l->addWidget(*title);
            gl->addWidget(f, 1);
            return f;
        };
        m_onStage = pane("crOnStage", &m_onStageCaption, &m_onStageName);
        m_onStage->setToolTip(tr("ON STAGE: the cue the audience sees now, and its fade"));
        onStageLay = static_cast<QVBoxLayout *>(m_onStage->layout());
        m_onStageFade = new QProgressBar(m_onStage);
        m_onStageFade->setObjectName(QStringLiteral("crOnStageFade"));
        m_onStageFade->setRange(0, 100);
        m_onStageFade->setTextVisible(false);
        m_onStageFade->setFixedHeight(8);
        onStageLay->addWidget(m_onStageFade);
        m_standbyPane = pane("crStandby", &m_standbyCaption, &m_standbyName);
        m_standbyPane->setToolTip(tr("STANDBY: what GO plays next, its timing and its note"));
        standbyLay = static_cast<QVBoxLayout *>(m_standbyPane->layout());
        m_standbyInfo = new QLabel(m_standbyPane);
        m_standbyInfo->setObjectName(QStringLiteral("crStandbyInfo"));
        m_standbyInfo->setTextFormat(Qt::PlainText);    // the cue's note with it
        m_standbyInfo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_standbyInfo->setMinimumWidth(1);
        m_standbyInfo->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        {
            // Its fade and note beside the caption: one line less.
            standbyLay->removeWidget(m_standbyCaption);
            QHBoxLayout *capRow = new QHBoxLayout();
            capRow->setContentsMargins(0, 0, 0, 0);
            capRow->addWidget(m_standbyCaption, 0);
            capRow->addWidget(m_standbyInfo, 1);
            standbyLay->insertLayout(0, capRow);
        }
        glanceRow = gl;
        v->addWidget(glance);
        connect(StateColours::instance(), &StateColours::changed, this, &CueRunner::applyGlanceColours);
    }

    makeTree();
    m_tree->setFont(big);
    /* The list, or why there is none, with the group masters (0.4) beside
       it: a fader a group, hidden while the show has none. */
    QHBoxLayout *mid = new QHBoxLayout();
    mid->addWidget(m_tree, 1);
    v->addLayout(mid, 1);

    // Q62: no main cue list (a 4.x show): what that means, and the way on.
    m_empty = new QWidget(this);
    m_empty->setObjectName(QStringLiteral("crEmpty"));
    {
        QVBoxLayout *ev = new QVBoxLayout(m_empty);
        ev->addStretch(1);
        QLabel *why = new QLabel(tr("This show has no cue list yet. Upgrade turns its chasers into one."),
                                 m_empty);
        why->setObjectName(QStringLiteral("crEmptyText"));
        m_emptyText = why;
        why->setFont(big);
        why->setAlignment(Qt::AlignCenter);
        why->setWordWrap(true);
        ev->addWidget(why);
        m_upgrade = new QPushButton(tr("Upgrade This Show…"), m_empty);
        m_upgrade->setObjectName(QStringLiteral("crUpgrade"));
        m_upgrade->setFont(big);
        m_upgrade->setToolTip(tr("File ▸ Upgrade This Show…: the show's cue-list chasers become Show Tree "
                                 "cue lists, checked channel for channel. One undo step."));
        connect(m_upgrade, &QPushButton::clicked, this, []() {
            if (QAction *a = CueRunner::upgradeAction())
                a->trigger();
        });
        ev->addWidget(m_upgrade, 0, Qt::AlignHCenter);
        ev->addStretch(2);
    }
    m_empty->hide();
    mid->addWidget(m_empty, 1);
    mid->addWidget(new GroupMasterStrip(m_doc, this));
    // S: at Student level the stage beside the list.
    m_midRow = mid;
    if (ShowLevel *lv = ShowLevel::instance())
        connect(lv, &ShowLevel::changed, this, &CueRunner::syncStagePane, Qt::UniqueConnection);
    syncStagePane();

    /* The side column, under STOP ALL and Blackout: what the operator watches
       and doesn't press to run a cue -- the hazards and their spotters, the
       crew, the remotes, what is parked. Every hazard and spotter is always on
       it (the owner, 2026-12-23): fitSide(). Nothing in it moves GO, the
       other buttons or the panes over it. */
    {
        m_side = new QScrollArea(this);
        m_side->setObjectName(QStringLiteral("crSide"));
        m_side->setFrameShape(QFrame::NoFrame);
        m_side->setWidgetResizable(true);
        m_side->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_side->setFocusPolicy(Qt::NoFocus);
        QWidget *column = new QWidget();
        column->setObjectName(QStringLiteral("crSideColumn"));
        QVBoxLayout *cl = new QVBoxLayout(column);
        cl->setContentsMargins(0, 0, 0, 0);
        cl->setSpacing(6);
        m_hazards = new HazardPanel(m_doc, HazardPanel::OnRun, column);
        cl->addWidget(m_hazards);
        connect(m_hazards, &HazardPanel::changed, this, [this]() {
            refreshNextHazards();
            fitSide();
        });
        /* "Are you ready?", asked of the crew stations and the spotters at
           once: the ticks are on their own rows. */
        m_crewRows = new StateRows(tr("Crew"), column);
        m_crewRows->setObjectName(QStringLiteral("crCrew"));
        cl->addWidget(m_crewRows);
        m_readyCheck = new ReadyCheckPanel(m_doc, column);
        m_readyCheck->setListShown(false);
        cl->addWidget(m_readyCheck);
        if (ReadyCheck *rc = m_doc->readyCheck())
        {
            connect(rc, &ReadyCheck::changed, this, [this]() { refreshRemotes(); });
            connect(m_crewRows, &StateRows::markClicked, this, [rc](quint32 id, bool in) {
                rc->setByHand(ReadyCheck::Crew, id, in);
            });
        }
        m_remoteRows = new StateRows(QString(), column);
        m_remoteRows->setObjectName(QStringLiteral("crRemotes"));
        cl->addWidget(m_remoteRows);
        if (InputOutputMap *iom = m_doc->inputOutputMap())
        {
            connect(iom, &InputOutputMap::inputDeviceDisconnected, m_side, [this]() { refreshRemotes(); });
            connect(iom, &InputOutputMap::inputDeviceConnected, m_side, [this]() { refreshRemotes(); });
            connect(iom, &InputOutputMap::offlinePatchesChanged, m_side, [this]() { refreshRemotes(); });
            connect(iom, &InputOutputMap::inputPatchChanged, m_side, [this]() { refreshRemotes(); });
            connect(iom, &InputOutputMap::inputSlotChanged, m_side, [this]() { refreshRemotes(); });
        }
        if (CrewCalls *crew = m_doc->crewCalls())
        {
            connect(crew, &CrewCalls::stationsChanged, m_side, [this]() { refreshRemotes(); });
            connect(crew, &CrewCalls::liveChanged, m_side, [this]() { refreshRemotes(); });
        }
        if (ShowWebAccess *web = m_doc->webAccess())
            connect(web, &ShowWebAccess::statusChanged, m_side, [this]() { refreshRemotes(); });
        if (ShowOperate *op = m_doc->operateSettings())
            connect(op, &ShowOperate::settingsChanged, m_side, [this]() { refreshRemotes(); });
        connect(StateColours::instance(), &StateColours::changed, m_side, [this]() { refreshRemotes(); });

        /* Parked (board Q351): held where they are over every cue, edit and
           stop -- named here, so a GO that "does nothing" to one is explained,
           and let go with Unpark. Hidden while nothing is parked. */
        {
            m_parkedBox = new QWidget(column);
            m_parkedBox->setObjectName(QStringLiteral("crParkedBox"));
            QVBoxLayout *pv = new QVBoxLayout(m_parkedBox);
            pv->setContentsMargins(0, 0, 0, 0);
            pv->setSpacing(2);
            QHBoxLayout *ph = new QHBoxLayout();
            ph->setContentsMargins(0, 0, 0, 0);
            QLabel *title = new QLabel(tr("Parked"), m_parkedBox);
            QFont tf = title->font();
            tf.setBold(true);
            title->setFont(tf);
            title->setToolTip(tr("Held where they are over every cue, edit and stop, until unparked "
                                 "(right-click a fixture: Park Here). Saved with the show."));
            ph->addWidget(title, 1);
            m_parked = new QListWidget(m_parkedBox);
            m_parked->setObjectName(QStringLiteral("crParked"));
            m_parked->setSelectionMode(QAbstractItemView::ExtendedSelection);
            m_parked->setFlow(QListView::LeftToRight);
            m_parked->setWrapping(true);
            m_parked->setResizeMode(QListView::Adjust);
            m_parked->setFixedHeight(m_parked->fontMetrics().lineSpacing() * 2 + 14);
            m_parked->setToolTip(tr("Double-click one to unpark it"));
            m_unpark = new QPushButton(tr("Unpark"), m_parkedBox);
            m_unpark->setObjectName(QStringLiteral("crUnpark"));
            m_unpark->setToolTip(tr("Let the cues drive the ones picked again (none picked: all of them)"));
            ph->addWidget(m_unpark);
            pv->addLayout(ph);
            pv->addWidget(m_parked);
            cl->addWidget(m_parkedBox);
            auto unpark = [this](const QList<QListWidgetItem *> &items) {
                QList<quint32> ids;
                for (QListWidgetItem *it : items)
                    ids << it->data(Qt::UserRole).toUInt();
                if (ids.isEmpty())
                    m_doc->programmer()->unparkAllFixtures();
                else
                    m_doc->programmer()->unparkFixtures(ids);
            };
            connect(m_unpark, &QPushButton::clicked, this, [this, unpark]() { unpark(m_parked->selectedItems()); });
            connect(m_parked, &QListWidget::itemDoubleClicked, this, [unpark](QListWidgetItem *it) { unpark({ it }); });
            connect(m_doc->programmer(), &ProgrammerController::parkChanged, this, &CueRunner::refreshParked);
            connect(m_doc, &Doc::fixtureChanged, this, &CueRunner::refreshParked);
        }
        cl->addStretch(1);
        m_side->setWidget(column);
        m_midRow->addWidget(m_side);
        m_side->installEventFilter(this);
    }

    m_now = new QLabel(this);
    m_now->setObjectName(QStringLiteral("crNow"));
    m_now->setFont(hf);
    m_now->setWordWrap(true);
    /* What is on stage in full (its sub-cue, paused, the fade's percent),
       under the pane's name: one line, the rest on hover. */
    m_now->setWordWrap(false);
    m_now->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_now->setMinimumWidth(1);
    m_now->setFont(font());
    m_now->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    {
        // Beside the caption, not a line of its own: the list keeps the height.
        onStageLay->removeWidget(m_onStageCaption);
        QHBoxLayout *capRow = new QHBoxLayout();
        capRow->setContentsMargins(0, 0, 0, 0);
        capRow->addWidget(m_onStageCaption, 0);
        capRow->addWidget(m_now, 1);
        onStageLay->insertLayout(0, capRow);
    }
    /* On the stage pane: where the curtains and lifts are, which no cue's look
       says; on Standby: what GO or Back would move. Each a line of its own,
       there for good in a show with a machine (the list must not jump). */
    {
        auto line = [&](QFrame *pane, QVBoxLayout *in, const char *name) {
            QLabel *l = new QLabel(pane);
            l->setObjectName(QLatin1String(name));
            l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            l->setMinimumWidth(1);
            l->hide();
            in->addWidget(l);
            return l;
        };
        m_machines = line(m_onStage, onStageLay, "crMachines");
        m_moves = line(m_standbyPane, standbyLay, "crMoves");
        // The moves a person was asked for: Done, once each is made.
        m_handDone = new QWidget(m_onStage);
        m_handDone->setObjectName(QStringLiteral("crHandDone"));
        QHBoxLayout *done = new QHBoxLayout(m_handDone);
        done->setContentsMargins(0, 0, 0, 0);
        done->addStretch(1);
        m_handDone->setMinimumHeight(QToolButton().sizeHint().height());
        m_handDone->hide();
        onStageLay->addWidget(m_handDone);
        // Queued: the button pressed is deleted as its row is redrawn.
        connect(m_doc->stageMachines(), &StageMachines::handCallsChanged, m_handDone,
                [this]() { refresh(); }, Qt::QueuedConnection);
        QFont bold = m_moves->font();
        bold.setBold(true);
        m_moves->setFont(bold);
    }
    /* A focus-call cue armed (docs/design/FOCUS_REFINE_DESIGN.md section 7): waiting for
       the controller's Start; this button, or Cmd+Return, does the same. */
    {
        m_focusArmed = new QWidget(this);
        m_focusArmed->setObjectName(QStringLiteral("crFocusArmed"));
        QHBoxLayout *fh = new QHBoxLayout(m_focusArmed);
        fh->setContentsMargins(0, 0, 0, 0);
        m_focusArmedLabel = new CutLabel(m_focusArmed);
        m_focusArmedLabel->setObjectName(QStringLiteral("crFocusArmedText"));
        m_focusArmedLabel->setFont(hf);
        m_focusArmedLabel->setStyleSheet(QStringLiteral("color: #d08a1c;"));
        m_focusStart = new QToolButton(m_focusArmed);
        m_focusStart->setObjectName(QStringLiteral("crFocusStart"));
        m_focusStart->setText(tr("Start Venue Focus"));
        m_focusStart->setToolTip(tr("Begin venue focus (Start on the controller, or \u2318\u21a9; "
                                    "the controller in the Run role: LT + Menu, armed on a controller that runs cues)"));
        connect(m_focusStart, &QToolButton::clicked, this, [this]() {
            m_doc->programmer()->focusCallCue()->start();
        });
        // Start first: the row's left end, where no other message moves it.
        fh->addWidget(m_focusStart);
        fh->addWidget(m_focusArmedLabel, 1);
        msg->insertWidget(msg->indexOf(m_messagesMore) + 1, m_focusArmed, 1);
        connect(m_doc->programmer()->focusCallCue(), &FocusCallCue::stateChanged,
                this, &CueRunner::refreshFocusArmed);
        // Done, the list waits on the cue; the words follow the pad's role.
        connect(m_doc->programmer()->focusCallCue(), &FocusCallCue::doneChanged,
                this, &CueRunner::refreshFocusArmed);
        // Refused: why, here, not only by voice. A call added gives it something to begin.
        connect(m_doc->programmer()->focusCallCue(), &FocusCallCue::refusalChanged,
                this, &CueRunner::refreshFocusArmed);
        connect(m_doc->programmer()->focusCalls(), &FocusCalls::changed,
                this, &CueRunner::refreshFocusArmed);
        connect(m_doc->programmer()->padRun(), &PadRun::enabledChanged,
                this, &CueRunner::refreshFocusArmed);
        /* An arm made or dropped, a job changed, a pad plugged in or out:
           how a pad starts it changes (PadRun::focusStart()). */
        connect(m_doc->programmer()->padRun(), &PadRun::stateChanged,
                this, &CueRunner::refreshFocusArmed);
        connect(m_doc->programmer()->controllerJobs(), &ControllerJobs::jobsChanged,
                this, [this]() { refreshFocusArmed(); });
        connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged,
                this, &CueRunner::refreshFocusArmed);
        refreshFocusArmed();
    }
    m_hitsNow = new QLabel(this);
    m_hitsNow->setObjectName(QStringLiteral("crHitsNow"));
    m_hitsNow->setWordWrap(true);
    m_hitsNow->setToolTip(tr("VC buttons whose hit for this moment fires instead of a wider one"));
    m_hitsNow->hide();
    v->addWidget(m_hitsNow);
    connect(m_doc->showTree(), &ShowTreeController::hitArmingChanged, this, &CueRunner::refreshHitsNow);
    connect(m_doc->showTree(), &ShowTreeController::changed, this, &CueRunner::refreshHitsNow);
    m_next = new CueRunnerLabel(this);      // one too long ends in "…", whole on hover
    m_next->setObjectName(QStringLiteral("crNext"));
    m_next->setFont(font());
    m_next->setWordWrap(false);
    m_next->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_next->setMinimumWidth(1);
    m_next->setToolTip(tr("What GO plays, and what changes on stage: only the attributes that differ from "
                          "now, from the tracking"));
    // The channel-level detail: a small second line, under the timing and note.
    standbyLay->addWidget(m_next);
    /* What it does with the hazards, and whom it still waits for: a line
       of its own in a show that has one, there whatever the next cue is. */
    m_nextHazards = new QLabel(this);
    m_nextHazards->setObjectName(QStringLiteral("crNextHazards"));
    m_nextHazards->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_nextHazards->setMinimumWidth(1);
    m_nextHazards->installEventFilter(this);    // elided at its width
    m_nextHazards->hide();
    standbyLay->addWidget(m_nextHazards);
    m_subNext = new QLabel(this);
    m_subNext->setObjectName(QStringLiteral("crSubNext"));
    m_subNext->setFont(big);
    m_subNext->setWordWrap(true);
    v->addWidget(m_subNext);
    /* Under what GO plays, the pad's hit buttons (armed, RT held) with the
       hit each one plays -- PadRun's words, as the footer's Pad chip and the
       phone page say it. Nothing while no button has a hit (UX-23). */
    m_padHit = new CutLabel(this);
    m_padHit->setObjectName(QStringLiteral("crPadHit"));
    m_padHit->setFont(hf);
    m_padHit->hide();
    msg->insertWidget(msg->indexOf(m_resumeBar), m_padHit, 0, Qt::AlignLeft | Qt::AlignVCenter);
    connect(m_doc->programmer()->padRun(), &PadRun::hitChanged, this, &CueRunner::refreshPadHit);
    connect(m_doc->programmer()->padRun(), &PadRun::hitChanged, this, &CueRunner::refreshHitStrip);
    connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged, this, &CueRunner::refreshPadHit);
    refreshPadHit();
    m_tcNext = new QLabel(this);
    m_tcNext->setObjectName(QStringLiteral("crTimecodeNext"));
    m_tcNext->setFont(big);
    m_tcNext->hide();
    v->addWidget(m_tcNext);

    /* Teaching show: what each GO, Back and hit just did, in crew words
       (GoLog). Not there at all in any other show. */
    {
        QPlainTextEdit *log = new QPlainTextEdit(this);
        log->setObjectName(QStringLiteral("crGoLog"));
        log->setReadOnly(true);
        log->setMaximumBlockCount(GoLog::kMaxLines);
        log->setFixedHeight(log->fontMetrics().lineSpacing() * 5 + 12);
        log->setPlaceholderText(tr("What just happened: every GO, Back and hit is written here."));
        log->setToolTip(tr("Teaching show: the last GO, Back or hit, and what it changed on stage."));
        log->setPlainText(m_doc->goLog()->lines().join(QLatin1Char('\n')));
        log->setVisible(m_doc->goLog()->active());
        connect(m_doc->goLog(), &GoLog::added, log, [log](const QString &line) {
            log->appendPlainText(line);
        });
        connect(m_doc->goLog(), &GoLog::cleared, log, &QPlainTextEdit::clear);
        connect(m_doc->teachingSettings(), &TeachingSettings::teachingChanged, log, [this, log]() {
            log->setVisible(m_doc->goLog()->active());
        });
        v->addWidget(log);
    }

    /* The row's one height, the tallest of: a line of its words (a GO
       held, venue focus) in their frame, the crash offer's buttons, or two
       lines of the notice line, which moves in here while the Run tab
       shows (App::keepViewNoticeRoom()). Its words are one line each: one
       cut short says the rest on hover. */
    m_messages->setFixedHeight(qMax(qMax(QFontMetrics(hf).lineSpacing() + 16,
                                         m_resumeLoad->sizeHint().height() + 16),
                                    2 * QFontMetrics(font()).lineSpacing() + 10));
    /* One line each, asking its whole width (fitMessages() cuts only the
       most urgent, where it alone is too long); never what widens the Run
       tab. */
    for (QLabel *l : { m_goHeld, m_resumeText, m_recoverText, m_focusArmedLabel, m_padHit })
    {
        l->setWordWrap(false);
        l->setMinimumWidth(1);
        l->setProperty("layoutSanityElides", true);
    }
    scheduleFitMessages();

    makeButtons();
    /* Green only when GO has something to play (Q62); flat, so its word
       reads at 5:1 (the gradient's was 3:1). Disabled it says why. */
    applyGlanceColours();
    m_go->setFont(huge);
    m_go->setMinimumHeight(96);
    m_subGo->setFont(big);
    m_subGo->setMinimumHeight(96);
    for (QToolButton *b : { m_subBack, m_back, m_pause, m_stop })
    {
        b->setFont(big);
        b->setMinimumHeight(96);
    }
    // "Space" under GO's word: the key that is GO.
    m_goKey = makeKeyLabel(m_go, QStringLiteral("crGoKey"));
    m_goKey->setText(tr("Space"));
    // The game controller's keys the same way, under the buttons it has a key for.
    addPadKey(m_back, PadRun::Back, QStringLiteral("crBackKey"));
    addPadKey(m_subGo, PadRun::SubGo, QStringLiteral("crSubGoKey"));
    addPadKey(m_subBack, PadRun::SubBack, QStringLiteral("crSubBackKey"));
    /* In order of risk (R1): Back and Pause, a gap, GO, a gap, Sub GO and
       Sub Back (only while the list has sub-cues; their room kept so
       nothing moves), and Stop List alone at the far right. */
    QHBoxLayout *bar = new QHBoxLayout();
    bar->addWidget(makeLoadBox(big), 0);
    bar->addWidget(m_back, 2);
    bar->addWidget(m_pause, 2);
    bar->addSpacing(12);
    bar->addWidget(m_go, 8);
    bar->addSpacing(12);
    bar->addWidget(m_subGo, 2);
    bar->addWidget(m_subBack, 2);
    bar->addStretch(1);
    bar->addWidget(m_stop, 3);
    m_stop->setText(tr("Stop List"));
    v->addLayout(bar, 0);

    /* Its own STOP ALL and Blackout, 44 px and away from GO (the top bar's
       are 20 px icons), beside the glance panes so they cost the list no
       height. They trigger the window's own actions. */
    {
        QWidget *strip = new QWidget(this);
        strip->setObjectName(QStringLiteral("crSafety"));
        m_safety = strip;
        QHBoxLayout *sl = new QHBoxLayout(strip);
        sl->setContentsMargins(0, 0, 0, 0);
        sl->setSpacing(8);
        m_stopAllBtn = new QToolButton(strip);
        m_stopAllBtn->setObjectName(QStringLiteral("crStopAll"));
        m_stopAllBtn->setText(tr("STOP ALL"));
        m_stopAllBtn->setToolTip(tr("Stop everything now: every cue list, function and hit (%1)")
                                     .arg(App::stopAllShortcut().toString(QKeySequence::NativeText)));
        m_stopAllBtn->setAccessibleName(tr("Stop All"));
        m_blackoutBtn = new QToolButton(strip);
        m_blackoutBtn->setObjectName(QStringLiteral("crBlackout"));
        m_blackoutBtn->setText(tr("Blackout"));
        m_blackoutBtn->setCheckable(true);
        m_blackoutBtn->setToolTip(tr("Every light to zero, the cues still running underneath; again to let go"));
        for (QToolButton *b : { m_stopAllBtn, m_blackoutBtn })
        {
            b->setFocusPolicy(Qt::NoFocus);
            QFont bf = big;
            // Room for the controller's keys under STOP ALL's word, there or not.
            b->setMinimumHeight(qMax(44, QFontMetrics(bf).height() + 2 * QFontMetrics(font()).height() + 2));
            bf.setBold(b == m_stopAllBtn);
            b->setFont(bf);
            b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
            sl->addWidget(b);
        }
        connect(m_stopAllBtn, &QToolButton::clicked, this, [this]() {
            if (s_stopAllAction != nullptr)
                s_stopAllAction->trigger();
            else
                runTabCommand(m_doc, ShowControl::AllOff);
        });
        connect(m_blackoutBtn, &QToolButton::clicked, this, [this](bool) {
            if (s_blackoutAction != nullptr)
                s_blackoutAction->trigger();
            else
                m_doc->inputOutputMap()->setBlackout(!m_doc->inputOutputMap()->blackout());
            m_blackoutBtn->setChecked(m_doc->inputOutputMap()->blackout());
        });
        connect(m_doc->inputOutputMap(), &InputOutputMap::blackoutChanged, m_blackoutBtn,
                &QToolButton::setChecked, Qt::QueuedConnection);
        m_blackoutBtn->setChecked(m_doc->inputOutputMap()->blackout());
        addPadKey(m_stopAllBtn, PadRun::EmergencyStop, QStringLiteral("crStopAllKey"));
        if (glanceRow != nullptr)
            glanceRow->addWidget(strip, 0);
        else
            v->addWidget(strip);
    }
    refreshPadKeys();
    applyGlanceColours();
    refreshParked();
    refreshRemotes();
    refreshHazards();

    /* The hits armed now, under GO (feat/052-run-hits). */
    m_hitScroll = new QScrollArea(this);
    m_hitScroll->setObjectName(QStringLiteral("crHitScroll"));
    m_hitScroll->setFrameShape(QFrame::NoFrame);
    m_hitScroll->setWidgetResizable(true);
    m_hitScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_hitScroll->setFocusPolicy(Qt::NoFocus);
    m_hitScroll->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    m_hitStrip = new QWidget();
    m_hitStrip->setObjectName(QStringLiteral("crHitStrip"));
    new FlowLayout(m_hitStrip, 0, 6, 6);
    m_hitScroll->setWidget(m_hitStrip);
    m_hitScroll->hide();
    v->addWidget(m_hitScroll, 0);
    connect(m_doc->showTree(), &ShowTreeController::hitArmingChanged, this, &CueRunner::refreshHitStrip,
            Qt::UniqueConnection);
    connect(m_doc->showTree(), &ShowTreeController::changed, this, &CueRunner::refreshHitStrip,
            Qt::UniqueConnection);
    connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshHitStrip, Qt::UniqueConnection);
    refreshHitStrip();

    /* Keyboard GO, as QLab's: Space. In Operate anywhere in the window
       while the Run tab shows (a click on the Grand Master no longer leaves
       Space doing nothing); a text field keeps its own spaces (it takes the
       key first). In Design only with the focus in the Run tab. */
    m_spaceGo = new QShortcut(QKeySequence(Qt::Key_Space), this, nullptr, nullptr,
                              Qt::WidgetWithChildrenShortcut);
    // One press, one GO: a key held down never repeats it (a held Space
    // went through the next cue once the double-GO guard let it).
    m_spaceGo->setAutoRepeat(false);
    connect(m_spaceGo, &QShortcut::activated, this, &CueRunner::go);
    connect(m_doc, &Doc::modeChanged, this, &CueRunner::refreshSpaceGo, Qt::UniqueConnection);
    refreshSpaceGo();
}

/* The VC sizes: the info area over the buttons, a handle between them
   and one between GO and Sub GO. The info takes the room; layoutPanel()
   sizes the rest. */
void CueRunner::buildPanelLayout()
{
    const bool compact = m_size == Compact;
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(4, 3, 4, 4);
    v->setSpacing(0);

    // The info area.
    m_info = new QWidget(this);
    m_info->setObjectName(QStringLiteral("crInfo"));
    QVBoxLayout *iv = new QVBoxLayout(m_info);
    iv->setContentsMargins(2, 0, 2, 3);
    iv->setSpacing(1);

    QHBoxLayout *head = new QHBoxLayout();
    head->setSpacing(4);
    m_header = new CueRunnerLabel(m_info);
    m_header->setObjectName(QStringLiteral("crHeader"));
    head->addWidget(m_header, 1);
    if (!compact)
    {
        makeFollowBox();
        m_followBox->setParent(m_info);
        m_followBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_followBox->setMinimumContentsLength(8);
        head->addWidget(m_followBox);
    }
    m_timecode = new QLabel(m_info);
    m_timecode->setObjectName(QStringLiteral("crTimecode"));
    m_timecode->setToolTip(tr("The timecode the current production follows (its source, else the show's)"));
    m_timecode->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); padding: 0px 4px; "
                                             "border-radius: 3px; }"));
    head->addWidget(m_timecode, 0, Qt::AlignVCenter);
    m_mode = new QLabel(m_info);
    m_mode->setObjectName(QStringLiteral("crMode"));
    m_mode->installEventFilter(this);       // a click is the mode button's
    // Before the timecode and the mode: coming and going, it moves neither.
    m_blind = new QLabel(m_info);
    m_blind->setObjectName(QStringLiteral("crBlind"));
    m_blind->installEventFilter(this);
    m_blind->hide();
    head->insertWidget(head->indexOf(m_timecode), m_blind, 0, Qt::AlignVCenter);
    head->addWidget(m_mode, 0, Qt::AlignVCenter);
    iv->addLayout(head);

    if (!compact)
    {
        makeTree();
        m_tree->setParent(m_info);
        iv->addWidget(m_tree, 1);
    }

    m_now = new CueRunnerLabel(m_info);
    m_now->setObjectName(QStringLiteral("crNow"));
    iv->addWidget(m_now);
    m_fade = new QProgressBar(m_info);
    m_fade->setObjectName(QStringLiteral("crFade"));
    m_fade->setRange(0, 100);
    m_fade->setTextVisible(false);
    m_fade->setFixedHeight(3);
    m_fade->setToolTip(tr("The fade of what plays"));
    m_fade->hide();
    iv->addWidget(m_fade);
    m_next = new CueRunnerLabel(m_info);
    m_next->setObjectName(QStringLiteral("crNext"));
    m_next->setToolTip(tr("What GO plays, and what changes on stage: only the attributes that differ from "
                          "now, from the tracking"));
    iv->addWidget(m_next);
    m_subNext = new CueRunnerLabel(m_info);
    m_subNext->setObjectName(QStringLiteral("crSubNext"));
    iv->addWidget(m_subNext);
    m_tcNext = new QLabel(m_info);
    m_tcNext->setObjectName(QStringLiteral("crTimecodeNext"));
    m_tcNext->hide();
    iv->addWidget(m_tcNext);
    if (compact)
    {
        QPalette dim = m_info->palette();
        dim.setColor(QPalette::WindowText, AppUtil::quietTextColor(dim));
        for (int i = 0; i < kMaxUpcoming; ++i)
        {
            QLabel *l = new CueRunnerLabel(m_info);
            l->setObjectName(QStringLiteral("crUpcoming%1").arg(i));
            l->setPalette(dim);
            l->hide();
            iv->addWidget(l);
            m_upcoming << l;
        }
        iv->addStretch(1);
    }
    v->addWidget(m_info, 1);

    m_infoHandle = new CueRunnerHandle(Qt::Vertical, this);
    m_infoHandle->setObjectName(QStringLiteral("crInfoHandle"));
    m_infoHandle->setToolTip(tr("Drag: the buttons' height (Design mode)"));
    m_infoHandle->pressed = [this]() { m_dragFrom = m_go->height(); };
    m_infoHandle->dragged = [this](int dy) {
        setButtonHeight(m_dragFrom - dy);
        emit layoutEdited();
    };
    v->addWidget(m_infoHandle);

    // The buttons: GO | Sub GO, the secondary ones under them.
    makeButtons();
    m_buttons = new QWidget(this);
    m_buttons->setObjectName(QStringLiteral("crButtons"));
    QVBoxLayout *bv = new QVBoxLayout(m_buttons);
    bv->setContentsMargins(0, 0, 0, 0);
    bv->setSpacing(3);
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(0);
    m_go->setParent(m_buttons);
    m_subGo->setParent(m_buttons);
    m_goHandle = new CueRunnerHandle(Qt::Horizontal, m_buttons);
    m_goHandle->setObjectName(QStringLiteral("crGoHandle"));
    m_goHandle->setToolTip(tr("Drag: how much of the row GO takes (Design mode)"));
    m_goHandle->pressed = [this]() { m_dragFrom = m_goShare; };
    m_goHandle->dragged = [this](int dx) {
        const int w = qMax(1, m_go->width() + m_subGo->width());
        setGoShare(m_dragFrom + qRound(100.0 * dx / w));
        emit layoutEdited();
    };
    row->addWidget(m_go, m_goShare);
    row->addWidget(m_goHandle);
    row->addWidget(m_subGo, 100 - m_goShare);
    bv->addLayout(row, 1);

    m_secondary = new QWidget(m_buttons);
    m_secondary->setObjectName(QStringLiteral("crSecondary"));
    QHBoxLayout *sec = new QHBoxLayout(m_secondary);
    sec->setContentsMargins(0, 0, 0, 0);
    sec->setSpacing(3);
    QList<QToolButton *> tiny { m_back, m_stop };
    if (!compact)
        tiny = { m_back, m_subBack, m_pause, m_stop };
    for (QToolButton *b : { m_subBack, m_back, m_pause, m_stop })
    {
        b->setParent(m_secondary);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setVisible(tiny.contains(b));
        if (tiny.contains(b))
            sec->addWidget(b);
    }
    bv->addWidget(m_secondary);
    v->addWidget(m_buttons, 0);

    setMinimumSize(compact ? QSize(160, 96) : QSize(220, 160));
    applyVisibility();
    applyInteractive();
}

void CueRunner::layoutPanel()
{
    if (m_info == nullptr || m_go == nullptr)
        return;
    const bool compact = m_size == Compact;
    const QMargins mg = layout()->contentsMargins();
    const int avail = height() - mg.top() - mg.bottom();
    const int handle = m_handlesLocked ? 0 : CueRunnerHandle::kThickness;
    const int base = pixelSize(font());
    QVBoxLayout *iv = static_cast<QVBoxLayout *>(m_info->layout());
    const int infoMargins = iv->contentsMargins().top() + iv->contentsMargins().bottom();

    // Header and chips: small, always.
    setPixelSize(m_header, base, true);
    const int chip = qMax(9, int(base * 0.8));
    setPixelSize(m_timecode, chip, false);
    setPixelSize(m_mode, chip, true);
    setPixelSize(m_blind, chip, true);
    const int headH = qMax(m_header->sizeHint().height(), m_mode->sizeHint().height());

    // What the info needs at the least: the header, the cue on now, NEXT
    // (list: and some of the list).
    QFont nowMin = font();
    nowMin.setPixelSize(base + 2);
    nowMin.setBold(true);
    const int infoMin = compact ? infoMargins + headH + QFontMetrics(nowMin).lineSpacing()
                                  + QFontMetrics(font()).lineSpacing() + 2 * iv->spacing()
                                : 90;

    // The buttons: the height set for them, less only when there's no room
    // (first the secondary row goes, then GO shrinks to its least).
    const int secondaryH = m_secondary->sizeHint().height() + m_buttons->layout()->spacing();
    int goRow = qBound(int(kMinButtonHeight), m_buttonHeight, int(kMaxButtonHeight));
    bool secondary = m_showSecondary;
    if (secondary && avail - handle - infoMin - secondaryH < kMinButtonHeight)
        secondary = false;
    m_secondary->setVisible(secondary);
    const int secondarySpace = secondary ? secondaryH : 0;
    goRow = qMin(goRow, qMax(24, avail - handle - secondarySpace - infoMin));
    m_buttons->setFixedHeight(goRow + secondarySpace);
    QHBoxLayout *row = static_cast<QHBoxLayout *>(m_buttons->layout()->itemAt(0)->layout());
    row->setStretch(0, m_showSubGo ? m_goShare : 1);
    row->setStretch(2, m_showSubGo ? 100 - m_goShare : 0);
    setPixelSize(m_go, qBound(12, int(goRow * 0.34), 34), true);
    setPixelSize(m_subGo, qBound(11, int(goRow * 0.24), 24), true);

    CueRunnerLabel *next = static_cast<CueRunnerLabel *>(m_next);
    if (!compact)
    {
        setPixelSize(m_now, base + 1, true);
        setPixelSize(m_next, base, false);
        setPixelSize(m_subNext, base, false);
        next->setMaxLines(1);
        return;
    }

    // The info: fonts to its height, NEXT on up to three lines, then as many
    // upcoming cues as fit.
    const int infoH = avail - handle - goRow - secondarySpace;
    const int nowPx = qBound(base + 2, int(infoH * 0.2), qMin(44, qMax(base + 2, width() / 14)));
    const int nextPx = qBound(base, int(nowPx * 0.55), 22);
    setPixelSize(m_now, nowPx, true);
    setPixelSize(m_next, nextPx, false);
    setPixelSize(m_subNext, nextPx, false);
    for (QLabel *l : m_upcoming)
        setPixelSize(l, qMax(base - 1, nextPx - 2), false);

    int used = infoMargins + headH + iv->spacing() + m_now->sizeHint().height();
    if (m_fade->isVisibleTo(this))
        used += iv->spacing() + m_fade->height();
    if (m_subNext->isVisibleTo(this))
        used += iv->spacing() + m_subNext->sizeHint().height();
    const int nextLine = QFontMetrics(m_next->font()).lineSpacing();
    const int textWidth = m_info->width() - iv->contentsMargins().left() - iv->contentsMargins().right();
    const int room = qMax(1, (infoH - used - iv->spacing()) / nextLine);
    next->setMaxLines(qMin(qMin(3, room), next->linesAt(textWidth, 3)));
    used += iv->spacing() + next->maxLines() * nextLine;

    const int line = m_upcoming.first()->sizeHint().height() + iv->spacing();
    const int fit = qMax(0, (infoH - used) / line);
    const int shown = qMin(qMin(m_upcomingCount, int(m_upcomingTexts.count())), fit);
    for (int i = 0; i < m_upcoming.count(); ++i)
    {
        QLabel *l = m_upcoming.at(i);
        if (i < shown && l->text() != m_upcomingTexts.at(i))
            l->setText(m_upcomingTexts.at(i));
        l->setVisible(i < shown);
    }
}

void CueRunner::applyVisibility()
{
    if (m_info == nullptr)
        return;
    m_subGo->setVisible(m_showSubGo);
    m_goHandle->setVisible(m_showSubGo && !m_handlesLocked);
    m_infoHandle->setVisible(!m_handlesLocked);
    m_goHandle->setEnabled(!m_handlesLocked);
    m_infoHandle->setEnabled(!m_handlesLocked);
    m_secondary->setVisible(m_showSecondary);
    layoutPanel();
}

void CueRunner::applyInteractive()
{
    for (QWidget *w : { static_cast<QWidget *>(m_go), static_cast<QWidget *>(m_subGo),
                        static_cast<QWidget *>(m_subBack), static_cast<QWidget *>(m_back),
                        static_cast<QWidget *>(m_pause), static_cast<QWidget *>(m_stop),
                        static_cast<QWidget *>(m_tree), static_cast<QWidget *>(m_followBox) })
        if (w != nullptr)
            w->setAttribute(Qt::WA_TransparentForMouseEvents, !m_interactive);
}

void CueRunner::setUpcomingCount(int count)
{
    m_upcomingCount = qBound(0, count, int(kMaxUpcoming));
    refresh();
    layoutPanel();
}

void CueRunner::setShowTimecode(bool show)
{
    m_showTimecode = show;
    refresh();
}

void CueRunner::setShowSecondary(bool show)
{
    m_showSecondary = show;
    applyVisibility();
}

void CueRunner::setShowSubGo(bool show)
{
    m_showSubGo = show;
    applyVisibility();
}

void CueRunner::setButtonHeight(int px)
{
    m_buttonHeight = qBound(int(kMinButtonHeight), px, int(kMaxButtonHeight));
    layoutPanel();
}

void CueRunner::setGoShare(int percent)
{
    m_goShare = qBound(int(kMinGoShare), percent, int(kMaxGoShare));
    layoutPanel();
}

void CueRunner::setHandlesLocked(bool locked)
{
    m_handlesLocked = locked;
    applyVisibility();
}

void CueRunner::setControlsInteractive(bool interactive)
{
    m_interactive = interactive;
    applyInteractive();
}

QWidget *CueRunner::infoHandle() const
{
    return m_infoHandle;
}

QWidget *CueRunner::goHandle() const
{
    return m_goHandle;
}

QStringList CueRunner::upcomingTexts() const
{
    QStringList out;
    for (QLabel *l : m_upcoming)
        if (l->isVisibleTo(this))
            out << l->text();
    return out;
}

void CueRunner::resizeEvent(QResizeEvent *ev)
{
    QWidget::resizeEvent(ev);
    if (m_padFrame != nullptr)
    {
        m_padFrame->setGeometry(rect());
        if (m_padFrame->colour().isValid())
            m_padFrame->raise();
    }
    if (m_ready != nullptr)
        m_ready->updateGeometry();      // its share of the new width
    layoutPanel();
    syncStagePane();
    fitSide();
    fitHitStrip();
    if (m_blind != nullptr && !m_blind->isHidden())
        placeBlind();
    if (!m_morePanel.isNull() && m_morePanel->isVisible())
        fillMorePanel();
}

void CueRunner::setRunnerSize(Size size)
{
    if (size == m_size)
        return;
    m_size = size;
    releaseGuests();
    /* Every widget member lives under these children: each is let go of
       before the first is deleted. A child on its way out still sends events
       to eventFilter() (its own children go, a scroll area hides) and
       signals to the refresh slots, which read these members. */
    const QList<QWidget *> old = findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
    for (QShortcut *s : findChildren<QShortcut *>(QString(), Qt::FindDirectChildrenOnly))
        delete s;
    m_header = nullptr;
    // The side column is in the full layout only: its parts went with it.
    m_side = nullptr;
    m_safety = nullptr;
    m_hazards = nullptr;
    m_nextHazards = nullptr;
    m_crewRows = nullptr;
    m_remoteRows = nullptr;
    m_readyCheck = nullptr;
    m_parkedBox = nullptr;
    m_followBox = nullptr;
    m_timecode = nullptr;
    m_mode = nullptr;
    m_blind = nullptr;
    m_head = nullptr;
    m_blindRow = nullptr;
    m_tree = nullptr;
    m_now = nullptr;
    m_machines = nullptr;
    m_moves = nullptr;
    m_handDone = nullptr;
    m_handCalls.clear();
    m_handWords.clear();
    m_next = nullptr;
    m_subNext = nullptr;
    m_tcNext = nullptr;
    m_go = nullptr;
    m_subGo = nullptr;
    m_subBack = nullptr;
    m_back = nullptr;
    m_pause = nullptr;
    m_stop = nullptr;
    m_empty = nullptr;
    m_upgrade = nullptr;
    m_emptyText = nullptr;
    m_info = nullptr;
    m_buttons = nullptr;
    m_secondary = nullptr;
    m_fade = nullptr;
    m_infoHandle = nullptr;
    m_goHandle = nullptr;
    m_focusCallsBtn = nullptr;
    m_padRunBtn = nullptr;
    m_padFrame = nullptr;
    m_focusArmed = nullptr;
    m_focusArmedLabel = nullptr;
    m_messages = nullptr;
    m_messagesMore = nullptr;
    m_messagesQuiet = nullptr;
    m_hitsNow = nullptr;
    m_hitScroll = nullptr;
    m_hitStrip = nullptr;
    m_hitStripKey.clear();
    m_padHit = nullptr;
    m_goHeld = nullptr;
    m_focusStart = nullptr;
    m_resumeBar = nullptr;
    m_resumeText = nullptr;
    m_resumeLoad = nullptr;
    // R1 / R3: the glance row, the safety strip and the recovery bar.
    m_onStage = nullptr;
    m_onStageCaption = nullptr;
    m_onStageName = nullptr;
    m_onStageFade = nullptr;
    m_standbyPane = nullptr;
    m_standbyCaption = nullptr;
    m_standbyName = nullptr;
    m_standbyInfo = nullptr;
    m_goKey = nullptr;
    m_padKeys.clear();
    m_ready = nullptr;
    m_stopAllBtn = nullptr;
    m_blackoutBtn = nullptr;
    m_recoverBar = nullptr;
    m_recoverText = nullptr;
    m_recoverAct = nullptr;
    m_recoverDismiss = nullptr;
    m_spaceGo = nullptr;
    m_midRow = nullptr;
    m_stagePane = nullptr;
    m_stageBtn = nullptr;
    m_loadCue = nullptr;
    m_loadBtn = nullptr;
    m_phoneGoBtn = nullptr;
    m_resumeDismiss = nullptr;
    m_rehearseBtn = nullptr;
    m_keepTimingBtn = nullptr;
    m_editLiveBtn = nullptr;
    m_parked = nullptr;
    m_unpark = nullptr;
    m_upcoming.clear();
    qDeleteAll(old);
    delete layout();
    setMinimumSize(0, 0);
    buildLayout();
    m_treeDirty = true;
    refresh();
    layoutPanel();
}

void CueRunner::setFollow(quint32 listId)
{
    if (listId == m_follow)
        return;
    m_follow = listId;
    // The Run tab's list arms its computer keys in Design (the Control Map).
    if (m_size == Full)
        m_doc->controlMap()->setRunTabList(listId);
    m_treeDirty = true;
    fillFollowBox();
    refresh();
    emit followChanged();
}

void CueRunner::fillFollowBox()
{
    if (m_followBox == nullptr)
        return;
    ShowTreeController *st = m_doc->showTree();
    const Production *cur = st->production(st->currentProduction());
    QList<QPair<QString, quint32>> items;
    items << qMakePair(cur == nullptr ? tr("The main cue list") : tr("Current production (%1)").arg(cur->name),
                       invalidId());
    for (const Production &p : st->productions())
        for (quint32 lid : st->playableLists(p.id))
            items << qMakePair(QStringLiteral("%1 · %2").arg(p.name, st->cueList(lid)->name), lid);
    // Called on every tree change: rebuilt only when the lists differ, so an
    // open drop-down isn't pulled from under the mouse.
    bool same = m_followBox->count() == items.count();
    for (int i = 0; same && i < items.count(); ++i)
        same = m_followBox->itemText(i) == items.at(i).first
               && m_followBox->itemData(i).toUInt() == items.at(i).second;
    if (!same)
    {
        QSignalBlocker block(m_followBox);
        m_followBox->clear();
        for (const auto &item : items)
            m_followBox->addItem(item.first, item.second);
    }
    {
        QSignalBlocker block(m_followBox);
        m_followBox->setCurrentIndex(qMax(0, m_followBox->findData(m_follow)));
    }
    // One list to play and it is the one played: nothing to choose (Q75).
    m_followBox->setHidden(m_followBox->count() <= 2 && m_follow == invalidId());
}

Chaser *CueRunner::chaser() const
{
    return chaserOf(m_doc, m_follow);
}

quint32 CueRunner::listId() const
{
    const Chaser *ch = chaser();
    quint32 lid = invalidId();
    if (ch != nullptr)
        m_doc->showTree()->productionOfChaser(ch->id(), &lid);
    return lid;
}

bool CueRunner::execute(ShowControl::Command command, const QString &cue)
{
    Chaser *ch = chaser();
    if (ch == nullptr)
        return false;
    ShowControl::Request r;
    r.command = command;
    r.cue = cue;
    r.chaser = ch->id();
    // The Run tab speaks for the console (a notice, the Operate offer); a
    // VC Cue Runner is the VC's: the previews hold, quietly.
    const bool ok = runCommand(m_doc, r, m_size == Full ? ShowControl::RouteRunTab
                                                        : ShowControl::RouteVcRunner);
    refresh();
    return ok;
}

void CueRunner::refreshFocusCalls()
{
    if (m_focusCallsBtn == nullptr)
        return;
    m_focusCallsBtn->setVisible(ShowFeatures::isOn(ShowFeatures::FocusCalls));   // Q293
    FocusMenu::setAvailable(m_focusCallsBtn, FocusMenu::venueFocusBlocked(m_doc),
                            tr("Pre-show: focus the rig for this venue, call by call, on the controller "
                               "(Design mode)"));
}

void CueRunner::refreshEditLive()
{
    if (m_editLiveBtn == nullptr)
        return;
    EditLive *el = m_doc->controlMap()->editLive();
    const bool on = el != nullptr && el->isOn();
    {
        const QSignalBlocker block(m_editLiveBtn);
        m_editLiveBtn->setChecked(on);
    }
    // Operate only (as the footer's chip): the Design header keeps its room.
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    m_editLiveBtn->setVisible(on || (m_doc->mode() == Doc::Operate && pages != nullptr
                                     && !pages->universes().isEmpty()));
    const QString key = EditLiveChip::levelKey();
    const bool levelOk = ShowLevel::shown(key);
    m_editLiveBtn->setEnabled(true);
    if (on)
        AppUtil::setThemedSheet(m_editLiveBtn, QStringLiteral("QToolButton { color: #ffffff; background: #c62828; "
                                                              "font-weight: bold; }"));
    else if (!levelOk)
        AppUtil::setThemedText(m_editLiveBtn);
    else
        AppUtil::setThemedSheet(m_editLiveBtn, QString());
    // Below its level: greyed, the face and the tooltip naming the level.
    if (!on && !levelOk)
    {
        m_editLiveBtn->setText(tr("Edit Live · %1").arg(ShowLevel::name(ShowLevel::levelOf(key))));
        m_editLiveBtn->setToolTip(ShowLevel::whyHidden(key));
    }
    else
    {
        m_editLiveBtn->setText(tr("Edit Live"));
        m_editLiveBtn->setToolTip(tr("Edit Live: the board's page controls trim the running cue; the footer's "
                                     "red chip stores or drops the trims. GO never waits for them."));
    }
}

void CueRunner::refreshPadRun()
{
    if (m_padRunBtn == nullptr)
        return;
    ProgrammerController *pc = m_doc->programmer();
    const PadRun *run = pc->padRun();
    {
        const QSignalBlocker block(m_padRunBtn);
        m_padRunBtn->setChecked(run->isEnabled());
    }
    /* Control surfaces off for the show (Q293): no Pad button -- but never
       while the pad runs the show or has a state to say (Stopped after the
       emergency stop, a tool or a focus holding it): a live control's state
       is always said. */
    m_padRunBtn->setVisible(ShowFeatures::isOn(ShowFeatures::ControlSurfaces) || run->isEnabled()
                            || run->state() != PadRun::Tools);
    /* PadRun's one state, in its words and its colour: the button, and a
       frame round the whole tab while it has one (armed; red after the
       emergency stop) -- the same as the footer's chip and the pad's
       light, and gone the moment the state is. */
    m_padRunBtn->setText(run->roleText());
    const QColor state = run->stateColour();
    m_padRunBtn->setStyleSheet(state.isValid()
        ? QStringLiteral("QToolButton { color: %1; background: %2; font-weight: bold; }")
              .arg(run->stateInk().name(), state.name())
        : QString());
    if (m_padFrame == nullptr)
        m_padFrame = new CueRunnerFrame(this);
    m_padFrame->setGeometry(rect());
    m_padFrame->setColour(state);
    m_padRunBtn->setToolTip(run->helpHtml());
}

void CueRunner::refreshPhoneGo()
{
    if (m_phoneGoBtn == nullptr)
        return;
    const ShowOperate *op = m_doc->operateSettings();
    const bool on = op->remoteGo();
    {
        const QSignalBlocker block(m_phoneGoBtn);
        m_phoneGoBtn->setChecked(on);
    }
    // Short, as Edit Live: the header must fit a 700-pixel Run tab. Its
    // state is the button's pressed look and the tooltip's first word.
    m_phoneGoBtn->setText(tr("Phone GO"));
    m_phoneGoBtn->setAccessibleName(on ? tr("Phone GO: On") : tr("Phone GO: Off"));
    m_phoneGoBtn->setToolTip(on
        ? (op->hasPin() ? tr("On: the phone Run page (web access, address/run) can GO, Back and Stop once it is "
                             "given the show's PIN. Click to turn it off.")
                        : tr("On: any phone that opens the Run page (web access, address/run) can GO, Back and "
                             "Stop: the show has no PIN. Click to turn it off."))
        : tr("Off: the phone Run page (web access, address/run) follows the show but can't GO. Click to allow "
             "it%1. Saved with the show (Settings ▸ Crew & Phones).")
              .arg(op->hasPin() ? tr(" (in Operate, the show's PIN first)") : QString()));
}

void CueRunner::refreshPadHit()
{
    if (m_padHit == nullptr)
        return;
    const PadRun *run = m_doc->programmer()->padRun();
    const QString text = run->armedHitText();
    m_padHit->setText(text);
    // The arm's own colour, as the Pad: button and the frame round the tab.
    m_padHit->setStyleSheet(QStringLiteral("QLabel { color: %1; background: %2; padding: 2px 8px; border-radius: 4px; }")
                                .arg(run->stateInk().name(), PadRun::armedColour().name()));
    m_padHit->setToolTip(m_doc->programmer()->padText(
        tr("Hold {RT}, then press the button: each one always plays the same hit of the cue. {RT} alone does nothing. A cue's hits past H4 are on a board or the "
           "hit strip here.")));
    setMessageShown(m_padHit, !text.isEmpty());
}

void CueRunner::refreshFocusArmed()
{
    if (m_focusArmed == nullptr)
        return;
    const ProgrammerController *pc = m_doc->programmer();
    const FocusCallCue *fcc = pc->focusCallCue();
    // The pad's Run role (PadRun rule 6): armed, LT + Menu starts and ends it.
    const bool runRole = pc->padRun()->isEnabled();
    QString tip;
    switch (fcc->state())
    {
        case FocusCallCue::Armed:
            // Nothing to begin: why, and what goes on. Not a wait for a button that does nothing.
            if (const QString nothing = fcc->nothingToFocus(&tip); !nothing.isEmpty())
            {
                m_focusArmedLabel->setText(tr("Venue focus: %1. GO for the next cue").arg(nothing));
                m_focusStart->hide();
                break;
            }
            if (!fcc->refusal().isEmpty())
            {
                tip = pc->padText(fcc->refusal());
                m_focusArmedLabel->setText(tr("Venue focus didn't begin: %1").arg(tip));
                m_focusStart->show();
                break;
            }
            m_focusArmedLabel->setText(runRole
                ? (pc->padRun()->focusStart() == PadRun::NoArm
                   ? pc->padText(tr("Venue focus: waiting for the controller \u2014 hold {LT} and press {Menu}"))
                   : pc->padRun()->focusStart() == PadRun::NoFocusPad
                   ? tr("Venue focus: no controller does focus \u2014 Start Venue Focus here")
                   : pc->padText(tr("Venue focus: waiting for the controller \u2014 armed, hold {LT} and press {Menu}")))
                : PadNames::isPlayStation(pc->padFamily())
                  ? pc->padText(tr("Venue focus: waiting for the controller \u2014 press {Menu}"))
                  : tr("Venue focus: waiting for the controller \u2014 press Start"));
            m_focusStart->show();
            break;
        case FocusCallCue::Running:
            m_focusArmedLabel->setText(runRole
                ? pc->padText(tr("Venue focus running \u2014 {LT} + {Menu} ends it; the list stays on this cue"))
                : pc->padText(tr("Venue focus running \u2014 {Menu} ends it; the list stays on this cue")));
            m_focusStart->hide();
            break;
        case FocusCallCue::NamingVenue:
            m_focusArmedLabel->setText(tr("Venue focus: name the venue on the laptop"));
            m_focusStart->hide();
            break;
        case FocusCallCue::Idle:
            // Done: the list waits on the focus cue for the next GO (never goes on by itself).
            if (fcc->isDone())
            {
                m_focusArmedLabel->setText(runRole
                    ? pc->padText(tr("Venue focus done: {LT} + {A} for the next cue"))
                    : tr("Venue focus done: GO for the next cue"));
                m_focusStart->hide();
            }
            break;
    }
    m_focusArmedLabel->setToolTip(tip);
    setMessageShown(m_focusArmed, fcc->state() != FocusCallCue::Idle || fcc->isDone());
}

QString CueRunner::focusArmedText() const
{
    return m_focusArmed != nullptr && isMessageShown(m_focusArmed) ? m_focusArmedLabel->text() : QString();
}

void CueRunner::go()
{
    execute(ShowControl::Go);
}

void CueRunner::back()
{
    execute(ShowControl::Back);
}

void CueRunner::toStart()
{
    execute(ShowControl::ToStart);
}

void CueRunner::subGo()
{
    execute(ShowControl::SubGo);
}

void CueRunner::subBack()
{
    execute(ShowControl::SubBack);
}

void CueRunner::pauseResume()
{
    Chaser *ch = chaser();
    if (ch != nullptr)
        execute(ch->isPaused() ? ShowControl::Resume : ShowControl::Pause);
}

void CueRunner::stop()
{
    execute(ShowControl::Stop);
}

void CueRunner::stopPressed()
{
    // Design and Rehearsal mode: one press, as ever (a class practises
    // with it; a tech rehearsal stops and holds all evening).
    if (!m_doc->isLocked() || m_stop == nullptr)
    {
        stop();
        return;
    }
    if (m_stopArm->isActive())
    {
        disarmStop();
        stop();
        return;
    }
    m_stop->setText(tr("Press Again"));
    m_stop->setToolTip(tr("Press again to stop this list (it waits %1 s)").arg(kStopArmMs / 1000));
    m_stop->setStyleSheet(QStringLiteral("QToolButton { %1 border-radius: 6px; }")
                              .arg(StateColours::chipStyle(StateColours::Risk)));
    m_stop->setAccessibleName(tr("Press again to stop the list"));
    m_stopArm->start();
}

void CueRunner::disarmStop()
{
    if (m_stopArm != nullptr)
        m_stopArm->stop();
    if (m_stop == nullptr)
        return;
    m_stop->setText(m_size == Full ? tr("Stop List") : tr("Stop"));
    m_stop->setToolTip(tr("Stop this list (%1 stops everything)")
                       .arg(App::stopAllShortcut().toString(QKeySequence::NativeText)));
    m_stop->setStyleSheet(QString());
    m_stop->setAccessibleName(QString());
    applyGlanceColours();       // R1: Stop List's own outline back
}

bool CueRunner::rehearseList(quint32 listId, bool ask)
{
    if (m_size != Full)
        return false;
    if (m_listRehearse == nullptr)
    {
        QVBoxLayout *v = qobject_cast<QVBoxLayout *>(layout());
        if (v == nullptr || m_messages == nullptr)
            return false;
        // The bar under the message row: GO and the list stay where they are.
        m_listRehearse = new ListRehearse(m_doc, this, v, v->indexOf(m_messages) + 1);
        connect(m_listRehearse, &ListRehearse::said, this, &CueRunner::said);
        connect(m_listRehearse, &ListRehearse::changed, this, &CueRunner::refreshRehearse);
    }
    if (m_listRehearse->active())
    {
        m_listRehearse->end(true);
        return false;
    }
    if (listId != 0xFFFFFFFF && listId != this->listId())
        setFollow(listId);
    const quint32 list = this->listId();
    if (!ask)
        return m_listRehearse->begin(list, RehearseStartDialog::lastStudent(),
                                     m_doc->teachingSettings()->rehearse(), 0, nullptr,
                                     m_doc->isRehearsalMode());
    return m_listRehearse->start(list);
}

void CueRunner::refreshKeepTiming()
{
    if (m_keepTimingBtn == nullptr || m_run == nullptr)
        return;
    const int n = m_run->count(listId());
    m_keepTimingBtn->setText(n > 0 ? tr("Keep Timing (%1)").arg(n) : tr("Keep Timing"));
    m_keepTimingBtn->setVisible(m_doc->isRehearsalMode() || n > 0);
    m_keepTimingBtn->setEnabled(n >= 2);
    m_keepTimingBtn->setToolTip(n >= 2 ? tr("Keep when each GO of this run was pressed as the list's timing: "
                                            "Rehearse\342\200\246 then calls its cues at those times (one undo step)")
                                       : tr("Run the list in Rehearsal mode: the time of each GO is kept, "
                                            "and two or more can become the list's timing"));
}

bool CueRunner::noteLiveCue(const QString &text)
{
    Chaser *ch = chaser();
    const int step = ch != nullptr && ch->isRunning() ? ch->currentStepIndex() : -1;
    ShowTreeController *st = m_doc->showTree();
    const quint32 cueId = step >= 0 ? st->cueOfStep(listId(), step) : 0xFFFFFFFF;
    const CueList *list = st->cueList(listId());
    if (cueId == 0xFFFFFFFF || list == nullptr)
    {
        emit said(tr("No cue is live in this list to note."));
        return false;
    }
    const QString label = st->cueLabel(*list, list->indexOf(cueId));
    QString note = text;
    if (note.isEmpty())
    {
        bool ok = false;
        note = QInputDialog::getText(this, tr("Note on %1").arg(label), tr("Note:"), QLineEdit::Normal,
                                     QString(), &ok);
        if (!ok)
            return false;
    }
    note = note.trimmed();
    if (note.isEmpty())
        return false;
    if (st->addNote(ShowTree::NoteKind::Cue, cueId, note) == 0xFFFFFFFF)
        return false;
    emit said(tr("Noted on %1: %2").arg(label, note));
    return true;
}

void CueRunner::refreshRehearse()
{
    if (m_rehearseBtn == nullptr)
        return;
    const bool on = m_listRehearse != nullptr && m_listRehearse->active();
    m_rehearseBtn->setText(on ? tr("End Rehearse") : tr("Rehearse\342\200\246"));
    const QString why = on ? QString() : Rehearsal::listBlockedReason(m_doc, listId());
    /* Greyed by look, still clickable: a click says why (as Edit Live does).
       The theme's muted text by a sheet, never a copied palette: a palette
       taken here kept the old theme's colours after a theme change, and set
       every group alike, so the button read the same disabled or behind
       another window (footercontrast, train/next-m 2026-12-20). */
    m_rehearseBtn->setStyleSheet(why.isEmpty() ? QString()
                                               : QStringLiteral("QToolButton { %1 }")
                                                     .arg(StateColours::textStyle(StateColours::Muted)));
    m_rehearseBtn->setToolTip(on ? tr("Stop calling, let output through again and show the report")
                                 : !why.isEmpty() ? why
                                 : tr("Call this list's cues at their times: press GO on each, scored early, "
                                      "on time, late or missed. Real output is held."));
}

void CueRunner::load(const QString &cue)
{
    if (!cue.isEmpty())
        execute(ShowControl::Load, cue);
}

bool CueRunner::clickLoads() const
{
    // Rehearsal mode loads on a click, as Design does: no show to guard yet.
    return m_size != Full || !m_doc->isLocked();
}

QString CueRunner::pickedRowCue() const
{
    if (m_tree == nullptr)
        return QString();
    const QList<QTreeWidgetItem *> picked = m_tree->selectedItems();
    return picked.isEmpty() ? QString() : rowCue(picked.first());
}

void CueRunner::loadRow(const QString &cue)
{
    load(cue);
    pickRowCue(cue);
}

bool CueRunner::loadPicked()
{
    const QString typed = m_loadCue != nullptr ? m_loadCue->text().trimmed() : QString();
    // What it puts on standby is brought into view, with what comes after it.
    m_showStandby = !typed.isEmpty() || !pickedRowCue().isEmpty();
    if (!typed.isEmpty())
    {
        Chaser *ch = chaser();
        int step = -1, sub = -1;
        if (ch == nullptr || !ch->findCueOrSubCue(typed, &step, &sub))
        {
            m_showStandby = false;
            m_loadCue->clear();
            sayLoad(tr("No cue %1").arg(typed));
            // Back to the list: its keys (and the Control Map's) work again.
            if (m_tree != nullptr)
                m_tree->setFocus();
            refreshLoadButton();
            return false;
        }
        m_loadCue->clear();
        // The row of the cue it found ("01" finds cue 1): picked, and loaded by its own number.
        QString cue = typed;
        if (m_tree != nullptr)
            for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
                if (!rowCue(*it).isEmpty() && (*it)->data(ColCue, RoleStep).toInt() == step
                    && (*it)->data(ColCue, RoleSub).toInt() == sub)
                {
                    m_tree->setCurrentItem(*it);
                    cue = rowCue(*it);
                    break;
                }
        loadRow(cue);
        if (m_tree != nullptr)
            m_tree->setFocus();
        refreshLoadButton();
        return true;
    }
    const QString cue = pickedRowCue();
    if (cue.isEmpty())
        return false;
    loadRow(cue);
    return true;
}

QWidget *CueRunner::makeLoadBox(const QFont &font)
{
    LoadBox *box = new LoadBox(this);
    box->setObjectName(QStringLiteral("crLoadBox"));
    QVBoxLayout *lv = new QVBoxLayout(box);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(2);
    m_loadCue = new QLineEdit(box);
    m_loadCue->setObjectName(QStringLiteral("crLoadCue"));
    m_loadCue->setClearButtonEnabled(false);
    m_loadCue->setToolTip(tr("Type a cue number and Enter: it goes on STANDBY (what GO plays). Space does "
                             "nothing here (no GO while you type); Esc clears."));
    m_loadCue->installEventFilter(this);
    sayLoad(QString());
    lv->addWidget(m_loadCue);
    m_loadBtn = new QPushButton(tr("Load"), box);
    m_loadBtn->setObjectName(QStringLiteral("crLoad"));
    m_loadBtn->setFont(font);
    // No focus: Space stays GO.
    m_loadBtn->setFocusPolicy(Qt::NoFocus);
    m_loadBtn->setToolTip(tr("LOAD the cue picked in the list (or the number typed above): it waits on "
                             "STANDBY and the next GO plays it. Nothing plays now. Enter does the same."));
    connect(m_loadBtn, &QPushButton::clicked, this, [this]() { loadPicked(); });
    lv->addWidget(m_loadBtn, 1);
    connect(m_loadCue, &QLineEdit::returnPressed, this, [this]() { loadPicked(); });
    connect(m_loadCue, &QLineEdit::textEdited, this, [this]() { sayLoad(QString()); });
    connect(m_loadCue, &QLineEdit::textChanged, this, &CueRunner::refreshLoadButton);
    // As wide as "Load 12.3.45", whatever the cue numbers, when there is room.
    const QFontMetrics fm(font);
    box->wide = fm.horizontalAdvance(tr("Load %1").arg(QStringLiteral("12.3.45"))) + 24;
    box->narrow = qMin(box->wide, fm.horizontalAdvance(tr("Load")) + 24);
    box->setMinimumWidth(box->narrow);
    box->setMaximumWidth(box->wide);
    refreshLoadButton();
    return box;
}

void CueRunner::sayLoad(const QString &why)
{
    if (m_loadCue == nullptr)
        return;
    m_loadCue->setPlaceholderText(why.isEmpty() ? tr("Cue #") : why);
    m_loadCue->setStyleSheet(why.isEmpty() ? QString()
                             : QStringLiteral("QLineEdit { border: 2px solid #c62828; }"));
}

void CueRunner::refreshLoadButton()
{
    if (m_loadBtn == nullptr)
        return;
    const QString typed = m_loadCue != nullptr ? m_loadCue->text().trimmed() : QString();
    const QString cue = typed.isEmpty() ? pickedRowCue() : typed;
    const QString text = cue.isEmpty() ? tr("Load") : tr("Load %1").arg(cue);
    // A long number is cut in the middle on the button; the tooltip has it whole.
    const int room = m_loadBtn->width() - 2 * m_loadBtn->style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, m_loadBtn);
    m_loadBtn->setText(room > 0 ? m_loadBtn->fontMetrics().elidedText(text, Qt::ElideMiddle, room) : text);
    m_loadBtn->setAccessibleName(text);
    m_loadBtn->setEnabled(!cue.isEmpty() && chaser() != nullptr);
}

bool CueRunner::eventFilter(QObject *watched, QEvent *ev)
{
    if (m_nextHazards != nullptr && watched == m_nextHazards
        && (ev->type() == QEvent::Resize || ev->type() == QEvent::Show))
        elideNextHazards();
    if (m_tree != nullptr && watched == m_tree->viewport() && ev->type() == QEvent::Resize)
        QTimer::singleShot(0, this, &CueRunner::fitColumns);    // once the header has its size
    if (m_ready != nullptr && watched == m_ready && ev->type() == QEvent::MouseButtonRelease)
    {
        PreshowCheck::openFor(m_doc, window());
        return true;
    }
    // DESIGN / LIVE and BLIND are buttons: the same actions, with the same
    // questions, as the mode and Blind buttons on the main window's top bar.
    if (watched != nullptr && (watched == m_mode || watched == m_blind)
        && (ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseButtonDblClick
            || ev->type() == QEvent::MouseButtonRelease))
    {
        QAction *a = watched == m_mode ? modeAction() : blindAction();
        const QMouseEvent *me = static_cast<QMouseEvent *>(ev);
        if (a == nullptr || me->button() != Qt::LeftButton)
            return QWidget::eventFilter(watched, ev);
        if (ev->type() == QEvent::MouseButtonRelease
            && static_cast<QWidget *>(watched)->rect().contains(me->position().toPoint()))
            a->trigger();       // may ask first, in a box of its own
        return true;
    }
    // A key sits under its button's word, inside the button.
    if (ev->type() == QEvent::Resize || ev->type() == QEvent::Show)
    {
        if (m_goKey != nullptr && watched == m_go)
            placeKeyLabel(m_goKey);
        for (const PadKey &k : std::as_const(m_padKeys))
            if (watched == k.button)
                placeKeyLabel(k.label);
    }
    if (m_messages != nullptr && watched == m_messages)
    {
        if (ev->type() == QEvent::ChildAdded)
            if (QWidget *w = qobject_cast<QWidget *>(static_cast<QChildEvent *>(ev)->child()))
            {
                w->installEventFilter(this);
                scheduleFitMessages();
            }
        if (ev->type() == QEvent::ChildRemoved || ev->type() == QEvent::Resize)
            scheduleFitMessages();
        return QWidget::eventFilter(watched, ev);
    }
    if (m_messages != nullptr && watched->parent() == m_messages && watched != m_messagesMore
        && watched != m_messagesQuiet)
    {
        QWidget *w = static_cast<QWidget *>(watched);
        // Shown or hidden by anyone but fitMessages(): what is wanted.
        if (!m_fittingMessages && (ev->type() == QEvent::ShowToParent || ev->type() == QEvent::HideToParent))
        {
            const bool on = ev->type() == QEvent::ShowToParent;
            if (w->property("wanted").toBool() != on)
                w->setProperty("wanted", on);   // schedules the fit (below)
            if (!on)
            {
                w->setProperty("folded", false);
                w->setProperty("cut", false);
            }
            scheduleFitMessages();
        }
        else if (ev->type() == QEvent::DynamicPropertyChange || ev->type() == QEvent::LayoutRequest)
            scheduleFitMessages();
        return QWidget::eventFilter(watched, ev);
    }
    if (ev->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, ev);
    QKeyEvent *key = static_cast<QKeyEvent *>(ev);
    const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
    // The number pad's keys count as plain ones.
    const bool plain = (key->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier;
    if (watched == m_tree)
    {
        // Enter: LOAD the row picked (Q441).
        if (enter && plain)
        {
            loadPicked();
            return true;
        }
        // A cue number typed on the list goes to the cue box.
        const QString text = key->text();
        // Shift too: some layouts (AZERTY) need it for digits and '.'.
        const bool typing = (key->modifiers() & ~(Qt::KeypadModifier | Qt::ShiftModifier)) == Qt::NoModifier;
        if (m_loadCue != nullptr && text.size() == 1 && typing
            && (text.at(0).isDigit() || text.at(0) == QLatin1Char('.')))
        {
            m_loadCue->setFocus();
            m_loadCue->insert(text);
            sayLoad(QString());
            refreshLoadButton();
            return true;
        }
    }
    else if (watched == m_loadCue)
    {
        /* Space while typing a cue number is never a GO (the owner, 2026-12-22:
           a stray GO is worse than a missed one), and no cue number has a
           space: the box swallows it. The window's Space GO (Operate) never
           sees it either: the box, a text field, takes the key first. */
        if (key->key() == Qt::Key_Space)
            return true;
        if (key->key() == Qt::Key_Escape)
        {
            m_loadCue->clear();
            sayLoad(QString());
            refreshLoadButton();
            if (m_tree != nullptr)
                m_tree->setFocus();
            return true;
        }
    }
    return QWidget::eventFilter(watched, ev);
}

void CueRunner::jump(const QString &cue)
{
    if (!cue.isEmpty())
        execute(ShowControl::Go, cue);
}

QString CueRunner::stepCue(int step) const
{
    Chaser *ch = chaser();
    if (ch == nullptr || step < 0 || step >= ch->stepsCount())
        return QString();
    ShowTreeController *st = m_doc->showTree();
    if (const CueList *list = st->cueList(listId()))
    {
        // A step is the cue at that place in tonight's running order
        // (ShowTreeController::cueOfStep), not at that place in the list.
        const QList<int> order = st->playOrderOf(listId());
        if (step >= order.count())
            return QString();
        const int at = order.at(step);
        return at >= 0 && at < list->cues.count() ? st->cueNumber(*list, at) : QString();
    }
    return ch->stepCue(step);
}

int CueRunner::loadStep(int delta) const
{
    Chaser *ch = chaser();
    if (ch == nullptr)
        return -1;
    // The next cue GO would come to from the one on standby (skipped cues
    // passed over, as GO and Back pass them): LOAD never puts a skipped
    // cue on standby, where a GO would play it as if named.
    const int standby = m_doc->showControl()->standbyStep(ch);
    const int from = standby >= 0 ? standby : (delta > 0 ? -1 : ch->stepsCount());
    return ch->nextPlayableStep(from, delta);
}

void CueRunner::loadNext()
{
    if (!canLoadNext())
        return;
    const int step = loadStep(+1);
    if (step >= 0)
        load(stepCue(step));
}

void CueRunner::loadPrevious()
{
    if (!canLoadPrevious())
        return;
    const int step = loadStep(-1);
    if (step >= 0)
        load(stepCue(step));
}

QString CueRunner::rowCue(const QTreeWidgetItem *item) const
{
    return item == nullptr ? QString() : item->data(ColCue, RoleCue).toString();
}

void CueRunner::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    m_timer->start();
    refresh();
    refreshFocusCalls();    // lights placed on the plot since
}

void CueRunner::pickRowCue(const QString &cue)
{
    // The Run tab, in Design: what you click is what the stage shows; GO
    // then plays it for real (it is on standby). In Operate a click only
    // loads -- only the run is live.
    if (m_size != Full || cue.isEmpty() || m_doc->mode() != Doc::Design)
        return;
    ShowTreeController *st = m_doc->showTree();
    const CueList *list = st != nullptr ? st->cueList(listId()) : nullptr;
    if (list == nullptr)
        return;
    for (int i = 0; i < list->cues.count(); ++i)
        if (st->cueNumber(*list, i) == cue)
        {
            m_pickedCue = list->cues.at(i).id;
            st->pickCue(m_pickedCue);
            return;
        }
}

void CueRunner::hideEvent(QHideEvent *ev)
{
    // Leaving the Run: its pick doesn't stay on the rig (as leaving the
    // Show Tree stops its preview).
    if (m_pickedCue != ShowTree::invalidId() && m_doc->showTree() != nullptr
        && m_doc->showTree()->previewedCue() == m_pickedCue)
        m_doc->showTree()->stopPreview();
    m_pickedCue = ShowTree::invalidId();
    m_timer->stop();
    QWidget::hideEvent(ev);
}

/****************************************************************************
 * What it shows
 ****************************************************************************/

void CueRunner::rebuildTree()
{
    if (m_tree == nullptr)
        return;
    ShowTreeController *st = m_doc->showTree();
    Chaser *ch = chaser();
    const quint32 lid = listId();
    // Q190: the song sections, as header rows the cues fold under.
    const QList<Section> sections = st->sections(lid);
    QStringList sectionSig;
    for (const Section &sec : sections)
        sectionSig << QStringLiteral("%1:%2").arg(sec.first).arg(sectionTitle(sec));
    // Tonight's running order: rows come in the order the list plays.
    const QList<int> playOrder = st->playOrderOf(lid);
    QStringList orderSig;
    for (int at : playOrder)
        orderSig << QString::number(at);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5").arg(ch == nullptr ? 0u : ch->id()).arg(lid)
                        .arg(ch == nullptr ? 0 : ch->stepsCount()).arg(sectionSig.join(QLatin1Char(';')),
                                                                       orderSig.join(QLatin1Char(',')));
    if (!m_treeDirty && key == m_builtFor)
        return;
    m_treeDirty = false;
    m_builtFor = key;
    // Folded sections stay folded across a rebuild.
    QSet<QString> folded;
    for (int t = 0; t < m_tree->topLevelItemCount(); ++t)
        if (QTreeWidgetItem *h = m_tree->topLevelItem(t))
            if (h->data(ColCue, RoleSection).toBool() && !h->isExpanded())
                folded.insert(h->data(ColCue, RoleSectionKey).toString());
    // So do a cue's sub-cues, on the same list.
    QSet<QString> foldedCues;
    if (m_tree->property("cueList").toUInt() == lid)
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->childCount() > 0 && !(*it)->isExpanded() && !(*it)->data(ColCue, RoleSection).toBool())
                foldedCues.insert((*it)->data(ColCue, RoleCue).toString());
    m_tree->setProperty("cueList", lid);
    m_tree->clear();
    m_followKey = -1;       // the new rows: find the active one again
    fitStateColumn();
    if (ch == nullptr)
        return;

    auto row = [](QTreeWidgetItem *item, int step, int sub, const QString &cue, const QString &name,
                  const QString &timing, const QString &note) {
        item->setData(ColCue, RoleStep, step);
        item->setData(ColCue, RoleSub, sub);
        item->setData(ColCue, RoleCue, cue);
        item->setText(ColCue, cue);
        item->setText(ColName, name);
        item->setText(ColTiming, timing);
        item->setText(ColNote, note);
        // These two give way to the name (fitColumns()): whole on hover.
        if (!timing.isEmpty())
            item->setToolTip(ColTiming, timing);
        if (!note.isEmpty())
            item->setToolTip(ColNote, note);
    };

    const CueList *list = st->cueList(lid);
    if (list != nullptr)
    {
        QTreeWidgetItem *sectionItem = nullptr;
        QList<QTreeWidgetItem *> sectionItems;
        int lastSection = -2;
        for (int p = 0; p < playOrder.count(); ++p)
        {
            const int i = playOrder.at(p);
            const int si = sectionOfIndex(sections, i);
            if (si >= 0 && si != lastSection)
            {
                sectionItem = new QTreeWidgetItem(m_tree);
                sectionItem->setData(ColCue, RoleStep, -1);
                sectionItem->setData(ColCue, RoleSub, -1);
                sectionItem->setData(ColCue, RoleSection, true);
                // Its identity, so a fold outlives a rename: the key, or its first cue.
                sectionItem->setData(ColCue, RoleSectionKey, sections.at(si).key.isEmpty()
                                     ? QStringLiteral("#%1").arg(sections.at(si).headCue) : sections.at(si).key);
                styleSectionRow(sectionItem, sections.at(si), m_tree->font());
                sectionItem->setToolTip(ColState, tr("A song section: click ▸ to fold it"));
                sectionItems << sectionItem;
            }
            else if (si < 0)
                sectionItem = nullptr;
            lastSection = si;
            const Cue &c = list->cues.at(i);
            const int tcFps = m_doc->timecodeSource() != nullptr ? m_doc->timecodeSource()->fps() : 30;
            QStringList timing;
            if (c.fadeIn > 0)
                timing << tr("fade %1").arg(seconds(c.fadeIn));
            if (int(c.hold) >= 0)
                timing << tr("follow %1").arg(seconds(c.hold));
            if (c.link != invalidId())
                timing << st->cueLinkText(c.id);
            if (list->followTimecode && c.timecode >= 0 && !c.skip)
                timing << tr("at %1").arg(TimecodeCues::format(c.timecode, tcFps));
            if (c.timelineAction != TimelineAction::None && m_doc->timelineCues() != nullptr)
            {
                QString what = m_doc->timelineCues()->describe(c);
                if (!what.isEmpty())
                    what[0] = what.at(0).toLower();
                timing << what;
            }
            QTreeWidgetItem *item = sectionItem != nullptr ? new QTreeWidgetItem(sectionItem)
                                                           : new QTreeWidgetItem(m_tree);
            row(item, p, -1, st->cueNumber(*list, i), c.name, timing.join(QStringLiteral(" · ")), c.note);
            item->setData(ColCue, RoleColour, st->cueColour(c.id));
            if (const CueList *subs = st->cueList(st->subCueList(c.id)))
            {
                for (int k = 0; k < subs->cues.count(); ++k)
                {
                    const Cue &s = subs->cues.at(k);
                    QStringList t;
                    t << (k == 0 && subs->firstWithGo ? tr("with GO")
                          : s.follow ? tr("auto %1").arg(seconds(s.wait)) : tr("Sub GO"));
                    if (s.fadeIn > 0)
                        t << tr("fade %1").arg(seconds(s.fadeIn));
                    QTreeWidgetItem *si = new QTreeWidgetItem(item);
                    row(si, p, k, st->cueNumber(*subs, k), s.name, t.join(QStringLiteral(" · ")), s.note);
                    si->setData(ColCue, RoleColour, st->cueColour(s.id));
                }
                item->setExpanded(!foldedCues.contains(item->data(ColCue, RoleCue).toString()));
            }
        }
        for (QTreeWidgetItem *h : sectionItems)
            h->setExpanded(!folded.contains(h->data(ColCue, RoleSectionKey).toString()));
        return;
    }

    // A plain chaser (the main cue list isn't a tree list): its steps.
    const QList<ChaserStep> steps = ch->steps();
    for (int i = 0; i < steps.count(); ++i)
    {
        const Function *f = m_doc->function(steps.at(i).fid);
        QTreeWidgetItem *item = new QTreeWidgetItem(m_tree);
        row(item, i, -1, ch->stepCue(i), f == nullptr ? QString() : f->name(),
            steps.at(i).fadeIn > 0 ? tr("fade %1").arg(seconds(steps.at(i).fadeIn)) : QString(), steps.at(i).note);
        for (int k = 0; k < ch->subCueCount(i); ++k)
        {
            QTreeWidgetItem *si = new QTreeWidgetItem(item);
            row(si, i, k, ch->subCue(i, k), QString(), QString(), QString());
        }
        item->setExpanded(ch->isSubGoStep(i));
    }
}

/* The loop the cue playing is in: "loop until GO", "loop 2 of 3". */
static QString loopText(const Chaser *ch)
{
    Chaser::LoopState loop;
    if (ch == nullptr || !ch->isRunning() || !ch->currentLoop(&loop))
        return QString();
    return loop.times == ChaserStep::LinkUntilGo ? CueRunner::tr("loop until GO")
                                                 : CueRunner::tr("loop %1 of %2").arg(loop.pass).arg(loop.times);
}

/* A cue's label as the runner says it: "2.1 Hit", or the step's cue and
   function for a plain chaser. */
static QString cueText(Doc *doc, Chaser *ch, quint32 listId, int step, int sub)
{
    ShowTreeController *st = doc->showTree();
    const quint32 cueId = st->cueOfStep(listId, step, sub);
    if (const CueList *l = st->listOfCue(cueId))
        return st->cueLabel(*l, l->indexOf(cueId));
    if (sub >= 0)
        return ch->subCue(step, sub);
    const QList<ChaserStep> steps = ch->steps();
    const Function *f = step >= 0 && step < steps.count() ? doc->function(steps.at(step).fid) : nullptr;
    return f == nullptr ? ch->stepCue(step) : QStringLiteral("%1 %2").arg(ch->stepCue(step), f->name());
}

bool CueRunner::callsShown() const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    return (m_doc->crewCalls() != nullptr && !m_doc->crewCalls()->isEmpty())
           || (k != nullptr && !k->hazards().isEmpty());
}

/* Which hazards a cue sets above off, kept until the show changes: the
   states are asked for several times a second, the levels are not cheap. */
QList<quint32> CueRunner::hazardsInCue(quint32 cueId) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<quint32> hazards = k != nullptr ? k->hazards() : QList<quint32>();
    if (hazards != m_cueHazardsOf)
    {
        m_cueHazards.clear();
        m_cueHazardsOf = hazards;
    }
    if (hazards.isEmpty() || cueId == invalidId())
        return QList<quint32>();
    const auto known = m_cueHazards.constFind(cueId);
    if (known != m_cueHazards.constEnd())
        return known.value();
    const QHash<quint32, QByteArray> levels =
        m_doc->showTree()->cueLevels(cueId, QSet<quint32>(hazards.cbegin(), hazards.cend()));
    QList<quint32> out;
    for (quint32 id : hazards)
    {
        const QByteArray v = levels.value(id);
        if (std::any_of(v.cbegin(), v.cend(), [](char c) { return c != 0; }))
            out << id;
    }
    m_cueHazards.insert(cueId, out);
    return out;
}

QString CueRunner::callsText(quint32 cueId, bool isNext, QString *tip) const
{
    const CrewCalls *crew = m_doc->crewCalls();
    const ShowTree::Cue *cue = m_doc->showTree()->cue(cueId);
    if (cue == nullptr)
        return QString();
    QStringList parts, tips;
    // The hazards first, as the Show Tree badges them: H and who must hold.
    const QList<quint32> hazards = hazardsInCue(cueId);
    if (!hazards.isEmpty())
    {
        const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        QStringList who;
        for (quint32 id : hazards)
        {
            const QList<quint32> list = k->spottersNow(id);
            const Fixture *fx = m_doc->fixture(id);
            const QString name = fx != nullptr ? fx->name() : QString();
            if (list.isEmpty())
            {
                if (!who.contains(tr("no spotter")))
                    who.prepend(tr("no spotter"));
                tips << tr("%1: nobody is on its spotter list, so it never fires").arg(name);
                continue;
            }
            for (quint32 s : list)
                if (!who.contains(k->spotterNames({ s })))
                    who << k->spotterNames({ s });
            tips << tr("%1: needs %2").arg(name, k->spotterNames(list));
        }
        parts << tr("H %1").arg(who.join(QStringLiteral(" + ")));
    }
    if (crew != nullptr)
        for (const ShowTree::CrewCall &c : crew->callsOf(cueId))      // a move by hand calls too
        {
            const QString name = crew->stationName(c.station);
            if (name.isEmpty())
                continue;       // a station removed since: shown nowhere
            if (crew->acknowledged(c.station, cueId))
                parts << tr("%1 ✓").arg(name);    // short: the column stays narrow (UX-36)
            else if (isNext && !crew->hasPhone(c.station))
                parts << tr("%1 — no phone").arg(name);
            else if (isNext)
                parts << tr("%1 — no ack").arg(name);
            else
                parts << name;
        }
    const QString text = parts.join(QStringLiteral(", "));
    if (tip != nullptr)
        *tip = (QStringList { text } + tips).join(QLatin1Char('\n'));
    return text;
}

void CueRunner::updateStates()
{
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    Chaser *ch = chaser();
    const quint32 lid = listId();

    // Header.
    {
        QString head;
        if (ch == nullptr)
            head = m_follow == invalidId() ? tr("No main cue list") : tr("No such cue list");
        else
        {
            quint32 pid = st->productionOfChaser(ch->id());
            const Production *p = st->production(pid);
            const CueList *l = st->cueList(lid);
            head = p != nullptr && l != nullptr ? QStringLiteral("%1 · %2").arg(p->name, l->name) : ch->name();
        }
        m_header->setText(head);
        m_header->setToolTip(head);
        // The Run tab with no main cue list: why, and Upgrade.
        if (m_empty != nullptr)
        {
            const bool empty = ch == nullptr && m_follow == invalidId();
            if (empty != !m_empty->isHidden())
            {
                m_empty->setVisible(empty);
                m_tree->setVisible(!empty);
            }
            /* Upgrade only while there is something to upgrade, as File ▸
               Upgrade This Show… (ShowConverter::hasUpgradeWork()). */
            const bool offer = upgradeAction() != nullptr && ShowLevel::isAvailable(upgradeAction());
            m_upgrade->setVisible(offer);
            if (QLabel *why = m_emptyText)
            {
                const QString text = offer || upgradeAction() == nullptr
                    ? tr("This show has no cue list yet. Upgrade turns its chasers into one.")
                    : tr("This show has no cue list yet. Start one with + Production in the Show Tree.");
                if (why->text() != text)
                    why->setText(text);
            }
        }
    }
    // LIVE / DESIGN, the timecode.
    {
        const bool live = m_doc->mode() == Doc::Operate;
        const bool rehearsal = m_doc->isRehearsalMode();
        const QString modeText = rehearsal ? tr("REHEARSAL") : live ? tr("LIVE") : tr("DESIGN");
        // (a new theme has colours of its own: the chip follows it)
        if (m_mode->text() != modeText || m_modeTheme != StateColours::theme())
        {
            m_mode->setText(modeText);
            m_modeTheme = StateColours::theme();
            // DESIGN outlined, as the top bar's mode button: a theme's
            // highlight is often blue, and blue is Blind's alone
            // (docs/design/LIVE_BLIND.md).
            // LIVE and REHEARSAL in their own roles, the ones the footer
            // uses. LIVE was red, so on a good night the page had the colour
            // of STOP ALL and of trouble on it all evening (2026-12-30).
            const QString room = m_size != Full ? QStringLiteral("0px 4px") : QStringLiteral("1px 6px");
            const QString style = rehearsal || live
                ? QStringLiteral("QLabel { %1 border-radius: 4px; padding: %2; }")
                      .arg(StateColours::chipStyle(rehearsal ? StateColours::Rehearse : StateColours::Live), room)
                : QStringLiteral("QLabel { background: transparent; color: palette(window-text); "
                                 "border: 1px solid palette(mid); border-radius: 4px; padding: %1; }"
                                 "QLabel:hover { border-color: palette(window-text); }").arg(room);
            m_mode->setStyleSheet(style);
        }
        refreshModeTip(modeText, live, rehearsal);
        refreshBlind();
        const QString tc = timecodeText();
        m_timecode->setText(tc);
        // The timecode only when there is one, as the footer's MTC chip (Q98);
        // the VC sizes only when asked as well.
        TimecodeSource *src = m_doc->timecodeSource();
        const bool hasSource = src != nullptr && src->health() != TimecodeSource::NoSource;
        m_timecode->setHidden(!hasSource || (m_size != Full && !m_showTimecode));

        // The next cue that goes on at a timecode, and how long to wait.
        QString nextText;
        bool waits = false;
        QString tcCue;
        qint32 tcMs = 0;
        /* A list on the Show timeline: the hand-off -- the timeline's place
           and its next timed cue while it plays, else waiting for GO. */
        if (ch != nullptr && m_doc->timelineCues() != nullptr && m_doc->timelineCues()->follows(ch->id()))
        {
            nextText = m_doc->timelineCues()->handOffText(ch->id());
            waits = m_doc->timelineCues()->playing() && sc->timecodeWaits(ch->id());
        }
        else if (ch != nullptr && src != nullptr && m_doc->timecodeCues()->next(ch->id(), &tcCue, &tcMs))
        {
            const int fps = src->fps();
            const qint64 left = qint64(tcMs) - qint64(src->positionMs());
            const qint64 s = (left + 999) / 1000;
            // Stopped by hand: timecode plays nothing until a GO by hand.
            waits = sc->timecodeWaits(ch->id());
            const QString wait = waits ? tr("waits for GO")
                               : !src->isRunning() ? tr("timecode holding")
                               : s >= 60 ? tr("in %1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'))
                                         : tr("in %1 s").arg(s);
            nextText = tr("Timecode: cue %1 at %2, %3").arg(tcCue, TimecodeCues::format(tcMs, fps), wait);
        }
        if (m_tcNext->text() != nextText)
            m_tcNext->setText(nextText);
        if (m_tcNext->font().bold() != waits)
        {
            QFont f = m_tcNext->font();
            f.setBold(waits);
            m_tcNext->setFont(f);
            m_tcNext->setToolTip(waits ? tr("The list was stopped, so timecode plays none of its cues until you "
                                            "press GO")
                                       : QString());
        }
        m_tcNext->setVisible(!nextText.isEmpty());
    }

    const bool running = ch != nullptr && ch->isRunning();
    // The cue on stage deleted from the list: its light held until GO, no
    // row of the list playing; the list stands just before its place.
    const bool heldDeleted = running && ch->holdsRemovedStep();
    const int at = running ? ch->currentStepIndex() : -1;
    const int cur = heldDeleted ? -1 : at;
    const int curSub = running ? ch->currentSubCueIndex() : -1;
    const int standby = ch == nullptr ? -1 : sc->standbyStep(ch);
    const bool loaded = ch != nullptr && sc->loadedStep(ch->id()) >= 0;
    const int loadedSub = loaded ? sc->loadedSubCue(ch->id()) : -1;
    // "GO brings it back" only while it does (another cue loaded, the beginning).
    if (m_recovery == RecoverStop && !m_recoverCue.isEmpty() && standby >= 0
        && (loaded || ch->stepCue(standby) != m_recoverCue))
        clearRecovery();
    const int subNext = running && ch->isSubGoStep(cur) ? ch->nextSubCueIndex() : -1;

    // The fade of what plays: the sub-cue's own when it has sub-cues.
    const int progress = running ? ShowControl::fadeProgress(ch) : -1;

    // Rows: done, ▶ running, ▷ STANDBY, NEXT, SUB NEXT.
    if (m_tree != nullptr)
    {
        const QBrush grey = AppUtil::quietTextColor(palette());     // played, not switched off
        const QBrush normal = palette().brush(QPalette::Text);
        const QColor background = m_tree->palette().color(QPalette::Base);
        const QColor alternate = m_tree->palette().color(QPalette::AlternateBase);
        QTreeWidgetItem *active = nullptr;
        QTreeWidgetItem *next = nullptr;
        const bool callsHidden = !callsShown();
        bool callsMoved = false;
        bool rowsMoved = false;     // another row is on stage, or next
        if (m_tree->isColumnHidden(ColCalls) != callsHidden)
            m_tree->setColumnHidden(ColCalls, callsHidden);
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        {
            QTreeWidgetItem *item = *it;
            if (item->data(ColCue, RoleSection).toBool())
                continue;
            const int step = item->data(ColCue, RoleStep).toInt();
            const int sub = item->data(ColCue, RoleSub).toInt();
            QString state;
            bool done = false;
            if (sub < 0)
            {
                if (step == cur)
                    state = progress >= 0 && curSub < 0 ? tr("▶ %1%").arg(progress) : tr("▶");
                else if (step == standby)
                    state = loaded && loadedSub < 0 ? tr("▷ STANDBY") : tr("NEXT");
                else
                    done = running && (heldDeleted ? step <= at : step < cur);
            }
            else if (step == cur)
            {
                if (sub == curSub)
                    state = progress >= 0 ? tr("▶ %1%").arg(progress) : tr("▶");
                else if (sub == subNext)
                    state = tr("SUB NEXT");
                done = sub < curSub;
            }
            if (sub >= 0 && step == standby && loaded && sub == loadedSub)
                state = tr("▷ STANDBY");
            if (item->text(ColState) != state)
            {
                /* The row's band and outline come from this word, in every
                   cell of it: setText() repaints this one only, and the cue
                   that had just gone up looked like the next one. */
                const CueStateDelegate::RowState was = CueStateDelegate::rowStateOf(item->text(ColState));
                item->setText(ColState, state);
                rowsMoved = rowsMoved || CueStateDelegate::rowStateOf(state) != was;
            }
            // The row the list follows: what plays (its sub-cue's row when
            // it has one). A click that only loads STANDBY leaves the list
            // where it is: it must not move under the mouse.
            if (state.startsWith(QStringLiteral("▶")))
                active = item;
            else if (CueStateDelegate::rowStateOf(state) == CueStateDelegate::Standby)
                next = item;
            QFont f = item->font(ColName);
            const bool bold = !state.isEmpty();
            if (f.bold() != bold)
            {
                f.setBold(bold);
                for (int c = 0; c <= ColCalls; ++c)
                    item->setFont(c, f);
            }
            // Done: grey. Else the cue's text colour (its own, else its
            // list's), made readable on the theme.
            const QString colour = item->data(ColCue, RoleColour).toString();
            const QBrush fg = done ? grey : colour.isEmpty() ? normal
                                                             : QBrush(readableOn(readableOn(QColor(colour), background),
                                                                                 alternate));
            for (int c = ColCue; c <= ColNote; ++c)
                if (item->foreground(c) != fg)
                    item->setForeground(c, fg);
            if (item->foreground(ColState) != (done ? grey : normal))
                item->setForeground(ColState, done ? grey : normal);
            // Crew calls: the cue's stations, and on the NEXT cue whether each stood by.
            if (!callsHidden)
            {
                const quint32 rowCue = sub < 0 ? st->cueOfStep(lid, step, -1) : invalidId();
                QString callsTip;
                const QString calls = callsText(rowCue, sub < 0 && step == standby, &callsTip);
                if (item->text(ColCalls) != calls)
                {
                    item->setText(ColCalls, calls);
                    callsMoved = true;
                }
                if (item->toolTip(ColCalls) != callsTip)
                    item->setToolTip(ColCalls, callsTip);
                if (item->foreground(ColCalls) != (done ? grey : normal))
                    item->setForeground(ColCalls, done ? grey : normal);
            }
        }
        if (rowsMoved)
            m_tree->viewport()->update();
        if (callsMoved)     // it takes its room from the names
            QTimer::singleShot(0, this, &CueRunner::fitColumns);
        // Follow it when it changes (the list's rule, CueListFollow), never on
        // every refresh: a hand on the list is left alone.
        const qint64 key = qint64(cur) * 65536 + (curSub + 1) + 1;
        if (active != nullptr && key != m_followKey)
        {
            m_followKey = key;
            m_scrollFollow->follow(active);
        }
        /* Asked for (a cue loaded by its number, Operate starting): what GO
           plays, with two rows after it, where the list stood elsewhere. */
        if (m_showStandby && next != nullptr)
        {
            m_showStandby = false;
            const QRect r = m_tree->visualItemRect(next);
            if (!r.isValid() || r.top() < 0 || r.bottom() + 2 * r.height() > m_tree->viewport()->height())
                m_scrollFollow->follow(next);
        }
    }

    // Now / next / sub next, each with what changes.
    const QString nextBefore = m_next->text();
    const quint32 nowCue = running ? st->cueOfStep(lid, cur, curSub) : invalidId();
    if (ch == nullptr)
        m_now->setText(QString());
    else if (!running)
        m_now->setText(tr("Stopped"));
    else if (heldDeleted)
        m_now->setText(tr("▶ A deleted cue — held until GO"));
    else
    {
        QString t = tr("▶ %1").arg(cueText(m_doc, ch, lid, cur, -1));
        if (curSub >= 0)
            t += QStringLiteral(" · ") + cueText(m_doc, ch, lid, cur, curSub);
        const QString loop = loopText(ch);
        if (!loop.isEmpty())
            t += QStringLiteral(" · ") + loop;
        if (ch->isPaused())
            t += tr("  (paused)");
        else if (progress >= 0)
            t += tr("  %1%").arg(progress);
        m_now->setText(t);
    }
    tint(m_now, nowCue, false);

    quint32 nextCue = invalidId();
    if (ch == nullptr || standby < 0)
        m_next->setText(ch == nullptr ? QString() : tr("NEXT: end of the list"));
    else
    {
        // GO into a cue with sub-cues plays the cue's own look (0.7); an
        // older show's cue kept on the rule before, its first sub-cue.
        int toSub = loaded ? loadedSub : -1;
        if (toSub < 0 && ch->goPlaysFirstSubCue(standby))
            toSub = 0;
        const quint32 toCue = st->cueOfStep(lid, standby, toSub);
        QString t = (loaded ? tr("▷ STANDBY %1") : tr("NEXT %1")).arg(cueText(m_doc, ch, lid, standby, toSub < 0 || !loaded ? -1 : toSub));
        // A curtain on the move first: it is what must not be cut short.
        const QString moves = m_doc->stageMachines()->goMoves(ch);
        const QString handCalls = m_doc->stageMachines()->goCalls(ch);
        if (!moves.isEmpty())
            t += tr(" — moves %1").arg(moves);
        if (!handCalls.isEmpty())
            t += tr(" — calls %1").arg(handCalls);
        if (toCue != invalidId())
        {
            const QString what = st->changeLine(nowCue, toCue);
            if (moves.isEmpty() && handCalls.isEmpty())
                t += QStringLiteral(": ") + (what.isEmpty() ? tr("no change") : what);
            else if (!what.isEmpty())
                t += QStringLiteral(" · ") + what;
        }
        m_next->setText(t);
        nextCue = toCue;
    }
    tint(m_next, nextCue, false);

    quint32 subNextCue = invalidId();
    if (subNext >= 0)
    {
        QString t = tr("SUB NEXT %1").arg(cueText(m_doc, ch, lid, cur, subNext));
        const quint32 toCue = st->cueOfStep(lid, cur, subNext);
        if (toCue != invalidId())
        {
            const QString what = st->changeLine(nowCue, toCue);
            t += QStringLiteral(": ") + (what.isEmpty() ? tr("no change") : what);
        }
        m_subNext->setText(t);
        subNextCue = toCue;
    }
    else if (running && ch->isSubGoStep(cur))
        m_subNext->setText(tr("SUB: end of %1").arg(ch->stepCue(cur)));
    else
        m_subNext->setText(QString());
    tint(m_subNext, subNextCue, false);
    const bool subNextShown = !m_subNext->text().isEmpty();
    const bool relayout = m_subNext->isVisibleTo(this) != subNextShown || m_next->text() != nextBefore
                          || (m_fade != nullptr && m_fade->isVisibleTo(this) != (running && progress >= 0));
    m_subNext->setVisible(subNextShown);
    if (m_fade != nullptr)
    {
        m_fade->setVisible(running && progress >= 0);
        m_fade->setValue(qMax(0, progress));
    }

    // The next cue's lasers and their spotters go with it.
    if (nextCue != m_hazardNextCue)
    {
        m_hazardNextCue = nextCue;
        refreshHazards();
    }

    if (cur >= 0)
        m_lastPlayingStep = cur;
    refreshGlance(ch, lid, cur, curSub, standby, loaded, loadedSub, progress, heldDeleted);
    // A pane restyled for its new state puts its lines' old palettes back:
    // the cues' text colours again (nothing to do when they stayed).
    tint(m_now, nowCue, false);
    tint(m_next, nextCue, false);
    tint(m_subNext, subNextCue, false);

    // The cues after NEXT (compact).
    if (!m_upcoming.isEmpty())
    {
        QStringList up;
        // In the order they play: links and loops followed.
        const QList<int> ahead = ch == nullptr || standby < 0 ? QList<int>() : ch->stepsAhead(standby);
        for (int k = 1; k < ahead.count() && up.count() < m_upcomingCount; ++k)
        {
            const int i = ahead.at(k);
            tint(m_upcoming.value(up.count()), st->cueOfStep(lid, i, -1), true);
            up << tr("then %1").arg(cueText(m_doc, ch, lid, i, -1));
        }
        if (up != m_upcomingTexts || relayout)
        {
            m_upcomingTexts = up;
            layoutPanel();
        }
    }
    else if (relayout)
        layoutPanel();

    // Buttons.
    m_go->setEnabled(canGo(m_doc, ch));     // = ch && standby >= 0; a desk's Go lamp reads it too
    // No sub-cues, but hits armed at the cue: Sub GO fires them (in Operate, as every hit).
    const QList<quint32> subHits = subNext >= 0 || m_doc->mode() != Doc::Operate ? QList<quint32>()
                                                                                  : sc->subGoHitsNow(ch);
    m_subGo->setEnabled(subNext >= 0 || !subHits.isEmpty());
    {
        QString tip = tr("Sub GO (⌥⌘↩): the next sub-cue of the cue playing");
        if (!subHits.isEmpty())
        {
            tip = subHits.count() == 1 ? tr("Sub GO (⌥⌘↩): fires hit %1 of this cue").arg(st->hitName(subHits.first()))
                                       : tr("Sub GO (⌥⌘↩): fires this cue's %1 hits in turn").arg(subHits.count());
        }
        if (m_subGo->toolTip() != tip)
            m_subGo->setToolTip(tip);
    }
    m_subBack->setEnabled(running && ch->isSubGoStep(cur) && ch->canSubBack());
    if (m_size == Full)
    {
        /* R1: the sub pair only for a list with sub-cues, or with a cue
           whose hits Sub GO fires. For the whole list, whatever cue is on:
           GO must not move or change size while the list runs. */
        bool subs = false;
        for (int i = 0; ch != nullptr && i < ch->stepsCount() && !subs; ++i)
            subs = ch->isSubGoStep(i);
        m_hasSubCues = subs;
        if (m_subHitsList != lid)
        {
            m_subHitsList = lid;
            m_listHasSubHits = false;
            for (int i = 0; ch != nullptr && i < ch->stepsCount() && !m_listHasSubHits; ++i)
                m_listHasSubHits = !st->subGoChosenHits(st->cueOfStep(lid, i, -1)).isEmpty();
        }
        const bool showSubs = subs || m_listHasSubHits || m_subGo->isEnabled();
        if (m_subGo->isHidden() == showSubs)
        {
            m_subGo->setVisible(showSubs);
            m_subBack->setVisible(showSubs);
        }
    }
    // Stopped partway down: Shift + Back still has somewhere to go.
    m_back->setEnabled(canBack(ch) || (standby >= 0 && standby != ch->firstPlayableStep()));
    refreshMachines(ch);
    m_pause->setEnabled(running);
    m_pause->setText(running && ch->isPaused() ? tr("Resume") : tr("Pause"));
    m_stop->setEnabled(running);
    if (!running && m_stopArm != nullptr && m_stopArm->isActive())
        disarmStop();       // stopped by another route: nothing left to confirm

    int flags = 0;
    if (m_go->isEnabled())
        flags |= FlagGo;
    if (m_subGo->isEnabled())
        flags |= FlagSubGo;
    if (canBack(ch))
        flags |= FlagBack;
    if (m_subBack->isEnabled())
        flags |= FlagSubBack;
    if (running && ch->isPaused())
        flags |= FlagPaused;
    if (running)
        flags |= FlagStop;
    if (standby >= 0 && loadStep(+1) >= 0)
        flags |= FlagLoadNext;
    if (loadStep(-1) >= 0)
        flags |= FlagLoadPrevious;
    if (flags != m_flags)
    {
        m_flags = flags;
        emit statesChanged();
    }
}

QString CueRunner::backTip()
{
    return tr("Back (⌘⇧↩): the cue before the last GO (its sub-cues dropped), past any that follow on by "
              "themselves. Shift + click: back to the beginning, the list's first cue is next and nothing "
              "plays until GO");
}

void CueRunner::refreshMachines(const Chaser *ch)
{
    // What a motor does and what a person is asked to do, said apart.
    auto press = [](const QString &moves, const QString &calls, const QString &what, const QString &asks) {
        QStringList said;
        if (!moves.isEmpty())
            said << what.arg(moves);
        if (!calls.isEmpty())
            said << asks.arg(calls);
        return said.join(QStringLiteral(" · "));
    };
    const StageMachines *machines = m_doc->stageMachines();
    const QString tip = press(machines->backMoves(ch), machines->backCalls(ch),
                              tr("Back moves %1"), tr("Back calls %1"));
    const QString full = tip.isEmpty() ? backTip() : backTip() + QLatin1Char('\n') + tip;
    if (m_back->toolTip() != full)
        m_back->setToolTip(full);
    if (m_machines == nullptr || m_moves == nullptr)
        return;
    refreshHandDone();
    const QString held = machines->held().join(QStringLiteral(" · "));
    const QString go = press(machines->goMoves(ch), machines->goCalls(ch), tr("GO moves %1"), tr("GO calls %1"));
    QStringList presses;
    if (!go.isEmpty())
        presses << go;
    if (!tip.isEmpty())
        presses << tip;
    const QString moves = presses.join(QStringLiteral(" · "));
    for (const auto &line : { qMakePair(m_machines, held), qMakePair(m_moves, moves) })
    {
        if (line.first->text() != line.second)
        {
            line.first->setText(line.second);
            line.first->setToolTip(line.second);
        }
        line.first->setVisible(!held.isEmpty() || !moves.isEmpty());
    }
}

void CueRunner::refreshHandDone()
{
    if (m_handDone == nullptr)
        return;
    // The row keeps its height while the show has any: the list must not jump.
    m_handDone->setVisible(m_doc->stageMachines()->hasHandMoved());
    QList<QPair<quint32, quint32> > calls;      // fixture, serial
    QStringList words;
    for (const StageMachines::HandCall &c : m_doc->stageMachines()->handCalls())
        if (!c.done)
        {
            calls << qMakePair(c.move.fixture, c.serial);
            words << tr("Done: %1 %2").arg(c.move.name, c.move.to);
        }
    // Only a changed row is rebuilt: a button under the finger stays.
    if (calls == m_handCalls && words == m_handWords)
        return;
    m_handCalls = calls;
    m_handWords = words;
    qDeleteAll(m_handDone->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly));
    QHBoxLayout *row = static_cast<QHBoxLayout *>(m_handDone->layout());
    for (int i = 0; i < calls.count(); ++i)
    {
        QToolButton *b = new QToolButton(m_handDone);
        b->setObjectName(QStringLiteral("crHandDone%1").arg(calls.at(i).first));
        b->setText(words.at(i));
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(tr("Press when you see it there, or when the crew says so. Until then it is only "
                         "\"called\". GO never waits for it. The crew station's phone has the same button."));
        const QPair<quint32, quint32> call = calls.at(i);
        connect(b, &QToolButton::clicked, this, [this, call]() {
            m_doc->stageMachines()->confirmHandMove(call.first, call.second);
        });
        row->insertWidget(i, b);
    }
}

QString CueRunner::movesText() const
{
    return m_moves == nullptr ? QString() : m_moves->text();
}

QString CueRunner::machinesText() const
{
    return m_machines == nullptr ? QString() : m_machines->text();
}

void CueRunner::tint(QLabel *label, quint32 cueId, bool dim)
{
    if (label == nullptr)
        return;
    // The theme's (dimmed for the cues after NEXT), else the cue's text
    // colour, made readable on what the label sits on.
    const QWidget *under = label->parentWidget() != nullptr ? label->parentWidget() : this;
    const QPalette base = under->palette();
    QColor c = dim ? AppUtil::quietTextColor(base) : base.color(QPalette::Active, QPalette::WindowText);
    const QString hex = cueId == invalidId() ? QString() : m_doc->showTree()->cueColour(cueId);
    if (!hex.isEmpty())
        c = readableOn(QColor(hex), base.color(QPalette::Window));
    QPalette p = label->palette();
    if (p.color(QPalette::Active, QPalette::WindowText) == c && p.color(QPalette::Inactive, QPalette::WindowText) == c)
        return;
    p.setColor(QPalette::Active, QPalette::WindowText, c);
    p.setColor(QPalette::Inactive, QPalette::WindowText, c);
    label->setPalette(p);
}

QColor CueRunner::textColour(const QString &part) const
{
    const QLabel *l = part == QLatin1String("now") ? m_now
                      : part == QLatin1String("next") ? m_next
                      : part == QLatin1String("subnext") ? m_subNext
                      : part.startsWith(QLatin1String("upcoming")) ? m_upcoming.value(part.mid(8).toInt())
                      : nullptr;
    return l == nullptr ? QColor() : l->palette().color(QPalette::Active, QPalette::WindowText);
}

void CueRunner::refreshHitStrip()
{
    if (m_hitStrip == nullptr)
        return;
    const ShowTreeController *st = m_doc->showTree();
    const bool operate = m_doc->mode() == Doc::Operate;
    const QList<quint32> armed = st->armedHitsNarrowFirst();

    // Only a changed strip is rebuilt: a button under the finger stays.
    // The button mode of a Virtual Console button holding hit @a h, else Toggle.
    auto actionOf = [](quint32 h) {
        for (const VCButton *b : UsedBy::allVcButtons())
            if (b->hits().contains(h))
                return b->action() == VCButton::Flash ? VCButton::Flash : VCButton::Toggle;
        return VCButton::Toggle;
    };
    QString key = operate ? QStringLiteral("O") : QStringLiteral("D");
    for (quint32 h : armed)
        key += QStringLiteral("|%1:%2:%3:%4").arg(h).arg(st->cue(h) != nullptr ? st->cue(h)->name : QString(),
                                                        st->hitColour(h).name())
                   .arg(int(actionOf(h)))
                   + m_doc->programmer()->padRun()->hitKeysNow(h);
    if (key == m_hitStripKey && !m_hitStripKey.isEmpty())
    {
        fitHitStrip();          // the show's hits may have changed: its room
        return;
    }
    m_hitStripKey = key;

    // Out of Operate nothing is held by this strip: a Flash still down lets go.
    if (!operate)
        for (const QPointer<VCButton> &proxy : std::as_const(m_hitProxies))
            if (!proxy.isNull() && proxy->property("stripHeld").toBool())
                letGoProxy(proxy);

    // A proxy whose hit is gone is dropped, letting go first; one whose
    // place ended stays, to let go of what it holds
    // (VCButton::slotShowTreeChanged()). The proxies outlive a rebuild of the
    // strip, so a hit that is on stays on.
    for (auto it = m_hitProxies.begin(); it != m_hitProxies.end();)
    {
        if (it.value().isNull() || st->cue(it.key()) == nullptr)
        {
            letGoProxy(it.value());
            delete it.value();
            it = m_hitProxies.erase(it);
        }
        else
            ++it;
    }

    QLayout *lay = m_hitStrip->layout();
    while (QLayoutItem *item = lay->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    VirtualConsole *vc = VirtualConsole::instance();
    for (quint32 h : armed)
    {
        const ShowTree::Cue *c = st->cue(h);
        if (c == nullptr)
            continue;
        const VCButton::Action action = actionOf(h);
        QPointer<VCButton> proxy = m_hitProxies.value(h);
        if (proxy.isNull() && vc != nullptr)
        {
            if (m_hitHome == nullptr)
            {
                m_hitHome = new QWidget();
                m_hitHome->setObjectName(QStringLiteral("crHitHome"));
            }
            /* A proxy is the strip's, not the show's: a VCButton sets
               itself up through its setters, each marking the show
               modified. A GO that armed a new hit left the show unsaved,
               restarted autosave and, in Design, re-ran the footer's Show
               Review 2 s later -- 0.6 s of the GUI thread on CoupDeGras as
               Fire Spread began (2026-12-17). Made quietly, the show stays
               as it was. */
            const bool wasModified = m_doc->isModified();
            {
                const QSignalBlocker quiet(m_doc);
                proxy = new VCButton(m_hitHome, m_doc);
                proxy->hide();
                proxy->setHit(h);
                if (!wasModified)
                    m_doc->resetModified();
            }
            m_hitProxies.insert(h, proxy);
        }

        QToolButton *b = new QToolButton(m_hitStrip);
        b->setObjectName(QStringLiteral("crHit"));
        b->setProperty("hitId", h);
        // Its button on the game controller, always the same one: "RT + A  H1 Ahhh".
        const QString keys = m_doc->programmer()->padRun()->hitKeysNow(h);
        b->setText(keys.isEmpty() ? st->hitName(h) : tr("%1  %2").arg(st->hitName(h), keys));
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(40);
        b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        const QColor col = st->hitColour(h);
        if (col.isValid())
        {
            /* UX review M6: off (Design), the hit recedes -- its fill 40% of
               the way from the page to its colour -- and its name stays black
               or white on that, never grey on the full colour ("Red Stab"
               was gray on red, 1:1). */
            const QColor page = palette().color(QPalette::Window);
            const qreal k = 0.4;
            const QColor dim = QColor::fromRgbF(page.redF() + (col.redF() - page.redF()) * k,
                                                page.greenF() + (col.greenF() - page.greenF()) * k,
                                                page.blueF() + (col.blueF() - page.blueF()) * k);
            auto ink = [](const QColor &c) { return qGray(c.rgb()) > 140 ? QStringLiteral("black") : QStringLiteral("white"); };
            b->setStyleSheet(QStringLiteral("QToolButton { background: %1; color: %2; border: 3px solid transparent; "
                                            "border-radius: 4px; padding: 2px 10px; }"
                                            "QToolButton[hitOn=\"true\"] { border-color: palette(highlight); font-weight: bold; }"
                                            "QToolButton:disabled { background: %3; color: %4; }")
                                 .arg(col.name(), ink(col), dim.name(), ink(dim)));
        }
        else
            b->setStyleSheet(QStringLiteral("QToolButton { background: palette(button); border: 3px solid palette(midlight); "
                                            "border-radius: 4px; padding: 2px 10px; }"
                                            "QToolButton[hitOn=\"true\"] { border-color: palette(highlight); font-weight: bold; }"));
        b->setEnabled(operate && !proxy.isNull());
        b->setToolTip(operate ? tr("%1, %2: %3").arg(st->hitName(h), st->hitPlace(h),
                                                      action == VCButton::Flash ? tr("held down, plays while pressed")
                                                                                : tr("press to start, press again to turn off"))
                              : tr("Hits fire in Operate."));
        auto showOn = [b, st, h, this]() {
            const Function *f = m_doc->function(st->lookFunction(h));
            const bool on = f != nullptr && f->isRunning();
            b->setProperty("hitOn", on);
            b->style()->unpolish(b);
            b->style()->polish(b);
        };
        if (!proxy.isNull())
        {
            /* The mode is read at the press (a VC button changed since is
               followed), and a Flash is let go of however the press ends:
               the release, the strip rebuilt under it, Design. */
            connect(b, &QToolButton::pressed, proxy, [proxy, actionOf, h]() {
                if (proxy->state() != VCButton::Active)
                    proxy->setAction(actionOf(h));
                // On from elsewhere (the pad, a VC button): the press turns it off.
                if (proxy->action() == VCButton::Toggle && proxy->state() == VCButton::Monitoring)
                    proxy->setState(VCButton::Active);
                proxy->setProperty("stripHeld", proxy->action() == VCButton::Flash);
                proxy->pressFunction();
            });
            connect(b, &QToolButton::released, proxy, [proxy]() {
                if (proxy->property("stripHeld").toBool())
                {
                    proxy->setProperty("stripHeld", false);
                    proxy->letGo();
                }
            });
            connect(b, &QObject::destroyed, proxy, [proxy]() {
                if (proxy->property("stripHeld").toBool())
                {
                    proxy->setProperty("stripHeld", false);
                    proxy->letGo();
                }
            });
            connect(proxy, &VCButton::stateChanged, b, showOn);
            if (Function *f = m_doc->function(st->lookFunction(h)))
            {
                connect(f, &Function::running, b, showOn);
                connect(f, qOverload<quint32>(&Function::stopped), b, showOn);
            }
        }
        showOn();
        lay->addWidget(b);
    }
    m_hitScroll->setVisible(!armed.isEmpty());
    fitHitStrip();
}

/* The strip is as tall as its rows at this width, two rows at most; more
   scroll. (A scroll area does not ask its widget for the height.) */
void CueRunner::fitHitStrip()
{
    if (m_hitScroll == nullptr || m_hitStrip == nullptr)
        return;
    const int row = 46;
    // Hidden, the viewport keeps whatever width it last had: the tab's own.
    const QMargins mg = layout() != nullptr ? layout()->contentsMargins() : QMargins();
    const int w = qMax(1, m_hitScroll->isVisible() ? m_hitScroll->viewport()->width()
                                                   : width() - mg.left() - mg.right() - 4);
    const int h = m_hitStrip->layout()->heightForWidth(w);
    int want = qMin(h > 0 ? h : row, 2 * row + 6);
    /* Its room is kept while the show has any hit, shown or not, as tall as
       all of them would need (two rows at most): the strip coming and going
       from cue to cue never moves GO above it (fix/060-run-tab-stable-layout). */
    const QList<quint32> all = m_doc->showTree()->allHits();
    if (!all.isEmpty())
    {
        const QFontMetrics fm(m_hitStrip->font());
        int line = 0;
        for (quint32 id : all)
            if (m_doc->showTree()->cue(id) != nullptr)
                line += fm.horizontalAdvance(m_doc->showTree()->hitName(id)) + 32 + 6;
        want = qMax(want, line > w ? 2 * row + 6 : row);
    }
    QSizePolicy keep = m_hitScroll->sizePolicy();
    if (keep.retainSizeWhenHidden() != !all.isEmpty())
    {
        keep.setRetainSizeWhenHidden(!all.isEmpty());
        m_hitScroll->setSizePolicy(keep);
    }
    m_hitScroll->setFixedHeight(want + 2);
}

void CueRunner::refreshHitsNow()
{
    if (m_hitsNow == nullptr)
        return;
    const ShowTreeController *st = m_doc->showTree();
    QStringList lines;
    for (const VCButton *b : UsedBy::allVcButtons())
    {
        const QList<quint32> hits = b->hits();
        if (hits.count() < 2)
            continue;
        const quint32 armed = st->armedHit(hits);
        if (armed == ShowTree::invalidId())
            continue;
        QStringList over;
        for (quint32 h : hits)
            if (h != armed && st->isHitArmed(h) && st->hitOverrides(armed, h) && st->cue(h) != nullptr)
                over << st->hitName(h);
        if (!over.isEmpty() && st->cue(armed) != nullptr)
            lines << tr("%1: %2 \u21b3 overrides %3").arg(b->caption().isEmpty() ? tr("button") : b->caption(),
                                                         st->hitName(armed), over.join(QStringLiteral(", ")));
    }
    m_hitsNow->setText(lines.join(QStringLiteral("\n")));
    m_hitsNow->setVisible(!lines.isEmpty());
}

void CueRunner::refresh()
{
    // The cue picked in the list stays picked through a rebuild: Load acts on it.
    const QString picked = pickedRowCue();
    rebuildTree();
    if (!picked.isEmpty() && pickedRowCue().isEmpty() && m_tree != nullptr)
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if (rowCue(*it) == picked)
            {
                m_tree->setCurrentItem(*it);
                break;
            }
    refreshLoadButton();
    updateStates();
    refreshHazards();       // a cue edited: what the next one fires
    refreshRemotes();       // and whom it calls
    refreshResume();
    refreshGoHeld();
}

void CueRunner::refreshGoHeld()
{
    if (m_goHeld == nullptr)
        return;
    const QString text = m_doc->showControl()->heldNotice();
    if (m_goHeld->text() != text)
        m_goHeld->setText(text);
    setMessageShown(m_goHeld, !text.isEmpty());
}

QString CueRunner::goHeldText() const
{
    return m_goHeld != nullptr && isMessageShown(m_goHeld) ? m_goHeld->text() : QString();
}

QString CueRunner::headerText() const
{
    return m_header->text();
}

QString CueRunner::nowText() const
{
    return m_now->text();
}

QString CueRunner::nextText() const
{
    return m_next->text();
}

QString CueRunner::subNextText() const
{
    return m_subNext->text();
}

QAction *CueRunner::modeAction() const
{
    // A kiosk has no way out of Operate on its screen; the chip isn't one.
    // Nor a VC widget being laid out: a click there picks the widget.
    if (!m_interactive || m_doc->isKiosk() || s_modeAction == nullptr || !s_modeAction->isEnabled())
        return nullptr;
    return s_modeAction;
}

QAction *CueRunner::blindAction() const
{
    return m_interactive && s_blindAction != nullptr && s_blindAction->isEnabled() ? s_blindAction.data() : nullptr;
}

void CueRunner::refreshModeTip(const QString &word, bool live, bool rehearsal)
{
    QString tip = rehearsal ? tr("REHEARSAL: the cue lists own the stage and editing is open (one press stops, "
                                 "a double-click goes to a cue).")
                  : live ? tr("LIVE (Operate): the cue lists own the stage.")
                         : tr("DESIGN: build and edit the show; the Show Tree previews what is selected.");
    QAction *a = modeAction();
    if (a != nullptr)
    {
        const QString keys = a->shortcut().toString(QKeySequence::NativeText);
        tip += QLatin1Char(' ') + (live ? tr("Click to go back to Design.") : tr("Click to switch to Operate."));
        if (!keys.isEmpty())
            tip = tr("%1 (%2)").arg(tip, keys);
    }
    if (m_mode->toolTip() == tip)
        return;
    m_mode->setToolTip(tip);
    m_mode->setAccessibleName(tr("Mode: %1").arg(word));
    m_mode->setCursor(a != nullptr ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void CueRunner::refreshBlind()
{
    /* Blind here too: with Run in a window of its own the top bar's button
       and the blue footer are out of sight. What GO does differs by mode
       (docs/design/LIVE_BLIND.md), so the chip says it. */
    const bool muted = m_doc->inputOutputMap()->outputInhibited();
    const bool view = m_doc->mode() == Doc::Operate && s_blindAction != nullptr && s_blindAction->isChecked();
    const bool on = muted || view;
    if (on)
    {
        const QString what = muted ? tr("RIG MUTED") : tr("GO IS LIVE");
        const QString text = m_size == Compact ? tr("BLIND")
                                               : QStringLiteral("%1 <small>%2</small>").arg(tr("BLIND"), what);
        if (m_blind->text() != text)
        {
            m_blind->setText(text);
            m_blind->setAccessibleName(QStringLiteral("%1, %2").arg(tr("BLIND"), what));
            QString tip = muted
                ? tr("Blind: the rig is muted. GO moves the cue list on but does not reach the lights, "
                     "except fixtures set to ignore Blackout; a cue's OSC and MIDI messages still go out. "
                     "With Blind off the lights go to where the list is.")
                : tr("Blind view: the screens show the cue you are editing. GO still changes the stage.");
            if (blindAction() != nullptr)
                tip += QLatin1Char(' ') + tr("Click to turn Blind off.");
            m_blind->setToolTip(tip);
            m_blind->setCursor(blindAction() != nullptr ? Qt::PointingHandCursor : Qt::ArrowCursor);
            m_blind->setStyleSheet(BlindStyle::labelSheet());
        }
        placeBlind();
    }
    if (m_blind->isHidden() == on)
        m_blind->setVisible(on);
}

void CueRunner::placeBlind()
{
    /* The Run tab: in the header while the list's name keeps some room beside
       it, else at the message row's right end, so BLIND never widens a narrow
       window or stops it getting narrower. */
    if (m_head == nullptr || m_blindRow == nullptr)
        return;
    const bool inHead = m_head->indexOf(m_blind) >= 0;
    const int chip = m_blind->sizeHint().width() + m_head->spacing();
    /* In the header it asks for no width of its own: a window snapped narrow
       in one go gets there, and the resize moves the chip. */
    if (inHead)
        m_blind->setMinimumWidth(1);
    m_head->invalidate();
    const int others = m_head->minimumSize().width()
                       - (inHead && !m_blind->isHidden() ? 1 + m_head->spacing() : 0);
    const int nameRoom = 6 * m_blind->fontMetrics().averageCharWidth();
    const bool fits = others + chip + nameRoom <= contentsRect().width();
    if (fits == inHead)
        return;
    if (fits)
    {
        m_blindRow->removeWidget(m_blind);
        m_blind->setMinimumWidth(1);
        m_head->insertWidget(m_head->indexOf(m_header) + 1, m_blind);
    }
    else
    {
        m_head->removeWidget(m_blind);
        m_blind->setMinimumWidth(0);        // its whole words, before a message's
        m_blindRow->addWidget(m_blind, 0, Qt::AlignVCenter);
    }
}

QString CueRunner::blindText() const
{
    return m_blind->isHidden() ? QString() : m_blind->accessibleName();
}

QString CueRunner::modeText() const
{
    return m_mode->text();
}

QString CueRunner::timecodeText() const
{
    TimecodeSource *tc = m_doc->timecodeSource();
    if (tc == nullptr || tc->health() == TimecodeSource::NoSource)
        return tr("TC —");
    const quint32 ms = tc->positionMs();
    const int fps = qMax(1, tc->fps());
    const QString t = QStringLiteral("%1:%2:%3:%4")
                      .arg(ms / 3600000, 2, 10, QLatin1Char('0'))
                      .arg((ms / 60000) % 60, 2, 10, QLatin1Char('0'))
                      .arg((ms / 1000) % 60, 2, 10, QLatin1Char('0'))
                      .arg(int((ms % 1000) * fps / 1000), 2, 10, QLatin1Char('0'));
    return tc->isRunning() ? tr("TC %1").arg(t) : tr("TC %1 hold").arg(t);
}

/****************************************************************************
 * The Run tab at a glance (R1) and the recovery strip (R3)
 ****************************************************************************/

QString CueRunner::onStageName() const
{
    return m_onStageName == nullptr ? QString() : m_onStageName->text();
}

QString CueRunner::onStageCaption() const
{
    return m_onStageCaption == nullptr ? QString() : m_onStageCaption->text();
}

QString CueRunner::standbyName() const
{
    return m_standbyName == nullptr ? QString() : m_standbyName->text();
}

QString CueRunner::standbyCaption() const
{
    return m_standbyCaption == nullptr ? QString() : m_standbyCaption->text();
}

QString CueRunner::standbyInfo() const
{
    return m_standbyInfo == nullptr ? QString() : m_standbyInfo->text();
}

void CueRunner::applyGlanceColours()
{
    if (m_go != nullptr && m_size == Full)
    {
        /* Flat Live fill; disabled, neutral (it looked enabled in green). */
        m_go->setStyleSheet(QStringLiteral("QToolButton#crGo:enabled { background: %1; color: %2; border: none; "
                                           "border-radius: 6px; }"
                                           "QToolButton:disabled { background: palette(button); "
                                           "color: palette(window-text); border: 1px solid palette(mid); }")
                            .arg(StateColours::fill(StateColours::Live).name(),
                                 StateColours::onFill(StateColours::Live).name()));
        refreshGoKey();
    }
    if (m_stop != nullptr && m_size == Full && (m_stopArm == nullptr || !m_stopArm->isActive()))
        m_stop->setStyleSheet(QStringLiteral("QToolButton#crStop { %1 border-radius: 6px; font-weight: bold; }"
                                             "QToolButton#crStop:disabled { border: 1px solid palette(mid); "
                                             "font-weight: normal; }")
                              .arg(StateColours::outlineStyle(StateColours::Risk, 3)));
    // Its word sits higher while the controller's keys are under it.
    int stopKeyRoom = 0;
    if (QLabel *stopKey = padKeyLabel(m_stopAllBtn))
    {
        setInk(stopKey, StateColours::onFill(StateColours::Risk));
        stopKeyRoom = stopKey->text().isEmpty() ? 0 : QFontMetrics(font()).height() - 2;
    }
    if (m_stopAllBtn != nullptr)
        m_stopAllBtn->setStyleSheet(QStringLiteral("QToolButton#crStopAll { %1 border: none; border-radius: 4px; "
                                                   "padding: 0px 18px %2px 18px; }")
                                    .arg(StateColours::chipStyle(StateColours::Risk)).arg(stopKeyRoom));
    if (m_blackoutBtn != nullptr)
        m_blackoutBtn->setStyleSheet(QStringLiteral("QToolButton#crBlackout { padding: 0px 16px; "
                                                    "border: 1px solid palette(mid); border-radius: 4px; }"
                                                    "QToolButton#crBlackout:checked { %1 }")
                                     .arg(StateColours::chipStyle(StateColours::Risk)));
    if (m_onStage != nullptr)
    {
        const QColor fill = StateColours::fill(StateColours::Live);
        const QColor ink = StateColours::onFill(StateColours::Live);
        const bool live = m_onStage->property("live").toBool();
        m_onStage->setStyleSheet(live
            ? QStringLiteral("QFrame#crOnStage { background: %1; border-radius: 6px; }"
                             "QFrame#crOnStage QLabel { color: %2; }"
                             "QFrame#crOnStage QProgressBar { background: %3; border: none; border-radius: 4px; }"
                             "QFrame#crOnStage QProgressBar::chunk { background: %2; border-radius: 4px; }")
                  .arg(fill.name(), ink.name(), fill.darker(160).name())
            : QStringLiteral("QFrame#crOnStage { border: 1px solid palette(mid); border-radius: 6px; }"
                             "QFrame#crOnStage QLabel { color: %1; }")
                  .arg(StateColours::text(StateColours::Muted).name()));
        m_onStageCaption->setStyleSheet(QString());
    }
    if (m_standbyPane != nullptr)
    {
        const bool armed = m_standbyPane->property("armed").toBool();
        m_standbyPane->setStyleSheet(armed
            ? QStringLiteral("QFrame#crStandby { %1 border-radius: 6px; }"
                             "QLabel#crStandbyCaption { color: %2; }")
                  .arg(StateColours::outlineStyle(StateColours::Standby, 3),
                       StateColours::text(StateColours::Standby).name())
            : QStringLiteral("QFrame#crStandby { border: 1px solid palette(mid); border-radius: 6px; }"
                             "QFrame#crStandby QLabel { color: %1; }")
                  .arg(StateColours::text(StateColours::Muted).name()));
    }
    if (m_recoverBar != nullptr)
        m_recoverBar->setStyleSheet(QStringLiteral("QFrame#crRecover { %1 border-radius: 6px; }")
                                    .arg(StateColours::outlineStyle(m_recovery == RecoverBlackout
                                                                    ? StateColours::Risk : StateColours::Standby)));
    if (m_tree != nullptr)
        m_tree->viewport()->update();
}

void CueRunner::refreshGlance(Chaser *ch, quint32 listId, int cur, int curSub, int standby,
                              bool loaded, int loadedSub, int progress, bool heldDeleted)
{
    if (m_onStage == nullptr)
        return;
    if (m_ready != nullptr && m_ready->isHidden() && ReadyLight::instance() != nullptr)
    {
        ReadyLight::instance()->attach(m_ready);
        m_ready->show();
    }
    const bool running = ch != nullptr && ch->isRunning();

    // ON STAGE: the cue, large; its fade under it.
    QString name;
    QString caption = tr("ON STAGE");
    if (!running)
    {
        name = ch == nullptr ? QString() : tr("Nothing on stage");
        caption = tr("STAGE");
    }
    else if (heldDeleted)
        name = tr("A deleted cue, held until GO");
    else
    {
        name = cueText(m_doc, ch, listId, cur, -1);
        if (curSub >= 0)
            name += QStringLiteral(" · ") + cueText(m_doc, ch, listId, cur, curSub);
        if (ch->isPaused())
            caption = tr("ON STAGE · PAUSED");
        else if (!loopText(ch).isEmpty())
            caption = tr("ON STAGE · %1").arg(loopText(ch));
    }
    if (m_onStageName->text() != name)
    {
        m_onStageName->setText(name);
        m_onStageName->setToolTip(name);
    }
    if (m_onStageCaption->text() != caption)
        m_onStageCaption->setText(caption);
    const bool fading = running && progress >= 0 && progress < 100;
    m_onStageFade->setVisible(fading);
    {
        QSizePolicy keep = m_onStageFade->sizePolicy();
        if (!keep.retainSizeWhenHidden())
        {
            keep.setRetainSizeWhenHidden(true);
            m_onStageFade->setSizePolicy(keep);
        }
    }
    m_onStageFade->setValue(qBound(0, progress, 100));

    // STANDBY: what GO plays, its timing and note.
    QString sbName, sbCaption, sbInfo;
    if (ch == nullptr)
        sbCaption = tr("STANDBY");
    else if (standby < 0)
    {
        sbCaption = tr("STANDBY");
        sbName = tr("End of the list");
    }
    else
    {
        int toSub = loaded ? loadedSub : -1;
        sbCaption = loaded ? tr("STANDBY · GO plays this") : tr("NEXT · GO plays this");
        sbName = cueText(m_doc, ch, listId, standby, toSub);
        if (m_tree != nullptr)
            for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            {
                QTreeWidgetItem *item = *it;
                if (item->data(ColCue, RoleSection).toBool() || item->data(ColCue, RoleStep).toInt() != standby
                    || item->data(ColCue, RoleSub).toInt() != toSub)
                    continue;
                QStringList parts;
                if (!item->text(ColTiming).isEmpty())
                    parts << item->text(ColTiming);
                if (!item->text(ColNote).isEmpty())
                    parts << tr("Note: “%1”").arg(item->text(ColNote));
                sbInfo = parts.join(QStringLiteral(" · "));
                break;
            }
    }
    if (m_standbyName->text() != sbName)
    {
        m_standbyName->setText(sbName);
        m_standbyName->setToolTip(sbName);
    }
    if (m_standbyCaption->text() != sbCaption)
        m_standbyCaption->setText(sbCaption);
    if (m_standbyInfo->text() != sbInfo)
    {
        m_standbyInfo->setText(sbInfo);
        m_standbyInfo->setToolTip(sbInfo);
    }

    // The panes' colours follow their state: Live only while a cue plays,
    // the Standby outline only while GO has something to play.
    const bool live = running && !heldDeleted;
    const bool armed = ch != nullptr && standby >= 0;
    if (m_onStage->property("live").toBool() != live || m_standbyPane->property("armed").toBool() != armed
        || !m_onStage->property("styled").toBool())
    {
        m_onStage->setProperty("live", live);
        m_onStage->setProperty("styled", true);
        m_standbyPane->setProperty("armed", armed);
        applyGlanceColours();
    }

    // Disabled GO says why (it looked enabled, greyed green).
    m_go->setAccessibleDescription(canGo(m_doc, ch) ? QString() : tr("Nothing on standby"));
    refreshGoKey();
}

QLabel *CueRunner::makeKeyLabel(QToolButton *button, const QString &name)
{
    QLabel *l = new QLabel(button);
    l->setObjectName(name);
    l->setFont(font());
    l->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    l->setAlignment(Qt::AlignHCenter | Qt::AlignBottom);
    button->installEventFilter(this);
    return l;
}

void CueRunner::placeKeyLabel(QLabel *label)
{
    const QWidget *b = label->parentWidget();
    /* A narrow button (a 700 pixel Run tab): the keys a little smaller,
       never cut. A button not laid out yet is fitted on its resize. */
    QFont f = b->parentWidget()->font();
    f.setPixelSize(QFontInfo(f).pixelSize());
    label->setFont(f);
    if (b->testAttribute(Qt::WA_WState_Created))
        while (label->sizeHint().width() > b->width() - 6 && f.pixelSize() > 9)
        {
            f.setPixelSize(f.pixelSize() - 1);
            label->setFont(f);
        }
    const int h = label->sizeHint().height();
    // Tight in a low button (STOP ALL), so it stays clear of the word.
    label->setGeometry(0, b->height() - h - (b->height() < 90 ? 2 : 6), b->width(), h);
}

void CueRunner::addPadKey(QToolButton *button, PadRun::Action action, const QString &name)
{
    m_padKeys << PadKey { button, makeKeyLabel(button, name), action };
}

QLabel *CueRunner::padKeyLabel(const QToolButton *button) const
{
    for (const PadKey &k : m_padKeys)
        if (k.button == button)
            return k.label;
    return nullptr;
}

void CueRunner::refreshPadKeys()
{
    if (m_goKey == nullptr)
        return;
    const PadRun *run = m_doc->programmer()->padRun();
    for (const PadKey &k : std::as_const(m_padKeys))
    {
        const QString keys = run->keysNow(k.action);
        if (k.label->text() == keys)
            continue;
        k.label->setText(keys);
        placeKeyLabel(k.label);
        if (k.button == m_stopAllBtn)
            applyGlanceColours();
    }
    m_goPadKeys = run->keysNow(PadRun::Go);
    refreshGoKey();
}

void CueRunner::refreshGoKey()
{
    if (m_goKey == nullptr)
        return;
    // Greyed, GO says why instead of its keys.
    const bool can = canGo(m_doc, chaser());
    const QString key = !can ? tr("Nothing on standby")
                      : m_goPadKeys.isEmpty() ? tr("Space")
                      : tr("Space") + QStringLiteral("  \u00B7  ") + m_goPadKeys;
    const QColor ink = can ? StateColours::onFill(StateColours::Live) : palette().color(QPalette::WindowText);
    if (m_goKey->palette().color(m_goKey->foregroundRole()) != ink)
        setInk(m_goKey, ink);
    if (m_goKey->text() == key)
        return;
    m_goKey->setText(key);
    placeKeyLabel(m_goKey);
}

void CueRunner::refreshSpaceGo()
{
    if (m_spaceGo == nullptr)
        return;
    const Qt::ShortcutContext ctx = m_doc->mode() == Doc::Operate ? Qt::WindowShortcut
                                                                  : Qt::WidgetWithChildrenShortcut;
    if (m_spaceGo->context() != ctx)
        m_spaceGo->setContext(ctx);
}

bool CueRunner::isRecoveryShown() const
{
    return m_recoverBar != nullptr && isMessageShown(m_recoverBar);
}

QString CueRunner::recoveryText() const
{
    return isRecoveryShown() ? m_recoverText->text() : QString();
}

void CueRunner::setRecovery(Recovery kind, const QString &text, const QString &action, const QString &cue)
{
    if (m_recoverBar == nullptr)
        return;
    m_recovery = kind;
    m_recoverCue = cue;
    m_recoverText->setText(text);
    m_recoverText->setToolTip(text);
    m_recoverAct->setText(action);
    m_recoverAct->setVisible(!action.isEmpty());
    m_recoverAct->setToolTip(kind == RecoverBlackout
        ? tr("Let the blackout go: the lights come back to the cues running underneath")
        : kind == RecoverStopDesign
        ? tr("Put this cue back on stage to work on. It doesn't run the cue list or move it on.")
        : tr("LOAD it: it waits on standby, nothing plays and the stage stays as it is. GO plays it."));
    applyGlanceColours();
    setMessageShown(m_recoverBar, true);
}

void CueRunner::clearRecovery()
{
    if (m_recoverBar == nullptr || m_recovery == NoRecovery)
        return;
    m_recovery = NoRecovery;
    m_recoverCue.clear();
    setMessageShown(m_recoverBar, false);
}

namespace
{
QString clockNow()
{
    return QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
}
} // namespace

void CueRunner::onCueTaken(int command, quint32 chaserId, int fromStep, int step)
{
    Chaser *ch = chaser();
    if (ch == nullptr || chaserId != ch->id())
        return;
    if (command == ShowControl::Go || command == ShowControl::Load)
    {
        // The way forward taken: what a Stop or a Back offered is done with.
        if (m_recovery == RecoverStop || m_recovery == RecoverBack || m_recovery == RecoverStopAll)
            clearRecovery();
        return;
    }
    if (command != ShowControl::Back || m_doc->mode() != Doc::Operate || fromStep < 0 || fromStep == step)
        return;
    const QString from = cueText(m_doc, ch, listId(), fromStep, -1);
    const QString to = step >= 0 ? cueText(m_doc, ch, listId(), step, -1) : QString();
    const QString fromCue = ch->stepCue(fromStep);
    setRecovery(RecoverBack,
                to.isEmpty() ? tr("Went back from %1 (%2).").arg(from, clockNow())
                             : tr("Went back from %1 to %2 (%3).").arg(from, to, clockNow()),
                fromCue.isEmpty() ? QString() : tr("Load %1 as Standby").arg(fromCue), fromCue);
}

void CueRunner::onListStopped(quint32 chaserId)
{
    if (m_doc->mode() != Doc::Operate)
        return;
    Chaser *ch = chaser();
    if (ch == nullptr || (chaserId != ch->id() && chaserId != UINT_MAX))
        return;
    const int step = m_lastPlayingStep;
    const QString cue = step >= 0 ? ch->stepCue(step) : QString();
    const QString what = step >= 0 ? cueText(m_doc, ch, listId(), step, -1) : QString();
    const bool all = chaserId == UINT_MAX;
    // No place kept (Reset, or over and let go of by the next production's
    // first GO): nothing to bring back, its GO starts from the top.
    if (!all && step >= 0 && m_doc->showControl()->stoppedStep(chaserId) < 0)
        return;
    QString text;
    if (what.isEmpty())
        text = all ? tr("Stopped everything (%1).").arg(clockNow()) : tr("Stopped the list (%1).").arg(clockNow());
    else
        text = all ? tr("Stopped everything at %1 (%2).").arg(what, clockNow())
                   : tr("Stopped at %1 (%2).").arg(what, clockNow());
    // Stop stops in place: its cue is next already. Stop All offers it.
    if (!all && !cue.isEmpty())
        setRecovery(RecoverStop, tr("%1 GO brings it back.").arg(text), QString(), cue);
    else
        setRecovery(all ? RecoverStopAll : RecoverStop, text,
                    cue.isEmpty() ? QString() : tr("Load %1 as Standby").arg(cue), cue);
}

quint32 CueRunner::stoppedCue() const
{
    // The Show Tree's cue, if it has one in edit; else the last one run.
    const ShowTreeController *st = m_doc->showTree();
    if (st->previewedCue() != ShowTree::invalidId())
        return st->previewedCue();
    const CueList *list = st->cueList(listId());
    const Chaser *ch = chaser();
    if (list == nullptr || ch == nullptr || m_lastPlayingStep < 0 || m_lastPlayingStep >= ch->stepsCount())
        return ShowTree::invalidId();
    const QString number = ch->stepCue(m_lastPlayingStep);
    for (int i = 0; i < list->cues.count(); ++i)
        if (st->cueNumber(*list, i) == number)
            return list->cues.at(i).id;
    return ShowTree::invalidId();
}

void CueRunner::onStopHeld(bool on)
{
    if (!on)
    {
        if (m_recovery == RecoverStopDesign)
            clearRecovery();
        return;
    }
    // Operate and Rehearsal have onListStopped()'s line; a compact Run none.
    if (m_doc->mode() != Doc::Design || m_recoverBar == nullptr)
        return;
    const ShowTreeController *st = m_doc->showTree();
    const quint32 cueId = stoppedCue();
    const CueList *list = cueId == ShowTree::invalidId() ? nullptr : st->listOfCue(cueId);
    setRecovery(RecoverStopDesign,
                // Short: a longer line folds behind "+1 More" in a narrow window.
                tr("STOPPED. Click a Show Tree cue, or GO."),
                list == nullptr ? QString() : tr("Show Cue %1").arg(st->cueNumber(*list, list->indexOf(cueId))),
                QString());
    m_recoverText->setToolTip(tr("Everything was stopped at %1. Click a cue in the Show Tree to show it on stage "
                                 "and work on it, or press GO to run the cue list.").arg(clockNow()));
}

void CueRunner::showStoppedCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cueId = stoppedCue();
    if (cueId == ShowTree::invalidId() || m_doc->mode() != Doc::Design)
        return;
    // Its own pick leaves the stage with this tab; the Show Tree's is its own.
    if (st->previewedCue() != cueId)
        m_pickedCue = cueId;
    st->pickCue(cueId);
}

void CueRunner::onBlackoutChanged(bool on)
{
    if (on && m_doc->mode() == Doc::Operate)
        setRecovery(RecoverBlackout, tr("BLACKOUT: every light at zero."), tr("Blackout Off"), QString());
    else if (!on && m_recovery == RecoverBlackout)
        clearRecovery();
}

/* S (docs/design/STUDENT_STAGE.md): the Rig Overview's picture beside the
   list at Student level, so a GO is seen without a window to find. */
void CueRunner::syncStagePane()
{
    if (m_size != Full || m_midRow == nullptr)
        return;
    /* Student: always, as the way to see what a click did. Above it, on a
       window with room to spare (the owner, 2026-12-23), with a button to
       put it away: it draws the live rig, which costs the show computer. */
    const bool student = StagePane::wantedAtThisLevel();
    const bool room = width() >= kStageWidth && height() >= kStageHeight;
    const bool on = QSettings().value(QStringLiteral(SETTINGS_RUN_STAGE), true).toBool();
    if (m_stageBtn != nullptr)
    {
        m_stageBtn->setVisible(!student && room);
        m_stageBtn->setChecked(on);
    }
    const bool want = student || (room && on);
    if (want && m_stagePane == nullptr)
    {
        m_stagePane = new StagePane(m_doc, this);
        // After the list (and its empty state): list and stage share the row.
        m_midRow->insertWidget(m_midRow->indexOf(m_empty) + 1, m_stagePane, 1);
        connect(m_stagePane, &StagePane::popOutRequested, this, []() {
            if (Monitor *mon = Monitor::instance())
                mon->showStageOverview();
        });
    }
    if (m_stagePane != nullptr)
        m_stagePane->setVisible(want);
}
