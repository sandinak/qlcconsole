/*
  Q Light Controller
  ioplugin_stub.cpp

  Copyright (c) Heikki Junnila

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

#include <QtPlugin>
#include "iopluginstub.h"

/*****************************************************************************
 * Initialization
 *****************************************************************************/

IOPluginStub::~IOPluginStub()
{
}

void IOPluginStub::init()
{
    m_configureCalled = 0;
    m_canConfigure = false;
    m_universe = QByteArray(int(4 * 512), char(0));
    m_devices.clear();
    m_lineDescriptions.clear();
    m_linesAreHardware = false;
    m_supportsTargets = false;
    m_hasFeedback = false;
    m_rescanCalled = 0;
    m_probed.clear();
    m_lineCount = 4;
    m_lineNames.clear();
    m_nameOverride.clear();
    m_outputProblems.clear();
    m_lineChannelRoles.clear();
    m_lineDeviceKind.clear();
    m_async = false;
    m_asyncPending.clear();
    m_lastByTarget.clear();
    m_forgotten.clear();
}

QString IOPluginStub::name() const
{
    if (m_nameOverride.isEmpty() == false)
        return m_nameOverride;
    return QString("I/O Plugin Stub");
}

int IOPluginStub::capabilities() const
{
    return QLCIOPlugin::Output | QLCIOPlugin::Input | (m_hasFeedback ? QLCIOPlugin::Feedback : 0);
}

/*****************************************************************************
 * Outputs
 *****************************************************************************/

bool IOPluginStub::openOutput(quint32 output, quint32 universe)
{
    const OutputCall call(this);
    Q_UNUSED(universe)
    /* addToMap on EVERY open, not only the first for a given line. Real
       plugins do (ArtNetPlugin::openOutput calls it unconditionally), and it
       is what registers this universe with the plugin -- QLCIOPlugin's
       parameter store is keyed by universe, and setParameter/unSetParameter
       silently do nothing for a universe the plugin has never been told
       about. Guarding it on "line not already open" meant the second and
       later universes sharing one line had no parameter storage at all, so a
       test could set outputIP on three universes, see three successes, and
       find it on one. m_openOutputs stays deduplicated -- it is the list of
       distinct open lines, which is what the tests using it mean. */
    if (output < 4)
    {
        if (m_openOutputs.contains(output) == false)
            m_openOutputs.append(output);
        addToMap(universe, output, Output);
    }
    return true;
}

void IOPluginStub::closeOutput(quint32 output, quint32 universe)
{
    const OutputCall call(this);
    m_asyncPending.remove(output);          // m_async: a send thread stopped
    m_openOutputs.removeAll(output);
    /* like the real plugins: forget (universe, line) -- universe FIRST */
    if (output < 4)
        removeFromMap(universe, output, Output);
}

QStringList IOPluginStub::outputs()
{
    if (m_lineNames.isEmpty() == false)
        return m_lineNames;
    QStringList list;
    for (int i = 0; i < m_lineCount; i++)
        list << QString("%1: Stub %1").arg(i + 1);
    return list;
}


QString IOPluginStub::pluginInfo() const
{
    return QString("This is a plugin stub for testing.");
}

QString IOPluginStub::outputInfo(quint32 output)
{
    Q_UNUSED(output);
    return QString("This is a plugin stub for testing.");
}

void IOPluginStub::writeUniverse(quint32 universe, quint32 output, const QByteArray &data, bool dataChanged)
{
    const OutputCall call(this);
    Q_UNUSED(universe)

    m_lastDataChanged = dataChanged;
    if (m_dropUnchanged && dataChanged == false)
        return;
    if (m_holdLikeNetwork && int(output) < m_lineNames.size()
        && m_gateAllowed.value(m_lineNames.at(int(output)), true) == false)
        return;
    if (m_async)
    {
        m_asyncPending.insert(output, qMakePair(universe, data));
        return;
    }
    sendNow(universe, output, data);
}

void IOPluginStub::flushOutput(quint32 output, quint32 universe)
{
    const OutputCall call(this);
    Q_UNUSED(universe)
    m_flushes++;
    if (m_asyncPending.contains(output))
    {
        const QPair<quint32, QByteArray> f = m_asyncPending.take(output);
        sendNow(f.first, output, f.second);
    }
}


/*****************************************************************************
 * Inputs
 *****************************************************************************/

bool IOPluginStub::openInput(quint32 input, quint32 universe)
{

    if (input < 4)
    {
        {
            /* The plugin's universe map, which a send reads (sendNow()),
               under the output lock; not over the signal, whose receiver
               may take a universe's frame lock. */
            const OutputCall call(this);
            if (m_openInputs.contains(input) == false)
                m_openInputs.append(input);
            addToMap(universe, input, Input);
        }
        // A device that says where its controls sit as its port opens.
        for (const QPair<quint32, uchar> &v : m_dumpOnOpen.value(input))
            emit valueChanged(universe, input, v.first, v.second);
    }
    return true;
}

void IOPluginStub::closeInput(quint32 input, quint32 universe)
{
    const OutputCall call(this);    // the universe map, as openInput()
    m_openInputs.removeAll(input);
    if (input < 4)
        removeFromMap(universe, input, Input);
}

QStringList IOPluginStub::inputs()
{
    if (m_lineNames.isEmpty() == false)
        return m_lineNames;
    QStringList list;
    for (int i = 0; i < m_lineCount; i++)
        list << QString("%1: Stub %1").arg(i + 1);
    return list;
}

QString IOPluginStub::inputInfo(quint32 input)
{
    Q_UNUSED(input);
    return QString("This is a plugin stub for testing.");
}

/*****************************************************************************
 * Configuration
 *****************************************************************************/

void IOPluginStub::configure()
{
    m_configureCalled++;
    emit configurationChanged();
}

bool IOPluginStub::canConfigure() const
{
    return m_canConfigure;
}
