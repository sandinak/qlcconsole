/*
  Q Light Controller Plus
  gamepadlayout.h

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

#ifndef GAMEPADLAYOUT_H
#define GAMEPADLAYOUT_H

#include <QString>
#include <QStringList>
#include <QtGlobal>

/**
 * The Xbox family of controllers, as they reach a Mac, put onto ONE layout:
 * the one the Xbox profile (xbox.qxhid) names -- axes 0-5 are LX, LY, LT, RX,
 * RY, RT and buttons 0-15 are A, B, X, Y, LB, RB, View, Menu, LS, RS, Xbox,
 * D-pad up/down/left/right, Share. Every model and connection is read into
 * this order, so the profile's names and gamepad roles (and so Focus mode and
 * the follow spot) are right whichever pad it is and however it is connected.
 *
 * They do not all report the same way:
 *  - over USB, Apple's driver hands over the controller's own GIP input
 *    report (ID 0x20) -- parseGipReport();
 *  - an Xbox One S on its first Bluetooth firmware (product 02E0) is a plain
 *    HID gamepad: buttons 1-10 in a row, right stick on Rx/Ry, triggers on
 *    Z/Rz;
 *  - every later Bluetooth or Bluetooth LE firmware (One S updated, Series
 *    X|S, Elite Series 2, Adaptive) leaves gaps in the button numbers (A=1,
 *    B=2, X=4, Y=5, LB=7, RB=8, View=11, Menu=12, Xbox=13, LS=14, RS=15),
 *    puts the right stick on Z/Rz and the triggers on the Simulation page's
 *    Brake (LT) and Accelerator (RT), and may send View, Xbox and Share as
 *    Consumer-page keys instead.
 * Where Apple's GameController framework is available the plugin reads that
 * instead (it names every element itself); this is what it falls back to.
 *
 * Plain C++ on Qt Core: no IOKit, so the tables can be tested anywhere.
 */
namespace GamepadLayout
{
    const quint16 kMicrosoftVendorId = 0x045E;
    /** Sony: the DualShock 4 and DualSense (board Q139) are read into the
     *  same layout -- Cross is A, Circle B, Square X, Triangle Y, L1/R1
     *  the bumpers, Create (Share) View, Options Menu, PS the guide button,
     *  the touchpad click Share -- so every tool sees one pad. */
    const quint16 kSonyVendorId = 0x054C;
    /** Valve: Steam Input presents a Steam Deck's own controls, and any pad
     *  while Steam runs on Linux, as a Valve pad in the Xbox layout (A at the
     *  bottom, View / Menu, the bumpers): the Steam Deck controller (0x1205)
     *  and Steam's virtual gamepad (0x11FF). Read as "xbox", so a controller
     *  slot, the pad's Run role and the Focus scheme line up with it. */
    const quint16 kValveVendorId = 0x28DE;

    enum Axis { LeftX = 0, LeftY, LeftTrigger, RightX, RightY, RightTrigger, AxisCount };

    enum Button
    {
        A = 0, B, X, Y, LB, RB,
        View,       ///< "Back" in the profile
        Menu,       ///< "Start" in the profile
        LS, RS,
        Guide,      ///< the Xbox button
        DpadUp, DpadDown, DpadLeft, DpadRight,
        Share,      ///< Series X|S only; no gamepad role
        ButtonCount
    };

    /** A PlayStation pad's touchpad (board Q170), on the channels after the
     *  buttons -- ButtonCount + these -- so no profile index moves: each
     *  finger's place (0..255, 0 = left / top) and its touch (255 down).
     *  Only Apple's GameController framework reads them. */
    enum Touch { Touch1X = 0, Touch1Y, Touch1Down, Touch2X, Touch2Y, Touch2Down, TouchCount };

    enum Transport { UnknownTransport, Usb, Bluetooth, BluetoothLE };

    /** How a pad's reports are read into the layout. */
    enum Family
    {
        NotXbox,        ///< not a Microsoft pad: its elements in the order it lists them
        XboxGip,        ///< USB through Apple's driver: the GIP report 0x20
        XboxBtClassic,  ///< Xbox One S, first Bluetooth firmware
        XboxBtModern,   ///< every later Bluetooth / Bluetooth LE firmware
        /** A DualShock 4 or DualSense: through Apple's GameController
         *  framework (its light bar too), else its HID elements by usage. */
        PlayStation
    };

    /** A transport as IOKit names it ("USB", "Bluetooth", "Bluetooth Low
     *  Energy"...). */
    Transport transportFromString(const QString &name);
    /** The transport in a macOS hidapi path ("<transport>_<vid>_<pid>_<location>"). */
    Transport transportFromPath(const QString &path);
    /** Where a macOS hidapi path's device is plugged in: its transport and
     *  location ID, "USB 14200000" (the USB port; controller jobs tell two
     *  of one model apart by it). Empty for any other path. */
    QString locationFromPath(const QString &path);
    QString transportName(Transport transport);

    /** A Sony pad this layout knows (DualShock 4, DualSense). */
    bool isPlayStation(quint16 vendorId, quint16 productId);

    /**
     * macOS's own copy of a pad, not a pad: for every controller Apple's
     * GameController framework has, it publishes a second HID device of its
     * own for apps that read only HID -- "GamePad-1", Microsoft 045E:028E (an
     * Xbox 360 pad, _GCSyntheticDeviceType "Xbox360Controller") with
     * GCSyntheticDevice = Yes and no transport, whatever the real pad is (an
     * Xbox Series pad on USB, a DualSense). Listed, it was a second "Xbox"
     * controller fed by the same presses but read in its own element order
     * (the 360 report's: D-pad, Menu, View, the stick clicks, the bumpers,
     * Xbox, then A B X Y, and the triggers before the sticks), so its D-pad
     * Up was the profile's A, Menu its LB, a stick its trigger: a controller
     * slot that took it ran the show from the wrong buttons.
     *
     * @p gcSynthetic: the device's GCSyntheticDevice property is true.
     * @p transportProperty: its IOKit Transport ("" when it has none). The
     * IDs and name are the fallback for a macOS that drops the property.
     */
    bool isGameControllerMirror(bool gcSynthetic, quint16 vendorId, quint16 productId,
                                const QString &product, const QString &transportProperty);

    /** What kind of pad it is, for the names the tools give its controls
     *  (QLCIOPlugin::inputDeviceKind()): "dualsense", "dualshock4", "xbox";
     *  empty for anything else. */
    QString deviceKind(quint16 vendorId, quint16 productId);

    /** The model's name ("Xbox Series X|S"), empty for one not in the table. */
    QString modelName(quint16 vendorId, quint16 productId);
    /** The transport a product ID implies (each Bluetooth/BLE firmware has
     *  its own ID), UnknownTransport when it does not say. */
    Transport transportOfProduct(quint16 vendorId, quint16 productId);

    /** How to read this pad. @p hasStandardElements: IOKit found Generic
     *  Desktop axes or Button-page buttons on it (USB through Apple's driver
     *  shows only a vendor element). @p maxButtonUsage: the highest
     *  Button-page usage it has, @p hasSimulationTriggers: it has Brake or
     *  Accelerator -- they tell the Bluetooth firmwares apart for a product
     *  ID the table does not know. */
    Family family(quint16 vendorId, quint16 productId, Transport transport,
                  bool hasStandardElements, int maxButtonUsage = 0,
                  bool hasSimulationTriggers = false);
    QString familyName(Family family);

    enum ElementKind { Unmapped, AxisElement, ButtonElement, HatElement };
    struct Mapping
    {
        ElementKind kind = Unmapped;
        int index = -1;            ///< Axis or Button; -1 for a hat or nothing
    };

    /** Where HID element (@p usagePage, @p usage) goes on a pad of @p family
     *  (not NotXbox, which keeps its own order). A PlayStation pad's: buttons
     *  1-14 are Square, Cross, Circle, Triangle, L1, R1, L2, R2, Create,
     *  Options, L3, R3, PS, touchpad (L2/R2 also come as Rx/Ry, which are
     *  the triggers here); the right stick is Z/Rz. */
    Mapping mapElement(Family family, quint32 usagePage, quint32 usage);

    /**
     * A known pad (deviceKind() not empty) read through Linux's joystick
     * device (/dev/input/jsN), into this layout. The kernel's drivers --
     * xpad and hid-microsoft for Xbox pads, hid-playstation and hid-sony
     * for the DualShock 4 and DualSense -- give each control an evdev code,
     * which JSIOCGBTNMAP / JSIOCGAXMAP list in the joystick's own order;
     * that order differs between the drivers (a DualSense has L2/R2 as
     * buttons too, and its Triangle where an Xbox pad's X is), so the
     * codes are what is mapped:
     *  - buttons: South = A (Cross), East = B (Circle); North and West are
     *    X and Y on an Xbox pad (xpad reports X as BTN_X, which is
     *    BTN_NORTH) but Triangle (Y) and Square (X) on a PlayStation pad;
     *    TL/TR the bumpers, Select View (Create / Share), Start Menu
     *    (Options), Mode the guide (PS) button, ThumbL/R the stick clicks,
     *    TriggerHappy1-4 the D-pad (xpad's dpad_to_buttons). L2/R2 as
     *    buttons (TL2/TR2) are left out: they are the trigger axes.
     *  - axes: X/Y the left stick, Rx/Ry the right one, Z/Rz the triggers
     *    -- unless the pad has Gas/Brake (an Xbox pad over Bluetooth, read
     *    by hid-generic): then Z/Rz are the right stick and Brake/Gas the
     *    triggers. Hat0X/Hat0Y are the D-pad (a HatElement: see
     *    linuxHatToDpad()).
     * The touchpad is a separate input device on Linux and is not read.
     */
    Mapping mapLinuxButton(bool playStation, quint16 code);
    Mapping mapLinuxAxis(quint16 code, bool hasGasBrake);
    /** Linux hat axis code @p code (Hat0X / Hat0Y) at joystick value
     *  @p value (-32767..32767) as the D-pad's buttons: @p dpad[4] is up,
     *  down, left, right; only the pair this axis drives is written. False
     *  for any other axis. */
    bool linuxHatToDpad(quint16 code, int value, bool dpad[4]);

    /** The D-pad a hat switch's @p value says, as up/down/left/right. Eight
     *  directions from @p logicalMin, clockwise from up; anything else
     *  (the null state) is centred. */
    void hatToDpad(int value, int logicalMin, int logicalMax, bool dpad[4]);

    /** A pad's state in the layout: axes as the profile gets them (0..255;
     *  sticks centred at 127/128 with 0 = left / pushed UP; triggers 0 =
     *  released). */
    struct PadState
    {
        uchar axes[AxisCount];
        bool buttons[ButtonCount];
        uchar touch[TouchCount];
    };
    /** Sticks centred, triggers released, nothing pressed, no finger on
     *  the touchpad (its places in the middle). */
    void centre(PadState *state);

    /** A touchpad finger as Apple's GameController framework reports it
     *  (x, y -1..1, up positive), into @p state's finger @p finger (0 or
     *  1). The framework has no "finger down": a lifted finger reads
     *  exactly (0, 0) -- so that is a lift, and the place stays where the
     *  finger left it (no jump to the middle); a touch anywhere else, the
     *  middle's neighbours too, is down. */
    void readTouch(float x, float y, int finger, PadState *state);

    /** Read a GIP report as Apple's driver passes it (the report ID at
     *  [0]) into @p state: 0x20 is the controller's state (everything but
     *  the Xbox button), 0x07 the Xbox button alone. False, and @p state
     *  untouched, for anything else or a short report. */
    bool parseGipReport(const uchar *report, int length, PadState *state);

    /**
     * An Xbox pad's state as Windows' XInput gives it (XINPUT_GAMEPAD; the
     * fields copied as they are, so this header needs no Windows one).
     * Windows' older joystick API (winmm) put both triggers on ONE axis --
     * pulled together they cancel out -- and had no D-pad buttons, so the
     * emergency stop (LB + RB + LT + RT) could never be made there; XInput
     * reads each trigger and the D-pad on its own.
     */
    struct XInputGamepad
    {
        quint16 buttons = 0;       ///< XINPUT_GAMEPAD_* bits
        uchar leftTrigger = 0;     ///< 0..255
        uchar rightTrigger = 0;
        qint16 thumbLX = 0;        ///< -32768..32767, right positive
        qint16 thumbLY = 0;        ///< UP positive
        qint16 thumbRX = 0;
        qint16 thumbRY = 0;
    };
    /** XInput's button bits (xinput.h), and 0x0400: the guide button,
     *  which only XInput's unlisted XInputGetStateEx reports. */
    enum XInputButton : quint16
    {
        XiDpadUp = 0x0001, XiDpadDown = 0x0002, XiDpadLeft = 0x0004, XiDpadRight = 0x0008,
        XiStart = 0x0010, XiBack = 0x0020, XiLeftThumb = 0x0040, XiRightThumb = 0x0080,
        XiLeftShoulder = 0x0100, XiRightShoulder = 0x0200, XiGuide = 0x0400,
        XiA = 0x1000, XiB = 0x2000, XiX = 0x4000, XiY = 0x8000
    };
    /** @p pad into @p state: every axis and button of the layout but Share
     *  (and Guide unless the guide bit is set). */
    void readXInput(const XInputGamepad &pad, PadState *state);

    /**
     * A DualShock 4 or DualSense as Windows' joystick API (winmm, JOYINFOEX)
     * reads it -- Windows has no driver of its own for them, so they are
     * plain HID gamepads there: buttons 1-14 in the HID order mapElement()
     * names for PlayStation (Square, Cross, Circle, Triangle, L1, R1, L2,
     * R2, Create, Options, L3, R3, PS, touchpad), and the axes X Y Z Rz Rx
     * Ry as winmm's X Y Z R U V (left stick, right stick, L2, R2), 0..65535.
     * POV: hundredths of a degree clockwise from up, 0xFFFF centred.
     */
    struct WinmmJoystick
    {
        quint32 buttons = 0;       ///< bit 0 = button 1
        quint32 x = 32767, y = 32767, z = 32767, r = 32767;
        quint32 u = 0, v = 0;
        quint32 pov = 0xFFFF;
    };
    /** @p joy into @p state, as mapElement(PlayStation, ...) would. */
    void readWinmmPlayStation(const WinmmJoystick &joy, PadState *state);

    /** A signed 16-bit stick reading as 0..255 (-32768 = 0). */
    uchar stickToByte(int raw);
    /** @p value in @p min..@p max as 0..255. */
    uchar scaleToByte(int value, int min, int max);

    /** The profile's names and gamepad roles for the layout, for the
     *  Controller test window and the logs. */
    QString axisName(int axis);
    QString buttonName(int button);
    QString axisRole(int axis);
    /** A button's, and past ButtonCount the touchpad's (Touch). */
    QString buttonRole(int button);

    /** A HID element as a person can read it: "Button 4", "Rz", "Brake",
     *  "Hat switch", "Consumer 0x224 (AC Back)", "Page 0xff00 usage 0x20". */
    QString elementName(quint32 usagePage, quint32 usage);

    /**
     * A button the layout has no place for, as the Controller test lists
     * it, so a press of it is never dropped: a DualSense Edge's back
     * paddles, an Xbox Elite's paddles, any button a pad adds.
     * @p aliases: the names Apple's GameController framework gives the
     * element (GCControllerElement.aliases: "Back Left Button 0", "Left
     * Paddle", "Paddle 3"...); @p frameworkName: its localizedName, may be
     * empty; @p number: the button's number for one with no known name
     * (from 1); @p xbox: an Xbox pad (its paddles are P1-P4).
     *
     * "M1 (left paddle)" and "M2 (right paddle)" for the two back paddles
     * (a DualSense Edge's, or a clone's that sends them), "P1".."P4" for an
     * Elite's, else "Button N" -- with the framework's own name after it,
     * "Button 17 (Fn Button)", when it gives one. The Controller test
     * draws M1 and M2 on the picture once the pad sends one (it matches
     * these words).
     */
    QString extraButtonName(const QStringList &aliases, const QString &frameworkName,
                            int number, bool xbox);
}

#endif
