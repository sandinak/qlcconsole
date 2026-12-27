/*
  Q Light Controller
  win32midiinputdevice.h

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

#ifndef WIN32MIDIINPUTDEVICE_H
#define WIN32MIDIINPUTDEVICE_H

#include <Windows.h>
#include <QObject>
#include <atomic>

#include "midiinputdevice.h"

class Win32MidiInputDevice final : public MidiInputDevice
{
    Q_OBJECT

public:
    Win32MidiInputDevice(const QVariant& uid, const QString& name, UINT id, QObject* parent = 0);
    ~Win32MidiInputDevice();

    bool open();
    void close();
    bool isOpen() const;

    bool processMBC(int type);

    /** A SysEx buffer the driver has filled (MIM_LONGDATA): its bytes go
     *  to feedSysEx() and the buffer back to the driver, unless the
     *  device is closing (midiInReset() hands every buffer back empty). */
    void longDataReceived(HMIDIIN handle, MIDIHDR *header);

    /** SysEx buffers given to the driver: MIDI Show Control and MTC
     *  full frames are SysEx, and winmm delivers none without them. A
     *  message longer than one buffer goes on into the next. */
    static const int kSysExBuffers = 4;
    static const int kSysExBufferSize = 1024;

private:
    bool addSysExBuffers();
    void releaseSysExBuffers();

private:
    UINT m_id;
    HMIDIIN m_handle;
    QByteArray m_universe;
    uint m_mbc_counter;

    MIDIHDR m_sysExHeaders[kSysExBuffers];
    char m_sysExData[kSysExBuffers][kSysExBufferSize];
    int m_sysExPrepared;
    std::atomic<bool> m_closing;
};

#endif
