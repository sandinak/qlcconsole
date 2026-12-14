/*
  Q Light Controller Plus
  gamepadlayout.cpp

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

#include <QStringList>

#include "gamepadlayout.h"

namespace GamepadLayout
{

namespace
{
// HID usage pages and usages used here (HID Usage Tables 1.4).
const quint32 kPageGenericDesktop = 0x01;
const quint32 kPageSimulation     = 0x02;
const quint32 kPageButton         = 0x09;
const quint32 kPageConsumer       = 0x0C;

const quint32 kGDX = 0x30, kGDY = 0x31, kGDZ = 0x32;
const quint32 kGDRx = 0x33, kGDRy = 0x34, kGDRz = 0x35;
const quint32 kGDHat = 0x39;
const quint32 kGDSystemMainMenu = 0x85;

const quint32 kSimAccelerator = 0xC4;
const quint32 kSimBrake       = 0xC5;

const quint32 kConsumerRecord = 0xB2;
const quint32 kConsumerACHome = 0x223;
const quint32 kConsumerACBack = 0x224;

struct ModelEntry
{
    quint16 productId;
    const char *name;
    Transport transport;   ///< what this ID means; UnknownTransport for USB-or-other
    Family family;         ///< NotXbox here = decide from the elements
};

/* Microsoft's product IDs (as SDL's and Linux's tables list them). Each
   Bluetooth firmware enumerates under its own ID, which is how the layout of
   one is told from another. */
const ModelEntry kModels[] =
{
    { 0x028E, "Xbox 360 Controller",                  Usb,         NotXbox },
    { 0x028F, "Xbox 360 Wireless Controller",         UnknownTransport, NotXbox },
    { 0x0719, "Xbox 360 Wireless Receiver",           Usb,         NotXbox },
    { 0x02D1, "Xbox One Controller",                  Usb,         XboxGip },
    { 0x02DD, "Xbox One Controller (2015)",           Usb,         XboxGip },
    { 0x02E3, "Xbox One Elite Controller",            Usb,         XboxGip },
    { 0x02EA, "Xbox One S Controller",                Usb,         XboxGip },
    { 0x0B00, "Xbox Elite Series 2 Controller",       Usb,         XboxGip },
    { 0x0B0A, "Xbox Adaptive Controller",             Usb,         XboxGip },
    { 0x0B12, "Xbox Series X|S Controller",           Usb,         XboxGip },
    { 0x02E0, "Xbox One S Controller (first Bluetooth firmware)", Bluetooth, XboxBtClassic },
    { 0x02FD, "Xbox One S Controller",                Bluetooth,   XboxBtModern },
    { 0x0B05, "Xbox Elite Series 2 Controller",       Bluetooth,   XboxBtModern },
    { 0x0B0C, "Xbox Adaptive Controller",             Bluetooth,   XboxBtModern },
    { 0x0B13, "Xbox Series X|S Controller",           BluetoothLE, XboxBtModern },
    { 0x0B20, "Xbox One S Controller",                BluetoothLE, XboxBtModern },
    { 0x0B21, "Xbox Adaptive Controller",             BluetoothLE, XboxBtModern },
    { 0x0B22, "Xbox Elite Series 2 Controller",       BluetoothLE, XboxBtModern },
};

/* Sony's (as SDL's table lists them): the same ID over USB and Bluetooth. */
const ModelEntry kSonyModels[] =
{
    { 0x05C4, "DualShock 4",                 UnknownTransport, PlayStation },
    { 0x09CC, "DualShock 4 (second model)",  UnknownTransport, PlayStation },
    { 0x0BA0, "DualShock 4 USB Wireless Adaptor", Usb,         PlayStation },
    { 0x0CE6, "DualSense",                   UnknownTransport, PlayStation },
    { 0x0DF2, "DualSense Edge",              UnknownTransport, PlayStation },
};

/* Valve's (as SDL's table lists them): what Steam Input shows. Their own
   element order (NotXbox) wherever a family is asked for; their kind is
   the Xbox one (deviceKind()). */
const ModelEntry kValveModels[] =
{
    { 0x1205, "Steam Deck",                  UnknownTransport, NotXbox },
    { 0x11FF, "Steam Virtual Gamepad",       UnknownTransport, NotXbox },
};

const ModelEntry *findModel(quint16 vendorId, quint16 productId)
{
    if (vendorId == kValveVendorId)
    {
        for (const ModelEntry &m : kValveModels)
            if (m.productId == productId)
                return &m;
        return nullptr;
    }
    if (vendorId == kSonyVendorId)
    {
        for (const ModelEntry &m : kSonyModels)
            if (m.productId == productId)
                return &m;
        return nullptr;
    }
    if (vendorId != kMicrosoftVendorId)
        return nullptr;
    for (const ModelEntry &m : kModels)
        if (m.productId == productId)
            return &m;
    return nullptr;
}

Mapping axis(int index) { Mapping m; m.kind = AxisElement; m.index = index; return m; }
Mapping button(int index) { Mapping m; m.kind = ButtonElement; m.index = index; return m; }
Mapping hat() { Mapping m; m.kind = HatElement; return m; }
}

Transport transportFromString(const QString &name)
{
    const QString n = name.trimmed().toLower();
    if (n == QLatin1String("usb"))
        return Usb;
    if (n.startsWith(QLatin1String("bluetooth")))
        return n.contains(QLatin1String("low energy")) || n.endsWith(QLatin1String(" le"))
               ? BluetoothLE : Bluetooth;
    return UnknownTransport;
}

Transport transportFromPath(const QString &path)
{
    // "<transport>_<vid>_<pid>_<location>": the transport is all but the last three fields.
    int cut = path.size();
    for (int field = 0; field < 3; ++field)
    {
        if (cut <= 0)
            return UnknownTransport;
        cut = path.lastIndexOf(QLatin1Char('_'), cut - 1);
    }
    if (cut <= 0)
        return UnknownTransport;
    return transportFromString(path.left(cut));
}

QString locationFromPath(const QString &path)
{
    // "<transport>_<vid>_<pid>_<location>", all three numbers hex.
    if (path.contains(QLatin1Char('/')) || path.contains(QLatin1Char('\\')))
        return QString();
    const QStringList f = path.split(QLatin1Char('_'));
    if (f.size() < 4)
        return QString();
    for (int i = f.size() - 3; i < f.size(); ++i)
    {
        bool ok = false;
        f.at(i).toUInt(&ok, 16);
        if (!ok)
            return QString();
    }
    const QString transport = QStringList(f.mid(0, f.size() - 3)).join(QLatin1Char('_')).trimmed();
    if (transport.isEmpty())
        return QString();
    return transport + QLatin1Char(' ') + f.last();
}

QString transportName(Transport transport)
{
    switch (transport)
    {
        case Usb:         return QStringLiteral("USB");
        case Bluetooth:   return QStringLiteral("Bluetooth");
        case BluetoothLE: return QStringLiteral("Bluetooth LE");
        case UnknownTransport: break;
    }
    return QStringLiteral("unknown connection");
}

QString modelName(quint16 vendorId, quint16 productId)
{
    const ModelEntry *m = findModel(vendorId, productId);
    return m != nullptr ? QString::fromLatin1(m->name) : QString();
}

Transport transportOfProduct(quint16 vendorId, quint16 productId)
{
    const ModelEntry *m = findModel(vendorId, productId);
    return m != nullptr ? m->transport : UnknownTransport;
}

QString deviceKind(quint16 vendorId, quint16 productId)
{
    if (isPlayStation(vendorId, productId))
    {
        const QString model = modelName(vendorId, productId);
        return model.startsWith(QLatin1String("DualSense")) ? QStringLiteral("dualsense")
                                                             : QStringLiteral("dualshock4");
    }
    if (vendorId == kMicrosoftVendorId)
        return QStringLiteral("xbox");
    // A Steam Deck, or a pad behind Steam Input: the Xbox layout.
    if (vendorId == kValveVendorId && findModel(vendorId, productId) != nullptr)
        return QStringLiteral("xbox");
    return QString();
}

bool isPlayStation(quint16 vendorId, quint16 productId)
{
    const ModelEntry *m = vendorId == kSonyVendorId ? findModel(vendorId, productId) : nullptr;
    return m != nullptr && m->family == PlayStation;
}

bool isGameControllerMirror(bool gcSynthetic, quint16 vendorId, quint16 productId,
                            const QString &product, const QString &transportProperty)
{
    if (gcSynthetic)
        return true;
    /* Without the property: the framework's copy is always the Xbox 360
       wired ID, named "GamePad-<n>", on no transport. A real 360 pad (a
       third-party driver) is on USB and named for itself. */
    return vendorId == kMicrosoftVendorId && productId == 0x028E
           && transportProperty.trimmed().isEmpty()
           && product.startsWith(QLatin1String("GamePad-"));
}

Family family(quint16 vendorId, quint16 productId, Transport transport,
              bool hasStandardElements, int maxButtonUsage, bool hasSimulationTriggers)
{
    Q_UNUSED(transport)
    if (isPlayStation(vendorId, productId))
        return PlayStation;
    if (vendorId != kMicrosoftVendorId)
        return NotXbox;
    const ModelEntry *m = findModel(vendorId, productId);
    /* The Xbox 360 pads need a third-party driver on a Mac, and it is that
       driver's layout they arrive in: keep their own order. */
    if (m != nullptr && m->family == NotXbox)
        return NotXbox;
    /* Apple's driver for the USB pads shows no standard element at all,
       only the vendor one carrying the GIP report. */
    if (!hasStandardElements)
        return XboxGip;
    if (m != nullptr && (m->family == XboxBtClassic || m->family == XboxBtModern))
        return m->family;
    /* A pad the table does not know (or a USB one showing standard
       elements): the later firmwares' gaps put Menu, the stick clicks and
       the Xbox button past Button 10, and they alone use Brake/Accelerator. */
    if (hasSimulationTriggers || maxButtonUsage > 10)
        return XboxBtModern;
    return XboxBtClassic;
}

QString familyName(Family family)
{
    switch (family)
    {
        case NotXbox:       return QStringLiteral("HID elements, in the order the device lists them");
        case XboxGip:       return QStringLiteral("Xbox USB report (GIP)");
        case XboxBtClassic: return QStringLiteral("Xbox Bluetooth layout (first firmware)");
        case XboxBtModern:  return QStringLiteral("Xbox Bluetooth layout");
        case PlayStation:   return QStringLiteral("PlayStation HID layout");
    }
    return QString();
}

Mapping mapElement(Family family, quint32 usagePage, quint32 usage)
{
    if (family == PlayStation)
    {
        if (usagePage == kPageGenericDesktop)
        {
            switch (usage)
            {
                case kGDX:   return axis(LeftX);
                case kGDY:   return axis(LeftY);
                case kGDZ:   return axis(RightX);
                case kGDRz:  return axis(RightY);
                case kGDRx:  return axis(LeftTrigger);
                case kGDRy:  return axis(RightTrigger);
                case kGDHat: return hat();
                default:     break;
            }
        }
        else if (usagePage == kPageButton)
        {
            /* L2/R2 (7, 8) are the triggers' digital half: the triggers
               are read from Rx/Ry, so they are not buttons here. */
            static const int ps[14] = { X, A, B, Y, LB, RB, -1, -1, View, Menu, LS, RS, Guide, Share };
            if (usage >= 1 && usage <= 14 && ps[usage - 1] >= 0)
                return button(ps[usage - 1]);
        }
        return Mapping();
    }
    if (family != XboxBtClassic && family != XboxBtModern)
        return Mapping();
    const bool modern = family == XboxBtModern;

    switch (usagePage)
    {
        case kPageGenericDesktop:
            switch (usage)
            {
                case kGDX:  return axis(LeftX);
                case kGDY:  return axis(LeftY);
                case kGDZ:  return axis(modern ? RightX : LeftTrigger);
                case kGDRz: return axis(modern ? RightY : RightTrigger);
                case kGDRx: return modern ? Mapping() : axis(RightX);
                case kGDRy: return modern ? Mapping() : axis(RightY);
                case kGDHat: return hat();
                case kGDSystemMainMenu: return button(Guide);
                default: break;
            }
            break;
        case kPageSimulation:
            // Only the later firmwares have them (family() tells them apart so).
            if (modern && usage == kSimBrake)
                return axis(LeftTrigger);
            if (modern && usage == kSimAccelerator)
                return axis(RightTrigger);
            break;
        case kPageButton:
            if (modern)
            {
                switch (usage)
                {
                    case 1:  return button(A);
                    case 2:  return button(B);
                    case 4:  return button(X);
                    case 5:  return button(Y);
                    case 7:  return button(LB);
                    case 8:  return button(RB);
                    case 11: return button(View);
                    case 12: return button(Menu);
                    case 13: return button(Guide);
                    case 14: return button(LS);
                    case 15: return button(RS);
                    default: break;
                }
            }
            else if (usage >= 1 && usage <= 10)
            {
                static const int classic[10] = { A, B, X, Y, LB, RB, View, Menu, LS, RS };
                return button(classic[usage - 1]);
            }
            break;
        case kPageConsumer:
            if (usage == kConsumerACHome)
                return button(Guide);
            if (usage == kConsumerACBack)
                return button(View);
            if (usage == kConsumerRecord)
                return button(Share);
            break;
        default:
            break;
    }
    return Mapping();
}

namespace
{
/* evdev codes (linux/input-event-codes.h), here so the tables build and are
   tested on any system. */
const quint16 kBtnSouth = 0x130, kBtnEast = 0x131, kBtnNorth = 0x133, kBtnWest = 0x134;
const quint16 kBtnTL = 0x136, kBtnTR = 0x137, kBtnSelect = 0x13a, kBtnStart = 0x13b;
const quint16 kBtnMode = 0x13c, kBtnThumbL = 0x13d, kBtnThumbR = 0x13e;
const quint16 kBtnTriggerHappy1 = 0x2c0;    // xpad's D-pad: left, right, up, down
const quint16 kAbsX = 0x00, kAbsY = 0x01, kAbsZ = 0x02, kAbsRx = 0x03, kAbsRy = 0x04;
const quint16 kAbsRz = 0x05, kAbsGas = 0x09, kAbsBrake = 0x0a;
const quint16 kAbsHat0X = 0x10, kAbsHat0Y = 0x11;
}

Mapping mapLinuxButton(bool playStation, quint16 code)
{
    switch (code)
    {
        case kBtnSouth: return button(A);
        case kBtnEast: return button(B);
        case kBtnNorth: return button(playStation ? Y : X);
        case kBtnWest: return button(playStation ? X : Y);
        case kBtnTL: return button(LB);
        case kBtnTR: return button(RB);
        case kBtnSelect: return button(View);
        case kBtnStart: return button(Menu);
        case kBtnMode: return button(Guide);
        case kBtnThumbL: return button(LS);
        case kBtnThumbR: return button(RS);
        case kBtnTriggerHappy1: return button(DpadLeft);
        case kBtnTriggerHappy1 + 1: return button(DpadRight);
        case kBtnTriggerHappy1 + 2: return button(DpadUp);
        case kBtnTriggerHappy1 + 3: return button(DpadDown);
        default: return Mapping();
    }
}

Mapping mapLinuxAxis(quint16 code, bool hasGasBrake)
{
    switch (code)
    {
        case kAbsX: return axis(LeftX);
        case kAbsY: return axis(LeftY);
        case kAbsRx: return axis(RightX);
        case kAbsRy: return axis(RightY);
        case kAbsZ: return axis(hasGasBrake ? RightX : LeftTrigger);
        case kAbsRz: return axis(hasGasBrake ? RightY : RightTrigger);
        case kAbsBrake: return axis(LeftTrigger);
        case kAbsGas: return axis(RightTrigger);
        case kAbsHat0X: case kAbsHat0Y: return hat();
        default: return Mapping();
    }
}

bool linuxHatToDpad(quint16 code, int value, bool dpad[4])
{
    if (code == kAbsHat0X)
    {
        dpad[2] = value < -16384;
        dpad[3] = value > 16384;
        return true;
    }
    if (code == kAbsHat0Y)
    {
        dpad[0] = value < -16384;
        dpad[1] = value > 16384;
        return true;
    }
    return false;
}

void hatToDpad(int value, int logicalMin, int logicalMax, bool dpad[4])
{
    dpad[0] = dpad[1] = dpad[2] = dpad[3] = false;
    const int dir = value - logicalMin;
    // Eight directions; a value outside them is the null state, centred.
    if (dir < 0 || dir > 7 || value > logicalMax)
        return;
    dpad[0] = dir == 7 || dir == 0 || dir == 1;   // up
    dpad[3] = dir >= 1 && dir <= 3;               // right
    dpad[1] = dir >= 3 && dir <= 5;               // down
    dpad[2] = dir >= 5 && dir <= 7;               // left
}

void centre(PadState *state)
{
    for (int a = 0; a < AxisCount; ++a)
        state->axes[a] = (a == LeftTrigger || a == RightTrigger) ? 0 : stickToByte(0);
    for (int b = 0; b < ButtonCount; ++b)
        state->buttons[b] = false;
    for (int t = 0; t < TouchCount; ++t)
        state->touch[t] = (t == Touch1Down || t == Touch2Down) ? 0 : 128;
}

void readTouch(float x, float y, int finger, PadState *state)
{
    if (state == nullptr || finger < 0 || finger > 1)
        return;
    uchar *t = state->touch + (finger == 0 ? Touch1X : Touch2X);
    // Exactly (0, 0) is the framework's "no finger".
    if (x == 0.0f && y == 0.0f)
    {
        t[2] = 0;
        return;
    }
    t[0] = uchar(qRound((qBound(-1.0f, x, 1.0f) + 1.0f) * 127.5f));
    t[1] = uchar(qRound((1.0f - qBound(-1.0f, y, 1.0f)) * 127.5f));
    t[2] = 255;
}

uchar stickToByte(int raw)
{
    /* Rounded, not cut down: cut down, the right half of a stick read a
       step short of the left (half throw 63 one way, 191 the other) and
       the follow spot went that much slower to one side. */
    const qint64 clamped = qBound(-32768, raw, 32767);
    return uchar(qMin<qint64>(255, ((clamped + 32768) * 255 + 32767) / 65535));
}

void readXInput(const XInputGamepad &pad, PadState *state)
{
    if (state == nullptr)
        return;
    const quint16 b = pad.buttons;
    state->buttons[A]  = b & XiA;
    state->buttons[B]  = b & XiB;
    state->buttons[X]  = b & XiX;
    state->buttons[Y]  = b & XiY;
    state->buttons[LB] = b & XiLeftShoulder;
    state->buttons[RB] = b & XiRightShoulder;
    state->buttons[View] = b & XiBack;
    state->buttons[Menu] = b & XiStart;
    state->buttons[LS] = b & XiLeftThumb;
    state->buttons[RS] = b & XiRightThumb;
    state->buttons[Guide] = b & XiGuide;
    state->buttons[DpadUp]    = b & XiDpadUp;
    state->buttons[DpadDown]  = b & XiDpadDown;
    state->buttons[DpadLeft]  = b & XiDpadLeft;
    state->buttons[DpadRight] = b & XiDpadRight;
    state->axes[LeftTrigger]  = pad.leftTrigger;
    state->axes[RightTrigger] = pad.rightTrigger;
    state->axes[LeftX]  = stickToByte(pad.thumbLX);
    // XInput has up positive; the profile (as HID) has up = 0.
    state->axes[LeftY]  = uchar(255 - stickToByte(pad.thumbLY));
    state->axes[RightX] = stickToByte(pad.thumbRX);
    state->axes[RightY] = uchar(255 - stickToByte(pad.thumbRY));
}

void readWinmmPlayStation(const WinmmJoystick &joy, PadState *state)
{
    if (state == nullptr)
        return;
    /* The HID button order (mapElement): L2/R2 (7, 8) are the triggers'
       digital half and left to the axes. */
    static const int ps[14] = { X, A, B, Y, LB, RB, -1, -1, View, Menu, LS, RS, Guide, Share };
    for (int i = 0; i < 14; ++i)
    {
        if (ps[i] >= 0)
            state->buttons[ps[i]] = joy.buttons & (1u << i);
    }
    state->axes[LeftX] = scaleToByte(int(qMin<quint32>(joy.x, 65535)), 0, 65535);
    state->axes[LeftY] = scaleToByte(int(qMin<quint32>(joy.y, 65535)), 0, 65535);
    state->axes[RightX] = scaleToByte(int(qMin<quint32>(joy.z, 65535)), 0, 65535);
    state->axes[RightY] = scaleToByte(int(qMin<quint32>(joy.r, 65535)), 0, 65535);
    state->axes[LeftTrigger] = scaleToByte(int(qMin<quint32>(joy.u, 65535)), 0, 65535);
    state->axes[RightTrigger] = scaleToByte(int(qMin<quint32>(joy.v, 65535)), 0, 65535);
    bool dpad[4] = { false, false, false, false };
    if (joy.pov < 36000)
        hatToDpad(int((joy.pov + 2250) % 36000 / 4500), 0, 7, dpad);
    state->buttons[DpadUp] = dpad[0];
    state->buttons[DpadDown] = dpad[1];
    state->buttons[DpadLeft] = dpad[2];
    state->buttons[DpadRight] = dpad[3];
}

uchar scaleToByte(int value, int min, int max)
{
    if (max <= min)
        return uchar(qBound(0, value, 255));
    const qint64 clamped = qBound(min, value, max);
    return uchar(((clamped - min) * 255) / (qint64(max) - min));
}

bool parseGipReport(const uchar *report, int length, PadState *state)
{
    if (report == nullptr || state == nullptr || length < 1)
        return false;

    /* The Xbox button has a report of its own (GIP command 0x07): its
       state is bit 0 of the first byte after the 4-byte header. */
    if (report[0] == 0x07)
    {
        if (length < 5)
            return false;
        state->buttons[Guide] = report[4] & 0x01;
        return true;
    }

    /* GIP input (command 0x20), as Linux's xpad reads it -- after the 4-byte
       header (command, flags, sequence, length):
         [4]     b2 Menu  b3 View  b4 A  b5 B  b6 X  b7 Y
         [5]     b0 Up  b1 Down  b2 Left  b3 Right  b4 LB  b5 RB  b6 LS  b7 RS
         [6-7]   LT  0..1023        [8-9]   RT  0..1023
         [10-11] LX  int16          [12-13] LY  int16, UP positive
         [14-15] RX  int16          [16-17] RY  int16, UP positive */
    if (report[0] != 0x20 || length < 18)
        return false;

    const uchar b4 = report[4];
    const uchar b5 = report[5];
    state->buttons[Menu] = b4 & 0x04;
    state->buttons[View] = b4 & 0x08;
    state->buttons[A]    = b4 & 0x10;
    state->buttons[B]    = b4 & 0x20;
    state->buttons[X]    = b4 & 0x40;
    state->buttons[Y]    = b4 & 0x80;
    state->buttons[DpadUp]    = b5 & 0x01;
    state->buttons[DpadDown]  = b5 & 0x02;
    state->buttons[DpadLeft]  = b5 & 0x04;
    state->buttons[DpadRight] = b5 & 0x08;
    state->buttons[LB] = b5 & 0x10;
    state->buttons[RB] = b5 & 0x20;
    state->buttons[LS] = b5 & 0x40;
    state->buttons[RS] = b5 & 0x80;

    auto u16 = [report](int i) { return int(report[i] | (report[i + 1] << 8)); };
    auto s16 = [report](int i) { return int(qint16(quint16(report[i] | (report[i + 1] << 8)))); };
    state->axes[LeftTrigger]  = scaleToByte(u16(6), 0, 1023);
    state->axes[RightTrigger] = scaleToByte(u16(8), 0, 1023);
    state->axes[LeftX]  = stickToByte(s16(10));
    // GIP has up positive; the profile (as HID) has up = 0.
    state->axes[LeftY]  = uchar(255 - stickToByte(s16(12)));
    state->axes[RightX] = stickToByte(s16(14));
    state->axes[RightY] = uchar(255 - stickToByte(s16(16)));
    return true;
}

QString axisName(int axis)
{
    static const char *names[AxisCount] = { "Left Stick X", "Left Stick Y", "Left Trigger",
                                            "Right Stick X", "Right Stick Y", "Right Trigger" };
    return axis >= 0 && axis < AxisCount ? QString::fromLatin1(names[axis]) : QString();
}

QString buttonName(int button)
{
    static const char *names[ButtonCount] = { "A", "B", "X", "Y", "LB", "RB", "View", "Menu",
                                              "Left Stick", "Right Stick", "Xbox",
                                              "D-pad Up", "D-pad Down", "D-pad Left",
                                              "D-pad Right", "Share" };
    return button >= 0 && button < ButtonCount ? QString::fromLatin1(names[button]) : QString();
}

QString axisRole(int axis)
{
    static const char *roles[AxisCount] = { "lx", "ly", "lt", "rx", "ry", "rt" };
    return axis >= 0 && axis < AxisCount ? QString::fromLatin1(roles[axis]) : QString();
}

QString buttonRole(int button)
{
    static const char *roles[ButtonCount] = { "a", "b", "x", "y", "lb", "rb", "back", "start",
                                              "ls", "rs", "guide", "dpad_up", "dpad_down",
                                              "dpad_left", "dpad_right", "" };
    static const char *touch[TouchCount] = { "touch_x", "touch_y", "touch_down",
                                             "touch2_x", "touch2_y", "touch2_down" };
    if (button >= ButtonCount && button < ButtonCount + TouchCount)
        return QString::fromLatin1(touch[button - ButtonCount]);
    return button >= 0 && button < ButtonCount ? QString::fromLatin1(roles[button]) : QString();
}

QString elementName(quint32 usagePage, quint32 usage)
{
    const QString hex = QStringLiteral("0x%1").arg(usage, 0, 16);
    switch (usagePage)
    {
        case kPageGenericDesktop:
            switch (usage)
            {
                case kGDX:  return QStringLiteral("X");
                case kGDY:  return QStringLiteral("Y");
                case kGDZ:  return QStringLiteral("Z");
                case kGDRx: return QStringLiteral("Rx");
                case kGDRy: return QStringLiteral("Ry");
                case kGDRz: return QStringLiteral("Rz");
                case 0x36:  return QStringLiteral("Slider");
                case 0x37:  return QStringLiteral("Dial");
                case 0x38:  return QStringLiteral("Wheel");
                case kGDHat: return QStringLiteral("Hat switch");
                case kGDSystemMainMenu: return QStringLiteral("System Main Menu");
                default:    return QStringLiteral("Generic Desktop %1").arg(hex);
            }
        case kPageSimulation:
            if (usage == kSimBrake)
                return QStringLiteral("Brake");
            if (usage == kSimAccelerator)
                return QStringLiteral("Accelerator");
            return QStringLiteral("Simulation %1").arg(hex);
        case kPageButton:
            return QStringLiteral("Button %1").arg(usage);
        case kPageConsumer:
            if (usage == kConsumerACHome)
                return QStringLiteral("Consumer %1 (AC Home)").arg(hex);
            if (usage == kConsumerACBack)
                return QStringLiteral("Consumer %1 (AC Back)").arg(hex);
            if (usage == kConsumerRecord)
                return QStringLiteral("Consumer %1 (Record)").arg(hex);
            return QStringLiteral("Consumer %1").arg(hex);
        default:
            break;
    }
    return QStringLiteral("Page 0x%1 usage %2").arg(usagePage, 0, 16).arg(hex);
}

QString extraButtonName(const QStringList &aliases, const QString &frameworkName,
                        int number, bool xbox)
{
    auto has = [&aliases](const QString &alias) {
        return aliases.contains(alias, Qt::CaseInsensitive);
    };
    /* The framework gives a back button two names: its place ("Back Left
       Button 0", macOS 14.4) and the Elite's paddle number ("Paddle 3"). An
       Xbox pad's are the Elite's P1-P4; any other pad's two are the back
       paddles a DualSense Edge calls its left and right back buttons. */
    if (xbox)
        for (int n = 1; n <= 4; ++n)
            if (has(QStringLiteral("Paddle %1").arg(n)))
                return QStringLiteral("P%1").arg(n);
    if (has(QStringLiteral("Left Paddle")) || has(QStringLiteral("Back Left Button 0")))
        return QStringLiteral("M1 (left paddle)");
    if (has(QStringLiteral("Right Paddle")) || has(QStringLiteral("Back Right Button 0")))
        return QStringLiteral("M2 (right paddle)");
    const QString own = frameworkName.trimmed();
    if (own.isEmpty())
        return QStringLiteral("Button %1").arg(number);
    return QStringLiteral("Button %1 (%2)").arg(number).arg(own);
}

}
