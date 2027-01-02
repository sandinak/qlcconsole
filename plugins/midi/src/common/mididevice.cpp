/*
  Q Light Controller
  mididevice.cpp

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

#include <QSettings>
#include "mididevice.h"
#include "midiprotocol.h"
#include <QDebug>

#define SETTINGS_MIDICHANNEL "midiplugin/%1/%2/midichannel"
#define SETTINGS_MODE "midiplugin/%1/%2/mode"
#define SETTINGS_INITMESSAGE "midiplugin/%1/%2/initmessage"

#define SETTINGS_MIDICHANNEL_OLD "midiplugin/%1/midichannel"
#define SETTINGS_MODE_OLD "midiplugin/%1/mode"
#define SETTINGS_INITMESSAGE_OLD "midiplugin/%1/initmessage"

#define NOTE_VELOCITY "Note Velocity"
#define CONTROL_CHANGE "Control Change"
#define PROGRAM_CHANGE "Program Change"

#define TYPE_INPUT "Input"
#define TYPE_OUTPUT "Output"

namespace {
    // Built-in fallback init-message templates for known devices, used only
    // when nothing has been saved yet for this device name (i.e. the very
    // first time QLC+ sees it on this machine) — so a board this fork
    // already ships a template for lights up correctly out of the box
    // instead of silently defaulting to no init message. Matched by a
    // case-insensitive substring of the device's enumerated port name (the
    // exact string varies a little by OS/driver), and only applied to
    // Output devices — an init/LED message is meaningless on an Input line.
    struct KnownDeviceDefault { const char *nameContains; const char *initTemplate; };
    const KnownDeviceDefault kKnownDeviceDefaults[] = {
        { "PMJ", "PMJ Black 1 idle lights" },
    };

    QString defaultInitTemplateFor(const QString &deviceName)
    {
        for (const auto &known : kKnownDeviceDefaults)
        {
            if (deviceName.contains(QString::fromLatin1(known.nameContains), Qt::CaseInsensitive))
                return QString::fromLatin1(known.initTemplate);
        }
        return QString();
    }
}


/****************************************************************************
 * Device Type
 ****************************************************************************/

MidiDevice::DeviceType MidiDevice::deviceType() const
{
    return m_deviceType;
}

QString MidiDevice::deviceTypeToString(MidiDevice::DeviceType deviceType)
{
    switch (deviceType)
    {
    default:
    case Input:
        return QString(TYPE_INPUT);
        break;
    case Output:
        return QString(TYPE_OUTPUT);
        break;
    }
}

/****************************************************************************
 * Initialization
 ****************************************************************************/

MidiDevice::MidiDevice(const QVariant& uid, const QString& name, DeviceType deviceType, QObject* parent)
    : QObject(parent)
    , m_deviceType(deviceType)
    , m_uid(uid)
    , m_name(name)
    , m_midiChannel(0)
    , m_mode(ControlChange)
    , m_sendNoteOff(true)
{
    loadSettings();
}

MidiDevice::~MidiDevice()
{
    saveSettings();
}

QVariant MidiDevice::uid() const
{
    return m_uid;
}

QString MidiDevice::name() const
{
    return m_name;
}

/****************************************************************************
 * MIDI Channel
 ****************************************************************************/

void MidiDevice::setMidiChannel(int channel)
{
    m_midiChannel = qBound(0, channel, MAX_MIDI_CHANNELS);     // (a show file's, too)
}

int MidiDevice::midiChannel() const
{
    return m_midiChannel;
}

/****************************************************************************
 * Mode
 ****************************************************************************/

void MidiDevice::setMode(MidiDevice::Mode mode)
{
    m_mode = mode;
}

MidiDevice::Mode MidiDevice::mode() const
{
    return m_mode;
}

QString MidiDevice::modeToString(Mode mode)
{
    switch (mode)
    {
    default:
    case ControlChange:
        return QString(CONTROL_CHANGE);
        break;
    case Note:
        return QString(NOTE_VELOCITY);
        break;
    case ProgramChange:
        return QString(PROGRAM_CHANGE);
        break;
    }
}

MidiDevice::Mode MidiDevice::stringToMode(const QString& mode)
{
   if (mode == QString(NOTE_VELOCITY))
       return Note;
   else if (mode == QString(PROGRAM_CHANGE))
       return ProgramChange;
   else
       return ControlChange;
}

/****************************************************************************
 * Send Note OFF
 ****************************************************************************/

void MidiDevice::setSendNoteOff(bool sendNoteOff)
{
    m_sendNoteOff = sendNoteOff;
}

bool MidiDevice::sendNoteOff() const
{
    return m_sendNoteOff;
}

/****************************************************************************
 * Midi template
 ****************************************************************************/

void MidiDevice::setMidiTemplateName(QString midiTemplateName)
{
    m_midiTemplateName = midiTemplateName;
}

QString MidiDevice::midiTemplateName() const
{
    return m_midiTemplateName;
}

/****************************************************************************
 * Private API
 ****************************************************************************/

void MidiDevice::loadSettings()
{
    QSettings settings;
    QString devType = deviceTypeToString(deviceType());

    QString key = QString(SETTINGS_MIDICHANNEL).arg(devType, name());
    QVariant value = settings.value(key);
    if (value.isValid() == false)
    {   // no value, try loading old-style setting
        key = QString(SETTINGS_MIDICHANNEL_OLD).arg(uid().toString());
        value = settings.value(key);
    }
    if (value.isValid() == true)
        setMidiChannel(value.toInt());
    else
        // No saved preference: inputs default to OMNI (accept every MIDI
        // channel) so a controller transmitting on any channel is heard out of
        // the box — the old channel-1-only default silently dropped everything
        // else. Outputs keep channel 1 (they must transmit on a concrete one).
        setMidiChannel(deviceType() == Input ? MAX_MIDI_CHANNELS : 0);

    key = QString(SETTINGS_MODE).arg(devType, name());
    value = settings.value(key);
    if (value.isValid() == false)
    {   // no value, try loading old-style setting
        key = QString(SETTINGS_MODE_OLD).arg(uid().toString());
        value = settings.value(key);
    }
    if (value.isValid() == true)
        setMode(stringToMode(value.toString()));
    else
        setMode(ControlChange);

    key = QString(SETTINGS_INITMESSAGE).arg(devType, name());
    value = settings.value(key);
    if (value.isValid() == false)
    {   // no value, try loading old-style setting
        key = QString(SETTINGS_INITMESSAGE_OLD).arg(uid().toString());
        value = settings.value(key);
    }
    if (value.isValid() == true)
        setMidiTemplateName(value.toString());
    else if (deviceType() == Output)
        setMidiTemplateName(defaultInitTemplateFor(name()));
    else
        setMidiTemplateName("");
}

void MidiDevice::saveSettings() const
{
    QSettings settings;
    QString devType = deviceTypeToString(deviceType());

    QString key = QString(SETTINGS_MIDICHANNEL).arg(devType, name());
    settings.setValue(key, midiChannel());

    key = QString(SETTINGS_MODE).arg(devType, name());
    settings.setValue(key, MidiDevice::modeToString(mode()));

    key = QString(SETTINGS_INITMESSAGE).arg(devType, name());
    settings.setValue(key, midiTemplateName());

    qDebug() << "[MIDI] Saving mididevice with template name: " << midiTemplateName();
}
