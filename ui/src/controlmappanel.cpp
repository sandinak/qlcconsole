/*
  Q Light Controller Plus
  controlmappanel.cpp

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

#include <QAbstractItemView>
#include <QGroupBox>
#include <QCheckBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QAction>
#include <QMenu>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QColor>
#include <QTimer>
#include <QToolTip>
#include <QCursor>
#include <algorithm>
#include <functional>

#include "showfeatures.h"
#include "statecolours.h"
#include "controlmappanel.h"
#include "controllearndialog.h"
#include "controlcollisionbox.h"
#include "controlowners.h"
#include "inputoutputmap.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "programmercontroller.h"
#include "padrun.h"
#include "showtreecontroller.h"
#include "doc.h"

namespace
{
enum Column { ControlCol = 0, TargetCol, PlaceCol, ModeCol, LampCol };
const int TargetRole = Qt::UserRole;
const int TypeRole = Qt::UserRole + 1;
/** A trigger row's control kind: 1 the game pad's RT, 0 a board control (a hit may have both, Q440). */
/** TypeRole of a kept trigger's row (a newer build's, A6): TargetRole is its index. */
const int KeptType = -1;
/** TypeRole of the pad's RT default line (Q439): read-only, never removed. */
const int PadDefaultType = -2;
/** TypeRole of a board's other key (setBoard()): TargetRole is its channel. */
const int OtherKeyType = -3;
/** The control's universe and channel, on every row that has one. */
const int UniverseRole = Qt::UserRole + 2;
const int ChannelRole = Qt::UserRole + 3;

/** What a trigger fired before that was deleted: "a hit you deleted". */
QString deletedText(ControlMap::TargetType type)
{
    switch (type)
    {
        case ControlMap::HitTarget: return ControlMapPanel::tr("a hit you deleted");
        case ControlMap::CueTarget: return ControlMapPanel::tr("a cue you deleted");
        case ControlMap::CueListTarget:
        case ControlMap::CueListBackTarget: return ControlMapPanel::tr("a cue list you deleted");
        case ControlMap::FlashGroupTarget:
        case ControlMap::GroupLevelTarget: return ControlMapPanel::tr("a fixture group you deleted");
        case ControlMap::FunctionTarget: return ControlMapPanel::tr("a scene or effect you deleted");
        default: return ControlMapPanel::tr("something no longer in the show");
    }
}
}

ControlMapPanel::ControlMapPanel(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    setObjectName(QStringLiteral("controlMapPanel"));
    setProperty("helpTopic", QStringLiteral("other-improvements.md#control-map-midi-and-osc-triggers"));

    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    m_empty = new QLabel(tr("No triggers yet. Right-click a cue list, cue or hit in the Show Tree and "
                            "choose Assign to Control…, then press the key, pad or button that "
                            "should fire it."), this);
    m_empty->setObjectName(QStringLiteral("controlMapEmpty"));
    m_empty->setWordWrap(true);
    m_empty->setStyleSheet(QStringLiteral("color: gray;"));
    m_empty->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    lay->addWidget(m_empty);
    m_featureOff = new QLabel(tr("Control surfaces are off for this show (View ▸ Workspace ▸ Tabs & "
                                 "Features…): the triggers and the encoder bank are put away, and a "
                                 "learned control still fires. The emergency stop is always here."), this);
    m_featureOff->setObjectName(QStringLiteral("controlMapFeatureOff"));
    m_featureOff->setWordWrap(true);
    m_featureOff->setStyleSheet(QStringLiteral("color: gray;"));
    m_featureOff->hide();
    lay->addWidget(m_featureOff);

    // Triggers left when what they fired was deleted: said over the table, taken off in one click.
    QHBoxLayout *gone = new QHBoxLayout();
    m_deleted = new QLabel(this);
    m_deleted->setObjectName(QStringLiteral("controlMapDeleted"));
    m_deleted->setWordWrap(true);
    m_deleted->setStyleSheet(StateColours::textStyle(StateColours::Warn));
    // A new theme has its own warning colour, here and in the list's rows.
    connect(StateColours::instance(), &StateColours::changed, this, [this]() {
        m_deleted->setStyleSheet(StateColours::textStyle(StateColours::Warn));
        refresh();
    });
    m_removeDeleted = new QPushButton(this);
    m_removeDeleted->setObjectName(QStringLiteral("controlMapRemoveDeleted"));
    m_removeDeleted->setToolTip(tr("Take those triggers off their keys. Nothing else changes."));
    gone->addWidget(m_deleted, 1);
    gone->addWidget(m_removeDeleted);
    lay->addLayout(gone);
    connect(m_removeDeleted, &QPushButton::clicked, this, [this]() {
        for (const ControlMap::Target &t : deletedTargets())
            m_doc->controlMap()->removeBinding(t);
    });
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("controlMapSearch"));
    m_search->setPlaceholderText(tr("Filter this list (a key, or what it does)"));
    m_search->setAccessibleName(tr("Filter this list"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, &ControlMapPanel::applyFilter);
    lay->addWidget(m_search);
    setTabOrder(m_search, m_removeDeleted);     // the search has the focus first, never a Remove

    m_table = new QTableWidget(0, 5, this);
    m_table->setObjectName(QStringLiteral("controlMapTable"));
    m_table->setHorizontalHeaderLabels({ tr("Control"), tr("Fires"), tr("Works"), tr("When pressed"),
                                         tr("Its light") });
    m_table->horizontalHeaderItem(PlaceCol)->setToolTip(
        tr("Where the trigger works (its place): only while that cue is live, that cue list runs or that "
           "production is current -- or everywhere. One control can have a trigger in each place: the "
           "narrowest live place has it."));
    m_table->horizontalHeader()->setSectionResizeMode(ControlCol, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(TargetCol, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(PlaceCol, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(ModeCol, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(LampCol, QHeaderView::Interactive);
    m_table->verticalHeader()->hide();
    // Names wrap, never cut (UX-36): a narrow panel shows "Scene: Warm
    // wash" on two lines rather than "Scene: War…".
    m_table->setWordWrap(true);
    m_table->setTextElideMode(Qt::ElideNone);
    connect(m_table->horizontalHeader(), &QHeaderView::sectionResized, this, [this](int section) {
        if (section != TargetCol)
            return;
        if (m_table->viewport()->width() != m_lightFitAt || m_table->columnWidth(TargetCol) < widestWord(TargetCol))
            fitLight();
        fitRowHeights();
        // Once more when every column has its width: a row measured half-way stayed far too tall.
        if (!m_fitQueued)
        {
            m_fitQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_fitQueued = false;
                fitRowHeights();
            });
        }
    });
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setMinimumHeight(140);
    lay->addWidget(m_table, 1);

    QHBoxLayout *row = new QHBoxLayout();
    m_remove = new QPushButton(tr("Remove"), this);
    m_remove->setObjectName(QStringLiteral("controlMapRemove"));
    m_remove->setToolTip(tr("The selected triggers: their controls fire nothing (their lights go off)"));
    m_removeAll = new QPushButton(tr("Remove All…"), this);
    m_removeAll->setObjectName(QStringLiteral("controlMapRemoveAll"));
    m_estop = new QPushButton(this);
    m_estop->setObjectName(QStringLiteral("controlMapEmergencyStop"));
    m_estop->setToolTip(tr("One button on a MIDI or OSC controller that is ALL OFF: every press stops "
                           "everything, from Design or Operate, at any moment. It is learned with a second "
                           "press to confirm, and never on a fader, knob or encoder."));
    m_dim = new QCheckBox(tr("Dim a control that is ready"), this);
    m_dim->setObjectName(QStringLiteral("controlMapDimReady"));
    m_dim->setToolTip(tr("A control whose press would fire something glows dim, and bright "
                         "while it runs. Switch this off for a pad whose lights take a "
                         "colour in the velocity and not a brightness (the APCs): a ready "
                         "control then stays dark, and running, GO held and stopped are "
                         "unchanged."));
    m_last = new QLabel(this);
    m_last->setObjectName(QStringLiteral("controlMapLast"));
    m_last->setStyleSheet(QStringLiteral("color: gray;"));
    row->addWidget(m_remove);
    row->addWidget(m_removeAll);
    row->addWidget(m_estop);
    row->addWidget(m_dim);
    row->addWidget(m_last, 1);
    lay->addLayout(row);
    buildEncoderBox(lay);

    connect(m_remove, &QPushButton::clicked, this, &ControlMapPanel::slotRemove);
    connect(m_removeAll, &QPushButton::clicked, this, &ControlMapPanel::slotRemoveAll);
    connect(m_estop, &QPushButton::clicked, this, &ControlMapPanel::slotEmergencyStop);
    connect(m_dim, &QCheckBox::toggled, this, [this](bool on) {
        m_doc->controlMap()->setDimWhenReady(on);
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        const QModelIndexList rows = m_table->selectionModel()->selectedRows();
        bool can = false;
        for (const QModelIndex &i : rows)
            can = can || i.data(TypeRole).toInt() > PadDefaultType;
        m_remove->setEnabled(can);
        if (m_oneBoard && rows.size() == 1 && rows.first().data(ChannelRole).isValid())
            emit keyPicked(rows.first().data(ChannelRole).toUInt());
    });
    ControlMap *cm = m_doc->controlMap();
    connect(cm, &ControlMap::bindingsChanged, this, &ControlMapPanel::refresh);
    connect(cm, &ControlMap::fired, this, &ControlMapPanel::slotFired);
    connect(cm, &ControlMap::blocked, this, &ControlMapPanel::slotFired);
    // A profile that now calls the stop's control a fader: the row says so.
    connect(m_doc->inputOutputMap(), &InputOutputMap::profileChanged, this, [this]() { refresh(); });
    connect(cm, &ControlMap::stopStateChanged, this, &ControlMapPanel::refreshStop);
    // What each control's light says now (CS3): one source with the desk.
    connect(cm, &ControlMap::lampsChanged, this, &ControlMapPanel::refreshLamps);
    // A key's "Armed" follows the mode, the Run tab and the Show Tree.
    connect(cm, &ControlMap::armingChanged, this, &ControlMapPanel::refreshArming);
    // Names follow renames.
    connect(m_doc, &Doc::functionChanged, this, [this]() { if (isVisible()) refresh(); });
    connect(m_doc, &Doc::functionNameChanged, this, [this]() { if (isVisible()) refresh(); });
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &ControlMapPanel::refresh);
    // The pad's Run role on or off: its RT line comes and goes (Q439).
    if (m_doc->programmer() != nullptr)
        connect(m_doc->programmer()->padRun(), &PadRun::enabledChanged, this, [this]() { refresh(); });
    refresh();
}

void ControlMapPanel::setBoard(quint32 universe, SurfaceMapView *view)
{
    if (m_view != nullptr && m_view != view)
        disconnect(m_view, nullptr, this, nullptr);
    const bool other = !m_oneBoard || m_board != universe;
    m_oneBoard = true;
    m_board = universe;
    if (m_view != view)
    {
        m_view = view;
        if (m_view != nullptr)
        {
            connect(m_view, &SurfaceMapView::refreshed, this, [this]() {
                if (isVisible())
                    refresh();
            });
            // A key pressed on the board, or clicked on its drawing: its row here too.
            connect(m_view, &SurfaceMapView::selectionChanged, this, [this]() {
                for (const QModelIndex &i : m_table->selectionModel()->selectedRows())
                    if (i.data(ChannelRole).toLongLong() == m_view->selected())
                        return;
                pickKey(m_view->selected());
            });
        }
    }
    if (other)
        m_search->clear();
    m_table->setHorizontalHeaderLabels({ tr("Key"), tr("Does"), tr("Works"), tr("When pressed"), tr("Its light") });
    // Learned with a press, or the whole show's: on All Surfaces.
    m_estop->hide();
    m_removeAll->hide();
    m_dim->hide();
    m_encoderBox->hide();
    // The list on the left has its own Remove, for the board: this one says what a key's Clear does.
    m_remove->setText(tr("Clear Selected"));
    m_remove->setToolTip(tr("Take the show's triggers off the selected keys."));
    refresh();
}

int ControlMapPanel::visibleRows() const
{
    int n = 0;
    for (int r = 0; r < m_table->rowCount(); ++r)
        n += m_table->isRowHidden(r) ? 0 : 1;
    return n;
}

QList<ControlMap::Target> ControlMapPanel::deletedTargets() const
{
    QList<ControlMap::Target> out;
    ControlMap *cm = m_doc->controlMap();
    for (const ControlMap::Binding &b : cm->bindings())
        if (!cm->targetExists(b.target) && (!m_oneBoard || b.universe == m_board))
            out << b.target;
    return out;
}

void ControlMapPanel::applyFilter()
{
    const QString needle = m_search->text().trimmed();
    for (int r = 0; r < m_table->rowCount(); ++r)
    {
        const QTableWidgetItem *c = m_table->item(r, ControlCol);
        const QTableWidgetItem *t = m_table->item(r, TargetCol);
        const bool here = !m_oneBoard || (c != nullptr && c->data(UniverseRole).isValid()
                                          && c->data(UniverseRole).toUInt() == m_board);
        const bool found = needle.isEmpty() || (c != nullptr && c->text().contains(needle, Qt::CaseInsensitive))
                           || (t != nullptr && t->text().contains(needle, Qt::CaseInsensitive));
        m_table->setRowHidden(r, !here || !found);
    }
}

void ControlMapPanel::pickKey(qint64 channel)
{
    for (int r = 0; channel >= 0 && r < m_table->rowCount(); ++r)
        if (!m_table->isRowHidden(r) && m_table->item(r, ControlCol)->data(ChannelRole).toLongLong() == channel)
        {
            m_table->selectRow(r);
            return;
        }
}

void ControlMapPanel::addBoardRows()
{
    if (!m_oneBoard || m_view == nullptr)
        return;
    ControlMap *cm = m_doc->controlMap();
    QList<SurfaceMapView::Row> with, free;
    for (const SurfaceMapView::Row &r : m_view->rows())
    {
        if (r.job.isEmpty())
        {
            free << r;
            continue;
        }
        // The show's trigger has its own row, where its place and its mode are changed.
        bool listed = false;
        for (const ControlMap::Binding &b : cm->bindingsOn(m_board, r.channel))
            listed = listed || r.job.contains(cm->targetName(b.target));
        if (!listed)
            with << r;
    }
    for (const SurfaceMapView::Row &r : with + free)
    {
        const int at = m_table->rowCount();
        m_table->insertRow(at);
        const bool isFree = r.job.isEmpty();
        const QStringList cells = { m_view->keyName(r.channel), isFree ? tr("Free") : r.job,
                                    isFree ? QString() : r.kept == SurfaceMapView::tr("this show") ? tr("This show")
                                                       : r.kept.isEmpty() ? tr("This board") : tr("Every show"),
                                    QString(), r.lamp };
        for (int col = 0; col < cells.size(); ++col)
        {
            QTableWidgetItem *it = new QTableWidgetItem(cells.at(col));
            if (isFree)
                it->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            it->setData(TypeRole, OtherKeyType);
            it->setData(TargetRole, r.channel);
            it->setData(UniverseRole, m_board);
            it->setData(ChannelRole, r.channel);
            m_table->setItem(at, col, it);
        }
    }
}

bool ControlMapPanel::showsPadDefault() const
{
    if (m_oneBoard)
        return false;
    // The pad's hit buttons, while the pad runs the show here.
    return PadRun::padRunSupported() && m_doc->programmer() != nullptr && m_doc->programmer()->padRun()->isEnabled();
}

QString ControlMapPanel::summary() const
{
    const int n = m_doc->controlMap()->count();
    const EncoderBank *enc = m_doc->controlMap()->encoderBank();
    QString text = n == 0 ? tr("None") : (n == 1 ? tr("1 trigger") : tr("%1 triggers").arg(n));
    if (enc->isEnabled())
        text = n == 0 ? tr("Encoder bank") : tr("%1, encoder bank").arg(text);
    return text;
}

void ControlMapPanel::refresh()
{
    ControlMap *cm = m_doc->controlMap();
    const QList<ControlMap::Binding> bindings = cm->bindings();
    const QList<ControlMap::KeptTrigger> kept = cm->keptTriggers();
    const bool padDefault = showsPadDefault();
    // The key picked stays picked while a board's list is read again: the drawing's, where there is one.
    const QModelIndexList was = m_table->selectionModel()->selectedRows();
    const qint64 keepKey = !m_oneBoard ? -1
                           : m_view != nullptr ? m_view->selected()
                           : was.size() == 1 ? was.first().data(ChannelRole).toLongLong() : -1;
    const QSignalBlocker quiet(m_oneBoard ? m_table : nullptr);
    m_table->setRowCount(0);
    m_table->setRowCount(int(bindings.count() + kept.count()) + (padDefault ? 1 : 0));
    for (int r = 0; r < bindings.count(); ++r)
    {
        const ControlMap::Binding &b = bindings.at(r);
        QTableWidgetItem *c = new QTableWidgetItem(controlText(b));
        if (b.target.type == ControlMap::EmergencyStopTarget && cm->stopHasProblem())
        {
            c->setText(stopRowText(b));
            c->setForeground(QColor(0xb0, 0x00, 0x20));
        }
        c->setData(TargetRole, b.target.id);
        c->setData(TypeRole, int(b.target.type));
        c->setData(UniverseRole, b.universe);
        c->setData(ChannelRole, b.channel);
        m_table->setItem(r, ControlCol, c);
        QTableWidgetItem *t = new QTableWidgetItem(cm->targetName(b.target));
        t->setToolTip(cm->targetName(b.target));
        if (!cm->targetExists(b.target))
        {
            t->setText(tr("⚠ Nothing: it fired %1").arg(deletedText(b.target.type)));
            t->setToolTip(t->text());
            t->setForeground(StateColours::text(StateColours::Warn));
        }
        m_table->setItem(r, TargetCol, t);

        QComboBox *mode = new QComboBox(m_table);
        mode->setObjectName(QStringLiteral("controlMapMode"));
        // Narrow: what it fires keeps the room; the list shows every name in full.
        mode->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        mode->setMinimumContentsLength(8);
        const bool estop = b.target.type == ControlMap::EmergencyStopTarget;
        for (ControlMap::Mode m : ControlMap::modesFor(b.target.type))
            mode->addItem(ControlMap::modeName(m, b.target.type), int(m));
        int at = mode->findData(int(b.mode));
        mode->setCurrentIndex(at < 0 ? 0 : at);
        mode->setEnabled(!estop);       // the stop has one way to act
        const ControlMap::Target target = b.target;
        connect(mode, QOverload<int>::of(&QComboBox::activated), this, [this, mode, target](int) {
            m_doc->controlMap()->setMode(target, ControlMap::Mode(mode->currentData().toInt()));
        });
        m_table->setCellWidget(r, ModeCol, mode);

        // Works: its place (Q295), changed here as at Learn.
        QComboBox *place = new QComboBox(m_table);
        place->setObjectName(QStringLiteral("controlMapPlace"));
        place->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        place->setMinimumContentsLength(10);
        QList<ControlMap::Place> places = estop ? QList<ControlMap::Place>{ ControlMap::Place() }
                                                : cm->placeChoices(b.place, b.target);
        if (!places.contains(b.place))
            places.prepend(b.place);
        for (const ControlMap::Place &p : std::as_const(places))
        {
            // A place another trigger on this control has is not offered:
            // moving there would take it (Learn refuses it, or steps through).
            if (p != b.place && cm->isPlaceTaken(b, p))
                continue;
            QString name = cm->placeName(p);
            if (!name.isEmpty())
                name[0] = name.at(0).toUpper();
            place->addItem(name, QVariantList{ int(p.scope), p.id, p.song });
            if (p == b.place)
                place->setCurrentIndex(place->count() - 1);
        }
        // Widened because its place was deleted, or from a newer version: said.
        const QString note = cm->placeNote(b.target);
        place->setToolTip(note.isEmpty() ? place->currentText() : note);
        place->setEnabled(!estop && place->count() > 1);
        connect(place, QOverload<int>::of(&QComboBox::activated), this, [this, place, target](int) {
            const QVariantList v = place->currentData().toList();
            if (v.count() < 2)
                return;
            const ControlMap::PlaceScope scope = ControlMap::PlaceScope(v.at(0).toInt());
            const ControlMap::Place to = scope == ControlMap::SectionPlace
                                             ? ControlMap::inSong(v.at(1).toUInt(), v.value(2).toString())
                                             : ControlMap::Place{ scope, v.at(1).toUInt(), QString(), QString() };
            // A show list's GO would be shadowed there (Q423): refused, naming the GO.
            QString why = m_doc->controlMap()->placeRefusal(target, to);
            if (!m_doc->controlMap()->setPlace(target, to))
            {
                if (!why.isEmpty())
                {
                    m_last->setText(why);
                    QToolTip::showText(QCursor::pos(), why, place);
                }
                QTimer::singleShot(0, this, &ControlMapPanel::refresh);     // refused: back to where it is
            }
        });
        m_table->setCellWidget(r, PlaceCol, place);

        m_table->setItem(r, LampCol, new QTableWidgetItem());
    }
    /* A trigger a newer build wrote whose target this build does not know
       (A6): listed, kept and saved back, never used here; Remove drops it. */
    for (int k = 0; k < kept.count(); ++k)
    {
        const int r = int(bindings.count()) + k;
        const ControlMap::KeptTrigger &kt = kept.at(k);
        QTableWidgetItem *c = new QTableWidgetItem(kt.control);
        c->setData(TargetRole, k);
        c->setData(TypeRole, KeptType);
        if (kt.hasControl)
        {
            c->setData(UniverseRole, kt.universe);
            c->setData(ChannelRole, kt.channel);
        }
        m_table->setItem(r, ControlCol, c);
        const QString what = kt.why.isEmpty() ? tr("%1 · from a newer version: kept, not used here").arg(kt.target)
                                              : tr("%1 · %2").arg(kt.target, kt.why);
        QTableWidgetItem *t = new QTableWidgetItem(what);
        t->setToolTip(kt.song
                          ? tr("A song's trigger (%1). Song places come in a later build: it is kept and saved "
                               "with the show, never fired here.").arg(kt.target)
                          : tr("A trigger a newer version of qlcconsole wrote (%1). This version can't run it: it "
                               "is kept and saved with the show, so the newer version still has it.").arg(kt.target));
        t->setForeground(Qt::gray);
        m_table->setItem(r, TargetCol, t);
        for (int col : { int(PlaceCol), int(ModeCol) })
        {
            QTableWidgetItem *none = new QTableWidgetItem(QStringLiteral("—"));
            none->setForeground(Qt::gray);
            m_table->setItem(r, col, none);
        }
        m_table->setItem(r, LampCol, new QTableWidgetItem(kt.song ? tr("Dark (song places come in a later build)")
                                                                  : tr("Dark (from a newer version)")));
    }
    // The pad's hit buttons: one read-only line, so what RT does is seen without arming.
    if (padDefault)
    {
        const int r = m_table->rowCount() - 1;
        QTableWidgetItem *c = new QTableWidgetItem(m_doc->programmer()->padText(tr("Pad {RT}")));
        c->setData(TargetRole, 0);
        c->setData(TypeRole, PadDefaultType);
        c->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(r, ControlCol, c);
        QTableWidgetItem *t = new QTableWidgetItem(tr("the hit buttons"));
        t->setFlags(Qt::ItemIsEnabled);
        t->setToolTip(m_doc->programmer()->padText(
            tr("With the pad armed, {RT} held: {A}, {B}, {X} and {Y} fire the cue's hits H1 to H4, and the D-pad "
               "the show's other hits. {RT} alone does nothing. They are the same in every show.")));
        m_table->setItem(r, TargetCol, t);
        const QStringList cells = { tr("Everywhere"), tr("Armed, held with a button"),
                                    tr("No light") };
        const QList<int> cols = { int(PlaceCol), int(ModeCol), int(LampCol) };
        for (int i = 0; i < cols.count(); ++i)
        {
            QTableWidgetItem *x = new QTableWidgetItem(cells.at(i));
            x->setFlags(Qt::ItemIsEnabled);
            m_table->setItem(r, cols.at(i), x);
        }
    }
    /* The rows' menus come after the table in the Tab order, not last in the
       window: opened from another tab, the focus goes to the first in line, and
       a menu that gets it picks its row (and so its key). */
    QWidget *after = m_table;
    for (int r = 0; r < bindings.count(); ++r)
        for (int col : { int(PlaceCol), int(ModeCol) })
            if (QWidget *menu = m_table->cellWidget(r, col))
            {
                QWidget::setTabOrder(after, menu);
                after = menu;
            }
    addBoardRows();
    applyFilter();
    if (keepKey >= 0)
        pickKey(keepKey);
    refreshStop();
    refreshLamps();
    const int gone = int(deletedTargets().size());
    m_deleted->setText(gone == 1 ? tr("⚠ 1 trigger fires something you deleted, so its key does nothing.")
                                 : tr("⚠ %1 triggers fire something you deleted, so their keys do nothing.").arg(gone));
    m_removeDeleted->setText(gone == 1 ? tr("Remove It") : tr("Remove Them"));
    if (m_oneBoard)
    {
        const bool rows = visibleRows() > 0 || !m_search->text().isEmpty();
        m_deleted->setVisible(gone > 0);
        m_removeDeleted->setVisible(gone > 0);
        m_search->setVisible(rows);
        m_table->setVisible(rows);
        m_empty->setVisible(!rows);
        m_remove->setVisible(rows);
        m_remove->setEnabled(false);
        for (const QModelIndex &i : m_table->selectionModel()->selectedRows())
            m_remove->setEnabled(m_remove->isEnabled() || i.data(TypeRole).toInt() > PadDefaultType);
        emit summaryChanged();
        return;
    }
    const bool any = !bindings.isEmpty() || !kept.isEmpty();
    /* Control surfaces off for the show (Q293): the triggers and the encoder
       bank are put away; the Emergency Stop button never is. */
    const bool surfaces = ShowFeatures::isOn(ShowFeatures::ControlSurfaces);
    m_empty->setVisible(surfaces && !any);
    m_search->setVisible(surfaces && any);
    m_deleted->setVisible(surfaces && gone > 0);
    m_removeDeleted->setVisible(surfaces && gone > 0);
    m_table->setVisible(surfaces && (any || padDefault));
    m_remove->setVisible(surfaces);
    m_removeAll->setVisible(surfaces);
    m_dim->setVisible(surfaces && any);     // nothing is lit with no trigger
    m_featureOff->setVisible(!surfaces);
    if (m_encoderBox != nullptr)
        m_encoderBox->setVisible(surfaces);
    m_estop->setVisible(true);
    m_removeAll->setEnabled(any);
    m_remove->setEnabled(any && !m_table->selectionModel()->selectedRows().isEmpty());
    refreshEncoder();
    emit summaryChanged();
}

QString ControlMapPanel::lampText(const ControlMap::Binding &b) const
{
    ControlMap *cm = m_doc->controlMap();
    if (ControlMap::isKey(b))
        return tr("A key has no light");
    // A universe with no feedback line cannot light anything: say so here
    // rather than leave a column that never changes.
    if (m_doc->inputOutputMap()->feedbackPatch(b.universe) == nullptr)
        return tr("No feedback line");
    if (cm->isBlinking(b))
        return ControlMap::lampName(ControlMap::LampHeld);
    const ControlMap::Lamp lamp = cm->lamp(b);
    // Dark because the control is another trigger's here now (Q296), or its
    // place is not live: said, so the table answers "why is it dark".
    if (lamp == ControlMap::LampOff && b.target.type != ControlMap::EmergencyStopTarget
        && cm->targetExists(b.target) && !cm->isArmedOnControl(b))
    {
        if (b.place.scope == ControlMap::NewerPlace)
            return tr("Dark (place from a newer version)");
        // On a game pad's own control (Q324): kept, never fired here.
        if (!cm->padControlReason(b).isEmpty())
            return tr("Dark (kept: a game pad's control)");
        // A show list's GO has this control (Q423): kept, never armed.
        if (!cm->shadowReason(b).isEmpty())
            return tr("Dark (kept: the GO on this control has it)");
        if (!cm->isPlaceLive(b.place))
            return tr("Dark (not live here)");
        // A hit fires only where its own place is live (its trigger may
        // be learned wider, as every old show's is: everywhere).
        if (b.target.type == ControlMap::HitTarget && !cm->surfaceMayFire(b.target))
            return tr("Dark (its hit is not live here)");
        // Only when one is: armed on the control at a narrower place.
        if (!cm->armedOn(b.universe, b.channel).isEmpty())
            return tr("Dark (a narrower place has it)");
        return tr("Dark (not live here)");
    }
    if (lamp == ControlMap::LampStandby && !cm->dimWhenReady())
        return tr("Ready (dark)");
    return ControlMap::lampName(lamp);
}

void ControlMapPanel::refreshLamps()
{
    ControlMap *cm = m_doc->controlMap();
    const QList<ControlMap::Binding> bindings = cm->bindings();
    bool resized = false;
    for (int r = 0; r < bindings.count() && r < m_table->rowCount(); ++r)
    {
        QTableWidgetItem *item = m_table->item(r, LampCol);
        if (item == nullptr)
            continue;
        const QString text = lampText(bindings.at(r));
        resized = resized || item->text() != text;
        item->setText(text);
        item->setToolTip(tr("What the control's light shows now: Dark (pressing it does "
                            "nothing here), Ready, Running, GO held (the double-GO guard "
                            "held a command: two blinks) or Stopped (after an emergency "
                            "stop, until the next GO)."));
    }
    if (m_dim != nullptr)
    {
        m_dim->blockSignals(true);
        m_dim->setChecked(cm->dimWhenReady());
        m_dim->blockSignals(false);
    }
    if (resized)
        fitRows();
}

void ControlMapPanel::fitRows()
{
    // The light's words wrap at about "No feedback line": what it fires
    // keeps the room.
    const int cap = m_table->fontMetrics().horizontalAdvance(tr("No feedback line")) + 16;
    m_table->resizeColumnToContents(LampCol);
    if (m_table->columnWidth(LampCol) > cap)
        m_table->setColumnWidth(LampCol, cap);
    m_lightWidth = m_table->columnWidth(LampCol);
    fitLight();
    fitRowHeights();
}

int ControlMapPanel::widestWord(int column) const
{
    const QFontMetrics fm(m_table->font());
    int widest = 0;
    for (int r = 0; r < m_table->rowCount(); ++r)
        if (const QTableWidgetItem *item = m_table->item(r, column))
            for (const QString &word : item->text().split(QLatin1Char(' '), Qt::SkipEmptyParts))
                widest = qMax(widest, fm.horizontalAdvance(word));
    return widest + 12;         // the cell's margins
}

void ControlMapPanel::fitLight()
{
    /* A board list with long names leaves the table little room (a game
       controller that is not connected, 2026-12-25): the light's words wrap
       more before a name in Fires is cut. */
    m_lightFitAt = m_table->viewport()->width();
    int room = m_lightFitAt - widestWord(TargetCol);
    for (int c : { int(ControlCol), int(PlaceCol), int(ModeCol) })
        room -= m_table->columnWidth(c);
    const int least = qMax(widestWord(LampCol), m_table->horizontalHeader()->sectionSizeHint(LampCol));
    const int width = qMax(qMin(least, m_lightWidth), qMin(m_lightWidth, room));
    if (m_lightWidth > 0 && width != m_table->columnWidth(LampCol))
        m_table->setColumnWidth(LampCol, width);
}

void ControlMapPanel::fitRowHeights()
{
    m_table->resizeRowsToContents();
    // Never lower than its pickers: Works and When pressed stay whole.
    for (int r = 0; r < m_table->rowCount(); ++r)
        for (int c : { int(PlaceCol), int(ModeCol) })
            if (QWidget *w = m_table->cellWidget(r, c))
                if (m_table->rowHeight(r) < w->sizeHint().height() + 2)
                    m_table->setRowHeight(r, w->sizeHint().height() + 2);
}

QString ControlMapPanel::controlText(const ControlMap::Binding &b) const
{
    ControlMap *cm = m_doc->controlMap();
    // In a board's own list a key has the name its drawing has, and no universe.
    const int drawn = m_oneBoard && m_view != nullptr && b.universe == m_board ? m_view->layout().indexOf(b.channel) : -1;
    const QString name = drawn >= 0 ? m_view->keyName(b.channel) : cm->controlName(b.universe, b.channel);
    if (ControlMap::isKey(b) && m_doc->mode() == Doc::Design && cm->isArmed(b.target))
        return tr("%1 · Armed").arg(name);
    return name;
}

void ControlMapPanel::refreshArming()
{
    ControlMap *cm = m_doc->controlMap();
    if (!cm->hasKeyBindings() || !isVisible())
        return;
    const QList<ControlMap::Binding> bindings = cm->bindings();
    for (int r = 0; r < bindings.count() && r < m_table->rowCount(); ++r)
        if (ControlMap::isKey(bindings.at(r)))
            if (QTableWidgetItem *c = m_table->item(r, ControlCol))
                c->setText(controlText(bindings.at(r)));
}

void ControlMapPanel::showEvent(QShowEvent *ev)
{
    refresh();      // names of things renamed since
    QWidget::showEvent(ev);
}

void ControlMapPanel::slotRemove()
{
    QList<ControlMap::Target> targets;
    QList<int> kept;
    for (const QModelIndex &i : m_table->selectionModel()->selectedRows())
    {
        QTableWidgetItem *it = m_table->item(i.row(), ControlCol);
        if (it == nullptr)
            continue;
        if (it->data(TypeRole).toInt() <= PadDefaultType)
            continue;       // the pad's RT default, or a key with no trigger: nothing to remove
        if (it->data(TypeRole).toInt() == KeptType)
            kept << it->data(TargetRole).toInt();
        else
            targets << ControlMap::Target{ ControlMap::TargetType(it->data(TypeRole).toInt()),
                                           it->data(TargetRole).toUInt() };
    }
    for (const ControlMap::Target &t : std::as_const(targets))
        m_doc->controlMap()->removeBinding(t);
    // Last first: each index stays right while the ones after it go.
    std::sort(kept.begin(), kept.end(), std::greater<int>());
    for (int k : std::as_const(kept))
        m_doc->controlMap()->removeKeptTrigger(k);
}

bool ControlMapPanel::selectTarget(const ControlMap::Target &target)
{
    for (int r = 0; r < m_table->rowCount(); ++r)
    {
        QTableWidgetItem *it = m_table->item(r, ControlCol);
        if (it == nullptr || it->data(TypeRole).toInt() < 0
            || ControlMap::TargetType(it->data(TypeRole).toInt()) != target.type
            || it->data(TargetRole).toUInt() != target.id)
            continue;
        m_table->clearSelection();
        m_table->selectRow(r);
        m_table->scrollToItem(it);
        return true;
    }
    return false;
}

bool ControlMapPanel::showKey(quint32 universe, quint32 channel)
{
    m_search->clear();
    for (int r = 0; r < m_table->rowCount(); ++r)
    {
        QTableWidgetItem *it = m_table->item(r, ControlCol);
        if (it == nullptr || m_table->isRowHidden(r) || !it->data(ChannelRole).isValid()
            || it->data(UniverseRole).toUInt() != universe || it->data(ChannelRole).toUInt() != channel)
            continue;
        m_table->clearSelection();
        m_table->selectRow(r);
        m_table->scrollToItem(it);
        return true;
    }
    return false;
}

void ControlMapPanel::slotRemoveAll()
{
    const int n = m_doc->controlMap()->count() + int(m_doc->controlMap()->keptTriggers().count());
    if (n == 0)
        return;
    if (property("noConfirm").toBool()
        || QMessageBox::question(this, tr("Remove all triggers"),
                                 n == 1 ? tr("Remove the trigger? Its control will fire nothing.")
                                       : tr("Remove all %1 triggers? Their controls will fire nothing.").arg(n))
               == QMessageBox::Yes)
        m_doc->controlMap()->removeAll();
}

QString ControlMapPanel::stopRowText(const ControlMap::Binding &b) const
{
    return tr("%1 · %2: learn it on a button").arg(controlText(b), m_doc->controlMap()->stopProblem());
}

void ControlMapPanel::refreshStop()
{
    // Only the stop's button and its row: a flagged stop is shown without
    // rebuilding the table for every message.
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Binding *stop = cm->binding(ControlMap::emergencyStop());
    const QString problem = cm->stopProblem();
    const bool dead = !problem.isEmpty();
    m_estop->setText(stop == nullptr ? tr("Emergency Stop…")
                                     : dead ? tr("Emergency Stop: %1 %2 — learn it on a button…")
                                                  .arg(cm->controlName(stop->universe, stop->channel), problem)
                                            : tr("Emergency Stop: %1…").arg(cm->controlName(stop->universe, stop->channel)));
    m_estop->setStyleSheet(dead ? QStringLiteral("color: white; background: #b00020;") : QString());
    m_estop->setProperty("stopFlagged", dead);
    m_estop->setProperty("stopProblem", problem);
    for (int r = 0; stop != nullptr && r < m_table->rowCount(); ++r)
    {
        QTableWidgetItem *c = m_table->item(r, ControlCol);
        if (c == nullptr || ControlMap::TargetType(c->data(TypeRole).toInt()) != ControlMap::EmergencyStopTarget)
            continue;
        c->setText(dead ? stopRowText(*stop) : controlText(*stop));
        c->setForeground(dead ? QBrush(QColor(0xb0, 0x00, 0x20)) : QBrush());
    }
}

void ControlMapPanel::slotEmergencyStop()
{
    ControlLearnDialog d(m_doc, ControlMap::emergencyStop(), this);
    d.exec();
}

void ControlMapPanel::slotFired(const QString &what)
{
    // A flagged stop stays in the stop's own line ("ALL OFF"), so firing does
    // not hide it; lines about other controls say nothing of it, and a line
    // that already says it is not told twice.
    const QString problem = m_doc->controlMap()->stopProblem();
    const bool stopsOwn = what == tr("ALL OFF");
    m_last->setText(problem.isEmpty() || !stopsOwn || what.contains(problem)
                        ? tr("Last: %1").arg(what)
                        : tr("Last: %1 · Emergency stop: %2").arg(what, problem));
}

/*****************************************************************************
 * Encoder bank
 *****************************************************************************/

void ControlMapPanel::buildEncoderBox(QVBoxLayout *lay)
{
    m_encoderBox = new QGroupBox(tr("Encoder bank"), this);
    m_encoderBox->setObjectName(QStringLiteral("encoderBankBox"));
    m_encoderBox->setToolTip(tr("A MIDI controller with endless encoders turns the attributes of what is "
                                "selected in the Workbench: banks for Intensity, Colour, Position, Beam and "
                                "Gobo / prism"));
    QVBoxLayout *box = new QVBoxLayout(m_encoderBox);

    QHBoxLayout *top = new QHBoxLayout();
    m_encPreset = new QComboBox(m_encoderBox);
    m_encPreset->setObjectName(QStringLiteral("encoderPreset"));
    m_encPreset->addItem(tr("Off"), QString());
    for (const QString &key : EncoderBank::presetKeys())
        m_encPreset->addItem(EncoderBank::presetName(key), key);
    m_encPreset->addItem(tr("Custom"), QStringLiteral("custom"));
    m_encUniverse = new QComboBox(m_encoderBox);
    m_encUniverse->setObjectName(QStringLiteral("encoderUniverse"));
    m_encUniverse->setToolTip(tr("The input universe the controller is patched to"));
    m_encEncoding = new QComboBox(m_encoderBox);
    m_encEncoding->setObjectName(QStringLiteral("encoderEncoding"));
    m_encEncoding->setToolTip(tr("How the encoders say which way they turned. If a knob runs backwards "
                                 "or jumps, try another"));
    for (int e = EncoderBank::TwosComplement; e <= EncoderBank::AbsoluteDelta; ++e)
        m_encEncoding->addItem(EncoderBank::encodingName(EncoderBank::Encoding(e)), e);
    m_encInvert = new QCheckBox(tr("Reverse"), m_encoderBox);
    m_encInvert->setObjectName(QStringLiteral("encoderInvert"));
    m_encInvert->setToolTip(tr("Clockwise lowers the value"));
    m_encLearn = new QPushButton(tr("Learn Encoder 1…"), m_encoderBox);
    m_encLearn->setObjectName(QStringLiteral("encoderLearn"));
    m_encLearn->setToolTip(tr("Turn the first encoder of the controller: the other encoders are the "
                              "channels after it"));
    m_encLearnMore = new QPushButton(tr("Learn More…"), m_encoderBox);
    m_encLearnMore->setObjectName(QStringLiteral("encoderLearnMore"));
    m_encLearnMore->setToolTip(tr("Press or turn the control: it is set as the pushes, a bank button or the "
                                  "rings. The ones that follow are the controls after it"));
    QMenu *more = new QMenu(m_encLearnMore);
    auto learnItem = [&](const QString &text, const QString &name, int target) {
        QAction *a = more->addAction(text);
        a->setObjectName(name);
        a->setData(target);
    };
    learnItem(tr("Push of encoder 1…"), QStringLiteral("encoderLearnPushes"), LearnPushes);
    learnItem(tr("Next-bank button…"), QStringLiteral("encoderLearnNext"), LearnNext);
    learnItem(tr("Previous-bank button…"), QStringLiteral("encoderLearnPrevious"), LearnPrevious);
    learnItem(tr("Bank 1 button (the next four follow)…"), QStringLiteral("encoderLearnDirect"), LearnDirect);
    learnItem(tr("Ring of encoder 1 (turn that encoder)…"), QStringLiteral("encoderLearnRings"), LearnRings);
    more->addSeparator();
    QAction *forget = more->addAction(tr("Forget the Pushes, Bank Buttons and Rings"));
    forget->setObjectName(QStringLiteral("encoderForget"));
    forget->setData(-1);
    m_encLearnMore->setMenu(more);
    top->addWidget(new QLabel(tr("Controller"), m_encoderBox));
    top->addWidget(m_encPreset, 1);
    top->addWidget(m_encUniverse);
    box->addLayout(top);
    QHBoxLayout *mid = new QHBoxLayout();
    mid->addWidget(new QLabel(tr("Encoders"), m_encoderBox));
    mid->addWidget(m_encEncoding, 1);
    mid->addWidget(m_encInvert);
    mid->addWidget(m_encLearn);
    mid->addWidget(m_encLearnMore);
    box->addLayout(mid);

    m_encMap = new QLabel(m_encoderBox);
    m_encMap->setObjectName(QStringLiteral("encoderMap"));
    m_encMap->setWordWrap(true);
    box->addWidget(m_encMap);
    m_encNote = new QLabel(m_encoderBox);
    m_encNote->setObjectName(QStringLiteral("encoderNote"));
    m_encNote->setWordWrap(true);
    m_encNote->setStyleSheet(QStringLiteral("color: gray;"));
    box->addWidget(m_encNote);
    m_encCollision = new ControlCollisionBox(m_encoderBox);
    m_encCollision->setObjectName(QStringLiteral("encoderCollision"));
    box->addWidget(m_encCollision);
    m_encoderBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);      // the table has the spare room
    lay->addWidget(m_encoderBox);
    lay->addStretch(0);     // with no trigger yet the lines stay at the top
    connect(m_encCollision, &ControlCollisionBox::moveRequested, this, [this]() {
        // Take the controls from there, then set them here.
        const int target = m_encPending;
        const quint32 u = m_encCollision->property("learnUniverse").toUInt();
        const quint32 ch = m_encCollision->property("learnChannel").toUInt();
        if (target == LearnNone || !ControlOwners::releaseAll(m_doc, m_encCollision->owners()))
            return;
        m_encCollision->clear();
        m_encPending = LearnNone;
        if (target == ApplyDevice)
            applyEncoderDevice(m_encPendingDevice, m_encPendingKey);
        else
            applyEncoderLearn(target, u, ch);
    });
    connect(m_encCollision, &ControlCollisionBox::cancelled, this, [this]() {
        // Nothing changes: the preset, universe and controls stay as they are.
        m_encPending = LearnNone;
        refreshEncoder();
    });
    // The stop's control is refused by the Control Map itself while it
    // listens: the same refusal here, with no Move It Here.
    connect(m_doc->controlMap(), &ControlMap::refused, this, [this](const QString &) {
        const ControlMap::Binding *stop = m_doc->controlMap()->binding(ControlMap::emergencyStop());
        if (m_encLearning == LearnNone || stop == nullptr)
            return;
        ControlOwners::Owner self;
        self.kind = ControlOwners::Encoder;
        m_encPending = LearnNone;
        m_encCollision->refuse(m_doc, stop->universe, stop->channel,
                               ControlOwners::others(m_doc, stop->universe, stop->channel, self));
    });

    connect(m_encPreset, QOverload<int>::of(&QComboBox::activated), this, &ControlMapPanel::slotEncoderPreset);
    connect(m_encUniverse, QOverload<int>::of(&QComboBox::activated), this, &ControlMapPanel::slotEncoderEdited);
    connect(m_encEncoding, QOverload<int>::of(&QComboBox::activated), this, &ControlMapPanel::slotEncoderEdited);
    connect(m_encInvert, &QCheckBox::clicked, this, &ControlMapPanel::slotEncoderEdited);
    connect(m_encLearn, &QPushButton::clicked, this, &ControlMapPanel::slotEncoderLearn);
    connect(more, &QMenu::triggered, this, &ControlMapPanel::slotEncoderLearnMore);
    connect(m_doc->controlMap(), &ControlMap::heard, this, &ControlMapPanel::slotEncoderHeard);
}

void ControlMapPanel::refreshEncoder()
{
    if (m_encShowing)
        return;
    m_encShowing = true;
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    const EncoderBank::Device d = enc->device();

    QString key = enc->presetKey();
    if (!enc->isEnabled() || d.encoders < 0)
        key.clear();
    else if (m_encPreset->findData(key) < 0)
        key = QStringLiteral("custom");
    m_encPreset->setCurrentIndex(qMax(0, m_encPreset->findData(key)));

    // The input universes of the show.
    m_encUniverse->clear();
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int count = iom != nullptr ? int(iom->universesCount()) : 1;
    for (int u = 0; u < qMax(1, count); ++u)
        m_encUniverse->addItem(tr("Universe %1").arg(u + 1), u);
    m_encUniverse->setCurrentIndex(qBound(0, int(d.universe), m_encUniverse->count() - 1));

    m_encEncoding->setCurrentIndex(qMax(0, m_encEncoding->findData(int(d.encoding))));
    m_encInvert->setChecked(d.invert);

    const bool on = enc->isEnabled();
    m_encUniverse->setEnabled(on);
    m_encEncoding->setEnabled(on);
    m_encInvert->setEnabled(on);
    m_encLearn->setEnabled(on);
    m_encLearnMore->setEnabled(on);

    QString map;
    if (d.encoders >= 0)
    {
        map = tr("Encoders from %1").arg(EncoderBank::controlName(d.encoders));
        if (d.pushes >= 0)
            map += tr(" · pushes from %1").arg(EncoderBank::controlName(d.pushes));
        if (d.bankNext >= 0)
            map += tr(" · next bank %1").arg(EncoderBank::controlName(d.bankNext));
        if (d.bankPrevious >= 0)
            map += tr(" · previous %1").arg(EncoderBank::controlName(d.bankPrevious));
        if (d.bankDirect >= 0)
            map += tr(" · bank buttons from %1").arg(EncoderBank::controlName(d.bankDirect));
        if (d.rings >= 0)
            map += tr(" · rings from %1").arg(EncoderBank::controlName(d.rings));
        if (!on)
            map += tr(" (off)");
    }
    else
    {
        map = tr("Off. Pick the controller to turn the Workbench's selection with its encoders.");
    }
    m_encMap->setText(map);
    m_encNote->setText(key.isEmpty() || key == QLatin1String("custom") ? QString() : EncoderBank::presetNote(key));
    m_encNote->setVisible(!m_encNote->text().isEmpty());
    m_encShowing = false;
}

QList<QPair<quint32, ControlOwners::Owner>> ControlMapPanel::encoderTaken(quint32 universe,
                                                                         const QList<quint32> &channels) const
{
    ControlOwners::Owner self;
    self.kind = ControlOwners::Encoder;
    QList<QPair<quint32, ControlOwners::Owner>> taken;
    for (quint32 ch : channels)
    {
        for (const ControlOwners::Owner &one : ControlOwners::others(m_doc, universe, ch, self))
        {
            bool seen = false;
            for (const QPair<quint32, ControlOwners::Owner> &t : std::as_const(taken))
                seen = seen || t.second.sameAs(one);
            if (!seen)
                taken << qMakePair(ch, one);
        }
    }
    return taken;
}

QList<quint32> ControlMapPanel::encoderChannels(const EncoderBank::Device &d)
{
    // Every control the bank listens to (the rings are feedback lines: they hear nothing).
    QList<quint32> out;
    auto run = [&out](qint32 first, int count) {
        for (int i = 0; first >= 0 && i < count; ++i)
            out << quint32(first) + quint32(i);
    };
    if (d.encoders < 0)
        return out;
    run(d.encoders, d.encoderCount);
    run(d.pushes, d.encoderCount);
    run(d.bankNext, 1);
    run(d.bankPrevious, 1);
    run(d.bankDirect, EncoderBank::bankCount());
    return out;
}

bool ControlMapPanel::setEncoderDevice(const EncoderBank::Device &d, const QString &key)
{
    /* One job per control (Q297), as at Learn: a preset, Custom turned back
       on or another universe hands the bank a whole run of controls; each
       is asked who else listens to it, and a taken one is refused with the
       same box (Move It Here, Cancel). */
    m_encCollision->clear();
    m_encPending = LearnNone;
    const QList<QPair<quint32, ControlOwners::Owner>> taken = encoderTaken(d.universe, encoderChannels(d));
    if (!taken.isEmpty())
    {
        m_encPending = ApplyDevice;
        m_encPendingDevice = d;
        m_encPendingKey = key;
        m_encCollision->refuseRun(m_doc, d.universe, taken);
        refreshEncoder();       // the pickers show what the bank still has
        return false;
    }
    applyEncoderDevice(d, key);
    return true;
}

void ControlMapPanel::applyEncoderDevice(const EncoderBank::Device &d, const QString &key)
{
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    enc->setDevice(d, key);
    enc->setEnabled(true);
    refresh();
}

void ControlMapPanel::slotEncoderPreset(int index)
{
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    const QString key = m_encPreset->itemData(index).toString();
    if (key.isEmpty())
    {
        m_encCollision->clear();
        m_encPending = LearnNone;
        enc->setEnabled(false);
    }
    else if (key == QLatin1String("custom"))
    {
        if (enc->device().encoders >= 0 && !enc->isEnabled())
        {
            setEncoderDevice(enc->device(), enc->presetKey());
            return;
        }
    }
    else
    {
        EncoderBank::Device d = enc->device();
        d.universe = quint32(qMax(0, m_encUniverse->currentData().toInt()));
        if (EncoderBank::preset(key, &d))
        {
            setEncoderDevice(d, key);
            return;
        }
    }
    refresh();
}

void ControlMapPanel::slotEncoderEdited()
{
    if (m_encShowing)
        return;
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    EncoderBank::Device d = enc->device();
    if (d.encoders < 0)
        return;
    const quint32 was = d.universe;
    d.universe = quint32(qMax(0, m_encUniverse->currentData().toInt()));
    d.encoding = EncoderBank::Encoding(m_encEncoding->currentData().toInt());
    d.invert = m_encInvert->isChecked();
    // Another universe: other controls, asked as a Learn asks.
    const bool on = enc->isEnabled();
    if (d.universe != was && on)
    {
        setEncoderDevice(d, enc->presetKey());
        return;
    }
    enc->setDevice(d, enc->presetKey());
    enc->setEnabled(on);        // off stays off (its controls are asked when it is turned on)
    refresh();
}

void ControlMapPanel::startEncoderLearn(int target)
{
    endEncoderLearn();
    m_encLearning = target;
    if (target == LearnEncoders)
    {
        m_encLearn->setText(tr("Turn Encoder 1…"));
    }
    else
    {
        const QString what = target == LearnPushes ? tr("Push encoder 1…")
                           : target == LearnNext ? tr("Press next bank…")
                           : target == LearnPrevious ? tr("Press previous bank…")
                           : target == LearnDirect ? tr("Press bank 1…") : tr("Turn Encoder 1…");
        m_encLearnMore->setText(what);
    }
    m_doc->controlMap()->listen();
}

void ControlMapPanel::hideEvent(QHideEvent *ev)
{
    // A learn left waiting when the panel goes away must not go on listening.
    if (m_encLearning != LearnNone)
        endEncoderLearn();
    QWidget::hideEvent(ev);
}

void ControlMapPanel::endEncoderLearn()
{
    if (m_encLearning != LearnNone)
        m_doc->controlMap()->stopListening();
    m_encLearning = LearnNone;
    m_encLearn->setText(tr("Learn Encoder 1…"));
    m_encLearnMore->setText(tr("Learn More…"));
}

void ControlMapPanel::slotEncoderLearn()
{
    startEncoderLearn(LearnEncoders);
}

void ControlMapPanel::slotEncoderLearnMore(QAction *action)
{
    const int target = action->data().toInt();
    if (target < 0)
    {
        // Forget: the controls a preset or a learn set, other than the encoders.
        EncoderBank *enc = m_doc->controlMap()->encoderBank();
        EncoderBank::Device d = enc->device();
        d.pushes = d.rings = d.bankNext = d.bankPrevious = d.bankDirect = d.bankLamps = -1;
        enc->setDevice(d, QStringLiteral("custom"));
        refresh();
        return;
    }
    startEncoderLearn(target);
}

void ControlMapPanel::slotEncoderHeard(quint32 universe, quint32 channel)
{
    if (m_encLearning == LearnNone)
        return;
    const int target = m_encLearning;
    endEncoderLearn();
    m_encCollision->clear();
    m_encPending = LearnNone;

    /* One job per control (Q297): every control the learn would hand the
       bank -- a run of encoders, pushes or bank buttons from the one heard --
       is asked who else listens to it. The rings are feedback lines: they
       hear nothing. */
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    const EncoderBank::Device d = enc->device();
    QList<quint32> channels;
    if (target != LearnRings)
    {
        const int run = target == LearnEncoders || target == LearnPushes ? d.encoderCount
                      : target == LearnDirect ? EncoderBank::bankCount() : 1;
        for (int i = 0; i < run; ++i)
            channels << channel + quint32(i);
    }
    /* A control heard on another universe moves the whole bank there (its
       encoders, pushes and bank buttons): each of them is asked there too,
       as a universe chosen in the box is. */
    if (universe != d.universe && enc->isEnabled())
    {
        for (quint32 ch : encoderChannels(learnedDevice(d, target, universe, channel)))
            if (!channels.contains(ch))
                channels << ch;
    }
    if (!channels.isEmpty())
    {
        const QList<QPair<quint32, ControlOwners::Owner>> taken = encoderTaken(universe, channels);
        if (!taken.isEmpty())
        {
            m_encPending = target;
            m_encCollision->setProperty("learnUniverse", universe);
            m_encCollision->setProperty("learnChannel", channel);
            // Each owner with its own control, not all under the first one taken.
            m_encCollision->refuseRun(m_doc, universe, taken);
            return;
        }
    }
    applyEncoderLearn(target, universe, channel);
}

void ControlMapPanel::applyEncoderLearn(int target, quint32 universe, quint32 channel)
{
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    enc->setDevice(learnedDevice(enc->device(), target, universe, channel), QStringLiteral("custom"));
    refresh();
}

EncoderBank::Device ControlMapPanel::learnedDevice(EncoderBank::Device d, int target,
                                                   quint32 universe, quint32 channel)
{
    d.universe = universe;
    const qint32 ch = qint32(channel);
    switch (target)
    {
    case LearnEncoders: d.encoders = ch; break;
    case LearnPushes: d.pushes = ch; break;
    case LearnNext: d.bankNext = ch; break;
    case LearnPrevious: d.bankPrevious = ch; break;
    case LearnDirect:
        // The lamps are the buttons' own lines unless they were set apart.
        if (d.bankLamps < 0 || d.bankLamps == d.bankDirect)
            d.bankLamps = ch;
        d.bankDirect = ch;
        break;
    case LearnRings: d.rings = ch; break;
    }
    return d;
}
