/*
  Q Light Controller
  midiplugin.h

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

#ifndef MIDIPLUGIN_H
#define MIDIPLUGIN_H

#define KExtMidiTemplate ".qxm" // 'Q'LC+ 'X'ml 'M'idi template

#include <QHash>
#include <QStringList>
#include <QList>
#include <QDir>

#include "qlcioplugin.h"
#include "miditemplate.h"

class ConfigureMIDIPlugin;
class MidiOutputDevice;
class MidiInputDevice;
class MidiEnumerator;
class MidiTemplate;
class QString;

#define MIDI_MIDICHANNEL "midichannel"
#define MIDI_MODE "mode"
#define MIDI_INITMESSAGE "initmessage"

class MidiPlugin final : public QLCIOPlugin
{
    Q_OBJECT
    Q_INTERFACES(QLCIOPlugin)
    Q_PLUGIN_METADATA(IID QLCIOPlugin_iid)

    friend class ConfigureMidiPlugin;

    /*************************************************************************
     * Initialization
     *************************************************************************/
public:
    /** @reimp */
    ~MidiPlugin() override;

    /** @reimp */
    void init() override;

    /** @reimp */
    QString name() const override;

    /** @reimp */
    int capabilities() const override;

    /** @reimp */
    QString pluginInfo() const override;

    /** @reimp The Rescan action in the connections view. Without this the
        base-class no-op runs and freshly plugged hardware never appears until
        the app is restarted or the plugin's own dialog is opened. */
    void rescan() override;

    /** @reimp A line here means a device is plugged in. */
    bool linesAreHardware() const override { return true; }


private:
    MidiEnumerator* m_enumerator;

    /*************************************************************************
     * Outputs
     *************************************************************************/
public:
    /** @reimp */
    bool openOutput(quint32 output, quint32 universe) override;

    /** @reimp */
    void closeOutput(quint32 output, quint32 universe) override;

    /** @reimp */
    QStringList outputs() override;

    /** @reimp */
    QString outputInfo(quint32 output) override;

    /** @reimp */
    void writeUniverse(quint32 universe, quint32 output, const QByteArray& data, bool dataChanged) override;

private:
    /** Get an output device by its output index */
    MidiOutputDevice* outputDevice(quint32 output) const;

    /*************************************************************************
     * Inputs
     *************************************************************************/
public:
    /** @reimp */
    bool openInput(quint32 input, quint32 universe) override;

    /** @reimp */
    void closeInput(quint32 input, quint32 universe) override;

    /** @reimp */
    QStringList inputs() override;

    /** @reimp */
    QString inputInfo(quint32 input) override;

    /** @reimp This computer's desk tells two ports of one name apart by it
     *  (board Q322): ALSA's sequencer address ("ALSA 20:0"). Empty on
     *  macOS (CoreMIDI's names are what a person sees, and the desk goes by
     *  them) and on Windows (a repeat's name carries its "2- " unit
     *  number: ControllerJobs::midiIdentityFor() reads it). */
    QString inputDeviceLocation(quint32 input) const override;
    /** @reimp The port's USB vendor:product ID, where the system says it. */
    QString inputUsbId(quint32 input) const override;

    /** @reimp */
    void sendFeedBack(quint32 universe, quint32 output, quint32 channel, uchar value, const QVariant &params) override;

    void sendSysEx(quint32 output, const QByteArray &data);

    /** @reimp: the SysEx (F0 ... F7) on the output, opened for the purpose
     *  when no universe has it open. */
    bool sendShowControl(quint32 output, const QByteArray &message,
                         const QString &address, quint16 port) override;

private:
    /** What @p dev sends reaches the plugin (@p on), or no longer does. */
    void connectInput(MidiInputDevice *dev, bool on);

    /** Get an output device by its output index */
    MidiInputDevice* inputDevice(quint32 input) const;

    /** Each input device told its line, its place in the list */
    void numberInputs();

    /** inputReadAtOnce() from each open input, on its own thread */
    QHash<MidiInputDevice *, QMetaObject::Connection> m_atOnce;

private slots:
    /** Catch MIDI input device valueChanged signals */
    void slotValueChanged(const QVariant& uid, ushort channel, uchar value);

    /** Catch MIDI input device Time Code signals */
    void slotMtcTimeChanged(const QVariant& uid, quint32 msPosition, uchar fps);
    void slotSysExReceived(const QVariant& uid, const QByteArray &sysEx);

    /*************************************************************************
     * Configuration
     *************************************************************************/
public:
    /** @reimp */
    void configure() override;

    /** @reimp */
    bool canConfigure() const override;

    /** @reimp */
    void setParameter(quint32 universe, quint32 line, Capability type, QString name, QVariant value) override;

    /*************************************************************************
     * Midi templates
     *************************************************************************/
public:
    QDir userMidiTemplateDirectory() const;

    QDir systemMidiTemplateDirectory() const;

    bool addMidiTemplate(MidiTemplate* templ);

    MidiTemplate* midiTemplate(QString name) const;

    void loadMidiTemplates(const QDir& dir);

    QList <MidiTemplate*> midiTemplates() const;

private:
    /** List that contains all available midi templates */
    QList <MidiTemplate*> m_midiTemplates;

    /********************************************************************
     * Hotplug
     ********************************************************************/
public slots:
    void slotDeviceAdded(uint vid, uint pid);
    void slotDeviceRemoved(uint vid, uint pid);
};

#endif
