/*
  Q Light Controller
  win32midiinputdevice.cpp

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

#include <QDebug>

#include "win32midiinputdevice.h"
#include "midiprotocol.h"

extern "C" {
static void CALLBACK MidiInProc(HMIDIIN hMidiIn, UINT wMsg,
                                DWORD_PTR dwInstance, DWORD_PTR dwParam1,
                                DWORD_PTR dwParam2)
{
    Q_UNUSED(dwParam2)
    Win32MidiInputDevice* self = (Win32MidiInputDevice*) dwInstance;
    Q_ASSERT(self != NULL);

    // SysEx (MIDI Show Control, MTC full frames): a buffer the driver filled.
    // A malformed one (MIM_LONGERROR) still goes back to the driver.
    if (wMsg == MIM_LONGDATA || wMsg == MIM_LONGERROR)
    {
        MIDIHDR *header = reinterpret_cast<MIDIHDR *>(dwParam1);
        if (wMsg == MIM_LONGERROR)
            header->dwBytesRecorded = 0;
        self->longDataReceived(hMidiIn, header);
        return;
    }

    if (wMsg == MIM_DATA)
    {
        BYTE cmd = dwParam1 & 0xFF;
        BYTE data1 = (dwParam1 & 0xFF00) >> 8;
        BYTE data2 = (dwParam1 & 0xFF0000) >> 16;

        // MIDI Time Code quarter-frame: assemble SMPTE position from data1.
        if (cmd == MIDI_TIME_CODE)
        {
            self->feedMTCQuarterFrame(data1);
            return;
        }

        if (cmd >= MIDI_BEAT_CLOCK && cmd <= MIDI_BEAT_STOP)
        {
            if (self->processMBC(cmd) == false)
                return;
        }
        if (MIDI_CMD(cmd) == MIDI_PROGRAM_CHANGE)
            data2 = 127;

        quint32 channel = 0;
        uchar value = 0;

        if (QLCMIDIProtocol::midiToInput(cmd, data1, data2,
            uchar(self->midiChannel()), &channel, &value) == true)
        {
            self->emitValueChanged(channel, value);
            // for MIDI beat clock signals,
            // generate a synthetic release event
            if (cmd >= MIDI_BEAT_CLOCK && cmd <= MIDI_BEAT_STOP)
                self->emitValueChanged(channel, 0);
        }
    }
}
}

Win32MidiInputDevice::Win32MidiInputDevice(const QVariant& uid, const QString& name, UINT id,
                                           QObject* parent)
    : MidiInputDevice(uid, name, parent)
    , m_id(id)
    , m_handle(NULL)
    , m_universe(MAX_MIDI_DMX_CHANNELS, char(0))
    , m_mbc_counter(UINT_MAX)
    , m_sysExPrepared(0)
    , m_closing(false)
{
    qDebug() << Q_FUNC_INFO;
    ZeroMemory(m_sysExHeaders, sizeof(m_sysExHeaders));
}

Win32MidiInputDevice::~Win32MidiInputDevice()
{
    qDebug() << Q_FUNC_INFO;
    // Its messages come to this object (MidiInProc) for as long as it is open.
    close();
}

bool Win32MidiInputDevice::open()
{
    qDebug() << Q_FUNC_INFO;

    if (m_handle != NULL)
        return false;

    MMRESULT result = midiInOpen(&m_handle, m_id, (DWORD_PTR) MidiInProc, (DWORD_PTR) this, CALLBACK_FUNCTION);
    if (result != MMSYSERR_NOERROR)
    {
        qWarning() << Q_FUNC_INFO << "Unable to open MIDI input device with id:" << m_id
                   << "name:" << name() << ":" << result;
        m_handle = NULL;
        return false;
    }

    m_closing = false;
    // Without SysEx buffers the device still gives notes, CCs and MTC
    // quarter frames: a failure here is told, not fatal.
    if (addSysExBuffers() == false)
        qWarning() << Q_FUNC_INFO << "No SysEx buffers on MIDI input" << name()
                   << ": MIDI Show Control and MTC full frames will not arrive";

    midiInStart(m_handle);
    return true;
}

bool Win32MidiInputDevice::addSysExBuffers()
{
    for (int i = 0; i < kSysExBuffers; i++)
    {
        MIDIHDR *header = &m_sysExHeaders[i];
        ZeroMemory(header, sizeof(MIDIHDR));
        header->lpData = m_sysExData[i];
        header->dwBufferLength = kSysExBufferSize;
        if (midiInPrepareHeader(m_handle, header, sizeof(MIDIHDR)) != MMSYSERR_NOERROR)
            return false;
        m_sysExPrepared = i + 1;
        if (midiInAddBuffer(m_handle, header, sizeof(MIDIHDR)) != MMSYSERR_NOERROR)
            return false;
    }
    return true;
}

void Win32MidiInputDevice::releaseSysExBuffers()
{
    for (int i = 0; i < m_sysExPrepared; i++)
    {
        MMRESULT result = midiInUnprepareHeader(m_handle, &m_sysExHeaders[i], sizeof(MIDIHDR));
        if (result != MMSYSERR_NOERROR)
            qWarning() << Q_FUNC_INFO << "Unable to release SysEx buffer" << i
                       << "of MIDI input" << name() << ":" << result;
    }
    m_sysExPrepared = 0;
}

void Win32MidiInputDevice::longDataReceived(HMIDIIN handle, MIDIHDR *header)
{
    if (header == NULL)
        return;
    if (header->dwBytesRecorded > 0)
        feedSysEx(reinterpret_cast<const uchar *>(header->lpData), int(header->dwBytesRecorded));
    // Back to the driver for the next message (as PortMidi and RtMidi do
    // from this callback); never while closing, when midiInReset() is
    // handing every buffer back.
    if (m_closing == false)
    {
        header->dwBytesRecorded = 0;
        midiInAddBuffer(handle, header, sizeof(MIDIHDR));
    }
}

void Win32MidiInputDevice::close()
{
    qDebug() << Q_FUNC_INFO;

    if (m_handle == NULL)
        return;

    m_closing = true;
    MMRESULT result = midiInStop(m_handle);
    if (result != MMSYSERR_NOERROR)
        qWarning() << Q_FUNC_INFO << "Unable to stop MIDI input with id:" << m_id
                   << "name:" << name() << ":" << result;

    // Every SysEx buffer back from the driver (as MIM_LONGDATA, empty),
    // then released: midiInClose() refuses while one is still queued.
    result = midiInReset(m_handle);
    if (result != MMSYSERR_NOERROR)
        qWarning() << Q_FUNC_INFO << "Unable to reset MIDI input with id:" << m_id
                   << "name:" << name() << ":" << result;
    releaseSysExBuffers();

    result = midiInClose(m_handle);
    if (result != MMSYSERR_NOERROR)
        qWarning() << Q_FUNC_INFO << "Unable to close MIDI input with id:" << m_id
                   << "name:" << name() << ":" << result;
    m_handle = NULL;
}

bool Win32MidiInputDevice::isOpen() const
{
    if (m_handle != NULL)
        return true;
    else
        return false;
}

bool Win32MidiInputDevice::processMBC(int type)
{
    if (type == MIDI_BEAT_START || type == MIDI_BEAT_STOP)
    {
        m_mbc_counter = 1;
        return true;
    }
    else if (type == MIDI_BEAT_CONTINUE)
    {
        return true;
    }
    else if (type == MIDI_BEAT_CLOCK)
    {
        if (m_mbc_counter == UINT_MAX)
        {
            m_mbc_counter = 1;
            return true;
        }
        m_mbc_counter++;
        if (m_mbc_counter == MIDI_BEAT_CLOCK_PPQ)
        {
            m_mbc_counter = 0;
            return true;
        }
    }
    return false;
}
