/*
  Q Light Controller
  chasereditor.cpp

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

#include <QTreeWidgetItem>
#include <QRadioButton>
#include <QPixmap>
#include <QPainter>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHeaderView>
#include <QMimeData>
#include <QTreeWidget>
#include <QPushButton>
#include <QMessageBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QMenu>
#include <QApplication>
#include <QPointer>
#include <QTimer>
#include <QSettings>
#include <QDebug>
#include <QUrl>
#include <algorithm>
#include <QAction>

#include "functioneditorguard.h"
#include "functionstreewidget.h"
#include "programmingmanager.h"
#include "workbench.h"
#include "functionselection.h"
#include "speeddialwidget.h"
#include "speedmasterspanel.h"
#include <QComboBox>
#include "speedmasters.h"
#include "chasereditor.h"
#include "noteedit.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "chaserstep.h"
#include "sequence.h"
#include "apputil.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"
#include "qlceventpos.h"
#include "showtreecontroller.h"
#include "contextmenus.h"

#define SETTINGS_GEOMETRY "chasereditor/geometry"
#define PROP_STEP Qt::UserRole

#define COL_NUM      0
#define COL_NAME     1
#define COL_FADEIN   2
#define COL_HOLD     3
#define COL_FADEOUT  4
#define COL_DURATION 5
#define COL_NOTES    6
#define COL_SPEED    7
#define COL_CUE      8
#define COL_SUBCUES  9

#define PROP_SUBCUE_CHASE (Qt::UserRole + 1)    // COL_SUBCUES: the step is a chase
#define PROP_OWN_CUE      Qt::UserRole          // a sub-cue row's COL_CUE: its own number

namespace
{
/* The Sub-cues column: Own timing / Sub GO, for a step that is a chase --
   no editor on any other step. */
class SubCuesDelegate final : public QStyledItemDelegate
{
public:
    SubCuesDelegate(const QStringList &strings, QObject *parent)
        : QStyledItemDelegate(parent), m_strings(strings) {}

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &index) const override
    {
        if (index.data(PROP_SUBCUE_CHASE).toBool() == false)
            return nullptr;
        QComboBox *combo = new QComboBox(parent);
        combo->addItems(m_strings);
        return combo;
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        static_cast<QComboBox *>(editor)->setCurrentIndex(index.data(Qt::UserRole).toInt());
    }
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override
    {
        QComboBox *combo = static_cast<QComboBox *>(editor);
        model->setData(index, combo->currentIndex(), Qt::UserRole);
        model->setData(index, combo->currentText(), Qt::DisplayRole);
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &) const override
    {
        editor->setGeometry(option.rect);
    }

private:
    const QStringList m_strings;
};
}

ChaserEditor::ChaserEditor(QWidget* parent, Chaser* chaser, Doc* doc, bool liveMode)
    : QWidget(parent)
    , m_doc(doc)
    , m_chaser(chaser)
    , m_speedDials(NULL)
    , m_liveMode(liveMode)
{
    Q_ASSERT(chaser != NULL);
    Q_ASSERT(doc != NULL);

    setupUi(this);

    // Cut off once its chaser leaves the Doc (functioneditorguard.h).
    FunctionEditorGuard::watch(this, m_doc, chaser->id());

    /* Disable editing of steps number */
    m_tree->setItemDelegateForColumn(COL_NUM, new NoEditDelegate(this));
    /* A note opens up while it's typed in; elided, all of it in the tooltip */
    m_tree->setItemDelegateForColumn(COL_NOTES, new NoteDelegate(this));

    /* Speed masters (docs/design/SPEED_SPREAD_DESIGN.md, S2): the chase's, for every
       step, and a step's own where it differs. */
    m_tree->setColumnCount(COL_SPEED + 1);
    m_tree->headerItem()->setText(COL_SPEED, tr("Speed"));
    m_tree->setItemDelegateForColumn(COL_SPEED, new ComboBoxDelegate(
        SpeedMastersPanel::choiceNames(m_doc, tr("As the chase")), this));
    QComboBox *chaseSpeed = new QComboBox(this);
    chaseSpeed->setObjectName(QStringLiteral("chaserSpeedMaster"));
    SpeedMastersPanel::fillCombo(chaseSpeed, m_doc, tr("As played"), m_chaser->speedMaster());
    chaseSpeed->setToolTip(tr("What the effects in this chase's steps keep time with. "
                              "A step can say otherwise in its Speed column."));
    connect(chaseSpeed, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, chaseSpeed](int) {
        m_chaser->setSpeedMaster(chaseSpeed->currentData().toInt());
        m_doc->setModified();
    });
    horizontalLayout->addWidget(new QLabel(tr("Speed:"), this));
    horizontalLayout->addWidget(chaseSpeed);

    /* When a GO lands (docs/design/PLAYBACK_TIMING_DESIGN.md, P1): at once, or on the
       next beat or bar of the chase's clock -- its speed master, else the
       main beat. */
    QComboBox *goLands = new QComboBox(this);
    goLands->setObjectName(QStringLiteral("chaserGoQuantize"));
    goLands->addItem(tr("GO at once"), int(Chaser::GoNow));
    goLands->addItem(tr("GO on the beat"), int(Chaser::GoOnBeat));
    goLands->addItem(tr("GO on the bar"), int(Chaser::GoOnBar));
    goLands->setCurrentIndex(goLands->findData(int(m_chaser->goQuantize())));
    goLands->setToolTip(tr("When a GO (next, back, a jump to a step) takes effect: at once, or "
                           "held to the next beat or bar of the chase's speed master (or the main "
                           "beat). Two GOs in one beat are one step."));
    connect(goLands, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, goLands](int) {
        m_chaser->setGoQuantize(Chaser::GoQuantize(goLands->currentData().toInt()));
        m_doc->setModified();
    });
    horizontalLayout->addWidget(goLands);

    /* Show control (docs/design/SHOW_CONTROL_DESIGN.md): each step's cue number, this
       chase's cue-list number, and whether it's the show's main cue list --
       what QLab's MSC or OSC GO finds. */
    m_tree->setColumnCount(COL_CUE + 1);
    m_tree->headerItem()->setText(COL_CUE, tr("Cue"));
    m_tree->headerItem()->setToolTip(COL_CUE, tr("The cue number a show controller (QLab: MSC or OSC) "
                                                 "fires this step by. Grey: none set, so it's the "
                                                 "step's position."));
    m_tree->header()->moveSection(m_tree->header()->visualIndex(COL_CUE), 1);

    /* Sub-cues (docs/design/SUBCUES_DESIGN.md): a chase step lists its chase's steps
       under it (4.1, 4.2...), read-only, and says how they advance. */
    m_tree->setColumnCount(COL_SUBCUES + 1);
    m_tree->headerItem()->setText(COL_SUBCUES, tr("Sub-cues"));
    m_tree->headerItem()->setToolTip(COL_SUBCUES, tr("For a step that is a chase: its steps are "
                                                     "its sub-cues. Own timing: they run on by "
                                                     "themselves. Sub GO: each waits for a Sub GO "
                                                     "while GO goes on to the next cue."));
    m_tree->setItemDelegateForColumn(COL_SUBCUES, new SubCuesDelegate(
        { tr("Own timing"), tr("Sub GO") }, this));
    m_tree->setRootIsDecorated(true);
    m_tree->setItemsExpandable(true);
    if (m_chaser->type() == Function::SequenceType)
        m_tree->header()->setSectionHidden(COL_SUBCUES, true);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item, int) {
        if (item != NULL && item->parent() != NULL)
            editSubCueChase(m_tree->indexOfTopLevelItem(item->parent()));
    });

    m_tree->setProperty("helpTopic", QStringLiteral("show-control.md#cues-and-cue-lists"));
    m_tree->headerItem()->setToolTip(COL_NUM, tr("Untick a step to skip it: GO, Next, Back and "
                                                 "the steps that run on by themselves pass over "
                                                 "it. Picked by itself, it still plays."));

    /* Right-click: skip the selected steps, or use them again; edit the
       chase a step (or a sub-cue row) is. */
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        // Not on the stack: opening a function replaces this editor, its child.
        QMenu *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        fillStepMenu(menu, m_tree->itemAt(pos));
        if (menu->isEmpty())
            delete menu;
        else
            menu->popup(m_tree->viewport()->mapToGlobal(pos));
    });
    QLineEdit *cueList = new QLineEdit(m_chaser->cueListNumber(), this);
    cueList->setObjectName(QStringLiteral("chaserCueList"));
    cueList->setPlaceholderText(tr("none"));
    cueList->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("0000.00")) + 16);
    cueList->setToolTip(tr("The cue-list number a show controller picks this chase by "
                           "(MSC's cue list, OSC's /list/<n>). Empty: only as the main cue list."));
    connect(cueList, &QLineEdit::editingFinished, this, [this, cueList]() {
        if (cueList->text().trimmed() == m_chaser->cueListNumber())
            return;
        m_chaser->setCueListNumber(cueList->text());
        m_doc->setModified();
    });
    QCheckBox *mainList = new QCheckBox(tr("Main cue list"), this);
    mainList->setObjectName(QStringLiteral("chaserMainCueList"));
    mainList->setChecked(m_doc->showControl()->mainCueList() == m_chaser->id());
    mainList->setToolTip(tr("A show controller's GO with no cue list comes here. One chase in "
                            "the show is the main cue list."));
    connect(mainList, &QCheckBox::toggled, this, [this](bool on) {
        ShowControl *sc = m_doc->showControl();
        if (on)
            sc->setMainCueList(m_chaser->id());
        else if (sc->mainCueList() == m_chaser->id())
            sc->setMainCueList(Function::invalidId());
    });
    QPushButton *renumber = new QPushButton(tr("Renumber Cues"), this);
    renumber->setObjectName(QStringLiteral("chaserRenumberCues"));
    renumber->setToolTip(tr("Number every step's cue 1, 2, 3... in the order they are now."));
    connect(renumber, &QPushButton::clicked, this, [this]() {
        m_chaser->renumberCues();
        updateTree();
        m_doc->setModified();
    });
    for (QWidget *w : { static_cast<QWidget *>(cueList), static_cast<QWidget *>(mainList),
                        static_cast<QWidget *>(renumber) })
        w->setProperty("helpTopic", QStringLiteral("show-control.md#cues-and-cue-lists"));
    horizontalLayout->addWidget(new QLabel(tr("Cue list:"), this));
    horizontalLayout->addWidget(cueList);
    horizontalLayout->addWidget(mainList);
    horizontalLayout->addWidget(renumber);
    if (m_chaser->type() == Function::SequenceType)
        m_tree->header()->setSectionHidden(COL_NAME, true);

    /* Accept function-id drops from the Function Manager. The tree's
       built-in drop handling can't ingest our custom MIME format, so
       we filter the viewport's drag/drop events ourselves. */
    m_tree->setAcceptDrops(true);
    m_tree->setDragDropMode(QAbstractItemView::DragDrop);
    m_tree->viewport()->installEventFilter(this);

    m_cutAction = new QAction(QIcon(":/editcut.png"), tr("Cut"), this);
    m_cutButton->setDefaultAction(m_cutAction);
    m_cutAction->setShortcut(QKeySequence(QKeySequence::Cut));
    connect(m_cutAction, SIGNAL(triggered(bool)), this, SLOT(slotCutClicked()));

    m_copyAction = new QAction(QIcon(":/editcopy.png"), tr("Copy"), this);
    m_copyButton->setDefaultAction(m_copyAction);
    m_copyAction->setShortcut(QKeySequence(QKeySequence::Copy));
    connect(m_copyAction, SIGNAL(triggered(bool)), this, SLOT(slotCopyClicked()));

    m_pasteAction = new QAction(QIcon(":/editpaste.png"), tr("Paste"), this);
    m_pasteButton->setDefaultAction(m_pasteAction);
    m_pasteAction->setShortcut(QKeySequence(QKeySequence::Paste));
    connect(m_pasteAction, SIGNAL(triggered(bool)), this, SLOT(slotPasteClicked()));

    /* Name edit */
    m_nameEdit->setText(m_chaser->name());

    /* Fade In Mode */
    switch (m_chaser->fadeInMode())
    {
    default:
    case Chaser::Default:
        m_fadeInDefaultRadio->setChecked(true);
        break;
    case Chaser::Common:
        m_fadeInCommonRadio->setChecked(true);
        break;
    case Chaser::PerStep:
        m_fadeInPerStepRadio->setChecked(true);
        break;
    }

    /* Fade Out Mode */
    switch (m_chaser->fadeOutMode())
    {
    default:
    case Chaser::Default:
        m_fadeOutDefaultRadio->setChecked(true);
        break;
    case Chaser::Common:
        m_fadeOutCommonRadio->setChecked(true);
        break;
    case Chaser::PerStep:
        m_fadeOutPerStepRadio->setChecked(true);
        break;
    }

    /* Duration Mode */
    switch (m_chaser->durationMode())
    {
    default:
    case Chaser::Default:
    case Chaser::Common:
        m_durationCommonRadio->setChecked(true);
        break;
    case Chaser::PerStep:
        m_durationPerStepRadio->setChecked(true);
        break;
    }

    /* Running order */
    switch (m_chaser->runOrder())
    {
    default:
    case Chaser::Loop:
        m_loop->setChecked(true);
        break;
    case Chaser::PingPong:
        m_pingPong->setChecked(true);
        break;
    case Chaser::SingleShot:
        m_singleShot->setChecked(true);
        break;
    case Chaser::Random:
        m_random->setChecked(true);
        break;
    }

    /* Running direction */
    switch (m_chaser->direction())
    {
    default:
    case Chaser::Forward:
        m_forward->setChecked(true);
        break;
    case Chaser::Backward:
        m_backward->setChecked(true);
        break;
    }

    connect(m_nameEdit, SIGNAL(textEdited(const QString&)),
            this, SLOT(slotNameEdited(const QString&)));
    connect(m_add, SIGNAL(clicked()),
            this, SLOT(slotAddClicked()));
    connect(m_remove, SIGNAL(clicked()),
            this, SLOT(slotRemoveClicked()));
    connect(m_raise, SIGNAL(clicked()),
            this, SLOT(slotRaiseClicked()));
    connect(m_lower, SIGNAL(clicked()),
            this, SLOT(slotLowerClicked()));
    connect(m_shuffle, SIGNAL(clicked()),
            this, SLOT(slotShuffleClicked()));
    connect(m_speeddial, SIGNAL(toggled(bool)),
            this, SLOT(slotSpeedDialToggle(bool)));
    connect(m_fadeInCommonRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeInToggled()));
    connect(m_fadeInPerStepRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeInToggled()));
    connect(m_fadeInDefaultRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeInToggled()));

    connect(m_fadeOutCommonRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeOutToggled()));
    connect(m_fadeOutPerStepRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeOutToggled()));
    connect(m_fadeOutDefaultRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotFadeOutToggled()));

    connect(m_durationCommonRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotDurationToggled()));
    connect(m_durationPerStepRadio, SIGNAL(toggled(bool)),
            this, SLOT(slotDurationToggled()));

    connect(m_loop, SIGNAL(clicked()),
            this, SLOT(slotLoopClicked()));
    connect(m_singleShot, SIGNAL(clicked()),
            this, SLOT(slotSingleShotClicked()));
    connect(m_pingPong, SIGNAL(clicked()),
            this, SLOT(slotPingPongClicked()));
    connect(m_random, SIGNAL(clicked()),
            this, SLOT(slotRandomClicked()));
    connect(m_random, SIGNAL(clicked()),
            this, SLOT(slotRestartTest()));

    connect(m_forward, SIGNAL(clicked()),
            this, SLOT(slotForwardClicked()));
    connect(m_backward, SIGNAL(clicked()),
            this, SLOT(slotBackwardClicked()));
    connect(m_forward, SIGNAL(clicked()),
            this, SLOT(slotRestartTest()));
    connect(m_backward, SIGNAL(clicked()),
            this, SLOT(slotRestartTest()));

    connect(m_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotItemSelectionChanged()));
    connect(m_tree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
            this, SLOT(slotItemChanged(QTreeWidgetItem*,int)));

    //connect(m_testButton, SIGNAL(toggled(bool)), this, SLOT(slotTestToggled(bool)));
    connect(m_testPlayButton, SIGNAL(clicked()), this, SLOT(slotTestPlay()));
    connect(m_testStopButton, SIGNAL(clicked()), this, SLOT(slotTestStop()));
    // RC8: GO takes the stage from a Test play -- not when what is tested
    // is a Show Tree list itself (its start is the run).
    connect(m_doc->showTree(), &ShowTreeController::stageTakenForRun, this, [this](QStringList *held) {
        if (m_chaser.isNull() || !m_testNextButton->isEnabled() || !m_chaser->isRunning()
            || m_doc->showTree()->productionOfChaser(m_chaser->id()) != ShowTree::invalidId())
            return;
        slotTestStop();
        if (held != nullptr)
            held->append(tr("the chaser test"));
    });
    connect(m_testPreviousButton, SIGNAL(clicked()), this, SLOT(slotTestPreviousClicked()));
    connect(m_testNextButton, SIGNAL(clicked()), this, SLOT(slotTestNextClicked()));
    connect(m_doc, SIGNAL(modeChanged(Doc::Mode)), this, SLOT(slotModeChanged(Doc::Mode)));
    connect(m_chaser, SIGNAL(currentStepChanged(int)), this, SLOT(slotStepChanged(int)));

    updateTree(true);
    updateClipboardButtons();
    updateSpeedDials();

    slotModeChanged(m_doc->mode());

    m_testPreviousButton->setEnabled(false);
    m_testNextButton->setEnabled(false);
}

ChaserEditor::~ChaserEditor()
{
    if (m_speedDials != NULL)
        m_speedDials->deleteLater();
    m_speedDials = NULL;

    // The Chaser may be gone already (the guard nulled it)
    if (m_liveMode == false && !m_chaser.isNull())
        m_chaser->stopAndWait();
}

void ChaserEditor::showOrderAndDirection(bool show)
{
    groupBox->setVisible(show);
    groupBox_2->setVisible(show);
}

void ChaserEditor::stopTest()
{
    if (!m_chaser.isNull())
        m_chaser->stopAndWait();
}

void ChaserEditor::selectStepAtTime(quint32 time)
{
    quint32 stepTime = 0;
    for (int i = 0; i < m_chaser->stepsCount(); i++)
    {
        quint32 timeIncr = 0;
        if (m_chaser->durationMode() == Chaser::Common)
            timeIncr = m_chaser->duration();
        else // Chaser::PerStep
        {
            timeIncr += m_chaser->stepAt(i)->duration;
        }
        if (time < stepTime + timeIncr)
        {
            QTreeWidgetItem *item = m_tree->topLevelItem(i);
            m_tree->setCurrentItem(item);
            m_tree->scrollToItem(item, QAbstractItemView::PositionAtCenter);
            return;
        }
        stepTime += timeIncr;
    }
}

void ChaserEditor::slotFunctionManagerActive(bool active)
{
    if (active == true)
    {
        updateSpeedDials();
    }
    else
    {
        if (m_speedDials != NULL)
            m_speedDials->deleteLater();
        m_speedDials = NULL;
    }
}

void ChaserEditor::slotNameEdited(const QString& text)
{
    m_chaser->setName(text);
}

void ChaserEditor::slotUpdateCurrentStep(SceneValue sv, bool enabled)
{
    qDebug() << "Value changed: " << sv.fxi << sv.channel << sv.value << enabled;
    QList <QTreeWidgetItem*> selected(m_tree->selectedItems());

    if (selected.size() == 0)
        return;

    QTreeWidgetItem* item(selected.first());
    int idx = m_tree->indexOfTopLevelItem(item);

    if (enabled == true)
    {
        bool created = false;
        int svIndex = m_chaser->stepAt(idx)->setValue(sv, -1, &created);

        if (created == true)
        {
            // this means the provided Scene value is new - for EVERY step.
            // All the non-selected steps should include the new value, but set to 0
            sv.value = 0;

            for (int i = 0; i < m_chaser->stepsCount(); i++)
            {
                // skip the original selected step, otherwise
                // the original Scene value would be overwritten
                if (i == idx)
                    continue;

                m_chaser->stepAt(i)->setValue(sv, svIndex);
                qDebug() << "[slotUpdateCurrentStep] Value added to step: " << i << "@pos" << svIndex;
            }
        }
    }
    else
    {
        int svIndex = m_chaser->stepAt(idx)->unSetValue(sv);

        if (svIndex == -1)
            return;

        for (int i = 0; i < m_chaser->stepsCount(); i++)
        {
            // do not unset again on the currently edited step
            if (i == idx)
                continue;

            m_chaser->stepAt(i)->unSetValue(sv, svIndex);
            qDebug() << "[slotUpdateCurrentStep] Value removed from step: " << i << "@pos" << svIndex;
        }
    }
}

/****************************************************************************
 * List manipulation
 ****************************************************************************/

void ChaserEditor::slotAddClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    bool stepAdded = false;

    int insertionPoint = m_tree->topLevelItemCount();
    QTreeWidgetItem* item = m_tree->currentItem();
    if (item != NULL)
        insertionPoint = topLevelIndex(item) + 1;

    if (m_chaser->type() == Function::SequenceType)
    {
        Sequence *sequence = qobject_cast<Sequence*>(m_chaser);
        ChaserStep step(sequence->boundSceneID());
        item = new QTreeWidgetItem;
        updateItem(item, step);
        // if this is the first step we add, then copy all DMX channels non-zero values
        Scene *currScene = qobject_cast<Scene*> (m_doc->function(sequence->boundSceneID()));
        QListIterator <SceneValue> it(currScene->values());
        qDebug() << "First step added !!";
        while (it.hasNext() == true)
        {
            SceneValue chan(it.next());
            step.values.append(chan);
            //qDebug() << "Value added: " << chan.value;
        }
        qDebug() << "Values added: " << step.values.count();

        m_tree->insertTopLevelItem(insertionPoint, item);
        m_chaser->addStep(step, insertionPoint);
        stepAdded = true;
    }
    else
    {
        FunctionSelection fs(this, m_doc);
        {
            QList<quint32> disabledList;
            disabledList << m_chaser->id();
            foreach (Function* function, m_doc->functions())
            {
                if (function->contains(m_chaser->id()))
                    disabledList << function->id();
            }
            fs.setDisabledFunctions(disabledList);
        }

        if (fs.exec() == QDialog::Accepted)
        {
            /* Append selected functions */
            QListIterator <quint32> it(fs.selection());
            while (it.hasNext() == true)
            {
                ChaserStep step(it.next());
                item = new QTreeWidgetItem;
                updateItem(item, step);
                m_tree->insertTopLevelItem(insertionPoint, item);
                qDebug() << "Insertion point: " << insertionPoint;
                m_chaser->addStep(step, insertionPoint++);
            }
            stepAdded = true;
        }
    }
    if (stepAdded == true)
    {
        // at last, select the newly created step, so in case of a Sequence,
        // the Scene Editor will show the current values, and users will
        // stop bugging us in the forums
        m_tree->setCurrentItem(item);
        updateStepNumbers();
        updateClipboardButtons();
        //printSteps();
    }
}

void ChaserEditor::slotRemoveClicked()
{
    return slotCutClicked();
}

void ChaserEditor::slotRaiseClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    QList <QTreeWidgetItem*> items(m_tree->selectedItems());
    QListIterator <QTreeWidgetItem*> it(items);

    // Check, whether even one of the items would "bleed" over the edge and
    // cancel the operation if that is the case.
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        int index = m_tree->indexOfTopLevelItem(item);
        if (index == 0)
            return;
    }

    // Move the items
    it.toFront();
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        int index = m_tree->indexOfTopLevelItem(item);
        m_tree->takeTopLevelItem(index);
        m_tree->insertTopLevelItem(index - 1, item);
        m_chaser->moveStep(index, index - 1);
    }

    updateStepNumbers();

    // Select the moved items
    it.toFront();
    while (it.hasNext() == true)
        it.next()->setSelected(true);

    updateClipboardButtons();
    //printSteps();
}

void ChaserEditor::slotLowerClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    QList <QTreeWidgetItem*> items(m_tree->selectedItems());
    QListIterator <QTreeWidgetItem*> it(items);

    // Check, whether even one of the items would "bleed" over the edge and
    // cancel the operation if that is the case.
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        int index = m_tree->indexOfTopLevelItem(item);
        if (index == m_tree->topLevelItemCount() - 1)
            return;
    }

    // Move the items
    it.toBack();
    while (it.hasPrevious() == true)
    {
        QTreeWidgetItem* item(it.previous());
        int index = m_tree->indexOfTopLevelItem(item);
        m_tree->takeTopLevelItem(index);
        m_tree->insertTopLevelItem(index + 1, item);
        m_chaser->moveStep(index, index + 1);
    }

    updateStepNumbers();

    // Select the items
    it.toFront();
    while (it.hasNext() == true)
        it.next()->setSelected(true);

    updateClipboardButtons();
    //printSteps();
}

void ChaserEditor::slotShuffleClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    int i;
    int selectedCount = m_tree->selectedItems().count();

    if (selectedCount == 1)
    {
        // it doesn't make sense shuffling one step
        return;
    }
    else if (selectedCount == 0)
    {
        m_tree->selectAll();
        selectedCount = m_tree->selectedItems().count();
    }

    QList <QTreeWidgetItem*> selectedItems(m_tree->selectedItems());
    std::vector<int> indicesToShuffle(selectedCount);

    // save the selected scenes and their indices into a sorted array
    QListIterator <QTreeWidgetItem*> it(selectedItems);
    for (i = 0; i < selectedCount; i++)
    {
        QTreeWidgetItem* item = it.next();
        indicesToShuffle[i] = m_tree->indexOfTopLevelItem(item);
    }
    std::sort(indicesToShuffle.begin(), indicesToShuffle.end());

    // shuffle the selected scenes using the Fisher-Yates algorithm
    // see https://bost.ocks.org/mike/shuffle/ for information on the algorithm
    int unshuffledCount = selectedCount;
    while (unshuffledCount > 0)
    {
        // pick a random unshuffled selected and swap it with the last unshuffled one -> now it is a shuffled step
        int toShuffle = rand() % unshuffledCount;
        unshuffledCount--;
        int indexToShuffle = indicesToShuffle[toShuffle];
        int lastUnshuffledIndex = indicesToShuffle[unshuffledCount];

        if (indexToShuffle != lastUnshuffledIndex)
        {
            QTreeWidgetItem* lastUnshuffledItem = m_tree->takeTopLevelItem(lastUnshuffledIndex);
            QTreeWidgetItem* itemToShuffle = m_tree->takeTopLevelItem(indexToShuffle);
            m_tree->insertTopLevelItem(indexToShuffle, lastUnshuffledItem);
            m_tree->insertTopLevelItem(lastUnshuffledIndex, itemToShuffle);
            m_chaser->moveStep(indexToShuffle, lastUnshuffledIndex);
            m_chaser->moveStep(lastUnshuffledIndex - 1, indexToShuffle);
        }
    }

    updateStepNumbers();
    updateClipboardButtons();

    // the selection is destroyed / weird after reordering scenes, so we restore it manually
    m_tree->clearSelection();
    for (i = 0; i < selectedCount; i++)
        m_tree->topLevelItem(indicesToShuffle[i])->setSelected(true);
}

void ChaserEditor::slotSpeedDialToggle(bool state)
{
    if (state == true)
        updateSpeedDials();
    else
    {
        if (m_speedDials != NULL)
            m_speedDials->deleteLater();
        m_speedDials = NULL;
    }
}

void ChaserEditor::slotItemSelectionChanged()
{
    if (m_chaser->isRunning())
        return;

    if (m_tree->selectedItems().count() > 0)
    {
        QTreeWidgetItem *item = m_tree->selectedItems().first();
        int idx = item->text(COL_NUM).toUInt() - 1;
        emit stepSelectionChanged(idx);
    }
    else
        emit stepSelectionChanged(-1);

    updateClipboardButtons();
    updateSpeedDials();
    applyStepValues();
}

void ChaserEditor::setCueText(QTreeWidgetItem *item, const ChaserStep &step)
{
    // A step's own number, or (grey) its position -- what it answers to.
    const int index = m_tree->indexOfTopLevelItem(item);
    const bool own = !step.cueNumber.trimmed().isEmpty();
    const QString text = own ? step.cueNumber.trimmed()
                             : (index >= 0 ? QString::number(index + 1) : QString());
    if (item->text(COL_CUE) != text)
        item->setText(COL_CUE, text);
    item->setForeground(COL_CUE, own ? m_tree->palette().brush(QPalette::Text)
                                     : m_tree->palette().brush(QPalette::Disabled, QPalette::Text));
    const bool blocked = m_tree->blockSignals(true);
    updateSubCueNumbers(item);
    m_tree->blockSignals(blocked);
}

void ChaserEditor::slotItemChanged(QTreeWidgetItem *item, int column)
{
    // A sub-cue row is read-only: its chase's own editor changes it.
    if (item == NULL || item->parent() != NULL || m_locked)
        return;

    QString itemText = item->text(column);
    quint32 newValue = Function::stringToSpeed(itemText);
    int idx = m_tree->indexOfTopLevelItem(item);

    ChaserStep step = m_chaser->steps().at(idx);

    uint fadeIn = m_chaser->fadeInMode() == Chaser::Common ? m_chaser->fadeInSpeed() : step.fadeIn;
    uint fadeOut = m_chaser->fadeOutMode() == Chaser::Common ? m_chaser->fadeOutSpeed() : step.fadeOut;
    uint duration = m_chaser->durationMode() == Chaser::Common ? m_chaser->duration() : step.duration;
    uint hold = Function::speedSubtract(duration, fadeIn);
    bool updateTreeNeeded = false;

    if (column == COL_FADEIN)
    {
        fadeIn = newValue;
        // Typing a per-step fade while the chaser is in "Default" mode (cells
        // empty, edits ignored) auto-enables Per Step, so fades can just be typed
        // without first hunting for the mode radios.
        if (m_chaser->fadeInMode() == Chaser::Default)
        {
            m_chaser->setFadeInMode(Chaser::PerStep);
            if (m_fadeInPerStepRadio != NULL)
            {
                m_fadeInPerStepRadio->blockSignals(true);
                m_fadeInPerStepRadio->setChecked(true);
                m_fadeInPerStepRadio->blockSignals(false);
            }
            updateTreeNeeded = true;
        }
        if (m_chaser->fadeInMode() == Chaser::Common)
        {
            m_chaser->setFadeInSpeed(fadeIn);
            updateTreeNeeded = true;
            if (m_chaser->durationMode() == Chaser::Common)
                m_chaser->setDuration(Function::speedAdd(hold, fadeIn));
        }
        else
        {
            step.fadeIn = fadeIn;
            if (m_chaser->durationMode() != Chaser::Common)
                step.duration = Function::speedAdd(hold, fadeIn);
        }

    }
    else if (column == COL_HOLD)
    {
        hold = newValue;

        if (m_chaser->durationMode() == Chaser::Common)
        {
            m_chaser->setDuration(Function::speedAdd(hold, fadeIn));
            updateTreeNeeded = true;
        }
        else
        {
            step.hold = hold;
            step.duration = Function::speedAdd(hold, fadeIn);
        }
    }
    else if (column == COL_FADEOUT)
    {
        fadeOut = newValue;
        if (m_chaser->fadeOutMode() == Chaser::Default)
        {
            m_chaser->setFadeOutMode(Chaser::PerStep);
            if (m_fadeOutPerStepRadio != NULL)
            {
                m_fadeOutPerStepRadio->blockSignals(true);
                m_fadeOutPerStepRadio->setChecked(true);
                m_fadeOutPerStepRadio->blockSignals(false);
            }
            updateTreeNeeded = true;
        }
        if (m_chaser->fadeOutMode() == Chaser::Common)
        {
            m_chaser->setFadeOutSpeed(fadeOut);
            updateTreeNeeded = true;
        }
        else
        {
            step.fadeOut = fadeOut;
        }
    }
    else if (column == COL_DURATION)
    {
        duration = newValue;

        if (m_chaser->durationMode() == Chaser::Common)
        {
            m_chaser->setDuration(duration);
            updateTreeNeeded = true;
        }
        else
        {
            step.duration = duration;
            step.hold = Function::speedSubtract(duration, fadeIn);
        }
    }
    else if (column == COL_NOTES)
    {
        step.note = itemText;
    }
    else if (column == COL_NUM)
    {
        step.skip = item->checkState(COL_NUM) == Qt::Unchecked;
    }
    else if (column == COL_CUE)
    {
        // The position shown for a step with no number of its own comes
        // back here unchanged: it stays without one.
        const QString cue = itemText.trimmed();
        if (!(step.cueNumber.isEmpty() && cue == QString::number(idx + 1)))
            step.cueNumber = cue;
    }
    else if (column == COL_SPEED)
    {
        const QList<int> values = SpeedMastersPanel::choiceValues(m_doc);
        const int i = item->data(COL_SPEED, Qt::UserRole).toInt();
        step.speedMaster = (i >= 0 && i < values.size()) ? values.at(i) : int(SpeedMasters::Inherit);
    }
    else if (column == COL_SUBCUES)
    {
        if (qobject_cast<Chaser *>(m_doc->function(step.fid)) != NULL)
        {
            // Sub GO (an auto-follow step kept so), or own timing.
            const bool subGo = item->data(COL_SUBCUES, Qt::UserRole).toInt() == 1;
            step.subCues = !subGo ? ChaserStep::Auto
                           : step.subCues == ChaserStep::SubGoFollow ? ChaserStep::SubGoFollow : ChaserStep::SubGo;
        }
    }
    if (updateTreeNeeded)
        updateTree();

    m_chaser->replaceStep(step, idx);
    updateItem(item, step);

    m_tree->header()->resizeSections(QHeaderView::ResizeToContents);
}

/****************************************************************************
 * Clipboard
 ****************************************************************************/

void ChaserEditor::slotCutClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    QList <ChaserStep> copyList;
    QListIterator <QTreeWidgetItem*> it(m_tree->selectedItems());
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        int index = m_tree->indexOfTopLevelItem(item);
        copyList << stepAtIndex(index);
        m_chaser->removeStep(index);
        delete item;
    }

    m_doc->clipboard()->copyContent(m_chaser->id(), copyList);
    m_tree->setCurrentItem(NULL);

    updateStepNumbers();
    updateClipboardButtons();
}

void ChaserEditor::slotCopyClicked()
{
    QList <ChaserStep> copyList;
    foreach (QTreeWidgetItem *item, m_tree->selectedItems())
        copyList << stepAtItem(item);
    QLCClipboard *clipboard = m_doc->clipboard();
    clipboard->copyContent(m_chaser->id(), copyList);
    updateClipboardButtons();
}

void ChaserEditor::slotPasteClicked()
{
    if (m_locked)
        return;   // the Show Tree's steps (D13)
    if (m_doc->clipboard()->hasChaserSteps() == false)
        return;
    QList <ChaserStep> pasteList = m_doc->clipboard()->getChaserSteps();

    // If the Chaser is a sequence, then perform a sanity
    // check on each Step to see if they really belong to
    // this scene
    if (m_chaser->type() == Function::SequenceType)
    {
        Sequence *sequence = qobject_cast<Sequence*>(m_chaser);
        quint32 sceneID = sequence->boundSceneID();
        Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneID));
        foreach (ChaserStep step, pasteList)
        {
            if (step.fid != sceneID) // if IDs are the same then it's a valid step
            {
                foreach (SceneValue scv, step.values)
                {
                    if (scene->checkValue(scv) == false)
                    {
                        QMessageBox::warning(this, tr("Can't paste here"),
                            tr("These steps set channels that this sequence's scene doesn't have. Add "
                               "those channels to the scene, then paste again."));
                        return;
                    }
                }
            }
        }
    }

    int insertionPoint = 0;
    QTreeWidgetItem* currentItem = m_tree->currentItem();
    if (currentItem != NULL)
    {
        insertionPoint = topLevelIndex(currentItem) + 1;
        currentItem->setSelected(false);
    }
    else
    {
        insertionPoint = m_tree->topLevelItemCount();
    }

    QList<QTreeWidgetItem*>selectionList;

    QListIterator <ChaserStep> it(pasteList);
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item = new QTreeWidgetItem;
        ChaserStep step(it.next());
        if (step.resolveFunction(m_doc) == NULL) // Function has been removed
        {
            qWarning() << Q_FUNC_INFO << "Trying to paste an invalid function (removed function?)";
            continue;
        }
        updateItem(item, step);
        m_tree->insertTopLevelItem(insertionPoint, item);
        m_chaser->addStep(step, insertionPoint);
        selectionList.append(item); // defer items selection cause of performances issues
        insertionPoint++;
    }

    updateStepNumbers();
    updateClipboardButtons();

    // this is done here cause of a mysterious performance issue
    foreach (QTreeWidgetItem *item, selectionList)
        item->setSelected(true);
}

/****************************************************************************
 * Run order & Direction
 ****************************************************************************/

void ChaserEditor::slotLoopClicked()
{
    m_chaser->setRunOrder(Function::Loop);
}

void ChaserEditor::slotSingleShotClicked()
{
    m_chaser->setRunOrder(Function::SingleShot);
}

void ChaserEditor::slotPingPongClicked()
{
    m_chaser->setRunOrder(Function::PingPong);
}

void ChaserEditor::slotRandomClicked()
{
    m_chaser->setRunOrder(Function::Random);
}

void ChaserEditor::slotForwardClicked()
{
    m_chaser->setDirection(Function::Forward);
}

void ChaserEditor::slotBackwardClicked()
{
    m_chaser->setDirection(Function::Backward);
}

/****************************************************************************
 * Speed
 ****************************************************************************/

void ChaserEditor::slotFadeInToggled()
{
    if (m_fadeInCommonRadio->isChecked() == true)
        m_chaser->setFadeInMode(Chaser::Common);
    else if (m_fadeInPerStepRadio->isChecked() == true)
        m_chaser->setFadeInMode(Chaser::PerStep);
    else
        m_chaser->setFadeInMode(Chaser::Default);

    updateTree();
    updateSpeedDials();
}

void ChaserEditor::slotFadeOutToggled()
{
    if (m_fadeOutCommonRadio->isChecked() == true)
        m_chaser->setFadeOutMode(Chaser::Common);
    else if (m_fadeOutPerStepRadio->isChecked() == true)
        m_chaser->setFadeOutMode(Chaser::PerStep);
    else
        m_chaser->setFadeOutMode(Chaser::Default);

    updateTree();
    updateSpeedDials();
}

void ChaserEditor::slotDurationToggled()
{
    if (m_durationPerStepRadio->isChecked() == true)
        m_chaser->setDurationMode(Chaser::PerStep);
    else
        m_chaser->setDurationMode(Chaser::Common);

    updateTree();
    updateSpeedDials();
}

void ChaserEditor::slotFadeInDialChanged(int ms)
{
    switch (m_chaser->fadeInMode())
    {
    case Chaser::Common:
        if (QTreeWidgetItem* item = m_tree->topLevelItem(0))
            item->setText(COL_FADEIN, Function::speedToString(ms));
        else
            m_chaser->setFadeInSpeed(Function::speedNormalize(ms));
        break;
    case Chaser::PerStep:
        foreach (QTreeWidgetItem* item, m_tree->selectedItems())
        {
            item->setText(COL_FADEIN, Function::speedToString(ms));
        }
        break;
    default:
    case Chaser::Default:
        break;
    }

    m_tree->resizeColumnToContents(COL_FADEIN);
}

void ChaserEditor::slotFadeOutDialChanged(int ms)
{
    switch (m_chaser->fadeOutMode())
    {
    case Chaser::Common:
        if (QTreeWidgetItem* item = m_tree->topLevelItem(0))
            item->setText(COL_FADEOUT, Function::speedToString(ms));
        else
            m_chaser->setFadeOutSpeed(Function::speedNormalize(ms));
        break;
    case Chaser::PerStep:
        foreach (QTreeWidgetItem* item, m_tree->selectedItems())
        {
            item->setText(COL_FADEOUT, Function::speedToString(ms));
        }
        break;
    default:
    case Chaser::Default:
        break;
    }

    m_tree->resizeColumnToContents(COL_FADEOUT);
}

void ChaserEditor::slotHoldDialChanged(int ms)
{
    switch (m_chaser->durationMode())
    {
    case Chaser::Common:
        if (QTreeWidgetItem* item = m_tree->topLevelItem(0))
            item->setText(COL_HOLD, Function::speedToString(ms));
        else
        {
            if (m_chaser->fadeInMode() == Chaser::Common)
                m_chaser->setDuration(Function::speedAdd(ms, m_chaser->fadeInSpeed()));
            else
                m_chaser->setDuration(Function::speedNormalize(ms));
        }
        break;
    case Chaser::PerStep:
        foreach (QTreeWidgetItem* item, m_tree->selectedItems())
        {
            item->setText(COL_HOLD, Function::speedToString(ms));
        }
        break;
    default:
    case Chaser::Default:
        break;
    }

    m_tree->resizeColumnToContents(COL_HOLD);
}

void ChaserEditor::slotDialDestroyed(QObject *)
{
    m_speeddial->setChecked(false);
}

void ChaserEditor::createSpeedDials()
{
    if (m_speedDials == NULL)
    {
        m_speedDials = new SpeedDialWidget(this);
        m_speedDials->setAttribute(Qt::WA_DeleteOnClose);

        connect(m_speedDials, SIGNAL(fadeInChanged(int)),
                this, SLOT(slotFadeInDialChanged(int)));
        connect(m_speedDials, SIGNAL(fadeOutChanged(int)),
                this, SLOT(slotFadeOutDialChanged(int)));
        connect(m_speedDials, SIGNAL(holdChanged(int)),
                this, SLOT(slotHoldDialChanged(int)));
        connect(m_speedDials, SIGNAL(destroyed(QObject*)),
                this, SLOT(slotDialDestroyed(QObject*)));
    }

    m_speedDials->show();
}

void ChaserEditor::updateSpeedDials()
{
    if (m_speeddial->isChecked() == false)
        return;

    static const QString fadeIn(tr("Fade In"));
    static const QString fadeOut(tr("Fade Out"));
    static const QString hold(tr("Hold"));
    static const QString globalFadeIn(tr("Common Fade In"));
    static const QString globalFadeOut(tr("Common Fade Out"));
    static const QString globalHold(tr("Common Hold"));

    createSpeedDials();

    QList <QTreeWidgetItem*> selected(m_tree->selectedItems());

    ChaserStep step;
    if (selected.size() != 0)
    {
        const QTreeWidgetItem* item(selected.first());
        step = stepAtItem(item);

        QString title;
        if (selected.size() == 1)
            title = QString("%1: %2").arg(item->text(COL_NUM)).arg(item->text(COL_NAME));
        else
            title = tr("Multiple Steps");
        m_speedDials->setWindowTitle(title);
    }
    else
    {
        m_speedDials->setWindowTitle(m_chaser->name());
    }

    /* Fade in */
    switch (m_chaser->fadeInMode())
    {
    case Chaser::Common:
        m_speedDials->setFadeInSpeed(m_chaser->fadeInSpeed());
        m_speedDials->setFadeInTitle(globalFadeIn);
        m_speedDials->setFadeInEnabled(true);
        break;
    case Chaser::PerStep:
        if (selected.size() != 0)
        {
            m_speedDials->setFadeInSpeed(step.fadeIn);
            m_speedDials->setFadeInEnabled(true);
        }
        else
        {
            m_speedDials->setFadeInSpeed(0);
            m_speedDials->setFadeInEnabled(false);
        }
        m_speedDials->setFadeInTitle(fadeIn);
        break;
    default:
    case Chaser::Default:
        m_speedDials->setFadeInTitle(fadeIn);
        m_speedDials->setFadeInEnabled(false);
        break;
    }

    /* Fade out */
    switch (m_chaser->fadeOutMode())
    {
    case Chaser::Common:
        m_speedDials->setFadeOutSpeed(m_chaser->fadeOutSpeed());
        m_speedDials->setFadeOutTitle(globalFadeOut);
        m_speedDials->setFadeOutEnabled(true);
        break;
    case Chaser::PerStep:
        if (selected.size() != 0)
        {
            m_speedDials->setFadeOutSpeed(step.fadeOut);
            m_speedDials->setFadeOutEnabled(true);
        }
        else
        {
            m_speedDials->setFadeOutSpeed(0);
            m_speedDials->setFadeOutEnabled(false);
        }
        m_speedDials->setFadeOutTitle(fadeOut);
        break;
    default:
    case Chaser::Default:
        m_speedDials->setFadeOutTitle(fadeOut);
        m_speedDials->setFadeOutEnabled(false);
        break;
    }

    /* Hold */
    switch (m_chaser->durationMode())
    {
    default:
    case Chaser::Common:
    {
        if ((int)m_chaser->duration() < 0)
            m_speedDials->setDuration(m_chaser->duration());
        else
            m_speedDials->setDuration(m_chaser->duration() - m_chaser->fadeInSpeed());
        m_speedDials->setDurationTitle(globalHold);
        m_speedDials->setDurationEnabled(true);
        break;
    }
    case Chaser::PerStep:
        if (selected.size() != 0)
        {
            m_speedDials->setDuration(step.hold);
            m_speedDials->setDurationEnabled(true);
        }
        else
        {
            m_speedDials->setFadeOutSpeed(0);
            m_speedDials->setDurationEnabled(false);
        }
        m_speedDials->setDurationTitle(hold);
        break;
    }
}

/****************************************************************************
 * Test
 ****************************************************************************/
int ChaserEditor::getCurrentIndex()
{
    // Return the index of the current selected item
    // Return -1 if nothing is selected
    return topLevelIndex(m_tree->currentItem());
}

int ChaserEditor::topLevelIndex(QTreeWidgetItem *item) const
{
    if (item == NULL)
        return -1;
    while (item->parent() != NULL)
        item = item->parent();
    return m_tree->indexOfTopLevelItem(item);
}

void ChaserEditor::editSubCueChase(int index)
{
    if (Chaser *chase = m_chaser->subCueChase(index))
        Workbench::openFrom(this, chase->id());
}

/* A step's menu: this chase's own on top, then the menu of the function the
   step plays, as everywhere (docs/design/CONTEXT_MENUS.md). A sub-cue row
   is of the chase it is in. */
void ChaserEditor::fillStepMenu(QMenu *out, QTreeWidgetItem *clicked)
{
    if (m_chaser.isNull() || m_locked)
        return;
    const int at = topLevelIndex(clicked);
    QList<int> rows;
    for (QTreeWidgetItem *it : m_tree->selectedItems())
        if (it->parent() == NULL)
            rows << m_tree->indexOfTopLevelItem(it);
    std::sort(rows.begin(), rows.end());
    const bool subCue = clicked != NULL && clicked->parent() != NULL;
    if (subCue)
        rows.clear();
    if (rows.isEmpty() && !subCue)
        return;

    out->setToolTipsVisible(true);
    ContextMenu menu(out);
    if (!rows.isEmpty())
    {
        const int n = int(rows.count());
        const auto skip = [this, rows](bool on) {
            for (int row : rows)
                m_chaser->setStepSkipped(row, on);
            updateTree();
            m_doc->setModified();
        };
        menu.add(ContextMenu::Place, n == 1 ? tr("Skip This Step") : tr("Skip %1 Steps").arg(n),
                 [skip]() { skip(true); }, QStringLiteral("chaserSkipSteps"));
        menu.add(ContextMenu::Place, n == 1 ? tr("Use This Step") : tr("Use %1 Steps").arg(n),
                 [skip]() { skip(false); }, QStringLiteral("chaserUseSteps"));
        menu.addRemoval(n == 1 ? tr("Remove Step") : tr("Remove %1 Steps").arg(n),
                        [this]() { slotRemoveClicked(); }, QStringLiteral("chaserRemoveSteps"))
            ->setToolTip(tr("Take it out of this chase; the function itself stays"));
    }
    // A sequence's steps are all its one bound scene: nothing of their own.
    if (m_chaser->type() == Function::ChaserType)
    {
        QList<quint32> ids;
        if (at >= 0 && (subCue || rows.contains(at)))
            ids << stepAtIndex(at).fid;
        for (int row : std::as_const(rows))
            if (!ids.contains(stepAtIndex(row).fid))
                ids << stepAtIndex(row).fid;
        ContextMenus::FunctionPlace place;
        place.parent = this;
        place.editable = !m_liveMode && std::none_of(ids.begin(), ids.end(), [this](quint32 id) {
            return m_doc->showTree() != NULL && m_doc->showTree()->isGenerated(id);
        });
        place.open = [this](quint32 id) { Workbench::openFrom(this, id); };
        place.changed = [this]() {
            if (!m_chaser.isNull())
                updateTree(true);
        };
        ContextMenus::function(menu, m_doc, ids, place);
    }
    menu.finish();
}

void ChaserEditor::updateSubCueItems(QTreeWidgetItem *item, const ChaserStep &step)
{
    // Rebuilt each time: the chase's steps may have changed where they live.
    const bool open = item->isExpanded();
    qDeleteAll(item->takeChildren());
    Chaser *inner = m_chaser->type() == Function::ChaserType
                        ? qobject_cast<Chaser *>(m_doc->function(step.fid)) : NULL;
    if (inner == NULL || inner == m_chaser)
        return;

    const QList<ChaserStep> steps = inner->steps();
    for (int j = 0; j < steps.count(); ++j)
    {
        const ChaserStep &sub = steps.at(j);
        QTreeWidgetItem *child = new QTreeWidgetItem(item);
        child->setFlags(Qt::ItemIsEnabled);             // read-only: Edit Chase… changes them
        child->setData(COL_CUE, PROP_OWN_CUE, sub.cueNumber.trimmed());
        child->setToolTip(COL_NAME, tr("A sub-cue: step %1 of “%2”. Double-click to edit that chase.")
                                        .arg(j + 1).arg(inner->name()));
        Function *f = m_doc->function(sub.fid);
        if (f != NULL)
        {
            child->setText(COL_NAME, f->name());
            child->setIcon(COL_NAME, f->getIcon());
        }
        QFont font = m_tree->font();
        font.setStrikeOut(sub.skip);
        child->setFont(COL_NAME, font);
        const QBrush grey = m_tree->palette().brush(QPalette::Disabled, QPalette::Text);
        if (sub.skip)
            child->setForeground(COL_NAME, grey);

        // Its fades and hold as its chase plays them.
        auto speed = [](Chaser::SpeedMode mode, uint common, uint own) {
            if (mode == Chaser::Common)
                return Function::speedToString(common);
            if (mode == Chaser::PerStep)
                return Function::speedToString(own);
            return QString();
        };
        child->setText(COL_FADEIN, speed(inner->fadeInMode(), inner->fadeInSpeed(), sub.fadeIn));
        child->setText(COL_FADEOUT, speed(inner->fadeOutMode(), inner->fadeOutSpeed(), sub.fadeOut));
        const uint duration = inner->durationMode() == Chaser::PerStep ? sub.duration : inner->duration();
        const uint fadeIn = inner->fadeInMode() == Chaser::Common ? inner->fadeInSpeed() : sub.fadeIn;
        child->setText(COL_HOLD, Function::speedToString(Function::speedSubtract(duration, fadeIn)));
        child->setText(COL_DURATION, Function::speedToString(duration));
        child->setText(COL_NOTES, sub.note);
        for (int col = 0; col < m_tree->columnCount(); ++col)
            if (col != COL_NAME && col != COL_CUE)
                child->setForeground(col, grey);
    }
    updateSubCueNumbers(item);
    if (open)
        item->setExpanded(true);
}

void ChaserEditor::updateSubCueNumbers(QTreeWidgetItem *item)
{
    // Its own number, or (grey) "<parent>.<n>" -- what show control finds.
    const QString parent = item->text(COL_CUE);
    for (int j = 0; j < item->childCount(); ++j)
    {
        QTreeWidgetItem *child = item->child(j);
        const QString own = child->data(COL_CUE, PROP_OWN_CUE).toString();
        child->setText(COL_CUE, own.isEmpty() ? QString("%1.%2").arg(parent).arg(j + 1) : own);
        child->setForeground(COL_CUE, own.isEmpty()
            ? m_tree->palette().brush(QPalette::Disabled, QPalette::Text)
            : m_tree->palette().brush(QPalette::Text));
    }
}

void ChaserEditor::slotRestartTest()
{
    if (m_chaser->stopped() == false)
    {
        // Toggle off, toggle on. Derp.
        m_testStopButton->click();
        m_testPlayButton->click();
    }
}

void ChaserEditor::slotTestPlay()
{
    m_testPreviousButton->setEnabled(true);
    m_testNextButton->setEnabled(true);

    int idx = getCurrentIndex();
    if (idx >= 0)
    {
        ChaserAction action;
        action.m_action = ChaserSetStepIndex;
        action.m_stepIndex = idx;
        action.m_masterIntensity = 1.0;
        action.m_stepIntensity = 1.0;
        action.m_fadeMode = Chaser::FromFunction;
        m_chaser->setAction(action);
    }
    m_chaser->start(m_doc->masterTimer(), functionParent());
}

FunctionParent ChaserEditor::functionParent() const
{
    // An editor's Test: not the show, so a Show-only fixture stays safe.
    return FunctionParent::editorTest(0x1);
}

bool ChaserEditor::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_tree->viewport() && m_locked)
    {
        // Locked (D13): no step dropped in.
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove
            || event->type() == QEvent::Drop)
        {
            event->ignore();
            return true;
        }
    }
    else if (obj == m_tree->viewport())
    {
        switch (event->type())
        {
        case QEvent::DragEnter:
            handleDragEnterEvent(static_cast<QDragEnterEvent *>(event));
            return true;
        case QEvent::DragMove:
            handleDragMoveEvent(static_cast<QDragMoveEvent *>(event));
            return true;
        case QEvent::Drop:
            handleDropEvent(static_cast<QDropEvent *>(event));
            return true;
        default:
            break;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void ChaserEditor::handleDragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(FunctionsTreeWidget::functionDragMimeType()))
    {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

void ChaserEditor::handleDragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(FunctionsTreeWidget::functionDragMimeType()))
    {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

void ChaserEditor::handleDropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasFormat(FunctionsTreeWidget::functionDragMimeType()))
    {
        event->ignore();
        return;
    }

    QByteArray data = event->mimeData()->data(
        FunctionsTreeWidget::functionDragMimeType());
    QDataStream stream(&data, QIODevice::ReadOnly);

    // Insertion point: position of the item under the drop, or end of
    // list if dropped on empty space.
    int insertionPoint = m_tree->topLevelItemCount();
    if (QTreeWidgetItem *target = m_tree->itemAt(qlcEventPos(event)))
        insertionPoint = topLevelIndex(target) + 1;

    bool addedAny = false;
    while (!stream.atEnd())
    {
        quint32 fid;
        stream >> fid;
        if (fid == Function::invalidId() || fid == m_chaser->id())
            continue;

        // Block circular references — the dragged function (or its
        // children) must not contain this chaser.
        Function *function = m_doc->function(fid);
        if (function == NULL || function->contains(m_chaser->id()))
            continue;

        ChaserStep step(fid);
        QTreeWidgetItem *item = new QTreeWidgetItem;
        updateItem(item, step);
        m_tree->insertTopLevelItem(insertionPoint, item);
        m_chaser->addStep(step, insertionPoint++);
        addedAny = true;
    }

    if (addedAny)
    {
        // Re-number existing steps after the insertion.
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *it = m_tree->topLevelItem(i);
            it->setText(COL_NUM, QString::number(i + 1));
            if (i < m_chaser->stepsCount())
                setCueText(it, m_chaser->steps().at(i));
        }
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

void ChaserEditor::slotTestStop()
{
    m_testPreviousButton->setEnabled(false);
    m_testNextButton->setEnabled(false);

    m_chaser->stopAndWait();
}

void ChaserEditor::slotTestPreviousClicked()
{
    ChaserAction action;
    action.m_action = ChaserPreviousStep;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    m_chaser->setAction(action);
}

void ChaserEditor::slotTestNextClicked()
{
    ChaserAction action;
    action.m_action = ChaserNextStep;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    m_chaser->setAction(action);
}

void ChaserEditor::slotModeChanged(Doc::Mode mode)
{
    if (mode == Doc::Operate)
    {
        m_testPlayButton->setEnabled(false);
        m_testStopButton->setEnabled(false);
        if (m_liveMode == false && !m_chaser.isNull())
            m_chaser->stop(functionParent());
    }
    else
    {
        m_testPlayButton->setEnabled(true);
        m_testStopButton->setEnabled(true);
    }
}

void ChaserEditor::slotStepChanged(int stepNumber)
{
    // Don't steal the current item (which closes an open cell editor) while the
    // user is editing a cell — a running preview would otherwise kick you out of
    // a note/fade edit on every step and truncate what you'd typed. Detect the
    // inline editor as a QLineEdit descendant of the tree that currently has
    // focus (QAbstractItemView::state() is protected, so we can't read it).
    QWidget *fw = QApplication::focusWidget();
    if (fw != NULL && qobject_cast<QLineEdit *>(fw) != NULL && m_tree->isAncestorOf(fw))
        return;

    // Select only the item at step StepNumber
    // If stepNumber is outside of bounds, select nothing
    m_tree->setCurrentItem(m_tree->topLevelItem(stepNumber));
}

/****************************************************************************
 * Utilities
 ****************************************************************************/

void ChaserEditor::updateTree(bool clear)
{
    if (clear == true)
        m_tree->clear();

    for (int i = 0; i < m_chaser->steps().size(); i++)
    {
        QTreeWidgetItem* item = NULL;

        if (clear == true)
            item = new QTreeWidgetItem(m_tree);
        else
            item = m_tree->topLevelItem(i);
        Q_ASSERT(item != NULL);

        ChaserStep step(m_chaser->steps().at(i));
        updateItem(item, step);
    }

    m_tree->header()->resizeSections(QHeaderView::ResizeToContents);
}

void ChaserEditor::updateItem(QTreeWidgetItem* item, ChaserStep& step)
{
    Function* function = step.resolveFunction(m_doc);
    Q_ASSERT(function != NULL);
    Q_ASSERT(item != NULL);

    m_tree->blockSignals(true);

    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable
                   | Qt::ItemIsUserCheckable);
    item->setText(COL_NUM, QString("%1").arg(m_tree->indexOfTopLevelItem(item) + 1));
    // Ticked: played. Unticked: skipped -- GO, Next and Back pass over it.
    item->setCheckState(COL_NUM, step.skip ? Qt::Unchecked : Qt::Checked);
    {
        QFont f = m_tree->font();
        f.setStrikeOut(step.skip);
        item->setFont(COL_NAME, f);
        item->setForeground(COL_NAME, step.skip
            ? m_tree->palette().brush(QPalette::Disabled, QPalette::Text)
            : m_tree->palette().brush(QPalette::Text));
    }
    if (m_chaser->type() == Function::ChaserType)
    {
        QString displayName = function->name();
        QString functionPath = function->path(true);
        if (!functionPath.isEmpty())
            displayName = functionPath + "/" + function->name();

        item->setText(COL_NAME, displayName);

        // A color swatch is a faster answer to "what does this step
        // actually paint" than the generic per-type icon, for the common
        // case of a Scene that sets a color — falls back to the generic
        // icon for anything else (pan/tilt-only scenes, other function
        // types, …) rather than showing a made-up color.
        Scene *scene = qobject_cast<Scene *>(function);
        QColor swatch = scene ? AppUtil::sceneSwatchColor(m_doc, scene) : QColor();
        if (swatch.isValid())
        {
            QPixmap pix(16, 16);
            pix.fill(Qt::transparent);
            QPainter painter(&pix);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(swatch.darker(150), 1));
            painter.setBrush(swatch);
            painter.drawEllipse(1, 1, 14, 14);
            item->setIcon(COL_NAME, QIcon(pix));
        }
        else
        {
            item->setIcon(COL_NAME, function->getIcon());
        }
    }

    if (step.note.isEmpty() == false)
        item->setText(COL_NOTES, step.note);
    setCueText(item, step);
    {
        const int i = SpeedMastersPanel::choiceValues(m_doc).indexOf(step.speedMaster);
        item->setData(COL_SPEED, Qt::UserRole, qMax(0, i));
        item->setText(COL_SPEED, step.speedMaster == SpeedMasters::Inherit
                                     ? QString() : m_doc->speedMasters()->assignmentName(step.speedMaster));
    }
    {
        // A chase step: how its sub-cues advance, and the sub-cues under it.
        const bool chase = m_chaser->type() == Function::ChaserType
                           && qobject_cast<Chaser *>(function) != NULL;
        item->setData(COL_SUBCUES, PROP_SUBCUE_CHASE, chase);
        item->setData(COL_SUBCUES, Qt::UserRole, step.subCues != ChaserStep::Auto ? 1 : 0);
        item->setText(COL_SUBCUES, !chase ? QString()
                                          : step.subCues == ChaserStep::SubGo ? tr("Sub GO")
                                          : step.subCues == ChaserStep::SubGoFollow ? tr("Sub GO + auto")
                                                                              : tr("Own timing"));
        updateSubCueItems(item, step);
    }
    step.fid = function->id();

    switch (m_chaser->fadeInMode())
    {
        case Chaser::Common:
            step.fadeIn = m_chaser->fadeInSpeed();
            item->setText(COL_FADEIN, Function::speedToString(step.fadeIn));
        break;
        case Chaser::PerStep:
            item->setText(COL_FADEIN, Function::speedToString(step.fadeIn));
        break;
        default:
            item->setText(COL_FADEIN, QString());
        break;
    }

    switch (m_chaser->fadeOutMode())
    {
        case Chaser::Common:
            step.fadeOut = m_chaser->fadeOutSpeed();
            item->setText(COL_FADEOUT, Function::speedToString(step.fadeOut));
        break;
        case Chaser::PerStep:
            item->setText(COL_FADEOUT, Function::speedToString(step.fadeOut));
        break;
        default:
            item->setText(COL_FADEOUT, QString());
        break;
    }

    switch (m_chaser->durationMode())
    {
        default:
        case Chaser::Common:
            step.duration = m_chaser->duration();
            step.hold = Function::speedSubtract(step.duration, step.fadeIn);
            item->setText(COL_HOLD, Function::speedToString(step.hold));
            item->setText(COL_DURATION, Function::speedToString(step.duration));
        break;
        case Chaser::PerStep:
            item->setText(COL_HOLD, Function::speedToString(step.hold));
            item->setText(COL_DURATION, Function::speedToString(step.duration));
        break;
    }

    m_tree->blockSignals(false);
}

void ChaserEditor::updateStepNumbers()
{
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* item = m_tree->topLevelItem(i);
        Q_ASSERT(item != NULL);
        item->setText(COL_NUM, QString("%1").arg(i + 1));
        if (i < m_chaser->stepsCount())
            setCueText(item, m_chaser->steps().at(i));
    }
}

ChaserStep ChaserEditor::stepAtItem(const QTreeWidgetItem* item) const
{
    Q_ASSERT(item != NULL);

    int idx = item->text(COL_NUM).toInt() - 1;
    if (idx < 0 || idx >= m_chaser->steps().count())
        return ChaserStep();

    return m_chaser->steps().at(idx);
}

ChaserStep ChaserEditor::stepAtIndex(int index) const
{
    if (index < 0 || index >= m_chaser->steps().count())
        return ChaserStep();

    return m_chaser->steps().at(index);
}

void ChaserEditor::setLocked(QWidget *banner)
{
    m_locked = true;
    if (banner != NULL)
    {
        // On top: every row of the grid moves down one.
        banner->setParent(this);
        const int cols = qMax(1, gridLayout->columnCount());
        struct Placed { QLayoutItem *item; int row, col, rows, cols; };
        QList<Placed> placed;
        while (gridLayout->count() > 0)
        {
            Placed p;
            gridLayout->getItemPosition(0, &p.row, &p.col, &p.rows, &p.cols);
            p.item = gridLayout->takeAt(0);
            placed << p;
        }
        gridLayout->addWidget(banner, 0, 0, 1, cols);
        for (const Placed &p : placed)
            gridLayout->addItem(p.item, p.row + 1, p.col, p.rows, p.cols);
        banner->show();
    }

    // The steps and the name are the tree's: the next bake rewrites them.
    m_nameEdit->setReadOnly(true);
    if (m_speeddial->isChecked())
        m_speeddial->setChecked(false);
    for (QWidget *w : { static_cast<QWidget *>(m_add), static_cast<QWidget *>(m_remove),
                        static_cast<QWidget *>(m_raise), static_cast<QWidget *>(m_lower),
                        static_cast<QWidget *>(m_shuffle), static_cast<QWidget *>(m_speeddial),
                        static_cast<QWidget *>(m_cutButton), static_cast<QWidget *>(m_pasteButton) })
        w->setEnabled(false);
    if (QWidget *renumber = findChild<QWidget *>(QStringLiteral("chaserRenumberCues")))
        renumber->setEnabled(false);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setContextMenuPolicy(Qt::NoContextMenu);
    m_tree->setDragDropMode(QAbstractItemView::NoDragDrop);
    updateClipboardButtons();
}

void ChaserEditor::updateClipboardButtons()
{
    if (m_locked)
    {
        m_cutAction->setEnabled(false);
        m_copyAction->setEnabled(m_tree->selectedItems().size() > 0);
        m_pasteAction->setEnabled(false);
        return;
    }
    if (m_tree->selectedItems().size() > 0)
    {
        m_cutAction->setEnabled(true);
        m_copyAction->setEnabled(true);
    }
    else
    {
        m_cutAction->setEnabled(false);
        m_copyAction->setEnabled(false);
    }

    if (m_doc->clipboard()->hasChaserSteps())
        m_pasteAction->setEnabled(true);
    else
        m_pasteAction->setEnabled(false);
}

void ChaserEditor::applyStepValues()
{
    QList <QTreeWidgetItem*> selected(m_tree->selectedItems());

    if (selected.size() != 0)
    {
        QTreeWidgetItem* item(selected.first());
        int idx = m_tree->indexOfTopLevelItem(item);
        qDebug() << "Idx: " << idx << ", steps: " << m_chaser->steps().count();
        if (m_chaser != NULL && idx < m_chaser->steps().count())
        {
            ChaserStep step = m_chaser->steps().at(idx);

            if (step.values.count() > 0)
                emit applyValues(step.values);
        }
    }
}

void ChaserEditor::printSteps()
{
    int i = 0;
    QListIterator <ChaserStep> it(m_chaser->steps());
    while (it.hasNext() == true)
    {
        ChaserStep st(it.next());
        qDebug() << "Step #" << i << ": id: " << st.fid << ": fadeIn: " << st.fadeIn << ", fadeOut: " << st.fadeOut << ", duration: " << st.duration;
        if (st.values.count() > 0)
            qDebug() << "-----> values found: " << st.values.count();
    }
}
