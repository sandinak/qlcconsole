/*
  qlcconsole
  phonewifi.cpp

  Copyright (c) qlcconsole contributors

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

#include <QHostAddress>
#include <QSettings>

#include "phonewifi.h"
#include "showwebaccess.h"

namespace
{
/** "phones/wifi/10.20.0.0_24/": a slash in a key would be a group */
QString keyOf(const QString &network, const char *what)
{
    QString net = network;
    return QStringLiteral("phones/wifi/%1/%2").arg(net.replace(QLatin1Char('/'), QLatin1Char('_')),
                                                   QLatin1String(what));
}

/** The code's own marks, in a name or a password */
QString escaped(const QString &text)
{
    QString out;
    for (const QChar &c : text)
    {
        if (QStringLiteral("\\;,:\"").contains(c))
            out += QLatin1Char('\\');
        out += c;
    }
    return out;
}
}

QString PhoneWifi::code() const
{
    if (name.isEmpty() || !passwordProblem(password).isEmpty())
        return QString();       // a code that can't join is a dead one
    if (password.isEmpty())
        return QStringLiteral("WIFI:T:nopass;S:%1;;").arg(escaped(name));
    return QStringLiteral("WIFI:T:WPA;S:") + escaped(name) + QStringLiteral(";P:") + escaped(password)
           + QStringLiteral(";;");
}

PhoneWifi PhoneWifi::on(const QString &network)
{
    PhoneWifi w;
    if (network.isEmpty())
        return w;
    const QSettings s;
    w.name = s.value(keyOf(network, "name")).toString();
    if (w.isSet())
        w.password = s.value(keyOf(network, "password")).toString();
    return w;
}

void PhoneWifi::keep(const QString &network, const PhoneWifi &wifi)
{
    if (network.isEmpty())
        return;
    QSettings s;
    if (!wifi.isSet())
    {
        s.remove(keyOf(network, "name"));
        s.remove(keyOf(network, "password"));
        return;
    }
    s.setValue(keyOf(network, "name"), wifi.name);
    s.setValue(keyOf(network, "password"), wifi.password);
}

QString PhoneWifi::passwordProblem(const QString &password)
{
    if (password.isEmpty() || (password.size() >= 8 && password.toUtf8().size() <= 63))
        return QString();
    return tr("A Wi-Fi password has 8 to 63 characters: a phone can't join with this one.");
}

QString PhoneWifi::networkOf(const ShowWebAccess *web)
{
    if (web == nullptr)
        return QString();
    if (!web->crewNetwork().isEmpty())
        return web->crewNetwork();
    const QHostAddress host(web->qrHost());
    if (host.isNull())
        return QString();
    for (const ShowWebAccess::Interface &i : ShowWebAccess::networkInterfaces())
        if (QHostAddress(i.ip) == host)
            return i.network;
    return QString();
}
