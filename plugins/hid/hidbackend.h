/*
  Q Light Controller Plus
  hidbackend.h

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

#ifndef HIDBACKEND_H
#define HIDBACKEND_H

#include <QList>
#include <QString>
#include <functional>

class HIDDevice;

/** One device the system lists, copied out of the listing (nothing in it
 *  points into the listing, which is freed once read). */
struct HIDFound
{
    QString path;
    unsigned short vendorId = 0;
    unsigned short productId = 0;
    unsigned short usagePage = 0;
    unsigned short usage = 0;
    unsigned short releaseNumber = 0;
    int interfaceNumber = -1;
    QString manufacturer;
    QString product;
    QString serial;
    /** A USB DMX interface (HIDDMXDevice); else a joystick. */
    bool dmx = false;
    /** The system entry it is, when the listing says (0: it does not):
     *  the same path with another one is a device that came back. */
    quint64 instance = 0;
    /** A test's only: a virtual pad made for it runs a reader thread that
     *  calls this on every read, standing for a call to the system (one
     *  that blocks is a pad that stopped answering while it is read). */
    std::function<void()> testRead;
};

/**
 * Whether a HID device's top-level usage (@p usagePage, @p usage: what the
 * Mac lists as its primary usage) is a game controller's: a joystick, game
 * pad, multi-axis controller or hat switch, all on the Generic Desktop page
 * (0x01). The usage number alone is not enough: a Mac's own sensors list
 * the same numbers on Apple's vendor pages (evoms, an Apple-silicon
 * MacBook Air, 2026-12-04: "als" 0xFF00/4, "als-temp" 0xFF00/5,
 * "devmotion6" 0xFF0C/5), and they are never a board.
 */
inline bool hidIsControllerUsage(unsigned short usagePage, unsigned short usage)
{
    if (usagePage != 0x01)      // kHIDPage_GenericDesktop
        return false;
    return usage == 0x04        // kHIDUsage_GD_Joystick
        || usage == 0x05        // kHIDUsage_GD_GamePad
        || usage == 0x08        // kHIDUsage_GD_MultiAxisController
        || usage == 0x39;       // kHIDUsage_GD_Hatswitch
}

/**
 * Where HIDPlugin finds and opens its devices -- the system's (hidapi and
 * each platform's joystick), or a test's. Neither call is ever made on the
 * GUI thread: a device that stops answering in the middle of being opened
 * (a pad switching USB mode) holds a worker thread, never the app.
 *
 * The plugin's own seam for tests (HIDPlugin::setTestBackend()); a test
 * keeps its backend alive until every open it started has returned.
 */
class HIDBackend
{
public:
    virtual ~HIDBackend() {}

    /** The devices that may be read now: joysticks and DMX interfaces
     *  only. On the plugin's scan thread, one call at a time; may block. */
    virtual QList<HIDFound> enumerate() = 0;

    /** @p found made and opened, or null when there is nothing to read
     *  there. On a thread of its own (a DMX interface: the scan thread);
     *  may block -- the plugin gives up waiting after its time limit, and
     *  takes the device if it comes later. The device is made with no
     *  parent, on the calling thread. @p virtualPad makes a pad with no
     *  hardware behind it (HIDVirtualPad), for a test's backend. */
    virtual HIDDevice *open(const HIDFound &found,
                            const std::function<HIDDevice *(const HIDFound &)> &virtualPad) = 0;
};

#endif
