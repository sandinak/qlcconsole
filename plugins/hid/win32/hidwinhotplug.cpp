/*
  Q Light Controller Plus
  hidwinhotplug.cpp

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

#include <windows.h>
#include <dbt.h>

#include <QCoreApplication>

#include "hidwinhotplug.h"

HIDWinHotplug::HIDWinHotplug(std::function<void()> changed)
    : m_changed(std::move(changed))
{
    if (QCoreApplication::instance() != nullptr)
        QCoreApplication::instance()->installNativeEventFilter(this);
}

HIDWinHotplug::~HIDWinHotplug()
{
    if (QCoreApplication::instance() != nullptr)
        QCoreApplication::instance()->removeNativeEventFilter(this);
}

bool HIDWinHotplug::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result)
    if (eventType != "windows_generic_MSG" || message == nullptr)
        return false;
    const MSG *msg = static_cast<const MSG *>(message);
    /* DBT_DEVNODES_CHANGED needs no registration: every top-level window
       is sent it (each of the app's windows once -- the plugin's rescan
       takes the burst as one). Never eaten: others may want it too. */
    if (msg->message == WM_DEVICECHANGE
        && (msg->wParam == DBT_DEVNODES_CHANGED || msg->wParam == DBT_DEVICEARRIVAL
            || msg->wParam == DBT_DEVICEREMOVECOMPLETE)
        && m_changed)
        m_changed();
    return false;
}
