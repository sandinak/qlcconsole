/*
  Q Light Controller Plus - Test Unit
  fakenetplugin.h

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

#ifndef FAKENETPLUGIN_H
#define FAKENETPLUGIN_H

#include <QMap>
#include <QString>
#include <QVariant>

#include "qlcioplugin.h"

// Registering means appending to IOPluginCache's private list, which only
// works if this header is the first to pull ioplugincache.h in.
#ifdef IOPLUGINCACHE_H
#error "include fakenetplugin.h before any engine header"
#endif
#define private public
#include "ioplugincache.h"
#undef private
#include "doc.h"

/** A network output plugin under whatever name a test needs ("ArtNet",
 *  "E1.31"), with two interface lines, that remembers the parameters set on it.
 *  Not loaded from disk: register() puts it in a Doc's plugin cache, so the
 *  patch logic that keys on the plugin NAME can be exercised without hardware
 *  or a network. */
class FakeNetPlugin : public QLCIOPlugin
{
public:
    explicit FakeNetPlugin(const QString &name) : m_name(name) {}

    void init() override {}
    QString name() const override { return m_name; }
    int capabilities() const override { return Output; }
    QString pluginInfo() const override { return QStringLiteral("fake"); }

    QStringList outputs() override { return QStringList() << QStringLiteral("eth0") << QStringLiteral("eth1"); }
    bool openOutput(quint32, quint32) override { return true; }
    void closeOutput(quint32, quint32) override {}

    void setParameter(quint32 universe, quint32, Capability, QString name, QVariant value) override
    { m_params[universe][name] = value; }
    void unSetParameter(quint32 universe, quint32, Capability, QString name) override
    { m_params[universe].remove(name); }
    QMap<QString, QVariant> getParameters(quint32 universe, quint32, Capability) const override
    { return m_params.value(universe); }

    /** Per line (eth0, eth1), its interface's "address/prefix"
     *  ("10.0.0.2/24"), as the real plugins': lineForUnicast() takes the
     *  narrowest holding an address, lineNetwork() gives it back. Empty
     *  (the default): no subnets, -1 and "" as any plugin without them. */
    QStringList m_subnets;

    int lineForUnicast(const QString &address, int preferred = -1) const override
    {
        quint32 ip = 0;
        if (!v4(address, &ip))
            return -1;
        int best = -1, bestPrefix = -1;
        for (int line = 0; line < m_subnets.size(); line++)
        {
            quint32 here = 0;
            bool ok = false;
            const int prefix = m_subnets.at(line).section(QLatin1Char('/'), 1, 1).toInt(&ok);
            if (!ok || prefix < 0 || prefix > 32 || !v4(m_subnets.at(line).section(QLatin1Char('/'), 0, 0), &here))
                continue;
            const quint32 mask = prefix == 0 ? 0 : (0xFFFFFFFFu << (32 - prefix));
            if ((ip & mask) == (here & mask)
                && (prefix > bestPrefix || (prefix == bestPrefix && line == preferred)))
            {
                best = line;
                bestPrefix = prefix;
            }
        }
        return best;
    }
    QString lineNetwork(quint32 line) const override { return m_subnets.value(int(line)); }

    /** Add this plugin to a Doc's plugin cache under its name. */
    void registerIn(Doc *doc) { doc->ioPluginCache()->m_plugins.append(this); }

    QMap<quint32, QMap<QString, QVariant> > m_params;

private:
    static bool v4(const QString &text, quint32 *v)
    {
        const QStringList parts = text.trimmed().split(QLatin1Char('.'));
        if (parts.size() != 4)
            return false;
        *v = 0;
        for (const QString &part : parts)
        {
            bool ok = false;
            const uint n = part.toUInt(&ok);
            if (!ok || n > 255)
                return false;
            *v = (*v << 8) | n;
        }
        return true;
    }

    QString m_name;
};

#endif
