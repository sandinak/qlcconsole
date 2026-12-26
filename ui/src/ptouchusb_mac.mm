/*
  Q Light Controller Plus - qlcconsole
  ptouchusb_mac.mm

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
#import <IOKit/IOKitLib.h>
#import <IOUSBHost/IOUSBHost.h>

#include "ptouchprinter.h"

/* The PT-P710BT's own USB interface (printer class): macOS sets the printer
   up and no driver claims it, so it opens without a print queue. */
namespace
{
const int kVendor = 0x04f9;         // Brother
const int kProduct = 0x20af;        // PT-P710BT
const int kEndpointOut = 0x02;
const int kEndpointIn = 0x81;
const int kPacket = 64;
const int kChunk = 4096;

/** The interface's service (to be released), or 0. */
io_service_t findInterface()
{
    // The dictionary goes to IOServiceGetMatchingService(), which releases it.
    CFMutableDictionaryRef matching =
        [IOUSBHostInterface createMatchingDictionaryWithVendorID:@(kVendor)
                                                       productID:@(kProduct)
                                                       bcdDevice:nil
                                                 interfaceNumber:@0
                                              configurationValue:@1
                                                  interfaceClass:nil
                                               interfaceSubclass:nil
                                               interfaceProtocol:nil
                                                           speed:nil
                                                  productIDArray:nil];
    // The null port is the default one; its name in the SDK is macOS 12 and later, and the app runs on older.
    return IOServiceGetMatchingService(MACH_PORT_NULL, matching);
}

class UsbLink final : public PTouch::Link
{
public:
    ~UsbLink() override
    {
        close();
    }

    bool open(QString *error) override
    {
        close();
        const io_service_t service = findInterface();
        if (service == IO_OBJECT_NULL)
        {
            *error = PTouch::tr("No P-touch CUBE Plus (PT-P710BT) found on USB. Check its cable and that it is on.");
            return false;
        }
        NSError *why = nil;
        m_interface = [[IOUSBHostInterface alloc] initWithIOService:service
                                                            options:IOUSBHostObjectInitOptionsNone
                                                              queue:nil
                                                              error:&why
                                                    interestHandler:nil];
        IOObjectRelease(service);
        if (m_interface != nil)
        {
            m_out = [m_interface copyPipeWithAddress:kEndpointOut error:&why];
            m_in = [m_interface copyPipeWithAddress:kEndpointIn error:&why];
        }
        if (m_interface == nil || m_out == nil || m_in == nil)
        {
            close();
            *error = PTouch::tr("The P-touch can't be opened: another program is using it. Quit P-touch Editor, then print again.");
            return false;
        }
        m_gone = false;
        return true;
    }

    bool write(const QByteArray &bytes) override
    {
        if (m_out == nil)
            return false;
        @autoreleasepool
        {
            for (int at = 0; at < bytes.size(); at += kChunk)
            {
                const int size = qMin(kChunk, int(bytes.size()) - at);
                NSMutableData *data = [NSMutableData dataWithBytes:bytes.constData() + at length:NSUInteger(size)];
                NSUInteger sent = 0;
                NSError *why = nil;
                if (![m_out sendIORequestWithData:data bytesTransferred:&sent completionTimeout:20 error:&why]
                    || sent != NSUInteger(size))
                {
                    note(why);
                    return false;
                }
            }
        }
        return true;
    }

    QByteArray read(int max, int ms) override
    {
        QByteArray out;
        if (!m_kept.isEmpty())
        {
            out = m_kept.left(max);
            m_kept.remove(0, out.size());
            return out;
        }
        if (m_in == nil)
            return out;
        @autoreleasepool
        {
            // A whole packet, whatever is asked: a shorter request overruns.
            NSMutableData *data = [NSMutableData dataWithLength:kPacket];
            NSUInteger got = 0;
            NSError *why = nil;
            const bool ok = [m_in sendIORequestWithData:data
                                       bytesTransferred:&got
                                      completionTimeout:qMax(0.05, ms / 1000.0)
                                                  error:&why];
            if (!ok)
            {
                note(why);
                if (why != nil && why.code == kIOUSBPipeStalledCode)
                    [m_in clearStallWithError:nil];
            }
            if (got > 0)
                m_kept = QByteArray(static_cast<const char *>(data.bytes), int(got));
            else if (ok)
                // An empty packet: it has nothing yet. Not a busy loop.
                [NSThread sleepForTimeInterval:qMin(0.05, ms / 1000.0)];
        }
        out = m_kept.left(max);
        m_kept.remove(0, out.size());
        return out;
    }

    bool isThere() override
    {
        return m_interface != nil && !m_gone;
    }

    void close() override
    {
        if (m_interface != nil)
            [m_interface destroy];
        m_in = nil;
        m_out = nil;
        m_interface = nil;
        m_kept.clear();
    }

private:
    static constexpr NSInteger kIOUSBPipeStalledCode = NSInteger(IOReturn(0xe0004051));

    void note(NSError *why)
    {
        if (why == nil)
            return;
        const NSInteger c = why.code;
        if (c == kIOReturnNoDevice || c == kIOReturnNotAttached || c == kIOReturnNotOpen
            || c == kIOReturnNotResponding || c == kIOReturnOffline)
            m_gone = true;
    }

    IOUSBHostInterface *m_interface = nil;
    IOUSBHostPipe *m_out = nil;
    IOUSBHostPipe *m_in = nil;
    QByteArray m_kept;
    bool m_gone = false;
};
}

PTouch::Link *ptouchUsbLink()
{
    return new UsbLink;
}

bool ptouchUsbConnected()
{
    const io_service_t service = findInterface();
    if (service == IO_OBJECT_NULL)
        return false;
    IOObjectRelease(service);
    return true;
}
