/*
  Q Light Controller Plus
  fixtureeditorlink_mac.mm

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

#import <AppKit/AppKit.h>

#include <QGuiApplication>

/** Put another program in front. From macOS 14 the one in front has to give
 *  way first: a program that only asks for itself stays behind. */
void fixtureEditorComeForward(qint64 pid)
{
    // Off screen (the tests) there is no front to give away.
    if (QGuiApplication::platformName() != QLatin1String("cocoa"))
        return;
    NSRunningApplication *editor = [NSRunningApplication runningApplicationWithProcessIdentifier:pid_t(pid)];
    if (editor == nil)
        return;
#if defined(__MAC_14_0) && __MAC_OS_X_VERSION_MAX_ALLOWED >= __MAC_14_0
    if (@available(macOS 14.0, *))
    {
        [NSApp yieldActivationToApplication:editor];
        [editor activateFromApplication:[NSRunningApplication currentApplication] options:0];
        return;
    }
#endif
    // macOS 12 and 13 need the option that 14 no longer has a use for.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [editor activateWithOptions:NSApplicationActivateIgnoringOtherApps];
#pragma clang diagnostic pop
}
