/*
  Q Light Controller
  inputoutputpatcheditor.cpp

  Copyright (C) Massimo Callegari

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
#include <QButtonGroup>
#include <QTreeWidget>
#include <QToolButton>
#include <QMessageBox>
#include <QFileDialog>
#include <QPushButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QSettings>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QVariant>
#include <QDebug>
#include <QFile>
#include <QDir>
#include <QFileInfo>

#include "qlcinputprofile.h"
#include "qlcioplugin.h"
#include "inputdevicenotices.h"
#include "qlcfile.h"

#include "sortmemory.h"
#include "inputoutputpatcheditor.h"
#include "inputprofileeditor.h"
#include "audioplugincache.h"
#include "inputoutputmap.h"
#include "patchundo.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "doc.h"

/* Plugin column structure */
#define KMapColumnPluginName    0
#define KMapColumnDeviceName    1
#define KMapColumnHasInput      2
#define KMapColumnHasOutput     3
#define KMapColumnHasFeedback   4
#define KMapColumnProfile       5   /* visible: combo+edit embedded widget */
#define KMapColumnInputLine     6   /* hidden data: input line number      */
#define KMapColumnOutputLine    7   /* hidden data: output line number     */

#define KAudioColumnDeviceName  0
#define KAudioColumnHasInput    1
#define KAudioColumnHasOutput   2
#define KAudioColumnPrivate     3

InputOutputPatchEditor::InputOutputPatchEditor(QWidget* parent, quint32 universe, InputOutputMap *ioMap, Doc *doc)
    : QWidget(parent)
    , m_ioMap(ioMap)
    , m_doc(doc)
    , m_universe(universe)
    , m_currentInputPluginName(KInputNone)
    , m_currentInput(QLCIOPlugin::invalidLine())
    , m_currentOutputPluginName(KOutputNone)
    , m_currentOutput(QLCIOPlugin::invalidLine())
    , m_currentProfileName(KInputNone)
    , m_currentFeedbackPluginName(KOutputNone)
    , m_currentFeedback(QLCIOPlugin::invalidLine())
    , m_audioPeakLevel(0)
{
    Q_ASSERT(universe < m_ioMap->universesCount());
    Q_ASSERT(ioMap != NULL);

    setupUi(this);

    m_infoBrowser->setOpenExternalLinks(true);
    m_infoBrowser->setFixedHeight(180);

    InputPatch* inputPatch = m_ioMap->inputPatch(universe);
    OutputPatch* outputPatch = m_ioMap->outputPatch(universe);
    OutputPatch* feedbackPatch = m_ioMap->feedbackPatch(universe);

    /* Copy these so they can be applied if the user cancels */
    if (inputPatch != NULL)
    {
        m_currentInputPluginName = inputPatch->pluginName();
        m_currentInput = inputPatch->input();
        m_currentProfileName = inputPatch->profileName();
        m_currentHidProfileName = inputPatch->hidProfileName();
    }

    if (outputPatch != NULL)
    {
        m_currentOutputPluginName = outputPatch->pluginName();
        m_currentOutput = outputPatch->output();
    }

    if (feedbackPatch != NULL)
    {
        m_currentFeedbackPluginName = feedbackPatch->pluginName();
        m_currentFeedback = feedbackPatch->output();
    }

    m_mapTree->setSortingEnabled(true);
    SortMemory::remember(m_mapTree, QStringLiteral("patchDevices"), KMapColumnPluginName);

    /* Setup UI controls */
    setupMappingPage();

    QSettings settings;
    QVariant var = settings.value(SETTINGS_HOTPLUG);
    if (var.isValid() && var.toBool() == true)
        m_hotplugButton->setChecked(true);

    connect(m_hotplugButton, SIGNAL(toggled(bool)),
            this, SLOT(slotHotpluggingChanged(bool)));

    initAudioTab();

    /* Listen to itemChanged() signals to catch check state changes */
    connect(m_audioMapTree, SIGNAL(itemChanged(QTreeWidgetItem*, int)),
            this, SLOT(slotAudioDeviceItemChanged(QTreeWidgetItem*, int)));
    connect(m_srateCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotSampleRateIndexChanged(int)));
    connect(m_chansCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotAudioChannelsChanged(int)));
    connect(m_audioPreviewButton, SIGNAL(toggled(bool)),
            this, SLOT(slotAudioInputPreview(bool)));

    /* Select the top-most "None" item */
    m_mapTree->setCurrentItem(m_mapTree->topLevelItem(0));

    /* Listen to plugin configuration changes */
    connect(m_ioMap, SIGNAL(pluginConfigurationChanged(const QString&, bool)),
            this, SLOT(slotPluginConfigurationChanged(const QString&, bool)));
}

InputOutputPatchEditor::~InputOutputPatchEditor()
{
    if (m_audioPreviewButton->isChecked())
        m_audioPreviewButton->setChecked(false);
}

/****************************************************************************
 * Mapping page
 ****************************************************************************/

InputPatch* InputOutputPatchEditor::patch() const
{
    InputPatch* p = m_ioMap->inputPatch(m_universe);
    Q_ASSERT(p != NULL);
    return p;
}

QTreeWidgetItem* InputOutputPatchEditor::currentlyMappedItem() const
{
    for (int i = 0; i < m_mapTree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* pluginItem = m_mapTree->topLevelItem(i);
        Q_ASSERT(pluginItem != NULL);

        if (pluginItem->text(KMapColumnPluginName) == patch()->pluginName())
        {
            QTreeWidgetItem* inputItem = pluginItem->child(patch()->input());
            return inputItem;
        }
    }

    return NULL;
}

void InputOutputPatchEditor::setupMappingPage()
{
    /* Fill the map tree with available plugins */
    fillMappingTree();

    /* Selection changes */
    connect(m_mapTree, SIGNAL(currentItemChanged(QTreeWidgetItem*, QTreeWidgetItem*)),
            this, SLOT(slotMapCurrentItemChanged(QTreeWidgetItem*)));

    /* Configure button */
    connect(m_configureButton, SIGNAL(clicked()),
            this, SLOT(slotConfigureInputClicked()));

    /* Double click acts as edit button click */
    connect(m_mapTree, SIGNAL(itemDoubleClicked(QTreeWidgetItem*,int)),
            this, SLOT(slotConfigureInputClicked()));

    /* Tree row 0 gets all stretch so the info browser stays at its fixed height */
    gridLayout_2->setRowStretch(0, 1);
}


bool InputOutputPatchEditor::isHidPlugin() const
{
    QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(m_currentInputPluginName);
    if (!plugin) return false;
    return !plugin->inputDeviceProfileNames(m_currentInput).isEmpty();
}

void InputOutputPatchEditor::updateProfileColumnWidget(QTreeWidgetItem *item)
{
    if (!item) return;

    /* Always clear first */
    m_mapTree->setItemWidget(item, KMapColumnProfile, nullptr);

    const bool hasInput = (item->checkState(KMapColumnHasInput) == Qt::Checked);
    const quint32 inputLine = item->text(KMapColumnInputLine).toUInt();

    if (!hasInput || inputLine == QLCIOPlugin::invalidLine())
        return;

    const QString pluginName = item->text(KMapColumnPluginName);
    QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(pluginName);
    if (!plugin) return;

    const QStringList hidNames = plugin->inputDeviceProfileNames(inputLine);
    const bool isHid = !hidNames.isEmpty();

    QWidget *cell = new QWidget();
    QHBoxLayout *lay = new QHBoxLayout(cell);
    lay->setContentsMargins(2, 1, 2, 1);
    lay->setSpacing(3);

    if (isHid)
    {
        QComboBox *combo = new QComboBox(cell);
        combo->addItem(tr("None"), QString());
        for (int i = 1; i < hidNames.size(); ++i)
            combo->addItem(hidNames[i], hidNames[i]);

        int idx = combo->findData(m_currentHidProfileName);
        combo->setCurrentIndex(idx >= 0 ? idx : 0);
        lay->addWidget(combo, 1);

        QPushButton *editBtn = new QPushButton(tr("Edit"), cell);
        editBtn->setEnabled(!m_currentHidProfileName.isEmpty());
        lay->addWidget(editBtn);

        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, combo, editBtn](int) {
            m_currentHidProfileName = combo->currentData().toString();
            editBtn->setEnabled(!m_currentHidProfileName.isEmpty());
            InputPatch *ip = m_ioMap->inputPatch(m_universe);
            if (ip) ip->setHidProfileName(m_currentHidProfileName);
            emit mappingChanged();
        });

        connect(editBtn, &QPushButton::clicked, this, [this, combo]() {
            const QString name = combo->currentData().toString();
            if (name.isEmpty()) return;
            QLCIOPlugin *p = m_doc->ioPluginCache()->plugin(m_currentInputPluginName);
            if (p) p->editDeviceProfile(m_currentInput, name, this);
        });
    }
    else
    {
        /* MIDI / OSC / etc.: QLCInputProfile */
        QComboBox *combo = new QComboBox(cell);
        combo->addItem(KInputNone, QString());
        const QStringList names = m_ioMap->profileNames();
        for (const QString &n : names)
            combo->addItem(n, n);

        const QString cur = (m_currentProfileName == KInputNone) ? QString() : m_currentProfileName;
        int idx = combo->findData(cur);
        combo->setCurrentIndex(idx >= 0 ? idx : 0);
        lay->addWidget(combo, 1);

        QPushButton *editBtn = new QPushButton(tr("Edit"), cell);
        editBtn->setObjectName(QStringLiteral("profileEdit"));
        editBtn->setEnabled(!cur.isEmpty());
        lay->addWidget(editBtn);
        /* QLC+ 4's Add and Remove, beside Edit: a new profile of your own
           (a controller nothing describes yet), and deleting one. */
        QPushButton *newBtn = new QPushButton(tr("New…"), cell);
        newBtn->setObjectName(QStringLiteral("profileNew"));
        newBtn->setToolTip(tr("Make a new input profile, for a controller none of these describes"));
        lay->addWidget(newBtn);
        QPushButton *deleteBtn = new QPushButton(tr("Delete"), cell);
        deleteBtn->setObjectName(QStringLiteral("profileDelete"));
        deleteBtn->setToolTip(tr("Delete the chosen input profile's file"));
        deleteBtn->setEnabled(!cur.isEmpty());
        lay->addWidget(deleteBtn);

        /* The list is filled again under an open dialog when a device comes
           or goes: this row, if it is still there. */
        const auto refresh = [this, row = QPersistentModelIndex(m_mapTree->indexFromItem(item))]() {
            if (QTreeWidgetItem *it = m_mapTree->itemFromIndex(row))
                updateProfileColumnWidget(it);
            else
                fillMappingTree();
        };
        connect(newBtn, &QPushButton::clicked, this, [this, refresh]() {
            if (createInputProfile().isEmpty() == false)
                refresh();
        });
        connect(deleteBtn, &QPushButton::clicked, this, [this, combo, refresh]() {
            const QString name = combo->currentData().toString();
            if (name.isEmpty() == false && deleteInputProfile(name, true))
                refresh();
        });

        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, combo, editBtn, deleteBtn](int) {
            const QString name = combo->currentData().toString();
            m_currentProfileName = name.isEmpty() ? KInputNone : name;
            editBtn->setEnabled(!name.isEmpty());
            deleteBtn->setEnabled(!name.isEmpty());
            if (m_ioMap->patchUndo() != NULL)
                m_ioMap->patchUndo()->capture(QList<quint32>() << m_universe,
                                              tr("change input profile on universe %1")
                                                  .arg(m_universe + 1));
            if (m_ioMap->setInputProfile(m_universe, m_currentProfileName) == false)
                showPluginMappingError();
            emit mappingChanged();
        });

        connect(editBtn, &QPushButton::clicked, this, [this, combo, refresh]() {
            const QString name = combo->currentData().toString();
            if (name.isEmpty()) return;
            QLCInputProfile *profile = m_ioMap->profile(name);
            if (!profile) return;
            InputProfileEditor ite(this, profile, m_ioMap);
            if (ite.exec() != QDialog::Accepted) return;
            profile = m_ioMap->profile(name);
            if (!profile) return;
            *profile = *ite.profile();
            if (!profile->saveXML(profile->path()))
                QMessageBox::warning(this, tr("Saving failed"),
                    tr("Unable to save %1").arg(profile->name()));
            refresh();
        });
    }

    m_mapTree->setItemWidget(item, KMapColumnProfile, cell);
}

void InputOutputPatchEditor::applyCurrentProfile()
{
    InputPatch *ip = m_ioMap->inputPatch(m_universe);
    if (!ip) return;

    if (isHidPlugin())
    {
        ip->setHidProfileName(m_currentHidProfileName);
    }
    else
    {
        if (m_ioMap->setInputProfile(m_universe, m_currentProfileName) == false)
            showPluginMappingError();
    }
}


QString InputOutputPatchEditor::createInputProfile()
{
    /* As QLC+ 4's Add: edit a new profile, then save it in the user's
       profile folder, asking before a file of the same name is replaced. */
    InputProfileEditor ite(this, NULL, m_ioMap);
    while (ite.exec() == QDialog::Accepted)
    {
        QString path = fullProfilePath(ite.profile()->manufacturer().remove(QChar(' ')),
                                       ite.profile()->model().remove(QChar(' ')));
        if (QFile::exists(path) == true)
        {
            const int r = QMessageBox::warning(this, tr("Existing Input Profile"),
                    tr("An input profile at %1 already exists. Do you wish to overwrite it?")
                        .arg(QDir::toNativeSeparators(path)),
                    QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
            if (r == QMessageBox::Cancel)
                continue;
            if (r == QMessageBox::No)
            {
                path = QFileDialog::getSaveFileName(this, tr("Save Input Profile"), path,
                                                    tr("Input Profiles (*%1)").arg(KExtInputProfile));
                if (path.isEmpty() == true)
                    continue;
            }
        }
        const QString name = addInputProfile(ite.profile(), path);
        if (name.isEmpty() == false)
            return name;
        QMessageBox::warning(this, tr("Saving failed"),
                             tr("Unable to save the profile to %1").arg(QDir::toNativeSeparators(path)));
    }
    return QString();
}

QString InputOutputPatchEditor::addInputProfile(QLCInputProfile *edited, const QString &path)
{
    if (edited == NULL)
        return QString();
    const QString file = path.isEmpty()
            ? fullProfilePath(edited->manufacturer().remove(QChar(' ')),
                              edited->model().remove(QChar(' ')))
            : path;
    QDir().mkpath(QFileInfo(file).absolutePath());
    QLCInputProfile *profile = edited->createCopy();
    if (profile->saveXML(file) == false)
    {
        delete profile;
        return QString();
    }
    const QString name = profile->name();
    // Replaced on disk: the one loaded goes too.
    if (m_ioMap->profile(name) != NULL)
        m_ioMap->removeProfile(name);
    m_ioMap->addProfile(profile);

    /* And this universe uses it, as a profile picked from the list would be */
    if (m_ioMap->patchUndo() != NULL)
        m_ioMap->patchUndo()->capture(QList<quint32>() << m_universe,
                                      tr("change input profile on universe %1").arg(m_universe + 1));
    m_currentProfileName = name;
    if (m_ioMap->inputPatch(m_universe) != NULL
            && m_ioMap->setInputProfile(m_universe, m_currentProfileName) == false)
        showPluginMappingError();
    emit mappingChanged();
    return name;
}

bool InputOutputPatchEditor::deleteInputProfile(const QString &name, bool ask)
{
    QLCInputProfile *profile = m_ioMap->profile(name);
    if (profile == NULL)
        return false;
    if (ask && QMessageBox::question(this, tr("Delete profile"),
                                     tr("Do you wish to permanently delete profile \"%1\"?").arg(name),
                                     QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes)
        return false;

    QFile file(profile->path());
    if (file.remove() == false)
    {
        if (ask)
            QMessageBox::warning(this, tr("File deletion failed"),
                                 tr("Unable to delete file %1").arg(file.errorString()));
        return false;
    }

    /* The universe that used it has none now. */
    if (m_currentProfileName == name)
    {
        m_currentProfileName = KInputNone;
        if (m_ioMap->inputPatch(m_universe) != NULL)
            m_ioMap->setInputProfile(m_universe, m_currentProfileName);
    }
    m_ioMap->removeProfile(name);
    emit mappingChanged();
    return true;
}

QString InputOutputPatchEditor::fullProfilePath(const QString& manufacturer,
                                                const QString& model) const
{
    QDir dir(InputOutputMap::userProfileDirectory());
    return QString("%1/%2-%3%4").arg(dir.absolutePath())
                                .arg(manufacturer).arg(model)
                                .arg(KExtInputProfile);
}

void InputOutputPatchEditor::fillMappingTree()
{
    /* Disable check state change tracking when the tree is filled */
    disconnect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
               this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));

    m_mapTree->clear();

    qDebug() << "[InputOutputPatchEditor] Fill tree for universe: " << m_universe;

    // Build a complete list of Input/Output plugins
    QStringList IOplugins = m_ioMap->inputPluginNames();
    foreach (QString out, m_ioMap->outputPluginNames())
        if (IOplugins.contains(out) == false)
            IOplugins.append(out);

    // cycle through available plugins
    foreach (QString pluginName, IOplugins)
    {
        QStringList inputs = m_ioMap->pluginInputs(pluginName);
        QStringList outputs = m_ioMap->pluginOutputs(pluginName);
        bool hasFeedback = m_ioMap->pluginSupportsFeedback(pluginName);
        QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(pluginName);
        int lineNumber = 1;

        // 1st case: this plugin has no input or output
        if (inputs.length() == 0 && outputs.length() == 0)
        {
            QTreeWidgetItem* pitem = new QTreeWidgetItem(m_mapTree);
            pitem->setText(KMapColumnPluginName, pluginName);
            pitem->setText(KMapColumnDeviceName, KInputNone);
            pitem->setText(KMapColumnInputLine, QString("%1").arg(QLCIOPlugin::invalidLine()));
            pitem->setText(KMapColumnOutputLine, QString("%1").arg(QLCIOPlugin::invalidLine()));
        }
        else
        {
            // 2nd case: plugin with an input and maybe an output
            for (quint32 inputId = 0; inputId < quint32(inputs.length()); inputId++)
            {
                quint32 uni = m_ioMap->inputMapping(pluginName, inputId);
                QString inputName = inputs.at(inputId);
                //qDebug() << "Plugin: " << pluginName << ", deviceName: " << inputName << ", input: " << inputId << ", universe:" << uni;

                if (uni == InputOutputMap::invalidUniverse() ||
                   (uni == m_universe || plugin->capabilities() & QLCIOPlugin::Infinite))
                {
                    QTreeWidgetItem* pitem = new QTreeWidgetItem(m_mapTree);
                    pitem->setText(KMapColumnPluginName, pluginName);
                    pitem->setText(KMapColumnDeviceName, QString("%1: %2").arg(lineNumber++).arg(inputName));
                    pitem->setFlags(pitem->flags() | Qt::ItemIsUserCheckable);
                    if (m_currentInputPluginName == pluginName && m_currentInput == inputId)
                        pitem->setCheckState(KMapColumnHasInput, Qt::Checked);
                    else
                        pitem->setCheckState(KMapColumnHasInput, Qt::Unchecked);
                    pitem->setTextAlignment(KMapColumnHasInput, Qt::AlignHCenter);
                    pitem->setText(KMapColumnInputLine, QString("%1").arg(inputId));
                    pitem->setText(KMapColumnOutputLine, QString("%1").arg(QLCIOPlugin::invalidLine()));

                    // check if this plugin has also an output
                    int outLine = outputs.indexOf(inputName);
                    if (outLine != -1)
                    {
                        quint32 outUni = m_ioMap->outputMapping(pluginName, outLine);
                        //qDebug() << "Device" << inputName << "has also an output on line" << outLine;

                        if (outUni == InputOutputMap::invalidUniverse() ||
                           (outUni == m_universe || plugin->capabilities() & QLCIOPlugin::Infinite))
                        {
                            if (m_currentOutputPluginName == pluginName && m_currentOutput == quint32(outLine))
                                pitem->setCheckState(KMapColumnHasOutput, Qt::Checked);
                            else
                                pitem->setCheckState(KMapColumnHasOutput, Qt::Unchecked);
                            pitem->setText(KMapColumnOutputLine, QString("%1").arg(outLine));
                            // add feedback
                            if (hasFeedback)
                            {
                                if (m_currentFeedbackPluginName == pluginName && m_currentFeedback == quint32(outLine))
                                    pitem->setCheckState(KMapColumnHasFeedback, Qt::Checked);
                                else
                                    pitem->setCheckState(KMapColumnHasFeedback, Qt::Unchecked);
                            }
                        }
                    }
                }
                else // input is mapped to different universe, let's check if outputs are available
                {
                    // check if this plugin has also an output
                    int outLine = outputs.indexOf(inputName);
                    if (outLine != -1)
                    {
                        quint32 outUni = m_ioMap->outputMapping(pluginName, outLine);
                        //qDebug() << "Device" << inputName << "has also an output on line" << outLine;

                        if (outUni == InputOutputMap::invalidUniverse() ||
                           (outUni == m_universe || plugin->capabilities() & QLCIOPlugin::Infinite))
                        {
                            qDebug() << "Plugin: " << pluginName << ", output: " << outLine << ", universe:" << outUni;
                            QTreeWidgetItem* pitem = new QTreeWidgetItem(m_mapTree);
                            pitem->setText(KMapColumnPluginName, pluginName);
                            pitem->setText(KMapColumnDeviceName, QString("%1: %2").arg(lineNumber++).arg(inputName));
                            pitem->setFlags(pitem->flags() | Qt::ItemIsUserCheckable);
                            if (m_currentOutputPluginName == pluginName && m_currentOutput == quint32(outLine))
                                pitem->setCheckState(KMapColumnHasOutput, Qt::Checked);
                            else
                                pitem->setCheckState(KMapColumnHasOutput, Qt::Unchecked);
                            // add feedback
                            if (hasFeedback)
                            {
                                if (m_currentFeedbackPluginName == pluginName && m_currentFeedback == quint32(outLine))
                                    pitem->setCheckState(KMapColumnHasFeedback, Qt::Checked);
                                else
                                    pitem->setCheckState(KMapColumnHasFeedback, Qt::Unchecked);
                            }
                            pitem->setText(KMapColumnOutputLine, QString("%1").arg(outLine));
                            pitem->setText(KMapColumnInputLine, QString("%1").arg(QLCIOPlugin::invalidLine()));
                        }
                    }
                }
            }
            // 3rd case: output only plugins
            for (quint32 outputId = 0; outputId < quint32(outputs.length()); outputId++)
            {
                QString outputName = outputs.at(outputId);
                if (inputs.contains(outputName) == false)
                {
                    quint32 outUni = m_ioMap->outputMapping(pluginName, outputId);
                    if (outUni == InputOutputMap::invalidUniverse() ||
                        (outUni == m_universe || plugin->capabilities() & QLCIOPlugin::Infinite))
                    {
                        //qDebug() << "Plugin: " << pluginName << ", deviceName: " << outputName << ", output: " << outputId << ", universe:" << outUni;
                        QTreeWidgetItem* pitem = new QTreeWidgetItem(m_mapTree);
                        pitem->setText(KMapColumnPluginName, pluginName);
                        pitem->setText(KMapColumnDeviceName, QString("%1: %2").arg(lineNumber++).arg(outputName));
                        pitem->setFlags(pitem->flags() | Qt::ItemIsUserCheckable);
                        if (m_currentOutputPluginName == pluginName && m_currentOutput == outputId)
                            pitem->setCheckState(KMapColumnHasOutput, Qt::Checked);
                        else
                            pitem->setCheckState(KMapColumnHasOutput, Qt::Unchecked);
                        // add feedback
                        if (hasFeedback)
                        {
                            if (m_currentFeedbackPluginName == pluginName && m_currentFeedback == outputId)
                                pitem->setCheckState(KMapColumnHasFeedback, Qt::Checked);
                            else
                                pitem->setCheckState(KMapColumnHasFeedback, Qt::Unchecked);
                        }
                        pitem->setText(KMapColumnOutputLine, QString("%1").arg(outputId));
                        pitem->setText(KMapColumnInputLine, QString("%1").arg(QLCIOPlugin::invalidLine()));
                    }
                }
            }
        }
    }

    m_mapTree->resizeColumnToContents(KMapColumnPluginName);
    m_mapTree->resizeColumnToContents(KMapColumnDeviceName);
    m_mapTree->setColumnWidth(KMapColumnProfile, 220);

    /* Restore profile column widget for any already-checked input (loaded from workspace) */
    QTreeWidgetItemIterator preIt(m_mapTree);
    while (*preIt)
    {
        if ((*preIt)->checkState(KMapColumnHasInput) == Qt::Checked)
            updateProfileColumnWidget(*preIt);
        ++preIt;
    }

    /* Enable check state change tracking after the tree has been filled */
    connect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
            this, SLOT(slotMapItemChanged(QTreeWidgetItem*,int)));
}

void InputOutputPatchEditor::slotMapCurrentItemChanged(QTreeWidgetItem* item)
{
    QString info;
    bool configurable;

    if (item == NULL)
    {
        info = m_ioMap->inputPluginStatus(QString(), 0);
        info += m_ioMap->outputPluginStatus(QString(), 0);
        configurable = false;
    }
    else
    {
        QString plugin;
        quint32 input;
        quint32 output;

        /* Input node selected */
        plugin = item->text(KMapColumnPluginName);
        input = item->text(KMapColumnInputLine).toUInt();
        output = item->text(KMapColumnOutputLine).toUInt();

        info = m_ioMap->pluginDescription(plugin);

        //if (input != QLCIOPlugin::invalidLine())
            info += m_ioMap->inputPluginStatus(plugin, input);
        //if (output != QLCIOPlugin::invalidLine())
            info += m_ioMap->outputPluginStatus(plugin, output);
        configurable = m_ioMap->canConfigurePlugin(plugin);
    }

    /* Display information for the selected plugin or input */
    m_infoBrowser->setText(info);

    /* Enable configuration if plugin supports it */
    m_configureButton->setEnabled(configurable);
}

void InputOutputPatchEditor::slotMapItemChanged(QTreeWidgetItem* item, int col)
{
    if (item == NULL)
        return;

    /* N1, F4 (outputpatch.h): an output this universe may not have is
       refused before anything changes -- no undo step for it. */
    if (col == KMapColumnHasOutput && item->checkState(col) == Qt::Checked && m_ioMap != NULL
        && item->checkState(KMapColumnHasFeedback) != Qt::Checked)
    {
        const QString refusal = m_ioMap->outputPatchRefusal(m_universe, item->text(KMapColumnPluginName),
                                                            item->text(KMapColumnOutputLine).toUInt());
        if (refusal.isEmpty() == false)
        {
            disconnect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
                       this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));
            restoreOutputChecks();
            connect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
                    this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));
            QMessageBox::warning(this, tr("Show only"), refusal);
            return;
        }
    }

    /* Phase R: a repatch that moves the controls the show has on this
       universe (the stop, the Grand Master, GO...) says what moves first;
       Cancel leaves the patch as it was. */
    if (col == KMapColumnHasInput && m_ioMap != NULL && m_doc != NULL)
    {
        QString device;
        if (item->checkState(col) == Qt::Checked)
        {
            const QStringList lines = m_ioMap->pluginInputs(item->text(KMapColumnPluginName));
            const int line = item->text(KMapColumnInputLine).toInt();
            device = line >= 0 && line < lines.count() ? lines.at(line) : item->text(KMapColumnPluginName);
        }
        if (InputDeviceNotices::confirmRepatch(this, m_doc, m_universe, device) == false)
        {
            disconnect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
                       this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));
            item->setCheckState(col, item->checkState(col) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
            connect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
                    this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));
            return;
        }
    }

    /* Held before the checkbox is acted on, so the Devices tab's undo can put
       this universe's patch back. The button lives on another tab, but the
       state it restores belongs to InputOutputMap -- wiring only some of the
       surfaces would be worse than wiring none, because an operator who has
       learned the button works will not check which tab they made the change
       on before relying on it. */
    if (m_ioMap != NULL && m_ioMap->patchUndo() != NULL)
        m_ioMap->patchUndo()->capture(QList<quint32>() << m_universe,
                                      tr("change patch on universe %1")
                                          .arg(m_universe + 1));

    /* Temporarily disable this signal to prevent an endless loop */
    disconnect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
               this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));

    if (item->checkState(col) == Qt::Checked)
    {
        /* Set all other items unchecked... */
        QTreeWidgetItemIterator it(m_mapTree);
        while ((*it) != NULL)
        {
            /* Don't touch the item that was just checked */
            if (*it != item && (*it)->checkState(col))
            {
                /* Set all the rest of the nodes unchecked */
                (*it)->setCheckState(col, Qt::Unchecked);
            }
            ++it;
        }
        if (col == KMapColumnHasInput)
        {
            /* Store the selected plugin name & input */
            m_currentInputPluginName = item->text(KMapColumnPluginName);
            m_currentInput = item->text(KMapColumnInputLine).toInt();

            /* Apply the patch immediately so that input data can be used in the
               input profile editor */
            if (m_ioMap->setInputPatch(m_universe, m_currentInputPluginName, "",
                                       m_currentInput, m_currentProfileName) == false)
                showPluginMappingError();

            /* Update profile column widget for this device row */
            updateProfileColumnWidget(item);
        }
        else if (col == KMapColumnHasOutput)
        {
            if (item->checkState(KMapColumnHasFeedback) == Qt::Checked)
            {
                item->setCheckState(KMapColumnHasOutput, Qt::Unchecked);
                QMessageBox::warning(this, tr("Error"),
                                     tr("Output line already assigned"));
            }
            else
            {
                /* Store the selected plugin name & line */
                m_currentOutputPluginName = item->text(KMapColumnPluginName);
                m_currentOutput = item->text(KMapColumnOutputLine).toUInt();

                /* Apply the patch immediately */
                if (m_ioMap->setOutputPatch(m_universe, m_currentOutputPluginName, "",
                                            m_currentOutput, false) == false)
                {
                    // N1, F4: refused (checked above; a race here is said too).
                    const QString refusal = m_ioMap->lastPatchRefusal();
                    if (refusal.isEmpty() == false)
                    {
                        restoreOutputChecks();
                        QMessageBox::warning(this, tr("Show only"), refusal);
                    }
                    else
                        showPluginMappingError();
                }
            }
        }
        else if (col == KMapColumnHasFeedback)
        {
            if (item->checkState(KMapColumnHasOutput) == Qt::Checked)
            {
                item->setCheckState(KMapColumnHasFeedback, Qt::Unchecked);
                QMessageBox::warning(this, tr("Error"),
                                     tr("Output line already assigned"));
            }
            else
            {
                m_currentFeedbackPluginName = item->text(KMapColumnPluginName);
                m_currentFeedback = item->text(KMapColumnOutputLine).toUInt();

                /* Apply the patch immediately */
                if (m_ioMap->setOutputPatch(m_universe, m_currentFeedbackPluginName, "",
                                            m_currentFeedback, true) == false)
                    showPluginMappingError();
            }
        }
    }
    else
    {
        /* Unchecked action. Set the patch to none */
        if (col == KMapColumnHasInput)
        {
            m_currentInputPluginName = KInputNone;
            m_currentInput = QLCIOPlugin::invalidLine();

            if (m_ioMap->setInputPatch(m_universe, m_currentInputPluginName, "", m_currentInput) == false)
                showPluginMappingError();
            updateProfileColumnWidget(item); // clears cell (unchecked path returns early)
        }
        else if (col == KMapColumnHasOutput)
        {
            m_currentOutputPluginName = KInputNone;
            m_currentOutput = QLCIOPlugin::invalidLine();

            /* Apply the patch immediately */
            if (m_ioMap->setOutputPatch(m_universe, m_currentOutputPluginName, "", m_currentOutput, false) == false)
                showPluginMappingError();
        }
        else if (col == KMapColumnHasFeedback)
        {
            m_currentFeedbackPluginName = KInputNone;
            m_currentFeedback = QLCIOPlugin::invalidLine();

            /* Apply the patch immediately */
            if (m_ioMap->setOutputPatch(m_universe, m_currentFeedbackPluginName, "", m_currentFeedback, true) == false)
                showPluginMappingError();
        }
    }

    slotMapCurrentItemChanged(item);

    /* Start listening to this signal once again */
    connect(m_mapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
            this, SLOT(slotMapItemChanged(QTreeWidgetItem*, int)));

    emit mappingChanged();
}

void InputOutputPatchEditor::slotConfigureInputClicked()
{
    QTreeWidgetItem* item;
    QString plugin;

    /* Find out the currently selected plugin */
    item = m_mapTree->currentItem();
    if (item == NULL)
        return;
    else
        plugin = item->text(KMapColumnPluginName);

    /* Configure the plugin. Changes in plugin outputs are handled with
       slotPluginConfigurationChanged(). */
    m_ioMap->configurePlugin(plugin);
}

void InputOutputPatchEditor::slotPluginConfigurationChanged(const QString& pluginName, bool success)
{
    if (success == false)
    {
        showPluginMappingError();
        return;
    }

    QTreeWidgetItem* item = pluginItem(pluginName);
    if (item == NULL)
        return;

    fillMappingTree();
}

void InputOutputPatchEditor::slotHotpluggingChanged(bool checked)
{
    QSettings settings;
    settings.setValue(SETTINGS_HOTPLUG, checked);
}

QTreeWidgetItem* InputOutputPatchEditor::pluginItem(const QString& pluginName)
{
    for (int i = 0; i < m_mapTree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* item = m_mapTree->topLevelItem(i);
        if (item->text(KMapColumnPluginName) == pluginName)
            return item;
    }

    return NULL;
}

void InputOutputPatchEditor::restoreOutputChecks()
{
    /* A refused output: this editor and the tree go back to the patch the
       universe really has. */
    OutputPatch *real = m_ioMap->outputPatch(m_universe);
    const bool open = real != NULL && real->isPatched();
    m_currentOutputPluginName = open ? real->pluginName() : KOutputNone;
    m_currentOutput = open ? real->output() : QLCIOPlugin::invalidLine();
    QTreeWidgetItemIterator rit(m_mapTree);
    for (; *rit != NULL; ++rit)
    {
        // Only the rows that have an output box.
        if ((*rit)->data(KMapColumnHasOutput, Qt::CheckStateRole).isValid() == false)
            continue;
        const bool mine = open && (*rit)->text(KMapColumnPluginName) == m_currentOutputPluginName
                          && (*rit)->text(KMapColumnOutputLine).toUInt() == m_currentOutput;
        const Qt::CheckState want = mine ? Qt::Checked : Qt::Unchecked;
        if ((*rit)->checkState(KMapColumnHasOutput) != want)
            (*rit)->setCheckState(KMapColumnHasOutput, want);
    }
}

void InputOutputPatchEditor::showPluginMappingError()
{
    QMessageBox::critical(this, tr("Error"),
                          tr("An error occurred while trying to open the selected device line.\n"
                             "This can be caused either by a wrong system configuration or "
                             "an unsupported input/output mode.\n"
                             "Please refer to the plugins documentation to troubleshoot this."),
                          QMessageBox::Close);
}

/****************************************************************************
 * Audio tree
 ****************************************************************************/

void InputOutputPatchEditor::initAudioTab()
{
    QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
    m_audioMapTree->clear();
    QSettings settings;
    QString inputName, outputName;
    bool inputFound = false, outputFound = false;

    QTreeWidgetItem* defItem = new QTreeWidgetItem(m_audioMapTree);
    defItem->setText(KAudioColumnDeviceName, tr("Default device"));
    defItem->setText(KAudioColumnPrivate, "__qlcplusdefault__");

    QVariant var = settings.value(SETTINGS_AUDIO_INPUT_DEVICE);
    if (var.isValid() == true)
        inputName = var.toString();

    var = settings.value(SETTINGS_AUDIO_OUTPUT_DEVICE);
    if (var.isValid() == true)
        outputName = var.toString();

    foreach (AudioDeviceInfo info, devList)
    {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_audioMapTree);
        item->setText(KAudioColumnDeviceName, info.deviceName);
        item->setText(KAudioColumnPrivate, info.privateName);

        if (info.capabilities & AUDIO_CAP_INPUT)
        {
            if (info.privateName == inputName)
            {
                item->setCheckState(KAudioColumnHasInput, Qt::Checked);
                inputFound = true;
            }
            else
                item->setCheckState(KAudioColumnHasInput, Qt::Unchecked);
        }
        if (info.capabilities & AUDIO_CAP_OUTPUT)
        {
            if (info.privateName == outputName)
            {
                item->setCheckState(KAudioColumnHasOutput, Qt::Checked);
                outputFound = true;
            }
            else
                item->setCheckState(KAudioColumnHasOutput, Qt::Unchecked);
        }
    }

    if (inputFound == true)
        defItem->setCheckState(KAudioColumnHasInput, Qt::Unchecked);
    else
        defItem->setCheckState(KAudioColumnHasInput, Qt::Checked);

    if (outputFound == true)
        defItem->setCheckState(KAudioColumnHasOutput, Qt::Unchecked);
    else
        defItem->setCheckState(KAudioColumnHasOutput, Qt::Checked);

    m_audioMapTree->resizeColumnToContents(KAudioColumnDeviceName);

    var = settings.value(SETTINGS_AUDIO_INPUT_SRATE);
    if (var.isValid())
    {
        int srate = var.toInt();
        for (int i = 0; i < m_srateCombo->count(); i++)
        {
            if (m_srateCombo->itemText(i).toInt() == srate)
            {
                m_srateCombo->blockSignals(true);
                m_srateCombo->setCurrentIndex(i);
                m_srateCombo->blockSignals(false);
                break;
            }
        }
    }

    var = settings.value(SETTINGS_AUDIO_INPUT_CHANNELS);
    if (var.isValid())
    {
        int channels = var.toInt();
        if (channels == 2)
        {
            m_chansCombo->blockSignals(true);
            m_chansCombo->setCurrentIndex(1);
            m_chansCombo->blockSignals(false);
        }
    }
}

void InputOutputPatchEditor::slotAudioDeviceItemChanged(QTreeWidgetItem *item, int col)
{
    if (item == NULL)
        return;

    /* Temporarily disable this signal to prevent an endless loop */
    disconnect(m_audioMapTree, SIGNAL(itemChanged(QTreeWidgetItem*, int)),
               this, SLOT(slotAudioDeviceItemChanged(QTreeWidgetItem*, int)));

    QSettings settings;

    if (item->checkState(col) == Qt::Checked)
    {
        /* Set all other items unchecked... */
        QTreeWidgetItemIterator it(m_audioMapTree);
        while ((*it) != NULL)
        {
            /* Don't touch the item that was just checked */
            if (*it != item && (*it)->checkState(col))
            {
                /* Set all the rest of the nodes unchecked */
                (*it)->setCheckState(col, Qt::Unchecked);
            }
            ++it;
        }

        if (col == KAudioColumnHasInput)
        {
            if (item == m_audioMapTree->topLevelItem(0))
                settings.remove(SETTINGS_AUDIO_INPUT_DEVICE);
            else
                settings.setValue(SETTINGS_AUDIO_INPUT_DEVICE, QVariant(item->text(KAudioColumnPrivate)));
            emit audioInputDeviceChanged();
        }
        else if (col == KAudioColumnHasOutput)
        {
            if (item == m_audioMapTree->topLevelItem(0))
                settings.remove(SETTINGS_AUDIO_OUTPUT_DEVICE);
            else
                settings.setValue(SETTINGS_AUDIO_OUTPUT_DEVICE, QVariant(item->text(KAudioColumnPrivate)));
        }
    }
    else
    {
        QTreeWidgetItem* defItem = m_audioMapTree->topLevelItem(0);

        if (col == KAudioColumnHasInput)
        {
            settings.remove(SETTINGS_AUDIO_INPUT_DEVICE);
            defItem->setCheckState(KAudioColumnHasInput, Qt::Checked);
            emit audioInputDeviceChanged();
        }
        else if (col == KAudioColumnHasOutput)
        {
            settings.remove(SETTINGS_AUDIO_OUTPUT_DEVICE);
            defItem->setCheckState(KAudioColumnHasOutput, Qt::Checked);
        }
    }

    /* Start listening to this signal once again */
    connect(m_audioMapTree, SIGNAL(itemChanged(QTreeWidgetItem*,int)),
            this, SLOT(slotAudioDeviceItemChanged(QTreeWidgetItem*,int)));
}

void InputOutputPatchEditor::slotSampleRateIndexChanged(int index)
{
    QSettings settings;
    int selectedRate = m_srateCombo->itemText(index).toInt();
    if (selectedRate == AUDIO_DEFAULT_SAMPLE_RATE)
        settings.remove(SETTINGS_AUDIO_INPUT_SRATE);
    else
        settings.setValue(SETTINGS_AUDIO_INPUT_SRATE, selectedRate);
    if (m_audioPreviewButton->isChecked())
        m_audioPreviewButton->setChecked(false);
    emit audioInputDeviceChanged();
}

void InputOutputPatchEditor::slotAudioChannelsChanged(int index)
{
    QSettings settings;
    int channels = (index == 0) ? 1: 2;
    if (channels == AUDIO_DEFAULT_CHANNELS)
        settings.remove(SETTINGS_AUDIO_INPUT_CHANNELS);
    else
        settings.setValue(SETTINGS_AUDIO_INPUT_CHANNELS, channels);
    if (m_audioPreviewButton->isChecked())
        m_audioPreviewButton->setChecked(false);
    emit audioInputDeviceChanged();
}

void InputOutputPatchEditor::slotAudioInputPreview(bool enable)
{
    if (enable == true)
    {
        const QSharedPointer<AudioCapture> capture(m_doc->audioInputCapture());
        m_inputCapture = capture;
        m_audioPeakLevel = 0;
        m_levelProgress->setValue(0);
        connect(capture.data(), &AudioCapture::dataProcessed,
                this, &InputOutputPatchEditor::slotAudioUpdateLevel);
        capture->registerBandsNumber(FREQ_SUBBANDS_DEFAULT_NUMBER);
    }
    else
    {
        // The one it was asked of, which goes when the input is changed
        const QSharedPointer<AudioCapture> capture = m_inputCapture.toStrongRef();
        m_inputCapture.clear();
        if (capture.isNull())
            return;
        capture->unregisterBandsNumber(FREQ_SUBBANDS_DEFAULT_NUMBER);
        disconnect(capture.data(), &AudioCapture::dataProcessed,
                   this, &InputOutputPatchEditor::slotAudioUpdateLevel);
    }
}

void InputOutputPatchEditor::slotAudioUpdateLevel(const QVector<double> &spectrumBands, double maxMagnitude, quint32 power)
{
    Q_UNUSED(spectrumBands)
    Q_UNUSED(maxMagnitude)

    // Decaying peak meter. The raw per-frame power spikes for a single ~20ms
    // frame on a beat and drops straight back to zero, so on percussive or
    // intermittent audio the bar just flickers imperceptibly (and sits at 0
    // between beats). Rise instantly to a new peak, then fall back gradually so
    // each beat visibly pulses the meter.
    m_audioPeakLevel = qMax(int(power), (m_audioPeakLevel * 7) / 8);
    m_levelProgress->setValue(qMin(m_audioPeakLevel, m_levelProgress->maximum()));
}
