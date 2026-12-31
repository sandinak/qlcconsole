/*
  Q Light Controller Plus
  e131plugin.cpp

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

#include <QSettings>
#include <QDebug>
#include <algorithm>

#include "e131plugin.h"
#include "unicastline.h"
#include "configuree131.h"

bool addressCompare(const E131IO &v1, const E131IO &v2)
{
    return v1.address.ip().toString() < v2.address.ip().toString();
}

E131Plugin::~E131Plugin()
{
}

void E131Plugin::init()
{
    /* outputs() and inputs() both re-enter init(), and the UI asks for them
       in bursts -- OutputPatch::outputName() alone calls outputs() twice, and
       a tree or status refresh does that once per universe. On Windows
       QNetworkInterface::allInterfaces() is a GetAdaptersAddresses() walk of
       some 20 ms (measured on a VM), so every burst froze the GUI for whole
       fractions of a second. Interfaces do not come and go that fast: walk
       them at most once a second. requestLine()'s wait loop invalidates this,
       so its retries always look again. */
    if (m_ifaceScan.isValid() && m_ifaceScan.elapsed() < 1000)
        return;
    m_ifaceScan.start();

    QSettings settings;
    QVariant value = settings.value(SETTINGS_IFACE_WAIT_TIME);
    if (value.isValid() == true)
        m_ifaceWaitTime = value.toInt();
    else
        m_ifaceWaitTime = 0;

    /* A line's position is what a patch holds, for the whole session: lines
       already in the list never move. A network that appears mid-show is
       added after them (sorted among the new ones only); this used to sort
       the whole list, and a Wi-Fi joining sent a patched universe out by
       another interface. One that goes stays, for the same reason. As
       ArtNetPlugin::init(). */
    QList<E131IO> discovered;
    foreach (QNetworkInterface iface, QNetworkInterface::allInterfaces())
    {
        foreach (QNetworkAddressEntry entry, iface.addressEntries())
        {
            QHostAddress addr = entry.ip();
            if (addr.protocol() != QAbstractSocket::IPv6Protocol)
            {
                E131IO tmpIO;
                tmpIO.iface = iface;
                tmpIO.address = entry;
                tmpIO.controller = NULL;

                bool alreadyInList = false;
                for (int j = 0; j < m_IOmapping.count(); j++)
                {
                    if (m_IOmapping.at(j).address == tmpIO.address)
                    {
                        alreadyInList = true;
                        break;
                    }
                }
                for (int j = 0; alreadyInList == false && j < discovered.count(); j++)
                {
                    if (discovered.at(j).address == tmpIO.address)
                        alreadyInList = true;
                }
                if (alreadyInList == false)
                {
                    discovered.append(tmpIO);
                }
            }
        }
    }
    std::sort(discovered.begin(), discovered.end(), addressCompare);
    /* Room for every network there could be, taken before anything is sent:
       the universe threads read this list as they send, and a network that
       appears mid-show must not move it to a bigger place under them. */
    if (m_IOmapping.isEmpty())
        m_IOmapping.reserve(256);
    m_IOmapping.append(discovered);
}

QString E131Plugin::name() const
{
    return QString("E1.31");
}

int E131Plugin::capabilities() const
{
    return QLCIOPlugin::Output | QLCIOPlugin::Input | QLCIOPlugin::Infinite;
}

QString E131Plugin::pluginInfo() const
{
    QString str;

    str += QString("<HTML>");
    str += QString("<HEAD>");
    str += QString("<TITLE>%1</TITLE>").arg(name());
    str += QString("</HEAD>");
    str += QString("<BODY>");

    str += QString("<P>");
    str += QString("<H3>%1</H3>").arg(name());
    str += tr("This plugin provides DMX output for devices supporting the E1.31 communication protocol.");
    str += QString("</P>");

    return str;
}

bool E131Plugin::requestLine(quint32 line)
{
    int retryCount = 0;

    while (line >= (quint32)m_IOmapping.length())
    {
        qDebug() << "[E1.31] cannot open line" << line << "(available:" << m_IOmapping.length() << ")";
        if (m_ifaceWaitTime)
        {
            Sleep(1000);
            m_ifaceScan.invalidate();
            init();
        }
        if (retryCount++ >= m_ifaceWaitTime)
            return false;
    }

    return true;
}

/*********************************************************************
 * Outputs
 *********************************************************************/
QStringList E131Plugin::outputs()
{
    QStringList list;

    init();

    foreach (E131IO line, m_IOmapping)
        list << line.address.ip().toString();

    return list;
}

int E131Plugin::lineForUnicast(const QString &address, int preferred) const
{
    /* The narrowest network that holds it, never a tunnel (UnicastLine:
       the rule Art-Net and E1.31 share). Not lineOnSameSubnet(): that one
       decides where a saved show's lines go when it loads. */
    QList<UnicastLine::Line> lines;
    for (int line = 0; line < m_IOmapping.count(); line++)
    {
        const E131IO &io = m_IOmapping.at(line);
        lines << UnicastLine::lineOf(io.iface, io.address);
    }
    return UnicastLine::narrowestLine(lines, address, preferred);
}

QString E131Plugin::lineNetwork(quint32 line) const
{
    if (line >= quint32(m_IOmapping.count()))
        return QString();
    const QNetworkAddressEntry &here = m_IOmapping.at(int(line)).address;
    if (here.ip().isNull() || here.prefixLength() < 0)
        return QString();
    return QStringLiteral("%1/%2").arg(here.ip().toString()).arg(here.prefixLength());
}

QString E131Plugin::outputInfo(quint32 output)
{
    if (output >= (quint32)m_IOmapping.length())
        return QString();

    QString str;

    str += QString("<H3>%1 %2</H3>").arg(tr("Output")).arg(outputs()[output]);
    str += QString("<P>");
    E131Controller *ctrl = m_IOmapping.at(output).controller;
    if (ctrl == NULL || ctrl->type() == E131Controller::Input)
        str += tr("Status: Not open");
    else
    {
        str += tr("Status: Open");
        str += QString("<BR>");
        str += tr("Packets sent: ");
        str += QString("%1").arg(ctrl->getPacketSentNumber());
    }
    str += QString("</P>");
    str += QString("</BODY>");
    str += QString("</HTML>");

    return str;
}

bool E131Plugin::openOutput(quint32 output, quint32 universe)
{
    if (requestLine(output) == false)
        return false;

    qDebug() << "[E1.31] Open output with address :" << m_IOmapping.at(output).address.ip().toString();

    // if the controller doesn't exist, create it
    if (m_IOmapping[output].controller == NULL)
    {
        E131Controller *controller = new E131Controller(m_IOmapping.at(output).iface,
                                                        m_IOmapping.at(output).address,
                                                        output, this);
        connect(controller, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)),
                this, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)));
        connect(controller, &E131Controller::problemsChanged,
                this, &QLCIOPlugin::targetProblemsChanged);
        m_IOmapping[output].controller = controller;
    }

    m_IOmapping[output].controller->addUniverse(universe, E131Controller::Output);
    addToMap(universe, output, Output);

    return true;
}

void E131Plugin::closeOutput(quint32 output, quint32 universe)
{
    if (output >= (quint32)m_IOmapping.length())
        return;

    removeFromMap(universe, output, Output);
    E131Controller *controller = m_IOmapping.at(output).controller;
    if (controller != NULL)
    {
        controller->removeUniverse(universe, E131Controller::Output);
        if (controller->universesList().count() == 0)
        {
            delete m_IOmapping[output].controller;
            m_IOmapping[output].controller = NULL;
        }
    }
    // A closed output has nothing left to be wrong with
    emit targetProblemsChanged();
}

void E131Plugin::flushOutput(quint32 output, quint32 universe)
{
    if (output >= (quint32)m_IOmapping.length())
        return;
    E131Controller *controller = m_IOmapping.at(output).controller;
    if (controller != NULL)
        controller->retryUnsent(universe);
}

void E131Plugin::forgetOutput(quint32 output, quint32 universe)
{
    // Review 18: out of the controller too, so nothing resends it.
    removeFromMap(universe, output, Output);
    if (output >= (quint32)m_IOmapping.length())
        return;
    E131Controller *controller = m_IOmapping.at(output).controller;
    if (controller != NULL)
        controller->removeUniverse(universe, E131Controller::Output);
}

/** Every output whose sends are failing, a target's universes on one line:
 *  "E1.31 to 239.255.0.3: not reachable since 20:14 (universe 3)". Send
 *  health only: base E1.31 has no reply a receiver sends back (unlike
 *  Art-Net's ArtPollReply), so whether anything is LISTENING can't be told
 *  from here. */
QStringList E131Plugin::targetProblems() const
{
    QStringList order;
    QMap<QString, QList<quint32> > universes;
    typedef QPair<quint32, QString> Problem;
    for (int line = 0; line < m_IOmapping.count(); line++)
    {
        E131Controller *ctrl = m_IOmapping.at(line).controller;
        if (ctrl == NULL)
            continue;
        foreach (const Problem &p, ctrl->outputProblems())
        {
            if (universes.contains(p.second) == false)
                order << p.second;
            if (universes[p.second].contains(p.first) == false)
                universes[p.second] << p.first;
        }
    }

    QStringList out;
    foreach (const QString &text, order)
    {
        QList<quint32> unis = universes.value(text);
        std::sort(unis.begin(), unis.end());
        QStringList nums;
        foreach (quint32 u, unis)
            nums << QString::number(u + 1);
        out << (nums.count() == 1
                ? tr("%1 (universe %2)").arg(text, nums.first())
                : tr("%1 (universes %2)").arg(text, nums.join(", ")));
    }
    return out;
}

QStringList E131Plugin::outputProblems(quint32 output, quint32 universe) const
{
    QStringList out;
    if (output >= quint32(m_IOmapping.count()))
        return out;
    E131Controller *ctrl = m_IOmapping.at(int(output)).controller;
    if (ctrl == NULL)
        return out;
    typedef QPair<quint32, QString> Problem;
    foreach (const Problem &p, ctrl->outputProblems(universe))
        out << p.second;
    return out;
}

QList<QLCIOPlugin::OutputTrouble> E131Plugin::outputTroubles(quint32 output, quint32 universe) const
{
    if (output >= quint32(m_IOmapping.count()))
        return QList<OutputTrouble>();
    E131Controller *ctrl = m_IOmapping.at(int(output)).controller;
    return ctrl != NULL ? ctrl->outputTroubles(universe) : QList<OutputTrouble>();
}

void E131Plugin::writeUniverse(quint32 universe, quint32 output, const QByteArray &data, bool dataChanged)
{
    Q_UNUSED(dataChanged)

    if (output >= (quint32)m_IOmapping.count())
        return;

    // at(): [] may copy the list, and every universe's thread is in here
    E131Controller *controller = m_IOmapping.at(output).controller;
    if (controller != NULL)
        controller->sendDmx(universe, data);
}

/*************************************************************************
  * Inputs
  *************************************************************************/
QStringList E131Plugin::inputs()
{
    QStringList list;

    init();

    foreach (E131IO line, m_IOmapping)
        list << line.address.ip().toString();

    return list;
}

bool E131Plugin::openInput(quint32 input, quint32 universe)
{
    if (requestLine(input) == false)
        return false;

    qDebug() << "[E1.31] Open input with address :" << m_IOmapping.at(input).address.ip().toString();

    // if the controller doesn't exist, create it
    if (m_IOmapping[input].controller == NULL)
    {
        E131Controller *controller = new E131Controller(m_IOmapping.at(input).iface,
                                                        m_IOmapping.at(input).address,
                                                        input, this);
        connect(controller, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)),
                this, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)));
        connect(controller, &E131Controller::problemsChanged,
                this, &QLCIOPlugin::targetProblemsChanged);
        m_IOmapping[input].controller = controller;
    }

    m_IOmapping[input].controller->addUniverse(universe, E131Controller::Input);
    addToMap(universe, input, Input);

    return true;
}

void E131Plugin::closeInput(quint32 input, quint32 universe)
{
    if (input >= (quint32)m_IOmapping.length())
        return;

    removeFromMap(universe, input, Input);
    E131Controller *controller = m_IOmapping.at(input).controller;
    if (controller != NULL)
    {
        controller->removeUniverse(universe, E131Controller::Input);
        if (controller->universesList().count() == 0)
        {
            delete m_IOmapping[input].controller;
            m_IOmapping[input].controller = NULL;
        }
    }
}

QString E131Plugin::inputInfo(quint32 input)
{
    init();

    if (input >= (quint32)m_IOmapping.length())
        return QString();

    QString str;

    str += QString("<H3>%1 %2</H3>").arg(tr("Input")).arg(inputs()[input]);
    str += QString("<P>");
    E131Controller *ctrl = m_IOmapping.at(input).controller;
    if (ctrl == NULL || ctrl->type() == E131Controller::Output)
        str += tr("Status: Not open");
    else
    {
        str += tr("Status: Open");
        str += QString("<BR>");
        str += tr("Packets received: ");
        str += QString("%1").arg(ctrl->getPacketReceivedNumber());
    }
    str += QString("</P>");
    str += QString("</BODY>");
    str += QString("</HTML>");

    return str;
}

/*********************************************************************
 * Configuration
 *********************************************************************/
void E131Plugin::configure()
{
    ConfigureE131 conf(this);
    conf.exec();
}

bool E131Plugin::canConfigure() const
{
    return true;
}

void E131Plugin::setParameter(quint32 universe, quint32 line, Capability type,
                              QString name, QVariant value)
{
    if (line >= (quint32)m_IOmapping.length())
        return;

    E131Controller *controller = m_IOmapping.at(line).controller;
    if (controller == NULL)
        return;

    if (type == Input)
    {
        if (name == E131_MULTICAST)
            controller->setInputMulticast(universe, value.toInt());
        else if (name == E131_MCASTIP)
            controller->setInputMCastAddress(universe, value.toString(), true);
        else if (name == E131_MCASTFULLIP)
            controller->setInputMCastAddress(universe, value.toString(), false);
        else if (name == E131_UCASTPORT)
            controller->setInputUCastPort(universe, value.toUInt());
        else if (name == E131_UNIVERSE)
            controller->setInputUniverse(universe, value.toUInt());
        else
        {
            qWarning() << Q_FUNC_INFO << name << "is not a valid E1.31 input parameter";
            return;
        }
    }
    else // if (type == Output)
    {
        if (name == E131_MULTICAST)
            controller->setOutputMulticast(universe, value.toInt());
        else if (name == E131_MCASTIP)
            controller->setOutputMCastAddress(universe, value.toString(), true);
        else if (name == E131_MCASTFULLIP)
            controller->setOutputMCastAddress(universe, value.toString(), false);
        else if (name == E131_UCASTIP)
            controller->setOutputUCastAddress(universe, value.toString());
        else if (name == E131_UCASTPORT)
            controller->setOutputUCastPort(universe, value.toUInt());
        else if (name == E131_UNIVERSE)
            controller->setOutputUniverse(universe, value.toUInt());
        else if (name == E131_TRANSMITMODE)
            controller->setOutputTransmissionMode(universe, E131Controller::stringToTransmissionMode(value.toString()));
        else if (name == E131_PRIORITY)
            controller->setOutputPriority(universe, value.toUInt());
        else
            qWarning() << Q_FUNC_INFO << name << "is not a valid E1.31 output parameter";
    }

    QLCIOPlugin::setParameter(universe, line, type, name, value);
}

void E131Plugin::unSetParameter(quint32 universe, quint32 line, Capability type, QString name)
{
    E131Controller *controller = line < (quint32)m_IOmapping.length() ? m_IOmapping.at(line).controller : NULL;
    if (type == Output && controller != NULL && controller->universesList().contains(universe))
    {
        /* As stock puts a default back (setParameter()), then dropped from
           the store: the controller stops sending to the old target now. */
        const QMap<QString, QVariant> stored = getParameters(universe, line, type);
        QString key = name;
        QVariant byDefault;
        if (name == E131_MULTICAST)
            byDefault = 1;
        else if ((name == E131_MCASTIP && stored.contains(E131_MCASTFULLIP) == false)
                 || (name == E131_MCASTFULLIP && stored.contains(E131_MCASTIP) == false))
        {
            // Either key names the group; the other one set still says where.
            key = E131_MCASTFULLIP;
            byDefault = E131Controller::defaultOutputMCastAddress(universe).toString();
        }
        else if (name == E131_UCASTIP)
            byDefault = controller->defaultOutputUCastAddress(universe).toString();
        else if (name == E131_UCASTPORT)
            byDefault = E131_DEFAULT_PORT;
        else if (name == E131_UNIVERSE)
            byDefault = universe + 1;
        else if (name == E131_TRANSMITMODE)
            byDefault = E131Controller::transmissionModeToString(E131Controller::Full);
        else if (name == E131_PRIORITY)
            byDefault = E131_PRIORITY_DEFAULT;
        if (byDefault.isValid())
        {
            setParameter(universe, line, type, key, byDefault);
            if (key != name)
                QLCIOPlugin::unSetParameter(universe, line, type, key);
        }
    }
    QLCIOPlugin::unSetParameter(universe, line, type, name);
}

QList<E131IO> E131Plugin::getIOMapping() const
{
    return m_IOmapping;
}

void E131Plugin::refreshTransmitGate()
{
    for (const E131IO &io : m_IOmapping)
        if (io.controller != NULL)
        {
            io.controller->followInterface();
            io.controller->refreshTransmitGate();
        }
}
