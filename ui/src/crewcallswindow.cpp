/*
  Q Light Controller Plus - qlcconsole
  crewcallswindow.cpp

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

#include <QStyledItemDelegate>
#include <QSignalBlocker>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QScrollBar>
#include <QShortcut>
#include <QKeyEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPointer>
#include <QLabel>
#include <QMenu>
#include <QSet>
#include <functional>
#include <algorithm>
#include <QMap>

#include "crewcallswindow.h"
#include "crewsettingspage.h"
#include "showsettingsdialog.h"
#include "showtreecontroller.h"
#include "stagemachines.h"
#include "menubutton.h"
#include "showtreeview.h"
#include "statecolours.h"
#include "crewcalls.h"
#include "apputil.h"
#include "app.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
    /** On a cell to type in: what it says in grey while it is empty */
    enum { HintRole = Qt::UserRole + 1 };
}

/** Fill @p combo, touching it only when what it offers changed: it may be
 *  open just now. */
static void fillCombo(QComboBox *combo, const QList<QPair<QString, quint32>> &items, quint32 current)
{
    QSignalBlocker block(combo);
    bool same = combo->count() == items.count();
    for (int i = 0; same && i < items.count(); ++i)
        same = combo->itemText(i) == items.at(i).first && combo->itemData(i).toUInt() == items.at(i).second;
    if (!same)
    {
        combo->clear();
        for (const auto &it : items)
            combo->addItem(it.first, it.second);
    }
    combo->setCurrentIndex(qMax(0, combo->findData(current)));
}

/****************************************************************************
 * The words' cells
 ****************************************************************************/

namespace
{

/** A line edit cut at what a phone shows, and the empty cells' hints */
class CallWordsDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override
    {
        QWidget *editor = QStyledItemDelegate::createEditor(parent, option, index);
        if (QLineEdit *line = qobject_cast<QLineEdit *>(editor))
        {
            line->setObjectName(QStringLiteral("crewCallWords"));
            line->setMaxLength(CrewCall::kMaxWords);
            line->setPlaceholderText(index.data(HintRole).toString());
        }
        return editor;
    }

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!option->text.isEmpty())
            return;
        const QString hint = index.data(HintRole).toString();
        if (hint.isEmpty())
            return;
        option->text = hint;
        option->font.setItalic(true);       // told from words also where the cell is selected
        option->features |= QStyleOptionViewItem::HasDisplay;
        option->palette.setColor(QPalette::Text, StateColours::text(StateColours::Muted, option->palette));
    }
};

} // namespace

/****************************************************************************
 * CrewCallsTable
 ****************************************************************************/

CrewCallsTable::CrewCallsTable(QWidget *parent)
    : QTableWidget(parent)
{
    setItemDelegate(new CallWordsDelegate(this));
}

QModelIndex CrewCallsTable::moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers)
{
    // Tab goes on to the next cell to type in, over the cue, the name and the songs.
    if ((action == MoveNext || action == MovePrevious) && model() != nullptr && currentIndex().isValid())
    {
        const int cells = rowCount() * columnCount();
        const int way = action == MoveNext ? 1 : -1;
        const int at = currentIndex().row() * columnCount() + currentIndex().column();
        for (int i = at + way; i >= 0 && i < cells; i += way)
        {
            const QModelIndex next = model()->index(i / columnCount(), i % columnCount());
            if (next.flags().testFlag(Qt::ItemIsEditable))
                return next;
        }
        return currentIndex();
    }
    return QTableWidget::moveCursor(action, modifiers);
}

void CrewCallsTable::keyPressEvent(QKeyEvent *event)
{
    // The window's: it closes. The table would take it for something typed.
    if (event->key() == Qt::Key_Escape)
    {
        event->ignore();
        return;
    }
    if (!isEditing() && currentIndex().isValid())
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_F2)
        {
            event->accept();
            if (currentIndex().flags().testFlag(Qt::ItemIsEditable))
                edit(currentIndex());
            else
                emit opened(currentRow(), currentColumn());
            return;
        }
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
        {
            event->accept();
            emit clearAsked();
            return;
        }
    }
    QTableWidget::keyPressEvent(event);
}

void CrewCallsTable::closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hint)
{
    QTableWidget::closeEditor(editor, hint);
    if (!isEditing())
        emit editingDone();
}

/****************************************************************************
 * CrewCallsWindow
 ****************************************************************************/

CrewCallsWindow::CrewCallsWindow(Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("crewCallsWindow"));
    setWindowTitle(tr("Crew Calls"));
    setProperty("helpTopic", QStringLiteral("show-control.md#crew-calls"));

    QVBoxLayout *root = new QVBoxLayout(this);

    QHBoxLayout *top = new QHBoxLayout;
    m_listLabel = new QLabel(tr("Cue list"), this);
    m_lists = new QComboBox(this);
    m_lists->setObjectName(QStringLiteral("crewCallsList"));
    m_lists->setToolTip(tr("The cue list whose calls are shown."));
    m_listLabel->setBuddy(m_lists);
    m_stationLabel = new QLabel(tr("Calls for"), this);
    m_stations = new QComboBox(this);
    m_stations->setObjectName(QStringLiteral("crewCallsStation"));
    m_stations->setToolTip(tr("Everyone's calls, or one station's. With one station picked, every cue has a row "
                              "to type its words in."));
    m_stationLabel->setBuddy(m_stations);
    m_onlyWithCalls = new QCheckBox(tr("Only cues with calls"), this);
    m_onlyWithCalls->setObjectName(QStringLiteral("crewCallsOnly"));
    m_onlyWithCalls->setToolTip(tr("Leave out the cues nobody is called for."));
    top->addWidget(m_listLabel);
    top->addWidget(m_lists);
    top->addWidget(m_stationLabel);
    top->addWidget(m_stations);
    top->addWidget(m_onlyWithCalls);
    top->addStretch(1);
    root->addLayout(top);

    m_notice = new QLabel(this);
    m_notice->setObjectName(QStringLiteral("crewCallsNotice"));
    m_notice->setWordWrap(true);
    m_notice->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    root->addWidget(m_notice);

    m_table = new CrewCallsTable(this);
    m_table->setObjectName(QStringLiteral("crewCallsTable"));
    m_table->setAccessibleName(tr("Crew calls"));
    m_table->setColumnCount(ColumnCount);
    m_table->setHorizontalHeaderLabels({ tr("Cue"), tr("Name"), tr("Station"), tr("Standby"), tr("GO") });
    m_table->horizontalHeaderItem(ColStandby)->setToolTip(
        tr("What the station's phone says as the cue comes up next: \"House to half\". At most %1 characters.")
            .arg(int(CrewCall::kMaxWords)));
    m_table->horizontalHeaderItem(ColGo)->setToolTip(
        tr("What it says when the cue fires: \"House out\". At most %1 characters.").arg(int(CrewCall::kMaxWords)));
    m_table->horizontalHeaderItem(ColStation)->setToolTip(
        tr("Who is called. Double-click a call's station to give the call to another one."));
    QHeaderView *head = m_table->horizontalHeader();
    head->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    head->setHighlightSections(false);
    head->setSectionResizeMode(ColCue, QHeaderView::ResizeToContents);
    head->setSectionResizeMode(ColName, QHeaderView::Interactive);
    head->setSectionResizeMode(ColStation, QHeaderView::ResizeToContents);
    head->setSectionResizeMode(ColStandby, QHeaderView::Stretch);
    head->setSectionResizeMode(ColGo, QHeaderView::Stretch);
    head->resizeSection(ColName, 190);
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setTabKeyNavigation(true);
    m_table->setWordWrap(false);
    root->addWidget(m_table, 1);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("crewCallsSummary"));
    m_summary->setWordWrap(true);
    m_summary->setTextFormat(Qt::PlainText);    // station names are the show's words, never markup
    AppUtil::setThemedText(m_summary);
    root->addWidget(m_summary);

    QHBoxLayout *line = new QHBoxLayout;
    m_add = MenuButton::create(this, QStringLiteral("crewCallsAdd"), tr("Add Call"), QString());
    m_addMenu = m_add->menu();
    m_remove = new QPushButton(tr("Remove Call"), this);
    m_remove->setObjectName(QStringLiteral("crewCallsRemove"));
    m_remove->setAutoDefault(false);
    m_crew = new QPushButton(tr("Crew Stations…"), this);
    m_crew->setObjectName(QStringLiteral("crewCallsStations"));
    m_crew->setAutoDefault(false);
    m_crew->setToolTip(tr("Name the show's crew stations (House, Fly rail, Spot 1…) and show the QR each one's "
                          "phone scans."));
    m_manager = new QPushButton(tr("Stage Manager's View…"), this);
    m_manager->setObjectName(QStringLiteral("crewCallsManager"));
    m_manager->setAutoDefault(false);
    m_manager->setToolTip(tr("The QR that shows these calls and cues as they come up, and who is standing by, on "
                             "the stage manager's phone or iPad."));
    QPushButton *close = new QPushButton(tr("Close"), this);
    close->setObjectName(QStringLiteral("crewCallsClose"));
    close->setAutoDefault(false);
    line->addWidget(m_add);
    line->addWidget(m_remove);
    line->addWidget(m_crew);
    line->addWidget(m_manager);
    line->addStretch(1);
    line->addWidget(close);
    root->addLayout(line);

    connect(m_lists, &QComboBox::activated, this, [this](int i) { setListId(m_lists->itemData(i).toUInt()); });
    connect(m_stations, &QComboBox::activated, this, [this]() { refresh(); });
    connect(m_onlyWithCalls, &QCheckBox::toggled, this, [this]() { refresh(); });
    connect(m_table, &QTableWidget::itemChanged, this, &CrewCallsWindow::slotItemChanged);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &CrewCallsWindow::updateButtons);
    connect(m_table, &QTableWidget::currentCellChanged, this, &CrewCallsWindow::updateButtons);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &CrewCallsWindow::slotOpened);
    connect(m_table, &CrewCallsTable::opened, this, &CrewCallsWindow::slotOpened);
    connect(m_table, &CrewCallsTable::clearAsked, this, &CrewCallsWindow::clearSelectedWords);
    connect(m_table, &CrewCallsTable::editingDone, this, [this]() {
        if (m_refresh.property("waiting").toBool())
            queueRefresh();
    });
    connect(m_table, &QTableWidget::cellClicked, this, [this](int row, int column) {
        // "+ Call" is a button in all but looks.
        if (column == ColStation && row < m_rows.count() && m_rows.at(row).kind == NoCall
            && m_table->selectedItems().count() <= 1)
            askStation(row, ColStandby);
    });
    connect(m_addMenu, &QMenu::aboutToShow, this, [this]() {
        m_addMenu->clear();
        const QList<quint32> cues = selectedCues();
        QSet<quint32> left;
        for (quint32 cue : cues)
            for (quint32 s : stationsLeft(cue))
                left << s;
        for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
        {
            const quint32 id = s.id;
            QAction *a = m_addMenu->addAction(QString(s.name).replace(QLatin1Char('&'), QStringLiteral("&&")));
            a->setEnabled(left.contains(id));
            connect(a, &QAction::triggered, this, [this, cues, id]() { addCall(cues, id); });
        }
    });
    connect(m_remove, &QPushButton::clicked, this, &CrewCallsWindow::removeSelected);
    connect(m_crew, &QPushButton::clicked, this, [this]() {
        ShowSettingsDialog::openPage(m_doc, this, ShowSettingsDialog::Crew);
    });
    connect(m_manager, &QPushButton::clicked, this, [this]() {
        if (ShowSettingsDialog *d = ShowSettingsDialog::openPage(m_doc, this, ShowSettingsDialog::Crew))
            d->crewPage()->pickStageManager();
    });
    connect(close, &QPushButton::clicked, this, &QDialog::close);

    // ⌘Z here is the Show Tree's: the calls are its cues'.
    QShortcut *undo = new QShortcut(QKeySequence::Undo, this);
    connect(undo, &QShortcut::activated, this, [this]() {
        if (!readOnly())
            m_doc->showTree()->undoShared();
    });
    QShortcut *redo = new QShortcut(QKeySequence::Redo, this);
    connect(redo, &QShortcut::activated, this, [this]() {
        if (!readOnly())
            m_doc->showTree()->redoShared();
    });

    m_refresh.setSingleShot(true);
    m_refresh.setInterval(0);
    connect(&m_refresh, &QTimer::timeout, this, &CrewCallsWindow::refresh);
    connect(m_doc->showTree(), &ShowTreeController::changed, this, &CrewCallsWindow::queueRefresh);
    connect(m_doc->showTree(), &ShowTreeController::currentProductionChanged, this, [this]() {
        m_list = invalidId();
        queueRefresh();
    });
    connect(m_doc->crewCalls(), &CrewCalls::stationsChanged, this, &CrewCallsWindow::queueRefresh);
    connect(m_doc, &Doc::modeChanged, this, &CrewCallsWindow::queueRefresh);
    connect(m_doc, &Doc::rehearsalModeChanged, this, &CrewCallsWindow::queueRefresh);
    connect(m_doc, &Doc::loaded, this, &CrewCallsWindow::queueRefresh);
    connect(StateColours::instance(), &StateColours::changed, this, &CrewCallsWindow::queueRefresh);

    setMinimumSize(620, 340);
    resize(900, 520);
    refresh();
}

CrewCallsWindow::~CrewCallsWindow()
{
    /* Deleted with a cell being typed in (the app quits): the cell commits as
       it goes, and there is nothing left here, nor of the show, to take it. */
    m_table->disconnect(this);
    m_table->selectionModel()->disconnect(this);
}

CrewCallsWindow *CrewCallsWindow::open(Doc *doc, QWidget *parent, quint32 cueId)
{
    static QPointer<CrewCallsWindow> s_open;
    QWidget *top = parent != nullptr ? parent->window() : nullptr;
    // A window just closed is waiting to be deleted: never raised again, only replaced.
    if (s_open != nullptr && (!s_open->isVisible() || s_open->parentWidget() != top || s_open->m_doc != doc))
    {
        s_open->hide();
        delete s_open;
    }
    if (s_open == nullptr)
    {
        s_open = new CrewCallsWindow(doc, top);
        s_open->setAttribute(Qt::WA_DeleteOnClose);
    }
    CrewCallsWindow *w = s_open;
    w->setWindowState(w->windowState() & ~Qt::WindowMinimized);
    w->show();
    w->raise();
    w->activateWindow();
    if (cueId != invalidId())
        w->showCue(cueId);
    return w;
}

QString CrewCallsWindow::summary(Doc *doc, quint32 cueId)
{
    const CrewCalls *crew = doc->crewCalls();
    QStringList names;
    // The typed ones and what its machinery calls by itself.
    for (const CrewCall &c : crew != nullptr ? crew->callsOf(cueId) : doc->showTree()->cueCalls(cueId))
    {
        const QString n = crew != nullptr ? crew->stationName(c.station) : QString();
        if (!n.isEmpty())
            names << n;
    }
    return names.isEmpty() ? tr("none") : names.join(QStringLiteral(", "));
}

bool CrewCallsWindow::readOnly() const
{
    return m_doc->isLocked();
}

/****************************************************************************
 * What is shown
 ****************************************************************************/

quint32 CrewCallsWindow::station() const
{
    return m_stations->currentData().toUInt();
}

void CrewCallsWindow::setStation(quint32 station)
{
    m_stations->setCurrentIndex(qMax(0, m_stations->findData(station)));
    refresh();
}

void CrewCallsWindow::setListId(quint32 listId)
{
    m_list = listId;
    refresh();
    m_table->scrollToTop();
}

void CrewCallsWindow::showCue(quint32 cueId)
{
    const CueList *list = m_doc->showTree()->listOfCue(cueId);
    if (list == nullptr)
        return;
    m_list = list->id;
    refresh();
    int row = rowOf(cueId, 0);
    if (row < 0)
    {
        QSignalBlocker block(m_onlyWithCalls);
        m_onlyWithCalls->setChecked(false);
        refresh();
        row = rowOf(cueId, 0);
    }
    if (row < 0)
        return;
    m_table->setCurrentCell(row, m_rows.at(row).kind == Call ? ColStandby : ColStation);
    // Its song's heading and the cues before it stay in view.
    m_table->scrollTo(m_table->model()->index(row, 0), QAbstractItemView::PositionAtCenter);
    m_table->setFocus();
}

void CrewCallsWindow::queueRefresh()
{
    m_refresh.start();
}

void CrewCallsWindow::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    if (m_table->focusWidget() == nullptr)
        m_table->setFocus();
}

void CrewCallsWindow::fillLists()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->currentProduction();
    QList<quint32> lists = st->scriptLists(prod);
    // The list of a cue of another production, opened from its page.
    if (m_list != invalidId() && !lists.contains(m_list))
    {
        const CueList *other = st->cueList(m_list);
        if (other == nullptr || other->looks || other->isSubCues())
            m_list = invalidId();
        else
            lists << m_list;
    }
    if (m_list == invalidId() && !lists.isEmpty())
        m_list = lists.first();

    QList<QPair<QString, quint32>> items;
    for (quint32 id : std::as_const(lists))
    {
        const CueList *l = st->cueList(id);
        const QString name = l == nullptr ? QString() : l->name;
        items << qMakePair(id == st->mainList(prod) ? tr("%1 (main)").arg(name) : name, id);
    }
    fillCombo(m_lists, items, m_list);
    // One cue list: nothing to pick.
    m_listLabel->setVisible(lists.count() > 1);
    m_lists->setVisible(lists.count() > 1);
}

void CrewCallsWindow::fillStations()
{
    QList<QPair<QString, quint32>> items = { qMakePair(tr("Everyone"), 0u) };
    for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
        items << qMakePair(s.name, s.id);
    fillCombo(m_stations, items, station());
}

QList<CrewCallsWindow::Row> CrewCallsWindow::rowsNow()
{
    QList<Row> out;
    const ShowTreeController *st = m_doc->showTree();
    const CrewCalls *crew = m_doc->crewCalls();
    const CueList *list = st->cueList(m_list);
    if (list == nullptr || crew->isEmpty())
        return out;

    const QList<CrewCalls::Station> stations = crew->stations();
    const QHash<quint32, StageMachines::HandMoves> moves = crew->movesOnPaper(m_list);
    const QList<Section> songs = st->sections(m_list);
    const quint32 only = station();
    int song = -1;
    for (int i = 0; i < list->cues.count(); ++i)
    {
        const Cue &cue = list->cues.at(i);
        QList<Row> mine;
        auto add = [&](RowKind kind, quint32 who) {
            Row r;
            r.kind = kind;
            r.cue = cue.id;
            r.station = who;
            r.first = mine.isEmpty();
            r.number = st->cueNumber(*list, i);
            r.name = cue.name;
            r.skipped = cue.skip;
            mine << r;
        };
        // In the stations' order, as their phones are listed everywhere.
        for (const CrewCalls::Station &s : stations)
        {
            if (only != 0 && s.id != only)
                continue;
            auto typed = std::find_if(cue.calls.cbegin(), cue.calls.cend(),
                                      [&s](const CrewCall &c) { return c.station == s.id; });
            const bool draft = m_drafts.contains({ cue.id, s.id });
            if (typed == cue.calls.cend() && !draft && (only == 0 || m_onlyWithCalls->isChecked()))
                continue;
            add(Call, s.id);
            if (typed != cue.calls.cend())
            {
                mine.last().standby = typed->standby;
                mine.last().go = typed->go;
            }
        }
        for (const StageMachines::HandMove &m : moves.value(cue.id))
        {
            if (only != 0 && m.station != only)
                continue;
            add(Made, m.station);
            mine.last().fixture = m.fixture;
            mine.last().standby = m.standbyText();
            mine.last().go = m.goText();
        }
        if (mine.isEmpty())
        {
            if (m_onlyWithCalls->isChecked())
                continue;
            add(NoCall, 0);
        }
        const int in = sectionOfIndex(songs, i);
        if (in != song)
        {
            song = in;
            if (in >= 0)
            {
                Row heading;
                heading.cue = songs.at(in).headCue;
                heading.number = sectionTitle(songs.at(in));
                out << heading;
            }
        }
        out << mine;
    }
    return out;
}

/* One row, as m_rows says. */
void CrewCallsWindow::writeRow(int r)
{
    const Row &row = m_rows.at(r);
    const bool locked = readOnly();
    auto cell = [this, r](int column) {
        QTableWidgetItem *it = m_table->item(r, column);
        if (it == nullptr)
        {
            it = new QTableWidgetItem;
            m_table->setItem(r, column, it);
        }
        return it;
    };
    const QBrush quiet = StateColours::text(StateColours::Muted, m_table->palette());

    if (row.kind == Song)
    {
        QTableWidgetItem *it = cell(ColCue);
        QFont bold = m_table->font();
        bold.setBold(true);
        it->setText(row.number);
        it->setFont(bold);
        it->setBackground(m_table->palette().brush(QPalette::AlternateBase));
        it->setFlags(Qt::ItemIsEnabled);
        // Under the heading's span: a cell with no item would be one to type in.
        for (int c = ColName; c < ColumnCount; ++c)
            cell(c)->setFlags(Qt::NoItemFlags);
        return;
    }

    const QString cueSays = QStringLiteral("%1 %2").arg(row.number, row.name).trimmed();
    QStringList who = { tr("Cue %1").arg(cueSays) };
    if (row.skipped)
        who << tr("Skipped: GO passes over it, so its calls show on no phone.");
    who << tr("Double-click to show it in the Show Tree.");
    const QString cueTip = who.join(QLatin1Char('\n'));

    QTableWidgetItem *number = cell(ColCue);
    number->setText(row.first ? row.number : QString());
    QTableWidgetItem *name = cell(ColName);
    name->setText(!row.first ? QString() : row.skipped ? tr("%1 (skipped)").arg(row.name) : row.name);
    for (QTableWidgetItem *it : { number, name })
    {
        it->setToolTip(cueTip);
        it->setData(Qt::AccessibleTextRole, tr("Cue %1").arg(cueSays));
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        it->setData(Qt::ForegroundRole, row.skipped ? QVariant(quiet) : QVariant());
    }

    const QString stationName = m_doc->crewCalls()->stationName(row.station);
    QTableWidgetItem *station = cell(ColStation);
    QTableWidgetItem *standby = cell(ColStandby);
    QTableWidgetItem *go = cell(ColGo);
    const Qt::ItemFlags shown = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    switch (row.kind)
    {
        case Call:
            station->setText(stationName);
            station->setToolTip(locked ? QString() : tr("Double-click to give this call to another station."));
            standby->setData(HintRole, locked ? QString() : tr("Standby words"));
            go->setData(HintRole, locked ? QString() : tr("GO words"));
            standby->setToolTip(row.standby);
            go->setToolTip(row.go);
            break;
        case Made:
        {
            const QString tip = row.station == 0
                ? tr("A person moves this machine here, and nobody is called for it: give it a crew station under "
                     "Moved by in its fixture's properties.")
                : tr("Called by itself: a person moves this machine (Moved by, in its fixture's properties), and "
                     "this cue moves it. Its words come from the cue.");
            station->setText(row.station == 0 ? tr("No station") : stationName);
            for (QTableWidgetItem *it : { station, standby, go })
                it->setToolTip(tip);
            break;
        }
        default:
            station->setText(locked ? QString() : tr("+ Call"));
            station->setToolTip(locked ? QString() : tr("Give this cue a call: pick the station."));
            break;
    }
    station->setFlags(shown);
    station->setData(Qt::ForegroundRole, row.kind == Call ? QVariant() : QVariant(quiet));
    standby->setText(row.standby);
    go->setText(row.go);
    for (QTableWidgetItem *it : { standby, go })
    {
        it->setFlags(row.kind == Call && !locked ? shown | Qt::ItemIsEditable : shown);
        it->setData(Qt::ForegroundRole, row.kind == Made ? QVariant(quiet) : QVariant());
    }
}

void CrewCallsWindow::refresh()
{
    m_refresh.stop();
    // Never under somebody typing: when they are done.
    if (m_table->isEditing())
    {
        m_refresh.setProperty("waiting", true);
        return;
    }
    m_refresh.setProperty("waiting", false);
    fillLists();
    fillStations();

    // A call that has its words is the show's; one of a cue or station that went, nobody's.
    const ShowTreeController *st = m_doc->showTree();
    for (int i = m_drafts.count() - 1; i >= 0; --i)
    {
        const Draft d = m_drafts.at(i);
        const QList<CrewCall> has = st->cueCalls(d.cue);
        if (st->cue(d.cue) == nullptr || m_doc->crewCalls()->stationName(d.station).isEmpty()
            || std::any_of(has.cbegin(), has.cend(), [&d](const CrewCall &c) { return c.station == d.station; }))
            m_drafts.removeAt(i);
    }

    const QList<Row> now = rowsNow();
    const bool same = now.count() == m_rows.count()
                      && std::equal(now.cbegin(), now.cend(), m_rows.cbegin(),
                                    [](const Row &a, const Row &b) { return a.sameAs(b); });
    const int atRow = m_table->currentRow(), atColumn = m_table->currentColumn();
    const Row at = atRow >= 0 && atRow < m_rows.count() ? m_rows.at(atRow) : Row();
    const int scroll = m_table->verticalScrollBar()->value();
    m_rows = now;
    m_filling = true;
    if (!same)
    {
        m_table->clearSelection();
        m_table->clearSpans();
        m_table->clearContents();
        m_table->setRowCount(m_rows.count());
    }
    for (int r = 0; r < m_rows.count(); ++r)
    {
        writeRow(r);
        if (!same && m_rows.at(r).kind == Song)
            m_table->setSpan(r, 0, 1, ColumnCount);
    }
    if (!same)
    {
        // Where it was: the same call, else its cue.
        int back = -1;
        for (int r = 0; r < m_rows.count() && at.kind != Song; ++r)
            if (m_rows.at(r).cue == at.cue && m_rows.at(r).kind != Song
                && (back < 0 || m_rows.at(r).sameAs(at) || m_rows.at(r).station == at.station))
                back = r;
        m_table->verticalScrollBar()->setValue(scroll);
        if (back >= 0)
            m_table->setCurrentCell(back, qMax(0, atColumn));
    }
    m_filling = false;
    updateNotice();
    updateButtons();
}

void CrewCallsWindow::updateNotice()
{
    const ShowTreeController *st = m_doc->showTree();
    const CrewCalls *crew = m_doc->crewCalls();
    const CueList *list = st->cueList(m_list);
    QString says;
    if (crew->isEmpty())
        says = tr("This show has no crew stations yet. Click Crew Stations… below and name them: House, Fly rail, "
                  "Spot 1… Each one gets a page on a phone. Then every cue is listed here, to give it its calls: "
                  "a standby as the cue comes up (\"House to half\") and a GO when it fires (\"House out\").");
    else if (list == nullptr || list->cues.isEmpty())
        says = tr("There are no cues to call yet. Make them in the Show Tree, and each one gets a row here.");
    else if (readOnly())
        says = tr("The show is running (Operate): the calls can be read here, not changed.");
    else if (m_rows.isEmpty())
        says = station() == 0 ? tr("No cue has a call yet. Untick \"Only cues with calls\" to give one its first.")
                              : tr("No cue calls %1 yet. Untick \"Only cues with calls\" to type its first call.")
                                    .arg(m_stations->currentText());
    m_notice->setText(says);
    m_notice->setVisible(!says.isEmpty());
    const bool empty = crew->isEmpty() || list == nullptr || list->cues.isEmpty();
    m_table->setVisible(!empty);
    m_stationLabel->setVisible(!crew->isEmpty());
    m_stations->setVisible(!crew->isEmpty());
    m_onlyWithCalls->setVisible(!empty);
    // With no table over them, the words keep to the top and the buttons to the bottom.
    QVBoxLayout *root = static_cast<QVBoxLayout *>(layout());
    root->setStretchFactor(m_notice, empty ? 1 : 0);

    QStringList each;
    int calls = 0;
    QSet<quint32> cues;
    QHash<quint32, int> of;
    for (const Row &r : std::as_const(m_rows))
        if (r.station != 0 && (r.kind == Made || (r.kind == Call && !(r.standby.isEmpty() && r.go.isEmpty()))))
        {
            ++calls;
            cues << r.cue;
            ++of[r.station];
        }
    for (const CrewCalls::Station &s : crew->stations())
        if (station() == 0 || station() == s.id)
            each << tr("%1: %2").arg(s.name).arg(of.value(s.id));
    const QString callsSay = calls == 1 ? tr("1 call") : tr("%1 calls").arg(calls);
    const QString cuesSay = cues.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(cues.count());
    m_summary->setText(tr("%1 on %2. %3").arg(callsSay, cuesSay, each.join(QStringLiteral(", "))));
    m_summary->setVisible(!empty);
}

void CrewCallsWindow::updateButtons()
{
    if (m_filling)
        return;
    const bool locked = readOnly();
    const QString running = tr("The show is running (Operate): the calls can't be changed.");
    const QList<quint32> cues = selectedCues();
    bool left = false;
    for (quint32 cue : cues)
        left = left || !stationsLeft(cue).isEmpty();
    m_add->setEnabled(!locked && left);
    m_add->setToolTip(locked                               ? running
                      : m_doc->crewCalls()->isEmpty()      ? tr("Name a crew station first (Crew Stations…).")
                      : cues.isEmpty()                     ? tr("Click a cue first.")
                      : !left                              ? tr("Every station has a call on this cue already.")
                      : cues.count() == 1 ? tr("Give the cue a call: pick the station, then type its words.")
                                          : tr("Give each of the %1 cues picked a call: pick the station.")
                                                .arg(cues.count()));
    const QList<int> calls = selectedCalls();
    bool made = false;
    for (const QModelIndex &i : m_table->selectionModel()->selectedIndexes())
        made = made || (i.row() < m_rows.count() && m_rows.at(i.row()).kind == Made);
    m_remove->setEnabled(!locked && !calls.isEmpty());
    m_remove->setText(calls.count() > 1 ? tr("Remove %1 Calls").arg(calls.count()) : tr("Remove Call"));
    m_remove->setToolTip(locked            ? running
                         : !calls.isEmpty() ? tr("Take the call off its cue, both its standby and its GO.")
                         : made ? tr("The machine makes this call by itself (Moved by, in its fixture's properties).")
                                : tr("Click a call first."));
}

/****************************************************************************
 * Editing
 ****************************************************************************/

void CrewCallsWindow::slotItemChanged(QTableWidgetItem *item)
{
    if (m_filling || item == nullptr || item->row() >= m_rows.count())
        return;
    const Row row = m_rows.at(item->row());
    if (row.kind != Call || readOnly() || (item->column() != ColStandby && item->column() != ColGo))
        return;
    const QString standby = m_table->item(item->row(), ColStandby)->text().simplified();
    const QString go = m_table->item(item->row(), ColGo)->text().simplified();
    // Both cleared: the call is off the cue, its row stays to type in again.
    const Draft draft = { row.cue, row.station };
    if (standby.isEmpty() && go.isEmpty() && !m_drafts.contains(draft))
        m_drafts << draft;
    m_doc->showTree()->setCueCall(row.cue, row.station, standby, go);
    queueRefresh();     // the cell as the show keeps it, also when nothing changed
}

void CrewCallsWindow::slotOpened(int row, int column)
{
    if (row < 0 || row >= m_rows.count())
        return;
    if (column == ColCue || column == ColName || m_rows.at(row).kind == Song)
        openInTree(row);
    else if (m_rows.at(row).kind == NoCall || (m_rows.at(row).kind == Call && column == ColStation))
        askStation(row, column);
}

void CrewCallsWindow::askStation(int row, int column)
{
    if (readOnly() || row < 0 || row >= m_rows.count())
        return;
    // One menu at a time: a double-click on "+ Call" asks once.
    if (findChild<QMenu *>(QStringLiteral("crewCallsStationMenu")) != nullptr)
        return;
    const Row at = m_rows.at(row);
    const QList<quint32> left = stationsLeft(at.cue);
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("crewCallsStationMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
    {
        const quint32 id = s.id;
        QAction *a = menu->addAction(QString(s.name).replace(QLatin1Char('&'), QStringLiteral("&&")));
        if (at.kind == Call)
        {
            a->setCheckable(true);
            a->setChecked(id == at.station);
        }
        a->setEnabled(left.contains(id) || (at.kind == Call && id == at.station));
        connect(a, &QAction::triggered, this, [this, at, id, column]() {
            if (at.kind == Call)
                changeStation(at, id);
            else
                addCall({ at.cue }, id, column == ColGo ? ColGo : ColStandby);
        });
    }
    const QRect cell = m_table->visualRect(m_table->model()->index(row, ColStation));
    menu->popup(m_table->viewport()->mapToGlobal(cell.bottomLeft()));
}

void CrewCallsWindow::changeStation(const Row &row, quint32 station)
{
    if (station == row.station || readOnly())
        return;
    const Draft was = { row.cue, row.station };
    if (m_drafts.removeAll(was) > 0)
        m_drafts << Draft{ row.cue, station };
    QList<CrewCall> calls = m_doc->showTree()->cueCalls(row.cue);
    for (CrewCall &c : calls)
        if (c.station == row.station)
            c.station = station;
    m_doc->showTree()->setCueCalls(row.cue, calls);
    refresh();
    const int r = rowOf(row.cue, station);
    if (r >= 0)
        m_table->setCurrentCell(r, ColStation);
}

void CrewCallsWindow::addCall(const QList<quint32> &cues, quint32 station, int column)
{
    if (readOnly() || m_doc->crewCalls()->stationName(station).isEmpty())
        return;
    // Another station's calls are shown: everyone's, or the new one would not be.
    if (this->station() != 0 && this->station() != station)
        m_stations->setCurrentIndex(0);
    quint32 first = invalidId();
    for (quint32 cue : cues)
        if (stationsLeft(cue).contains(station))
        {
            m_drafts << Draft{ cue, station };
            if (first == invalidId())
                first = cue;
        }
    refresh();
    const int row = first == invalidId() ? -1 : rowOf(first, station);
    if (row < 0)
        return;
    m_table->setFocus();
    m_table->setCurrentCell(row, column);
    m_table->editItem(m_table->item(row, column));
}

void CrewCallsWindow::removeSelected()
{
    const QList<int> at = selectedCalls();
    if (at.isEmpty() || readOnly())
        return;
    ShowTreeController *st = m_doc->showTree();
    QList<Row> calls;
    for (int r : at)
        calls << m_rows.at(r);
    if (calls.count() > 1)
        st->beginBatch(tr("Remove crew calls"));
    for (const Row &c : std::as_const(calls))
    {
        m_drafts.removeAll(Draft{ c.cue, c.station });
        st->setCueCall(c.cue, c.station, QString(), QString());
    }
    if (calls.count() > 1)
        st->endBatch(true);
    refresh();
}

/* Delete: the words of the cells picked; on a call's station, the call. */
void CrewCallsWindow::clearSelectedWords()
{
    if (readOnly())
        return;
    QMap<int, int> parts;       // row -> 1: the standby, 2: the GO, 4: the call
    for (const QModelIndex &i : m_table->selectionModel()->selectedIndexes())
        if (i.row() < m_rows.count() && m_rows.at(i.row()).kind == Call)
            parts[i.row()] |= i.column() == ColStandby ? 1 : i.column() == ColGo ? 2 : i.column() == ColStation ? 4 : 0;
    ShowTreeController *st = m_doc->showTree();
    QList<std::function<void()>> edits;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it)
    {
        if (it.value() == 0)
            continue;
        const Row row = m_rows.at(it.key());
        const Draft draft = { row.cue, row.station };
        const QString standby = it.value() & 5 ? QString() : row.standby;
        const QString go = it.value() & 6 ? QString() : row.go;
        if (it.value() & 4)
            m_drafts.removeAll(draft);
        else if (standby.isEmpty() && go.isEmpty() && !m_drafts.contains(draft))
            m_drafts << draft;
        edits << [st, row, standby, go]() { st->setCueCall(row.cue, row.station, standby, go); };
    }
    if (edits.isEmpty())
        return;
    if (edits.count() > 1)
        st->beginBatch(tr("Clear crew calls"));
    for (const std::function<void()> &edit : std::as_const(edits))
        edit();
    if (edits.count() > 1)
        st->endBatch(true);
    refresh();
}

/****************************************************************************
 * Rows
 ****************************************************************************/

QList<quint32> CrewCallsWindow::stationsLeft(quint32 cue) const
{
    QList<quint32> out;
    const QList<CrewCall> has = m_doc->showTree()->cueCalls(cue);
    for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
        if (!m_drafts.contains({ cue, s.id })
            && std::none_of(has.cbegin(), has.cend(), [&s](const CrewCall &c) { return c.station == s.id; }))
            out << s.id;
    return out;
}

QList<quint32> CrewCallsWindow::selectedCues() const
{
    QList<int> at;
    for (const QModelIndex &i : m_table->selectionModel()->selectedIndexes())
        if (!at.contains(i.row()))
            at << i.row();
    if (at.isEmpty() && m_table->currentRow() >= 0)
        at << m_table->currentRow();
    std::sort(at.begin(), at.end());
    QList<quint32> out;
    for (int r : std::as_const(at))
        if (r < m_rows.count() && m_rows.at(r).kind != Song && !out.contains(m_rows.at(r).cue))
            out << m_rows.at(r).cue;
    return out;
}

QList<int> CrewCallsWindow::selectedCalls() const
{
    QList<int> out;
    for (const QModelIndex &i : m_table->selectionModel()->selectedIndexes())
        if (i.row() < m_rows.count() && !out.contains(i.row()) && m_rows.at(i.row()).kind == Call)
        {
            // One station's rows: only those that are a call.
            const Row &r = m_rows.at(i.row());
            if (!r.standby.isEmpty() || !r.go.isEmpty() || m_drafts.contains({ r.cue, r.station }))
                out << i.row();
        }
    std::sort(out.begin(), out.end());
    return out;
}

int CrewCallsWindow::rowOf(quint32 cue, quint32 station) const
{
    for (int r = 0; r < m_rows.count(); ++r)
        if (m_rows.at(r).kind != Song && m_rows.at(r).cue == cue
            && (station == 0 || (m_rows.at(r).station == station && m_rows.at(r).kind == Call)))
            return r;
    return -1;
}

void CrewCallsWindow::openInTree(int row)
{
    ShowTreeView *tree = ShowTreeView::instance();
    if (tree == nullptr || row < 0 || row >= m_rows.count())
        return;
    if (App *app = qobject_cast<App *>(parentWidget()))
        app->showContext(App::tr("Show Tree"));
    tree->selectNode(m_rows.at(row).cue);
}

void CrewCallsWindow::keyPressEvent(QKeyEvent *event)
{
    // Return belongs to the table; it never closes the window.
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
    {
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}
