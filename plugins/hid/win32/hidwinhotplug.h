/*
  Q Light Controller Plus
  hidwinhotplug.h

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

#ifndef HIDWINHOTPLUG_H
#define HIDWINHOTPLUG_H

#include <QAbstractNativeEventFilter>
#include <functional>

/**
 * A controller coming or going on Windows, whatever the app's own hotplug
 * setting says (it is off unless turned on, and watches USB only): Windows
 * tells every top-level window WM_DEVICECHANGE when a device node is added
 * or removed -- a pad plugged in, a Bluetooth pad switched on, an Xbox
 * pad's auto-off -- and @p changed is called on the GUI thread then. The
 * macOS (HIDOSXHotplug) and Linux (/dev/input watcher) counterparts are in
 * HIDPlugin::init().
 */
class HIDWinHotplug final : public QAbstractNativeEventFilter
{
public:
    explicit HIDWinHotplug(std::function<void()> changed);
    ~HIDWinHotplug() override;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    std::function<void()> m_changed;
};

#endif
