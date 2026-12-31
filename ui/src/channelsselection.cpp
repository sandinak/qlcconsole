/*
  Q Light Controller Plus
  channelsselection.cpp

  Copyright (c) Massimo Callegari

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
#include <QPushButton>
#include <QComboBox>
#include <QDebug>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QSettings>

#include "channelmodifiereditor.h"
#include "channelsselection.h"
#include "channelmodifier.h"
#include "qlcfixturedef.h"
#include "treefold.h"
#include "universe.h"
#include "doc.h"
#include "itemicons.h"

#define KColumnName         0
#define KColumnType         1
#define KColumnSelection    2
#define KColumnBehaviour    3
#define KColumnModifier     4
#define KColumnChIdx        5
#define KColumnID           6

// KColumnBehaviour: 0 = HTP, 1 = LTP, and whether it was changed here
#define PROP_BEHAVIOUR      Qt::UserRole
#define PROP_CHANGED        (Qt::UserRole + 1)
// KColumnModifier: the modifier's name, empty for none
#define PROP_MODIFIER       Qt::UserRole

#define SETTINGS_GEOMETRY "channelsselection/geometry"

ChannelsSelection::ChannelsSelection(Doc *doc, QWidget *parent, ChannelSelectionType mode)
    : QDialog(parent)
    , m_doc(doc)
    , m_mode(mode)
{
    setProperty("helpTopic", QStringLiteral("fixture-manager.md"));
    Q_ASSERT(doc != NULL);

    setupUi(this);
    TreeFoldButtons::above(m_channelsTree);

    QStringList hdrLabels;
    hdrLabels << tr("Name") << tr("Type");

    if (mode == NormalMode)
    {
        hdrLabels << tr("Selected");
    }
    else if (mode == ConfigurationMode)
    {
        setWindowTitle(tr("Channel properties configuration"));
        setWindowIcon(QIcon(":/fade.png"));
        hdrLabels << tr("Can fade") << tr("Behaviour") << tr("Modifier");
    }

    m_channelsTree->setHeaderLabels(hdrLabels);

    m_expandedTimer.setSingleShot(true);
    m_expandedTimer.setInterval(0);
    connect(&m_expandedTimer, SIGNAL(timeout()), this, SLOT(slotFitToRows()));

    updateFixturesTree();

    QSettings settings;
    QVariant geometrySettings = settings.value(SETTINGS_GEOMETRY);
    if (geometrySettings.isValid() == true)
        restoreGeometry(geometrySettings.toByteArray());

    connect(m_channelsTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
            this, SLOT(slotItemChecked(QTreeWidgetItem*, int)));
    connect(m_channelsTree, SIGNAL(expanded(QModelIndex)),
            this, SLOT(slotItemExpanded()));
    connect(m_channelsTree, SIGNAL(collapsed(QModelIndex)),
            this, SLOT(slotItemExpanded()));
    if (mode == ConfigurationMode)
    {
        connect(m_channelsTree->verticalScrollBar(), SIGNAL(valueChanged(int)),
                this, SLOT(slotUpdateRowWidgets()));
        m_channelsTree->viewport()->installEventFilter(this);
        slotUpdateRowWidgets();
    }
}

ChannelsSelection::~ChannelsSelection()
{
    QSettings settings;
    settings.setValue(SETTINGS_GEOMETRY, saveGeometry());
}

void ChannelsSelection::expandFixture(quint32 fxi)
{
    /* Top level is the UNIVERSE, fixtures hang under it, channels under those
       -- so the fixture is a second-level item and its id is in KColumnID. */
    for (int u = 0; u < m_channelsTree->topLevelItemCount(); u++)
    {
        QTreeWidgetItem *uniItem = m_channelsTree->topLevelItem(u);
        if (uniItem == NULL)
            continue;
        for (int f = 0; f < uniItem->childCount(); f++)
        {
            QTreeWidgetItem *fItem = uniItem->child(f);
            if (fItem == NULL || fItem->text(KColumnID).toUInt() != fxi)
                continue;
            uniItem->setExpanded(true);
            fItem->setExpanded(true);
            m_channelsTree->scrollToItem(fItem, QAbstractItemView::PositionAtTop);
            m_channelsTree->setCurrentItem(fItem);
            return;
        }
    }
}

void ChannelsSelection::setChannelsList(QList<SceneValue> list)
{
    if (list.count() > 0)
    {
        m_channelsList = list;
        updateFixturesTree();
    }
}

QList<SceneValue> ChannelsSelection::channelsList()
{
    return m_channelsList;
}

void ChannelsSelection::updateFixturesTree()
{
    m_widgetRows.clear();
    m_channelsTree->clear();
    m_channelsTree->setIconSize(QSize(24, 24));
    m_channelsTree->setAllColumnsShowFocus(true);

    /* A big rig has thousands of channels. The rows are built off the tree and
       added in one go, and a channel's combo box and button exist only while
       its row is on screen (slotUpdateRowWidgets()): one of each per channel
       took seconds to open. */
    QList<QTreeWidgetItem *> topItems;
    QHash<const QLCChannel *, QIcon> icons;     // shared by fixtures of a type

    foreach (Fixture *fxi, m_doc->fixtures())
    {
        if (!fxi->isPatched())
            continue;           // no address, no channels to select
        QTreeWidgetItem *topItem = NULL;
        quint32 uni = fxi->universe();
        foreach (QTreeWidgetItem *tItem, topItems)
        {
            quint32 tUni = tItem->text(KColumnID).toUInt();
            if (tUni == uni)
            {
                topItem = tItem;
                break;
            }
        }
        // Haven't found this universe node ? Create it.
        if (topItem == NULL)
        {
            topItem = new QTreeWidgetItem();
            topItems.append(topItem);
            // A universe deleted with lights in it has no name left
            const QString name = m_doc->inputOutputMap()->getUniverseNameByIndex(int(uni));
            topItem->setText(KColumnName, name.isEmpty() ? tr("Universe %1").arg(uni + 1) : name);
            topItem->setText(KColumnID, QString::number(uni));
        }

        QTreeWidgetItem *fItem = new QTreeWidgetItem(topItem);
        fItem->setText(KColumnName, fxi->name());
        fItem->setIcon(KColumnName, ItemIcons::fixtureIcon(fxi));
        fItem->setText(KColumnID, QString::number(fxi->id()));

        QList<int> forcedHTP = fxi->forcedHTPChannels();
        QList<int> forcedLTP = fxi->forcedLTPChannels();

        for (quint32 c = 0; c < fxi->channels(); c++)
        {
            const QLCChannel* channel = fxi->channel(c);
            QTreeWidgetItem *item = new QTreeWidgetItem(fItem);
            item->setText(KColumnName, QString("%1:%2").arg(c + 1)
                          .arg(channel->name()));
            auto icon = icons.find(channel);
            if (icon == icons.end())
                icon = icons.insert(channel, channel->getIcon());
            item->setIcon(KColumnName, icon.value());
            if (channel->group() == QLCChannel::Intensity &&
                channel->colour() != QLCChannel::NoColour)
                item->setText(KColumnType, QLCChannel::colourToString(channel->colour()));
            else
                item->setText(KColumnType, QLCChannel::groupToString(channel->group()));

            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            if (m_mode == ConfigurationMode)
            {
                if (fxi->channelCanFade(c))
                    item->setCheckState(KColumnSelection, Qt::Checked);
                else
                    item->setCheckState(KColumnSelection, Qt::Unchecked);

                int bIdx = 1;

                if (forcedHTP.contains(int(c)))
                    bIdx = 0;
                else if (forcedLTP.contains(int(c)))
                    bIdx = 1;
                else if (channel->group() == QLCChannel::Intensity)
                    bIdx = 0;

                item->setData(KColumnBehaviour, PROP_BEHAVIOUR, bIdx);

                ChannelModifier *mod = fxi->channelModifier(c);
                setRowModifier(item, mod == NULL ? QString() : mod->name());
            }
            else
            {
                SceneValue scv(fxi->id(), c);
                if (m_channelsList.contains(scv))
                    item->setCheckState(KColumnSelection, Qt::Checked);
                else
                    item->setCheckState(KColumnSelection, Qt::Unchecked);
            }
            item->setText(KColumnID, QString::number(fxi->id()));
            item->setText(KColumnChIdx, QString::number(c));
        }
    }

    m_channelsTree->addTopLevelItems(topItems);
    foreach (QTreeWidgetItem *topItem, topItems)
        topItem->setExpanded(true);
    m_channelsTree->header()->resizeSections(QHeaderView::ResizeToContents);
}

void ChannelsSelection::setRowModifier(QTreeWidgetItem *item, const QString &name)
{
    /* The sizes the row's combo box and button will want, so the columns and
       the row are right before they exist, and nothing moves when they do. */
    if (!m_behaviourSize.isValid())
    {
        QComboBox combo(this);
        combo.addItems(QStringList() << "HTP" << "LTP");
        m_behaviourSize = combo.sizeHint();
    }
    auto size = m_modifierSizes.find(name);
    if (size == m_modifierSizes.end())
    {
        QPushButton button(name.isEmpty() ? QStringLiteral("…") : name, this);
        size = m_modifierSizes.insert(name, button.sizeHint());
    }

    item->setData(KColumnModifier, PROP_MODIFIER, name);
    item->setSizeHint(KColumnBehaviour, m_behaviourSize);
    item->setSizeHint(KColumnModifier, size.value());

    if (!m_widgetRows.contains(item))
        return;
    QPushButton *button = qobject_cast<QPushButton *>(m_channelsTree->itemWidget(item, KColumnModifier));
    if (button != NULL)
        button->setText(name.isEmpty() ? QStringLiteral("…") : name);
}

void ChannelsSelection::setRowBehaviour(QTreeWidgetItem *item, int idx)
{
    item->setData(KColumnBehaviour, PROP_BEHAVIOUR, idx);
    item->setData(KColumnBehaviour, PROP_CHANGED, true);

    if (!m_widgetRows.contains(item))
        return;
    QComboBox *combo = qobject_cast<QComboBox *>(m_channelsTree->itemWidget(item, KColumnBehaviour));
    if (combo != NULL)
    {
        const QSignalBlocker blocker(combo);
        combo->setCurrentIndex(idx);
        combo->setStyleSheet("QWidget {color:red}");
    }
}

void ChannelsSelection::addRowWidgets(QTreeWidgetItem *item)
{
    QComboBox *combo = new QComboBox();
    combo->addItem("HTP");
    combo->addItem("LTP");
    combo->setCurrentIndex(item->data(KColumnBehaviour, PROP_BEHAVIOUR).toInt());
    if (item->data(KColumnBehaviour, PROP_CHANGED).toBool())
        combo->setStyleSheet("QWidget {color:red}");
    combo->setProperty("treeItem", QVariant::fromValue((void *)item));
    m_channelsTree->setItemWidget(item, KColumnBehaviour, combo);

    const QString name = item->data(KColumnModifier, PROP_MODIFIER).toString();
    QPushButton *button = new QPushButton(name.isEmpty() ? QStringLiteral("…") : name);
    button->setProperty("treeItem", QVariant::fromValue((void *)item));
    m_channelsTree->setItemWidget(item, KColumnModifier, button);

    connect(combo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotComboChanged(int)));
    connect(button, SIGNAL(clicked()),
            this, SLOT(slotModifierButtonClicked()));
}

void ChannelsSelection::slotUpdateRowWidgets()
{
    // Placing a widget can lay the tree out again, which comes back here
    if (m_mode != ConfigurationMode || m_updatingRowWidgets)
        return;
    QScopedValueRollback<bool> updating(m_updatingRowWidgets, true);

    /* Look first, place after: a widget placed can ask for a new layout, and
       the next look would do it, once per row. */
    QSet<QTreeWidgetItem *> shown;
    const int bottom = m_channelsTree->viewport()->height();
    for (QTreeWidgetItem *item = m_channelsTree->itemAt(0, 0);
         item != NULL && m_channelsTree->visualItemRect(item).top() < bottom;
         item = m_channelsTree->itemBelow(item))
    {
        if (item->text(KColumnChIdx).isEmpty() == false)    // not a universe or a fixture
            shown.insert(item);
    }

    foreach (QTreeWidgetItem *item, shown)
    {
        if (!m_widgetRows.contains(item))
            addRowWidgets(item);
    }

    foreach (QTreeWidgetItem *item, m_widgetRows)
    {
        if (shown.contains(item))
            continue;
        QWidget *combo = m_channelsTree->itemWidget(item, KColumnBehaviour);
        QWidget *button = m_channelsTree->itemWidget(item, KColumnModifier);
        if ((combo != NULL && combo->hasFocus()) || (button != NULL && button->hasFocus()))
        {
            shown.insert(item); // the keyboard is on it: it stays
            continue;
        }
        // Gone at once: they are deleted a moment later
        if (combo != NULL)
            combo->hide();
        if (button != NULL)
            button->hide();
        m_channelsTree->removeItemWidget(item, KColumnBehaviour);
        m_channelsTree->removeItemWidget(item, KColumnModifier);
    }
    m_widgetRows = shown;
}

bool ChannelsSelection::eventFilter(QObject *obj, QEvent *event)
{
    const bool done = QDialog::eventFilter(obj, event);
    // The tree has its new size once this event is through
    if (obj == m_channelsTree->viewport()
        && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        QTimer::singleShot(0, this, SLOT(slotUpdateRowWidgets()));
    return done;
}

QList<QTreeWidgetItem *> ChannelsSelection::getSameChannels(QTreeWidgetItem *item)
{
    QList<QTreeWidgetItem *> sameChannelsList;
    Fixture *fixture = m_doc->fixture(item->text(KColumnID).toUInt());
    if (fixture == NULL)
        return sameChannelsList;

    const QLCFixtureDef *def = fixture->fixtureDef();
    if (def == NULL)
        return sameChannelsList;

    QString manufacturer = def->manufacturer();
    QString model = def->model();
    int chIdx = item->text(KColumnChIdx).toInt();

    qDebug() << "Manuf:" << manufacturer << ", model:" << model << ", ch:" << chIdx;

    for (int t = 0; t < m_channelsTree->topLevelItemCount(); t++)
    {
        QTreeWidgetItem *uniItem = m_channelsTree->topLevelItem(t);
        for (int f = 0; f < uniItem->childCount(); f++)
        {
            QTreeWidgetItem *fixItem = uniItem->child(f);
            quint32 fxID = fixItem->text(KColumnID).toUInt();
            Fixture *fxi = m_doc->fixture(fxID);
            if (fxi != NULL)
            {
                const QLCFixtureDef *tmpDef = fxi->fixtureDef();
                if (tmpDef != NULL)
                {
                    QString tmpManuf = tmpDef->manufacturer();
                    QString tmpModel = tmpDef->model();
                    if (tmpManuf == manufacturer && tmpModel == model)
                    {
                        QTreeWidgetItem* chItem = fixItem->child(chIdx);
                        if (chItem != NULL)
                            sameChannelsList.append(chItem);
                    }
                }
            }
        }
    }

    return sameChannelsList;
}

void ChannelsSelection::slotItemChecked(QTreeWidgetItem *item, int col)
{
    if (m_applyAllCheck->isChecked() == false || col != KColumnSelection ||
        item->text(KColumnID).isEmpty())
        return;

    m_channelsTree->blockSignals(true);

    Qt::CheckState enable = item->checkState(KColumnSelection);

    foreach (QTreeWidgetItem *chItem, getSameChannels(item))
        chItem->setCheckState(KColumnSelection, enable);

    m_channelsTree->blockSignals(false);
}

void ChannelsSelection::slotItemExpanded()
{
    /* Expand All says this once per row, from inside the tree's own layout:
       fit the columns once, when it is done. */
    m_expandedTimer.start();
}

void ChannelsSelection::slotFitToRows()
{
    m_channelsTree->header()->resizeSections(QHeaderView::ResizeToContents);
    slotUpdateRowWidgets();
}

void ChannelsSelection::slotComboChanged(int idx)
{
    QComboBox *combo = qobject_cast<QComboBox *>(sender());
    if (combo == NULL)
        return;

    QTreeWidgetItem *item = (QTreeWidgetItem *) combo->property("treeItem").value<void *>();
    setRowBehaviour(item, idx);
    if (m_applyAllCheck->isChecked() == true)
    {
        foreach (QTreeWidgetItem *chItem, getSameChannels(item))
            setRowBehaviour(chItem, idx);
    }
}

void ChannelsSelection::slotModifierButtonClicked()
{
    QPushButton *button = (QPushButton *)sender();
    if (button == NULL)
        return;

    ChannelModifierEditor cme(m_doc, button->text(), this);
    if (cme.exec() == QDialog::Rejected)
        return; // User pressed cancel

    ChannelModifier *modif = cme.selectedModifier();
    const QString name = modif == NULL ? QString() : modif->name();

    QTreeWidgetItem *item = (QTreeWidgetItem *) button->property("treeItem").value<void *>();
    setRowModifier(item, name);
    if (m_applyAllCheck->isChecked() == true)
    {
        foreach (QTreeWidgetItem *chItem, getSameChannels(item))
            setRowModifier(chItem, name);
    }
}

void ChannelsSelection::accept()
{
    QList<int> excludeList;
    QList<int> forcedHTPList;
    QList<int> forcedLTPList;
    m_channelsList.clear();

    for (int t = 0; t < m_channelsTree->topLevelItemCount(); t++)
    {
        QTreeWidgetItem *uniItem = m_channelsTree->topLevelItem(t);
        for (int f = 0; f < uniItem->childCount(); f++)
        {
            QTreeWidgetItem *fixItem = uniItem->child(f);
            quint32 fxID = fixItem->text(KColumnID).toUInt();
            Fixture *fxi = m_doc->fixture(fxID);
            if (fxi != NULL)
            {
                excludeList.clear();
                forcedHTPList.clear();
                forcedLTPList.clear();
                for (int c = 0; c < fixItem->childCount(); c++)
                {
                    QTreeWidgetItem *chanItem = fixItem->child(c);
                    const QLCChannel* channel = fxi->channel(c);

                    if (m_mode == ConfigurationMode)
                    {
                        if (chanItem->checkState(KColumnSelection) == Qt::Unchecked)
                            excludeList.append(c);

                        if (chanItem->data(KColumnBehaviour, PROP_BEHAVIOUR).toInt() == 0) // HTP
                        {
                            // do not force a channel that is already HTP by nature
                            if (channel->group() != QLCChannel::Intensity)
                                forcedHTPList.append(c);
                        }
                        else // LTP
                        {
                            // do not force a channel that is already LTP by nature
                            if (channel->group() == QLCChannel::Intensity)
                                forcedLTPList.append(c);
                        }
                        const QString name = chanItem->data(KColumnModifier, PROP_MODIFIER).toString();
                        ChannelModifier *mod = name.isEmpty() ? NULL : m_doc->modifiersCache()->modifier(name);
                        fxi->setChannelModifier((quint32)c, mod);
                    }
                    else
                    {
                        if (chanItem->checkState(KColumnSelection) == Qt::Checked)
                            m_channelsList.append(SceneValue(fxID, c));
                    }
                }
                if (m_mode == ConfigurationMode)
                {
                    fxi->setExcludeFadeChannels(excludeList);
                    m_doc->updateFixtureChannelCapabilities(fxi->id(), forcedHTPList, forcedLTPList);
                }
            }
        }
    }

    /* Close dialog */
    QDialog::accept();
}
