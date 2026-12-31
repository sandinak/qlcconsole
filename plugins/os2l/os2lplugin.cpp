/*
  Q Light Controller Plus
  os2lplugin.cpp

  Copyright (c) Massimo Callegari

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

#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>

#include <climits>
#include <utility>

#include "utils.h"
#include "os2lplugin.h"
#include "os2lconfiguration.h"

/*****************************************************************************
 * Initialization
 *****************************************************************************/

OS2LPlugin::~OS2LPlugin()
{
    enableTCPServer(false);
}

void OS2LPlugin::init()
{
    m_inputUniverse = UINT_MAX;
    m_hostPort = OS2L_DEFAULT_PORT;
    m_tcpServer = NULL;
}

QString OS2LPlugin::name() const
{
    return QString("OS2L");
}

int OS2LPlugin::capabilities() const
{
    return QLCIOPlugin::Input | QLCIOPlugin::Feedback | QLCIOPlugin::Beats;
}

QString OS2LPlugin::pluginInfo() const
{
    /** Return a description of the purpose of this plugin
     *  in HTML format */
    QString str;

    str += QString("<HTML>");
    str += QString("<HEAD>");
    str += QString("<TITLE>%1</TITLE>").arg(name());
    str += QString("</HEAD>");
    str += QString("<BODY>");

    str += QString("<P>");
    str += QString("<H3>%1</H3>").arg(name());
    str += tr("This plugin provides support for one OS2L host.");
    str += QString("</P>");

    return str;
}

/*************************************************************************
 * Inputs
 *************************************************************************/

bool OS2LPlugin::openInput(quint32 input, quint32 universe)
{
    if (input != 0)
        return false;

    m_inputUniverse = universe;

    addToMap(universe, input, Input);

    enableTCPServer(true);

    return true;
}

void OS2LPlugin::closeInput(quint32 input, quint32 universe)
{
    enableTCPServer(false);

    removeFromMap(universe, input, Input);

    m_inputUniverse = UINT_MAX;
}

QStringList OS2LPlugin::inputs()
{
    /**
     * Build a list of input line names. The names must be always in the
     * same order i.e. the first name is the name of input line number 0,
     * the next one is output line number 1, etc..
     */
    QStringList list;
    list << QString("OS2L line");
    return list;
}

QString OS2LPlugin::inputInfo(quint32 input)
{
    /**
     * Provide an informational text regarding the specified input line.
     * This text is in HTML format and it is shown to the user.
     */
    QString str;

    if (input != QLCIOPlugin::invalidLine())
        str += QString("<H3>%1</H3>").arg(inputs()[input]);

    str += QString("</BODY>");
    str += QString("</HTML>");

    return str;
}

quint32 OS2LPlugin::universe() const
{
    return m_inputUniverse;
}

bool OS2LPlugin::enableTCPServer(bool enable)
{
    // Opening again closes the first one, so its port is free.
    if (m_tcpServer != NULL)
    {
        while (!m_heard.isEmpty())
            drop(m_heard.first());
        disconnect(m_tcpServer, SIGNAL(newConnection()), this, SLOT(slotProcessNewTCPConnection()));
        m_tcpServer->close();
        m_tcpServer->deleteLater();     // (one of its connections may have asked for this)
        m_tcpServer = NULL;
        qDebug() << "[OS2L] stop listening on TCP";
    }

    if (enable)
    {
        m_tcpServer = new QTcpServer(this);

        if (m_tcpServer->listen(QHostAddress::Any, m_hostPort) == false)
        {
            qDebug() << "[OS2L] Error listening TCP socket on" << m_hostPort;
            return false;
        }
        connect(m_tcpServer, SIGNAL(newConnection()), this, SLOT(slotProcessNewTCPConnection()));
        qDebug() << "[OS2L] listening on TCP port" << m_hostPort;
    }

    return true;
}

quint16 OS2LPlugin::getHash(QString channel)
{
    const auto it = m_hashMap.constFind(channel);
    if (it != m_hashMap.constEnd())
        return it.value();

    /** No existing hash found. Add a new key to the table, if it's a name a
     *  person would give (the hash comes out the same without it) */
    const quint16 hash = Utils::getChecksum(channel.toUtf8());
    if (channel.size() <= kLongestName && m_hashMap.size() < kMostNames)
        m_hashMap[channel] = hash;

    return hash;
}

void OS2LPlugin::slotProcessNewTCPConnection()
{
    while (m_tcpServer != NULL)
    {
        QTcpSocket *socket = m_tcpServer->nextPendingConnection();
        if (socket == NULL)
            return;

        qDebug() << "[OS2L] Host connected:" << socket->peerAddress().toString();
        // One program sends OS2L. Past a few, the one quiet for longest goes.
        while (m_heard.size() >= kMostConnections)
            drop(m_heard.first());
        m_heard.append(socket);
        socket->setReadBufferSize(kLongestMessage);
        connect(socket, SIGNAL(readyRead()), this, SLOT(slotProcessTCPPackets()));
        connect(socket, SIGNAL(disconnected()), this, SLOT(slotHostDisconnected()));
    }
}

void OS2LPlugin::drop(QTcpSocket *socket)
{
    socket->disconnect(this);
    m_heard.removeAll(socket);
    m_leftOver.remove(socket);
    socket->abort();
    socket->deleteLater();
}

void OS2LPlugin::slotHostDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket == NULL || !m_heard.contains(socket))
        return;

    qDebug() << "[OS2L] Host disconnected:" << socket->peerAddress().toString();
    if (readMessages(socket))       // what it said last
        drop(socket);
}

void OS2LPlugin::slotProcessTCPPackets()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket == NULL || !m_heard.contains(socket))
        return;

    m_heard.removeAll(socket);
    m_heard.append(socket);
    readMessages(socket);
}

bool OS2LPlugin::readMessages(QTcpSocket *socket)
{
    // Each connection keeps its own half message. What a message does may
    // close this input (a new port, another show): @c still says it's here.
    const QPointer<QTcpSocket> still(socket);

    while (!still.isNull() && m_heard.contains(socket))
    {
        QByteArray &waiting = m_leftOver[socket];
        waiting.append(socket->read(kLongestMessage - waiting.size()));

        const qsizetype end = waiting.indexOf('}');
        if (end == -1)
        {
            if (waiting.size() < kLongestMessage)
                return true;
            qWarning() << "[OS2L] No message is this long: closing the connection from" << socket->peerAddress().toString();
            drop(socket);
            return false;
        }

        const QByteArray message = waiting.left(end + 1);
        waiting.remove(0, end + 1);
        handleMessage(message);
    }
    return false;
}

void OS2LPlugin::handleMessage(const QByteArray &message)
{
    const QJsonObject json = QJsonDocument::fromJson(message).object();
    const QString event = json.value("evt").toString();

    if (event == "btn")
    {
        const QString name = json.value("name").toString();
        const uchar value = json.value("state").toString() == "off" ? 0 : 255;
        emit valueChanged(m_inputUniverse, 0, getHash(name), value, name.left(kLongestName));
    }
    else if (event == "cmd")
    {
        const int id = json.value("id").toInt(-1);
        if (id < 0 || id > USHRT_MAX)
            return;
        const uchar value = uchar(qBound(0.0, json.value("param").toDouble(), 255.0));
        emit valueChanged(m_inputUniverse, 0, quint32(id), value, QString("cmd%1").arg(id));
    }
    else if (event == "beat")
    {
        emit valueChanged(m_inputUniverse, 0, 8341, 255, "beat");
    }
}

/*****************************************************************************
 * Configuration
 *****************************************************************************/

void OS2LPlugin::configure()
{
    OS2LConfiguration conf(this);
    conf.exec();
}

bool OS2LPlugin::canConfigure() const
{
    return true;
}

void OS2LPlugin::setParameter(quint32 universe, quint32 line, Capability type,
                             QString name, QVariant value)
{
    /** This method is provided to QLC+ to set the plugin specific settings.
     *  Those settings are saved in a project workspace and when it is loaded,
     *  this method is called after QLC+ has opened the input/output lines
     *  mapped in the project workspace as well.
     */

    if (name == OS2L_HOST_ADDRESS)
    {

    }
    else if (name == OS2L_HOST_PORT)
    {
        if (value.toInt() != m_hostPort)
        {
            m_hostPort = quint16(value.toUInt());

            /** restart the TCP server and listen on new port */
            enableTCPServer(true);
        }
    }

    /** Remember to call the base QLCIOPlugin method to actually inform
     *  QLC+ to store the parameter in the project workspace XML */
    QLCIOPlugin::setParameter(universe, line, type, name, value);
}
