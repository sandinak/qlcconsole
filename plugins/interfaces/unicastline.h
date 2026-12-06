/*
  Q Light Controller Plus
  unicastline.h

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

#ifndef UNICASTLINE_H
#define UNICASTLINE_H

#include <QHostAddress>
#include <QString>
#include <QList>

/** The rule the network plugins (Art-Net, E1.31) share for
 *  QLCIOPlugin::lineForUnicast(): which output line a device's address is
 *  unicast on. Header-only, so each plugin (and its test) uses the one
 *  rule without linking anything more. */
namespace UnicastLine
{

/** A VPN or other tunnel (utun, ppp, ipsec, tun, tap, wg; or a
 *  point-to-point link): never a line a patch aims a device through. */
inline bool isTunnelInterface(const QString &name, bool pointToPoint)
{
    if (pointToPoint)
        return true;
    static const char *prefixes[] = { "utun", "ppp", "ipsec", "tun", "tap", "wg" };
    const QString lower = name.toLower();
    for (const char *prefix : prefixes)
        if (lower.startsWith(QLatin1String(prefix)))
            return true;
    return false;
}

/** One output line as lineForUnicast() weighs it. */
struct Line
{
    QHostAddress ip;        //!< the interface's address on that line
    int prefix = -1;        //!< its network's prefix length
    bool tunnel = false;    //!< isTunnelInterface()
};

/** The line (index into @p lines) whose network holds @p address -- the
 *  narrowest when networks overlap, whatever order they are listed in --
 *  and never a tunnel: show traffic does not go over a VPN on the strength
 *  of a patch. -1 when @p address is not an address or no line holds it. */
inline int narrowestLine(const QList<Line> &lines, const QString &address)
{
    const QHostAddress target(address);
    if (target.isNull())
        return -1;
    int best = -1;
    int bestPrefix = -1;
    for (int i = 0; i < lines.size(); i++)
    {
        const Line &line = lines.at(i);
        if (line.tunnel)
            continue;
        if (line.ip.isNull() || line.prefix < 0)
            continue;
        if (target.isInSubnet(line.ip, line.prefix) && line.prefix > bestPrefix)
        {
            best = i;
            bestPrefix = line.prefix;
        }
    }
    return best;
}

}

#endif
