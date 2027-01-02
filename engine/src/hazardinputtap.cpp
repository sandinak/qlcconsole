/*
  Q Light Controller Plus
  hazardinputtap.cpp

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

#include "hazardinputtap.h"
#include "inputpatch.h"

HazardInputTap::HazardInputTap(QObject *plugin)
    : QObject(plugin)
{
    // By name: every plugin DLL has its own QLCIOPlugin (dllsignals_test).
    connect(plugin, SIGNAL(inputReadAtOnce(quint32,quint32,uchar)),
            this, SLOT(slotInputReadAtOnce(quint32,quint32,uchar)), Qt::DirectConnection);
}

HazardInputTap *HazardInputTap::on(QObject *plugin)
{
    const QList<HazardInputTap *> taps = plugin->findChildren<HazardInputTap *>(Qt::FindDirectChildrenOnly);
    for (HazardInputTap *tap : taps)
        if (tap->m_patch == nullptr)    // set on this thread only
            return tap;
    return new HazardInputTap(plugin);
}

void HazardInputTap::setPatch(InputPatch *patch)
{
    QMutexLocker locker(&m_mutex);
    m_patch = patch;
}

void HazardInputTap::slotInputReadAtOnce(quint32 input, quint32 channel, uchar value)
{
    QMutexLocker locker(&m_mutex);
    if (m_patch != nullptr)
        m_patch->hazardReadAtOnce(input, channel, value);
}
