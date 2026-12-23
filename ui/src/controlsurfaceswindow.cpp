/*
  Q Light Controller Plus - qlcconsole
  controlsurfaceswindow.cpp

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

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHideEvent>
#include <QShowEvent>
#include <QScreen>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>
#include <QHBoxLayout>
#include <QSettings>
#include <QTabBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "controlsurfacespanel.h"
#include "controllertestpanel.h"
#include "controlmappanel.h"
#include "inputoutputmanager.h"
#include "surfacemap.h"
#include "deskrecord.h"
#include "jumpsearch.h"
#include <QLabel>
#include <climits>
#include "desksetuppanel.h"
#include "doc.h"

namespace
{
QScrollArea *scrolled(QWidget *page, const QString &name, QWidget *parent)
{
    // Each tab scrolls, so the window fits a 1024x640 screen whatever a show holds.
    QScrollArea *s = new QScrollArea(parent);
    s->setObjectName(name);
    s->setFrameShape(QFrame::NoFrame);
    s->setWidgetResizable(true);
    // A page wider than a small screen scrolls, never cuts a button off.
    s->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    s->setWidget(page);
    return s;
}
}

ControlSurfacesWindow::ControlSurfacesWindow(Doc *doc, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("controlSurfacesWindow"));
    setWindowTitle(tr("Control Surfaces"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-control-surfaces-window"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("controlSurfacesTabs"));
    m_tabs->setDocumentMode(true);
    /* The panel is this window's own copy of the rows that read the show
       (Triggers and Jobs, Board Options): it puts its two pages into these
       tabs and hands its map page to the Boards tab. */
    m_panel = new ControlSurfacesPanel(doc, nullptr, ControlSurfacesPanel::Window, m_tabs);
    m_boards = new ControlSurfaceBoards(doc);
    m_roles = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::RolesOnly);
    m_hazards = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::HazardsOnly);
    // The panel's pages are on the tabs: scroll each, and name the tabs in this window's order.
    for (int i = m_tabs->count() - 1; i >= 0; --i)
    {
        QWidget *page = m_tabs->widget(i);
        const QString text = m_tabs->tabText(i);
        m_tabs->removeTab(i);
        m_tabs->insertTab(i, scrolled(page, page->objectName() + QStringLiteral("Scroll"), m_tabs), text);
    }
    m_tabs->insertTab(0, scrolled(m_boards, QStringLiteral("controlSurfacesBoardsScroll"), m_tabs), tr("Boards"));
    m_tabs->tabBar()->moveTab(2, 1);      // Triggers and Jobs before Board Options: what does what first
    m_map = new ControlMapPanel(doc);
    m_tabs->insertTab(1, scrolled(m_map, QStringLiteral("controlSurfacesMapScroll"), m_tabs), tr("Control Map"));
    m_tabs->addTab(scrolled(m_roles, QStringLiteral("controlSurfacesRolesScroll"), m_tabs), tr("Desk Roles"));
    m_tabs->addTab(scrolled(m_hazards, QStringLiteral("controlSurfacesHazardsScroll"), m_tabs), tr("Hazards"));
    // The board picked is shown the way the footer's chip shows it: its map, jobs and options.
    SurfaceMaps *maps = m_panel->surfaceMaps();
    maps->setBoardPicker(true);
    QWidget *detail = new QWidget(m_boards);
    detail->setObjectName(QStringLiteral("controlSurfaceBoardsDetail"));
    QVBoxLayout *detailLay = new QVBoxLayout(detail);
    detailLay->setContentsMargins(0, 0, 0, 0);
    detailLay->addWidget(m_panel->mapPage());
    QLabel *unmapped = new QLabel(detail);
    unmapped->setObjectName(QStringLiteral("controlSurfaceBoardsUnmapped"));
    unmapped->setWordWrap(true);
    unmapped->setStyleSheet(QStringLiteral("color: gray;"));
    detailLay->addWidget(unmapped);
    detailLay->addStretch(1);
    unmapped->hide();
    m_boards->setDetail(detail);
    auto onPick = [this, maps, unmapped](quint32 universe, bool plugged) {
        unmapped->hide();
        const bool drawn = universe != UINT_MAX && maps->showBoard(universe);
        m_panel->mapPage()->setVisible(drawn);
        if (!drawn)
        {
            unmapped->setText(universe == UINT_MAX
                ? tr("Not set up yet. Set Up gives this board the layout picked: its map, jobs and "
                     "options show here.")
                : plugged ? tr("There is no drawing of this board yet. What its controls do is in Triggers and Jobs.")
                          : tr("Not plugged in here. Plug it in to see its map; Remove takes it out of this show."));
            unmapped->show();
        }
    };
    connect(m_boards, &ControlSurfaceBoards::boardSelected, this, onPick);
    connect(m_boards, &ControlSurfaceBoards::noBoard, this, [this, unmapped]() { unmapped->hide(); m_panel->mapPage()->hide(); });
    // A game controller: its own page (jobs, test); no board map under it.
    connect(m_boards, &ControlSurfaceBoards::controllerSelected, this, [this, unmapped]() {
        unmapped->hide();
        m_panel->mapPage()->hide();
    });
    m_boards->refresh();      // the board already picked says so to the map now that it is listening
    // The Control Map is this window's own tab; the web page and the patch are in Connections.
    connect(m_panel, &ControlSurfacesPanel::setUpRequested, this, [this](const QString &key) {
        if (key == QLatin1String("map") || key == QLatin1String("estop") || key == QLatin1String("encoder"))
        {
            showControlMap(key);
            return;
        }
        if (InputOutputManager *io = InputOutputManager::instance())
            io->setUpSurface(key, m_panel);     // its dialog over this window; these rows read again
    });
    // A board not here: Connections, on its universe's input (plug it in, or the port it is on).
    connect(m_boards, &ControlSurfaceBoards::patchRequested, this, [](quint32 universe) {
        if (InputOutputManager *io = InputOutputManager::instance())
            io->patchInput(universe);
    });
    connect(m_panel, &ControlSurfacesPanel::patchFeedbackRequested, this, [](quint32 universe) {
        if (InputOutputManager *io = InputOutputManager::instance())
            io->patchFeedback(universe);
    });
    m_tabs->setCurrentIndex(qBound(0, QSettings().value(QStringLiteral("controlSurfacesWindow/tab3"), 0).toInt(), int(HazardsTab)));
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
        QSettings().setValue(QStringLiteral("controlSurfacesWindow/tab3"), index);
        // A controller's test takes the pad: it ends when its page is out of sight.
        if (index != int(BoardsTab))
            m_boards->stopTest();
    });
    QHBoxLayout *find = new QHBoxLayout();
    m_search = new JumpSearch(this);
    m_search->setObjectName(QStringLiteral("controlSurfacesSearch"));
    m_search->setPlaceholderText(tr("Search the boards' jobs…"));
    m_search->setAccessibleName(tr("Search the boards' jobs"));
    m_search->setToolTip(tr("Find the control that does a job (Blind, Hazard hold), on any board and in any of its "
                            "modes, or what moves a fixture or DMX address (3.45). ↑ ↓ move through the matches, "
                            "Return shows one on its board, Esc clears it. It only looks: nothing is pressed."));
    m_search->setMinimumWidth(220);
    m_search->setMaximumWidth(320);
    m_found = new QLabel(this);
    m_found->setObjectName(QStringLiteral("controlSurfacesFound"));
    m_found->setWordWrap(true);
    m_found->setTextFormat(Qt::PlainText);
    find->addWidget(m_search, 1);
    find->addWidget(m_found, 2);
    m_search->setFinder([this, doc](const QString &text) {
        ControlSearch search(doc, text);
        m_matches = search.controls(m_panel->surfaceMaps()->views());
        QList<JumpSearch::Row> rows;
        for (const ControlSearch::BoardMatch &m : std::as_const(m_matches))
            rows << JumpSearch::Row{ m.name, m.needs.isEmpty() ? m.what : tr("%1 (%2)").arg(m.what, m.needs),
                                     m.where };
        return rows;
    });
    connect(m_search, &JumpSearch::picked, this, [this](int row) {
        if (row >= 0 && row < m_matches.size())
            goToControl(m_matches.at(row));
    });
    connect(m_search, &JumpSearch::finished, this, [this]() { m_tabs->setFocus(Qt::OtherFocusReason); });
    connect(m_search, &QLineEdit::textEdited, m_found, &QLabel::clear);
    QShortcut *findKey = new QShortcut(QKeySequence::Find, this);
    connect(findKey, &QShortcut::activated, this, [this]() {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
    lay->addLayout(find);
    lay->addWidget(m_panel);
    lay->addWidget(m_tabs, 1);
    QDialogButtonBox *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::close);
    lay->addWidget(close);
    // As large as the screen allows (a 1024x640 screen less a title bar and a dock), up to a roomy window.
    const QRect avail = QGuiApplication::primaryScreen() != nullptr ? QGuiApplication::primaryScreen()->availableGeometry()
                                                                    : QRect(0, 0, 1024, 640);
    resize(sizeHint().expandedTo(QSize(760, 460)).boundedTo(QSize(qMin(980, avail.width() - 40),
                                                                    qMin(700, avail.height() - 110))));
}

void ControlSurfacesWindow::goToControl(const ControlSearch::BoardMatch &match)
{
    const QString job = tr("%1 on %2: %3").arg(match.name, match.where, match.what);
    m_found->setText(match.needs.isEmpty() ? job : tr("%1 (%2)").arg(job, match.needs));
    if (!match.drawn)
    {
        // No drawing to ring it on: the tab that sets it up.
        const bool desk = match.kind == ControlOwners::Desk && match.role >= 0;
        showTab(desk ? (match.role >= int(DeskRecord::HazardHold) ? HazardsTab : DeskRolesTab)
                     : match.kind == ControlOwners::Trigger ? ControlMapTab : JobsTab);
        return;
    }
    showTab(BoardsTab);
    m_boards->selectUniverse(match.universe);
    SurfaceMapView *view = m_panel->surfaceMaps()->view(match.universe);
    if (view == nullptr)
        return;
    view->setSelected(match.channel);
    /* The board was hidden until now: its place is known once its page is
       laid out. */
    QTimer::singleShot(0, view, [this, view, channel = match.channel]() {
        QScrollArea *scroll = findChild<QScrollArea *>(QStringLiteral("controlSurfacesBoardsScroll"));
        if (scroll == nullptr || scroll->widget() == nullptr || !scroll->widget()->isAncestorOf(view))
            return;
        const QRect at = view->cellRect(channel);
        const QPoint middle = view->mapTo(scroll->widget(), at.center());
        scroll->ensureVisible(middle.x(), middle.y(), at.width() / 2 + 40, at.height() / 2 + 40);
    });
}

void ControlSurfacesWindow::showEvent(QShowEvent *event)
{
    /* Its pages were shown before this window hears it, while the panel
       still stopped reading: attach, then read every row now, so no
       Triggers and Jobs or Board Options line is left from before. */
    if (m_panel->isDetached())
    {
        m_panel->attach();
        m_panel->refresh();
    }
    QDialog::showEvent(event);
}

void ControlSurfacesWindow::hideEvent(QHideEvent *event)
{
    // Closed: it waits to be deleted, and the show may go first.
    if (!event->spontaneous())
    {
        m_panel->detach();
        m_boards->stopTest();       // the pad is the runner's again at once
    }
    QDialog::hideEvent(event);
}

void ControlSurfacesWindow::showControlMap(const QString &key)
{
    showTab(ControlMapTab);
    QWidget *to = key == QLatin1String("estop") ? static_cast<QWidget *>(m_map->stopButton())
                : key == QLatin1String("encoder") ? static_cast<QWidget *>(m_map->encoderBox())
                : static_cast<QWidget *>(m_map->table());
    if (QScrollArea *scroll = findChild<QScrollArea *>(QStringLiteral("controlSurfacesMapScroll")))
        scroll->ensureWidgetVisible(to);
    if (key == QLatin1String("estop"))
        m_map->stopButton()->setFocus();
}

void ControlSurfacesWindow::showTab(Tab tab)
{
    m_tabs->setCurrentIndex(int(tab));
}

ControlSurfacesWindow *ControlSurfacesWindow::open(Doc *doc, QWidget *parent, int tab)
{
    static QPointer<ControlSurfacesWindow> s_open;
    QWidget *top = parent != nullptr ? parent->window() : nullptr;
    // Asked from inside the window itself (a map's Learn…): this one, never a second.
    if (ControlSurfacesWindow *self = qobject_cast<ControlSurfacesWindow *>(top))
    {
        if (tab >= 0)
            self->showTab(Tab(tab));
        self->raise();
        return self;
    }
    // A window just closed is waiting to be deleted: never raised again, only replaced.
    if (s_open != nullptr && !s_open->isVisible())
    {
        s_open->hide();
        delete s_open;
    }
    if (s_open != nullptr && s_open->parentWidget() == top)
    {
        if (tab >= 0)
            s_open->showTab(Tab(tab));
        s_open->show();
        s_open->raise();
        s_open->activateWindow();
        return s_open;
    }
    delete s_open;
    ControlSurfacesWindow *w = new ControlSurfacesWindow(doc, top);
    w->setAttribute(Qt::WA_DeleteOnClose);
    if (tab >= 0)
        w->showTab(Tab(tab));
    s_open = w;
    w->show();
    w->raise();
    w->activateWindow();
    return w;
}

ControlSurfacesWindow *ControlSurfacesWindow::openBoard(Doc *doc, QWidget *parent, quint32 universe)
{
    ControlSurfacesWindow *w = open(doc, parent, BoardsTab);
    if (universe != UINT_MAX)
        w->boards()->selectUniverse(universe);
    return w;
}

ControlSurfacesWindow *ControlSurfacesWindow::openController(Doc *doc, QWidget *parent,
                                                             const QString &plugin, const QString &device)
{
    ControlSurfacesWindow *w = open(doc, parent, BoardsTab);
    w->boards()->refresh();     // one switched on just now is listed
    if (w->boards()->selectController(plugin, device))
        w->boards()->startTest();
    return w;
}

ControllerTestPanel *ControlSurfacesWindow::controllerTest() const
{
    return m_boards->controllerTest();
}

ControlSurfacesWindow *ControlSurfacesWindow::openControlMap(Doc *doc, QWidget *parent, const QString &key)
{
    ControlSurfacesWindow *w = open(doc, parent, ControlMapTab);
    w->showControlMap(key);
    return w;
}
