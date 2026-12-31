/*
  Q Light Controller
  fixturegroupeditor.cpp

  Copyright (c) Heikki Junnila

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

#include <QTableWidgetItem>
#include <QTableWidget>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QInputDialog>
#include <QMenu>
#include <QHeaderView>
#include <QSettings>
#include <QLineEdit>
#include <QSpinBox>
#include <QDebug>
#include <QEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDataStream>
#include <QApplication>
#include <QMouseEvent>
#include <QItemSelectionModel>
#include <QItemSelection>
#include <QRubberBand>
#include <QShortcut>
#include <QKeySequence>
#include <QDrag>
#include <QTimer>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <algorithm>
#include <climits>

#include "fixturegroupeditor.h"
#include "fixturemanager.h"
#include "rigowner.h"
#include "fixturetreewidget.h"
#include "fixtureselection.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "doc.h"
#include "itemicons.h"
#include "focusmenu.h"
#include "contextmenus.h"

// A short tag for what THIS ONE head actually emits -- "RGB"/"RGBW"/"W"/
// "Wheel" -- so a grid cell reads as more than just "some head of this
// fixture" when heads of the same physical unit differ (e.g. an RGB head
// and a separate White head split into different groups; see the per-head
// drag feature above). Mirrors classifyFixture()'s whole-fixture RGBW/wheel
// detection (fixturevisualtraits.cpp), scoped to one head's own channels.
static QString headColorTag(Fixture *fxi, int headIndex)
{
    if (fxi == NULL || fxi->fixtureMode() == NULL)
        return QString();
    if (headIndex < 0 || headIndex >= fxi->heads())
        return QString();

    QLCFixtureMode *mode = fxi->fixtureMode();
    const QLCFixtureHead head = fxi->head(headIndex);

    QSet<int> colours;
    bool hasWheel = false;
    bool hasWhite = false;
    bool hasAmber = false;
    foreach (quint32 ch, head.channels())
    {
        QLCChannel *c = mode->channel(ch);
        if (c == NULL)
            continue;
        if (c->group() == QLCChannel::Colour)
        {
            if (c->colour() == QLCChannel::NoColour)
                hasWheel = true;
            else if (c->colour() == QLCChannel::White)
                hasWhite = true;
            else if (c->colour() == QLCChannel::Amber)
                hasAmber = true;
            else
                colours.insert(int(c->colour()));
        }
        else if (c->group() == QLCChannel::Intensity && c->colour() != QLCChannel::NoColour)
        {
            if (c->colour() == QLCChannel::White)
                hasWhite = true;
            else if (c->colour() == QLCChannel::Amber)
                hasAmber = true;
            else
                colours.insert(int(c->colour()));
        }
    }

    if (hasWheel)
        return QObject::tr("Wheel");
    if (colours.size() >= 3)
    {
        QString tag = QStringLiteral("RGB");
        if (hasWhite) tag += "W";
        if (hasAmber) tag += "A";
        return tag;
    }
    if (hasWhite)
        return QObject::tr("W");
    if (hasAmber)
        return QObject::tr("Amber");
    return QString(); // plain dimmer/other -- nothing colour-specific to show
}

#define SETTINGS_GEOMETRY "fixturegroupeditor/geometry"

#define PROP_FIXTURE Qt::UserRole
// Deliberately NOT PROP_HEAD: fixturetreewidget.h already defines that name as
// UserRole + 3 and is pulled in above, so this file was silently redefining it.
// The two are different roles on different widgets -- the grid cells here are
// not FixtureTreeWidget items -- so give this one its own name rather than
// letting whichever #define came last win.
#define GRID_PROP_HEAD Qt::UserRole + 1

// Mime type marking an internal drag of selected grid cells (payload is
// carried in member state, not the mime data itself).
static const char *CELLS_DRAG_MIME = "application/x-qlc-groupcells";

FixtureGroupEditor::FixtureGroupEditor(FixtureGroup* grp, Doc* doc, QWidget* parent)
    : QWidget(parent)
    , m_grp(grp)
    , m_doc(doc)
{
    Q_ASSERT(grp != NULL);
    Q_ASSERT(doc != NULL);

    setupUi(this);

    m_nameEdit->setText(m_grp->name());
    m_xSpin->setValue(m_grp->size().width());
    m_ySpin->setValue(m_grp->size().height());

    connect(m_nameEdit, SIGNAL(textEdited(const QString&)),
            this, SLOT(slotNameEdited(const QString&)));
    // The name typed here is one rig undo step once the field is left
    // (Return, Tab, a click away), not one a key.
    m_nameBefore = m_grp->name();
    connect(m_nameEdit, &QLineEdit::editingFinished, this, [this]() {
        FixtureManager::recordGroupRename(m_doc, m_grp->id(), m_nameBefore);
        m_nameBefore = m_grp->name();
    });
    // Renamed elsewhere (in place in the Fixtures tree, Layers, an undo):
    // follow it. Typing here sets the same name, so this leaves the field
    // alone then.
    connect(m_grp, &FixtureGroup::nameChanged, this, [this]() {
        if (m_nameEdit->text() != m_grp->name())
        {
            m_nameEdit->setText(m_grp->name());
            m_nameBefore = m_grp->name();
        }
    });
    connect(m_xSpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotXSpinValueChanged(int)));
    connect(m_ySpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotYSpinValueChanged(int)));

    connect(m_rightButton, SIGNAL(clicked()),
            this, SLOT(slotRightClicked()));
    connect(m_leftButton, SIGNAL(clicked()),
            this, SLOT(slotLeftClicked()));
    connect(m_downButton, SIGNAL(clicked()),
            this, SLOT(slotDownClicked()));
    connect(m_upButton, SIGNAL(clicked()),
            this, SLOT(slotUpClicked())),
    connect(m_removeButton, SIGNAL(clicked()),
            this, SLOT(slotRemoveFixtureClicked()));

    // Add a whole fixture group as a block (preserving its layout).
    QPushButton *addGroupBtn = new QPushButton(tr("Add Group as Block…"), this);
    // Don't let Enter in the name field trigger this — it should just commit the
    // name (which updates live as you type).
    addGroupBtn->setAutoDefault(false);
    addGroupBtn->setDefault(false);
    horizontalLayout->addWidget(addGroupBtn);
    connect(addGroupBtn, SIGNAL(clicked()), this, SLOT(slotAddGroupBlock()));

    /* Who the group's fixtures belong to (board Q137, docs/design/VENUES.md): the tour
       package, or the house rig of the venue it is in. Each fixture follows
       unless Fixture Properties says otherwise. */
    QLabel *ownerLabel = new QLabel(tr("Owner:"), this);
    horizontalLayout->addWidget(ownerLabel);
    m_ownerCombo = new QComboBox(this);
    m_ownerCombo->setObjectName(QStringLiteral("fgOwner"));
    m_ownerCombo->addItem(tr("Not set (Tour)"), int(RigOwner::Unset));
    foreach (RigOwner::Owner o, RigOwner::owners())
        m_ownerCombo->addItem(RigOwner::displayName(o), int(o));
    m_ownerCombo->setToolTip(tr("Tour and Rental fixtures travel with the show. House fixtures are the "
                                "room's: with a venue applied they are kept in that venue's file, and "
                                "switching venue swaps them. The group's fixtures follow it unless one "
                                "says otherwise in Fixture Properties."));
    m_ownerCombo->setCurrentIndex(qMax(0, m_ownerCombo->findData(int(m_grp->owner()))));
    horizontalLayout->addWidget(m_ownerCombo);
    connect(m_ownerCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        const RigOwner::Owner o = RigOwner::Owner(m_ownerCombo->currentData().toInt());
        if (o == m_grp->owner())
            return;
        m_grp->setOwner(o);
        m_doc->setModified();
    });
    connect(m_grp, &FixtureGroup::changed, this, [this]() {
        const int at = m_ownerCombo->findData(int(m_grp->owner()));
        if (at >= 0 && at != m_ownerCombo->currentIndex())
        {
            const QSignalBlocker block(m_ownerCombo);
            m_ownerCombo->setCurrentIndex(at);
        }
    });

    /* Group master (0.4): a fader on the Run tab (and a VC slider's Group
       master mode) that scales this group's intensity, as the Grand Master
       does everything's. */
    m_masterCheck = new QCheckBox(tr("Group master"), this);
    m_masterCheck->setObjectName(QStringLiteral("fgMaster"));
    m_masterCheck->setToolTip(tr("Give this group an intensity master: a fader on the Run tab, and one a "
                                 "Virtual Console slider can take, that scales the group's dimmers like the "
                                 "Grand Master (positions and colours are left alone)."));
    m_masterCheck->setChecked(m_grp->hasMaster());
    horizontalLayout->addWidget(m_masterCheck);

    // Which way effects on it run: as its lights stand, or by its grid.
    QLabel *viewLabel = new QLabel(tr("Effects run across:"), this);
    QHBoxLayout *viewRow = new QHBoxLayout;
    viewRow->addWidget(viewLabel);
    m_viewCombo = new QComboBox(this);
    m_viewCombo->setObjectName(QStringLiteral("fgEffectsAcross"));
    m_viewCombo->setToolTip(GroupEdits::viewTip());
    viewRow->addWidget(m_viewCombo);
    viewRow->addStretch();
    gridLayout->addLayout(viewRow, gridLayout->rowCount(), 0, 1, gridLayout->columnCount());
    auto showView = [this]() {
        const QSignalBlocker block(m_viewCombo);
        m_viewCombo->clear();
        for (FixtureGroup::PlotView v : GroupEdits::views(m_grp->plotView()))
            m_viewCombo->addItem(GroupEdits::viewName(v), int(v));
        m_viewCombo->setCurrentIndex(qMax(0, m_viewCombo->findData(int(m_grp->plotView()))));
    };
    showView();
    connect(m_grp, &FixtureGroup::changed, m_viewCombo, showView);
    connect(m_viewCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int at) {
        m_grp->setPlotView(FixtureGroup::PlotView(m_viewCombo->itemData(at).toInt()));
        m_doc->setModified();
    });
    connect(m_masterCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_grp->setMaster(on);
    });
    connect(m_grp, &FixtureGroup::masterChanged, this, [this]() {
        if (m_masterCheck->isChecked() != m_grp->hasMaster())
        {
            const QSignalBlocker block(m_masterCheck);
            m_masterCheck->setChecked(m_grp->hasMaster());
        }
    });

    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setIconSize(QSize(20, 20));

    // Accept fixtures dragged from the fixture tree, dropped onto a cell.
    m_table->setAcceptDrops(true);
    m_table->viewport()->setAcceptDrops(true);
    m_table->viewport()->installEventFilter(this);

    // Right-click a sub-group cell to move the whole sub-group as a unit.
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, SIGNAL(customContextMenuRequested(QPoint)),
            this, SLOT(slotTableContextMenu(QPoint)));

    // Coalesce the burst of sectionResized signals (Stretch mode emits one per
    // column) into a single font relayout, so rendering stays cheap.
    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(0);
    connect(m_resizeTimer, SIGNAL(timeout()), this, SLOT(relayoutCellFonts()));

    // Wireframe shown over the destination while dragging a block.
    m_dropBand = new QRubberBand(QRubberBand::Rectangle, m_table->viewport());

    // Ctrl+Z undoes the last layout edit.
    QShortcut *undoSc = new QShortcut(QKeySequence::Undo, this);
    undoSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(undoSc, SIGNAL(activated()), this, SLOT(slotUndo()));

    updateTable();
}

bool FixtureGroupEditor::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_table->viewport())
    {
        const char *mimeType = FixtureTreeWidget::fixtureDragMimeType();
        const char *headMimeType = FixtureTreeWidget::headDragMimeType();

        // --- Selection & internal drag -------------------------------------
        // We drive selection ourselves (index-precise) so it never over-grabs:
        //  - Shift+click/drag: rectangle from the stored anchor to the cursor.
        //  - Ctrl+click:       toggle a single cell.
        //  - plain press on an occupied cell: arm a block move.
        //  - plain press on an empty cell:    start a marquee selection.
        if (event->type() == QEvent::MouseButtonPress)
        {
            QMouseEvent *me = static_cast<QMouseEvent*>(event);
            m_dragMode = NoDrag;
            if (me->button() == Qt::LeftButton)
            {
                const QLCPoint cell = cellAt(me->pos());
                const QModelIndex idx = m_table->model()->index(cell.y(), cell.x());
                const Qt::KeyboardModifiers mods = me->modifiers();
                m_dragStartPos = me->pos();

                if (mods & Qt::ShiftModifier)
                {
                    // Extend a rectangle from the existing anchor; let a drag
                    // keep extending it.
                    selectCellRange(m_marqueeAnchor, cell);
                    m_dragMode = Marquee;
                    return true;
                }
                if (mods & Qt::ControlModifier)
                {
                    m_table->selectionModel()->select(idx, QItemSelectionModel::Toggle);
                    m_table->setCurrentCell(cell.y(), cell.x(), QItemSelectionModel::NoUpdate);
                    slotCellActivated(cell.y(), cell.x());
                    m_marqueeAnchor = cell;
                    return true;
                }
                if (mods == Qt::NoModifier)
                {
                    m_marqueeAnchor = cell; // anchor for a later Shift+click
                    const bool occupied = m_table->item(cell.y(), cell.x()) != NULL;
                    if (occupied)
                    {
                        // Keep an existing multi-selection so it can be dragged;
                        // otherwise select just this cell.
                        if (m_table->selectionModel()->isSelected(idx) == false)
                        {
                            m_table->clearSelection();
                            m_table->setCurrentCell(cell.y(), cell.x(),
                                                    QItemSelectionModel::ClearAndSelect);
                            slotCellActivated(cell.y(), cell.x());
                        }
                        m_dragMode = MoveBlock;
                    }
                    else
                    {
                        selectCellRange(cell, cell);
                        m_dragMode = Marquee;
                    }
                    return true;
                }
            }
        }
        else if (event->type() == QEvent::MouseMove)
        {
            QMouseEvent *me = static_cast<QMouseEvent*>(event);
            if ((me->buttons() & Qt::LeftButton) == 0)
                return false;
            if (m_dragMode == Marquee)
            {
                selectCellRange(m_marqueeAnchor, cellAt(me->pos()));
                return true;
            }
            if (m_dragMode == MoveBlock)
            {
                if ((me->pos() - m_dragStartPos).manhattanLength()
                        >= QApplication::startDragDistance())
                {
                    m_dragMode = NoDrag;
                    startCellDrag();
                }
                return true;
            }
        }
        else if (event->type() == QEvent::MouseButtonRelease)
        {
            if (m_dragMode != NoDrag)
            {
                m_dragMode = NoDrag;
                return true;
            }
        }

        if (event->type() == QEvent::DragEnter)
        {
            QDragEnterEvent *de = static_cast<QDragEnterEvent*>(event);
            if (de->mimeData()->hasFormat(mimeType) ||
                de->mimeData()->hasFormat(headMimeType) ||
                de->mimeData()->hasFormat(CELLS_DRAG_MIME)) { de->acceptProposedAction(); return true; }
        }
        else if (event->type() == QEvent::DragMove)
        {
            QDragMoveEvent *dm = static_cast<QDragMoveEvent*>(event);
            // Internal block move: show the wireframe and only accept the drop
            // where the block would actually fit.
            if (dm->mimeData()->hasFormat(CELLS_DRAG_MIME))
            {
                const QLCPoint c = cellAt(dm->position().toPoint());
                const int dx = c.x() - m_dragAnchor.x();
                const int dy = c.y() - m_dragAnchor.y();
                showDropPreview(dx, dy);
                if (canMoveHeads(m_dragCells, dx, dy))
                    dm->acceptProposedAction();
                else
                    dm->ignore();
                return true;
            }
            if (dm->mimeData()->hasFormat(mimeType) ||
                dm->mimeData()->hasFormat(headMimeType)) { dm->acceptProposedAction(); return true; }
        }
        else if (event->type() == QEvent::DragLeave)
        {
            hideDropPreview();
        }
        else if (event->type() == QEvent::Drop)
        {
            QDropEvent *dr = static_cast<QDropEvent*>(event);

            // Internal move of selected cells.
            if (dr->mimeData()->hasFormat(CELLS_DRAG_MIME))
            {
                hideDropPreview();
                const QLCPoint c = cellAt(dr->position().toPoint());
                const int dx = c.x() - m_dragAnchor.x();
                const int dy = c.y() - m_dragAnchor.y();
                if (dx != 0 || dy != 0)
                {
                    // Defer the table rebuild until the drop fully returns
                    // (consistent with the other drop handlers; avoids
                    // rebuilding the widget from inside its own drop).
                    const QList<QLCPoint> cells = m_dragCells;
                    QTimer::singleShot(0, this, [this, cells, dx, dy]() {
                        moveHeads(cells, dx, dy);
                    });
                }
                dr->acceptProposedAction();
                return true;
            }

            bool hasFixtures = dr->mimeData()->hasFormat(mimeType);
            bool hasHeads = dr->mimeData()->hasFormat(headMimeType);
            if (hasFixtures == false && hasHeads == false)
                return false;

            // Cell under the cursor (fall back to the current cell).
            QModelIndex idx = m_table->indexAt(dr->position().toPoint());
            int col = idx.isValid() ? idx.column() : m_column;
            int row = idx.isValid() ? idx.row() : m_row;

            int maxX = m_grp->size().width() - 1;
            int maxY = m_grp->size().height() - 1;
            bool added = false;
            beginEdit();

            if (hasFixtures)
            {
                QByteArray data = dr->mimeData()->data(mimeType);
                QDataStream stream(&data, QIODevice::ReadOnly);
                while (stream.atEnd() == false)
                {
                    quint32 fid = 0;
                    stream >> fid;
                    if (m_doc->fixture(fid) == NULL)
                        continue;
                    // assignFixture places all of the fixture's heads from this
                    // cell; spread successive fixtures across the row.
                    if (m_grp->assignFixture(fid, QLCPoint(col, row)))
                    {
                        added = true;
                        maxX = qMax(maxX, col);
                        maxY = qMax(maxY, row);
                        col++;
                    }
                }
            }

            if (hasHeads)
            {
                QByteArray headData = dr->mimeData()->data(headMimeType);
                QDataStream headStream(&headData, QIODevice::ReadOnly);
                while (headStream.atEnd() == false)
                {
                    quint32 fid = 0;
                    quint32 headIdx = 0;
                    headStream >> fid >> headIdx;
                    if (m_doc->fixture(fid) == NULL)
                        continue;
                    // One head per cell; spread successive heads across the row.
                    if (m_grp->assignHead(QLCPoint(col, row), GroupHead(fid, int(headIdx))))
                    {
                        added = true;
                        maxX = qMax(maxX, col);
                        maxY = qMax(maxY, row);
                        col++;
                    }
                }
            }

            if (added)
            {
                if (maxX + 1 > m_grp->size().width() || maxY + 1 > m_grp->size().height())
                {
                    m_grp->setSize(QSize(qMax(maxX + 1, m_grp->size().width()),
                                         qMax(maxY + 1, m_grp->size().height())));
                    m_xSpin->blockSignals(true); m_xSpin->setValue(m_grp->size().width());  m_xSpin->blockSignals(false);
                    m_ySpin->blockSignals(true); m_ySpin->setValue(m_grp->size().height()); m_ySpin->blockSignals(false);
                }
                endEdit();
            }
            else
            {
                cancelEdit();
            }
            dr->acceptProposedAction();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void FixtureGroupEditor::startCellDrag()
{
    // Capture the occupied selected cells; the anchor is the cell the drag
    // started on (so the drop point yields the move delta).
    m_dragCells.clear();
    foreach (QTableWidgetItem *item, m_table->selectedItems())
    {
        if (item != NULL)
            m_dragCells << QLCPoint(item->column(), item->row());
    }
    if (m_dragCells.isEmpty())
        return;

    const QModelIndex anchorIdx = m_table->indexAt(m_dragStartPos);
    m_dragAnchor = anchorIdx.isValid()
            ? QLCPoint(anchorIdx.column(), anchorIdx.row())
            : m_dragCells.first();

    QDrag *drag = new QDrag(m_table);
    QMimeData *mime = new QMimeData;
    mime->setData(CELLS_DRAG_MIME, QByteArray("1")); // payload kept in members
    drag->setMimeData(mime);
    drag->exec(Qt::MoveAction);
    hideDropPreview(); // in case the drag ended outside the viewport
}

FixtureGroupEditor::~FixtureGroupEditor()
{
}

void FixtureGroupEditor::updateTable()
{
    // Store these since they might get reset
    int savedRow = m_row;
    int savedCol = m_column;

    // Freeze repaints/relayouts while we tear down and rebuild every cell.
    m_table->setUpdatesEnabled(false);

    disconnect(m_table, SIGNAL(cellChanged(int,int)),
               this, SLOT(slotCellChanged(int,int)));
    disconnect(m_table, SIGNAL(cellPressed(int,int)),
               this, SLOT(slotCellActivated(int,int)));
    disconnect(m_table->horizontalHeader(), SIGNAL(sectionResized(int,int,int)),
            this, SLOT(slotResized()));

    m_table->clear();

    m_table->setRowCount(m_grp->size().height());
    m_table->setColumnCount(m_grp->size().width());

    QMapIterator <QLCPoint,GroupHead> it(m_grp->headsMap());
    while (it.hasNext() == true)
    {
        it.next();

        QLCPoint pt(it.key());

        GroupHead head(it.value());
        Fixture* fxi = m_doc->fixture(head.fxi);
        if (fxi == NULL)
            continue;

        QIcon icon = ItemIcons::fixtureIcon(fxi);
        const QString colorTag = headColorTag(fxi, head.head);
        QString str = fxi->isPatched()
            ? QString("%1 H:%2\nA:%3 U:%4").arg(fxi->name())
                                          .arg(head.head + 1)
                                          .arg(fxi->address() + 1)
                                          .arg(fxi->universe() + 1)
            : QString("%1 H:%2\n%3").arg(fxi->name())
                                   .arg(head.head + 1)
                                   .arg(tr("unpatched"));
        if (colorTag.isEmpty() == false)
            str += QStringLiteral("\n[%1]").arg(colorTag);

        QTableWidgetItem* item = new QTableWidgetItem(icon, str);
        item->setData(PROP_FIXTURE, head.fxi);
        item->setData(GRID_PROP_HEAD, head.head);
        item->setToolTip(str);

        // Colour cells by sub-group so blocks pasted from another group are
        // visually distinct (stable hue per sub-group id).
        const quint32 sg = m_grp->headSubGroup(pt);
        if (sg != 0)
            item->setBackground(QBrush(QColor::fromHsv(int((sg * 53) % 360), 90, 235)));

        m_table->setItem(pt.y(), pt.x(), item);
    }

    connect(m_table, SIGNAL(cellPressed(int,int)),
            this, SLOT(slotCellActivated(int,int)));
    connect(m_table, SIGNAL(cellChanged(int,int)),
            this, SLOT(slotCellChanged(int,int)));
    connect(m_table->horizontalHeader(), SIGNAL(sectionResized(int,int,int)),
            this, SLOT(slotResized()));

    if (savedRow < m_table->rowCount() && savedCol < m_table->columnCount())
    {
        m_row = savedRow;
        m_column = savedCol;
    }
    else
    {
        m_row = 0;
        m_column = 0;
    }

    m_table->setCurrentCell(m_row, m_column);

    m_table->setUpdatesEnabled(true);
    relayoutCellFonts();
}

void FixtureGroupEditor::slotNameEdited(const QString& text)
{
    m_grp->setName(text);
}

void FixtureGroupEditor::slotXSpinValueChanged(int value)
{
    // Return in the box says it again, unchanged: that is no edit.
    if (value == m_grp->size().width())
        return;
    m_grp->setSize(QSize(value, m_grp->size().height()));
    updateTable();
}

void FixtureGroupEditor::slotYSpinValueChanged(int value)
{
    if (value == m_grp->size().height())
        return;
    m_grp->setSize(QSize(m_grp->size().width(), value));
    updateTable();
}

void FixtureGroupEditor::slotRightClicked()
{
    addFixtureHeads(Qt::RightArrow);
}

void FixtureGroupEditor::slotLeftClicked()
{
    addFixtureHeads(Qt::LeftArrow);
}

void FixtureGroupEditor::slotDownClicked()
{
    addFixtureHeads(Qt::DownArrow);
}

void FixtureGroupEditor::slotUpClicked()
{
    addFixtureHeads(Qt::UpArrow);
}


void FixtureGroupEditor::slotRemoveFixtureClicked()
{
    // Remove every selected occupied cell (falls back to the current cell).
    QList<QLCPoint> pts;
    foreach (QTableWidgetItem *item, m_table->selectedItems())
        if (item != NULL)
            pts << QLCPoint(item->column(), item->row());
    if (pts.isEmpty() && m_table->currentItem() != NULL)
        pts << QLCPoint(m_column, m_row);
    if (pts.isEmpty())
        return;
    if (std::any_of(pts.begin(), pts.end(), [this](const QLCPoint &p) { return m_grp->head(p).isValid(); })
        && !GroupEdits::confirmTakingOut(m_doc, m_grp->id(), this))
        return;

    beginEdit();
    bool removed = false;
    foreach (const QLCPoint &p, pts)
        if (m_grp->resignHead(p))
            removed = true;
    if (removed)
    {
        const QScopedValueRollback<bool> asked(m_removing, true);
        endEdit();
    }
    else
        cancelEdit();
}

void FixtureGroupEditor::slotCellActivated(int row, int column)
{
    m_row = row;
    m_column = column;

    if (m_table->currentItem() == NULL)
        m_removeButton->setEnabled(false);
    else
        m_removeButton->setEnabled(true);
}

void FixtureGroupEditor::slotCellChanged(int row, int column)
{
    if (row < 0 || column < 0)
    {
        updateTable();
        return;
    }

    QMap <QLCPoint,GroupHead> hash = m_grp->headsMap();
    QLCPoint from(m_column, m_row);
    QLCPoint to(column, row);
    GroupHead fromHead;
    GroupHead toHead;

    if (hash.contains(from) == true)
        fromHead = hash[from];
    if (hash.contains(to) == true)
        toHead = hash[to];

    m_grp->swap(from, to);

    updateTable();
    m_table->setCurrentCell(row, column);
    slotCellActivated(row, column);
}

void FixtureGroupEditor::slotResized()
{
    // Stretch mode fires sectionResized once per column; coalesce the burst
    // into a single relayout on the next event-loop pass.
    m_resizeTimer->start();
}

void FixtureGroupEditor::relayoutCellFonts()
{
    // Fitting each cell's font is O(cells); for big groups it dominates render
    // time (and the result is illegibly small anyway). Skip it past a cap and
    // let the cells use the default font.
    static const int kFontFitCellCap = 600;
    if (m_table->rowCount() * m_table->columnCount() > kFontFitCellCap)
        return;

    disconnect(m_table, SIGNAL(cellChanged(int,int)),
               this, SLOT(slotCellChanged(int,int)));

    float cellWidth = (float)(m_table->columnWidth(0) - m_table->iconSize().width());
    QFont font = m_table->font();
    QFontMetrics fm(font);
    float pSizeF = font.pointSizeF();

    for (int y = 0; y < m_table->rowCount(); y++)
    {
        for (int x = 0; x < m_table->columnCount(); x++)
        {
            QTableWidgetItem* item = m_table->item(y, x);
            if (item != NULL)
            {
                QFont scaledFont = font;
                float baseWidth  = (float)fm.horizontalAdvance(item->text());
                float factor = cellWidth / baseWidth;
                if (factor != 1)
                    scaledFont.setPointSizeF((pSizeF * factor) + 2);
                else
                    scaledFont.setPointSize(font.pointSize() - 2);

                item->setFont(scaledFont);
            }
        }
    }

    connect(m_table, SIGNAL(cellChanged(int,int)),
            this, SLOT(slotCellChanged(int,int)));
}

void FixtureGroupEditor::addFixtureHeads(Qt::ArrowType direction)
{
    FixtureSelection fs(this, m_doc);
    fs.setMultiSelection(true);
    fs.setSelectionMode(FixtureSelection::Heads);
    fs.setDisabledHeads(m_grp->headList());
    if (fs.exec() == QDialog::Accepted)
    {
        int row = m_row;
        int col = m_column;
        beginEdit();
        foreach (GroupHead gh, fs.selectedHeads())
        {
            m_grp->assignHead(QLCPoint(col, row), gh);
            if (direction == Qt::RightArrow)
                col++;
            else if (direction == Qt::DownArrow)
                row++;
            else if (direction == Qt::LeftArrow)
                col--;
            else if (direction == Qt::UpArrow)
                row--;
        }

        endEdit();
        m_table->setCurrentCell(row, col);
    }
}

void FixtureGroupEditor::fillCellMenu(QMenu *out, const QLCPoint &pt)
{
    const GroupHead gh = m_grp->head(pt);
    if (gh.isValid() == false)
        return; // empty cell

    // The fixtures of the cells picked, the clicked one first.
    QList<quint32> fixtures = { gh.fxi };
    int heads = 0;
    foreach (QTableWidgetItem *item, m_table->selectedItems())
    {
        const GroupHead h = m_grp->head(QLCPoint(item->column(), item->row()));
        if (h.isValid() == false)
            continue;
        heads++;
        if (fixtures.contains(h.fxi) == false)
            fixtures << h.fxi;
    }

    out->setToolTipsVisible(true);
    ContextMenu menu(out);
    auto moves = [this, &menu](const QString &title, const QString &name, const QList<QLCPoint> &pts) {
        QMenu *sub = menu.addMenu(ContextMenu::Place, title, name);
        const QList<QPair<QString, QPoint> > ways = { { tr("Up"), QPoint(0, -1) }, { tr("Down"), QPoint(0, 1) },
                                                      { tr("Left"), QPoint(-1, 0) }, { tr("Right"), QPoint(1, 0) } };
        for (const auto &w : ways)
        {
            const QPoint d = w.second;
            QAction *a = sub->addAction(w.first, this, [this, pts, d]() { moveHeads(pts, d.x(), d.y()); });
            FocusMenu::setAvailable(a, canMoveHeads(pts, d.x(), d.y())
                                           ? QString() : tr("Another head, or the edge, is in the way"), QString());
        }
    };
    // Every head of the fixtures, as one block.
    const Fixture *fxi = m_doc->fixture(gh.fxi);
    moves(fixtures.size() > 1 ? tr("Move %1 Fixtures").arg(fixtures.size())
                              : tr("Move “%1”").arg(fxi != NULL ? fxi->name() : tr("Fixture")),
          QStringLiteral("headLayoutMove"),
          headsWhere([this, fixtures](const QLCPoint &p) { return fixtures.contains(m_grp->head(p).fxi); }));
    // The group added as a block that this cell belongs to.
    if (const quint32 sg = m_grp->headSubGroup(pt))
        moves(tr("Move Block"), QStringLiteral("headLayoutMoveBlock"),
              headsWhere([this, sg](const QLCPoint &p) { return m_grp->headSubGroup(p) == sg; }));

    menu.addRemoval(heads > 1 ? tr("Remove %1 Heads from Group").arg(heads) : tr("Remove Head from Group"),
                    [this]() { slotRemoveFixtureClicked(); }, QStringLiteral("headLayoutRemove"));

    // Then the fixtures' own menu, as everywhere (docs/design/CONTEXT_MENUS.md).
    ContextMenus::RigPlace place;
    place.parent = this;
    place.changed = [this]() { updateTable(); };
    place.selectable = m_grp->fixtureList();
    place.selectFixtures = [this](const QList<quint32> &ids) {
        m_table->clearSelection();
        for (const QLCPoint &p : headsWhere([this, ids](const QLCPoint &at) { return ids.contains(m_grp->head(at).fxi); }))
            if (QTableWidgetItem *item = m_table->item(p.y(), p.x()))
                item->setSelected(true);
    };
    ContextMenus::fixture(menu, m_doc, fixtures, place);
    menu.finish();
}

QList<QLCPoint> FixtureGroupEditor::headsWhere(const std::function<bool(const QLCPoint &)> &is) const
{
    QList<QLCPoint> pts;
    const QMap<QLCPoint, GroupHead> heads = m_grp->headsMap();
    for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
        if (is(it.key()))
            pts << it.key();
    return pts;
}

void FixtureGroupEditor::slotTableContextMenu(const QPoint &pos)
{
    const QModelIndex idx = m_table->indexAt(pos);
    if (idx.isValid() == false)
        return;
    // A cell outside the selection: that one alone, as in every list.
    if (m_table->selectionModel()->isSelected(idx) == false)
    {
        m_table->setCurrentCell(idx.row(), idx.column(), QItemSelectionModel::ClearAndSelect);
        slotCellActivated(idx.row(), idx.column());
    }
    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    fillCellMenu(menu, QLCPoint(idx.column(), idx.row()));
    if (menu->isEmpty())
        delete menu;
    else
        menu->popup(m_table->viewport()->mapToGlobal(pos));
}

bool FixtureGroupEditor::canMoveHeads(const QList<QLCPoint>& pts, int dx, int dy) const
{
    if (pts.isEmpty() || (dx == 0 && dy == 0))
        return false;

    foreach (const QLCPoint &p, pts)
    {
        const QLCPoint np(p.x() + dx, p.y() + dy);
        if (np.x() < 0 || np.y() < 0)
            return false;
        if (m_grp->head(np).isValid() && pts.contains(np) == false)
            return false;
    }
    return true;
}

void FixtureGroupEditor::moveHeads(const QList<QLCPoint>& pts, int dx, int dy)
{
    if (canMoveHeads(pts, dx, dy) == false)
        return;

    // Snapshot the heads and their sub-group tags before we disturb anything.
    QList<GroupHead> heads;
    QList<quint32> tags;
    foreach (const QLCPoint &p, pts)
    {
        heads << m_grp->head(p);
        tags  << m_grp->headSubGroup(p);
    }

    beginEdit();

    // Move: clear the block, then re-place (and re-tag) at the new cells.
    foreach (const QLCPoint &p, pts)
        m_grp->resignHead(p);

    int maxX = m_grp->size().width() - 1;
    int maxY = m_grp->size().height() - 1;
    for (int i = 0; i < pts.size(); i++)
    {
        const QLCPoint np(pts[i].x() + dx, pts[i].y() + dy);
        m_grp->assignHead(np, heads[i]);
        if (tags[i] != 0)
            m_grp->setHeadSubGroup(np, tags[i]);
        maxX = qMax(maxX, np.x());
        maxY = qMax(maxY, np.y());
    }

    if (maxX + 1 > m_grp->size().width() || maxY + 1 > m_grp->size().height())
    {
        m_grp->setSize(QSize(qMax(maxX + 1, m_grp->size().width()),
                             qMax(maxY + 1, m_grp->size().height())));
        m_xSpin->blockSignals(true); m_xSpin->setValue(m_grp->size().width());  m_xSpin->blockSignals(false);
        m_ySpin->blockSignals(true); m_ySpin->setValue(m_grp->size().height()); m_ySpin->blockSignals(false);
    }

    endEdit();
}

void FixtureGroupEditor::slotAddGroupBlock()
{
    // Pick another fixture group.
    QList<FixtureGroup*> others;
    foreach (FixtureGroup *g, m_doc->fixtureGroupsByName())
        if (g != NULL && g->id() != m_grp->id())
            others.append(g);
    if (others.isEmpty())
        return;

    QStringList names;
    foreach (FixtureGroup *g, others)
        names << g->name();

    bool ok = false;
    const QString picked = QInputDialog::getItem(
        this, tr("Add group as block"),
        tr("Insert this group's fixtures as a block at the selected cell:"),
        names, 0, false, &ok);
    if (!ok || picked.isEmpty())
        return;
    FixtureGroup *src = others.at(names.indexOf(picked));

    const QMap<QLCPoint, GroupHead> srcHeads = src->headsMap();
    if (srcHeads.isEmpty())
        return;

    // Normalise the source layout to its top-left so it pastes as a block
    // anchored at the current cell.
    int minX = INT_MAX, minY = INT_MAX;
    QMapIterator<QLCPoint, GroupHead> mit(srcHeads);
    while (mit.hasNext()) { mit.next(); minX = qMin(minX, mit.key().x()); minY = qMin(minY, mit.key().y()); }

    const QList<GroupHead> existing = m_grp->headList();
    int maxX = m_grp->size().width() - 1;
    int maxY = m_grp->size().height() - 1;

    beginEdit();
    QMapIterator<QLCPoint, GroupHead> it(srcHeads);
    while (it.hasNext())
    {
        it.next();
        const GroupHead &gh = it.value();
        if (existing.contains(gh)) // already placed in this group
            continue;
        const int x = m_column + (it.key().x() - minX);
        const int y = m_row + (it.key().y() - minY);
        m_grp->assignHead(QLCPoint(x, y), gh);
        m_grp->setHeadSubGroup(QLCPoint(x, y), FixtureGroup::subGroupTagFor(src->id())); // tag the block
        maxX = qMax(maxX, x);
        maxY = qMax(maxY, y);
    }

    // Grow the grid to fit the pasted block.
    if (maxX + 1 > m_grp->size().width() || maxY + 1 > m_grp->size().height())
    {
        m_grp->setSize(QSize(qMax(maxX + 1, m_grp->size().width()),
                             qMax(maxY + 1, m_grp->size().height())));
        m_xSpin->blockSignals(true); m_xSpin->setValue(m_grp->size().width());  m_xSpin->blockSignals(false);
        m_ySpin->blockSignals(true); m_ySpin->setValue(m_grp->size().height()); m_ySpin->blockSignals(false);
    }

    endEdit();
}

/****************************************************************************
 * Edit batching + undo
 ****************************************************************************/

void FixtureGroupEditor::pushUndo()
{
    static const int kMaxUndo = 50;
    GroupState s;
    s.size = m_grp->size();
    s.heads = m_grp->headsMap();
    s.subGroups = m_grp->headSubGroupMap();
    m_undoStack.append(s);
    while (m_undoStack.size() > kMaxUndo)
        m_undoStack.removeFirst();
}

void FixtureGroupEditor::beginEdit()
{
    pushUndo();
    m_adding.reset(new GroupEdits::Adding(m_doc, m_grp->id(), false));
    m_grp->blockSignals(true); // suppress the per-head changed() storm
}

void FixtureGroupEditor::endEdit()
{
    m_grp->blockSignals(false);
    m_grp->notifyChanged(); // single refresh of any listeners (tree, menus)
    if (m_doc != NULL)
        m_doc->setModified();
    updateTable();

    const std::unique_ptr<GroupEdits::Adding> adding = std::move(m_adding);
    /* A light dropped on another's cell takes its place: the one it put out
       is asked about, as any other -- once the drop is over. */
    if (m_doc != NULL && !m_undoStack.isEmpty())
    {
        const QList<GroupHead> now = m_grp->headList();
        const QList<GroupHead> had = m_undoStack.last().heads.values();
        const bool putOut = !m_removing
            && std::any_of(had.begin(), had.end(), [&now](const GroupHead &gh) { return !now.contains(gh); });
        if (putOut)
        {
            QTimer::singleShot(0, this, [this]() {
                if (!GroupEdits::confirmTakingOut(m_doc, m_grp->id(), this))
                    slotUndo();
            });
            return;
        }
    }
    if (adding)
        adding->said();
}

void FixtureGroupEditor::cancelEdit()
{
    m_adding.reset();
    m_grp->blockSignals(false);
    if (m_undoStack.isEmpty() == false)
        m_undoStack.removeLast();
}

void FixtureGroupEditor::slotUndo()
{
    if (m_undoStack.isEmpty())
        return;

    const GroupState s = m_undoStack.takeLast();
    m_grp->restoreState(s.size, s.heads, s.subGroups);
    if (m_doc != NULL)
        m_doc->setModified();

    m_xSpin->blockSignals(true); m_xSpin->setValue(s.size.width());  m_xSpin->blockSignals(false);
    m_ySpin->blockSignals(true); m_ySpin->setValue(s.size.height()); m_ySpin->blockSignals(false);
    updateTable();
}

/****************************************************************************
 * Marquee selection + drag preview
 ****************************************************************************/

QLCPoint FixtureGroupEditor::cellAt(const QPoint& p) const
{
    int c = m_table->columnAt(p.x());
    int r = m_table->rowAt(p.y());
    // Clamp points past the last row/column to the nearest valid cell.
    if (c < 0) c = (p.x() < 0) ? 0 : qMax(0, m_table->columnCount() - 1);
    if (r < 0) r = (p.y() < 0) ? 0 : qMax(0, m_table->rowCount() - 1);
    return QLCPoint(c, r);
}

void FixtureGroupEditor::selectCellRange(const QLCPoint& a, const QLCPoint& b)
{
    const int maxC = m_table->columnCount() - 1;
    const int maxR = m_table->rowCount() - 1;
    if (maxC < 0 || maxR < 0)
        return;

    // Clamp both corners into the grid so a stale anchor can't escape bounds.
    const int c0 = qBound(0, qMin(a.x(), b.x()), maxC);
    const int c1 = qBound(0, qMax(a.x(), b.x()), maxC);
    const int r0 = qBound(0, qMin(a.y(), b.y()), maxR);
    const int r1 = qBound(0, qMax(a.y(), b.y()), maxR);

    QItemSelection sel;
    const QModelIndex topLeft = m_table->model()->index(r0, c0);
    const QModelIndex bottomRight = m_table->model()->index(r1, c1);
    sel.select(topLeft, bottomRight);
    m_table->selectionModel()->select(sel, QItemSelectionModel::ClearAndSelect);

    const int curC = qBound(0, b.x(), maxC);
    const int curR = qBound(0, b.y(), maxR);
    m_table->setCurrentCell(curR, curC, QItemSelectionModel::NoUpdate);
    slotCellActivated(curR, curC);
}

void FixtureGroupEditor::showDropPreview(int dx, int dy)
{
    if (m_dragCells.isEmpty())
        return;

    // Bounding box of the dragged block, shifted by the candidate delta.
    int c0 = INT_MAX, c1 = INT_MIN, r0 = INT_MAX, r1 = INT_MIN;
    foreach (const QLCPoint &p, m_dragCells)
    {
        c0 = qMin(c0, p.x() + dx); c1 = qMax(c1, p.x() + dx);
        r0 = qMin(r0, p.y() + dy); r1 = qMax(r1, p.y() + dy);
    }
    c0 = qMax(0, c0); r0 = qMax(0, r0);
    c1 = qMin(m_table->columnCount() - 1, c1);
    r1 = qMin(m_table->rowCount() - 1, r1);
    if (c1 < c0 || r1 < r0)
    {
        hideDropPreview();
        return;
    }

    const QRect tl = m_table->visualRect(m_table->model()->index(r0, c0));
    const QRect br = m_table->visualRect(m_table->model()->index(r1, c1));
    m_dropBand->setGeometry(tl.united(br));
    m_dropBand->show();
}

void FixtureGroupEditor::hideDropPreview()
{
    if (m_dropBand != NULL)
        m_dropBand->hide();
}
