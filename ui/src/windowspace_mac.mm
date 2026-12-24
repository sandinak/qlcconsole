/*
  Q Light Controller Plus
  windowspace_mac.mm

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
#include <QWidget>

#include "windowspace.h"

static NSWindow *nativeWindow(QWidget *w)
{
    // Off screen (the tests) a winId is no NSView.
    if (w == nullptr || QGuiApplication::platformName() != QLatin1String("cocoa"))
        return nil;
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(w->winId());
    return view != nil ? view.window : nil;
}

bool WindowSpace::keepOnParentSpace(QWidget *w)
{
    NSWindow *win = nativeWindow(w);
    if (win == nil)
        return false;
    win.collectionBehavior &= ~NSWindowCollectionBehaviorMoveToActiveSpace;
    return true;
}

bool WindowSpace::keepAbove(QWidget *w, QWidget *under)
{
    NSWindow *win = nativeWindow(w);
    NSWindow *below = nativeWindow(under);
    // Tying one that isn't on the screen would put it there; a sheet is tied
    // to its window already.
    if (win == nil || below == nil || win == below || !win.visible || !below.visible || win.parentWindow != nil || win.sheetParent != nil)
        return false;
    [below addChildWindow:win ordered:NSWindowAbove];
    return true;
}

bool WindowSpace::isAbove(QWidget *w, QWidget *other)
{
    NSWindow *win = nativeWindow(w);
    NSWindow *under = nativeWindow(other);
    if (win == nil || under == nil)
        return false;
    // Front first. Not NSApp.orderedWindows: it leaves out panels, which is
    // what Qt makes of a dialog.
    NSArray<NSNumber *> *order = [NSWindow windowNumbersWithOptions:0];
    const NSUInteger a = [order indexOfObject:@(win.windowNumber)];
    const NSUInteger b = [order indexOfObject:@(under.windowNumber)];
    return a != NSNotFound && b != NSNotFound && a < b;
}
