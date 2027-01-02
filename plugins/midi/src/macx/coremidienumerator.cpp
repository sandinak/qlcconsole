/*
  Q Light Controller
  coremidienumerator.cpp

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

#include <QCoreApplication>
#include <QDebug>

#include "coremidienumeratorprivate.h"
#include "midiendpointfilter.h"
#include "coremidioutputdevice.h"
#include "coremidiinputdevice.h"
#include "midienumerator.h"
#include "midilocks.h"
#include "midiusbid.h"

extern "C"
{
    void onMIDINotify(const MIDINotification* message, void* refCon)
    {
        qDebug() << "[MIDI notification] ID:" << message->messageID;
        MidiEnumeratorPrivate* self = (MidiEnumeratorPrivate*) refCon;
        /* A USB board this Mac has seen before is not added again when it
           is plugged back in: CoreMIDI keeps it, offline, and says only that
           a property (its "offline") and the setup changed. A port renamed
           (a board whose driver names it after it appears) says the same.
           Every one of them is a rescan; rescan() reports only a change. */
        if (message->messageID == kMIDIMsgObjectAdded ||
            message->messageID == kMIDIMsgObjectRemoved ||
            message->messageID == kMIDIMsgPropertyChanged ||
            message->messageID == kMIDIMsgSetupChanged)
        {
            self->rescan();
        }
    }
} // extern "C"

MidiEnumeratorPrivate::MidiEnumeratorPrivate(MidiEnumerator* parent)
    : QObject(parent)
{
    qDebug() << Q_FUNC_INFO;

    OSStatus s = MIDIClientCreate(CFSTR("QLC MIDI Plugin"), onMIDINotify, this, &m_client);
    if (s != 0)
        qWarning() << Q_FUNC_INFO << "Unable to create a MIDI client!";
}

MidiEnumeratorPrivate::~MidiEnumeratorPrivate()
{
    qDebug() << Q_FUNC_INFO;

    while (m_outputDevices.isEmpty() == false)
        delete m_outputDevices.takeFirst();

    while (m_inputDevices.isEmpty() == false)
        delete m_inputDevices.takeFirst();

    if (m_client != 0)
        MIDIClientDispose(m_client);
    m_client = 0;
}

static QString cfStringProperty(MIDIEndpointRef endpoint, CFStringRef property)
{
    CFStringRef str = NULL;
    QString result;

    if (MIDIObjectGetStringProperty(endpoint, property, &str) == 0 && str != NULL)
    {
        CFIndex size = CFStringGetMaximumSizeForEncoding(
                           CFStringGetLength(str), kCFStringEncodingUTF8) + 1;
        char *buf = (char *) malloc(size);
        if (buf != NULL)
        {
            if (CFStringGetCString(str, buf, size, kCFStringEncodingUTF8))
                result = QString::fromUtf8(buf);
            free(buf);
        }
        CFRelease(str);
    }
    return result.trimmed();
}

QString MidiEnumeratorPrivate::extractName(MIDIEndpointRef endpoint)
{
    // Prefer the user-facing display name (which CoreMIDI composes for network
    // sessions, IAC and other virtual endpoints); fall back to the plain name,
    // then the device model. Some endpoints report an empty Model with a
    // successful read, which used to leave the name blank in the I/O map.
    QString name = cfStringProperty(endpoint, kMIDIPropertyDisplayName);
    if (name.isEmpty())
        name = cfStringProperty(endpoint, kMIDIPropertyName);
    if (name.isEmpty())
        name = cfStringProperty(endpoint, kMIDIPropertyModel);
    if (name.isEmpty())
    {
        qWarning() << "Unable to get a name for MIDI endpoint:" << endpoint;
        name = QString("MIDI %1").arg(quintptr(endpoint));
    }

    return name;
}

bool MidiEnumeratorPrivate::isPresent(MIDIEndpointRef endpoint)
{
    /* Offline (unplugged, kept by CoreMIDI) or another program's test port
       (the virtual bench's, by a real board's name): not a board that is
       here (MidiEndpointFilter). */
    MidiEndpointFilter::Endpoint e;
    e.offline = isOffline(endpoint);
    CFStringRef key = CFStringCreateWithCString(kCFAllocatorDefault, MidiEndpointFilter::testBenchOwnerKey(),
                                                kCFStringEncodingUTF8);
    if (key != NULL)
    {
        e.benchOwner = cfStringProperty(endpoint, key);
        CFRelease(key);
    }
    return MidiEndpointFilter::isPresent(e, QCoreApplication::applicationPid());
}

bool MidiEnumeratorPrivate::isOffline(MIDIEndpointRef endpoint)
{
    /* An endpoint's "offline" is its own or, unset there, its device's
       (CoreMIDI's properties are inherited down): an unplugged board kept
       in the setup is not a line anyone can use. */
    SInt32 offline = 0;
    if (MIDIObjectGetIntegerProperty(endpoint, kMIDIPropertyOffline, &offline) != noErr)
        return false;
    return offline != 0;
}

QVariant MidiEnumeratorPrivate::extractEndpointUID(MIDIEndpointRef endpoint)
{
    SInt32 uid = 0;
    if (MIDIObjectGetIntegerProperty(endpoint, kMIDIPropertyUniqueID, &uid) != 0)
    {
        qWarning() << Q_FUNC_INFO << "Unable to get UID from MIDI endpoint" << endpoint;
        return QVariant();
    }
    else
    {
        return QVariant(int(uid));
    }
}

QString MidiEnumeratorPrivate::extractUsbId(MIDIEndpointRef endpoint)
{
    /* Set by the USB MIDI driver on the device (an endpoint inherits it):
       (vendor << 16) | product. Unset for a network, IAC or Bluetooth port.
       The key by its name: the SDK declares no constant for it outside the
       driver headers (MIDIDriver.h), which a client does not include. */
    SInt32 vp = 0;
    if (MIDIObjectGetIntegerProperty(endpoint, CFSTR("USBVendorProduct"), &vp) != noErr || vp == 0)
        return QString();
    return MidiUsbId::text(quint32(vp) >> 16, quint32(vp) & 0xFFFF);
}

QVariant MidiEnumeratorPrivate::extractEntityUID(MIDIEntityRef entity)
{
    SInt32 uid = 0;
    if (MIDIObjectGetIntegerProperty(entity, kMIDIPropertyUniqueID, &uid) != 0)
    {
        qWarning() << Q_FUNC_INFO << "Unable to get UID from MIDI entity" << entity;
        return QVariant();
    }
    else
    {
        return QVariant(int(uid));
    }
}

void MidiEnumeratorPrivate::rescan()
{
    qDebug() << Q_FUNC_INFO;

    bool changed = false;
    QList <MidiOutputDevice*> destroyOutputs(m_outputDevices);
    QList <MidiInputDevice*> destroyInputs(m_inputDevices);

    /* Find out which devices are still present */
    ItemCount sourceDevices = MIDIGetNumberOfSources();

    for (ItemCount devIndex = 0; devIndex < sourceDevices; devIndex++)
    {
        MIDIEndpointRef sourceDev = MIDIGetSource(devIndex);
        MIDIEntityRef entity = 0;
        QVariant uid;

        MIDIEndpointGetEntity(sourceDev, &entity);

        /* Get the entity's UID */
        if (entity)
            uid = extractEntityUID(entity); // physical device
        else
            uid = extractEndpointUID(sourceDev); // virtual port

        if (uid.isValid() == false || isPresent(sourceDev) == false)
            continue;

        QString name = extractName(sourceDev);
        qDebug() << Q_FUNC_INFO << "Found source device:" << name << "UID:" << QString::number(uid.toUInt(), 16);

        MidiInputDevice* dev = inputDevice(uid);
        // Renamed: a new device by its new name (the old one goes below).
        if (dev != NULL && dev->name() != name)
            dev = NULL;
        if (dev == NULL)
        {
            CoreMidiInputDevice* dev = new CoreMidiInputDevice(uid, name, sourceDev, m_client, this);
            dev->setUsbId(extractUsbId(sourceDev));
            m_inputDevices << dev;
            changed = true;
        }
        else
        {
            destroyInputs.removeAll(dev);
        }
    }

    ItemCount destDevices = MIDIGetNumberOfDestinations();

    for (ItemCount devIndex = 0; devIndex < destDevices; devIndex++)
    {
        MIDIEndpointRef destDev = MIDIGetDestination(devIndex);
        MIDIEntityRef entity = 0;
        QVariant uid;

        MIDIEndpointGetEntity(destDev, &entity);

        /* Get the entity's UID */
        if (entity)
            uid = extractEntityUID(entity);
        else
            uid = extractEndpointUID(destDev);

        if (uid.isValid() == false || isPresent(destDev) == false)
            continue;

        QString name = extractName(destDev);
        qDebug() << Q_FUNC_INFO << "Found destination device:" << name << "UID:" << QString::number(uid.toUInt(), 16);

        MidiOutputDevice* dev = outputDevice(uid);
        if (dev != NULL && dev->name() != name)
            dev = NULL;
        if (dev == NULL)
        {
            CoreMidiOutputDevice* dev = new CoreMidiOutputDevice(uid, name, destDev, m_client, this);
            QMutexLocker locker(MidiOutputsLock::mutex());
            m_outputDevices << dev;
            changed = true;
        }
        else
        {
            destroyOutputs.removeAll(dev);
        }
    }

    foreach (MidiOutputDevice* dev, destroyOutputs)
    {
        // Not while a universe that goes out over MIDI writes to it
        QMutexLocker locker(MidiOutputsLock::mutex());
        m_outputDevices.removeAll(dev);
        delete dev;
        changed = true;
    }

    foreach (MidiInputDevice* dev, destroyInputs)
    {
        m_inputDevices.removeAll(dev);
        delete dev;
        changed = true;
    }

    if (changed == true)
        emit configurationChanged();
}

MidiOutputDevice* MidiEnumeratorPrivate::outputDevice(const QVariant& uid) const
{
    QListIterator <MidiOutputDevice*> it(m_outputDevices);
    while (it.hasNext() == true)
    {
        MidiOutputDevice* dev(it.next());
        if (dev->uid() == uid)
            return dev;
    }

    return NULL;
}

MidiInputDevice* MidiEnumeratorPrivate::inputDevice(const QVariant& uid) const
{
    QListIterator <MidiInputDevice*> it(m_inputDevices);
    while (it.hasNext() == true)
    {
        MidiInputDevice* dev(it.next());
        if (dev->uid() == uid)
            return dev;
    }

    return NULL;
}

QList <MidiOutputDevice*> MidiEnumeratorPrivate::outputDevices() const
{
    return m_outputDevices;
}

QList <MidiInputDevice*> MidiEnumeratorPrivate::inputDevices() const
{
    return m_inputDevices;
}

/****************************************************************************
 * MIDIEnumerator
 ****************************************************************************/

MidiEnumerator::MidiEnumerator(QObject* parent)
    : QObject(parent)
    , d_ptr(new MidiEnumeratorPrivate(this))
{
    qDebug() << Q_FUNC_INFO;
    connect(d_ptr, SIGNAL(configurationChanged()), this, SIGNAL(configurationChanged()));
}

MidiEnumerator::~MidiEnumerator()
{
    qDebug() << Q_FUNC_INFO;
    delete d_ptr;
    d_ptr = NULL;
}

void MidiEnumerator::rescan()
{
    qDebug() << Q_FUNC_INFO;
    d_ptr->rescan();
}

QList <MidiOutputDevice*> MidiEnumerator::outputDevices() const
{
    return d_ptr->outputDevices();
}

QList <MidiInputDevice*> MidiEnumerator::inputDevices() const
{
    return d_ptr->inputDevices();
}

MidiOutputDevice* MidiEnumerator::outputDevice(const QVariant& uid) const
{
    return d_ptr->outputDevice(uid);
}

MidiInputDevice* MidiEnumerator::inputDevice(const QVariant& uid) const
{
    return d_ptr->inputDevice(uid);
}
