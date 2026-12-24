/*
  Q Light Controller Plus
  hidwindowsjoystick.h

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

#ifndef HIDWINDOWSJOYSTICK_H
#define HIDWINDOWSJOYSTICK_H

#include <windows.h>
#include <mmsystem.h>

#include <atomic>
#include <memory>

#include "hidjsdevice.h"
#include "gamepadlayout.h"

class HIDWindowsJoystick final : public HIDJsDevice
{
    Q_OBJECT
public:
    HIDWindowsJoystick(HIDPlugin *parent, quint32 line, hid_device_info *info);

    ~HIDWindowsJoystick() override;

    static bool isJoystick(unsigned short vid, unsigned short pid);

    /** An XInput pad: Windows lists it with "IG_" in its HID path (every
     *  Xbox pad, and any pad that speaks XInput). */
    static bool isXInputPath(const QString &path);

    /** @reimp */
    void init() override;

    /** @reimp */
    bool readEvent() override;

    /** @reimp: an XInput pad that was there and has gone. */
    bool isStale() const override;
    /** @reimp */
    std::function<bool()> staleProbe() const override;
    /** @reimp */
    QString connectionInfo() const override;

private:
    /** @reimp */
    void run() override;

    /** An XInput pad, read through XInput into the stock profiles' layout
     *  (GamepadLayout::readXInput()) as on a Mac or Linux: winmm put both
     *  triggers on one axis and had no D-pad. */
    bool readXInputEvent();
    void emitChanges(const GamepadLayout::PadState &now);
    /** The XInput slot (0-3) this pad is read from: the lowest connected
     *  one no other pad has. -1 while none is. */
    int claimSlot();
    void releaseSlot();

protected:
    JOYCAPS m_caps;
    JOYINFOEX m_info;
    UINT m_windId;
    DWORD m_buttonsMask;
    QByteArray m_axesValues;

    bool m_xinput = false;
    bool m_playStation = false;     ///< winmm, read into the layout
    int m_slot = -1;
    GamepadLayout::PadState m_state;
    /** It has been read connected: only then can it be stale (an XInput
     *  slot can lag the HID listing by a moment). Shared with staleProbe(). */
    std::shared_ptr<std::atomic<int>> m_seenSlot = std::make_shared<std::atomic<int>>(-1);
};

#endif // HIDWINDOWSJOYSTICK_H
