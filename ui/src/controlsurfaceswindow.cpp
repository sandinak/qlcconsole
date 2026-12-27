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
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QTimer>
#include <QHBoxLayout>
#include <QSettings>
#include <QTabBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "controlsurfaceswindow.h"
#include "apputil.h"
#include "controlsurfaceboards.h"
#include "controlsurfacespanel.h"
#include "controllertestpanel.h"
#include "controlmappanel.h"
#include "inputoutputmanager.h"
#include "surfacemap.h"
#include "surfacekeyline.h"
#include "inputoutputmap.h"
#include "controlmap.h"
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
    , m_doc(doc)
{
    setObjectName(QStringLiteral("controlSurfacesWindow"));
    setWindowTitle(tr("Control Surfaces"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-control-surfaces-window"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);

    /* All Surfaces: what is not one board's. The panel puts its two pages into
       these tabs; they are one page here (Options), with only the rows a
       board's own page or the list does not have. */
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("controlSurfacesTabs"));
    /* No document mode, here or on a board's tabs: that strip is as wide as
       the window with its tabs at the left, and macOS draws it in its own
       colours. */
    m_panel = new ControlSurfacesPanel(doc, nullptr, ControlSurfacesPanel::Window, m_tabs);
    for (const char *key : { "map", "estop", "encoder", "pmj", "feedback", "setup", "pads", "devices" })
        m_panel->hideRow(QString::fromLatin1(key));
    QWidget *allOptions = new QWidget;
    allOptions->setObjectName(QStringLiteral("controlSurfacesAllOptions"));
    QVBoxLayout *allLay = new QVBoxLayout(allOptions);
    allLay->setContentsMargins(0, 6, 0, 0);
    if (QLabel *press = m_panel->pressAnyLabel())
        allLay->addWidget(press);
    QWidget *optionsPage = m_tabs->widget(0);
    QWidget *jobsPage = m_tabs->widget(1);
    m_tabs->clear();
    for (QWidget *page : { jobsPage, optionsPage })
    {
        allLay->addWidget(page);
        page->show();
    }
    allLay->addStretch(1);
    m_roles = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::RolesOnly);
    m_hazards = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::HazardsOnly);
    QWidget *desk = new QWidget;
    desk->setObjectName(QStringLiteral("controlSurfacesDeskPage"));
    QVBoxLayout *deskLay = new QVBoxLayout(desk);
    deskLay->setContentsMargins(0, 0, 0, 0);
    deskLay->addWidget(m_roles);
    deskLay->addWidget(m_hazards);
    deskLay->addStretch(1);
    m_map = new ControlMapPanel(doc);
    m_tabs->addTab(scrolled(desk, QStringLiteral("controlSurfacesRolesScroll"), m_tabs), tr("GO, STOP and Hazards"));
    m_tabs->addTab(scrolled(m_map, QStringLiteral("controlSurfacesMapScroll"), m_tabs), tr("Control Map"));
    m_tabs->addTab(scrolled(allOptions, QStringLiteral("controlSurfacesOptionsScroll"), m_tabs), tr("Options"));

    // The surfaces, and the one picked.
    m_boards = new ControlSurfaceBoards(doc);
    SurfaceMaps *maps = m_panel->surfaceMaps();
    maps->setOptionHosts(m_boards->showOptions(), m_boards->computerOptions());
    maps->setBoardPicker(true);
    QWidget *detail = new QWidget(m_boards);
    detail->setObjectName(QStringLiteral("controlSurfaceBoardsDetail"));
    QVBoxLayout *detailLay = new QVBoxLayout(detail);
    detailLay->setContentsMargins(0, 0, 0, 0);
    m_boardTabs = new QTabWidget(detail);
    m_boardTabs->setObjectName(QStringLiteral("controlSurfaceBoardTabs"));
    QWidget *keys = new QWidget;
    keys->setObjectName(QStringLiteral("controlSurfaceKeysPage"));
    QVBoxLayout *keysLay = new QVBoxLayout(keys);
    keysLay->setContentsMargins(0, 0, 0, 0);
    keysLay->addWidget(m_panel->mapPage());
    m_unmapped = new QLabel(tr("There is no drawing of this board yet. What its keys do is in Key List."), keys);
    m_unmapped->setObjectName(QStringLiteral("controlSurfaceBoardsUnmapped"));
    m_unmapped->setWordWrap(true);
    AppUtil::setThemedText(m_unmapped);
    keysLay->addWidget(m_unmapped);
    keysLay->addStretch(1);
    m_unmapped->hide();
    m_keyList = new ControlMapPanel(doc);
    m_keyList->setBoard(0xFFFFFFFF);
    m_boardTabs->addTab(scrolled(keys, QStringLiteral("controlSurfacesBoardsScroll"), m_boardTabs), tr("Keys"));
    m_boardTabs->addTab(m_keyList, tr("Key List"));
    m_boardTabs->addTab(scrolled(m_boards->optionsPage(), QStringLiteral("controlSurfacesBoardOptionsScroll"), m_boardTabs),
                        tr("Options"));
    m_boards->optionsPage()->show();
    detailLay->addWidget(m_boardTabs, 1);
    m_keyLine = new SurfaceKeyLine(maps, detail);
    detailLay->addWidget(m_keyLine);

    QWidget *keyboard = new QWidget(m_boards);
    keyboard->setObjectName(QStringLiteral("controlSurfacesKeyboardPage"));
    QVBoxLayout *keyboardLay = new QVBoxLayout(keyboard);
    keyboardLay->setContentsMargins(0, 0, 0, 0);
    QLabel *keyboardHead = new QLabel(QStringLiteral("<b>%1</b><br>%2").arg(tr("Computer Keyboard").toHtmlEscaped(),
        tr("The keys of this computer that fire something in the show. To add one, right-click a cue list, cue or "
           "hit in the Show Tree, choose Assign to Control…, and press the key.").toHtmlEscaped()), keyboard);
    keyboardHead->setWordWrap(true);
    keyboardLay->addWidget(keyboardHead);
    m_keyboard = new ControlMapPanel(doc);
    m_keyboard->setBoard(ControlMap::KeyboardUniverse);
    keyboardLay->addWidget(m_keyboard, 1);
    m_boards->setDetail(detail);
    m_boards->setAllDetail(m_tabs, keyboard);

    connect(m_boards, &ControlSurfaceBoards::boardSelected, this, &ControlSurfacesWindow::showPicked);
    // The drawings were made again: the list reads the new one.
    connect(maps, &SurfaceMaps::rebuilt, this, [this, maps]() {
        if (m_universe != UINT_MAX)
            m_keyList->setBoard(m_universe, maps->view(m_universe));
    });
    // A key picked in the list is the drawing's, and the line's under both.
    connect(m_keyList, &ControlMapPanel::keyPicked, this, [this, maps](quint32 channel) {
        if (SurfaceMapView *view = maps->view(m_universe))
            view->setSelected(channel);
    });
    // One pressed or moved on the board itself: picked, so its job is read by pressing it.
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged, this,
            [this, maps](quint32 universe, quint32 channel, uchar value) {
        if (!isVisible() || value == 0 || universe != m_universe || currentTab() != BoardsTab)
            return;
        SurfaceMapView *view = maps->view(universe);
        const int i = view != nullptr ? view->layout().indexOf(channel & 0xFFFF) : -1;
        if (i >= 0 && view->selected() != view->layout().controls().at(i).channel)
            view->setSelected(view->layout().controls().at(i).channel);
    });
    connect(m_boardTabs, &QTabWidget::currentChanged, this, [this](int index) {
        m_keyLine->setVisible(index != m_boardTabs->count() - 1 && !m_unmapped->isVisibleTo(m_unmapped->parentWidget()));
    });
    m_boards->refresh();      // the board already picked says so now that this is listening
    // The Control Map is on All Surfaces; the web page and the patch are in Connections.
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
    connect(m_boards, &ControlSurfaceBoards::feedbackRequested, this, [this](quint32 universe) {
        m_panel->patchFeedbackFor(QList<quint32>() << universe);
        m_boards->refresh();
    });
    connect(m_panel, &ControlSurfacesPanel::patchFeedbackRequested, this, [](quint32 universe) {
        if (InputOutputManager *io = InputOutputManager::instance())
            io->patchFeedback(universe);
    });
    // A new key: the old window's tabs were others.
    m_tabs->setCurrentIndex(qBound(0, QSettings().value(QStringLiteral("controlSurfacesWindow/allTab"), 0).toInt(), 2));
    connect(m_tabs, &QTabWidget::currentChanged, this, [](int index) {
        QSettings().setValue(QStringLiteral("controlSurfacesWindow/allTab"), index);
    });
    lay->addLayout(searchRow());
    lay->addWidget(m_panel);
    lay->addWidget(m_boards, 1);
    // Tab goes from the search down; the window opens on the list, so ↑ ↓ pick a surface.
    setTabOrder(m_search, m_boards->tree());
    m_boards->tree()->setFocus(Qt::OtherFocusReason);
    QDialogButtonBox *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::close);
    lay->addWidget(close);
    // As large as the screen allows (a 1024x640 screen less a title bar and a dock), up to a roomy window.
    const QRect avail = QGuiApplication::primaryScreen() != nullptr ? QGuiApplication::primaryScreen()->availableGeometry()
                                                                    : QRect(0, 0, 1024, 640);
    resize(sizeHint().expandedTo(QSize(1100, 760)).boundedTo(QSize(qMin(1100, avail.width() - 40),
                                                                    qMin(760, avail.height() - 110))));
}

QLayout *ControlSurfacesWindow::searchRow()
{
    QHBoxLayout *find = new QHBoxLayout();
    m_search = new JumpSearch(this);
    m_search->setObjectName(QStringLiteral("controlSurfacesSearch"));
    m_search->setPlaceholderText(tr("Search the boards' jobs…"));
    m_search->setAccessibleName(tr("Search the boards' jobs"));
    m_search->setToolTip(tr("Find the control that does a job (Blind, Hazard hold), on any board, plugged in or not, "
                            "and in any of its modes, or what moves a fixture or DMX address (3.45). ↑ ↓ move through "
                            "the matches, Return shows one on its board, Esc clears it. It only looks: nothing is "
                            "pressed."));
    m_search->setMinimumWidth(220);
    m_search->setMaximumWidth(320);
    m_found = new QLabel(this);
    m_found->setObjectName(QStringLiteral("controlSurfacesFound"));
    m_found->setWordWrap(true);
    m_found->setTextFormat(Qt::PlainText);
    find->addWidget(m_search, 1);
    find->addWidget(m_found, 2);
    m_search->setFinder([this](const QString &text) {
        ControlSearch search(m_doc, text);
        m_matches = search.controls(m_panel->surfaceMaps()->views());
        QList<JumpSearch::Row> rows;
        for (ControlSearch::BoardMatch &m : m_matches)
        {
            // Where it is, as the list on the left calls it.
            const QString listed = m_boards->nameOf(m.universe);
            if (!listed.isEmpty())
                m.where = listed;
            rows << JumpSearch::Row{ m.name, m.needs.isEmpty() ? m.what : tr("%1 (%2)").arg(m.what, m.needs),
                                     m.where };
        }
        return rows;
    });
    connect(m_search, &JumpSearch::picked, this, [this](int row) {
        if (row >= 0 && row < m_matches.size())
            goToControl(m_matches.at(row));
    });
    connect(m_search, &JumpSearch::finished, this, [this]() { m_boards->tree()->setFocus(Qt::OtherFocusReason); });
    connect(m_search, &QLineEdit::textEdited, m_found, &QLabel::clear);
    QShortcut *findKey = new QShortcut(QKeySequence::Find, this);
    connect(findKey, &QShortcut::activated, this, [this]() {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
    return find;
}

void ControlSurfacesWindow::goToControl(const ControlSearch::BoardMatch &match)
{
    const QString job = tr("%1 on %2: %3").arg(match.name, match.where, match.what);
    m_found->setText(match.needs.isEmpty() ? job : tr("%1 (%2)").arg(job, match.needs));
    const bool trigger = match.kind == ControlOwners::Trigger || match.kind == ControlOwners::EmergencyStop;
    if (match.universe == ControlMap::KeyboardUniverse)
    {
        m_boards->pickPlace(ControlSurfaceBoards::ComputerKeyboard);
        m_keyboard->showKey(match.universe, match.channel);
        return;
    }
    if (!match.drawn)
    {
        // No drawing to ring it on: its row in its board's Key List, else where it is set up.
        if (trigger && m_boards->selectUniverse(match.universe))
        {
            m_boardTabs->setCurrentWidget(m_keyList);
            m_keyList->showKey(match.universe, match.channel);
        }
        else if (trigger)
        {
            showTab(ControlMapTab);
            m_map->showKey(match.universe, match.channel);
        }
        else if (match.kind == ControlOwners::Desk && match.role >= 0)
            showTab(match.role >= int(DeskRecord::HazardHold) ? HazardsTab : DeskRolesTab);
        else
            showTab(JobsTab);
        return;
    }
    if (!m_boards->selectUniverse(match.universe))
        return;
    m_boardTabs->setCurrentIndex(0);        // Keys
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
       Options line is left from before. */
    if (m_panel->isDetached())
    {
        m_panel->attach();
        m_panel->refresh();
    }
    noDefaultButton();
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

void ControlSurfacesWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
    {
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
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

void ControlSurfacesWindow::showPicked(quint32 universe, bool plugged)
{
    Q_UNUSED(plugged)
    m_universe = universe;
    SurfaceMaps *maps = m_panel->surfaceMaps();
    const bool drawn = universe != UINT_MAX && maps->showBoard(universe);
    m_panel->mapPage()->setVisible(drawn);
    m_unmapped->setVisible(!drawn);
    m_keyList->setBoard(universe, drawn ? maps->view(universe) : nullptr);
    m_keyLine->setBoard(universe);
    m_keyLine->setVisible(drawn && m_boardTabs->currentIndex() != m_boardTabs->count() - 1);
    noDefaultButton();
}

void ControlSurfacesWindow::noDefaultButton()
{
    // Not a dialog opened from here: its own buttons are its own.
    for (QPushButton *b : findChildren<QPushButton *>())
        if (b->window() == this)
            b->setAutoDefault(false);
}

void ControlSurfacesWindow::showTab(Tab tab)
{
    if (tab == BoardsTab)
    {
        m_boards->pickPlace(ControlSurfaceBoards::OneSurface);
        return;
    }
    m_boards->pickPlace(ControlSurfaceBoards::AllSurfaces);
    m_tabs->setCurrentIndex(tab == ControlMapTab ? 1 : tab == JobsTab || tab == OptionsTab ? 2 : 0);
    // The hazard keys are under GO, Back, STOP and the Grand Master.
    if (tab == HazardsTab || tab == DeskRolesTab)
        if (QScrollArea *scroll = findChild<QScrollArea *>(QStringLiteral("controlSurfacesRolesScroll")))
        {
            scroll->widget()->layout()->activate();
            scroll->verticalScrollBar()->setValue(tab == HazardsTab ? m_hazards->y() : 0);
        }
}

ControlSurfacesWindow::Tab ControlSurfacesWindow::currentTab() const
{
    if (m_boards->place() != ControlSurfaceBoards::AllSurfaces)
        return BoardsTab;
    return m_tabs->currentIndex() == 1 ? ControlMapTab : m_tabs->currentIndex() == 2 ? OptionsTab : DeskRolesTab;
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

bool ControlSurfacesWindow::openBoardOf(Doc *doc, QWidget *parent, const QString &identity)
{
    return open(doc, parent, BoardsTab)->boards()->selectIdentity(identity);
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
