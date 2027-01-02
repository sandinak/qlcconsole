/*
  Q Light Controller
  inputoutputpatcheditor.h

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

#ifndef INPUTOUTPUTPATCHEDITOR_H
#define INPUTOUTPUTPATCHEDITOR_H

#include <QWidget>
#include <QSharedPointer>
#include <QVector>

#include "ui_inputoutputpatcheditor.h"

class QComboBox;
class QPushButton;
class InputOutputMap;
class AudioCapture;
class OutputPatch;
class InputPatch;
class Doc;

/** @addtogroup ui_io
 * @{
 */

class InputOutputPatchEditor final : public QWidget, public Ui_InputOutputPatchEditor
{
    Q_OBJECT
    Q_DISABLE_COPY(InputOutputPatchEditor)

    /********************************************************************
     * Initialization
     ********************************************************************/
public:
    InputOutputPatchEditor(QWidget* parent, quint32 universe, InputOutputMap* ioMap, Doc* doc);
    ~InputOutputPatchEditor();

signals:
    void mappingChanged();
    void audioInputDeviceChanged();

private:
    InputOutputMap* m_ioMap;
    Doc *m_doc;

    quint32 m_universe;

    QString m_currentInputPluginName;
    quint32 m_currentInput;
    QString m_currentOutputPluginName;
    quint32 m_currentOutput;
    QString m_currentProfileName;     // QLCInputProfile name (MIDI/OSC etc.)
    QString m_currentHidProfileName;  // HID device profile name
    QString m_currentFeedbackPluginName;
    quint32 m_currentFeedback;

    /************************************************************************
     * Mapping page
     ************************************************************************/
private:
    InputPatch* patch() const;
    QTreeWidgetItem* currentlyMappedItem() const;
    void setupMappingPage();
    void updateProfileColumnWidget(QTreeWidgetItem *item); // set/refresh profile cell for item
    void applyCurrentProfile();        // push current profile names to the patch
    bool isHidPlugin() const;          // true when m_currentInputPluginName is HID-style
    QString fullProfilePath(const QString& manufacturer, const QString& model) const;

public:
    /** New… beside the profile list (QLC+ 4's Add): edit a new input
     *  profile and save it in the user's profile folder. Its name, or
     *  empty when cancelled. */
    QString createInputProfile();
    /** Save a copy of @p edited to @p path (the user folder's
     *  Manufacturer-Model.qxi when empty), load it, and give it to this
     *  universe. Its name, or empty when it could not be saved. */
    QString addInputProfile(class QLCInputProfile *edited, const QString &path = QString());
    /** Delete… (QLC+ 4's Remove): the profile's file and the profile;
     *  a universe using it has none. @p ask: confirm first. */
    bool deleteInputProfile(const QString &name, bool ask);
private:

    QTreeWidgetItem *itemLookup(QString pluginName, QString devName);
    void fillMappingTree();
    QTreeWidgetItem* pluginItem(const QString& pluginName);
    void showPluginMappingError();
    /** The output radio and m_currentOutput* back to the real patch */
    void restoreOutputChecks();

private slots:
    void slotMapCurrentItemChanged(QTreeWidgetItem* item);
    void slotMapItemChanged(QTreeWidgetItem* item, int col);
    void slotConfigureInputClicked();
    void slotPluginConfigurationChanged(const QString& pluginName, bool success);
    void slotHotpluggingChanged(bool checked);

    /************************************************************************
     * Audio page
     ************************************************************************/
private:
    void initAudioTab();

private slots:
    void slotAudioDeviceItemChanged(QTreeWidgetItem* item, int col);
    void slotSampleRateIndexChanged(int index);
    void slotAudioChannelsChanged(int index);
    void slotAudioInputPreview(bool enable);
    void slotAudioUpdateLevel(const QVector<double> &spectrumBands, double maxMagnitude, quint32 power);

private:
    QWeakPointer<AudioCapture> m_inputCapture;
    /** Decaying peak for the input level meter, so percussive/intermittent audio
     *  (beats) visibly pulses the bar instead of flashing for a single frame. */
    int m_audioPeakLevel;
};

/** @} */

#endif /* INPUTOUTPUTPATCHEDITOR_H */
