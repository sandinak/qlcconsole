/*
  Q Light Controller Plus
  hidwindowsjoystick.cpp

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

#include <QDebug>
#include <QMutex>
#include <QMutexLocker>

#include "hidwindowsjoystick.h"

#define JOY_BUTTON_MASK(n) (1 << n)

/*****************************************************************************
 * XInput, loaded at run time
 *****************************************************************************/

namespace
{
/* XINPUT_STATE / XINPUT_GAMEPAD (xinput.h), declared here so the plugin
   needs neither the header nor an import library: xinput1_4.dll is part of
   Windows 8 and later, xinput9_1_0.dll of every Windows since Vista. */
struct XiGamepad
{
    WORD wButtons;
    BYTE bLeftTrigger;
    BYTE bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};
struct XiState
{
    DWORD dwPacketNumber;
    XiGamepad Gamepad;
};
typedef DWORD (WINAPI *XiGetState)(DWORD, XiState *);

const int kXiSlots = 4;

struct XInputApi
{
    XiGetState getState = nullptr;
    bool guide = false;     ///< getState is XInputGetStateEx: it has the guide bit

    /* Through void (*)(): GCC's sanctioned way between function types. */
    static XiGetState toGetState(FARPROC proc)
    {
        return reinterpret_cast<XiGetState>(reinterpret_cast<void (*)()>(proc));
    }

    XInputApi()
    {
        HMODULE lib = LoadLibraryW(L"xinput1_4.dll");
        if (lib != nullptr)
        {
            /* Ordinal 100: XInputGetStateEx, the same state with the guide
               button (0x0400) -- unlisted, but in every xinput1_4.dll. */
            getState = toGetState(GetProcAddress(lib, MAKEINTRESOURCEA(100)));
            guide = getState != nullptr;
            if (getState == nullptr)
                getState = toGetState(GetProcAddress(lib, "XInputGetState"));
        }
        if (getState == nullptr)
        {
            lib = LoadLibraryW(L"xinput9_1_0.dll");
            if (lib != nullptr)
                getState = toGetState(GetProcAddress(lib, "XInputGetState"));
        }
    }
};

const XInputApi &xinput()
{
    static const XInputApi api;
    return api;
}

bool slotConnected(int slot, XiState *state)
{
    XiState s;
    if (state == nullptr)
        state = &s;
    ZeroMemory(state, sizeof(XiState));
    return slot >= 0 && slot < kXiSlots && xinput().getState != nullptr
           && xinput().getState(DWORD(slot), state) == ERROR_SUCCESS;
}

/* Which XInput slots a pad of ours reads: two pads never share one. */
QMutex s_slotLock;
bool s_slotTaken[kXiSlots] = { false, false, false, false };
}

HIDWindowsJoystick::HIDWindowsJoystick(HIDPlugin *parent, quint32 line, hid_device_info *info)
    : HIDJsDevice(parent, line, info)
{
    GamepadLayout::centre(&m_state);
    init();
}

HIDWindowsJoystick::~HIDWindowsJoystick()
{
    /* Stop the reader before what it reads into goes (m_axesValues, its
       XInput slot): the base class would only stop it after these members
       are gone. It looks at m_running every 50 ms. */
    if (isRunning())
    {
        m_running = false;
        wait();
    }
    releaseSlot();
}

bool HIDWindowsJoystick::isXInputPath(const QString &path)
{
    return path.contains(QLatin1String("IG_"), Qt::CaseInsensitive);
}

int HIDWindowsJoystick::claimSlot()
{
    if (m_slot >= 0)
        return m_slot;
    /* XInput does not say which HID device a slot is: with one pad it is
       the one connected slot; with several, the lowest free one (the pad's
       ring lights its slot, 1-4). */
    QMutexLocker locker(&s_slotLock);
    for (int i = 0; i < kXiSlots; i++)
    {
        if (s_slotTaken[i] == false && slotConnected(i, nullptr))
        {
            s_slotTaken[i] = true;
            m_slot = i;
            break;
        }
    }
    return m_slot;
}

void HIDWindowsJoystick::releaseSlot()
{
    if (m_slot < 0)
        return;
    QMutexLocker locker(&s_slotLock);
    s_slotTaken[m_slot] = false;
    m_slot = -1;
}

bool HIDWindowsJoystick::isJoystick(unsigned short vid, unsigned short pid)
{
    JOYCAPS caps;
    JOYINFO joyInfo;

    for (UINT i = 0; i < joyGetNumDevs(); i++)
    {
        memset(&caps, 0, sizeof(JOYCAPS));

        MMRESULT error = joyGetDevCapsW(i, &caps, sizeof(JOYCAPS));
        if (error == JOYERR_NOERROR && vid == caps.wMid && pid == caps.wPid)
        {
            if (joyGetPos(i, & joyInfo) == JOYERR_NOERROR)
                return true;
        }
    }
    return false;
}

void HIDWindowsJoystick::init()
{
    m_info.dwFlags = JOY_RETURNALL;
    m_info.dwSize  = sizeof(m_info);
    m_buttonsMask = 0;

    QString devPath = path();

    if (isXInputPath(devPath) && xinput().getState != nullptr)
    {
        /* Every control in the stock profiles' layout: axes LX LY LT RX RY
           RT, buttons A..Share (gamepadlayout.h). */
        m_xinput = true;
        m_axesNumber = GamepadLayout::AxisCount;
        m_buttonsNumber = GamepadLayout::ButtonCount;
        m_windId = UINT(-1);
        qDebug() << "HID JS" << name() << "read through XInput"
                 << (xinput().guide ? "(with the guide button)" : "");
        return;
    }

    bool ok;
    unsigned short VID = devPath.mid(devPath.indexOf("vid_") + 4, 4).toUShort(&ok, 16);
    unsigned short PID = devPath.mid(devPath.indexOf("pid_") + 4, 4).toUShort(&ok, 16);

    for (UINT i = 0; i < joyGetNumDevs(); i++)
    {
        memset(&m_caps, 0, sizeof(m_caps));

        MMRESULT error = joyGetDevCapsW(i, &m_caps, sizeof(JOYCAPS));

        if (error == JOYERR_NOERROR && VID == m_caps.wMid && PID == m_caps.wPid)
        {
            /* A DualShock 4 / DualSense: into the stock profiles' layout,
               as on a Mac or Linux (GamepadLayout::readWinmmPlayStation()),
               when winmm gives it its six axes and the POV hat. */
            if (GamepadLayout::isPlayStation(VID, PID) && (m_caps.wCaps & JOYCAPS_HASV)
                && (m_caps.wCaps & JOYCAPS_HASPOV))
            {
                m_playStation = true;
                m_axesNumber = GamepadLayout::AxisCount;
                m_buttonsNumber = GamepadLayout::ButtonCount;
                m_windId = i;
                qDebug() << "HID JS" << name() << "read into the PlayStation layout";
                break;
            }
            /* Windows joystick drivers may provide any combination of
             * X,Y,Z,R,U,V,POV - not necessarily the first n of these.
             */
            if (m_caps.wCaps & JOYCAPS_HASV)
            {
                m_axesNumber = 6;
                //joy->min[ 7 ] = -1.0; joy->max[ 7 ] = 1.0;  /* POV Y */
                //joy->min[ 6 ] = -1.0; joy->max[ 6 ] = 1.0;  /* POV X */
            }
            else
                m_axesNumber = m_caps.wNumAxes;

            m_buttonsNumber = m_caps.wNumButtons;
            m_axesValues.fill(0, m_axesNumber);
            m_windId = i;
            break;
        }
        else
        {
            m_axesNumber = 0;
            m_buttonsNumber = 0;
            m_windId = -1;
        }
    }
}

bool HIDWindowsJoystick::readXInputEvent()
{
    if (claimSlot() < 0)
        return false;
    XiState xs;
    if (slotConnected(m_slot, &xs) == false)
    {
        /* Gone (switched off, unplugged): the slot stays this pad's --
           never another pad's presses read as this one's -- until the
           plugin's stale check drops it and a rescan makes it again. */
        return false;
    }
    m_seenSlot->store(m_slot);

    GamepadLayout::XInputGamepad pad;
    pad.buttons = xs.Gamepad.wButtons;
    if (xinput().guide == false)
        pad.buttons &= quint16(~GamepadLayout::XiGuide);
    pad.leftTrigger = xs.Gamepad.bLeftTrigger;
    pad.rightTrigger = xs.Gamepad.bRightTrigger;
    pad.thumbLX = xs.Gamepad.sThumbLX;
    pad.thumbLY = xs.Gamepad.sThumbLY;
    pad.thumbRX = xs.Gamepad.sThumbRX;
    pad.thumbRY = xs.Gamepad.sThumbRY;

    GamepadLayout::PadState now = m_state;
    GamepadLayout::readXInput(pad, &now);
    emitChanges(now);
    return true;
}

void HIDWindowsJoystick::emitChanges(const GamepadLayout::PadState &now)
{
    using namespace GamepadLayout;
    for (int a = 0; a < AxisCount; a++)
    {
        if (now.axes[a] != m_state.axes[a])
            emit valueChanged(deviceId(), m_line, quint32(a), now.axes[a]);
    }
    for (int b = 0; b < ButtonCount; b++)
    {
        if (now.buttons[b] != m_state.buttons[b])
            emit valueChanged(deviceId(), m_line, quint32(AxisCount + b),
                              now.buttons[b] ? UCHAR_MAX : 0);
    }
    m_state = now;
}

void HIDWindowsJoystick::run()
{
    /* XInput is polled: every 8 ms (a pad's own report rate), so a GO or
       the emergency stop is not held back; winmm as before. */
    const unsigned long interval = m_xinput ? 8 : 50;
    while (m_running == true)
    {
        readEvent();
        msleep(interval);
    }
}

bool HIDWindowsJoystick::isStale() const
{
    const std::function<bool()> probe = staleProbe();
    return probe ? probe() : false;
}

std::function<bool()> HIDWindowsJoystick::staleProbe() const
{
    if (m_xinput == false)
        return {};
    /* Only a pad read connected at least once: an XInput slot can come a
       moment after the HID listing has the pad. */
    std::shared_ptr<std::atomic<int>> seen = m_seenSlot;
    return [seen]() {
        const int slot = seen->load();
        return slot >= 0 && slotConnected(slot, nullptr) == false;
    };
}

QString HIDWindowsJoystick::connectionInfo() const
{
    if (m_xinput == false)
        return QString();
    const int slot = m_seenSlot->load();
    return slot >= 0 ? tr("XInput, player %1").arg(slot + 1) : tr("XInput");
}

bool HIDWindowsJoystick::readEvent()
{
    if (m_xinput)
        return readXInputEvent();

    MMRESULT status = joyGetPosEx(m_windId, &m_info);

    if (status != JOYERR_NOERROR)
        return false;

    if (m_playStation)
    {
        GamepadLayout::WinmmJoystick joy;
        joy.buttons = m_info.dwButtons;
        joy.x = m_info.dwXpos;
        joy.y = m_info.dwYpos;
        joy.z = m_info.dwZpos;
        joy.r = m_info.dwRpos;
        joy.u = m_info.dwUpos;
        joy.v = m_info.dwVpos;
        joy.pov = m_info.dwPOV;
        GamepadLayout::PadState now = m_state;
        GamepadLayout::readWinmmPlayStation(joy, &now);
        emitChanges(now);
        return true;
    }

    if (m_buttonsNumber)
    {
        for (int i = 0; i < m_buttonsNumber; ++i)
        {
            if ((m_info.dwButtons & JOY_BUTTON_MASK(i)) !=
                (m_buttonsMask & JOY_BUTTON_MASK(i)))
            {
                if (m_info.dwButtons & JOY_BUTTON_MASK(i))
                    emit valueChanged(deviceId(), m_line, m_axesNumber + i, 255);
                else
                    emit valueChanged(deviceId(), m_line, m_axesNumber + i, 0);
            }
        }
        m_buttonsMask = m_info.dwButtons;
    }

    if (m_axesNumber)
    {
        QList<DWORD> cmpVals;
        cmpVals.append(m_info.dwXpos);
        cmpVals.append(m_info.dwYpos);
        cmpVals.append(m_info.dwZpos);
        cmpVals.append(m_info.dwRpos);
        cmpVals.append(m_info.dwUpos);
        cmpVals.append(m_info.dwVpos);

        for (int i = 0; i < m_axesNumber; i++)
        {
            uchar val = SCALE(double(cmpVals.at(i)), double(0), double(USHRT_MAX),
                        double(0), double(UCHAR_MAX));
            if (val != (uchar)m_axesValues.at(i))
                emit valueChanged(deviceId(), m_line, i, val);
            m_axesValues[i] = val;
        }
    }
    return true;
}
