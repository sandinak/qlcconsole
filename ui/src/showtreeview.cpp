/*
  Q Light Controller Plus
  showtreeview.cpp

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

#include <QStackedWidget>
#include <QTabWidget>
#include <QFrame>
#include <QSlider>
#include <QDialog>
#include <QAccessible>
#include <QApplication>
#include <QRadioButton>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QDragEnterEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QTreeWidget>
#include <QInputDialog>
#include <QColorDialog>
#include <memory>
#include <QMessageBox>
#include <QHeaderView>
#include <QToolButton>
#include <QToolBar>
#include <QGridLayout>
#include <QFormLayout>
#include <QDataStream>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QPushButton>
#include <QComboBox>
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QLineEdit>
#include "hitbuttons.h"
#include "padrun.h"
#include "showfeatures.h"
#include "foldstrip.h"
#include "treefold.h"
#include "treekeepview.h"
#include "timecodecues.h"
#include "timecodesource.h"
#include <QRegularExpression>
#include <QCheckBox>
#include <QStyledItemDelegate>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <QSplitter>
#include <QBoxLayout>
#include <QShortcut>
#include <QTextBrowser>
#include <QTextDocument>
#include <QListWidget>
#include <QKeyEvent>
#include <QDateTime>
#include <QTimer>
#include <QSettings>
#include <QMimeData>
#include <QLabel>
#include <QTextLayout>
#include <QPointer>
#include <QTimer>
#include <QtMath>
#include <QActionGroup>
#include <QMenu>
#include <QCursor>
#include <QDrag>
#include <QPainter>
#include <QStyle>
#include <algorithm>
#include <cmath>

#include "mainbar.h"
#include "apputil.h"
#include "moveinblackbutton.h"
#include "fadetimespin.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "controlmap.h"
#include "showtreecommand.h"
#include "operationregistry.h"
#ifdef QLC_AI_ASSIST
#include "aicommandline.h"
#endif
#include "showcontrollistener.h"
#include "fixturegroupsource.h"
#include "fixturemanager.h"
#include "fixturerest.h"
#include "functionstreewidget.h"
#include "linespreadpreview.h"
#include "attributesections.h"
#include "lineplanview.h"
#include "targettracksview.h"
#include "areacover.h"
#include "lineformation.h"
#include "monitorproperties.h"
#include "blockingview.h"
#include "fieldrow.h"
#include "layerreach.h"
#include "outputrulesdialog.h"
#include "stagetarget.h"
#include "linespread.h"
#include "effectdesigner.h"
#include "effectrows.h"
#include "shadowcast.h"
#include "effecttyped.h"
#include "effectparamslider.h"
#include "effectorigin.h"
#include "lengthspinbox.h"
#include "severalcuespage.h"
#include "speedspinbox.h"
#include "focuscallcue.h"
#include "refinepanel.h"
#include "focuscallsdialog.h"
#include "focusmenu.h"
#include "showtreeview.h"
#include "steadyclock.h"
#include "workbenchstack.h"
#include "layersfold.h"
#include "morefold.h"
#include "rehearsal.h"
#include "cuelistclip.h"
#include "crewcallswindow.h"
#include "showlevel.h"
#include "venuecorrections.h"
#include "houserole.h"
#include "programmerstrip.h"
#include "previewkeep.h"
#include "editkeys.h"
#include "changejournal.h"
#include "commandclicks.h"
#include "commandcompleter.h"
#include "commandkeys.h"
#include "commandmessage.h"
#include "commandterminal.h"
#include "commandprompt.h"
#include "keyboardframe.h"
#include "contextmenus.h"
#include "rigmenus.h"
#include "creategroupsdialog.h"
#include "headtypegroups.h"
#include "whyonpanel.h"
#include "effectrunsmenu.h"
#include "controllearndialog.h"
#include "itemicons.h"
#include "workbench.h"
#include "blindstyle.h"
#include "onview.h"
#include "noteedit.h"
#include "importsheet.h"
#include "showconverter.h"
#include "programmingmanager.h"
#include "inputoutputmap.h"
#include "paletteops.h"
#include "stagepane.h"
#include "monitor.h"
#include "statecolours.h"
#include "valuenudge.h"
#include "palettenaming.h"
#include "stagecolourpicker.h"
#include "usedby.h"
#include "hitmap.h"
#include "effectscriptrunner.h"
#include "lookeditor.h"
#include "scene.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "function.h"
#include "fixture.h"
#include "chaser.h"
#include "callingscriptview.h"
#include "cuesheetdialog.h"
#include "teachingsettings.h"
#include "teachingtips.h"
#include "doc.h"
#include "outputrulekeeper.h"

#include "virtualconsole.h"
#include "vccuelist.h"
#include "vcbutton.h"
#include "vcframe.h"
#include "fadeshape.h"

using namespace ShowTree;

#define SETTINGS_PINNED QStringLiteral("showtree/pinned")
// "2": the columns were reordered (Library | Tree | Editor, 2026-10-17), so
// sizes saved for the old order are not read back.
#define SETTINGS_SPLITTER QStringLiteral("showtree/splitter2")

/* A row's value and its "Make reusable" link: side by side while the value
   fits in two lines beside it, else the link under the value at the row's
   full width. Beside, at 1024 px a long one-off effect's name wrapped a word
   or two a line over 11 lines and pushed the row's settings out of view
   (effectRowLiveShots). */
namespace
{
class ValueWithLink : public QWidget
{
public:
    ValueWithLink(QWidget *parent) : QWidget(parent)
    {
        QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
        sp.setHeightForWidth(true);
        setSizePolicy(sp);
    }
    void set(QLabel *value, QLabel *link)
    {
        m_value = value;
        m_link = link;
        m_value->setParent(this);
        m_link->setParent(this);
        m_value->show();
        m_link->show();
        updateGeometry();
    }
    bool stacked(int w) const
    {
        const int beside = w - m_link->sizeHint().width() - kGap;
        if (beside < 40)
            return true;
        const int besideH = m_value->heightForWidth(beside);
        if (besideH <= 2 * m_value->fontMetrics().lineSpacing() + 2)
            return false;
        return m_value->heightForWidth(w) < besideH;
    }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override
    {
        if (stacked(w))
            return m_value->heightForWidth(w) + kGap / 2 + m_link->sizeHint().height();
        return qMax(m_value->heightForWidth(w - m_link->sizeHint().width() - kGap), m_link->sizeHint().height());
    }
    QSize sizeHint() const override
    {
        const QSize v = m_value->sizeHint(), l = m_link->sizeHint();
        return QSize(v.width() + kGap + l.width(), qMax(v.height(), l.height()));
    }
    QSize minimumSizeHint() const override
    {
        const QSize v = m_value->minimumSizeHint(), l = m_link->sizeHint();
        const int w = qMax(v.width(), l.width());
        return QSize(w, heightForWidth(w));
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        const int w = width();
        const QSize l = m_link->sizeHint();
        if (stacked(w))
        {
            const int vh = m_value->heightForWidth(w);
            m_value->setGeometry(0, 0, w, vh);
            m_link->setGeometry(0, vh + kGap / 2, l.width(), l.height());
        }
        else
        {
            const int vw = w - l.width() - kGap;
            const int vh = m_value->heightForWidth(vw);
            const int h = qMax(vh, l.height());
            m_value->setGeometry(0, (h - vh) / 2, vw, vh);
            m_link->setGeometry(vw + kGap, (h - l.height()) / 2, l.width(), l.height());
        }
    }

private:
    enum { kGap = 6 };
    QLabel *m_value = nullptr;
    QLabel *m_link = nullptr;
};
}

/* The app's ⌘N (App::newThing()), as the buttons and menus that make the
   same cue or hit show it. */
static QString newCueKey()
{
    return QKeySequence(Qt::CTRL | Qt::Key_N).toString(QKeySequence::NativeText);
}

/* Is a saved QSplitter state one for @p panes panes, with pane @p mustShow
   wider than nothing? (QSplitter::saveState(): a marker, a version, then the
   sizes, which go into @p sizes.) */
static bool splitterStateUsable(const QByteArray &state, int panes, int mustShow, QList<int> &sizes)
{
    QDataStream in(state);
    in.setVersion(QDataStream::Qt_5_0);
    qint32 marker = 0, version = 0;
    in >> marker >> version >> sizes;
    if (in.status() != QDataStream::Ok || marker != 0xff || sizes.size() != panes)
        return false;
    return mustShow < 0 || mustShow >= sizes.size() || sizes.at(mustShow) > 0;
}
// "2": the list's mode left this column for M (2026-10-29), so it starts narrower.
#define SETTINGS_BADGE_COLUMN QStringLiteral("showtree/badgeColumn2")
// "2": the notes pane joined the page and the Look Editor (Q212).
#define SETTINGS_EDITOR_SPLITTER QStringLiteral("showtree/editorSplitter2")

static const int kRecentMax = 10;
// Fresh settings' split of Library | tree | page, as shares of the width.
static const int kDefaultLibraryShare = 17;
static const int kDefaultTreeShare = 42;
static const int kDefaultPageShare = 41;

static ShowTreeView *s_instance = nullptr;

/* Selecting a row from code: that row alone, whatever keys are held (with
   ExtendedSelection a held ⌘ -- ⌘Z, say -- would otherwise toggle it). */
static const QItemSelectionModel::SelectionFlags kSelectOnly =
    QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows;

/****************************************************************************
 * Mime helpers
 ****************************************************************************/

static QList<quint32> idsFromMime(const QMimeData *mime, const char *type)
{
    QList<quint32> ids;
    if (mime == nullptr || !mime->hasFormat(QLatin1String(type)))
        return ids;
    QByteArray data = mime->data(QLatin1String(type));
    QDataStream stream(&data, QIODevice::ReadOnly);
    while (!stream.atEnd())
    {
        quint32 id;
        stream >> id;
        if (stream.status() != QDataStream::Ok)
            break;
        ids << id;
    }
    return ids;
}

/****************************************************************************
 * The tree: drops onto cues and layers
 ****************************************************************************/

namespace
{

class ShowTreeWidget;

class ShowTreeWidget final : public QTreeWidget
{
public:
    ShowTreeView *view() const { return m_view; }

    ShowTreeWidget(ShowTreeView *view, QWidget *parent)
        : QTreeWidget(parent), m_view(view)
    {
        setAcceptDrops(true);
        setDropIndicatorShown(true);
        // Cues drag within the tree: onto another cue to move there, with
        // Alt to include it instead.
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
        // ⌘-click / ⇧-click select several (Merge layers, Delete); the
        // page, the preview and every single-item action follow the
        // current row, the one last clicked.
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        // The level buttons show on the row under the mouse.
        setMouseTracking(true);
    }

    /** The two level buttons at the right edge of a Production / Show row:
     *  which 0 folds everything under it to its songs / sections, 1 opens it
     *  all. Empty for any other row. */
    QRect levelButton(const QTreeWidgetItem *item, int which) const
    {
        if (!levelEligible(item))
            return QRect();
        // In the name column's right end, over what the name would not use
        // (the delegate below elides the name short of them): the flags and
        // badges in the columns beside it are never covered.
        const QRect row = visualItemRect(item);
        if (row.isEmpty())
            return QRect();
        const int h = levelButtonHeight(), w = levelButtonWidth();
        // The row's own info cell is empty, so the buttons may reach into it
        // (UX-36: a wide "Colour = tracked" elsewhere in the column left the
        // name "Everyb…" at 1024 wide).
        const int nameLeft = columnViewportPosition(0), nameWidth = columnWidth(0) + levelSpill(item);
        if (columnWidth(0) < indentation() + 2 * w + 80 && nameWidth < indentation() + 2 * w + 80)
            return QRect();
        const int right = qMin(nameLeft + nameWidth, viewport()->width()) - 4;
        return QRect(right - (2 - which) * (w + 2) + 2, row.top() + (row.height() - h) / 2, w, h);
    }

    /** The width the name's cell gives up to the buttons on the row at
     *  @a index (hovered or selected), else 0. No geometry is asked for
     *  here: the delegate calls it while the rows are being measured. */
    int levelReserve(const QModelIndex &index) const
    {
        if (index.column() != 0)
            return 0;
        QTreeWidgetItem *item = itemFromIndex(index);
        const int spill = levelSpill(item);
        if (!buttonsShown(item) || header()->sectionSize(0) + spill < indentation() + 2 * levelButtonWidth() + 80)
            return 0;
        return qMax(0, 2 * levelButtonWidth() + 10 - spill);
    }

    /** How far the buttons reach past the name column: the width of the
     *  info column when this row's own info cell is empty. */
    int levelSpill(const QTreeWidgetItem *item) const
    {
        if (item == nullptr || !item->text(ShowTreeView::InfoCol).isEmpty() || header()->isSectionHidden(ShowTreeView::InfoCol))
            return 0;
        return header()->sectionSize(ShowTreeView::InfoCol);
    }

    QMimeData *dragMime(const QList<QTreeWidgetItem *> &items) const { return mimeData(items); }

    /** The drop indicator of a layer drag: a line between rows (before /
     *  after a layer) or a frame round the cue it would join. Empty: none. */
    QRect dropMark() const { return m_mark; }
    bool dropMarkIsLine() const { return m_markLine; }

    void setHint(QLabel *hint) { m_hint = hint; }

protected:
    void target(const QPoint &pos, quint32 *cue, quint32 *layer, ShowTree::Target *carried = nullptr) const
    {
        *cue = ShowTree::invalidId();
        *layer = ShowTree::invalidId();
        if (carried != nullptr)
            *carried = ShowTree::Target();
        QTreeWidgetItem *item = itemAt(pos);
        if (item == nullptr)
        {
            // Below the last row: the selected cue (or the selected layer's
            // cue) -- a new layer there.
            *cue = m_view->currentCueId();
            return;
        }
        const int kind = item->data(0, ShowTreeView::KindRole).toInt();
        if (kind == ShowTreeView::CueNode)
            *cue = item->data(0, ShowTreeView::IdRole).toUInt();
        else if (kind == ShowTreeView::LayerNode)
        {
            *cue = item->data(0, ShowTreeView::CueRole).toUInt();
            *layer = item->data(0, ShowTreeView::IdRole).toUInt();
        }
        else if (kind == ShowTreeView::TrackedLayerNode && carried != nullptr)
        {
            // A layer carried in: a drop sets it in this cue, as on its page.
            *cue = item->data(0, ShowTreeView::CueRole).toUInt();
            *carried = m_view->carriedTarget(*cue, item->data(0, ShowTreeView::TargetRole).toString());
            if (carried->isEmpty())
                *cue = ShowTree::invalidId();
        }
    }

    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        QByteArray data;
        QDataStream stream(&data, QIODevice::WriteOnly);
        int n = 0;
        for (QTreeWidgetItem *item : items)
        {
            if (item->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::CueNode)
                continue;
            stream << item->data(0, ShowTreeView::IdRole).toUInt();
            ++n;
        }
        if (n == 0)
        {
            // Layers (the cue's own): carried as (cue, layer) pairs, so a
            // press and drag moves them -- before 0.3.1 this was null and
            // a drag from a layer row only selected it.
            QByteArray layers;
            QDataStream ls(&layers, QIODevice::WriteOnly);
            for (QTreeWidgetItem *item : items)
            {
                if (item->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::LayerNode)
                    continue;
                ls << item->data(0, ShowTreeView::CueRole).toUInt() << item->data(0, ShowTreeView::IdRole).toUInt();
                ++n;
            }
            if (n == 0)
                return nullptr;
            QMimeData *mime = new QMimeData();
            mime->setData(QLatin1String(ShowTreeView::layerMimeType()), layers);
            return mime;
        }
        QMimeData *mime = new QMimeData();
        mime->setData(QLatin1String(ShowTreeView::cueMimeType()), data);
        return mime;
    }

    Qt::DropActions supportedDropActions() const override
    {
        return Qt::MoveAction | Qt::CopyAction | Qt::LinkAction;
    }

    /* A merge that can't be made is never dropped (the drag just ends): said
       once it has, where it was let go. */
    void startDrag(Qt::DropActions actions) override
    {
        m_refused.clear();
        QTreeWidget::startDrag(actions);
        const QString why = m_refused;
        m_refused.clear();
        if (!why.isEmpty() && viewport()->rect().contains(viewport()->mapFromGlobal(QCursor::pos())))
            m_view->sayMergeRefused(why);
    }

    void dragEnterEvent(QDragEnterEvent *e) override
    {
        e->acceptProposedAction();
    }

    void dragMoveEvent(QDragMoveEvent *e) override
    {
        quint32 cue, layer;
        target(e->position().toPoint(), &cue, &layer);
        if (e->mimeData()->hasFormat(QLatin1String(ShowTreeView::layerMimeType())))
        {
            const bool copy = e->modifiers() & Qt::AltModifier;
            quint32 after = ShowTree::invalidId();
            bool refused = false;
            QString hint;
            const QList<ShowTreeView::LayerRef> refs = ShowTreeView::layersFromMime(e->mimeData());
            // Onto a layer's row, not between two: they merge, and it lights up.
            quint32 onto = ShowTree::invalidId();
            const QString merge = mergeAt(e->position().toPoint(), refs, copy, &cue, &onto, &refused);
            m_refused = refused ? merge : QString();
            if (!merge.isEmpty())
            {
                if (refused)
                {
                    e->ignore();
                    clearMark();
                }
                else
                {
                    e->setDropAction(Qt::MoveAction);
                    e->accept();
                    markRow(itemAt(e->position().toPoint()));
                }
                if (m_hint != nullptr)
                    m_hint->setText(merge);
                return;
            }
            if (layerPlaceAt(e->position().toPoint(), refs, &cue, &after))
                hint = m_view->layerDropHint(refs, cue, after, copy, &refused);
            if (!hint.isEmpty() && !refused)
            {
                e->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
                e->accept();
            }
            else
            {
                e->ignore();
                clearMark();
            }
            if (m_hint != nullptr)
                m_hint->setText(hint);
            return;
        }
        if (e->mimeData()->hasFormat(QLatin1String(ShowTreeView::cueMimeType())))
        {
            const QList<quint32> cues = idsFromMime(e->mimeData(), ShowTreeView::cueMimeType());
            const bool include = e->modifiers() & Qt::AltModifier;
            // Hits onto a cue, a list, a production or a Hits row: they
            // live there now (Q154; ⌥ copies).
            QString hitHint;
            if (m_view->dropHitsAt(cues, itemAt(e->position().toPoint()), include, false, &hitHint))
            {
                e->setDropAction(include ? Qt::CopyAction : Qt::MoveAction);
                e->accept();
                markRow(itemAt(e->position().toPoint()));
                if (m_hint != nullptr)
                    m_hint->setText(hitHint);
                return;
            }
            // Looks onto a folder of their section (or the section): filed there.
            quint32 folderList = ShowTree::invalidId();
            QString folder;
            if (lookFolderAt(e->position().toPoint(), &folderList, &folder))
            {
                const QString hint = m_view->lookFolderDropHint(cues, folderList, folder);
                if (hint.isEmpty())
                {
                    e->ignore();
                    clearMark();
                }
                else
                {
                    e->setDropAction(Qt::MoveAction);
                    e->accept();
                    markRow(itemAt(e->position().toPoint()));
                }
                if (m_hint != nullptr)
                    m_hint->setText(hint);
                return;
            }
            if (cues.count() > 1 && include)
            {
                // Several cues have no one cue to include them: refused, and said.
                e->ignore();
                clearMark();
                if (m_hint != nullptr)
                    m_hint->setText(ShowTreeView::tr("Alt-drag one cue at a time to include it"));
                return;
            }
            // Moved: before the cue in its upper half, after it in its lower.
            bool refused = false;
            const QString hint = cues.isEmpty() || layer != ShowTree::invalidId() ? QString()
                                 : include ? m_view->cueDropHint(cues.first(), cue, include)
                                 : m_view->cuesDropHint(cues, cue, dropsAfter(e->position().toPoint()), &refused);
            if (!hint.isEmpty() && !refused)
            {
                e->setDropAction(Qt::MoveAction);
                e->accept();
                QTreeWidgetItem *at = itemAt(e->position().toPoint());
                if (include)
                    markRow(at != nullptr ? at : currentCueItem());
                else
                    markBetween(at != nullptr ? at : currentCueItem(), dropsAfter(e->position().toPoint()));
            }
            else
            {
                e->ignore();
                clearMark();
            }
            if (m_hint != nullptr)
                m_hint->setText(hint);
            return;
        }
        ShowTree::Target carried;
        target(e->position().toPoint(), &cue, &layer, &carried);
        const bool child = e->modifiers() & Qt::ShiftModifier;
        // Refused, or nothing would change: said, never just a no-drop cursor.
        const QString refusal = m_view->dropRefusal(cue, layer, e->mimeData(), carried, child);
        if (cue != ShowTree::invalidId() && refusal.isEmpty()
            && m_view->acceptsDrop(cue, layer, e->mimeData(), carried, child))
        {
            e->acceptProposedAction();
            // What it lands on lights up: the row under it, or, below the
            // last row, the selected cue's.
            QTreeWidgetItem *at = itemAt(e->position().toPoint());
            markRow(at != nullptr ? at : currentCueItem());
            if (m_hint != nullptr)
                m_hint->setText(itemAt(e->position().toPoint()) == nullptr
                                ? m_view->dropHintBelow(cue, e->mimeData(), e->modifiers() & Qt::AltModifier)
                                : m_view->dropHint(cue, layer, e->mimeData(),
                                                   e->modifiers() & Qt::AltModifier, carried, child));
        }
        else
        {
            e->ignore();
            clearMark();
            if (m_hint != nullptr)
                m_hint->setText(refusal);
        }
    }

    void dragLeaveEvent(QDragLeaveEvent *e) override
    {
        if (m_hint != nullptr)
            m_hint->setText(QString());
        clearMark();
        QTreeWidget::dragLeaveEvent(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        QTreeWidgetItem *over = itemAt(e->position().toPoint());
        const QPersistentModelIndex now = over != nullptr ? QPersistentModelIndex(indexFromItem(over))
                                                          : QPersistentModelIndex();
        if (now != m_hover)
        {
            m_hover = now;
            viewport()->update();
        }
        QTreeWidget::mouseMoveEvent(e);
    }

    void leaveEvent(QEvent *e) override
    {
        m_hover = QPersistentModelIndex();
        viewport()->update();
        QTreeWidget::leaveEvent(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        m_view->noteTreeTouched();
        if (e->button() == Qt::LeftButton)
        {
            QTreeWidgetItem *item = itemAt(e->position().toPoint());
            for (int which = 0; which < 2 && item != nullptr; ++which)
                if (levelButton(item, which).contains(e->position().toPoint()) && buttonsShown(item))
                {
                    m_view->foldLevel(item, which == 1);
                    e->accept();
                    return;
                }
        }
        QTreeWidget::mousePressEvent(e);
        /* A: a click on a layer's chip in the Looks column opens that
           value's popover (B), once the row is selected. */
        if (e->button() == Qt::LeftButton)
            if (QTreeWidgetItem *item = itemAt(e->position().toPoint()))
            {
                const QModelIndex at = indexAt(e->position().toPoint());
                const int kind = item->data(0, ShowTreeView::KindRole).toInt();
                if (at.column() == ShowTreeView::LooksCol
                    && (kind == ShowTreeView::LayerNode || kind == ShowTreeView::TrackedLayerNode))
                {
                    const QRect cell = visualRect(at);
                    const auto chips = ShowTreeView::layoutLookChips(
                        cell, item->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList(), fontMetrics());
                    for (const auto &c : chips)
                        if (c.first.contains(e->position().toPoint()))
                        {
                            const QString key = c.second.value(QStringLiteral("key")).toString();
                            const QPersistentModelIndex row(at.siblingAtColumn(0));
                            if (!key.isEmpty())
                                QTimer::singleShot(0, this, [this, row, key]() {
                                    if (QTreeWidgetItem *it = row.isValid() ? itemFromIndex(row) : nullptr)
                                        m_view->openValuePopover(it, key);
                                });
                            break;
                        }
                }
            }
    }

    void wheelEvent(QWheelEvent *e) override
    {
        m_view->noteTreeTouched();
        QTreeWidget::wheelEvent(e);
    }

    void keyPressEvent(QKeyEvent *e) override
    {
        m_view->noteTreeTouched();
        QTreeWidget::keyPressEvent(e);
    }

    bool viewportEvent(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip)
        {
            QHelpEvent *he = static_cast<QHelpEvent *>(e);
            QTreeWidgetItem *item = itemAt(he->pos());
            for (int which = 0; which < 2 && item != nullptr; ++which)
                if (levelButton(item, which).contains(he->pos()) && buttonsShown(item))
                {
                    QToolTip::showText(he->globalPos(),
                                       which == 0 ? tr("Fold to songs: everything under this row closes, its songs "
                                                       "and sections stay in view.")
                                                  : tr("Open all: every song and cue under this row opens."),
                                       viewport());
                    return true;
                }
        }
        return QTreeWidget::viewportEvent(e);
    }

    void paintEvent(QPaintEvent *e) override
    {
        QTreeWidget::paintEvent(e);
        if (QTreeWidgetItem *row = rowWithButtons())
        {
            QPainter b(viewport());
            b.setRenderHint(QPainter::Antialiasing);
            const QColor text = palette().color(QPalette::Text);
            b.setFont(levelFont());
            for (int which = 0; which < 2; ++which)
            {
                const QRect r = levelButton(row, which);
                QColor fill = palette().color(QPalette::Button);
                fill.setAlpha(230);
                b.setBrush(fill);
                QColor edge = text;
                edge.setAlpha(110);
                b.setPen(edge);
                b.drawRoundedRect(r, 3, 3);
                b.setPen(text);
                b.drawText(r, Qt::AlignCenter, which == 0 ? tr("Songs") : tr("Open"));
            }
        }
        if (m_mark.isNull())
            return;
        QPainter p(viewport());
        const QColor hl = palette().color(QPalette::Highlight);
        if (m_markLine)
        {
            p.setPen(QPen(hl, 2));
            p.drawLine(m_mark.left(), m_mark.top(), m_mark.right(), m_mark.top());
            p.setBrush(hl);
            p.drawEllipse(QPoint(m_mark.left() + 3, m_mark.top()), 3, 3);
        }
        else
        {
            // A light fill as well as the frame, so it is seen from the far
            // end of a wide row; on a selected row, already that colour, the
            // frame is the text's.
            const QTreeWidgetItem *on = itemAt(m_mark.center());
            p.setPen(QPen(on != nullptr && on->isSelected() ? palette().color(QPalette::HighlightedText) : hl, 2));
            QColor fill = hl;
            fill.setAlpha(45);
            p.setBrush(fill);
            p.drawRect(m_mark.adjusted(1, 1, -1, -1));
        }
    }

    void dropEvent(QDropEvent *e) override
    {
        quint32 cue, layer;
        ShowTree::Target carried;
        target(e->position().toPoint(), &cue, &layer, &carried);
        if (m_hint != nullptr)
            m_hint->setText(QString());
        clearMark();
        if (e->mimeData()->hasFormat(QLatin1String(ShowTreeView::layerMimeType())))
        {
            // Handled here: never let the base class move the rows itself.
            const bool copy = e->modifiers() & Qt::AltModifier;
            quint32 after = ShowTree::invalidId();
            const QList<ShowTreeView::LayerRef> refs = ShowTreeView::layersFromMime(e->mimeData());
            quint32 onto = ShowTree::invalidId();
            bool refused = false;
            const QString merge = mergeAt(e->position().toPoint(), refs, copy, &cue, &onto, &refused);
            if (!merge.isEmpty())
            {
                if (!refused && m_view->dropLayersOnto(refs, cue, onto))
                {
                    e->setDropAction(Qt::CopyAction);
                    e->accept();
                }
                else
                {
                    e->ignore();
                    if (m_hint != nullptr && refused)
                        m_hint->setText(merge);
                }
                return;
            }
            if (layerPlaceAt(e->position().toPoint(), refs, &cue, &after, false)
                && m_view->dropLayers(refs, cue, after, copy))
            {
                e->setDropAction(Qt::CopyAction);
                e->accept();
            }
            else
                e->ignore();
            return;
        }
        if (e->mimeData()->hasFormat(QLatin1String(ShowTreeView::cueMimeType())))
        {
            // Hits to a place (Q154; ⌥ copies).
            const QList<quint32> cues = idsFromMime(e->mimeData(), ShowTreeView::cueMimeType());
            const bool copy = e->modifiers() & Qt::AltModifier;
            QString hint;
            if (m_view->dropHitsAt(cues, itemAt(e->position().toPoint()), copy, false, &hint))
            {
                if (m_view->dropHitsAt(cues, itemAt(e->position().toPoint()), copy, true, &hint))
                {
                    e->setDropAction(Qt::CopyAction);
                    e->accept();
                }
                else
                {
                    e->ignore();
                    if (m_hint != nullptr)
                        m_hint->setText(hint);
                }
                return;
            }
        }
        quint32 fl = ShowTree::invalidId();
        QString fp;
        if (cue == ShowTree::invalidId()
            && !(e->mimeData()->hasFormat(QLatin1String(ShowTreeView::cueMimeType()))
                 && lookFolderAt(e->position().toPoint(), &fl, &fp)))
        {
            e->ignore();
            return;
        }
        const QMimeData *mime = e->mimeData();
        if (mime->hasFormat(QLatin1String(ShowTreeView::cueMimeType())))
        {
            const QList<quint32> cues = idsFromMime(mime, ShowTreeView::cueMimeType());
            quint32 folderList = ShowTree::invalidId();
            QString folder;
            if (lookFolderAt(e->position().toPoint(), &folderList, &folder))
            {
                if (m_view->dropLooksOnFolder(cues, folderList, folder))
                {
                    e->setDropAction(Qt::CopyAction);
                    e->accept();
                }
                else
                    e->ignore();
                return;
            }
            const bool include = e->modifiers() & Qt::AltModifier;
            // Handled here: never let the base class move the rows itself.
            const bool onCue = !cues.isEmpty() && layer == ShowTree::invalidId() && carried.isEmpty();
            if (onCue && (include ? cues.count() == 1 && m_view->dropCue(cues.first(), cue, true)
                                  : m_view->dropCues(cues, cue, dropsAfter(e->position().toPoint()))))
            {
                e->setDropAction(Qt::CopyAction);
                e->accept();
            }
            else
            {
                e->ignore();
            }
            return;
        }
        const bool child = e->modifiers() & Qt::ShiftModifier;
        if (m_view->dropMime(cue, layer, mime, e->modifiers() & Qt::AltModifier, carried, false, child))
            e->acceptProposedAction();
        else
        {
            // Nothing happened: the hint says why (it was cleared above).
            e->ignore();
            if (m_hint != nullptr)
                m_hint->setText(m_view->lastDropFailure());
        }
    }

private:
    bool levelEligible(const QTreeWidgetItem *item) const
    {
        if (item == nullptr || item->childCount() == 0)
            return false;
        const int kind = item->data(0, ShowTreeView::KindRole).toInt();
        return kind == ShowTreeView::ProductionNode || kind == ShowTreeView::ListNode;
    }
    QFont levelFont() const
    {
        QFont f = font();
        f.setPointSizeF(qMax(7.0, f.pointSizeF() - 2));
        return f;
    }
    int levelButtonHeight() const { return qMax(12, QFontMetrics(levelFont()).height() + 6); }
    int levelButtonWidth() const
    {
        const QFontMetrics fm(levelFont());
        return qMax(fm.horizontalAdvance(tr("Songs")), fm.horizontalAdvance(tr("Open"))) + 14;
    }

    bool buttonsShown(const QTreeWidgetItem *item) const
    {
        return levelEligible(item)
               && (item == currentItem() || item->isSelected()
                   || (m_hover.isValid() && itemFromIndex(m_hover) == item));
    }

    /** The Production / Show row that wears the buttons: the one under the
     *  mouse, else the selected one. */
    QTreeWidgetItem *rowWithButtons() const
    {
        QTreeWidgetItem *hovered = m_hover.isValid() ? itemFromIndex(m_hover) : nullptr;
        if (buttonsShown(hovered))
            return hovered;
        QTreeWidgetItem *cur = currentItem();
        return buttonsShown(cur) ? cur : nullptr;
    }

    QPersistentModelIndex m_hover;

    void clearMark() { setMark(QRect(), false); }
    void setMark(const QRect &rect, bool line)
    {
        if (rect == m_mark && line == m_markLine)
            return;
        m_mark = rect;
        m_markLine = line;
        viewport()->update();
    }
    /** @p item's whole row: a drop goes onto it. */
    void markRow(QTreeWidgetItem *item)
    {
        const QRect r = item != nullptr ? visualItemRect(item) : QRect();
        setMark(r.isValid() ? QRect(0, r.top(), viewport()->width(), r.height()) : QRect(), false);
    }
    /** A line before @p item, or after it and everything open under it. */
    void markBetween(QTreeWidgetItem *item, bool after)
    {
        if (item == nullptr)
        {
            clearMark();
            return;
        }
        QTreeWidgetItem *last = item;
        while (after && last->isExpanded() && last->childCount() > 0)
        {
            int i = last->childCount() - 1;
            while (i >= 0 && last->child(i)->isHidden())
                --i;
            if (i < 0)
                break;
            last = last->child(i);
        }
        const QRect r = visualItemRect(last);
        setMark(r.isValid() ? QRect(0, after ? r.bottom() + 1 : r.top(), viewport()->width(), 1) : QRect(), true);
    }
    /** The selected cue's row (a layer's: its cue's), or null. */
    QTreeWidgetItem *currentCueItem() const
    {
        QTreeWidgetItem *item = currentItem();
        while (item != nullptr && item->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::CueNode)
            item = item->parent();
        return item;
    }

    /** Layers dropped at @a pos land on a layer's row, clear of its edges: what
     *  that does (ShowTreeView::layerMergeHint()), and to which. */
    QString mergeAt(const QPoint &pos, const QList<ShowTreeView::LayerRef> &refs, bool copy, quint32 *cue,
                    quint32 *onto, bool *refused) const
    {
        const QTreeWidgetItem *item = itemAt(pos);
        const int kind = item != nullptr ? item->data(0, ShowTreeView::KindRole).toInt() : -1;
        if ((kind != ShowTreeView::LayerNode && kind != ShowTreeView::TrackedLayerNode)
            || !WorkbenchStack::ontoRow(visualItemRect(item), pos.y()))
            return QString();
        *cue = item->data(0, ShowTreeView::CueRole).toUInt();
        *onto = kind == ShowTreeView::LayerNode ? item->data(0, ShowTreeView::IdRole).toUInt() : ShowTree::invalidId();
        return m_view->layerMergeHint(refs, *cue, *onto, copy, refused);
    }

    /** Where layers dropped at @a pos go: the cue and the layer they follow
     *  (a row's upper half: before it; a cue row: the end of that cue).
     *  @a mark: the indicator is set too. */
    bool layerPlaceAt(const QPoint &pos, const QList<ShowTreeView::LayerRef> &refs, quint32 *cue, quint32 *after,
                      bool mark = true)
    {
        QRect rect;
        bool line = false;
        bool ok = false;
        *cue = ShowTree::invalidId();
        *after = ShowTree::invalidId();
        QTreeWidgetItem *item = itemAt(pos);
        if (item != nullptr && !refs.isEmpty())
        {
            const int kind = item->data(0, ShowTreeView::KindRole).toInt();
            const QRect r = visualItemRect(item);
            const QRect row(0, r.top(), viewport()->width(), r.height());
            if (kind == ShowTreeView::CueNode)
            {
                *cue = item->data(0, ShowTreeView::IdRole).toUInt();
                ok = true;
                rect = row;
            }
            else if (kind == ShowTreeView::TrackedLayerNode)
            {
                *cue = item->data(0, ShowTreeView::CueRole).toUInt();
                ok = true;
                rect = row;
            }
            else if (kind == ShowTreeView::LayerNode)
            {
                const bool lower = pos.y() >= r.center().y();
                *cue = item->data(0, ShowTreeView::CueRole).toUInt();
                ok = m_view->layerDropPlace(refs, *cue, item->data(0, ShowTreeView::IdRole).toUInt(), lower, after);
                // The line sits where the layers will land: the row's top
                // or bottom (a parent's block ends under its children).
                rect = QRect(0, lower ? r.bottom() + 1 : r.top(), viewport()->width(), 1);
                line = true;
            }
        }
        if (mark)
            setMark(ok ? rect : QRect(), line);
        return ok;
    }

    QRect m_mark;
    bool m_markLine = false;
    QString m_refused;          //!< why the merge under the pointer can't be made

    /** A cue dropped at @a pos goes after the row there (its lower half). */
    bool dropsAfter(const QPoint &pos) const
    {
        QTreeWidgetItem *item = itemAt(pos);
        if (item == nullptr)
            return true;
        const QRect r = visualItemRect(item);
        return pos.y() >= r.center().y();
    }

    /** A Looks section's row or one of its folders at @a pos. */
    bool lookFolderAt(const QPoint &pos, quint32 *listId, QString *folder) const
    {
        QTreeWidgetItem *item = itemAt(pos);
        if (item == nullptr)
            return false;
        const int kind = item->data(0, ShowTreeView::KindRole).toInt();
        if (kind == ShowTreeView::LookFolderNode)
        {
            *listId = item->data(0, ShowTreeView::IdRole).toUInt();
            *folder = item->data(0, ShowTreeView::FolderRole).toString();
            return true;
        }
        if (kind == ShowTreeView::ListNode && item->data(0, ShowTreeView::FolderRole).toString() == QLatin1String("/"))
        {
            *listId = item->data(0, ShowTreeView::IdRole).toUInt();
            folder->clear();
            return true;
        }
        return false;
    }

    ShowTreeView *m_view;
    QLabel *m_hint = nullptr;
};

/* The tree's rows: a Production / Show row wearing the level buttons elides
   its name short of them. */
class ShowTreeDelegate final : public QStyledItemDelegate
{
public:
    ShowTreeDelegate(ShowTreeWidget *tree) : QStyledItemDelegate(tree), m_tree(tree) {}

    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        // Search this tree: a match is bold and underlined (not colour alone);
        // the one Return would open also has a fill.
        if (index.column() == 0)
        {
            const int mark = index.data(ShowTreeView::SearchMarkRole).toInt();
            if (mark > 0)
            {
                option->font.setBold(true);
                option->font.setUnderline(true);
                option->fontMetrics = QFontMetrics(option->font);
                if (mark > 1)
                {
                    QColor fill = option->palette.color(QPalette::Highlight);
                    fill.setAlpha(70);
                    option->backgroundBrush = QBrush(fill);
                }
            }
        }
        const int reserve = m_tree->levelReserve(index);
        if (reserve > 0)
            option->text = option->fontMetrics.elidedText(option->text, Qt::ElideRight,
                                                          qMax(10, option->rect.width() - reserve - 8));
        // A: the live cue's number has ▶ before it (and the bar, paint()).
        if (index.column() == 0 && isLiveRow(index))
            option->text = QStringLiteral("\u25b6 ") + option->text;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (index.column() == ShowTreeView::LooksCol)
        {
            const QVariantList chips = index.data(ShowTreeView::LooksRole).toList();
            QStyleOptionViewItem opt(option);
            initStyleOption(&opt, index);
            opt.text.clear();
            const QWidget *w = opt.widget;
            (w != nullptr ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);
            if (!chips.isEmpty())
                paintChips(p, opt, chips);
            return;
        }
        QStyledItemDelegate::paint(p, option, index);
        /* A: the cue playing now -- a 4 px bar in the Live fill at the row's
           left edge (with ▶ before its number): where the eyes are, not
           only in the footer's Stage chip. */
        if (index.column() == 0 && isLiveRow(index))
            p->fillRect(QRect(0, option.rect.top(), 4, option.rect.height()),
                        StateColours::fill(StateColours::Live, m_tree->palette()));
    }

private:
    bool isLiveRow(const QModelIndex &index) const
    {
        const QModelIndex first = index.siblingAtColumn(0);
        return first.data(ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
               && m_tree->view() != nullptr
               && m_tree->view()->isLiveCue(first.data(ShowTreeView::IdRole).toUInt());
    }

    void paintChips(QPainter *p, const QStyleOptionViewItem &opt, const QVariantList &chips) const
    {
        p->save();
        const bool selected = opt.state & QStyle::State_Selected;
        QColor ink = opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        QFont f = opt.font;
        const bool tracked = chips.first().toMap().value(QStringLiteral("tracked")).toBool();
        if (tracked)
        {
            f.setItalic(true);
            if (!selected)
                ink = AppUtil::quietTextColor(opt.palette);
        }
        p->setFont(f);
        const QFontMetrics fm(f);
        const QColor edge = opt.palette.color(QPalette::Mid);
        for (const auto &c : ShowTreeView::layoutLookChips(opt.rect, chips, fm))
        {
            const QVariantMap m = c.second;
            const QString kind = m.value(QStringLiteral("kind")).toString();
            const QString text = m.value(QStringLiteral("drawn")).toString();
            QRect r = c.first;
            if (kind == QLatin1String("colour"))
            {
                const QRect sw(r.left(), r.center().y() - 6, 12, 12);
                p->setPen(edge);
                p->setBrush(m.value(QStringLiteral("colour")).value<QColor>());
                p->drawRect(sw.adjusted(0, 0, -1, -1));
                if (!text.isEmpty())
                {
                    p->setPen(ink);
                    p->drawText(r.adjusted(16, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, text);
                }
            }
            else if (kind == QLatin1String("level"))
            {
                p->setPen(QPen(ink, 1));
                p->setBrush(Qt::NoBrush);
                p->drawRoundedRect(QRectF(r).adjusted(0.5, 2.5, -0.5, -2.5), 3, 3);
                p->drawText(r, Qt::AlignCenter | Qt::TextSingleLine, text);
            }
            else
            {
                p->setPen(ink);
                p->drawText(r, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, text);
            }
        }
        p->restore();
    }

    ShowTreeWidget *m_tree;
};

/* The Library: drags out what it holds in the same formats the Programming
   tab's trees use, so the Look Editor and scenes take them too. */
class LibraryWidget final : public QTreeWidget
{
public:
    explicit LibraryWidget(QWidget *parent) : QTreeWidget(parent)
    {
        setDragEnabled(true);
        // Out to the tree and the pages; within: palettes onto a palette
        // folder (R2, Move to folder by drag).
        setDragDropMode(QAbstractItemView::DragDrop);
        setAcceptDrops(true);
        setDropIndicatorShown(true);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
    }
    /** What a drag of @a items carries (Return / double-click use it too). */
    QMimeData *mimeFor(const QList<QTreeWidgetItem *> &items) const { return mimeData(items); }
    /** Return / Enter: told, with whether ⌥ was held. */
    std::function<void(bool)> onReturn;
    /** F2: rename in place; ⌫: delete. */
    std::function<void()> onRename;
    std::function<void()> onDelete;
    /** Palettes dropped on a palette folder ("": none); false: refused. */
    std::function<bool(const QList<quint32> &, const QString &)> onPaletteDrop;

protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (state() == QAbstractItemView::EditingState)
        {
            QTreeWidget::keyPressEvent(e);
            return;
        }
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && onReturn)
        {
            onReturn(e->modifiers() & Qt::AltModifier);
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_F2 && onRename)
        {
            onRename();
            e->accept();
            return;
        }
        if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && onDelete)
        {
            onDelete();
            e->accept();
            return;
        }
        QTreeWidget::keyPressEvent(e);
    }
    /** The palette folder a drop at @a pos files into (false: none there). */
    bool folderAt(const QPoint &pos, QString *folder) const
    {
        QTreeWidgetItem *item = itemAt(pos);
        if (item == nullptr || item->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::LibPaletteFolder)
            return false;
        *folder = item->data(0, ShowTreeView::FolderRole).toString();
        return true;
    }
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (e->source() == this && e->mimeData()->hasFormat(QLatin1String(FunctionsTreeWidget::paletteDragMimeType())))
            e->acceptProposedAction();
        else
            e->ignore();
    }
    void dragMoveEvent(QDragMoveEvent *e) override
    {
        QString folder;
        if (e->source() == this && folderAt(e->position().toPoint(), &folder)
            && e->mimeData()->hasFormat(QLatin1String(FunctionsTreeWidget::paletteDragMimeType())))
        {
            e->setDropAction(Qt::MoveAction);
            e->accept();
        }
        else
            e->ignore();
    }
    void dropEvent(QDropEvent *e) override
    {
        // Handled here: never let the base class move the rows itself.
        QString folder;
        const QList<quint32> ids = idsFromMime(e->mimeData(), FunctionsTreeWidget::paletteDragMimeType());
        if (e->source() == this && folderAt(e->position().toPoint(), &folder) && !ids.isEmpty() && onPaletteDrop
            && onPaletteDrop(ids, folder))
        {
            e->setDropAction(Qt::CopyAction);
            e->accept();
        }
        else
            e->ignore();
    }
public:
    /** ShowTreeView::setOfRow() */
    std::function<quint32(const QTreeWidgetItem *)> setOfRow;

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        QByteArray grp, fx, pal, fn, set, tgt, reu, blk;
        QDataStream gs(&grp, QIODevice::WriteOnly), xs(&fx, QIODevice::WriteOnly),
                    ps(&pal, QIODevice::WriteOnly), fs(&fn, QIODevice::WriteOnly),
                    ss(&set, QIODevice::WriteOnly), ts(&tgt, QIODevice::WriteOnly),
                    rs(&reu, QIODevice::WriteOnly), bs(&blk, QIODevice::WriteOnly);
        int g = 0, x = 0, p = 0, f = 0, t = 0, a = 0, u = 0, b = 0;
        for (QTreeWidgetItem *item : items)
        {
            const quint32 id = item->data(0, ShowTreeView::IdRole).toUInt();
            switch (item->data(0, ShowTreeView::KindRole).toInt())
            {
                case ShowTreeView::LibGroup: gs << id; ++g; break;
                case ShowTreeView::LibFixture: xs << id; ++x; break;
                case ShowTreeView::LibPalette: ps << id; ++p; break;
                case ShowTreeView::LibFunction: fs << id; ++f; break;
                case ShowTreeView::LibSet:
                case ShowTreeView::LibStage:
                    if (const quint32 pick = setOfRow ? setOfRow(item) : invalidId(); pick != invalidId())
                    {
                        ss << pick;
                        ++t;
                    }
                    break;
                case ShowTreeView::LibTarget: ts << id; ++a; break;
                case ShowTreeView::LibReusable: rs << id; ++u; break;
                case ShowTreeView::LibBlocking: bs << id; ++b; break;
                default: break;
            }
        }
        if (g + x + p + f + t + a + u + b == 0)
            return nullptr;
        QMimeData *mime = new QMimeData();
        if (g > 0)
            mime->setData(QLatin1String(FixtureGroupSource::fixtureGroupMimeType()), grp);
        if (x > 0)
            mime->setData(QLatin1String(FixtureGroupSource::fixtureMimeType()), fx);
        if (p > 0)
            mime->setData(QLatin1String(FunctionsTreeWidget::paletteDragMimeType()), pal);
        if (f > 0)
            mime->setData(QLatin1String(FunctionsTreeWidget::functionDragMimeType()), fn);
        if (t > 0)
            mime->setData(QLatin1String(ShowTreeView::setMimeType()), set);
        if (a > 0)
            mime->setData(QLatin1String(ShowTreeView::targetMimeType()), tgt);
        if (u > 0)
            mime->setData(QLatin1String(ShowTreeView::reusableMimeType()), reu);
        if (b > 0)
            mime->setData(QLatin1String(ShowTreeView::blockingMimeType()), blk);
        return mime;
    }
};

/* A page that takes drops (2026-10-17): the layer page (palettes set its
   looks, groups join it -- a carried-in layer is brought into the cue) and
   the cue page (palettes are cue looks, groups a new layer, ⌥ one each,
   functions an opaque layer). While a drag is over it, it lights up and the
   header says what the drop would do, in the tree's words. */
class DropPage final : public QWidget
{
public:
    DropPage(ShowTreeView *view, QWidget *parent) : QWidget(parent), m_view(view)
    {
        setAcceptDrops(true);
    }
    void setHint(QLabel *hint) { m_hint = hint; }
    /** Rows that belong together: a line above the first of them shown. */
    QList<QWidget *> ruled;

    quint32 cue = ShowTree::invalidId();
    quint32 layer = ShowTree::invalidId();
    ShowTree::Target target;            //!< a carried-in layer's
    /** A drop leaves the cue selected (the cue page). */
    bool stayOnCue = false;

    void setDropActive(bool on)
    {
        if (m_active == on)
            return;
        m_active = on;
        update();
    }
    bool isDropActive() const { return m_active; }
    void say(const QString &text)
    {
        if (m_hint != nullptr)
            m_hint->setText(text);
    }

protected:
    bool event(QEvent *e) override
    {
        // A row came, went or wrapped: the lines are elsewhere.
        if (e->type() == QEvent::LayoutRequest)
            update();
        return QWidget::event(e);
    }
    bool takes(const QMimeData *mime, bool child = false) const
    {
        return cue != ShowTree::invalidId() && refusal(mime, child).isEmpty()
               && m_view->acceptsDrop(cue, layer, mime, target, child);
    }
    QString refusal(const QMimeData *mime, bool child) const
    {
        return m_view->dropRefusal(cue, layer, mime, target, child);
    }
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        const bool child = e->modifiers() & Qt::ShiftModifier;
        if (!takes(e->mimeData(), child))
        {
            say(refusal(e->mimeData(), child));
            return;
        }
        e->acceptProposedAction();
        setDropActive(true);
        say(m_view->dropHint(cue, layer, e->mimeData(), e->modifiers() & Qt::AltModifier, target, child));
    }
    void dragMoveEvent(QDragMoveEvent *e) override
    {
        const bool child = e->modifiers() & Qt::ShiftModifier;
        if (!takes(e->mimeData(), child))
        {
            e->ignore();
            say(refusal(e->mimeData(), child));
            return;
        }
        e->acceptProposedAction();
        setDropActive(true);
        say(m_view->dropHint(cue, layer, e->mimeData(), e->modifiers() & Qt::AltModifier, target, child));
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        setDropActive(false);
        say(QString());
    }
    void dropEvent(QDropEvent *e) override
    {
        setDropActive(false);
        say(QString());
        const bool child = e->modifiers() & Qt::ShiftModifier;
        if (m_view->dropMime(cue, layer, e->mimeData(), e->modifiers() & Qt::AltModifier, target, stayOnCue,
                             child))
            e->acceptProposedAction();
        else
        {
            e->ignore();
            say(m_view->lastDropFailure());
        }
    }
    void paintEvent(QPaintEvent *e) override
    {
        QWidget::paintEvent(e);
        QPainter p(this);
        paintRules(&p);
        if (!m_active)
            return;
        p.setRenderHint(QPainter::Antialiasing);
        QColor hl = palette().color(QPalette::Highlight);
        p.setPen(QPen(hl, 2));
        hl.setAlpha(28);
        p.setBrush(hl);
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 6, 6);
    }

private:
    /* One faint line across the page between two groups, half way up the gap. */
    void paintRules(QPainter *p) const
    {
        const QWidget *first = nullptr;
        for (const QWidget *w : ruled)
            if (w->isVisibleTo(this) && (first == nullptr || w->y() < first->y()))
                first = w;
        if (first == nullptr || layout() == nullptr)
            return;
        // The page's own rectangle: the layout's is still the last one while a
        // page that just got narrower is painted.
        const QRect in = contentsRect().marginsRemoved(layout()->contentsMargins());
        const QFormLayout *form = qobject_cast<const QFormLayout *>(layout());
        const int up = form != nullptr ? (form->verticalSpacing() + 1) / 2 : layout()->spacing() / 2;
        QColor line = palette().color(QPalette::WindowText);
        line.setAlpha(38);
        p->fillRect(in.left(), first->y() - up, in.width(), 1, line);
    }

    ShowTreeView *m_view;
    QLabel *m_hint = nullptr;
    bool m_active = false;
};

/* The cue page's layers, one row each -- the cue's own and (grey) the ones
   carried in. A drop on a row goes to that layer, as on its row in the tree;
   anywhere else in the list, to the cue (a new layer). A click selects it. */
class CueLayerList final : public QListWidget
{
public:
    void resizeEvent(QResizeEvent *e) override
    {
        QListWidget::resizeEvent(e);
        if (e->size().width() != e->oldSize().width())
            QMetaObject::invokeMethod(this, [this]() { fitHeight(); }, Qt::QueuedConnection);
    }
    CueLayerList(ShowTreeView *view, DropPage *page, QWidget *parent)
        : QListWidget(parent), m_view(view), m_page(page)
    {
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
        setDropIndicatorShown(false);
        setSelectionMode(QAbstractItemView::NoSelection);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        // A long row wraps under itself instead of running off the page.
        setWordWrap(true);
        setTextElideMode(Qt::ElideNone);
        setResizeMode(QListView::Adjust);
    }
    /** Tall enough for every row, wrapped at the width it has now. */
    void fitHeight()
    {
        if (count() == 0)
            return;
        // Where the last row ends, not a sum of hints: that left a hand's
        // width of empty list under a cue with many layers.
        doItemsLayout();
        const int h = visualItemRect(item(count() - 1)).bottom() + 1 + verticalOffset() + 2 * frameWidth() + 4;
        if (h != height())
            setFixedHeight(h);
    }
    /** Per row: a carried-in layer's target (empty: the cue's own layer). */
    QList<ShowTree::Target> targets;
    /** Per row: how deep under its parent layer it is (0: a layer). */
    QList<int> depths;
    /** While a layer is dragged: where the line is that says where it lands
     *  (a height in the list; -1: none). */
    int dropLine() const { return m_line; }
    /** The row a drop would go onto (lit), -1: none. */
    int dropRow() const { return m_dropRow; }

    /** Where a drop at @a pos goes: the row's layer if it takes it, else the
     *  cue. False: neither takes it. */
    bool where(const QPoint &pos, const QMimeData *mime, quint32 *layer, ShowTree::Target *target, int *row,
               bool child = false) const
    {
        *layer = ShowTree::invalidId();
        *target = ShowTree::Target();
        *row = -1;
        const quint32 cue = m_page->cue;
        if (cue == ShowTree::invalidId())
            return false;
        QListWidgetItem *item = itemAt(pos);
        if (item != nullptr)
        {
            const int r = QListWidget::row(item);
            quint32 l = ShowTree::invalidId();
            ShowTree::Target t;
            if (item->data(ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
                l = item->data(ShowTreeView::IdRole).toUInt();
            else if (r < targets.count())
                t = targets.at(r);
            if (m_view->acceptsDrop(cue, l, mime, t, child))
            {
                // Onto that row, but nothing would change (already in it):
                // refused and said, never quietly a new layer instead.
                if (!m_view->dropRefusal(cue, l, mime, t, child).isEmpty())
                    return false;
                *layer = l;
                *target = t;
                *row = r;
                return true;
            }
        }
        return !child && m_view->acceptsDrop(cue, ShowTree::invalidId(), mime)
               && m_view->dropRefusal(cue, ShowTree::invalidId(), mime).isEmpty();
    }
    void clearDropRow()
    {
        if (m_dropRow >= 0 && m_dropRow < count())
            item(m_dropRow)->setData(Qt::BackgroundRole, QVariant());
        m_dropRow = -1;
        showLine(-1);
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        QListWidget::mousePressEvent(e);
        const QListWidgetItem *it = e->button() == Qt::LeftButton ? itemAt(e->position().toPoint()) : nullptr;
        m_pressed = ownLayer(it);
        m_pressPos = e->position().toPoint();
    }
    /* The cue's own layers are put in order by dragging them, as in the
       tree (⌥ copies). A carried-in one is in its own cue's order. */
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_pressed == ShowTree::invalidId() || !(e->buttons() & Qt::LeftButton))
        {
            QListWidget::mouseMoveEvent(e);
            return;
        }
        if ((e->position().toPoint() - m_pressPos).manhattanLength() < QApplication::startDragDistance())
            return;
        QByteArray data;
        QDataStream stream(&data, QIODevice::WriteOnly);
        stream << m_page->cue << m_pressed;
        QMimeData *mime = new QMimeData();
        mime->setData(QLatin1String(ShowTreeView::layerMimeType()), data);
        QDrag *drag = new QDrag(this);
        drag->setMimeData(mime);
        if (const QListWidgetItem *it = itemAt(m_pressPos))
        {
            const QRect r = visualItemRect(it);
            drag->setPixmap(viewport()->grab(r));
            drag->setHotSpot(m_pressPos - r.topLeft());
        }
        m_pressed = ShowTree::invalidId();
        m_refused.clear();
        // The drop makes the page again: nothing of it is touched after this,
        // but where nothing was dropped, as the merge can't be made.
        const QPointer<CueLayerList> here(this);
        drag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
        if (here.isNull() || m_refused.isEmpty())
            return;
        const QString why = m_refused;
        m_refused.clear();
        if (viewport()->rect().contains(viewport()->mapFromGlobal(QCursor::pos())))
            m_view->sayMergeRefused(why);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_pressed = ShowTree::invalidId();
        QListWidget::mouseReleaseEvent(e);
    }
    void paintEvent(QPaintEvent *e) override
    {
        QListWidget::paintEvent(e);
        if (m_line < 0)
            return;
        QPainter p(viewport());
        const QColor hl = palette().color(QPalette::Highlight);
        const int y = qBound(1, m_line, viewport()->height() - 1);
        p.setPen(QPen(hl, 2));
        p.drawLine(0, y, viewport()->width(), y);
        p.setBrush(hl);
        p.drawEllipse(QPoint(3, y), 3, 3);
    }
    static quint32 ownLayer(const QListWidgetItem *item)
    {
        return item != nullptr && item->data(ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
               ? item->data(ShowTreeView::IdRole).toUInt() : ShowTree::invalidId();
    }
    void showLine(int y)
    {
        if (y == m_line)
            return;
        m_line = y;
        viewport()->update();
    }
    static bool carriesLayers(const QMimeData *mime)
    {
        return mime != nullptr && mime->hasFormat(QLatin1String(ShowTreeView::layerMimeType()));
    }
    /** Where layers dropped at @a pos go in the cue: after which layer, and
     *  the height of the line that says so. */
    bool layerPlace(const QPoint &pos, const QList<ShowTreeView::LayerRef> &refs, quint32 *after, int *y) const
    {
        *after = ShowTree::invalidId();
        *y = -1;
        int row = -1, firstOwn = -1, lastOwn = -1;
        for (int r = 0; r < count(); ++r)
        {
            if (ownLayer(item(r)) == ShowTree::invalidId())
                continue;
            firstOwn = firstOwn < 0 ? r : firstOwn;
            lastOwn = r;
            if (visualItemRect(item(r)).contains(pos))
                row = r;
        }
        if (firstOwn < 0 || refs.isEmpty())
            return false;
        // Not on one of the cue's own: before them all, or after.
        bool lower = true;
        if (row < 0)
        {
            lower = pos.y() >= visualItemRect(item(firstOwn)).top();
            row = lower ? lastOwn : firstOwn;
        }
        else
            lower = pos.y() >= visualItemRect(item(row)).center().y();
        if (!m_view->layerDropPlace(refs, m_page->cue, ownLayer(item(row)), lower, after))
            return false;
        // Past the layers under it, which it never splits from their parent.
        while (!lower && depths.value(row) > 0)
            --row;
        while (lower && depths.value(row + 1) > 0)
            ++row;
        const QRect at = visualItemRect(item(row));
        *y = lower ? at.bottom() + 1 : at.top();
        return true;
    }
    /** Layers dropped at @a pos land on a row, clear of its edges: what that
     *  does (ShowTreeView::layerMergeHint()), and to which. */
    QString mergeAt(const QPoint &pos, const QList<ShowTreeView::LayerRef> &refs, bool copy, int *row, quint32 *onto,
                    bool *refused) const
    {
        const QListWidgetItem *it = itemAt(pos);
        *row = -1;
        if (it == nullptr || !WorkbenchStack::ontoRow(visualItemRect(it), pos.y()))
            return QString();
        *onto = ownLayer(it);
        if (*onto == ShowTree::invalidId() && targets.value(QListWidget::row(it)).isEmpty())
            return QString();           // no layer's row
        *row = QListWidget::row(it);
        return m_view->layerMergeHint(refs, m_page->cue, *onto, copy, refused);
    }
    void hoverLayers(QDropEvent *e)
    {
        const QList<ShowTreeView::LayerRef> refs = ShowTreeView::layersFromMime(e->mimeData());
        const bool copy = e->modifiers() & Qt::AltModifier;
        quint32 after = ShowTree::invalidId();
        int y = -1;
        bool refused = false;
        // Onto a layer's row, not between two: they merge, and it lights up.
        int onRow = -1;
        const QString merge = mergeAt(e->position().toPoint(), refs, copy, &onRow, &after, &refused);
        m_refused = refused ? merge : QString();
        if (!merge.isEmpty())
        {
            e->setDropAction(refused ? Qt::IgnoreAction : Qt::MoveAction);
            e->accept();
            showLine(-1);
            showRow(refused ? -1 : onRow);
            m_page->say(merge);
            return;
        }
        showRow(-1);
        refused = true;
        QString hint;
        if (layerPlace(e->position().toPoint(), refs, &after, &y))
            hint = m_view->layerDropHint(refs, m_page->cue, after, copy, &refused);
        const bool ok = !hint.isEmpty() && !refused;
        // Taken here as nothing when refused: the page behind makes no layer
        // of it either.
        e->setDropAction(!ok ? Qt::IgnoreAction : copy ? Qt::CopyAction : Qt::MoveAction);
        e->accept();
        showLine(ok ? y : -1);
        m_page->say(hint);
    }
    void showRow(int row)
    {
        if (row == m_dropRow)
            return;
        clearDropRow();
        m_dropRow = row;
        if (row >= 0 && row < count())
        {
            QColor hl = palette().color(QPalette::Highlight);
            hl.setAlpha(90);
            item(row)->setBackground(hl);
        }
    }
    void hover(QDropEvent *e)
    {
        quint32 l;
        ShowTree::Target t;
        int r;
        const bool alt = e->modifiers() & Qt::AltModifier;
        const bool child = e->modifiers() & Qt::ShiftModifier;
        if (!where(e->position().toPoint(), e->mimeData(), &l, &t, &r, child))
        {
            showRow(-1);
            m_page->setDropActive(false);
            const QString row = rowRefusal(e->position().toPoint(), e->mimeData(), child);
            if (!row.isEmpty())
            {
                // Taken here, as nothing: an ignored drag goes on to the
                // page, which would make it a new layer instead.
                e->setDropAction(Qt::IgnoreAction);
                e->accept();
                m_page->say(row);
                return;
            }
            e->ignore();
            m_page->say(refusalAt(e->position().toPoint(), e->mimeData(), child));
            return;
        }
        e->acceptProposedAction();
        showRow(r);
        // Onto a row: that row lights up; else the whole page (a new layer).
        m_page->setDropActive(r < 0);
        m_page->say(m_view->dropHint(m_page->cue, l, e->mimeData(), alt, t, child));
    }
    void dragEnterEvent(QDragEnterEvent *e) override { dragMoveEvent(e); }
    void dragMoveEvent(QDragMoveEvent *e) override
    {
        if (carriesLayers(e->mimeData()))
            hoverLayers(e);
        else
            hover(e);
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        showRow(-1);
        showLine(-1);
        m_page->setDropActive(false);
        m_page->say(QString());
    }
    void dropEvent(QDropEvent *e) override
    {
        if (carriesLayers(e->mimeData()))
        {
            const QList<ShowTreeView::LayerRef> refs = ShowTreeView::layersFromMime(e->mimeData());
            quint32 after = ShowTree::invalidId();
            int y = -1;
            int onRow = -1;
            bool refused = false;
            const QString merge = mergeAt(e->position().toPoint(), refs, e->modifiers() & Qt::AltModifier, &onRow,
                                          &after, &refused);
            if (!merge.isEmpty())
            {
                clearDropRow();
                m_page->say(refused ? merge : QString());
                e->setDropAction(!refused && m_view->dropLayersOnto(refs, m_page->cue, after, true)
                                 ? Qt::CopyAction : Qt::IgnoreAction);
                e->accept();
                return;
            }
            const bool ok = layerPlace(e->position().toPoint(), refs, &after, &y);
            clearDropRow();
            m_page->say(QString());
            if (ok && m_view->dropLayers(refs, m_page->cue, after, e->modifiers() & Qt::AltModifier, true))
                e->setDropAction(Qt::CopyAction);
            else
                e->setDropAction(Qt::IgnoreAction);
            e->accept();
            return;
        }
        quint32 l;
        ShowTree::Target t;
        int r;
        const bool child = e->modifiers() & Qt::ShiftModifier;
        const bool ok = where(e->position().toPoint(), e->mimeData(), &l, &t, &r, child);
        showRow(-1);
        m_page->setDropActive(false);
        m_page->say(QString());
        const QString row = ok ? QString() : rowRefusal(e->position().toPoint(), e->mimeData(), child);
        if (!row.isEmpty())
        {
            e->setDropAction(Qt::IgnoreAction);
            e->accept();
            m_page->say(row);
            return;
        }
        if (ok && m_view->dropMime(m_page->cue, l, e->mimeData(), e->modifiers() & Qt::AltModifier, t, true, child))
            e->acceptProposedAction();
        else
        {
            e->ignore();
            m_page->say(ok ? m_view->lastDropFailure()
                           : refusalAt(e->position().toPoint(), e->mimeData(), child));
        }
    }
    /** Why the row at @a pos refuses a drop it would otherwise take ("already
     *  in it"); empty: no row there, or it takes it, or it never would. */
    QString rowRefusal(const QPoint &pos, const QMimeData *mime, bool child) const
    {
        QListWidgetItem *item = itemAt(pos);
        if (item == nullptr || m_page->cue == ShowTree::invalidId())
            return QString();
        const int r = QListWidget::row(item);
        quint32 l = ShowTree::invalidId();
        ShowTree::Target t;
        if (item->data(ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
            l = item->data(ShowTreeView::IdRole).toUInt();
        else if (r < targets.count())
            t = targets.at(r);
        if (!m_view->acceptsDrop(m_page->cue, l, mime, t, child))
            return QString();
        return m_view->dropRefusal(m_page->cue, l, mime, t, child);
    }
    /** Why a drop at @a pos is refused: the row's reason, else the cue's. */
    QString refusalAt(const QPoint &pos, const QMimeData *mime, bool child) const
    {
        quint32 l = ShowTree::invalidId();
        ShowTree::Target t;
        if (QListWidgetItem *item = itemAt(pos))
        {
            const int r = QListWidget::row(item);
            if (item->data(ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
                l = item->data(ShowTreeView::IdRole).toUInt();
            else if (r < targets.count())
                t = targets.at(r);
        }
        const QString why = m_view->dropRefusal(m_page->cue, l, mime, t, child);
        return why.isEmpty() ? m_view->dropRefusal(m_page->cue, ShowTree::invalidId(), mime, ShowTree::Target(), child)
                             : why;
    }

private:
    ShowTreeView *m_view;
    DropPage *m_page;
    int m_dropRow = -1;
    int m_line = -1;
    QString m_refused;          //!< why the merge under the pointer can't be made
    quint32 m_pressed = ShowTree::invalidId();      //!< the own layer pressed, while the button is down
    QPoint m_pressPos;
};

const QStringList &attributeKeys()
{
    static const QStringList keys = { KeyColour, KeyDimmer, KeyPosition, KeyGobo, KeyZoom,
                                      KeyBeam, KeyShutter };
    return keys;
}

QString cueModeLabel(CueMode mode)
{
    switch (mode)
    {
        case CueMode::Track: return ShowTreeView::tr("Track");
        case CueMode::Block: return ShowTreeView::tr("Block");
        case CueMode::CueOnly: return ShowTreeView::tr("Cue-only");
        case CueMode::ListDefault: break;
    }
    return ShowTreeView::tr("List default");
}

/* The drop hint at the top right: while dragging, the one place that says
   where a drop goes, and after a change, what it changed. The Show Tree's
   tools share the window's top bar with the show controls while the tab is
   on show (MainBar), and a toolbar folds its end into » first -- which, at
   any laptop's width, was the hint. So the hint stands outside the toolbar
   and keeps its room (up to kHintRoom); the buttons fold instead. */
const int kHintRoom = 420;

/* A label that says it was clicked (the effect's Runs row opens its menu). */
class ClickableLabel final : public QLabel
{
public:
    using QLabel::QLabel;
    std::function<void()> onClick;

protected:
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        QLabel::mouseReleaseEvent(e);
        if (e->button() == Qt::LeftButton && onClick && rect().contains(e->pos()))
            onClick();
    }
};

/* A wrapped label held to at most two lines: the rest is cut with "…" and the
   whole text is in the tooltip. A long one-off effect title ("Fire Spread ·
   2 Oohs Lanterns") beside the buttons at 1024 px wrapped into a column ten
   lines tall. */
class TwoLines final : public QObject
{
public:
    /** @p l, its text and tooltip set whole: again after they change. */
    static void apply(QLabel *l)
    {
        for (QObject *o : l->children())
            if (TwoLines *t = dynamic_cast<TwoLines *>(o))
            {
                t->m_full = l->text();
                t->m_tip = l->toolTip();
                t->fit();
                return;
            }
        new TwoLines(l);
    }

private:
    explicit TwoLines(QLabel *l) : QObject(l), m_label(l), m_full(l->text())
    {
        l->installEventFilter(this);
        m_tip = l->toolTip();
        fit();
    }

    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_label && (e->type() == QEvent::Resize || e->type() == QEvent::Show))
            fit();
        return QObject::eventFilter(o, e);
    }

    void fit()
    {
        const int w = m_label->width() - 2 * m_label->margin();
        if (w < 60 || m_label->textFormat() == Qt::RichText || m_full.isEmpty())
            return;
        QTextLayout layout(m_full, m_label->font());
        layout.beginLayout();
        QStringList lines;
        int from = 0;
        for (int i = 0; i < 2; ++i)
        {
            QTextLine tl = layout.createLine();
            if (!tl.isValid())
                break;
            tl.setLineWidth(w);
            lines << m_full.mid(tl.textStart(), tl.textLength()).trimmed();
            from = tl.textStart() + tl.textLength();
        }
        layout.endLayout();
        if (from < m_full.size() && lines.size() == 2)
            lines[1] = QFontMetrics(m_label->font()).elidedText(lines[1] + m_full.mid(from), Qt::ElideRight, w);
        const QString shown = lines.join(QLatin1Char(' '));
        if (shown != m_label->text())
            m_label->setText(shown);
        // Cut: the tooltip has the whole title (then the row's own tip).
        m_label->setToolTip(from < m_full.size() && lines.size() == 2
                            ? (m_tip.isEmpty() ? m_full : m_full + QLatin1Char('\n') + m_tip) : m_tip);
    }

    QLabel *m_label;
    QString m_full, m_tip;
};

class DropHintLabel final : public QLabel
{
public:
    /* A hint longer than its room wraps onto a second line (at 1024 wide
       it was cut off at the edge): it wants the width of one line, keeps
       kHintRoom at the least, and the header grows by a line when it must. */
    explicit DropHintLabel(QWidget *parent) : QLabel(parent)
    {
        setWordWrap(true);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }

    QSize sizeHint() const override
    {
        const QFontMetrics fm(font());
        return QSize(fm.horizontalAdvance(text()) + 2 * margin() + 2, fm.height() + 2 * margin());
    }

    QSize minimumSizeHint() const override
    {
        const QSize s = sizeHint();
        return QSize(qMin(s.width(), kHintRoom), s.height());
    }

    bool hasHeightForWidth() const override { return true; }

    int heightForWidth(int width) const override
    {
        return QLabel::heightForWidth(width);
    }
};

/* A wrapped label in a form row that is as tall as its text needs at the width
   it has been given. The form lays the row out from the width it asked the
   label about, which can differ from the one it then gets (Windows' wider
   fonts: 205 px for text that needs 221), so the last line was clipped. */
class WrapFitter final : public QObject
{
public:
    explicit WrapFitter(QLabel *label) : QObject(label), m_label(label)
    {
        label->installEventFilter(this);
    }
    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (watched == m_label && (e->type() == QEvent::Resize || e->type() == QEvent::Show
                                   || e->type() == QEvent::LayoutRequest))
            fit();
        return false;
    }
    void fit()
    {
        const int w = m_label->width();
        if (w <= 0 || !m_label->wordWrap() || m_fitting)
            return;
        /* Asked without the height it was given last: a label never answers
           with less than its own minimum, so it only ever grew (Tracked in
           kept the height of the narrowest page it had been on). */
        m_fitting = true;
        const int was = m_label->minimumHeight();
        m_label->setMinimumHeight(0);
        const int need = m_label->heightForWidth(w);
        m_label->setMinimumHeight(need >= 0 ? need : was);
        m_fitting = false;
    }

private:
    QLabel *m_label;
    bool m_fitting = false;
};

/* A form row's label is its own widget: it wears its field's tip, so the
   words answer on hover as well as the box. */
class TipFollower final : public QObject
{
public:
    TipFollower(QWidget *field, QWidget *label) : QObject(label), m_field(field), m_label(label)
    {
        field->installEventFilter(this);
    }
    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (watched == m_field && e->type() == QEvent::ToolTipChange)
            m_label->setToolTip(m_field->toolTip());
        return false;
    }

private:
    QWidget *m_field;
    QWidget *m_label;
};

void mirrorFormTips(QFormLayout *form)
{
    if (form == nullptr)
        return;
    for (int r = 0; r < form->rowCount(); ++r)
    {
        QLayoutItem *lab = form->itemAt(r, QFormLayout::LabelRole);
        QLayoutItem *fld = form->itemAt(r, QFormLayout::FieldRole);
        if (lab == nullptr || fld == nullptr || lab->widget() == nullptr || fld->widget() == nullptr)
            continue;
        if (qobject_cast<FieldLabel *>(lab->widget()) != nullptr)
            continue;       // it says its own
        if (lab->widget()->toolTip().isEmpty())
            lab->widget()->setToolTip(fld->widget()->toolTip());
        new TipFollower(fld->widget(), lab->widget());
    }
}

/* What a venue focus cue does, said on its tick box and menu entry. */
QString venueFocusCueTip()
{
    return ShowTreeView::tr("Pre-show: GO onto this cue plays its looks and waits while the venue focus calls "
                            "run (LT + Menu on the controller). Use it to focus before doors.");
}
} // namespace

/****************************************************************************
 * Construction
 ****************************************************************************/

static ShowTreeView::ListRehearser s_listRehearser;

void ShowTreeView::setListRehearser(const ListRehearser &rehearser)
{
    s_listRehearser = rehearser;
}

ShowTreeView::ShowTreeView(QWidget *parent, Doc *doc)
    : QWidget(parent)
    , m_doc(doc)
    , m_st(doc->showTree())
{
    setObjectName("ShowTreeView");
    setProperty("helpTopic", QStringLiteral("show-tree.md"));
    s_instance = this;

    // The footer's unsaved-changes list asks what a step was about: the cue
    // or layer selected here, as the step is taken.
    if (m_doc->changeJournal() != nullptr)
        m_doc->changeJournal()->setSubjectHint([this]() {
            ChangeJournal::Subject s;
            const quint32 cueId = currentCueId();
            const Cue *c = m_st->cue(cueId);
            const CueList *l = m_st->listOfCue(cueId);
            if (c == nullptr || l == nullptr)
                return s;
            s.jump = ChangeJournal::ToCue;
            s.id = cueId;
            if (currentKind() == LayerNode)
                s.id2 = currentId();
            s.text = m_st->cueLabel(*l, l->indexOf(cueId));
            return s;
        });

    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(4, 4, 4, 4);

    // Header: a toolbar, so the main window's top bar can borrow it while
    // this is the current tab (MainBar), and a narrow window folds its end
    // into the toolbar's » menu instead of cutting it off. The drop hint
    // stands beside it, never folded (DropHintLabel).
    QWidget *header = new QWidget(this);
    header->setObjectName(QStringLiteral("stHeader"));
    QHBoxLayout *headerRow = new QHBoxLayout(header);
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(0);
    QToolBar *bar = new QToolBar(header);
    bar->setObjectName(QStringLiteral("stToolBar"));
    bar->setMovable(false);
    bar->setFloatable(false);
    auto make = [this](const QString &text, const QString &tip, const char *name) {
        QToolButton *b = new QToolButton(this);
        b->setText(text);
        b->setToolTip(tip);
        b->setObjectName(QLatin1String(name));
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        return b;
    };
    auto button = [bar, &make](const QString &text, const QString &tip, const char *name) {
        QToolButton *b = make(text, tip, name);
        bar->addWidget(b);
        return b;
    };
    /* Q96: + Production, + Sub-cue and Merge live under More ▾. Each keeps
       its button, never shown, so its enabled state and action stay in one
       place; the menu entry clicks it. */
    auto offBar = [bar, &make](const QString &text, const QString &tip, const char *name) {
        QToolButton *b = make(text, tip, name);
        bar->addWidget(b)->setVisible(false);   // in the bar, never shown
        return b;
    };
    // On the bar only while the show has none: it's the first thing an empty
    // show needs (lesson 1.1). After that, under More ▾.
    m_newProduction = make(tr("+ Production"), tr("A new production: the top of a show's tree"), "stNewProduction");
    m_newProductionAction = bar->addWidget(m_newProduction);
    m_newList = button(tr("+ Cue List"), tr("A new Tracking cue list in the selected production (an imported chaser starts "
                                         "Non-tracking)"), "stNewList");
    m_newCue = button(tr("+ Cue"), tr("A new cue after the selected one, numbered for you (never renumbers) (%1)").arg(newCueKey()), "stNewCue");
    m_addLayer = button(tr("+ Layer"), tr("A layer on the groups or fixtures selected in the Library "
                                          "(or drag them onto a cue). Several selected: ONE layer on all "
                                          "of them; ⌥-click (or the arrow) for a layer each — as a drop "
                                          "and an ⌥-drop do."), "stAddLayer");
    {
        QMenu *m = new QMenu(m_addLayer);
        m->addAction(tr("One Layer on All Selected"), this, [this]() { addLayersFromLibrary(false); });
        m->addAction(tr("A Layer for Each (⌥)"), this, [this]() { addLayersFromLibrary(true); });
        m_addLayer->setMenu(m);
        m_addLayer->setPopupMode(QToolButton::MenuButtonPopup);
    }
    m_record = button(tr("Record"), tr("Record as new cue: what is on stage frozen into a new Block cue "
                                       "after the selected one — the selected cue, the list's running cue "
                                       "or everything lit. When they differ it asks, or does what "
                                       "Settings → Show Tree says."), "stRecord");
    m_newSubCue = offBar(tr("+ Sub-cue"), tr("A sub-cue of the selected cue (4.S1, 4.S2…): Sub GO (⌥⌘↩) steps "
                                             "through them while GO goes on to the next cue. It starts from what "
                                             "is on stage before it; its changes are cue-only."), "stNewSubCue");
    connect(m_newSubCue, &QToolButton::clicked, this, [this]() { newSubCue(); });
    m_newHit = offBar(tr("+ Hit"), tr("A hit for what is selected: a cue, a cue list or the production. It "
                                      "plays over the show when you press it, and GO never does."), "stNewHit");
    connect(m_newHit, &QToolButton::clicked, this, [this]() { newHit(); });
    // W3: the selected cue / look / layer in the Workbench, docked here.
    {
        QToolButton *wb = button(tr("✎ Workbench"), tr("Open the selected cue, hit or layer in the Workbench, "
                                                      "here in place of the page (double-click, or wb): its "
                                                      "layers and what tracks in, each value's editor at full "
                                                      "height. ↩ Show Tree comes back."), "stOpenWorkbench");
        connect(wb, &QToolButton::clicked, this, [this]() { openSelectionInWorkbench(); });
    }
    m_merge = offBar(tr("Merge"), tr("Merge the layers selected in the tree (⌘- or ⇧-click two or more "
                                     "layers of one cue) into one layer on all their groups"), "stMerge");
    {
        QToolButton *more = button(tr("More"), tr("+ Production, + Sub-cue, + Hit, Merge and Cue Sheet"), "stMore");
        more->setPopupMode(QToolButton::InstantPopup);
        QMenu *m = new QMenu(more);
        m->setToolTipsVisible(true);
        for (QToolButton *b : { m_newProduction, m_newSubCue, m_newHit, m_merge })
        {
            QAction *a = m->addAction(b->text(), b, &QToolButton::click);
            a->setToolTip(b->toolTip());
            a->setObjectName(b->objectName() + QStringLiteral("Action"));
        }
        // The stage manager's paper: the production's cue sheet and tracking sheet.
        QAction *sheets = m->addAction(tr("Cue Sheet…"), this, [this]() {
            const quint32 prod = currentProductionId();
            if (prod == invalidId())
                return;
            CueSheetDialog dlg(m_doc, prod, this);
            // Its Calling Script... button: the script, in a window of its own.
            bool script = false;
            connect(&dlg, &CueSheetDialog::callingScriptRequested, &dlg, [&script]() { script = true; });
            dlg.exec();
            if (script)
                showCallingScript();
        });
        sheets->setObjectName(QStringLiteral("stCueSheetAction"));
        sheets->setToolTip(tr("The production's cue sheet and tracking sheet: look them over, save as CSV, "
                              "XLSX or a printable PDF"));
        connect(m, &QMenu::aboutToShow, this, [m, this, sheets]() {
            const QList<QAction *> acts = m->actions();
            const QList<QToolButton *> btns = { m_newProduction, m_newSubCue, m_newHit, m_merge };
            for (int i = 0; i < acts.size() && i < btns.size(); i++)
                acts.at(i)->setEnabled(btns.at(i)->isEnabled());
            sheets->setEnabled(currentProductionId() != invalidId());
        });
        more->setMenu(m);
    }
    m_delete = button(tr("Delete"), tr("Delete the selected cues and layers, or a cue list or production"),
                      "stDelete");
    bar->addSeparator();
    m_undo = button(tr("Undo"), tr("Undo the last change to the tree (⌘Z)"), "stUndo");
    m_redo = button(tr("Redo"), tr("Redo (⇧⌘Z)"), "stRedo");
    bar->addSeparator();
    // The one door from old chasers to cue lists (Q76).
    m_import = button(tr("Upgrade This Show…"), tr("Make the show's cue-list chasers Show Tree cue lists, "
                                                   "checked channel for channel: tick the ones you want"),
                      "stUpgradeShow");
    m_importAction = bar->actions().last();     // a bar's widget is shown and hidden by its action
    connect(m_import, &QToolButton::clicked, this, [this]() { openUpgrade(); });
    // P5: the current production -- what GO, the footer, VC and show
    // control play. Beside the bar, as MIB is: which show GO plays stays in
    // sight whatever a hint says (it was the first to fold into »).
    m_productionBox = new QWidget(header);
    m_productionBox->setObjectName("stProductionBox");
    QHBoxLayout *productionRow = new QHBoxLayout(m_productionBox);
    productionRow->setContentsMargins(6, 0, 0, 0);
    productionRow->setSpacing(4);
    productionRow->addWidget(new QLabel(tr("Production:"), m_productionBox));
    m_production = new QComboBox(m_productionBox);
    m_production->setObjectName("stProduction");
    m_production->setToolTip(tr("The current production: what the footer GO (⌘↩), show control (QLab, OSC, "
                                "MSC) and a Cue Runner following \"the current production\" play. Its main "
                                "list becomes the show's main cue list; its timecode source is followed. "
                                "A list already running keeps running."));
    m_production->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_production->setMinimumContentsLength(8);      // what it keeps on a narrow window
    productionRow->addWidget(m_production);
    connect(m_production, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        const quint32 id = m_production->itemData(index).toUInt();
        if (sure(m_commander->currentProductionQuestion(id)))
            m_st->setCurrentProduction(id);
        else
            updateProductionSwitcher();
    });
    connect(m_st, &ShowTreeController::currentProductionChanged, this, [this]() {
        updateProductionSwitcher();
        if (!m_reloading)
        {
            buildTree();
            updateInspector();
        }
    });
    {
        QWidget *stretch = new QWidget(bar);
        stretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        bar->addWidget(stretch);
    }
    // What the rig shows is said in one place, the footer's stage chip.
    m_previewPlay = new QToolButton(this);
    m_previewPlay->setObjectName("stPreviewPlay");
    m_previewPlay->setText(tr("Play"));
    m_previewPlay->setToolTip(tr("Preview the selected cue instead of the running show (it runs on, unseen), "
                                 "until the next GO"));
    connect(m_previewPlay, &QToolButton::clicked, this, [this]() {
        commitPendingCueEdits();   // a time typed and not yet left plays too
        m_previewStopped = false;
        m_st->resumePreview();
    });
    m_previewPlayAction = bar->addWidget(m_previewPlay);
    m_previewPlayAction->setVisible(false);
    headerRow->addWidget(bar, 1);
    headerRow->addWidget(m_productionBox);
    // Auto move-in-black: the show's one setting (Programming's Move in
    // black menu and Settings show it too). Beside the bar, not in it, so a
    // narrow window never folds it into » -- in the top bar it sits by the
    // show controls, where an operator running cues looks.
    m_moveInBlack = new MoveInBlackButton(m_doc, header);
    headerRow->addSpacing(6);
    headerRow->addWidget(m_moveInBlack);
    headerRow->addSpacing(12);
    m_hint = new DropHintLabel(header);
    m_hint->setObjectName("stDropHint");
    connect(m_hint, &QLabel::linkActivated, this, [this](const QString &link) {
        if (link == QLatin1String("step:offer"))
            takeStepOffer();
    });
    headerRow->addWidget(m_hint);
    main->addWidget(header);
    MainBar::registerTabTools(this, header);

    /* The programmer's tools (board Q228): Build's strip, the same class --
       Highlight, Flash, Park, Beat and Tap, Save Positions, Snapshot and the
       jog speed (Move in Black is the header's MIB) -- under the header, so a show is
       programmed from here without going to Build. It acts on the
       programmer selection, as in Build. */
    {
        ProgrammerStrip::Host host;
        host.workbench = [this]() { return dockedWorkbench(); };
        host.noScene = tr("Snapshot bakes the live output into a scene open in the Workbench. "
                          "In the Show Tree, Record makes a cue of what is on stage.");
        host.moveInBlack = false;       // the header has MIB
        m_programmerStrip = new ProgrammerStrip(m_doc, host, this);
        m_programmerStrip->setObjectName(QStringLiteral("stProgrammerStrip"));
        main->addWidget(m_programmerStrip);
    }

    // W5: an old show (chasers, no tree) says so once, never converting on
    // its own: Convert… opens the show converter; ✕ for this show.
    m_bridgeBanner = new QFrame(this);
    m_bridgeBanner->setObjectName(QStringLiteral("stBridgeBanner"));
    m_bridgeBanner->setFrameShape(QFrame::StyledPanel);
    {
        QHBoxLayout *h = new QHBoxLayout(m_bridgeBanner);
        h->setContentsMargins(8, 4, 4, 4);
        m_bridgeText = new QLabel(m_bridgeBanner);
        m_bridgeText->setObjectName(QStringLiteral("stBridgeText"));
        m_bridgeText->setWordWrap(true);
        h->addWidget(m_bridgeText, 1);
        QPushButton *convert = new QPushButton(tr("Upgrade This Show…"), m_bridgeBanner);
        convert->setObjectName(QStringLiteral("stBridgeUpgrade"));
        convert->setToolTip(tr("Each chaser and collection with its plan, checked, and raw scenes into palettes; "
                               "nothing changes until you press Upgrade, and it is one undo step"));
        connect(convert, &QPushButton::clicked, this, [this]() { openUpgrade(); });
        h->addWidget(convert);
        QToolButton *dismiss = new QToolButton(m_bridgeBanner);
        dismiss->setObjectName(QStringLiteral("stBridgeDismiss"));
        dismiss->setText(QStringLiteral("✕"));
        dismiss->setAutoRaise(true);
        dismiss->setToolTip(tr("Not now: File ▸ Upgrade This Show… stays while there is something to upgrade"));
        connect(dismiss, &QToolButton::clicked, this, [this]() {
            m_bridgeDismissed = true;
            updateBridgeBanner();
        });
        h->addWidget(dismiss);
    }
    m_bridgeBanner->hide();
    main->addWidget(m_bridgeBanner);

    // The command line (§6C): optional, hidden until asked for.
    m_commander = new ShowTreeCommand(m_doc, m_st);
    m_st->setOperateEditAsker([view = QPointer<ShowTreeView>(this)]() {
        return view.isNull() || view->confirm(tr("Operate"), ShowTreeController::operateEditQuestion(),
                                              ShowTreeController::operateEditDetails(), tr("Change Cues"));
    });
    m_commander->setRecordChooser([this](quint32 cueId, const QList<RecordSource> &choices, RecordSource *chosen) {
        return chooseRecordSource(cueId, choices, chosen);
    });
    m_commander->setVcPageMaker([this](quint32 listId, const QString &folder, quint32 hitId, QString *message) {
        return makeVcPage(listId, folder, message, hitPlaceFor(hitId));
    });
    m_commander->setEffectSettings(EffectTyped::settings(m_doc));
    m_commander->setShowControlListens([]() { return ShowControlListener::oscEnabled() || ShowControlListener::mscEnabled(); });
    m_commander->setReplayer([this](bool layerOnly) { return replayTyped(layerOnly); });
    // Every line goes through the Operation Registry (docs/design/AI_ASSIST.md
    // section 4): its questions, else the grammar above, unchanged.
    m_operations = new OperationRegistry(m_doc, m_commander);
    m_terminal = new CommandTerminal(this);
    m_terminal->setObjectName(QStringLiteral("stCommandBar"));
    {
        // help, the ? button, ? typed first or F1 in the line: the language,
        // with examples (a click puts one in the line). Scrolls; Esc in the
        // line closes it. Never a dialog.
        m_commandHelp = m_terminal->help();
        m_commandHelp->installEventFilter(this);        // the ? button follows it
        connect(m_commandHelp, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
            const QString s = url.toString();
            if (s.startsWith(QLatin1String("ex:")))
                typeExample(QUrl::fromPercentEncoding(s.mid(3).toUtf8()));
        });
        connect(m_terminal, &CommandTerminal::typeAsked, this, &ShowTreeView::typeExample);
        connect(m_terminal, &CommandTerminal::openAsked, this, &ShowTreeView::setTerminalOpen);
        connect(m_terminal, &CommandTerminal::upAsked, this, &ShowTreeView::goUp);
        // The answer over the prompt, as a terminal has it. A long one wraps,
        // and an error goes by itself: 8 s, or the next selection or command.
        m_commandMsg = m_terminal->message();
        m_commandMsgTimer = new QTimer(this);
        m_commandMsgTimer->setSingleShot(true);
        m_commandMsgTimer->setInterval(8000);
        connect(m_commandMsgTimer, &QTimer::timeout, this, [this]() {
            // Not while its mouseover is being read.
            if (m_commandMsg->isVisible() && m_commandMsg->underMouse())
                m_commandMsgTimer->start();
            else
                clearCommandError();
        });
        m_commandMsg->installEventFilter(this);         // whose mouseover it is
        m_prompt = m_terminal->prompt();
        m_command = m_terminal->line();
        m_command->setAccessibleName(tr("Command"));
        m_commandPlaceholder = tr("Type a command, e.g. Towers colour Blue dimmer 45");
        m_command->setPlaceholderText(m_commandPlaceholder);
        m_command->setToolTip(tr("Type what you'd say. Tab lists what can come next and completes the word, "
                                 "Enter runs it, Esc goes back to the tree. Every command is one undo step.\n\n"
                                 "↑ and ↓ move the tree's selection from here too, and a letter typed in the tree "
                                 "comes here.") + QLatin1Char(' ') + CommandKeys::recallTip());
        // Never takes the keyboard on its own: a click, or something typed in
        // the tree or the Library.
        m_command->setFocusPolicy(Qt::ClickFocus);
        m_command->installEventFilter(this);
        m_commandHelpButton = m_terminal->helpButton();
        m_commandHelpButton->setToolTip(tr("Every word the command line knows, with examples (also ? typed first, "
                                           "F1 in the line, or help). Tab in the line lists what can come next."));
        connect(m_commandHelpButton, &QToolButton::clicked, this, &ShowTreeView::setHelpShown);
#ifdef QLC_AI_ASSIST
        m_ai = new AiCommandLine(m_command, m_commandHelp, m_commandMsg, this);
        // A proposal runs through this line's registry, and the selection
        // goes where it left it -- as a typed command's does.
        m_ai->setOperations(m_operations);
        m_ai->setPlainWords(true);
        // An MCP client's calls run where the selection is, as a typed
        // line does.
        m_ai->setSelectionProvider([this]() { return commandContext(); });
        m_terminal->setWaiting([this]() { return m_ai->isAsking(); });
        connect(m_ai, &AiCommandLine::applied, this, [this](const ShowTreeCommand::Result &r) {
            if (r.layer != invalidId() && r.context.cue != invalidId())
                selectNode(r.layer, r.context.cue);
            else if (r.context.cue != invalidId())
                selectNode(r.context.cue);
            else if (r.wentTo || r.context.list != invalidId())
                selectPlace(r.context);
            foldPlace(r);
            // Its own words stand there, not a line for what it did.
            m_typedPending = false;
            m_reachedByLine = true;
        });
#endif
        // "Or type: skip 1.0.5": in the line, to change and run again.
        connect(m_commandMsg, &QLabel::linkActivated, this, [this](const QString &link) {
            if (!link.startsWith(QLatin1String("typed:")))
                return;
            m_command->setText(link.mid(6));
            m_command->setFocus();
            m_command->end(false);
        });
        m_completer = new CommandCompleter(m_doc, m_command, m_commander, [this]() { return commandContext(); }, this);
        m_keys = new CommandKeys(m_command, m_completer, this);
        m_keys->keepHistory(QStringLiteral("commandLine/earlier/showTree"));
        m_terminal->addBesideLine(m_keys->modeLabel());
        // One keyboard for the line and the tree: ↑ ↓ are the tree's here too.
        m_keys->setList([this]() -> QAbstractItemView * { return m_tree; });
        // ← folds a cue and stops there. On to its song it took the cue's look
        // off the rig views, with nobody asking ("it moved out of the cue ..
        // that's weird": the owner, 2026-12-30). In the tree it does go up.
        m_keys->setFold([this]() {
            QTreeWidgetItem *row = m_tree->currentItem();
            if (row == nullptr || row->data(0, KindRole).toInt() != CueNode)
                return false;
            row->setExpanded(false);
            return true;
        });
        connect(m_keys, &CommandKeys::listMoved, this, &ShowTreeView::sayTreeRow);
        connect(m_keys, &CommandKeys::clearAsked, this, &ShowTreeView::clearCommandOutput);
        connect(m_keys, &CommandKeys::said, this, [this](const QString &text) {
            clearCommandError();
            m_terminal->settle();
            m_commandMsg->setText(text);
        });
    }
    connect(m_command, &QLineEdit::returnPressed, this, &ShowTreeView::slotCommandEntered);
    connect(m_command, &QLineEdit::textChanged, this, &ShowTreeView::countLines);

    connect(m_newProduction, &QToolButton::clicked, this, &ShowTreeView::slotNewProduction);
    connect(m_newList, &QToolButton::clicked, this, &ShowTreeView::slotNewCueList);
    connect(m_newCue, &QToolButton::clicked, this, &ShowTreeView::slotNewCue);
    connect(m_addLayer, &QToolButton::clicked, this, &ShowTreeView::slotAddLayer);
    connect(m_record, &QToolButton::clicked, this, &ShowTreeView::slotRecordCue);
    connect(m_merge, &QToolButton::clicked, this, &ShowTreeView::slotMergeSelected);
    connect(m_delete, &QToolButton::clicked, this, &ShowTreeView::slotDelete);
    connect(m_undo, &QToolButton::clicked, this, &ShowTreeView::slotUndo);
    connect(m_redo, &QToolButton::clicked, this, &ShowTreeView::slotRedo);

    // Library | Tree | Editor, left to right (Branson, 2026-10-17: drags go
    // from the Library straight into the tree beside it). The Look Editor
    // docks under the editor column, for the palette of the row being
    // edited; the command line stays full width at the bottom.
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    split->setObjectName("stSplitter");
    m_mainSplit = split;
    main->addWidget(split, 1);
    {
        /* The docked picker (Q61): Level… and Colour… open here, in the
           window, above the command line. */
        m_picker = new QFrame(this);
        m_picker->setObjectName("stDockedPicker");
        qobject_cast<QFrame *>(m_picker)->setFrameShape(QFrame::StyledPanel);
        QHBoxLayout *row = new QHBoxLayout(m_picker);
        row->setContentsMargins(8, 6, 8, 6);
        m_pickerTitle = new QLabel(m_picker);
        m_pickerTitle->setObjectName("stPickerTitle");
        QFont bold = m_pickerTitle->font();
        bold.setBold(true);
        m_pickerTitle->setFont(bold);
        row->addWidget(m_pickerTitle, 0, Qt::AlignTop);
        m_pickerBody = new QHBoxLayout;
        row->addLayout(m_pickerBody, 1);
        QVBoxLayout *buttons = new QVBoxLayout;
        QPushButton *apply = new QPushButton(tr("Apply"), m_picker);
        apply->setObjectName("stPickerApply");
        apply->setDefault(true);
        QPushButton *cancel = new QPushButton(tr("Cancel"), m_picker);
        cancel->setObjectName("stPickerCancel");
        buttons->addWidget(apply);
        buttons->addWidget(cancel);
        buttons->addStretch(1);
        row->addLayout(buttons);
        connect(apply, &QPushButton::clicked, this, &ShowTreeView::applyDockedPicker);
        connect(cancel, &QPushButton::clicked, this, &ShowTreeView::closeDockedPicker);
        for (const QKeySequence &k : { QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter) })
        {
            QShortcut *sc = new QShortcut(k, m_picker);
            sc->setContext(Qt::WidgetWithChildrenShortcut);
            connect(sc, &QShortcut::activated, this, &ShowTreeView::applyDockedPicker);
        }
        QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), m_picker);
        esc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(esc, &QShortcut::activated, this, &ShowTreeView::closeDockedPicker);
        m_picker->hide();
        main->addWidget(m_picker);
    }
    m_terminal->addOverLine(makeTryBar());
    main->addWidget(m_terminal);
    QSplitter *vsplit = new QSplitter(Qt::Vertical, split);
    vsplit->setObjectName("stVSplitter");
    m_lookEditor = new LookEditor(m_doc, vsplit);
    m_lookEditor->setObjectName("stLookEditor");
    vsplit->addWidget(m_lookEditor);
    m_lookEditor->hide();
    connect(m_lookEditor, &LookEditor::paletteChanged, this, [this](quint32 pid) {
        paletteEdited(pid, true);
    });
    connect(m_lookEditor, &LookEditor::paletteValueChanged, this, [this](quint32 pid) {
        paletteEdited(pid, false);
    });
    connect(m_lookEditor, &LookEditor::usedByLinkActivated, this, &ShowTreeView::usedByLinkActivated);
    // ↩ Back (Esc): the Look Editor closes, the page has the column again.
    m_lookEditor->setBackText(tr("↩ Back"));
    connect(m_lookEditor, &LookEditor::backRequested, this, [this]() {
        editPalette(QLCPalette::invalidId());
        m_tree->setFocus(Qt::OtherFocusReason);
    });

    // Middle: the tree
    m_treePane = new QWidget(split);
    m_treePane->setObjectName("stTreePane");
    ShowTreeWidget *tree = new ShowTreeWidget(this, m_treePane);
    tree->setHint(m_hint);
    m_tree = tree;
    setProperty("keyboardHome", QVariant::fromValue<QWidget *>(m_tree));     // App::keepKeyboardOnPage()
    setupTreeSearch();
    tree->setItemDelegate(new ShowTreeDelegate(tree));
    m_tree->installEventFilter(this);
    if (m_keys != nullptr)
        m_keys->takeLettersOf(m_tree);
    // A: the live bar follows what plays, on every list (4 a second, only
    // while the tab shows).
    m_liveTimer = new QTimer(this);
    m_liveTimer->setInterval(250);
    connect(m_liveTimer, &QTimer::timeout, this, &ShowTreeView::refreshLiveCues);
    // ⌘C / ⌘V / ⌘D: cues and layers, in the tree only -- the command line
    // and the page's fields keep their own copy and paste.
    {
        QShortcut *copySc = new QShortcut(QKeySequence::Copy, m_tree);
        copySc->setContext(Qt::WidgetShortcut);
        connect(copySc, &QShortcut::activated, this, [this]() { copySelection(); });
        QShortcut *cutSc = new QShortcut(QKeySequence::Cut, m_tree);
        cutSc->setContext(Qt::WidgetShortcut);
        cutSc->setAutoRepeat(false);        // held down: once, never cue after cue
        connect(cutSc, &QShortcut::activated, this, [this]() { cutSelection(); });
        QShortcut *pasteSc = new QShortcut(QKeySequence::Paste, m_tree);
        pasteSc->setContext(Qt::WidgetShortcut);
        pasteSc->setAutoRepeat(false);
        connect(pasteSc, &QShortcut::activated, this, [this]() { pasteClipboard(); });
        // ⌘] / ⌘[: indent / outdent, as outliners do -- the selected cues
        // become sub-cues of the first, the selected sub-cues main cues.
        QShortcut *inSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_BracketRight), m_tree);
        inSc->setObjectName(QStringLiteral("stMakeSubCuesKey"));
        inSc->setContext(Qt::WidgetShortcut);
        connect(inSc, &QShortcut::activated, this, [this]() { convertSelectedCues(0); });
        QShortcut *outSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_BracketLeft), m_tree);
        outSc->setObjectName(QStringLiteral("stMakeMainCuesKey"));
        outSc->setContext(Qt::WidgetShortcut);
        connect(outSc, &QShortcut::activated, this, [this]() { convertSelectedCues(1); });
        // ⌘↑ / ⌘↓: the selected cues (or hits) one place up or down.
        QShortcut *upSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Up), m_tree);
        upSc->setObjectName(QStringLiteral("stMoveCueUpKey"));
        upSc->setContext(Qt::WidgetShortcut);
        connect(upSc, &QShortcut::activated, this, [this]() { shiftSelectedCues(-1); });
        QShortcut *downSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Down), m_tree);
        downSc->setObjectName(QStringLiteral("stMoveCueDownKey"));
        downSc->setContext(Qt::WidgetShortcut);
        connect(downSc, &QShortcut::activated, this, [this]() { shiftSelectedCues(1); });
    }
    /* ⌘D duplicates, Esc backs out then clears the selection: the edit keys
       every list has (EditKeys). ⌘D is Duplicate only; Control ▸ Dump DMX is
       ⌥⌘D, so the two never share a key. */
    {
        EditKeys::Verbs keys;
        keys.duplicate = [this]() { duplicateOrAddCue(); };
        keys.backOut = [this]() { return backOutOneLevel(); };
        EditKeys::install(m_tree, keys);
    }
    /* ⌘F: from the Library, its filter (type, Return adds); from anywhere
       else here, the search above the tree. / in the tree still goes to the
       Library's filter. */
    {
        QShortcut *findSc = new QShortcut(QKeySequence::Find, this);
        findSc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(findSc, &QShortcut::activated, this, [this]() {
            QWidget *f = QApplication::focusWidget();
            if (f != nullptr && m_libraryPane != nullptr && m_libraryPane->isAncestorOf(f))
                focusLibraryFilter();
            else
                focusTreeSearch();
        });
    }
    // In-place rename (Return / F2): committed, or Esc and back as it was.
    connect(m_tree, &QTreeWidget::itemChanged, this, &ShowTreeView::slotTreeItemRenamed);
    connect(m_tree->itemDelegate(), &QAbstractItemDelegate::closeEditor, this, [this]() {
        if (!m_renaming)
            return;
        m_renaming = false;
        QTimer::singleShot(0, this, [this]() { buildTree(); });
    });
    m_tree->setObjectName("stTree");
    /* One letter each, the full name and meaning on hover ("the new
       columns are too wide .. S for sets .. T for tracks .. R for
       releases with mouseover on title"). */
    m_tree->setHeaderLabels({ tr("Show"), tr("Info"), tr("S"), tr("T"), tr("R"), tr("M"), tr("F"), tr("Looks"),
                              tr("In"), tr("Hold"), tr("Out") });
    // A: the Looks column reads after the info column, before the flags.
    m_tree->header()->moveSection(LooksCol, SetsCol);
    // The times read between the mode and the flags.
    for (int c : { int(FadeInCol), int(HoldCol), int(FadeOutCol) })
        m_tree->header()->moveSection(m_tree->header()->visualIndex(c), m_tree->header()->visualIndex(FlagsCol));
    m_tree->headerItem()->setToolTip(LooksCol, tr("Looks. What each cue and layer looks like: its colours, "
                                                  "level, position and effects (grey: carried in). Click one to change "
                                                  "it: this cue, from here on, or everywhere."));
    {
        // What each column is, on its header (Q104).
        const QStringList tips = {
            QString(),
            tr("Info. What a row is, in a word: a list GO plays (main), the current production, how a "
               "sub-cue starts, and where a grey layer is tracked from."),
            tr("S \u2014 Sets. A cue: how many layers it sets here. A layer: \u25cf it sets values "
               "in this cue."),
            tr("T \u2014 Tracks in. A cue: how many layers track into it from earlier cues. A carried "
               "layer: \u25cf."),
            tr("R \u2014 Releases. A cue: how many layers it lets go. A layer: \u25cf it is released here."),
            tr("M \u2014 Mode. A cue: B Block (starts from nothing), C Cue-only (its changes don't pass "
               "on), blank: it tracks. A list: \u21e2 tracking, B non-tracking. Right-click a cue: Mode."),
            tr("F \u2014 Flags. base: the list's base cue. skip: GO passes over it. no MIB: no move in "
               "black into it. focus: a venue focus cue (GO arms Venue focus). \u2295 includes, "
               "\u00d7 reusable uses, mix, VC buttons that fire it."),
            QString(),
            tr("In \u2014 Fade in. How many seconds a cue or a hit takes to come up. 0: at once."),
            tr("Hold. How many seconds a hit stays up before it fades out. Only a hit has one: a "
               "cue stays until the next GO."),
            tr("Out \u2014 Fade out. How many seconds what a cue or a hit had on takes to go. 0: at once.") };
        /* In a Teaching show each tip ends with the glossary's line for the
           word it names (hover; the right-click menu keeps the first
           sentence). */
        static const QList<QStringList> words = {
            {}, {},
            { QStringLiteral("layer") },
            { QStringLiteral("tracking") },
            { QStringLiteral("release") },
            { QStringLiteral("block"), QStringLiteral("cue-only") },
            { QStringLiteral("base cue"), QStringLiteral("skip") },
            {}, {}, {}, {} };
        auto apply = [this, tips]() {
            for (int c = 0; c < tips.size(); ++c)
                if (!tips.at(c).isEmpty())
                    m_tree->headerItem()->setToolTip(c, TeachingTips::tip(m_doc, tips.at(c), words.at(c)));
        };
        apply();
        connect(m_doc->teachingSettings(), &TeachingSettings::teachingChanged, m_tree, apply);
    }
    /* Right-click the header: show or hide each flag column, remembered. */
    m_tree->header()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree->header(), &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(this);
        for (int c = SetsCol; c < TreeColumnCount; ++c)
        {
            // Its full name: the tooltip's "S — Sets." part.
            const QString tip = m_tree->headerItem()->toolTip(c);
            QAction *a = menu.addAction(tip.section(QLatin1Char('.'), 0, 0));
            a->setCheckable(true);
            a->setChecked(!m_hiddenColumns.contains(c));
            connect(a, &QAction::toggled, this, [this, c](bool on) {
                if (on)
                    m_hiddenColumns.remove(c);
                else
                    m_hiddenColumns.insert(c);
                QStringList hidden;
                for (int k : std::as_const(m_hiddenColumns))
                    hidden << QString::number(k);
                QSettings().setValue(QStringLiteral("showtree/hiddenColumns"), hidden);
                fitTreeColumns();
            });
        }
        menu.exec(m_tree->header()->mapToGlobal(pos));
    });
    for (const QString &c : QSettings().value(QStringLiteral("showtree/hiddenColumns")).toStringList())
        if (c.toInt() >= SetsCol && c.toInt() < TreeColumnCount)   // LooksCol too: it can be hidden
            m_hiddenColumns.insert(c.toInt());
    // The names get the room (Branson, 2026-10-21: the "tracked from …"
    // column grew to its text and covered the layer names). The badge
    // column is narrow and fixed as the pane is resized; dragging the line
    // between the columns sets it, remembered. Text too long for either
    // column ends in "…", never over the other.
    m_tree->setTextElideMode(Qt::ElideRight);
    /* A layer is five levels in (production, song, list, part, cue): at
       the style's 20 px a level, 100 px went before its name, and at
       1280 wide "TrussC-RGB" read "TrussC-…" (UX-36). 14 px still holds
       the branch arrow. */
    m_tree->setIndentation(14);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(QHeaderView::Interactive);
    m_tree->header()->setMinimumSectionSize(24);
    m_badgeChosen = QSettings().contains(SETTINGS_BADGE_COLUMN);
    m_badgeWidth = QSettings().value(SETTINGS_BADGE_COLUMN,
                                     m_tree->fontMetrics().horizontalAdvance(QStringLiteral("main  ▸ MIB"))
                                     + 12).toInt();
    m_tree->viewport()->installEventFilter(this);
    connect(m_tree->header(), &QHeaderView::sectionResized, this, [this](int section, int, int size) {
        if (m_fittingColumns)
            return;
        // Dragged by hand: the line between the first two columns or the
        // info column's own edge; the flag columns keep their width.
        if (section > InfoCol)
            return;
        int flags = 0;
        for (int c = SetsCol; c < TreeColumnCount; ++c)
            if (!m_tree->header()->isSectionHidden(c))
                flags += m_tree->header()->sectionSize(c);   // the Looks column's too
        m_badgeWidth = qMax(24, section == 0 ? m_tree->viewport()->width() - flags - size : size);
        QSettings().setValue(SETTINGS_BADGE_COLUMN, m_badgeWidth);
        m_badgeChosen = true;
        fitTreeColumns();
    });
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &ShowTreeView::slotTreeSelectionChanged);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &ShowTreeView::slotTreeContextMenu);
    setupBackwashMarks();     // PWR-12: "⚠ cyc" on a cue (showtreebackwash.cpp)
    if (m_doc != nullptr && m_doc->programmer() != nullptr)
        connect(m_doc->programmer(), &ProgrammerController::followSpotStatusChanged,
                this, &ShowTreeView::refreshFollowBadges);
    // W3: double-click a cue, a look or a layer: it opens in the Workbench,
    // docked here (a layer that plays a function as it is, W0's Open, too:
    // its editor is the Workbench's, and ▣ Open loads it there).
    m_tree->setExpandsOnDoubleClick(false);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        const int kind = item != nullptr ? item->data(0, KindRole).toInt() : NoNode;
        if (kind == CueNode || kind == LayerNode || kind == TrackedLayerNode)
        {
            m_tree->setCurrentItem(item, 0, kSelectOnly);
            openSelectionInWorkbench();
            return;
        }
        if (kind == MoveNode)
        {
            emit moveOnPlot(item->data(0, CueRole).toUInt(), item->data(0, TargetRole).toUInt());
            return;
        }
        if (item != nullptr && item->childCount() > 0)
            item->setExpanded(!item->isExpanded());
    });
    split->addWidget(m_treePane);

    // Right: the inspector (the page), the Look Editor under it
    m_pages = new QStackedWidget(vsplit);
    m_pages->setObjectName("stInspector");
    m_emptyPage = new QLabel(tr("Select a cue or a layer.\n\nStart with + Production, or turn the "
                                "chasers you already have into cue lists (Upgrade This Show…)."), m_pages);
    m_emptyPage->setAlignment(Qt::AlignCenter);
    m_emptyPage->setWordWrap(true);
    m_pages->addWidget(m_emptyPage);

    // A cue list
    m_listPage = new QWidget(m_pages);
    {
        QFormLayout *f = new QFormLayout(m_listPage);
        m_listForm = f;
        m_listTitle = new QLabel(m_listPage);
        QFont bold = m_listTitle->font();
        bold.setBold(true);
        m_listTitle->setFont(bold);
        m_listAbout = addPageTitle(f, m_listTitle, QStringLiteral("stListAbout"));
        m_listMode = new QComboBox(m_listPage);
        m_listMode->setObjectName("stListMode");
        m_listMode->addItem(tr("Non-tracking"));
        m_listMode->addItem(tr("Tracking"));
        m_listMode->setItemData(0, tr("Non-tracking: each cue plays on its own"), Qt::ToolTipRole);
        m_listMode->setItemData(1, tr("Tracking: a cue carries on what it doesn't change"), Qt::ToolTipRole);
        f->addRow(tr("Mode"), m_listMode);
        m_listBase = new QComboBox(m_listPage);
        m_listBase->setObjectName("stListBase");
        m_listBase->setToolTip(tr("The base cue: what a released layer goes back to (else dark)"));
        f->addRow(tr("Base cue"), m_listBase);
        connect(m_listBase, QOverload<int>::of(&QComboBox::activated), this, &ShowTreeView::slotListBaseChanged);
        m_listColour = new QToolButton(m_listPage);
        m_listColour->setObjectName("stListColour");
        m_listColour->setPopupMode(QToolButton::InstantPopup);
        m_listColour->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        m_listColour->setToolTip(tr("The colour its cues' text is shown in -- here, in the Run tab and on the "
                                    "VC -- unless a cue has its own. Only how it reads: nothing plays "
                                    "differently."));
        {
            QMenu *m = new QMenu(m_listColour);
            connect(m, &QMenu::aboutToShow, this, [this, m]() {
                m->clear();
                if (currentKind() == ListNode)
                    colourMenu(m, {}, currentId());
            });
            m_listColour->setMenu(m);
        }
        f->addRow(tr("Text colour"), m_listColour);
        // Q38: the list's own move in black, else the show's.
        m_listMib = new QComboBox(m_listPage);
        m_listMib->setObjectName("stListMib");
        m_listMib->addItem(QString(), int(MoveInBlack::Show));
        m_listMib->addItem(tr("On"), int(MoveInBlack::On));
        m_listMib->addItem(tr("Off"), int(MoveInBlack::Off));
        m_listMib->setToolTip(tr("Automatic move in black for this list's cues: the show's setting (the MIB "
                                 "button), or On / Off for this list whatever the show says. A cue can still "
                                 "say \"Don't move in black into this cue\". The lead time is the show's."));
        f->addRow(tr("Move in black"), m_listMib);
        connect(m_listMib, QOverload<int>::of(&QComboBox::activated), this, &ShowTreeView::slotListMibChanged);
        m_listFollowTc = new QCheckBox(tr("Follow timecode"), m_listPage);
        m_listFollowTc->setObjectName("stListFollowTimecode");
        m_listFollowTc->setToolTip(tr("Cues with a time go on by themselves as the incoming timecode reaches "
                                      "them. GO by hand still works."));
        f->addRow(QString(), m_listFollowTc);
        connect(m_listFollowTc, &QCheckBox::toggled, this, &ShowTreeView::slotListFollowTimecodeToggled);
        m_listNote = new NoteEdit(m_listPage);
        m_listNote->setObjectName("stListNote");
        m_listNote->setHelpTip(tr("Your thoughts on this show: how to arrange its looks, what you want to try. "
                                  "It is the first note in the Notes pane."));
        m_listNote->setToolTip(tr("Plain-text notes on this show, for you, a colleague or the AI later. "
                                  "Return applies it."));
        f->addRow(tr("Notes"), m_listNote);
        connect(m_listNote, &NoteEdit::editingFinished, this, [this]() {
            if (!m_inspectorUpdating && currentKind() == ListNode)
                m_st->setListNote(currentId(), m_listNote->text());
        });
        m_listInfo = new QLabel(m_listPage);
        m_listInfo->setObjectName("stListInfo");
        m_listInfo->setWordWrap(true);
        f->addRow(m_listInfo);
        m_listControls = makeControlsHereLabel(m_listPage, QStringLiteral("stListControlsHere"));
        f->addRow(tr("Controls here"), m_listControls);
        connect(m_listMode, QOverload<int>::of(&QComboBox::activated), this, &ShowTreeView::slotListModeChanged);
        // P4: an imported list made tracking; the list out of the tree.
        QWidget *row = new QWidget(m_listPage);
        QHBoxLayout *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        m_listConvert = new QPushButton(tr("Convert to Tracking…"), row);
        m_listConvert->setObjectName("stListConvert");
        m_listConvert->setToolTip(tr("Makes the list Tracking without changing what any cue plays: values a "
                                     "cue only repeats go, \"includes the cue before\" becomes tracking. Shows "
                                     "what changes first; one undo step."));
        // F4: what only sets again what tracks in, taken out.
        m_listTidy = new QPushButton(tr("Tidy Repeats…"), m_listPage);
        m_listTidy->setObjectName("stListTidy");
        m_listDetach = new QPushButton(tr("Detach to Plain Chaser…"), row);
        m_listDetach->setObjectName("stListDetach");
        m_listDetach->setToolTip(tr("The list's chaser and its cues' collections become ordinary functions you "
                                    "edit in Build ▸ Scenes (the Everything view); the list leaves the Show Tree. "
                                    "One undo step."));
        h->addWidget(m_listConvert);
        h->addWidget(m_listDetach);
        // The stage manager's script: one click from the list, not four levels down
        // (More > Cue Sheet > Calling Script). An empty list offers to start from it.
        m_listScript = new QPushButton(tr("Calling Script…"), m_listPage);
        m_listScript->setObjectName("stListCallingScript");
        m_listScript->setToolTip(tr("The production's script or lyrics with its cues placed on the lines: "
                                    "standby and GO in the margin, following the show as it runs. Make Cues… "
                                    "there proposes a cue for each SCENE or LIGHTING line."));
        connect(m_listScript, &QPushButton::clicked, this, [this]() { showCallingScript(); });
        // W5: an import in place, undone.
        m_listRestore = new QPushButton(tr("Restore Original…"), row);
        m_listRestore->setObjectName("stListRestore");
        m_listRestore->setToolTip(tr("Undo Import in place: the list leaves the Show Tree, the chaser and its "
                                     "originals go back to their folders, and what fires the list fires the "
                                     "chaser again. One undo step."));
        connect(m_listRestore, &QPushButton::clicked, this, [this]() {
            if (currentKind() == ListNode)
                restoreOriginal(currentId());
        });
        m_listRestore->hide();
        h->addWidget(m_listRestore);
        // R3: a Looks section or folder -- a VC page of buttons for it.
        m_listVcPage = new QPushButton(tr("Make VC Page"), row);
        m_listVcPage->setObjectName("stMakeVcPage");
        m_listVcPage->setToolTip(tr("A frame on the Virtual Console with one button per hit here, "
                                    "captioned with its name and coloured by its first colour"));
        h->addWidget(m_listVcPage);
        h->addStretch(1);
        f->addRow(row);
        // Its own row, at its own width: the page is no wider for it.
        {
            QWidget *tidyRow = new QWidget(m_listPage);
            QHBoxLayout *th = new QHBoxLayout(tidyRow);
            th->setContentsMargins(0, 0, 0, 0);
            m_listTidy->setParent(tidyRow);
            th->addWidget(m_listTidy);
            th->addStretch(1);
            f->addRow(tidyRow);
        }
        // On a row of its own: beside the others it would widen the page and squeeze the tree.
        f->addRow(m_listScript);
        connect(m_listVcPage, &QPushButton::clicked, this, [this]() {
            const quint32 listId = currentListId();
            QString msg;
            makeVcPage(listId, currentLookFolder(), &msg, currentHitPlace());
            m_hint->setText(msg);
        });
        connect(m_listConvert, &QPushButton::clicked, this, [this]() {
            if (currentKind() == ListNode)
                convertListToTracking(currentId());
        });
        connect(m_listTidy, &QPushButton::clicked, this, [this]() {
            if (currentKind() == ListNode)
                tidyListRepeats(currentId());
        });
        connect(m_listDetach, &QPushButton::clicked, this, [this]() {
            if (currentKind() == ListNode)
                detachListToChaser(currentId());
        });
    }
    /* Scrolls like the cue page (UX-34): at the smallest window the page is
       taller than its pane, and squeezed the description under the buttons. */
    m_listScroll = new QScrollArea(m_pages);
    m_listScroll->setObjectName("stListScroll");
    m_listScroll->setWidgetResizable(true);
    m_listScroll->setFrameShape(QFrame::NoFrame);
    // The page may be narrower than its widest combo's text: the combos shorten, the page does not scroll sideways.
    for (QComboBox *c : { m_listMode, m_listBase, m_listMib })
    {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(12);
    }
    m_listScroll->setWidget(m_listPage);
    m_pages->addWidget(m_listScroll);

    // A production (P5): current or not, its main list, its timecode.
    m_prodPage = new QWidget(m_pages);
    m_prodPage->setObjectName("stProductionPage");
    {
        QFormLayout *f = new QFormLayout(m_prodPage);
        m_prodTitle = new QLabel(m_prodPage);
        QFont bold = m_prodTitle->font();
        bold.setBold(true);
        m_prodTitle->setFont(bold);
        m_prodAbout = addPageTitle(f, m_prodTitle, QStringLiteral("stProdAbout"));
        m_prodCurrent = new QPushButton(m_prodPage);
        m_prodCurrent->setObjectName("stProdCurrent");
        m_prodCurrent->setToolTip(tr("GO, the footer, show control and the Cue Runner play the current "
                                     "production's main list"));
        f->addRow(tr("Current"), m_prodCurrent);
        connect(m_prodCurrent, &QPushButton::clicked, this, [this]() {
            const quint32 id = m_st->currentProduction() == currentId() ? invalidId() : currentId();
            if (currentKind() == ProductionNode && sure(m_commander->currentProductionQuestion(id)))
                m_st->setCurrentProduction(id);
        });
        m_prodMainList = new QComboBox(m_prodPage);
        m_prodMainList->setObjectName("stProdMainList");
        m_prodMainList->setToolTip(tr("The list GO plays while this production is current"));
        f->addRow(tr("Main list"), m_prodMainList);
        connect(m_prodMainList, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
            const quint32 id = m_prodMainList->itemData(index).toUInt();
            if (sure(m_commander->mainListQuestion(id)))
                m_st->setMainList(id);
            else
                updateInspector();
        });
        m_prodTimecode = new QComboBox(m_prodPage);
        m_prodTimecode->setObjectName("stProdTimecode");
        m_prodTimecode->setToolTip(tr("Where this production's timecode comes from while it is current (MTC "
                                      "from QLab, a desk...). The show's setting is in Connections → Show "
                                      "control & sync."));
        f->addRow(tr("Timecode"), m_prodTimecode);
        connect(m_prodTimecode, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
            if (currentKind() == ProductionNode)
                m_st->setProductionTimecode(currentId(), m_prodTimecode->itemData(index).toInt());
        });
        m_prodInfo = new QLabel(m_prodPage);
        m_prodInfo->setObjectName("stProdInfo");
        m_prodInfo->setWordWrap(true);
        f->addRow(m_prodInfo);
    }
    m_pages->addWidget(m_prodPage);
    // Q190: the numbering scheme, Merge lists into one…, a song section's page.
    buildSectionPages();

    // A cue (scrolls: its layers and what passes on can be long)
    QScrollArea *cueScroll = new QScrollArea(m_pages);
    cueScroll->setWidgetResizable(true);
    cueScroll->setFrameShape(QFrame::NoFrame);
    m_cuePage = cueScroll;
    {
        // The whole page takes drops: groups a new layer, palettes cue looks.
        DropPage *inner = new DropPage(this, cueScroll);
        inner->setObjectName("stCuePage");
        inner->setHint(m_hint);
        inner->stayOnCue = true;
        QFormLayout *f = new QFormLayout(inner);
        m_cueForm = f;
        /* The Mac keeps a form's fields at the size they ask for, and gives a
           wrapped line's row the height it needs at the full width: the owner's Hit
           4's When and Sub GO lost their top and bottom (2026-12-23). */
        f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        // Names down the left edge, and room for the line between two areas.
        f->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        f->setVerticalSpacing(qMax(9, f->verticalSpacing()));
        cueScroll->setWidget(inner);
        f->addRow(makePageRig(inner, QStringLiteral("stCue")));
        m_cueNumber = new QLineEdit(inner);
        m_cueNumber->setObjectName("stCueNumber");
        m_cueName = new QLineEdit(inner);
        m_cueName->setObjectName("stCueName");
        // Its own line of the notes under the page, on every tab (setupNotes()).
        m_cueNoteRow = new QWidget(this);
        m_cueNoteRow->setObjectName("stCueNoteRow");
        m_cueNoteRow->hide();
        m_cueNote = new NoteEdit(m_cueNoteRow);
        m_cueNote->setObjectName("stCueNote");
        m_cueNote->setAcceptDrops(false);
        m_cueNote->setHelpTip(tr("It opens up while you type: Return applies it, Shift+Return "
                                 "starts a new line, Esc puts it back."));
        m_cueMode = new QComboBox(inner);
        m_cueMode->setObjectName("stCueMode");
        for (CueMode m : { CueMode::ListDefault, CueMode::Track, CueMode::Block, CueMode::CueOnly })
            m_cueMode->addItem(cueModeLabel(m), int(m));
        m_cueMode->setToolTip(tr("Track: starts from the cue before. Block: starts from nothing. "
                                 "Cue-only: its changes don't pass on to the next cue."));
        auto seconds = [inner]() {
            QDoubleSpinBox *s = new SecondsSpinBox(inner);
            s->setDecimals(2);
            s->setRange(0, 3600);
            s->setSuffix(ShowTreeView::tr(" s"));
            s->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);   // as wide as a time, not the page
            return s;
        };
        m_cueFadeIn = seconds();
        m_cueFadeOut = seconds();
        m_cueHold = seconds();
        m_cueFadeIn->setObjectName("stCueFadeIn");
        m_cueFadeOut->setObjectName("stCueFadeOut");
        m_cueHold->setObjectName("stCueHold");
        m_cueHold->setRange(-1, 36000);
        m_cueHold->setSpecialValueText(tr("∞ — waits for GO"));
        /* Focus ▾ (board Q149): this cue from the stage, and making it the
           show's venue focus cue -- in the header, where it is seen. */
        {
            QToolButton *focus = new QToolButton(inner);
            focus->setObjectName("stCueFocusMenu");
            focus->setText(tr("Focus"));
            focus->setToolTip(tr("Focus This Cue from the stage, or make it the show's venue focus cue"));
            focus->setPopupMode(QToolButton::InstantPopup);
            focus->setToolButtonStyle(Qt::ToolButtonTextOnly);
            QMenu *m = new QMenu(focus);
            m->setObjectName("stCueFocusMenuPopup");
            m->setToolTipsVisible(true);
            connect(m, &QMenu::aboutToShow, this, [this, m]() { fillCueFocusMenu(m); });
            focus->setMenu(m);
            // C: in the context bar, before ⓘ (no row of its own).
            ContextBar &cb = m_contextBars.last();
            focus->setParent(cb.row->parentWidget());
            cb.row->insertWidget(0, focus);
        }
        /* The cue page's many rows go in tabs (Edit | Tracking | Timing),
           wherever it shows: the tree's own inspector and the Workbench docked
           in the tree alike (Branson, build 4910: "no tabs at all" on the
           tree's page). One tab with content: no bar, every row shows. */
        m_cueTabBar = new QTabBar(inner);
        m_cueTabBar->setObjectName("stCueTabs");
        m_cueTabBar->setExpanding(false);
        m_cueTabBar->setDrawBase(true);
        for (int t = 0; t < CueTabCount; ++t)
            m_cueTabBar->addTab(cueTabName(CueTab(t)));
        m_cueTabBar->setToolTip(tr("Edit: number, name, when the next one goes, fades. Tracking: what carries in, "
                                   "mode, base, includes. Timing: skip, timecode, move in black. The notes stay "
                                   "under all of them."));
        m_cueTabBar->hide();
        f->addRow(m_cueTabBar);
        AppUtil::centreTabStrip(f, m_cueTabBar);
        connect(m_cueTabBar, &QTabBar::currentChanged, this, [this](int i) {
            if (i < 0 || m_cueTabsSyncing)
                return;
            s_cueTab = i;
            applyCueTabs();
        });
        // The Edit tab's areas come first; their fields go on them once all
        // of them are made (layOutCueAreas()).
        addCueAreas(inner);
        inner->ruled << m_cueBlockingRow;
        m_cueColour = new QToolButton(inner);
        m_cueColour->setObjectName("stCueColour");
        m_cueColour->setPopupMode(QToolButton::InstantPopup);
        m_cueColour->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        m_cueColour->setToolTip(tr("The colour its text is shown in -- here, in the Run tab and on the VC. "
                                   "None: its list's. Only how it reads: nothing plays differently."));
        {
            QMenu *m = new QMenu(m_cueColour);
            connect(m, &QMenu::aboutToShow, this, [this, m]() {
                m->clear();
                if (m_pageCue != invalidId())
                    colourMenu(m, { m_pageCue });
            });
            m_cueColour->setMenu(m);
        }
        // R3: a look is fired by VC buttons (P-D7): which, and Make VC page.
        m_lookFiredBy = new QLabel(inner);
        m_lookFiredBy->setObjectName("stLookFiredBy");
        m_lookFiredBy->setWordWrap(true);
        m_lookFiredBy->setTextFormat(Qt::RichText);
        connect(m_lookFiredBy, &QLabel::linkActivated, this, &ShowTreeView::lookLinkActivated);
        // Q154: where it lives in the tree is when it fires.
        m_hitWhen = new QLabel(inner);
        m_hitWhen->setObjectName("stHitWhen");
        m_hitWhen->setWordWrap(true);
        m_hitWhen->setToolTip(tr("A hit is armed while the place it lives in is live: under a cue, while "
                                 "that cue is; under a cue list, while it runs; in a production's Hits, "
                                 "while it is current; at the top, always. Drag it to another place to "
                                 "change when (⌥ copies). Outside, its VC buttons do nothing (or fire "
                                 "another of their hits)."));
        // A hit's own Learn: the right-click's Assign to Control…, on its page.
        m_hitLearn = new QToolButton(inner);
        m_hitLearn->setObjectName("stHitLearn");
        m_hitLearn->setText(tr("Assign to Control…"));
        connect(m_hitLearn, &QToolButton::clicked, this, [this]() {
            const quint32 hit = m_hitLearn->property("hitId").toUInt();
            if (m_st->cue(hit) == nullptr)
                return;
            ControlLearnDialog d(m_doc, ControlMap::hit(hit), this, m_doc->controlMap()->placeOfHit(hit));
            d.exec();
            refreshHitLearn(hit);
        });
        /* What Sub GO does at this cue (or with this hit); on a cue with
           hits and no sub-cues, a tick per hit picks those it takes in turn. */
        m_cueSubGoRow = new QWidget(inner);
        m_cueSubGoRow->setObjectName("stCueSubGoRow");
        {
            QVBoxLayout *v = new QVBoxLayout(m_cueSubGoRow);
            v->setContentsMargins(0, 0, 0, 0);
            // Only as tall as its line and ticks: the form's spare height
            // must not push the line down from its label (UX-34).
            v->setAlignment(Qt::AlignTop);
            m_cueSubGoRow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            m_cueSubGo = new QLabel(m_cueSubGoRow);
            m_cueSubGo->setObjectName("stCueSubGo");
            m_cueSubGo->setWordWrap(true);
            m_cueSubGo->setToolTip(tr("Sub GO (the Run tab's, a board's, a control's) steps a cue's sub-cues; "
                                      "on a cue with none it fires the ticked hits for that cue, one each "
                                      "press in turn, while the cue is live."));
            v->addWidget(m_cueSubGo);
            m_cueSubGoHits = new QListWidget(m_cueSubGoRow);
            m_cueSubGoHits->setObjectName("stCueSubGoHits");
            m_cueSubGoHits->setToolTip(tr("The hits of this cue: Sub GO fires the ticked ones in this order, "
                                          "one each press, and skips the rest."));
            m_cueSubGoHits->setSelectionMode(QAbstractItemView::NoSelection);
            v->addWidget(m_cueSubGoHits);
            connect(m_cueSubGoHits, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
                if (m_inspectorUpdating || m_cueSubGoFilling || item == nullptr)
                    return;
                const quint32 hit = item->data(Qt::UserRole).toUInt();
                const bool on = item->checkState() == Qt::Checked;
                /* Queued: the edit rebuilds the page, which refills this list,
                   and an item must not be deleted inside its own signal. */
                QMetaObject::invokeMethod(this, [this, hit, on]() {
                    m_st->setHitsOnSubGo({ hit }, on);
                }, Qt::QueuedConnection);
            });
        }
        // A5: the triggers that work at this cue (hidden when none).
        m_cueControls = makeControlsHereLabel(inner, QStringLiteral("stCueControlsHere"));
        // P4: a use of a reusable cue (Unlink here, Used by), or Make reusable.
        m_cueReuse = new QLabel(inner);
        m_cueReuse->setObjectName("stCueReuse");
        m_cueReuse->setWordWrap(true);
        m_cueReuse->setTextFormat(Qt::RichText);
        m_cueReuse->setToolTip(tr("Make Reusable… gives the cue a name (a Walk-in, a Blackout) to use in several "
                                  "lists, every use live-linked: an edit to one is an edit to all."));
        connect(m_cueReuse, &QLabel::linkActivated, this, &ShowTreeView::reuseLinkActivated);
        f->addRow(tr("Mode"), m_cueMode);
        /* Blocking (Q211, docs/design/BLOCKING.md): where the stage targets
           stand from this cue on -- one look aimed at "Front Rank" lights
           them on the apron in the apron number. Tracks like a value. */
        {
            m_cueBlocking = new QComboBox(m_cueBlockingRow);
            m_cueBlocking->setObjectName("stCueBlocking");
            m_cueBlocking->setAccessibleName(tr("Blocking"));
            FieldRow::sizeToItems(m_cueBlocking, 12, 320);
            m_cueBlocking->setToolTip(tr("Where the stage targets stand from this cue on. Unset, it keeps the "
                                         "cue before's (it tracks); the first cue starts from Default. Move the "
                                         "targets of a blocking in the Lighting Studio."));
            QPushButton *nb = new QPushButton(BlockingView::saveActionText(), m_cueBlockingRow);
            m_cueBlockingNew = nb;
            nb->setObjectName("stCueBlockingNew");
            nb->setToolTip(tr("Store where the stage targets stand in this cue now as a new blocking, "
                              "used from this cue on. Move them for it in the Lighting Studio."));
            m_cueBlockingRename = new QPushButton(tr("Rename\u2026"), m_cueBlockingRow);
            m_cueBlockingRename->setObjectName("stCueBlockingRename");
            m_cueBlockingRename->setToolTip(tr("Rename the blocking this cue uses. Greyed while the cue has none of its own (it plays Default)."));
            m_cueBlockingRow->add(QString(), m_cueBlocking);
            m_cueBlockingRow->add(QString(), m_cueBlockingRename);
            m_cueBlockingRow->add(QString(), nb);
            connect(m_cueBlocking, QOverload<int>::of(&QComboBox::activated), this, [this](int i) {
                if (m_inspectorUpdating || m_pageCue == invalidId())
                    return;
                m_st->setCuesBlocking({ m_pageCue }, m_cueBlocking->itemData(i).toUInt());
            });
            connect(nb, &QPushButton::clicked, this, [this]() {
                if (m_pageCue == invalidId())
                    return;
                bool ok = false;
                const QString name = QInputDialog::getText(this, tr("Save Positions as Blocking"),
                        tr("Name (where the people stand, e.g. \"Apron number\"):"),
                        QLineEdit::Normal, QString(), &ok);
                if (!ok || name.trimmed().isEmpty())
                    return;
                // From where they stand in this cue now: a copy to change.
                const quint32 from = m_st->cueBlocking(m_pageCue);
                const quint32 id = BlockingView::savePositionsAs(m_doc, name, from == invalidId() ? 0 : from);
                m_st->setCuesBlocking({ m_pageCue }, id);
                fillCueBlocking();
            });
            connect(m_cueBlockingRename, &QPushButton::clicked, this, [this]() {
                if (m_pageCue == invalidId())
                    return;
                MonitorProperties *mp = m_doc->monitorProperties();
                const quint32 id = m_st->cueBlocking(m_pageCue);
                if (!mp->hasBlockingSet(id))
                    return;
                bool ok = false;
                const QString name = QInputDialog::getText(this, tr("Rename blocking"), tr("Name:"),
                                                           QLineEdit::Normal, mp->blockingName(id), &ok);
                if (ok && mp->renameBlockingSet(id, name))
                    m_doc->setModified();
            });
            connect(m_doc->monitorProperties(), &MonitorProperties::blockingSetsChanged,
                    this, &ShowTreeView::fillCueBlocking);
        }
        m_cueBase = new QCheckBox(tr("Base cue: released layers return here"), inner);
        m_cueBase->setObjectName("stCueBase");
        m_cueBase->setToolTip(tr("Makes this the list's base cue: a layer set to release goes back to what this "
                                 "cue holds instead of to dark."));
        f->addRow(QString(), m_cueBase);
        connect(m_cueBase, &QCheckBox::toggled, this, &ShowTreeView::slotCueBaseToggled);
        m_cueMix = new QCheckBox(tr("Overlapping layers mix (as a chaser)"), inner);
        m_cueMix->setObjectName("stCueMix");
        m_cueMix->setToolTip(tr("Off: where layers share fixtures, the most specific one wins. On: they all play "
                                "and the highest level wins, as an imported chaser did."));
        f->addRow(QString(), m_cueMix);
        connect(m_cueMix, &QCheckBox::toggled, this, &ShowTreeView::slotCueMixToggled);
        m_cueSkip = new QCheckBox(tr("Skip: GO passes over it"), inner);
        m_cueSkip->setObjectName("stCueSkip");
        m_cueSkip->setToolTip(tr("GO, auto-follow and Back pass over this cue. A jump straight to it still plays "
                                 "it. Use it for a cue you might cut."));
        f->addRow(QString(), m_cueSkip);
        connect(m_cueSkip, &QCheckBox::toggled, this, &ShowTreeView::slotCueSkipToggled);
        /* Fast (Q328): no double-GO guard after this cue, for cues called
           close together (ShowControl::run(), rule 1). */
        m_cueFast = new QCheckBox(tr("Fast: Next GO Never Held"), inner);
        m_cueFast->setObjectName("stCueFast");
        m_cueFast->setToolTip(tr("The double-GO guard holds a second GO until a cue has begun (a quarter "
                                 "second at least). Tick this for a cue the next one is called right on top "
                                 "of: the GO after it always goes, from every GO."));
        f->addRow(QString(), m_cueFast);
        connect(m_cueFast, &QCheckBox::toggled, this, [this](bool on) {
            if (m_inspectorUpdating || m_pageCue == invalidId())
                return;
            m_st->setCuesFast({ m_pageCue }, on);
        });
        /* Board Q402: a Burst hazard this cue fires may fire again when
           its spotter lets go of Hazard hold mid-cue and presses again. */
        m_cueSpotterResume = new QCheckBox(tr("Spotter may resume"), inner);
        m_cueSpotterResume->setObjectName("stCueSpotterResume");
        m_cueSpotterResume->setToolTip(
            tr("Off (safe): a let-go of Hazard hold mid-cue keeps the hazard off until its next standby "
               "call. On: a fresh press fires it again, for several bursts in one cue."));
        f->addRow(QString(), m_cueSpotterResume);
        connect(m_cueSpotterResume, &QCheckBox::toggled, this, [this](bool on) {
            if (m_inspectorUpdating || m_pageCue == invalidId())
                return;
            m_st->setCuesSpotterResume({ m_pageCue }, on);
        });
        /* Board Q404 B: how long a Burst this cue fires may be up in its
           span before it is cut, the Hold down or not. */
        m_cueBurstLimit = new SecondsSpinBox(inner);
        m_cueBurstLimit->setObjectName("stCueBurstLimit");
        m_cueBurstLimit->setDecimals(1);
        m_cueBurstLimit->setRange(0.1, 600);
        m_cueBurstLimit->setSuffix(tr(" s"));
        m_cueBurstLimit->setToolTip(tr("A Burst this cue fires is cut once it has been out this long (with the cues "
                                       "it tracks into), held or not, until its next standby call."));
        f->addRow(tr("Burst limit"), m_cueBurstLimit);
        /* Hazard workflow H1: whom this cue needs -- every spotter on the
           lists of the hazards it fires -- said, not typed (Settings ▸
           Hazards gives each hazard its spotters). */
        m_cueSpotters = new QLabel(inner);
        m_cueSpotters->setObjectName("stCueSpotters");
        m_cueSpotters->setWordWrap(true);
        m_cueSpotters->setToolTip(tr("Every spotter on the lists of the hazards this cue fires must hold (arm) "
                                     "them. Given per hazard in Settings ▸ Hazards."));
        f->addRow(tr("Needs"), m_cueSpotters);
        connect(m_cueBurstLimit, &QDoubleSpinBox::editingFinished, this, [this]() {
            if (m_inspectorUpdating || m_pageCue == invalidId())
                return;
            m_st->setCuesBurstLimit({ m_pageCue }, uint(qRound(m_cueBurstLimit->value() * 1000)));
        });
        /* Crew calls (docs/design/CREW_CALLS.md): which stations this cue
           calls, and Calls… to give them their standby and GO words. */
        m_cueCallsRow = new FieldRow(inner);
        m_cueCallsRow->setObjectName("stCueCallsRow");
        {
            m_cueCalls = new QLabel(m_cueCallsRow);
            m_cueCalls->setObjectName("stCueCalls");
            m_cueCalls->setWordWrap(true);
            m_cueCalls->setTextFormat(Qt::PlainText);   // station names are the show's words, never markup
            m_cueCalls->setToolTip(tr("The crew stations this cue calls: their phones show the standby as it comes "
                                      "up and the GO when it fires. A call never holds GO."));
            QPushButton *edit = new QPushButton(tr("Calls…"), m_cueCallsRow);
            m_cueCallsEdit = edit;
            edit->setObjectName("stCueCallsEdit");
            edit->setToolTip(tr("Give crew stations (House, Fly rail, Spot 1…) a standby and a GO for this cue. Every "
                                "cue's calls are in one table: Window ▸ Crew Calls."));
            m_cueCallsRow->add(QString(), m_cueCalls);
            m_cueCallsRow->add(QString(), edit);
            connect(edit, &QPushButton::clicked, this, [this]() {
                if (m_pageCue == invalidId())
                    return;
                CrewCallsWindow::open(m_doc, this, m_pageCue);
            });
        }
        m_cueNoMib = new QCheckBox(tr("Don't move in black into this cue"), inner);
        m_cueNoMib->setObjectName("stCueNoMib");
        m_cueNoMib->setToolTip(tr("No head moves in black into this cue, whatever the list and show say. Use it "
                                  "when the move itself must be seen."));
        f->addRow(QString(), m_cueNoMib);
        /* Needs work (Q192): a mark for later, usually set from the stage
           while walking the show with the pad (hold Y). */
        m_cueNeedsWork = new QCheckBox(tr("Needs work"), m_cueNoteRow);
        m_cueNeedsWork->setObjectName("stCueNeedsWork");
        m_cueNeedsWork->setToolTip(tr("A mark for later; nothing plays differently. Say what is wrong in the "
                                      "cue's note."));
        {
            QHBoxLayout *h = new QHBoxLayout(m_cueNoteRow);
            h->setContentsMargins(0, 0, 0, 0);
            FieldLabel *name = new FieldLabel(tr("Cue note"), m_cueNoteRow);
            name->follow(m_cueNote);
            // Level with the note's first line, however many it opens to.
            for (QWidget *w : { static_cast<QWidget *>(name), static_cast<QWidget *>(m_cueNeedsWork) })
                w->setFixedHeight(m_cueNote->minimumSizeHint().height());
            h->addWidget(name, 0, Qt::AlignTop);
            h->addWidget(m_cueNote, 1, Qt::AlignTop);
            h->addWidget(m_cueNeedsWork, 0, Qt::AlignTop);
        }
        connect(m_cueNeedsWork, &QCheckBox::toggled, this, [this](bool on) {
            if (m_inspectorUpdating || m_pageCue == invalidId())
                return;
            m_st->setCuesNeedsWork({ m_pageCue }, on);
        });
        /* A focus-call cue (docs/design/FOCUS_REFINE_DESIGN.md section 7): GO arms the
           show's focus calls; the controller's Start begins them. Focus ▾ in
           the header makes it one; this line is there while it is. */
        m_cueFocusState = new QLabel(inner);
        m_cueFocusState->setObjectName("stCueFocusState");
        m_cueFocusState->setWordWrap(true);
        m_cueRowWanted.insert(m_cueFocusState, false);
        if (FocusCallCue *fcc = m_doc->programmer()->focusCallCue())
        {
            connect(fcc, &FocusCallCue::stateChanged, this, &ShowTreeView::refreshFocusCallState);
            connect(fcc, &FocusCallCue::refusalChanged, this, &ShowTreeView::refreshFocusCallState);
            connect(m_doc->programmer()->focusCalls(), &FocusCalls::changed, this, &ShowTreeView::refreshFocusCallState);
        }
        connect(m_cueNoMib, &QCheckBox::toggled, this, &ShowTreeView::slotCueNoMibToggled);
        // Cues at a timecode: when its list follows timecode, the cue goes on at this time.
        m_cueTcRow = new QWidget(inner);
        {
            QHBoxLayout *tl = new QHBoxLayout(m_cueTcRow);
            tl->setContentsMargins(0, 0, 0, 0);
            m_cueTc = new QLineEdit(m_cueTcRow);
            m_cueTc->setObjectName("stCueTimecode");
            m_cueTc->setPlaceholderText(tr("hh:mm:ss:ff -- none"));
            m_cueTc->setToolTip(tr("The incoming timecode at which this cue goes on, when its list is set to "
                                   "follow timecode (hh:mm:ss:ff). Empty: timecode leaves the cue alone; GO "
                                   "still plays it."));
            m_cueTcLearn = new QPushButton(tr("Learn"), m_cueTcRow);
            m_cueTcLearn->setObjectName("stCueTimecodeLearn");
            m_cueTcLearn->setToolTip(tr("Stamp the timecode coming in now onto this cue."));
            tl->addWidget(m_cueTc, 1);
            tl->addWidget(m_cueTcLearn);
        }
        f->addRow(tr("At timecode"), m_cueTcRow);
        // Rehearse a list: when its GO is due, from a kept run or typed here.
        m_cueCalledAt = new QLineEdit(inner);
        m_cueCalledAt->setObjectName("stCueCalledAt");
        m_cueCalledAt->setPlaceholderText(tr("m:ss.s -- not called"));
        m_cueCalledAt->setToolTip(tr("When Rehearse calls this cue's GO, from the list's first called GO "
                                     "(m:ss.s). Kept from a run in Rehearsal mode (Keep Timing on the Run "
                                     "tab) or typed. Empty: not called. Nothing fires from it."));
        f->addRow(tr("Called at"), m_cueCalledAt);
        connect(m_cueCalledAt, &QLineEdit::editingFinished, this, &ShowTreeView::slotCueCalledAtEdited);
        connect(m_cueTc, &QLineEdit::editingFinished, this, &ShowTreeView::slotCueTimecodeEdited);
        connect(m_cueTcLearn, &QPushButton::clicked, this, &ShowTreeView::slotCueTimecodeLearn);
        buildTimecodeRows();        // Q198: anchors, section starts (showtreetimecode.cpp)
        {
            // Includes (D8): this cue plays their output under its own,
            // in order -- the later wins.
            QWidget *inc = new QWidget(inner);
            QHBoxLayout *h = new QHBoxLayout(inc);
            h->setContentsMargins(0, 0, 0, 0);
            m_cueIncludes = new QListWidget(inc);
            m_cueIncludes->setObjectName("stCueIncludes");
            m_cueIncludes->setMaximumHeight(60);
            m_cueIncludes->setToolTip(tr("Cues this cue includes: their output, as if you stood in them, "
                                         "under this cue's own. The later in the list wins."));
            h->addWidget(m_cueIncludes, 1);
            QVBoxLayout *b = new QVBoxLayout();
            b->setSpacing(0);
            auto tiny = [inc, b](const QString &text, const QString &tip, const char *name) {
                QToolButton *t = new QToolButton(inc);
                t->setText(text);
                t->setToolTip(tip);
                t->setObjectName(QLatin1String(name));
                b->addWidget(t);
                return t;
            };
            m_includeAdd = tiny(tr("+"), tr("Include another cue of this list"), "stIncludeAdd");
            m_includeAdd->setPopupMode(QToolButton::InstantPopup);
            QMenu *addMenu = new QMenu(m_includeAdd);
            m_includeAdd->setMenu(addMenu);
            connect(addMenu, &QMenu::aboutToShow, this, [this, addMenu]() {
                addMenu->clear();
                includesMenu(addMenu, m_pageCue);
            });
            m_includeRemove = tiny(tr("−"), tr("Stop including the selected cue"), "stIncludeRemove");
            m_includeUp = tiny(tr("↑"), tr("Earlier: the cues after it win over it"), "stIncludeUp");
            m_includeDown = tiny(tr("↓"), tr("Later: it wins over the cues before it"), "stIncludeDown");
            b->addStretch(1);
            h->addLayout(b);
            inc->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
            f->addRow(tr("Includes"), inc);
            auto selected = [this]() {
                QListWidgetItem *it = m_cueIncludes->currentItem();
                return it == nullptr ? invalidId() : it->data(Qt::UserRole).toUInt();
            };
            connect(m_includeRemove, &QToolButton::clicked, this, [this, selected]() {
                if (selected() != invalidId())
                    m_st->removeInclude(m_pageCue, selected());
            });
            connect(m_includeUp, &QToolButton::clicked, this, [this, selected]() {
                const quint32 inc = selected();
                if (inc != invalidId())
                    m_st->moveInclude(m_pageCue, inc, m_cueIncludes->currentRow() - 1);
            });
            connect(m_includeDown, &QToolButton::clicked, this, [this, selected]() {
                const quint32 inc = selected();
                if (inc != invalidId())
                    m_st->moveInclude(m_pageCue, inc, m_cueIncludes->currentRow() + 1);
            });
            connect(m_cueIncludes, &QListWidget::currentRowChanged, this, &ShowTreeView::updateIncludeButtons);
        }
        // How both get there (0.7): straight unless a cue says otherwise.
        m_cueCurve = new QComboBox(inner);
        m_cueCurve->setObjectName("stCueCurve");
        m_cueCurve->setIconSize(QSize(20, 20));
        for (int shape = FadeShape::Linear; shape <= FadeShape::EaseOut; ++shape)
        {
            m_cueCurve->addItem(ItemIcons::fadeCurveIcon(shape), FadeShape::label(shape), shape);
            m_cueCurve->setItemData(shape, FadeShape::hint(shape), Qt::ToolTipRole);
        }
        m_cueCurve->setToolTip(tr("How this cue's fades get there, in and out. Smooth starts and ends gently, "
                                  "which suits moving lights and long crossfades. A look can have its own: its "
                                  "⋯ ▸ Fade In / Out ▸ Fade Curve."));
        connect(m_cueCurve, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
            if (!m_inspectorUpdating && m_pageCue != invalidId())
                m_st->setCuesFadeShape({ m_pageCue }, m_cueCurve->currentData().toInt());
        });
        // A hit's Hold shows here. A cue's is carried by m_cueHold (kept for
        // the commit and revert paths, never shown): the Edit tab's "Next cue" row below is
        // how a person sets it -- GO, or Auto-follow after N s (workflow
        // evaluation F9: the Hold box's "∞ - waits for GO" and "0" were read
        // as nothing).
        m_cueHold->setToolTip(tr("The least time the hit stays up once it is in, however short the press. "
                                 "A key held longer keeps it up until you let go. Then it fades out by itself. "
                                 "Hazards and machinery stop when you let go."));
        // 0.4: an override hit wins over the show, intensity too.
        m_hitOverride = new QCheckBox(tr("Override: wins over everything the show plays"), inner);
        m_hitOverride->setObjectName("stHitOverride");
        m_hitOverride->setToolTip(tr("This hit wins over everything the show plays on its channels, intensity "
                                     "too. Use it for a blackout or house lights."));
        connect(m_hitOverride, &QCheckBox::toggled, this, [this](bool on) {
            if (m_inspectorUpdating || m_pageCue == invalidId())
                return;
            m_st->setHitsOverride({ m_pageCue }, on);
        });
        {
            FieldRow *h = new FieldRow(inner);      // the time wraps under the choice when narrow
            h->setObjectName("stCueFollowRow");
            m_cueFollowRow = h;
            m_cueFollowMode = new QComboBox(m_cueFollowRow);
            m_cueFollowMode->setObjectName("stCueFollowMode");
            m_cueFollowMode->addItem(tr("GO"), 0);
            m_cueFollowMode->addItem(tr("Auto-follow after"), 1);
            m_cueFollowMode->setToolTip(tr("GO: the next cue waits for you. Auto-follow: the next cue plays by "
                                           "itself that long after this one has faded in (0: at once). "
                                           "Typed: hold 4, follow 4, follow go."));
            m_cueFollowSecs = seconds();
            m_cueFollowSecs->setObjectName("stCueFollowSecs");
            h->add(QString(), m_cueFollowMode);
            h->add(QString(), m_cueFollowSecs);
            // The row writes the carrier; the carrier's dirty flag and the
            // commit paths are the existing ones.
            connect(m_cueFollowMode, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
                if (m_inspectorUpdating || m_pageCue == invalidId())
                    return;
                const bool follow = m_cueFollowMode->currentData().toInt() == 1;
                m_cueFollowSecs->setEnabled(follow);
                m_cueHold->setValue(follow ? m_cueFollowSecs->value() : -1);
                commitPendingCueEdits();
            });
            connect(m_cueFollowSecs, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
                if (m_inspectorUpdating || m_pageCue == invalidId() || m_cueFollowMode->currentData().toInt() != 1)
                    return;
                m_cueHold->setValue(v);
            });
            connect(m_cueFollowSecs, &QDoubleSpinBox::editingFinished, this, [this]() { commitPendingCueEdits(); });
            m_cueFollowSecs->installEventFilter(this);
        }
        buildCueThenRow(inner);
        {
            // P6: a sub-cue goes on by Sub GO, or by itself after a wait.
            m_cueAdvanceRow = new QWidget(inner);
            QHBoxLayout *h = new QHBoxLayout(m_cueAdvanceRow);
            h->setContentsMargins(0, 0, 0, 0);
            m_cueAdvance = new QComboBox(m_cueAdvanceRow);
            m_cueAdvance->setObjectName("stSubCueAdvance");
            m_cueAdvance->addItem(tr("Sub GO (⌥⌘↩)"), 0);
            m_cueAdvance->addItem(tr("Auto-follow after"), 1);
            m_cueAdvance->setToolTip(tr("Sub GO: it waits for Sub GO. Auto-follow: it goes on by itself the wait "
                                        "after the sub-cue before it has faded in (the first: after the cue's "
                                        "own look, which GO plays by itself)."));
            m_cueWait = seconds();
            m_cueWait->setObjectName("stSubCueWait");
            h->addWidget(m_cueAdvance);
            h->addWidget(m_cueWait);
            h->addStretch(1);
            f->addRow(tr("Advance"), m_cueAdvanceRow);
            auto commit = [this]() {
                if (m_inspectorUpdating || m_pageCue == invalidId())
                    return;
                const bool follow = m_cueAdvance->currentData().toInt() == 1;
                m_cueWait->setEnabled(follow);
                m_st->setSubCueFollow(m_pageCue, follow, uint(qRound(m_cueWait->value() * 1000)));
            };
            connect(m_cueAdvance, QOverload<int>::of(&QComboBox::activated), this, commit);
            // Q60: typed, then Return, focus out or a click elsewhere.
            connect(m_cueWait, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
                if (!m_inspectorUpdating && m_pageCue != invalidId())
                    m_cueWaitDirty = true;
            });
            connect(m_cueWait, &QDoubleSpinBox::editingFinished, this, [this]() { commitPendingCueEdits(); });
            m_cueWait->installEventFilter(this);
            // A cue's sub-cues: which, and + Sub-cue.
            m_cueSubCues = new QLabel(inner);
            m_cueSubCues->setObjectName("stCueSubCues");
            m_cueSubCues->setWordWrap(true);
            m_cueSubCues->setTextFormat(Qt::RichText);
            connect(m_cueSubCues, &QLabel::linkActivated, this, [this](const QString &link) {
                if (link == QLatin1String("new"))
                    newSubCue();
                else if (link == QLatin1String("ownstep"))
                    makeCueOwnStep();
                else
                    selectNode(link.toUInt());
            });
            f->addRow(tr("Sub-cues"), m_cueSubCues);
            // 0.7: what Sub GO does at the last sub-cue.
            m_subEnd = new QComboBox(inner);
            m_subEnd->setObjectName("stSubCueEnd");
            m_subEnd->addItem(tr("Stop"), 0);
            m_subEnd->addItem(tr("Loop to S1"), 1);
            m_subEnd->setToolTip(tr("At the last sub-cue, Sub GO does nothing (Stop) or goes to the first "
                                    "sub-cue again (Loop to S1). GO still goes to the next cue."));
            f->addRow(tr("At the end"), m_subEnd);
            connect(m_subEnd, QOverload<int>::of(&QComboBox::activated), this, [this]() {
                if (m_inspectorUpdating || m_pageCue == invalidId())
                    return;
                m_st->setSubCueLoop(m_pageCue, m_subEnd->currentData().toInt() == 1);
            });
        }
        {
            // One row per layer (onto a row: added to that layer). A drop
            // anywhere else on the page is a new layer, and the page lights up.
            QWidget *box = new QWidget(inner);
            QVBoxLayout *v = new QVBoxLayout(box);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(4);
            // The tree beside the page has them already: one line, that opens.
            m_cueLayersFold = new LayersFold(QStringLiteral("page"), box);
            m_cueLayersFold->setObjectName("stCueLayersFold");
            m_cueLayersFold->setToolTip(tr("The layers are in the tree beside this page. Open the line for every "
                                           "one in the order they play, what each sets, and the cue a tracked "
                                           "one comes from."));
            v->addWidget(m_cueLayersFold, 0, Qt::AlignLeft);
            connect(m_cueLayersFold, &QToolButton::toggled, this, &ShowTreeView::showCueLayers);
            CueLayerList *rows = new CueLayerList(this, inner, box);
            rows->setObjectName("stCueLayers");
            rows->setToolTip(tr("Click a layer to open it, or drag it up or down: where two set the same thing on "
                                "the same light, the lower one wins. Drop groups or fixtures on a layer to add "
                                "them to it, a palette to set it there."));
            m_cueLayers = rows;
            v->addWidget(m_cueLayers);
            m_cueNoLayers = new QLabel(tr("No layers yet. Drag groups or fixtures here."), box);
            m_cueNoLayers->setObjectName("stCueNoLayers");
            m_cueNoLayers->setWordWrap(true);
            m_cueNoLayers->setToolTip(tr("Several groups dropped together make one layer on all of them; hold ⌥ "
                                         "for a layer each. A palette dropped on the cue is a cue look; a "
                                         "function plays as it is."));
            v->addWidget(m_cueNoLayers);
            // Level with its name on a tall page, not in the middle of the room.
            box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
            AppUtil::setThemedText(m_cueNoLayers);
            f->addRow(FieldLabel::heading(tr("Layers"), inner), box);
            inner->ruled << box;
            connect(m_cueLayers, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
                if (item->data(KindRole).toInt() == LayerNode)
                    selectNode(item->data(IdRole).toUInt(), m_pageCue);
                else
                    selectTracked(m_pageCue, item->data(TargetRole).toString());
            });
        }
        m_cueLooks = new QLabel(inner);
        m_cueLooks->setWordWrap(true);
        m_cueLooks->setObjectName("stCueLooks");
        m_cueLooks->setToolTip(tr("What the cue sets on every layer in it that doesn't set its own. Drop a palette "
                                  "here or on the cue in the tree to add one."));
        {
            QWidget *row = new QWidget(inner);
            row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            QHBoxLayout *h = new QHBoxLayout(row);
            h->setContentsMargins(0, 0, 0, 0);
            h->addWidget(m_cueLooks, 1);
            // A line's Spread / Grouping / Cross for the whole cue (D18:
            // they reach the layers aiming at a line).
            QToolButton *line = new QToolButton(row);
            line->setObjectName("stCueLineParams");
            line->setText(tr("Line ⋯"));
            line->setToolTip(tr("Spread, Grouping and Cross for the cue: they reach the layers whose "
                                "Position aims at a line, as one formation"));
            connect(line, &QToolButton::clicked, this, [this, line]() {
                if (m_pageCue == invalidId())
                    return;
                QMenu menu(this);
                lineParamMenu(&menu, m_pageCue, invalidId(), Target());
                menu.exec(line->mapToGlobal(QPoint(0, line->height())));
            });
            h->addWidget(line, 0, Qt::AlignTop);
            f->addRow(FieldLabel::heading(tr("Cue looks"), inner), row);
            inner->ruled << row;
        }
        // What tracks in, value by value: the details the tree keeps to a
        // count (⤳ 3) and a tooltip.
        m_cueTracked = new QLabel(inner);
        m_cueTracked->setObjectName("stCueTracked");
        m_cueTracked->setWordWrap(true);
        m_cueTracked->setTextFormat(Qt::RichText);
        m_cueTracked->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // wraps; never widens the page
        m_cueTracked->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_cueTracked->setToolTip(tr("What earlier cues set and this one doesn't: each layer, and the cue it comes "
                                    "from. Nothing: every layer on stage is set in this cue."));
        // (Those in a FieldRow are fitted by it.)
        for (QLabel *wrapped : { m_cueTracked, m_cueSubGo, m_cueLooks })
        {
            new WrapFitter(wrapped);
            QSizePolicy wide = wrapped->sizePolicy();
            if (wrapped != m_cueTracked)
                wide.setHorizontalPolicy(QSizePolicy::Expanding);
            wrapped->setSizePolicy(wide);
        }
        f->addRow(tr("Tracked in"), m_cueTracked);
        m_cueNext = new QLabel(inner);
        m_cueNext->setObjectName("stCueNext");
        m_cueNext->setWordWrap(true);
        m_cueNext->setToolTip(tr("What tracks from this cue into the next one GO plays. A Block cue starts from "
                                 "nothing; a cue-only cue passes on what it started from."));
        f->addRow(tr("Next cue receives"), m_cueNext);
        // The page's spare height goes under its rows, never between them.
        f->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));
        layOutCueAreas();
        registerCueTabs();
        for (QLineEdit *e : { m_cueNumber, m_cueName })
            connect(e, &QLineEdit::editingFinished, this, &ShowTreeView::slotCueEdited);
        connect(m_cueNote, &NoteEdit::editingFinished, this, &ShowTreeView::slotCueEdited);
        for (NoteEdit *note : { m_cueNote, m_listNote, m_sectionNote })
            connect(note, &NoteEdit::returnPressed, this, [this]() { m_tree->setFocus(Qt::OtherFocusReason); });
        // Text fields don't swallow a group dragged over them: the page takes it.
        for (QWidget *w : inner->findChildren<QWidget *>())
            if (w != m_cueLayers && w->acceptDrops() && w->parentWidget() != m_cueLayers)
                w->setAcceptDrops(false);
        // Q60: a time typed (or stepped) is applied on Return, on focus out
        // and before the page shows anything else (a click on another cue:
        // commitPendingCueEdits()); Esc in the field puts it back.
        for (QDoubleSpinBox *s : { m_cueFadeIn, m_cueFadeOut, m_cueHold })
        {
            connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
                if (!m_inspectorUpdating && m_pageCue != invalidId())
                    m_cueTimesDirty = true;
            });
            connect(s, &QDoubleSpinBox::editingFinished, this, [this]() { commitPendingCueEdits(); });
            s->installEventFilter(this);
        }
        connect(m_cueMode, QOverload<int>::of(&QComboBox::activated), this, &ShowTreeView::slotCueEdited);
    }
    m_pages->addWidget(m_cuePage);
    m_several = new SeveralCuesPage(m_doc, m_commander, m_pages);
    connect(m_several, &SeveralCuesPage::commandPicked, this, &ShowTreeView::runForCues);
    m_pages->addWidget(m_several);

    // A layer: one row per attribute
    DropPage *layerPage = new DropPage(this, m_pages);
    layerPage->setHint(m_hint);
    m_layerPage = layerPage;
    m_layerPage->setObjectName("stLayerPage");
    {
        QVBoxLayout *v = new QVBoxLayout(m_layerPage);
        // The title first (the page's first label), laid out under the bar.
        m_layerTitle = new QLabel(m_layerPage);
        v->addWidget(makePageRig(m_layerPage, QStringLiteral("stLayer")));
        m_layerTitle->setObjectName("stLayerTitle");
        /* "This cue": what the layer does in this cue, right under Play /
           Solo but a strip of its own -- they preview, this programs. */
        m_layerThisCue = new AttributeSections::BandStrip(m_layerPage);
        m_layerThisCue->setObjectName("stLayerThisCue");
        {
            QHBoxLayout *h = new QHBoxLayout(m_layerThisCue);
            h->setContentsMargins(6, 3, 6, 3);
            h->setSpacing(10);
            QLabel *what = new QLabel(tr("This cue:"), m_layerThisCue);
            what->setObjectName("stLayerThisCueLabel");
            QFont bold = what->font();
            bold.setBold(true);
            what->setFont(bold);
            h->addWidget(what);
            m_layerRelease = new QCheckBox(tr("Release"), m_layerThisCue);
            h->addWidget(m_layerRelease);
            h->addStretch(1);
        }
        v->addWidget(m_layerThisCue);
        QFont bold = m_layerTitle->font();
        bold.setBold(true);
        m_layerTitle->setFont(bold);
        m_layerTitle->setWordWrap(true);
        v->addWidget(m_layerTitle);
        // What a board's encoders turn here, and what waits for its Record.
        v->addWidget(makeBoardEditBar(m_layerPage));
        // What it holds: each group a link (to it in the Library), with ✕ to
        // take it out of the layer (never its last).
        m_layerMoves = new QLabel(m_layerPage);
        m_layerMoves->setObjectName("stLayerMoves");
        m_layerMoves->setWordWrap(true);
        m_layerMoves->setTextFormat(Qt::RichText);
        connect(m_layerMoves, &QLabel::linkActivated, this, &ShowTreeView::goToMove);
        m_layerContents = new QLabel(m_layerPage);
        m_layerContents->setObjectName("stLayerContents");
        m_layerContents->setWordWrap(true);
        m_layerContents->setTextFormat(Qt::RichText);
        connect(m_layerContents, &QLabel::linkActivated, this, [this](const QString &link) {
            const QStringList parts = link.split(QLatin1Char(':'));
            if (parts.count() != 3)
                return;
            quint32 id = parts.at(2).toUInt();
            if (parts.at(0) == QLatin1String("rm"))
            {
                const quint32 cueId = currentCueId(), layerId = currentId();
                if (currentKind() != LayerNode)
                    return;
                if (parts.at(1) == QLatin1String("g"))
                    m_st->removeGroupFromLayer(cueId, layerId, id);
                else if (parts.at(1) == QLatin1String("f"))
                    m_st->removeFixtureFromLayer(cueId, layerId, id);
                else if (parts.at(1) == QLatin1String("s"))
                {
                    const Layer *l = m_st->cue(cueId) == nullptr ? nullptr : m_st->cue(cueId)->layer(layerId);
                    if (l != nullptr)
                    {
                        Target t = l->target;
                        t.sets.removeAll(id);
                        m_st->setLayerTarget(cueId, layerId, t, tr("Remove %1 from layer").arg(m_st->groupSet(id) != nullptr ? m_st->groupSet(id)->name
                                                                                              : tr("a set")));
                    }
                }
                return;
            }
            // Show it in the Library (All).
            openLibrary();
            int kind = parts.at(1) == QLatin1String("g") ? LibGroup
                       : parts.at(1) == QLatin1String("s") ? LibSet : LibFixture;
            if (kind == LibSet)
                if (const GroupSet *gs = m_st->groupSet(id); gs != nullptr && gs->stage != 0)
                {
                    kind = LibStage;
                    id = gs->stage;
                }
            for (QTreeWidgetItemIterator it(m_library); *it; ++it)
            {
                if ((*it)->data(0, KindRole).toInt() != kind || (*it)->data(0, IdRole).toUInt() != id)
                    continue;
                QTreeWidgetItem *top = *it;
                while (top->parent() != nullptr)
                    top = top->parent();
                if (top->data(0, IdRole).toUInt() != 2)
                    continue;                           // All's, not Recent's
                for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                    p->setExpanded(true);
                m_library->clearSelection();
                m_library->setCurrentItem(*it);
                (*it)->setSelected(true);
                m_library->scrollToItem(*it);
                break;
            }
        });
        v->addWidget(m_layerContents);
        v->addWidget(m_layerMoves);
        m_layerReuse = new QLabel(m_layerPage);
        m_layerReuse->setObjectName("stLayerReuse");
        m_layerReuse->setWordWrap(true);
        m_layerReuse->setTextFormat(Qt::RichText);
        m_layerReuse->setToolTip(tr("Make Reusable… gives the layer a name to use in several cues and lists, every "
                                    "use live-linked: an edit to one is an edit to all."));
        connect(m_layerReuse, &QLabel::linkActivated, this, &ShowTreeView::reuseLinkActivated);
        v->addWidget(m_layerReuse);
        m_layerRelease->setObjectName("stLayerRelease");
        connect(m_layerRelease, &QCheckBox::toggled, this, &ShowTreeView::slotLayerReleaseToggled);
        // Several layers: a click releases them all -- unless all already
        // are, then it carries them all (a part-ticked box goes to ticked).
        connect(m_layerRelease, &QCheckBox::clicked, this, [this]() {
            if (m_inspectorUpdating || m_multi.count() < 2)
                return;
            bool all = true;
            for (const QPair<quint32, quint32> &ref : m_multi)
                if (const Cue *c = m_st->cue(ref.first))
                    if (const Layer *l = c->layer(ref.second))
                        all &= l->release;
            setReleaseOnSelected(!all);
        });
        m_layerRelease->setToolTip(tr("Release after this cue: the layer lets go and falls back to the base "
                                      "cue, else to dark. Use it for a look that should not carry on."));
        QScrollArea *scroll = new QScrollArea(m_layerPage);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        m_rowsHost = new QWidget(scroll);
        m_rows = new QGridLayout(m_rowsHost);
        m_rows->setColumnStretch(1, 1);
        m_bands = new AttributeSections::Bands(m_rowsHost, m_rows);
        scroll->setWidget(m_rowsHost);
        v->addWidget(scroll, 1);
    }
    m_pages->addWidget(m_layerPage);
    m_pages->addWidget(makeMovePage(m_pages));
    setupBoardEdit();
    vsplit->insertWidget(0, m_pages);
    vsplit->setStretchFactor(0, 3);
    vsplit->setStretchFactor(1, 2);

    // Left: the Library
    m_libraryPane = new QWidget(split);
    QWidget *lib = setupLibraryFold(m_libraryPane);
    {
        QVBoxLayout *v = new QVBoxLayout(lib);
        v->setContentsMargins(0, 0, 0, 0);
        m_filter = new QLineEdit(lib);
        m_filter->setObjectName("stLibraryFilter");
        m_filter->setPlaceholderText(tr("Filter the Library"));
        m_filter->setClearButtonEnabled(true);
        connect(m_filter, &QLineEdit::textChanged, this, &ShowTreeView::slotFilterChanged);
        // R2: + Palette, by type, in the folder selected below.
        m_newPalette = new QToolButton(lib);
        m_newPalette->setObjectName("stNewPalette");
        m_newPalette->setText(tr("+ Palette"));
        m_newPalette->setToolTip(tr("A new palette, by type, in the folder selected in the Library; it opens in "
                                    "the Look Editor. Effect design, .qxfx and Bundles are in Build (the Everything "
                                    "view)."));
        m_newPalette->setPopupMode(QToolButton::InstantPopup);
        {
            QMenu *m = new QMenu(m_newPalette);
            connect(m, &QMenu::aboutToShow, this, [this, m]() {
                m->clear();
                fillNewPaletteMenu(m, libraryPaletteFolder());
            });
            m_newPalette->setMenu(m);
        }
        m_library = new LibraryWidget(lib);
        static_cast<LibraryWidget *>(m_library)->setOfRow =
            [this](const QTreeWidgetItem *item) { return setOfRow(item); };
        m_library->setObjectName("stLibrary");
        TreeSearchRow *top = new TreeSearchRow(m_filter, new TreeFoldButtons(m_library, lib), m_newPalette, lib);
        top->setFirst(m_libraryFoldButton);
        v->addWidget(top);
        m_library->setHeaderHidden(true);
        m_library->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_library, &QTreeWidget::customContextMenuRequested, this, &ShowTreeView::slotLibraryContextMenu);
        // Return / double-click: what is selected acts on the tree's
        // selection, as a drop on it would -- no dragging across.
        static_cast<LibraryWidget *>(m_library)->onReturn = [this](bool alt) { applyLibrarySelection(alt); };
        static_cast<LibraryWidget *>(m_library)->onRename = [this]() { startLibraryRename(); };
        static_cast<LibraryWidget *>(m_library)->onDelete = [this]() { deleteLibrarySelection(); };
        {
            // Esc: back out first, then the Library's selection goes.
            EditKeys::Verbs keys;
            // Any row's: hasSelection below is only for what copies and duplicates.
            // Then, opened only for a jump to it, it folds again.
            keys.backOut = [this]() {
                if (backOutOneLevel())
                    return true;
                if (m_library->selectedItems().isEmpty())
                    return endLibraryPeek();
                m_library->clearSelection();
                return true;
            };
            // Q215: a reusable cue copies, pastes and duplicates in the library;
            // a palette duplicates too (⌘D), as in Build.
            keys.copy = [this]() { copyLibraryReusable(); };
            keys.paste = [this]() { pasteReusableCue(); };
            keys.duplicate = [this]() {
                if (!duplicateLibraryPalettes())
                    duplicateLibraryReusable();
            };
            keys.hasSelection = [this]() {
                QTreeWidgetItem *it = m_library->currentItem();
                if (it == nullptr || !it->isSelected())
                    return false;
                const int kind = it->data(0, KindRole).toInt();
                return (kind == LibReusable && m_st->reusableCue(it->data(0, IdRole).toUInt()) != nullptr)
                       || (kind == LibPalette && m_doc->palette(it->data(0, IdRole).toUInt()) != nullptr);
            };
            EditKeys::install(m_library, keys);
        }
        static_cast<LibraryWidget *>(m_library)->onPaletteDrop = [this](const QList<quint32> &ids, const QString &f) {
            return dropPalettesOnFolder(ids, f);
        };
        connect(m_library, &QTreeWidget::itemChanged, this, &ShowTreeView::slotLibraryItemRenamed);
        connect(m_library->itemDelegate(), &QAbstractItemDelegate::closeEditor, this, [this]() {
            if (!m_libRenaming)
                return;
            m_libRenaming = false;
            m_libRenameItem = nullptr;
            m_libraryTimer->start();        // coalesced with any other reload due
        });
        connect(m_library, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
            const int kind = item->data(0, KindRole).toInt();
            if (kind == LibSection || kind == LibFolder || kind == LibPaletteFolder)
                return;
            applyLibrarySelection(QApplication::keyboardModifiers() & Qt::AltModifier);
        });
        connect(m_library, &QTreeWidget::itemSelectionChanged, this, [this]() {
            if (m_library->hasFocus() || m_filter->hasFocus())
            {
                if (m_libraryHost != nullptr && m_libraryHost->showHint)
                    m_libraryHost->showHint(libraryReturnHint());
                else
                    m_hint->setText(libraryReturnHint());
            }
        });
        // The filter: Return takes the first match there is (or what is
        // selected) and adds it; ↓ goes into the list.
        m_filter->installEventFilter(this);
        v->addWidget(new KeyboardFrame(m_library, lib), 1);
        m_library->installEventFilter(this);            // a letter goes in the command line
        if (m_keys != nullptr)
            m_keys->takeLettersOf(m_library);
        /* UX-36: never so narrow its headings are cut ("Ungrou.", "For..")
           and a Blocking reads "…": the longest heading two levels in, with
           its arrows and an icon, fits. */
        int headings = 0;
        for (const QString &h : { tr("Ungrouped"), tr("Reusables"), tr("Formation"), tr("Functions"), tr("Blocking") })
            headings = qMax(headings, m_library->fontMetrics().horizontalAdvance(h));
        m_libraryMinimum = (headings + 3 * m_library->indentation() + m_library->iconSize().width() + 24);
    }
    split->insertWidget(0, m_libraryPane);
    split->insertWidget(1, m_treePane);
    split->insertWidget(2, vsplit);
    // The same shares as the default sizes below: a resize keeps them.
    split->setStretchFactor(0, kDefaultLibraryShare);
    split->setStretchFactor(1, kDefaultTreeShare);
    split->setStretchFactor(2, kDefaultPageShare);
    setupNotes(vsplit);     // Q212: notes under the page (showtreenotemarks.cpp)
    // S: at Student level, the stage under the page.
    m_pageSplit = vsplit;
    if (ShowLevel *lv = ShowLevel::instance())
        connect(lv, &ShowLevel::changed, this, &ShowTreeView::syncStagePane);
    syncStagePane();
    {
        QSettings settings;
        const QVariant state = settings.value(SETTINGS_SPLITTER);
        /* Only a Library | Tree | page split, with the page showing. One
           saved while the Workbench was docked here is four panes, the
           hidden page's at 0 -- restored, the page came back at no width.
           Such a state is dropped and the default split used. */
        QList<int> kept;
        if (state.isValid() && splitterStateUsable(state.toByteArray(), 3, 2, kept))
        {
            split->restoreState(state.toByteArray());
            adoptShutLibrary(kept);
        }
        else
        {
            if (state.isValid())
                settings.remove(SETTINGS_SPLITTER);
            /* Fresh settings: the Library and the tree get what they need
               to read -- a cue's number and its name -- and the page the
               rest. By the stretch factors alone the tree had ~185 px at
               1280 wide, every cue read "0.0.2 …" and no name showed
               (wfaudit W1-28). Set when the splitter first has a real
               width (eventFilter): before it, a split of a few pixels is
               clamped to the panes' minimums and kept so. */
            m_pendingSplit = { kDefaultLibraryShare, kDefaultTreeShare, kDefaultPageShare };
        }
        showLibraryFold();
        // Saved with the Library the other way from how it is now: fitted to it.
        if (m_pendingSplit.isEmpty()
            && (isLibraryFolded() ? kept.at(0) != m_libraryPane->maximumWidth() : kept.at(0) < m_libraryMinimum))
            m_pendingSplit = kept;
        if (!m_pendingSplit.isEmpty())
            split->installEventFilter(this);
        connect(split, &QSplitter::splitterMoved, this, [this, split]() {
            // Docked, the panes are not the page's: closeWorkbench() puts the
            // split back as it was, and that is what is kept. Nor while
            // Build has the Library.
            if (isWorkbenchDocked() || m_libraryHost != nullptr)
                return;
            QSettings s;
            s.setValue(SETTINGS_SPLITTER, split->saveState());
        });
        const QVariant editorState = settings.value(SETTINGS_EDITOR_SPLITTER);
        if (editorState.isValid())
            vsplit->restoreState(editorState.toByteArray());
        connect(vsplit, &QSplitter::splitterMoved, this, [vsplit]() {
            QSettings s;
            s.setValue(SETTINGS_EDITOR_SPLITTER, vsplit->saveState());
        });
        m_paletteByType = settings.value(QStringLiteral("showtree/libraryPalettesByType"), true).toBool();
        for (const QString &entry : settings.value(SETTINGS_PINNED).toStringList())
        {
            const QStringList parts = entry.split(QLatin1Char(':'));
            if (parts.count() == 2)
                m_pinned << qMakePair(parts.at(0).toInt(), parts.at(1).toUInt());
        }
    }

    // Keys: undo/redo and delete, for this view only.
    QShortcut *replay = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_R), this);
    replay->setObjectName(QStringLiteral("stReplayKey"));
    replay->setContext(Qt::WidgetWithChildrenShortcut);
    connect(replay, &QShortcut::activated, this, &ShowTreeView::pageReplayClicked);
    // A board's: the same as the button.
    connect(m_st, &ShowTreeController::replayAsked, this, &ShowTreeView::boardReplay);
    QShortcut *undo = new QShortcut(QKeySequence::Undo, this);
    undo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(undo, &QShortcut::activated, this, [this]() { undoByKey(true); });
    QShortcut *redo = new QShortcut(QKeySequence::Redo, this);
    redo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(redo, &QShortcut::activated, this, [this]() { undoByKey(false); });
    for (const QKeySequence &key : { QKeySequence(Qt::Key_Delete), QKeySequence(Qt::Key_Backspace) })
    {
        QShortcut *sc = new QShortcut(key, m_tree);
        sc->setContext(Qt::WidgetShortcut);
        sc->setAutoRepeat(false);           // held down: once, never cue after cue
        connect(sc, &QShortcut::activated, this, &ShowTreeView::slotDelete);
    }

    // Whatever resolves were kept are of the tree as it was: first to go.
    connect(m_st, &ShowTreeController::changed, this, [this]() {
        m_buildResolved.clear();
        m_mergeTried = MergeTried();
    });
    connect(m_st, &ShowTreeController::changed, this, &ShowTreeView::slotTreeChanged);
    connect(m_st, &ShowTreeController::edited, this, &ShowTreeView::noteEdit);
    connect(m_st, &ShowTreeController::changed, this, &ShowTreeView::noteReached);
    m_reachedFrom = m_st->productions();
    connect(m_st, &ShowTreeController::sectionNumberClash, this, [this](const QStringList &keys) {
        m_hint->setText(tr("Two songs now share the number %1: one song's section is hidden until you renumber "
                           "it (nothing is lost). Renumber one song's cues to tell them apart.")
                        .arg(keys.join(QStringLiteral(", "))));
    });
    // Q38: the badges and "Use show's (On)" follow the show's move in black.
    if (ProgrammerController *pc = m_doc->programmer())
        connect(pc, &ProgrammerController::autoMoveInBlackChanged, this, [this]() {
            buildTree();
            updateInspector();
        });
    // "none in <venue>" on a role's layer follows the room (VENUE_ROLES_DATUM.md 3.4).
    if (ProgrammerController *pc = m_doc->programmer())
        if (VenueCorrections *vc = pc->venueCorrections())
        {
            connect(vc, &VenueCorrections::activeVenueChanged, this, [this]() { buildTree(); });
            connect(vc, &VenueCorrections::houseRigChanged, this, [this]() { buildTree(); });
        }
    connect(m_st, &ShowTreeController::previewChanged, this, &ShowTreeView::slotPreviewChanged);
    connect(m_st, &ShowTreeController::tryChanged, this, &ShowTreeView::slotPreviewChanged);
    connect(m_st, &ShowTreeController::tryChanged, this, &ShowTreeView::sayTryEnded);
    // A Fire Hit press took the next hit: its button's outline moves to the one after.
    connect(m_st, &ShowTreeController::hitTurnChanged, this, &ShowTreeView::updateHitButtons);
    // A key given Fire Hit, or one that lost it: whether a button is outlined.
    if (m_doc->controlMap() != nullptr)
        connect(m_doc->controlMap(), &ControlMap::bindingsChanged, this, &ShowTreeView::updateHitButtons);
    connect(m_doc->showControl(), &ShowControl::wentToStart, this, &ShowTreeView::listWentToStart);
    connect(m_doc, &Doc::modeChanged, this, &ShowTreeView::updatePageRig);
    // Settings ▸ Editing ▸ A cue you pick in Design plays: where a pick plays to start
    // with ("auto" follows the run from the live timer).
    if (previewWhereSetting() != QLatin1String("auto"))
        m_screensOnly = previewWhereSetting() == QLatin1String("screens");
    connect(m_doc, &Doc::rehearsalModeChanged, this, &ShowTreeView::updatePageRig);
    if (m_doc->inputOutputMap() != nullptr)
        connect(m_doc->inputOutputMap(), &InputOutputMap::outputInhibitedChanged,
                this, &ShowTreeView::slotPreviewChanged);
    // GO (from anywhere) plays what the page shows: a time typed or stepped
    // in the cue's fields and not yet left is committed (and baked) before
    // the run starts, not on the next visit to the cue.
    connect(m_st, &ShowTreeController::stageTakenForRun, this, [this](QStringList *) {
        commitPendingCueEdits();
    });
    // The Library follows the show's groups and palettes -- once per burst
    // (a show loading adds them one by one).
    m_libraryTimer = new QTimer(this);
    m_libraryTimer->setSingleShot(true);
    m_libraryTimer->setInterval(0);
    connect(m_libraryTimer, &QTimer::timeout, this, &ShowTreeView::reloadLibrary);
    // One connect() per signal: a braced list of &Doc::signal connects
    // nothing on Windows (it holds the DLL import thunks' addresses).
    const auto kickTimer = QOverload<>::of(&QTimer::start);
    connect(m_doc, &Doc::fixtureGroupAdded, m_libraryTimer, kickTimer);
    connect(m_doc, &Doc::fixtureGroupRemoved, m_libraryTimer, kickTimer);
    connect(m_doc, &Doc::fixtureGroupChanged, m_libraryTimer, kickTimer);
    // Said on every step of a drag in the Studio: once it has settled.
    QTimer *stageTimer = new QTimer(this);
    stageTimer->setSingleShot(true);
    stageTimer->setInterval(300);
    connect(m_doc, &Doc::stageGroupsChanged, stageTimer, kickTimer);
    connect(stageTimer, &QTimer::timeout, m_libraryTimer, kickTimer);
    connect(m_doc, &Doc::paletteAdded, m_libraryTimer, kickTimer);
    connect(m_doc, &Doc::paletteRemoved, m_libraryTimer, kickTimer);
    /* The palette being edited is gone -- its making undone, deleted
       elsewhere, another show: nothing to edit. Its page stayed open under
       every cue, with the old values on it. Once the step is over: an undo
       may put the same one back. */
    connect(m_doc, &Doc::paletteRemoved, this, [this](quint32 id) {
        if (id != m_lookEditor->paletteId())
            return;
        QTimer::singleShot(0, this, [this, id]() {
            if (m_lookEditor->paletteId() == id && m_doc->palette(id) == nullptr)
                closePalettePage();
        });
    });
    if (m_doc->monitorProperties() != nullptr)
        connect(m_doc->monitorProperties(), &MonitorProperties::blockingSetsChanged, m_libraryTimer, kickTimer);
    /* Targets come from the Lighting Studio (MonitorProperties): one signal for
       add, remove, rename and kind. The Studio also fires it while a target is
       dragged, so rebuild only when the Targets list itself changed. */
    if (m_doc->monitorProperties() != nullptr)
    {
        m_targetSig = targetSignature();
        connect(m_doc->monitorProperties(), &MonitorProperties::stageTargetsChanged, this, [this]() {
            const QString sig = targetSignature();
            if (sig == m_targetSig)
                return;
            m_targetSig = sig;
            m_libraryTimer->start();
        });
        /* Where a cue moves a target is in its row: written again once the
           change (a drag sends many) has settled, and only when a row says
           something else. */
        QTimer *moveTimer = new QTimer(this);
        moveTimer->setSingleShot(true);
        moveTimer->setInterval(150);
        connect(moveTimer, &QTimer::timeout, this, [this]() {
            const QString sig = movesSignature();
            if (sig != m_movesSig)
                buildTree();
            refreshShadowMarks();       // they go by where people stand
        });
        connect(m_doc->monitorProperties(), &MonitorProperties::stageTargetsChanged, moveTimer,
                [moveTimer]() { moveTimer->start(); });
    }
    /* A fixture's look or output rules changed (or one came or went): the
       Library's fixture and group icons, and the layers' -- the same icon as
       in every other list. Once per burst. */
    QTimer *fixtureTimer = new QTimer(this);
    fixtureTimer->setSingleShot(true);
    fixtureTimer->setInterval(0);
    connect(fixtureTimer, &QTimer::timeout, this, [this]() {
        buildTree();
        reloadLibrary();
    });
    connect(m_doc, &Doc::fixtureAdded, fixtureTimer, kickTimer);
    connect(m_doc, &Doc::fixtureRemoved, fixtureTimer, kickTimer);
    connect(m_doc, &Doc::fixtureChanged, fixtureTimer, kickTimer);
    connect(m_doc, &Doc::loaded, this, &ShowTreeView::reload);
    if (m_doc->outputRuleKeeper() != nullptr)
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::hazardsChanged, this, &ShowTreeView::refreshHazardBadges);
    // Another show: a setting moving in the last one is not this one's.
    connect(m_doc, &Doc::cleared, this, [this]() {
        m_holdEffectRows = false;
        m_heldTreeChange = false;
        m_effectEverywhere.clear();
        setNeedsWorkOnly(false);        // its cues are gone; the next show opens whole
        forgetCommandAnswer();
    });
    // Auto fixtures shown as their closest look, or not: the Library's and
    // the layers' icons.
    connect(m_doc, &Doc::stageLooksChanged, this, &ShowTreeView::reload);
    connect(m_doc, &Doc::loaded, this, [this]() {
        m_bridgeDismissed = false;
        updateBridgeBanner();
    });
    // A chaser made or deleted elsewhere (Build, Functions): the header's
    // Upgrade This Show… follows it (Q90), not only the next tree change.
    // (Not while a show loads: Doc::loaded does it once at the end.)
    auto chasersChanged = [this]() {
        if (m_doc->loadStatus() != Doc::Loading)
            updateBridgeBanner();
    };
    connect(m_doc, &Doc::functionAdded, this, chasersChanged);
    connect(m_doc, &Doc::functionRemoved, this, chasersChanged);
    /* An EFX or RGB Matrix made in Build (+ New ▾, the Workbench's
       + Effect ▾), deleted or renamed: the Library's "Functions" at once,
       not on the next visit ("creating an effect in Build doesn't update
       the list in the Show Tree"). Once per burst; a load does it at the
       end. */
    auto functionsChanged = [this]() {
        if (m_doc->loadStatus() != Doc::Loading)
            m_libraryTimer->start();
    };
    connect(m_doc, &Doc::functionAdded, this, functionsChanged);
    connect(m_doc, &Doc::functionRemoved, this, functionsChanged);
    connect(m_doc, &Doc::functionNameChanged, this, functionsChanged);
    // Palettes made, renamed, filed, deleted (here, typed or in the
    // Programming tab) and the shared undo: the Library and the buttons.
    m_gestureTimer = new QTimer(this);
    m_gestureTimer->setSingleShot(true);
    m_gestureTimer->setInterval(250);
    connect(m_gestureTimer, &QTimer::timeout, this, [this]() {
        if (!m_inspectorUpdating && !m_holdEffectRows)
            updateInspector();
    });
    connect(m_doc->paletteOps(), &PaletteOps::changed, this, [this]() {
        /* A board's fader on an effect's setting comes many times a second:
           the rows here follow it where they are. Rebuilt each time, the
           page blinked, and lost its focus and any open list. */
        const QList<quint32> moved = m_doc->paletteOps()->gestureParams();
        if (!moved.isEmpty())
        {
            updateButtons();
            if (m_inspectorUpdating || m_holdEffectRows || refreshEffectRows(moved))
                return;
            if (m_pages->currentWidget() == m_layerPage)
                updateInspector();
            else
                m_gestureTimer->start();    // once, when it rests
            return;
        }
        m_libraryTimer->start();
        updateButtons();
        // A palette back (or gone): the rows name it.
        if (!m_inspectorUpdating && !m_holdEffectRows)
            updateInspector();
        if (editedPalette() != QLCPalette::invalidId())
            updateUsedBy(editedPalette());
    });

    /* Workspace levels (WORKSPACE_LEVELS.md §2): what Student greys here.
       Nothing a lesson of course Levels 0-2 uses (courseshow_test). */
    {
        ShowLevel *lv = ShowLevel::instance();
        connect(lv, &ShowLevel::changed, this, &ShowTreeView::updateBridgeBanner);
        // Advanced shows raw values beside palette names: read the page again.
        connect(lv, &ShowLevel::changed, this, [this]() {
            if (!m_reloading)
                updateInspector();
        });
        lv->bind(findChild<QWidget *>(QStringLiteral("stOpenWorkbench")), QStringLiteral("showtree.workbench"));
        for (QWidget *w : { static_cast<QWidget *>(m_listMib), static_cast<QWidget *>(m_cueNoMib),
                            static_cast<QWidget *>(m_moveInBlack) })
            lv->bind(w, QStringLiteral("showtree.mib"));
        lv->bind(m_cueMix, QStringLiteral("showtree.cue.mix"));
        lv->bind(m_cueColour, QStringLiteral("showtree.cue.textcolour"));
        for (QWidget *w : { static_cast<QWidget *>(m_cueTcRow), static_cast<QWidget *>(m_listFollowTc),
                            static_cast<QWidget *>(m_prodTimecode), static_cast<QWidget *>(m_listTcClock),
                            m_cueTlRow, static_cast<QWidget *>(m_cueCalledAt) })
            lv->bind(w, QStringLiteral("showtree.timecode"));
        for (QWidget *w : { static_cast<QWidget *>(m_listConvert), static_cast<QWidget *>(m_listDetach) })
            lv->bind(w, QStringLiteral("showtree.reuse"));
        // Redesign B: the cue page's Student form.
        connect(lv, &ShowLevel::changed, this, &ShowTreeView::applyStudentCuePage);
        applyStudentCuePage();
    }

    /* Blocking switched on or off for the show (Tabs & Features): the cue
       page's row, the tree's badges and the Library's folder follow. */
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this,
            [this, was = ShowFeatures::isOn(ShowFeatures::Blocking)]() mutable {
        if (was == ShowFeatures::isOn(ShowFeatures::Blocking))
            return;
        was = !was;
        m_libraryTimer->start();
        reload();
    });

    setupCommandClicks();
    setupTerminal();
    setupPickedLights();
    mirrorFormTips(m_listForm);
    mirrorFormTips(m_cueForm);
    reload();
}

ShowTreeView::~ShowTreeView()
{
    /* Nothing outside may call back into a half-gone view. A child going
       down can still change the show -- an effect designer in the Workbench
       docked here drops its hidden preview scene as it goes -- and
       Doc::functionRemoved then reached updateBridgeBanner with the
       banner's widgets already freed (a crash, found by
       EffectDesigner_Test::theLibrarysEffectDoorsOpenTheDesigner). */
    if (m_doc != nullptr)
        m_doc->disconnect(this);
    if (!m_st.isNull())
        m_st->disconnect(this);
    // The Library goes back from Build before it is gone with this view.
    returnLibrary();
    // A docked Workbench goes back to Build (or with the tree's own).
    destroyWorkbenchDock();
    // A field with the focus (a cue's name, just made) loses it as the
    // widgets go: its editingFinished must not reach a half-gone view.
    for (QObject *child : findChildren<QObject *>())
        disconnect(child, nullptr, this, nullptr);
    if (m_doc->changeJournal() != nullptr)
        m_doc->changeJournal()->setSubjectHint(nullptr);
    if (s_instance == this)
        s_instance = nullptr;
    delete m_operations;
    delete m_completer;                 // they ask the commander
    delete m_clicks;
    delete m_commander;
}

/****************************************************************************
 * D13: what the tree made is changed in the tree
 ****************************************************************************/

ShowTreeView *ShowTreeView::instance()
{
    return s_instance;
}

bool ShowTreeView::reveal(quint32 functionId)
{
    quint32 listId = invalidId(), cueId = invalidId(), layerId = invalidId();
    // An original Import in place kept: the cue that stands for it.
    if (!m_st->generatedNode(functionId, &listId, &cueId, &layerId)
        && (listId = m_st->originalFor(functionId, &cueId)) == invalidId())
        return false;
    const bool ok = layerId != invalidId() ? selectNode(layerId, cueId)
                    : cueId != invalidId() ? selectNode(cueId) : selectNode(listId);
    bringForward();
    return ok;
}

void ShowTreeView::bringForward()
{
    // Forward: its tab, and the window it is in.
    for (QWidget *w = parentWidget(); w != nullptr; w = w->parentWidget())
        if (QTabWidget *tabs = qobject_cast<QTabWidget *>(w))
        {
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->widget(i) == this || tabs->widget(i)->isAncestorOf(this))
                    tabs->setCurrentIndex(i);
            break;
        }
    if (window() != nullptr && window()->isVisible())
    {
        window()->raise();
        window()->activateWindow();
    }
    m_tree->setFocus(Qt::OtherFocusReason);
}

quint32 ShowTreeView::detachGenerated(Doc *doc, quint32 sceneId)
{
    ShowTreeController *st = doc->showTree();
    if (qobject_cast<Scene *>(doc->function(sceneId)) == nullptr)
        return Function::invalidId();
    quint32 listId = invalidId(), cueId = invalidId(), layerId = invalidId();
    if (!st->generatedNode(sceneId, &listId, &cueId, &layerId) || layerId == invalidId())
        return Function::invalidId();
    return st->detachLayer(cueId, layerId);
}

QWidget *ShowTreeView::lockedBanner(QWidget *parent, Doc *doc, quint32 functionId,
                                    const std::function<void(quint32)> &detached)
{
    ShowTreeController *st = doc->showTree();
    QFrame *bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("stLockedBanner"));
    bar->setFrameShape(QFrame::StyledPanel);
    QHBoxLayout *h = new QHBoxLayout(bar);
    QLabel *text = new QLabel(bar);
    text->setObjectName(QStringLiteral("stLockedText"));
    text->setWordWrap(true);
    QString body;
    if (st->isGenerated(functionId))
    {
        const QString what = st->describeGenerated(functionId);
        body = QStringLiteral("<b>%1</b>").arg(ShowTreeController::lockedText().toHtmlEscaped());
        if (!what.isEmpty())
            body += QStringLiteral("<br>") + tr("It is %1.").arg(what.toHtmlEscaped());
        if (qobject_cast<Chaser *>(doc->function(functionId)) != nullptr)
            body += QStringLiteral("<br>") + tr("Its run order, direction and speed modes are yours to set "
                                                "here; its steps and name are the tree's.");
    }
    else
    {
        // An original Import in place kept (Q141): what plays is the list.
        body = QStringLiteral("<b>%1</b>").arg(ShowTreeController::originalText().toHtmlEscaped());
        const QString where = st->originalWhere(functionId);
        if (!where.isEmpty())
            body += QStringLiteral("<br>") + where.toHtmlEscaped();
    }
    text->setText(body);
    h->addWidget(text, 1);

    QPushButton *show = new QPushButton(tr("Show in Show Tree"), bar);
    show->setObjectName(QStringLiteral("stLockedReveal"));
    show->setEnabled(instance() != nullptr);
    QObject::connect(show, &QPushButton::clicked, bar, [functionId]() {
        if (ShowTreeView *v = instance())
            v->reveal(functionId);
    });
    h->addWidget(show);

    // A layer's scene can be detached (D13): a plain copy the tree then
    // plays as it is, which is edited like any scene.
    quint32 listId = invalidId(), cueId = invalidId(), layerId = invalidId();
    if (detached && qobject_cast<Scene *>(doc->function(functionId)) != nullptr
        && st->generatedNode(functionId, &listId, &cueId, &layerId) && layerId != invalidId())
    {
        QPushButton *detach = new QPushButton(tr("Detach to Plain Scene"), bar);
        detach->setObjectName(QStringLiteral("stLockedDetach"));
        const CueList *list = st->cueList(listId);
        if (list != nullptr)
            detach->setToolTip(tr("A plain copy of this layer's scene, which cue %1 then plays as it is: "
                                  "edit that one. The tree no longer sets this layer's looks. (Undo in "
                                  "the Show Tree puts it back.)")
                               .arg(st->cueLabel(*list, list->indexOf(cueId))));
        QObject::connect(detach, &QPushButton::clicked, bar, [doc, functionId, detached]() {
            const quint32 sid = detachGenerated(doc, functionId);
            if (sid != Function::invalidId())
                detached(sid);
        });
        h->addWidget(detach);
    }
    return bar;
}

bool ShowTreeView::refuseGenerated(QWidget *parent, Doc *doc, const QList<quint32> &functionIds,
                                   const QString &title)
{
    ShowTreeController *st = doc->showTree();
    QList<quint32> made;
    for (quint32 fid : functionIds)
        if (st->isGenerated(fid) && !made.contains(fid))
            made << fid;
    if (made.isEmpty())
        return false;
    QStringList names;
    for (quint32 fid : made)
    {
        const Function *f = doc->function(fid);
        const QString what = st->describeGenerated(fid);
        names << (what.isEmpty() ? (f == nullptr ? QString::number(fid) : f->name())
                                 : QStringLiteral("%1 (%2)").arg(f == nullptr ? QString::number(fid) : f->name(),
                                                                 what));
    }
    QMessageBox box(QMessageBox::Information, title, ShowTreeController::lockedText(), QMessageBox::Close, parent);
    box.setObjectName(QStringLiteral("stLockedMessage"));
    box.setInformativeText(names.join(QLatin1Char('\n')));
    QPushButton *show = nullptr;
    if (instance() != nullptr)
    {
        show = box.addButton(tr("Show in Show Tree"), QMessageBox::AcceptRole);
        show->setObjectName(QStringLiteral("stLockedReveal"));
    }
    box.exec();
    if (show != nullptr && box.clickedButton() == show && instance() != nullptr)
        instance()->reveal(made.first());
    return true;
}

/****************************************************************************
 * The tree
 ****************************************************************************/

bool ShowTreeView::startRename()
{
    QTreeWidgetItem *item = m_tree->currentItem();
    if (item == nullptr || m_tree->selectedItems().count() > 1)
        return false;
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    QString text;
    int cueWords = -1;      // where a numbered cue's name starts in the text
    if (kind == ProductionNode)
    {
        const Production *p = m_st->production(id);
        text = p == nullptr ? QString() : p->name;
    }
    else if (kind == ListNode)
    {
        const CueList *l = m_st->cueList(id);
        if (l == nullptr || l->looks)
            return false;                   // the Looks section keeps its name
        text = l->name;
    }
    else if (kind == LookFolderNode)
    {
        text = item->text(0);
    }
    else if (kind == SectionNode)
    {
        // A song section (Q190): its name, not the key it shows.
        Section section;
        if (!currentSection(&section))
            return false;
        text = section.name;
    }
    else if (kind == CueNode)
    {
        // Its number and name, as the row reads ("2.5 Fog"): a new number
        // moves the cue to its place. A look's number is only the tree's.
        const Cue *c = m_st->cue(id);
        const CueList *l = m_st->listOfCue(id);
        if (c == nullptr || l == nullptr)
            text = QString();
        else if (l->looks)
            text = c->name;
        else
        {
            const QString number = c->number.isEmpty() ? QString::number(l->indexOf(id) + 1) : c->number;
            // No name yet: the number and a space, the name to go after it.
            text = QStringLiteral("%1 %2").arg(number, c->name);
            cueWords = int(number.length()) + 1;
        }
    }
    else if (kind == LayerNode)
    {
        const Cue *c = m_st->cue(item->data(0, CueRole).toUInt());
        const Layer *l = c == nullptr ? nullptr : c->layer(id);
        if (l == nullptr)
            return false;
        text = l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name;
    }
    else
        return false;
    // The bare name to edit (a cue's row shows its number, a layer's ▣).
    m_reloading = true;
    item->setFlags(item->flags() | Qt::ItemIsEditable);
    item->setText(0, text);
    m_reloading = false;
    m_renaming = true;
    m_tree->editItem(item, 0);
    // The words selected, not the number: "Chorus" in "1.2.0 Chorus" (or a
    // "01-02.03-Chorus" style name). Clicking into the number edits it too.
    // A cue with no name: nothing selected, the cursor after its number, so
    // typing never replaces the number. No number: all of it.
    const QString numbered = text;
    const int start = cueWords >= 0 ? cueWords : wordsStart(numbered);
    auto selectWords = [this, numbered, start]() {
        const QList<QLineEdit *> eds = m_tree->viewport()->findChildren<QLineEdit *>();
        QLineEdit *ed = nullptr;
        for (QLineEdit *e : eds)
            if (e->isVisible() || ed == nullptr)
                ed = e;
        if (ed == nullptr || ed->text() != numbered)
            return;
        if (start > 0 && start < numbered.length())
            ed->setSelection(start, int(numbered.length()) - start);
        else if (start > 0)
        {
            ed->deselect();
            ed->setCursorPosition(start);
        }
        else
            ed->selectAll();
    };
    selectWords();
    QTimer::singleShot(0, this, selectWords);
    return true;
}

int ShowTreeView::wordsStart(const QString &name)
{
    // A leading number ("1.2.0 ", "2.S5 ", "01-02.03-"): digits and the
    // dots, dashes and spaces between them, then the words.
    static const QRegularExpression re(QStringLiteral("^((?>\\d+(?:[.\\-][Ss]?\\d+)*)[ .\\-]+)(?=\\S)"));
    const QRegularExpressionMatch m = re.match(name);
    return m.hasMatch() ? int(m.capturedLength(1)) : 0;
}

void ShowTreeView::slotTreeItemRenamed(QTreeWidgetItem *item, int column)
{
    if (!m_renaming || m_reloading || column != 0 || item == nullptr)
        return;
    m_renaming = false;
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    QString name = item->text(0).trimmed();
    if (kind == LayerNode)
    {
        // Its groups' name again (or nothing): the automatic name.
        const Cue *c = m_st->cue(item->data(0, CueRole).toUInt());
        const Layer *l = c == nullptr ? nullptr : c->layer(id);
        if (l != nullptr && name == m_st->targetLabel(l->target))
            name.clear();
    }
    if (kind == LookFolderNode)
    {
        const QString path = item->data(0, FolderRole).toString();
        QTimer::singleShot(0, this, [this, id, name, path]() {
            if (!m_st->renameLookFolder(id, path, name))
                buildTree();
            m_tree->setFocus(Qt::OtherFocusReason);
        });
        return;
    }
    if (kind == SectionNode)
    {
        const QString role = item->data(0, SectionRole).toString();
        QTimer::singleShot(0, this, [this, id, name, role]() {
            bool done = false;
            for (const Section &sec : m_st->sections(id))
                if (sectionRole(sec) == role)
                    done = m_st->setSectionName(id, sec, name);
            if (!done)
                buildTree();
            m_tree->setFocus(Qt::OtherFocusReason);
        });
        return;
    }
    if (kind == CueNode)
    {
        const CueList *l = m_st->listOfCue(id);
        QString number;
        QString rest;
        if (l != nullptr && !l->looks && splitNumberedName(name, &number, &rest))
        {
            // "2.5 Fog": number and name in one step; a number taken is
            // refused and said.
            QTimer::singleShot(0, this, [this, id, number, rest]() {
                renameCue(id, number, rest);
            });
            return;
        }
    }
    // After the editor is done with the row: the rename rebuilds the tree.
    const quint32 cueId = item->data(0, CueRole).toUInt();
    QTimer::singleShot(0, this, [this, id, name, cueId, kind]() {
        if (!m_st->renameNode(id, name))
            buildTree();                                    // as it was
        if (kind == LayerNode)
            selectNode(id, cueId);
        m_tree->setFocus(Qt::OtherFocusReason);
    });
}

bool ShowTreeView::renameCue(quint32 cueId, const QString &number, const QString &name)
{
    const Cue *c = m_st->cue(cueId);
    const CueList *l = m_st->listOfCue(cueId);
    if (c == nullptr || l == nullptr)
        return false;
    Cue cue = *c;
    // An unnumbered cue left at its position's number stays unnumbered.
    const QString own = m_st->ownNumber(cueId, number);
    if (!(c->number.isEmpty() && own == QString::number(l->indexOf(cueId) + 1)))
        cue.number = own;
    cue.name = name;
    QString why;
    const bool same = cue.number == c->number && cue.name == c->name;
    const bool ok = same || m_st->setCue(cue, &why);
    if (!ok)
    {
        buildTree();                    // as it was
        if (!why.isEmpty())
            QMessageBox::information(this, tr("Cue number"), why);
    }
    selectNode(cueId);
    m_tree->setFocus(Qt::OtherFocusReason);
    return ok;
}

void ShowTreeView::slotTreeChanged()
{
    if (m_reloading)
        return;
    if (m_holdEffectRows)
    {
        m_heldTreeChange = true;    // shown when the slider lets go
        return;
    }
    const ResolveScope resolveOnce(this);     // the tree and its page: each list resolved once
    buildTree();
    updateInspector();
    updateButtons();
    updatePageRig();            // the page's top line has the cue's name, number and times too
    updateProductionSwitcher();
    updateBridgeBanner();
    // "In this cue list" counts what the list uses.
    m_libraryTimer->start();
    if (editedPalette() != QLCPalette::invalidId())
        updateUsedBy(editedPalette());

    // What was said of the tree as it was. What this change reached is said
    // by the command line (sayEdit()).
    m_hint->clear();
}

void ShowTreeView::reload()
{
    // A show opened: its palettes are not the last one's (ids repeat).
    m_effectEverywhere.clear();
    m_selectedBefore.clear();
    m_reached.clear();                  // it is all new: nothing was changed
    m_reachedFrom = m_st->productions();
    updateProductionSwitcher();
    buildTree();
    reloadLibrary();
    updateInspector();
    updateButtons();
    updateBridgeBanner();
}

QRect ShowTreeView::levelButtonRect(QTreeWidgetItem *item, int which) const
{
    return static_cast<ShowTreeWidget *>(m_tree)->levelButton(item, which);
}

void ShowTreeView::foldLevel(QTreeWidgetItem *item, bool openAll)
{
    if (item == nullptr)
        return;
    const int kind = item->data(0, KindRole).toInt();
    if (kind != ProductionNode && kind != ListNode)
        return;
    // The row on the way to the selected row stays open, so what is selected
    // never folds out of sight.
    QSet<QTreeWidgetItem *> keep;
    for (QTreeWidgetItem *p = m_tree->currentItem(); p != nullptr; p = p->parent())
        keep.insert(p);
    // Everything under it: all open, or folded to its songs/sections. A
    // Production keeps its shows open (their songs show); a Show is the level
    // asked about, so it opens and its songs, sections and cues fold.
    QList<QTreeWidgetItem *> todo;
    todo << item;
    item->setExpanded(true);
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *at = todo.takeLast();
        for (int i = 0; i < at->childCount(); ++i)
        {
            QTreeWidgetItem *c = at->child(i);
            todo << c;
            const int ck = c->data(0, KindRole).toInt();
            if (c->childCount() == 0)
                continue;
            if (openAll)
                c->setExpanded(ck != TrackedLayerNode);
            else
                c->setExpanded(ck == ListNode || keep.contains(c));
        }
    }
    saveExpanded();
    if (QTreeWidgetItem *cur = m_tree->currentItem())
        m_tree->scrollToItem(cur);
    m_tree->viewport()->update();
}

void ShowTreeView::foldAll(bool openAll)
{
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        foldLevel(m_tree->topLevelItem(i), openAll);
}

void ShowTreeView::saveExpanded()
{
    /* A row with no rows under it is never opened (buildTree), so its
       isExpanded() says nothing: it keeps what it was. An empty Hits folder
       stays open, and the hits dropped on it show (2026-12-19). */
    const QSet<quint32> was(m_expanded.cbegin(), m_expanded.cend());
    m_expanded.clear();
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
    {
        const int savedKind = (*it)->data(0, KindRole).toInt();
        if ((*it)->childCount() == 0)
        {
            const quint32 id = (*it)->data(0, IdRole).toUInt();
            if (savedKind != LookFolderNode && savedKind != SectionNode && was.contains(id)
                && !m_expanded.contains(id))
                m_expanded << id;
            continue;
        }
        if (savedKind == LookFolderNode || savedKind == SectionNode)
        {
            // A look folder by its path, a song section by its key: open
            // unless closed by hand.
            const QString key = QStringLiteral("%1:%2").arg((*it)->data(0, IdRole).toUInt())
                                .arg((*it)->data(0, savedKind == SectionNode ? SectionRole : FolderRole)
                                     .toString());
            if ((*it)->isExpanded())
                m_collapsedFolders.remove(key);
            else
                m_collapsedFolders.insert(key);
            continue;
        }
        if ((*it)->isExpanded())
            m_expanded << (*it)->data(0, IdRole).toUInt();
    }
}

QTreeWidgetItem *ShowTreeView::findItem(quint32 id, quint32 cueId) const
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
    {
        QTreeWidgetItem *item = *it;
        if (item->data(0, IdRole).toUInt() != id)
            continue;
        const int kind = item->data(0, KindRole).toInt();
        if (kind == LayerNode && cueId != invalidId() && item->data(0, CueRole).toUInt() != cueId)
            continue;
        if (kind == TrackedLayerNode || kind == LookFolderNode || kind == SectionNode || kind == MoveNode)
            continue;
        return item;
    }
    return nullptr;
}

/* A skipped cue's grey: between the theme's text and its background, as
   far toward the background as still reads (3:1, WCAG's floor for greyed
   text) -- the Disabled text colour all but vanishes on some themes. */
static QColor readableGrey(const QPalette &pal)
{
    auto lum = [](const QColor &c) {
        auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    const QColor text = pal.color(QPalette::Active, QPalette::Text);
    const QColor base = pal.color(QPalette::Active, QPalette::Base);
    const double lb = lum(base);
    for (double t = 0.45; t < 1.0; t += 0.05)
    {
        const QColor c = QColor::fromRgbF(text.redF() * t + base.redF() * (1 - t),
                                          text.greenF() * t + base.greenF() * (1 - t),
                                          text.blueF() * t + base.blueF() * (1 - t));
        const double l = lum(c);
        if ((qMax(l, lb) + 0.05) / (qMin(l, lb) + 0.05) >= 3.3)
            return c;
    }
    return text;
}

ShowTreeView::ResolveScope::ResolveScope(const ShowTreeView *view)
    : m_view(view)
{
    ++m_view->m_resolveScope;
}

ShowTreeView::ResolveScope::~ResolveScope()
{
    if (--m_view->m_resolveScope == 0)
        m_view->m_buildResolved.clear();
}

QList<ResolvedCue> ShowTreeView::resolvedOf(const CueList &list) const
{
    if (m_resolveScope == 0)
        return m_st->resolved(list);
    // One building of the tree: each list resolved once, not again for
    // each cue row's tooltip (twice a row: what tracks in, what the next
    // cue receives) -- most of an undo's rebuild on CoupDeGras (2026-12-18).
    auto it = m_buildResolved.constFind(list.id);
    if (it == m_buildResolved.constEnd())
        it = m_buildResolved.insert(list.id, m_st->resolved(list));
    return it.value();
}

QList<QTreeWidgetItem *> ShowTreeView::treeRows(QTreeWidgetItem *root) const
{
    QList<QTreeWidgetItem *> out;
    QTreeWidgetItem *top = root != nullptr ? root : m_tree->invisibleRootItem();
    QList<QTreeWidgetItem *> todo;
    for (int i = top->childCount() - 1; i >= 0; --i)
        todo << top->child(i);
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *item = todo.takeLast();
        out << item;
        for (int i = item->childCount() - 1; i >= 0; --i)
            todo << item->child(i);
    }
    return out;
}

/* What a row is, to find it again among the new rows: its kind and the
   ids and keys that tell it from its siblings. */
static QString rowKey(const QTreeWidgetItem *item)
{
    QString key;
    for (int role : { int(ShowTreeView::KindRole), int(ShowTreeView::IdRole), int(ShowTreeView::CueRole),
                      int(ShowTreeView::TargetRole), int(ShowTreeView::FolderRole),
                      int(ShowTreeView::SectionRole), int(ShowTreeView::ScopeRole), int(ShowTreeView::PlaceRole) })
    {
        key += item->data(0, role).toString();
        key += QLatin1Char('|');
    }
    return key;
}

/* Whether a row reads differently: Qt's own roles and the tree's, in every
   column. Only to know whether to draw it again (the new row's data is
   always taken); serialising each row (QTreeWidgetItem::write()) cost
   more than the rebuild saved. */
static bool rowLooksDifferent(const QTreeWidgetItem *a, const QTreeWidgetItem *b)
{
    if (a->flags() != b->flags())
        return true;
    const int columns = qMax(a->columnCount(), b->columnCount());
    static const QList<int> roles = [] {
        QList<int> r;
        for (int role = Qt::DisplayRole; role <= Qt::ForegroundRole; ++role)
            r << role;
        for (int k = 0; k <= 64; ++k)
            r << Qt::UserRole + k;
        return r;
    }();
    for (int c = 0; c < columns; ++c)
        for (int role : roles)
            if (a->data(c, role) != b->data(c, role))
                return true;
    return false;
}

void ShowTreeView::patchRows(QTreeWidgetItem *old, QTreeWidgetItem *fresh)
{
    const QList<QTreeWidgetItem *> wanted = fresh->takeChildren();
    QHash<QString, QList<QTreeWidgetItem *>> stays;     // old rows not yet matched, by key, in order
    for (int i = 0; i < old->childCount(); ++i)
        stays[rowKey(old->child(i))] << old->child(i);
    QList<QTreeWidgetItem *> matched;
    matched.reserve(wanted.size());
    for (QTreeWidgetItem *w : wanted)
    {
        QList<QTreeWidgetItem *> &same = stays[rowKey(w)];
        matched << (same.isEmpty() ? nullptr : same.takeFirst());
    }
    // Rows gone: out first, so the kept ones' places can be checked below.
    for (auto it = stays.constBegin(); it != stays.constEnd(); ++it)
        for (QTreeWidgetItem *gone : it.value())
            delete old->takeChild(old->indexOfChild(gone));
    for (int i = 0; i < wanted.size(); ++i)
    {
        QTreeWidgetItem *w = wanted.at(i);
        QTreeWidgetItem *keep = matched.at(i);
        if (keep == nullptr)
        {
            old->insertChild(i, w);         // new: in as it was built, rows under it too
            continue;
        }
        if (old->indexOfChild(keep) != i)
        {
            // Moved (a cue renumbered, rows reordered): to its new place.
            const bool open = keep->isExpanded();
            old->insertChild(i, old->takeChild(old->indexOfChild(keep)));
            if (open)
                keep->setExpanded(true);
        }
        // Its text and data, always (no signal for each); drawn again when
        // it is on screen and reads differently.
        const bool redraw = m_onScreen.contains(keep) && rowLooksDifferent(keep, w);
        *keep = *w;
        if (redraw)
        {
            const QRect r = m_tree->visualItemRect(keep);
            m_tree->viewport()->update(QRect(0, r.top(), m_tree->viewport()->width(), r.height()));
        }
        patchRows(keep, w);
        delete w;
    }
}

void ShowTreeView::buildTree()
{
    ++m_buildCount;
    m_movesSig = movesSignature();
    const ResolveScope resolveOnce(this);
    // A production added or removed shows or hides the switcher (Q75).
    updateProductionSwitcher();
    m_reloading = true;
    const quint32 selId = currentId();
    const quint32 selCue = currentCueId();
    // A carried-in layer is found again by its cue and target (it has no
    // id of its own there); made the cue's own, by its layer there.
    const bool selTracked = currentKind() == TrackedLayerNode;
    const QString selTarget = selTracked ? m_tree->currentItem()->data(0, TargetRole).toString() : QString();
    const bool selMove = currentKind() == MoveNode;
    const quint32 selMoved = selMove ? m_tree->currentItem()->data(0, TargetRole).toUInt() : invalidId();
    const bool selFolder = currentKind() == LookFolderNode;
    const QString selFolderPath = selFolder ? m_tree->currentItem()->data(0, FolderRole).toString() : QString();
    const bool selSection = currentKind() == SectionNode;
    const QString selSectionKey = selSection ? m_tree->currentItem()->data(0, SectionRole).toString() : QString();
    // The rest of a multi-selection (own rows: a carried-in row has no id).
    QList<QPair<quint32, quint32>> alsoSelected;
    for (QTreeWidgetItem *item : m_tree->selectedItems())
        if (item != m_tree->currentItem() && item->data(0, KindRole).toInt() != TrackedLayerNode
            && item->data(0, KindRole).toInt() != MoveNode)
            alsoSelected << qMakePair(item->data(0, IdRole).toUInt(), item->data(0, CueRole).toUInt());
    const bool first = m_tree->topLevelItemCount() == 0;
    if (!first)
        saveExpanded();

    /* Built off the view, then patched into it (patchRows()): the rows that
       stay keep their place and state, and only those that changed are
       drawn again. Clearing and refilling the view made every edit, undo
       and redo lay out and paint the whole tree -- most of an undo on
       CoupDeGras once the rest was fast (2026-12-19). */
    QTreeWidgetItem *const fresh = new QTreeWidgetItem();
    const std::unique_ptr<QTreeWidgetItem> freshOwner(fresh);
    QFont boldFont = m_tree->font();
    boldFont.setBold(true);
    const QBrush grey = AppUtil::quietTextColor(palette());
    const QBrush skipGrey(readableGrey(m_tree->palette()));
    /* The show's hazards: a cue that has one above off, and the layer that
       sets it, say whom it needs. Nothing is worked out for a show with
       none, nor for a cue no layer of which lights one. */
    m_hazardKey = hazardKey();
    const QList<quint32> hazardIds = m_doc->outputRuleKeeper() != nullptr ? m_doc->outputRuleKeeper()->hazards()
                                                                          : QList<quint32>();
    const QSet<quint32> hazardSet(hazardIds.cbegin(), hazardIds.cend());
    auto onHazards = [&](const Target &target) {
        QList<quint32> out;
        if (hazardSet.isEmpty() || target.isOpaque())
            return out;
        const QList<quint32> lit = m_st->targetFixtures(target);
        for (quint32 id : hazardIds)
            if (lit.contains(id))
                out << id;
        return out;
    };

    /* Scoped hits (Q154): a hit lives under a cue, a list, its production
       (the Hits section, with folders) or at the top (everywhere). A cue's
       and a list's are rows straight under it; the top's (and a song's)
       have a "Hits" row over them. The Hits sections come after their
       lists, so every place's row is made. */
    QHash<quint32, QTreeWidgetItem *> placeItems;
    // A song's section row and its hits' row (Q422), by "list:key".
    QHash<QString, QTreeWidgetItem *> songItems;
    QHash<QString, QTreeWidgetItem *> songHitGroups;
    QTreeWidgetItem *globalHits = nullptr;
    auto hitGroupFor = [&](const Cue &hit, quint32 sectionId) -> QTreeWidgetItem * {
        if (hit.scope == HitScope::Production)
            return nullptr;
        // Songs off (ShowTree::songPlaces()): a file's song hit stays in its production's Hits section.
        if (hit.scope == HitScope::Section && !ShowTree::songPlaces())
            return nullptr;
        if (hit.scope == HitScope::Section)
        {
            const QString songKey = QStringLiteral("%1:%2").arg(hit.scopeOf).arg(hit.scopeKey);
            if (QTreeWidgetItem *have = songHitGroups.value(songKey))
                return have;
            QTreeWidgetItem *song = songItems.value(songKey);
            if (song == nullptr)
                return nullptr;
            QTreeWidgetItem *g = new QTreeWidgetItem();
            song->insertChild(0, g);        // above the song's cues
            g->setText(0, tr("Hits"));
            g->setIcon(0, ItemIcons::hitIcon());
            g->setData(0, KindRole, HitsNode);
            g->setData(0, IdRole, sectionId);
            g->setData(0, ScopeRole, int(HitScope::Section));
            g->setData(0, PlaceRole, hit.scopeOf);
            g->setData(0, SectionRole, hit.scopeKey);
            g->setToolTip(0, tr("Hits for this song: armed only while one of its cues is live. A pad, the "
                                "phone page or a VC button holding one fires it here instead of a wider one."));
            songHitGroups.insert(songKey, g);
            return g;
        }
        if (hit.scope == HitScope::Global)
        {
            if (globalHits == nullptr)
            {
                globalHits = new QTreeWidgetItem(fresh);
                globalHits->setText(0, tr("Hits"));
                globalHits->setText(1, tr("everywhere"));
                globalHits->setFont(0, boldFont);
                globalHits->setIcon(0, ItemIcons::hitIcon());
                globalHits->setData(0, KindRole, HitsNode);
                globalHits->setData(0, IdRole, sectionId);
                globalHits->setData(0, ScopeRole, int(HitScope::Global));
                globalHits->setData(0, PlaceRole, invalidId());
                globalHits->setToolTip(0, tr("Hits for everywhere: armed whatever runs. Drag one under a cue, "
                                             "a cue list or a production to fire it only there."));
            }
            return globalHits;
        }
        // A cue's hits sit straight under it, numbered (1.1.2.H1); a list's under the list.
        return placeItems.value(hit.scopeOf);
    };

    for (const Production &prod : m_st->productions())
    {
        QTreeWidgetItem *pi = new QTreeWidgetItem(fresh);
        pi->setText(0, prod.name);
        pi->setFont(0, boldFont);
        pi->setData(0, KindRole, ProductionNode);
        pi->setData(0, IdRole, prod.id);
        const bool currentProd = m_st->currentProduction() == prod.id;
        const quint32 mainListId = m_st->mainList(prod.id);
        if (currentProd && !singleProduction())
        {
            pi->setText(1, tr("▶ current"));
            pi->setToolTip(0, tr("The current production: GO, the footer and show control play its main list"));
        }

        // The cue lists, then the Looks section (R3).
        QList<const CueList *> lists;
        for (const CueList &list : prod.lists)
            if (!list.looks && !list.isSubCues())
                lists << &list;
        if (const CueList *looks = prod.looks())
            lists << looks;
        for (const CueList *lp : lists)
        {
            const CueList &list = *lp;
            QTreeWidgetItem *li = new QTreeWidgetItem(pi);
            li->setText(0, list.name);
            /* Its mode, a flag in the M column (Branson, 2026-10-29: "it could
               be a flagged column to save space"): ⇢ tracking, B non-tracking
               (every cue starts from nothing, as a Block). In words on hover,
               on the name too (the M column can be hidden), and on its page. */
            if (!list.looks)
            {
                const QString modeTip = list.mode == ListMode::Tracking
                    ? tr("Tracking list: what a cue sets stays on in the cues after it until a cue changes "
                         "or releases it.")
                    : tr("Non-tracking list: each cue plays only its own layers and includes, as a Block.");
                li->setText(ModeCol, list.mode == ListMode::Tracking ? tr("⇢") : tr("B"));
                li->setTextAlignment(ModeCol, Qt::AlignCenter);
                li->setToolTip(ModeCol, modeTip);
                li->setToolTip(0, modeTip);
            }
            li->setData(0, KindRole, ListNode);
            li->setData(0, IdRole, list.id);
            if (!list.looks)
                placeItems.insert(list.id, li);
            if (!list.colour.isEmpty())
                li->setForeground(0, treeTextColour(list.colour));
            // One production (Q75): "main" only says something with two lists.
            if (!list.looks && list.id == mainListId
                && (singleProduction() ? m_st->playableLists(prod.id).count() > 1
                                       : (currentProd || m_st->playableLists(prod.id).count() > 1)))
            {
                li->setText(1, tr("main"));
                li->setToolTip(1, currentProd ? tr("GO plays this list (the current production's main list)")
                                              : tr("GO plays this list when the production is current"));
            }
            // Q38: a list whose move in black isn't the show's.
            if (!list.looks && list.moveInBlack != MoveInBlack::Show
                && m_st->listMovesInBlack(list.id, m_st->showMoveInBlack()) != m_st->showMoveInBlack())
            {
                const bool on = list.moveInBlack == MoveInBlack::On;
                li->setText(1, (li->text(1) + (on ? tr("  ▸ MIB") : tr("  ⊘ MIB"))).trimmed());
                const QString tip = on ? tr("Move in black On for this list, although the show's is off: dark "
                                            "heads are pre-positioned for its next cue.")
                                       : tr("Move in black Off for this list, although the show's is on: no head "
                                            "is pre-positioned for its cues.");
                li->setToolTip(1, QStringList({ li->toolTip(1), tip }).join(QStringLiteral("\n\n")).trimmed());
            }
            const QList<ResolvedCue> resolved = resolvedOf(list);

            // A Looks section: its folders (nested, first) and the VC
            // buttons firing each look.
            QHash<QString, QTreeWidgetItem *> folderItems;
            QHash<quint32, int> firedBy;
            std::function<QTreeWidgetItem *(const QString &)> folderItem = [&](const QString &path) {
                if (path.isEmpty())
                    return li;
                if (QTreeWidgetItem *have = folderItems.value(path))
                    return have;
                const int slash = path.lastIndexOf(QLatin1Char('/'));
                QTreeWidgetItem *f = new QTreeWidgetItem(folderItem(slash < 0 ? QString() : path.left(slash)));
                f->setText(0, slash < 0 ? path : path.mid(slash + 1));
                f->setIcon(0, QIcon(":/folder.png"));
                f->setData(0, KindRole, LookFolderNode);
                f->setData(0, IdRole, list.id);
                f->setData(0, FolderRole, path);
                f->setToolTip(0, tr("A folder of hits: drag hits onto it; Make VC Page makes a button for each"));
                folderItems.insert(path, f);
                return f;
            };
            if (list.looks)
            {
                li->setText(0, tr("Hits"));
                li->setText(1, tr("busking"));
                li->setData(0, FolderRole, QStringLiteral("/"));
                li->setIcon(0, ItemIcons::hitIcon());
                li->setToolTip(0, tr("Hits, for busking: built with layers like cues, never tracking; each plays from a "
                                     "VC button (Make VC Page), over whatever runs."));
                for (const QString &path : m_st->lookFolders(list.id))
                    folderItem(path);
                // By hit (a button can hold several, Q154); an older
                // button given the hit's collection, by that.
                QHash<quint32, quint32> hitOfFunction;
                for (const Cue &c : list.cues)
                    hitOfFunction.insert(c.collection, c.id);
                for (const VCButton *b : UsedBy::allVcButtons())
                {
                    if (b->hits().isEmpty() && hitOfFunction.contains(b->function()))
                        firedBy[hitOfFunction.value(b->function())]++;
                    for (quint32 h : b->hits())
                        if (list.indexOf(h) >= 0)
                            firedBy[h]++;
                }
            }

            // One cue's row, its layers, what else is on stage in it -- and
            // (P6) its sub-cues under it, each a cue row of its own.
            std::function<void(const CueList &, int, const QList<ResolvedCue> &, QTreeWidgetItem *)> addCue;
            addCue = [&](const CueList &list, int i, const QList<ResolvedCue> &resolved,
                         QTreeWidgetItem *parentItem) {
                const Cue &cue = list.cues.at(i);
                QTreeWidgetItem *ci = new QTreeWidgetItem(parentItem != nullptr ? parentItem
                                                          : list.looks ? folderItem(cue.folder) : li);
                ci->setText(0, m_st->cueLabel(list, i));
                if (list.looks)
                    ci->setIcon(0, ItemIcons::hitIcon());   // a hit: its own bolt, not a layer's or a cue's
                /* Its flags, a column each (Q104): a dot where it has one,
                   counts for what it sets, tracks and releases; the rest
                   under Also. */
                const QString dot = QStringLiteral("\u25cf");
                QStringList badges;     // Also
                if (list.baseCue == cue.id)
                    badges << tr("base");
                const CueMode mode = effectiveMode(list, cue);
                if (cue.mode != CueMode::ListDefault || list.mode == ListMode::Tracking)
                {
                    if (mode == CueMode::Block && list.mode == ListMode::Tracking)
                        ci->setText(ModeCol, tr("B"));
                    else if (mode == CueMode::CueOnly)
                        ci->setText(ModeCol, tr("C"));
                }
                if (!cue.includes.isEmpty())
                    badges << tr("⊕ %1").arg(cue.includes.count());
                if (cue.reusable != invalidId())
                {
                    // A use of a reusable cue (P4): ⟲, and how many there are.
                    ci->setText(0, QStringLiteral("⟲ ") + ci->text(0));
                    badges << tr("reusable ×%1").arg(m_st->reusableUses(cue.reusable).count());
                }
                QString vcTip;
                if (list.looks && firedBy.value(cue.id) > 0)
                {
                    badges << tr("VC ×%1").arg(firedBy.value(cue.id));
                    const QStringList buttons = HitMap::buttonNames(cue.id);
                    if (!buttons.isEmpty())
                        vcTip = tr("Fired by %1").arg(buttons.join(QStringLiteral(", ")));
                }
                // 0.4: an override hit wins over the show.
                if (list.looks && cue.override)
                {
                    badges << tr("override");
                    vcTip = QStringList({ vcTip, tr("Override hit: wins over everything the show plays on its "
                                                   "channels, intensity too; let go, they fade back to the "
                                                   "show.") })
                            .join(QStringLiteral("\n")).trimmed();
                }
                // Q157: it fires instead of a wider hit on a button.
                if (list.looks && HitMap::overridesOnAButton(m_doc, cue.id))
                {
                    badges << tr("↳ overrides");
                    vcTip = QStringList({ vcTip, tr("On a VC button it fires here instead of a wider hit "
                                                   "(the button's Hits say which).") })
                            .join(QStringLiteral("\n")).trimmed();
                }
                // A cue that still mixes (open 13): the one exception to
                // the one rule, kept only where the rule would change it.
                QString badgeTip = vcTip;
                if (cue.mixOverlap)
                {
                    badges << tr("mix");
                    badgeTip = (tr("Overlapping layers mix here as the imported chaser did (the highest "
                                         "intensity wins, the last started sets the rest) instead of the one "
                                         "rule (the most specific source, then the deeper, then the lower "
                                         "layer wins). Convert to tracking keeps a cue mixing only where the "
                                         "rule would change what it plays; untick Overlapping layers mix on "
                                         "the cue page to put it on the rule anyway."));
                }
                // A focus-call cue (docs/design/FOCUS_REFINE_DESIGN.md section 7).
                if (!list.looks && cue.focusCall)
                {
                    badges << tr("focus");
                    badgeTip = QStringList({ badgeTip, tr("Venue focus cue: GO arms the show's focus calls; "
                                                          "Start on the controller begins them.") })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // Needs work (Q192): tagged for later, with its note.
                if (cue.needsWork)
                {
                    badges << tr("needs work");
                    badgeTip = QStringList({ badgeTip, cue.note.isEmpty()
                                                 ? tr("Needs work: tagged for later work.")
                                                 : tr("Needs work: %1").arg(cue.note) })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // Q211: the targets stand somewhere else from this cue on.
                if (!list.looks && ShowFeatures::isOn(ShowFeatures::Blocking) && m_st->cueChangesBlocking(cue.id))
                {
                    const QString bname = m_doc->monitorProperties()->blockingName(cue.blocking);
                    badges << tr("blocking: %1").arg(bname.isEmpty() ? tr("Default") : bname);
                    badgeTip = QStringList({ badgeTip, tr("The targets stand in blocking '%1' from this cue "
                                                          "on: every look aimed at them follows.")
                                                       .arg(bname.isEmpty() ? tr("Default") : bname) })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // Q38: a cue that says no move in black where its list
                // would (a list's own setting is badged on the list).
                if (!list.looks && cue.noMoveInBlack)
                {
                    const quint32 owner = list.isSubCues() && m_st->listOfCue(list.subOf) != nullptr
                                          ? m_st->listOfCue(list.subOf)->id : list.id;
                    if (m_st->listMovesInBlack(owner, m_st->showMoveInBlack()))
                    {
                        badges << tr("no MIB");
                        badgeTip = QStringList({ badgeTip, tr("Don't move in black into this cue: no head is "
                                                              "pre-positioned for it, although its list and the "
                                                              "show would.") }).join(QStringLiteral("\n\n")).trimmed();
                    }
                }
                // Tracking at a glance (Branson, 2026-10-21): how many
                // layers it sets (S), releases (R) and how many track in
                // (T); what they
                // are is in the tooltip and on the cue page.
                if (list.mode == ListMode::Tracking && !list.looks && i < resolved.count())
                {
                    int own = 0, released = 0, carried = 0;
                    for (const ResolvedLayer &rl : resolved.at(i).layers)
                        (rl.own ? (rl.release ? released : own) : carried)++;
                    if (own > 0)
                        ci->setText(SetsCol, QString::number(own));
                    if (released > 0)
                        ci->setText(ReleasesCol, QString::number(released));
                    if (carried > 0)
                        ci->setText(TracksCol, QString::number(carried));
                }
                /* A: what the cue looks like, folded -- its layers' colours as
                   swatches (six, then +N); each layer's row has its own. */
                if (!list.looks && i < resolved.count())
                {
                    QVariantList chips;
                    QStringList names;
                    QStringList effects;
                    QSet<QRgb> seen;
                    int more = 0;
                    for (const ResolvedLayer &rl : resolved.at(i).layers)
                    {
                        if (rl.release)
                            continue;
                        QVariantList one;
                        QStringList words;
                        lookChipsFor(rl, false, &one, &words);
                        for (const QVariant &v : std::as_const(one))
                        {
                            const QVariantMap m = v.toMap();
                            if (m.value(QStringLiteral("kind")).toString() == QLatin1String("effect")
                                && !effects.contains(m.value(QStringLiteral("text")).toString()))
                                effects << m.value(QStringLiteral("text")).toString();
                            if (m.value(QStringLiteral("kind")).toString() != QLatin1String("colour"))
                                continue;
                            const QColor c = m.value(QStringLiteral("colour")).value<QColor>();
                            if (seen.contains(c.rgb()))
                                continue;
                            seen.insert(c.rgb());
                            if (chips.count() >= 6)
                            {
                                ++more;
                                continue;
                            }
                            QVariantMap swatch = m;
                            swatch.insert(QStringLiteral("text"), QString());   // swatches only on a cue
                            chips << swatch;
                            names << m.value(QStringLiteral("text")).toString();
                        }
                    }
                    if (more > 0)
                        chips << QVariantMap({ { QStringLiteral("kind"), QStringLiteral("more") },
                                               { QStringLiteral("text"), tr("+%1").arg(more) } });
                    // An effect runs in it: "fx", the names in the tooltip.
                    if (!effects.isEmpty())
                    {
                        chips << QVariantMap({ { QStringLiteral("kind"), QStringLiteral("effect") },
                                               { QStringLiteral("text"), effects.count() == 1 ? effects.first()
                                                                         : tr("fx ×%1").arg(effects.count()) } });
                        names << effects;
                        ci->setToolTip(LooksCol, names.join(QStringLiteral("\n")));
                    }
                    if (!chips.isEmpty())
                    {
                        ci->setData(LooksCol, LooksRole, chips);
                        ci->setText(LooksCol, names.join(QStringLiteral(", ")));
                    }
                }
                // A follow spot in it: "follow spot", lit while it follows. Not
                // "follow": that is the next cue playing by itself.
                QVariantList followPals;
                for (const Layer &layer : cue.layers)
                    for (const Look &l : layer.looks)
                        for (quint32 pid : l.palettes)
                            if (ProgrammerController::isFollowSpotPalette(m_doc->palette(pid))
                                && !followPals.contains(pid))
                                followPals << pid;
                if (!followPals.isEmpty())
                {
                    badges << followSpotBadge();
                    badgeTip = QStringList({ badgeTip, tr("Follow spot: while this cue plays, the stick moves "
                                                          "the subject it follows and every head follows it. "
                                                          "\"follow spot\" lights while it does.") })
                               .join(QStringLiteral("\n\n")).trimmed();
                    ci->setData(FlagsCol, FollowPalettesRole, followPals);
                }
                // Q328: Fast -- the GO after it is never held.
                if (!list.looks && !list.isSubCues() && cue.fast)
                {
                    badges << tr("fast");
                    badgeTip = QStringList({ badgeTip, tr("Fast: the GO after this cue is never held by the "
                                                          "double-GO guard.") })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // Auto-follow: the next cue plays by itself after this one (a Hold
                // of 0 is "at once", and was invisible).
                if (!list.looks && !list.isSubCues() && int(cue.hold) >= 0)
                {
                    badges << tr("↧ %1 s").arg(cue.hold / 1000.0);
                    badgeTip = QStringList({ badgeTip, tr("Auto-follow: the next cue plays by itself %1 s after "
                                                          "this one has faded in. Next cue plays on: GO on the "
                                                          "cue's Edit tab turns it off.")
                                                           .arg(cue.hold / 1000.0) })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // Link and Loop: what plays after it isn't the row below.
                if (cue.link != invalidId())
                {
                    badges << m_st->cueLinkText(cue.id);
                    badgeTip = QStringList({ badgeTip, cue.isLink()
                                ? tr("Link: after this cue the list goes on to that one.")
                                : cue.loop == Cue::LoopUntilGo
                                  ? tr("Loop: from here the cues go round again by themselves until a GO, which "
                                       "plays the cue below.")
                                  : tr("Loop: the cues from there to here play that many times, then the list goes "
                                       "on to the cue below.") })
                               .join(QStringLiteral("\n\n")).trimmed();
                }
                // A hazard out in it: the red H and the spotters it needs.
                QList<quint32> cueHazards;
                if (!hazardSet.isEmpty())
                {
                    bool may = list.looks || i >= resolved.count() || !cue.includes.isEmpty();
                    if (!may)
                        for (const ResolvedLayer &rl : resolved.at(i).layers)
                            may = may || (!rl.release && (rl.target.isOpaque() || !onHazards(rl.target).isEmpty()));
                    if (may)
                    {
                        const QHash<quint32, QByteArray> levels = m_st->cueLevels(cue.id, hazardSet);
                        for (quint32 id : hazardIds)
                        {
                            const QByteArray v = levels.value(id);
                            if (std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                                cueHazards << id;
                        }
                    }
                }
                if (!cueHazards.isEmpty())
                {
                    QString hazardTip;
                    const QString badge = hazardBadge(cueHazards, &hazardTip);
                    badges.prepend(badge);
                    ci->setData(FlagsCol, HazardPieceRole, badge);
                    badgeTip = QStringList({ hazardTip, badgeTip }).join(QStringLiteral("\n\n")).trimmed();
                }
                if (!list.looks && cue.skip)
                    badges.prepend(tr("skip"));
                ci->setText(FlagsCol, badges.join(QStringLiteral(", ")));
                // Its times, 0 said too (at once). Hold is a hit's: a cue's
                // auto-follow is the ↧ among the flags.
                ci->setText(FadeInCol, QString::number(cue.fadeIn / 1000.0));
                ci->setText(FadeOutCol, QString::number(cue.fadeOut / 1000.0));
                if (list.looks && int(cue.hold) > 0)
                    ci->setText(HoldCol, QString::number(cue.hold / 1000.0));
                const QString trackingTip = list.looks ? QString() : cueTrackingTip(cue.id);
                for (int c = InfoCol; c < TreeColumnCount; ++c)
                {
                    if (c != LooksCol)     // an effect's name reads as the layers' do
                        ci->setForeground(c, grey);
                    if (c != InfoCol && c != FlagsCol && c != LooksCol)
                        ci->setTextAlignment(c, Qt::AlignCenter);
                    // Its colours and effects by name first (set above).
                    const QString looksTip = c == LooksCol ? ci->toolTip(c) : QString();
                    ci->setToolTip(c, QStringList({ looksTip, trackingTip, badgeTip }).join(QStringLiteral("\n\n")).trimmed());
                }
                // Needs work stands out among the grey flags (Q192): that
                // badge alone, not the rest of the row's flags.
                if (cue.needsWork)
                    ci->setData(FlagsCol, WarnPiecesRole, QStringList { tr("needs work") });
                const QString nameTip = cue.reusable == invalidId()
                               ? (cue.unlinkedFrom.isEmpty() ? cue.note
                                  : tr("Unlinked from %1. %2").arg(cue.unlinkedFrom, cue.note).trimmed())
                               : tr("A use of the reusable cue %1: an edit here is an edit to every use. %2")
                                 .arg(m_st->reusableName(cue.reusable), cue.note).trimmed();
                ci->setToolTip(0, QStringList({ nameTip, trackingTip }).join(QStringLiteral("\n\n")).trimmed());
                ci->setData(0, KindRole, CueNode);
                ci->setData(0, IdRole, cue.id);
                if (!list.looks)
                    placeItems.insert(cue.id, ci);
                // Its text colour: its own, else its list's (skipped: grey wins).
                {
                    const QString colour = m_st->cueColour(cue.id);
                    if (!colour.isEmpty())
                        ci->setForeground(0, treeTextColour(colour));
                }

                // F4: what each own layer sets again to what tracks in.
                const QHash<quint32, QStringList> repeats = list.looks || i >= resolved.count()
                        ? QHash<quint32, QStringList>() : m_st->repeatedLooks(list, resolved, i);
                // A child layer sits under its parent's row (§3.5).
                QHash<quint32, QTreeWidgetItem *> layerItems;
                for (const Layer &layer : cue.layers)
                {
                    QTreeWidgetItem *under = layer.parent == invalidId() ? nullptr : layerItems.value(layer.parent);
                    QTreeWidgetItem *yi = new QTreeWidgetItem(under != nullptr ? under : ci);
                    layerItems.insert(layer.id, yi);
                    // Its name (Branson: the short name only); what it holds
                    // is in the tooltip, and on its page when selected.
                    QString name = layer.name.isEmpty() ? m_st->targetLabel(layer.target) : layer.name;
                    if (layer.target.isOpaque())
                        name = tr("▣ %1").arg(name);
                    if (layer.reusable != invalidId())
                        name = QStringLiteral("⟲ ") + name;
                    yi->setText(0, name);
                    // What it lights, at a glance: one kind of fixture, or a group.
                    if (const Function *fn = layer.target.isOpaque() ? m_doc->function(layer.target.function) : nullptr)
                        yi->setIcon(0, fn->getIcon());
                    else if (!layer.target.isOpaque())
                    {
                        QList<quint32> groups = layer.target.groups, fixtures = layer.target.fixtures;
                        for (quint32 set : layer.target.sets)
                            if (const GroupSet *gs = m_st->groupSet(set))
                            {
                                groups += gs->groups;
                                fixtures += gs->fixtures;
                            }
                        yi->setIcon(0, ItemIcons::targetsIcon(m_doc, groups, fixtures));
                    }
                    QStringList looks;
                    for (const Look &l : layer.looks)
                        looks << lookText(l);
                    // Sets or Releases (Q104): a dot in its column.
                    if (layer.release)
                    {
                        yi->setText(ReleasesCol, dot);
                        // Q222: Release ends it after this cue; the next is
                        // the first without it.
                        const int next = list.looks ? -1 : playedAfter(list, i);
                        yi->setToolTip(ReleasesCol, next < 0
                                       ? tr("Release: it ends after %1").arg(m_st->cueNumber(list, i))
                                       : tr("Release: it ends after %1 (released before %2)")
                                         .arg(m_st->cueNumber(list, i), m_st->cueNumber(list, next)));
                    }
                    else if (list.mode == ListMode::Tracking && !list.looks)
                        yi->setText(SetsCol, dot);
                    if (layer.reusable != invalidId())
                        yi->setText(FlagsCol, tr("×%1").arg(m_st->reusableUses(layer.reusable).count()));
                    {
                        QVariantList layerFollow;
                        for (const Look &l : layer.looks)
                            for (quint32 pid : l.palettes)
                                if (ProgrammerController::isFollowSpotPalette(m_doc->palette(pid))
                                    && !layerFollow.contains(pid))
                                    layerFollow << pid;
                        if (!layerFollow.isEmpty())
                        {
                            yi->setText(FlagsCol, yi->text(FlagsCol).isEmpty() ? followSpotBadge()
                                        : yi->text(FlagsCol) + QStringLiteral(", ") + followSpotBadge());
                            yi->setData(FlagsCol, FollowPalettesRole, layerFollow);
                        }
                    }
                    // It sets a hazard that is out in this cue.
                    if (!cueHazards.isEmpty() && !layer.release)
                    {
                        QList<quint32> mine;
                        for (quint32 id : onHazards(layer.target))
                            if (cueHazards.contains(id))
                                mine << id;
                        if (!mine.isEmpty())
                        {
                            QString hazardTip;
                            const QString badge = hazardBadge(mine, &hazardTip);
                            yi->setText(FlagsCol, yi->text(FlagsCol).isEmpty() ? badge
                                        : badge + QStringLiteral(", ") + yi->text(FlagsCol));
                            yi->setData(FlagsCol, HazardPieceRole, badge);
                            yi->setToolTip(FlagsCol, hazardTip);
                        }
                    }
                    for (int c = SetsCol; c < FlagsCol; ++c)
                        yi->setTextAlignment(c, Qt::AlignCenter);
                    /* A house role the room lacks (docs/design/VENUE_ROLES_DATUM.md
                       section 3.4): the layer sends nothing here, and says so. */
                    const QString emptyRole = layer.target.fixtures.isEmpty() && layer.target.sets.isEmpty()
                                              ? HouseRole::emptyText(m_doc, layer.target.groups) : QString();
                    if (!emptyRole.isEmpty())
                    {
                        yi->setText(InfoCol, emptyRole);
                        yi->setForeground(InfoCol, AppUtil::quietTextColor(palette()));
                        yi->setToolTip(InfoCol, tr("No light in this room fills this role: the layer sends "
                                                   "nothing here. Fill Roles on the venue page."));
                    }
                    else if (repeats.contains(layer.id))
                    {
                        // "= tracked": every value it sets, or which.
                        const QStringList keys = repeats.value(layer.id);
                        QStringList names;
                        for (const QString &k : keys)
                            names << keyLabel(k);
                        yi->setText(InfoCol, keys.count() == layer.looks.count() ? tr("= tracked")
                                             // Short: the info column is a fifth of a 1024 px tree
                                             // ("Colour = tr…", UX-36); the tooltip names them all.
                                             : keys.count() == 1 ? tr("= %1").arg(names.first())
                                             : tr("= %n values", "", int(keys.count())));
                        yi->setForeground(InfoCol, AppUtil::quietTextColor(palette()));
                        yi->setToolTip(InfoCol, tr("%1: set here to exactly what tracks in, so a change to the cue "
                                                   "it comes from stops at this cue. Tidy Repeats… on the cue "
                                                   "list's page takes them out; nothing plays differently.")
                                                .arg(names.join(QStringLiteral(", "))));
                    }
                    QString tip = QStringLiteral("%1\n%2").arg(m_st->targetContents(layer.target),
                                                               looks.join(QStringLiteral(", "))).trimmed();
                    yi->setData(0, SearchHoldsRole, tip);   // what a search matches besides its name
                    if (layer.reusable != invalidId())
                        tip = tr("Reusable layer: an edit here is an edit to every use (%1).\n")
                              .arg(m_st->reusableUses(layer.reusable).count()) + tip;
                    else if (!layer.unlinkedFrom.isEmpty())
                        tip = tr("Unlinked from %1.\n").arg(layer.unlinkedFrom) + tip;
                    yi->setToolTip(0, tip);
                    yi->setData(0, KindRole, LayerNode);
                    yi->setData(0, IdRole, layer.id);
                    yi->setData(0, CueRole, cue.id);
                    // A: its values at a glance, as it plays in this cue.
                    if (i < resolved.count())
                        if (const ResolvedLayer *rl = resolved.at(i).layer(layer.target))
                        {
                            QVariantList chips;
                            QStringList words;
                            // A hit's colour over a lit cue needs no level of its own.
                            lookChipsFor(*rl, false, &chips, &words, !list.looks && hasNoLevel(resolved.at(i), *rl));
                            if (!chips.isEmpty())
                            {
                                yi->setData(LooksCol, LooksRole, chips);
                                yi->setText(LooksCol, words.join(QStringLiteral(" · ")));
                                yi->setToolTip(LooksCol, words.join(QStringLiteral("\n")));
                            }
                        }
                }
                // What else is on stage in this cue: tracked, included, base.
                if (i < resolved.count())
                {
                    for (const ResolvedLayer &rl : resolved.at(i).layers)
                    {
                        if (rl.own)
                            continue;
                        QTreeWidgetItem *ti = new QTreeWidgetItem(ci);
                        QString tname = rl.name.isEmpty() ? m_st->targetLabel(rl.target) : rl.name;
                        if (rl.depth > 0)
                            tname = tr("%1 (in %2)").arg(tname, m_st->targetLabel(rl.parent));
                        ti->setText(0, QStringLiteral("⤳ %1").arg(tname));
                        // From a cue of this list, or (P6) a sub-cue, or a
                        // sub-cue's own cue: by its number only (⤳ tracked,
                        // ⊕ included, ↳ a sub-cue, ■ the base); the rest,
                        // value by value, in the tooltip.
                        const CueList *fromList = m_st->listOfCue(rl.fromCue);
                        const int from = fromList == nullptr ? -1 : fromList->indexOf(rl.fromCue);
                        const QString num = from < 0 ? QString() : m_st->cueNumber(*fromList, from);
                        ti->setText(1, rl.origin == Origin::Included ? tr("⊕ %1").arg(num)
                                       : rl.origin == Origin::Base ? tr("■ base")
                                       : fromList != nullptr && fromList->isSubCues()
                                         ? tr("↳ %1").arg(num)
                                       : num);
                        const QString tip = carriedDetail(rl) + QStringLiteral("\n")
                                            + tr("Select it and set a value to make it this cue's own.");
                        ti->setToolTip(0, tip);
                        ti->setToolTip(1, tip);
                        // How long it has tracked (Q222): "⤳ 3", the third cue
                        // since the one that set it -- from the resolution
                        // this build already has.
                        const ShowTreeController::TrackSpan span = rl.origin == Origin::Tracked
                            ? m_st->trackSpan(cue.id, rl.target, resolved) : ShowTreeController::TrackSpan();
                        if (span.cues > 0)
                        {
                            ti->setText(TracksCol, tr("⤳ %1").arg(span.cues));
                            ti->setToolTip(TracksCol, trackSpanText(span));
                            for (int c : { int(NameCol), int(InfoCol) })
                                ti->setToolTip(c, ti->toolTip(c) + QStringLiteral("\n") + trackSpanText(span));
                        }
                        else
                            ti->setText(TracksCol, dot);
                        ti->setTextAlignment(TracksCol, Qt::AlignCenter);
                        for (int c = NameCol; c < TreeColumnCount; ++c)
                            ti->setForeground(c, grey);
                        ti->setData(0, KindRole, TrackedLayerNode);
                        ti->setData(0, IdRole, rl.layerId);
                        ti->setData(0, CueRole, cue.id);
                        ti->setData(0, TargetRole, rl.target.signature());
                        // A: what it carries in, grey and italic.
                        {
                            QVariantList chips;
                            QStringList words;
                            lookChipsFor(rl, true, &chips, &words, !list.looks && hasNoLevel(resolved.at(i), rl));
                            if (!chips.isEmpty())
                            {
                                ti->setData(LooksCol, LooksRole, chips);
                                ti->setText(LooksCol, words.join(QStringLiteral(" · ")));
                                ti->setToolTip(LooksCol, words.join(QStringLiteral("\n")));
                            }
                        }
                    }
                }

                // The targets it moves, and the moves that track in.
                if (!list.looks)
                    addMoveRows(ci, cue.id, grey);

                // Its sub-cues (§3C): 4.S1, 4.S2... with Sub GO / auto badges.
                if (!list.isSubCues() && !list.looks)
                    if (const CueList *subs = m_st->cueList(m_st->subCueList(cue.id)))
                    {
                        const QList<ResolvedCue> subResolved = resolvedOf(*subs);
                        for (int k = 0; k < subs->cues.count(); ++k)
                            addCue(*subs, k, subResolved, ci);
                    }
                if (list.isSubCues())
                {
                    // ↳ .1 Hit · Sub GO / auto 0.5s (its fades have columns).
                    QStringList sb;
                    if (i == 0 && list.firstWithGo)
                        sb << tr("with GO (older show)");
                    else if (cue.follow)
                        sb << tr("auto %1s").arg(cue.wait / 1000.0);
                    else
                        sb << tr("Sub GO");
                    ci->setText(0, QStringLiteral("↳ ") + ci->text(0));
                    ci->setText(1, sb.join(QStringLiteral(" · ")));
                    ci->setToolTip(0, tr("Sub-cue: it starts from what is on stage before it; its changes are "
                                         "cue-only -- the next main cue starts from %1's own state. %2")
                                      .arg(m_st->cueLabel(*m_st->listOfCue(list.subOf),
                                                          m_st->listOfCue(list.subOf)->indexOf(list.subOf)),
                                           cue.note).trimmed());
                }
                // Skipped (a cue of a list, or a sub-cue; right-click ▸ Skip
                // cue, or ⌘/): still there, greyed and struck through, a
                // skip mark before it, "skip" in the F column, and everything
                // under it greyed (its layers, what tracks in, its sub-cues:
                // none of it plays from GO). No tick on every row (Branson,
                // 2026-10-29: "the checkbox is overmuch").
                if (!list.looks && cue.skip)
                {
                    ci->setIcon(0, style()->standardIcon(QStyle::SP_MediaSkipForward));
                    const QString why = tr("Skipped: GO passes over it. It tracks as if it weren't in the list; "
                                           "a jump straight to it still plays it. Right-click ▸ Unskip cue "
                                           "(or \u2318/) puts it back.");
                    for (int c = 0; c < TreeColumnCount; ++c)
                    {
                        ci->setToolTip(c, (why + QStringLiteral("\n\n") + ci->toolTip(c)).trimmed());
                        if (c == 0)
                        {
                            // The name struck through; the flags plain.
                            QFont f = ci->font(c);
                            f.setStrikeOut(true);
                            ci->setFont(c, f);
                        }
                        ci->setForeground(c, skipGrey);
                    }
                    QList<QTreeWidgetItem *> todo;
                    for (int k = 0; k < ci->childCount(); ++k)
                        todo << ci->child(k);
                    while (!todo.isEmpty())
                    {
                        QTreeWidgetItem *under = todo.takeFirst();
                        for (int c = 0; c < TreeColumnCount; ++c)
                            under->setForeground(c, skipGrey);
                        for (int k = 0; k < under->childCount(); ++k)
                            todo << under->child(k);
                    }
                }
            };
            // Q190: a list's song sections, each a row its cues fold under.
            const QList<Section> sections = list.looks ? QList<Section>() : m_st->sections(list.id);
            QTreeWidgetItem *sectionItem = nullptr;
            for (int i = 0; i < list.cues.count(); ++i)
            {
                const int si = sectionOfIndex(sections, i);
                if (si >= 0 && sections.at(si).first == i)
                {
                    const Section &sec = sections.at(si);
                    sectionItem = new QTreeWidgetItem(li);
                    sectionItem->setText(0, sectionTitle(sec));
                    sectionItem->setFont(0, boldFont);
                    sectionItem->setData(0, SpannedRole, true);     // set in the view (patchRows())
                    sectionItem->setData(0, KindRole, SectionNode);
                    sectionItem->setData(0, IdRole, list.id);
                    sectionItem->setData(0, SectionRole, sectionRole(sec));
                    songItems.insert(QStringLiteral("%1:%2").arg(list.id).arg(sectionRole(sec)), sectionItem);
                    sectionItem->setToolTip(0, tr("A song section: its cues fold under it. Select it to name it "
                                                  "or start it with Block; + Cue adds a cue at its end."));
                }
                else if (si < 0)
                    sectionItem = nullptr;
                addCue(list, i, resolved, list.looks ? hitGroupFor(list.cues.at(i), list.id) : sectionItem);
            }
        }
    }
    // The hits for everywhere: last, after the productions.
    if (globalHits != nullptr)
        fresh->addChild(fresh->takeChild(fresh->indexOfChild(globalHits)));
    /* The rows' marks on the new rows, before they meet the view: a row
       whose marks are as they were is then the same row, not drawn again
       (and marks set in the view had it measure each row). */
    applyBackwashMarksIn(fresh);
    refreshFollowBadgesIn(fresh);
    applyNoteMarksIn(fresh);
    // The rows on screen now: only they are compared, to draw again those
    // that changed (finding any row's place is a walk of the rows above).
    m_onScreen.clear();
    for (QTreeWidgetItem *row = m_tree->itemAt(0, 0); row != nullptr; row = m_tree->itemBelow(row))
    {
        m_onScreen.insert(row);
        if (m_tree->visualItemRect(row).bottom() >= m_tree->viewport()->height())
            break;
    }
    /* Nothing current or selected while the rows change: removing the
       current row has the view make its neighbour current and selected,
       unseen by the page and the Control Map, so a second Delete took a
       cue nobody picked (review, 2026-12-19). The selection is put back
       below, as when the tree was cleared and built again. */
    m_tree->selectionModel()->clear();
    patchRows(m_tree->invisibleRootItem(), fresh);
    m_onScreen.clear();

    /* Open what is to be open, fold the rest: a row kept from before is
       mostly as it was (m_expanded is what was open), a new one folded.
       Only a row with rows under it: each setExpanded() finds the row's
       place among its siblings (a walk of them), and calling it on every
       row -- the hundreds of layer rows of a long list -- cost a tenth of
       an undo's rebuild on CoupDeGras (2026-12-18). */
    for (QTreeWidgetItem *item : treeRows(nullptr))
    {
        const int kind = item->data(0, KindRole).toInt();
        if (kind == SectionNode && item->isFirstColumnSpanned() != item->data(0, SpannedRole).toBool())
            item->setFirstColumnSpanned(item->data(0, SpannedRole).toBool());
        if (item->childCount() == 0)
        {
            /* Nothing to open yet, but a list that is empty on the first
               build still counts as open, so its first cue shows
               (saveExpanded() keeps a row with no rows as it was). */
            const quint32 id = item->data(0, IdRole).toUInt();
            if (first && (kind == ProductionNode || kind == ListNode) && !m_expanded.contains(id))
                m_expanded << id;
            continue;
        }
        bool open = false;
        if (kind == HitsNode)
            open = true;
        else if (kind == LookFolderNode || kind == SectionNode)
            open = !m_collapsedFolders.contains(QStringLiteral("%1:%2")
                                                .arg(item->data(0, IdRole).toUInt())
                                                .arg(item->data(0, kind == SectionNode ? SectionRole
                                                                                       : FolderRole)
                                                     .toString()));
        else if (first)
            open = kind == ProductionNode || kind == ListNode;
        else
            open = m_expanded.contains(item->data(0, IdRole).toUInt()) && kind != TrackedLayerNode;
        if (item->isExpanded() != open)
            item->setExpanded(open);
    }

    if (selSection)
    {
        // A song section by its key (Q190); gone (renumbered away): its list.
        QTreeWidgetItem *found = findItem(selId, invalidId());
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->data(0, KindRole).toInt() == SectionNode && (*it)->data(0, IdRole).toUInt() == selId
                && (*it)->data(0, SectionRole).toString() == selSectionKey)
            {
                found = *it;
                break;
            }
        if (found != nullptr)
            m_tree->setCurrentItem(found, 0, kSelectOnly);
    }
    else if (selFolder)
    {
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->data(0, KindRole).toInt() == LookFolderNode && (*it)->data(0, IdRole).toUInt() == selId
                && (*it)->data(0, FolderRole).toString() == selFolderPath)
            {
                m_tree->setCurrentItem(*it, 0, kSelectOnly);
                break;
            }
    }
    else if (selMove)
    {
        QTreeWidgetItem *found = findMove(selCue, selMoved);
        if (found == nullptr)
            found = findItem(selCue, invalidId());      // deleted: its cue
        if (found != nullptr)
            m_tree->setCurrentItem(found, 0, kSelectOnly);
    }
    else if (selTracked)
    {
        QTreeWidgetItem *found = nullptr;
        for (QTreeWidgetItemIterator it(m_tree); *it && found == nullptr; ++it)
        {
            const int kind = (*it)->data(0, KindRole).toInt();
            if ((kind != TrackedLayerNode && kind != LayerNode) || (*it)->data(0, CueRole).toUInt() != selCue)
                continue;
            if (kind == TrackedLayerNode && (*it)->data(0, TargetRole).toString() == selTarget)
                found = *it;
            if (kind == LayerNode)
                if (const Cue *c = m_st->cue(selCue))
                    if (const Layer *l = c->layer((*it)->data(0, IdRole).toUInt()))
                        if (l->target.signature() == selTarget)
                            found = *it;
        }
        if (found == nullptr)
            found = findItem(selCue, invalidId());
        if (found != nullptr)
            m_tree->setCurrentItem(found, 0, kSelectOnly);
    }
    else if (selId != invalidId())
    {
        if (QTreeWidgetItem *item = findItem(selId, selCue))
            m_tree->setCurrentItem(item, 0, kSelectOnly);
    }
    for (const QPair<quint32, quint32> &sel : alsoSelected)
        if (QTreeWidgetItem *item = findItem(sel.first, sel.second))
            item->setSelected(true);
    measureInfoColumn();
    fitTreeColumns();          // the info column follows what is in it
    if (m_searching)
        applyTreeSearch();     // a rebuilt tree is narrowed again (the same text)
    updateNeedsWorkBar();
    m_reloading = false;
    updatePrompt();            // a name on it may be another now
}

bool ShowTreeView::selectNode(quint32 id, quint32 cueId)
{
    QTreeWidgetItem *item = findItem(id, cueId);
    if (item == nullptr)
        return false;
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    m_tree->setCurrentItem(item, 0, kSelectOnly);
    return true;
}

void ShowTreeView::selectPlace(const ShowTreeCommand::Context &context)
{
    // Its layers, else its cues.
    if (context.layer != invalidId() && selectNode(context.layer, context.cue))
    {
        for (const QPair<quint32, quint32> &l : context.layers)
            if (QTreeWidgetItem *item = findItem(l.second, l.first))
                item->setSelected(true);
        return;
    }
    if (context.cues.count() > 1)
        selectCues(context.cues);
    if (context.cue != invalidId() && (context.cues.count() > 1 || selectNode(context.cue)))
        return;
    if (selectSong(context.list, context.section))
        return;
    if (context.list != invalidId() && selectNode(context.list))
        return;
    if (context.production != invalidId() && selectNode(context.production))
        return;
    // The top: no row, so none is current when its page is asked for.
    m_tree->setCurrentItem(nullptr, 0, QItemSelectionModel::NoUpdate);
    m_tree->clearSelection();
    updatePrompt();
}

QTreeWidgetItem *ShowTreeView::songItem(quint32 list, const QString &song) const
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == SectionNode && (*it)->data(0, IdRole).toUInt() == list
            && (*it)->data(0, SectionRole).toString() == song)
            return *it;
    return nullptr;
}

bool ShowTreeView::selectSong(quint32 list, const QString &song)
{
    QTreeWidgetItem *item = song.isEmpty() ? nullptr : songItem(list, song);
    if (item == nullptr)
        return false;
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    m_tree->setCurrentItem(item, 0, kSelectOnly);
    return true;
}

void ShowTreeView::foldPlace(const ShowTreeCommand::Result &r)
{
    if (r.fold == ShowTreeCommand::Result::AsItIs)
        return;
    const bool open = r.fold == ShowTreeCommand::Result::Opened;
    const ShowTreeCommand::Dir &at = r.foldAt;
    QList<QTreeWidgetItem *> rows;
    if (at.isTop())
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            rows << m_tree->topLevelItem(i);
    else if (!at.layers.isEmpty())
        for (const QPair<quint32, quint32> &l : at.layers)
            rows << findItem(l.second, l.first);
    else if (!at.cues.isEmpty())
        for (quint32 id : at.cues)
            rows << findItem(id, invalidId());
    else
        rows << (!at.song.isEmpty() ? songItem(at.list, at.song)
                                    : findItem(at.list != invalidId() ? at.list : at.production, invalidId()));
    rows.removeAll(nullptr);
    // The top opens nothing: its rows show already.
    for (QTreeWidgetItem *row : std::as_const(rows))
        if (!open || !at.isTop())
            row->setExpanded(open);
    saveExpanded();
    if (!rows.isEmpty() && !at.isTop())
        showInMiddle(rows.first(), open);
    if (at.layers.isEmpty() && at.cues.count() == 1 && at.cues.first() == currentCueId())
    {
        m_cueLayersPeek = at.cues.first();
        m_cueLayersFold->peek(open);
        showCueLayers();
    }
}

void ShowTreeView::showInMiddle(QTreeWidgetItem *row, bool withBelow)
{
    // The middle half of the view: a row in it stays put, so a line typed
    // about its neighbour doesn't move the tree.
    const int height = m_tree->viewport()->height();
    const int top = height / 4, bottom = height - height / 4;
    QRect at = m_tree->visualItemRect(row);
    if (at.isEmpty())
        return;                 // narrowed away by the search
    if (at.top() < top || at.bottom() > bottom)
        m_tree->scrollToItem(row, QAbstractItemView::PositionAtCenter);
    if (!withBelow || row->childCount() == 0)
        return;
    // What it opened: up as far as it takes to show it, the row still there.
    const QTreeWidgetItem *last = row->child(row->childCount() - 1);
    QScrollBar *bar = m_tree->verticalScrollBar();
    const int step = m_tree->verticalScrollMode() == QAbstractItemView::ScrollPerItem ? 1 : at.height();
    while (m_tree->visualItemRect(last).bottom() > height && bar->value() < bar->maximum()
           && m_tree->visualItemRect(row).top() - at.height() >= top)
        bar->setValue(bar->value() + step);
}

void ShowTreeView::updatePrompt()
{
    if (m_prompt == nullptr || m_commander == nullptr)
        return;
    const ShowTreeCommand::Dir dir = m_commander->dirOf(placeContext());
    const QStringList names = m_commander->pathNames(dir);
    QStringList title = names;
    // In its own window the tree may be out of sight: the cue by its name too.
    const Cue *cue = CommandTerminal::place() == CommandTerminal::OwnWindow && dir.cues.count() == 1 && !m_st.isNull()
                         ? m_st->cue(dir.cues.first()) : nullptr;
    const int at = int(names.count()) - (dir.layers.isEmpty() ? 1 : 2);
    if (cue != nullptr && at >= 0 && !title.at(at).contains(cue->name))
        title[at] += QLatin1Char(' ') + cue->name;
    if (!title.isEmpty() && !m_lightsNamed.isEmpty())
        title.last() += QStringLiteral(" · ") + m_lightsNamed;
    m_terminal->setPath(names, title);
    m_prompt->setLights(m_lightsNamed);
}

ShowTreeView::NodeKind ShowTreeView::currentKind() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    return item == nullptr ? NoNode : NodeKind(item->data(0, KindRole).toInt());
}

quint32 ShowTreeView::currentId() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    return item == nullptr ? invalidId() : item->data(0, IdRole).toUInt();
}

quint32 ShowTreeView::currentCueId() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    if (item == nullptr)
        return invalidId();
    const int kind = item->data(0, KindRole).toInt();
    if (kind == CueNode)
        return item->data(0, IdRole).toUInt();
    if (kind == LayerNode || kind == TrackedLayerNode || kind == MoveNode)
        return item->data(0, CueRole).toUInt();
    return invalidId();
}

void ShowTreeView::clearCommandError()
{
    if (!m_commandMsgError || m_commandMsg == nullptr)
        return;
    m_commandMsgError = false;
    if (m_commandMsgTimer != nullptr)
        m_commandMsgTimer->stop();
    m_terminal->settle();
    QPalette pal = m_commandMsg->palette();
    pal.setColor(QPalette::WindowText, palette().color(QPalette::WindowText));
    m_commandMsg->setPalette(pal);
}

/* What the selection is on: enough to tell that it moved. */
QList<quint64> ShowTreeView::selectedRows() const
{
    QList<quint64> out;
    for (const QTreeWidgetItem *it : m_tree->selectedItems())
        out << (quint64(it->data(0, KindRole).toInt()) << 32 | it->data(0, IdRole).toUInt())
            << qHash(it->data(0, CueRole).toUInt(), qHash(it->data(0, SectionRole).toString()));
    return out;
}

/* A line's answer is about the rows it ran on, or went to. Moving on with
   the mouse or the arrows leaves it behind (in the record): it stood over
   the line for as long as nothing else was typed, about a cue no longer
   selected. Said at once, never later: what lets go of something because
   the selection moved says so after this. */
void ShowTreeView::dropPassedAnswer()
{
    const QList<quint64> rows = selectedRows();
    if (m_inCommand)
    {
        m_answerRows = rows;            // the line's own move: its answer goes with it
        return;
    }
    // Still asked, or offered in the line to run; "Or type:" is the edit's,
    // and goes with the next one.
    if (rows == m_answerRows || m_commander->isAsking() || !m_typedLine.isEmpty()
        || (!m_suggestedFrom.isNull() && m_command->text() == m_suggestedLine))
        return;
#ifdef QLC_AI_ASSIST
    if (const AiAssist *ai = AiAssist::instance())
        if (m_ai != nullptr && (ai->hasProposal() || ai->isBusy()))
            return;
#endif
    m_terminal->settle();
}

void ShowTreeView::clearCommandOutput()
{
    // What waits for an answer stays: a copy's question, and AI Assist's
    // changes to apply, or its answer on the way.
    if (m_commander->isAsking())
        return;
#ifdef QLC_AI_ASSIST
    if (const AiAssist *ai = AiAssist::instance())
        if (m_ai != nullptr && (ai->hasProposal() || ai->isBusy()))
            return;
#endif
    m_commandHelp->hide();
    m_terminal->clearRecord();
    m_commandMsgError = true;
    clearCommandError();
}

void ShowTreeView::forgetCommandAnswer()
{
    m_commander->dropQuestion();
    showCommandAsking();
    m_typedPending = false;
    m_typedBefore.clear();
    m_typedSaid.clear();
    m_typedLine.clear();
    m_reached.clear();
    m_reachedFrom.clear();
    m_reachedByLine = false;
    m_suggestedFrom.clear();
#ifdef QLC_AI_ASSIST
    if (AiAssist *ai = AiAssist::instance())
    {
        ai->cancel();
        ai->discard();
    }
#endif
    m_terminal->closeHelp();
#ifdef QLC_AI_ASSIST
    if (m_ai != nullptr)
        m_ai->closeAnswer();
#endif
    clearCommandError();
    m_terminal->settle();
}

void ShowTreeView::noteEdit(const QList<ShowTree::Production> &before)
{
    // A typed line says itself what it did.
    if (m_inCommand || m_typedPending || !isCommandLineVisible())
        return;
    m_typedPending = true;
    m_typedBefore = before;
    saySoon();
}

void ShowTreeView::noteReached()
{
    for (quint32 id : m_st->lastBakeChanged())
        if (!m_reached.contains(id))
            m_reached << id;
    m_reachedByLine = m_inCommand;
    saySoon();
}

void ShowTreeView::saySoon()
{
    // Once it is all done: what it made may still be selected, and a typed
    // line answers after its change.
    if (m_sayPending)
        return;
    m_sayPending = true;
    QTimer::singleShot(0, this, &ShowTreeView::sayEdit);
}

QString ShowTreeView::reachedWords(QStringList *names)
{
    const QList<Production> was = std::exchange(m_reachedFrom, m_st->productions());
    const QList<quint32> since = std::exchange(m_reached, {});
    // Seen by nobody, and old when they are back here.
    if (since.isEmpty() || !m_terminal->isVisible())
        return QString();
    // A palette's change is no cue's own: the one it was opened from is known.
    const quint32 at = currentCueId();
    const QList<quint32> known = selectedCues() + (m_reachedByLine ? m_commander->namedCues() : QList<quint32>());
    int cues = 0, hits = 0;
    QList<QPair<QString, QString>> found;       // number, label
    for (quint32 id : m_commander->cuesReached(was, since))
    {
        const CueList *l = m_st->listOfCue(id);
        if (l == nullptr || id == at || known.contains(id))
            continue;
        ++(l->looks ? hits : cues);
        found << qMakePair(m_st->cueNumber(*l, l->indexOf(id)), m_st->cueLabel(*l, l->indexOf(id)));
    }
    // As the tree has them: a sub-cue after its cue.
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        return ShowTree::compareCueNumbers(a.first, b.first) < 0;
    });
    for (const auto &f : std::as_const(found))
        *names << f.second;
    if (names->isEmpty())
        return QString();
    const bool also = at != invalidId();
    if (names->count() == 1)
        return (also ? tr("Also changed %1") : tr("Changed %1")).arg(names->first());
    const QString hitWords = hits == 1 ? tr("1 hit") : tr("%1 hits").arg(hits);
    const QString cueWords = also ? (cues == 1 ? tr("1 other cue") : tr("%1 other cues").arg(cues))
                                  : (cues == 1 ? tr("1 cue") : tr("%1 cues").arg(cues));
    return (also ? tr("Also changed %1") : tr("Changed %1"))
        .arg(cues == 0 ? hitWords : hits == 0 ? cueWords : tr("%1 and %2").arg(cueWords, hitWords));
}

bool ShowTreeView::isCommandRowTaken() const
{
#ifdef QLC_AI_ASSIST
    if (const AiAssist *ai = AiAssist::instance())
        if (m_ai != nullptr && (ai->hasProposal() || ai->isBusy()))
            return true;
#endif
    return m_commander->isAsking() || (!m_suggestedFrom.isEmpty() && m_command->text() == m_suggestedLine);
}

void ShowTreeView::sayEdit()
{
    m_sayPending = false;
    QStringList names;
    const QString reached = reachedWords(&names);
    const bool byLine = std::exchange(m_reachedByLine, false);
    const QList<Production> was = std::exchange(m_typedBefore, {});
    const QString said = std::exchange(m_typedSaid, QString());
    const bool edited = std::exchange(m_typedPending, false) && isCommandLineVisible();

    // As the row has it: words, unless what they join or name reads as HTML.
    auto html = [](const QString &text) { return Qt::mightBeRichText(text); };
    m_commandMsg->setToolTip(QString());
    m_reachedText = html(reached) ? reached.toHtmlEscaped() : reached;
    if (!reached.isEmpty())
    {
        // One to a line, and why it is them.
        const int most = 25;
        QString all = names.mid(0, most).join(QLatin1Char('\n'));
        if (names.count() > most)
            all += QLatin1Char('\n') + tr("+%1 more").arg(names.count() - most);
        all += QStringLiteral("\n\n") + tr("They track from what changed, include it or use it.");
        m_commandMsg->setToolTip(QStringLiteral("<p style='white-space:pre'>%1</p>").arg(all.toHtmlEscaped()));
    }
    if (byLine)
    {
        // On the end of what the line answered.
        const QString answer = m_commandMsg->text();
        if (reached.isEmpty() || m_commandMsgError || isCommandRowTaken())
            return;
        // "it tracks on into 1.0.5": that one is said.
        if (names.count() == 1
            && answer.contains(QStringLiteral("into %1").arg(names.first().section(QLatin1Char(' '), 0, 0))))
            return;
        if (!answer.isEmpty())
        {
            QString both = QStringLiteral("%1 · %2").arg(answer, reached);
            if (html(answer) || html(reached))
            {
                m_reachedText = reached.toHtmlEscaped();
                both = QStringLiteral("<span>%1 · %2</span>").arg(html(answer) ? answer : answer.toHtmlEscaped(), m_reachedText);
            }
            if (m_typedText == answer)
                m_typedText = both;
            m_commandMsg->setText(both);
            return;
        }
    }
    else if (edited && !m_commander->isAsking()
             && showTyped(said.isEmpty() ? m_commander->typedChange(was, commandContext()) : said, reached))
    {
        m_reachedText = reached.toHtmlEscaped();        // it has a link beside it
        return;
    }
    clearTyped();
    if (reached.isEmpty() || isCommandRowTaken())
        return;
    clearCommandError();
    m_terminal->settle();
    m_typedText = html(reached) ? QStringLiteral("<span>%1</span>").arg(m_reachedText) : reached;
    m_commandMsg->setText(m_typedText);
    m_commandMsgError = true;           // it goes by itself, as an error does
    m_commandMsgTimer->start();
}

void ShowTreeView::saySelected(const QString &line)
{
    // Only the edit just made: with none, or typed, there is no line to come.
    if (m_typedPending)
        m_typedSaid = line;
}

QString ShowTreeView::renumberWords(int first, int start, int step)
{
    return (start == first ? QString() : QStringLiteral(" from %1").arg(start))
           + (step == 1 ? QString() : QStringLiteral(" step %1").arg(step));
}

bool ShowTreeView::showTyped(const QString &line, const QString &did)
{
    // Not a word this level (or this show) leaves out.
    if (line.isEmpty() || ShowTreeCommand::levelHides(line.section(QLatin1Char(' '), 0, 0))
        || (line.startsWith(QLatin1String("blocking ")) && !ShowFeatures::isOn(ShowFeatures::Blocking)))
        return false;
    clearCommandError();
    m_terminal->settle();
    const QString link = QStringLiteral("<a href=\"typed:%1\">%1</a>").arg(line.toHtmlEscaped());
    m_typedText = did.isEmpty() ? tr("Or type: %1").arg(link) : tr("%1. Or type: %2").arg(did.toHtmlEscaped(), link);
    m_commandMsg->setText(m_typedText);
    m_typedLine = line;
    return true;
}

void ShowTreeView::clearTyped()
{
    m_typedLine.clear();
    // Not what has been said there since.
    if (!m_typedText.isEmpty() && m_commandMsg->text() == m_typedText)
        m_commandMsg->clear();
    m_typedText.clear();
}

void ShowTreeView::slotTreeSelectionChanged()
{
    if (m_reloading)
        return;
    if (m_needsWorkOnly && noteNeedsWorkSelection())
        applyTreeSearch();
    clearCommandError();
    dropPassedAnswer();
    leavePalettePage();
#ifdef QLC_AI_ASSIST
    // An answer of AI Assist's was about where they were.
    if (m_ai != nullptr)
    {
        m_terminal->keepAnswer();
        m_ai->selectionMoved();
    }
#endif
    updatePrompt();
    // What is selected arms its computer keys in Design (the Control Map):
    // a list, a cue (a layer's row: its cue), a hit.
    {
        QList<ControlMap::Target> armed;
        QList<ControlMap::Place> songs;
        for (QTreeWidgetItem *it : m_tree->selectedItems())
        {
            const int kind = it->data(0, KindRole).toInt();
            quint32 cueId = invalidId();
            if (kind == ListNode)
                armed << ControlMap::cueList(it->data(0, IdRole).toUInt());
            else if (kind == SectionNode && !m_st->isLooks(it->data(0, IdRole).toUInt()))
                songs << ControlMap::inSong(it->data(0, IdRole).toUInt(), it->data(0, SectionRole).toString());
            else if (kind == CueNode)
                cueId = it->data(0, IdRole).toUInt();
            else if (kind == LayerNode || kind == TrackedLayerNode || kind == MoveNode)
                cueId = it->data(0, CueRole).toUInt();
            const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
            if (list != nullptr)
                armed << (list->looks ? ControlMap::hit(cueId) : ControlMap::cue(cueId));
        }
        m_doc->controlMap()->setSelectedTargets(armed);
        // A song's section row arms its song's triggers in Design (Q422).
        m_doc->controlMap()->setSelectedSongs(songs);
    }
    // The command line says what the selected layer holds.
    {
        QString holds;
        if (currentKind() == LayerNode)
            if (const Cue *c = m_st->cue(currentCueId()))
                if (const Layer *l = c->layer(currentId()))
                    // Its name is in the prompt.
                    holds = tr("%1 — e.g. colour Blue").arg(m_st->targetContents(l->target));
        const QString placeholder = holds.isEmpty()
                ? tr("Type a command, e.g. Towers colour Blue dimmer 45, or help")
                : holds;
        m_commandPlaceholder = placeholder;
        showCommandAsking();
    }
    selectLayersLights();
    updateInspector();
    updateButtons();
    // Rehearsal: a click never puts anything on stage, a soloed layer neither.
    m_st->holdPicksOffStage(currentCueId());
    // Another cue selected is a pick: the latest action wins (a hold by a
    // GO lets go). The same one again -- a rebuild, a page put back -- is
    // not.
    const quint32 picked = currentCueId();
    if (picked != invalidId() && picked != m_usageCue && !m_libraryDropping)
        releaseLibraryOrder(picked);
    if (picked != invalidId() && (m_selectedBefore.isEmpty() || m_selectedBefore.last() != picked))
    {
        m_selectedBefore.removeAll(picked);
        m_selectedBefore << picked;
        if (m_selectedBefore.count() > 20)
            m_selectedBefore.removeFirst();
    }
    // Off the cue, to its song say: what was tried on it goes, as with another cue.
    if (picked == invalidId() && m_st->isTrying() && !m_st->isReadingTry())
        m_st->dropTry();
    const bool isPick = isVisible() && picked != invalidId() && picked != m_lastPickedCue;
    m_lastPickedCue = picked;
    if (isPick)
    {
        m_previewStopped = false;       // another cue picked plays (Stop was for the one before)
        m_st->startListAt(picked);      // Design: and a stopped list starts there on GO
    }
    bool pickNow = false;
    if (isPick && !isWorkbenchDocked())
    {
        if (m_screensOnly)
            m_st->markEdited(picked);   // C: the rig views follow; the stage doesn't
        else
            pickNow = true;             // in syncPreview(): one start, not a pick and a preview
    }
    syncPreview(pickNow);
    if (currentListId() != m_libraryList || currentSectionKey() != m_librarySection)
        m_libraryTimer->start();
    workbenchFollowTree();
    if (isPick && isWorkbenchDocked())
        if (Workbench *bench = dockedWorkbench())
            bench->playPicked();
    // A layer with no lights to pick (a function's): the ones picked before
    // on the plot are not what the line is about now.
    if (currentKind() == LayerNode || currentKind() == TrackedLayerNode)
        letGoOfLights();
}

/* The layer picked in the tree is what Highlight, Flash and Park work on, as
   the page beside it says (a docked Workbench does this for its own rows).
   A cue, song or list picked leaves the selection as it is. Design only: in
   a run the selection belongs to whoever is steering lights. */
void ShowTreeView::selectLayersLights()
{
    QStringList picked;
    QList<quint32> fixtures;
    for (QTreeWidgetItem *it : m_tree->selectedItems())
    {
        const int kind = it->data(0, KindRole).toInt();
        if (kind != LayerNode && kind != TrackedLayerNode)
            continue;
        const quint32 cueId = it->data(0, CueRole).toUInt();
        const quint32 layerId = it->data(0, IdRole).toUInt();
        // A tracked row has the id of the layer that set it, in its own cue.
        const CueList *list = m_st->listOfCue(cueId);
        const Cue *cue = m_st->cue(cueId);
        const Layer *own = kind == LayerNode && cue != nullptr ? cue->layer(layerId) : nullptr;
        Target target;
        if (own != nullptr)
            target = own->target;
        else if (kind == TrackedLayerNode && list != nullptr)
        {
            const QString signature = it->data(0, TargetRole).toString();
            const QList<ResolvedCue> resolved = resolvedOf(*list);
            const int at = list->indexOf(cueId);
            if (at >= 0 && at < resolved.count())
                for (const ResolvedLayer &rl : resolved.at(at).layers)
                    if (rl.target.signature() == signature)
                        target = rl.target;
        }
        picked << QStringLiteral("%1/%2/%3").arg(cueId).arg(kind).arg(layerId);
        for (quint32 fid : m_st->targetFixtures(target))
            if (!fixtures.contains(fid))
                fixtures << fid;
    }
    // The same rows again (a rebuild, an undo): lights picked since then on
    // the plot or a board stay picked.
    if (picked == m_lightsOfLayers)
        return;
    m_lightsOfLayers = picked;
    ProgrammerController *pc = m_doc->programmer();
    if (fixtures.isEmpty() || pc == nullptr || m_doc->mode() != Doc::Design || isWorkbenchDocked())
        return;
    // A Highlight left on follows to the next lights, never into a hazard or
    // stage machinery by a click in a list: it goes off instead.
    if (pc->isHighlightActive())
        for (quint32 fid : std::as_const(fixtures))
        {
            const Fixture *fx = m_doc->fixture(fid);
            if (FixtureRest::isHazard(fx) || FixtureRest::freezesOnStop(fx))
            {
                pc->setHighlightActive(false);
                break;
            }
        }
    pc->setProgrammerSelection(fixtures, ProgrammerController::PickedInTree);
}

void ShowTreeView::listWentToStart(quint32 chaserId)
{
    // Shift + Back in Design moves the tree too; a list playing plays on.
    const Function *f = m_doc->function(chaserId);
    quint32 listId = invalidId();
    if (m_doc->mode() == Doc::Operate || f == nullptr || f->isRunning()
        || m_st->productionOfChaser(chaserId, &listId) == invalidId())
        return;
    const quint32 first = m_st->cueOfStep(listId, m_doc->showControl()->standbyStep(qobject_cast<const Chaser *>(f)));
    if (first == invalidId())
        return;
    if (m_st->stopHeld())
        m_lastPickedCue = first;        // after Stop All it only moves: the stage stays off
    selectNode(first);
}

void ShowTreeView::pickCurrentCue()
{
    const quint32 cueId = currentCueId();
    if (cueId == invalidId() || m_doc->isLocked())
        return;
    m_lastPickedCue = cueId;
    if (Workbench *bench = isWorkbenchDocked() ? dockedWorkbench() : nullptr)
        bench->playPicked();
    else if (m_screensOnly)
        m_st->markEdited(cueId);
    else
        m_st->pickCue(cueId);
}

QString ShowTreeView::sectionKey(quint32 listId, const ShowTree::Section &s)
{
    return QStringLiteral("%1:%2").arg(listId).arg(sectionRole(s));
}

QString ShowTreeView::currentSectionKey() const
{
    ShowTree::Section sec;
    const quint32 listId = currentListId();
    return listId != invalidId() && currentSection(&sec) ? sectionKey(listId, sec) : QString();
}

quint32 ShowTreeView::currentListId() const
{
    if (currentKind() == ListNode || currentKind() == LookFolderNode || currentKind() == SectionNode
        || currentKind() == HitsNode)
        return currentId();
    const quint32 cueId = currentCueId();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    return list == nullptr ? invalidId() : list->id;
}

/****************************************************************************
 * Preview
 ****************************************************************************/

void ShowTreeView::showEvent(QShowEvent *ev)
{
    // W6: the Library is this tab's again (Build lent it while it showed).
    returnLibrary();
    QWidget::showEvent(ev);
    syncPreview();
    if (m_liveTimer != nullptr)
    {
        refreshLiveCues();
        m_liveTimer->start();
    }
    // W3: docked when the tab was left: docked again.
    if (m_wb != nullptr)
        QTimer::singleShot(0, this, [this]() {
            if (isVisible())
                resumeWorkbench();
        });
    // Its window comes after the app's.
    if (m_terminalLater)
        QTimer::singleShot(0, this, &ShowTreeView::openTerminalAsLeft);
}

void ShowTreeView::hideEvent(QHideEvent *ev)
{
    // Don't leave a cue on the rig when the tab is left (unless the Doc,
    // and the preview with it, is already gone).
    // A jump that only looks (PreviewKeep) leaves it playing.
    if (!m_st.isNull() && !PreviewKeep::active())
        m_st->stopPreview();
    // W3: Build gets its Workbench back while the tab is away.
    suspendWorkbench();
    if (m_liveTimer != nullptr)
        m_liveTimer->stop();
    QWidget::hideEvent(ev);
}

void ShowTreeView::changeEvent(QEvent *ev)
{
    QWidget::changeEvent(ev);
    if (ev->type() == QEvent::PaletteChange || ev->type() == QEvent::StyleChange)
    {
        // The tree's greys (skipped cues, carried-in layers) are the
        // theme's: taken again, once the change is through. One theme change
        // sends several of these events: one rebuild for all of them.
        if (m_restyleQueued)
            return;
        m_restyleQueued = true;
        QTimer::singleShot(0, this, [this]() {
            m_restyleQueued = false;
            if (m_st != nullptr && m_tree != nullptr && !m_renaming && !m_reloading)
                buildTree();
        });
    }
}

void ShowTreeView::syncPreview(bool pick)
{
    // A cue, or a layer in one, plays that cue; the controller decides
    // whether it may (Design mode, its list not running for real).
    // W3: docked, the Workbench plays the cue (in context, or Solo).
    if (isWorkbenchDocked())
    {
        syncSolo(invalidId());          // the Workbench has its own Solo
        slotPreviewChanged();
        return;
    }
    const quint32 cueId = currentCueId();
    // Solo first: the cue then starts as only its layer, no flash of the rest.
    syncSolo(isVisible() ? cueId : invalidId());
    if (!isVisible() || cueId == invalidId() || m_previewStopped || m_screensOnly)
        m_st->stopPreview();
    else if (pick)
        m_st->pickCue(cueId);       // a pick and its preview are one (it was both: the curtains worked out twice)
    else
        m_st->previewCue(cueId);
    slotPreviewChanged();
}

QString ShowTreeView::previewText() const
{
    const quint32 cueId = m_st->previewedCue();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    QString cue = list == nullptr ? QString() : m_st->cueLabel(*list, list->indexOf(cueId));
    // A hit is shown over the cue that is up under it.
    const quint32 underId = m_st->previewUnderCue();
    const CueList *ul = m_st->listOfCue(underId);
    const QString underCue = ul == nullptr ? QString() : m_st->cueLabel(*ul, ul->indexOf(underId));
    // Picked, it is not on until it is fired.
    if (m_st->isPreviewOnStage() && m_st->previewsUnfiredHit() && !m_st->firedHits().contains(cueId))
        return underCue.isEmpty() ? tr("▶ On the rig: nothing. %1 is not fired: fire it, or Solo to see it").arg(cue)
                                  : tr("▶ On the rig: %1. %2 is not fired: fire it, or Solo to see it").arg(underCue, cue);
    if (ul != nullptr)
        cue = tr("%1 over %2").arg(cue, underCue);
    // A skipped cue plays when picked, as a jump to it does (GO passes over it).
    if (m_st->isCueSkipped(cueId))
        cue = tr("%1 (skipped: GO passes over it; played as picked)").arg(cue);
    switch (m_st->previewState())
    {
        case ShowTreeController::PreviewState::Playing:
        {
            // Design: what is in edit is all that shows; a list running for
            // real keeps going, held off stage, and comes back when the
            // preview stops (ShowTreeController::runHeldOffStage).
            const QStringList running = m_st->listsRunning();
            if (!running.isEmpty())
                return tr("▶ On the rig: %1 (%2 runs on, unseen)").arg(cue, running.join(", "));
            return tr("▶ On the rig: %1").arg(cue);
        }
        case ShowTreeController::PreviewState::Dark:
            return tr("▶ On the rig: %1 (plays nothing yet)").arg(cue);
        case ShowTreeController::PreviewState::NotDesign:
            return OnView::blindOn(m_doc)
                       ? tr("Blind: the screens show this cue; changes reach the stage on its next GO")
                       : tr("Operate: changes to this cue reach the stage on its next GO");
        case ShowTreeController::PreviewState::Held:
        {
            if (m_st->stopHeld() && !m_st->picksStayOffStage())
                return tr("■ Stopped (STOP ALL). Click the cue or press Play to show %1.").arg(cue);
            if (m_st->picksStayOffStage() && m_st->listsRunning().isEmpty())
                return tr("■ Rehearsal: the show has the stage. Press Play to show %1.").arg(cue);
            // RC8: GO took the stage; selecting stays off it until Play.
            const QStringList running = m_st->listsRunning();
            if (running.isEmpty())
                return tr("■ Held — GO took the stage. Play to preview %1.").arg(cue);
            return tr("■ Held — %1 running. Play to preview %2 instead.").arg(running.join(", "), cue);
        }
        case ShowTreeController::PreviewState::Off:
        break;
    }
    return QString();
}

void ShowTreeView::slotPreviewChanged()
{
    // Play, beside the line, while a run holds the preview -- the docked
    // Workbench has its own.
    if (m_previewPlayAction != nullptr)
        m_previewPlayAction->setVisible(m_st->previewState() == ShowTreeController::PreviewState::Held
                                    && !isWorkbenchDocked());
    updatePageRig();
    markLiveRows();         // a hit fired over the cue in edit: its row at once
}

void ShowTreeView::updateButtons()
{
    const NodeKind kind = currentKind();
    m_newList->setEnabled(kind != NoNode);
    // In a Looks section, + Cue makes a look (R3).
    const bool looks = selectionInLooks();
    m_newCue->setText(looks ? tr("+ Hit") : tr("+ Cue"));
    m_newCue->setToolTip(looks ? tr("A new hit after the selected one, in its folder (%1)").arg(newCueKey())
                               : kind == SectionNode ? tr("A new cue at the end of this song, numbered for you (%1)").arg(newCueKey())
                               : tr("A new cue after the selected one, numbered for you (never renumbers) (%1)").arg(newCueKey()));
    m_newCue->setEnabled(kind == ListNode || kind == CueNode || kind == LayerNode
                         || kind == TrackedLayerNode || kind == MoveNode || kind == LookFolderNode || kind == HitsNode
                         || kind == SectionNode);
    m_addLayer->setEnabled(currentCueId() != invalidId());
    m_newHit->setEnabled(!m_st->productions().isEmpty());
    m_newSubCue->setEnabled(currentCueId() != invalidId() && !looks);
    m_newProductionAction->setVisible(m_st->productions().isEmpty());
    m_record->setEnabled(currentCueId() != invalidId() && !looks);
    m_delete->setEnabled(kind != NoNode && kind != TrackedLayerNode
                         && (kind != MoveNode || m_tree->currentItem()->data(0, OwnMoveRole).toBool()));
    m_merge->setEnabled(selectedLayers().count() > 1);
    // One history: the tree's steps and the palette steps (P-D14).
    m_undo->setEnabled(m_st->canUndoShared());
    m_redo->setEnabled(m_st->canRedoShared());
    m_undo->setToolTip(m_st->canUndoShared() ? tr("Undo %1 (⌘Z)").arg(m_st->sharedUndoText()) : tr("Nothing to undo"));
    m_redo->setToolTip(m_st->canRedoShared() ? tr("Redo %1 (⇧⌘Z)").arg(m_st->sharedRedoText())
                                             : tr("Nothing to redo"));
}

/****************************************************************************
 * Text
 ****************************************************************************/

QString ShowTreeView::paletteName(quint32 id) const
{
    const QLCPalette *p = m_doc->palette(id);
    if (p == nullptr)
        return tr("(missing)");
    return p->name().isEmpty() ? tr("(unnamed)") : p->name();
}

QString ShowTreeView::lookText(const Look &look) const
{
    if (look.none)
        return tr("%1 none").arg(keyLabel(look.key));
    if (!look.value.isEmpty())
        return isLineParamKey(look.key) ? tr("%1 %2").arg(keyLabel(look.key),
                                                         ShowTreeController::lineParamText(look.key, look.value))
                                        : look.value;
    QStringList names;
    for (quint32 p : look.palettes)
        names << paletteName(p);
    QString text = names.join(QStringLiteral(" + "));
    if (!look.own.isEmpty())
    {
        QStringList own;
        for (quint32 p : look.own)
            own << paletteName(p);
        text += tr(" in %1").arg(own.join(QStringLiteral(" + ")));
    }
    const QString timing = timingText(look);
    return timing.isEmpty() ? text : tr("%1 · %2").arg(text, timing);
}

QString ShowTreeView::rawPaletteText(const QLCPalette *p)
{
    if (p == nullptr || p->values().isEmpty())
        return QString();
    switch (p->type())
    {
        case QLCPalette::Dimmer:
            return tr("DMX %1").arg(p->intValue1());
        case QLCPalette::Color:
        {
            QString text = p->rgbValue().isValid() ? p->rgbValue().name(QColor::HexRgb).toUpper() : QString();
            const QColor w = p->wauvValue();
            if (w.isValid() && (w.red() || w.green() || w.blue()))
                text += tr(" W%1 A%2 UV%3").arg(w.red()).arg(w.green()).arg(w.blue());
            return text;
        }
        case QLCPalette::Pan:
        case QLCPalette::Tilt:
        case QLCPalette::Zoom:
            return tr("%1°").arg(double(p->floatValue1()), 0, 'g', 4);
        case QLCPalette::PanTilt:
            return p->values().count() < 2 ? QString()
                   : tr("pan %1°, tilt %2°").arg(p->values().at(0).toDouble(), 0, 'g', 4)
                                            .arg(p->values().at(1).toDouble(), 0, 'g', 4);
        default:
            return QString();
    }
}

QString ShowTreeView::rawLookText(const Look &look) const
{
    // Advanced only, and not in Classic QLC+ (which acts as Advanced for
    // its own tabs, not for this line).
    if (!ShowLevel::shown(QStringLiteral("values.rawbesidenames")) || !ShowLevel::instance()->applies())
        return QString();
    if (look.none || !look.value.isEmpty())
        return QString();       // a typed value is already its value
    QStringList raw;
    for (quint32 pid : look.palettes)
    {
        const QString r = rawPaletteText(m_doc->palette(pid));
        if (!r.isEmpty())
            raw << r;
    }
    return raw.join(QStringLiteral(" + "));
}

QString ShowTreeView::originText(const ResolvedValue &value) const
{
    // By the cue's own list: under a sub-cue, most come from the main one.
    return carriedOrigin(value.origin, value.fromCue);
}

/****************************************************************************
 * Inspector
 ****************************************************************************/

/* Whether Convert to tracking… has anything to try (cheap: the plan
   itself resolves the list many times over). */
static bool mayConvert(const CueList *list)
{
    if (list == nullptr || list->cues.count() < 2)
        return false;
    if (list->mode == ListMode::NonTracking)
        return true;
    for (const Cue &c : list->cues)
        if (c.mode == CueMode::Block || !c.includes.isEmpty())
            return true;
    return false;
}

uint ShowTreeView::holdOnPage(const Cue &c) const
{
    const uint ms = m_cueHold->value() < 0 ? Function::infiniteSpeed() : uint(qRound(m_cueHold->value() * 1000));
    // A hit made with no Hold keeps "none" as it is written: no change to undo.
    return ms == 0 && m_st->isLook(c.id) && ShowTreeController::hitHoldMs(c) == 0 ? c.hold : ms;
}

void ShowTreeView::showHoldOnPage(const Cue &c)
{
    // A hit's Hold is a time, 0 or more; a cue's may wait for GO.
    const bool hit = m_st->isLook(c.id);
    m_cueHold->setMinimum(hit ? 0 : -1);
    m_cueHold->setSpecialValueText(hit ? QString() : tr("∞ — waits for GO"));
    m_cueHold->setValue(hit ? ShowTreeController::hitHoldMs(c) / 1000.0 : int(c.hold) < 0 ? -1 : c.hold / 1000.0);
}

void ShowTreeView::syncCueFollow()
{
    if (m_cueFollowMode == nullptr)
        return;
    const bool was = m_inspectorUpdating;
    m_inspectorUpdating = true;
    const bool follow = m_cueHold->value() >= 0;
    m_cueFollowMode->setCurrentIndex(follow ? 1 : 0);
    m_cueFollowSecs->setEnabled(follow);
    m_cueFollowSecs->setValue(follow ? m_cueHold->value() : 0);
    m_inspectorUpdating = was;
}

bool ShowTreeView::commitPendingCueEdits()
{
    if (m_several != nullptr && !m_inspectorUpdating)
        m_several->commit();
    if (m_committingTimes || m_inspectorUpdating || m_pageCue == invalidId())
        return false;
    // What is typed and not yet read as a value counts too.
    for (QDoubleSpinBox *s : { m_cueFadeIn, m_cueFadeOut, m_cueHold, m_cueWait, m_cueFollowSecs })
        if (s != nullptr && s->hasFocus())
            s->interpretText();
    if (!m_cueTimesDirty && !m_cueWaitDirty)
        return false;
    const Cue *c = m_st->cue(m_pageCue);
    if (c == nullptr)
    {
        m_cueTimesDirty = m_cueWaitDirty = false;
        return false;
    }
    m_committingTimes = true;
    bool applied = false;
    const quint32 id = m_pageCue;
    const bool times = m_cueTimesDirty, wait = m_cueWaitDirty;
    m_cueTimesDirty = m_cueWaitDirty = false;
    if (times)
    {
        Cue cue = *c;
        cue.fadeIn = uint(qRound(m_cueFadeIn->value() * 1000));
        cue.fadeOut = uint(qRound(m_cueFadeOut->value() * 1000));
        cue.hold = holdOnPage(*c);
        if (cue.fadeIn != c->fadeIn || cue.fadeOut != c->fadeOut || cue.hold != c->hold)
            applied = m_st->setCue(cue);
    }
    if (wait)
        if (const Cue *sc = m_st->cue(id))
        {
            const uint ms = uint(qRound(m_cueWait->value() * 1000));
            const bool follow = m_cueAdvance->currentData().toInt() == 1;
            if (sc->wait != ms || sc->follow != follow)
                applied |= m_st->setSubCueFollow(id, follow, ms);
        }
    m_committingTimes = false;
    return applied;
}

void ShowTreeView::revertCueTimes()
{
    m_cueTimesDirty = m_cueWaitDirty = false;
    const Cue *c = m_st->cue(m_pageCue);
    if (c == nullptr)
        return;
    const bool was = m_inspectorUpdating;
    m_inspectorUpdating = true;
    m_cueFadeIn->setValue(c->fadeIn / 1000.0);
    m_cueFadeOut->setValue(c->fadeOut / 1000.0);
    showHoldOnPage(*c);
    syncCueFollow();
    if (m_cueWait != nullptr)
        m_cueWait->setValue(c->wait / 1000.0);
    m_inspectorUpdating = was;
}

QToolButton *ShowTreeView::addPageTitle(QFormLayout *form, QLabel *title, const QString &name)
{
    QWidget *row = new QWidget(title->parentWidget());
    QHBoxLayout *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(title, 1);
    QToolButton *about = new QToolButton(row);
    about->setObjectName(name);
    about->setText(QStringLiteral("ⓘ"));
    about->setAutoRaise(true);
    about->setAccessibleName(tr("How this works"));
    connect(about, &QToolButton::clicked, about, [about]() {
        QToolTip::showText(about->mapToGlobal(QPoint(0, about->height())), about->toolTip(), about);
    });
    h->addWidget(about, 0, Qt::AlignTop);
    form->addRow(row);
    return about;
}

QString ShowTreeView::cuesText(int count)
{
    return count == 1 ? tr("1 cue") : tr("%1 cues").arg(count);
}

QString ShowTreeView::hitsText(int count)
{
    return count == 1 ? tr("1 hit") : tr("%1 hits").arg(count);
}

void ShowTreeView::updateInspector()
{
    // Q60: a time typed on the page goes to the cue it was typed for, not
    // lost to the page showing another.
    commitPendingCueEdits();
    // The page's panels share one resolve of the list (and the tree's, when
    // a rebuild just made it): it was worked out again for each.
    const ResolveScope resolveOnce(this);
    m_inspectorUpdating = true;
    m_pageCue = invalidId();
    m_multi.clear();
    // The pop-out follows the selection: fed by the layer page below when
    // it shows a line aim, else dimmed, whichever way this returns.
    m_planFed = false;
    struct PlanWindowSync
    {
        ShowTreeView *v;
        ~PlanWindowSync()
        {
            if (!v->m_planFed && v->m_planWindow != nullptr)
                v->m_planWindow->setNoAim();
        }
    } planSync{this};
    m_layerRelease->setTristate(false);
    const NodeKind kind = currentKind();
    const quint32 id = currentId();

    if (kind == LookFolderNode || kind == HitsNode || (kind == ListNode && m_st->isLooks(id)))
    {
        showLooksPage(id, currentLookFolder(), currentHitPlace());
        m_inspectorUpdating = false;
        return;
    }
    if (kind == ProductionNode && m_st->production(id) != nullptr)
    {
        showProductionPage(id);
        m_inspectorUpdating = false;
        return;
    }
    Section section;
    if (kind == SectionNode && currentSection(&section))
    {
        showSectionPage(id, section);
        m_inspectorUpdating = false;
        return;
    }
    if (kind == ListNode)
    {
        const CueList *list = m_st->cueList(id);
        if (list != nullptr)
        {
            for (QWidget *w : { static_cast<QWidget *>(m_listMode), static_cast<QWidget *>(m_listBase) })
                m_listForm->setRowVisible(w, true);
            m_listConvert->show();
            m_listDetach->show();
            m_listVcPage->hide();
            m_listForm->setRowVisible(m_listScript, !list->isSubCues());
            m_listScript->setText(list->cues.isEmpty() ? tr("Start from a Script…") : tr("Calling Script…"));
            m_listTitle->setText(list->name);
            m_listForm->setRowVisible(m_listColour, true);
            showColourButton(m_listColour, list->colour, QString());
            m_listForm->setRowVisible(m_listMib, true);
            m_listForm->setRowVisible(m_listFollowTc, !list->isSubCues());
            m_listForm->setRowVisible(m_listNote, true);
            m_listNote->setText(list->note);
            {
                QSignalBlocker block(m_listFollowTc);
                m_listFollowTc->setChecked(list->followTimecode);
            }
            if (m_listAddSection != nullptr)
                m_listForm->setRowVisible(m_listAddSection, true);
            updateListSectionHint(id);
            updateListTimecodeRows(*list);
            m_listMib->setItemText(0, showMibLabel());
            m_listMib->setCurrentIndex(qMax(0, m_listMib->findData(int(list->moveInBlack))));
            m_listMode->setCurrentIndex(list->mode == ListMode::Tracking ? 1 : 0);
            m_listBase->clear();
            m_listBase->addItem(tr("None: released layers go dark"), invalidId());
            for (int i = 0; i < list->cues.count(); ++i)
                m_listBase->addItem(m_st->cueLabel(*list, i), list->cues.at(i).id);
            m_listBase->setCurrentIndex(qMax(0, m_listBase->findData(list->baseCue)));
            const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(list->chaser));
            // How many on the page; how it works on the ⓘ (UX-77).
            m_listInfo->setText(cuesText(int(list->cues.count())));
            QString about = tr("Plays as the chaser \"%1\": pick it in a VC Cue List, "
                               "or GO it from the footer.").arg(c == nullptr ? QString() : c->name())
                                + QStringLiteral("\n\n")
                                + (list->mode == ListMode::Tracking
                                   ? tr("Tracking: a cue starts from the one before and changes only what it "
                                        "sets; values carried on show grey with where they came from. Block "
                                        "starts a cue from nothing, Cue-only keeps its changes to itself.")
                                   : tr("Non-tracking: every cue plays only its own layers and includes, as "
                                        "a chaser does. Make it Tracking to carry values on."));
            m_listConvert->setEnabled(mayConvert(list));
            // F4: Tidy Repeats where anything tracks; how many it would
            // look at, on the button's tip.
            {
                const int repeats = m_st->repeatedLookCount(id);
                const bool tracks = list->mode == ListMode::Tracking || list->isSubCues();
                m_listForm->setRowVisible(m_listTidy->parentWidget(), tracks || repeats > 0);
                m_listTidy->setEnabled(repeats > 0);
                m_listTidy->setToolTip(repeats > 0
                    ? tr("%n value(s) in this list only set again what tracks in (\"= tracked\" in the tree): "
                         "an edit to the cue they come from stops at them. Tidy Repeats takes them out, and "
                         "nothing plays differently. Shows the plan first; one undo step.", "", repeats)
                    : tr("Nothing to tidy: no cue sets a value again to what tracks in."));
            }
            m_listDetach->setEnabled(true);
            updateControlsHere(m_listControls, int(ControlMap::ListPlace), id);
            // W5: where it came from.
            m_listRestore->setVisible(list->inPlace);
            if (const Function *src = m_doc->function(list->source))
            {
                m_listInfo->setText(tr("%1 · imported from the chaser “%2”").arg(m_listInfo->text(), src->name()));
                about += QStringLiteral("\n\n")
                        + (list->inPlace
                           ? tr("Imported in place from the chaser “%1”: it and what only it played are filed under "
                                "%2 (editing them there doesn't change the list). Restore original puts them back.")
                             .arg(src->name(), ShowTreeController::originalsFolder(src->name()))
                           : tr("Imported from the chaser “%1”, which is still where it was.").arg(src->name()));
            }
            m_listAbout->setToolTip(about);
            m_pages->setCurrentWidget(m_listScroll);
            m_inspectorUpdating = false;
            return;
        }
    }

    const quint32 cueId = currentCueId();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    if (list == nullptr)
    {
        // An empty show: only the way in, not "select" with nothing to select.
        m_emptyPage->setText(m_st->productions().isEmpty()
                             ? ShowConverter::hasUpgradeWork(m_doc)
                               ? tr("Start with + Production, or turn the chasers you already have "
                                    "into cue lists (Upgrade This Show…).")
                               : tr("Start with + Production.")
                             : tr("Select a cue or a layer."));
        m_pages->setCurrentWidget(m_emptyPage);
        m_inspectorUpdating = false;
        return;
    }
    const int index = list->indexOf(cueId);

    if (kind == MoveNode)
    {
        showMovePage(cueId, m_tree->currentItem()->data(0, TargetRole).toUInt());
    }
    else if (kind == CueNode && cuesForOnePage().count() > 1)
    {
        // Several cues selected: one page for all of them.
        m_several->setSimple(m_cueStudent);
        m_several->setCues(cuesForOnePage());
        m_pages->setCurrentWidget(m_several);
    }
    else if (kind == CueNode)
    {
        showCuePage(*list, index);
    }
    else if (kind == LayerNode && selectedLayerRefs().count() > 1
             && selectedLayerRefs().contains(qMakePair(cueId, id)))
    {
        // Several layers selected: one page for all of them.
        showMultiLayerPage(selectedLayerRefs());
    }
    else
    {
        const QList<ResolvedCue> resolved = resolvedOf(*list);
        const Cue &cue = list->cues.at(index);
        const Layer *own = kind == LayerNode ? cue.layer(id) : nullptr;
        const ResolvedLayer *rl = nullptr;
        if (own != nullptr)
            rl = resolved.at(index).layer(own->target);
        else
        {
            const QString sig = m_tree->currentItem()->data(0, TargetRole).toString();
            for (const ResolvedLayer &l : resolved.at(index).layers)
                if (l.target.signature() == sig)
                    rl = &l;
        }
        showLayerPage(*list, index, own, rl);
    }
    refreshPageInfo();
    m_inspectorUpdating = false;
}

QList<QPair<QString, qint32>> ShowTreeView::timecodeChoices() const
{
    QList<QPair<QString, qint32>> out;
    out << qMakePair(tr("The show's setting"), -2) << qMakePair(tr("Any source"), -1);
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 i = 0; iom != nullptr && i < iom->universesCount(); ++i)
        out << qMakePair(tr("Universe %1: %2").arg(i + 1).arg(iom->getUniverseNameByIndex(int(i))),
                         qint32(iom->getUniverseID(int(i))));
    return out;
}

void ShowTreeView::showProductionPage(quint32 productionId)
{
    const Production *p = m_st->production(productionId);
    const bool current = m_st->currentProduction() == productionId;
    m_prodTitle->setText(p->name);
    m_prodCurrent->setText(current ? tr("▶ Current (click to unset)") : tr("Make Current"));
    // One production (Q75): it plays on GO; nothing to make current, and a
    // main list only to pick with two lists.
    const bool single = singleProduction();
    m_prodCurrent->setVisible(!single);
    if (QFormLayout *form = qobject_cast<QFormLayout *>(m_prodPage->layout()))
        if (QWidget *l = form->labelForField(m_prodCurrent))
            l->setVisible(!single);
    {
        QSignalBlocker block(m_prodMainList);
        m_prodMainList->clear();
        for (quint32 lid : m_st->playableLists(productionId))
            m_prodMainList->addItem(m_st->cueList(lid)->name, lid);
        m_prodMainList->setCurrentIndex(qMax(0, m_prodMainList->findData(m_st->mainList(productionId))));
        m_prodMainList->setEnabled(m_prodMainList->count() > 0);
        const bool pick = !single || m_prodMainList->count() > 1;
        m_prodMainList->setVisible(pick);
        if (QFormLayout *form = qobject_cast<QFormLayout *>(m_prodPage->layout()))
            if (QWidget *l = form->labelForField(m_prodMainList))
                l->setVisible(pick);
    }
    {
        QSignalBlocker block(m_prodTimecode);
        m_prodTimecode->clear();
        for (const auto &c : timecodeChoices())
            m_prodTimecode->addItem(c.first, c.second);
        int at = m_prodTimecode->findData(p->timecode);
        if (at < 0)
        {
            m_prodTimecode->addItem(tr("Universe %1 (not in this show)").arg(p->timecode + 1), p->timecode);
            at = m_prodTimecode->count() - 1;
        }
        m_prodTimecode->setCurrentIndex(at);
    }
    updateNumberingRows(productionId);
    const quint32 looks = m_st->looksSection(productionId);
    const int lists = int(m_st->playableLists(productionId).count());
    m_prodInfo->setText((lists == 1 ? tr("1 cue list") : tr("%1 cue lists").arg(lists))
                        + (looks == invalidId() ? QString()
                           : QStringLiteral(" · ") + hitsText(int(m_st->looksIn(looks, QString()).count()))));
    m_prodAbout->setToolTip(single ? tr("GO, the footer, show control and the Cue Runner play its main list. "
                                       "With a second production you choose which one plays.")
                           : current ? tr("Current: GO, the footer, show control and every Cue Runner following "
                                        "the current production play its main list.")
                                   : tr("Not current: its lists play only when picked (a VC Cue List, a Cue "
                                        "Runner set to one of them) or when it is made current. Undo is one "
                                        "history for every production."));
    m_pages->setCurrentWidget(m_prodPage);
}

bool ShowTreeView::singleProduction() const
{
    return m_st->productions().count() == 1;
}

void ShowTreeView::updateProductionSwitcher()
{
    // One production (Q75): nothing to switch between.
    const bool show = m_st->productions().count() > 1;
    m_productionBox->setVisible(show);
    QSignalBlocker block(m_production);
    m_production->clear();
    m_production->addItem(tr("None (the main cue list)"), invalidId());
    for (const Production &p : m_st->productions())
        m_production->addItem(p.name, p.id);
    m_production->setCurrentIndex(qMax(0, m_production->findData(m_st->currentProduction())));
}

void ShowTreeView::showCuePage(const CueList &list, int index)
{
    const Cue &cue = list.cues.at(index);
    m_pageCue = cue.id;
    // A look (R3): no number, mode, base, includes, hold or next cue --
    // what it has is all it plays, from a VC button. Its fade in / out
    // (Q180) are how the button brings it up and takes it away.
    {
        const bool cueRows = !list.looks;
        nameCueAreas(list.looks);
        setCueRow(m_cueFadeIn, true);
        setCueRow(m_cueFadeOut, true);
        setCueRow(m_cueCurve, true);
        setCueRow(m_cueHold, list.looks);
        m_cueFadeIn->setToolTip(list.looks ? tr("How long the hit takes to come up when a button fires it.")
                                           : QString());
        m_cueFadeOut->setToolTip(list.looks ? tr("How long the hit takes to go, once its Hold is over and the button is up.")
                                            : QString());
        for (QWidget *w : { static_cast<QWidget *>(m_cueNumber), static_cast<QWidget *>(m_cueMode),
                            static_cast<QWidget *>(m_cueBase), m_cueIncludes->parentWidget(),
                            static_cast<QWidget *>(m_cueFollowRow), static_cast<QWidget *>(m_cueNext),
                            static_cast<QWidget *>(m_cueTracked), static_cast<QWidget *>(m_cueSkip),
                            static_cast<QWidget *>(m_cueNoMib) })
            setCueRow(w, cueRows);
        setCueRow(m_cueBlockingRow, cueRows && ShowFeatures::isOn(ShowFeatures::Blocking));
        setCueRow(m_cueTcRow, cueRows && !list.isSubCues());
        setCueRow(m_cueCalledAt, cueRows && !list.isSubCues());
        setCueRow(m_cueTlRow, cueRows && !list.isSubCues());
        setCueRow(m_cueFast, cueRows && !list.isSubCues());
        setCueRow(m_cueThenRow, cueRows && !list.isSubCues());
        showCueThen(list, index);
        // Only where it means something: a cue that fires a Burst hazard.
        bool firesBurst = false;
        // The hazards' levels in this cue, worked out once and for them
        // alone (not every look of the cue) -- on every pick.
        QHash<quint32, QByteArray> hazardLevels;
        if (cueRows && m_doc->outputRuleKeeper() != nullptr)
        {
            const QList<quint32> hz = m_doc->outputRuleKeeper()->hazards();
            if (!hz.isEmpty())
                hazardLevels = m_st->cueLevels(cue.id, QSet<quint32>(hz.cbegin(), hz.cend()));
        }
        if (cueRows && m_doc->outputRuleKeeper() != nullptr)
        {
            const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
            const QHash<quint32, QByteArray> &levels = hazardLevels;
            for (quint32 id : k->hazards())
            {
                const QByteArray v = levels.value(id);
                if (k->isBurstHazard(id) && std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                    firesBurst = true;
            }
        }
        setCueRow(m_cueSpotterResume, firesBurst);
        setCueRow(m_cueBurstLimit, firesBurst);
        // Whom it needs (H1): any hazard it fires, Burst or Running.
        QList<quint32> needs;
        if (cueRows && m_doc->outputRuleKeeper() != nullptr)
        {
            const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
            needs = k->spottersForCue(cue.id);
            bool fires = !needs.isEmpty();
            const QHash<quint32, QByteArray> &levels = hazardLevels;
            for (quint32 id : k->hazards())
            {
                const QByteArray v = levels.value(id);
                fires = fires || std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; });
            }
            m_cueSpotters->setText(needs.isEmpty() ? tr("nobody: a hazard it fires has no spotter and never fires")
                                                   : tr("%1 (each holds or arms)").arg(k->spotterNames(needs)));
            setCueRow(m_cueSpotters, fires);
        }
        else
            setCueRow(m_cueSpotters, false);
        setCueRow(m_cueCallsRow, cueRows && !list.looks && !list.isSubCues());
        m_cueCalls->setText(CrewCallsWindow::summary(m_doc, cue.id));
        setCueRow(m_lookFiredBy, list.looks);
        setCueRow(m_hitWhen, list.looks);
        {
            const QString subGo = list.looks ? m_st->hitSubGoText(cue.id)
                                  : list.isSubCues() ? QString() : m_st->subGoText(cue.id);
            m_cueSubGo->setText(subGo);
            setCueRow(m_cueSubGoRow, !subGo.isEmpty());
            fillSubGoHits(!list.looks && !list.isSubCues() && m_st->subCueList(cue.id) == invalidId()
                          ? m_st->subGoHits(cue.id) : QList<quint32>());
        }
        if (list.looks)
            refreshHitLearn(cue.id);
        else
            setCueRow(m_hitLearn, false);
        setCueRow(m_hitOverride, list.looks);
        // A5: the triggers that work at this cue (a hit is no place: none).
        if (list.looks)
            updateControlsHere(m_cueControls, int(ControlMap::Everywhere), invalidId());
        else
            updateControlsHere(m_cueControls, int(ControlMap::CuePlace), cue.id);
        {
            QSignalBlocker block(m_hitOverride);
            m_hitOverride->setChecked(list.looks && cue.override);
        }
        if (list.looks)
        {
            const HitScope scope = m_st->hitScope(cue.id);
            m_hitWhen->setText((scope == HitScope::Global ? tr("Always")
                                : scope == HitScope::Cue ? tr("While it is live: %1").arg(m_st->hitPlace(cue.id))
                                : scope == HitScope::Section
                                    ? tr("While the song is on stage: %1").arg(m_st->hitPlace(cue.id))
                                : scope == HitScope::List ? tr("While it runs: %1").arg(m_st->hitPlace(cue.id))
                                : tr("While the production is current: %1").arg(m_st->hitPlace(cue.id)))
                               + (m_st->isHitArmed(cue.id) ? tr(" · armed now") : tr(" · not armed now")));
        }
        // A sub-cue (P6): its advance, not a mode, base, includes or hold
        // (it holds until Sub GO or auto-follows); a cue: its sub-cues.
        const bool sub = list.isSubCues();
        for (QWidget *w : { static_cast<QWidget *>(m_cueMode), static_cast<QWidget *>(m_cueBase),
                            m_cueIncludes->parentWidget(), static_cast<QWidget *>(m_cueFollowRow) })
            if (sub)
                setCueRow(w, false);
        setCueRow(m_cueAdvanceRow, sub);
        setCueRow(m_cueSubCues, !list.looks && !sub);
        setCueRow(m_subEnd, !list.looks && m_st->subCueList(sub ? list.subOf : cue.id) != invalidId());
        if (list.looks)
        {
            m_lookFiredBy->setProperty("hitId", cue.id);
            setLookFiredByText(cue.id);
            m_lookFiredBy->setToolTip(tr("A hit plays from a VC button like any function: Toggle or Flash. "
                                         "Over a running cue list it mixes as any function does -- the "
                                         "highest intensity wins, the last started sets the rest."));
        }
    }
    {
        // At the end (0.7): the cue's sub-cues', on its page and each sub-cue's.
        QSignalBlocker block(m_subEnd);
        m_subEnd->setCurrentIndex(!list.looks && m_st->subCueLoop(cue.id) ? 1 : 0);
    }
    m_cueNumber->setText(cue.number);
    m_cueNumber->setPlaceholderText(QString::number(index + 1));
    m_cueNumber->setToolTip(list.isSubCues() ? tr("Its number under its cue: %1").arg(m_st->cueNumber(list, index))
                                             : QString());
    if (list.isSubCues())
    {
        m_cueAdvance->setCurrentIndex(cue.follow ? 1 : 0);
        m_cueWait->setValue(cue.wait / 1000.0);
        m_cueWait->setEnabled(cue.follow);
        // An older show's cue kept on the rule before 0.7: its first plays
        // with GO, so its Advance means nothing.
        const bool withGo = index == 0 && list.firstWithGo;
        m_cueAdvance->setEnabled(!withGo);
        m_cueAdvance->setToolTip(withGo ? tr("Older show: the first sub-cue plays with GO. Make the cue a step of "
                                             "its own (its Sub-cues line) to have GO play it by itself.")
                                        : tr("Sub GO: it waits for Sub GO. Auto-follow: it goes on by itself the "
                                             "wait after the one before it has faded in (the first: after the "
                                             "cue's own look, which GO plays by itself)."));
    }
    else if (!list.looks)
    {
        QStringList subs;
        if (const CueList *sl = m_st->cueList(m_st->subCueList(cue.id)))
            for (int k = 0; k < sl->cues.count(); ++k)
                subs << QStringLiteral("<a href=\"%1\">%2</a>").arg(sl->cues.at(k).id)
                        .arg(m_st->cueLabel(*sl, k).toHtmlEscaped());
        const bool withGo = m_st->subCuesFirstWithGo(cue.id);
        const QString number = m_st->cueNumber(list, index);
        QString text = (subs.isEmpty() ? tr("none") : subs.join(QStringLiteral(" · ")))
                       + QStringLiteral(" · <a href=\"new\">%1</a>").arg(tr("+ Sub-cue"));
        if (withGo)
            text += QStringLiteral("<br>") + tr("Older show: the first plays with GO.")
                    + QStringLiteral(" <a href=\"ownstep\">%1</a>")
                          .arg(tr("Make %1 a step of its own").arg(number).toHtmlEscaped());
        m_cueSubCues->setText(text);
        m_cueSubCues->setToolTip(subs.isEmpty() ? QString()
                                 : withGo ? tr("Older show: GO plays the first sub-cue with this cue; Sub GO the "
                                               "next. Cue-only: the next cue starts from this cue's own state, "
                                               "however far Sub GO got.")
                                 : tr("GO plays this cue's own look; Sub GO then .1, .2... Cue-only: the next "
                                      "cue starts from this cue's own state, however far Sub GO got."));
    }
    m_cueName->setText(cue.name);
    m_cueNote->setText(cue.note);
    showColourButton(m_cueColour, cue.colour, cue.colour.isEmpty() ? m_st->cueColour(cue.id) : QString());
    m_cueMode->setCurrentIndex(m_cueMode->findData(int(cue.mode)));
    m_cueMode->setItemText(0, tr("List default (%1)").arg(list.mode == ListMode::Tracking ? tr("Track")
                                                                                           : tr("Block")));
    m_cueFadeIn->setValue(cue.fadeIn / 1000.0);
    m_cueFadeOut->setValue(cue.fadeOut / 1000.0);
    m_cueCurve->setCurrentIndex(qMax(0, m_cueCurve->findData(cue.fadeShape)));
    showHoldOnPage(cue);
    syncCueFollow();
    {
        QSignalBlocker block(m_cueBase);
        m_cueBase->setChecked(list.baseCue == cue.id);
    }
    {
        QSignalBlocker block(m_cueMix);
        m_cueMix->setChecked(cue.mixOverlap);
    }
    {
        QSignalBlocker block(m_cueSkip);
        m_cueSkip->setChecked(cue.skip);
    }
    {
        QSignalBlocker block(m_cueNoMib);
        m_cueNoMib->setChecked(cue.noMoveInBlack);
    }
    {
        QSignalBlocker block(m_cueFast);
        m_cueFast->setChecked(cue.fast);
    }
    {
        QSignalBlocker block(m_cueSpotterResume);
        m_cueSpotterResume->setChecked(cue.spotterResume);
    }
    {
        QSignalBlocker block(m_cueBurstLimit);
        if (!m_cueBurstLimit->hasFocus())
            m_cueBurstLimit->setValue(cue.burstLimit / 1000.0);
    }
    fillCueBlocking();
    {
        QSignalBlocker block(m_cueTc);
        if (!m_cueTc->hasFocus())
            m_cueTc->setText(cue.timecode < 0 ? QString() : TimecodeCues::format(cue.timecode, tcFps()));
        QSignalBlocker blockCalled(m_cueCalledAt);
        if (!m_cueCalledAt->hasFocus())
            m_cueCalledAt->setText(cue.calledAt < 0 ? QString() : CueListClip::formatTime(cue.calledAt));
        qint32 now = -1;
        const CueList *of = m_st->listOfCue(cue.id);
        m_cueTcLearn->setEnabled(of != nullptr && learnPosition(of->id, &now));
        updateCueTimecodeRows(cue);
    }
    {
        QSignalBlocker block(m_cueNeedsWork);
        m_cueNeedsWork->setChecked(cue.needsWork);
    }
    refreshFocusCallState();
    m_cueReuse->setText(reuseLine(cue.id, invalidId()));

    // Includes, in order (the later wins); the selected one kept.
    {
        QListWidgetItem *was = m_cueIncludes->currentItem();
        const quint32 keep = was == nullptr ? invalidId() : was->data(Qt::UserRole).toUInt();
        QSignalBlocker block(m_cueIncludes);
        m_cueIncludes->clear();
        for (quint32 inc : cue.includes)
        {
            const int at = list.indexOf(inc);
            if (at < 0)
                continue;
            QListWidgetItem *it = new QListWidgetItem(m_st->cueLabel(list, at), m_cueIncludes);
            it->setData(Qt::UserRole, inc);
            if (inc == keep)
                m_cueIncludes->setCurrentItem(it);
        }
    }
    updateIncludeButtons();

    QStringList looks;
    QList<ResolvedCue> cueResolved;
    for (const Look &l : cue.looks)
    {
        QString line = QStringLiteral("%1: %2").arg(keyLabel(l.key), lookText(l));
        // A cue-level effect (D10): the layers it runs on, as one.
        if (isEffectKey(l.key) && !l.none)
        {
            if (cueResolved.isEmpty())
                cueResolved = resolvedOf(list);
            QList<Target> on;
            if (index < cueResolved.count())
                for (const ResolvedLayer &rl : cueResolved.at(index).layers)
                    if (rl.values.contains(l.key) && rl.values.value(l.key).origin == Origin::CueLook)
                        on << rl.target;
            if (!on.isEmpty())
            {
                const QLCPalette *fx = EffectRows::effectPalette(m_doc, l);
                line += tr(" — runs on %1").arg(EffectRows::runsOnText(
                    m_doc, l.key, on, fx != nullptr ? EffectOrigin::scriptFixtureTypes(fx->scriptPath()) : QStringList(),
                    fx != nullptr && EffectOrigin::scriptThrowsShadow(fx->scriptPath())));
            }
        }
        looks << line;
    }
    m_cueLooks->setText(looks.isEmpty() ? tr("none") : looks.join(QStringLiteral("\n")));

    // The layers, one row each: the cue's own, then (grey) the carried-in.
    // Each takes drops; the page's cue is where the rest go.
    static_cast<DropPage *>(static_cast<QScrollArea *>(m_cuePage)->widget())->cue = cue.id;
    CueLayerList *rows = static_cast<CueLayerList *>(m_cueLayers);
    rows->clearDropRow();
    rows->clear();
    rows->targets.clear();
    rows->depths.clear();
    const QList<ResolvedCue> resolved = resolvedOf(list);
    const QColor grey = AppUtil::quietTextColor(palette());
    for (const ResolvedLayer &rl : resolved.at(index).layers)
    {
        QString name = rl.name.isEmpty() ? m_st->targetLabel(rl.target) : rl.name;
        if (rl.depth > 0)
            name = QString(rl.depth * 3, QLatin1Char(' ')) + QStringLiteral("↳ ") + name;
        QStringList vals;
        for (const Look &l : rl.playedLooks())
            vals << lookText(l);
        QString line = vals.isEmpty() ? name : QStringLiteral("%1   %2").arg(name, vals.join(QStringLiteral(", ")));
        QListWidgetItem *it = new QListWidgetItem(rows);
        rows->depths << rl.depth;
        if (rl.own)
        {
            if (rl.release)
                line += tr(" · release");
            it->setData(KindRole, LayerNode);
            it->setData(IdRole, rl.layerId);
            rows->targets << Target();
        }
        else
        {
            line = QStringLiteral("⤳ %1 · %2").arg(line, carriedOrigin(rl.origin, rl.fromCue));
            it->setForeground(grey);
            it->setData(KindRole, TrackedLayerNode);
            it->setData(IdRole, rl.layerId);
            rows->targets << rl.target;
        }
        it->setData(TargetRole, rl.target.signature());
        // A named layer: what it holds, compact, on a line under it.
        if (!rl.name.isEmpty() && !rl.target.isOpaque())
            line += QStringLiteral("\n") + QString(rl.depth * 3 + 4, QLatin1Char(' '))
                    + m_st->targetContents(rl.target);
        it->setText(line);
        it->setToolTip(rl.own ? tr("Click opens %1. Drag it up or down: where two layers set the same thing on the "
                                   "same light, the lower one wins. Drop groups here to add them to it, a palette "
                                   "to set it.").arg(name.trimmed())
                              : tr("Carried into this cue: a drop here sets it in this cue"));
    }
    m_cueLayersFold->setCounts(LayersFold::countsOf(int(cue.layers.size()), resolved.at(index)));
    if (m_cueLayersPeek != invalidId() && m_cueLayersPeek != cue.id)
    {
        m_cueLayersPeek = invalidId();
        m_cueLayersFold->restore(m_cueStudent);
    }
    showCueLayers();
    m_cueNext->setText(nextCueText());
    {
        QString tracked = cueTrackedText();
        if (m_st->lastBakeChanged().contains(cue.id))
            tracked = (tracked.isEmpty() ? QString() : tracked + QStringLiteral("\n"))
                      + tr("Changed by the last edit (re-baked).");
        m_cueTracked->setText(tracked.isEmpty() ? tr("nothing").toHtmlEscaped()
                                                : trackedHtml(tracked));
        if (!list.looks)
            setCueRow(m_cueTracked, list.mode == ListMode::Tracking || !tracked.isEmpty());
    }
    {
        // What needs a look gets a mark in its tab's title.
        int carried = 0;
        for (const ResolvedLayer &rl : resolved.at(index).layers)
            carried += rl.own ? 0 : 1;
        updateCueTabTitles(carried, cue.timecode >= 0);
    }
    /* The depth plan (D2): the Tune it rows this cue sets, away from their
       default, are marked (Timing ●'s convention) and are what More Cue
       Settings counts. A row that is only there when it has something
       (Sub GO's hits, controls here) counts while it is there. */
    m_cueSet.clear();
    markCueRowSet(m_cueColour, !cue.colour.isEmpty());
    markCueRowSet(m_cueCurve, cue.fadeShape != FadeShape::Linear);
    markCueRowSet(m_cueBlockingRow, cue.blocking != invalidId());
    markCueRowSet(m_cueReuse, cue.reusable != invalidId());
    markCueRowSet(m_hitOverride, list.looks && cue.override);
    markCueRowSet(m_cueSubGoRow, m_cueRowWanted.value(m_cueSubGoRow, true));
    markCueRowSet(m_cueControls, m_cueRowWanted.value(m_cueControls, true));
    markCueRowSet(m_cueCallsRow, !m_st->cueCalls(cue.id).isEmpty());
    markCueRowSet(m_cueSkip, cue.skip);
    markCueRowSet(m_cueFast, cue.fast);
    markCueRowSet(m_cueThenRow, cue.link != invalidId());
    markCueRowSet(m_cueNoMib, cue.noMoveInBlack);
    markCueRowSet(m_cueTcRow, cue.timecode >= 0);
    markCueRowSet(m_cueCalledAt, cue.calledAt >= 0);
    markCueRowSet(m_cueSpotterResume, cue.spotterResume);
    applyCueTabs();
    m_pages->setCurrentWidget(m_cuePage);
    syncCueNoteRow();
}

void ShowTreeView::showCueLayers()
{
    CueLayerList *rows = static_cast<CueLayerList *>(m_cueLayers);
    const bool any = rows->count() > 0;
    const bool open = any && m_cueLayersFold->isOpen();
    if (open)
        rows->fitHeight();
    rows->setVisible(open);
    m_cueLayersFold->setVisible(any);
    m_cueNoLayers->setVisible(!any);
    // The Workbench docked over the cue has the line, and its rows, itself.
    setCueRow(m_cueLayers->parentWidget(), !any || !isWorkbenchDocked());
}

void ShowTreeView::markCueRowSet(QWidget *row, bool set)
{
    if (row == nullptr || m_cueForm == nullptr)
        return;
    if (set)
        m_cueSet.insert(row);
    QLabel *label = cueRowLabel(row);
    if (label == nullptr || label->text().isEmpty())
        return;     // a row with no label (a check box) says it itself
    const QString tip = tr("Set on this cue (not the default). Right-click for Reset to Default.");
    if (FieldLabel *l = qobject_cast<FieldLabel *>(label))
        l->setChanged(set, tip);
    else
    {
        if (!label->property("depthBase").isValid())
            label->setProperty("depthBase", label->text());
        const QString base = label->property("depthBase").toString();
        label->setText(set ? tr("%1 ●").arg(base) : base);
        label->setToolTip(set ? tip : row->toolTip());
    }
    label->setContextMenuPolicy(Qt::CustomContextMenu);
    if (!label->property("depthMenu").toBool())
    {
        label->setProperty("depthMenu", true);
        connect(label, &QWidget::customContextMenuRequested, this, [this, row, label](const QPoint &at) {
            if (!m_cueSet.contains(row) || !cueRowResettable(row))
                return;
            QMenu menu(label);
            QAction *reset = menu.addAction(tr("Reset to Default"));
            reset->setObjectName(QStringLiteral("stCueRowReset"));
            if (menu.exec(label->mapToGlobal(at)) == reset)
                resetCueRow(row);
        });
    }
}

bool ShowTreeView::cueRowResettable(QWidget *row) const
{
    return row == m_cueColour || row == m_cueBlockingRow || row == m_hitOverride || row == m_cueSkip
           || row == m_cueFast || row == m_cueNoMib || row == m_cueThenRow || row == m_cueCurve;
}

bool ShowTreeView::resetCueRow(QWidget *row)
{
    if (m_pageCue == invalidId() || !cueRowResettable(row) || !m_cueSet.contains(row))
        return false;
    // Through the row's own control, so it is the edit (and the undo step)
    // a person makes there.
    if (row == m_cueColour)
        return m_st->setCuesColour({ m_pageCue }, QString());
    if (row == m_cueCurve)
        return m_st->setCuesFadeShape({ m_pageCue }, FadeShape::Linear);
    if (row == m_cueBlockingRow)
        return m_st->setCuesBlocking({ m_pageCue }, invalidId());
    if (row == m_cueThenRow)
        return m_st->setCueLink(m_pageCue, invalidId(), Cue::LoopNone);
    QAbstractButton *box = qobject_cast<QAbstractButton *>(row);
    if (box == nullptr)
        box = row->findChild<QAbstractButton *>();
    if (box == nullptr || !box->isChecked())
        return false;
    box->click();
    return true;
}

QString ShowTreeView::cueTabName(CueTab t)
{
    switch (t)
    {
    case CueEditTab: return tr("Edit");
    case CueTrackingTab: return tr("Tracking");
    case CueTimingTab: return tr("Timing");
    default: break;
    }
    return QString();
}

int ShowTreeView::s_cueTab = 0;

void ShowTreeView::registerCueTabs()
{
    auto put = [this](std::initializer_list<QWidget *> ws, CueTab t) {
        for (QWidget *w : ws)
            m_cueRowTab.insert(w, int(t));
    };
    put({ m_cueNumber, m_cueName, m_cueFadeIn, m_cueFadeOut, m_cueCurve, m_cueHold, m_cueFollowRow, m_cueThenRow, m_cueColour, m_lookFiredBy, m_hitWhen, m_hitLearn, m_cueSubGoRow, m_cueControls, m_cueReuse, m_hitOverride,
          m_cueLooks->parentWidget(), m_cueLayers->parentWidget(), m_cueBlockingRow, m_cueCallsRow, m_cueFocusState }, CueEditTab);
    put({ m_cueMode, m_cueBase, m_cueMix, m_cueIncludes->parentWidget(), m_cueTracked,
          m_cueNext }, CueTrackingTab);
    put({ m_cueAdvanceRow, m_cueSubCues, m_subEnd, m_cueTcRow, m_cueCalledAt, m_cueTlRow, m_cueNoMib, m_cueSkip,
          m_cueFast, m_cueSpotterResume, m_cueBurstLimit, m_cueSpotters }, CueTimingTab);
    put({ m_cueMore, m_cueMoreLevel }, CueEditTab);
    m_cueRowTabBase = m_cueRowTab;
    // What Student keeps behind More Cue Settings: not a lesson's, and
    // Timing's rows (the tab folds; its fades are on Edit already).
    m_cueFoldRows = { m_cueCurve, m_cueThenRow, m_cueCallsRow, m_cueColour, m_cueSubGoRow, m_cueControls, m_cueReuse, m_cueBlockingRow,
                      m_hitOverride, m_cueAdvanceRow, m_cueSubCues, m_subEnd, m_cueTcRow, m_cueCalledAt, m_cueTlRow, m_cueNoMib,
                      m_cueSkip, m_cueFast, m_cueSpotterResume, m_cueBurstLimit, m_cueSpotters };
    m_cueFoldRows.remove(nullptr);
}

bool ShowTreeView::s_cueMoreOpen = false;

void ShowTreeView::applyStudentCuePage()
{
    if (m_cueForm == nullptr || m_cueMore == nullptr)
        return;
    ShowLevel *lv = ShowLevel::instance();
    const bool student = lv != nullptr && lv->applies() && lv->effectiveLevel() == ShowLevel::Student;
    /* The depth plan (D1, decided 2026-12-19): Standard folds the cue
       page's Tune it rows too; Timing stays its own tab there. Advanced
       (and Classic) folds nothing. The order is the same at every level, so
       a person who moves up finds each row where it was. */
    const bool folded = student || (lv != nullptr && lv->applies()
                                    && lv->effectiveLevel() == ShowLevel::Standard);
    m_cueStudent = student;
    m_cueFolded = folded;
    // Timing's rows join Edit at Student (behind the fold); back as built after.
    m_cueRowTab = m_cueRowTabBase;
    if (student)
        for (auto it = m_cueRowTab.begin(); it != m_cueRowTab.end(); ++it)
            if (it.value() == CueTimingTab)
                it.value() = CueEditTab;
    QSignalBlocker block(m_cueMore);
    m_cueMore->setChecked(s_cueMoreOpen);
    // A first lesson drops on these rows: open until someone folds them.
    m_cueLayersFold->restore(student);
    showCueLayers();
    applyCueTabs();
}

void ShowTreeView::setCueMoreOpen(bool open)
{
    s_cueMoreOpen = open;
    if (m_cueMore != nullptr && m_cueMore->isChecked() != open)
    {
        QSignalBlocker block(m_cueMore);
        m_cueMore->setChecked(open);
    }
    applyCueTabs();
}

bool ShowTreeView::foldsOnEdit(QWidget *w) const
{
    // Blocking is a feature the person turned on (Tabs & Features): on, it
    // is there to use at Standard too.
    if (w == m_cueBlockingRow && !m_cueStudent)
        return false;
    // Whom a cue calls is looked for often enough to be in sight, but not
    // while learning what a cue is.
    if (w == m_cueCallsRow && !m_cueStudent)
        return false;
    // A Tune it row folds where it sits on Edit: at Standard, Timing's rows
    // stay on their own tab, open.
    return m_cueFoldRows.contains(w) && m_cueRowTab.value(w, CueEditTab) == CueEditTab;
}

bool ShowTreeView::cueRowShown(QWidget *w) const
{
    if (!m_cueRowWanted.value(w, true) || !inCueTab(w))
        return false;
    if (w == m_cueMore || w == m_cueMoreLevel)
        return false;   // updateCueMore() decides
    return !(m_cueFolded && !s_cueMoreOpen && foldsOnEdit(w));
}

void ShowTreeView::updateCueMore()
{
    if (m_cueMore == nullptr)
        return;
    int wanted = 0, set = 0;
    bool greyed = false;
    for (QWidget *w : std::as_const(m_cueFoldRows))
        if (foldsOnEdit(w) && m_cueRowWanted.value(w, true))
        {
            // D2: the count is what this cue sets there, not how many rows.
            if (m_cueSet.contains(w))
                ++set;
            ++wanted;
            greyed = greyed || w->property("levelGreyed").toBool();
        }
    const bool onEdit = !m_cueTabsFilter || s_cueTab == CueEditTab;
    const bool show = m_cueFolded && wanted > 0 && onEdit;
    m_cueMore->setCount(set);
    m_cueForm->setRowVisible(m_cueMore, show);
    m_cueForm->setRowVisible(m_cueMoreLevel, show && s_cueMoreOpen && greyed);
}

void ShowTreeView::fillSubGoHits(const QList<quint32> &hits)
{
    if (m_cueSubGoHits == nullptr)
        return;
    m_cueSubGoFilling = true;
    m_cueSubGoHits->clear();
    for (quint32 h : hits)
    {
        QListWidgetItem *item = new QListWidgetItem(m_st->hitName(h), m_cueSubGoHits);
        item->setData(Qt::UserRole, h);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(m_st->isHitOnSubGo(h) ? Qt::Checked : Qt::Unchecked);
    }
    // As tall as its hits (up to five, then it scrolls): never a big empty box.
    const int rows = qBound(1, int(hits.count()), 5);
    const int rowH = m_cueSubGoHits->sizeHintForRow(0) > 0 ? m_cueSubGoHits->sizeHintForRow(0)
                                                            : m_cueSubGoHits->fontMetrics().height() + 4;
    m_cueSubGoHits->setFixedHeight(rows * rowH + 2 * m_cueSubGoHits->frameWidth() + 2);
    m_cueSubGoHits->setVisible(!hits.isEmpty());
    m_cueSubGoFilling = false;
}

void ShowTreeView::refreshHitLearn(quint32 hitId)
{
    if (m_hitLearn == nullptr)
        return;
    m_hitLearn->setProperty("hitId", hitId);
    // The right-click's own words (and its rules: hidden where it isn't offered).
    QMenu staging;
    QAction *a = ControlLearnDialog::addTo(&staging, m_doc, ControlMap::hit(hitId), this,
                                           m_doc->controlMap()->placeOfHit(hitId));
    if (a != nullptr)
    {
        m_hitLearn->setText(a->text());
        m_hitLearn->setToolTip(a->toolTip());
    }
    setCueRow(m_hitLearn, a != nullptr);
}

void ShowTreeView::setCueRow(QWidget *w, bool wanted)
{
    if (w == nullptr)
        return;
    m_cueRowWanted.insert(w, wanted);
    if (w == m_cueMore || w == m_cueMoreLevel)
        return;
    showCueField(w, cueRowShown(w));
    if (m_cueFoldRows.contains(w))
        updateCueMore();
}

bool ShowTreeView::inCueTab(QWidget *w) const
{
    if (!m_cueTabsFilter)
        return true;
    const auto it = m_cueRowTab.constFind(w);
    return it == m_cueRowTab.constEnd() || it.value() == s_cueTab;
}

void ShowTreeView::applyCueTabs()
{
    if (m_cueTabBar == nullptr)
        return;
    // A tab with nothing to show is dropped (a look has no tracking; Student hides much).
    int shown = 0;
    int first = -1;
    bool present[CueTabCount] = {};
    for (int t = 0; t < CueTabCount; ++t)
    {
        bool any = false;
        for (auto it = m_cueRowTab.constBegin(); it != m_cueRowTab.constEnd() && !any; ++it)
            any = it.value() == t && m_cueRowWanted.value(it.key(), true);
        present[t] = any;
        m_cueTabBar->setTabVisible(t, any);
        shown += any ? 1 : 0;
        if (any && first < 0)
            first = t;
    }
    /* Qt 6.8.1's setTabVisible() sets the bar's "layout is stale" flag to
       whether THIS call changed anything, so a later call for a tab that
       stays as it was clears it again. On a bar not on screen at that moment
       a tab shown again kept an empty rect: Timing, back after a hit's page,
       was not there to click (CI's Linux job, 2026-12-06; the AppImage is
       built on that Qt). It clears the flag a new title just set too: a
       count that changed off screen was cut off ("racking ·", 0.6.0). So
       every time, not only when a tab came or went: setTabText() always
       marks the layout stale. */
    m_cueTabBar->setTabText(CueEditTab, m_cueTabBar->tabText(CueEditTab));
    // One tab or none: no bar, nothing filtered, everything shows.
    m_cueTabsFilter = shown > 1;
    if (m_cueTabsFilter && !present[s_cueTab])
        s_cueTab = first;
    m_cueTabsSyncing = true;
    if (m_cueTabsFilter)
        m_cueTabBar->setCurrentIndex(s_cueTab);
    m_cueTabsSyncing = false;
    m_cueForm->setRowVisible(m_cueTabBar, m_cueTabsFilter);
    for (auto it = m_cueRowTab.constBegin(); it != m_cueRowTab.constEnd(); ++it)
        if (it.key() != m_cueMore && it.key() != m_cueMoreLevel)
            showCueField(it.key(), cueRowShown(it.key()));
    updateCueMore();
}

void ShowTreeView::updateCueTabTitles(int tracked, bool timing)
{
    if (m_cueTabBar == nullptr)
        return;
    m_cueTabBar->setTabText(CueTrackingTab, tracked > 0 ? tr("%1 · %2").arg(cueTabName(CueTrackingTab)).arg(tracked)
                                                        : cueTabName(CueTrackingTab));
    m_cueTabBar->setTabText(CueTimingTab, timing ? tr("%1 ●").arg(cueTabName(CueTimingTab))
                                                  : cueTabName(CueTimingTab));
}

void ShowTreeView::showCueTab(CueTab tab)
{
    if (tab < 0 || tab >= CueTabCount)
        return;
    // Student: Timing's rows are on Edit, behind More Cue Settings.
    if (m_cueStudent && tab == CueTimingTab)
    {
        tab = CueEditTab;
        s_cueMoreOpen = true;
        if (m_cueMore != nullptr)
        {
            QSignalBlocker block(m_cueMore);
            m_cueMore->setChecked(true);
        }
    }
    s_cueTab = tab;
    applyCueTabs();
}

void ShowTreeView::forgetCueTab()
{
    s_cueTab = CueEditTab;
    s_cueMoreOpen = false;      // and More Cue Settings starts closed again
}

ShowTreeView::CueTab ShowTreeView::cueTab() const
{
    return CueTab(s_cueTab);
}

int ShowTreeView::cueTabOf(const QWidget *w) const
{
    for (; w != nullptr; w = w->parentWidget())
    {
        const auto it = m_cueRowTab.constFind(const_cast<QWidget *>(w));
        if (it != m_cueRowTab.constEnd())
            return it.value();
    }
    return -1;
}

bool ShowTreeView::cueTabsShown() const
{
    return m_cueTabBar != nullptr && m_cueTabsFilter;
}

QString ShowTreeView::nextCueText() const
{
    return nextCueText(m_pageCue);
}

QString ShowTreeView::nextCueText(quint32 cueId) const
{
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    if (list == nullptr)
        return QString();
    const int index = list->indexOf(cueId);
    // The next cue GO plays: skipped ones are passed over.
    const int nextAt = playedAfter(*list, index);
    if (nextAt < 0)
        return index + 1 >= list->cues.count() ? tr("— (the last cue)")
                                               : tr("— (every cue after it is skipped)");
    const Cue &next = list->cues.at(nextAt);
    const QString nextLabel = m_st->cueLabel(*list, nextAt);
    const QString via = nextAt == index + 1 ? QString() : tr("(%1, past the skipped) ").arg(nextLabel);
    if (effectiveMode(*list, next) == CueMode::Block)
        return tr("nothing: %1%2 is a Block cue")
               .arg(nextLabel, via.isEmpty() ? QString() : tr(" (past the skipped)"));
    if (list->cues.at(index).skip)
    {
        // Skipped: it passes on nothing of its own -- the next cue starts
        // from the cue played before it.
        const int before = playedBefore(*list, index);
        if (before < 0)
            return tr("%1nothing of this cue (skipped): it starts as the first cue played").arg(via);
        return tr("%1nothing of this cue (skipped): what %2 passes on").arg(via, m_st->cueLabel(*list, before));
    }

    const QList<ResolvedCue> resolved = resolvedOf(*list);
    QStringList parts;
    for (const ResolvedLayer &rl : resolved.at(index).passOn)
    {
        const QString name = rl.name.isEmpty() ? m_st->targetLabel(rl.target) : rl.name;
        QStringList vals;
        for (const Look &l : rl.playedLooks())
            vals << lookText(l);
        QString part = vals.isEmpty() ? name : tr("%1 (%2)").arg(name, vals.join(QStringLiteral(", ")));
        if (rl.origin == Origin::Base)
            part = tr("%1 — back to the base").arg(part);
        parts << part;
    }
    // Released here and not covered by the base: dark.
    const Cue &cue = list->cues.at(index);
    if (effectiveMode(*list, cue) != CueMode::CueOnly)
        for (const Layer &l : cue.layers)
        {
            if (!l.release)
                continue;
            bool back = false;
            for (const ResolvedLayer &rl : resolved.at(index).passOn)
                if (rl.target == l.target)
                    back = true;
            if (!back)
                parts << tr("%1 — released, dark").arg(l.name.isEmpty() ? m_st->targetLabel(l.target) : l.name);
        }
    QString text = parts.isEmpty() ? tr("nothing") : parts.join(QStringLiteral("; "));
    if (effectiveMode(*list, cue) == CueMode::CueOnly)
        text = tr("what this cue started from (it is cue-only): %1").arg(text);
    return via + text;
}

QString ShowTreeView::carriedOrigin(Origin origin, quint32 fromCue) const
{
    const CueList *list = m_st->listOfCue(fromCue);
    const int from = list == nullptr ? -1 : list->indexOf(fromCue);
    const QString cue = from < 0 ? QString() : m_st->cueLabel(*list, from);
    switch (origin)
    {
        case Origin::Own: return QString();
        case Origin::CueLook: return tr("from cue %1").arg(cue);
        case Origin::Tracked:
            return list != nullptr && list->isSubCues() ? tr("from sub-cue %1").arg(cue)
                                                        : tr("tracked from %1").arg(cue);
        case Origin::Included: return tr("included from %1").arg(cue);
        case Origin::Base: return tr("base, from %1").arg(cue);
    }
    return QString();
}

QString ShowTreeView::trackSpanText(const ShowTreeController::TrackSpan &span) const
{
    // "Set in 1.1.1 Setup · tracking 3 cues · ends after 1.1.5"
    const CueList *from = m_st->listOfCue(span.setIn);
    if (from == nullptr || span.cues <= 0)
        return QString();
    QStringList parts;
    parts << tr("Set in %1").arg(m_st->cueLabel(*from, from->indexOf(span.setIn)));
    parts << (span.cues == 1 ? tr("tracking 1 cue") : tr("tracking %1 cues").arg(span.cues));
    if (const CueList *end = m_st->listOfCue(span.endsAfter))
        parts << tr("ends after %1").arg(m_st->cueNumber(*end, end->indexOf(span.endsAfter)));
    return parts.join(QStringLiteral(" · "));
}

QString ShowTreeView::carriedDetail(const ResolvedLayer &rl) const
{
    QString name = rl.name.isEmpty() ? m_st->targetLabel(rl.target) : rl.name;
    if (rl.depth > 0)
        name = tr("%1 (in %2)").arg(name, m_st->targetLabel(rl.parent));
    QStringList lines;
    lines << tr("⤳ %1 — %2").arg(name, carriedOrigin(rl.origin, rl.fromCue));
    for (auto it = rl.values.cbegin(); it != rl.values.cend(); ++it)
    {
        const ResolvedValue &v = it.value();
        QString line = QStringLiteral("    %1: %2").arg(keyLabel(it.key()),
                                                      v.look.none ? tr("none") : lookText(v.look));
        if (v.fromCue != rl.fromCue || v.origin != rl.origin)
            line += QStringLiteral(" — ") + carriedOrigin(v.origin, v.fromCue);
        lines << line;
    }
    return lines.join(QStringLiteral("\n"));
}

/* One layer a block: its name and where it comes from on a line, its values
   under it, hung in from the left, so a long one wraps under itself. */
QString ShowTreeView::trackedHtml(const QString &text)
{
    QString out;
    for (const QString &line : text.split(QLatin1Char('\n')))
    {
        if (line.startsWith(QLatin1String("    ")))
            out += QStringLiteral("<div style=\"margin-left: 14px; margin-bottom: 0px;\">%1</div>")
                       .arg(line.trimmed().toHtmlEscaped());
        else
            out += QStringLiteral("<div style=\"margin-top: 5px;\"><b>%1</b></div>").arg(line.toHtmlEscaped());
    }
    return out;
}

QString ShowTreeView::cueTrackedText() const
{
    const CueList *list = m_pageCue == invalidId() ? nullptr : m_st->listOfCue(m_pageCue);
    if (list == nullptr)
        return QString();
    const int index = list->indexOf(m_pageCue);
    const QList<ResolvedCue> resolved = resolvedOf(*list);
    if (index < 0 || index >= resolved.count())
        return QString();
    QStringList out;
    for (const ResolvedLayer &rl : resolved.at(index).layers)
        if (!rl.own)
            out << carriedDetail(rl);
    return out.join(QStringLiteral("\n"));
}

QString ShowTreeView::cueTrackingTip(quint32 cueId) const
{
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || list->looks)
        return QString();
    const int index = list->indexOf(cueId);
    const QList<ResolvedCue> resolved = resolvedOf(*list);
    if (index < 0 || index >= resolved.count())
        return QString();
    const Cue &cue = list->cues.at(index);
    QStringList out;
    if (effectiveMode(*list, cue) == CueMode::Block && list->mode == ListMode::Tracking)
        out << tr("Mode B (Block): it starts from nothing; nothing tracks in.");
    if (cue.skip)
        out << tr("Skipped: below is what a jump to it plays; nothing of it passes on.");

    // What tracks in, at most a dozen layers (the cue page has them all).
    QStringList carried, sets, releases;
    for (const ResolvedLayer &rl : resolved.at(index).layers)
    {
        const QString name = rl.name.isEmpty() ? m_st->targetLabel(rl.target) : rl.name;
        if (rl.own)
            (rl.release ? releases : sets) << name;
        else
            carried << carriedDetail(rl);
    }
    const int kShown = 12;
    if (!carried.isEmpty())
    {
        out << tr("Tracked in (%1):").arg(carried.count());
        out << carried.mid(0, kShown);
        if (carried.count() > kShown)
            out << tr("    … and %1 more: see the cue page").arg(carried.count() - kShown);
    }
    // Named as the S and R columns are (Q104).
    if (!sets.isEmpty() && list->mode == ListMode::Tracking)
        out << tr("Sets (%1): %2").arg(sets.count()).arg(sets.join(QStringLiteral(", ")));
    if (!releases.isEmpty() && list->mode == ListMode::Tracking)
        out << tr("Releases (%1): %2").arg(releases.count()).arg(releases.join(QStringLiteral(", ")));
    if (!list->isSubCues())
    {
        // One layer a line: a tooltip doesn't wrap.
        const QString next = nextCueText(cueId);
        if (!next.isEmpty())
            out << tr("Next cue receives:") + QStringLiteral("\n    ")
                   + next.split(QStringLiteral("; ")).join(QStringLiteral("\n    "));
    }
    if (m_st->lastBakeChanged().contains(cueId))
        out << tr("Changed by the last edit (re-baked).");
    return out.join(QStringLiteral("\n"));
}

void ShowTreeView::measureInfoColumn()
{
    m_infoNeeds = 0;
    m_flagsNeeds = 0;
    m_timesNeed.clear();
    if (m_tree == nullptr)
        return;
    const QFontMetrics fm = m_tree->fontMetrics();
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        const QString text = (*it)->text(InfoCol);
        if (!text.isEmpty())
            m_infoNeeds = qMax(m_infoNeeds, fm.horizontalAdvance(text) + 12);
        const QString flags = (*it)->text(FlagsCol);
        if (!flags.isEmpty())
            m_flagsNeeds = qMax(m_flagsNeeds, fm.horizontalAdvance(flags) + 12);
        for (int c : { int(FadeInCol), int(HoldCol), int(FadeOutCol) })
            if (const QString time = (*it)->text(c); !time.isEmpty())
                m_timesNeed[c] = qMax(m_timesNeed.value(c), fm.horizontalAdvance(time) + 12);
    }
}

void ShowTreeView::fitTreeColumns()
{
    if (m_tree == nullptr)
        return;
    int room = m_tree->viewport()->width();
    m_fittingColumns = true;
    /* The flag columns: as wide as their headers -- but the names and the
       info column keep 220 px, so in a narrow pane they shrink (their
       headers end in "…") or fold away; a cue's tooltip still says it all. */
    const QFontMetrics fm = m_tree->header()->fontMetrics();
    QHash<int, int> want;
    int total = 0;
    for (int c = SetsCol; c <= FlagsCol; ++c)
        if (m_hiddenColumns.contains(c))
            m_tree->header()->hideSection(c);
        else
        {
            /* T holds "⤳ 12" on a carried row (Q222). F is as wide as what
               it says, up to 80 ("skip, no MIB" ends in "…", the tooltip
               has it all): a fixed 80 cut a layer's name at 1280 (UX-36).
               With hazards in the show, up to 160: their spotters' names. */
            const int w = (c == FlagsCol) ? qBound(24, m_flagsNeeds, m_hazardKey.isEmpty() ? 80 : 160)
                          : qMax(24, fm.horizontalAdvance(c == TracksCol ? QStringLiteral("⤳ 99")
                                                                         : QStringLiteral("99")) + 12);
            want.insert(c, w);
            total += w;
        }
    const int avail = qMax(0, room - 220);          // the names and info keep 220 px
    const double scale = (total > avail && total > 0) ? double(avail) / total : 1.0;
    for (auto it = want.constBegin(); it != want.constEnd(); ++it)
    {
        const int w = int(it.value() * scale);
        if (w < m_tree->header()->minimumSectionSize())
        {
            m_tree->header()->hideSection(it.key());   // too narrow to read: folded away
            continue;
        }
        m_tree->header()->showSection(it.key());
        m_tree->header()->resizeSection(it.key(), w);
        room -= w;
    }
    /* The times: as wide as the longest, together or not at all, and only
       where the names and the info column still keep their 220 px. */
    QHash<int, int> times;
    int timesTotal = 0;
    for (int c : { int(FadeInCol), int(HoldCol), int(FadeOutCol) })
        if (!m_hiddenColumns.contains(c))
        {
            times.insert(c, qMax(m_tree->header()->minimumSectionSize(),
                                 qMax(fm.horizontalAdvance(m_tree->headerItem()->text(c)) + 12, m_timesNeed.value(c))));
            timesTotal += times.value(c);
        }
    const bool timesFit = room - timesTotal >= 220;
    for (int c : { int(FadeInCol), int(HoldCol), int(FadeOutCol) })
        if (!timesFit || !times.contains(c))
            m_tree->header()->hideSection(c);
        else
        {
            m_tree->header()->showSection(c);
            m_tree->header()->resizeSection(c, times.value(c));
        }
    if (timesFit)
        room -= timesTotal;
    /* The names keep at least 60% of what is left, however wide InfoCol was
       set -- and, until its width is set by hand, InfoCol is no wider than
       the widest text in it: empty, it gave a layer's name nothing ("Tow…"
       at 1024 wide, UX-36). */
    /* A: the Looks column takes a share of what is left, 160 px at least
       (its chips fold from the right below that), up to 320; in a pane too
       narrow for it and the names, it folds away (the row's tooltip keeps
       the looks). */
    if (m_hiddenColumns.contains(LooksCol))
        m_tree->header()->hideSection(LooksCol);
    else
    {
        // Beside the times it gives way first, down to 110 px.
        const int least = timesFit && !times.isEmpty() ? 110 : 160;
        const int looks = qMin(qBound(160, room * 3 / 10, 320), qMax(least, room - 220));
        if (room - looks < 220)
            m_tree->header()->hideSection(LooksCol);
        else
        {
            m_tree->header()->showSection(LooksCol);
            m_tree->header()->resizeSection(LooksCol, looks);
            room -= looks;
        }
    }
    // Its title is shown whole only while a row has something under it.
    const int infoLeast = m_infoNeeds > 0 ? fm.horizontalAdvance(m_tree->headerItem()->text(InfoCol)) + 12 : 24;
    const int infoWant = m_badgeChosen ? m_badgeWidth : qMin(m_badgeWidth, qMax(infoLeast, m_infoNeeds));
    const int badges = qBound(24, infoWant, qMax(24, room * 2 / 5));
    m_tree->header()->resizeSection(NameCol, qMax(40, room - badges));
    m_tree->header()->resizeSection(InfoCol, badges);
    m_fittingColumns = false;
}

QStringList ShowTreeView::includeItems() const
{
    QStringList out;
    for (int i = 0; i < m_cueIncludes->count(); ++i)
        out << m_cueIncludes->item(i)->text();
    return out;
}

void ShowTreeView::updateIncludeButtons()
{
    const int row = m_cueIncludes->currentRow();
    m_includeRemove->setEnabled(row >= 0);
    m_includeUp->setEnabled(row > 0);
    m_includeDown->setEnabled(row >= 0 && row + 1 < m_cueIncludes->count());
}

void ShowTreeView::includesMenu(QMenu *menu, quint32 cueId)
{
    // Every other cue of the list: ticked if included; one that would loop
    // is there but greyed, and says why.
    const CueList *list = m_st->listOfCue(cueId);
    const Cue *cue = list == nullptr ? nullptr : list->cue(cueId);
    if (cue == nullptr)
        return;
    for (int i = 0; i < list->cues.count(); ++i)
    {
        const quint32 other = list->cues.at(i).id;
        if (other == cueId)
            continue;
        QAction *a = menu->addAction(m_st->cueLabel(*list, i));
        a->setCheckable(true);
        const bool on = cue->includes.contains(other);
        a->setChecked(on);
        QString why;
        if (!on && !canInclude(*list, cueId, other, &why))
        {
            a->setEnabled(false);
            a->setToolTip(why);
            a->setText(tr("%1 — Would Loop").arg(a->text()));
        }
        connect(a, &QAction::toggled, this, [this, cueId, other](bool checked) {
            if (checked)
                m_st->addInclude(cueId, other);
            else
                m_st->removeInclude(cueId, other);
        });
    }
    menu->setToolTipsVisible(true);
}

/* A target aimed at by lights that can't move is still of use where an effect
   on them goes by it (what a spread starts from): that effect's name, else
   empty. The row says so, or the target looks like something to clear. */
static QString effectByTarget(Doc *doc, const ResolvedLayer &rl)
{
    for (auto it = rl.values.cbegin(); it != rl.values.cend(); ++it)
    {
        if (!isEffectKey(it.key()) || it->look.none)
            continue;
        for (const EffectRows::Row &r : EffectRows::rows(doc, rl, it.key(), it.value(), QString(), {}))
            if (r.id == QLatin1String("startsFrom") && r.targetId != StageTarget::invalidId())
                if (const QLCPalette *fx = doc->palette(it->look.palettes.value(0, QLCPalette::invalidId())))
                    return fx->name();
    }
    return QString();
}

void ShowTreeView::showLayerPage(const CueList &list, int index, const Layer *own, const ResolvedLayer *rl)
{
    const Cue &cue = list.cues.at(index);
    DropPage *page = static_cast<DropPage *>(m_layerPage);
    // Nothing to drop on when the layer isn't on stage here.
    page->cue = rl == nullptr ? invalidId() : cue.id;
    page->layer = own == nullptr ? invalidId() : own->id;
    page->target = rl == nullptr || own != nullptr ? Target() : rl->target;

    clearAttributeRows();

    // Nothing to say on a child layer or in a reusable cue: no empty line.
    m_layerReuse->setText(own == nullptr ? QString() : reuseLine(cue.id, own->id));
    m_layerReuse->setVisible(!m_layerReuse->text().isEmpty());
    // The board's encoders follow the layer open here (BoardCueEdit).
    setBoardOpenLayer(rl == nullptr ? invalidId() : cue.id,
                      own != nullptr ? own->target : rl != nullptr ? rl->target : Target());
    showLayerMoves(cue.id, rl == nullptr ? invalidId() : rl->layerId);
    if (rl == nullptr)
    {
        m_layerContents->setVisible(false);
        m_layerTitle->setText(tr("(not on stage in this cue)"));
        m_layerTitle->setToolTip(QString());
        m_layerTitle->setVisible(true);
        m_layerRelease->setVisible(false);
        m_layerThisCue->setVisible(false);
        m_pages->setCurrentWidget(m_layerPage);
        return;
    }

    /* The bar above names the cue and the layer: this line is only for what
       it doesn't say -- where a carried-in layer comes from, whose child it
       is -- and isn't there with neither. */
    QStringList title;
    if (own == nullptr)
        title << (rl->origin == Origin::Base ? tr("back to the base") : carriedOrigin(rl->origin, rl->fromCue));
    // What it holds: groups (links to them in the Library) with counts, ✕
    // to take one out (an own layer on more than one).
    {
        const Target &t = rl->target;
        QStringList parts;
        const int units = int(t.groups.count() + t.fixtures.count() + t.sets.count());
        const bool removable = own != nullptr && units > 1;
        auto part = [&](const QString &kind, quint32 id, const QString &text) {
            QString out = QStringLiteral("<a href=\"show:%1:%2\">%3</a>").arg(kind).arg(id).arg(text.toHtmlEscaped());
            if (removable)
                out += QStringLiteral(" <a href=\"rm:%1:%2\" title=\"%3\">✕</a>").arg(kind).arg(id)
                       .arg(tr("Take it out of this layer").toHtmlEscaped());
            return out;
        };
        if (t.isOpaque())
            parts << m_st->targetContents(t).toHtmlEscaped();
        for (quint32 set : t.sets)
        {
            Target one;
            one.sets << set;
            parts << part(QStringLiteral("s"), set, m_st->targetContents(one).section(QStringLiteral(" — "), 0, 0));
        }
        for (quint32 g : t.groups)
        {
            const FixtureGroup *grp = m_doc->fixtureGroup(g);
            parts << part(QStringLiteral("g"), g, grp == nullptr ? tr("(missing group)")
                          : QStringLiteral("%1 (%2)").arg(grp->name()).arg(grp->fixtureList().count()));
        }
        for (quint32 f : t.fixtures)
        {
            const Fixture *fxi = m_doc->fixture(f);
            parts << part(QStringLiteral("f"), f, fxi == nullptr ? tr("(missing fixture)") : fxi->name());
        }
        QString text = tr("Contains: %1").arg(parts.join(QStringLiteral(" · ")));
        if (!t.isOpaque() && (units > 1 || !t.sets.isEmpty()))      // one group: its own count says it
            text += tr(" — %n fixture(s)", "", int(m_st->targetFixtures(t).count()));
        m_layerContents->setText(text);
        m_layerContents->setToolTip(m_st->targetContents(t));
        m_layerContents->setVisible(true);
    }
    // A child layer (§3.5): what it doesn't set, its parent lights.
    QHash<QString, QPair<ResolvedValue, QString>> inherited;
    if (rl->depth > 0)
    {
        const QList<ResolvedCue> rcs = m_st->resolved(list);
        Target up = rl->parent;
        for (int guard = 0; guard < 16 && !up.isEmpty() && index < rcs.count(); ++guard)
        {
            const ResolvedLayer *p = rcs.at(index).layer(up);
            if (p == nullptr)
                break;
            const QString pname = p->name.isEmpty() ? m_st->targetLabel(p->target) : p->name;
            for (auto it = p->values.constBegin(); it != p->values.constEnd(); ++it)
                if (!inherited.contains(it.key()))
                    inherited.insert(it.key(), qMakePair(it.value(), pname));
            up = p->parent;
        }
        title << tr("a child layer of %1").arg(m_st->targetLabel(rl->parent));
    }
    QString titleText = title.join(QStringLiteral(" · "));
    if (!titleText.isEmpty())
        titleText[0] = titleText.at(0).toUpper();
    m_layerTitle->setText(titleText);
    m_layerTitle->setToolTip(rl->depth > 0 ? tr("What this layer doesn't set, the layer it is in lights.")
                             : own == nullptr ? tr("Drop a palette here, or use ⋯, to set it in this cue.") : QString());
    m_layerTitle->setVisible(!titleText.isEmpty());
    // Release: on the cue's own layer, or on a carried-in one (which then
    // becomes the cue's own, in the same undo step).
    // A layer that plays a function as it is releases as any other (the
    // function stops leaving the cue): Branson, 2026-10-29, "how do I
    // release a scene on a cue".
    m_layerRelease->setVisible(!list.looks);
    m_layerThisCue->setVisible(!list.looks);
    m_layerReleaseTarget = own == nullptr ? rl->target : Target();
    {
        QSignalBlocker block(m_layerRelease);
        m_layerRelease->setChecked(own != nullptr && own->release);
    }

    if (rl->target.isOpaque())
    {
        // One block at the top: what it plays, and (W0) Open, which edits
        // it in its own editor -- what changes there is what plays.
        QWidget *box = new QWidget(m_rowsHost);
        QVBoxLayout *v = new QVBoxLayout(box);
        v->setContentsMargins(0, 0, 0, 0);
        QLabel *l = new QLabel(tr("Plays the function \"%1\" as it is.").arg(m_st->targetLabel(rl->target)), box);
        l->setWordWrap(true);
        v->addWidget(l);
        m_rowText << l->text();
        const quint32 fid = rl->target.function;
        if (const Function *f = m_doc->function(fid))
        {
            QPushButton *open = new QPushButton(tr("Open “%1”").arg(f->name()), box);
            open->setObjectName(QStringLiteral("stLayerOpen"));
            open->setToolTip(tr("Open it in the Workbench, in its own editor (↩ comes back). Double-clicking the layer does "
                                "the same. Edited there, it changes what this cue plays."));
            connect(open, &QPushButton::clicked, this, [this, fid]() { openFunction(fid); });
            const Scene *raw = qobject_cast<const Scene *>(f);
            if (raw != nullptr && !raw->values().isEmpty())
            {
                // W5: a raw scene, as layers of palettes on request.
                QHBoxLayout *buttons = new QHBoxLayout();
                buttons->setContentsMargins(0, 0, 0, 0);
                buttons->addWidget(open);
                const ShowTreeController::CapturePlan plan = m_st->planCapture(fid);
                QPushButton *cap = new QPushButton(tr("Capture into Palettes…"), box);
                cap->setObjectName(QStringLiteral("stLayerCapture"));
                cap->setEnabled(plan.ok);
                cap->setToolTip(plan.ok ? tr("Its values become layers of groups / fixtures and palettes "
                                             "(reused where the show has them), checked channel for channel in "
                                             "every cue it plays in. The scene is kept. One undo step.")
                                        : plan.why);
                connect(cap, &QPushButton::clicked, this, [this, fid]() { captureIntoPalettes(fid); });
                buttons->addWidget(cap);
                buttons->addStretch(1);
                v->addLayout(buttons);
            }
            else
            {
                v->addWidget(open, 0, Qt::AlignLeft);
            }
            const QStringList also = alsoIn(fid, cue.id);
            if (!also.isEmpty())
            {
                QLabel *note = new QLabel(tr("Also in: %1 — they change too.").arg(also.join(QStringLiteral(", "))), box);
                note->setObjectName(QStringLiteral("stLayerOpenNote"));
                note->setWordWrap(true);
                v->addWidget(note);
                m_rowText << note->text();
            }
        }
        m_rows->addWidget(box, 0, 0, 1, 5, Qt::AlignTop);
        m_pages->setCurrentWidget(m_layerPage);
        return;
    }

    QStringList keys = attributeKeys();
    // A line aim's Spread / Grouping / Cross (§3B, D16): rows of their own
    // under Position, when it aims at a line (or they are set anyway).
    const bool lineAim = rl->values.contains(KeyPosition) && m_st->isLineAim(rl->values.value(KeyPosition).look);
    if (lineAim)
        keys << KeyFormation << KeySpread << KeyGrouping << KeyCross;
    for (const QString &k : rl->values.keys())
        if (!keys.contains(k))
            keys << k;
    for (const QString &k : inherited.keys())
        if (!keys.contains(k))
            keys << k;
    if (own != nullptr)
        for (const Look &l : own->looks)
            if (!keys.contains(l.key))
                keys << l.key;
    std::sort(keys.begin(), keys.end(), keyLessThan);
    if (!keys.contains(effectKey(QStringLiteral("Other"))))
        keys << QStringLiteral("Effect.");          // "an effect…" row to add one

    // F4: what this layer sets again to exactly what tracks in, and the cue
    // each comes from ("Blue = tracked from 2.0.1").
    QHash<QString, QString> restated;
    if (own != nullptr && !list.looks)
    {
        const QList<ResolvedCue> rcs = m_st->resolved(list);
        const QStringList keysHere = m_st->repeatedLooks(list, rcs, index).value(own->id);
        const int p = keysHere.isEmpty() ? -1 : playedBefore(list, index);
        const QString from = (own->continues.isEmpty() ? own->target : own->continues).signature();
        if (p >= 0 && p < rcs.count())
            for (const ResolvedLayer &pl : rcs.at(p).passOn)
                if (pl.target.signature() == from)
                    for (const QString &k : keysHere)
                    {
                        const quint32 fc = pl.values.value(k).fromCue;
                        const CueList *fl = m_st->listOfCue(fc);
                        restated.insert(k, fl == nullptr ? QString() : m_st->cueNumber(*fl, fl->indexOf(fc)));
                    }
    }

    // A Colour with no level anywhere in the cue: the Dimmer row says so.
    bool noLevel = false;
    if (!list.looks)
    {
        const QList<ResolvedCue> rcs = resolvedOf(list);
        noLevel = index >= 0 && index < rcs.count() && hasNoLevel(rcs.at(index), *rl);
    }

    const QBrush grey = AppUtil::quietTextColor(palette());
    int row = 0;
    int section = -1;
    QStringList lacking;            // the rows no light here has: one line at the end
    const int lights = int(m_st->targetFixtures(rl->target).count());
    // Those whose definition isn't here: what they have isn't known, so a
    // layer of nothing else keeps every row.
    const QList<quint32> unknown = LayerReach::unknown(m_doc, rl->target);
    const bool nobodyKnows = lights > 0 && unknown.count() == lights;
    for (const QString &key : keys)
    {
        const bool addEffect = key == QLatin1String("Effect.");
        /* What these lights can do with it. A value set here or tracked in
           keeps its row whatever they are, so it can be seen and cleared. */
        const bool held = rl->values.contains(key) || (own != nullptr && own->look(key) != nullptr);
        // Shutter is no row of its own (UX-87): strobing is an effect, and a
        // shutter opens with its light. Only a value a show holds has one.
        if (key == KeyShutter && !held)
            continue;
        const bool reachable = !addEffect && !isEffectKey(key) && attributeKeys().contains(key);
        const QList<quint32> lacks = reachable ? m_st->lookMisses(rl->target, key) : QList<quint32>();
        const bool nobody = lights > 0 && lacks.count() == lights;
        if (nobody && !held && !nobodyKnows)
        {
            // Lights that can't move still point somewhere: that is worth a row.
            if (key != KeyPosition || !addFixedRow(row, rl->target, lacks, true, &section))
                lacking << key;
            continue;
        }
        QLabel *label = new QLabel(addEffect ? tr("Effect") : keyLabel(key), m_rowsHost);
        // Its section's title (icon, band), or inset under it: Beam's, a line aim's.
        QWidget *titleCell = sectionTitleCell(row, key, label, section);
        QLabel *value = new QLabel(m_rowsHost);
        value->setObjectName(QStringLiteral("stRow:%1").arg(key));
        QString text, origin;
        if (!addEffect && rl->values.contains(key))
        {
            const ResolvedValue &v = rl->values.value(key);
            text = isLineParamKey(key) && !v.look.none ? ShowTreeController::lineParamText(key, v.look.value)
                                                       : lookText(v.look);
            origin = originText(v);
            // From a Formation palette (Q197): says which.
            if (isLineParamKey(key) && v.formation != invalidId())
            {
                const QLCPalette *fp = m_doc->palette(v.formation);
                const QString from = tr("from Formation “%1”").arg(fp == nullptr ? tr("(missing)") : fp->name());
                origin = v.origin == Origin::Own || origin.isEmpty() ? from
                                                                     : QStringLiteral("%1 · %2").arg(from, origin);
            }
            if (key == KeyFormation && !v.look.none)
                if (const QLCPalette *fp = m_doc->palette(v.look.palettes.value(0)))
                    text = tr("%1 (%2)").arg(fp->name(), ShowTreeController::formationSummary(fp));
            // A Formation where Position isn't at a line: nothing to shape.
            if (key == KeyFormation && !lineAim && !v.look.none)
            {
                origin = origin.isEmpty() ? tr("does nothing here") : QStringLiteral("%1 · %2").arg(origin, tr("does nothing here"));
                value->setToolTip(tr("This layer's Position isn't aimed at a line target, so the Formation "
                                     "(Spread / Grouping / Cross) has nothing to shape here. Aim it at a line "
                                     "and the Formation takes effect."));
            }
            if (v.origin != Origin::Own)
            {
                QPalette pal = value->palette();
                pal.setBrush(QPalette::WindowText, grey);
                value->setPalette(pal);
                QFont f = value->font();
                f.setItalic(true);
                value->setFont(f);
            }
            else if (restated.contains(key))
            {
                // Set here to what tracks in anyway: said, with what that costs.
                const QString from = restated.value(key);
                text = from.isEmpty() ? tr("%1 = tracked").arg(text) : tr("%1 = tracked from %2").arg(text, from);
                value->setToolTip(tr("Set here to exactly what tracks in. Set again, a change to %1 stops at "
                                     "this cue instead of reaching it. ⋯ ▸ Clear (inherit) lets it track in; Tidy "
                                     "Repeats… on the cue list's page clears every such value at once, and "
                                     "nothing plays differently.")
                                  .arg(from.isEmpty() ? tr("the cue it comes from") : from));
            }
        }
        else if (isLineParamKey(key) && lineAim)
        {
            // Not set: the Aim look's own (its default +5, each light, swap).
            const QLCPalette *aimPal = m_doc->palette(rl->values.value(KeyPosition).look.palettes.value(0));
            const LineSpread::Settings ls = aimPal == nullptr ? LineSpread::Settings()
                                                              : LineSpread::fromParams(aimPal->effectParamValues());
            const QString v = key == KeySpread ? QString::number(ls.spread)
                              : key == KeyCross ? (ls.cross == LineSpread::Mirror ? QStringLiteral("mirror")
                                                                                   : QStringLiteral("swap"))
                              : ls.group == LineSpread::Halves ? QStringLiteral("halves")
                              : ls.group == 2 ? QStringLiteral("pairs") : ls.group == 3 ? QStringLiteral("threes")
                              : ls.group == 4 ? QStringLiteral("fours") : QStringLiteral("each");
            text = ShowTreeController::lineParamText(key, v);
            origin = tr("the Aim look's");
            QPalette pal = value->palette();
            pal.setBrush(QPalette::WindowText, grey);
            value->setPalette(pal);
        }
        else if (!addEffect && inherited.contains(key))
        {
            // Lit by the parent (a child layer): grey, and says so.
            text = lookText(inherited.value(key).first.look);
            origin = tr("from %1 (parent)").arg(inherited.value(key).second);
            QPalette pal = value->palette();
            pal.setBrush(QPalette::WindowText, grey);
            value->setPalette(pal);
            QFont f = value->font();
            f.setItalic(true);
            value->setFont(f);
        }
        else if (key == KeyDimmer && noLevel)
        {
            text = tr("— no level: these lights stay dark");
        }
        else
        {
            text = QStringLiteral("—");
        }
        // ONE effect / ONE formation with other layers (D10, D17).
        if (!addEffect && (key == KeyPosition || isEffectKey(key)))
        {
            QStringList others;
            for (const Target &t : m_st->spanMembers(cue.id, rl->target, key))
                if (!(t == rl->target))
                    others << m_st->targetLabel(t);
            if (!others.isEmpty())
            {
                const QString with = key == KeyPosition ? tr("one formation with %1").arg(others.join(QStringLiteral(" + ")))
                                                        : tr("one effect with %1").arg(others.join(QStringLiteral(" + ")));
                origin = origin.isEmpty() ? with : QStringLiteral("%1 · %2").arg(origin, with);
            }
        }
        // Advanced (Q343): the raw value beside the palette's name.
        if (!addEffect && rl->values.contains(key) && !rl->values.value(key).look.none)
        {
            const QString raw = rawLookText(rl->values.value(key).look);
            if (!raw.isEmpty())
                text = tr("%1 [%2]").arg(text, raw);
        }
        value->setText(origin.isEmpty() ? text : QStringLiteral("%1 — %2").arg(text, origin));
        value->setWordWrap(true);
        // A one-off value set here: "Make reusable" right by it, one click
        // (named and filed as the show's palettes of that type are).
        QWidget *valueCell = value;
        if (!addEffect && rl->values.contains(key) && rl->values.value(key).origin == Origin::Own)
        {
            QList<quint32> oneOffs;
            for (quint32 pid : rl->values.value(key).look.palettes)
                if (m_st->isInlinePalette(pid))
                    oneOffs << pid;
            if (!oneOffs.isEmpty())
            {
                // An effect made here, for here: said so, beside Make reusable.
                if (isEffectKey(key))
                {
                    value->setTextFormat(Qt::RichText);
                    value->setText(value->text().toHtmlEscaped()
                                   + QStringLiteral(" · <i>%1</i>").arg(tr("one-off")));
                }
                ValueWithLink *pair = new ValueWithLink(m_rowsHost);
                pair->setObjectName(QStringLiteral("stValueCell:%1").arg(key));
                valueCell = pair;
                QLabel *reuse = new QLabel(QStringLiteral("<a href=\"reuse\">%1</a>").arg(tr("Make reusable")),
                                           valueCell);
                reuse->setObjectName(QStringLiteral("stReuse:%1").arg(key));
                reuse->setTextFormat(Qt::RichText);
                reuse->setToolTip(tr("Keep this value as a palette (named as the show's are, e.g. \"%1\"), "
                                     "so it can be reused and adjusted everywhere at once")
                                  .arg(m_doc->palette(oneOffs.first()) == nullptr ? QString()
                                       : isEffectKey(key) ? m_st->suggestEffectName(oneOffs.first())
                                       : m_st->suggestPaletteName(m_doc->palette(oneOffs.first())->type(),
                                                                  m_doc->palette(oneOffs.first())->values())));
                connect(reuse, &QLabel::linkActivated, this, [this, oneOffs]() {
                    m_st->makeReusable(oneOffs);    // one undo step, however many
                    reloadLibrary();
                });
                pair->set(value, reuse);
            }
        }

        QLabel *reach = new QLabel(m_rowsHost);
        reach->setObjectName(QStringLiteral("stReach:%1").arg(key));
        /* Wraps: on one line "applies to 0 of 2" held its column at its whole
           width, and with the value's "Make reusable" and the title that put
           Fire Spread's layer page 10-13 px past its pane at 1024 px
           (effectRowLiveShots). */
        reach->setWordWrap(true);
        if (!addEffect && !isEffectKey(key))
        {
            // What it applies to: the value itself where there is one (a
            // Gobo by name reaches only the wheels that have that gobo).
            Look probe;
            probe.key = key;
            if (rl->values.contains(key))
                probe = rl->values.value(key).look;
            int n = 0, total = 0;
            m_st->lookReach(rl->target, probe, &n, &total);
            if (total > 0 && n < total)
            {
                const QList<quint32> misses = m_st->lookMisses(rl->target, probe);
                // Whose row it is: "Spots only"; nobody's, and set anyway: that.
                const QString goesBy = n == 0 && key == KeyPosition ? effectByTarget(m_doc, *rl) : QString();
                const QString whose = n > 0         ? LayerReach::onlySome(m_doc, rl->target, misses)
                                      : !goesBy.isEmpty() ? tr("used by the effect")
                                      : nobodyKnows ? tr("definition missing")
                                      : nobody      ? LayerReach::noneHere(key)
                                                    : tr("no such gobo");
                QStringList names;
                for (quint32 fid : misses)
                    if (const Fixture *f = m_doc->fixture(fid))
                        names << f->name();
                if (names.count() > 12)
                    names = names.mid(0, 12) << tr("…and %1 more").arg(names.count() - 12);
                QString tip = goesBy.isEmpty()
                              ? tr("Without it (they ignore this look):\n%1").arg(names.join(QLatin1Char('\n')))
                              : tr("%1 goes by this target. These lights don't move to it:\n%2")
                                .arg(goesBy, names.join(QLatin1Char('\n')));
                // A gobo name that fits several slots on a type isn't
                // guessed: say so, and offer the per-type pick.
                const QStringList ambiguous = m_st->lookAmbiguities(rl->target, probe);
                const quint32 pickPid = probe.palettes.value(0, QLCPalette::invalidId());
                if (!ambiguous.isEmpty() && pickPid != QLCPalette::invalidId())
                {
                    reach->setText(tr("%1 — ambiguous: <a href=\"pick\">pick per type…</a>")
                                   .arg(whose.toHtmlEscaped()));
                    reach->setTextFormat(Qt::RichText);
                    connect(reach, &QLabel::linkActivated, this, [this, pickPid]() { editPalette(pickPid); });
                    tip += tr("\n\nThe name fits more than one gobo on:\n%1\nPick the one it means for "
                              "that type in the Look Editor (\"Wheel of\").")
                           .arg(ambiguous.join(QLatin1Char('\n')));
                }
                else
                {
                    reach->setText(whose);
                }
                reach->setToolTip(tip);
            }
        }

        /* ✎ opens the value's palette in the Look Editor below -- except an
           effect, which opens in the designer on this layer's own fixtures
           (board Q264: Edit Effect means the designer everywhere). */
        QToolButton *editBtn = new QToolButton(m_rowsHost);
        editBtn->setText(QStringLiteral("✎"));
        quint32 editPid = QLCPalette::invalidId();
        if (!addEffect && rl->values.contains(key) && !rl->values.value(key).look.palettes.isEmpty())
            editPid = rl->values.value(key).look.palettes.first();
        const bool designIt = isEffectKey(key) && editPid != QLCPalette::invalidId()
                              && !rl->target.isEmpty();
        editBtn->setEnabled(editPid != QLCPalette::invalidId());
        editBtn->setToolTip(designIt ? tr("Design this effect on this layer's lights")
                                     : tr("Edit this value in the Look Editor"));
        {
            const quint32 ecue = cue.id;
            const quint32 elayer = own == nullptr ? invalidId() : own->id;
            const Target etarget = rl->target;
            connect(editBtn, &QToolButton::clicked, this, [this, editPid, designIt, ecue, elayer,
                                                           etarget, key]() {
                if (designIt && designEffectOnLayer(ecue, elayer, etarget, key))
                    return;
                editPalette(editPid);
            });
        }

        QToolButton *more = new QToolButton(m_rowsHost);
        more->setObjectName(QStringLiteral("stMore:%1").arg(key));
        more->setText(QStringLiteral("⋯"));
        more->setToolTip(tr("Set, clear or turn off %1 here").arg(label->text().trimmed()));
        const quint32 cueId = cue.id;
        const quint32 layerId = own == nullptr ? invalidId() : own->id;
        const Target target = rl->target;
        connect(more, &QToolButton::clicked, this, [this, cueId, layerId, key, more, target]() {
            // A carried-in layer (no layer id) becomes the cue's own when a
            // value is set on it, in the same undo step.
            const QPoint at = more->mapToGlobal(QPoint(0, more->height()));
            if (isLineParamKey(key))
            {
                QMenu menu(this);
                lineParamMenu(&menu, cueId, layerId, layerId == invalidId() ? target : Target(), key);
                menu.exec(at);
                return;
            }
            attributeMenu(cueId, layerId, layerId == invalidId() ? target : Target(), target, key, at);
        });

        m_rows->addWidget(titleCell, row, 0);
        // Nothing to say about its reach (an effect): the value takes that
        // column too, rather than wrapping in half the row.
        if (reach->text().isEmpty())
        {
            delete reach;
            m_rows->addWidget(valueCell, row, 1, 1, 2);
        }
        else
        {
            m_rows->addWidget(valueCell, row, 1);
            m_rows->addWidget(reach, row, 2);
        }
        m_rows->addWidget(editBtn, row, 3);
        m_rows->addWidget(more, row, 4);
        m_rowText << QStringLiteral("%1 | %2 | %3").arg(label->text().trimmed(), text, origin);
        ++row;
        // Where the lights that don't take the position point instead.
        if (key == KeyPosition && !lacks.isEmpty())
            addFixedRow(row, rl->target, lacks, false);
        // Under an effect, as under a line aim's Position: what it runs on,
        // what it moves, and each of its settings with where it comes from.
        if (!addEffect && isEffectKey(key) && rl->values.contains(key))
            row = addEffectRows(row, cue.id, layerId, target, *rl, key);
        // Under a line aim's Position: where each light lands, numbered by
        // where they hang along the line (the formation's, if one).
        if (key == KeyPosition && lineAim)
        {
            const Scene *sc = qobject_cast<const Scene *>(m_doc->function(m_st->layerScene(cue.id, rl->target)));
            const QLCPalette *aimPal = nullptr;
            if (sc != nullptr)
                for (quint32 pid : sc->palettes())
                    if (const QLCPalette *p = m_doc->palette(pid))
                        if (p->type() == QLCPalette::Aim)
                            aimPal = p;
            if (aimPal == nullptr)
                aimPal = m_doc->palette(rl->values.value(KeyPosition).look.palettes.value(0));
            LineSpreadPreview *strip = new LineSpreadPreview(m_doc, m_rowsHost);
            strip->setObjectName("stLineStrip");
            strip->setLook(sc, aimPal);
            m_rows->addWidget(strip, row, 1, 1, 4);
            ++row;
            // The plan view (D19): from above, the beams now and, as rings,
            // where the cue before put the same lights.
            const Scene *prevSc = nullptr;
            const QLCPalette *prevPal = nullptr;
            if (index > 0)
            {
                prevSc = qobject_cast<const Scene *>(
                    m_doc->function(m_st->layerScene(list.cues.at(index - 1).id, rl->target)));
                if (prevSc != nullptr)
                    for (quint32 pid : prevSc->palettes())
                        if (const QLCPalette *pp = m_doc->palette(pid))
                            if (pp->type() == QLCPalette::Aim)
                                prevPal = pp;
            }
            LinePlanView *planView = new LinePlanView(m_doc, m_rowsHost);
            planView->setObjectName("stLinePlan");
            planView->setFormation(sc, aimPal, prevSc, prevPal);
            m_rows->addWidget(planView, row, 1, 1, 4);
            ++row;
            connect(strip, &LineSpreadPreview::popOutRequested, this, &ShowTreeView::openLinePlanWindow);
            connect(planView, &LinePlanView::popOutRequested, this, &ShowTreeView::openLinePlanWindow);
            if (m_planWindow != nullptr)
            {
                m_planWindow->setFormation(sc, aimPal, prevSc, prevPal);
                m_planFed = true;
            }
        }
        /* Under an AREA aim's Position (AREA_COVER.md): the area from above,
           each light's zone, its beam's footprint at subject height and the
           gaps no beam reaches, with how much of the area that covers. */
        else if (key == KeyPosition && rl->values.contains(KeyPosition) && areaAimPalette(rl->values.value(KeyPosition).look) != nullptr)
        {
            const QLCPalette *aimPal = areaAimPalette(rl->values.value(KeyPosition).look);
            const Scene *sc = qobject_cast<const Scene *>(m_doc->function(m_st->layerScene(cue.id, rl->target)));
            if (sc != nullptr)
            {
                LinePlanView *planView = new LinePlanView(m_doc, m_rowsHost);
                planView->setObjectName("stLinePlan");
                planView->setFormation(sc, aimPal);
                QLabel *covers = new QLabel(m_rowsHost);
                covers->setObjectName("stAreaCover");
                covers->setWordWrap(true);
                covers->setTextFormat(Qt::PlainText);
                covers->setText(planView->caption());
                // Point at the centre (the look's own option): say so, not the zones.
                covers->setToolTip(AreaCover::pointsAtCentre(aimPal)
                    ? tr("Point at the centre: every light at its centre, at subject height above the "
                         "deck or riser there. Hatched: what no beam reaches at the width its zoom has now.")
                    : tr("Each light takes its own part of the area, by where it hangs, and "
                         "aims at subject height above the deck or riser there. Hatched: what "
                         "no beam reaches at the width its zoom has now."));
                m_rows->addWidget(covers, row, 1, 1, 4);
                ++row;
                m_rows->addWidget(planView, row, 1, 1, 4);
                ++row;
                connect(planView, &LinePlanView::popOutRequested, this, &ShowTreeView::openLinePlanWindow);
                if (m_planWindow != nullptr)
                {
                    m_planWindow->setFormation(sc, aimPal, nullptr, nullptr);
                    m_planFed = true;
                }
            }
        }
        // Under a STORED position (PanTilt and the like, not an aim): where
        // each head's beam lands, solved forward from its DMX, and what it hits.
        else if (key == KeyPosition && rl->values.contains(KeyPosition))
        {
            QList<const QLCPalette *> pals;
            bool aims = false;
            for (quint32 pid : rl->values.value(KeyPosition).look.palettes)
                if (const QLCPalette *pp = m_doc->palette(pid))
                {
                    aims = aims || pp->type() == QLCPalette::Aim || pp->type() == QLCPalette::Formation;
                    pals << pp;
                }
            const QList<QList<quint32>> heads = LineFormation::targetHeads(m_doc, m_st, rl->target);
            if (!aims && !pals.isEmpty() && !heads.isEmpty())
            {
                LinePlanView *planView = new LinePlanView(m_doc, m_rowsHost);
                planView->setObjectName("stLinePlan");
                planView->setPositions(heads, pals);
                // Nothing to draw: one line says so, not an empty plan over
                // the rows below.
                const bool nothing = planView->beams().isEmpty();
                // The value is named on the row above: only where it lands.
                QString where = nothing ? tr("No pan or tilt stored for these lights.")
                                        : planView->formation().landingSummary();
                if (!where.isEmpty())
                    where[0] = where.at(0).toUpper();
                QLabel *lands = new QLabel(where, m_rowsHost);
                lands->setObjectName("stPositionLanding");
                lands->setWordWrap(true);
                lands->setTextFormat(Qt::PlainText);
                lands->setToolTip(tr("Where these lights' stored pan and tilt put their beams, worked "
                                     "out from the DMX as the rig view does: on the stage, at a target, "
                                     "off stage, into the audience or into the air."));
                m_rows->addWidget(lands, row, 1, 1, 4);
                ++row;
                if (nothing)
                {
                    AppUtil::setThemedText(lands);
                    delete planView;
                }
                else
                {
                    m_rows->addWidget(planView, row, 1, 1, 4);
                    ++row;
                    connect(planView, &LinePlanView::popOutRequested, this, &ShowTreeView::openLinePlanWindow);
                }
                if (m_planWindow != nullptr)
                {
                    m_planWindow->setPositions(heads, pals);
                    m_planFed = true;
                }
            }
        }
    }
    m_bands->finish(row);
    addLackingRow(row, lacking, rl->target, unknown);
    m_rows->setRowStretch(row, 1);
    m_pages->setCurrentWidget(m_layerPage);
}

bool ShowTreeView::addFixedRow(int &row, const Target &target, const QList<quint32> &fixed, bool ownRow, int *section)
{
    QList<quint32> lights;
    const QString where = LayerReach::whereFixed(m_doc, target, fixed, &lights);
    if (where.isEmpty())
        return false;
    QLabel *line = new QLabel(m_rowsHost);
    line->setObjectName(QStringLiteral("stFixed"));
    line->setWordWrap(true);
    line->setTextFormat(Qt::RichText);
    line->setText(QStringLiteral("%1 <a href=\"plot\">%2</a>").arg(where.toHtmlEscaped(), tr("Show on the Plot").toHtmlEscaped()));
    line->setToolTip(tr("These lights have no pan or tilt: they point where they were hung and focused, "
                        "whatever the cue says. Move or re-aim them on the plot."));
    connect(line, &QLabel::linkActivated, this, [this, lights]() { emit showOnPlot(lights); });
    if (ownRow)
    {
        QLabel *label = new QLabel(keyLabel(KeyPosition), m_rowsHost);
        QWidget *titleCell = sectionTitleCell(row, KeyPosition, label, *section);
        m_rows->addWidget(titleCell, row, 0);
        m_rowText << QStringLiteral("%1 | %2 | ").arg(label->text().trimmed(), where);
    }
    else
    {
        AppUtil::setThemedText(line);
        m_rowText << QStringLiteral(" | %1 | ").arg(where);
    }
    m_rows->addWidget(line, row, 1, 1, 4);
    ++row;
    return true;
}

void ShowTreeView::addLackingRow(int &row, const QStringList &keys, const Target &target, const QList<quint32> &unknown)
{
    /* What these lights can't do is no line of its own (owner, 2026-12-29):
       the page's ⓘ and the Contains line's hover say it. Only what is wrong,
       a definition that isn't there, stays on the page. */
    m_layerLacks = LayerReach::noneOfThese(keys, int(m_st->targetFixtures(target).count()));
    if (m_layerLacks.isEmpty())
        return;
    if (!unknown.isEmpty())
        m_layerLacks += QLatin1Char(' ') + LayerReach::notCounting(m_doc, target, unknown);
    m_layerContents->setToolTip(m_layerContents->toolTip().isEmpty()
                                ? m_layerLacks : m_layerContents->toolTip() + QLatin1Char('\n') + m_layerLacks);
    if (unknown.isEmpty())
        return;
    const QString text = LayerReach::missing(m_doc, target, unknown);
    QLabel *line = new QLabel(text, m_rowsHost);
    line->setObjectName(QStringLiteral("stLacking"));
    line->setWordWrap(true);
    line->setToolTip(tr("What a light can do comes from its fixture definition. Without it, a row they could use "
                        "may be missing here."));
    AppUtil::setThemedText(line);
    m_rows->addWidget(line, row, 0, 1, 5);
    m_rowText << QStringLiteral(" | %1 | ").arg(text);
    ++row;
}

/* An effect setting's line in attributeRows(). */
static QString effectRowLine(const EffectRows::Row &r)
{
    return r.inactive.isEmpty() ? QStringLiteral("%1 | %2 | %3").arg(r.label, r.text, r.origin)
                                : QStringLiteral("%1 | %2 | %3 | %4").arg(r.label, r.text, r.origin, r.inactive);
}

int ShowTreeView::addEffectRows(int row, quint32 cueId, quint32 layerId, const Target &target,
                                const ResolvedLayer &rl, const QString &key)
{
    const ResolvedValue &v = rl.values.value(key);
    if (v.look.none)
        return row;
    const QList<Target> span = m_st->spanMembers(cueId, rl.target, key);
    const QLCPalette *fx = EffectRows::effectPalette(m_doc, v.look);
    const quint32 fxId = fx == nullptr ? QLCPalette::invalidId() : fx->id();
    /* The depth rule (UX-86): an effect's Tune it settings (a script's
       `tune: true`) go last, under one More Effect Settings fold -- closed
       at Student and Standard until opened (the session keeps it), the page
       as built at Advanced. Closed, it counts the ones set away from their
       default. */
    QList<EffectRows::Row> all = EffectRows::rows(m_doc, rl, key, v, originText(v), span, cueId);
    std::stable_partition(all.begin(), all.end(), [](const EffectRows::Row &r) { return !(r.editable && r.def.tune); });
    const ShowLevel *lv = ShowLevel::instance();
    const bool foldTune = lv->applies() && lv->effectiveLevel() != ShowLevel::Advanced;
    const bool tuneOpen = !foldTune || MoreFold::sessionOpen(QStringLiteral("effectTune"));
    bool folded = false;
    EffectBlock block;
    block.layer = rl;
    block.key = key;
    block.carried = originText(v);
    block.span = span;
    block.cueId = cueId;
    block.palette = fxId;
    block.rows = all;
    block.tuneOpen = tuneOpen;
    for (const EffectRows::Row &r : all)
    {
        block.widgets << EffectRowWidgets();
        EffectRowWidgets &cells = block.widgets.last();
        if (foldTune && r.editable && r.def.tune && !folded)
        {
            folded = true;
            int set = 0;
            for (const EffectRows::Row &t : all)
                if (t.editable && t.def.tune && qAbs(t.value - double(t.def.defaultValue)) > 1e-6)
                    ++set;
            MoreFold *fold = new MoreFold(tr("Effect Settings"), QStringLiteral("effectTune"), m_rowsHost);
            fold->setObjectName(QStringLiteral("stEffectMore:%1").arg(key));
            fold->setToolTip(tr("The effect's finer settings. Open, they stay open for every effect "
                                "until the show is closed."));
            fold->setCount(set);
            connect(fold, &QToolButton::toggled, this, [this]() {
                // after the click: rebuilding the page deletes this button
                QTimer::singleShot(0, this, &ShowTreeView::slotTreeChanged);
            });
            m_rows->addWidget(fold, row, 0, 1, 5, Qt::AlignLeft);
            block.fold = fold;
            block.foldText = int(m_rowText.count());
            m_rowText << QStringLiteral("%1 | %2").arg(fold->text(), tuneOpen ? tr("open") : tr("closed"));
            ++row;
        }
        if (!tuneOpen && r.editable && r.def.tune)
            continue;
        QLabel *label = new QLabel(r.label, m_rowsHost);
        AttributeSections::makeChild(label);        // the effect's children, inset under it
        label->setWordWrap(true);       // a long name wraps; it never runs off the edge
        label->setToolTip(r.tip);

        // Where a change goes, a fork's way back, Fire Spread's colours and
        // its starting point: a control of their own across the row.
        if (QWidget *control = effectRowControl(r, cueId, layerId, target, key))
        {
            m_rows->addWidget(label, row, 0);
            m_rows->addWidget(control, row, 1, 1, 4);
            const QString shown = r.id == QLatin1String("scope")
                                  ? (effectScope(fxId) == EffectRows::Everywhere ? tr("Everywhere") : tr("This cue"))
                                  : r.text;
            if (r.id == QLatin1String("mark"))
            {
                cells.mark = control;
                cells.text = int(m_rowText.count());
            }
            m_rowText << QStringLiteral("%1 | %2 | %3").arg(r.label, shown,
                                                            r.id == QLatin1String("scope") ? r.text : r.origin);
            ++row;
            continue;
        }

        ClickableLabel *value = new ClickableLabel(QString(), m_rowsHost);
        cells.value = value;
        value->setObjectName(QStringLiteral("stRow:%1/%2").arg(key, r.id));
        /* Runs: a click on the row offers Loop / Once / N times (the same
           menu as the effect row's ⋯ ▸ Runs), where the look is editable. */
        const bool runsRow = r.id == QLatin1String("runs") && !v.look.palettes.isEmpty();
        if (runsRow)
        {
            const QList<quint32> pids = v.look.palettes;
            value->setCursor(Qt::PointingHandCursor);
            QPointer<QLabel> at(value);
            value->onClick = [this, pids, at]() {
                // after the click is handled: the menu's choice rebuilds these rows
                QTimer::singleShot(0, this, [this, pids, at]() {
                    if (at != nullptr)
                        showRunsMenu(pids, at);
                });
            };
        }
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        const bool isList = r.editable && fxId != QLCPalette::invalidId() && !r.def.enumValues.isEmpty();
        showEffectRowValue(value, r, isList);
        // Another of its settings decides it (UX-68): greyed, saying why.
        if (!r.inactive.isEmpty())
        {
            label->setEnabled(false);
            value->setEnabled(false);
        }
        m_rows->addWidget(label, row, 0);

        /* A setting is set right on its row, live, as in the designer: a
           slider for a number (the effect follows the handle; let go and it
           is kept, in the scope above), a list for a choice. */
        QWidget *cell = value;
        if (r.editable && fxId != QLCPalette::invalidId())
        {
            const EffectScript::ParamDef def = r.def;
            QWidget *live = nullptr;
            if (!def.enumValues.isEmpty())
            {
                QComboBox *combo = new QComboBox(m_rowsHost);
                EffectParamSlider::wheelOnlyWhenFocused(combo);     // scrolling the page never sets it
                combo->addItems(def.enumValues);
                combo->setCurrentIndex(qBound(0, int(std::lround(r.value)), int(def.enumValues.size()) - 1));
                combo->setToolTip(r.tip);
                combo->setProperty("kept", combo->currentIndex());
                connect(combo, QOverload<int>::of(&QComboBox::activated), this,
                        [this, cueId, layerId, target, key, def, combo](int i) {
                    if (i == combo->property("kept").toInt())
                        return;                 // the same again: nothing to change (or fork)
                    // after the click: the change rebuilds these rows
                    QTimer::singleShot(0, this, [this, cueId, layerId, target, key, def, i]() {
                        setEffectParam(cueId, layerId, key, def.name, i, target);
                    });
                });
                live = combo;
            }
            else if (def.max > def.min)
            {
                QPointer<QLabel> shownAt(value);
                EffectParamSlider *slider = new EffectParamSlider(m_doc, fxId, def, r.value,
                    [this, cueId, layerId, target, key, def](double d) {
                        // Let go: kept (no step when its copy has it), and
                        // the tree's change held while it moved shown.
                        m_holdEffectRows = false;
                        setEffectParam(cueId, layerId, key, def.name, d, target);
                        if (m_heldTreeChange)
                        {
                            m_heldTreeChange = false;
                            slotTreeChanged();
                        }
                    },
                    [this, shownAt, def, key](double d) {
                        if (shownAt != nullptr)
                            shownAt->setText(EffectRows::valueText(def, d));
                        if (def.name == ShadowCast::heightKey())
                            liveShadowMark(key, d);
                    }, m_rowsHost);
                // Before the first change: the palette it plays on -- a copy
                // for this cue when the change is this cue's only.
                slider->setBegin([this, cueId, layerId, target, key, fxId]() {
                    const Target t = layerId == invalidId() ? target : Target();
                    const bool wasHeld = m_holdEffectRows;
                    m_holdEffectRows = true;
                    bool forked = false;
                    const quint32 pid = EffectRows::paletteToChange(m_doc, cueId, layerId, t, key,
                                                                    effectScope(fxId), &forked);
                    if (!forked || m_doc->palette(pid) == nullptr)
                    {
                        // Nothing made (or nothing to play on): nothing to
                        // hold -- a change that came meanwhile is shown,
                        // once this call is done with the page.
                        m_holdEffectRows = wasHeld;
                        if (!wasHeld && m_heldTreeChange)
                        {
                            m_heldTreeChange = false;
                            QTimer::singleShot(0, this, &ShowTreeView::slotTreeChanged);
                        }
                    }
                    return pid;
                }, this);
                live = slider;
                live->setToolTip(r.tip);
            }
            if (live != nullptr)
            {
                live->setObjectName(QStringLiteral("stLive:%1/%2").arg(key, r.id));
                live->setEnabled(r.inactive.isEmpty());
                cells.live = live;
                cell = new QWidget(m_rowsHost);
                QHBoxLayout *h = new QHBoxLayout(cell);
                h->setContentsMargins(0, 0, 0, 0);
                live->setParent(cell);
                value->setParent(cell);
                h->addWidget(live, 2);
                h->addWidget(value, 3);
            }
        }
        m_rows->addWidget(cell, row, 1, 1, r.editable ? 3 : 4);
        if (r.editable)
        {
            QToolButton *more = new QToolButton(m_rowsHost);
            more->setObjectName(QStringLiteral("stMore:%1/%2").arg(key, r.id));
            more->setText(QStringLiteral("⋯"));
            more->setToolTip(tr("Set %1 here: a value, a typed value, or back to its default").arg(r.label));
            const EffectScript::ParamDef def = r.def;
            more->setProperty("now", r.value);
            cells.more = more;
            connect(more, &QToolButton::clicked, this, [this, cueId, layerId, target, key, def, more]() {
                QMenu menu(this);
                effectParamMenu(&menu, cueId, layerId, target, key, def, more->property("now").toDouble());
                menu.exec(more->mapToGlobal(QPoint(0, more->height())));
            });
            m_rows->addWidget(more, row, 4);
        }
        cells.text = int(m_rowText.count());
        m_rowText << effectRowLine(r);
        ++row;
    }
    m_effectBlocks << block;
    return row;
}

void ShowTreeView::showEffectRowValue(QLabel *value, const EffectRows::Row &r, bool list)
{
    value->setPalette(QPalette());
    QFont f = value->font();
    f.setItalic(r.inherited);
    value->setFont(f);
    if (r.inherited)
    {
        QPalette pal = value->palette();
        pal.setBrush(QPalette::WindowText, AppUtil::quietTextColor(palette()));
        value->setPalette(pal);
    }
    // A list says the value; the text beside it where it is from.
    const QString why = r.inactive.isEmpty() ? r.origin : r.inactive;
    value->setText(list && r.inactive.isEmpty() ? r.origin
                   : why.isEmpty() ? r.text : QStringLiteral("%1 — %2").arg(r.text, why));
    value->setToolTip(r.tip);
    TwoLines::apply(value);     // after its text is final: capped to two lines, the tooltip has it whole
}

bool ShowTreeView::refreshEffectRows(const QList<quint32> &palettes)
{
    if (m_pages->currentWidget() != m_layerPage)
        return false;
    // All of them first: a page half updated is then not rebuilt.
    QList<QPair<int, QList<EffectRows::Row>>> fresh;
    for (quint32 pid : palettes)
    {
        bool found = false;
        for (int b = 0; b < m_effectBlocks.count(); ++b)
        {
            const EffectBlock &block = m_effectBlocks.at(b);
            if (block.palette != pid)
                continue;
            found = true;
            QList<EffectRows::Row> now = EffectRows::rows(m_doc, block.layer, block.key,
                                                          block.layer.values.value(block.key), block.carried,
                                                          block.span, block.cueId);
            std::stable_partition(now.begin(), now.end(),
                                  [](const EffectRows::Row &r) { return !(r.editable && r.def.tune); });
            if (now.count() != block.rows.count())
                return false;
            for (int i = 0; i < now.count(); ++i)
            {
                const EffectRows::Row &a = block.rows.at(i), &z = now.at(i);
                if (a.id != z.id || a.editable != z.editable || a.inactive.isEmpty() != z.inactive.isEmpty())
                    return false;
                // The rest (what it runs on, its colours, its fork) has no
                // value a fader moves: changed, it is another page. But a
                // Shadow's mark, which goes by how tall it is.
                if (!a.editable && a.id != QLatin1String("mark") && (a.text != z.text || a.origin != z.origin || a.tip != z.tip
                                    || a.palettes != z.palettes))
                    return false;
            }
            fresh << qMakePair(b, now);
        }
        if (!found)
            return false;
    }
    for (const auto &f : std::as_const(fresh))
    {
        EffectBlock &block = m_effectBlocks[f.first];
        int set = 0;
        for (int i = 0; i < f.second.count(); ++i)
        {
            const EffectRows::Row &r = f.second.at(i), was = block.rows.at(i);
            if (r.editable && r.def.tune && qAbs(r.value - double(r.def.defaultValue)) > 1e-6)
                ++set;
            const EffectRowWidgets &w = block.widgets.at(i);
            if (!w.mark.isNull())
            {
                showShadowMark(w.mark, r, block.cueId);
                if (w.text >= 0 && w.text < m_rowText.count())
                    m_rowText[w.text] = QStringLiteral("%1 | %2 | %3").arg(r.label, r.text, r.origin);
                continue;
            }
            if (!r.editable || w.value.isNull()
                || (r.value == was.value && r.text == was.text && r.origin == was.origin && r.tip == was.tip
                    && r.inactive == was.inactive))
                continue;
            QComboBox *combo = qobject_cast<QComboBox *>(w.live);
            EffectParamSlider *slider = qobject_cast<EffectParamSlider *>(w.live);
            if (slider != nullptr && slider->previewing())
                continue;       // moved here right now: its own value stands
            if (slider != nullptr)
                slider->follow(r.value);
            if (combo != nullptr)
            {
                // Never `activated`: only a pick here sets it.
                combo->setCurrentIndex(qBound(0, int(std::lround(r.value)), combo->count() - 1));
                combo->setProperty("kept", combo->currentIndex());
            }
            if (w.live != nullptr)
                w.live->setToolTip(r.tip);
            if (w.more != nullptr)
                w.more->setProperty("now", r.value);
            showEffectRowValue(w.value, r, combo != nullptr);
            if (w.text >= 0 && w.text < m_rowText.count())
                m_rowText[w.text] = effectRowLine(r);
        }
        if (block.fold != nullptr)
        {
            block.fold->setCount(set);
            m_rowText[block.foldText] = QStringLiteral("%1 | %2").arg(block.fold->text(),
                                                                       block.tuneOpen ? tr("open") : tr("closed"));
        }
        block.rows = f.second;
    }
    return true;
}

EffectRows::Scope ShowTreeView::effectScope(quint32 paletteId) const
{
    return m_effectEverywhere.contains(paletteId) && !m_st->isInlinePalette(paletteId)
           ? EffectRows::Everywhere : EffectRows::ThisCue;
}

QWidget *ShowTreeView::effectRowControl(const EffectRows::Row &r, quint32 cueId, quint32 layerId,
                                        const Target &target, const QString &key)
{
    if (r.id == QLatin1String("scope"))
    {
        /* This cue (the default: a shared palette is forked for this cue) or
           Everywhere (the palette itself): what a change below does. */
        const quint32 pid = r.palettes.value(0, QLCPalette::invalidId());
        QWidget *cell = new QWidget(m_rowsHost);
        QHBoxLayout *h = new QHBoxLayout(cell);
        h->setContentsMargins(0, 0, 0, 0);
        QToolButton *here = new QToolButton(cell), *all = new QToolButton(cell);
        here->setObjectName(QStringLiteral("stEffectScope:%1/thisCue").arg(key));
        all->setObjectName(QStringLiteral("stEffectScope:%1/everywhere").arg(key));
        here->setText(tr("This Cue"));
        all->setText(tr("Everywhere"));
        here->setToolTip(r.tip);
        all->setToolTip(r.tip);
        for (QToolButton *b : { here, all })
        {
            b->setCheckable(true);
            b->setAutoExclusive(true);
            h->addWidget(b);
        }
        (effectScope(pid) == EffectRows::Everywhere ? all : here)->setChecked(true);
        QLabel *uses = new QLabel(r.text, cell);
        uses->setObjectName(QStringLiteral("stEffectScopeUses:%1").arg(key));
        uses->setWordWrap(true);
        uses->setToolTip(r.tip);
        h->addWidget(uses, 1);
        connect(all, &QToolButton::toggled, this, [this, pid](bool on) {
            if (on)
                m_effectEverywhere.insert(pid);
            else
                m_effectEverywhere.remove(pid);
            // The rows' text says it (attributeRows); nothing else changes.
            for (QString &line : m_rowText)
                if (line.startsWith(tr("Changes") + QStringLiteral(" | ")))
                    line = QStringLiteral("%1 | %2 | %3").arg(tr("Changes"), on ? tr("Everywhere") : tr("This cue"),
                                                              line.section(QStringLiteral(" | "), 2));
        });
        return cell;
    }
    if (r.id == QLatin1String("fork"))
    {
        const QLCPalette *src = m_doc->palette(r.palettes.value(0, QLCPalette::invalidId()));
        if (src == nullptr)
            return nullptr;
        if (!EffectRows::canFoldBack(m_doc, cueId, layerId, layerId == invalidId() ? target : Target(), key))
        {
            // Carried in from the cue that sets it: folded back there.
            QLabel *from = new QLabel(tr("%1 · fold it back in the cue that sets it").arg(r.text), m_rowsHost);
            from->setObjectName(QStringLiteral("stEffectFoldBack:%1").arg(key));
            from->setWordWrap(true);
            from->setToolTip(r.tip);
            return from;
        }
        QLabel *fold = new QLabel(QStringLiteral("%1 · <a href=\"fold\">%2</a>")
                                  .arg(r.text.toHtmlEscaped(), tr("Fold back into “%1”").arg(src->name()).toHtmlEscaped()),
                                  m_rowsHost);
        fold->setObjectName(QStringLiteral("stEffectFoldBack:%1").arg(key));
        fold->setTextFormat(Qt::RichText);
        fold->setWordWrap(true);
        fold->setToolTip(r.tip);
        connect(fold, &QLabel::linkActivated, this, [this, cueId, layerId, target, key]() {
            // after the click: folding back rebuilds these rows
            QTimer::singleShot(0, this, [this, cueId, layerId, target, key]() {
                EffectRows::foldBack(m_doc, cueId, layerId, layerId == invalidId() ? target : Target(), key);
            });
        });
        return fold;
    }
    if (r.id == QLatin1String("frontBehind"))
    {
        /* The effect's two colours by its own names (Fire Spread's Front and
           Behind, Ring's Ring and Tail), always here: a swatch each, the
           colour picked in the docked picker, seeded with what plays. */
        QWidget *cell = new QWidget(m_rowsHost);
        QHBoxLayout *h = new QHBoxLayout(cell);
        h->setContentsMargins(0, 0, 0, 0);
        for (int i = 0; i < 2; ++i)
        {
            const QLCPalette *c = m_doc->palette(r.palettes.value(i, QLCPalette::invalidId()));
            const QColor colour = c == nullptr ? QColor() : c->colorValue();
            QPushButton *b = new QPushButton(cell);
            b->setObjectName(i == 0 ? QStringLiteral("stEffectFront:%1").arg(key)
                                    : QStringLiteral("stEffectBehind:%1").arg(key));
            const QString name = r.colourNames.value(i);
            if (colour.isValid())
            {
                QPixmap pm(16, 16);
                pm.fill(colour);
                b->setIcon(QIcon(pm));
                // Elided: a long one-off name ("Purple · 2 Oohs Lanterns") made the page
                // wider than its pane at 1024 px (UX-34); the tooltip has it whole.
                // 80 px each, not 105: the pair spans the value's columns.
                b->setText(b->fontMetrics().elidedText(QStringLiteral("%1: %2").arg(name, c->name()),
                                                       Qt::ElideRight, 80));
            }
            else
                b->setText(QStringLiteral("+ ") + name);
            b->setProperty("colour", colour.isValid() ? colour.name() : QString());
            b->setEnabled(i == 0 || !r.palettes.isEmpty());
            b->setToolTip((c != nullptr ? QStringLiteral("%1: %2\n").arg(name, c->name()) : QString()) + r.tip
                          + (r.fromLayer ? QStringLiteral(" ")
                                   + tr("These are the layer's Colour now: picking one gives the effect its own.")
                                   : QString()));
            connect(b, &QPushButton::clicked, this, [this, cueId, layerId, target, key, i, colour, name]() {
                QColorDialog *picker = new QColorDialog(colour.isValid() ? colour : QColor(Qt::red));
                picker->setObjectName("stPickerEffectColour");
                picker->setWindowFlags(Qt::Widget);
                picker->setOptions(QColorDialog::NoButtons | QColorDialog::DontUseNativeDialog);
                openDockedPicker(tr("%1 colour").arg(name), picker, picker,
                                 [this, cueId, layerId, target, key, i, picker]() {
                    const QColor c = picker->currentColor();
                    const QLCPalette *fx = EffectRows::playing(m_doc, cueId, layerId,
                                                               layerId == invalidId() ? target : Target(), key);
                    EffectRows::setFrontBehind(m_doc, cueId, layerId, layerId == invalidId() ? target : Target(),
                                               key, i, c,
                                               effectScope(fx == nullptr ? QLCPalette::invalidId() : fx->id()));
                });
            });
            h->addWidget(b);
        }
        if (r.fromLayer)
        {
            QLabel *from = new QLabel(tr("the layer's Colour"), cell);
            QFont f = from->font();
            f.setItalic(true);
            from->setFont(f);
            h->addWidget(from);
        }
        h->addStretch(1);
        return cell;
    }
    if (r.id == QLatin1String("startsFrom"))
    {
        /* The point it spreads from: the layer's Aim target, picked here. */
        QWidget *cell = new QWidget(m_rowsHost);
        QHBoxLayout *h = new QHBoxLayout(cell);
        h->setContentsMargins(0, 0, 0, 0);
        QComboBox *combo = new QComboBox(cell);
        combo->setObjectName(QStringLiteral("stEffectStartsFrom:%1").arg(key));
        EffectParamSlider::wheelOnlyWhenFocused(combo);
        combo->addItem(r.noTarget, QVariant::fromValue(quint32(invalidId())));
        QList<const StageTarget *> targets;
        if (const MonitorProperties *mp = m_doc->monitorProperties())
            for (const StageTarget *t : mp->stageTargets())
                if (!t->name().isEmpty() && (mp->targetOnStage(t) || t->id() == r.targetId))
                    targets << t;
        std::sort(targets.begin(), targets.end(), [](const StageTarget *a, const StageTarget *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        // Said on each: the one a follow spot is on takes the effect along.
        const QHash<quint32, QString> followed = EffectRows::followedTargets(m_doc, cueId);
        for (const StageTarget *t : targets)
            combo->addItem(followed.contains(t->id()) ? tr("%1 (follow spot)").arg(t->name()) : t->name(),
                           QVariant::fromValue(t->id()));
        const int at = combo->findData(QVariant::fromValue(r.targetId));
        combo->setCurrentIndex(at < 0 ? 0 : at);
        combo->setToolTip(targets.isEmpty()
                          ? r.tip + QStringLiteral(" ") + tr("No targets yet: Lighting Studio ▸ Add ▸ Add Target.")
                          : r.tip);
        const quint32 now = r.targetId;
        connect(combo, QOverload<int>::of(&QComboBox::activated), this,
                [this, cueId, layerId, target, combo, now](int i) {
            const quint32 tid = combo->itemData(i).value<quint32>();
            if (tid == now)
                return;                         // the same again: nothing to change
            QTimer::singleShot(0, this, [this, cueId, layerId, target, tid]() {
                EffectRows::setStartsFrom(m_doc, cueId, layerId, layerId == invalidId() ? target : Target(), tid);
            });
        });
        h->addWidget(combo);
        if (!r.origin.isEmpty())
        {
            QLabel *from = new QLabel(r.origin, cell);
            QFont f = from->font();
            f.setItalic(true);
            from->setFont(f);
            h->addWidget(from);
        }
        h->addStretch(1);
        return cell;
    }
    if (r.id == QLatin1String("mark"))
    {
        /* Where Shadow's person has to stand, in words, and the way there. */
        QWidget *cell = new QWidget(m_rowsHost);
        QVBoxLayout *v = new QVBoxLayout(cell);
        v->setContentsMargins(0, 0, 0, 0);
        QLabel *say = new QLabel(cell);
        say->setObjectName(QStringLiteral("stEffectMark:%1").arg(key));
        say->setTextFormat(Qt::PlainText);
        say->setWordWrap(true);
        v->addWidget(say);
        QPushButton *move = new QPushButton(cell);
        move->setObjectName(QStringLiteral("stEffectMarkMove:%1").arg(key));
        connect(move, &QPushButton::clicked, this, [this, cueId, move]() {
            const quint32 tid = move->property("target").value<quint32>();
            const QVector3D at = move->property("mark").value<QVector3D>();
            // The button goes with the move: not the next one along gets the keyboard.
            if (move->hasFocus())
                m_tree->setFocus(Qt::OtherFocusReason);
            // after the click: the move rebuilds these rows
            QTimer::singleShot(0, this, [this, cueId, tid, at]() { moveOntoMark(cueId, tid, at); });
        });
        v->addWidget(move, 0, Qt::AlignLeft);
        showShadowMark(cell, r, cueId);
        return cell;
    }
    return nullptr;
}

void ShowTreeView::showShadowMark(QWidget *mark, const EffectRows::Row &r, quint32 cueId)
{
    if (QLabel *say = mark->findChild<QLabel *>())
    {
        say->setText(r.text);
        say->setToolTip(r.tip);
    }
    QPushButton *move = mark->findChild<QPushButton *>();
    if (move == nullptr)
        return;
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(r.targetId);
    const QString who = t == nullptr ? QString() : t->name();
    // Not there when there is nobody to move, or nowhere to move them.
    move->setVisible(r.canMove);
    move->setText(tr("Move %1 There").arg(move->fontMetrics().elidedText(who, Qt::ElideRight, 160))
                  .replace(QLatin1Char('&'), QLatin1String("&&")));
    move->setProperty("target", QVariant::fromValue(r.targetId));
    move->setProperty("mark", QVariant::fromValue(r.mark));
    move->setToolTip(movesInCue(cueId)
                     ? tr("Puts %1 on the mark from this cue on, as a drag of theirs in this cue would. One undo step.").arg(who)
                     : tr("Puts %1 on the mark. This show doesn't use Blocking, so they stand there in every cue. "
                          "One undo step.").arg(who));
}

void ShowTreeView::liveShadowMark(const QString &key, double heightCm)
{
    for (const EffectBlock &block : std::as_const(m_effectBlocks))
        if (block.key == key)
        {
            int what = 0;
            for (int i = 0; i < block.rows.count(); ++i)
            {
                if (block.rows.at(i).id == ShadowCast::whatKey())
                    what = int(std::lround(block.rows.at(i).value));
                if (!block.widgets.at(i).mark.isNull())
                    showShadowMark(block.widgets.at(i).mark,
                                   EffectRows::shadowMark(m_doc, block.layer, block.span, block.cueId, what, heightCm),
                                   block.cueId);
            }
        }
}

void ShowTreeView::refreshShadowMarks()
{
    if (m_inspectorUpdating || m_holdEffectRows || m_pages->currentWidget() != m_layerPage)
        return;
    QList<quint32> shadows;
    for (const EffectBlock &block : std::as_const(m_effectBlocks))
        for (const EffectRowWidgets &w : block.widgets)
            if (!w.mark.isNull() && !shadows.contains(block.palette))
                shadows << block.palette;
    if (!shadows.isEmpty() && !refreshEffectRows(shadows))
        updateInspector();
}

bool ShowTreeView::movesInCue(quint32 cueId) const
{
    return ShowFeatures::isOn(ShowFeatures::Blocking)
           || m_st->cueBlocking(cueId) != MonitorProperties::defaultBlocking();
}

bool ShowTreeView::moveOntoMark(quint32 cueId, quint32 targetId, const QVector3D &mark)
{
    return movesInCue(cueId) ? m_st->moveTargetTo(cueId, targetId, mark) : m_st->moveTargetHome(targetId, mark);
}

void ShowTreeView::showRunsMenu(const QList<quint32> &palettes, QWidget *anchor)
{
    QMenu staging(this);
    QMenu *runs = EffectRunsMenu::add(&staging, m_doc, palettes, this);
    if (runs == nullptr)
        return;
    runs->exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
}

bool ShowTreeView::setEffectParam(quint32 cueId, quint32 layerId, const QString &effectKey, const QString &param,
                                  double value, const Target &target)
{
    const Target t = layerId == invalidId() ? target : Target();
    const QLCPalette *fx = EffectRows::playing(m_doc, cueId, layerId, t, effectKey);
    return EffectRows::setParam(m_doc, cueId, layerId, t, effectKey, param, value, false,
                                effectScope(fx == nullptr ? QLCPalette::invalidId() : fx->id()));
}

bool ShowTreeView::clearEffectParam(quint32 cueId, quint32 layerId, const QString &effectKey, const QString &param,
                                    const Target &target)
{
    const Target t = layerId == invalidId() ? target : Target();
    const QLCPalette *fx = EffectRows::playing(m_doc, cueId, layerId, t, effectKey);
    return EffectRows::setParam(m_doc, cueId, layerId, t, effectKey, param, 0.0, true,
                                effectScope(fx == nullptr ? QLCPalette::invalidId() : fx->id()));
}

void ShowTreeView::effectParamMenu(QMenu *menu, quint32 cueId, quint32 layerId, const Target &target,
                                   const QString &key, const EffectScript::ParamDef &def, double now)
{
    menu->setToolTipsVisible(true);
    auto set = [this, cueId, layerId, target, key, def](double v) {
        setEffectParam(cueId, layerId, key, def.name, v, target);
    };
    if (!def.enumValues.isEmpty())
    {
        for (int i = 0; i < def.enumValues.size(); ++i)
        {
            QAction *a = menu->addAction(def.enumValues.at(i), this, [set, i]() { set(i); });
            a->setCheckable(true);
            a->setChecked(int(std::lround(now)) == i);
        }
    }
    else
    {
        // A few steps across its range, as the line aim's Spread has.
        QList<double> steps;
        if (def.max > def.min)
            for (int i = 0; i <= 4; ++i)
                steps << def.min + (def.max - def.min) * i / 4.0;
        if (!steps.contains(double(def.defaultValue)))
            steps << def.defaultValue;
        std::sort(steps.begin(), steps.end());
        for (double v : steps)
        {
            QAction *a = menu->addAction(EffectRows::valueText(def, v), this, [set, v]() { set(v); });
            a->setCheckable(true);
            a->setChecked(std::fabs(v - now) < 1e-4);
        }
        menu->addAction(tr("%1…").arg(EffectRows::paramLabel(def)), this, [this, def, now, set]() {
            // A length in Settings ▸ Units; anything else as the script counts it.
            const bool isLength = def.unit == QLatin1String("cm");  // units-ok: the script parameter's unit key; the value is shown through MeasurementUnits
            const bool isSpeed = def.unit == QLatin1String("cm/s");  // units-ok: the script parameter's unit key; shown through MeasurementUnits
            QDoubleSpinBox *spin = isLength ? new LengthSpinBox(10.0)
                                 : isSpeed ? new SpeedSpinBox(0.01) : new QDoubleSpinBox;
            spin->setObjectName("stPickerEffectParam");
            spin->setDecimals(isLength || isSpeed ? 2 : def.max - def.min <= 2.0 ? 3 : 2);
            if (def.max > def.min)
                spin->setRange(def.min, def.max);
            else
                spin->setRange(-1.0e6, 1.0e6);
            if (!isSpeed)
                spin->setSingleStep(def.max > def.min ? (def.max - def.min) / 100.0 : 0.1);
            spin->setValue(now);
            spin->setToolTip(def.description);
            openDockedPicker(EffectRows::paramLabel(def), spin, spin, [spin, set]() { set(spin->value()); });
        });
    }
    menu->addSeparator();
    menu->addAction(tr("Back to Its Default"), this, [this, cueId, layerId, target, key, def]() {
        clearEffectParam(cueId, layerId, key, def.name, target);
    })->setToolTip(tr("The preset's or the script's own value"));
}

const QLCPalette *ShowTreeView::areaAimPalette(const Look &look) const
{
    if (look.none || look.palettes.isEmpty())
        return nullptr;
    const QLCPalette *p = m_doc->palette(look.palettes.first());
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (p == nullptr || p->type() != QLCPalette::Aim || mp == nullptr)
        return nullptr;
    return AreaCover::covers(mp->stageTarget(p->stageTargetId())) ? p : nullptr;
}

void ShowTreeView::clearAttributeRows()
{
    m_layerLacks.clear();
    // Later, not now: a row's own ⋯ may be what is being clicked (its
    // menu's action edits the tree, which rebuilds this page).
    while (QLayoutItem *item = m_rows->takeAt(0))
    {
        if (QWidget *w = item->widget())
        {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
    // A grid keeps its rows' stretch: last time's end row would open a gap
    // in the middle of a longer page.
    for (int r = 0; r < m_rows->rowCount(); ++r)
        m_rows->setRowStretch(r, 0);
    m_bands->clear();
    m_rowText.clear();
    m_effectBlocks.clear();
}

QWidget *ShowTreeView::sectionTitleCell(int &row, const QString &key, QLabel *label, int &section)
{
    using namespace AttributeSections;
    const Kind kind = kindOf(key);
    // Each effect is a section of its own; the rest, one per kind.
    const bool fresh = section < 0 || int(kind) != section || kind == Effect;
    section = int(kind);
    if (fresh && needsHeaderRow(key))
    {
        // Beam's rows are all its children: its title is a row of its own.
        const int band = m_bands->start(row, kind);
        QLabel *head = new QLabel(title(kind), m_rowsHost);
        m_rows->addWidget(titleCell(m_rowsHost, head, kind, band), row, 0, 1, 5);
        ++row;
        makeChild(label);
        return label;
    }
    if (fresh)
        return titleCell(m_rowsHost, label, kind, m_bands->start(row, kind));
    if (isChildKey(key))
        makeChild(label);
    return label;
}

QStringList ShowTreeView::attributeRows() const
{
    return m_rowText;
}

QString ShowTreeView::layerContentsText() const
{
    QTextDocument doc;
    doc.setHtml(m_layerContents->text());
    return doc.toPlainText();
}

QWidget *ShowTreeView::lineStrip() const
{
    return m_rowsHost == nullptr ? nullptr : m_rowsHost->findChild<QWidget *>("stLineStrip");
}

QWidget *ShowTreeView::linePlan() const
{
    // The newest: the page's old rows go later (deleteLater).
    const QList<QWidget *> all = m_rowsHost == nullptr ? QList<QWidget *>()
                                 : m_rowsHost->findChildren<QWidget *>("stLinePlan");
    return all.isEmpty() ? nullptr : all.last();
}

void ShowTreeView::openLinePlanWindow()
{
    if (m_planWindow == nullptr)
        m_planWindow = new LinePlanWindow(m_doc, this);
    m_planWindow->show();
    m_planWindow->raise();
    m_planWindow->activateWindow();
    // Fed by the inspector pass: the same path as every other change.
    if (!m_inspectorUpdating)
        updateInspector();
}

bool ShowTreeView::setLineParam(quint32 cueId, quint32 layerId, const QString &key, const QString &value,
                                const Target &target)
{
    Look l;
    l.key = key;
    if (!value.isEmpty())
    {
        l = ShowTreeController::lineParamLook(key, value);
        if (l.value.isEmpty())
            return false;
    }
    if (value.isEmpty() && layerId == invalidId() && !target.isEmpty())
        return false;                       // nothing to clear on a carried-in layer
    return applyLook(cueId, layerId, target, l);
}

/* A value as a menu item reads in Title Case, as every item does
   (CONTEXT_MENUS.md §3.2): "Each light" on the row is "Each Light" in its
   ⋯. What is in brackets is left as it is: "Each Group Flips (mirror)". */
static QString menuItemCase(const QString &text)
{
    static const QSet<QString> minor = {
        "a", "an", "the", "and", "or", "of", "to", "in", "on", "at", "by", "for",
        "from", "with", "as"
    };
    QStringList words = text.split(QLatin1Char(' '));
    int depth = 0;
    for (int i = 0; i < words.size(); ++i)
    {
        QString &w = words[i];
        const bool bracketed = depth > 0 || w.startsWith(QLatin1Char('('));
        depth += w.count(QLatin1Char('(')) - w.count(QLatin1Char(')'));
        if (bracketed || w.isEmpty() || !w.at(0).isLower() || (i > 0 && minor.contains(w)))
            continue;
        w[0] = w.at(0).toUpper();
    }
    return words.join(QLatin1Char(' '));
}

void ShowTreeView::addSaveAsFormation(QMenu *m, quint32 cueId, quint32 layerId, const Target &target)
{
    // Save as Formation…: what is set here, kept as a Formation palette this
    // layer (or the cue) then uses; one undo step.
    QAction *act = m->addAction(tr("Save as Formation…"));
    act->setObjectName(QStringLiteral("stSaveAsFormation"));
    const QList<Look> rows = (layerId == invalidId() && !target.isEmpty()) ? QList<Look>()
                                                                        : m_st->formationToSave(cueId, layerId);
    if (rows.isEmpty())
    {
        act->setEnabled(false);
        act->setToolTip(tr("Nothing to save: set a Spread, Grouping or Cross here first"));
        return;
    }
    act->setToolTip(tr("Keep this as a Formation palette (%1) and use it here instead of the rows")
                        .arg(ShowTreeController::formationNameFor(rows)));
    connect(act, &QAction::triggered, this, [this, cueId, layerId, rows]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save as Formation"),
                                                   tr("Name for the Formation palette"), QLineEdit::Normal,
                                                   ShowTreeController::formationNameFor(rows), &ok);
        if (!ok)
            return;
        QString why;
        if (m_st->saveAsFormation(cueId, layerId, name, &why) == QLCPalette::invalidId())
            QMessageBox::information(this, tr("Save as Formation"), why);
    });
}

/****************************************************************************
 * Copy Colour to Cues…: `copy Towers colour to 1.0.5 thru 1.0.8`, by mouse
 ****************************************************************************/

void ShowTreeView::addCopyLook(ContextMenu &menu, quint32 cueId, quint32 layerId, const Target &target,
                               const QString &key, const QString &source)
{
    const Cue *c = m_st->cue(cueId);
    if (c == nullptr || ShowTreeCommand::attributeWord(key).isEmpty())
        return;
    // Every selected layer of this cue that has it; the cue's own looks.
    QList<quint32> layers;
    bool set = false;
    if (layerId == invalidId())
        set = target.isEmpty() && c->look(key) != nullptr;
    else
        for (const QPair<quint32, quint32> &ref : isMulti(cueId, layerId)
                                                      ? m_multi : QList<QPair<quint32, quint32>>({ qMakePair(cueId, layerId) }))
            if (const Layer *l = ref.first == cueId ? c->layer(ref.second) : nullptr)
                if (l->look(key) != nullptr)
                {
                    layers << l->id;
                    set = true;
                }
    QAction *a = menu.add(ContextMenu::Edit, tr("Copy %1 to Cues…").arg(menuItemCase(keyLabel(key))), [this, cueId, layers, key]() {
        copyLookToCues(cueId, layers, key);
    }, QStringLiteral("stCopyLookTo"));
    if (a == nullptr)
        return;
    a->setProperty(ContextMenu::placeOwnProperty(), true);  // this row's, not the palette's menu
    a->setEnabled(set);
    a->setToolTip(set ? tr("Sets this %1 in other cues too. It asks before it replaces one.").arg(keyLabel(key))
                  : source.isEmpty() ? tr("It isn't set here, so there is nothing to copy")
                                     : tr("It is set in cue %1, not here. Copy it from there.").arg(source));
}

void ShowTreeView::copyLookToCues(quint32 cueId, const QList<quint32> &layerIds, const QString &key,
                                  const QString &cues, const QString &error)
{
    const Cue *c = m_st->cue(cueId);
    const CueList *list = m_st->listOfCue(cueId);
    if (c == nullptr || list == nullptr)
        return;
    QStringList on;
    for (quint32 id : layerIds)
        if (const Layer *l = c->layer(id))
            on << (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name);
    QWidget *box = new QWidget;
    QVBoxLayout *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    QLineEdit *line = new QLineEdit(cues, box);
    line->setObjectName("stPickerCues");
    line->setPlaceholderText(tr("Cue numbers, as 1.0.5 thru 1.0.8, 2.1"));
    line->setAccessibleName(tr("Cues to copy it to"));
    v->addWidget(line);
    QLabel *why = new QLabel(error, box);
    why->setObjectName("stPickerCuesWhy");
    why->setWordWrap(true);
    why->setVisible(!error.isEmpty());
    why->setStyleSheet(StateColours::textStyle(StateColours::Warn));
    v->addWidget(why);
    openDockedPicker(on.isEmpty() ? tr("Copy the cue look %1 to").arg(keyLabel(key))
                                  : tr("Copy %1 on %2 to").arg(keyLabel(key), on.join(QStringLiteral(", "))),
                     box, line, [this, cueId, layerIds, key, line]() {
        const QString to = line->text().trimmed();
        QString no;
        // It didn't do: the cues typed come back, with why.
        if (!copyLookTo(cueId, layerIds, key, to, &no) && !no.isEmpty())
            copyLookToCues(cueId, layerIds, key, to, no);
    });
}

bool ShowTreeView::copyLookTo(quint32 cueId, const QList<quint32> &layerIds, const QString &key, const QString &cues,
                              QString *why)
{
    QString no;
    if (why == nullptr)
        why = &no;
    why->clear();
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr)
        return false;
    // As typed with this cue, and these layers, selected.
    ShowTreeCommand::Context ctx = commandContext();
    m_st->cueList(list->id, &ctx.production);
    ctx.list = list->id;
    ctx.cue = cueId;
    ctx.section.clear();
    ctx.layer = layerIds.value(0, invalidId());
    ctx.layers.clear();
    ctx.cues.clear();
    QStringList words;
    for (quint32 id : layerIds)
    {
        ctx.layers << qMakePair(cueId, id);
        words << m_commander->layerWords(cueId, id);
    }
    if (words.contains(QString()))
        words = { };                    // no words name one of them: those selected
    const QString what = layerIds.isEmpty() ? QStringLiteral("cue look") : words.join(QStringLiteral(", "));
    const QString said = QStringList({ QStringLiteral("copy"), what, ShowTreeCommand::attributeWord(key),
                                       QStringLiteral("to"), cues.simplified() })
                             .join(QLatin1Char(' ')).simplified();
    static const QRegularExpression numbers(QStringLiteral("^(cue )?[\\dH][\\dH., ]*( thru [\\dH., ]+)*$"),
                                            QRegularExpression::CaseInsensitiveOption);
    if (!numbers.match(ShowTreeCommand::dashAsThru(cues.simplified())).hasMatch())
    {
        *why = tr("Type the cues by number: 1.0.5 thru 1.0.8, 2.1");
        return false;
    }
    if (!m_st->askToEdit())
    {
        *why = tr("Left as it was: nothing changed.");
        return false;
    }
    const QScopedValueRollback<bool> typing(m_inCommand, true);
    clearTyped();
    ShowTreeCommand::Result r = m_operations->runLine(said, ctx);
    if (!r.question.isEmpty())
    {
        // The line's own question, and what a y there does.
        m_commander->dropQuestion();
        showCommandAsking();
        if (!confirm(tr("Copy %1 to Cues").arg(menuItemCase(keyLabel(key))), r.question, QString(), tr("Replace")))
            return false;
        r = m_operations->runLine(said + QStringLiteral(" anyway"), ctx);
    }
    if (!r.ok)
    {
        *why = r.message;
        return false;
    }
    // The line for what the mouse did, as after any menu action (UX-92).
    if (isCommandLineVisible())
        showTyped(said, r.message);
    else
        m_hint->setText(r.message);
    return true;
}

/* What is set on a look row goes with a Delete that says what it takes and
   from where ("no delete effect", 2026-12-24): last in its menu, above the
   palette's own Delete Palette…, which takes it from the whole show. The same
   edit as Clear (inherit), for whoever looks for a delete. Greyed, with the
   reason, where nothing is set here: a value from another cue is not this
   row's to delete. */
void ShowTreeView::addDeleteLook(ContextMenu &menu, quint32 cueId, quint32 layerId, const QString &key,
                                 const QString &source)
{
    const QList<QPair<quint32, quint32>> refs = isMulti(cueId, layerId)
        ? m_multi : QList<QPair<quint32, quint32>>({ qMakePair(cueId, layerId) });
    bool set = false, off = false;
    for (const QPair<quint32, quint32> &ref : refs)
    {
        const Cue *c = m_st->cue(ref.first);
        const Layer *l = c == nullptr ? nullptr : c->layer(ref.second);
        const Look *look = l == nullptr ? nullptr : l->look(key);
        if (look != nullptr)
            (look->none ? off : set) = true;
    }
    const QString what = menuItemCase(keyLabel(key));
    QAction *a = menu.addRemoval(refs.count() > 1 ? tr("Delete %1 from %2 Layers").arg(what).arg(refs.count())
                                                  : tr("Delete %1 from This Layer").arg(what),
                                 [this, cueId, layerId, key]() { clearAttribute(cueId, layerId, key); },
                                 QStringLiteral("stDeleteLook"));
    if (a == nullptr)
        return;
    a->setEnabled(set);
    if (set)
        a->setToolTip(tr("Takes it out of this layer only. What an earlier cue set here plays again, if there is any."));
    else if (off)
        a->setToolTip(tr("It is off here, so there is nothing to delete. Clear (inherit) takes the off away."));
    else if (!source.isEmpty())
        a->setToolTip(tr("It is set in cue %1, not here. None (off here) stops it in this cue.").arg(source));
    else
        a->setToolTip(tr("Nothing is set here"));
}

void ShowTreeView::lineParamMenu(QMenu *menu, quint32 cueId, quint32 layerId, const Target &target,
                                 const QString &onlyKey)
{
    auto add = [&](QMenu *m, const QString &key, const QStringList &values) {
        for (const QString &v : values)
            m->addAction(menuItemCase(ShowTreeController::lineParamText(key, v)), this,
                         [this, cueId, layerId, key, v, target]() {
                setLineParam(cueId, layerId, key, v, target);
            });
        if (key == KeySpread)
            m->addAction(tr("Spread…"), this, [this, cueId, layerId, target]() {
                bool ok = false;
                // units-ok: a spread factor, not a length
                const double d = QInputDialog::getDouble(this, tr("Spread"),
                                                         tr("-5 crossed … 0 all on the centre … +5 end to end"),
                                                         5.0, -5.0, 5.0, 1, &ok, Qt::WindowFlags(), 0.1);
                if (ok)
                    setLineParam(cueId, layerId, KeySpread, QString::number(d), target);
            });
        m->addSeparator();
        m->addAction(tr("Clear (inherit)"), this, [this, cueId, layerId, key, target]() {
            setLineParam(cueId, layerId, key, QString(), target);
        });
    };
    auto saveAction = [&](QMenu *m) {
        m->addSeparator();
        addSaveAsFormation(m, cueId, layerId, target);
    };
    const QList<QPair<QString, QStringList>> all = {
        { KeySpread, { "5", "2.5", "0", "-2.5", "-5" } },
        { KeyGrouping, { "each", "pairs", "threes", "fours", "halves" } },
        { KeyCross, { "swap", "mirror" } } };
    /* Laid out by the canon (CONTEXT_MENUS.md): all of it is this row's
       own -- its values, Clear (inherit), Save as Formation… -- so it is
       filed on top, as a look row's Set to ▸ and Clear are. The cue's Line
       ⋯ is Formation ▸, Spread ▸, Grouping ▸, Cross ▸. (The Formation row
       itself is a look row: fillAttributeMenu(), with its palette's menu.) */
    auto finishCanon = [&]() {
        ContextMenu::fileAsPlace(menu);
        if (!onlyKey.isEmpty())
        {
            ContextMenu cm(menu);
            addCopyLook(cm, cueId, layerId, target, onlyKey);
            addDeleteLook(cm, cueId, layerId, onlyKey);
            cm.finish();
        }
        menu->setToolTipsVisible(true);
    };
    // A Formation palette (Q197): all three at once, shared. On the
    // Formation row they are its Set to ▸, as a look row's palettes are; in
    // the cue's Line ⋯ they are its Formation ▸.
    if (onlyKey.isEmpty() || onlyKey == KeyFormation)
    {
        QMenu *fm = onlyKey.isEmpty() ? menu->addMenu(keyLabel(KeyFormation)) : menu;
        QMenu *pick = fm;
        if (onlyKey.isEmpty())
            fm->setObjectName(QStringLiteral("stFormationMenu"));
        else
        {
            pick = fm->addMenu(tr("Set to"));
            pick->setObjectName(QStringLiteral("stFormationSetTo"));
        }
        QList<QLCPalette *> forms;
        for (QLCPalette *p : m_doc->palettes())
            if (p->type() == QLCPalette::Formation)
                forms << p;
        std::sort(forms.begin(), forms.end(), [](const QLCPalette *a, const QLCPalette *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        for (const QLCPalette *p : forms)
        {
            const quint32 pid = p->id();
            pick->addAction(tr("%1 (%2)").arg(p->name(), ShowTreeController::formationSummary(p)), this,
                            [this, cueId, layerId, target, pid]() {
                                applyLook(cueId, layerId, target, m_st->lookForPalette(pid));
                            });
        }
        if (forms.isEmpty())
            pick->addAction(tr("No Formation palettes yet: set a Spread, Grouping or Cross, then Save as Formation…"))->setEnabled(false);
        fm->addSeparator();
        fm->addAction(tr("Clear (inherit)"), this, [this, cueId, layerId, target]() {
            if (layerId == invalidId() && !target.isEmpty())
                return;
            Look l;
            l.key = KeyFormation;
            applyLook(cueId, layerId, target, l);
        });
        saveAction(fm);
        if (onlyKey == KeyFormation)
        {
            finishCanon();
            return;
        }
    }
    for (const auto &k : all)
    {
        if (!onlyKey.isEmpty() && k.first != onlyKey)
            continue;
        add(onlyKey.isEmpty() ? menu->addMenu(keyLabel(k.first)) : menu, k.first, k.second);
    }
    if (!onlyKey.isEmpty())
        saveAction(menu);
    finishCanon();
}

QString ShowTreeView::updateSourceLabel(quint32 cueId, const Target &target, const QString &key) const
{
    quint32 src = invalidId();
    if (!m_st->valueSource(cueId, target, key, &src))
        return QString();
    const CueList *list = m_st->listOfCue(src);
    return list == nullptr ? QString() : m_st->cueLabel(*list, list->indexOf(src));
}

/* A picker's live preview (Level…, Colour…): each change is made on the
   tree at once so the stage shows it, as one undo step (the one before it is
   taken back first); Cancel takes it back for good. If anything else edits
   the tree meanwhile, the preview lets go and what is there stays. */
class PickerPreview
{
public:
    explicit PickerPreview(const ShowTreeByHand &st) : m_st(st), m_base(st->undoDepth()), m_top(m_base) {}

    /** Show a value: @a unchanged is the value the picker opened at (no
     *  step); else @a make edits the tree. */
    void show(bool unchanged, const std::function<void()> &make)
    {
        if (m_dead || !ours())
            return;
        if (m_top > m_base)
            m_st->undoTo(m_base);
        if (!unchanged)
        {
            make();
            m_st->squashSince(m_base, QObject::tr("Pick a value"));
        }
        m_top = m_st->undoDepth();
    }
    void revert()
    {
        if (!m_dead && ours() && m_top > m_base)
            m_st->undoTo(m_base);
        m_top = m_base;
        m_dead = true;
    }

private:
    bool ours()
    {
        if (m_st->undoDepth() != m_top)
            m_dead = true;
        return !m_dead;
    }
    ShowTreeByHand m_st;
    int m_base;
    int m_top;
    bool m_dead = false;
};

/* An effect's own fade time as its menu reads it: "1.5s". */
static QString fadeLabel(int ms)
{
    return QStringLiteral("%1s").arg(QString::number(qMax(0, ms) / 1000.0, 'g', 5));
}

void ShowTreeView::attributeMenu(quint32 cueId, quint32 layerId, const Target &target,
                                 const Target &rowTarget, const QString &key, const QPoint &globalPos)
{
    QMenu menu(this);
    fillAttributeMenu(&menu, cueId, layerId, target, rowTarget, key);
    menu.exec(globalPos);
}

void ShowTreeView::fillAttributeMenu(QMenu *out, quint32 cueId, quint32 layerId, const Target &target,
                                     const Target &rowTarget, const QString &key)
{
    QMenu &menu = *out;
    // A value set in an earlier cue (tracked, included, the base): D22 --
    // set it here, or update it where it was set so the change tracks on.
    const QString source = (key == QLatin1String("Effect.") || rowTarget.isEmpty())
                           ? QString() : updateSourceLabel(cueId, rowTarget, key);
    // Set to: the palettes of this kind, recent ones first.
    QMenu *set = menu.addMenu(source.isEmpty() ? tr("Set to") : tr("Set in This Cue"));
    QList<QLCPalette *> pals;
    for (QLCPalette *p : m_doc->palettes())
    {
        if (m_st->isInlinePalette(p->id()))
            continue;
        const QString pk = m_st->keyForPalette(p->id());
        if (key == QLatin1String("Effect.") ? isEffectKey(pk) : pk == key)
            pals << p;
    }
    std::sort(pals.begin(), pals.end(), [this](const QLCPalette *a, const QLCPalette *b) {
        const int ra = m_recent.indexOf(qMakePair(int(LibPalette), a->id()));
        const int rb = m_recent.indexOf(qMakePair(int(LibPalette), b->id()));
        if ((ra < 0) != (rb < 0))
            return ra >= 0;
        if (ra != rb)
            return ra < rb;
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (QLCPalette *p : pals)
    {
        const quint32 pid = p->id();
        set->addAction(p->name(), this, [this, cueId, layerId, target, pid]() {
            dropPalettes(cueId, layerId, { pid }, target);
        });
    }
    set->setEnabled(!pals.isEmpty());
    if (!source.isEmpty())
    {
        QMenu *upd = menu.addMenu(tr("Update Cue %1").arg(source));
        upd->setObjectName("stUpdateSource");
        upd->setToolTipsVisible(true);
        for (QLCPalette *p : pals)
        {
            const quint32 pid = p->id();
            upd->addAction(p->name(), this, [this, cueId, rowTarget, pid]() {
                noteRecent(LibPalette, pid);
                m_st->updateSource(cueId, rowTarget, m_st->lookForPalette(pid));
            });
        }
        upd->addSeparator();
        upd->addAction(tr("None (off from there on)"), this, [this, cueId, rowTarget, key]() {
            Look l;
            l.key = key;
            l.none = true;
            m_st->updateSource(cueId, rowTarget, l);
        });
        upd->setEnabled(true);
    }

    if (isEffectKey(key) && !rowTarget.isEmpty())
    {
        // In detail, on just this layer's heads (W4).
        // On the Effect row: a new one, beside the effects there (a movement
        // and an intensity effect together); on an effect's row: that one.
        menu.addAction(key == QLatin1String("Effect.") ? tr("Design a New Effect…") : tr("Design Effect…"),
                       this, [this, cueId, layerId, rowTarget, key]() {
            // Board Q263: in the docked Workbench's pane, on this layer's
            // fixtures -- no modal window.
            designEffectOnLayer(cueId, layerId, rowTarget, key);
        })->setObjectName("stDesignEffect");
        // How that effect runs (Runs ▸) is the effect palette's own, below.
    }
    if (key == KeyDimmer)
    {
        menu.addAction(tr("Level…"), this, [this, cueId, layerId, target, rowTarget]() {
            // Opens at the level the layer plays now (not 100%), and shows
            // each change on stage at once; Cancel puts it back.
            int start = 100;
            QVariantList have;
            // None yet: Apply sets what the picker shows, moved or not.
            const bool set = currentValues(cueId, rowTarget, KeyDimmer, &have) && !have.isEmpty();
            if (set)
                start = qBound(0, qRound(have.first().toInt() * 100.0 / 255.0), 100);
            QWidget *box = new QWidget;
            QHBoxLayout *h = new QHBoxLayout(box);
            h->setContentsMargins(0, 0, 0, 0);
            QSlider *slider = new QSlider(Qt::Horizontal, box);
            slider->setObjectName("stPickerLevelSlider");
            slider->setRange(0, 100);
            QSpinBox *spin = new QSpinBox(box);
            spin->setObjectName("stPickerLevel");
            spin->setRange(0, 100);
            spin->setSuffix(QStringLiteral("%"));
            connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
            connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), slider, &QSlider::setValue);
            spin->setValue(start);
            h->addWidget(slider, 1);
            h->addWidget(spin);
            std::shared_ptr<PickerPreview> pv = std::make_shared<PickerPreview>(m_st);
            auto show = [this, cueId, layerId, target, spin, start, set, pv]() {
                const int pc = spin->value();
                pv->show(set && pc == start, [&]() {
                    const quint32 pid = valuePalette(cueId, layerId, target, QLCPalette::Dimmer,
                                                     { qBound(0, qRound(pc * 255.0 / 100.0), 255) },
                                                     tr("%1%").arg(pc));
                    if (pid != QLCPalette::invalidId())
                        applyLook(cueId, layerId, target, m_st->lookForPalette(pid));
                });
            };
            connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), box, [show](int) { show(); });
            openDockedPicker(tr("Dimmer level"), box, spin, show, [pv]() { pv->revert(); });
        });
    }
    else if (key == KeyColour)
    {
        menu.addAction(tr("Colour…"), this, [this, cueId, layerId, target, rowTarget]() {
            // Opens at the colour the layer plays now (not white), with the
            // stage swatches; each change shows on stage, Cancel reverts.
            QColor start(Qt::white);
            bool set = false;           // none yet: Apply sets the one shown
            QVariantList have;
            if (currentValues(cueId, rowTarget, KeyColour, &have) && !have.isEmpty())
            {
                QColor rgb, wauv;
                if (QLCPalette::stringToColor(have.first().toString(), rgb, wauv) && rgb.isValid())
                {
                    start = rgb;
                    set = true;
                }
            }
            QColorDialog *picker = new QColorDialog(start);
            picker->setObjectName("stPickerColour");
            picker->setWindowFlags(Qt::Widget);
            picker->setOptions(QColorDialog::NoButtons | QColorDialog::DontUseNativeDialog);
            StageColourPicker::install(picker);
            std::shared_ptr<PickerPreview> pv = std::make_shared<PickerPreview>(m_st);
            auto show = [this, cueId, layerId, target, picker, start, set, pv]() {
                const QColor c = picker->currentColor();
                if (!c.isValid())
                    return;
                pv->show(set && c.rgb() == start.rgb(), [&]() {
                    // A swatch that needs the extra emitters (Blacklight:
                    // UV) carries them.
                    const QColor emitters = StageColourPicker::emittersFor(c);
                    const quint32 pid = valuePalette(cueId, layerId, target, QLCPalette::Color,
                                                     { QLCPalette::colorToString(c, emitters.isValid()
                                                                                    ? emitters : QColor(Qt::black)) },
                                                     tr("%1-ish").arg(PaletteNaming::colourName(c, emitters)));
                    if (pid != QLCPalette::invalidId())
                        applyLook(cueId, layerId, target, m_st->lookForPalette(pid));
                });
            };
            connect(picker, &QColorDialog::currentColorChanged, picker, [show](const QColor &) { show(); });
            openDockedPicker(tr("Colour"), picker, picker, show, [pv]() { pv->revert(); });
        });
    }
    if (isEffectKey(key) && key != QLatin1String("Effect."))
    {
        // The effect's own Colour/Dimmer (inside that effect only, §2).
        QMenu *own = menu.addMenu(tr("Its Own Colour / Dimmer"));
        QList<QLCPalette *> owners;
        for (QLCPalette *p : m_doc->palettes())
            if ((p->type() == QLCPalette::Color || p->type() == QLCPalette::Dimmer)
                && !m_st->isInlinePalette(p->id()))
                owners << p;
        std::sort(owners.begin(), owners.end(), [](const QLCPalette *a, const QLCPalette *b) {
            if (a->type() != b->type())
                return a->type() == QLCPalette::Color;
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        for (QLCPalette *p : owners)
        {
            const quint32 pid = p->id();
            own->addAction(p->name(), this, [this, cueId, layerId, key, pid, target]() {
                setEffectOwn(cueId, layerId, key, { pid }, target);
            });
        }
        own->addSeparator();
        own->addAction(tr("None of Its Own"), this, [this, cueId, layerId, key, target]() {
            setEffectOwn(cueId, layerId, key, {}, target);
        });
    }
    // How it comes in and goes, where not simply with the cue.
    addLookTiming(&menu, cueId, layerId, key, target);
    if (key != QLatin1String("Effect."))
    {
        menu.addSeparator();
        menu.addAction(tr("None (off here)"), this, [this, cueId, layerId, key, target]() {
            Look l;
            l.key = key;
            l.none = true;
            applyLook(cueId, layerId, target, l);
        });
        // Clearing only means something where it is set.
        if (layerId != invalidId() || target.isEmpty())
            menu.addAction(tr("Clear (inherit)"), this, [this, cueId, layerId, key]() {
                clearAttribute(cueId, layerId, key);
            });
    }
    // The Formation row is a line row too: Save as Formation… is on it, as
    // on the Spread, Grouping and Cross rows' ⋯ (lineParamMenu()).
    if (key == KeyFormation)
        addSaveAsFormation(&menu, cueId, layerId, target);
    // This place's own on top; then the menu of the palette set here, as in
    // Build, the Library and the Workbench (ContextMenus::palette).
    ContextMenu::fileAsPlace(&menu);
    ContextMenu cm(&menu);
    if (key != QLatin1String("Effect."))
    {
        addCopyLook(cm, cueId, layerId, target, key, source);
        addDeleteLook(cm, cueId, layerId, key, source);
    }
    if (!rowTarget.isEmpty() && key != QLatin1String("Effect."))
        if (const CueList *list = m_st->listOfCue(cueId))
        {
            const QList<ResolvedCue> r = m_st->resolved(*list);
            const int at = list->indexOf(cueId);
            const ResolvedLayer *rl = at >= 0 && at < r.size() ? r.at(at).layer(rowTarget) : nullptr;
            if (rl != nullptr && rl->values.contains(key))
                ContextMenus::palette(cm, m_doc, rl->values.value(key).look.palettes, paletteMenuPlace());
        }
    cm.finish();
    menu.setToolTipsVisible(true);
}

bool ShowTreeView::isMulti(quint32 cueId, quint32 layerId) const
{
    return !m_applyingMulti && m_multi.count() > 1 && m_multi.contains(qMakePair(cueId, layerId));
}

bool ShowTreeView::forEachEdited(quint32 cueId, quint32 layerId, const QString &label,
                                 const std::function<bool(quint32, quint32)> &one)
{
    if (!isMulti(cueId, layerId))
        return one(cueId, layerId);
    // Every selected layer, one undo step.
    const QList<QPair<quint32, quint32>> all = m_multi;
    m_st->beginBatch(label);
    m_applyingMulti = true;
    bool any = false;
    for (const QPair<quint32, quint32> &ref : all)
        any |= one(ref.first, ref.second);
    m_applyingMulti = false;
    m_st->endBatch(any);
    return any;
}

bool ShowTreeView::applyLook(quint32 cueId, quint32 layerId, const Target &target, const Look &look)
{
    if (isMulti(cueId, layerId))
        return forEachEdited(cueId, layerId, tr("Set %1 on %2 layers").arg(keyLabel(look.key)).arg(m_multi.count()),
                             [this, &look](quint32 c, quint32 l) { return m_st->setLayerLook(c, l, look); });
    if (layerId != invalidId())
        return m_st->setLayerLook(cueId, layerId, look);
    if (!target.isEmpty())
        return m_st->setTargetLook(cueId, target, look);
    return m_st->setCueLook(cueId, look);
}

QList<quint32> ShowTreeView::recentPalettes() const
{
    QList<quint32> out;
    for (const QPair<int, quint32> &r : m_recent)
        if (r.first == LibPalette)
            out << r.second;
    return out;
}

bool ShowTreeView::currentValues(quint32 cueId, const Target &rowTarget, const QString &key, QVariantList *out) const
{
    // What the layer plays now (tracked, included or set here): the first
    // palette's values, so a picker opens where the value is.
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || rowTarget.isEmpty())
        return false;
    const QList<ResolvedCue> r = m_st->resolved(*list);
    const int at = list->indexOf(cueId);
    const ResolvedLayer *rl = at >= 0 && at < r.size() ? r.at(at).layer(rowTarget) : nullptr;
    if (rl == nullptr || !rl->values.contains(key))
        return false;
    for (quint32 pid : rl->values.value(key).look.palettes)
        if (const QLCPalette *p = m_doc->palette(pid))
            if (!p->values().isEmpty())
            {
                *out = p->values();
                return true;
            }
    return false;
}

quint32 ShowTreeView::valuePalette(quint32 cueId, quint32 layerId, const Target &target,
                                   QLCPalette::PaletteType type, const QVariantList &values, const QString &value)
{
    // A palette already playing exactly that is reused (In this cue list,
    // Recent, then any), so adjusting it adjusts every cue; else a one-off.
    const CueList *list = m_st->listOfCue(cueId);
    const quint32 have = m_st->findPalette(type, values, list == nullptr ? invalidId() : list->id,
                                           recentPalettes());
    if (have != QLCPalette::invalidId())
    {
        noteRecent(LibPalette, have);
        return have;
    }
    return inlinePalette(cueId, layerId, target, type, values, value);
}

quint32 ShowTreeView::inlinePalette(quint32 cueId, quint32 layerId, const Target &target,
                                    QLCPalette::PaletteType type, const QVariantList &values,
                                    const QString &value)
{
    // Named for where it was made: "30% · 1.0.1 Towers" (D21).
    if (m_st->cue(cueId) == nullptr)
        return QLCPalette::invalidId();
    const quint32 pid = m_st->createInlinePalette(type, values, m_st->oneOffName(value, cueId, layerId, target));
    if (pid != QLCPalette::invalidId())
        noteRecent(LibPalette, pid);
    return pid;
}

void ShowTreeView::slotCueEdited()
{
    // The cue the page was showing -- focus leaving a field can come after
    // the tree has moved on to another cue.
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    const Cue *c = m_st->cue(m_pageCue);
    if (c == nullptr)
        return;
    Cue cue = *c;
    cue.number = m_st->ownNumber(cue.id, m_cueNumber->text());
    cue.name = m_cueName->text();
    cue.note = m_cueNote->text();
    cue.mode = CueMode(m_cueMode->currentData().toInt());
    cue.fadeIn = uint(qRound(m_cueFadeIn->value() * 1000));
    cue.fadeOut = uint(qRound(m_cueFadeOut->value() * 1000));
    cue.hold = holdOnPage(*c);
    if (cue.number == c->number && cue.name == c->name && cue.note == c->note && cue.mode == c->mode
        && cue.fadeIn == c->fadeIn && cue.fadeOut == c->fadeOut && cue.hold == c->hold)
        return;
    // A new number moves the cue to its place in the list; one taken is
    // refused, and the field shows the number it has.
    const quint32 id = m_pageCue;
    const bool renumber = cue.number != c->number;
    QString why;
    if (!m_st->setCue(cue, &why))
    {
        if (!why.isEmpty())
        {
            QSignalBlocker block(m_cueNumber);
            m_cueNumber->setText(c->number);
            QMessageBox::information(this, tr("Cue number"), why);
        }
        return;
    }
    if (renumber)
        selectNode(id);
}

void ShowTreeView::slotListModeChanged(int index)
{
    if (m_inspectorUpdating || currentKind() != ListNode)
        return;
    m_st->setListMode(currentId(), index == 1 ? ListMode::Tracking : ListMode::NonTracking);
}

void ShowTreeView::slotLayerReleaseToggled(bool on)
{
    if (m_inspectorUpdating)
        return;
    if (m_multi.count() > 1)
        return;             // several layers: on click (below), all at once
    const quint32 cueId = currentCueId();
    if (currentKind() == LayerNode)
    {
        m_st->setLayerRelease(cueId, currentId(), on);
        return;
    }
    if (currentKind() != TrackedLayerNode || m_layerReleaseTarget.isEmpty())
        return;
    setLayerReleaseIn(cueId, invalidId(), m_layerReleaseTarget, on);
}

void ShowTreeView::slotListBaseChanged(int index)
{
    if (m_inspectorUpdating || currentKind() != ListNode)
        return;
    m_st->setBaseCue(currentId(), m_listBase->itemData(index).toUInt());
}

void ShowTreeView::slotCueBaseToggled(bool on)
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    const CueList *list = m_st->listOfCue(m_pageCue);
    if (list != nullptr)
        m_st->setBaseCue(list->id, on ? m_pageCue : invalidId());
}

void ShowTreeView::slotCueMixToggled(bool on)
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    m_st->setCueMixOverlap(m_pageCue, on);
}

/* A small square of @a colour for the colour menus and buttons. */
static QIcon colourSwatch(const QColor &colour)
{
    QPixmap pm(14, 14);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(0, 0, 0, 110));
    p.setBrush(colour);
    p.drawRoundedRect(QRectF(0.5, 0.5, 13, 13), 2.5, 2.5);
    return QIcon(pm);
}

QColor ShowTreeView::treeTextColour(const QString &hex) const
{
    if (hex.isEmpty())
        return QColor();
    // On the rows and the alternate rows alike.
    const QPalette pal = m_tree->palette();
    return readableOn(readableOn(QColor(hex), pal.color(QPalette::Base)), pal.color(QPalette::AlternateBase));
}

void ShowTreeView::colourMenu(QMenu *menu, const QList<quint32> &cueIds, quint32 listId)
{
    const bool forList = listId != invalidId();
    if (!forList && cueIds.isEmpty())
        return;
    // What they have now: one colour, or (mixed) none ticked.
    QString current;
    bool same = true;
    if (forList)
        current = m_st->listColour(listId);
    for (int i = 0; !forList && i < cueIds.count(); ++i)
    {
        const Cue *c = m_st->cue(cueIds.at(i));
        const QString have = c == nullptr ? QString() : c->colour;
        if (i == 0)
            current = have;
        else if (have != current)
            same = false;
    }
    auto apply = [this, cueIds, listId, forList](const QString &hex) {
        if (forList ? m_st->setListColour(listId, hex) : m_st->setCuesColour(cueIds, hex))
            m_hint->setText(hex.isEmpty() ? (forList ? tr("Text colour: none (the theme's)")
                                                     : tr("Text colour: none (the list's)"))
                                          : tr("Text colour: %1").arg(textColourName(hex)));
    };
    bool known = current.isEmpty();
    for (const TextColour &tc : textColours())
    {
        QAction *a = menu->addAction(colourSwatch(QColor(tc.hex)), tc.name);
        a->setObjectName(QStringLiteral("stColour%1").arg(tc.name));
        a->setCheckable(true);
        a->setChecked(same && current == tc.hex);
        known = known || current == tc.hex;
        const QString hex = tc.hex;
        connect(a, &QAction::triggered, this, [apply, hex]() { apply(hex); });
    }
    menu->addSeparator();
    QAction *custom = menu->addAction(same && !known ? colourSwatch(QColor(current)) : QIcon(), tr("Custom…"));
    custom->setObjectName("stColourCustom");
    custom->setCheckable(true);
    custom->setChecked(same && !known);
    connect(custom, &QAction::triggered, this, [this, apply, current]() {
        const QColor c = QColorDialog::getColor(current.isEmpty() ? QColor(Qt::white) : QColor(current), this,
                                                tr("Text colour"));
        if (c.isValid())
            apply(c.name());
    });
    QString noneText = tr("None");
    if (!forList)
    {
        const CueList *l = m_st->listOfCue(cueIds.first());
        const QString inherited = l == nullptr ? QString() : m_st->listColour(l->id);
        noneText = inherited.isEmpty() ? tr("None") : tr("None (the list's: %1)").arg(textColourName(inherited));
    }
    QAction *none = menu->addAction(noneText);
    none->setObjectName("stColourNone");
    none->setCheckable(true);
    none->setChecked(same && current.isEmpty());
    connect(none, &QAction::triggered, this, [apply]() { apply(QString()); });
}

void ShowTreeView::showColourButton(QToolButton *button, const QString &own, const QString &inherited)
{
    if (button == nullptr)
        return;
    if (!own.isEmpty())
    {
        button->setIcon(colourSwatch(QColor(own)));
        button->setText(textColourName(own));
    }
    else if (!inherited.isEmpty())
    {
        button->setIcon(colourSwatch(QColor(inherited)));
        button->setText(tr("None (the list's: %1)").arg(textColourName(inherited)));
    }
    else
    {
        button->setIcon(QIcon());
        button->setText(tr("None"));
    }
}

void ShowTreeView::slotCueSkipToggled(bool on)
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    setCuesSkipped({ m_pageCue }, on);
}

void ShowTreeView::fillCueFocusMenu(QMenu *m)
{
    m->clear();
    const quint32 cueId = m_pageCue;
    const ShowTree::Cue *cue = cueId != invalidId() ? m_st->cue(cueId) : nullptr;
    const ShowTree::CueList *list = cue != nullptr ? m_st->listOfCue(cueId) : nullptr;
    QAction *self = m->addAction(tr("Focus This Cue…"), this, [this, cueId]() {
        if (cueId != invalidId())
            RefinePanel::open(m_doc, window(), cueId);
    });
    self->setObjectName("stCueFocusThis");
    FocusMenu::setAvailable(self, cue == nullptr ? tr("Choose a cue first.") : FocusMenu::focusCueBlocked(m_doc),
                            FocusMenu::focusCueTip(m_doc));
    ShowLevel::instance()->bind(self, QStringLiteral("showtree.focuscue"));
    // Focus calls off for the show (Q293): no venue focus here.
    if (!ShowFeatures::isOn(ShowFeatures::FocusCalls))
        return;
    // A look list's looks are fired from the VC, never GO'd onto: no venue focus cue.
    if (list != nullptr && !list->looks)
    {
        QAction *make = m->addAction(tr("Make This a Venue Focus Cue"));
        make->setObjectName("stCueFocusVenueCue");
        make->setCheckable(true);
        make->setChecked(cue->focusCall);
        FocusMenu::setAvailable(make, cue->focusCall ? QString() : FocusMenu::venueFocusCueBlocked(m_doc),
                                venueFocusCueTip());
        ShowLevel::instance()->bind(make, QStringLiteral("showtree.focuscue"));
        connect(make, &QAction::toggled, this, [this, cueId](bool on) {
            m_st->setCuesFocusCall({ cueId }, on);
        });
    }
    m->addSeparator();
    QAction *venue = m->addAction(tr("Venue Focus…"), this, [this]() {
        FocusCallsDialog::startVenueFocus(m_doc, window());
    });
    venue->setObjectName("stCueVenueFocus");
    FocusMenu::setAvailable(venue, FocusMenu::venueFocusBlocked(m_doc),
                            tr("Run the show's focus calls now, for the venue applied"));
}

void ShowTreeView::refreshFocusCallState()
{
    if (m_cueFocusState == nullptr)
        return;
    FocusCallCue *fcc = m_doc->programmer()->focusCallCue();
    const bool mine = fcc != nullptr && m_pageCue != invalidId() && fcc->cueId() == m_pageCue;
    const Cue *cue = m_pageCue != invalidId() ? m_st->cue(m_pageCue) : nullptr;
    const bool venueCue = cue != nullptr && cue->focusCall;
    QString full;
    const QString nothing = fcc != nullptr && (venueCue || mine) ? fcc->nothingToFocus(&full) : QString();
    m_cueFocusState->setToolTip(full);
    if (mine && fcc->state() == FocusCallCue::Armed && !nothing.isEmpty())
        m_cueFocusState->setText(tr("Venue focus: %1. GO for the next cue").arg(nothing));
    else if (mine && fcc->state() == FocusCallCue::Armed && !fcc->refusal().isEmpty())
        m_cueFocusState->setText(tr("Venue focus didn't begin: %1").arg(m_doc->programmer()->padText(fcc->refusal())));
    else if (mine && fcc->state() == FocusCallCue::Armed)
        m_cueFocusState->setText(tr("Venue focus: waiting for the controller (Start, or \u2318\u21a9)"));
    else if (mine && fcc->state() == FocusCallCue::NamingVenue)
        m_cueFocusState->setText(tr("Venue focus: name the venue on the laptop"));
    else if (mine && fcc->state() == FocusCallCue::Running)
        m_cueFocusState->setText(m_doc->programmer()->padText(tr("Venue focus running: {Menu} ends it and goes on")));
    const bool on = mine && fcc->state() != FocusCallCue::Idle;
    if (!on && venueCue)
        m_cueFocusState->setText(nothing.isEmpty()
            ? tr("A venue focus cue: GO on it begins the show's focus calls (Focus ▾ changes it).")
            : tr("A venue focus cue with nothing to begin: %1 (Focus ▾ changes it).").arg(nothing));
    const QString sheet = on ? QStringLiteral("color: #d08a1c; font-weight: bold;") : QString();
    if (m_cueFocusState->styleSheet() != sheet)
        m_cueFocusState->setStyleSheet(sheet);
    setCueRow(m_cueFocusState, on || venueCue);
}

void ShowTreeView::slotCueNoMibToggled(bool on)
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    m_st->setCuesNoMoveInBlack({ m_pageCue }, on);
}

int ShowTreeView::tcFps() const
{
    const TimecodeSource *src = m_doc->timecodeSource();
    return src != nullptr ? src->fps() : 30;
}

void ShowTreeView::slotCueTimecodeEdited()
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    const QString text = m_cueTc->text().trimmed();
    qint32 ms = -1;
    if (!text.isEmpty() && !TimecodeCues::parse(text, tcFps(), &ms))
    {
        m_cueTc->setStyleSheet(QStringLiteral("QLineEdit { border: 1px solid #c62828; }"));
        m_cueTc->setToolTip(tr("Not a timecode: write hh:mm:ss:ff, for example 00:01:23:10."));
        return;
    }
    m_cueTc->setStyleSheet(QString());
    m_st->setCueTimecode(m_pageCue, ms);
    const Cue *c = m_st->cue(m_pageCue);
    m_cueTc->setText(c == nullptr || c->timecode < 0 ? QString() : TimecodeCues::format(c->timecode, tcFps()));
}

void ShowTreeView::slotCueCalledAtEdited()
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    const QString text = m_cueCalledAt->text().trimmed();
    qint32 ms = -1;
    if (!text.isEmpty() && !Rehearsal::parseTime(text, &ms))
    {
        m_cueCalledAt->setStyleSheet(QStringLiteral("QLineEdit { %1 }").arg(StateColours::outlineStyle(StateColours::Risk, 1)));
        m_cueCalledAt->setToolTip(tr("Not a time: write m:ss.s, for example 1:02.5, or seconds."));
        return;
    }
    m_cueCalledAt->setStyleSheet(QString());
    m_st->setCueCalledAt(m_pageCue, ms);
    const Cue *c = m_st->cue(m_pageCue);
    m_cueCalledAt->setText(c == nullptr || c->calledAt < 0 ? QString() : CueListClip::formatTime(c->calledAt));
}

void ShowTreeView::slotCueTimecodeLearn()
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    // The timecode coming in, or the Show timeline's playhead (its list's).
    const CueList *of = m_st->listOfCue(m_pageCue);
    qint32 now = -1;
    if (of == nullptr || !learnPosition(of->id, &now))
        return;
    m_cueTc->setStyleSheet(QString());
    m_st->setCueTimecode(m_pageCue, now);
    const Cue *c = m_st->cue(m_pageCue);
    m_cueTc->setText(c == nullptr || c->timecode < 0 ? QString() : TimecodeCues::format(c->timecode, tcFps()));
}

void ShowTreeView::slotListFollowTimecodeToggled(bool on)
{
    if (m_inspectorUpdating || currentKind() != ListNode)
        return;
    m_st->setListFollowTimecode(currentId(), on);
}

void ShowTreeView::slotListMibChanged(int index)
{
    if (m_inspectorUpdating || currentKind() != ListNode || index < 0)
        return;
    m_st->setListMoveInBlack(currentId(), MoveInBlack(m_listMib->itemData(index).toInt()));
}

QString ShowTreeView::showMibLabel() const
{
    return m_st->showMoveInBlack() ? tr("Use show's (On)") : tr("Use show's (Off)");
}

void ShowTreeView::listMibMenu(QMenu *menu, quint32 listId)
{
    const MoveInBlack now = m_st->listMoveInBlack(listId);
    const QList<QPair<MoveInBlack, QString>> items = {
        { MoveInBlack::Show, showMibLabel() }, { MoveInBlack::On, tr("On") }, { MoveInBlack::Off, tr("Off") } };
    QActionGroup *group = new QActionGroup(menu);
    for (const auto &it : items)
    {
        const MoveInBlack m = it.first;
        QAction *a = menu->addAction(it.second, this, [this, listId, m]() { m_st->setListMoveInBlack(listId, m); });
        a->setCheckable(true);
        a->setChecked(now == m);
        a->setActionGroup(group);
        a->setObjectName(m == MoveInBlack::On ? "stListMibOn" : m == MoveInBlack::Off ? "stListMibOff"
                                                                                    : "stListMibShow");
    }
}

QList<quint32> ShowTreeView::selectedCues() const
{
    QList<quint32> out;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == CueNode)
        {
            const quint32 id = (*it)->data(0, IdRole).toUInt();
            const CueList *l = m_st->listOfCue(id);
            if (l != nullptr && !l->looks)
                out << id;
        }
    return out;
}

bool ShowTreeView::setCuesSkipped(const QList<quint32> &cueIds, bool skip)
{
    if (cueIds.isEmpty() || !m_st->setCuesSkipped(cueIds, skip))
        return false;
    m_hint->setText(skip ? tr("Skipped %1: GO passes over it (⌘/ or right-click ▸ Unskip puts it back; a jump "
                              "still plays it)")
                           .arg(cueIds.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(cueIds.count()))
                         : tr("Unskipped %1: GO plays it again")
                           .arg(cueIds.count() == 1 ? tr("1 cue") : tr("%1 cues").arg(cueIds.count())));
    return true;
}

void ShowTreeView::cueModeMenu(QMenu *menu, const QList<quint32> &cueIds)
{
    QList<quint32> cues;
    for (quint32 id : cueIds)
    {
        const CueList *l = m_st->listOfCue(id);
        if (l != nullptr && !l->looks && !l->isSubCues())
            cues << id;
    }
    menu->setEnabled(!cues.isEmpty());
    if (cues.isEmpty())
        return;
    const CueList *first = m_st->listOfCue(cues.first());
    QActionGroup *group = new QActionGroup(menu);
    for (CueMode m : { CueMode::ListDefault, CueMode::Track, CueMode::Block, CueMode::CueOnly })
    {
        bool all = true;
        for (quint32 id : cues)
            all = all && m_st->cue(id) != nullptr && m_st->cue(id)->mode == m;
        const QString label = m == CueMode::ListDefault && first != nullptr
            ? tr("List default (%1)").arg(first->mode == ListMode::Tracking ? tr("Track") : tr("Block"))
            : cueModeLabel(m);
        QAction *a = menu->addAction(label, this, [this, cues, m]() { setCuesMode(cues, m); });
        a->setCheckable(true);
        a->setChecked(all);
        a->setActionGroup(group);
        a->setObjectName(QStringLiteral("stCueMode%1").arg(int(m)));
        a->setToolTip(m == CueMode::Track ? tr("Starts from the cue before: what it doesn't change stays on")
                      : m == CueMode::Block ? tr("Starts from nothing: only what it sets plays")
                      : m == CueMode::CueOnly ? tr("Its changes don't pass on: the next cue starts from the "
                                                   "cue before this one")
                      : tr("As its list: Track in a tracking list, Block in a non-tracking one"));
    }
    menu->setToolTipsVisible(true);
}

bool ShowTreeView::setCuesMode(const QList<quint32> &cueIds, CueMode mode)
{
    if (cueIds.isEmpty())
        return false;
    if (cueIds.count() == 1)
        return m_st->setCueMode(cueIds.first(), mode);
    m_st->beginBatch(tr("Cue mode (%1 cues)").arg(cueIds.count()));
    bool any = false;
    for (quint32 id : cueIds)
        any |= m_st->setCueMode(id, mode);
    m_st->endBatch(any);
    return any;
}

bool ShowTreeView::setLayerReleaseIn(quint32 cueId, quint32 layerId, const Target &target, bool release)
{
    if (layerId != invalidId())
        return m_st->setLayerRelease(cueId, layerId, release);
    if (target.isEmpty() || !m_st->setTargetRelease(cueId, target, release))
        return false;
    // A carried-in layer became the cue's own: select it there.
    if (const Cue *c = m_st->cue(cueId))
        for (const Layer &l : c->layers)
            if (l.target == target)
                selectNode(l.id, cueId);
    return true;
}

bool ShowTreeView::bringIntoCue(quint32 cueId, const Target &target, QString *why)
{
    QString reason;
    if (!m_st->bringIntoCue(cueId, target, &reason))
    {
        if (why != nullptr)
            *why = reason;
        return false;
    }
    // The carried-in row became the cue's own: select it there.
    if (const Cue *c = m_st->cue(cueId))
        for (const Layer &l : c->layers)
            if (l.target == target)
                selectNode(l.id, cueId);
    return true;
}

QString ShowTreeView::startHereSentence(quint32 cueId, const Target &target) const
{
    const CueList *list = m_st->listOfCue(cueId);
    const ShowTreeController::TrackOp op = m_st->startHerePlan(cueId, target);
    if (list == nullptr || !op.ok)
        return QString();
    QStringList names;
    for (quint32 id : op.lose)
        names << m_st->cueLabel(*list, list->indexOf(id));
    const int more = names.count() - 3;
    if (more > 1)
    {
        names = names.mid(0, 3);
        names << tr("%n more", "", more);
    }
    // "A", "A and B", "A, B and C" -- the same in every locale's list style.
    const QString last = names.takeLast();
    const QString joined = names.isEmpty() ? last : tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
    return tr("%1 will no longer have %2").arg(joined, m_st->targetLabel(target));
}

QMessageBox *ShowTreeView::startHereBox(quint32 cueId, const Target &target)
{
    const CueList *list = m_st->listOfCue(cueId);
    const Cue *cue = m_st->cue(cueId);
    if (list == nullptr || cue == nullptr)
        return nullptr;
    QMessageBox *box = new QMessageBox(QMessageBox::Question, tr("Start Here Instead"),
                                       tr("Start %1 in %2 instead?")
                                           .arg(m_st->targetLabel(target),
                                                m_st->cueLabel(*list, list->indexOf(cueId))),
                                       QMessageBox::Ok | QMessageBox::Cancel, this);
    box->setInformativeText(startHereSentence(cueId, target) + QStringLiteral(".\n")
                            + tr("This cue sets it with the values it carries now, and the cues after it "
                                 "track from here. One undo step."));
    box->setObjectName(QStringLiteral("stStartHereBox"));
    return box;
}

bool ShowTreeView::startHereInstead(quint32 cueId, const Target &target, bool ask, QString *why)
{
    QString reason;
    if (m_st->startHerePlan(cueId, target).ok && ask)
    {
        QMessageBox *box = startHereBox(cueId, target);
        const bool yes = box != nullptr && box->exec() == QMessageBox::Ok;
        delete box;
        if (!yes)
            return false;
    }
    if (!m_st->startLayerHere(cueId, target, &reason))
    {
        if (why != nullptr)
            *why = reason;
        return false;
    }
    if (const Cue *c = m_st->cue(cueId))
        for (const Layer &l : c->layers)
            if (l.target == target)
                selectNode(l.id, cueId);
    return true;
}

bool ShowTreeView::toggleSkipSelected()
{
    const QList<quint32> cues = selectedCues();
    if (cues.isEmpty())
        return false;
    bool all = true;
    for (quint32 id : cues)
        all = all && m_st->isCueSkipped(id);
    return setCuesSkipped(cues, !all);
}

bool ShowTreeView::shiftSelectedCues(int by)
{
    QList<quint32> cues;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == CueNode)
            cues << (*it)->data(0, IdRole).toUInt();
    const CueList *list = cues.isEmpty() ? nullptr : m_st->listOfCue(cues.first());
    if (list == nullptr)
    {
        m_hint->setText(tr("⌘↑ and ⌘↓ move the selected cues: select a cue."));
        return false;
    }
    int first = list->cues.count(), last = -1;
    for (quint32 c : cues)
    {
        const int i = list->indexOf(c);
        if (i < 0)
        {
            m_hint->setText(tr("The selected cues are in different lists: select cues of one list to move them."));
            return false;
        }
        first = qMin(first, i);
        last = qMax(last, i);
    }
    const int to = by < 0 ? first - 1 : last + 1;
    if (to < 0 || to >= list->cues.count())
    {
        m_hint->setText(by < 0 ? tr("Already first in its list") : tr("Already last in its list"));
        return false;
    }
    return dropCues(cues, list->cues.at(to).id, by > 0);
}

void ShowTreeView::slotRecordCue()
{
    const quint32 cueId = currentCueId();
    if (cueId == invalidId())
        return;
    recordFrom(cueId);
}

QString ShowTreeView::recordSettingKey(bool perform)
{
    return perform ? QStringLiteral("showtree/recordPerform") : QStringLiteral("showtree/recordDesign");
}

QString ShowTreeView::recordSetting(bool perform)
{
    const QString v = QSettings().value(recordSettingKey(perform), QStringLiteral("ask")).toString();
    return ShowTreeController::stringToRecordSource(v, nullptr) ? v : QStringLiteral("ask");
}

quint32 ShowTreeView::recordFrom(quint32 cueId)
{
    const QList<RecordSource> choices = m_st->recordChoices(cueId);
    RecordSource src = RecordSource::Selected;
    if (choices.count() == 1)
        src = choices.first();
    else if (choices.count() > 1 && !chooseRecordSource(cueId, choices, &src))
        return invalidId();
    const quint32 id = m_st->recordCue(cueId, src);
    if (id != invalidId())
        selectNode(id);
    return id;
}

bool ShowTreeView::chooseRecordSource(quint32 cueId, const QList<RecordSource> &choices, RecordSource *chosen)
{
    const bool perform = m_doc->mode() == Doc::Operate;
    RecordSource src;
    // The setting decides when what it names can be recorded now.
    if (ShowTreeController::stringToRecordSource(recordSetting(perform), &src)
        && (src == RecordSource::Selected || m_st->canRecord(cueId, src)))
    {
        *chosen = src;
        return true;
    }
    bool dontAsk = false;
    const bool ok = m_recordAsker ? m_recordAsker(choices, chosen, &dontAsk)
                                  : askRecordSource(cueId, choices, chosen, &dontAsk);
    if (!ok)
        return false;
    if (dontAsk)
        QSettings().setValue(recordSettingKey(perform), ShowTreeController::recordSourceToString(*chosen));
    return true;
}

bool ShowTreeView::askRecordSource(quint32 cueId, const QList<RecordSource> &choices, RecordSource *chosen,
                                   bool *dontAsk)
{
    const bool perform = m_doc->mode() == Doc::Operate;
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr)
        return false;
    QDialog dlg(this);
    dlg.setObjectName("stRecordDialog");
    dlg.setWindowTitle(tr("Record as new cue"));
    QVBoxLayout *v = new QVBoxLayout(&dlg);
    QLabel *what = new QLabel(tr("What is on stage differs. Record which, as a new Block cue after %1?")
                              .arg(m_st->cueLabel(*list, list->indexOf(cueId))), &dlg);
    what->setWordWrap(true);
    v->addWidget(what);
    QList<QPair<QRadioButton *, RecordSource>> radios;
    for (RecordSource src : choices)
    {
        const int layers = m_st->recordLayers(cueId, src).count();
        QString text;
        if (src == RecordSource::Selected)
            text = tr("The selected cue — %1 (%n layer(s))", "", layers)
                   .arg(m_st->cueLabel(*list, list->indexOf(cueId)));
        else if (src == RecordSource::Running)
        {
            const quint32 run = m_st->runningCue(list->id);
            text = tr("The running cue — %1, running in %2 (%n layer(s))", "", layers)
                   .arg(m_st->cueLabel(*list, list->indexOf(run)), list->name);
        }
        else
            text = tr("Everything lit — every cue list running, the Design preview and anything else "
                      "on (%n layer(s))", "", layers);
        QRadioButton *rb = new QRadioButton(text, &dlg);
        rb->setObjectName(QStringLiteral("stRecord:%1").arg(ShowTreeController::recordSourceToString(src)));
        v->addWidget(rb);
        radios << qMakePair(rb, src);
    }
    // Checked first: what the mode usually means -- Design, the cue in
    // edit; Perform, the running cue.
    RecordSource pre = perform ? RecordSource::Running : RecordSource::Selected;
    if (!choices.contains(pre))
        pre = choices.first();
    for (const auto &r : radios)
        r.first->setChecked(r.second == pre);
    QCheckBox *remember = new QCheckBox(tr("Don't ask again in %1 mode (Settings → Show Tree changes it)")
                                        .arg(perform ? tr("Operate") : tr("Design")), &dlg);
    remember->setObjectName("stRecordDontAsk");
    v->addWidget(remember);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Record"));
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    for (const auto &r : radios)
        if (r.first->isChecked())
            *chosen = r.second;
    *dontAsk = remember->isChecked();
    return true;
}

/****************************************************************************
 * Editing
 ****************************************************************************/

void ShowTreeView::slotNewProduction()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New production"), tr("Name"),
                                               QLineEdit::Normal, tr("Show"), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    const quint32 id = m_st->addProduction(name.trimmed(), Numbering::ShowPartIteration);
    selectNode(id);
}

void ShowTreeView::slotNewCueList()
{
    QTreeWidgetItem *item = m_tree->currentItem();
    while (item != nullptr && item->data(0, KindRole).toInt() != ProductionNode)
        item = item->parent();
    if (item == nullptr)
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New cue list"), tr("Name (the show is one list: add each song "
                                                                           "with + Section)"),
                                               QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    // A new list is Tracking, as `list "name"` makes it; only an import
    // starts Non-tracking (D12).
    const quint32 id = m_st->addCueList(item->data(0, IdRole).toUInt(), name.trimmed(), ListMode::Tracking);
    selectNode(id);
}

void ShowTreeView::slotNewCue()
{
    if (selectionInLooks())
    {
        newHit();       // where the selected one lives: a cue's, its cue's next number
        return;
    }
    quint32 listId = invalidId();
    int after = -1;
    Section section;
    if (currentKind() == ListNode)
    {
        listId = currentId();
        if (const CueList *l = m_st->cueList(listId))
            after = int(l->cues.count()) - 1;
    }
    else if (currentKind() == SectionNode && currentSection(&section))
    {
        // Q190: at the section's end, numbered to the scheme.
        listId = currentId();
        after = section.last;
    }
    else if (currentCueId() != invalidId())
    {
        // A sub-cue selected: the next main cue, after its cue (+ Sub-cue
        // makes another sub-cue).
        quint32 cueId = currentCueId();
        m_st->isSubCue(cueId, &cueId);
        const CueList *l = m_st->listOfCue(cueId);
        if (l == nullptr)
            return;
        listId = l->id;
        after = l->indexOf(cueId);
    }
    if (listId == invalidId())
        return;
    const quint32 empty = m_st->emptySongCue(listId, after);
    const quint32 id = m_st->addCue(listId, after, QString());
    if (id != invalidId())
    {
        selectNode(id);
        showCueTab(CueEditTab);      // the name is on Edit, whichever tab was last
        m_cueName->setFocus();
        if (id == empty)
            sayFirstOfSong(id);
    }
}

void ShowTreeView::sayFirstOfSong(quint32 cueId)
{
    if (const CueList *l = m_st->listOfCue(cueId))
        m_hint->setText(tr("Cue %1 is the song's first: the empty one it came with. + Cue again adds the next")
                            .arg(m_st->cueNumber(*l, l->indexOf(cueId))));
}

void ShowTreeView::slotAddLayer()
{
    // ⌥-click: a layer each, as an ⌥-drop.
    addLayersFromLibrary(QApplication::keyboardModifiers() & Qt::AltModifier);
}

bool ShowTreeView::addLayersFromLibrary(bool separate)
{
    const quint32 cueId = currentCueId();
    if (cueId == invalidId())
        return false;
    QList<quint32> groups, fixtures, sets;
    for (QTreeWidgetItem *item : m_library->selectedItems())
    {
        // The same group may be selected in two sections (Recent and All).
        const int kind = item->data(0, KindRole).toInt();
        const quint32 id = item->data(0, IdRole).toUInt();
        if (kind == LibGroup && !groups.contains(id))
            groups << id;
        else if (kind == LibFixture && !fixtures.contains(id))
            fixtures << id;
        else if (const quint32 set = setOfRow(item); set != invalidId() && !sets.contains(set))
            sets << set;
    }
    if (groups.isEmpty() && fixtures.isEmpty() && sets.isEmpty())
    {
        openLibrary();
        const QTreeWidgetItem *at = m_library->currentItem();
        QMessageBox::information(this, tr("Add layer"),
            at != nullptr && at->data(0, KindRole).toInt() == LibFolder
                    && at->childCount() > 0
                ? tr("“%1” is a folder. Open it in the Library and select one or more of its groups "
                     "(or drag them onto the cue).").arg(at->text(0))
                : tr("Select one or more groups in the Library first (or drag them onto the cue)."));
        return false;
    }
    return dropTargets(cueId, groups, fixtures, separate, sets);
}

quint32 ShowTreeView::setOfRow(const QTreeWidgetItem *item) const
{
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    return kind == LibSet ? id : kind == LibStage ? m_st->pickStageGroup(id) : invalidId();
}

QString ShowTreeView::orderChange(const Target &target, const QList<quint32> &newOrder) const
{
    const Target ex = m_st->expandTarget(target);
    /* Several groups and nothing loose already run as the rig stands, and
       one group by its grid: both are kept. Loose lights ran in the order
       they were picked, and beside a group not at all. */
    const bool effects = !ex.fixtures.isEmpty();
    const bool fans = m_st->targetFixtures(target) != newOrder;
    const QStringList cues = effects || fans ? m_st->orderedUses(target, effects, fans) : QStringList();
    if (cues.isEmpty())
        return QString();
    const QString named = cues.count() > 4 ? tr("%1 and %2 more").arg(cues.mid(0, 3).join(QStringLiteral(", ")))
                                                                 .arg(cues.count() - 3)
                                           : cues.join(QStringLiteral(", "));
    return cues.count() == 1
        ? tr("The effect or fan in cue %1 will run across the lights in a different order.").arg(named)
        : tr("The effects or fans in cues %1 will run across the lights in a different order.").arg(named);
}

/** The lights of @a groups and @a fixtures as one fixture group, planned. */
static HeadTypeGroups::Planned planOneGroup(Doc *doc, const Target &ex, const QString &name)
{
    HeadTypeGroups::Options opt;
    opt.split = HeadTypeGroups::OneGroup;
    opt.groupIds = ex.groups;
    opt.follow = true;
    opt.baseName = name;
    const QList<HeadTypeGroups::Planned> plan = HeadTypeGroups::plan(doc, ex.fixtures, opt);
    return plan.isEmpty() ? HeadTypeGroups::Planned() : plan.first();
}

/** The fixtures of @a heads as the group will list them. */
static QList<quint32> orderIn(const QMap<QLCPoint, GroupHead> &heads)
{
    QList<quint32> out;
    for (const GroupHead &gh : heads)
        if (!out.contains(gh.fxi))
            out << gh.fxi;
    return out;
}

bool ShowTreeView::convertSet(quint32 setId)
{
    const GroupSet *gs = m_st->groupSet(setId);
    if (gs == nullptr || gs->stage != 0)
        return false;
    Target t;
    t.sets << setId;
    const Target ex = m_st->expandTarget(t);
    const QString name = gs->name;
    const HeadTypeGroups::Planned plan = planOneGroup(m_doc, ex, name);
    if (plan.heads.isEmpty())
        return false;
    const QString change = orderChange(t, orderIn(plan.heads));
    if (!change.isEmpty()
        && QMessageBox::question(this, tr("Turn into a Fixture Group"), change,
                                 QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok)
        return false;
    const QList<FixtureGroup *> made = HeadTypeGroups::create(m_doc, { plan });
    if (made.isEmpty())
        return false;
    // Its effects ran as the rig stands, seen whichever way it spreads wider.
    if (ex.groups.count() > 1)
        made.first()->setPlotView(FixtureGroup::PlotAuto);
    const quint32 gid = made.first()->id();
    QString why;
    if (!m_st->replaceGroupSet(setId, gid, &why))
    {
        m_doc->deleteFixtureGroup(gid);
        QMessageBox::information(this, tr("Turn into a Fixture Group"), why);
        return false;
    }
    m_st->noteGroupStep(gid, QByteArray());
    noteRecent(LibGroup, gid);
    m_hint->setText(tr("%1 is a fixture group now, in every cue that used the set").arg(name));
    return true;
}

bool ShowTreeView::collapseLayer(quint32 cueId, quint32 layerId)
{
    const Cue *cue = m_st->cue(cueId);
    const Layer *layer = cue == nullptr ? nullptr : cue->layer(layerId);
    if (layer == nullptr || layer->target.isOpaque())
        return false;
    const Target t = layer->target;
    const Target ex = m_st->expandTarget(t);
    const QString name = layer->name.isEmpty() ? m_st->targetLabel(t) : layer->name;
    const HeadTypeGroups::Planned plan = planOneGroup(m_doc, ex, name);
    if (plan.heads.isEmpty())
        return false;

    quint32 gid = FixtureGroup::invalidId();
    bool made = false;
    // One with exactly these lights: that one, unless a new one is wanted.
    if (const FixtureGroup *same = m_doc->fixtureGroup(plan.sameAs))
    {
        QMessageBox box(QMessageBox::Question, tr("Make This Layer One Fixture Group"),
                        tr("“%1” already has exactly these lights.").arg(same->name()),
                        QMessageBox::NoButton, this);
        box.setInformativeText(orderChange(t, same->fixtureList()));
        QPushButton *use = box.addButton(tr("Use “%1”").arg(same->name()), QMessageBox::AcceptRole);
        QPushButton *fresh = box.addButton(tr("Make a New Group…"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(use);
        box.exec();
        if (box.clickedButton() == use)
            gid = same->id();
        else if (box.clickedButton() != fresh)
            return false;
    }
    if (gid == FixtureGroup::invalidId())
    {
        QStringList notes;
        const QString change = orderChange(t, orderIn(plan.heads));
        if (!change.isEmpty())
            notes << change;
        for (quint32 set : t.sets)
            if (const GroupSet *gs = m_st->groupSet(set); gs != nullptr && gs->stage != 0)
                notes << tr("The new group has the lights %1 has now. It won't change when "
                            "%1 changes in the Lighting Studio.").arg(gs->name);
        CreateGroupsDialog dlg(m_doc, ex.fixtures, ex.groups, name, this);
        dlg.setOneOnly(tr("Make This Layer One Fixture Group"), notes.join(QLatin1Char('\n')));
        if (ex.groups.count() > 1)
            dlg.keepEffectsAsTheyRan();
        if (dlg.exec() != QDialog::Accepted || dlg.createdGroups().isEmpty())
            return false;
        gid = dlg.createdGroups().first()->id();
        made = true;
    }
    Target to;
    to.groups << gid;
    if (!m_st->setLayerTarget(cueId, layerId, to, tr("Make layer one fixture group")))
    {
        if (made)
            m_doc->deleteFixtureGroup(gid);
        QMessageBox::information(this, tr("Make This Layer One Fixture Group"),
                                 tr("Not changed: a layer inside this one, or the one it is inside, "
                                    "would no longer fit."));
        return false;
    }
    if (made)
        m_st->noteGroupStep(gid, QByteArray());
    noteRecent(LibGroup, gid);
    return true;
}

quint32 ShowTreeView::createGroupFromLibrary()
{
    QList<quint32> groups, fixtures;
    auto take = [](QList<quint32> &into, const QList<quint32> &ids) {
        for (quint32 id : ids)
            if (!into.contains(id))
                into << id;
    };
    for (QTreeWidgetItem *item : m_library->selectedItems())
    {
        const int kind = item->data(0, KindRole).toInt();
        const quint32 id = item->data(0, IdRole).toUInt();
        if (kind == LibGroup)
            take(groups, { id });
        else if (kind == LibFixture)
            take(fixtures, { id });
        else if (kind == LibStage)
            take(fixtures, m_st->stageLights(id));      // its lights, as they are now
        else if (kind == LibSet)
            if (const GroupSet *gs = m_st->groupSet(id))
            {
                take(groups, gs->groups);
                take(fixtures, gs->fixtures);
            }
    }
    const QList<FixtureGroup *> made = CreateGroupsDialog::createFrom(m_doc, fixtures, groups, QString(), this);
    if (made.isEmpty())
        return invalidId();
    QList<quint32> ids;
    for (const FixtureGroup *g : made)
        ids << g->id();
    noteRecent(LibGroup, ids.first());
    m_libraryTimer->stop();
    reloadLibrary();
    selectLibraryGroups(ids);
    m_hint->setText(tr("Made %1: drag it onto a cue").arg(made.first()->name()));
    return ids.first();
}

QList<quint32> ShowTreeView::selectedLibraryGroups() const
{
    QList<quint32> groups;
    for (QTreeWidgetItem *item : m_library->selectedItems())
        if (item->data(0, KindRole).toInt() == LibGroup && !groups.contains(item->data(0, IdRole).toUInt()))
            groups << item->data(0, IdRole).toUInt();
    return groups;
}

int ShowTreeView::selectLibraryGroups(const QList<quint32> &groupIds)
{
    QList<QPair<int, quint32> > rows;
    for (quint32 id : groupIds)
        rows << qMakePair(int(LibGroup), id);
    return selectLibraryRows(rows);
}

int ShowTreeView::selectLibraryRows(const QList<QPair<int, quint32> > &rows)
{
    QTreeWidgetItem *first = nullptr;
    QSet<QPair<int, quint32> > found;
    m_library->clearSelection();
    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
    {
        QTreeWidgetItem *row = *it;
        const QPair<int, quint32> key(row->data(0, KindRole).toInt(), row->data(0, IdRole).toUInt());
        if (!rows.contains(key))
            continue;
        row->setSelected(true);
        found.insert(key);
        for (QTreeWidgetItem *p = row->parent(); p != nullptr; p = p->parent())
            p->setExpanded(true);
        if (first == nullptr)
            first = row;
    }
    if (first != nullptr)
    {
        m_library->setCurrentItem(first, 0, QItemSelectionModel::NoUpdate);
        m_library->scrollToItem(first);
    }
    return int(found.count());
}

int ShowTreeView::moveLibraryGroupsToFolder(const QString &path)
{
    const QList<quint32> groups = selectedLibraryGroups();
    const int moved = FixtureManager::moveGroupsToFolder(m_doc, groups, path);
    // Reloaded now, not on the next turn, so they stay selected where they went.
    m_libraryTimer->stop();
    reloadLibrary();
    selectLibraryGroups(groups);
    return moved;
}

const char *ShowTreeView::targetMimeType()
{
    return "application/x-qlcconsole-showtree-stagetargets";
}

const char *ShowTreeView::setMimeType()
{
    return "application/x-qlcconsole-showtree-groupsets";
}

const char *ShowTreeView::reusableMimeType()
{
    return "application/x-qlcconsole-showtree-reusables";
}

const char *ShowTreeView::blockingMimeType()
{
    return "application/x-qlcconsole-showtree-blocking";
}

QList<quint32> ShowTreeView::formationCues(quint32 cueId, quint32 layerId, const Target &target,
                                           const QList<quint32> &palettes) const
{
    if (layerId != invalidId() || !target.isEmpty() || palettes.isEmpty())
        return {};
    for (quint32 pid : palettes)
        if (m_st->keyForPalette(pid) != KeyFormation)
            return {};
    const QList<quint32> cues = selectedCues();
    return cues.count() > 1 && cues.contains(cueId) ? cues : QList<quint32>();
}

bool ShowTreeView::dropBlocking(quint32 cueId, quint32 set)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr || (set != MonitorProperties::defaultBlocking() && !mp->hasBlockingSet(set))
        || m_st->cueBlocking(cueId) == invalidId())
        return false;
    // Onto one of the selected cues: all of them, as one step.
    QList<quint32> cues = selectedCues();
    if (!cues.contains(cueId))
        cues = { cueId };
    return m_st->setCuesBlocking(cues, set);
}

bool ShowTreeView::splitLayer(quint32 cueId, quint32 layerId, QString *why)
{
    QList<quint32> made;
    if (!m_st->splitLayer(cueId, layerId, &made, why))
        return false;
    if (!made.isEmpty())
        selectNode(made.first(), cueId);
    return true;
}

quint32 ShowTreeView::mergeLayers(quint32 cueId, const QList<quint32> &layerIds, QString *why)
{
    const quint32 id = m_st->mergeLayers(cueId, layerIds, why);
    if (id != invalidId())
        selectNode(id, cueId);
    return id;
}

QList<quint32> ShowTreeView::selectedLayers(quint32 *cueId) const
{
    QList<quint32> out;
    quint32 cue = invalidId();
    for (QTreeWidgetItem *item : m_tree->selectedItems())
    {
        if (item->data(0, KindRole).toInt() != LayerNode)
            return QList<quint32>();
        const quint32 c = item->data(0, CueRole).toUInt();
        if (cue != invalidId() && c != cue)
            return QList<quint32>();
        cue = c;
        out << item->data(0, IdRole).toUInt();
    }
    if (cueId != nullptr)
        *cueId = cue;
    return out;
}

void ShowTreeView::slotMergeSelected()
{
    quint32 cueId = invalidId();
    const QList<quint32> sel = selectedLayers(&cueId);
    if (sel.count() < 2)
    {
        QMessageBox::information(this, tr("Merge layers"),
                                 tr("Select two or more layers of one cue in the tree (⌘- or ⇧-click) "
                                    "to merge them."));
        return;
    }
    QString why;
    if (mergeLayers(cueId, sel, &why) == invalidId())
        QMessageBox::information(this, tr("Merge layers"), why);
}

bool ShowTreeView::deleteSelected()
{
    // Several rows selected: the cues and own layers among them go in one
    // undo step (a layer of a cue going too goes with it). A cue list or a
    // production is deleted only on its own, as it asks first.
    QList<quint32> cues;
    QList<QPair<quint32, quint32>> layers;
    QMap<quint32, QList<quint32>> moves;        // cue -> its target moves
    int moveCount = 0;
    for (QTreeWidgetItem *item : m_tree->selectedItems())
    {
        const int kind = item->data(0, KindRole).toInt();
        if (kind == CueNode)
            cues << item->data(0, IdRole).toUInt();
        else if (kind == MoveNode && item->data(0, OwnMoveRole).toBool())
        {
            moves[item->data(0, CueRole).toUInt()] << item->data(0, TargetRole).toUInt();
            ++moveCount;
        }
        else if (kind == LayerNode)
            layers << qMakePair(item->data(0, CueRole).toUInt(), item->data(0, IdRole).toUInt());
        else if (kind == ProductionNode || kind == ListNode)
            return false;
    }
    if (cues.count() + layers.count() + moveCount < 2)
        return false;
    // In Operate it asks, as `delete` typed does; no is an answer too.
    if (!sure(moveCount > 0 ? m_commander->operateQuestion(tr("delete %1 items").arg(cues.count() + layers.count() + moveCount))
                            : m_commander->deleteQuestion(cues, layers), tr("Undo brings it back.")))
        return true;
    bool allHits = layers.isEmpty() && moveCount == 0;
    for (quint32 c : cues)
        allHits = allHits && m_st->isLook(c);
    m_st->beginBatch(allHits ? tr("Delete %1 hits").arg(cues.count())
                             : tr("Delete %1 items").arg(cues.count() + layers.count() + moveCount));
    bool ok = true;
    for (auto it = moves.constBegin(); it != moves.constEnd(); ++it)
        if (!cues.contains(it.key()))
            ok &= m_st->deleteTargetMoves(it.key(), it.value());
    for (const QPair<quint32, quint32> &l : layers)
        if (!cues.contains(l.first))
            ok &= m_st->removeLayer(l.first, l.second);
    for (quint32 c : cues)
        ok &= m_st->removeCue(c);
    m_st->endBatch(ok);
    return ok;
}

bool ShowTreeView::deleteSongs()
{
    QList<QTreeWidgetItem *> rows = m_tree->selectedItems();
    if (rows.isEmpty() && m_tree->currentItem() != nullptr)
        rows << m_tree->currentItem();
    QList<Section> songs;
    QSet<quint32> lists;
    QStringList ids;
    for (const QTreeWidgetItem *row : std::as_const(rows))
        if (row->data(0, KindRole).toInt() == SectionNode)
        {
            const quint32 listId = row->data(0, IdRole).toUInt();
            const QString id = row->data(0, SectionRole).toString();
            for (const Section &s : m_st->sections(listId))
                if (sectionRole(s) == id && !ids.contains(id))
                {
                    lists << listId;
                    songs << s;
                    ids << id;
                }
        }
    if (songs.isEmpty())
        return false;
    // Rows under a song selected go with it; any other would be left out.
    bool other = lists.count() > 1;
    for (const QTreeWidgetItem *row : std::as_const(rows))
    {
        bool under = false;
        for (const QTreeWidgetItem *up = row; up != nullptr && !under; up = up->parent())
            under = up->data(0, KindRole).toInt() == SectionNode && rows.contains(const_cast<QTreeWidgetItem *>(up));
        other = other || !under;
    }
    if (other)
    {
        m_hint->setText(tr("Nothing deleted: select only songs of one cue list, or only cues and layers"));
        return true;
    }

    const quint32 listId = *lists.constBegin();
    QString details;
    const QString question = m_commander->songsQuestion(listId, songs, &details);
    details = QStringLiteral("%1 %2").arg(details, tr("Undo brings it back.")).trimmed();
    if (!confirm(songs.count() == 1 ? tr("Delete Song") : tr("Delete Songs"), question, details, tr("Delete")))
        return true;
    m_st->allowOperateEdits();          // one question is enough

    // Then the next song's row, else the one before, as after a cue.
    QString next, before;
    bool past = false;
    for (const Section &s : m_st->sections(listId))
    {
        const bool goes = ids.contains(sectionRole(s));
        past = past || goes;
        if (!goes && past && next.isEmpty())
            next = sectionRole(s);
        else if (!goes && !past)
            before = sectionRole(s);
    }
    const bool several = songs.count() > 1;
    if (several)
        m_st->beginBatch(tr("Delete %1 songs").arg(songs.count()));
    bool ok = true;
    for (const Section &s : std::as_const(songs))
        ok = m_st->removeSong(listId, s) && ok;
    if (several)
        m_st->endBatch(ok);
    if (!ok)
        return true;
    if (!selectSong(listId, next.isEmpty() ? before : next))
        selectNode(listId);
    emit deletedByHand();
    return true;
}

void ShowTreeView::slotDelete()
{
    if (deleteSongs())
        return;
    if (m_tree->selectedItems().count() > 1)
    {
        bool lists = false;
        for (QTreeWidgetItem *item : m_tree->selectedItems())
        {
            const int kind = item->data(0, KindRole).toInt();
            lists |= kind == ProductionNode || kind == ListNode;
        }
        if (lists)
        {
            QMessageBox::information(this, tr("Delete"),
                                     tr("A cue list or a production is deleted on its own: select just "
                                        "it. Several cues and layers can go together."));
            return;
        }
        if (deleteSelected())
        {
            emit deletedByHand();
            return;
        }
    }
    // Read before a question: a board's jog moves the selection while one is open.
    const NodeKind kind = currentKind();
    const quint32 id = currentId(), cueId = currentCueId();
    switch (kind)
    {
        case ProductionNode:
            if (QMessageBox::question(this, tr("Delete production"),
                                      tr("Delete this production and everything it plays? "
                                         "(Undo brings it back.)"), QMessageBox::Yes | QMessageBox::No,
                                      m_doc->isLocked() ? QMessageBox::No : QMessageBox::NoButton)
                == QMessageBox::Yes)
                m_st->removeProduction(id);
        break;
        case ListNode:
            if (m_st->isLooks(id))
            {
                if (confirm(tr("Delete the Hits section"),
                            tr("Delete the Hits section and its %n hit(s)? VC buttons firing them stop "
                               "doing anything. (Undo brings it back.)", "",
                               int(m_st->looksIn(id, QString()).count()))))
                    m_st->removeCueList(id);
            }
            else if (QMessageBox::question(this, tr("Delete cue list"),
                                      tr("Delete this cue list and its cues? (Undo brings it back.)"),
                                      QMessageBox::Yes | QMessageBox::No,
                                      m_doc->isLocked() ? QMessageBox::No : QMessageBox::NoButton)
                == QMessageBox::Yes)
                m_st->removeCueList(id);
        break;
        case LookFolderNode:
            // What is in it moves up; nothing is deleted.
            m_st->removeLookFolder(id, currentLookFolder());
        break;
        case CueNode:
            if (!sure(m_commander->deleteQuestion({ id }, QList<QPair<quint32, quint32>>()), tr("Undo brings it back.")))
                break;
            m_st->removeCue(id);
            emit deletedByHand();
        break;
        case LayerNode:
            if (!sure(m_commander->deleteQuestion(QList<quint32>(), { qMakePair(cueId, id) }), tr("Undo brings it back.")))
                break;
            m_st->removeLayer(cueId, id);
            emit deletedByHand();
        break;
        case MoveNode:
        {
            const quint32 target = m_tree->currentItem()->data(0, TargetRole).toUInt();
            if (!sure(m_commander->operateQuestion(tr("delete %1").arg(m_tree->currentItem()->text(0))), tr("Undo brings it back.")))
                break;
            if (m_st->deleteTargetMoves(cueId, { target }))
                emit deletedByHand();
        }
        break;
        default:
        break;
    }
}

void ShowTreeView::commitEffectSliders()
{
    // A setting still settling (a key, the wheel) or held: kept first, so
    // an undo takes back that change, not the one before it.
    if (m_rowsHost == nullptr)
        return;
    for (EffectParamSlider *s : m_rowsHost->findChildren<EffectParamSlider *>())
    {
        if (!s->previewing())
            continue;
        if (s->isSliderDown())
            s->setSliderDown(false);    // its let go commits
        else
            s->commitNow();
    }
}

void ShowTreeView::slotUndo()
{
    commitEffectSliders();
    // The tree's steps and the palette steps are one history (P-D14).
    const BeforeUndo before = beforeUndo();
    if (m_st->undoShared())
        selectAfterUndo(before);
    updateButtons();
}

ShowTreeView::BeforeUndo ShowTreeView::beforeUndo() const
{
    BeforeUndo before;
    before.selected = currentCueId() != invalidId();
    before.lastGone = !m_selectedBefore.isEmpty() && m_st->cue(m_selectedBefore.last()) == nullptr;
    return before;
}

bool ShowTreeView::selectAfterUndo(const BeforeUndo &before)
{
    // Still something selected, or the person had let go of it.
    if (m_tree->currentItem() != nullptr || m_selectedBefore.isEmpty()
        || (!before.selected && !(before.lastGone && m_st->cue(m_selectedBefore.last()) != nullptr)))
        return false;
    for (int i = int(m_selectedBefore.count()) - 1; i >= 0; --i)
    {
        const quint32 id = m_selectedBefore.at(i);
        if (m_st->cue(id) == nullptr)
            continue;
        if (m_st->stopHeld() || m_previewStopped)
            m_lastPickedCue = id;       // stopped: it only moves, nothing plays
        return selectNode(id);
    }
    return false;
}

void ShowTreeView::slotRedo()
{
    commitEffectSliders();
    m_st->redoShared();
    updateButtons();
}

void ShowTreeView::undoByKey(bool undo)
{
    if (!m_command->hasFocus())
    {
        undo ? slotUndo() : slotRedo();
        return;
    }
    // In the empty command line. A copy waiting for its y or n comes first.
    if (m_commander->isAsking())
        return;
    // As typed there: the message says what went, not what ran before.
    const QScopedValueRollback<bool> typing(m_inCommand, true);
    const QScopedValueRollback<bool> trying(m_tryEndSaid, true);
    clearTyped();
    commitEffectSliders();
    const QString what = undo ? m_st->sharedUndoText() : m_st->sharedRedoText();
    const BeforeUndo before = beforeUndo();
    ShowTreeCommand::Result r;
    r.ok = undo ? m_st->undoShared() : m_st->redoShared();
    if (undo && r.ok)
        selectAfterUndo(before);
    if (r.ok)
        r.message = (undo ? tr("Undid: %1") : tr("Redid: %1")).arg(what);
    else
        r.message = undo ? tr("Nothing to undo") : tr("Nothing to redo");
    showResult(r);
    updateButtons();
}

bool ShowTreeView::dropTargets(quint32 cueId, const QList<quint32> &groups, const QList<quint32> &fixtures,
                               bool separate, const QList<quint32> &sets)
{
    quint32 last = invalidId();
    if (separate)
    {
        // ⌥: one layer per group -- a set's members each one (§1) -- and
        // one on the fixtures, one undo step.
        QList<quint32> each = groups;
        QList<quint32> loose = fixtures;
        for (quint32 set : sets)
            if (const GroupSet *gs = m_st->groupSet(set))
            {
                for (quint32 g : gs->groups)
                    if (!each.contains(g))
                        each << g;
                for (quint32 f : gs->fixtures)
                    if (!loose.contains(f))
                        loose << f;
            }
        m_st->beginBatch(tr("Add %1 layers").arg(each.count() + (loose.isEmpty() ? 0 : 1)));
        for (quint32 g : each)
        {
            Target t;
            t.groups << g;
            last = m_st->addLayer(cueId, t);
        }
        if (!loose.isEmpty())
        {
            Target t;
            t.fixtures = loose;
            last = m_st->addLayer(cueId, t);
        }
        m_st->endBatch(last != invalidId());
    }
    else if (!groups.isEmpty() || !fixtures.isEmpty() || !sets.isEmpty())
    {
        // One layer on everything dropped together.
        Target t;
        t.groups = groups;
        t.fixtures = fixtures;
        t.sets = sets;
        last = m_st->addLayer(cueId, t);
    }
    for (quint32 g : groups)
        noteRecent(LibGroup, g);
    for (quint32 set : sets)
        noteRecent(LibSet, set);
    if (last != invalidId())
        selectNode(last, cueId);
    return last != invalidId();
}

bool ShowTreeView::dropTargetsOnLayer(quint32 cueId, quint32 layerId, const QList<quint32> &groups,
                                      const QList<quint32> &fixtures, const QList<quint32> &sets)
{
    if (!m_st->addToLayer(cueId, layerId, groups, fixtures, sets))
        return false;
    for (quint32 g : groups)
        noteRecent(LibGroup, g);
    for (quint32 set : sets)
        noteRecent(LibSet, set);
    selectNode(layerId, cueId);
    return true;
}

bool ShowTreeView::dropChildLayers(quint32 cueId, quint32 parentId, const QList<quint32> &groups,
                                   const QList<quint32> &fixtures, const QList<quint32> &sets,
                                   bool separate, QString *why)
{
    QList<Target> children;
    if (separate)
    {
        for (quint32 g : groups)
        {
            Target t;
            t.groups << g;
            children << t;
        }
        for (quint32 set : sets)
        {
            Target t;
            t.sets << set;
            children << t;
        }
        if (!fixtures.isEmpty())
        {
            Target t;
            t.fixtures = fixtures;
            children << t;
        }
    }
    else
    {
        Target t;
        t.groups = groups;
        t.fixtures = fixtures;
        t.sets = sets;
        if (!t.isEmpty())
            children << t;
    }
    if (children.isEmpty())
        return false;
    // One undo step, all or none.
    m_st->beginBatch(children.count() == 1 ? tr("Add child layer %1").arg(m_st->targetLabel(children.first()))
                                           : tr("Add %1 child layers").arg(children.count()));
    quint32 last = invalidId();
    QString reason;
    for (const Target &t : children)
    {
        last = m_st->addChildLayer(cueId, parentId, t, &reason);
        if (last == invalidId())
            break;
    }
    m_st->endBatch(last != invalidId());
    if (why != nullptr)
        *why = reason;
    if (last == invalidId())
        return false;
    for (quint32 g : groups)
        noteRecent(LibGroup, g);
    selectNode(last, cueId);
    return true;
}

bool ShowTreeView::dropFunctions(quint32 cueId, const QList<quint32> &functions)
{
    QList<quint32> funcs;
    for (quint32 f : functions)
        if (!m_st->isGenerated(f) && m_doc->function(f) != nullptr && !funcs.contains(f))
            funcs << f;
    if (funcs.isEmpty())
        return false;
    // A layer each, in one undo step (D22).
    m_st->beginBatch(funcs.count() == 1 ? tr("Add %1").arg(m_doc->function(funcs.first())->name())
                                        : tr("Add %1 functions").arg(funcs.count()));
    quint32 last = invalidId();
    bool ok = true;
    for (quint32 f : funcs)
    {
        Target t;
        t.function = f;
        const quint32 id = m_st->addLayer(cueId, t);
        ok &= id != invalidId();
        last = id;
        noteRecent(LibFunction, f);
    }
    m_st->endBatch(ok);
    return ok && last != invalidId();
}

bool ShowTreeView::dropPalettes(quint32 cueId, quint32 layerId, const QList<quint32> &palettes,
                                const Target &target)
{
    // Colours dropped together are colour 1, 2, 3; anything else, one look
    // per palette (the last of a kind wins).
    QList<Look> looks;
    for (quint32 pid : palettes)
    {
        const Look l = m_st->lookForPalette(pid);
        if (l.key.isEmpty())
            continue;
        bool merged = false;
        for (Look &have : looks)
        {
            if (have.key == l.key && l.key == KeyColour)
            {
                have.palettes << pid;
                merged = true;
            }
            else if (have.key == l.key)
            {
                have = l;
                merged = true;
            }
        }
        if (!merged)
            looks << l;
        noteRecent(LibPalette, pid);
    }
    if (looks.isEmpty())
        return false;

    // A colour or dimmer dropped on a layer with an effect of its own and no
    // base look of that kind goes to the effect? No: drops set the layer's
    // base; an effect's own looks come from its ⋯ (kept simple for P1).
    // Several kinds at once (a colour and a dimmer): one undo step (D22).
    if (looks.count() > 1)
    {
        QStringList names;
        for (quint32 pid : palettes)
            names << paletteName(pid);
        m_st->beginBatch(tr("Set %1").arg(names.join(QStringLiteral(" + "))));
    }
    bool done = false;
    for (const Look &l : looks)
        done |= applyLook(cueId, layerId, target, l);
    if (looks.count() > 1)
        m_st->endBatch(done);
    return done;
}

bool ShowTreeView::acceptsDrop(quint32 cueId, quint32 layerId, const QMimeData *mime, const Target &target,
                               bool child) const
{
    if (cueId == invalidId() || mime == nullptr)
        return false;
    // Reusables: a use in the cue (a layer), or after it (a cue).
    if (mime->hasFormat(QLatin1String(reusableMimeType())))
        return !child;
    // A blocking set: the cue's (on one of its layers, too).
    if (mime->hasFormat(QLatin1String(blockingMimeType())))
        return !child && m_st->cueBlocking(cueId) != invalidId();
    const bool targets = mime->hasFormat(QLatin1String(FixtureGroupSource::fixtureGroupMimeType()))
                         || mime->hasFormat(QLatin1String(FixtureGroupSource::fixtureMimeType()))
                         || mime->hasFormat(QLatin1String(setMimeType()));
    const bool palettes = mime->hasFormat(QLatin1String(FunctionsTreeWidget::paletteDragMimeType()))
                          || mime->hasFormat(QLatin1String(targetMimeType()));
    if (child)
    {
        // ⇧: a child layer, under a layer of the cue's own.
        const Cue *cue = m_st->cue(cueId);
        const Layer *l = cue == nullptr || layerId == invalidId() ? nullptr : cue->layer(layerId);
        return l != nullptr && !l->target.isOpaque() && targets;
    }
    if (layerId == invalidId() && !target.isEmpty())
    {
        // A layer carried in: looks and groups make it the cue's own.
        return !target.isOpaque() && (palettes || targets);
    }
    if (palettes)
        return true;
    if (layerId != invalidId())
    {
        // Groups and fixtures join a layer's target; functions go on a cue.
        const Cue *cue = m_st->cue(cueId);
        const Layer *l = cue == nullptr ? nullptr : cue->layer(layerId);
        return l != nullptr && !l->target.isOpaque() && targets;
    }
    return targets || mime->hasFormat(QLatin1String(FunctionsTreeWidget::functionDragMimeType()));
}

QString ShowTreeView::dropRefusal(quint32 cueId, quint32 layerId, const QMimeData *mime, const Target &target,
                                  bool child) const
{
    if (mime == nullptr)
        return QString();
    if (mime->hasFormat(QLatin1String(blockingMimeType())))
    {
        if (cueId == invalidId() || m_st->cue(cueId) == nullptr)
            return tr("✕ Drop it on a cue: the blocking it uses from there on");
        if (m_st->cueBlocking(cueId) == invalidId())
            return tr("✕ A hit has no blocking: drop it on a cue of a cue list");
        if (child)
            return tr("✕ Blocking goes on the cue: let go without ⇧");
        const QList<quint32> ids = idsFromMime(mime, blockingMimeType());
        QList<quint32> cues = selectedCues();
        if (!cues.contains(cueId))
            cues = { cueId };
        bool changes = false;
        for (quint32 c : cues)
            changes |= !ids.isEmpty() && m_st->cueOwnBlocking(c) != ids.first();
        if (!changes)
            return tr("✕ Already uses that blocking");
        return QString();
    }
    const bool reusables = mime->hasFormat(QLatin1String(reusableMimeType()));
    const QList<quint32> groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
    const QList<quint32> fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
    const QList<quint32> sets = idsFromMime(mime, setMimeType());
    const bool targets = !groups.isEmpty() || !fixtures.isEmpty() || !sets.isEmpty();
    const bool palettes = mime->hasFormat(QLatin1String(FunctionsTreeWidget::paletteDragMimeType()))
                          || mime->hasFormat(QLatin1String(targetMimeType()));
    const QList<quint32> funcs = idsFromMime(mime, FunctionsTreeWidget::functionDragMimeType());
    if (!reusables && !targets && !palettes && funcs.isEmpty())
        return QString();   // not something the tree takes at all
    const Cue *cue = cueId == invalidId() ? nullptr : m_st->cue(cueId);
    if (cue == nullptr)
        return tr("✕ Drop it on a cue or one of its layers");
    if (reusables)
        return child ? tr("✕ A reusable goes on a cue: let go without ⇧") : QString();

    const Layer *l = layerId == invalidId() ? nullptr : cue->layer(layerId);
    const Target onto = l != nullptr ? l->target : target;
    const QString layerName = l != nullptr ? (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name)
                                           : m_st->targetLabel(target);
    const bool onLayer = l != nullptr || !target.isEmpty();
    Target dropped;
    dropped.groups = groups;
    dropped.fixtures = fixtures;
    dropped.sets = sets;
    const QString what = groups.isEmpty() && sets.isEmpty() ? tr("These fixtures") : m_st->targetLabel(dropped);

    if (child)
    {
        if (l == nullptr)
            return tr("✕ ⇧: a child layer goes under a layer of this cue's own");
        if (l->target.isOpaque())
            return tr("✕ ⇧: layer %1 plays a function, so it has no child layers").arg(layerName);
        if (!targets)
            return tr("✕ ⇧ makes a child layer: drag a group or fixtures");
        return QString();
    }
    if (onLayer && onto.isOpaque())
        return !funcs.isEmpty() && !targets && !palettes
                   ? tr("✕ A function goes on the cue, not on a layer: drop it on the cue's row")
                   : tr("✕ Layer %1 plays a function as it is: looks and groups go on a look layer "
                        "or on the cue").arg(layerName);
    if (onLayer && !targets && !palettes)
        return tr("✕ A function goes on the cue, not on a layer: drop it on the cue's row");
    if (onLayer && targets && !palettes)
    {
        // Nothing new for the layer: say so rather than doing nothing.
        bool adds = false;
        for (quint32 g : groups)
            adds |= !onto.groups.contains(g);
        for (quint32 f : fixtures)
            adds |= !onto.fixtures.contains(f);
        for (quint32 s : sets)
            adds |= !onto.sets.contains(s);
        if (!adds)
            return groups.count() + fixtures.count() + sets.count() == 1
                       ? tr("✕ %1 is already in layer %2 (⇧: a child layer on part of it)").arg(what, layerName)
                       : tr("✕ %1 are already in layer %2 (⇧: a child layer on part of it)").arg(what, layerName);
    }
    if (!onLayer && !funcs.isEmpty() && !targets && !palettes)
    {
        bool any = false;
        for (quint32 f : funcs)
            any |= !m_st->isGenerated(f) && m_doc->function(f) != nullptr;
        if (!any)
            return tr("✕ The Show Tree made that function itself: drop the palette or group it plays");
    }
    return QString();
}

QString ShowTreeView::lastDropFailure() const
{
    return m_lastDropFailure.isEmpty() ? tr("✕ Nothing changed: that can't go there") : m_lastDropFailure;
}

ShowTree::Target ShowTreeView::carriedTarget(quint32 cueId, const QString &signature) const
{
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr)
        return Target();
    const int index = list->indexOf(cueId);
    const QList<ResolvedCue> resolved = m_st->resolved(*list);
    if (index < 0 || index >= resolved.count())
        return Target();
    for (const ResolvedLayer &rl : resolved.at(index).layers)
        if (!rl.own && rl.target.signature() == signature)
            return rl.target;
    return Target();
}

bool ShowTreeView::selectTracked(quint32 cueId, const QString &signature)
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == TrackedLayerNode
            && (*it)->data(0, CueRole).toUInt() == cueId
            && (*it)->data(0, TargetRole).toString() == signature)
        {
            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                p->setExpanded(true);
            m_tree->setCurrentItem(*it, 0, kSelectOnly);
            return true;
        }
    return false;
}

bool ShowTreeView::openLayerForBoard(quint32 cueId, quint32 layerId)
{
    if (m_st.isNull() || m_st->cue(cueId) == nullptr)
        return false;
    if (m_st->cue(cueId)->layer(layerId) != nullptr)
        return openInWorkbench(cueId, layerId) || selectNode(layerId, cueId);
    // Carried in: the tree lists it under this cue by its target.
    ShowTree::ResolvedCue rc;
    if (m_st->resolvedCue(cueId, &rc))
        for (const ShowTree::ResolvedLayer &rl : rc.layers)
            if (rl.layerId == layerId && rl.layerId != invalidId())
            {
                const QString signature = rl.target.signature();
                return openInWorkbench(cueId, invalidId(), signature) || selectTracked(cueId, signature);
            }
    return selectNode(layerId, cueId);
}

quint32 ShowTreeView::boardOpenLayer() const
{
    const QList<QTreeWidgetItem *> sel = m_tree->selectedItems();
    if (sel.size() != 1)
        return invalidId();
    const int kind = sel.first()->data(0, KindRole).toInt();
    if (kind != LayerNode && kind != TrackedLayerNode)
        return invalidId();
    return sel.first()->data(0, IdRole).toUInt();
}

QStringList ShowTreeView::cueLayerItems() const
{
    QStringList out;
    for (int i = 0; i < m_cueLayers->count(); ++i)
        out << m_cueLayers->item(i)->text();
    return out;
}

bool ShowTreeView::dropMime(quint32 cueId, quint32 layerId, const QMimeData *mime, bool separate,
                            const Target &target, bool stayOnCue, bool child)
{
    // The Library's rows stay where they are for the next drag from it, the
    // cue this drop selects included.
    const QScopedValueRollback<bool> dropping(m_libraryDropping, true);
    m_recentHeld = true;
    const auto held = qScopeGuard([this]() {
        if (currentCueId() != invalidId())
            m_usageCue = currentCueId();
    });
    m_lastDropFailure = dropRefusal(cueId, layerId, mime, target, child);
    if (!m_lastDropFailure.isEmpty() || !acceptsDrop(cueId, layerId, mime, target, child))
        return false;
    if (mime->hasFormat(QLatin1String(reusableMimeType())))
        return dropReusables(cueId, idsFromMime(mime, reusableMimeType()));
    if (mime->hasFormat(QLatin1String(blockingMimeType())))
    {
        const QList<quint32> ids = idsFromMime(mime, blockingMimeType());
        return !ids.isEmpty() && dropBlocking(cueId, ids.first());
    }
    QList<quint32> pals = idsFromMime(mime, FunctionsTreeWidget::paletteDragMimeType());
    // A target dropped: the Aim palette pointing at it (reused, or made).
    for (quint32 tid : idsFromMime(mime, targetMimeType()))
    {
        const quint32 pid = m_st->aimPaletteFor(tid);
        if (pid != QLCPalette::invalidId() && !pals.contains(pid))
            pals << pid;
    }
    const QList<quint32> groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
    const QList<quint32> fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
    const QList<quint32> sets = idsFromMime(mime, setMimeType());
    const QList<quint32> funcs = idsFromMime(mime, FunctionsTreeWidget::functionDragMimeType());
    const bool targets = !groups.isEmpty() || !fixtures.isEmpty() || !sets.isEmpty();
    bool done = false;
    if (child)
    {
        QString why;
        done = targets && dropChildLayers(cueId, layerId, groups, fixtures, sets, separate, &why);
        if (!done && !why.isEmpty())
        {
            m_lastDropFailure = tr("✕ %1").arg(why);
            m_hint->setText(m_lastDropFailure);
        }
    }
    else if (const QList<quint32> cues = formationCues(cueId, layerId, target, pals); !cues.isEmpty())
    {
        // Onto one of the selected cues: all of them, as one step (as Blocking).
        m_st->beginBatch(tr("Set Formation on %1 cues").arg(cues.count()));
        for (quint32 c : cues)
            done |= dropPalettes(c, invalidId(), pals);
        m_st->endBatch(done);
    }
    else if (!pals.isEmpty())
    {
        /* A second colour onto a layer that has one: offered, once, to step
           between them (G2's one-action path; the drop itself is as ever). */
        QList<quint32> had;
        if (const Cue *c = layerId == invalidId() ? nullptr : m_st->cue(cueId))
            if (const Layer *l = c->layer(layerId))
                if (const Look *look = l->look(KeyColour))
                    if (!look->none)
                        had = look->palettes;
        m_stepOffer = StepOffer();
        done = dropPalettes(cueId, layerId, pals, layerId == invalidId() ? target : Target());
        const QLCPalette *now = pals.count() == 1 ? m_doc->palette(pals.first()) : nullptr;
        const QLCPalette *was = had.count() == 1 ? m_doc->palette(had.first()) : nullptr;
        if (done && now != nullptr && was != nullptr && now != was && now->type() == QLCPalette::Color
            && was->type() == QLCPalette::Color && !m_st->isInlinePalette(was->id()))
        {
            m_stepOffer.cue = cueId;
            m_stepOffer.layer = layerId;
            m_stepOffer.colours = { was->id(), now->id() };
            m_hint->setText(tr("%1 → %2. <a href=\"step:offer\">Step between %3 and %2?</a>")
                                .arg(was->name().toHtmlEscaped(), now->name().toHtmlEscaped(),
                                     was->name().toHtmlEscaped()));
        }
    }
    else if (targets && layerId != invalidId())
        done = dropTargetsOnLayer(cueId, layerId, groups, fixtures, sets);
    else if (targets && !target.isEmpty())
        done = dropTargetsOnTracked(cueId, target, groups, fixtures, sets);
    else if (targets)
        done = dropTargets(cueId, groups, fixtures, separate, sets);
    else if (!funcs.isEmpty() && layerId == invalidId() && target.isEmpty())
        done = dropFunctions(cueId, funcs);
    // From the cue page the cue stays up, ready for the next drop.
    if (done && stayOnCue && !(currentKind() == CueNode && currentId() == cueId))
        selectNode(cueId);
    return done;
}

bool ShowTreeView::stepBetween(quint32 cueId, quint32 layerId, const Target &carried, const QList<quint32> &colours)
{
    if (m_st->cue(cueId) == nullptr)
    {
        m_hint->setText(tr("Select a cue or a layer in the tree first"));
        return false;
    }
    QStringList names;
    for (quint32 pid : colours)
        if (const QLCPalette *p = m_doc->palette(pid))
            names << p->name();
    m_st->beginBatch(tr("Step Between %1").arg(names.join(QStringLiteral(", "))));
    QString why;
    const Look look = m_st->stepBetweenLook(colours, QMap<QString, double>(), &why);
    bool ok = !look.key.isEmpty();
    quint32 lid = layerId;
    if (ok && lid == invalidId() && !carried.isEmpty())
        lid = m_st->addLayer(cueId, carried);         // a carried-in layer: brought in
    if (ok)
        ok = lid == invalidId() ? m_st->setCueLook(cueId, look) : m_st->setLayerLook(cueId, lid, look);
    m_st->endBatch(ok);
    m_stepOffer = StepOffer();
    if (!ok)
    {
        m_hint->setText(why.isEmpty() ? tr("Couldn't step between those.") : why);
        return false;
    }
    m_hint->setText(tr("Stepping between %1, a second each: its settings are on the layer's effect rows")
                        .arg(names.join(QStringLiteral(", "))));
    if (lid != invalidId())
        selectNode(lid, cueId);
    return true;
}

bool ShowTreeView::takeStepOffer()
{
    const StepOffer offer = m_stepOffer;
    if (offer.colours.count() < 2)
        return false;
    return stepBetween(offer.cue, offer.layer, Target(), offer.colours);
}

bool ShowTreeView::dropTargetsOnTracked(quint32 cueId, const Target &target, const QList<quint32> &groups,
                                        const QList<quint32> &fixtures, const QList<quint32> &sets)
{
    const Cue *cue = m_st->cue(cueId);
    if (cue == nullptr || target.isEmpty() || target.isOpaque())
        return false;
    // The cue's own already (a row a moment old): add to that.
    for (const Layer &l : cue->layers)
        if (l.target == target)
            return dropTargetsOnLayer(cueId, l.id, groups, fixtures, sets);
    bool adds = false;
    for (quint32 g : groups)
        adds |= !target.groups.contains(g);
    for (quint32 f : fixtures)
        adds |= !target.fixtures.contains(f);
    for (quint32 set : sets)
        adds |= !target.sets.contains(set);
    if (!adds)
        return false;

    // Brought into the cue (it takes the carried one's place and values),
    // then the groups added -- one undo step.
    Target added;
    added.groups = groups;
    added.fixtures = fixtures;
    added.sets = sets;
    m_st->beginBatch(tr("Add %1 to layer %2").arg(m_st->targetLabel(added), m_st->targetLabel(target)));
    const quint32 lid = m_st->addLayer(cueId, target);
    const bool ok = lid != invalidId() && m_st->addToLayer(cueId, lid, groups, fixtures, sets);
    m_st->endBatch(ok);
    if (!ok)
        return false;
    for (quint32 g : groups)
        noteRecent(LibGroup, g);
    selectNode(lid, cueId);
    return true;
}

QString ShowTreeView::dropHint(quint32 cueId, quint32 layerId, const QMimeData *mime, bool separate,
                               const Target &target, bool child) const
{
    const CueList *list = m_st->listOfCue(cueId);
    const Cue *cue = m_st->cue(cueId);
    if (list == nullptr || cue == nullptr)
        return QString();
    const QString cueText = m_st->cueLabel(*list, list->indexOf(cueId));
    const QList<quint32> blockings = idsFromMime(mime, blockingMimeType());
    if (!blockings.isEmpty())
    {
        const MonitorProperties *mp = m_doc->monitorProperties();
        const QString name = mp == nullptr ? QString() : mp->blockingName(blockings.first());
        const QList<quint32> sel = selectedCues();
        if (sel.count() > 1 && sel.contains(cueId))
            return tr("Blocking %1 → the %2 selected cues, and the cues after each track it")
                .arg(name).arg(sel.count());
        return tr("Blocking %1 → %2 and the cues after it, until one sets its own").arg(name, cueText);
    }
    const QList<quint32> reusables = idsFromMime(mime, reusableMimeType());
    if (!reusables.isEmpty())
    {
        QStringList layers, cues;
        for (quint32 r : reusables)
        {
            if (m_st->reusableLayer(r) != nullptr)
                layers << m_st->reusableName(r);
            else if (m_st->reusableCue(r) != nullptr)
                cues << m_st->reusableName(r);
        }
        QStringList out;
        if (!layers.isEmpty())
            out << tr("⟲ %1 → a layer in %2, linked: an edit to it is an edit to every use")
                   .arg(layers.join(QStringLiteral(", ")), cueText);
        if (!cues.isEmpty())
            out << tr("⟲ %1 → a new cue after %2, linked").arg(cues.join(QStringLiteral(", ")), cueText);
        return out.join(QStringLiteral("; "));
    }
    const QList<quint32> pals = idsFromMime(mime, FunctionsTreeWidget::paletteDragMimeType());
    if (!child && acceptsDrop(cueId, layerId, mime, target))
        if (const QList<quint32> several = formationCues(cueId, layerId, target, pals); !several.isEmpty())
            return tr("Formation %1 → the %2 selected cues").arg(paletteName(pals.last())).arg(several.count());
    const QList<quint32> stageTargets = idsFromMime(mime, targetMimeType());
    if (!stageTargets.isEmpty() && !child)
    {
        const MonitorProperties *mp = m_doc->monitorProperties();
        QStringList names;
        bool line = false;
        for (quint32 tid : stageTargets)
            if (const StageTarget *t = mp == nullptr ? nullptr : mp->stageTarget(tid))
            {
                names << t->name();
                line |= t->isLine();
            }
        const QString what = tr("Aim at %1").arg(names.join(QStringLiteral(", ")));
        QString where;
        if (layerId != invalidId())
        {
            const Layer *l = cue->layer(layerId);
            where = tr("layer %1 in %2").arg(l == nullptr ? QString()
                                                : (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name), cueText);
        }
        else if (!target.isEmpty())
            where = tr("layer %1 in %2 (sets it in this cue)").arg(m_st->targetLabel(target), cueText);
        else
            where = line ? tr("cue look on %1: one formation over its layers").arg(cueText)
                         : tr("cue look on %1").arg(cueText);
        return tr("%1 → %2").arg(what, where);
    }
    if (child)
    {
        // ⇧: a child layer -- said only where it can go.
        const Layer *l = layerId == invalidId() ? nullptr : cue->layer(layerId);
        if (l == nullptr || l->target.isOpaque())
            return tr("⇧: a child layer goes under a layer of this cue's own");
        Target t;
        t.groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
        t.fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
        t.sets = idsFromMime(mime, setMimeType());
        const QString parent = l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name;
        if (!m_st->targetContains(l->target, t))
            return tr("%1 isn't part of %2: a child layer is on part of its parent").arg(m_st->targetLabel(t), parent);
        return separate ? tr("a child layer each under %1 in %2").arg(parent, cueText)
                        : tr("a child layer on %1 under %2 in %3: it sets only what it sets").arg(
                              m_st->targetLabel(t), parent, cueText);
    }
    if (layerId == invalidId() && !target.isEmpty())
    {
        // Onto a layer carried in: it becomes this cue's own.
        if (!acceptsDrop(cueId, layerId, mime, target))
            return QString();
        const QString layerName = m_st->targetLabel(target);
        if (!pals.isEmpty())
        {
            QStringList names;
            for (quint32 p : pals)
                names << paletteName(p);
            return tr("%1 → layer %2 in %3 (sets it in this cue)")
                   .arg(names.join(QStringLiteral(" + ")), layerName, cueText);
        }
        Target t;
        t.groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
        t.fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
        t.sets = idsFromMime(mime, setMimeType());
        const QString what = t.groups.isEmpty() && t.sets.isEmpty() ? tr("these fixtures") : m_st->targetLabel(t);
        return tr("add %1 to layer %2 in %3 (brings it into this cue)").arg(what, layerName, cueText);
    }
    if (!pals.isEmpty())
    {
        QStringList names;
        for (quint32 p : pals)
            names << paletteName(p);
        const QString what = names.join(QStringLiteral(" + "));
        if (layerId != invalidId())
        {
            const Layer *l = cue->layer(layerId);
            return tr("%1 → layer %2 in %3").arg(what, l == nullptr ? QString()
                                                    : (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name),
                                                cueText);
        }
        // A cue look reaches the cue's own layers that don't set it themselves.
        const QString key = m_st->keyForPalette(pals.first());
        int reach = 0, total = 0;
        for (const Layer &l : cue->layers)
        {
            if (l.target.isOpaque())
                continue;
            ++total;
            if (l.look(key) == nullptr)
                ++reach;
        }
        return tr("%1 → cue look on %2: reaches %3 of %4 layers").arg(what, cueText).arg(reach).arg(total);
    }
    const QList<quint32> groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
    const QList<quint32> fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
    const QList<quint32> sets = idsFromMime(mime, setMimeType());
    if (!groups.isEmpty() || !fixtures.isEmpty() || !sets.isEmpty())
    {
        Target t;
        t.groups = groups;
        t.fixtures = fixtures;
        t.sets = sets;
        const QString what = groups.isEmpty() && sets.isEmpty() ? tr("these fixtures") : m_st->targetLabel(t);
        if (layerId != invalidId())
        {
            const Layer *l = cue->layer(layerId);
            // Part of it already: ⇧ would make it a child layer instead.
            const bool inside = l != nullptr && m_st->targetContains(l->target, t);
            return (inside ? tr("add %1 to layer %2 in %3 (⇧: a child layer on it)")
                           : tr("add %1 to layer %2 in %3"))
                   .arg(what, l == nullptr ? QString()
                              : (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name), cueText);
        }
        // ⌥ makes a layer of each group, a set's members each one.
        int pieces = int(groups.count()) + (fixtures.isEmpty() ? 0 : 1);
        for (quint32 set : sets)
            if (const GroupSet *gs = m_st->groupSet(set))
                pieces += int(gs->groups.count());
        if (pieces < 2)
            return tr("a new layer on %1 in %2").arg(what, cueText);
        if (separate)
            return tr("%1 new layers in %2, one for each group").arg(pieces).arg(cueText);
        return tr("one layer on %1 in %2 (⌥: a layer for each group)").arg(what, cueText);
    }
    if (!idsFromMime(mime, FunctionsTreeWidget::functionDragMimeType()).isEmpty())
        return tr("played as it is in %1").arg(cueText);
    return QString();
}

void ShowTreeView::editPalette(quint32 paletteId)
{
    // W3: docked, the Workbench's Look Editor (the page's own is away).
    if (Workbench *bench = dockedWorkbench())
        if (m_doc->palette(paletteId) != nullptr)
        {
            bench->editPalette(paletteId);
            return;
        }
    if (m_doc->palette(paletteId) == nullptr)
    {
        m_lookEditor->setPalette(QLCPalette::invalidId());
        m_lookEditor->hide();
        return;
    }
    m_lookEditor->setPalette(paletteId);
    // A named palette is shared: say so before it is changed everywhere.
    m_lookEditor->setTrialNote(m_st->isInlinePalette(paletteId)
                               ? tr("A one-off value of this cue")
                               : tr("A shared palette: changing it changes every cue and scene that uses it"));
    updateUsedBy(paletteId);
    m_lookEditor->show();
    m_paletteCue = currentCueId();
}

void ShowTreeView::closePalettePage()
{
    const bool typing = m_lookEditor->isAncestorOf(QApplication::focusWidget());
    editPalette(QLCPalette::invalidId());
    if (typing)
        m_tree->setFocus(Qt::OtherFocusReason);
}

/* On to another cue (or hit): the palette opened at the one before closes, a
   shared one or a one-off (owner's choice, 2026-12-30). Left open it took half
   of every cue's page, and a change meant for the cue in front changed every
   cue that uses it. Another layer of the same cue, a song or a list keeps it.
   A docked Workbench loads the other cue, which closes its own. */
void ShowTreeView::leavePalettePage()
{
    const quint32 cue = currentCueId();
    if (!m_lookEditor->isHidden() && cue != invalidId() && cue != m_paletteCue)
        closePalettePage();
}

void ShowTreeView::keyPressEvent(QKeyEvent *ev)
{
    /* Esc that nothing took (a rename, the command line and the filter take
       their own): back out one level. The docked Workbench first -- a
       palette opened over its page, then ↩ Show Tree -- else the Look
       Editor under the page closes. Edits stay: they are made already. */
    if (ev->key() == Qt::Key_Escape && ev->modifiers() == Qt::NoModifier && backOutOneLevel())
    {
        ev->accept();
        return;
    }
    /* Return in a field of the page: its value is in, and the keyboard goes
       back to the tree. It stayed there, and the next command typed was a cue
       called "Verse 1Steps colour Red" (2026-12-30). */
    if ((ev->key() == Qt::Key_Return || ev->key() == Qt::Key_Enter)
        && (ev->modifiers() & ~Qt::KeyboardModifiers(Qt::KeypadModifier)) == Qt::NoModifier
        && isPageField(QApplication::focusWidget()))
    {
        m_tree->setFocus(Qt::OtherFocusReason);
        ev->accept();
        return;
    }
    QWidget::keyPressEvent(ev);
}

bool ShowTreeView::isPageField(const QWidget *w) const
{
    if (w == nullptr || !m_pages->isAncestorOf(w))
        return false;
    // The editor of a cell is its list's.
    for (const QWidget *p = w->parentWidget(); p != m_pages; p = p->parentWidget())
        if (qobject_cast<const QAbstractItemView *>(p) != nullptr)
            return false;
    if (const QLineEdit *line = qobject_cast<const QLineEdit *>(w))
        return line->hasAcceptableInput();
    if (const QAbstractSpinBox *box = qobject_cast<const QAbstractSpinBox *>(w))
        return box->hasAcceptableInput();
    const QComboBox *combo = qobject_cast<const QComboBox *>(w);
    return combo != nullptr && combo->isEditable();
}

bool ShowTreeView::backOutOneLevel()
{
    // Not the Needs work filter: its bar has Show All.
    if (m_searching && !m_treeSearch->text().isEmpty())
    {
        clearTreeSearch();
        return true;
    }
    if (letGoOfTry() || letGoOfLights())
        return true;
    if (Workbench *bench = dockedWorkbench())
        return bench->backOut();
    if (m_lookEditor->isVisible())
    {
        editPalette(QLCPalette::invalidId());
        m_tree->setFocus(Qt::OtherFocusReason);
        return true;
    }
    return false;
}

quint32 ShowTreeView::editedPalette() const
{
    return m_lookEditor->isVisible() ? m_lookEditor->paletteId() : QLCPalette::invalidId();
}

void ShowTreeView::paletteEdited(quint32 paletteId, bool full)
{
    // Scenes reference palettes, so nothing re-bakes (§4): the running ones
    // re-read it, and anything showing it is told.
    if (m_doc->effectScriptRunner() != nullptr)
        m_doc->effectScriptRunner()->updateEffectParams(paletteId);
    /* Another effect picked (script, preset or WLED effect): the running
       engine is made again -- new params alone left the old script running
       until the cue was played again ("when selecting an effect .. sometimes
       it doesn't apply on selection"). */
    bool newEffect = false;
    if (const QLCPalette *p = m_doc->palette(paletteId))
        if (p->type() == QLCPalette::Effect)
        {
            const QString sig = p->scriptPath() + QLatin1Char('|') + p->effectPreset()
                                + QLatin1Char('|') + p->wledEffect();
            auto it = m_effectSignatures.find(paletteId);
            newEffect = it == m_effectSignatures.end() ? full : it.value() != sig;
            m_effectSignatures.insert(paletteId, sig);
        }
    for (Function *f : m_doc->functions())
    {
        Scene *sc = qobject_cast<Scene *>(f);
        if (sc == nullptr || !sc->palettes().contains(paletteId))
            continue;
        if (sc->isRunning() && newEffect && m_doc->effectScriptRunner() != nullptr)
            m_doc->effectScriptRunner()->syncScene(sc->id());
        if (sc->isRunning())
            sc->requestPaletteRefresh();
        if (full)
            m_doc->notifyFunctionChanged(sc->id());
    }
    m_doc->setModified();
    // An Aim look re-pointed or given other line settings: the inline Aim
    // palettes made from it for a layer's own Spread / Grouping / Cross
    // follow at the next bake (no tree change, so no undo step).
    if (full)
        if (const QLCPalette *p = m_doc->palette(paletteId))
            if (p->type() == QLCPalette::Aim && !m_st->isInlinePalette(paletteId))
                m_st->bake();
    if (full)
    {
        // Names may have changed: the rows and the Library say them.
        updateInspector();
        m_libraryTimer->start();
    }
}

const char *ShowTreeView::cueMimeType()
{
    return "application/x-qlcconsole-showtree-cues";
}

QString ShowTreeView::cueDropHint(quint32 cueId, quint32 onCueId, bool include) const
{
    if (cueId == onCueId || onCueId == invalidId())
        return QString();
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || list->indexOf(onCueId) < 0)
        return QString();           // cues move within their own list
    const QString what = m_st->cueLabel(*list, list->indexOf(cueId));
    const QString onto = m_st->cueLabel(*list, list->indexOf(onCueId));
    if (include)
    {
        // Only an include that can be made: none twice, no loop (D8).
        if (!canInclude(*list, onCueId, cueId))
            return QString();
        return tr("%1 includes %2").arg(onto, what);
    }
    // Onto a cue: its place -- after it moving down, before it moving up.
    return cuesDropHint({ cueId }, onCueId, list->indexOf(cueId) < list->indexOf(onCueId));
}

bool ShowTreeView::dropCue(quint32 cueId, quint32 onCueId, bool include)
{
    if (cueDropHint(cueId, onCueId, include).isEmpty())
        return false;
    if (include)
        return m_st->addInclude(onCueId, cueId);
    const CueList *list = m_st->listOfCue(cueId);
    return dropCues({ cueId }, onCueId, list->indexOf(cueId) < list->indexOf(onCueId));
}

QString ShowTreeView::cuesDropHint(const QList<quint32> &cueIds, quint32 onCueId, bool after, bool *refused) const
{
    if (refused != nullptr)
        *refused = false;
    const CueList *list = m_st->listOfCue(onCueId);
    if (list == nullptr || cueIds.isEmpty() || cueIds.contains(onCueId))
        return QString();
    QString why;
    const QStringList numbers = m_st->moveNumbers(cueIds, onCueId, after, &why);
    if (numbers.isEmpty())
    {
        if (refused != nullptr)
            *refused = !why.isEmpty();
        return why;
    }
    const QString what = cueIds.count() == 1 ? m_st->cueLabel(*list, list->indexOf(cueIds.first()))
                                             : tr("%1 cues").arg(cueIds.count());
    const QString onto = m_st->cueLabel(*list, list->indexOf(onCueId));
    const QString where = after ? tr("Move %1 after %2").arg(what, onto) : tr("Move %1 before %2").arg(what, onto);
    if (list->looks)
        return where;
    return tr("%1, as %2").arg(where, numbers.join(QStringLiteral(", ")));
}

bool ShowTreeView::dropCues(const QList<quint32> &cueIds, quint32 onCueId, bool after, QString *why)
{
    QString err;
    const bool ok = m_st->moveCues(cueIds, onCueId, after, &err);
    if (ok)
    {
        // The moved cues stay selected, the first one current.
        selectNode(cueIds.first());
        for (quint32 id : cueIds)
            for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
                if ((*it)->data(0, KindRole).toInt() == CueNode && (*it)->data(0, IdRole).toUInt() == id)
                    (*it)->setSelected(true);
    }
    else if (!err.isEmpty())
        m_hint->setText(err);
    if (why != nullptr)
        *why = err;
    return ok;
}

QString ShowTreeView::renumberLines(const QList<ShowTreeController::Renumbered> &plan, int most) const
{
    QStringList out;
    for (const ShowTreeController::Renumbered &r : plan.mid(0, most))
    {
        const Cue *c = m_st->cue(r.cue);
        const CueList *l = m_st->listOfCue(r.cue);
        const bool sub = l != nullptr && l->isSubCues();
        QString line = tr("%1 → %2").arg(r.from, r.to);
        if (c != nullptr && !c->name.isEmpty())
            line += QStringLiteral("  ") + c->name;
        out << (sub ? QStringLiteral("    ↳ ") + line : line);
    }
    if (plan.count() > most)
        out << tr("… and %1 more").arg(plan.count() - most);
    return out.join(QStringLiteral("\n"));
}

bool ShowTreeView::renumberLevel(quint32 cueId, int start, int step, bool ask)
{
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || list->looks)
        return false;
    if (ask)
    {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Renumber this level"));
        QFormLayout *f = new QFormLayout(&dlg);
        QLabel *intro = new QLabel(tr("Numbers the cues at %1's level 1, 2, 3… in list order (or from Start, "
                                      "in steps of Step). A point cue keeps its point under its cue's new "
                                      "number; sub-cues follow their cue.")
                                   .arg(m_st->cueLabel(*list, list->indexOf(cueId))), &dlg);
        intro->setWordWrap(true);
        f->addRow(intro);
        QSpinBox *from = new QSpinBox(&dlg);
        from->setObjectName("stRenumberStart");
        from->setRange(0, 99999);
        from->setValue(start);
        QSpinBox *by = new QSpinBox(&dlg);
        by->setObjectName("stRenumberStep");
        by->setRange(1, 1000);
        by->setValue(step);
        f->addRow(tr("Start"), from);
        f->addRow(tr("Step"), by);
        QLabel *preview = new QLabel(&dlg);
        preview->setObjectName("stRenumberPreview");
        preview->setTextFormat(Qt::PlainText);
        preview->setWordWrap(true);
        preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
        f->addRow(preview);
        QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        f->addRow(box);
        connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        auto update = [this, cueId, from, by, preview, box]() {
            QString why;
            const QList<ShowTreeController::Renumbered> plan = m_st->renumberLevelPlan(cueId, from->value(),
                                                                                       by->value(), &why);
            preview->setText(plan.isEmpty() ? why : renumberLines(plan, 12));
            box->button(QDialogButtonBox::Ok)->setEnabled(!plan.isEmpty());
        };
        connect(from, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, update);
        connect(by, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, update);
        update();
        if (dlg.exec() != QDialog::Accepted)
            return false;
        start = from->value();
        step = by->value();

        // QLab, a desk or a VC page elsewhere fires these cues by number:
        // what it knows by the old numbers now plays other cues.
        if (ShowControlListener::oscEnabled() || ShowControlListener::mscEnabled())
        {
            const QList<ShowTreeController::Renumbered> plan = m_st->renumberLevelPlan(cueId, start, step);
            if (QMessageBox::question(this, tr("Renumber this level"),
                                      tr("Show control (OSC / MSC) is listening, and fires cues by number. "
                                         "Anything sending these numbers -- QLab, a desk, a MIDI or OSC "
                                         "trigger -- will fire other cues until it is changed too:\n\n%1\n\n"
                                         "Renumber?").arg(renumberLines(plan, 20)))
                != QMessageBox::Yes)
                return false;
        }
    }
    QString why;
    const bool ok = m_st->renumberLevel(cueId, start, step, &why);
    if (ok)
    {
        selectNode(cueId);
        saySelected(QStringLiteral("renumber level") + renumberWords(1, start, step));
    }
    else if (ask && !why.isEmpty())
        QMessageBox::information(this, tr("Renumber this level"), why);
    else if (!why.isEmpty())
        m_hint->setText(why);
    return ok;
}

bool ShowTreeView::setOneOffDimmer(quint32 cueId, quint32 layerId, int percent)
{
    const quint32 pid = valuePalette(cueId, layerId, Target(), QLCPalette::Dimmer,
                                      { qBound(0, qRound(percent * 255.0 / 100.0), 255) },
                                      tr("%1%").arg(percent));
    return pid != QLCPalette::invalidId() && applyLook(cueId, layerId, Target(), m_st->lookForPalette(pid));
}

bool ShowTreeView::setOneOffColour(quint32 cueId, quint32 layerId, const QColor &colour)
{
    const quint32 pid = valuePalette(cueId, layerId, Target(), QLCPalette::Color,
                                      { QLCPalette::colorToString(colour, QColor(Qt::black)) },
                                      tr("%1-ish").arg(colour.name()));
    return pid != QLCPalette::invalidId() && applyLook(cueId, layerId, Target(), m_st->lookForPalette(pid));
}

void ShowTreeView::openDockedPicker(const QString &title, QWidget *editor, QWidget *focus,
                                   const std::function<void()> &apply, const std::function<void()> &cancel)
{
    closeDockedPicker();
    m_pickerCancel = cancel;
    m_pickerTitle->setText(title);
    editor->setParent(m_picker);
    m_pickerBody->addWidget(editor, 1);
    m_pickerApply = apply;
    m_picker->show();
    editor->show();
    if (focus != nullptr)
        focus->setFocus(Qt::OtherFocusReason);
}

void ShowTreeView::applyDockedPicker()
{
    if (!dockedPickerOpen())
        return;
    const std::function<void()> apply = m_pickerApply;
    // Applying keeps what the picker showed: nothing to put back.
    m_pickerCancel = nullptr;
    closeDockedPicker();
    if (apply)
        apply();
}

void ShowTreeView::closeDockedPicker()
{
    // Closed any way but Apply: a live preview goes back as it was.
    const std::function<void()> cancel = m_pickerCancel;
    m_pickerCancel = nullptr;
    m_pickerApply = nullptr;
    if (cancel)
        cancel();
    while (QLayoutItem *item = m_pickerBody->takeAt(0))
    {
        if (QWidget *w = item->widget())
        {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
    if (m_picker->isVisible() && m_tree != nullptr)
        m_tree->setFocus(Qt::OtherFocusReason);
    m_picker->hide();
}

bool ShowTreeView::dockedPickerOpen() const
{
    return m_picker != nullptr && !m_picker->isHidden();
}

bool ShowTreeView::lookHere(quint32 cueId, quint32 layerId, const QString &key,
                            const Target &target, Look *out) const
{
    const Cue *cue = m_st->cue(cueId);
    const CueList *list = m_st->listOfCue(cueId);
    if (cue == nullptr || list == nullptr)
        return false;
    const Look *have = nullptr;
    if (layerId != invalidId())
    {
        if (const Layer *l = cue->layer(layerId))
            have = l->look(key);
    }
    else if (target.isEmpty())
    {
        have = cue->look(key);
    }
    if (have != nullptr && !have->none)
    {
        *out = *have;
        return true;
    }
    const Target t = layerId != invalidId() && cue->layer(layerId) != nullptr
                     ? cue->layer(layerId)->target : target;
    if (t.isEmpty())
        return false;
    const QList<ResolvedCue> r = m_st->resolved(*list);
    const int at = list->indexOf(cueId);
    const ResolvedLayer *rl = at >= 0 && at < r.size() ? r.at(at).layer(t) : nullptr;
    if (rl == nullptr || !rl->values.contains(key) || rl->values.value(key).look.none)
        return false;
    *out = rl->values.value(key).look;
    return true;
}

bool ShowTreeView::setLookTiming(quint32 cueId, quint32 layerId, const QString &key, const Look &timing,
                                 const Target &target)
{
    if (isMulti(cueId, layerId))
        return forEachEdited(cueId, layerId, tr("Set how %1 fades").arg(keyLabel(key)),
                             [&](quint32 c, quint32 l) { return setLookTiming(c, l, key, timing); });
    Look look;
    if (!lookHere(cueId, layerId, key, target, &look) || look.palettes.isEmpty() || look.sameTiming(timing))
        return false;
    look.takeTiming(timing);
    return applyLook(cueId, layerId, target, look);
}

bool ShowTreeView::setEffectFades(quint32 cueId, quint32 layerId, const QString &key,
                                  int fadeIn, int fadeOut, const Target &target)
{
    if (isMulti(cueId, layerId))
        return forEachEdited(cueId, layerId, tr("Set the effect's fades"), [&](quint32 c, quint32 l) {
            return setEffectFades(c, l, key, fadeIn, fadeOut);
        });
    Look look;
    if (!isEffectKey(key) || !lookHere(cueId, layerId, key, target, &look))
        return false;
    look.fadeIn = fadeIn;
    look.fadeOut = fadeOut;
    return setLookTiming(cueId, layerId, key, look, target);
}

QString ShowTreeView::timingText(const Look &look)
{
    QStringList bits;
    if (look.delay > 0)
        bits << tr("delay %1").arg(fadeLabel(int(look.delay)));
    // An effect's own times have never been in its row's text.
    if (!isEffectKey(look.key) && look.fadeIn == Look::FadeSnap && look.fadeOut == Look::FadeSnap)
        bits << tr("at once");
    else if (!isEffectKey(look.key))
    {
        if (look.fadeIn != Look::FadeFollowCue)
            bits << tr("in %1").arg(fadeLabel(look.fadeIn));
        if (look.fadeOut != Look::FadeFollowCue)
            bits << tr("out %1").arg(fadeLabel(look.fadeOut));
    }
    if (look.fadeShape != FadeShape::Inherit)
        bits << FadeShape::label(look.fadeShape);
    return bits.join(QStringLiteral(", "));
}

void ShowTreeView::addLookTiming(QMenu *menu, quint32 cueId, quint32 layerId, const QString &key,
                                 const Target &target)
{
    Look here;
    if (key == KeyFormation || isLineParamKey(key) || !lookHere(cueId, layerId, key, target, &here)
        || here.palettes.isEmpty())
        return;
    const bool effect = isEffectKey(key);
    QMenu *fades = menu->addMenu(tr("Fade In / Out"));
    fades->setObjectName(effect ? "stEffectFades" : "stLookFades");
    fades->setToolTipsVisible(true);
    // Each item changes its own part of @a here and leaves the rest.
    auto times = [this, cueId, layerId, key, target, here](int in, int out) {
        Look t = here;
        t.fadeIn = in;
        t.fadeOut = out;
        setLookTiming(cueId, layerId, key, t, target);
    };
    const bool follow = here.fadeIn == Look::FadeFollowCue && here.fadeOut == Look::FadeFollowCue;
    const bool snap = here.fadeIn == Look::FadeSnap && here.fadeOut == Look::FadeSnap;
    QAction *a = fades->addAction(tr("With the Cue's Fades"), this,
                                  [times]() { times(Look::FadeFollowCue, Look::FadeFollowCue); });
    a->setCheckable(true);
    a->setChecked(follow);
    a->setToolTip(effect ? tr("The effect comes up over the cue's fade in and goes over its fade out.")
                         : tr("It fades in and out on the cue's times."));
    a = fades->addAction(tr("At Once"), this, [times]() { times(Look::FadeSnap, Look::FadeSnap); });
    a->setCheckable(true);
    a->setChecked(snap);
    a->setToolTip(effect ? tr("The effect starts and stops at full, whatever the cue's fades.")
                         : tr("It snaps, whatever the cue's fades."));
    auto shown = [](int ms) { return ms == Look::FadeFollowCue ? tr("the cue's") : fadeLabel(ms); };
    a = fades->addAction(follow || snap ? tr("Own Times…")
                                        : tr("Own times (%1 in, %2 out)…").arg(shown(here.fadeIn), shown(here.fadeOut)),
                         this, [this, effect, key, times, here]() {
        QWidget *box = new QWidget;
        QHBoxLayout *h = new QHBoxLayout(box);
        h->setContentsMargins(0, 0, 0, 0);
        auto spin = [box, h](const QString &label, const QString &name, int ms) {
            h->addWidget(new QLabel(label, box));
            FadeTimeSpin *sp = new FadeTimeSpin(box, tr("the cue's"));
            sp->setObjectName(name);
            sp->setSingleStep(0.5);
            sp->setMs(ms == Look::FadeFollowCue ? -1 : qMax(0, ms));
            h->addWidget(sp);
            return sp;
        };
        FadeTimeSpin *in = spin(tr("Fade in"), effect ? "stEffectFadeIn" : "stLookFadeIn", here.fadeIn);
        FadeTimeSpin *out = spin(tr("Fade out"), effect ? "stEffectFadeOut" : "stLookFadeOut", here.fadeOut);
        openDockedPicker(effect ? tr("Effect fades") : tr("%1 fades").arg(keyLabel(key)), box, in, [times, in, out]() {
            const int i = in->ms(), o = out->ms();
            times(i < 0 ? Look::FadeFollowCue : i, o < 0 ? Look::FadeFollowCue : o);
        });
    });
    a->setCheckable(true);
    a->setChecked(!follow && !snap);

    fades->addSeparator();
    a = fades->addAction(here.delay == 0 ? tr("Delay…") : tr("Delay (%1)…").arg(fadeLabel(int(here.delay))),
                         this, [this, cueId, layerId, key, target, here]() {
        FadeTimeSpin *sp = new FadeTimeSpin;
        sp->setObjectName("stLookDelay");
        sp->setSingleStep(0.5);
        sp->setMs(int(here.delay));
        openDockedPicker(tr("%1 delay").arg(keyLabel(key)), sp, sp, [this, cueId, layerId, key, target, here, sp]() {
            Look t = here;
            t.delay = uint(sp->ms());
            setLookTiming(cueId, layerId, key, t, target);
        });
    });
    a->setObjectName("stLookDelayAction");
    a->setCheckable(true);
    a->setChecked(here.delay > 0);
    a->setToolTip(tr("How long it waits after GO before it starts to fade in: the light changes, then the colour."));

    QMenu *curve = fades->addMenu(tr("Fade Curve"));
    curve->setObjectName("stLookCurve");
    curve->setToolTipsVisible(true);
    for (int shape = FadeShape::Inherit; shape <= FadeShape::EaseOut; ++shape)
    {
        a = curve->addAction(shape == FadeShape::Inherit ? tr("The Cue's") : FadeShape::label(shape), this,
                             [this, cueId, layerId, key, target, here, shape]() {
            Look t = here;
            t.fadeShape = shape;
            setLookTiming(cueId, layerId, key, t, target);
        });
        a->setIcon(ItemIcons::fadeCurveIcon(shape));
        a->setIconVisibleInMenu(true);
        a->setCheckable(true);
        a->setChecked(here.fadeShape == shape);
        a->setToolTip(shape == FadeShape::Inherit ? tr("The curve set on the cue's page.") : FadeShape::hint(shape));
    }
}

bool ShowTreeView::setEffectOwn(quint32 cueId, quint32 layerId, const QString &key,
                                const QList<quint32> &palettes, const Target &target)
{
    if (isMulti(cueId, layerId))
        return forEachEdited(cueId, layerId, tr("Set the effect's own looks"), [&](quint32 c, quint32 l) {
            return setEffectOwn(c, l, key, palettes);
        });
    const Cue *cue = m_st->cue(cueId);
    const CueList *list = m_st->listOfCue(cueId);
    if (cue == nullptr || list == nullptr)
        return false;
    const Look *have = nullptr;
    if (layerId != invalidId())
    {
        if (const Layer *l = cue->layer(layerId))
            have = l->look(key);
    }
    else if (target.isEmpty())
    {
        have = cue->look(key);
    }
    Look look;
    if (have != nullptr && !have->none)
    {
        look = *have;
    }
    else
    {
        // Inherited: take the effect as it plays here, and set it here.
        const Target t = layerId != invalidId() && cue->layer(layerId) != nullptr
                         ? cue->layer(layerId)->target : target;
        if (t.isEmpty())
            return false;
        const QList<ResolvedCue> r = m_st->resolved(*list);
        const ResolvedLayer *rl = r.at(list->indexOf(cueId)).layer(t);
        if (rl == nullptr || !rl->values.contains(key))
            return false;
        look = rl->values.value(key).look;
    }
    look.own = palettes;
    for (quint32 p : palettes)
        noteRecent(LibPalette, p);
    return applyLook(cueId, layerId, target, look);
}

bool ShowTreeView::clearAttribute(quint32 cueId, quint32 layerId, const QString &key)
{
    Look l;
    l.key = key;
    return applyLook(cueId, layerId, Target(), l);
}

bool ShowTreeView::setAttributeNone(quint32 cueId, quint32 layerId, const QString &key)
{
    Look l;
    l.key = key;
    l.none = true;
    return applyLook(cueId, layerId, Target(), l);
}

QList<QPair<quint32, quint32>> ShowTreeView::selectedLayerRefs() const
{
    QList<QPair<quint32, quint32>> out;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == LayerNode)
            out << qMakePair((*it)->data(0, CueRole).toUInt(), (*it)->data(0, IdRole).toUInt());
    return out;
}

QList<quint32> ShowTreeView::cuesForOnePage() const
{
    QList<quint32> out;
    int hits = 0;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == CueNode)
        {
            const quint32 id = (*it)->data(0, IdRole).toUInt();
            const CueList *list = m_st->listOfCue(id);
            if (list == nullptr)
                continue;
            out << id;
            hits += list->looks ? 1 : 0;
        }
    const bool oneKind = hits == 0 || hits == out.count();
    return oneKind && out.contains(currentCueId()) ? out : QList<quint32>();
}

bool ShowTreeView::setReleaseOnSelected(bool release)
{
    const QList<QPair<quint32, quint32>> refs = selectedLayerRefs();
    if (refs.isEmpty())
        return false;
    m_st->beginBatch(release ? tr("Release %1 layers").arg(refs.count()) : tr("Carry %1 layers").arg(refs.count()));
    bool any = false;
    for (const QPair<quint32, quint32> &ref : refs)
        any |= m_st->setLayerRelease(ref.first, ref.second, release);
    m_st->endBatch(any);
    return any;
}

void ShowTreeView::showMultiLayerPage(const QList<QPair<quint32, quint32>> &layers)
{
    m_multi = layers;
    m_layerReuse->setVisible(false);
    DropPage *page = static_cast<DropPage *>(m_layerPage);
    const quint32 curCue = currentCueId(), curLayer = currentId();
    page->cue = curCue;                 // drops go to all of them (applyLook)
    page->layer = curLayer;
    page->target = Target();
    clearAttributeRows();

    // Each layer as it resolves in its cue.
    QHash<quint32, QList<ResolvedCue>> byList;
    QList<const ResolvedLayer *> rls;
    QStringList names;
    QSet<quint32> cues, fixtures;
    int released = 0;
    for (const QPair<quint32, quint32> &ref : layers)
    {
        const CueList *list = m_st->listOfCue(ref.first);
        const Cue *c = m_st->cue(ref.first);
        const Layer *l = c == nullptr ? nullptr : c->layer(ref.second);
        if (list == nullptr || l == nullptr)
            continue;
        if (!byList.contains(list->id))
            byList.insert(list->id, m_st->resolved(*list));
        const ResolvedLayer *rl = byList[list->id].at(list->indexOf(ref.first)).layer(l->target);
        if (rl == nullptr)
            continue;
        rls << rl;
        cues.insert(ref.first);
        names << (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name);
        for (quint32 f : m_st->targetFixtures(l->target))
            fixtures.insert(f);
        if (l->release)
            ++released;
    }
    QString where;
    if (cues.count() == 1)
    {
        const CueList *list = m_st->listOfCue(*cues.begin());
        where = tr("in cue %1").arg(m_st->cueLabel(*list, list->indexOf(*cues.begin())));
    }
    else
        where = tr("in %1 cues").arg(cues.count());
    m_layerTitle->setText(tr("%1 layers %2 — edited together").arg(rls.count()).arg(where));
    m_layerTitle->setToolTip(QString());
    m_layerTitle->setVisible(true);
    m_layerContents->setText(tr("%1 — %n fixture(s)", "", int(fixtures.count()))
                                 .arg(names.join(QStringLiteral(" · ")).toHtmlEscaped()));
    m_layerContents->setToolTip(QString());
    m_layerContents->setVisible(true);
    // Release: all, none, or some (partly ticked); a click sets it on all.
    m_layerRelease->setVisible(true);
    m_layerThisCue->setVisible(true);
    {
        QSignalBlocker block(m_layerRelease);
        const bool mixed = released > 0 && released < rls.count();
        m_layerRelease->setTristate(mixed);
        m_layerRelease->setCheckState(mixed ? Qt::PartiallyChecked : released > 0 ? Qt::Checked : Qt::Unchecked);
    }

    QStringList keys = attributeKeys();
    for (const ResolvedLayer *rl : rls)
        for (const QString &k : rl->values.keys())
            if (!keys.contains(k))
                keys << k;
    std::sort(keys.begin(), keys.end(), keyLessThan);
    const QBrush grey = AppUtil::quietTextColor(palette());
    int row = 0;
    int section = -1;
    QStringList lacking;            // as on one layer's page: what no light in them has
    Target whole;
    for (const ResolvedLayer *rl : rls)
    {
        whole.sets << rl->target.sets;
        whole.groups << rl->target.groups;
        whole.fixtures << rl->target.fixtures;
    }
    const QList<quint32> unknown = LayerReach::unknown(m_doc, whole);
    const int lights = int(m_st->targetFixtures(whole).count());
    const bool nobodyKnows = lights > 0 && unknown.count() == lights;
    for (const QString &key : keys)
    {
        bool held = false;
        for (const ResolvedLayer *rl : rls)
            held = held || rl->values.contains(key);
        if (!held && key == KeyShutter)
            continue;
        const bool reachable = !isEffectKey(key) && attributeKeys().contains(key);
        const QList<quint32> lacks = reachable ? m_st->lookMisses(whole, key) : QList<quint32>();
        if (!held && !nobodyKnows && lights > 0 && lacks.count() == lights)
        {
            if (key != KeyPosition || !addFixedRow(row, whole, lacks, true, &section))
                lacking << key;
            continue;
        }
        QLabel *label = new QLabel(keyLabel(key), m_rowsHost);
        QWidget *titleCell = sectionTitleCell(row, key, label, section);
        QLabel *value = new QLabel(m_rowsHost);
        value->setObjectName(QStringLiteral("stRow:%1").arg(key));
        // The same on all (and from where), mixed, or none.
        int have = 0;
        bool same = true, allOwn = true;
        Look first;
        QSet<QString> origins;
        for (const ResolvedLayer *rl : rls)
        {
            if (!rl->values.contains(key))
                continue;
            const ResolvedValue &v = rl->values.value(key);
            if (have == 0)
                first = v.look;
            else if (v.look != first)
                same = false;
            ++have;
            allOwn &= v.origin == Origin::Own;
            origins.insert(originText(v));
        }
        QString text, origin;
        if (have == 0)
            text = QStringLiteral("—");
        else if (!same || have < rls.count())
            text = tr("mixed");
        else
        {
            text = isLineParamKey(key) && !first.none ? ShowTreeController::lineParamText(key, first.value)
                                                      : lookText(first);
            origin = origins.count() == 1 ? *origins.begin() : tr("from several places");
        }
        if (have > 0 && (!allOwn || text == tr("mixed")))
        {
            QPalette pal = value->palette();
            pal.setBrush(QPalette::WindowText, grey);
            value->setPalette(pal);
            QFont f = value->font();
            f.setItalic(true);
            value->setFont(f);
        }
        // Advanced (Q343): the raw value beside the palette's name.
        if (have > 0 && same && have == rls.count())
        {
            const QString raw = rawLookText(first);
            if (!raw.isEmpty())
                text = tr("%1 [%2]").arg(text, raw);
        }
        value->setText(origin.isEmpty() ? text : QStringLiteral("%1 — %2").arg(text, origin));
        value->setWordWrap(true);
        // Applies to: summed over them.
        QLabel *reach = new QLabel(m_rowsHost);
        if (!isEffectKey(key) && !isLineParamKey(key))
        {
            // Each layer's own look on its own lights; a light in two of them
            // misses it only where both do.
            QSet<quint32> got;
            for (const ResolvedLayer *rl : rls)
            {
                Look probe;
                probe.key = key;
                if (rl->values.contains(key))
                    probe = rl->values.value(key).look;
                const QList<quint32> without = m_st->lookMisses(rl->target, probe);
                for (quint32 id : m_st->targetFixtures(rl->target))
                    if (!without.contains(id))
                        got.insert(id);
            }
            QList<quint32> misses;
            for (quint32 id : m_st->targetFixtures(whole))
                if (!got.contains(id))
                    misses << id;
            bool goesBy = false;
            for (const ResolvedLayer *rl : rls)
                goesBy = goesBy || (got.isEmpty() && key == KeyPosition && !effectByTarget(m_doc, *rl).isEmpty());
            if (!misses.isEmpty())
                reach->setText(!got.isEmpty() ? LayerReach::onlySome(m_doc, whole, misses)
                               : goesBy       ? tr("used by the effect")
                               : nobodyKnows  ? tr("definition missing") : LayerReach::noneHere(key));
        }
        QToolButton *more = new QToolButton(m_rowsHost);
        more->setText(QStringLiteral("⋯"));
        more->setToolTip(tr("Set, clear or turn off %1 on all %2").arg(label->text().trimmed()).arg(rls.count()));
        connect(more, &QToolButton::clicked, this, [this, curCue, curLayer, key, more]() {
            const QPoint at = more->mapToGlobal(QPoint(0, more->height()));
            if (isLineParamKey(key))
            {
                QMenu menu(this);
                lineParamMenu(&menu, curCue, curLayer, Target(), key);
                menu.exec(at);
                return;
            }
            attributeMenu(curCue, curLayer, Target(), Target(), key, at);
        });
        m_rows->addWidget(titleCell, row, 0);
        m_rows->addWidget(value, row, 1);
        m_rows->addWidget(reach, row, 2);
        m_rows->addWidget(more, row, 4);
        m_rowText << QStringLiteral("%1 | %2 | %3").arg(label->text().trimmed(), text, origin);
        ++row;
        if (key == KeyPosition && !lacks.isEmpty())
            addFixedRow(row, whole, lacks, false);
    }
    m_bands->finish(row);
    addLackingRow(row, lacking, whole, unknown);
    m_rows->setRowStretch(row, 1);
    m_pages->setCurrentWidget(m_layerPage);
}

void ShowTreeView::slotTreeContextMenu(const QPoint &pos)
{
    if (backwashMarkMenu(pos))      // a warning's mark: its own answers
        return;
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    QMenu menu(this);
    fillTreeMenu(&menu, item);
    if (!menu.isEmpty())
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

/* A layer's own menu (the canon's kind block, docs/design/CONTEXT_MENUS.md):
   the same in the tree and on the Workbench's layer row. @a layerId invalid:
   a layer carried into the cue (@a tracked its target). */
/* How many other uses of a reusable cue a layer edit in these cues also
   changes (a reusable cue's layers are shared by every use). */
int ShowTreeView::otherUsesOfReusableCues(const QList<quint32> &cueIds) const
{
    QSet<quint32> seen;
    int others = 0;
    for (quint32 cueId : cueIds)
    {
        const Cue *c = m_st->cue(cueId);
        if (c == nullptr || c->reusable == invalidId() || seen.contains(c->reusable))
            continue;
        seen.insert(c->reusable);
        others += qMax(0, int(m_st->reusableUses(c->reusable).count()) - 1);
    }
    return others;
}

void ShowTreeView::fillLayerMenu(ContextMenu &menu, quint32 cueId, quint32 layerId, const Target &tracked,
                                 const LayerMenuPlace &place)
{
    const Cue *cue = m_st->cue(cueId);
    const CueList *list = m_st->listOfCue(cueId);
    const Layer *own = (cue != nullptr && layerId != invalidId()) ? cue->layer(layerId) : nullptr;
    if (cue == nullptr || (own == nullptr && tracked.isEmpty()))
        return;
    const Target t = own != nullptr ? own->target : tracked;
    const bool design = m_doc->mode() == Doc::Design;
    // Several selected: only what acts on all of them (the "N Selected
    // Layers" menu above has the rest), never an item that quietly does
    // just the clicked one.
    const bool one = place.count <= 1;
    if (!one)
    {
        const int n = place.ownRefs.isEmpty() ? place.count : place.ownRefs.count();
        if (place.open)
            menu.add(ContextMenu::Open, tr("Open in Workbench"), place.open, QStringLiteral("ctxOpenLayer"))
                ->setToolTip(tr("The cue in the Workbench, on this layer"));
        if (place.cut)
            menu.add(ContextMenu::Edit, tr("Cut %1 Layers").arg(n), place.cut, QStringLiteral("stCutLayer"))
                ->setShortcut(QKeySequence::Cut);
        if (place.copy)
            menu.add(ContextMenu::Edit, tr("Copy %1 Layers").arg(n), place.copy, QStringLiteral("stCopyLayer"))
                ->setShortcut(QKeySequence::Copy);
        if (place.paste)
        {
            const bool cueClip = !m_commander->clipboard.cues.isEmpty();
            QAction *paste = menu.add(ContextMenu::Edit,
                                      cueClip ? tr("Paste After This Cue")
                                              : (m_commander->clipboard.cut ? tr("Move Here, After This Layer")
                                                                            : tr("Paste After This Layer")),
                                      place.paste, QStringLiteral("stPasteHere"));
            paste->setShortcut(QKeySequence::Paste);
            paste->setEnabled(!m_commander->clipboard.isEmpty());
        }
        if (place.duplicate)
            menu.add(ContextMenu::Edit, tr("Duplicate the Cue"), place.duplicate, QStringLiteral("stDuplicateLayer"))
                ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
        if (place.remove)
            menu.add(ContextMenu::Remove, tr("Delete %1 Layers").arg(n), place.remove, QStringLiteral("stDeleteLayer"))
                ->setToolTip(tr("Take them out of their cues (one undo step)"));
        // Release and Untrack on the whole selection: the same two items as
        // for one layer. Release says when only some are released; Untrack
        // is for carried-in rows only, so a mix with a layer set in its
        // cue turns it off with the reason.
        if (!place.ownRefs.isEmpty() || !place.carried.isEmpty())
        {
            const QList<QPair<quint32, quint32>> own = place.ownRefs;
            const QList<QPair<quint32, Target>> carried = place.carried;
            const int total = own.count() + carried.count();
            // Each layer's own list: a hit's has no Release or Untrack.
            bool lists = true;
            QList<quint32> cueIds;
            for (const QPair<quint32, quint32> &ref : own)
                cueIds << ref.first;
            for (const QPair<quint32, Target> &c : carried)
                cueIds << c.first;
            for (quint32 cid : cueIds)
            {
                const CueList *cl = m_st->listOfCue(cid);
                lists = lists && cl != nullptr && !cl->looks;
            }
            const int others = otherUsesOfReusableCues(cueIds);
            int released = 0;
            for (const QPair<quint32, quint32> &ref : own)
                if (const Cue *oc = m_st->cue(ref.first))
                    if (const Layer *ol = oc->layer(ref.second))
                        released += ol->release ? 1 : 0;
            const bool allOn = carried.isEmpty() && released == own.count();
            QString text = tr("Release After This Cue (%1 Layers)").arg(total);
            if (released > 0 && !allOn)
                text += tr(" — %1 of %2 released").arg(released).arg(total);
            if (others > 0)
                text += tr(" — also changes %n other use(s)", "", others);
            QAction *rel = menu.add(ContextMenu::Place, text, std::function<void()>(),
                                    QStringLiteral("stLayerReleaseMenu"));
            rel->setEnabled(lists);
            rel->setCheckable(true);
            rel->setChecked(allOn);
            rel->setToolTip(tr("Each layer plays in its cue, then lets go. Ticked when all are released: "
                               "choose it again to carry them on."));
            connect(rel, &QAction::triggered, this, [this, own, carried, allOn, total]() {
                const bool want = !allOn;
                m_st->beginBatch(want ? tr("Release %1 layers").arg(total) : tr("Carry %1 layers").arg(total));
                bool any = false;
                for (const QPair<quint32, quint32> &ref : own)
                    any |= m_st->setLayerRelease(ref.first, ref.second, want);
                for (const QPair<quint32, Target> &c : carried)
                    any |= m_st->setTargetRelease(c.first, c.second, want);
                m_st->endBatch(any);
            });
            if (!carried.isEmpty() || !own.isEmpty())
            {
                QAction *un = menu.add(ContextMenu::Place, tr("Untrack From This Cue (%1 Layers)").arg(total),
                                       [this, carried]() {
                    QString why;
                    if (!m_st->untrackLayers(carried, &why))
                        QMessageBox::information(this, tr("Untrack from this cue"), why);
                }, QStringLiteral("stUntrackLayer"));
                bool ok = own.isEmpty() && lists;
                QString why = !lists ? tr("A hit has no Release or Untrack.")
                                     : tr("%1 of the selected layers are set in their own cue: Untrack is for layers "
                                          "carried in from an earlier cue (grey rows).").arg(own.count());
                if (ok)
                    for (const QPair<quint32, Target> &c : carried)
                    {
                        const ShowTreeController::UntrackPlan plan = m_st->untrackPlan(c.first, c.second);
                        if (!plan.ok)
                        {
                            ok = false;
                            why = plan.why;
                            break;
                        }
                    }
                un->setEnabled(ok);
                un->setToolTip(ok ? tr("None of them reaches its cue: the cue each comes from gets the Release "
                                       "(one undo step)")
                                  : why);
            }
        }
        return;
    }

    /* ---- This place: how the layer ends (Q222). Release After This Cue:
       it plays here, then lets go. Untrack From This Cue (a carried-in row
       only): it never reaches this cue -- the cue it comes from gets the
       Release. Several grey rows selected: both act on all of them. ---- */
    if (list != nullptr && !list->looks)
    {
        const QList<QPair<quint32, Target>> carried = own == nullptr && place.carried.count() > 1
                                                      ? place.carried : QList<QPair<quint32, Target>>();
        const QString what = carried.isEmpty() ? QString() : tr(" (%1 Layers)").arg(carried.count());
        const int others = otherUsesOfReusableCues({ cueId });
        QAction *rel = menu.add(ContextMenu::Place,
                                tr("Release After This Cue") + what
                                    + (others > 0 ? tr(" — also changes %n other use(s)", "", others) : QString()),
                                std::function<void()>(), QStringLiteral("stLayerReleaseMenu"));
        rel->setToolTip(tr("The layer plays in this cue, then lets go: the next cue starts without it "
                           "(back to the base cue, else dark)"));
        if (own != nullptr)
        {
            // The layer's own row: a tick, on or off again.
            rel->setCheckable(true);
            rel->setChecked(own->release);
            connect(rel, &QAction::toggled, this, [this, cueId, layerId](bool on) {
                setLayerReleaseIn(cueId, layerId, Target(), on);
            });
        }
        else if (carried.isEmpty())
        {
            // A grey row: made this cue's own, with Release.
            connect(rel, &QAction::triggered, this, [this, cueId, t]() {
                setLayerReleaseIn(cueId, invalidId(), t, true);
            });
        }
        else
        {
            connect(rel, &QAction::triggered, this, [this, carried]() {
                m_st->beginBatch(tr("Release %1 layers").arg(carried.count()));
                bool any = false;
                for (const QPair<quint32, Target> &c : carried)
                    any |= m_st->setTargetRelease(c.first, c.second, true);
                m_st->endBatch(any);
            });
        }
        if (own == nullptr)
        {
            ShowTreeController::UntrackPlan plan;
            for (const QPair<quint32, Target> &c : carried.isEmpty() ? QList<QPair<quint32, Target>>({ qMakePair(cueId, t) })
                                                                       : carried)
            {
                plan = m_st->untrackPlan(c.first, c.second);
                if (plan.ok)
                    break;
            }
            const QList<QPair<quint32, Target>> refs = carried.isEmpty()
                                                       ? QList<QPair<quint32, Target>>({ qMakePair(cueId, t) }) : carried;
            QAction *un = menu.add(ContextMenu::Place, tr("Untrack From This Cue") + what, [this, refs]() {
                QString why;
                if (!m_st->untrackLayers(refs, &why))
                    QMessageBox::information(this, tr("Untrack from this cue"), why);
            }, QStringLiteral("stUntrackLayer"));
            un->setEnabled(plan.ok);
            QString carrier;
            if (plan.ok)
                if (const CueList *cl = m_st->listOfCue(plan.carrier))
                    carrier = m_st->cueLabel(*cl, cl->indexOf(plan.carrier));
            un->setToolTip(plan.ok ? tr("The layer never reaches this cue: %1 gets the Release, so this cue and "
                                        "the ones after start without it").arg(carrier)
                                   : plan.why);
            // Back to where it was set.
            const ShowTreeController::TrackSpan span = m_st->trackSpan(cueId, t);
            if (span.setIn != invalidId())
                if (const CueList *sl = m_st->listOfCue(span.setIn))
                {
                    const quint32 origin = span.setIn;
                    menu.add(ContextMenu::Place, tr("Go to %1").arg(m_st->cueLabel(*sl, sl->indexOf(origin))),
                             [this, origin]() { selectNode(origin); }, QStringLiteral("stGoToOrigin"))
                        ->setToolTip(tr("The cue that sets this layer"));
                }
        }
    }

    /* ---- This place: a layer carried in can be brought into the cue as it
       is, or start here instead of in the cue that sets it ---- */
    if (own == nullptr && list != nullptr && !list->looks && !list->isSubCues())
    {
        const ShowTreeController::TrackOp bring = m_st->bringIntoPlan(cueId, t);
        QAction *bi = menu.add(ContextMenu::Place, tr("Bring Into This Cue"), [this, cueId, t]() {
            QString why;
            if (!bringIntoCue(cueId, t, &why))
                QMessageBox::information(this, tr("Bring into this cue"), why);
        }, QStringLiteral("stBringIntoCue"));
        bi->setEnabled(bring.ok);
        bi->setToolTip(bring.ok ? tr("This cue holds the layer with the values it carries in: nothing "
                                     "changes on stage, and the cues after it track from here")
                                : bring.why);
        const ShowTreeController::TrackOp start = m_st->startHerePlan(cueId, t);
        QAction *sh = menu.add(ContextMenu::Place, tr("Start Here Instead"), [this, cueId, t]() {
            QString why;
            if (!startHereInstead(cueId, t, true, &why) && !why.isEmpty())
                QMessageBox::information(this, tr("Start here instead"), why);
        }, QStringLiteral("stStartHere"));
        sh->setEnabled(start.ok);
        sh->setToolTip(start.ok ? startHereSentence(cueId, t) + QStringLiteral(".") : start.why);
    }

    /* ---- 1. Open: a function played as it is in its own editor (W0: first),
       the layer in the Workbench ---- */
    const quint32 fid = t.isOpaque() ? t.function : invalidId();
    const Function *f = m_doc->function(fid);
    if (f != nullptr)
        menu.add(ContextMenu::Open, tr("Open “%1”…").arg(f->name()), [this, fid]() { openFunction(fid); },
                 QStringLiteral("stOpenFunction"))
            ->setToolTip(tr("In the Workbench, in its own editor (↩ comes back)"));
    if (place.open)
        menu.add(ContextMenu::Open, tr("Open in Workbench"), place.open, QStringLiteral("ctxOpenLayer"))
            ->setToolTip(tr("The cue in the Workbench, on this layer"));
    if (f != nullptr)
    {
        // W5: a raw scene can become palettes.
        const Scene *raw = qobject_cast<const Scene *>(f);
        if (raw != nullptr && !raw->values().isEmpty())
        {
            const ShowTreeController::CapturePlan plan = m_st->planCapture(fid);
            QAction *cap = menu.add(ContextMenu::Kind, tr("Capture into Palettes…"),
                                    [this, fid]() { captureIntoPalettes(fid); }, QStringLiteral("stCaptureLayer"));
            cap->setEnabled(plan.ok && design);
            cap->setToolTip(plan.ok ? tr("Its values as layers of palettes, checked channel for channel; the "
                                         "scene is kept")
                                    : plan.why);
        }
    }

    /* ---- 2. What a layer does ---- */
    {
        const quint32 ownId = own != nullptr ? layerId : invalidId();
        const Target carried = own != nullptr ? Target() : t;
        QAction *again = menu.add(ContextMenu::Kind, tr("Replay This Layer"), [this, cueId, ownId, carried]() {
            replayNode(cueId, ownId, carried);
        }, QStringLiteral("stReplay"));
        again->setEnabled(design);
        again->setToolTip(replayTip(design, true));
    }
    // "Why is this on?" about the layer's first light: in Layer Tools where
    // there is one (UX-80, the menu stays short).
    const QList<quint32> lit = t.isEmpty() || t.isOpaque() ? QList<quint32>() : m_st->targetFixtures(t);
    if (!lit.isEmpty() && own == nullptr)
    {
        const quint32 first = lit.first();
        menu.add(ContextMenu::Kind, WhyOnPanel::actionText(), [this, first]() {
            WhyOnPanel::showFor(m_doc, first, 0xFFFFFFFF, this, QCursor::pos());
        }, QStringLiteral("stWhyOn"));
    }
    if (own != nullptr)
    {
        if (!own->target.isOpaque())
        {
            const Target dt = own->target;
            menu.add(ContextMenu::Kind, tr("Design Effect…"), [this, cueId, layerId, dt]() {
                designEffectOnLayer(cueId, layerId, dt);        // Q263: the docked pane
            }, QStringLiteral("stDesignEffectLayer"));
        }
        /* How the layer is built (split, children, parts, detach) is one
           Layer Tools submenu: the menu stays short (UX-80). */
        QMenu *structure = menu.addMenu(ContextMenu::Kind, tr("Layer Tools"), QStringLiteral("stStructure"));
        if (!lit.isEmpty())
        {
            const quint32 first = lit.first();
            structure->addAction(WhyOnPanel::actionText(), this, [this, first]() {
                WhyOnPanel::showFor(m_doc, first, 0xFFFFFFFF, this, QCursor::pos());
            })->setObjectName(QStringLiteral("stWhyOn"));
        }
        /* Focus this cue (docs/design/FOCUS_REFINE_DESIGN.md): this cue's own
           values from the stage, on the controller, starting on this layer. */
        QAction *refine = structure->addAction(tr("Focus This Cue…"), this, [this, cueId, layerId]() {
            RefinePanel::open(m_doc, window(), cueId, layerId);
        });
        refine->setObjectName(QStringLiteral("stRefineLayer"));
        FocusMenu::setAvailable(refine, FocusMenu::focusCueBlocked(m_doc),
                                tr("Move, zoom, focus and recolour this cue from the stage with the "
                                   "controller: the layer as a whole, or one fixture as an exception"));
        QAction *split = structure->addAction(tr("Split Layer (One per Group)"), this, [this, cueId, layerId]() {
            QString why;
            if (!splitLayer(cueId, layerId, &why))
                QMessageBox::information(this, tr("Split layer"), why);
        });
        split->setObjectName(QStringLiteral("stSplitLayer"));
        split->setEnabled(own->pieces().count() > 1);
        split->setToolTip(tr("One layer per group (and one on its fixtures), each with these looks; "
                             "it keeps tracking as before"));
        QAction *asOne = structure->addAction(tr("Make This Layer One Fixture Group"), this,
                                              [this, cueId, layerId]() { collapseLayer(cueId, layerId); });
        asOne->setObjectName(QStringLiteral("stCollapseLayer"));
        asOne->setEnabled(!own->target.isOpaque()
                          && own->target.groups.count() + own->target.fixtures.count() + own->target.sets.count() > 1);
        asOne->setToolTip(tr("Everything this layer lights becomes one fixture group, and the layer uses it. "
                             "Its looks stay as they are"));
        // A child layer (§3.5) on part of it: a member of its set, a group
        // inside it, or what the Library has selected.
        if (!own->target.isOpaque())
        {
            QMenu *childMenu = structure->addMenu(tr("Add Child Layer"));
            childMenu->setObjectName(QStringLiteral("stAddChild"));
            QList<FixtureGroup *> inside;
            for (FixtureGroup *g : m_doc->fixtureGroups())
            {
                Target gt;
                gt.groups << g->id();
                if (!(gt == own->target) && m_st->targetContains(own->target, gt))
                    inside << g;
            }
            std::sort(inside.begin(), inside.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
                return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
            });
            for (FixtureGroup *g : inside)
            {
                const quint32 gid = g->id();
                childMenu->addAction(g->name(), this, [this, cueId, layerId, gid]() {
                    QString why;
                    if (!dropChildLayers(cueId, layerId, { gid }, {}, {}, false, &why))
                        QMessageBox::information(this, tr("Add child layer"), why);
                });
            }
            childMenu->addSeparator();
            childMenu->addAction(tr("The Library's Selection"), this, [this, cueId, layerId]() {
                QList<quint32> groups, fixtures, sets;
                for (QTreeWidgetItem *it : m_library->selectedItems())
                {
                    const int k = it->data(0, KindRole).toInt();
                    const quint32 id = it->data(0, IdRole).toUInt();
                    if (k == LibGroup && !groups.contains(id))
                        groups << id;
                    else if (k == LibFixture && !fixtures.contains(id))
                        fixtures << id;
                    else if (const quint32 set = setOfRow(it); set != invalidId() && !sets.contains(set))
                        sets << set;
                }
                QString why = tr("Select groups in the Library first.");
                if (!dropChildLayers(cueId, layerId, groups, fixtures, sets, false, &why))
                    QMessageBox::information(this, tr("Add child layer"), why);
            });
        }
        // A layer on several groups can lose one (never its last).
        if (!own->target.isOpaque() && own->target.groups.count() + own->target.fixtures.count() > 1)
        {
            QMenu *from = structure->addMenu(tr("Remove from Layer"));
            from->setObjectName(QStringLiteral("stRemoveFromLayer"));
            for (quint32 g : own->target.groups)
            {
                Target one;
                one.groups << g;
                from->addAction(m_st->targetLabel(one), this, [this, cueId, layerId, g]() {
                    m_st->removeGroupFromLayer(cueId, layerId, g);
                });
            }
            for (quint32 f : own->target.fixtures)
            {
                Target one;
                one.fixtures << f;
                from->addAction(m_st->targetLabel(one), this, [this, cueId, layerId, f]() {
                    m_st->removeFixtureFromLayer(cueId, layerId, f);
                });
            }
        }
        structure->addAction(tr("Detach to Plain Scene"), this, [this, cueId, layerId]() {
            m_st->detachLayer(cueId, layerId);
        })->setObjectName(QStringLiteral("stDetachLayer"));
        {
            // PWR-12: I meant it, taken back.
            QMenu *staging = new QMenu(menu.menu());
            backwashLayerMenu(staging, cueId, layerId);
            for (QAction *a : staging->actions())
                menu.add(ContextMenu::Kind, a);
        }

        /* ---- 4. Reusable, or this use unlinked (P4) ---- */
        if (own->reusable != invalidId())
            menu.add(ContextMenu::Organise, tr("Unlink Here (a Copy of Its Own)"), [this, cueId, layerId]() {
                m_st->unlinkLayer(cueId, layerId);
            }, QStringLiteral("stUnlinkLayer"));
        else if (own->parent == invalidId() && cue->reusable == invalidId())
            menu.add(ContextMenu::Organise, tr("Make Reusable…"), [this, cueId, layerId]() {
                selectNode(layerId, cueId);
                reuseLinkActivated(QStringLiteral("make"));
            }, QStringLiteral("stMakeLayerReusable"));

        /* ---- 7. Clipboard, a copy, its name ---- */
        QMenu *clip = menu.addMenu(ContextMenu::Edit, tr("Clipboard"), QStringLiteral("stClipboard"));
        if (place.cut)
            clip->addAction(tr("Cut"), QKeySequence::Cut, this, place.cut)->setObjectName(QStringLiteral("stCutLayer"));
        if (place.copy)
            clip->addAction(tr("Copy"), QKeySequence::Copy, this, place.copy)->setObjectName(QStringLiteral("stCopyLayer"));
        // Paste and Duplicate stay at the top level: they are the ones used most.
        if (place.paste)
        {
            const bool cueClip = !m_commander->clipboard.cues.isEmpty();
            QAction *paste = menu.add(ContextMenu::Edit,
                                      cueClip ? tr("Paste After This Cue")
                                              : (m_commander->clipboard.cut ? tr("Move Here, After This Layer")
                                                                            : tr("Paste After This Layer")),
                                      place.paste, QStringLiteral("stPasteHere"));
            paste->setShortcut(QKeySequence::Paste);
            paste->setEnabled(!m_commander->clipboard.isEmpty());
        }
        if (place.duplicate)
            menu.add(ContextMenu::Edit, tr("Duplicate the Cue"), place.duplicate, QStringLiteral("stDuplicateLayer"))
                ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
        const QString name = own->name;
        menu.add(ContextMenu::Edit, tr("Rename…"), [this, layerId, name]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Rename layer"), tr("Name"),
                                                    QLineEdit::Normal, name, &ok);
            if (ok)
                m_st->renameNode(layerId, n.trimmed());
        }, QStringLiteral("stRenameLayer"));

        /* ---- 8. Delete, last ---- */
        if (place.remove)
            menu.add(ContextMenu::Remove, tr("Delete Layer"), place.remove, QStringLiteral("stDeleteLayer"))
                ->setToolTip(tr("Take it out of this cue (one undo step)"));
    }
}

/* The tree's right-click (laid out by the canon, docs/design/CONTEXT_MENUS.md):
   what this place makes -- + Cue, + Hit, + Sub-cue -- on top, then the
   clicked node's own menu: a cue, a hit, a layer, a cue list, a production. */
void ShowTreeView::fillTreeMenu(QMenu *out, QTreeWidgetItem *item)
{
    ContextMenu menu(out);
    out->setToolTipsVisible(true);
    // + Production where it applies: on a production, or on empty space (Q93).
    if (item == nullptr || item->data(0, KindRole).toInt() == ProductionNode)
        menu.add(ContextMenu::Place, tr("+ Production…"), [this]() { slotNewProduction(); });
    // Q154: a hit for everywhere lives at the top of the tree.
    if (item == nullptr && !m_st->productions().isEmpty())
        menu.add(ContextMenu::Place, tr("+ Hit for Everywhere"), [this]() { newHit(true); },
                 QStringLiteral("stNewGlobalHit"));
    if (item == nullptr)
        return;

    // A right-click in a selection keeps it (Merge works on it).
    if (item->isSelected())
        m_tree->setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
    else
        m_tree->setCurrentItem(item, 0, kSelectOnly);
    const int kind = item->data(0, KindRole).toInt();
    const bool inLooks = selectionInLooks();
    const quint32 id = item->data(0, IdRole).toUInt();

    /* ---- This place: what can be made here ---- */
    /* On a cue or layer all four creators apply: one New submenu (UX-80). */
    if (kind == MoveNode)
    {
        fillMoveMenu(menu, item);
        return;
    }
    const bool onCueOrLayer = (kind == CueNode || kind == LayerNode || kind == TrackedLayerNode) && !inLooks;
    QMenu *newMenu = onCueOrLayer ? menu.addMenu(ContextMenu::Place, tr("New"), QStringLiteral("stNewMenu")) : nullptr;
    auto addNew = [&](const QString &text, const std::function<void()> &fn,
                      const QString &name = QString()) -> QAction * {
        if (newMenu == nullptr)
            return menu.add(ContextMenu::Place, text, fn, name);
        QAction *a = newMenu->addAction(text, this, fn);
        if (!name.isEmpty())
            a->setObjectName(name);
        return a;
    };
    addNew(tr("+ Cue List…"), [this]() { slotNewCueList(); });
    {
        // R3: busking hits, beside the cue lists; Q154: made where it is to
        // fire -- for this cue, this list, the production.
        const bool onCue = (kind == CueNode || kind == LayerNode || kind == TrackedLayerNode) && !inLooks;
        const bool onList = (kind == ListNode || kind == SectionNode) && !inLooks;
        addNew(onCue ? tr("+ Hit for This Cue") : onList ? tr("+ Hit for This List") : tr("+ Hit"),
               [this]() { newHit(); }, QStringLiteral("stNewLook"));
    }
    if (kind != ProductionNode && !inLooks)
        addNew(tr("+ Cue"), [this]() { slotNewCue(); })->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    if ((kind == CueNode || kind == LayerNode || kind == TrackedLayerNode) && !inLooks)
        addNew(tr("+ Sub-cue"), [this]() { newSubCue(); }, QStringLiteral("stNewSubCueMenu"));
    if (kind == CueNode || kind == LayerNode || kind == TrackedLayerNode)
    {
        // The toolbar's + Layer: on what is picked in the Library.
        QAction *a = addNew(tr("+ Layer"), [this]() { addLayersFromLibrary(false); }, QStringLiteral("stNewLayerMenu"));
        bool picked = false;
        for (QTreeWidgetItem *row : m_library->selectedItems())
        {
            const int k = row->data(0, KindRole).toInt();
            picked |= k == LibGroup || k == LibFixture || k == LibSet || k == LibStage;
        }
        a->setEnabled(picked);
        a->setToolTip(picked ? tr("One layer in this cue on what is selected in the Library")
                             : tr("Select a group or some lights in the Library first, or drag them onto the cue"));
        if (newMenu != nullptr)
            newMenu->setToolTipsVisible(true);
    }
    if (inLooks && kind != CueNode && kind != LayerNode)
    {
        const quint32 listId = currentListId();
        const QString folder = currentLookFolder();
        menu.add(ContextMenu::Place, tr("New Folder…"), [this, listId, folder]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("New folder"), tr("Folder name"), QLineEdit::Normal,
                                                    QString(), &ok);
            if (ok && !n.trimmed().isEmpty())
                m_st->addLookFolder(listId, folder.isEmpty() ? n.trimmed() : folder + QLatin1Char('/') + n.trimmed());
        }, QStringLiteral("stNewLookFolder"));
    }
    // Several layers: the edits act on all of them, one step each.
    const QList<QPair<quint32, quint32>> selRefs = selectedLayerRefs();
    if (kind == LayerNode && selRefs.count() > 1 && item->isSelected())
    {
        QMenu *several = menu.addMenu(ContextMenu::Place, tr("%1 Selected Layers").arg(selRefs.count()),
                                      QStringLiteral("stSeveralLayers"));
        several->addAction(tr("Release After This Cue"), this, [this]() { setReleaseOnSelected(true); });
        several->addAction(tr("Clear Release"), this, [this]() { setReleaseOnSelected(false); });
        QMenu *set = several->addMenu(tr("Set Look"));
        QMenu *clear = several->addMenu(tr("Clear Look"));
        const QPair<quint32, quint32> cur(item->data(0, CueRole).toUInt(), id);
        QHash<QString, QMenu *> kinds;
        QList<QLCPalette *> pals = m_doc->palettes();
        std::sort(pals.begin(), pals.end(), [](const QLCPalette *a, const QLCPalette *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        for (const QString &k : attributeKeys())
        {
            if (k != KeyShutter)        // cleared here, not set (UX-87)
                kinds.insert(k, set->addMenu(keyLabel(k)));
            clear->addAction(keyLabel(k), this, [this, cur, k]() {
                m_multi = selectedLayerRefs();
                clearAttribute(cur.first, cur.second, k);
            });
        }
        for (QLCPalette *p : pals)
        {
            if (m_st->isInlinePalette(p->id()))
                continue;
            QMenu *m = kinds.value(m_st->keyForPalette(p->id()));
            if (m == nullptr)
                continue;
            const quint32 pid = p->id();
            m->addAction(p->name(), this, [this, cur, pid]() {
                m_multi = selectedLayerRefs();
                dropPalettes(cur.first, cur.second, { pid });
            });
        }
        several->addAction(tr("Split Each (One Layer per Group)"), this, [this, selRefs]() {
            m_st->beginBatch(tr("Split %1 layers").arg(selRefs.count()));
            bool any = false;
            for (const QPair<quint32, quint32> &ref : selRefs)
                any |= m_st->splitLayer(ref.first, ref.second);
            m_st->endBatch(any);
        });
    }
    if (kind == LayerNode)
    {
        // Merge works on the layers selected in the tree.
        quint32 selCue = invalidId();
        const QList<quint32> sel = selectedLayers(&selCue);
        QAction *merge = menu.add(ContextMenu::Place, sel.count() > 1 ? tr("Merge %1 Layers").arg(sel.count())
                                                                      : tr("Merge Layers (Select Several)"),
                                  [this, selCue, sel]() {
            QString why;
            if (mergeLayers(selCue, sel, &why) == invalidId())
                QMessageBox::information(this, tr("Merge layers"), why);
        }, QStringLiteral("stMergeLayers"));
        merge->setEnabled(sel.count() > 1);
    }

    /* ---- The node's own menu ---- */
    // Fire it from a MIDI or OSC control (the Control Map): GO on a list, a
    // jump to a cue, a hit. Not on a sub-cue: its cue's GO plays it.
    // The dialog offers the place right-clicked and the ones around it
    // (Q295): a hit works at its own place by default; a GO on a list or a
    // jump to a cue everywhere (it brings that place live).
    auto learn = [this, &menu](const ControlMap::Target &target, const ControlMap::Place &where) {
        QMenu *staging = new QMenu(menu.menu());
        if (QAction *a = ControlLearnDialog::addTo(staging, m_doc, target, this, where))
            menu.add(ContextMenu::Kind, a);
    };
    if (kind == LayerNode || kind == TrackedLayerNode)
    {
        const quint32 cueId = item->data(0, CueRole).toUInt();
        const Target tracked = kind == TrackedLayerNode
                               ? carriedTarget(cueId, item->data(0, TargetRole).toString()) : Target();
        LayerMenuPlace place;
        place.open = [this]() { openSelectionInWorkbench(); };
        if (item->isSelected())
        {
            // Everything selected: own layers and grey (carried-in) rows,
            // across cues. Release and Untrack act on all of them.
            place.ownRefs = selectedLayerRefs();
            for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
                if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == TrackedLayerNode)
                {
                    const quint32 c = (*it)->data(0, CueRole).toUInt();
                    const Target ct = carriedTarget(c, (*it)->data(0, TargetRole).toString());
                    if (!ct.isEmpty())
                        place.carried << qMakePair(c, ct);
                }
            const int total = place.ownRefs.count() + place.carried.count();
            if (kind == LayerNode || !place.ownRefs.isEmpty())
                place.count = qMax(1, total);
        }
        if (kind == LayerNode)
        {
            place.cut = [this]() { cutSelection(); };
            place.copy = [this]() { copySelection(); };
            place.paste = [this]() { pasteClipboard(); };
            place.duplicate = [this]() { duplicateOrAddCue(); };
            place.remove = [this]() { slotDelete(); };
        }
        fillLayerMenu(menu, cueId, kind == LayerNode ? id : invalidId(), tracked, place);
        return;
    }
    if (kind == CueNode)
    {
        const quint32 cueId = id;
        const CueList *list = m_st->listOfCue(cueId);
        const int at = list == nullptr ? -1 : list->indexOf(cueId);
        QList<quint32> cues = item->isSelected() ? selectedCues() : QList<quint32>();
        if (!cues.contains(cueId))
            cues = { cueId };
        const bool hit = inLooks;
        const QString what = cues.count() == 1 ? QString()
                                               : hit ? tr(" (%1 Hits)").arg(cues.count())
                                                     : tr(" (%1 Cues)").arg(cues.count());
        const bool sub = m_st->isSubCue(cueId);

        menu.add(ContextMenu::Open, tr("Open in Workbench"), [this]() { openSelectionInWorkbench(); },
                 QStringLiteral("stOpenWorkbenchMenu"));
        // The one right-clicked, however many are selected.
        if (cues.count() == 1)
        {
            const bool design = !m_doc->isLocked();
            QAction *again = menu.add(ContextMenu::Kind, tr("Replay"), [this, cueId]() { replayNode(cueId); },
                                      QStringLiteral("stReplay"));
            again->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
            again->setEnabled(design);
            again->setToolTip(replayTip(design, false));
        }
        if (list != nullptr && !list->isSubCues())
            learn(list->looks ? ControlMap::hit(cueId) : ControlMap::cue(cueId),
                  list->looks ? m_doc->controlMap()->placeOfHit(cueId) : ControlMap::inCue(cueId));
        if (!hit && list != nullptr)
        {
            // How it plays, in one submenu named for what is in it (a cue's menu
            // had 19 items, CONTEXT_MENUS.md §4.3). A sub-cue has no Mode.
            const bool blockingOn = ShowFeatures::isOn(ShowFeatures::Blocking);
            QMenu *plays = menu.addMenu(ContextMenu::Kind,
                                        (list->isSubCues() ? (blockingOn ? tr("Skip && Blocking") : tr("Skip"))
                                                           : (blockingOn ? tr("Skip, Blocking && Mode")
                                                                         : tr("Skip && Mode"))) + what,
                                        QStringLiteral("stCuePlaysMenu"));
            plays->setToolTipsVisible(true);
            // Skip cue / Unskip cue: the selected cues (all skipped: Unskip).
            bool skipped = true;
            for (quint32 c : cues)
                skipped = skipped && m_st->isCueSkipped(c);
            QAction *sk = plays->addAction((skipped ? tr("Unskip Cue") : tr("Skip Cue")) + what, this,
                                           [this, cues, skipped]() { setCuesSkipped(cues, !skipped); });
            sk->setObjectName(QStringLiteral("stSkipCue"));
            sk->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Slash));
            sk->setToolTip(skipped ? tr("GO plays it again")
                                   : tr("GO, auto-follow and Back pass over it; a jump still plays it"));
            // Q38: Don't move in black into this cue (the selected cues).
            const bool no = list->cue(cueId)->noMoveInBlack;
            QAction *nm = plays->addAction(tr("Don't Move in Black into This Cue") + what, this,
                                           [this, cues, no]() { m_st->setCuesNoMoveInBlack(cues, !no); });
            nm->setObjectName(QStringLiteral("stCueNoMib"));
            nm->setCheckable(true);
            nm->setChecked(no);
            // Blocking ▸ (the selected cues): the cue page's Blocking row, here.
            if (blockingOn)
            {
                QMenu *blocking = plays->addMenu(tr("Blocking") + what);
                blocking->setObjectName(QStringLiteral("stCueBlockingMenu"));
                cueBlockingMenu(blocking, cues);
            }
            // Mode ▸ Track / Block / Cue-only (the selected cues).
            if (!list->isSubCues())
            {
                QMenu *mode = plays->addMenu(tr("Mode") + what);
                mode->setObjectName(QStringLiteral("stCueModeMenu"));
                cueModeMenu(mode, cues);
            }
        }
        // Colour ▸: the selected cues' text.
        colourMenu(menu.addMenu(ContextMenu::Kind, cues.count() == 1 ? tr("Colour")
                                                                     : hit ? tr("Colour (%1 Hits)").arg(cues.count())
                                                                           : tr("Colour (%1 Cues)").arg(cues.count()),
                                QStringLiteral("stColourMenu")), cues);
        // Several cues: only items that act on all of them (no item that
        // quietly does just the clicked one).
        const bool single = cues.count() == 1;
        if (!hit && list != nullptr && single)
        {
            menu.add(ContextMenu::Kind, tr("Record as New Cue"), [this, cueId]() { recordFrom(cueId); },
                     QStringLiteral("stRecordAsNew"));
            menu.add(ContextMenu::Kind, tr("Copy to a Hit"), [this, cueId]() {
                const quint32 made = m_st->copyCueToLook(cueId);
                if (made != invalidId())
                    selectNode(made);
            }, QStringLiteral("stCopyToLook"));
            // Q198: on a list that follows timecode its Ripple goes with
            // Renumber, in a submenu; any other list has just Renumber.
            QMenu *numbers = new QMenu(tr("Renumber or Ripple Timecode"), menu.menu());
            numbers->setObjectName(QStringLiteral("stRenumberMenu"));
            numbers->setToolTipsVisible(true);
            QAction *level = numbers->addAction(tr("Renumber This Level…"), this,
                                                [this, cueId]() { renumberLevel(cueId); });
            level->setObjectName(QStringLiteral("stRenumberLevel"));
            timecodeMenu(numbers, cueId);
            menu.add(ContextMenu::Kind, numbers->actions().size() > 1 ? numbers->menuAction() : level);
        }
        // Every cue of one song selected: Renumber Song… where a single
        // cue's Renumber This Level… is.
        quint32 songList = invalidId();
        Section song;
        if (!hit && !single && cuesAreOneSong(cues, &songList, &song))
            renumberSongItem(menu, songList, song);
        if (hit && list != nullptr)
        {
            const QString folder = m_st->cue(cueId) == nullptr ? QString() : m_st->cue(cueId)->folder;
            const quint32 listId = list->id;
            menu.add(ContextMenu::Kind, tr("Make VC Page"), [this, listId, folder, cueId]() {
                QString msg;
                makeVcPage(listId, folder, &msg, hitPlaceFor(cueId));
                m_hint->setText(msg);
            }, QStringLiteral("stMakeVcPageMenu"));
        }

        /* ---- 4. Where it sits, what it is made of ---- */
        if (!hit)
        {
            // 0.4: a sub-cue becomes a cue of the list, a cue a sub-cue of the
            // one before (several: the 2nd..Nth of the first); every step
            // plays as before. Design mode only. One item, its words
            // following the selection; greyed with why.
            const CueConvertPlan plan = cueConvertPlan(cueId);
            if (plan.offered)
            {
                QAction *convert = menu.add(ContextMenu::Organise, plan.text, [this, cueId]() { convertSelectedCues(-1, cueId); },
                                            plan.toMain ? QStringLiteral("stMakeMainCueMenu")
                                                        : QStringLiteral("stMakeSubCueMenu"));
                convert->setShortcut(QKeySequence(Qt::CTRL | (plan.toMain ? Qt::Key_BracketLeft
                                                                          : Qt::Key_BracketRight)));
                convert->setEnabled(plan.why.isEmpty());
                convert->setToolTip(!plan.why.isEmpty() ? plan.why
                                    : plan.toMain ? tr("GO steps through them, right after their cue; every press "
                                                       "lights the same")
                                                  : tr("Sub GO steps through them inside the cue; every press "
                                                       "lights the same"));
                menu.menu()->setToolTipsVisible(true);
            }
            if (list != nullptr && single)
            {
                // P4: a reusable cue, or this use unlinked.
                if (list->cue(cueId)->reusable == invalidId())
                    menu.add(ContextMenu::Organise, tr("Make Cue Reusable…"),
                             [this]() { reuseLinkActivated(QStringLiteral("make")); },
                             QStringLiteral("stMakeCueReusable"));
                else
                    menu.add(ContextMenu::Organise, tr("Unlink Here (%1 Becomes a Cue of Its Own)")
                                                    .arg(m_st->reusableName(list->cue(cueId)->reusable)),
                             [this, cueId]() { m_st->unlinkCue(cueId); }, QStringLiteral("stUnlinkCue"));
            }
        }
        else
        {
            QList<quint32> looks;
            for (QTreeWidgetItem *sel : m_tree->selectedItems())
                if (sel->data(0, KindRole).toInt() == CueNode && m_st->isLook(sel->data(0, IdRole).toUInt()))
                    looks << sel->data(0, IdRole).toUInt();
            if (!looks.contains(cueId))
                looks = { cueId };
            if (list != nullptr)
                lookFolderMenu(menu.addMenu(ContextMenu::Organise, tr("Move to Folder"),
                                            QStringLiteral("stLookMoveToFolder")), list->id, looks);
        }
        // Up / down: renumbered for the new place, as a drag is. Several
        // cues of one list move as a block, past the cue above or below.
        int first = at, last = at;
        bool oneList = list != nullptr;
        for (quint32 c : cues)
        {
            const int i = list == nullptr ? -1 : list->indexOf(c);
            oneList = oneList && i >= 0;
            first = qMin(first, i);
            last = qMax(last, i);
        }
        if (oneList)
        {
            QMenu *move = menu.addMenu(ContextMenu::Organise,
                                       single ? tr("Move Up or Down")
                                              : (hit ? tr("Move %1 Hits Up or Down") : tr("Move %1 Cues Up or Down")).arg(cues.count()),
                                       QStringLiteral("stMoveCueMenu"));
            move->setToolTipsVisible(true);
            QAction *up = move->addAction(single ? tr("Move Up") : (hit ? tr("Move %1 Hits Up") : tr("Move %1 Cues Up")).arg(cues.count()), this, [this, list, cues, first]() {
                dropCues(cues, list->cues.at(first - 1).id, false);
            });
            up->setObjectName(QStringLiteral("stMoveCueUp"));
            up->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Up));
            up->setEnabled(first > 0);
            if (first <= 0)
                up->setToolTip(tr("Already first in its list"));
            QAction *down = move->addAction(single ? tr("Move Down") : (hit ? tr("Move %1 Hits Down") : tr("Move %1 Cues Down")).arg(cues.count()), this, [this, list, cues, last]() {
                dropCues(cues, list->cues.at(last + 1).id, true);
            });
            down->setObjectName(QStringLiteral("stMoveCueDown"));
            down->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Down));
            down->setEnabled(last + 1 < list->cues.count());
            if (last + 1 >= list->cues.count())
                down->setToolTip(tr("Already last in its list"));
        }

        /* ---- 7. Clipboard and a copy ---- */
        menu.add(ContextMenu::Edit, single ? (hit ? tr("Copy Hit") : tr("Copy"))
                                           : (hit ? tr("Copy %1 Hits") : tr("Copy %1 Cues")).arg(cues.count()), [this]() { copySelection(); }, QStringLiteral("stCopyCue"))
            ->setShortcut(QKeySequence::Copy);
        QAction *paste = menu.add(ContextMenu::Edit,
                                  !m_commander->clipboard.cues.isEmpty() ? (hit ? tr("Paste After This Hit") : tr("Paste After This Cue"))
                                  : (m_commander->clipboard.cut ? (hit ? tr("Move into This Hit") : tr("Move into This Cue"))
                                                                : (hit ? tr("Paste into This Hit") : tr("Paste into This Cue"))),
                                  [this]() { pasteClipboard(); }, QStringLiteral("stPasteHere"));
        paste->setShortcut(QKeySequence::Paste);
        paste->setEnabled(!m_commander->clipboard.isEmpty());
        menu.add(ContextMenu::Edit, single ? (hit ? tr("Duplicate Hit") : tr("Duplicate"))
                                           : (hit ? tr("Duplicate %1 Hits") : tr("Duplicate %1 Cues")).arg(cues.count()),
                 [this]() { duplicateOrAddCue(); }, QStringLiteral("stDuplicateCue"))
            ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
        quint32 hitCue = invalidId();
        if (hit && single && m_st->hitScope(cueId, &hitCue) == HitScope::Cue)
        {
            QAction *tidy = menu.add(ContextMenu::Organise, tr("Renumber Hits"),
                                     [this, hitCue]() {
                                         if (m_st->renumberHits(hitCue))
                                             saySelected(QStringLiteral("renumber hits"));
                                     }, QStringLiteral("stRenumberHits"));
            int next = 1;
            bool tidied = true;
            for (quint32 h : m_st->hitsAt(HitScope::Cue, hitCue))
                tidied = tidied && m_st->cue(h)->hitNo == next++;
            tidy->setEnabled(!tidied);
            tidy->setToolTip(tidied ? tr("This cue's hits are H1, H2, H3… in order already")
                                    : tr("Number this cue's hits H1, H2, H3… in the order they are in now"));
        }
        if (hit && single)
            menu.add(ContextMenu::Edit, tr("Rename Hit"), [this]() { startRename(); }, QStringLiteral("stRenameHit"));

        /* ---- 8. Delete, last ---- */
        menu.add(ContextMenu::Remove, !single ? (hit ? tr("Delete %1 Hits").arg(cues.count())
                                                     : tr("Delete %1 Cues").arg(cues.count()))
                                      : hit ? tr("Delete Hit") : sub ? tr("Delete Sub-cue") : tr("Delete Cue"),
                 [this]() { slotDelete(); }, QStringLiteral("stDeleteCue"));
        return;
    }
    if (kind == ListNode && !inLooks)
    {
        const CueList *l = m_st->cueList(id);
        if (l != nullptr && !l->isSubCues())
            learn(ControlMap::cueList(id), ControlMap::inList(id));
        QAction *conv = menu.add(ContextMenu::Kind, tr("Convert to Tracking…"),
                                 [this, id]() { convertListToTracking(id); }, QStringLiteral("stConvertList"));
        conv->setEnabled(mayConvert(l));
        colourMenu(menu.addMenu(ContextMenu::Kind, tr("Colour"), QStringLiteral("stColourMenu")), {}, id);
        listMibMenu(menu.addMenu(ContextMenu::Kind, tr("Move in Black"), QStringLiteral("stListMibMenu")), id);
        quint32 pid = invalidId();
        m_st->cueList(id, &pid);
        if (m_st->mainList(pid) != id)
            menu.add(ContextMenu::Kind, tr("Make Main List"), [this, id]() {
                if (sure(m_commander->mainListQuestion(id)))
                    m_st->setMainList(id);
            }, QStringLiteral("stMakeMainList"));
        if ((m_st->currentProduction() != pid && !singleProduction()) || m_st->mainList(pid) != id)
            menu.add(ContextMenu::Kind, tr("Play on GO (Make Current, Main List)"), [this, id, pid]() {
                const CueList *list = m_st->cueList(id);
                if (list == nullptr || !sure(m_commander->operateQuestion(tr("play %1 on GO").arg(list->name))))
                    return;
                m_st->setMainList(id);
                m_st->setCurrentProduction(pid);
            }, QStringLiteral("stPlayOnGo"));
        if (l != nullptr && !l->isSubCues())
        {
            // Rehearse a list on its own clock, on the Run tab (greyed, saying why).
            QAction *rh = menu.add(ContextMenu::Kind, tr("Rehearse…"), [id]() {
                if (s_listRehearser)
                    s_listRehearser(id);
            }, QStringLiteral("stRehearseList"));
            const QString why = Rehearsal::listBlockedReason(m_doc, id);
            rh->setEnabled(why.isEmpty() && bool(s_listRehearser));
            rh->setToolTip(why.isEmpty() ? tr("Call this list's cues at their times on the Run tab: GO on each, "
                                              "scored early, on time, late or missed. Real output is held.")
                                         : why);
        }
        menu.add(ContextMenu::Kind, tr("Detach to Plain Chaser…"), [this, id]() { detachListToChaser(id); },
                 QStringLiteral("stDetachList"));
        if (m_st->canRestoreOriginal(id))
            menu.add(ContextMenu::Kind, tr("Restore Original…"), [this, id]() { restoreOriginal(id); },
                     QStringLiteral("stRestoreOriginal"));
        listClipboardItems(menu, QStringLiteral("List"));
        menu.add(ContextMenu::Edit, tr("Rename…"), [this, id, name = item->text(0)]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Rename"), tr("Name"),
                                                    QLineEdit::Normal, name, &ok);
            if (ok && !n.trimmed().isEmpty())
                m_st->renameNode(id, n.trimmed());
        }, QStringLiteral("stRenameList"));
        menu.add(ContextMenu::Remove, tr("Delete Cue List…"), [this]() { slotDelete(); },
                 QStringLiteral("stDeleteList"));
        return;
    }
    if (kind == ListNode || kind == LookFolderNode || (inLooks && kind == HitsNode))
    {
        // A Hits section or a folder of hits.
        const quint32 listId = currentListId();
        const QString folder = currentLookFolder();
        menu.add(ContextMenu::Kind, tr("Make VC Page"), [this, listId, folder, where = currentHitPlace()]() {
            QString msg;
            makeVcPage(listId, folder, &msg, where);
            m_hint->setText(msg);
        }, QStringLiteral("stMakeVcPageMenu"));
        if (kind == LookFolderNode)
        {
            menu.add(ContextMenu::Edit, tr("Rename Folder"), [this]() { startRename(); });
            menu.add(ContextMenu::Remove, tr("Delete Folder"), [this, listId, folder]() {
                m_st->removeLookFolder(listId, folder);
            })->setToolTip(tr("Its hits move up a level; none is deleted"));
        }
        else if (kind == ListNode)
            menu.add(ContextMenu::Remove, tr("Delete Hits Section…"), [this]() { slotDelete(); });
        return;
    }
    if (kind == ProductionNode)
    {
        if (!singleProduction())
        {
            const bool cur = m_st->currentProduction() == id;
            menu.add(ContextMenu::Kind, cur ? tr("Unset Current Production") : tr("Make Current Production"),
                     [this, id, cur]() {
                         if (sure(m_commander->currentProductionQuestion(cur ? invalidId() : id)))
                             m_st->setCurrentProduction(cur ? invalidId() : id);
                     },
                     QStringLiteral("stMakeCurrent"));
        }
        listClipboardItems(menu, QStringLiteral("Production"));
        menu.add(ContextMenu::Edit, tr("Rename…"), [this, id, name = item->text(0)]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Rename"), tr("Name"),
                                                    QLineEdit::Normal, name, &ok);
            if (ok && !n.trimmed().isEmpty())
                m_st->renameNode(id, n.trimmed());
        }, QStringLiteral("stRenameProduction"));
        menu.add(ContextMenu::Remove, tr("Delete Production…"), [this]() { slotDelete(); },
                 QStringLiteral("stDeleteProduction"));
        return;
    }
    if (kind == SectionNode && !inLooks)
    {
        // A song: Renumber Song… tidies its numbers part by part.
        Section song;
        if (currentSection(&song))
            renumberSongItem(menu, id, song);
        listClipboardItems(menu, QStringLiteral("Song"));
        menu.add(ContextMenu::Remove, tr("Delete Song…"), [this]() { slotDelete(); }, QStringLiteral("stDeleteSong"));
        return;
    }
    menu.add(ContextMenu::Remove, tr("Delete"), [this]() { slotDelete(); });
}

void ShowTreeView::renumberSongItem(ContextMenu &menu, quint32 listId, const Section &song)
{
    QAction *a = menu.add(ContextMenu::Kind, tr("Renumber Song…"),
                          [this, listId, song]() { renumberSong(listId, song); }, QStringLiteral("stRenumberSong"));
    if (m_st->listNumbering(listId) == Numbering::Manual)
    {
        a->setEnabled(false);
        a->setToolTip(tr("Manual numbering: the numbers say nothing about the song. Renumber This Level… on "
                         "its cues instead."));
    }
    else
    {
        a->setToolTip(tr("Each part's cues 1, 2, 3… in list order; no cue changes song or part"));
    }
}

void ShowTreeView::listClipboardItems(ContextMenu &menu, const QString &what)
{
    // Q215: a cue list's and a production's Copy / Paste / Duplicate, the
    // cue menu's. Paste puts a list in this production (or this list's), a
    // production beside the others.
    menu.add(ContextMenu::Edit, tr("Copy"), [this]() { copySelection(); }, QStringLiteral("stCopy") + what)
        ->setShortcut(QKeySequence::Copy);
    QAction *paste = menu.add(ContextMenu::Edit, tr("Paste"), [this]() { pasteClipboard(); },
                              QStringLiteral("stPaste") + what);
    paste->setShortcut(QKeySequence::Paste);
    paste->setEnabled(m_commander->clipboard.list != invalidId() || m_commander->clipboard.production != invalidId()
                      || !m_commander->clipboard.songs.isEmpty());
    menu.add(ContextMenu::Edit, tr("Duplicate"), [this]() { duplicateSelection(); },
             QStringLiteral("stDuplicate") + what)
        ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
}

bool ShowTreeView::duplicateReusableCueRow(quint32 id)
{
    const quint32 made = m_st->duplicateReusableCue(id);
    if (made == invalidId())
        return false;
    reloadLibrary();
    m_hint->setText(tr("Duplicated reusable cue as “%1”").arg(m_st->reusableName(made)));
    return true;
}

bool ShowTreeView::pasteReusableCue()
{
    return m_libraryClip != invalidId() && duplicateReusableCueRow(m_libraryClip);
}

bool ShowTreeView::copyLibraryReusable()
{
    QTreeWidgetItem *item = m_library->currentItem();
    if (item == nullptr || item->data(0, KindRole).toInt() != LibReusable
        || m_st->reusableCue(item->data(0, IdRole).toUInt()) == nullptr)
        return false;
    m_libraryClip = item->data(0, IdRole).toUInt();
    return true;
}

bool ShowTreeView::duplicateLibraryReusable()
{
    QTreeWidgetItem *item = m_library->currentItem();
    if (item == nullptr || item->data(0, KindRole).toInt() != LibReusable
        || m_st->reusableCue(item->data(0, IdRole).toUInt()) == nullptr)
        return false;
    return duplicateReusableCueRow(item->data(0, IdRole).toUInt());
}

bool ShowTreeView::duplicateLibraryPalettes()
{
    QList<quint32> pids;
    for (QTreeWidgetItem *sel : m_library->selectedItems())
        if (sel->data(0, KindRole).toInt() == LibPalette && !pids.contains(sel->data(0, IdRole).toUInt())
            && m_doc->palette(sel->data(0, IdRole).toUInt()) != nullptr)
            pids << sel->data(0, IdRole).toUInt();
    if (pids.isEmpty())
        return false;
    // One undo step on the shared history for all of them (PaletteOps).
    const QList<quint32> made = m_doc->paletteOps()->duplicate(pids);
    if (made.isEmpty())
        return false;
    reloadLibrary();
    selectLibraryPalette(made.last());
    const QLCPalette *copy = m_doc->palette(made.last());
    if (made.size() == 1 && copy != nullptr)
    {
        // One: the copy opens to edit, as the menu's Duplicate and Build's ⌘D.
        m_hint->setText(tr("Duplicated palette as “%1”").arg(copy->name()));
        editPalette(copy->id());
    }
    else
        m_hint->setText(tr("Duplicated %1 palettes").arg(made.size()));
    return true;
}

void ShowTreeView::importChaser(quint32 chaserId, bool showReport)
{
    const ShowTreeController::ImportReport rep = m_st->importChaser(chaserId);
    if (rep.list != invalidId())
        selectNode(rep.list);
    if (!showReport)
        return;
    // The report as a sheet to read (W0), with the offer to fire the list
    // from what fires the chaser.
    ImportSheet sheet(m_doc, rep, chaserId, this);
    if (m_sheetRunner)
        m_sheetRunner(&sheet);
    else
        sheet.exec();
    if (rep.list == invalidId())
        return;
    if (sheet.undoAsked())
    {
        m_st->undo();
        m_hint->setText(tr("Import undone: the show is as it was"));
        return;
    }
    // W5: Import in place -- the originals filed, with the import's step.
    if (sheet.fileOriginals())
        m_st->fileOriginals(rep.list);
    if (sheet.repoint())
        repointToList(chaserId, rep.list);
}

bool ShowTreeView::sendToShowTree(quint32 chaserId, QWidget *parent)
{
    // Build's Send to Show Tree…: the one door (Q76), Upgrade This Show…
    // with just this chaser ticked.
    Q_UNUSED(parent)
    const QString why = m_st->whyNotSend(chaserId);
    if (!why.isEmpty())
    {
        m_hint->setText(why);
        return false;
    }
    const QList<quint32> made = openUpgrade(chaserId);
    if (made.isEmpty())
        return false;
    const CueList *list = m_st->cueList(made.first());
    m_hint->setText(tr("%1 is a Show Tree cue list now").arg(list == nullptr ? QString() : list->name));
    selectNode(made.first());
    bringForward();
    return true;
}

int ShowTreeView::repointToList(quint32 chaserId, quint32 listId)
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr)
        return 0;
    const ImportSheet::Repoint r = ImportSheet::planRepoint(m_doc, chaserId, list->chaser);
    if (r.count() == 0)
        return 0;
    r.apply(m_doc, true);
    // Part of the import's step: Undo puts them back on the chaser.
    Doc *doc = m_doc;
    m_st->attachToLastStep([doc, r](bool undone) { r.apply(doc, !undone); });
    m_hint->setText((r.lines().count() == 1 ? tr("%1 now fires the cue list %2") : tr("%1 now fire the cue list %2")).arg(r.lines().join(QStringLiteral(", ")), list->name));
    return r.count();
}

/****************************************************************************
 * W5: the bridge -- the show converter, Import in place, Restore original,
 * Capture into palettes, the open banner
 ****************************************************************************/

QWidget *ShowTreeView::bridgeBanner() const
{
    return m_bridgeBanner;
}

void ShowTreeView::updateBridgeBanner()
{
    /* The header's Upgrade This Show… only while there's a chaser to upgrade
       (Q90): a show made here never needs it. File ▸ Upgrade This Show…
       stays. */
    /* Deferred: this runs as a function is added, and a cue list's own
       chaser is only marked the tree's (generated) once that's done. */
    QTimer::singleShot(0, this, [this]() {
        if (m_importAction != nullptr)
            m_importAction->setVisible(!m_st->convertibleChasers().isEmpty());
    });
    if (m_bridgeBanner == nullptr)
        return;
    // A handout is already upgraded: the banner is Standard's (File ▸ Upgrade
    // This Show… is folded to its More line the same way).
    if (!ShowLevel::shown(QStringLiteral("file.upgrade")))
    {
        m_bridgeBanner->hide();
        return;
    }
    // Only a show with no tree yet, and only until dismissed: it never
    // nags a show that already has one, and never converts on its own.
    QStringList lists;
    if (!m_bridgeDismissed && m_st->productions().isEmpty())
        lists = ShowConverter::cueListChasers(m_doc);
    if (lists.isEmpty())
    {
        m_bridgeBanner->hide();
        return;
    }
    QStringList shown = lists.mid(0, 3);
    if (lists.count() > 3)
        shown << tr("…");
    m_bridgeText->setText(tr("This show has %n chaser(s) that work like cue lists (%1). They play as they are; "
                             "Upgrade This Show… makes them Show Tree cue lists, checked, when you want.", "",
                             int(lists.count())).arg(shown.join(QStringLiteral(", "))));
    m_bridgeBanner->show();
}

void ShowTreeView::openConverter()
{
    ShowConverter dialog(m_doc, this);
    dialog.setConverter([this](quint32 chaserId, bool inPlace) {
        return inPlace ? importInPlace(chaserId) : importBeside(chaserId);
    });
    if (m_converterRunner)
        m_converterRunner(&dialog);
    else
        dialog.exec();
}

QStringList ShowTreeView::importBeside(quint32 chaserId)
{
    const Function *f = m_doc->function(chaserId);
    const QString name = f == nullptr ? QString() : f->name();
    const ShowTreeController::ImportReport rep = m_st->importChaser(chaserId);
    if (rep.list == invalidId())
        return QStringList(tr("%1: not imported (%2)").arg(name, rep.notes.join(QStringLiteral("; "))));
    selectNode(rep.list);
    return QStringList(tr("%1: a cue list of %n cue(s) beside the chaser; %2.", "", rep.cues)
                       .arg(name, rep.differChannels == 0 ? tr("plays the same (0 channels differ)")
                                                          : tr("%n channel(s) differ", "", rep.differChannels)));
}

QList<quint32> ShowTreeView::openUpgrade(quint32 onlyChaser)
{
    auto allLists = [this]() {
        QSet<quint32> ids;
        for (const Production &p : m_st->productions())
            for (const CueList &l : p.lists)
                ids.insert(l.id);
        return ids;
    };
    const QSet<quint32> before = allLists();
    ShowConverter dialog(m_doc, this, ShowConverter::Upgrade);
    dialog.setUpgrader([this](const QList<quint32> &chasers, bool inPlace, const QList<quint32> &scenes) {
        return upgradeShow(chasers, inPlace, scenes);
    });
    dialog.setRestorer([this](quint32 listId) { return restoreOriginal(listId); });
    if (onlyChaser != invalidId())
    {
        // Sent from Build: this chaser, nothing else, no capture.
        for (const ShowConverter::Row &r : dialog.rows())
            dialog.setChosen(r.chaser, r.chaser == onlyChaser);
        for (const ShowConverter::CaptureRow &r : dialog.captureRows())
            dialog.setCaptureChosen(r.scene, false);
        dialog.select(onlyChaser);
    }
    if (m_converterRunner)
        m_converterRunner(&dialog);
    else
        dialog.exec();
    // The lists this upgrade made (not ones converted before).
    QList<quint32> made;
    for (quint32 id : allLists())
        if (!before.contains(id) && m_st->cueList(id) != nullptr && !m_st->cueList(id)->looks)
            made << id;
    return made;
}

QStringList ShowTreeView::upgradeShow(const QList<quint32> &chasers, bool inPlace, const QList<quint32> &scenes)
{
    QStringList out;
    const quint64 since = m_st->undoStamp();
    for (quint32 id : chasers)
        out << (inPlace ? importInPlace(id) : importBeside(id));
    int captured = 0;
    for (quint32 id : scenes)
    {
        const Function *f = m_doc->function(id);
        const QString name = f == nullptr ? QString() : f->name();
        ShowTreeController::CapturePlan done;
        if (!m_st->captureIntoPalettes(id, &done))
        {
            out << tr("%1: not captured (%2)").arg(name, done.why);
            continue;
        }
        ++captured;
        out << tr("%1: captured into palettes in %n cue(s), 0 channels differ.", "", done.captured).arg(name);
        for (const QString &k : done.kept)
            out << QStringLiteral("%1: %2").arg(name, k);
    }
    // All of it one undo step.
    if (m_st->groupStepsSince(since, tr("Upgrade this show")))
        m_hint->setText(tr("Show upgraded: %n chaser(s) converted, %1 scene(s) captured. Undo takes it all back.",
                           "", int(chasers.count())).arg(captured));
    updateBridgeBanner();
    return out;
}

QStringList ShowTreeView::importInPlace(quint32 chaserId)
{
    QStringList out;
    const Function *f = m_doc->function(chaserId);
    const QString name = f == nullptr ? QString() : f->name();
    const ShowTreeController::ImportReport rep = m_st->importInPlace(chaserId);
    if (rep.list == invalidId())
    {
        out << tr("%1: not imported (%2)").arg(name, rep.notes.join(QStringLiteral("; ")));
        return out;
    }
    const CueList *list = m_st->cueList(rep.list);
    const ImportSheet::Repoint r = ImportSheet::planRepoint(m_doc, chaserId, list->chaser);
    repointToList(chaserId, rep.list);
    out << tr("%1: a cue list of %n cue(s); %2.", "", rep.cues)
           .arg(name, rep.differChannels == 0 ? tr("plays the same (0 channels differ)")
                                              : tr("%n channel(s) differ", "", rep.differChannels));
    if (rep.dropped + rep.flattened > 0)
        out << tr("%1: %n nested collection(s) read into the cues.", "", rep.dropped + rep.flattened).arg(name);
    if (rep.trackingCues > 0)
        out << tr("%1: %n cue(s) track what the steps repeated (%2 layer(s) set once).", "", rep.trackingCues)
               .arg(name).arg(rep.trackedLayers + rep.trackedIncludes);
    if (rep.filed > 0)
        out << tr("%1: %n original(s) filed under %2.", "", rep.filed)
               .arg(name, ShowTreeController::originalsFolder(name));
    for (const QString &t : rep.timelines)
        out << tr("%1: the Show timeline “%2” plays the list now.").arg(name, t);
    if (r.count() > 0)
        out << tr("%1: %2 fire the list now.").arg(name, r.lines().join(QStringLiteral(", ")));
    selectNode(rep.list);
    m_hint->setText(tr("%1 imported in place").arg(name));
    return out;
}

bool ShowTreeView::restoreOriginal(quint32 listId)
{
    QString why;
    if (!m_st->canRestoreOriginal(listId, &why))
    {
        m_hint->setText(why);
        return false;
    }
    const CueList *list = m_st->cueList(listId);
    const quint32 source = list->source, listChaser = list->chaser;
    const QString name = m_doc->function(source)->name();
    const ImportSheet::Repoint back = ImportSheet::planRepoint(m_doc, listChaser, source);
    QString text = tr("Restore “%1”? The cue list %2 leaves the Show Tree -- with any change made to it since the "
                      "import -- and “%1” and its originals go back to their folders.")
                   .arg(name, list->name);
    if (back.count() > 0)
        text += QStringLiteral(" ") + tr("%1 fire the chaser again.").arg(back.lines().join(QStringLiteral(", ")));
    text += QStringLiteral(" ") + tr("One undo step.");
    if (!confirm(tr("Restore original"), text))
        return false;
    // What fires the list fires the chaser first: the list's chaser goes
    // with the list.
    back.apply(m_doc, true);
    if (!m_st->restoreOriginal(listId, &why))
    {
        back.apply(m_doc, false);
        m_hint->setText(why);
        return false;
    }
    Doc *doc = m_doc;
    if (back.count() > 0)
        m_st->attachToLastStep([doc, back](bool undone) { back.apply(doc, !undone); }, true);
    m_hint->setText(tr("“%1” is back as it was").arg(name));
    return true;
}

bool ShowTreeView::captureIntoPalettes(quint32 sceneId)
{
    const Function *f = m_doc->function(sceneId);
    if (f == nullptr)
        return false;
    const QString name = f->name();
    const ShowTreeController::CapturePlan plan = m_st->planCapture(sceneId);
    if (!plan.ok)
    {
        m_hint->setText(tr("Can't capture “%1”: %2").arg(name, plan.why));
        return false;
    }
    QStringList details = ShowConverter::captureLines(m_doc, plan);
    QStringList cues;
    for (const auto &u : plan.uses)
        if (const CueList *l = m_st->cueList(u.first))
            cues << QStringLiteral("%1 %2").arg(l->name, m_st->cueLabel(*l, l->indexOf(u.second)));
    details << tr("Where: %1").arg(cues.join(QStringLiteral(", ")));
    const QString text = tr("Capture “%1” into palettes? %2 of its %3 channel values become %n layer(s) of palettes "
                            "in %4 cue(s), checked channel for channel: a cue that would change keeps the scene as "
                            "it is. The scene itself is kept. One undo step.", "", int(plan.layers.count()))
                         .arg(name).arg(plan.capturedChannels)
                         .arg(plan.capturedChannels + int(plan.leftovers.count())).arg(plan.uses.count());
    if (!confirm(tr("Capture into palettes"), text, details.join(QStringLiteral("\n"))))
        return false;
    ShowTreeController::CapturePlan done;
    if (!m_st->captureIntoPalettes(sceneId, &done))
    {
        m_hint->setText(tr("“%1” not captured: %2").arg(name, done.why));
        return false;
    }
    QString hint = tr("“%1” captured into palettes in %n cue(s): 0 channels differ", "", done.captured).arg(name);
    if (!done.kept.isEmpty())
        hint += QStringLiteral(" · ") + done.kept.join(QStringLiteral(" · "));
    m_hint->setText(hint);
    return true;
}

quint32 ShowTreeView::openableFunction(QTreeWidgetItem *item) const
{
    if (item == nullptr)
        return Function::invalidId();
    const int kind = item->data(0, KindRole).toInt();
    const quint32 cueId = item->data(0, CueRole).toUInt();
    Target t;
    if (kind == LayerNode)
    {
        const Cue *c = m_st->cue(cueId);
        const Layer *l = c == nullptr ? nullptr : c->layer(item->data(0, IdRole).toUInt());
        if (l != nullptr)
            t = l->target;
    }
    else if (kind == TrackedLayerNode)
    {
        t = carriedTarget(cueId, item->data(0, TargetRole).toString());
    }
    if (!t.isOpaque() || m_doc->function(t.function) == nullptr)
        return Function::invalidId();
    return t.function;
}

bool ShowTreeView::openFunction(quint32 functionId)
{
    const Function *f = m_doc->function(functionId);
    if (f == nullptr)
        return false;
    // W3: the Workbench docked here: it loads there (↩ comes back).
    if (Workbench *bench = dockedWorkbench())
    {
        bench->open(functionId);
        m_hint->setText(tr("“%1” is open in the Workbench: ↩ comes back").arg(f->name()));
        return bench->loadedFunction() == functionId;
    }
    // Otherwise Build's Workbench (the Functions window is hidden) -- or,
    // where Build is not a tab (the qlcconsole view), docked here.
    const bool ok = m_functionOpener ? m_functionOpener(functionId) : ProgrammingManager::openFunction(functionId);
    if (isWorkbenchDocked())
        return ok;                  // it said so already (openFunctionInWorkbench())
    m_hint->setText(ok ? tr("“%1” is open in Build's Workbench").arg(f->name())
                       : tr("Couldn't open “%1”: no Workbench").arg(f->name()));
    return ok;
}

QStringList ShowTreeView::alsoIn(quint32 functionId, quint32 cueId) const
{
    QStringList out;
    for (const Production &p : m_st->productions())
        for (const CueList &l : p.lists)
            for (int i = 0; i < l.cues.count(); ++i)
            {
                const Cue &c = l.cues.at(i);
                if (c.id == cueId)
                    continue;
                for (const Layer &layer : c.layers)
                    if (layer.target.function == functionId)
                    {
                        out << (l.looks ? tr("hit %1").arg(m_st->cueLabel(l, i))
                                        : tr("cue %1 of %2").arg(m_st->cueLabel(l, i), l.name));
                        break;
                    }
            }
    // The show's own functions that play it (not the tree's).
    const QList<quint32> usage = m_doc->getUsage(functionId);
    for (int i = 0; i + 1 < usage.count(); i += 2)
    {
        const Function *f = m_doc->function(usage.at(i));
        if (f == nullptr || m_st->isGenerated(f->id()))
            continue;
        const QString line = tr("%1 “%2”").arg(Function::typeToString(f->type()).toLower(), f->name());
        if (!out.contains(line))
            out << line;
    }
    return out;
}


/****************************************************************************
 * Reusable layers and cues; Detach a list; Convert to tracking (P4)
 ****************************************************************************/

bool ShowTreeView::sure(const QString &question, const QString &details)
{
    if (question.isEmpty())
        return true;
    if (!confirm(tr("Operate"), question, details))
        return false;
    m_st->allowOperateEdits();          // one question is enough
    return true;
}

bool ShowTreeView::confirm(const QString &title, const QString &text, const QString &details, const QString &yes)
{
    if (m_confirm)
        return m_confirm(title, text, details);
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::Ok | QMessageBox::Cancel, this);
    if (!details.isEmpty())
        box.setInformativeText(details);
    if (!yes.isEmpty())
        box.button(QMessageBox::Ok)->setText(yes);
    /* While the show runs, Cancel has the keyboard: Space is GO and Return
       is Next there, and a hand on them must not say yes to a delete. */
    if (m_doc->isLocked())
        box.setDefaultButton(QMessageBox::Cancel);
    return box.exec() == QMessageBox::Ok;
}

bool ShowTreeView::dropReusables(quint32 cueId, const QList<quint32> &reusableIds)
{
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || reusableIds.isEmpty())
        return false;
    m_st->beginBatch(tr("Use %1").arg(reusableIds.count() == 1 ? m_st->reusableName(reusableIds.first())
                                                               : tr("%1 reusables").arg(reusableIds.count())));
    quint32 lastLayer = invalidId(), lastCue = invalidId();
    int after = list->indexOf(cueId);
    const quint32 listId = list->id;
    bool any = false;
    for (quint32 r : reusableIds)
    {
        if (m_st->reusableLayer(r) != nullptr)
        {
            const quint32 id = m_st->insertReusableLayer(cueId, r);
            any |= id != invalidId();
            if (id != invalidId())
                lastLayer = id;
        }
        else if (m_st->reusableCue(r) != nullptr)
        {
            // Each after the one before: a run after the cue.
            const quint32 id = m_st->insertReusableCue(listId, after, r);
            any |= id != invalidId();
            if (id != invalidId())
            {
                lastCue = id;
                after = m_st->cueList(listId)->indexOf(id);
            }
        }
    }
    m_st->endBatch(any);
    if (lastCue != invalidId())
        selectNode(lastCue);
    else if (lastLayer != invalidId())
        selectNode(lastLayer, cueId);
    return any;
}

QStringList ShowTreeView::reusableUsedBy(quint32 id) const
{
    QStringList out;
    QSet<quint32> functions;
    for (const ShowTreeController::ReusableUse &u : m_st->reusableUses(id))
    {
        QString text = u.label;
        if (u.layer == invalidId())
        {
            if (const Cue *c = m_st->cue(u.cue))
                functions.insert(c->collection);
        }
        else if (const Cue *c = m_st->cue(u.cue))
        {
            if (const Layer *l = c->layer(u.layer))
            {
                const quint32 sid = m_st->layerScene(u.cue, l->target);
                if (sid != invalidId())
                    functions.insert(sid);
            }
        }
        out << text;
    }
    for (const ReusableCue &rc : m_st->reusableCues())
        for (const Layer &l : rc.layers)
            if (l.reusable == id)
                out << tr("reusable cue %1").arg(rc.name);
    // VC buttons that play one of the uses' cue or layer (the shared
    // Used by, P-D13).
    out << UsedBy::vcLines(functions);
    return out;
}

QStringList ShowTreeView::reusableItems() const
{
    QStringList out;
    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == LibReusable)
        {
            QTreeWidgetItem *top = *it;
            while (top->parent() != nullptr)
                top = top->parent();
            if (top->data(0, IdRole).toUInt() == 2)       // All's
                out << (*it)->text(0);
        }
    return out;
}

bool ShowTreeView::deleteReusable(quint32 id)
{
    const QString name = m_st->reusableName(id);
    if (name.isEmpty())
        return false;
    QString why;
    if (m_st->removeReusable(id, false, &why))
        return true;
    const QStringList used = reusableUsedBy(id);
    if (!confirm(tr("Delete %1").arg(name),
                 tr("%1 is used in %n place(s). Delete it anyway? Each use stays as it is, as a plain copy of "
                    "its own.", "", int(used.count())).arg(name),
                 used.join(QStringLiteral("\n"))))
        return false;
    return m_st->removeReusable(id, true);
}

bool ShowTreeView::askPlan(const QString &title, const QString &text, const QStringList &lines, const QString &okText,
                           const QString &listName)
{
    // A plan to read before it is applied (Convert to tracking, Tidy repeats).
    QDialog dlg(this);
    dlg.setWindowTitle(title);
    QVBoxLayout *v = new QVBoxLayout(&dlg);
    QLabel *intro = new QLabel(text, &dlg);
    intro->setWordWrap(true);
    v->addWidget(intro);
    QListWidget *changes = new QListWidget(&dlg);
    changes->setObjectName(listName);
    changes->addItems(lines);
    v->addWidget(changes, 1);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
    bb->addButton(okText, QDialogButtonBox::AcceptRole);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    dlg.resize(560, 420);
    return dlg.exec() == QDialog::Accepted;
}

bool ShowTreeView::convertListToTracking(quint32 listId)
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr)
        return false;
    const ShowTreeController::ConvertPlan plan = m_st->planConvertToTracking(listId);
    if (!plan.ok)
    {
        m_hint->setText(plan.why);
        if (!m_confirm)
            QMessageBox::information(this, tr("Convert to tracking"), plan.why);
        return false;
    }
    const QString name = list->name;
    const QString text = tr("Convert %1 to tracking? Every cue plays exactly as it does now: %2 cue(s) track "
                            "from the cue before, %3 value(s) and %4 layer(s) that only repeat what tracks in go, "
                            "%5 include(s) of the cue before become tracking, %6 layer(s) are released, "
                            "%7 cue(s) become Cue-only, %8 mixing cue(s) follow the one rule. "
                            "One undo step.")
                         .arg(name).arg(plan.tracking).arg(plan.looksRemoved).arg(plan.layersRemoved)
                         .arg(plan.includesRemoved).arg(plan.releases).arg(plan.cueOnly).arg(plan.mixCleared)
                         + (plan.mixKept.isEmpty() ? QString()
                            : tr(" %n cue(s) keep mixing (mix, under Flags in the tree): the one rule would change "
                                 "what they play.", "", int(plan.mixKept.count())));
    const QString details = plan.changes.join(QStringLiteral("\n"));
    if (m_confirm)
    {
        if (!m_confirm(tr("Convert to tracking"), text, details))
            return false;
    }
    else if (!askPlan(tr("Convert to tracking"), text, plan.changes, tr("Convert"), QStringLiteral("stConvertPlan")))
    {
        return false;
    }
    ShowTreeController::ConvertPlan done;
    if (!m_st->convertToTracking(listId, &done))
    {
        m_hint->setText(done.why);
        return false;
    }
    m_hint->setText(tr("%1 tracks now: %2 cue(s) track, %3 value(s) and %4 layer(s) taken out")
                    .arg(name).arg(done.tracking).arg(done.looksRemoved).arg(done.layersRemoved));
    selectNode(listId);
    return true;
}

bool ShowTreeView::tidyListRepeats(quint32 listId)
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr)
        return false;
    ShowTreeController::TidyPlan plan;
    {
        QApplication::setOverrideCursor(AppUtil::nativeCursorShape(Qt::WaitCursor));
        plan = m_st->planTidyRepeats(listId);
        QApplication::restoreOverrideCursor();
    }
    if (!plan.ok)
    {
        m_hint->setText(plan.why);
        if (!m_confirm)
            QMessageBox::information(this, tr("Tidy repeats"), plan.why);
        return false;
    }
    const QString name = list->name;
    QString text = tr("Tidy %1? %n value(s) only set again what tracks in (\"= tracked\"), so an edit to the cue "
                      "they come from stops there. Taken out, they track in instead, and a later change reaches "
                      "every cue after it again.", "", plan.looksRemoved).arg(name)
                   + QStringLiteral(" ")
                   + tr("%n cue(s) change", "", plan.cues)
                   + (plan.layersRemoved > 0 ? tr(", %n layer(s) left with nothing of their own go too", "",
                                                  plan.layersRemoved)
                                             : QString())
                   + QStringLiteral(". ")
                   + tr("Every cue plays exactly as it does now. One undo step.");
    if (!plan.kept.isEmpty())
        text += QStringLiteral(" ") + tr("%n kept: taking them out would change what plays.", "",
                                         int(plan.kept.count()));
    const QString details = (plan.changes + plan.kept).join(QStringLiteral("\n"));
    if (m_confirm)
    {
        if (!m_confirm(tr("Tidy repeats"), text, details))
            return false;
    }
    else if (!askPlan(tr("Tidy repeats"), text, plan.changes + plan.kept, tr("Tidy"), QStringLiteral("stTidyPlan")))
    {
        return false;
    }
    ShowTreeController::TidyPlan done;
    if (!m_st->tidyRepeats(listId, &done))
    {
        m_hint->setText(done.why);
        return false;
    }
    m_hint->setText(tr("%1 tidied: %n value(s) that only set again what tracks in taken out; it plays as before",
                       "", done.looksRemoved).arg(name));
    selectNode(listId);
    return true;
}

bool ShowTreeView::detachListToChaser(quint32 listId)
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr)
        return false;
    const QString name = list->name;
    if (!confirm(tr("Detach to plain chaser"),
                 tr("Detach %1? Its chaser and its cues' collections become ordinary functions you edit in "
                    "Build (Scenes, Productions folder; the Everything view), and the list leaves the Show Tree. VC widgets and "
                    "show control that play the chaser keep playing it. One undo step.").arg(name)))
        return false;
    const quint32 chaser = m_st->detachList(listId);
    if (chaser == Function::invalidId())
        return false;
    m_hint->setText(tr("%1 is a plain chaser now (Build ▸ Scenes ▸ Productions, in the Everything view)").arg(name));
    return true;
}

QString ShowTreeView::reuseLine(quint32 cueId, quint32 layerId) const
{
    const Cue *c = m_st->cue(cueId);
    if (c == nullptr)
        return QString();
    const quint32 rid = layerId == invalidId() ? c->reusable
                                               : (c->layer(layerId) == nullptr ? invalidId() : c->layer(layerId)->reusable);
    if (rid == invalidId())
    {
        if (layerId != invalidId())
        {
            const Layer *l = c->layer(layerId);
            if (l == nullptr || l->parent != invalidId() || c->reusable != invalidId())
                return QString();
        }
        // What it is for is in the line's tooltip.
        return QStringLiteral("<a href=\"make\">%1</a>").arg(tr("Make Reusable…"));
    }
    const int uses = m_st->reusableUses(rid).count();
    return tr("⟲ Reusable %1 <b>%2</b> — used in %n place(s), all change together. "
              "<a href=\"uses\">Used by…</a> · <a href=\"unlink\">Unlink here</a>", "", uses)
           .arg(layerId == invalidId() ? tr("cue") : tr("layer"), m_st->reusableName(rid).toHtmlEscaped());
}

QString ShowTreeView::reuseLineText() const
{
    QLabel *l = m_pages->currentWidget() == m_cuePage ? m_cueReuse : m_layerReuse;
    QTextDocument doc;
    doc.setHtml(l->text());
    return doc.toPlainText();
}

void ShowTreeView::reuseLinkActivated(const QString &link)
{
    const quint32 cueId = currentCueId();
    const quint32 layerId = currentKind() == LayerNode ? currentId() : invalidId();
    const Cue *c = m_st->cue(cueId);
    if (c == nullptr)
        return;
    const quint32 rid = layerId == invalidId() ? c->reusable
                                               : (c->layer(layerId) == nullptr ? invalidId() : c->layer(layerId)->reusable);
    if (link == QLatin1String("make"))
    {
        const Layer *l = layerId == invalidId() ? nullptr : c->layer(layerId);
        const QString suggested = l != nullptr ? (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name)
                                               : c->name;
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("Make reusable"), tr("Name"), QLineEdit::Normal,
                                                suggested, &ok);
        if (!ok)
            return;
        QString why;
        const quint32 id = layerId != invalidId() ? m_st->makeLayerReusable(cueId, layerId, n.trimmed(), &why)
                                                  : m_st->makeCueReusable(cueId, n.trimmed(), &why);
        if (id == invalidId())
            QMessageBox::information(this, tr("Make reusable"), why);
    }
    else if (link == QLatin1String("unlink"))
    {
        if (layerId != invalidId())
            m_st->unlinkLayer(cueId, layerId);
        else
            m_st->unlinkCue(cueId);
    }
    else if (link == QLatin1String("uses") && rid != invalidId())
    {
        QMenu menu(this);
        for (const ShowTreeController::ReusableUse &u : m_st->reusableUses(rid))
            menu.addAction(u.label, this, [this, u]() {
                if (u.layer != invalidId())
                    selectNode(u.layer, u.cue);
                else
                    selectNode(u.cue);
            });
        const QStringList all = reusableUsedBy(rid);
        for (const QString &x : all)
            if (x.startsWith(tr("VC button")) || x.startsWith(tr("reusable cue")))
                menu.addAction(x)->setEnabled(false);
        menu.exec(QCursor::pos());
    }
}

/****************************************************************************
 * Library
 ****************************************************************************/

bool ShowTreeView::lendLibrary(QBoxLayout *into, const LibraryHost &host)
{
    if (m_libraryHost != nullptr || into == nullptr || m_libraryPane == nullptr || m_mainSplit == nullptr)
        return false;
    m_splitBeforeLend = m_mainSplit->saveState();
    m_libraryPeek = false;
    m_libraryHost = new LibraryHost(host);
    into->addWidget(m_libraryPane);
    m_libraryPane->show();
    showLibraryFold();
    return true;
}

void ShowTreeView::returnLibrary()
{
    if (m_libraryHost == nullptr)
        return;
    LibraryHost *host = m_libraryHost;
    m_libraryPeek = false;
    m_libraryHost = nullptr;
    m_libraryPane->hide();
    m_libraryPane->setParent(m_mainSplit);
    m_mainSplit->insertWidget(0, m_libraryPane);
    showLibraryFold();
    m_libraryPane->show();
    if (!m_splitBeforeLend.isEmpty())
    {
        m_mainSplit->restoreState(m_splitBeforeLend);
        if (m_pendingSplit.isEmpty() && isLibraryFolded())
            setMainSizes(m_mainSplit->sizes());     // open when it was lent, for a jump to it
    }
    applyPendingSplit();
    if (host->released)
        host->released();
    delete host;
}

QMimeData *ShowTreeView::librarySelectionMime() const
{
    const QList<QTreeWidgetItem *> sel = m_library->selectedItems();
    if (sel.isEmpty())
        return nullptr;
    return static_cast<LibraryWidget *>(m_library)->mimeFor(sel);
}

void ShowTreeView::noteRecentFromMime(const QMimeData *mime)
{
    if (mime == nullptr)
        return;
    m_recentHeld = true;                // dragged from the Library, in Build
    auto note = [this, mime](const char *type, int noted) {
        for (quint32 id : idsFromMime(mime, type))
        {
            int kind = noted;
            if (kind == LibSet)
                if (const GroupSet *gs = m_st->groupSet(id); gs != nullptr && gs->stage != 0)
                {
                    kind = LibStage;
                    id = gs->stage;
                }
            const QPair<int, quint32> key(kind, id);
            m_recent.removeAll(key);
            m_recent.prepend(key);
        }
    };
    note(FunctionsTreeWidget::paletteDragMimeType(), LibPalette);
    note(FixtureGroupSource::fixtureGroupMimeType(), LibGroup);
    note(setMimeType(), LibSet);
    while (m_recent.count() > kRecentMax)
        m_recent.removeLast();
    reloadLibrary();
}

void ShowTreeView::noteRecent(int kind, quint32 id, const QString &label)
{
    Q_UNUSED(label)
    if (!m_libraryDropping)
        m_recentHeld = false;           // used some other way than by dragging it
    // A picked Stage Group is itself in the Library, not the set that holds it.
    if (kind == LibSet)
        if (const GroupSet *gs = m_st->groupSet(id); gs != nullptr && gs->stage != 0)
        {
            kind = LibStage;
            id = gs->stage;
        }
    const QPair<int, quint32> key(kind, id);
    m_recent.removeAll(key);
    m_recent.prepend(key);
    while (m_recent.count() > kRecentMax)
        m_recent.removeLast();
    reloadLibrary();
}

QStringList ShowTreeView::recentItems() const
{
    QStringList out;
    for (int i = 0; i < m_library->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *section = m_library->topLevelItem(i);
        if (section->data(0, IdRole).toUInt() != 0)
            continue;
        for (int k = 0; k < section->childCount(); ++k)
            out << section->child(k)->text(0);
    }
    return out;
}

QStringList ShowTreeView::inListItems() const
{
    return usageItems(3, nullptr);
}

QStringList ShowTreeView::inSongItems(QString *header) const
{
    return usageItems(4, header);
}

QStringList ShowTreeView::usageItems(int order, QString *header) const
{
    QStringList out;
    if (header != nullptr)
        header->clear();
    for (int i = 0; i < m_library->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *section = m_library->topLevelItem(i);
        if (section->data(0, IdRole).toUInt() != quint32(order))
            continue;
        if (header != nullptr)
            *header = section->text(0);
        for (int k = 0; k < section->childCount(); ++k)
            if (section->child(k)->data(0, KindRole).toInt() != LibFolder)
                out << section->child(k)->text(0);
    }
    return out;
}

bool ShowTreeView::isPinned(int kind, quint32 id) const
{
    return m_pinned.contains(qMakePair(kind, id));
}

void ShowTreeView::setPinned(int kind, quint32 id, bool pinned)
{
    const QPair<int, quint32> key(kind, id);
    m_pinned.removeAll(key);
    if (pinned)
        m_pinned << key;
    QStringList list;
    for (const auto &p : m_pinned)
        list << QStringLiteral("%1:%2").arg(p.first).arg(p.second);
    QSettings settings;
    settings.setValue(SETTINGS_PINNED, list);
    reloadLibrary();
}

QString ShowTreeView::targetSignature() const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    QString sig;
    if (mp != nullptr)
        for (const StageTarget *t : mp->stageTargets())
            sig += QString::number(t->id()) + QLatin1Char('|') + t->name() + QLatin1Char('|')
                   + QString::number(int(t->kind())) + QLatin1Char('|') + QString::number(t->isLine() ? 1 : 0)
                   + QLatin1Char('|') + QString::number(mp->targetOnStage(t) ? 1 : 0)
                   + QLatin1Char('\n');
    return sig;
}

void ShowTreeView::reloadLibrary()
{
    m_targetSig = targetSignature();
    // Remembered: which folders were open (a group folder by its path, so
    // two "Front" folders in different places are told apart).
    auto openKey = [](const QTreeWidgetItem *item) {
        const QString path = item->data(0, PathRole).toString();
        return path.isEmpty() ? item->text(0) + QLatin1Char('/') + QString::number(item->data(0, KindRole).toInt())
                              : path;
    };
    QSet<QString> open;
    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
        if ((*it)->isExpanded())
            open.insert(openKey(*it));
    // A filter opens folders to show what matches: not "open" to remember.
    if (!m_filter->text().isEmpty())
        open = m_openWithoutFilter;
    else
        noteShutLibrarySections();
    const bool first = m_library->topLevelItemCount() == 0;

    const LibraryPlace place = libraryPlace();
    m_library->clear();
    auto section = [this](const QString &name, int order) {
        QTreeWidgetItem *s = new QTreeWidgetItem(m_library);
        s->setText(0, name);
        QFont f = s->font(0);
        f.setBold(true);
        s->setFont(0, f);
        s->setData(0, KindRole, LibSection);
        s->setData(0, IdRole, order);
        s->setFlags(Qt::ItemIsEnabled);
        return s;
    };
    const GroupMembership groupsOf(m_doc);
    auto add = [this, &groupsOf](QTreeWidgetItem *parent, int kind, quint32 id) -> QTreeWidgetItem * {
        QString text;
        QIcon icon;
        QList<quint32> leftOut;
        if (kind == LibGroup)
        {
            const FixtureGroup *g = m_doc->fixtureGroup(id);
            if (g == nullptr)
                return nullptr;
            text = tr("%1 (%2)").arg(g->name()).arg(g->fixtureList().count());
            icon = ItemIcons::groupIcon(m_doc, g);
        }
        else if (kind == LibFixture)
        {
            const Fixture *f = m_doc->fixture(id);
            if (f == nullptr)
                return nullptr;
            text = f->name();
            icon = ItemIcons::fixtureIcon(f);
        }
        else if (kind == LibPalette)
        {
            QLCPalette *p = m_doc->palette(id);
            if (p == nullptr)
                return nullptr;
            text = p->name().isEmpty() ? tr("(unnamed)") : p->name();
            icon = ItemIcons::paletteIcon(m_doc, p);
        }
        else if (kind == LibFunction)
        {
            const Function *f = m_doc->function(id);
            if (f == nullptr)
                return nullptr;
            text = f->name();
            icon = f->getIcon();
        }
        else if (kind == LibTarget)
        {
            const MonitorProperties *mp = m_doc->monitorProperties();
            const StageTarget *t = mp == nullptr ? nullptr : mp->stageTarget(id);
            if (t == nullptr)
                return nullptr;
            text = t->isLine() ? tr("%1 (line)").arg(t->name()) : t->name();
            icon = ItemIcons::targetIcon(t);
        }
        else if (kind == LibSet)
        {
            const GroupSet *gs = m_st->groupSet(id);
            if (gs == nullptr)
                return nullptr;
            Target t;
            t.sets << id;
            QStringList members;
            for (quint32 g : gs->groups)
                if (const FixtureGroup *fg = m_doc->fixtureGroup(g))
                    members << fg->name();
            if (!gs->fixtures.isEmpty())
                members << tr("%n fixture(s)", "", int(gs->fixtures.count()));
            text = tr("%1 (old set: %2)").arg(gs->name, members.join(QStringLiteral(" + ")));
            icon = ItemIcons::targetsIcon(m_doc, gs->groups, gs->fixtures);
        }
        else if (kind == LibStage)
        {
            const MonitorProperties *mp = m_doc->monitorProperties();
            const QList<quint32> lights = m_st->stageLights(id, &leftOut);
            if (mp == nullptr || !mp->hasGroup(id) || lights.isEmpty())
                return nullptr;
            text = tr("%1 (%2)").arg(mp->group(id).name).arg(lights.count());
            icon = ItemIcons::stageGroupIcon();
        }
        else if (kind == LibReusable)
        {
            // P4: a reusable layer or cue, and how many use it.
            const bool isLayer = m_st->reusableLayer(id) != nullptr;
            if (!isLayer && m_st->reusableCue(id) == nullptr)
                return nullptr;
            text = tr("⟲ %1 — %2, used in %3").arg(m_st->reusableName(id), isLayer ? tr("layer") : tr("cue"))
                   .arg(m_st->reusableUses(id).count());
            icon = QIcon(isLayer ? ":/group.png" : ":/collection.png");
        }
        else if (kind == LibBlocking)
        {
            // Default (0) and the show's blocking sets (BLOCKING.md).
            const MonitorProperties *mp = m_doc->monitorProperties();
            if (mp == nullptr || (id != MonitorProperties::defaultBlocking() && !mp->hasBlockingSet(id)))
                return nullptr;
            text = mp->blockingName(id);
            icon = QIcon(":/xypad.png");
        }
        QTreeWidgetItem *item = new QTreeWidgetItem(parent);
        item->setText(0, text);
        item->setIcon(0, icon);
        item->setData(0, KindRole, kind);
        item->setData(0, IdRole, id);
        if (isPinned(kind, id))
            item->setText(0, QStringLiteral("★ ") + text);
        if (kind == LibFixture)
            item->setToolTip(0, groupsOf.names(id));
        if (kind == LibStage)
        {
            QStringList names;
            for (quint32 fid : leftOut)
                if (const Fixture *f = m_doc->fixture(fid))
                    names << f->name();
            item->setToolTip(0, names.isEmpty()
                ? tr("The lights that stand together here in the Lighting Studio. A cue on it "
                     "follows: a light added there is in the cue.")
                : tr("The lights that stand together here in the Lighting Studio. A cue on it "
                     "follows: a light added there is in the cue.\nLeft out, because they are "
                     "not lights: %1").arg(names.join(QStringLiteral(", "))));
        }
        return item;
    };

    QTreeWidgetItem *recent = section(tr("Recent"), 0);
    if (!m_recentHeld)
        m_recentShown = m_recent;
    for (const auto &r : std::as_const(m_recentShown))
        add(recent, r.first, r.second);
    m_libraryStale = m_recentHeld && m_recentShown != m_recent;

    // Fills a Library section with what @a u counts: most used first, then
    // by kind (groups, then values) and name. That order holds until another
    // cue is picked (rows jumped under the mouse at every drop): @a place is
    // whose it is, and what is new goes at the end.
    auto fillUsage = [this, &add](QTreeWidgetItem *into, const ShowTreeController::Usage &u, const QString &place) {
        struct Entry { int kind; quint32 id; int count; };
        QList<Entry> entries;
        for (auto it = u.sets.constBegin(); it != u.sets.constEnd(); ++it)
        {
            const GroupSet *gs = m_st->groupSet(it.key());
            if (gs != nullptr && gs->stage != 0)
                entries << Entry { LibStage, gs->stage, it.value() };
            else
                entries << Entry { LibSet, it.key(), it.value() };
        }
        for (auto it = u.groups.constBegin(); it != u.groups.constEnd(); ++it)
            entries << Entry { LibGroup, it.key(), it.value() };
        for (auto it = u.fixtures.constBegin(); it != u.fixtures.constEnd(); ++it)
            entries << Entry { LibFixture, it.key(), it.value() };
        for (auto it = u.palettes.constBegin(); it != u.palettes.constEnd(); ++it)
            entries << Entry { LibPalette, it.key(), it.value() };
        for (auto it = u.functions.constBegin(); it != u.functions.constEnd(); ++it)
            entries << Entry { LibFunction, it.key(), it.value() };
        QList<QPair<Entry, QTreeWidgetItem *>> made;
        for (const Entry &e : entries)
            if (QTreeWidgetItem *item = add(into, e.kind, e.id))
            {
                item->setText(0, tr("%1 ×%2").arg(item->text(0)).arg(e.count));
                made << qMakePair(e, item);
            }
        // Most used first, then by kind (groups, then values) and name.
        std::sort(made.begin(), made.end(), [](const QPair<Entry, QTreeWidgetItem *> &a,
                                               const QPair<Entry, QTreeWidgetItem *> &b) {
            if (a.first.count != b.first.count)
                return a.first.count > b.first.count;
            if (a.first.kind != b.first.kind)
                return a.first.kind < b.first.kind;
            return a.second->text(0).compare(b.second->text(0), Qt::CaseInsensitive) < 0;
        });
        QList<QPair<int, quint32>> &held = m_usageOrder[place];
        QList<QPair<int, quint32>> fresh;
        for (const auto &m : made)
        {
            const QPair<int, quint32> key(m.first.kind, m.first.id);
            fresh << key;
            if (!held.contains(key))
                held << key;
        }
        std::stable_sort(made.begin(), made.end(), [&held](const QPair<Entry, QTreeWidgetItem *> &a,
                                                           const QPair<Entry, QTreeWidgetItem *> &b) {
            return held.indexOf(qMakePair(a.first.kind, a.first.id)) < held.indexOf(qMakePair(b.first.kind, b.first.id));
        });
        for (int i = 0; i < made.count() && !m_libraryStale; ++i)
            m_libraryStale = fresh.at(i) != qMakePair(made.at(i).first.kind, made.at(i).first.id);
        for (const auto &m : made)
            into->removeChild(m.second);
        for (const auto &m : made)
            into->addChild(m.second);
        if (made.isEmpty())
        {
            QTreeWidgetItem *none = new QTreeWidgetItem(into);
            none->setText(0, tr("(nothing yet)"));
            none->setFlags(Qt::ItemIsEnabled);
            none->setData(0, KindRole, LibFolder);
        }
    };

    // In this song: what the song section the selection is in uses -- the
    // same rows as below, over that section only, to keep a song's context.
    m_librarySection.clear();
    {
        ShowTree::Section sec;
        const quint32 listId = currentListId();
        if (listId != invalidId() && currentSection(&sec))
        {
            m_librarySection = sectionKey(listId, sec);
            QTreeWidgetItem *inSong = section(tr("In this song: %1").arg(sectionTitle(sec)), 4);
            inSong->setData(0, PathRole, QStringLiteral("In this song"));
            inSong->setToolTip(0, tr("What this song section of the cue list uses, most used first."));
            fillUsage(inSong, m_st->usageInSection(listId, sec), QStringLiteral("song ") + m_librarySection);
        }
    }

    // In this cue list (D20): what the selected list already uses, most
    // used first -- a song mostly reuses its own vocabulary.
    m_libraryList = currentListId();
    if (m_libraryList != invalidId())
        fillUsage(section(tr("In this cue list"), 3), m_st->usageInList(m_libraryList),
                  QStringLiteral("list %1").arg(m_libraryList));
    QTreeWidgetItem *pinned = section(tr("Pinned"), 1);
    for (const auto &p : m_pinned)
        add(pinned, p.first, p.second);
    QTreeWidgetItem *all = section(tr("All"), 2);

    auto folder = [](QTreeWidgetItem *parent, const QString &name) {
        QTreeWidgetItem *f = new QTreeWidgetItem(parent);
        f->setText(0, name);
        f->setData(0, KindRole, LibFolder);
        f->setFlags(Qt::ItemIsEnabled);
        return f;
    };

    // Targets (§3B): points, areas and lines from the Lighting Studio;
    // dropped, a Position that aims at them.
    {
        const MonitorProperties *mp = m_doc->monitorProperties();
        QList<StageTarget *> tl = mp == nullptr ? QList<StageTarget *>() : mp->stageTargets();
        // Not who the blocking in edit has off stage: nothing to aim at there.
        tl.removeIf([mp](const StageTarget *t) { return !mp->targetOnStage(t); });
        std::sort(tl.begin(), tl.end(), [](const StageTarget *a, const StageTarget *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        if (!tl.isEmpty())
        {
            QTreeWidgetItem *targetsFolder = folder(all, tr("Targets"));
            targetsFolder->setData(0, PathRole, QStringLiteral("Targets"));
            targetsFolder->setToolTip(0, tr("Drop on a layer or a cue: Position aims at it. A line "
                                            "spreads the lights along it (Spread, Grouping, Cross)."));
            for (const StageTarget *t : tl)
                add(targetsFolder, LibTarget, t->id());
        }
    }

    // Blocking (BLOCKING.md): Default and the show's sets; dropped on a
    // cue (or the selected cues), where the targets stand from it on.
    {
        const MonitorProperties *mp = m_doc->monitorProperties();
        if (mp != nullptr && ShowFeatures::isOn(ShowFeatures::Blocking))
        {
            QTreeWidgetItem *blocking = folder(all, tr("Blocking"));
            blocking->setData(0, PathRole, QStringLiteral("Blocking"));
            blocking->setToolTip(0, tr("Where the stage targets stand. Drop one on a cue (or on the selected "
                                       "cues): it uses it from there on, as the cue page's Blocking does. "
                                       "Save Positions as Blocking… in the Studio makes one."));
            const QString useTip = tr("%1: drop on a cue to use it from there on");
            if (QTreeWidgetItem *row = add(blocking, LibBlocking, MonitorProperties::defaultBlocking()))
                row->setToolTip(0, useTip.arg(row->text(0)));
            for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
                if (QTreeWidgetItem *row = add(blocking, LibBlocking, b.id))
                    row->setToolTip(0, useTip.arg(row->text(0)));
        }
    }

    // Reusable layers and cues (P4): drop one on a cue for a use there.
    {
        QTreeWidgetItem *reuse = folder(all, tr("Reusable"));
        reuse->setData(0, PathRole, QStringLiteral("Reusable"));
        reuse->setToolTip(0, tr("Layers and cues made reusable (right-click a layer or cue in the tree → Make "
                                "reusable…). Drop one on a cue: a layer in it, or a cue after it -- every use "
                                "live-linked."));
        QList<QPair<QString, quint32>> items;
        for (const ReusableLayer &r : m_st->reusableLayers())
            items << qMakePair(r.name, r.id);
        for (const ReusableCue &r : m_st->reusableCues())
            items << qMakePair(r.name, r.id);
        std::sort(items.begin(), items.end(), [](const QPair<QString, quint32> &a, const QPair<QString, quint32> &b) {
            return a.first.compare(b.first, Qt::CaseInsensitive) < 0;
        });
        for (const auto &r : items)
            if (QTreeWidgetItem *it = add(reuse, LibReusable, r.second))
                it->setToolTip(0, tr("Used by:\n%1").arg(reusableUsedBy(r.second).join(QStringLiteral("\n"))));
        if (items.isEmpty())
        {
            QTreeWidgetItem *none = new QTreeWidgetItem(reuse);
            none->setText(0, tr("(none yet: right-click a layer or a cue → Make reusable…)"));
            none->setFlags(Qt::ItemIsEnabled);
            none->setData(0, KindRole, LibFolder);
        }
    }

    // Groups in the Fixture Manager's folders (FixtureGroup::path), nested
    // the same way: folders first, then the groups, each by name.
    QTreeWidgetItem *groups = folder(all, tr("Fixture Groups"));
    groups->setToolTip(0, tr("Lights grouped to be lit together. To make one, select lights or groups, "
                             "right-click → New Fixture Group"));
    groups->setData(0, PathRole, QStringLiteral("Groups"));
    QHash<QString, QTreeWidgetItem *> groupFolders;
    std::function<QTreeWidgetItem *(const QString &)> groupFolder = [&](const QString &path) {
        if (path.isEmpty())
            return groups;
        if (QTreeWidgetItem *have = groupFolders.value(path))
            return have;
        const int slash = path.lastIndexOf(QLatin1Char('/'));
        QTreeWidgetItem *f = folder(groupFolder(slash < 0 ? QString() : path.left(slash)),
                                    slash < 0 ? path : path.mid(slash + 1));
        f->setIcon(0, QIcon(":/folder.png"));
        f->setData(0, PathRole, QStringLiteral("Groups/") + path);
        groupFolders.insert(path, f);
        return f;
    };
    auto groupPath = [](const FixtureGroup *g) {
        QStringList parts = g->path().split(QLatin1Char('/'), Qt::SkipEmptyParts);
        for (QString &part : parts)
            part = part.trimmed();
        parts.removeAll(QString());
        return parts.join(QLatin1Char('/'));
    };
    QList<FixtureGroup *> gl = m_doc->fixtureGroups();
    QStringList paths;
    for (const FixtureGroup *g : gl)
        if (!groupPath(g).isEmpty() && !paths.contains(groupPath(g)))
            paths << groupPath(g);
    std::sort(paths.begin(), paths.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    for (const QString &path : paths)
        groupFolder(path);
    std::sort(gl.begin(), gl.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (const FixtureGroup *g : gl)
    {
        // Its fixtures under it, in the group's order: one is a layer on its
        // own by a drag, and the filter finds it by name ("wand") inside the
        // group it belongs to.
        QTreeWidgetItem *gi = add(groupFolder(groupPath(g)), LibGroup, g->id());
        if (gi == nullptr)
            continue;
        QList<quint32> members;
        for (quint32 fid : g->fixtureList())
            if (!members.contains(fid))
                members << fid;
        for (quint32 fid : members)
            add(gi, LibFixture, fid);
    }

    // Sets from before 0.7: they play on, until each is made a fixture group.
    {
        QList<GroupSet> gsl;
        for (const GroupSet &gs : m_st->groupSets())
            if (gs.stage == 0)
                gsl << gs;
        std::sort(gsl.begin(), gsl.end(), [](const GroupSet &a, const GroupSet &b) {
            return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
        });
        for (const GroupSet &gs : gsl)
            if (QTreeWidgetItem *row = add(groups, LibSet, gs.id))
                row->setToolTip(0, tr("A set made in an earlier version. It plays as it did. Right-click → "
                                      "Turn into a Fixture Group"));
    }

    // Stage Groups (the Lighting Studio's Plot layers) with lights in them,
    // nested as they are there, their own lights under each.
    if (const MonitorProperties *mp = m_doc->monitorProperties())
    {
        QTreeWidgetItem *stage = nullptr;
        std::function<void(quint32, QTreeWidgetItem *, int)> fill = [&](quint32 parentId, QTreeWidgetItem *into,
                                                                        int guard) {
            QList<MonitorProperties::MonitorGroup> inside = mp->childGroups(parentId);
            std::sort(inside.begin(), inside.end(),
                      [](const MonitorProperties::MonitorGroup &a, const MonitorProperties::MonitorGroup &b) {
                return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
            });
            for (const MonitorProperties::MonitorGroup &g : std::as_const(inside))
            {
                const QList<quint32> lights = m_st->stageLights(g.id);
                if (lights.isEmpty())
                    continue;
                if (stage == nullptr)
                {
                    stage = folder(all, tr("Stage Groups"));
                    stage->setData(0, PathRole, QStringLiteral("Stage Groups"));
                    stage->setToolTip(0, tr("Things that stand together, grouped in the Lighting Studio. Drag "
                                            "one onto a cue to light every light in it"));
                }
                QTreeWidgetItem *row = add(into != nullptr ? into : stage, LibStage, g.id);
                if (row == nullptr)
                    continue;
                if (guard > 0)
                    fill(g.id, row, guard - 1);
                for (quint32 fid : lights)
                    if (mp->stageGroupOf(fid) == g.id)
                        add(row, LibFixture, fid);
            }
        };
        fill(0, nullptr, 32);
    }

    // Fixtures in no fixture group (a WLED just added, a spare): a row each, so a
    // layer can target one without a group made first. Only the patched,
    // ungrouped ones, to keep this short; a grouped fixture is under its
    // group's row, a staged one waits in the Fixture Manager's inventory.
    {
        QSet<quint32> grouped;
        for (const FixtureGroup *g : m_doc->fixtureGroups())
            for (quint32 fid : g->fixtureList())
                grouped.insert(fid);
        QList<Fixture *> loose;
        for (Fixture *f : m_doc->fixtures())
        {
            if (f->isPatched() && !grouped.contains(f->id()))
                loose << f;
        }
        if (!loose.isEmpty())
        {
            std::sort(loose.begin(), loose.end(), [](const Fixture *x, const Fixture *y) {
                return x->name().compare(y->name(), Qt::CaseInsensitive) < 0;
            });
            QTreeWidgetItem *fx = folder(all, tr("Not in a Group"));
            fx->setData(0, PathRole, QStringLiteral("Fixtures"));
            fx->setToolTip(0, tr("Patched fixtures that are in no fixture group. Drag one onto a cue like a group: the layer "
                                 "is just that fixture. Type a name or model in the filter to find one."));
            for (const Fixture *f : loose)
                if (QTreeWidgetItem *it = add(fx, LibFixture, f->id()))
                {
                    const QString model = f->fixtureDef() == nullptr || f->fixtureDef()->manufacturer() == QLatin1String("Generic")
                                              ? QString() : f->fixtureDef()->model();
                    if (!model.isEmpty() && !it->text(0).contains(model, Qt::CaseInsensitive))
                        it->setText(0, tr("%1 (%2)").arg(it->text(0), model));
                }
        }
    }

    // Palettes (R2): by type with the folders under each, or folders first.
    buildLibraryPalettes(all, add);

    QTreeWidgetItem *funcs = folder(all, tr("Functions"));
    funcs->setToolTip(0, tr("Played as they are: a layer each, not taken apart into groups and palettes"));
    QList<Function *> fl;
    for (Function *f : m_doc->functions())
        if (f->isVisible() && !m_st->isGenerated(f->id()) && f->type() != Function::ChaserType)
            fl << f;
    std::sort(fl.begin(), fl.end(), [](const Function *a, const Function *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (const Function *f : fl)
        add(funcs, LibFunction, f->id());

    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
    {
        QTreeWidgetItem *item = *it;
        const int kind = item->data(0, KindRole).toInt();
        const QString key = openKey(item);
        if (first)
            item->setExpanded(kind == LibSection);
        else
            // A heading is open unless it was closed by hand; All is as it was.
            item->setExpanded(open.contains(key)
                              || (kind == LibSection && item != all
                                  && !m_libraryShut.contains(item->data(0, IdRole).toInt())));
    }
    applyNoteMarks();           // the ✎ on Library rows that have notes
    if (!m_filter->text().isEmpty())
        slotFilterChanged(m_filter->text());
    keepLibraryPlace(place);
    /* Board Q264: an effect just saved from the designer is named here.
       The row is opened to type by the LAST reload of the burst: the
       designer's preview scene leaving the show, the palette added and the
       ops changing each restart m_libraryTimer, so while it is still
       running this is not the last one and the id waits. */
    if (m_libRenameAfterReload != QLCPalette::invalidId() && !m_libraryTimer->isActive())
    {
        const quint32 pid = m_libRenameAfterReload;
        m_libRenameAfterReload = QLCPalette::invalidId();
        if (m_doc->palette(pid) != nullptr)
        {
            selectLibraryPalette(pid);
            startLibraryRename();
        }
    }
}

/* Another cue picked: the Library's rows go in order again. Reloaded only
   when that changes something -- a pick must stay quick. */
void ShowTreeView::releaseLibraryOrder(quint32 cue)
{
    m_usageCue = cue;
    m_usageOrder.clear();
    m_recentHeld = false;
    if (m_libraryStale)
        m_libraryTimer->start();
}

ShowTreeView::LibraryPlace ShowTreeView::libraryPlace() const
{
    LibraryPlace out;
    // The row in hand (the one last dragged), else the top one.
    QTreeWidgetItem *row = m_library->currentItem();
    if (row == nullptr || !m_library->viewport()->rect().intersects(m_library->visualItemRect(row)))
        row = m_library->itemAt(QPoint(2, 2));
    if (row == nullptr)
        return out;
    out.y = m_library->visualItemRect(row).top();
    out.scroll = m_library->verticalScrollBar()->value();
    for (; row != nullptr; row = row->parent())
        out.path.prepend(qMakePair(row->data(0, KindRole).toInt(),
                                   row->data(0, IdRole).toUInt() != 0 ? row->data(0, IdRole).toString()
                                                                       : row->data(0, PathRole).toString()));
    return out;
}

/* The rows rebuilt: the one at @a place is back where it was in the view, with
   rows come or gone over it. */
void ShowTreeView::keepLibraryPlace(const LibraryPlace &place)
{
    if (place.path.isEmpty())
        return;
    QTreeWidgetItem *at = m_library->invisibleRootItem();
    for (const auto &step : place.path)
    {
        QTreeWidgetItem *next = nullptr;
        for (int i = 0; i < at->childCount() && next == nullptr; ++i)
        {
            QTreeWidgetItem *c = at->child(i);
            const QString id = c->data(0, IdRole).toUInt() != 0 ? c->data(0, IdRole).toString()
                                                                : c->data(0, PathRole).toString();
            if (c->data(0, KindRole).toInt() == step.first && id == step.second)
                next = c;
        }
        if (next == nullptr)
            break;
        at = next;
    }
    QScrollBar *bar = m_library->verticalScrollBar();
    m_library->doItemsLayout();
    bar->setValue(place.scroll);
    if (at == m_library->invisibleRootItem())
        return;
    const QRect r = m_library->visualItemRect(at);
    if (!r.isValid())
        return;
    const int off = r.top() - place.y;
    bar->setValue(bar->value() + (m_library->verticalScrollMode() == QAbstractItemView::ScrollPerPixel
                                      ? off : off / qMax(1, r.height())));
}

void ShowTreeView::noteShutLibrarySections()
{
    /* By its place, not its name: "In this song: …" is named for the song,
       and closed for one song it stays closed for the next. A heading with
       nothing under it says nothing, so it keeps what it was. */
    for (int i = 0; i < m_library->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem *item = m_library->topLevelItem(i);
        if (item->data(0, KindRole).toInt() != LibSection || item->childCount() == 0)
            continue;
        if (item->isExpanded())
            m_libraryShut.remove(item->data(0, IdRole).toInt());
        else
            m_libraryShut.insert(item->data(0, IdRole).toInt());
    }
}

void ShowTreeView::slotFilterChanged(const QString &text)
{
    // Starting to filter: remember which folders were open, to go back to
    // when the filter is cleared (filtering opens what it finds).
    if (!text.isEmpty() && !m_filtering)
    {
        m_openWithoutFilter.clear();
        noteShutLibrarySections();
        for (QTreeWidgetItemIterator it(m_library); *it; ++it)
            if ((*it)->isExpanded())
            {
                const QString path = (*it)->data(0, PathRole).toString();
                m_openWithoutFilter.insert(path.isEmpty() ? (*it)->text(0) + QLatin1Char('/')
                                                            + QString::number((*it)->data(0, KindRole).toInt())
                                                          : path);
            }
    }
    const bool wasFiltering = m_filtering;
    m_filtering = !text.isEmpty();

    // A row stays when it matches or anything under it does; a folder
    // whose name matches ("Movers") shows everything in it, at any depth.
    std::function<bool(QTreeWidgetItem *, bool)> apply = [&](QTreeWidgetItem *item, bool inMatch) {
        const int kind = item->data(0, KindRole).toInt();
        const bool folder = (kind == LibFolder || kind == LibPaletteFolder) && !item->data(0, PathRole).toString().isEmpty()
                            && item->data(0, PathRole).toString() != QLatin1String("Groups")
                            && !item->data(0, PathRole).toString().endsWith(QLatin1String(":/"));
        const bool leaf = kind != LibSection && kind != LibFolder && kind != LibPaletteFolder;
        const bool match = text.isEmpty() || inMatch
                           || ((leaf || folder) && item->text(0).contains(text, Qt::CaseInsensitive));
        bool any = false;
        for (int i = 0; i < item->childCount(); ++i)
            any |= apply(item->child(i), match && !text.isEmpty());
        const bool show = match || any || kind == LibSection;
        item->setHidden(!show);
        // A group found by its own name stays shut (its fixtures are there to
        // open); one found by a fixture in it ("wand") opens to show it.
        if (!text.isEmpty() && any && !(kind == LibGroup && match))
            item->setExpanded(true);
        return match || any;
    };
    for (int i = 0; i < m_library->topLevelItemCount(); ++i)
        apply(m_library->topLevelItem(i), false);

    // Cleared: the folders the filter opened close again.
    if (text.isEmpty() && wasFiltering)
        for (QTreeWidgetItemIterator it(m_library); *it; ++it)
        {
            QTreeWidgetItem *item = *it;
            if (item->data(0, KindRole).toInt() == LibSection && m_libraryShut.contains(item->data(0, IdRole).toInt()))
                item->setExpanded(false);
            if (item->data(0, KindRole).toInt() != LibFolder && item->data(0, KindRole).toInt() != LibPaletteFolder)
                continue;
            const QString path = item->data(0, PathRole).toString();
            item->setExpanded(m_openWithoutFilter.contains(
                path.isEmpty() ? item->text(0) + QLatin1Char('/') + QString::number(LibFolder) : path));
        }
    // Stay on what is selected -- when the text changed, not on a reload.
    if (m_library->property("keepFilter").toString() != text)
    {
        m_library->setProperty("keepFilter", text);
        TreeKeepView::reveal(m_library);
    }
}

void ShowTreeView::slotLibraryContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    fillLibraryMenu(&menu, m_library->itemAt(pos));
    if (!menu.isEmpty())
        menu.exec(m_library->viewport()->mapToGlobal(pos));
}

/* The Library's right-click menus, laid out by the canon (ContextMenu,
   docs/design/CONTEXT_MENUS.md): a fixture group or fixture gets the same
   menu here as in the Fixtures tab, Build and the Plot (ContextMenus::rig),
   with the Library's own Pin and Make Set… beside it. */
static void libraryTarget(const ShowTreeView *view, QTreeWidget *tree, quint32 *cue, quint32 *layer, Target *carried);

void ShowTreeView::fillLibraryMenu(QMenu *out, QTreeWidgetItem *item)
{
    if (item == nullptr || out == nullptr)
        return;
    ContextMenu menu(out);
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    const bool paletteHeading = kind == LibFolder && item->data(0, PathRole).toString().startsWith(QLatin1String("Palettes"));
    if (kind == LibPaletteFolder || paletteHeading)
    {
        // R2: a palette folder (or the Palettes heading, or a type under it).
        if (!item->isSelected())
            m_library->setCurrentItem(item);
        const QString folder = kind == LibPaletteFolder ? item->data(0, FolderRole).toString() : QString();
        fillNewPaletteMenu(menu.addMenu(ContextMenu::Kind, tr("New Palette")), folder);
        menu.add(ContextMenu::Organise, tr("New Folder…"), [this]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("New Folder"), tr("Folder name"), QLineEdit::Normal,
                                                    QString(), &ok);
            if (ok && !n.trimmed().isEmpty())
                newPaletteFolder(n.trimmed());
        }, QStringLiteral("stNewPaletteFolder"));
        QAction *byType = menu.add(ContextMenu::View, tr("Group by Type"), std::function<void()>(),
                                   QStringLiteral("stPaletteByType"));
        byType->setCheckable(true);
        byType->setChecked(m_paletteByType);
        connect(byType, &QAction::toggled, this, [this](bool on) { setPaletteGroupByType(on); });
        if (kind == LibPaletteFolder && !folder.isEmpty())
        {
            menu.add(ContextMenu::Edit, tr("Rename Folder"), [this]() { startLibraryRename(); });
            menu.add(ContextMenu::Remove, tr("Delete Folder"), [this]() { deleteLibrarySelection(); })
                ->setToolTip(tr("Its palettes move up a level; none is deleted"));
        }
        return;
    }
    if (kind == LibBlocking)
    {
        // The cue page's Blocking, from here: the selected cue(s) on.
        menu.add(ContextMenu::Place, tr("Use from This Cue On"), [this, id]() {
            const quint32 cue = currentCueId();
            if (cue == invalidId() || !dropBlocking(cue, id))
                m_hint->setText(tr("Select a cue of a cue list in the tree first"));
        }, QStringLiteral("stUseBlocking"));
        return;
    }
    if (kind == LibReusable)
    {
        // P4: put it in, who uses it, rename, delete.
        const QString name = m_st->reusableName(id);
        // Every one selected, the one clicked first; what needs one is off on more.
        QList<quint32> all { id };
        if (item->isSelected())
            for (QTreeWidgetItem *sel : m_library->selectedItems())
                if (sel->data(0, KindRole).toInt() == LibReusable && !all.contains(sel->data(0, IdRole).toUInt()))
                    all << sel->data(0, IdRole).toUInt();
        const QString several = all.size() > 1 ? tr("Select one to do this") : QString();
        menu.add(ContextMenu::Place, tr("Use in the Selected Cue"), [this, all]() {
            const quint32 cue = currentCueId();
            if (cue == invalidId())
                m_hint->setText(tr("Select a cue in the tree first"));
            else
                dropReusables(cue, all);
        });
        QMenu *usedBy = menu.addMenu(ContextMenu::Kind, ContextMenus::usedByText(), QStringLiteral("ctxUsedBy"));
        const QList<ShowTreeController::ReusableUse> uses = m_st->reusableUses(id);
        for (const ShowTreeController::ReusableUse &u : uses)
            usedBy->addAction(u.label, this, [this, u]() {
                if (u.layer != invalidId())
                    selectNode(u.layer, u.cue);
                else
                    selectNode(u.cue);
            });
        for (const QString &x : reusableUsedBy(id))
            if (x.startsWith(tr("VC button")) || x.startsWith(tr("reusable cue")))
                usedBy->addAction(x)->setEnabled(false);
        if (usedBy->isEmpty())
            usedBy->addAction(tr("(not used)"))->setEnabled(false);
        if (m_st->reusableCue(id) != nullptr)
        {
            // Q215: Copy and Paste both make a copy in the library.
            QAction *copyRc = menu.add(ContextMenu::Edit, tr("Copy"), [this, id]() {
                m_libraryClip = id;
                m_hint->setText(tr("Copied reusable cue “%1”: ⌘V pastes a copy in the library").arg(m_st->reusableName(id)));
            }, QStringLiteral("stCopyReusable"));
            copyRc->setShortcut(QKeySequence::Copy);
            FocusMenu::setAvailable(copyRc, several, QString());
            QAction *pasteRc = menu.add(ContextMenu::Edit, tr("Paste"), [this]() { pasteReusableCue(); },
                                        QStringLiteral("stPasteReusable"));
            pasteRc->setShortcut(QKeySequence::Paste);
            pasteRc->setEnabled(m_st->reusableCue(m_libraryClip) != nullptr);
            menu.add(ContextMenu::Edit, all.size() > 1 ? tr("Duplicate %1").arg(all.size()) : tr("Duplicate"),
                     [this, all]() {
                for (quint32 r : all)
                    duplicateReusableCueRow(r);
            },
                     QStringLiteral("stDuplicateReusable"))->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
        }
        QAction *renameRc = menu.add(ContextMenu::Edit, tr("Rename…"), [this, id, name]() {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Rename"), tr("Name"), QLineEdit::Normal, name, &ok);
            if (ok)
                m_st->renameReusable(id, n);
        });
        FocusMenu::setAvailable(renameRc, several, QString());
        menu.add(ContextMenu::Remove, all.size() > 1 ? tr("Delete %1…").arg(all.size()) : tr("Delete…"), [this, all]() {
            for (quint32 r : all)
                if (!deleteReusable(r))
                    break;                  // Cancel stops at that one
        });
        return;
    }
    if (kind != LibGroup && kind != LibFixture && kind != LibPalette && kind != LibFunction && kind != LibSet
        && kind != LibStage)
        return;
    if (!item->isSelected())
        m_library->setCurrentItem(item);
    QList<quint32> selGroups, selFixtures;
    for (QTreeWidgetItem *sel : m_library->selectedItems())
    {
        const int k = sel->data(0, KindRole).toInt();
        const quint32 sid = sel->data(0, IdRole).toUInt();
        if (k == LibGroup && !selGroups.contains(sid))
            selGroups << sid;
        else if (k == LibFixture && !selFixtures.contains(sid))
            selFixtures << sid;
    }

    // ---- The Library's grouping: a fixture group of what is selected ----
    auto createGroup = [this]() { createGroupFromLibrary(); };
    // An old set, or a mix with one, is not a group: this is all it can do.
    const bool rigRow = kind == LibGroup || kind == LibFixture || kind == LibStage;
    if (!rigRow && (kind == LibSet || m_library->selectedItems().count() > 1))
        menu.add(ContextMenu::Organise, ContextMenus::createGroupFromSelectionText(), createGroup,
                 QStringLiteral("ctxCreateGroupFromSelection"));

    // ---- A group of either kind, or a fixture: the canon's menu, as everywhere ----
    if (rigRow)
    {
        ContextMenus::RigPlace place;
        place.parent = this;
        QList<QPair<int, quint32> > keep;
        bool sets = false;
        for (QTreeWidgetItem *sel : m_library->selectedItems())
        {
            const int k = sel->data(0, KindRole).toInt();
            const quint32 sid = sel->data(0, IdRole).toUInt();
            sets = sets || k == LibSet;
            keep << qMakePair(k, sid);
            if (k == LibStage && !place.stageGroups.contains(sid))
                place.stageGroups << sid;
        }
        // The same rows stay picked: the list is built again.
        place.changed = [this, keep]() {
            m_libraryTimer->stop();
            reloadLibrary();
            selectLibraryRows(keep);
        };
        place.selectGroups = [this](const QList<quint32> &ids) {
            // What to do with them: a fixture group of them, offered next.
            m_hint->setText(tr("%1 similar groups selected: right-click → New Fixture Group to keep them as one")
                                .arg(selectLibraryGroups(ids)));
        };
        place.selectFixtures = [this](const QList<quint32> &ids) {
            QList<QPair<int, quint32> > rows;
            for (quint32 f : ids)
                rows << qMakePair(int(LibFixture), f);
            selectLibraryRows(rows);
        };
        if (sets)
            place.createGroup = createGroup;    // old sets selected too
        ContextMenus::rig(menu, m_doc, selGroups, selFixtures, place);
    }

    // ---- The Library's own: pinning, sets ----
    const bool pinned = isPinned(kind, id);
    // Everything selected, as the rest of the menu acts on.
    QList<QPair<int, quint32> > pins;
    for (QTreeWidgetItem *sel : m_library->selectedItems())
    {
        const QPair<int, quint32> pin(sel->data(0, KindRole).toInt(), sel->data(0, IdRole).toUInt());
        if ((pin.first == LibGroup || pin.first == LibFixture || pin.first == LibPalette || pin.first == LibFunction
             || pin.first == LibSet || pin.first == LibStage) && !pins.contains(pin))
            pins << pin;
    }
    menu.add(ContextMenu::Place, pinned ? tr("Unpin") : tr("Pin"), [this, pins, pinned]() {
        for (const QPair<int, quint32> &pin : pins)
            setPinned(pin.first, pin.second, !pinned);
    }, QStringLiteral("stPin"));
    if (kind == LibSet)
    {
        menu.add(ContextMenu::Kind, tr("Turn into a Fixture Group"), [this, id]() { convertSet(id); },
                 QStringLiteral("stConvertSet"))
            ->setToolTip(tr("Makes a fixture group of its lights and uses it in every cue this set is in"));
        if (!selGroups.isEmpty() || !selFixtures.isEmpty())
            menu.add(ContextMenu::Kind, tr("Set Members to the %n Selected Group(s)", "",
                                           int(selGroups.count() + selFixtures.count())),
                     [this, id, selGroups, selFixtures]() {
                if (!m_st->setGroupSetMembers(id, selGroups, selFixtures))
                    QMessageBox::information(this, tr("Group set"),
                                             tr("Not changed: a child layer under a layer on this set "
                                                "would no longer be part of it."));
            });
        menu.add(ContextMenu::Edit, tr("Rename Set…"), [this, id]() {
            const GroupSet *gs = m_st->groupSet(id);
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Rename Set"), tr("Name"), QLineEdit::Normal,
                                                    gs == nullptr ? QString() : gs->name, &ok);
            if (ok)
                m_st->renameGroupSet(id, n);
        });
        menu.add(ContextMenu::Remove, tr("Delete Set"), [this, id]() {
            QString why;
            if (!m_st->removeGroupSet(id, &why) && !why.isEmpty())
                QMessageBox::information(this, tr("Delete Set"), why);
        });
    }
    if (kind == LibPalette && m_doc->palette(id) != nullptr)
    {
        // R2 (P-D8): the canon's palette menu, as in Build, a cue's look
        // rows and the Workbench (ContextMenus::palette).
        QList<quint32> pids;
        for (QTreeWidgetItem *sel : m_library->selectedItems())
            if (sel->data(0, KindRole).toInt() == LibPalette && !pids.contains(sel->data(0, IdRole).toUInt()))
                pids << sel->data(0, IdRole).toUInt();
        if (!pids.contains(id))
            pids = { id };
        pids.removeAll(id);
        pids.prepend(id);
        ContextMenus::PalettePlace place = paletteMenuPlace();
        place.renameInPlace = [this](quint32) { startLibraryRename(); };
        place.duplicated = [this](quint32 copy) {
            reloadLibrary();
            selectLibraryPalette(copy);
            editPalette(copy);
        };
        place.moveTo = [this](const QList<quint32> &ids, const QString &folder) { dropPalettesOnFolder(ids, folder); };
        place.remove = [this](const QList<quint32> &) { deleteLibrarySelection(); };
        /* Step Between (G2): two or more colour palettes selected step on
           the layer (or cue) selected in the tree, in the order selected. */
        QList<quint32> colours;
        for (quint32 pid : pids)
            if (const QLCPalette *p = m_doc->palette(pid))
                if (p->type() == QLCPalette::Color)
                    colours << pid;
        if (colours.count() >= 2 && colours.count() == pids.count() && m_libraryHost == nullptr)
        {
            QAction *step = menu.add(ContextMenu::Place, tr("Step Between"), [this, colours]() {
                quint32 cue, layer;
                Target carried;
                libraryTarget(this, m_tree, &cue, &layer, &carried);
                stepBetween(cue, layer, carried, colours);
            }, QStringLiteral("stStepBetween"));
            step->setToolTip(tr("The layer selected in the tree steps through these colours, a second each, each light "
                                "a step on from the next (a Palette Steps effect)"));
        }
        ContextMenus::palette(menu, m_doc, pids, place);
    }
    if (kind == LibFunction)
    {
        // Then the function's own menu, as in Build (ContextMenus::function).
        // On every function selected, as palettes and groups above: the
        // clicked one first (its name heads single-item labels).
        QList<quint32> fids { id };
        for (QTreeWidgetItem *sel : m_library->selectedItems())
            if (sel->data(0, KindRole).toInt() == LibFunction && !fids.contains(sel->data(0, IdRole).toUInt()))
                fids << sel->data(0, IdRole).toUInt();
        QList<quint32> scenes;
        for (quint32 fid : std::as_const(fids))
            if (const Function *f = m_doc->function(fid); f != nullptr && f->type() == Function::SceneType)
                scenes << fid;
        if (!scenes.isEmpty() && scenes.count() == fids.count())
            menu.add(ContextMenu::Place, scenes.count() > 1 ? tr("Adopt %1 as Hits").arg(scenes.count())
                                                            : tr("Adopt as a Hit"), [this, scenes]() {
                for (quint32 fid : scenes)
                    if (adoptAsLook(fid) == invalidId())
                        break;                          // its hint says why
            }, QStringLiteral("stAdoptAsLook"));
        ContextMenus::FunctionPlace place;
        place.parent = this;
        place.changed = [this]() { reloadLibrary(); };
        ContextMenus::function(menu, m_doc, fids, place);
    }
}

/* The Show Tree's way with a palette in the canon's palette menu
   (ContextMenus::palette): edit it in the Look Editor here (or the docked
   Workbench), Used By ▸ goes to the cue or look, a cue's one-off value can
   be made reusable. The Library, the look rows and the Workbench's layer
   rows all use it, so the palette's menu is the same in each. */
ContextMenus::PalettePlace ShowTreeView::paletteMenuPlace()
{
    ContextMenus::PalettePlace place;
    place.parent = this;
    place.edit = [this](quint32 pid) {
        /* Board Q264: Edit Effect opens the designer here as it does in
           Build (one editor, one meaning); the Look Editor keeps every
           other palette type. */
        const QLCPalette *p = m_doc->palette(pid);
        if (p != nullptr && p->type() == QLCPalette::Effect && designEffectPalette(pid))
            return;
        editPalette(pid);
    };
    place.showUse = [this](int kind, quint32 owner, quint32 layer) {
        if (kind == PaletteOps::Use::Cue || kind == PaletteOps::Use::Look)
        {
            if (layer != invalidId())
                selectNode(layer, owner);
            else
                selectNode(owner);
        }
        else if (kind == PaletteOps::Use::Scene)
            ProgrammingManager::openFunction(owner);
        else if (kind == PaletteOps::Use::EffectSlot)
            editPalette(owner);
    };
    place.makeReusable = [this](quint32 id) { makePaletteReusable(id); };
    place.changed = [this]() { reloadLibrary(); };
    return place;
}

void ShowTreeView::makePaletteReusable(quint32 id)
{
    const QLCPalette *p = m_doc->palette(id);
    if (p == nullptr || !m_st->isInlinePalette(id))
        return;
    bool ok = false;
    // Named as the show's palettes of that type are, to start with.
    // An effect by what it is and where it runs ("Fire Spread Lanterns").
    const QString suggested = p->type() == QLCPalette::Effect ? m_st->suggestEffectName(id)
                                                              : m_st->suggestPaletteName(p->type(), p->values());
    const QString n = QInputDialog::getText(this, tr("Make Reusable"), tr("Name"), QLineEdit::Normal,
                                            suggested, &ok);
    if (!ok || n.trimmed().isEmpty())
        return;
    const QString folder = m_st->suggestPaletteFolder(p->type());
    m_st->makeReusable(id, n.trimmed(), folder);
    reloadLibrary();
}

/****************************************************************************
 * Palettes in the Library (R2, docs/design/PROGRAMMING_ROLE_DESIGN.md §4.2, P-D8)
 ****************************************************************************/

void ShowTreeView::buildLibraryPalettes(QTreeWidgetItem *all,
                                        const std::function<QTreeWidgetItem *(QTreeWidgetItem *, int, quint32)> &add)
{
    PaletteOps *ops = m_doc->paletteOps();
    // The heading is the folder "none": a palette dropped on it is unfiled.
    QTreeWidgetItem *root = new QTreeWidgetItem(all);
    root->setText(0, tr("Palettes"));
    root->setData(0, KindRole, LibPaletteFolder);
    root->setData(0, FolderRole, QString());
    root->setData(0, PathRole, QStringLiteral("Palettes:/"));
    root->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
    root->setToolTip(0, tr("+ Palette (or right-click) makes one; F2 renames; drag onto a folder to file it "
                           "(folders hold any type); ⌫ deletes, saying where it is used. Effect design, .qxfx "
                           "and Bundles are in Build (the Everything view)."));

    QList<QLCPalette *> pl;
    for (QLCPalette *p : m_doc->palettes())
        if (!m_st->isInlinePalette(p->id()))
            pl << p;                    // one-off values: Recent only (D21)
    std::sort(pl.begin(), pl.end(), [](const QLCPalette *a, const QLCPalette *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });

    // Nested folder rows under @a parent for @a paths (their parents too),
    // first: folders before palettes.
    auto makeFolders = [](QTreeWidgetItem *parent, const QString &scope, const QStringList &paths) {
        QStringList withParents;
        for (const QString &path : paths)
        {
            const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            for (int i = 1; i <= parts.count(); ++i)
            {
                const QString pfx = parts.mid(0, i).join(QLatin1Char('/'));
                if (!withParents.contains(pfx))
                    withParents << pfx;
            }
        }
        std::sort(withParents.begin(), withParents.end(), [](const QString &a, const QString &b) {
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });
        QHash<QString, QTreeWidgetItem *> items;
        for (const QString &path : withParents)
        {
            const int slash = path.lastIndexOf(QLatin1Char('/'));
            QTreeWidgetItem *up = slash < 0 ? parent : items.value(path.left(slash), parent);
            QTreeWidgetItem *f = new QTreeWidgetItem(up);
            f->setText(0, slash < 0 ? path : path.mid(slash + 1));
            f->setIcon(0, QIcon(":/folder.png"));
            f->setData(0, KindRole, LibPaletteFolder);
            f->setData(0, FolderRole, path);
            f->setData(0, PathRole, QStringLiteral("Palettes:%1/%2").arg(scope, path));
            f->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
            f->setToolTip(0, tr("A palette folder: any type goes in it. Drop palettes here to file them."));
            items.insert(path, f);
        }
        return items;
    };

    if (!m_paletteByType)
    {
        // Folders first, any type in each; palettes in no folder below.
        const QHash<QString, QTreeWidgetItem *> items = makeFolders(root, QStringLiteral("*"), ops->folders());
        for (const QLCPalette *p : pl)
            add(items.value(PaletteOps::folderOf(p), root), LibPalette, p->id());
        return;
    }

    // By type (the default), each type's folders under it. A folder with
    // nothing in it yet has no type: it shows at the top.
    QStringList used;
    for (const QLCPalette *p : pl)
        used << PaletteOps::folderOf(p);
    QStringList empty;
    for (const QString &f : ops->folders())
    {
        bool hasAny = false;
        for (const QString &u : used)
            hasAny |= u == f || u.startsWith(f + QLatin1Char('/'));
        if (!hasAny)
            empty << f;
    }
    makeFolders(root, QStringLiteral("*"), empty);
    const QList<QPair<QString, QString>> kinds = {
        { KeyColour, tr("Colour") }, { KeyDimmer, tr("Dimmer") }, { KeyPosition, tr("Position") },
        { KeyFormation, tr("Formation") }, { KeyGobo, tr("Gobo") }, { KeyZoom, tr("Zoom") }, { KeyBeam, tr("Focus / Frost / Iris") },
        { KeyShutter, tr("Shutter") }, { KeyEffectPrefix, tr("Effects") } };
    QHash<QString, QList<const QLCPalette *>> byKind;
    for (const QLCPalette *p : pl)
    {
        QString key = m_st->keyForPalette(p->id());
        // A Formation (Q197) has a heading of its own, next to Position.
        if (key != KeyFormation && (isEffectKey(key) || !attributeKeys().contains(key)))
            key = isEffectKey(key) || key.isEmpty() ? KeyEffectPrefix : key;
        byKind[key] << p;
    }
    for (const auto &k : kinds)
    {
        const QList<const QLCPalette *> these = byKind.value(k.first);
        if (these.isEmpty())
            continue;
        QTreeWidgetItem *heading = new QTreeWidgetItem(root);
        heading->setText(0, k.second);
        heading->setData(0, KindRole, LibFolder);
        heading->setData(0, PathRole, QStringLiteral("Palettes/%1").arg(k.second));
        heading->setFlags(Qt::ItemIsEnabled);
        QStringList paths;
        for (const QLCPalette *p : these)
            if (!PaletteOps::folderOf(p).isEmpty())
                paths << PaletteOps::folderOf(p);
        const QHash<QString, QTreeWidgetItem *> items = makeFolders(heading, k.second, paths);
        for (const QLCPalette *p : these)
            add(items.value(PaletteOps::folderOf(p), heading), LibPalette, p->id());
    }
}

void ShowTreeView::fillNewPaletteMenu(QMenu *menu, const QString &folder)
{
    // What Programming offers, the same words.
    const QList<QPair<QString, QLCPalette::PaletteType>> types = {
        { tr("Colour"), QLCPalette::Color }, { tr("Dimmer"), QLCPalette::Dimmer },
        { tr("Pan/Tilt"), QLCPalette::PanTilt }, { tr("Aim"), QLCPalette::Aim },
        { tr("Beam (focus, frost, iris)"), QLCPalette::Beam }, { tr("Gobo"), QLCPalette::Gobo },
        { tr("Zoom"), QLCPalette::Zoom }, { tr("Shutter"), QLCPalette::Shutter },
        { tr("Effect"), QLCPalette::Effect } };     // strobing is one of those (UX-87)
    if (!folder.isEmpty())
        menu->addSection(tr("In %1").arg(folder));
    for (const auto &t : types)
    {
        const QLCPalette::PaletteType type = t.second;
        menu->addAction(t.first, this, [this, type]() {
            /* Board Q264: an effect is designed first and named when it is
               kept (Save in This Show…), so nothing empty is made and it is
               seen on lights before it has a name. Every other type is a
               palette to set in the Look Editor. */
            if (type == QLCPalette::Effect && designEffectPalette(QLCPalette::invalidId()))
                return;
            newPaletteFromLibrary(type);
        })->setObjectName(QStringLiteral("stNewPalette%1").arg(QLCPalette::typeToString(type)));
    }
}

QString ShowTreeView::libraryPaletteFolder() const
{
    QTreeWidgetItem *item = m_library->currentItem();
    if (item == nullptr)
        return QString();
    const int kind = item->data(0, KindRole).toInt();
    if (kind == LibPaletteFolder)
        return item->data(0, FolderRole).toString();
    if (kind == LibPalette)
        return PaletteOps::folderOf(m_doc->palette(item->data(0, IdRole).toUInt()));
    return QString();
}

void ShowTreeView::selectLibraryPalette(quint32 paletteId)
{
    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
    {
        if ((*it)->data(0, KindRole).toInt() != LibPalette || (*it)->data(0, IdRole).toUInt() != paletteId)
            continue;
        QTreeWidgetItem *top = *it;
        while (top->parent() != nullptr)
            top = top->parent();
        if (top->data(0, IdRole).toUInt() != 2)
            continue;                               // All's, not Recent's
        for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
            p->setExpanded(true);
        m_library->clearSelection();
        m_library->setCurrentItem(*it);
        (*it)->setSelected(true);
        m_library->scrollToItem(*it);
        return;
    }
}

bool ShowTreeView::showLibraryEffects()
{
    // The palettes section's Effects heading (reloadLibrary()): opened,
    // scrolled to and current.
    const QString path = QStringLiteral("Palettes/%1").arg(tr("Effects"));
    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
    {
        if ((*it)->data(0, KindRole).toInt() != LibFolder || (*it)->data(0, PathRole).toString() != path)
            continue;
        openLibrary();
        for (QTreeWidgetItem *p = *it; p != nullptr; p = p->parent())
            p->setExpanded(true);
        m_library->clearSelection();
        m_library->setCurrentItem(*it);
        m_library->scrollToItem(*it, QAbstractItemView::PositionAtTop);
        m_library->setFocus(Qt::OtherFocusReason);
        return true;
    }
    m_hint->setText(tr("No effect palettes yet: + Palette ▸ Effect in the Library makes one"));
    return false;
}

quint32 ShowTreeView::newPaletteFromLibrary(QLCPalette::PaletteType type)
{
    // In the folder selected in the Library, else where the show keeps
    // that type (as a typed value's palette is filed, §10.11).
    const QString folder = libraryPaletteFolder();
    const QString path = folder.isEmpty() ? m_st->suggestPaletteFolder(type) : PaletteOps::pathForFolder(folder);
    const quint32 id = m_doc->paletteOps()->create(type, path);
    if (id == QLCPalette::invalidId())
        return id;
    reloadLibrary();
    selectLibraryPalette(id);
    editPalette(id);
    m_hint->setText(tr("New palette “%1”: set it in the Look Editor; F2 in the Library renames it")
                    .arg(m_doc->palette(id)->name()));
    return id;
}

bool ShowTreeView::newPaletteFolder(const QString &name)
{
    const QString parent = libraryPaletteFolder();
    const QString folder = PaletteOps::cleanFolder(parent.isEmpty() ? name : parent + QLatin1Char('/') + name);
    if (!m_doc->paletteOps()->addFolder(folder))
    {
        m_hint->setText(tr("There is a folder “%1” already").arg(folder));
        return false;
    }
    reloadLibrary();
    return true;
}

bool ShowTreeView::startLibraryRename()
{
    // The row last clicked (the current one), whatever else is selected.
    QTreeWidgetItem *item = m_library->currentItem();
    if (item == nullptr)
        return false;
    const int kind = item->data(0, KindRole).toInt();
    QString text;
    if (kind == LibPalette)
    {
        const quint32 id = item->data(0, IdRole).toUInt();
        if (!m_doc->paletteOps()->isManaged(id))
            return false;
        text = m_doc->palette(id)->name();
    }
    else if (kind == LibPaletteFolder && !item->data(0, FolderRole).toString().isEmpty())
        text = item->text(0);
    else
        return false;
    openLibrary();
    item->setText(0, text);         // the bare name (no ★)
    item->setFlags(item->flags() | Qt::ItemIsEditable);
    m_libRenaming = true;
    m_libRenameItem = item;
    m_library->editItem(item, 0);
    return true;
}

void ShowTreeView::slotLibraryItemRenamed(QTreeWidgetItem *item, int column)
{
    if (!m_libRenaming || item != m_libRenameItem || column != 0)
        return;
    m_libRenaming = false;
    m_libRenameItem = nullptr;
    const QString name = item->text(0).trimmed();
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    const QString folder = item->data(0, FolderRole).toString();
    // After the editor is done with the row: the rename rebuilds the Library.
    QTimer::singleShot(0, this, [this, kind, id, folder, name]() {
        if (kind == LibPalette)
            m_doc->paletteOps()->rename(id, name);
        else
            m_doc->paletteOps()->renameFolder(folder, name);
        reloadLibrary();
        if (kind == LibPalette)
        {
            selectLibraryPalette(id);
            if (editedPalette() == id)
                m_lookEditor->setPalette(id);
        }
    });
}

bool ShowTreeView::deleteLibrarySelection()
{
    QList<quint32> pids;
    for (QTreeWidgetItem *sel : m_library->selectedItems())
        if (sel->data(0, KindRole).toInt() == LibPalette && m_doc->paletteOps()->isManaged(sel->data(0, IdRole).toUInt())
            && !pids.contains(sel->data(0, IdRole).toUInt()))
            pids << sel->data(0, IdRole).toUInt();
    QTreeWidgetItem *cur = m_library->currentItem();
    if (pids.isEmpty() && cur != nullptr && cur->data(0, KindRole).toInt() == LibReusable)
        return deleteReusable(cur->data(0, IdRole).toUInt());
    if (pids.isEmpty() && cur != nullptr && cur->data(0, KindRole).toInt() == LibPaletteFolder)
    {
        const QString folder = cur->data(0, FolderRole).toString();
        if (folder.isEmpty())
            return false;
        const int n = m_doc->paletteOps()->folderCount(folder);
        if (n > 0 && !confirm(tr("Delete folder"),
                              tr("Delete the folder “%1”? The %n palette(s) in it move up a level; nothing is "
                                 "deleted.", "", n).arg(folder)))
            return false;
        return m_doc->paletteOps()->removeFolder(folder);
    }
    if (pids.isEmpty())
        return false;
    // Asks, naming every cue, look, scene and VC button that uses each.
    if (!confirm(pids.count() > 1 ? tr("Delete palettes") : tr("Delete palette"),
                 UsedBy::deletePalettesQuestion(m_doc, pids)))
        return false;
    const bool editing = pids.contains(editedPalette());
    if (!m_doc->paletteOps()->remove(pids))
        return false;
    if (editing)
        editPalette(QLCPalette::invalidId());
    // Their uses went with them (open 26); Undo brings both back.
    updateInspector();
    return true;
}

bool ShowTreeView::dropPalettesOnFolder(const QList<quint32> &paletteIds, const QString &folder)
{
    QList<quint32> ids;
    for (quint32 id : paletteIds)
        if (m_doc->paletteOps()->isManaged(id))
            ids << id;
    if (ids.isEmpty() || !m_doc->paletteOps()->move(ids, folder))
        return false;
    reloadLibrary();
    selectLibraryPalette(ids.first());
    m_hint->setText(folder.isEmpty() ? tr("%n palette(s) in no folder", "", int(ids.count()))
                                     : tr("%n palette(s) → %1", "", int(ids.count())).arg(folder));
    return true;
}

void ShowTreeView::setPaletteGroupByType(bool byType)
{
    if (m_paletteByType == byType)
        return;
    m_paletteByType = byType;
    QSettings().setValue(QStringLiteral("showtree/libraryPalettesByType"), byType);
    reloadLibrary();
}

QStringList ShowTreeView::libraryPaletteRows() const
{
    QStringList out;
    QTreeWidgetItem *root = nullptr;
    for (QTreeWidgetItemIterator it(m_library); *it && root == nullptr; ++it)
        if ((*it)->data(0, PathRole).toString() == QLatin1String("Palettes:/"))
            root = *it;
    if (root == nullptr)
        return out;
    std::function<void(QTreeWidgetItem *, int)> walk = [&](QTreeWidgetItem *item, int depth) {
        for (int i = 0; i < item->childCount(); ++i)
        {
            QTreeWidgetItem *c = item->child(i);
            QString text = c->text(0);
            if (text.startsWith(QStringLiteral("★ ")))
                text = text.mid(2);
            if (c->data(0, KindRole).toInt() == LibPaletteFolder)
                text += QLatin1Char('/');
            out << QString(depth * 2, QLatin1Char(' ')) + text;
            walk(c, depth + 1);
        }
    };
    walk(root, 0);
    return out;
}

QString ShowTreeView::usedByText() const
{
    return m_lookEditor->usedByText();
}

void ShowTreeView::updateUsedBy(quint32 paletteId)
{
    // P-D13: where it is used, a click for the list (and a jump there).
    if (m_doc->palette(paletteId) == nullptr || m_st->isInlinePalette(paletteId))
    {
        m_lookEditor->setUsedBy(QString());
        return;
    }
    QString summary = UsedBy::paletteSummary(m_doc, paletteId);
    // Cues that changed a setting for themselves play a fork of it, which
    // an edit here doesn't reach: said, and listed under "which".
    const int forks = EffectRows::forksOf(m_doc, paletteId).count();
    if (forks > 0)
    {
        const QString own = forks == 1 ? tr("1 cue with its own copy") : tr("%1 cues with their own copy").arg(forks);
        summary = summary.isEmpty() ? own : QStringLiteral("%1 · %2").arg(summary, own);
    }
    m_lookEditor->setUsedBy(summary.isEmpty()
                            ? tr("Used by: nothing yet")
                            : tr("Used by: %1 — <a href=\"usedby\">which</a>").arg(summary.toHtmlEscaped()));
}

void ShowTreeView::usedByLinkActivated(const QString &link)
{
    const quint32 pid = m_lookEditor->paletteId();
    if (link != QLatin1String("usedby") || m_doc->palette(pid) == nullptr)
        return;
    QMenu menu(this);
    for (const PaletteOps::Use &u : m_doc->paletteOps()->usage(pid))
    {
        QAction *a = menu.addAction(u.label);
        if (u.kind == PaletteOps::Use::Cue || u.kind == PaletteOps::Use::Look)
            connect(a, &QAction::triggered, this, [this, u]() {
                if (u.layer != invalidId())
                    selectNode(u.layer, u.owner);
                else
                    selectNode(u.owner);
            });
        else
            a->setEnabled(false);
    }
    QSet<quint32> fns;
    for (const PaletteOps::Use &u : m_doc->paletteOps()->usage(pid))
        if (u.function != invalidId())
            fns.insert(u.function);
    for (const QString &vc : UsedBy::vcLines(fns))
        menu.addAction(vc)->setEnabled(false);
    // The forks: each cue's own copy, to go and fold it back.
    const QList<quint32> forks = EffectRows::forksOf(m_doc, pid);
    if (!forks.isEmpty())
        menu.addSection(tr("Own copies (not changed from here)"));
    for (quint32 fork : forks)
        for (const PaletteOps::Use &u : m_doc->paletteOps()->usage(fork))
        {
            QAction *a = menu.addAction(u.label);
            a->setObjectName(QStringLiteral("stUsedByFork"));
            if (u.kind == PaletteOps::Use::Cue || u.kind == PaletteOps::Use::Look)
                connect(a, &QAction::triggered, this, [this, u]() {
                    if (u.layer != invalidId())
                        selectNode(u.layer, u.owner);
                    else
                        selectNode(u.owner);
                });
            else
                a->setEnabled(false);
        }
    menu.exec(QCursor::pos());
}

/****************************************************************************
 * The Looks section (R3, docs/design/PROGRAMMING_ROLE_DESIGN.md §4.1)
 ****************************************************************************/

bool ShowTreeView::selectionInLooks() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    if (item == nullptr)
        return false;
    switch (item->data(0, KindRole).toInt())
    {
        case LookFolderNode:
        case HitsNode: return true;
        case ListNode: return m_st->isLooks(item->data(0, IdRole).toUInt());
        case CueNode: return m_st->isLook(item->data(0, IdRole).toUInt());
        case LayerNode:
        case MoveNode:
        case TrackedLayerNode: return m_st->isLook(item->data(0, CueRole).toUInt());
        default: break;
    }
    return false;
}

quint32 ShowTreeView::currentProductionId() const
{
    for (QTreeWidgetItem *item = m_tree->currentItem(); item != nullptr; item = item->parent())
        if (item->data(0, KindRole).toInt() == ProductionNode)
            return item->data(0, IdRole).toUInt();
    return m_st->productions().count() == 1 ? m_st->productions().first().id : invalidId();
}

QString ShowTreeView::currentLookFolder() const
{
    QTreeWidgetItem *item = m_tree->currentItem();
    return item != nullptr && item->data(0, KindRole).toInt() == LookFolderNode
           ? item->data(0, FolderRole).toString() : QString();
}

quint32 ShowTreeView::newSubCue()
{
    quint32 cueId = currentCueId();
    if (cueId == invalidId())
    {
        m_hint->setText(tr("Select a cue first: its sub-cues go under it"));
        return invalidId();
    }
    quint32 parent = cueId, after = invalidId();
    if (m_st->isSubCue(cueId, &parent))
        after = cueId;
    QString why;
    const quint32 id = m_st->addSubCue(parent, QString(), after, &why);
    if (id == invalidId())
    {
        m_hint->setText(why);
        return id;
    }
    selectNode(id);
    if (QTreeWidgetItem *item = m_tree->currentItem())
        m_tree->scrollToItem(item);
    return id;
}

ShowTreeView::CueConvertPlan ShowTreeView::cueConvertPlan(quint32 cueId) const
{
    CueConvertPlan plan;
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr || list->looks)
        return plan;
    // The selected cues (any kind), the clicked one first if it isn't.
    QList<quint32> sel;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == CueNode)
            sel << (*it)->data(0, IdRole).toUInt();
    if (!sel.contains(cueId))
        sel = { cueId };

    quint32 parent = invalidId();
    plan.toMain = m_st->isSubCue(cueId, &parent);
    for (quint32 id : sel)
    {
        const CueList *l = m_st->listOfCue(id);
        quint32 up = invalidId();
        const bool sub = m_st->isSubCue(id, &up);
        if (l == nullptr || l->looks || sub != plan.toMain)
            plan.why = tr("Select only sub-cues (to make them main cues) or only cues (to make them sub-cues).");
        else if (plan.toMain && up != parent)
            plan.why = tr("Select sub-cues of one cue: they go back after it.");
        else if (!plan.toMain && l != list)
            plan.why = tr("Select cues of one cue list.");
        if (!plan.why.isEmpty())
            break;
    }

    if (plan.toMain)
    {
        plan.offered = true;
        plan.ids = sel;
        plan.parent = parent;
        plan.text = sel.count() > 1 ? tr("Make Main Cues") : tr("Make Main Cue");
    }
    else
    {
        // In list order: the first selected is the cue the others go under.
        QList<quint32> ordered;
        for (const Cue &c : list->cues)
            if (sel.contains(c.id))
                ordered << c.id;
        if (!plan.why.isEmpty() || ordered.count() < 2)
        {
            // One cue: under the cue before it (the first has none).
            const int at = list->indexOf(cueId);
            if (at <= 0)
                return plan;
            plan.parent = list->cues.at(at - 1).id;
            plan.ids = { cueId };
            plan.text = tr("Make Sub-cue of %1").arg(m_st->cueNumber(*list, at - 1));
        }
        else
        {
            plan.parent = ordered.takeFirst();
            plan.ids = ordered;
            plan.text = tr("Make Sub-cues of %1").arg(m_st->cueNumber(*list, list->indexOf(plan.parent)));
        }
        plan.offered = true;
    }
    if (plan.why.isEmpty() && m_doc->mode() != Doc::Design)
        plan.why = tr("Design mode only: switch to Design to change what is a sub-cue.");
    return plan;
}

bool ShowTreeView::convertSelectedCues(int toMain, quint32 cueId)
{
    const quint32 current = cueId != invalidId() ? cueId : currentCueId();
    if (current == invalidId())
    {
        m_hint->setText(tr("Select a cue first."));
        return false;
    }
    const CueConvertPlan plan = cueConvertPlan(current);
    if (!plan.offered && (m_st->listOfCue(current) == nullptr || m_st->listOfCue(current)->looks))
    {
        m_hint->setText(tr("A hit has no sub-cues: it plays what it has, from a VC button."));
        return false;
    }
    if (!plan.offered)
    {
        m_hint->setText(tr("%1 is the first cue: there is no cue before it to go under. Select it with the cues "
                           "that go under it.").arg(m_st->listOfCue(current) != nullptr
                                                    ? m_st->cueNumber(*m_st->listOfCue(current), 0) : QString()));
        return false;
    }
    if (toMain >= 0 && bool(toMain) != plan.toMain)
    {
        m_hint->setText(toMain ? tr("⌘[ makes sub-cues main cues: select sub-cues.")
                               : tr("⌘] makes cues sub-cues: select two or more cues (the 2nd on go under the "
                                    "first), or one to go under the cue before it."));
        return false;
    }
    if (!plan.why.isEmpty())
    {
        m_hint->setText(plan.why);
        return false;
    }
    QString msg;
    const bool ok = plan.toMain ? m_st->makeInlineCues(plan.ids, &msg)
                                : m_st->makeSubCues(plan.ids, plan.parent, &msg);
    if (ok)
    {
        selectNode(current);
        if (QTreeWidgetItem *item = m_tree->currentItem())
            m_tree->scrollToItem(item);
    }
    m_hint->setText(msg);
    return ok;
}

bool ShowTreeView::makeCueOwnStep()
{
    if (m_pageCue == invalidId())
        return false;
    commitPendingCueEdits();
    const quint32 current = m_pageCue;
    QString msg;
    const bool ok = m_st->makeCueOwnStep(current, &msg);
    if (ok)
        selectNode(current);
    m_hint->setText(msg);
    return ok;
}

bool ShowTreeView::hitPlaceOf(QTreeWidgetItem *item, HitScope *scope, quint32 *place, QString *song) const
{
    if (item == nullptr)
        return false;
    const int kind = item->data(0, KindRole).toInt();
    const quint32 id = item->data(0, IdRole).toUInt();
    quint32 cueId = invalidId();
    if (song != nullptr)
        song->clear();
    switch (kind)
    {
    case HitsNode:
        *scope = HitScope(item->data(0, ScopeRole).toInt());
        *place = item->data(0, PlaceRole).toUInt();
        if (*scope == HitScope::Section && !ShowTree::songPlaces())
            *scope = HitScope::List;        // songs off: the song's list
        if (*scope == HitScope::Section && song != nullptr)
            *song = item->data(0, SectionRole).toString();
        if (*scope == HitScope::Production || *scope == HitScope::Global)
        {
            // Global: kept in the production of its Hits section.
            quint32 prod = invalidId();
            m_st->cueList(id, &prod);
            *place = prod;
        }
        return true;
    case ProductionNode:
        *scope = HitScope::Production;
        *place = id;
        return true;
    case LookFolderNode:
    {
        quint32 prod = invalidId();
        m_st->cueList(id, &prod);
        *scope = HitScope::Production;
        *place = prod;
        return prod != invalidId();
    }
    case ListNode:
    case SectionNode:
        if (m_st->isLooks(id))
        {
            quint32 prod = invalidId();
            m_st->cueList(id, &prod);
            *scope = HitScope::Production;
            *place = prod;
            return prod != invalidId();
        }
        // A song's section row (Q422): the song. Asked without a song, its list (songs off: always).
        if (kind == SectionNode && song != nullptr && ShowTree::songPlaces())
        {
            *scope = HitScope::Section;
            *place = id;
            *song = item->data(0, SectionRole).toString();
            return true;
        }
        *scope = HitScope::List;
        *place = id;
        return true;
    case CueNode:
        cueId = id;
        break;
    case LayerNode:
    case TrackedLayerNode:
    case MoveNode:
        cueId = item->data(0, CueRole).toUInt();
        break;
    default:
        return false;
    }
    if (m_st->isLook(cueId))
    {
        // Beside a hit: where it lives.
        QString key;
        *scope = m_st->hitScope(cueId, place, &key);
        if (*scope == HitScope::Production || *scope == HitScope::Global)
            m_st->cueList(m_st->listOfCue(cueId)->id, place);
        if (*scope == HitScope::Section)
        {
            // Asked without a song, or songs off (a file's song hit): its list.
            if (song == nullptr || !ShowTree::songPlaces())
                *scope = HitScope::List;
            else
                *song = key;
        }
        return true;
    }
    if (m_st->cue(cueId) == nullptr)
        return false;
    *scope = HitScope::Cue;
    *place = cueId;
    return true;
}

quint32 ShowTreeView::newHit(bool global)
{
    HitScope scope = HitScope::Global;
    quint32 place = invalidId();
    QString song;
    if (!global && !hitPlaceOf(m_tree->currentItem(), &scope, &place, &song))
        return newLook();
    // Beside a production's own hit, or in a folder: as + Hit there did.
    const quint32 cur = currentCueId();
    if (!global && scope == HitScope::Production
        && (currentKind() == LookFolderNode || (cur != invalidId() && m_st->isLook(cur))))
        return newLook();
    if (global)
        place = currentProductionId();
    if (m_st->productions().isEmpty())
    {
        m_hint->setText(tr("Select a production first (+ Production)"));
        return invalidId();
    }
    const quint32 id = m_st->addHit(scope, place, QString(), song);
    if (id != invalidId())
    {
        selectNode(id);
        showCueTab(CueEditTab);      // the name is on Edit, whichever tab was last
        m_cueName->setFocus();
        m_hint->setText(tr("A new hit, armed %1").arg(scope == HitScope::Global ? tr("everywhere")
                                                      : tr("while it is %1").arg(m_st->hitPlace(id))));
    }
    else
        m_hint->setText(tr("No hit made here: select a cue, a cue list or a production for it"));
    return id;
}

bool ShowTreeView::dropHitsAt(const QList<quint32> &cueIds, QTreeWidgetItem *item, bool copy, bool apply,
                              QString *hint)
{
    QList<quint32> hits;
    for (quint32 c : cueIds)
        if (m_st->isLook(c))
            hits << c;
    if (hits.isEmpty() || hits.count() != cueIds.count() || item == nullptr)
        return false;
    // A production's Hits section or folder: filing there (dropLooksOnFolder).
    const int kind = item->data(0, KindRole).toInt();
    if (kind == LookFolderNode || (kind == ListNode && m_st->isLooks(item->data(0, IdRole).toUInt())))
        return false;
    HitScope scope;
    quint32 place;
    QString song;
    if (!hitPlaceOf(item, &scope, &place, &song))
        return false;
    if (kind == CueNode && m_st->isLook(item->data(0, IdRole).toUInt()))
    {
        // Onto a hit: where it lives, unless that is where they are (a reorder).
        bool same = true;
        for (quint32 h : hits)
        {
            quint32 hp = invalidId();
            QString hk;
            HitScope hs = m_st->hitScope(h, &hp, &hk);
            if (hs == HitScope::Production || hs == HitScope::Global)
                m_st->cueList(m_st->listOfCue(h)->id, &hp);
            if (hs == HitScope::Section && !ShowTree::songPlaces())
            {
                hs = HitScope::List;            // songs off: as hitPlaceOf() sees it
                hk.clear();
            }
            same = same && hs == scope && (hp == place || scope == HitScope::Global) && hk == song;
        }
        if (same && !copy)
            return false;
    }
    QString where;
    switch (scope)
    {
    case HitScope::Global: where = tr("everywhere"); break;
    case HitScope::Production: where = m_st->production(place) == nullptr ? QString()
                                       : tr("while %1 is current").arg(m_st->production(place)->name); break;
    case HitScope::List: where = m_st->cueList(place) == nullptr ? QString()
                                 : tr("while cue list %1 runs").arg(m_st->cueList(place)->name); break;
    case HitScope::Cue:
        if (const CueList *l = m_st->listOfCue(place))
            where = tr("while cue %1 is live").arg(m_st->cueLabel(*l, l->indexOf(place)));
        break;
    case HitScope::Section:
        where = tr("while the song is on stage (%1)").arg(m_st->songPlace(place, song));
        break;
    }
    if (hint != nullptr)
        *hint = copy ? tr("Copy %n hit(s) here: armed %1", "", int(hits.count())).arg(where)
                     : tr("Move %n hit(s) here: armed %1 (⌥ copies)", "", int(hits.count())).arg(where);
    if (!apply)
        return true;
    if (copy)
    {
        const QList<quint32> made = m_st->copyHitsTo(hits, scope, scope == HitScope::Global ? invalidId() : place,
                                                     song);
        if (!made.isEmpty())
            selectNode(made.first());
        else if (hint != nullptr)
            *hint = tr("Couldn't copy the hit(s) here: a hit can live under a cue, a cue list or a production, "
                       "or at the top (everywhere)");
        return !made.isEmpty();
    }
    QString why;
    const bool ok = m_st->setHitScope(hits, scope, place, &why, song);
    if (ok)
        selectNode(hits.first());
    else if (hint != nullptr)
        *hint = why.isEmpty() ? tr("Couldn't move the hit(s) here") : why;
    return ok;
}

quint32 ShowTreeView::newLook()
{
    const quint32 prod = currentProductionId();
    if (prod == invalidId())
    {
        m_hint->setText(tr("Select a production first (+ Production)"));
        return invalidId();
    }
    // After the selected look, in its folder; else in the selected folder.
    quint32 after = invalidId();
    QString folder = currentLookFolder();
    const quint32 cueId = currentCueId();
    if (cueId != invalidId() && m_st->isLook(cueId))
    {
        after = cueId;
        folder = m_st->cue(cueId)->folder;
    }
    const quint32 id = m_st->addLook(prod, QString(), folder, after);
    if (id != invalidId())
    {
        selectNode(id);
        showCueTab(CueEditTab);      // the name is on Edit, whichever tab was last
        m_cueName->setFocus();
    }
    return id;
}

QString ShowTreeView::lookFolderDropHint(const QList<quint32> &lookIds, quint32 listId, const QString &folder) const
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr || !list->looks || lookIds.isEmpty())
        return QString();
    bool any = false;
    for (quint32 id : lookIds)
    {
        const Cue *c = list->cue(id);
        if (c == nullptr)
            return QString();               // a cue of a list, or another section's look
        any |= c->folder != folder;
    }
    if (!any)
        return QString();
    const QString what = lookIds.count() == 1 ? m_st->cueLabel(*list, list->indexOf(lookIds.first()))
                                              : tr("%1 hits").arg(lookIds.count());
    return folder.isEmpty() ? tr("%1 → out of its folder").arg(what) : tr("%1 → %2").arg(what, folder);
}

bool ShowTreeView::dropLooksOnFolder(const QList<quint32> &lookIds, quint32 listId, const QString &folder)
{
    if (lookFolderDropHint(lookIds, listId, folder).isEmpty())
        return false;
    return m_st->setLookFolder(lookIds, folder);
}

void ShowTreeView::setLookFiredByText(quint32 lookId)
{
    if (m_lookFiredBy == nullptr)
        return;
    const QStringList fired = lookFiredBy(lookId);
    m_lookFiredBy->setText((fired.isEmpty() ? tr("no VC button yet") : fired.join(QStringLiteral(", ")).toHtmlEscaped())
                           + QStringLiteral(" · <a href=\"vcpage\">%1</a>").arg(tr("Make VC Page"))
                           + QStringLiteral(" · <a href=\"folder\">%1</a>").arg(tr("Move to folder…")));
}

QStringList ShowTreeView::lookFiredBy(quint32 lookId) const
{
    QStringList out;
    for (const VCButton *b : UsedBy::hitButtons(lookId, m_st->lookFunction(lookId)))
        out << (b->hits().count() > 1 ? tr("VC button “%1” (one of its %2 hits)").arg(b->caption()).arg(b->hits().count())
                                      : tr("VC button “%1”").arg(b->caption()));
    // Its own button on the game controller and the boards (HitButtons).
    if (const int job = m_st->hitButtonJob(lookId); job != HitButtons::Nothing)
    {
        QStringList keys;
        const QString pad = m_doc->programmer()->padRun()->hitKeysNow(lookId);
        if (!pad.isEmpty())
            keys << pad;
        for (const ControlMap::Binding &k : m_doc->controlMap()->hitKeys())
            if (int(k.target.id) == job)
                keys << m_doc->controlMap()->controlName(k.universe, k.channel);
        out << keys;
    }
    if (const ControlMap *cm = m_doc->controlMap())
    {
        // And on a board's key put there by hand.
        if (const ControlMap::Binding *b = cm->binding(ControlMap::hit(lookId)))
        {
            const QString name = cm->controlName(b->universe, b->channel);
            out << (b->place.scope == ControlMap::Everywhere ? name
                                                             : tr("%1 %2").arg(name, cm->placeName(b->place)));
        }
    }
    return out;
}

ShowTreeView::HitPlace ShowTreeView::hitPlaceFor(quint32 hitId) const
{
    HitPlace at;
    if (!m_st->isLook(hitId))
        return at;
    at.scope = m_st->hitScope(hitId, &at.of, &at.song);
    // Songs off: a file's song hit sits in its production's Hits section.
    if (at.scope == HitScope::Section && !ShowTree::songPlaces())
        at.scope = HitScope::Production;
    return at;
}

ShowTreeView::HitPlace ShowTreeView::currentHitPlace() const
{
    HitPlace at;
    const QTreeWidgetItem *item = m_tree->currentItem();
    if (item == nullptr || item->data(0, KindRole).toInt() != HitsNode)
        return at;
    at.scope = HitScope(item->data(0, ScopeRole).toInt());
    at.of = item->data(0, PlaceRole).toUInt();
    at.song = item->data(0, SectionRole).toString();
    return at;
}

QList<quint32> ShowTreeView::hitsThere(quint32 listId, const QString &folder, const HitPlace &where) const
{
    if (where.scope != HitScope::Production)
        return m_st->hitsAt(where.scope, where.of, where.song);
    QList<quint32> out;
    for (quint32 id : m_st->looksIn(listId, folder))
        if (hitPlaceFor(id).scope == HitScope::Production)
            out << id;
    return out;
}

QString ShowTreeView::hitPlaceText(const HitPlace &where) const
{
    switch (where.scope)
    {
    case HitScope::Global:
        return tr("everywhere");
    case HitScope::Section:
        return m_st->songPlace(where.of, where.song);
    case HitScope::Cue:
        if (const CueList *l = m_st->listOfCue(where.of))
            return m_st->cueLabel(*l, l->indexOf(where.of));
        break;
    case HitScope::List:
        if (const CueList *l = m_st->cueList(where.of))
            return l->name;
        break;
    case HitScope::Production:
        break;
    }
    return QString();
}

bool ShowTreeView::makeVcPage(quint32 listId, const QString &inFolder, QString *message, const HitPlace &where)
{
    /* A folder is the production's own. A place's page is kept under a name
       of its own ("@2:17"), so it is updated the next time as a folder's is. */
    const bool ofProduction = where.scope == HitScope::Production;
    const QString folder = ofProduction ? inFolder
                                        : QStringLiteral("@%1:%2%3").arg(int(where.scope)).arg(where.of)
                                              .arg(where.song.isEmpty() ? QString() : QLatin1Char(':') + where.song);
    auto say = [message](const QString &text) {
        if (message != nullptr)
            *message = text;
    };
    VirtualConsole *vc = VirtualConsole::instance();
    if (vc == nullptr || vc->contents() == nullptr)
    {
        say(tr("No Virtual Console to put it on."));
        return false;
    }
    const CueList *list = m_st->cueList(listId);
    quint32 prodId = invalidId();
    m_st->cueList(listId, &prodId);
    const QList<quint32> looks = hitsThere(listId, inFolder, where);
    if (list == nullptr || !list->looks || looks.isEmpty())
    {
        say(tr("No hits there yet."));
        return false;
    }
    const Production *prod = m_st->production(prodId);

    const int size = 80, gap = 6, header = 36;
    auto colourOf = [&](VCButton *b, quint32 lookId) {
        // Its colour: the look's first Colour (as it plays).
        const QColor c = m_st->hitColour(lookId);
        if (!c.isValid())
            return;
        b->setBackgroundColor(c);
        b->setForegroundColor(qGray(c.rgb()) > 140 ? QColor(Qt::black) : QColor(Qt::white));
    };
    auto makeButton = [&](VCFrame *frame, quint32 lookId, const QPoint &at) -> VCButton * {
        // Its own list: everywhere's hits are kept in any production.
        const CueList *in = m_st->listOfCue(lookId);
        const quint32 fid = m_st->lookFunction(lookId);
        if (in == nullptr || fid == invalidId())
            return nullptr;
        VCButton *b = new VCButton(frame, m_doc);
        vc->placeWidget(b, frame);
        b->setHit(lookId);
        b->setCaption(m_st->cueLabel(*in, in->indexOf(lookId)));
        b->setAction(VCButton::Toggle);
        b->move(at);
        b->resize(QSize(size, size));
        colourOf(b, lookId);
        b->show();
        return b;
    };

    /* Open 22: the frame it made before is updated, not added again --
       a button for each new look, the buttons it made for looks now gone
       taken away; every other widget in it (the user's own, moved or
       resized buttons) left as it is. Gone (deleted on the console): a new
       one. */
    VCFrame *frame = qobject_cast<VCFrame *>(vc->widget(m_st->lookVcFrame(listId, folder)));
    if (frame != nullptr)
    {
        QList<quint32> mine = m_st->lookVcButtons(listId, folder);
        /* By the hit it fires, not its function: that is none while the
           hit's place is not live. An older show's button has only that. */
        auto hitsOf = [this](const VCButton *b) {
            const quint32 plays = m_st->lookOfFunction(b->function());
            return !b->hits().isEmpty() ? b->hits() : plays == invalidId() ? QList<quint32>() : QList<quint32>({ plays });
        };
        QSet<quint32> have;
        int removed = 0;
        for (VCButton *b : frame->findChildren<VCButton *>(QString(), Qt::FindDirectChildrenOnly))
        {
            bool here = false, elsewhere = false;
            for (quint32 its : hitsOf(b))
            {
                if (looks.contains(its))
                    have.insert(its);
                here = here || looks.contains(its);
                elsewhere = elsewhere || (m_st->isLook(its) && hitPlaceFor(its).scope != HitScope::Production);
            }
            if (here)
                continue;
            /* A page made when Hits still listed every hit of the show: the
               button of one that lives under a cue, a list or a song stays. */
            if (ofProduction && elsewhere)
                continue;
            if (mine.contains(b->id()))
            {
                // One it made, for a look gone (deleted, or filed elsewhere).
                mine.removeAll(b->id());
                b->setProperty("stGoing", true);
                b->hide();
                vc->removeWidget(b);
                ++removed;
            }
        }
        // New looks: in the first free places of the grid, after what is there.
        int added = 0, slot = 0;
        const int cols = 6;
        auto taken = [&](const QRect &r) {
            for (QObject *o : frame->children())
                if (VCWidget *w = qobject_cast<VCWidget *>(o))
                    if (!w->property("stGoing").toBool() && w->geometry().intersects(r))
                        return true;
            return false;
        };
        for (quint32 lookId : looks)
        {
            if (have.contains(lookId))
                continue;
            QRect r;
            do
            {
                r = QRect(5 + (slot % cols) * (size + gap), header + (slot / cols) * (size + gap), size, size);
                ++slot;
            } while (taken(r) && slot < 10000);
            if (VCButton *b = makeButton(frame, lookId, r.topLeft()))
            {
                mine << b->id();
                ++added;
                // The frame grows to hold it.
                const QSize want(qMax(frame->width(), r.right() + gap + 5), qMax(frame->height(), r.bottom() + gap));
                if (want != frame->size())
                    frame->resize(want);
            }
        }
        m_st->setLookVcFrame(listId, folder, frame->id(), mine);
        m_doc->setModified();
        buildTree();
        updateInspector();
        say(added == 0 && removed == 0
            ? tr("VC page “%1” is up to date").arg(frame->caption())
            : tr("VC page “%1” updated: %n button(s) added, %2 taken away", "", added).arg(frame->caption()).arg(removed));
        return true;
    }

    // Below what the console already holds, at its left.
    VCFrame *contents = vc->contents();
    int y = 10;
    for (QObject *o : contents->children())
        if (VCWidget *w = qobject_cast<VCWidget *>(o))
            y = qMax(y, w->geometry().bottom() + 10);
    const int cols = qMin(6, int(looks.count()));
    const int rows = (int(looks.count()) + cols - 1) / cols;

    frame = new VCFrame(contents, m_doc, true);
    vc->placeWidget(frame, contents);
    frame->setCaption(tr("Hits — %1").arg(!ofProduction ? hitPlaceText(where)
                                          : !folder.isEmpty() ? folder
                                          : prod == nullptr ? QString() : prod->name));
    frame->setHeaderVisible(true);
    frame->move(QPoint(10, y));
    frame->resize(QSize(10 + cols * (size + gap), header + rows * (size + gap) + 4));

    int n = 0;
    QList<quint32> made;
    for (quint32 lookId : looks)
        if (VCButton *b = makeButton(frame, lookId, QPoint(5 + (n % cols) * (size + gap),
                                                            header + (n / cols) * (size + gap))))
        {
            made << b->id();
            ++n;
        }
    frame->show();
    m_st->setLookVcFrame(listId, folder, frame->id(), made);
    m_doc->setModified();
    buildTree();
    updateInspector();
    say(tr("VC page “%1”: %n button(s), one per hit (Virtual Console)", "", n).arg(frame->caption()));
    return n > 0;
}

quint32 ShowTreeView::adoptAsLook(quint32 functionId)
{
    const Function *f = m_doc->function(functionId);
    const quint32 prod = currentProductionId();
    if (f == nullptr || prod == invalidId())
    {
        m_hint->setText(tr("Select a production first (+ Production)"));
        return invalidId();
    }
    QString why;
    const quint32 id = m_st->adoptAsLook(prod, functionId, &why);
    if (id == invalidId())
    {
        m_hint->setText(why);
        return invalidId();
    }
    // The VC buttons firing the scene may fire the look instead (P-D16);
    // the scene stays either way.
    const QList<VCButton *> buttons = UsedBy::vcButtons({ functionId });
    if (!buttons.isEmpty()
        && confirm(tr("Adopt as a hit"),
                   tr("%n VC button(s) fire “%1”. Fire the hit instead?", "", int(buttons.count())).arg(f->name()),
                   UsedBy::vcLines({ functionId }).join(QStringLiteral("\n"))))
    {
        const quint32 fid = m_st->lookFunction(id);
        for (VCButton *b : buttons)
        {
            b->setFunction(fid);
            b->setHit(id);
        }
        m_doc->setModified();
    }
    selectNode(id);
    m_hint->setText(why.isEmpty() ? tr("“%1” is a hit: its groups and palettes are a layer").arg(f->name())
                                  : tr("“%1” is a hit, played as it is: %2").arg(f->name(), why));
    return id;
}

void ShowTreeView::showLooksPage(quint32 listId, const QString &folder, const HitPlace &where)
{
    const CueList *list = m_st->cueList(listId);
    if (list == nullptr)
        return;
    for (QWidget *w : { static_cast<QWidget *>(m_listMode), static_cast<QWidget *>(m_listBase) })
        m_listForm->setRowVisible(w, false);
    m_listForm->setRowVisible(m_listColour, false);
    m_listForm->setRowVisible(m_listMib, false);
    m_listForm->setRowVisible(m_listFollowTc, false);
    if (m_listTcClock != nullptr)
        m_listForm->setRowVisible(m_listTcClock, false);
    m_listForm->setRowVisible(m_listNote, false);
    if (m_listAddSection != nullptr)
        m_listForm->setRowVisible(m_listAddSection, false);
    if (m_listSectionHint != nullptr)
        m_listForm->setRowVisible(m_listSectionHint, false);
    if (m_listTcRow != nullptr)
        m_listForm->setRowVisible(m_listTcRow, false);
    m_listConvert->hide();
    m_listForm->setRowVisible(m_listTidy->parentWidget(), false);
    m_listDetach->hide();
    m_listForm->setRowVisible(m_listScript, false);
    m_listVcPage->show();
    const QList<quint32> looks = hitsThere(listId, folder, where);
    m_listVcPage->setEnabled(!looks.isEmpty());
    const QString place = where.scope == HitScope::Production ? folder : hitPlaceText(where);
    m_listTitle->setText(place.isEmpty() ? tr("Hits") : tr("Hits › %1").arg(place));
    QStringList lines;
    for (quint32 id : looks)
    {
        const QStringList fired = lookFiredBy(id);
        lines << QStringLiteral("• %1%2").arg(m_st->hitName(id),
                                             fired.isEmpty() ? QString() : QStringLiteral(" — ") + fired.join(QStringLiteral(", ")));
    }
    m_listInfo->setText(hitsText(int(looks.count()))
                        + (lines.isEmpty() ? QString() : QStringLiteral("\n") + lines.join(QLatin1Char('\n'))));
    m_listAbout->setToolTip(tr("A hit is built like a cue -- layers, attribute rows, effects -- but never tracks: "
                             "it plays only what it has. It plays from a VC button (Toggle or Flash), over "
                             "whatever runs: the highest intensity wins, the last started sets the rest. Make "
                             "VC page puts a button for each on the Virtual Console; + Hit adds one; drag hits "
                             "onto a folder to file them."));
    m_pages->setCurrentWidget(m_listScroll);
}

void ShowTreeView::lookFolderMenu(QMenu *menu, quint32 listId, const QList<quint32> &lookIds)
{
    menu->addAction(tr("(no folder)"), this, [this, lookIds]() { m_st->setLookFolder(lookIds, QString()); });
    for (const QString &f : m_st->lookFolders(listId))
        menu->addAction(f, this, [this, lookIds, f]() { m_st->setLookFolder(lookIds, f); });
    menu->addSeparator();
    menu->addAction(tr("New Folder…"), this, [this, lookIds]() {
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("Move to a new folder"), tr("Folder name"),
                                                QLineEdit::Normal, QString(), &ok);
        if (ok && !n.trimmed().isEmpty())
            m_st->setLookFolder(lookIds, n.trimmed());
    });
}

void ShowTreeView::lookLinkActivated(const QString &link)
{
    const quint32 lookId = m_pageCue;
    const CueList *list = m_st->listOfCue(lookId);
    if (list == nullptr || !list->looks)
        return;
    if (link == QLatin1String("vcpage"))
    {
        QString msg;
        makeVcPage(list->id, list->cue(lookId)->folder, &msg, hitPlaceFor(lookId));
        m_hint->setText(msg);
    }
    else if (link == QLatin1String("folder"))
    {
        QMenu menu(this);
        lookFolderMenu(&menu, list->id, { lookId });
        menu.exec(QCursor::pos());
    }
}

/****************************************************************************
 * Command line (§6C)
 ****************************************************************************/

void ShowTreeView::focusCommandLine()
{
    CommandKeys::focusLine(m_command, Qt::ShortcutFocusReason);
}

QString ShowTreeView::helpOutput() const
{
    return m_commandHelp->toPlainText();
}

bool ShowTreeView::isHelpShown() const
{
    return !m_commandHelp->isHidden();
}

void ShowTreeView::setHelpShown(bool shown)
{
    if (shown)
        m_terminal->setHelp(ShowTreeCommand::helpText());
    m_commandHelp->setVisible(shown);
    m_commandHelpButton->setChecked(shown);
}

void ShowTreeView::sayTreeRow()
{
#if QT_CONFIG(accessibility)
    // The tree says its row by itself when it has the keyboard; here the line has.
    if (!QAccessible::isActive() || m_tree->currentItem() == nullptr)
        return;
    QAccessibleAnnouncementEvent ev(m_command, m_tree->currentItem()->text(0));
    QAccessible::updateAccessibility(&ev);
#endif
}

void ShowTreeView::focusLibraryFilter()
{
    openLibrary();
    m_filter->setFocus(Qt::ShortcutFocusReason);
    m_filter->selectAll();
    m_hint->setText(libraryReturnHint());
}

/* Where Return in the Library goes: the tree's current row -- a cue, a
   layer of its own, or a layer carried in (by its target). */
static void libraryTarget(const ShowTreeView *view, QTreeWidget *tree, quint32 *cue, quint32 *layer, Target *carried)
{
    *cue = view->currentCueId();
    *layer = invalidId();
    *carried = Target();
    QTreeWidgetItem *item = tree->currentItem();
    if (item == nullptr || *cue == invalidId())
        return;
    const int kind = item->data(0, ShowTreeView::KindRole).toInt();
    if (kind == ShowTreeView::LayerNode)
        *layer = item->data(0, ShowTreeView::IdRole).toUInt();
    else if (kind == ShowTreeView::TrackedLayerNode)
        *carried = view->carriedTarget(*cue, item->data(0, ShowTreeView::TargetRole).toString());
}

QString ShowTreeView::libraryReturnHint(bool separate) const
{
    const QList<QTreeWidgetItem *> sel = m_library->selectedItems();
    if (sel.isEmpty())
        return QString();
    if (m_libraryHost != nullptr)
    {
        QScopedPointer<QMimeData> hm(librarySelectionMime());
        return hm.isNull() || !m_libraryHost->hint ? QString() : m_libraryHost->hint(hm.data(), separate);
    }
    quint32 cue, layer;
    Target carried;
    libraryTarget(this, m_tree, &cue, &layer, &carried);
    if (cue == invalidId())
        return tr("Select a cue or a layer in the tree: Return adds the Library's selection there");
    QScopedPointer<QMimeData> mime(static_cast<LibraryWidget *>(m_library)->mimeFor(sel));
    if (mime.isNull() || !acceptsDrop(cue, layer, mime.data(), carried))
        return QString();
    return tr("Return: %1").arg(dropHint(cue, layer, mime.data(), separate, carried));
}

bool ShowTreeView::applyLibrarySelection(bool separate)
{
    const QList<QTreeWidgetItem *> sel = m_library->selectedItems();
    if (m_libraryHost != nullptr)
    {
        // Build has the Library: what is selected acts on the Workbench.
        QScopedPointer<QMimeData> hm(librarySelectionMime());
        return !hm.isNull() && m_libraryHost->apply && m_libraryHost->apply(hm.data(), separate);
    }
    quint32 cue, layer;
    Target carried;
    libraryTarget(this, m_tree, &cue, &layer, &carried);
    if (sel.isEmpty() || cue == invalidId())
    {
        if (!sel.isEmpty())
            m_hint->setText(tr("Select a cue or a layer in the tree first"));
        return false;
    }
    QScopedPointer<QMimeData> mime(static_cast<LibraryWidget *>(m_library)->mimeFor(sel));
    if (mime.isNull() || !acceptsDrop(cue, layer, mime.data(), carried))
        return false;
    // As a drop there: the cue stays (or the layer's cue page shows the
    // new layer) -- the same rules, one undo step.
    // On a cue the cue stays selected, so the next Return adds another.
    return dropMime(cue, layer, mime.data(), separate, carried, layer == invalidId() && carried.isEmpty());
}

QString ShowTreeView::dropHintBelow(quint32 cueId, const QMimeData *mime, bool separate) const
{
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr)
        return QString();
    Target t;
    t.groups = idsFromMime(mime, FixtureGroupSource::fixtureGroupMimeType());
    t.fixtures = idsFromMime(mime, FixtureGroupSource::fixtureMimeType());
    t.sets = idsFromMime(mime, setMimeType());
    if (t.isEmpty() || separate)
        return dropHint(cueId, invalidId(), mime, separate);
    return tr("New layer in %1: %2").arg(m_st->cueLabel(*list, list->indexOf(cueId)),
                                          t.groups.isEmpty() && t.sets.isEmpty() ? tr("these fixtures")
                                                                                 : m_st->targetLabel(t));
}

bool ShowTreeView::copySelection()
{
    // Cues in list order, else the cue's own layers selected.
    QList<quint32> cues;
    QList<QPair<quint32, quint32>> layers;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
    {
        if (!(*it)->isSelected())
            continue;
        const int kind = (*it)->data(0, KindRole).toInt();
        if (kind == CueNode)
            cues << (*it)->data(0, IdRole).toUInt();
        else if (kind == LayerNode)
            layers << qMakePair((*it)->data(0, CueRole).toUInt(), (*it)->data(0, IdRole).toUInt());
    }
    if (cues.isEmpty() && layers.isEmpty())
        return copyListOrProduction();
    ShowTreeCommand::Clipboard clip;
    cues = m_st->cuesToCopy(cues);
    if (!cues.isEmpty())
        clip.cues = cues;
    else
        clip.layers = layers;
    m_commander->clipboard = clip;
    m_hint->setText(!cues.isEmpty() ? tr("Copied %n cue(s): ⌘V pastes after the selected cue", "", int(cues.count()))
                                    : tr("Copied %n layer(s): ⌘V pastes into the selected cue, or after the selected layer",
                                         "", int(layers.count())));
    return true;
}

bool ShowTreeView::copyListOrProduction()
{
    // Q215: a cue list or a production, on its own row.
    ShowTreeCommand::Clipboard clip;
    const quint32 id = currentId();
    if (currentKind() == ListNode)
    {
        const CueList *l = m_st->cueList(id);
        if (l == nullptr || l->looks || l->isSubCues())
            return false;
        clip.list = id;
        m_hint->setText(tr("Copied cue list “%1”: ⌘V pastes it into the selected production").arg(l->name));
    }
    else if (currentKind() == ProductionNode)
    {
        const Production *p = m_st->production(id);
        if (p == nullptr)
            return false;
        clip.production = id;
        m_hint->setText(tr("Copied production “%1”: ⌘V pastes a copy beside it").arg(p->name));
    }
    else if (currentKind() == SectionNode && !selectionInLooks())
    {
        QStringList names;
        for (QTreeWidgetItemIterator it(m_tree, QTreeWidgetItemIterator::Selected); *it; ++it)
            if ((*it)->data(0, KindRole).toInt() == SectionNode)
            {
                clip.songs << qMakePair((*it)->data(0, IdRole).toUInt(), (*it)->data(0, SectionRole).toString());
                names << (*it)->text(0);
            }
        if (clip.songs.isEmpty())
            return false;
        m_hint->setText(names.count() == 1
                            ? tr("Copied the song “%1”: ⌘V pastes it as a new last song of the selected cue list")
                                  .arg(names.first())
                            : tr("Copied %1 songs: ⌘V pastes them as new last songs of the selected cue list")
                                  .arg(names.count()));
    }
    else
    {
        // Said, or the next ⌘V would paste something older unannounced.
        const QString what = tr("Not copied: select cues, layers, a song, a cue list or a production.");
        m_hint->setText(m_commander->clipboard.isEmpty() ? what
                            : what + QLatin1Char(' ') + tr("⌘V still pastes what was copied before."));
        return false;
    }
    m_commander->clipboard = clip;
    return true;
}

bool ShowTreeView::pasteListOrProduction(const ShowTreeCommand::Clipboard &clip)
{
    if (clip.production != invalidId())
    {
        int songHits = 0;
        const quint32 made = m_st->pasteProduction(clip.production, &songHits);
        if (made == invalidId())
            return false;
        selectNode(made);
        const QString note = ShowTreeController::songHitsAsListNote(songHits);
        m_hint->setText(note.isEmpty() ? tr("Pasted production “%1”").arg(m_st->production(made)->name)
                                       : tr("Pasted production “%1”: %2").arg(m_st->production(made)->name, note));
        return true;
    }
    if (clip.list != invalidId())
    {
        // Into the production selected (or the one the selected row is in).
        quint32 pid = invalidId();
        for (QTreeWidgetItem *item = m_tree->currentItem(); item != nullptr; item = item->parent())
            if (item->data(0, KindRole).toInt() == ProductionNode)
                pid = item->data(0, IdRole).toUInt();
        if (pid == invalidId() && m_st->productions().count() == 1)
            pid = m_st->productions().first().id;
        if (pid == invalidId())
            m_st->cueList(clip.list, &pid);
        const quint32 made = pid == invalidId() ? invalidId() : m_st->pasteCueList(clip.list, pid, true);
        if (made == invalidId())
            return false;
        selectNode(made);
        const QString left = m_commander->leftOfList(clip.list, made);
        m_hint->setText(tr("Pasted cue list “%1”").arg(m_st->cueList(made)->name)
                        + (left.isEmpty() ? QString() : QStringLiteral(" — ") + left));
        return true;
    }
    if (!clip.songs.isEmpty())
        return pasteSongs(clip);
    return false;
}

bool ShowTreeView::pasteSongs(const ShowTreeCommand::Clipboard &clip)
{
    // Into the cue list selected (or the one the selected row is in); from a
    // production's row its main list.
    quint32 into = currentListId();
    if (const CueList *l = m_st->cueList(into))
        if (l->isSubCues())
            if (const CueList *of = m_st->listOfCue(l->subOf))
                into = of->id;
    if (into == invalidId() || m_st->isLooks(into))
        into = currentKind() == ProductionNode ? m_st->mainList(currentId()) : invalidId();
    if (into == invalidId())
    {
        m_hint->setText(tr("Select the cue list the song goes in, or a cue in it."));
        return false;
    }
    QString said;
    const QStringList made = m_commander->pasteSongs(clip.songs, into, &said);
    if (!made.isEmpty())
        selectSong(into, made.last());
    m_hint->setText(said);
    return !made.isEmpty();
}

bool ShowTreeView::cutSelection()
{
    const QList<LayerRef> layers = selectedLayerRefs();
    bool cues = false;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->isSelected() && (*it)->data(0, KindRole).toInt() == CueNode)
            cues = true;
    if (layers.isEmpty() || cues)
    {
        m_hint->setText(tr("Cut takes layers; drag cues to move them, or Copy and Paste them"));
        return false;
    }
    ShowTreeCommand::Clipboard clip;
    clip.layers = layers;
    clip.cut = true;
    m_commander->clipboard = clip;
    m_hint->setText(tr("Cut %n layer(s): ⌘V moves them into the selected cue, or after the selected layer", "",
                       int(layers.count())));
    return true;
}

bool ShowTreeView::pasteClipboard()
{
    const ShowTreeCommand::Clipboard clip = m_commander->clipboard;
    const quint32 cueId = currentCueId();
    if (clip.list != invalidId() || clip.production != invalidId() || !clip.songs.isEmpty())
        return pasteListOrProduction(clip);
    if (clip.isEmpty() || cueId == invalidId())
        return false;
    if (!clip.cues.isEmpty())
    {
        QString said;
        const QList<quint32> made = pasteCuesAfter(QStringLiteral("paste"), clip.cues, cueId, &said);
        if (made.isEmpty())
            return false;
        selectCues(made);
        m_hint->setText(said);
        return true;
    }
    // On a layer's row: after it (and its children); on a cue: its end.
    quint32 after = invalidId();
    if (currentKind() == LayerNode)
    {
        quint32 at = currentId();
        if (const Cue *c = m_st->cue(cueId))
            if (const Layer *l = c->layer(at))
                if (l->parent != invalidId())
                    at = l->parent;
        after = at;
    }
    if (clip.cut)
    {
        // Moved: the clipboard is spent, and the move is one undo step.
        QString why;
        const QList<quint32> made = m_st->moveLayers(clip.layers, cueId, after, &why);
        if (made.isEmpty())
        {
            if (!why.isEmpty())
                m_hint->setText(why);
            return false;
        }
        m_commander->clipboard = ShowTreeCommand::Clipboard();
        selectLayers(cueId, made);
        m_hint->setText(layerNote(made.count(), cueId, false));
        return true;
    }
    const QList<quint32> made = m_st->pasteLayers(clip.layers, cueId, after);
    if (made.isEmpty())
        return false;
    selectLayers(cueId, made);
    m_hint->setText(layerNote(made.count(), cueId, true));
    return true;
}

ShowTreeView::RoomChoice ShowTreeView::askRoom(const QString &verb, const ShowTreeCommand::Room &room)
{
    if (m_roomAsker)
        return m_roomAsker(room);
    QMessageBox box(QMessageBox::Question, verb == QLatin1String("dup") ? tr("Duplicate") : tr("Paste"), room.question,
                    QMessageBox::NoButton, this);
    box.setObjectName("stRoomAsk");
    QStringList ways { tr("Make Room: %1").arg(room.make) };
    if (!room.points.isEmpty())
        ways << tr("Use Point Numbers: %1").arg(room.points);
    // QLab, a desk or a board elsewhere fires these cues by number.
    if (ShowControlListener::oscEnabled() || ShowControlListener::mscEnabled())
        ways << tr("Show control (OSC / MSC) is listening. If something fires these cues by number, Make Room means "
                   "changing the numbers it sends.");
    box.setInformativeText(ways.join(QStringLiteral("\n\n")));
    QPushButton *make = box.addButton(tr("Make Room"), QMessageBox::AcceptRole);
    QPushButton *points = room.points.isEmpty() ? nullptr : box.addButton(tr("Use Point Numbers"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(make);
    box.exec();
    return box.clickedButton() == make ? RoomMake
           : points != nullptr && box.clickedButton() == points ? RoomPoints : RoomCancel;
}

QList<quint32> ShowTreeView::pasteCuesAfter(const QString &verb, const QList<quint32> &cues, quint32 anchor, QString *said)
{
    typedef ShowTreeController C;
    ShowTreeCommand::Room room;
    C::InsertNumbers how = C::PointNumbers;
    const bool asks = m_commander->needsRoom(verb, cues, anchor, &room);
    if (asks)
    {
        const RoomChoice choice = askRoom(verb, room);
        if (choice == RoomCancel)
            return {};
        how = choice == RoomMake ? C::MakeRoom : C::PointNumbers;
    }
    int songHits = 0;
    C::Insertion in;
    const QList<quint32> made = m_st->pasteCues(cues, anchor, &songHits, true, how, &in);
    if (made.isEmpty())
        return made;
    const int count = int(made.count());
    const bool dup = verb == QLatin1String("dup");
    if (m_st->isLook(made.last()))
        *said = dup ? tr("Duplicated %n hit(s)", "", count) : tr("Pasted %n hit(s)", "", count);
    else if (count == 1)
        *said = (dup ? tr("Duplicated as %1") : tr("Pasted 1 cue as %1")).arg(in.numbers.join(QString()));
    else
        *said = (dup ? tr("Duplicated %1 cues as %2") : tr("Pasted %1 cues as %2"))
                    .arg(count).arg(ShowTreeCommand::runOf(in.numbers));
    if (!in.others.isEmpty())
        *said += QStringLiteral(" — ") + ShowTreeCommand::changesOf(in.others, true);
    const QString note = C::songHitsAsListNote(songHits);
    if (!note.isEmpty())
        *said += QStringLiteral(" — ") + note;
    const QString left = m_commander->leftBehind(cues, made.first());
    if (!left.isEmpty())
        *said += QStringLiteral(" — ") + left;
    if (asks)
        saySelected(verb + (how == C::MakeRoom ? QStringLiteral(" anyway") : QStringLiteral(" points")));
    return made;
}

void ShowTreeView::selectLayers(quint32 cueId, const QList<quint32> &layers)
{
    if (layers.isEmpty())
        return;
    selectNode(layers.last(), cueId);
    for (quint32 id : layers)
        if (QTreeWidgetItem *item = findItem(id, cueId))
            item->setSelected(true);
}

QString ShowTreeView::layerNote(int count, quint32 cueId, bool copied) const
{
    const CueList *list = m_st->listOfCue(cueId);
    const QString where = list == nullptr ? QString() : m_st->cueLabel(*list, list->indexOf(cueId));
    return copied ? tr("Pasted %n layer(s) into %1", nullptr, count).arg(where)
                  : tr("Moved %n layer(s) into %1", nullptr, count).arg(where);
}

QMimeData *ShowTreeView::selectionDragMime() const
{
    return static_cast<ShowTreeWidget *>(m_tree)->dragMime(m_tree->selectedItems());
}

QRect ShowTreeView::dropIndicator() const
{
    return static_cast<ShowTreeWidget *>(m_tree)->dropMark();
}

int ShowTreeView::cueLayerDropRow() const
{
    return static_cast<const CueLayerList *>(m_cueLayers)->dropRow();
}

int ShowTreeView::cueLayerDropLine() const
{
    return static_cast<const CueLayerList *>(m_cueLayers)->dropLine();
}

const char *ShowTreeView::layerMimeType()
{
    return "application/x-qlcplus-showtree-layers";
}

QList<ShowTreeView::LayerRef> ShowTreeView::layersFromMime(const QMimeData *mime)
{
    QList<LayerRef> out;
    if (mime == nullptr || !mime->hasFormat(QLatin1String(layerMimeType())))
        return out;
    QByteArray data = mime->data(QLatin1String(layerMimeType()));
    QDataStream stream(&data, QIODevice::ReadOnly);
    while (!stream.atEnd())
    {
        quint32 cue, layer;
        stream >> cue >> layer;
        if (stream.status() != QDataStream::Ok)
            break;
        out << qMakePair(cue, layer);
    }
    return out;
}

bool ShowTreeView::layerDropPlace(const QList<LayerRef> &refs, quint32 cueId, quint32 layerId, bool lowerHalf,
                                  quint32 *after) const
{
    *after = invalidId();
    const Cue *c = m_st->cue(cueId);
    const Layer *l = c == nullptr ? nullptr : c->layer(layerId);
    if (l == nullptr)
        return false;
    // Layers of this cue on their way (with their children) don't count as
    // places; a child row stands for its parent's block.
    QList<quint32> moving;
    for (const LayerRef &ref : refs)
        if (ref.first == cueId)
            moving << ref.second;
    for (const Layer &have : c->layers)
        if (have.parent != invalidId() && moving.contains(have.parent))
            moving << have.id;
    const quint32 topId = l->parent != invalidId() ? l->parent : l->id;
    int cut = 0;
    for (int k = 0; k < c->layers.count(); ++k)
    {
        const Layer &have = c->layers.at(k);
        if (have.id == topId && !lowerHalf)
            cut = k;
        if ((have.id == topId || have.parent == topId) && lowerHalf)
            cut = k + 1;
    }
    quint32 pred = ShowTreeController::layerFirst;
    for (int k = 0; k < cut; ++k)
    {
        const Layer &have = c->layers.at(k);
        if (have.parent == invalidId() && !moving.contains(have.id))
            pred = have.id;
    }
    *after = pred;
    return true;
}

QString ShowTreeView::layerDropHint(const QList<LayerRef> &refs, quint32 cueId, quint32 after, bool copy,
                                    bool *refused) const
{
    if (refused != nullptr)
        *refused = false;
    const CueList *list = m_st->listOfCue(cueId);
    const Cue *dest = m_st->cue(cueId);
    if (list == nullptr || dest == nullptr || refs.isEmpty())
        return QString();
    QString first;
    bool reusable = false, release = false, childOnly = false;
    int n = 0;
    for (const LayerRef &ref : refs)
    {
        const Cue *src = m_st->cue(ref.first);
        const Layer *l = src == nullptr ? nullptr : src->layer(ref.second);
        if (l == nullptr)
            continue;
        if (n++ == 0)
            first = !l->name.isEmpty() ? l->name : m_st->targetLabel(l->target);
        reusable |= l->reusable != invalidId();
        release |= l->release;
        if (!copy && ref.first == cueId && l->parent != invalidId())
        {
            bool parentComes = false;
            for (const LayerRef &other : refs)
                parentComes |= other.second == l->parent;
            childOnly |= !parentComes;
        }
    }
    if (n == 0)
        return QString();
    if (!copy && childOnly)
    {
        if (refused != nullptr)
            *refused = true;
        return tr("A child layer stays under its parent: move the parent instead");
    }
    const QString what = n == 1 ? tr("“%1”").arg(first) : tr("%1 layers").arg(n);
    // Put in another order in its own cue: which it comes after, not where to.
    if (!copy && std::all_of(refs.cbegin(), refs.cend(),
                             [cueId](const LayerRef &ref) { return ref.first == cueId; }))
    {
        const Layer *prev = after == ShowTreeController::layerFirst ? nullptr : dest->layer(after);
        auto named = [this](const Layer &l) { return !l.name.isEmpty() ? l.name : m_st->targetLabel(l.target); };
        if (prev != nullptr)
            return tr("Move %1 below “%2”").arg(what, named(*prev));
        // Above the first of the others: "to the top" isn't, under the
        // layers that track in.
        for (const Layer &l : dest->layers)
            if (std::none_of(refs.cbegin(), refs.cend(), [&l](const LayerRef &ref) { return ref.second == l.id; }))
                return tr("Move %1 above “%2”").arg(what, named(l));
        return tr("Move %1 to the top").arg(what);
    }
    const QString onto = m_st->cueLabel(*list, list->indexOf(cueId));
    QString text = copy ? tr("Copy %1 into %2").arg(what, onto) : tr("Move %1 into %2").arg(what, onto);
    if (after == ShowTreeController::layerFirst)
        text += tr(", first");
    if (reusable)
        text += tr(" (a reusable layer stays the same reusable)");
    if (release && list->looks)
        text += tr(" (a hit has no Release: it is turned off)");
    return text;
}

bool ShowTreeView::dropLayers(const QList<LayerRef> &refs, quint32 cueId, quint32 after, bool copy, bool stayOnCue)
{
    bool refused = false;
    if (layerDropHint(refs, cueId, after, copy, &refused).isEmpty() || refused)
        return false;
    QString why;
    const QList<quint32> made = copy ? m_st->pasteLayers(refs, cueId, after)
                                     : m_st->moveLayers(refs, cueId, after, &why);
    if (made.isEmpty())
    {
        if (!why.isEmpty())
            m_hint->setText(why);
        return false;
    }
    if (!stayOnCue)
        selectLayers(cueId, made);
    m_hint->setText(layerNote(made.count(), cueId, copy));
    return true;
}

QString ShowTreeView::layerMergeHint(const QList<LayerRef> &refs, quint32 cueId, quint32 onto, bool copy,
                                     bool *refused) const
{
    *refused = false;
    const Cue *c = m_st->cue(cueId);
    if (copy || c == nullptr || refs.isEmpty())
        return QString();
    auto named = [this](const Layer &l) { return !l.name.isEmpty() ? l.name : m_st->targetLabel(l.target); };
    QList<quint32> ids;
    QStringList names;
    for (const LayerRef &ref : refs)
    {
        const Layer *l = ref.first == cueId ? c->layer(ref.second) : nullptr;
        if (l == nullptr || ref.second == onto)
            return QString();
        ids << ref.second;
        names << named(*l);
    }
    const QString what = names.count() == 1 ? tr("“%1”").arg(names.first()) : tr("%1 layers").arg(names.count());
    const Layer *to = c->layer(onto);
    if (to == nullptr)
    {
        *refused = true;
        return tr("%1 can't merge into a layer carried in from an earlier cue: set a value on that one here first")
            .arg(what);
    }
    if (m_mergeTried.cue != cueId || m_mergeTried.ids != QList<quint32>({ onto }) + ids)
    {
        MergeTried t;
        t.cue = cueId;
        t.ids = QList<quint32>({ onto }) + ids;
        t.ok = m_st->canMergeLayersInto(cueId, onto, ids, &t.why);
        m_mergeTried = t;
    }
    *refused = !m_mergeTried.ok;
    return m_mergeTried.ok ? tr("Merge %1 into “%2”").arg(what, named(*to)) : m_mergeTried.why;
}

bool ShowTreeView::dropLayersOnto(const QList<LayerRef> &refs, quint32 cueId, quint32 onto, bool stayOnCue)
{
    bool refused = false;
    const QString hint = layerMergeHint(refs, cueId, onto, false, &refused);
    if (hint.isEmpty() || refused)
        return false;
    QList<quint32> ids;
    for (const LayerRef &ref : refs)
        ids << ref.second;
    QString why;
    const quint32 merged = m_st->mergeLayersInto(cueId, onto, ids, &why);
    if (merged == invalidId())
    {
        m_hint->setText(why);
        return false;
    }
    if (!stayOnCue)
        selectLayers(cueId, { merged });
    const Cue *c = m_st->cue(cueId);
    const Layer *l = c == nullptr ? nullptr : c->layer(merged);
    m_hint->setText(l == nullptr ? QString()
                                 : tr("Merged into one layer: %1").arg(!l->name.isEmpty() ? l->name
                                                                                       : m_st->targetLabel(l->target)));
    return true;
}

void ShowTreeView::sayMergeRefused(const QString &why)
{
    m_hint->setText(why);
    // Once the drag has ended, or it is put away with it.
    const QPoint at = QCursor::pos();
    QTimer::singleShot(100, this, [this, why, at]() { QToolTip::showText(at, why, this, QRect(), 8000); });
}

QString ShowTreeView::duplicateSettingKey()
{
    return QStringLiteral("showtree/duplicateInTracking");
}

QString ShowTreeView::duplicateSetting()
{
    const QString v = QSettings().value(duplicateSettingKey(), QStringLiteral("ask")).toString();
    return v == QLatin1String("cue") || v == QLatin1String("copy") ? v : QStringLiteral("ask");
}

bool ShowTreeView::duplicateOrAddCue()
{
    const QList<quint32> cues = selectedCues();
    const bool layer = currentKind() == LayerNode || currentKind() == TrackedLayerNode;
    const quint32 cueId = layer ? currentCueId()
                                : cues.count() == 1 && currentKind() == CueNode ? cues.first() : invalidId();
    if (cueId == invalidId() || !m_st->copyOnlyRepeats(cueId))
        return duplicateSelection();
    const CueList *list = m_st->listOfCue(cueId);
    const QString label = m_st->cueLabel(*list, list->indexOf(cueId));
    DuplicateChoice choice = DuplicateCancel;
    const QString setting = duplicateSetting();
    if (setting == QLatin1String("cue"))
        choice = DuplicateAddCue;
    else if (setting == QLatin1String("copy"))
        choice = DuplicateCopy;
    else
    {
        const QString text = tr("%1 is in a tracking list. A new cue after it (+ Cue) already starts from "
                                "everything it plays, and a later change to %1 still reaches it. A duplicate "
                                "sets every value again (\"= tracked\"), so such a change stops at the copy. + Cue is a new cue: "
                                "its times and notes are a new cue's, not those of %1.")
                             .arg(label);
        bool dontAsk = false;
        if (m_duplicateAsker)
            choice = m_duplicateAsker(text, &dontAsk);
        else
        {
            QMessageBox box(QMessageBox::Question, tr("Duplicate in a tracking list"), text, QMessageBox::NoButton,
                            this);
            box.setObjectName("stDuplicateAsk");
            QPushButton *add = box.addButton(tr("+ Cue (tracks)"), QMessageBox::AcceptRole);
            QPushButton *copy = box.addButton(tr("Duplicate"), QMessageBox::DestructiveRole);
            box.addButton(QMessageBox::Cancel);
            box.setDefaultButton(add);
            QCheckBox *remember = new QCheckBox(tr("Don't ask again (Settings ▸ Editing changes it)"),
                                                &box);
            remember->setObjectName("stDuplicateDontAsk");
            box.setCheckBox(remember);
            box.exec();
            choice = box.clickedButton() == add ? DuplicateAddCue
                     : box.clickedButton() == copy ? DuplicateCopy : DuplicateCancel;
            dontAsk = remember->isChecked();
        }
        if (choice == DuplicateCancel)
            return false;
        if (dontAsk)
            QSettings().setValue(duplicateSettingKey(),
                                 choice == DuplicateAddCue ? QStringLiteral("cue") : QStringLiteral("copy"));
    }
    if (choice == DuplicateCopy)
        return duplicateSelection();
    if (choice != DuplicateAddCue)
        return false;
    const int before = int(list->cues.count());
    const quint32 listId = list->id;
    slotNewCue();
    const CueList *after = m_st->cueList(listId);
    if (after == nullptr || after->cues.count() != before + 1)
        return false;
    const quint32 made = currentCueId();
    m_hint->setText(tr("+ Cue %1: it tracks from %2, so it plays the same and a change to %2 reaches it")
                    .arg(m_st->cueLabel(*after, after->indexOf(made)), label));
    return true;
}

bool ShowTreeView::duplicateSelection()
{
    // From a layer, its cue: a cue has one layer on a group, so there is
    // nowhere in it for a copy of the layer.
    if (currentKind() == LayerNode || currentKind() == TrackedLayerNode)
    {
        const quint32 cueId = currentCueId();
        QString said;
        const QList<quint32> made = pasteCuesAfter(QStringLiteral("dup"), { cueId }, cueId, &said);
        if (made.isEmpty())
            return false;
        selectNode(made.last());
        m_hint->setText(said);
        return true;
    }
    // Cues: right after the last of them, as `dup`.
    const QList<quint32> cues = currentKind() == CueNode ? m_st->cuesToCopy(selectedCues()) : QList<quint32>();
    if (!cues.isEmpty())
    {
        quint32 last = currentCueId();
        const CueList *list = m_st->listOfCue(cues.contains(last) ? last : cues.last());
        for (quint32 id : cues)
            if (list != nullptr && list->indexOf(id) > list->indexOf(last))
                last = id;
        QString said;
        const QList<quint32> made = pasteCuesAfter(QStringLiteral("dup"), cues, last, &said);
        if (made.isEmpty())
            return false;
        selectCues(made);
        m_hint->setText(said);
        return true;
    }
    const ShowTreeCommand::Clipboard keep = m_commander->clipboard;
    const bool ok = copySelection() && pasteClipboard();
    m_commander->clipboard = keep;          // ⌘D leaves what ⌘C took
    return ok;
}

bool ShowTreeView::isCommandLineVisible() const
{
    return !m_terminal->isHidden();
}

QString ShowTreeView::commandMessage() const
{
    return m_commandMsg->text();
}

ShowTreeCommand::Context ShowTreeView::placeContext() const
{
    ShowTreeCommand::Context ctx;
    for (QTreeWidgetItem *item = m_tree->currentItem(); item != nullptr; item = item->parent())
        if (item->data(0, KindRole).toInt() == ProductionNode)
            ctx.production = item->data(0, IdRole).toUInt();
    ctx.top = ctx.production == invalidId();
    if (ctx.top && m_st->productions().count() == 1)
        ctx.production = m_st->productions().first().id;
    ctx.list = currentListId();
    ctx.cue = currentCueId();
    if (currentKind() == SectionNode)
        ctx.section = m_tree->currentItem()->data(0, SectionRole).toString();
    ctx.layer = currentKind() == LayerNode ? currentId() : invalidId();
    if (currentKind() == TrackedLayerNode || currentKind() == MoveNode)
    {
        ctx.onRow = m_tree->currentItem()->text(0);
        if (currentKind() == MoveNode && m_tree->currentItem()->data(0, OwnMoveRole).toBool())
            ctx.moveTarget = m_tree->currentItem()->data(0, TargetRole).toUInt();
    }
    // Several rows in the tree's order; one needs no look through the tree.
    const QList<QTreeWidgetItem *> rows = m_tree->selectedItems();
    auto add = [&ctx](const QTreeWidgetItem *item) {
        const int kind = item->data(0, KindRole).toInt();
        const quint32 id = item->data(0, IdRole).toUInt();
        if (kind == CueNode)
            ctx.cues << id;
        else if (kind == LayerNode)
            ctx.layers << qMakePair(item->data(0, CueRole).toUInt(), id);
    };
    if (rows.count() == 1)
        add(rows.first());
    else if (!rows.isEmpty())
        for (QTreeWidgetItemIterator it(m_tree, QTreeWidgetItemIterator::Selected); *it; ++it)
            add(*it);
    // Lights picked elsewhere are what it is about, not a layer's.
    ctx.lights = pickedLights();
    if (!ctx.lights.isEmpty())
    {
        ctx.layer = ctx.moveTarget = invalidId();
        ctx.layers.clear();
        ctx.onRow.clear();
    }
    return ctx;
}

ShowTreeCommand::Context ShowTreeView::commandContext()
{
    ShowTreeCommand::Context ctx = placeContext();
    ctx.recentPalettes = recentPalettes();
    return ctx;
}

bool ShowTreeView::runCommand(const QString &line)
{
    // Not run: a question or a proposal waiting is not answered by it.
    if (ShowTreeCommand::isClear(line))
    {
        clearTyped();
        clearCommandOutput();
        m_keys->ran(line);
        return true;
    }
    const QScopedValueRollback<bool> typing(m_inCommand, true);
    const QString first = line.trimmed().section(QLatin1Char(' '), 0, 0).toLower();
    const QScopedValueRollback<bool> trying(m_tryEndSaid, first == QLatin1String("try") || first == QLatin1String("keep")
                                                              || first == QLatin1String("undo"));
    clearTyped();
    m_terminal->ran(line);
    m_answerRows = selectedRows();
    const ShowTreeCommand::Context ctx = commandContext();

#ifdef QLC_AI_ASSIST
    // "? question": AI Assist's (it answers in the help pane, later).
    // Return alone never applies its changes while a copy waits for y or n.
    if (m_ai != nullptr && !(m_commander->isAsking() && line.trimmed().isEmpty()) && m_ai->handle(line, ctx))
    {
        m_keys->ran(line);
        m_commander->dropQuestion();
        showCommandAsking();
        return true;
    }
#endif
    // A part of the show that is off says so, as its hidden row can't.
    const bool off = !ShowFeatures::isOn(ShowFeatures::Blocking)
                     && line.trimmed().section(QLatin1Char(' '), 0, 0).compare(QLatin1String("blocking"), Qt::CaseInsensitive) == 0;
    ShowTreeCommand::Result r;
    const BeforeUndo before = beforeUndo();
    const int onKind = currentKind();
    const quint32 onRow = currentId(), onCue = currentCueId();
    if (off)
        r.message = tr("Blocking is off for this show. View ▸ Workspace ▸ Custom… turns it on.");
    else
        r = m_operations->runLine(line, ctx);
    showCommandAsking();
    if (!r.question.isEmpty())
    {
        // Nothing ran: it would replace something. The next line is the
        // answer (slotCommandEntered() empties this one).
        m_suggestedFrom.clear();
        clearCommandError();
        m_commandMsg->setText(!r.choices.isEmpty() ? choiceWords(r)
                              : (r.either ? tr("%1 Esc: nothing changes.")
                                          : tr("%1 Type y to do it, n to leave it.")).arg(r.question));
        QPalette pal = m_commandMsg->palette();
        pal.setColor(QPalette::WindowText, palette().color(QPalette::WindowText));
        m_commandMsg->setPalette(pal);
        m_keys->ran(line, !r.answer);
        return false;
    }
    // One line (docs/design/AI_ASSIST.md section 7): a line that isn't a
    // command is spell-checked here first, then (AI Assist on, Design) asked
    // of the assistant with the parser's error. Neither runs anything.
    if (!r.levelKey.isEmpty())
    {
        // A word this level hides: said on the screen, with the switch.
        m_commandMsg->setText(r.message);
        ShowLevel::instance()->offer(r.levelKey, r.message);
        return false;
    }
    if (!off && !r.ok && r.help.isEmpty() && !r.needsQuotes && !r.answer && !m_runningLines)
    {
        bool sent = false;
        if (oneLineFallback(line, ctx, &r, &sent))
        {
            m_keys->ran(line, sent);
            return sent;
        }
    }
    m_suggestedFrom.clear();
#ifdef QLC_AI_ASSIST
    // A command ran: AI Assist's last answer has done its job.
    if (r.ok && m_ai != nullptr)
        m_ai->movedOn();
#endif
    showResult(r);
    if (r.ok && !r.asGroup.isEmpty())
        m_commandMsg->setText(asGroupWords(line, ctx, r));
    if (r.letGo)
        letGoOfLights();
    // A palette made or named for editing: in the Look Editor, and shown
    // in the Library (R2).
    if (r.ok && r.editPalette != QLCPalette::invalidId() && m_doc->palette(r.editPalette) != nullptr)
    {
        reloadLibrary();
        selectLibraryPalette(r.editPalette);
        editPalette(r.editPalette);
    }
    if (!r.help.isEmpty())
    {
        // Open, a terminal's answers are all in one place.
        m_terminal->addPage(r.help);
        bool pane = true;
#ifdef QLC_AI_ASSIST
        // AI Assist's changes to apply stay in sight: the page is in the record.
        pane = !(m_terminal->isOpen() && m_ai != nullptr && m_ai->isProposalShown());
#endif
        if (pane)
        {
            m_terminal->setHelp(r.help);
            m_commandHelp->setVisible(!m_terminal->isOpen());
        }
    }
    if (!r.ok)
        return false;

    m_keys->ran(line, !r.answer);
    // A line that goes somewhere has the row it went to in the middle of the
    // tree ("when cd to a target it should be middle of view in tree if
    // possible": the owner, 2026-12-29). open and close see to theirs.
    const bool goes = r.wentTo || line.trimmed().section(QLatin1Char(' '), 0, 0).compare(QLatin1String("cue"), Qt::CaseInsensitive) == 0;
    const auto there = qScopeGuard([this, goes, fold = r.fold, was = m_commander->dirOf(ctx)]() {
        QTreeWidgetItem *row = m_tree->currentItem();
        if (row != nullptr && fold == ShowTreeCommand::Result::AsItIs
            && (goes || m_commander->dirOf(placeContext()) != was))
            showInMiddle(row);
    });
    if (line.trimmed().section(QLatin1Char(' '), 0, 0).compare(QLatin1String("undo"), Qt::CaseInsensitive) == 0
        && selectAfterUndo(before))
        return true;
    // W3: `wb`: the cue (and its layer) in the Workbench, docked here.
    if (r.openWorkbench)
        return openInWorkbench(r.context.cue, r.layer);
    // open, close: the row they went to, and what is below it.
    if (r.fold != ShowTreeCommand::Result::AsItIs)
    {
        if (r.wentTo)
        {
            // They show rows: after Stop All, or Stop on the page, the stage
            // stays off, as after an undo.
            if (m_st->stopHeld() || m_previewStopped)
                m_lastPickedCue = r.context.cues.isEmpty() ? r.context.cue : r.context.cues.first();
            selectPlace(r.context);
        }
        foldPlace(r);
        return true;
    }
    // try: seen now, as a cue picked is (Stop on the page was for before).
    if (r.tried)
    {
        m_previewStopped = false;
        pickCurrentCue();
        updateTryBar();
    }
    // Where the command leaves the selection: its layer, cue or list (or,
    // acting on the layers selected, as it was).
    if (r.keepSelection)
        return true;
    if (r.wentTo)
    {
        // cd, song: that row, a song's too; at the top, none.
        selectPlace(r.context);
        return true;
    }
    if (r.context.cues.count() > 1)
    {
        // cue 1.0.5 thru 1.0.8: every one of them.
        selectCues(r.context.cues);
        return true;
    }
    // fade, undo, help go nowhere: on a layer it stays there. Up on its cue,
    // the next look went on all of it (2026-12-30).
    if (!goes && r.layer == invalidId() && onCue != invalidId() && r.context.cue == onCue
        && (onKind == LayerNode || onKind == TrackedLayerNode || onKind == MoveNode)
        && currentKind() == onKind && currentId() == onRow && currentCueId() == onCue)
        return true;
    if (r.layer != invalidId() && r.context.cue != invalidId())
        selectNode(r.layer, r.context.cue);
    else if (r.context.cue != invalidId())
        selectNode(r.context.cue);
    else if (r.context.list != invalidId())
        selectPlace(r.context);         // with a song selected, that one still
    else if (r.context.production != invalidId() && r.context.production != ctx.production)
        selectNode(r.context.production);
    return true;
}

bool ShowTreeView::isCommandAsking() const
{
    return m_commander->isAsking();
}

void ShowTreeView::showCommandAsking()
{
    if (m_commander->isAsking())
        m_command->setPlaceholderText(m_commander->choices() == 0 ? tr("y or n")
                                      : m_commander->choices() == 2 ? tr("1, 2 or n") : tr("1 to %1, or n").arg(m_commander->choices()));
#ifdef QLC_AI_ASSIST
    // AI Assist's hint ("or ask in plain words") stays on the end.
    else if (m_ai != nullptr)
        m_ai->setBasePlaceholder(basePlaceholder());
#endif
    else
        m_command->setPlaceholderText(basePlaceholder());
}

void ShowTreeView::showResult(const ShowTreeCommand::Result &r)
{
    m_commandMsg->setText(r.message);
    QPalette pal = m_commandMsg->palette();
    pal.setColor(QPalette::WindowText, r.ok ? palette().color(QPalette::WindowText) : QColor(Qt::red));
    m_commandMsg->setPalette(pal);
    m_commandMsgError = !r.ok;
    if (m_commandMsgTimer != nullptr)
    {
        m_commandMsgTimer->stop();
        if (!r.ok)
            m_commandMsgTimer->start();
    }
}

bool ShowTreeView::runForCues(const QString &line, const QList<quint32> &cues)
{
    const CueList *list = cues.isEmpty() ? nullptr : m_st->listOfCue(cues.first());
    if (list == nullptr)
        return false;
    const QScopedValueRollback<bool> typing(m_inCommand, true);
    clearTyped();
    ShowTreeCommand::Context ctx = commandContext();
    ctx.list = list->id;
    ctx.cue = cues.first();
    ctx.cues = cues;
    ctx.layer = invalidId();
    ctx.layers.clear();
    const ShowTreeCommand::Result r = m_operations->runLine(line, ctx);
    showResult(r);
    m_several->say(r.ok ? QString() : r.message);
    if (!r.ok)
        return false;
    m_keys->ran(line);
    if (isCommandLineVisible())
        showTyped(line, r.message);
    return true;
}

void ShowTreeView::selectCues(const QList<quint32> &cues)
{
    if (cues.isEmpty() || !selectNode(cues.first()))
        return;
    for (quint32 id : cues)
        if (QTreeWidgetItem *item = findItem(id, invalidId()))
            item->setSelected(true);
}

bool ShowTreeView::oneLineFallback(const QString &line, const ShowTreeCommand::Context &ctx,
                                   ShowTreeCommand::Result *r, bool *sent)
{
    *sent = false;
    m_suggestedFrom.clear();
    if (!r->offer.isEmpty())
    {
        // The answer has the line for it: nothing to spell-check.
        m_suggestedFrom = line;
        m_suggestedLine = r->offer;
        m_command->setText(r->offer);
        m_command->end(false);
        m_commandMsg->setText(tr("%1 Enter runs the line below, Esc puts back what you typed.").arg(r->message));
        QPalette pal = m_commandMsg->palette();
        pal.setColor(QPalette::WindowText, palette().color(QPalette::WindowText));
        m_commandMsg->setPalette(pal);
        return true;
    }
    // Step 2: what the line reads as -- the command line's words with a
    // near miss (a typo), language, or between (classifyFailure()).
    const ShowTreeCommand::Failure f = m_commander->classifyFailure(line, ctx, r->unparsed);
    // The local spell-check's fix goes in the line, to read and run with
    // Enter (Esc puts back what was typed); nothing ran.
    auto offerFix = [this, &line, &f]() {
        m_suggestedFrom = line;
        m_suggestedLine = f.fix;
        m_command->setText(f.fix);
        m_command->end(false);
        m_commandMsg->setText(tr("Did you mean “%1”? Enter runs it, Esc puts back what you typed.").arg(f.fix));
        QPalette pal = m_commandMsg->palette();
        pal.setColor(QPalette::WindowText, palette().color(QPalette::WindowText));
        m_commandMsg->setPalette(pal);
        return true;
    };
    if (f.kind == ShowTreeCommand::Failure::Typo)
        return !f.fix.isEmpty() && offerFix();      // else the parser's answer stands
#ifdef QLC_AI_ASSIST
    // Step 3: language, or unsure: AI Assist's, in Design (the fix, if
    // any, offered as a link with the answer). Operate never asks.
    if (m_ai != nullptr)
    {
        if (m_doc->mode() == Doc::Design)
        {
            QString note;
            const QString link = f.kind == ShowTreeCommand::Failure::Unsure ? f.fix : QString();
            if (m_ai->fallback(line, r->message, ctx, &note, link))
            {
                *sent = true;
                return true;
            }
            if (f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty())
                return offerFix();
            if (!note.isEmpty())
                r->message += QLatin1Char(' ') + note;
            return false;
        }
        if (f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty())
            return offerFix();
        if (f.kind == ShowTreeCommand::Failure::Language)
            r->message += QLatin1Char(' ') + (AiAssist::isEnabled()
                                                  ? tr("AI Assist takes plain words in Design mode only.")
                                                  : tr("AI Assist takes plain words in Design mode; turn it on in Settings ▸ AI Assist."));
        return false;
    }
#endif
    return f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty() && offerFix();
}

void ShowTreeView::slotCommandEntered()
{
    const QString line = m_command->text();
    if (isSeveralLines(line))
        return runLines(line);
    // setText(), not clear(): what ran is no typing for ⌘Z to bring back.
    const bool done = runCommand(line) || m_commander->isAsking();
    // In the terminal it stands above with what is wrong with it, and a new
    // prompt is empty, as a shell's: earlier commands have it too. A line
    // offered in its place stays.
    const bool stands = m_terminal->isOpen() && m_command->text() == line;
    if (!done && m_command->text() == line)
        m_keys->ran(line);
    if (done || stands)
        m_command->setText(QString());
    else
        m_keys->refused();              // the next one typed takes its place
}

bool ShowTreeView::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_mainSplit && ev->type() == QEvent::Resize)
        applyPendingSplit();
    // The names of the cues an edit reached, while the row says so.
    if (m_commandMsg != nullptr && obj == m_commandMsg && ev->type() == QEvent::ToolTip
        && (m_reachedText.isEmpty() || !m_commandMsg->text().contains(m_reachedText)))
        return true;
    if (m_tree != nullptr && obj == m_tree->viewport() && ev->type() == QEvent::Resize)
    {
        fitTreeColumns();
        if (m_treeSearchNone != nullptr)
            m_treeSearchNone->setGeometry(m_tree->viewport()->rect().adjusted(12, 12, -12, 0));
    }
    if (m_treeSearch != nullptr && obj == m_treeSearch && ev->type() == QEvent::KeyPress)
    {
        const QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        switch (ke->key())
        {
        case Qt::Key_Down:
            treeSearchMove(1);
            return true;
        case Qt::Key_Up:
            treeSearchMove(-1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            treeSearchOpen();
            return true;
        case Qt::Key_Escape:
            clearTreeSearch();
            return true;
        default:
            break;
        }
    }
    // Q60: a click in the tree applies a time typed on the cue page first,
    // to the cue it was typed for -- before the click selects another.
    if (m_tree != nullptr && obj == m_tree->viewport() && ev->type() == QEvent::MouseButtonPress)
        commitPendingCueEdits();
    // A click on a cue (or a layer in it) is a pick, also on the one already
    // selected: after GO it takes the stage back (LIVE_BLIND.md).
    if (m_tree != nullptr && obj == m_tree->viewport() && ev->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent *>(ev)->button() == Qt::LeftButton
        && m_tree->itemAt(static_cast<QMouseEvent *>(ev)->position().toPoint()) != nullptr)
        pickCurrentCue();
    // Esc in a time field: the cue's own value back, nothing applied.
    if (ev->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Escape
        && (obj == m_cueFadeIn || obj == m_cueFadeOut || obj == m_cueHold || obj == m_cueWait || obj == m_cueFollowSecs)
        && (m_cueTimesDirty || m_cueWaitDirty || !static_cast<QDoubleSpinBox *>(obj)->hasAcceptableInput()))
    {
        revertCueTimes();
        static_cast<QDoubleSpinBox *>(obj)->selectAll();
        return true;
    }
    // Shown or hidden, by whoever: AI Assist answers there, Esc closes it.
    if (obj == m_commandHelp && (ev->type() == QEvent::ShowToParent || ev->type() == QEvent::HideToParent))
        m_commandHelpButton->setChecked(isHelpShown());
    // F1 in the command line: its words, not the help window.
    if (obj == m_command && ev->type() == QEvent::ShortcutOverride
        && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_F1)
    {
        ev->accept();
        return true;
    }
    if (obj == m_command && ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_F1 && ke->modifiers() == Qt::NoModifier)
        {
            setHelpShown(!isHelpShown());
            return true;
        }
        // The lines run before, and a shell's editing keys.
        if (m_keys->keyPress(ke))
            return true;
        // ? typed first: the help shows (the ? stays: a question for AI
        // Assist may follow, and Return alone is help too).
        if (ke->text() == QLatin1String("?") && m_command->text().trimmed().isEmpty())
            setHelpShown(true);
        // Tab, and the list it opens over the line (↑ ↓ Esc while it is there).
        // While a copy waits for its y or n, the question stays in sight.
        const bool asking = m_commander->isAsking();
        if (asking && m_command->text().isEmpty() && (ke->key() == Qt::Key_Tab || ke->key() == Qt::Key_Backtab))
            return true;
        if (m_completer->keyPress(ke))
        {
            if (!asking)
            {
                clearCommandError();
                m_terminal->settle();
            }
            return true;
        }
        if (ke->key() == Qt::Key_Escape)
        {
            // A suggestion in the line: what was typed comes back.
            if (!m_suggestedFrom.isNull() && m_command->text() == m_suggestedLine)
            {
                m_command->setText(m_suggestedFrom);
                m_suggestedFrom.clear();
                m_terminal->settle();
                return true;
            }
#ifdef QLC_AI_ASSIST
            // A question in flight first; a copy's before changes waiting.
            if (m_ai != nullptr && (m_ai->isAsking() || !m_commander->isAsking()) && m_ai->cancel())
                return true;
#endif
            // A copy that asked first: Esc does nothing at all (n may take
            // point numbers).
            if (m_commander->isAsking())
            {
                m_command->clear();
                clearTyped();
                const ShowTreeCommand::Result r = m_commander->leaveIt(commandContext());
                showCommandAsking();
                showResult(r);
                return true;
            }
            // A change tried, and nothing typed: let go of it.
            if (m_command->text().isEmpty() && letGoOfTry())
                return true;
            // vi's: to its normal mode first.
            if (m_keys->escape())
                return true;
            // The help first, then a line clicked, the lights picked, back to the tree.
            if (m_commandHelp->isVisible())
            {
                m_terminal->closeHelp();
#ifdef QLC_AI_ASSIST
                if (m_ai != nullptr)
                    m_ai->closeAnswer();    // and what the message says of it
#endif
            }
            else if (m_terminal->takeBack() || letGoOfLights())
                return true;
            else
            {
                if (!window()->isActiveWindow())
                    window()->activateWindow();         // the terminal is in its own
                m_tree->setFocus(Qt::ShortcutFocusReason);
            }
            return true;
        }
    }
    if (obj == m_tree && ev->type() == QEvent::KeyPress && !m_renaming)
    {
        // Return / F2: rename in place, as in the Programming tab.
        const int key = static_cast<QKeyEvent *>(ev)->key();
        if ((key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_F2)
            && startRename())
            return true;
    }
    if (obj == m_tree && ev->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Slash
        && (static_cast<QKeyEvent *>(ev)->modifiers() & Qt::ControlModifier))
    {
        // ⌘/: skip the selected cues, or put them back.
        toggleSkipSelected();
        return true;
    }
    if (obj == m_tree && ev->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(ev)->text() == QLatin1String("/"))
    {
        focusLibraryFilter();
        return true;
    }
    if (obj == m_filter && ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
        {
            // What is selected, else the first item the filter left showing.
            if (m_library->selectedItems().isEmpty())
                for (QTreeWidgetItemIterator it(m_library); *it; ++it)
                {
                    const int kind = (*it)->data(0, KindRole).toInt();
                    if (kind == LibSection || kind == LibFolder || (*it)->isHidden())
                        continue;
                    bool shown = true;
                    for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                        shown &= !p->isHidden();
                    if (!shown)
                        continue;
                    m_library->setCurrentItem(*it);
                    (*it)->setSelected(true);
                    break;
                }
            applyLibrarySelection(ke->modifiers() & Qt::AltModifier);
            return true;
        }
        if (ke->key() == Qt::Key_Down)
        {
            m_library->setFocus(Qt::OtherFocusReason);
            return true;
        }
        if (ke->key() == Qt::Key_Escape)
        {
            m_tree->setFocus(Qt::ShortcutFocusReason);
            endLibraryPeek();
            return true;
        }
    }
    if (obj == m_tree && ev->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(ev)->text() == QLatin1String(":"))
    {
        // : in the tree: to the command line (⌘L is Show Lock).
        focusCommandLine();
        return true;
    }
    /* Anything else typed in the tree, or in the Library, goes in the command
       line. In Design only: in Operate the next letter may be the key of a
       hit, and a line that had taken the keyboard would swallow it. */
    if (((obj == m_tree && !m_renaming) || (m_library != nullptr && obj == m_library && !m_libRenaming))
        && ev->type() == QEvent::KeyPress && m_doc->mode() == Doc::Design && isCommandLineVisible()
        && m_keys->listKey(static_cast<QKeyEvent *>(ev)))
        return true;
    return QWidget::eventFilter(obj, ev);
}

CallingScriptView *ShowTreeView::showCallingScript()
{
    const quint32 prod = currentProductionId();
    if (prod == invalidId())
        return nullptr;
    if (m_scriptView != nullptr && m_scriptView->productionId() != prod)
    {
        m_scriptView->close();
        delete m_scriptView;
    }
    if (m_scriptView == nullptr)
    {
        m_scriptView = new CallingScriptView(m_doc, prod, this);
        m_scriptView->setAttribute(Qt::WA_DeleteOnClose, false);
        m_scriptView->setCueSource([this]() { return currentCueId(); });
        m_scriptView->setListSource([this]() { return currentListId(); });
    }
    m_scriptView->show();
    m_scriptView->raise();
    m_scriptView->activateWindow();
    return m_scriptView;
}

quint32 ShowTreeView::cueTrackedBlocking(quint32 cueId) const
{
    const ShowTree::CueList *list = m_st->listOfCue(cueId);
    quint32 tracked = 0;
    if (list != nullptr)
    {
        const int at = list->indexOf(cueId);
        for (int i = at - 1; i >= 0; --i)
            if (!list->cues.at(i).skip)
            {
                tracked = m_st->cueBlocking(list->cues.at(i).id);
                break;
            }
        if (at <= 0 && list->isSubCues())
            tracked = m_st->cueBlocking(list->subOf);
    }
    return tracked == invalidId() ? 0 : tracked;
}

void ShowTreeView::cueBlockingMenu(QMenu *menu, const QList<quint32> &cueIds)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr || cueIds.isEmpty())
        return;
    // Ticked: the value all of them share (several differing: none).
    quint32 own = m_st->cueOwnBlocking(cueIds.first());
    for (quint32 c : cueIds)
        if (m_st->cueOwnBlocking(c) != own)
            own = invalidId() - 1;
    QActionGroup *group = new QActionGroup(menu);
    auto item = [&](const QString &text, quint32 set, const QString &name) {
        QAction *a = menu->addAction(text);
        a->setObjectName(name);
        a->setCheckable(true);
        a->setChecked(own == set);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, cueIds, set]() { m_st->setCuesBlocking(cueIds, set); });
    };
    item(tr("Tracks (%1)").arg(mp->blockingName(cueTrackedBlocking(cueIds.first()))), invalidId(),
         QStringLiteral("stCueBlockingTracks"));
    item(mp->blockingName(MonitorProperties::defaultBlocking()), MonitorProperties::defaultBlocking(),
         QStringLiteral("stCueBlockingDefault"));
    for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
        item(b.name, b.id, QStringLiteral("stCueBlockingSet%1").arg(b.id));
    menu->addSeparator();
    QAction *fresh = menu->addAction(tr("New Blocking from Positions Now\u2026"));
    fresh->setObjectName(QStringLiteral("stCueBlockingNewMenu"));
    connect(fresh, &QAction::triggered, this, [this, cueIds]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save Positions as Blocking"),
                tr("Name (where the people stand, e.g. \"Apron number\"):"),
                QLineEdit::Normal, QString(), &ok);
        if (!ok || name.trimmed().isEmpty())
            return;
        const quint32 from = m_st->cueBlocking(cueIds.first());
        const quint32 id = BlockingView::savePositionsAs(m_doc, name, from == invalidId() ? 0 : from);
        m_st->setCuesBlocking(cueIds, id);
        fillCueBlocking();
    });
}

void ShowTreeView::fillCueBlocking()
{
    if (m_cueBlocking == nullptr)
        return;
    QSignalBlocker block(m_cueBlocking);
    m_cueBlocking->clear();
    const ShowTree::Cue *cue = m_pageCue == invalidId() ? nullptr : m_st->cue(m_pageCue);
    if (cue == nullptr)
        return;
    MonitorProperties *mp = m_doc->monitorProperties();
    // Unset: it tracks -- say from what, as a tracked value does.
    const quint32 tracked = cueTrackedBlocking(cue->id);
    m_cueBlocking->addItem(tr("Tracks (%1)").arg(mp->blockingName(tracked)), invalidId());
    m_cueBlocking->addItem(mp->blockingName(MonitorProperties::defaultBlocking()),
                           MonitorProperties::defaultBlocking());
    for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
        m_cueBlocking->addItem(b.name, b.id);
    int at = m_cueBlocking->findData(cue->blocking);
    if (at < 0 && cue->blocking != invalidId())
    {
        // A set since removed: it plays Default; say so.
        m_cueBlocking->addItem(tr("(removed: Default)"), cue->blocking);
        at = m_cueBlocking->count() - 1;
    }
    m_cueBlocking->setCurrentIndex(qMax(0, at));
    if (m_cueBlockingRename != nullptr)
        m_cueBlockingRename->setEnabled(mp->hasBlockingSet(m_st->cueBlocking(cue->id)));
}

/****************************************************************************
 * Cue at a glance (A): the Looks column, the live cue
 ****************************************************************************/

/* A layer with a Colour and no level: its lights stay dark, which nothing on
   its row or page said. Only when it is certain: every light it has takes its
   level from a dimmer, and no layer of the cue gives any of them one, nor an
   effect that might. */
bool ShowTreeView::hasNoLevel(const ResolvedCue &cue, const ResolvedLayer &layer) const
{
    const auto plays = [](const ResolvedLayer &l, const QString &key) {
        const auto it = l.values.constFind(key);
        return it != l.values.constEnd() && !it.value().look.none;
    };
    const auto mayLight = [&plays](const ResolvedLayer &l) {
        if (l.target.isOpaque() || plays(l, KeyDimmer))
            return true;
        for (auto it = l.values.constBegin(); it != l.values.constEnd(); ++it)
            if (isEffectKey(it.key()) && !it.value().look.none)
                return true;
        return false;
    };
    if (layer.release || !plays(layer, KeyColour) || mayLight(layer))
        return false;
    const QList<quint32> lights = m_st->targetFixtures(layer.target);
    if (lights.isEmpty())
        return false;
    for (quint32 fid : lights)
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr || !fx->hasDimmer())
            return false;
    }
    for (const ResolvedLayer &other : cue.layers)
    {
        if (other.release || !mayLight(other))
            continue;
        if (other.target.isOpaque())
            return false;               // a function: what it lights isn't known here
        for (quint32 fid : m_st->targetFixtures(other.target))
            if (lights.contains(fid))
                return false;
    }
    return true;
}

void ShowTreeView::lookChipsFor(const ResolvedLayer &rl, bool tracked, QVariantList *chips, QStringList *words,
                                bool dark) const
{
    auto chip = [tracked](const QString &kind, const QString &key, const QString &text, const QColor &c,
                          quint32 pid) {
        QVariantMap m;
        m.insert(QStringLiteral("kind"), kind);
        m.insert(QStringLiteral("key"), key);
        m.insert(QStringLiteral("text"), text);
        m.insert(QStringLiteral("tracked"), tracked);
        m.insert(QStringLiteral("palette"), pid);
        if (c.isValid())
            m.insert(QStringLiteral("colour"), c);
        return m;
    };
    // A one-off's name says where it was made ("#ff8000-ish · 1.0.1 Towers"):
    // the chip says only its value.
    auto shortName = [](const QString &name) { return name.section(QStringLiteral(" · "), 0, 0); };

    // Colour: a swatch each (colour 1, 2, 3), the first named.
    const ResolvedValue colour = rl.values.value(KeyColour);
    if (!colour.look.none)
    {
        bool first = true;
        for (quint32 pid : colour.look.palettes)
        {
            const QLCPalette *p = m_doc->palette(pid);
            if (p == nullptr || p->type() != QLCPalette::Color)
                continue;
            chips->append(chip(QStringLiteral("colour"), KeyColour, first ? shortName(p->name()) : QString(),
                               p->rgbValue(), pid));
            if (first)
                words->append(shortName(p->name()));
            first = false;
        }
    }
    // Dimmer: Full, Out or a percent.
    const ResolvedValue dimmer = rl.values.value(KeyDimmer);
    if (!dimmer.look.none && !dimmer.look.palettes.isEmpty())
        if (const QLCPalette *p = m_doc->palette(dimmer.look.palettes.first()))
            if (p->type() == QLCPalette::Dimmer && !p->values().isEmpty())
            {
                const int v = p->value().toInt();
                const QString text = v >= 255 ? tr("Full") : v <= 0 ? tr("Out")
                                                : tr("%1%").arg(qRound(v * 100.0 / 255.0));
                chips->append(chip(QStringLiteral("level"), KeyDimmer, text, QColor(), p->id()));
                words->append(text);
            }
    if (dark)
    {
        chips->append(chip(QStringLiteral("dark"), KeyDimmer, tr("no level"), QColor(), invalidId()));
        words->append(tr("no level: dark until a Dimmer is set"));
    }
    // Position: the aim or palette's name, with ◎.
    const ResolvedValue pos = rl.values.value(KeyPosition);
    if (!pos.look.none && !pos.look.palettes.isEmpty())
        if (const QLCPalette *p = m_doc->palette(pos.look.palettes.first()))
        {
            const QString text = QStringLiteral("◎ ") + shortName(p->name());
            chips->append(chip(QStringLiteral("position"), KeyPosition, text, QColor(), p->id()));
            words->append(text);
        }
    // Its effects, by name: a cue whose only change is an effect looked as
    // if nothing had changed.
    for (auto it = rl.values.constBegin(); it != rl.values.constEnd(); ++it)
    {
        if (!isEffectKey(it.key()) || it.value().look.none || it.value().look.palettes.isEmpty())
            continue;
        const QLCPalette *p = m_doc->palette(it.value().look.palettes.first());
        if (p == nullptr)
            continue;
        const QString text = tr("fx %1").arg(shortName(p->name()));
        chips->append(chip(QStringLiteral("effect"), it.key(), text, QColor(), p->id()));
        words->append(text);
    }
}

QList<QPair<QRect, QVariantMap>> ShowTreeView::layoutLookChips(const QRect &rect, const QVariantList &chips,
                                                               const QFontMetrics &fm)
{
    QList<QPair<QRect, QVariantMap>> out;
    if (chips.isEmpty())
        return out;
    const int pad = 4, gap = 6, swatch = 12;
    const int width = rect.width() - 2 * pad;
    QList<QVariantMap> colours, rest;
    for (const QVariant &v : chips)
    {
        const QVariantMap m = v.toMap();
        (m.value(QStringLiteral("kind")).toString() == QLatin1String("colour") ? colours : rest) << m;
    }
    auto restWidth = [&fm](const QVariantMap &m) {
        const QString t = m.value(QStringLiteral("text")).toString();
        return fm.horizontalAdvance(t) + (m.value(QStringLiteral("kind")).toString() == QLatin1String("level") ? 10 : 2);
    };
    // Fold from the right: the position first, then the level; the swatches last.
    QList<QVariantMap> shownRest = rest;
    auto restTotal = [&]() {
        int w = 0;
        for (const QVariantMap &m : std::as_const(shownRest))
            w += restWidth(m) + gap;
        return w;
    };
    const int swatches = colours.count() * (swatch + 3);
    // Effects shorten to "fx" before a colour loses its name or a level goes.
    const QString firstName = colours.isEmpty() ? QString() : colours.first().value(QStringLiteral("text")).toString();
    const int nameRoom = firstName.isEmpty() ? 0 : fm.horizontalAdvance(firstName) + 8;
    for (int i = shownRest.count() - 1; i >= 0 && swatches + nameRoom + restTotal() > width; --i)
        if (shownRest.at(i).value(QStringLiteral("kind")).toString() == QLatin1String("effect"))
            shownRest[i].insert(QStringLiteral("text"), tr("fx"));
    while (!shownRest.isEmpty() && swatches + restTotal() > width)
    {
        int drop = -1;
        for (int i = 0; i < shownRest.count(); ++i)
            if (shownRest.at(i).value(QStringLiteral("kind")).toString() == QLatin1String("position"))
                drop = i;
        shownRest.removeAt(drop >= 0 ? drop : shownRest.count() - 1);
    }
    int x = rect.left() + pad;
    const int textRoom = width - swatches - restTotal();
    for (int i = 0; i < colours.count(); ++i)
    {
        QVariantMap m = colours.at(i);
        const QString t = m.value(QStringLiteral("text")).toString();
        int w = swatch + 3;
        // The first colour's name after the swatches, elided to what is left.
        if (i == colours.count() - 1)
        {
            const QString named = colours.first().value(QStringLiteral("text")).toString();
            if (!named.isEmpty() && textRoom > 30)
            {
                const QString drawn = fm.elidedText(named, Qt::ElideRight, textRoom - 4);
                m.insert(QStringLiteral("drawn"), drawn);
                w += fm.horizontalAdvance(drawn) + 4;
            }
        }
        Q_UNUSED(t)
        if (x + swatch > rect.right())
            break;
        out << qMakePair(QRect(x, rect.top(), w, rect.height()), m);
        x += w;
    }
    if (!colours.isEmpty())
        x += gap;
    for (QVariantMap m : std::as_const(shownRest))
    {
        const int w = restWidth(m);
        m.insert(QStringLiteral("drawn"), m.value(QStringLiteral("text")));
        out << qMakePair(QRect(x, rect.top(), w, rect.height()), m);
        x += w + gap;
    }
    return out;
}

void ShowTreeView::noteTreeTouched()
{
    m_treeTouchedAt = SteadyClock::ms();
}

void ShowTreeView::refreshLiveCues()
{
    applyPreviewWhere(false);
    markLiveRows();
}

void ShowTreeView::markLiveRows()
{
    QSet<quint32> live;
    for (const Production &p : m_st->productions())
        for (const CueList &l : p.lists)
        {
            const quint32 c = m_st->runningCue(l.id);
            if (c != invalidId())
                live.insert(c);
            // A hit that is on now, fired in Design or Operate, wears it too.
            if (l.looks)
                for (const Cue &h : l.cues)
                    if (const Function *f = m_doc->function(h.collection))
                        if (f->isRunning())
                            live.insert(h.id);
        }
    if (live == m_liveCues)
        return;
    const QSet<quint32> fresh = live - m_liveCues;
    m_liveCues = live;
    if (m_tree == nullptr)
        return;
    m_tree->viewport()->update();
    /* Auto-reveal: the new live cue scrolled into view -- never selected --
       unless a hand was on the tree in the last kRevealQuietMs. */
    const bool quiet = m_treeTouchedAt < 0
                       || SteadyClock::ms() - m_treeTouchedAt > kRevealQuietMs;
    if (!quiet || fresh.isEmpty())
        return;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == CueNode && fresh.contains((*it)->data(0, IdRole).toUInt()))
        {
            bool shown = true;
            for (QTreeWidgetItem *up = (*it)->parent(); up != nullptr; up = up->parent())
                shown = shown && up->isExpanded();
            if (shown)
                m_tree->scrollToItem(*it, QAbstractItemView::EnsureVisible);
            break;
        }
}

/****************************************************************************
 * The value popover (B): scope, nudge, done
 ****************************************************************************/

bool ShowTreeView::openValuePopover(QTreeWidgetItem *item, const QString &key)
{
    if (item == nullptr || (key != KeyColour && key != KeyDimmer))
        return false;
    const int kind = item->data(0, KindRole).toInt();
    if (kind != LayerNode && kind != TrackedLayerNode)
        return false;
    const quint32 cueId = item->data(0, CueRole).toUInt();
    const CueList *list = m_st->listOfCue(cueId);
    const Cue *cue = m_st->cue(cueId);
    if (list == nullptr || cue == nullptr)
        return false;
    const int at = list->indexOf(cueId);
    const QList<ResolvedCue> resolved = m_st->resolved(*list);
    if (at < 0 || at >= resolved.count())
        return false;
    quint32 layerId = invalidId();
    const ResolvedLayer *rl = nullptr;
    if (kind == LayerNode)
    {
        layerId = item->data(0, IdRole).toUInt();
        const Layer *l = cue->layer(layerId);
        if (l == nullptr)
            return false;
        rl = resolved.at(at).layer(l->target);
    }
    else
    {
        const QString sig = item->data(0, TargetRole).toString();
        for (const ResolvedLayer &r : resolved.at(at).layers)
            if (r.target.signature() == sig)
                rl = &r;
    }
    if (rl == nullptr)
        return false;
    const ResolvedValue now = rl->values.value(key);
    const QLCPalette *p = now.look.none || now.look.palettes.isEmpty() ? nullptr : m_doc->palette(now.look.palettes.first());

    m_popCue = cueId;
    m_popLayer = layerId;
    m_popTarget = rl->target;
    m_popKey = key;
    m_popScope = ScopeThisCue;     // never remembered as Everywhere
    m_popColour = m_popWas = QColor();
    m_popLevel = m_popLevelWas = -1;
    if (key == KeyColour)
        m_popColour = m_popWas = p != nullptr && p->type() == QLCPalette::Color ? p->rgbValue() : QColor(Qt::white);
    else
    {
        const bool set = p != nullptr && p->type() == QLCPalette::Dimmer;
        m_popLevelWas = set ? qRound(p->value().toInt() * 100.0 / 255.0) : 0;
        m_popLevel = set ? m_popLevelWas : 100;     // "no level": Apply lights it
    }

    // Shared: a named palette used in more than this one place.
    m_popShared = QLCPalette::invalidId();
    m_popSharedUse.clear();
    if (p != nullptr && !m_st->isInlinePalette(p->id()) && m_doc->paletteOps() != nullptr)
    {
        const QList<PaletteOps::Use> uses = m_doc->paletteOps()->usage(p->id());
        if (uses.count() > 1)
        {
            m_popShared = p->id();
            m_popSharedUse = PaletteOps::usageSummary(uses);
        }
    }

    // Where a change here tracks to: the cues after it carrying the same value.
    m_popTracksTo.clear();
    if (list->mode == ListMode::Tracking && !list->looks)
    {
        int last = -1;
        for (int j = at + 1; j < resolved.count(); ++j)
        {
            const ResolvedLayer *next = resolved.at(j).layer(rl->target);
            if (next == nullptr || !next->values.contains(key))
                break;
            const ResolvedValue v = next->values.value(key);
            if (v.origin != Origin::Tracked || v.look != now.look)
                break;
            last = j;
        }
        if (last >= 0)
            m_popTracksTo = m_st->cueNumber(*list, last);
    }

    // The editor: the value now, the nudges, the scope.
    QWidget *editor = new QWidget();
    editor->setObjectName(QStringLiteral("stValuePopover"));
    QVBoxLayout *v = new QVBoxLayout(editor);
    v->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *nowRow = new QHBoxLayout();
    QWidget *swatch = new QWidget(editor);
    swatch->setObjectName(QStringLiteral("stPopSwatch"));
    swatch->setFixedSize(24, 24);
    swatch->setVisible(key == KeyColour);
    m_popSwatch = swatch;
    nowRow->addWidget(swatch);
    QLabel *nowText = new QLabel(editor);
    nowText->setObjectName(QStringLiteral("stPopNow"));
    m_popNow = nowText;
    nowRow->addWidget(nowText, 1);
    v->addLayout(nowRow);

    QHBoxLayout *nudges = new QHBoxLayout();
    auto nudgeButton = [this, editor, nudges](const QString &text, const QString &how, const QString &tip) {
        QPushButton *b = new QPushButton(text, editor);
        b->setObjectName(QStringLiteral("stNudge_") + how);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, [this, how]() {
            nudgePopover(how, QApplication::keyboardModifiers() & Qt::ShiftModifier);
        });
        nudges->addWidget(b);
    };
    if (key == KeyColour)
    {
        nudgeButton(tr("Cooler"), QStringLiteral("cooler"),
                    tr("Toward blue: %1 K along the colour-temperature line").arg(ValueNudge::kKelvinStep));
        nudgeButton(tr("Warmer"), QStringLiteral("warmer"),
                    tr("Toward amber: %1 K along the colour-temperature line").arg(ValueNudge::kKelvinStep));
        nudges->addSpacing(16);
        nudgeButton(tr("Paler"), QStringLiteral("paler"), tr("Less saturated: %1%").arg(ValueNudge::kSaturationStep));
        nudgeButton(tr("Deeper"), QStringLiteral("deeper"), tr("More saturated: %1%").arg(ValueNudge::kSaturationStep));
    }
    else
    {
        nudgeButton(tr("−%1%").arg(ValueNudge::kLevelStep), QStringLiteral("down"),
                    tr("Down %1% (Shift: %2%)").arg(ValueNudge::kLevelStep).arg(ValueNudge::kFineLevelStep));
        nudgeButton(tr("+%1%").arg(ValueNudge::kLevelStep), QStringLiteral("up"),
                    tr("Up %1% (Shift: %2%)").arg(ValueNudge::kLevelStep).arg(ValueNudge::kFineLevelStep));
    }
    QPushButton *reset = new QPushButton(tr("↶ Reset"), editor);
    reset->setObjectName(QStringLiteral("stNudge_reset"));
    reset->setToolTip(tr("Back to the value it had when this opened"));
    connect(reset, &QPushButton::clicked, this, [this]() { nudgePopover(QStringLiteral("reset")); });
    nudges->addStretch(1);
    nudges->addWidget(reset);
    v->addLayout(nudges);

    QHBoxLayout *scope = new QHBoxLayout();
    scope->addWidget(new QLabel(tr("Apply to:"), editor));
    m_popScopes.clear();
    for (int sc : { int(ScopeThisCue), int(ScopeFromHere), int(ScopeEverywhere) })
    {
        QRadioButton *r = new QRadioButton(popoverScopeText(sc), editor);
        r->setObjectName(QStringLiteral("stPopScope%1").arg(sc));
        r->setChecked(sc == m_popScope);
        r->setVisible(sc != ScopeEverywhere || popoverOffersEverywhere());
        // This cue and From here on are one where nothing tracks on.
        if (sc == ScopeFromHere && m_popTracksTo.isEmpty())
            r->setVisible(false);
        connect(r, &QRadioButton::toggled, this, [this, sc](bool on) {
            if (on)
                setPopoverScope(sc);
        });
        scope->addWidget(r);
        m_popScopes << r;
    }
    scope->addStretch(1);
    v->addLayout(scope);

    const QString where = rl->name.isEmpty() ? m_st->targetLabel(rl->target) : rl->name;
    QString title = tr("%1 · %2 in %3").arg(where, keyLabel(key), m_st->cueLabel(*list, at));
    if (m_doc->isLocked())
        title = OnView::blindOn(m_doc) ? tr("Blind: reaches the stage on GO · %1").arg(title)
                                       : tr("Shows on its next GO · %1").arg(title);
    refreshPopover();
    openDockedPicker(title, editor, nullptr, [this]() { applyPopover(); });
    return true;
}

QString ShowTreeView::popoverScopeText(int scope) const
{
    switch (scope)
    {
    case ScopeThisCue:
        return tr("This cue");
    case ScopeFromHere:
        return m_popTracksTo.isEmpty() ? tr("From here on") : tr("From here on (tracks to %1)").arg(m_popTracksTo);
    case ScopeEverywhere:
    {
        const QLCPalette *p = m_doc->palette(m_popShared);
        if (p == nullptr)
            return tr("Everywhere");
        // Operate: every other edit waits for a GO; this one doesn't where
        // what plays now has the palette. Said on the choice itself.
        bool playing = false;
        if (m_doc->isLocked())
            for (const Function *f : m_doc->functions())
                if (const Scene *sc = qobject_cast<const Scene *>(f))
                    playing = playing || (sc->isRunning() && sc->palettes().contains(m_popShared));
        return playing ? tr("Everywhere “%1” (%2): changes the stage now").arg(p->name(), m_popSharedUse)
                       : tr("Everywhere “%1” (%2)").arg(p->name(), m_popSharedUse);
    }
    }
    return QString();
}

void ShowTreeView::setPopoverScope(int scope)
{
    if (scope == ScopeEverywhere && !popoverOffersEverywhere())
        return;
    if (scope == ScopeFromHere && m_popTracksTo.isEmpty())
        scope = ScopeThisCue;
    m_popScope = scope;
    for (int i = 0; i < m_popScopes.count(); ++i)
        if (!m_popScopes.at(i).isNull() && m_popScopes.at(i)->isChecked() != (i == scope))
            m_popScopes.at(i)->setChecked(i == scope);
    refreshPopover();
}

void ShowTreeView::nudgePopover(const QString &how, bool fine)
{
    if (how == QLatin1String("reset"))
    {
        m_popColour = m_popWas;
        m_popLevel = m_popLevelWas;
    }
    else if (m_popKey == KeyColour && m_popColour.isValid())
    {
        if (how == QLatin1String("warmer"))
            m_popColour = ValueNudge::warmer(m_popColour);
        else if (how == QLatin1String("cooler"))
            m_popColour = ValueNudge::cooler(m_popColour);
        else if (how == QLatin1String("paler"))
            m_popColour = ValueNudge::paler(m_popColour);
        else if (how == QLatin1String("deeper"))
            m_popColour = ValueNudge::deeper(m_popColour);
    }
    else if (m_popKey == KeyDimmer && m_popLevel >= 0)
    {
        const int step = fine ? ValueNudge::kFineLevelStep : ValueNudge::kLevelStep;
        if (how == QLatin1String("up"))
            m_popLevel = ValueNudge::level(m_popLevel, step);
        else if (how == QLatin1String("down"))
            m_popLevel = ValueNudge::level(m_popLevel, -step);
    }
    refreshPopover();
}

void ShowTreeView::refreshPopover()
{
    if (m_popNow.isNull())
        return;
    QString text;
    const QLCPalette *shared = m_doc->palette(m_popShared);
    if (m_popKey == KeyColour)
    {
        text = m_popColour == m_popWas ? tr("Now: %1").arg(m_popWas.name())
                                       : tr("Now: %1 → %2").arg(m_popWas.name(), m_popColour.name());
        if (!m_popSwatch.isNull())
            m_popSwatch->setStyleSheet(QStringLiteral("QWidget#stPopSwatch { background: %1; "   // colour-ok: the value itself
                                                      "border: 1px solid palette(mid); }").arg(m_popColour.name()));
    }
    else
        text = m_popLevel == m_popLevelWas ? tr("Now: %1%").arg(m_popLevelWas)
                                           : tr("Now: %1% → %2%").arg(m_popLevelWas).arg(m_popLevel);
    if (shared != nullptr)
        text += QStringLiteral("  ") + tr("(shared “%1” · %2)").arg(shared->name(), m_popSharedUse);
    m_popNow->setText(text);
}

void ShowTreeView::applyPopover()
{
    const bool changed = m_popKey == KeyColour ? m_popColour != m_popWas : m_popLevel != m_popLevelWas;
    if (!changed || m_popCue == invalidId())
        return;
    const CueList *list = m_st->listOfCue(m_popCue);
    if (list == nullptr)
        return;
    const QString what = keyLabel(m_popKey);

    if (m_popScope == ScopeEverywhere)
    {
        QLCPalette *p = m_doc->palette(m_popShared);
        if (p == nullptr || m_doc->paletteOps() == nullptr)
            return;
        const QColor colour = m_popColour;
        const int level = m_popLevel;
        const QString key = m_popKey;
        m_doc->paletteOps()->valueStep(tr("Change %1 everywhere").arg(p->name()), p->id(), [p, colour, level, key]() {
            if (key == KeyColour)
                p->setValue(QLCPalette::colorToString(colour, QColor(Qt::black)));
            else
                p->setValue(qBound(0, qRound(level * 255.0 / 100.0), 255));
        });
        return;
    }

    // What the next cue carries now: put back after this one (This cue).
    const int at = list->indexOf(m_popCue);
    quint32 restoreCue = invalidId();
    Look restore;
    if (m_popScope == ScopeThisCue && list->mode == ListMode::Tracking && !list->looks && !m_popTracksTo.isEmpty())
    {
        const QList<ResolvedCue> resolved = m_st->resolved(*list);
        const int next = playedAfter(*list, at);
        if (at >= 0 && at < resolved.count() && next > at && next < resolved.count())
            if (const ResolvedLayer *rl = resolved.at(at).layer(m_popTarget))
            {
                restore = rl->values.value(m_popKey).look;
                restoreCue = list->cues.at(next).id;
            }
    }

    m_st->beginBatch(m_popScope == ScopeThisCue ? tr("%1 in this cue only").arg(what)
                                                : tr("%1 from here on").arg(what));
    bool ok = false;
    if (m_popLayer != invalidId())
        ok = m_popKey == KeyColour ? setOneOffColour(m_popCue, m_popLayer, m_popColour)
                                   : setOneOffDimmer(m_popCue, m_popLayer, m_popLevel);
    else
    {
        // A carried-in layer: set in this cue, on its target.
        const quint32 pid = m_popKey == KeyColour
            ? valuePalette(m_popCue, invalidId(), m_popTarget, QLCPalette::Color,
                           { QLCPalette::colorToString(m_popColour, QColor(Qt::black)) },
                           tr("%1-ish").arg(m_popColour.name()))
            : valuePalette(m_popCue, invalidId(), m_popTarget, QLCPalette::Dimmer,
                           { qBound(0, qRound(m_popLevel * 255.0 / 100.0), 255) }, tr("%1%").arg(m_popLevel));
        ok = pid != QLCPalette::invalidId() && applyLook(m_popCue, invalidId(), m_popTarget, m_st->lookForPalette(pid));
    }
    if (ok && restoreCue != invalidId() && !restore.palettes.isEmpty())
        ok = m_st->setTargetLook(restoreCue, m_popTarget, restore) && ok;
    m_st->endBatch(ok);
}

/* S (docs/design/STUDENT_STAGE.md): the Rig Overview's picture under the
   cue page at Student level -- every pick shows there at once, with no
   window to find. Made the first time the level asks for it. */
void ShowTreeView::syncStagePane()
{
    const bool want = StagePane::wantedAtThisLevel();
    if (want && m_stagePane == nullptr && m_pageSplit != nullptr)
    {
        m_stagePane = new StagePane(m_doc, m_pageSplit);
        m_pageSplit->insertWidget(m_pageSplit->indexOf(m_pages) + 1, m_stagePane);
        m_pageSplit->setStretchFactor(m_pageSplit->indexOf(m_stagePane), 2);
        connect(m_stagePane, &StagePane::popOutRequested, this, []() {
            if (Monitor *mon = Monitor::instance())
                mon->showStageOverview();
        });
        QList<int> sizes = m_pageSplit->sizes();
        const int at = m_pageSplit->indexOf(m_stagePane);
        const int pages = m_pageSplit->indexOf(m_pages);
        if (at >= 0 && pages >= 0 && sizes.value(pages) > 0)
        {
            // Cue page 60%, stage 40%.
            const int both = sizes[pages];
            sizes[pages] = both * 3 / 5;
            sizes[at] = both - sizes[pages];
            m_pageSplit->setSizes(sizes);
        }
    }
    if (m_stagePane != nullptr)
        m_stagePane->setVisible(want);
}
