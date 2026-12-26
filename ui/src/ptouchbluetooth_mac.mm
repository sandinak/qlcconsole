/*
  Q Light Controller Plus - qlcconsole
  ptouchbluetooth_mac.mm

  Copyright (C) Branson Matheson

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

#import <Foundation/Foundation.h>
#import <IOBluetooth/IOBluetooth.h>

#include "ptouchprinter.h"

/* The PT-P710BT over Bluetooth, paired with this Mac. It has two serial
   channels: 1 is for iPhones and ignores print commands (it is the one the
   Mac's own serial port opens), 2 takes the same bytes as USB. */

namespace
{
const BluetoothRFCOMMChannelID kChannel = 2;
}

/** What comes in, on the run loop of the thread that opened the channel. */
@interface QlcPTouchChannel : NSObject <IOBluetoothRFCOMMChannelDelegate>
{
@public
    QByteArray m_in;
    bool m_closed;
}
@end

@implementation QlcPTouchChannel
- (void)rfcommChannelData:(IOBluetoothRFCOMMChannel *)rfcommChannel data:(void *)dataPointer length:(size_t)dataLength
{
    (void)rfcommChannel;
    m_in.append(static_cast<const char *>(dataPointer), qsizetype(dataLength));
}
- (void)rfcommChannelClosed:(IOBluetoothRFCOMMChannel *)rfcommChannel
{
    (void)rfcommChannel;
    m_closed = true;
}
@end

namespace
{
/** The paired printer, or nil. */
IOBluetoothDevice *pairedPrinter()
{
    // macOS ends a program that touches Bluetooth without saying why in its Info.plist (one run outside its bundle).
    if ([[NSBundle mainBundle] objectForInfoDictionaryKey:@"NSBluetoothAlwaysUsageDescription"] == nil)
        return nil;
    for (id d in [IOBluetoothDevice pairedDevices])
    {
        IOBluetoothDevice *device = d;
        if (device.name != nil && [device.name rangeOfString:@"PT-P710" options:NSCaseInsensitiveSearch].location != NSNotFound)
            return device;
    }
    return nil;
}

/** Everything on the job's own thread: the callbacks come while read() runs its loop. */
class BluetoothLink final : public PTouch::Link
{
public:
    ~BluetoothLink() override
    {
        close();
    }

    bool open(QString *error) override
    {
        close();
        @autoreleasepool
        {
            m_device = pairedPrinter();
            if (m_device == nil)
            {
                *error = PTouch::tr("No P-touch CUBE Plus (PT-P710BT) found. Connect it with its USB cable, "
                                    "or pair it in System Settings ▸ Bluetooth.");
                return false;
            }
            m_events = [[QlcPTouchChannel alloc] init];
            IOBluetoothRFCOMMChannel *channel = nil;
            IOReturn result = [m_device openConnection];
            if (result == kIOReturnSuccess)
                result = [m_device openRFCOMMChannelSync:&channel withChannelID:kChannel delegate:m_events];
            m_channel = channel;
            if (result != kIOReturnSuccess || m_channel == nil)
            {
                close();
                *error = PTouch::tr("The P-touch doesn't answer over Bluetooth. Check that it is on and near, "
                                    "and that no phone is connected to it, or use its USB cable.");
                return false;
            }
        }
        return true;
    }

    bool write(const QByteArray &bytes) override
    {
        if (!isThere())
            return false;
        QByteArray copy = bytes;        // writeSync takes it as not const
        const int size = qBound(1, int([m_channel getMTU]), 0xffff);
        for (int at = 0; at < copy.size(); at += size)
        {
            const int n = qMin(size, int(copy.size()) - at);
            if ([m_channel writeSync:copy.data() + at length:UInt16(n)] != kIOReturnSuccess)
                return false;
        }
        return true;
    }

    QByteArray read(int max, int ms) override
    {
        if (m_events == nil)
            return QByteArray();
        if (m_events->m_in.isEmpty())
        {
            @autoreleasepool
            {
                // Back at once when nothing is on this loop: not a busy one.
                if (CFRunLoopRunInMode(kCFRunLoopDefaultMode, ms / 1000.0, true) == kCFRunLoopRunFinished)
                    [NSThread sleepForTimeInterval:qMin(0.05, ms / 1000.0)];
            }
        }
        const QByteArray out = m_events->m_in.left(max);
        m_events->m_in.remove(0, out.size());
        return out;
    }

    bool isThere() override
    {
        return m_channel != nil && m_events != nil && !m_events->m_closed;
    }

    void close() override
    {
        // One device at a time: let go, so a phone can have it.
        if (m_channel != nil)
        {
            [m_channel setDelegate:nil];
            [m_channel closeChannel];
        }
        if (m_device != nil)
            [m_device closeConnection];
        m_channel = nil;
        m_device = nil;
        m_events = nil;
    }

private:
    IOBluetoothDevice *m_device = nil;
    IOBluetoothRFCOMMChannel *m_channel = nil;
    QlcPTouchChannel *m_events = nil;
};
}

PTouch::Link *ptouchBluetoothLink()
{
    return new BluetoothLink;
}

bool ptouchBluetoothPaired()
{
    return pairedPrinter() != nil;
}
