/*
  Q Light Controller Plus
  liveinputlistener.cpp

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

#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QNetworkDatagram>
#include <QUdpSocket>
#include <QSettings>
#include <QTimer>

#include "liveinputlistener.h"
#include "udpreadpass.h"
#include "rignetwork.h"
#include "liveinputs.h"
#include "showstatus.h"
#include "oscvalues.h"
#include "doc.h"

#define SETTINGS_ON     QStringLiteral("liveinputs/on")
#define SETTINGS_PORT   QStringLiteral("liveinputs/port")
#define SETTINGS_FROM   QStringLiteral("liveinputs/from")

/* A mic'd show with nobody heard says so in the footer after this many
   looks: a sender that starts or a Wi-Fi that blinks is not news. */
static const int kLooksBeforeSaying = 5;

LiveInputListener::LiveInputListener(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_socket(new QUdpSocket(this))
    , m_look(new QTimer(this))
{
    m_look->setInterval(1000);
    connect(m_look, &QTimer::timeout, this, &LiveInputListener::slotLook);
    connect(m_socket, &QUdpSocket::readyRead, this, &LiveInputListener::slotReadyRead);
    connect(m_doc->liveInputs(), &LiveInputs::changed, this, &LiveInputListener::slotListChanged);
    connect(m_doc, &Doc::modeChanged, this, &LiveInputListener::sayInFooter);
    apply();
}

LiveInputListener::~LiveInputListener()
{
    ShowStatus::instance()->clearStatus(QStringLiteral("liveinputs.quiet"));
}

bool LiveInputListener::isOn()
{
    // Off until asked for: a port open to a network is somebody's choice.
    return QSettings().value(SETTINGS_ON, false).toBool();
}

int LiveInputListener::port()
{
    return qBound(1, QSettings().value(SETTINGS_PORT, DefaultPort).toInt(), 65535);
}

QString LiveInputListener::from()
{
    return RigNetwork::normalise(QSettings().value(SETTINGS_FROM).toString());
}

QList<LiveInputListener::Network> LiveInputListener::networks()
{
    QList<Network> found;
    for (const QNetworkInterface &line : QNetworkInterface::allInterfaces())
    {
        if (!line.flags().testFlag(QNetworkInterface::IsUp) || line.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : line.addressEntries())
        {
            if (e.ip().protocol() != QAbstractSocket::IPv4Protocol || e.prefixLength() < 1
                || e.prefixLength() > 30)
                continue;
            Network n;
            n.address = e.ip().toString();
            n.network = RigNetwork::normalise(n.address + QLatin1Char('/') + QString::number(e.prefixLength()));
            n.line = line.humanReadableName();
            n.index = line.index();
            if (!n.network.isEmpty())
                found << n;
        }
    }
    return found;
}

void LiveInputListener::setOn(bool on)
{
    QSettings().setValue(SETTINGS_ON, on);
    apply();
}

void LiveInputListener::setPort(int port)
{
    QSettings().setValue(SETTINGS_PORT, qBound(1, port, 65535));
    apply();
}

void LiveInputListener::setFrom(const QString &network)
{
    const QString to = RigNetwork::normalise(network);
    if (to.isEmpty())
        QSettings().remove(SETTINGS_FROM);
    else
        QSettings().setValue(SETTINGS_FROM, to);
    apply();
}

void LiveInputListener::readNetworks()
{
    m_lines.clear();
    m_ownLines.clear();
    for (const Network &n : networks())
        if (n.network == m_from)
            m_lines.insert(n.index);
    for (const QNetworkInterface &line : QNetworkInterface::allInterfaces())
        if (line.flags().testFlag(QNetworkInterface::IsLoopBack))
            m_ownLines.insert(line.index());
    m_linesRead.start();
}

void LiveInputListener::apply()
{
    const int port = LiveInputListener::port();
    m_from = from();
    m_refused.clear();
    m_quietLooks = 0;
    // From this computer only: the port isn't open to anybody else at all.
    const QHostAddress at(m_from.isEmpty() ? QHostAddress::LocalHost : QHostAddress::AnyIPv4);
    if (!isOn() || m_socket->state() != QAbstractSocket::BoundState || m_socket->localPort() != port
        || m_socket->localAddress() != at)
        m_socket->close();
    if (isOn())
        m_look->start();
    else
        m_look->stop();
    look();
    emit settingsChanged();
}

bool LiveInputListener::isWanted(const QHostAddress &sender, int line)
{
    if (sender.isLoopback())
        return line == 0 || m_ownLines.contains(line);
    if (m_from.isEmpty() || !RigNetwork::contains({ m_from }, sender))
        return false;
    /* On that network's own line, too: an address is only what the sender
       says of itself. From this computer to itself it comes by the loopback. */
    if (line == 0 || m_lines.contains(line) || m_ownLines.contains(line))
        return true;
    if (!m_linesRead.isValid() || m_linesRead.elapsed() < 1000)
        return false;
    readNetworks();                 // a cable moved, a Wi-Fi came back
    return m_lines.contains(line);
}

void LiveInputListener::refuse(const QHostAddress &sender, const QString &why)
{
    const QString is = why.arg(QHostAddress(sender.toIPv4Address()).toString());
    if (is == m_refused)
        return;
    m_refused = is;
    emit statusChanged();
}

void LiveInputListener::slotReadyRead()
{
    LiveInputs *inputs = m_doc->liveInputs();
    UdpReadPass pass;
    while (pass.goesOn() && m_socket->hasPendingDatagrams())
    {
        const QNetworkDatagram d = m_socket->receiveDatagram();
        if (!d.isValid())
            continue;
        const QHostAddress sender = d.senderAddress();
        if (!isWanted(sender, int(d.interfaceIndex())))
        {
            refuse(sender, tr("%1 is sending too, and is not on the network picked: not read."));
            continue;
        }
        const QList<OscValues::Value> values = OscValues::read(d.data());
        if (values.isEmpty())
        {
            refuse(sender, tr("Something came from %1 that isn't an OSC message with a number first."));
            continue;
        }
        const QString who = QHostAddress(sender.toIPv4Address()).toString();
        for (const OscValues::Value &v : values)
            inputs->hear(v.address, v.value, v.label, who);
    }
}

void LiveInputListener::look()
{
    if (!isOn())
        setState(Off, tr("Off"));
    else
    {
        const int port = LiveInputListener::port();
        // Another program may have had the port: when it has gone, it is ours.
        if (m_socket->state() != QAbstractSocket::BoundState)
        {
            m_socket->close();
            // Not shared: two programs on one port each hear some of it.
            if (!m_socket->bind(m_from.isEmpty() ? QHostAddress(QHostAddress::LocalHost)
                                                 : QHostAddress(QHostAddress::AnyIPv4),
                                quint16(port), QAbstractSocket::DontShareAddress))
            {
                setState(Failed, tr("Can't listen on port %1: %2").arg(port).arg(m_socket->errorString()));
                slotListChanged();
                return;
            }
        }
        if (!m_from.isEmpty() || !m_linesRead.isValid())
            readNetworks();
        if (m_from.isEmpty())
            setState(Listening, tr("Listening on port %1, to this computer only").arg(port));
        else if (m_lines.isEmpty())
            setState(Away, tr("This computer isn't on %1 now: nothing can be heard from it").arg(m_from));
        else
            setState(Listening, tr("Listening on port %1, to %2").arg(port).arg(m_from));
    }
    slotListChanged();
}

void LiveInputListener::slotLook()
{
    m_quietLooks = qMin(m_quietLooks + 1, kLooksBeforeSaying);
    look();
}

void LiveInputListener::slotListChanged()
{
    const LiveInputs *inputs = m_doc->liveInputs();
    int heard = 0;
    for (int i = 0; i < inputs->count(); ++i)
        heard += inputs->state(i).heard ? 1 : 0;
    if (heard > 0)
        m_quietLooks = 0;
    if (heard != m_heard)
    {
        m_heard = heard;
        emit heardChanged();
    }
    sayInFooter();
}

void LiveInputListener::sayInFooter()
{
    const QString key = QStringLiteral("liveinputs.quiet");
    const bool uses = m_doc->liveInputs()->isUsed();
    if (uses && m_state == Off && m_doc->mode() == Doc::Operate)
        ShowStatus::instance()->setStatus(key, ShowStatus::Warning,
            tr("This computer doesn't listen for the show's live inputs"),
            tr("People in this show have a mic, and the listener is off on this computer. Voices plays its "
               "layers as if it weren't there."));
    else if (uses && m_state != Off && m_quietLooks >= kLooksBeforeSaying)
        ShowStatus::instance()->setStatus(key, ShowStatus::Warning, tr("No live input is heard"),
            m_state == Listening
                ? tr("Nothing arrives from the mixer's app. Voices plays its layers as if it weren't there "
                     "until it does.")
                : m_status);
    else
        ShowStatus::instance()->clearStatus(key);
}

void LiveInputListener::setState(State state, const QString &status)
{
    if (m_state == state && m_status == status)
        return;
    m_state = state;
    m_status = status;
    emit statusChanged();
}
