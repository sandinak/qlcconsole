/*
  Q Light Controller Plus
  midiusbid.h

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

#ifndef MIDIUSBID_H
#define MIDIUSBID_H

#include <QString>
#include <QChar>

/* A MIDI port's USB vendor:product ID as text, "vvvv:pppp" in lower-case
   hex: how a board is known on another computer whose system names its
   port otherwise (QLCIOPlugin::inputUsbId(), docs/design/PORTABLE_DESKS.md). */
namespace MidiUsbId
{
    /** "vvvv:pppp" from @p vendor and @p product (empty when both are 0). */
    inline QString text(quint32 vendor, quint32 product)
    {
        if (vendor == 0 && product == 0)
            return QString();
        return QString("%1:%2").arg(vendor & 0xFFFF, 4, 16, QChar('0'))
                               .arg(product & 0xFFFF, 4, 16, QChar('0')).toLower();
    }

    /** "vvvv:pppp" from a Windows device interface path, or any text with
     *  VID_xxxx and PID_xxxx in it; empty when either is missing. */
    inline QString fromDevicePath(const QString &path)
    {
        const QString p = path.toLower();
        const int v = p.indexOf(QLatin1String("vid_"));
        const int d = p.indexOf(QLatin1String("pid_"));
        if (v < 0 || d < 0)
            return QString();
        bool okV = false, okP = false;
        const quint32 vendor = p.mid(v + 4, 4).toUInt(&okV, 16);
        const quint32 product = p.mid(d + 4, 4).toUInt(&okP, 16);
        if (!okV || !okP)
            return QString();
        return text(vendor, product);
    }
}

#endif
