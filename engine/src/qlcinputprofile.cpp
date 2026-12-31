/*
  Q Light Controller
  qlcinputprofile.cpp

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

#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamWriter>
#include <QSaveFile>
#include <QString>
#include <QDebug>
#include <QMap>

#include "qlcinputchannel.h"
#include "qlcinputprofile.h"
#include "qlcchannel.h"
#include "qlcfile.h"

#define KXMLQLCInputProfileTypeMidi QStringLiteral("MIDI")
#define KXMLQLCInputProfileTypeOs2l QStringLiteral("OS2L")
#define KXMLQLCInputProfileTypeOsc QStringLiteral("OSC")
#define KXMLQLCInputProfileTypeHid QStringLiteral("HID")
#define KXMLQLCInputProfileTypeDmx QStringLiteral("DMX")
#define KXMLQLCInputProfileTypeEnttec QStringLiteral("Enttec")

#define KXMLQLCInputProfileValue QStringLiteral("Value")
#define KXMLQLCInputProfileMatch QStringLiteral("Match")
#define KXMLQLCInputProfileMatchPort QStringLiteral("MatchPort")
#define KXMLQLCInputProfileMatchAsk QStringLiteral("MatchAsk")
#define KXMLQLCInputProfileLabel QStringLiteral("Label")
#define KXMLQLCInputProfileColorRGB QStringLiteral("RGB")

/****************************************************************************
 * Initialization
 ****************************************************************************/

QLCInputProfile::QLCInputProfile()
    : m_manufacturer(QString())
    , m_model(QString())
    , m_path(QString())
    , m_type(MIDI)
    , m_surfaceVersion(0)
    , m_surfaceColumns(0)
    , m_midiSendNoteOff(true)
{
}

QLCInputProfile::~QLCInputProfile()
{
    destroyChannels();
}

QLCInputProfile *QLCInputProfile::createCopy()
{
    QLCInputProfile *copy = new QLCInputProfile();
    copy->setManufacturer(this->manufacturer());
    copy->setModel(this->model());
    copy->setType(this->type());
    copy->setPath(this->path());
    copy->setMidiSendNoteOff(this->midiSendNoteOff());
    copy->setSurfaceVersion(this->surfaceVersion());
    copy->setSurfaceLayout(this->surfaceLayout());
    copy->setSurfaceColumns(this->surfaceColumns());
    copy->setDeviceMatches(this->deviceMatches());
    copy->setDeviceAsks(this->deviceAsks());
    copy->setDevicePorts(this->devicePorts());

    /* Copy the other profile's channels */
    QMapIterator <quint32,QLCInputChannel*> it(this->channels());
    while (it.hasNext() == true)
    {
        it.next();
        copy->insertChannel(it.key(), it.value()->createCopy());
    }

    /* Copy the other profile's color table */
    QMapIterator <uchar, QPair<QString, QColor>> it2(this->colorTable());
    while (it2.hasNext() == true)
    {
        it2.next();
        QPair<QString, QColor> lc = it2.value();
        copy->addColor(it2.key(), lc.first, lc.second);
    }

    /* Copy the other profile's MIDI channel tabel */
    QMapIterator <uchar, QString> it3(this->midiChannelTable());
    while (it3.hasNext() == true)
    {
        it3.next();
        copy->addMidiChannel(it3.key(), it3.value());
    }

    return copy;
}

QLCInputProfile& QLCInputProfile::operator=(const QLCInputProfile& profile)
{
    if (this != &profile)
    {
        /* Copy basic properties */
        m_manufacturer = profile.m_manufacturer;
        m_model = profile.m_model;
        m_path = profile.m_path;
        m_type = profile.m_type;
        m_midiSendNoteOff = profile.m_midiSendNoteOff;
        m_globalSettingsMap = profile.m_globalSettingsMap;
        m_surfaceVersion = profile.m_surfaceVersion;
        m_surfaceLayout = profile.m_surfaceLayout;
        m_surfaceColumns = profile.m_surfaceColumns;
        m_deviceMatches = profile.m_deviceMatches;
        m_deviceAsks = profile.m_deviceAsks;
        m_devicePorts = profile.m_devicePorts;

        /* Destroy all existing channels */
        destroyChannels();

        /* Copy the other profile's channels */
        QMapIterator <quint32, QLCInputChannel*> it(profile.m_channels);
        while (it.hasNext() == true)
        {
            it.next();
            insertChannel(it.key(), it.value()->createCopy());
        }

        /* Copy the other profile's color table */
        QMapIterator <uchar, QPair<QString, QColor>> it2(profile.m_colorTable);
        while (it2.hasNext() == true)
        {
            it2.next();
            QPair<QString, QColor> lc = it2.value();
            addColor(it2.key(), lc.first, lc.second);
        }

        /* Copy the other profile's MIDI channel tabel */
        QMapIterator <uchar, QString> it3(profile.m_midiChannelTable);
        while (it3.hasNext() == true)
        {
            it3.next();
            addMidiChannel(it3.key(), it3.value());
        }
    }

    return *this;
}

/****************************************************************************
 * profile information
 ****************************************************************************/

void QLCInputProfile::setManufacturer(const QString& manufacturer)
{
    m_manufacturer = manufacturer;
}

QString QLCInputProfile::manufacturer() const
{
    return m_manufacturer;
}

void QLCInputProfile::setModel(const QString& model)
{
    m_model = model;
}

QString QLCInputProfile::model() const
{
    return m_model;
}

QString QLCInputProfile::name() const
{
    return QString("%1 %2").arg(m_manufacturer).arg(m_model);
}

void QLCInputProfile::setPath(QString path)
{
    m_path = path;
}

QString QLCInputProfile::path() const
{
    return m_path;
}

void QLCInputProfile::setType(QLCInputProfile::Type type)
{
    m_type = type;
}

QLCInputProfile::Type QLCInputProfile::type() const
{
    return m_type;
}

QString QLCInputProfile::typeToString(Type type)
{
    switch (type)
    {
    case MIDI:
        return KXMLQLCInputProfileTypeMidi;
    case OS2L:
        return KXMLQLCInputProfileTypeOs2l;
    case OSC:
        return KXMLQLCInputProfileTypeOsc;
    case HID:
        return KXMLQLCInputProfileTypeHid;
    case DMX:
        return KXMLQLCInputProfileTypeDmx;
    case Enttec:
        return KXMLQLCInputProfileTypeEnttec;
    default:
        return QString();
    }
}

QLCInputProfile::Type QLCInputProfile::stringToType(const QString& str)
{
    if (str == KXMLQLCInputProfileTypeMidi)
        return MIDI;
    else if (str == KXMLQLCInputProfileTypeOs2l)
        return OS2L;
    else if (str == KXMLQLCInputProfileTypeOsc)
        return OSC;
    else if (str == KXMLQLCInputProfileTypeHid)
        return HID;
    else if (str == KXMLQLCInputProfileTypeDmx)
        return DMX;
    else // if (str == KXMLQLCInputProfileTypeEnttec)
        return Enttec;
}

QList<QLCInputProfile::Type> QLCInputProfile::types()
{
    QList<Type> result;
    result
        << MIDI
        << OS2L
        << OSC
        << HID
        << DMX
        << Enttec;
    return result;
}

/********************************************************************
 * Plugin-specific global settings
 ********************************************************************/

void QLCInputProfile::setMidiSendNoteOff(bool enable)
{
    m_midiSendNoteOff = enable;
    m_globalSettingsMap["MIDISendNoteOff"] = QVariant(enable);
}

bool QLCInputProfile::midiSendNoteOff() const
{
    return m_midiSendNoteOff;
}

QMap<QString, QVariant> QLCInputProfile::globalSettings() const
{
    return m_globalSettingsMap;
}

/****************************************************************************
 * Channels
 ****************************************************************************/

bool QLCInputProfile::insertChannel(quint32 channel,
                                    QLCInputChannel* ich)
{
    if (ich != NULL && m_channels.contains(channel) == false)
    {
        m_channels.insert(channel, ich);
        return true;
    }
    else
    {
        return false;
    }
}

bool QLCInputProfile::removeChannel(quint32 channel)
{
    if (m_channels.contains(channel) == true)
    {
        QLCInputChannel* ich = m_channels.take(channel);
        Q_ASSERT(ich != NULL);
        delete ich;
        return true;
    }
    else
    {
        return false;
    }
}

bool QLCInputProfile::remapChannel(QLCInputChannel* ich, quint32 number)
{
    if (ich == NULL)
        return false;

    quint32 old = channelNumber(ich);
    if (old != QLCChannel::invalid() && m_channels.contains(number) == false)
    {
        m_channels.remove(old);
        insertChannel(number, ich);
        return true;
    }
    else
    {
        return false;
    }
}

QLCInputChannel* QLCInputProfile::channel(quint32 channel) const
{
    return m_channels.value(channel, NULL);
}

quint32 QLCInputProfile::channelNumber(const QLCInputChannel* channel) const
{
    if (channel == NULL)
        return QLCChannel::invalid();

    QMapIterator <quint32,QLCInputChannel*> it(m_channels);
    while (it.hasNext() == true)
    {
        it.next();
        if (it.value() == channel)
            return it.key();
    }

    return QLCChannel::invalid();
}

QMap <quint32,QLCInputChannel*> QLCInputProfile::channels() const
{
    return m_channels;
}

QVariant QLCInputProfile::channelExtraParams(const QLCInputChannel* channel) const
{
    if (channel == NULL)
        return QVariant();

    switch (m_type)
    {
        case OSC: return channel->name();
        case MIDI: return channel->lowerChannel();
        default: return QVariant();
    }
}

void QLCInputProfile::destroyChannels()
{
    /* Delete existing channels but leave the pointers there */
    QMutableMapIterator <quint32,QLCInputChannel*> it(m_channels);
    while (it.hasNext() == true)
        delete it.next().value();

    /* Clear the list of freed pointers */
    m_channels.clear();
}

bool QLCInputProfile::hasColorTable()
{
    return m_colorTable.isEmpty() ? false : true;
}

void QLCInputProfile::addColor(uchar value, QString label, QColor color)
{
    QPair<QString, QColor> lc;
    lc.first = label;
    lc.second = color;
    m_colorTable.insert(value, lc);
}

void QLCInputProfile::removeColor(uchar value)
{
    m_colorTable.remove(value);
}

QMap<uchar, QPair<QString, QColor> > QLCInputProfile::colorTable()
{
    return m_colorTable;
}

/********************************************************************
 * MIDI Channel table
 ********************************************************************/

bool QLCInputProfile::hasMidiChannelTable()
{
    return m_midiChannelTable.isEmpty() ? false : true;
}

void QLCInputProfile::addMidiChannel(uchar channel, QString label)
{
    m_midiChannelTable.insert(channel, label);
}

void QLCInputProfile::removeMidiChannel(uchar channel)
{
    m_midiChannelTable.remove(channel);
}

QMap<uchar, QString> QLCInputProfile::midiChannelTable()
{
    return m_midiChannelTable;
}

/****************************************************************************
 * Load & Save
 ****************************************************************************/

QLCInputProfile* QLCInputProfile::loader(const QString& path)
{
    QXmlStreamReader *doc = QLCFile::getXMLReader(path);
    if (doc == NULL || doc->device() == NULL || doc->hasError())
    {
        qWarning() << Q_FUNC_INFO << "Unable to load input profile from" << path;
        return NULL;
    }

    QLCInputProfile* profile = new QLCInputProfile();
    if (profile->loadXML(*doc) == false)
    {
        qWarning() << path << QString("%1\nLine %2, column %3")
                    .arg(doc->errorString())
                    .arg(doc->lineNumber())
                    .arg(doc->columnNumber());

        delete profile;
        profile = NULL;
    }
    else
    {
        profile->m_path = path;
    }

    QLCFile::releaseXMLReader(doc);

    return profile;
}

bool QLCInputProfile::loadColorTableXML(QXmlStreamReader &tableRoot)
{
    if (tableRoot.name() != KXMLQLCInputProfileColorTable)
    {
        qWarning() << Q_FUNC_INFO << "Color table node not found";
        return false;
    }

    tableRoot.readNextStartElement();

    do
    {
        if (tableRoot.name() == KXMLQLCInputProfileColor)
        {
            /* get value & color */
            uchar value = tableRoot.attributes().value(KXMLQLCInputProfileValue).toInt();
            QString label = tableRoot.attributes().value(KXMLQLCInputProfileLabel).toString();
            QColor color = QColor(tableRoot.attributes().value(KXMLQLCInputProfileColorRGB).toString());
            addColor(value, label, color);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown color table tag:" << tableRoot.name().toString();
        }
        tableRoot.skipCurrentElement();
    } while (tableRoot.readNextStartElement());

    return true;
}

bool QLCInputProfile::loadMidiChannelTableXML(QXmlStreamReader &tableRoot)
{
    if (tableRoot.name() != KXMLQLCInputProfileMidiChannelTable)
    {
        qWarning() << Q_FUNC_INFO << "MIDI channel table node not found";
        return false;
    }

    tableRoot.readNextStartElement();

    do
    {
        if (tableRoot.name() == KXMLQLCInputProfileMidiChannel)
        {
            /* get value & color */
            uchar value = tableRoot.attributes().value(KXMLQLCInputProfileValue).toInt();
            QString label = tableRoot.attributes().value(KXMLQLCInputProfileLabel).toString();
            addMidiChannel(value, label);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown MIDI channel table tag:" << tableRoot.name().toString();
        }
        tableRoot.skipCurrentElement();
    } while (tableRoot.readNextStartElement());

    return true;
}

/****************************************************************************
 * Surface type
 ****************************************************************************/

int QLCInputProfile::surfaceVersion() const
{
    return m_surfaceVersion;
}

void QLCInputProfile::setSurfaceVersion(int version)
{
    m_surfaceVersion = qMax(0, version);
}

QString QLCInputProfile::surfaceLayout() const
{
    return m_surfaceLayout;
}

void QLCInputProfile::setSurfaceLayout(const QString &layout)
{
    m_surfaceLayout = layout;
}

int QLCInputProfile::surfaceColumns() const
{
    return m_surfaceColumns;
}

void QLCInputProfile::setSurfaceColumns(int columns)
{
    m_surfaceColumns = qMax(0, columns);
}

quint32 QLCInputProfile::roleChannel(const QString &role) const
{
    for (auto it = m_channels.constBegin(); it != m_channels.constEnd(); ++it)
        if (it.value()->role() == role)
            return it.key();
    return QLCChannel::invalid();
}

QStringList QLCInputProfile::roleProblems() const
{
    QStringList out;
    QHash<QString, quint32> seen;
    for (auto it = m_channels.constBegin(); it != m_channels.constEnd(); ++it)
    {
        const QLCInputChannel *ich = it.value();
        const QString role = ich->role();
        if (role.isEmpty())
            continue;
        const QString where = QString("%1 (%2)").arg(ich->name()).arg(it.key() + 1);
        if (!QLCInputChannel::isValidRole(role))
            out << QString("%1: unknown role %2").arg(where, role);
        if (seen.contains(role))
            out << QString("%1: %2 is on channel %3 already").arg(where, role).arg(seen.value(role) + 1);
        else
            seen.insert(role, it.key());
        // The stop's Learn rule (control-surfaces.md "The emergency stop")
        if (role == QLatin1String("EmergencyStop") && ich->type() != QLCInputChannel::Button)
            out << QString("%1: the stop must be a button").arg(where);
        if (role == QLatin1String("GrandMaster") && ich->type() != QLCInputChannel::Slider)
            out << QString("%1: the Grand Master must be a fader").arg(where);
    }
    return out;
}

bool QLCInputProfile::loadXML(QXmlStreamReader& doc)
{
    if (doc.readNextStartElement() == false)
        return false;

    if (doc.name() == KXMLQLCInputProfile)
    {
        while (doc.readNextStartElement())
        {
            if (doc.name() == KXMLQLCCreator)
            {
                /* Ignore this block */
                doc.skipCurrentElement();
            }
            else if (doc.name() == KXMLQLCInputProfileManufacturer)
            {
                setManufacturer(doc.readElementText());
            }
            else if (doc.name() == KXMLQLCInputProfileModel)
            {
                setModel(doc.readElementText());
            }
            else if (doc.name() == KXMLQLCInputProfileType)
            {
                setType(stringToType(doc.readElementText()));
            }
            else if (doc.name() == KXMLQLCInputProfileMidiSendNoteOff)
            {
                setMidiSendNoteOff(doc.readElementText() != KXMLQLCFalse);
            }
            else if (doc.name() == KXMLQLCInputChannel)
            {
                QString str = doc.attributes().value(KXMLQLCInputChannelNumber).toString();
                if (str.isEmpty() == false)
                {
                    quint32 ch = str.toInt();
                    QLCInputChannel* ich = new QLCInputChannel();
                    if (ich->loadXML(doc) == true)
                        insertChannel(ch, ich);
                    else
                        delete ich;
                }
                else
                    doc.skipCurrentElement();
            }
            else if (doc.name() == KXMLQLCInputProfileColorTable)
            {
                loadColorTableXML(doc);
            }
            else if (doc.name() == KXMLQLCInputProfileMidiChannelTable)
            {
                loadMidiChannelTableXML(doc);
            }
            else if (doc.name() == KXMLQLCInputProfileMatch)
            {
                const QString m = doc.readElementText().trimmed();
                if (!m.isEmpty())
                    m_deviceMatches << m;
            }
            else if (doc.name() == KXMLQLCInputProfileMatchPort)
            {
                const QString m = doc.readElementText().trimmed();
                if (!m.isEmpty())
                    m_devicePorts << m;
            }
            else if (doc.name() == KXMLQLCInputProfileMatchAsk)
            {
                const QString m = doc.readElementText().trimmed();
                if (!m.isEmpty())
                    m_deviceAsks << m;
            }
            else if (doc.name() == KXMLQLCInputProfileSurface)
            {
                const QXmlStreamAttributes attrs = doc.attributes();
                setSurfaceVersion(attrs.value("Version").toInt());
                setSurfaceLayout(attrs.value("Layout").toString());
                setSurfaceColumns(attrs.value("Columns").toInt());
                doc.skipCurrentElement();
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "Unknown input profile tag:" << doc.name().toString();
                doc.skipCurrentElement();
            }
        }

        return true;
    }
    else
    {
        qWarning() << Q_FUNC_INFO << "Input profile not found";
        return false;
    }
}

bool QLCInputProfile::saveXML(const QString& fileName)
{
    /* Written whole or not at all, and only THIS file flushed to disk.
       A global sync() used to follow (since the original import), which
       flushes every mounted volume -- an external disk, a network share,
       another build's output -- and blocked for half a minute and more on a
       busy machine (the save test took 29 s of a 40-56 s run under the
       gate). Same fix as QLCFixtureDefCache::storeFixtureDef(). */
    QSaveFile file(fileName);
    if (file.open(QIODevice::WriteOnly) == false)
    {
        qWarning() << Q_FUNC_INFO << "Unable to write to" << fileName;
        return false;
    }

    QXmlStreamWriter doc(&file);
    doc.setAutoFormatting(true);
    doc.setAutoFormattingIndent(1);
    QLCFile::writeXMLHeader(&doc, KXMLQLCInputProfile);

    doc.writeTextElement(KXMLQLCInputProfileManufacturer, m_manufacturer);
    doc.writeTextElement(KXMLQLCInputProfileModel, m_model);
    doc.writeTextElement(KXMLQLCInputProfileType, typeToString(m_type));

    if (midiSendNoteOff() == false)
        doc.writeTextElement(KXMLQLCInputProfileMidiSendNoteOff, QString(KXMLQLCFalse));

    for (const QString &m : std::as_const(m_deviceMatches))
        doc.writeTextElement(KXMLQLCInputProfileMatch, m);
    for (const QString &m : std::as_const(m_devicePorts))
        doc.writeTextElement(KXMLQLCInputProfileMatchPort, m);
    for (const QString &m : std::as_const(m_deviceAsks))
        doc.writeTextElement(KXMLQLCInputProfileMatchAsk, m);

    /* A surface type says so; any other profile saves as it always did */
    if (isSurfaceType())
    {
        doc.writeStartElement(KXMLQLCInputProfileSurface);
        doc.writeAttribute("Version", QString::number(m_surfaceVersion));
        if (!m_surfaceLayout.isEmpty())
            doc.writeAttribute("Layout", m_surfaceLayout);
        if (m_surfaceColumns > 0)
            doc.writeAttribute("Columns", QString::number(m_surfaceColumns));
        doc.writeEndElement();
    }

    /* Write channels to the document */
    QMapIterator <quint32, QLCInputChannel*> it(m_channels);
    while (it.hasNext() == true)
    {
        it.next();
        it.value()->saveXML(&doc, it.key());
    }

    if (hasColorTable())
    {
        doc.writeStartElement(KXMLQLCInputProfileColorTable);

        QMapIterator <uchar, QPair<QString, QColor>> it(m_colorTable);
        while (it.hasNext() == true)
        {
            it.next();
            QPair<QString, QColor> lc = it.value();
            doc.writeStartElement(KXMLQLCInputProfileColor);
            doc.writeAttribute(KXMLQLCInputProfileValue, QString::number(it.key()));
            doc.writeAttribute(KXMLQLCInputProfileLabel, lc.first);
            doc.writeAttribute(KXMLQLCInputProfileColorRGB, lc.second.name());
            doc.writeEndElement();
        }

        doc.writeEndElement();
    }

    if (hasMidiChannelTable())
    {
        doc.writeStartElement(KXMLQLCInputProfileMidiChannelTable);

        QMapIterator <uchar, QString> it(m_midiChannelTable);
        while (it.hasNext() == true)
        {
            it.next();
            doc.writeStartElement(KXMLQLCInputProfileMidiChannel);
            doc.writeAttribute(KXMLQLCInputProfileValue, QString::number(it.key()));
            doc.writeAttribute(KXMLQLCInputProfileLabel, it.value());
            doc.writeEndElement();

        }
        doc.writeEndElement();
    }

    /* End the document and close all the open elements */
    doc.writeEndDocument();
    // Not doc.hasError(): that is a character XML can't hold, left out of a name.
    if (file.commit() == false)
    {
        qWarning() << Q_FUNC_INFO << "Unable to write to" << fileName;
        return false;
    }

    m_path = fileName;
    return true;
}


namespace
{
/* Words a board's port adds to its name ("APC64 DAW", "APC mini mk2
   Control", "USB2.0-MIDI Port 1"), and words of no model ("Akai
   Professional"): none of them tells one board model from another. */
bool isPortWord(const QString &w)
{
    static const QSet<QString> words = {
        QStringLiteral("daw"), QStringLiteral("notes"), QStringLiteral("note"), QStringLiteral("midi"),
        QStringLiteral("custom"), QStringLiteral("control"), QStringLiteral("controls"),
        QStringLiteral("port"), QStringLiteral("in"), QStringLiteral("out"), QStringLiteral("mixer"),
        QStringLiteral("keys"), QStringLiteral("plugin"), QStringLiteral("session"), QStringLiteral("usb") };
    if (words.contains(w))
        return true;
    bool num = false;
    w.toInt(&num);
    return num;
}
}

QStringList QLCInputProfile::deviceWords(const QString &deviceName)
{
    QString name = deviceName.trimmed();
    // Windows numbers a second port of one name "2- APC MINI".
    static const QRegularExpression unit(QStringLiteral("^\\d+- "));
    name.remove(unit);
    // macOS adds the device after an entity's port: "APC64 DAW (APC64)".
    static const QRegularExpression suffix(QStringLiteral("\\s*\\([^()]*\\)\\s*$"));
    name.remove(suffix);
    static const QRegularExpression sep(QStringLiteral("[\\s|:,_]+"));
    QStringList out;
    for (const QString &w : name.toLower().split(sep, Qt::SkipEmptyParts))
        out << w;
    return out;
}

int QLCInputProfile::deviceMatchScore(const QString &deviceName) const
{
    if (m_deviceMatches.isEmpty())
        return 0;
    QString name = deviceName.trimmed();
    static const QRegularExpression unit(QStringLiteral("^\\d+- "));
    name.remove(unit);
    const QStringList words = deviceWords(deviceName);
    QSet<QString> maker;
    for (const QString &w : deviceWords(m_manufacturer))
        maker << w;
    maker << QStringLiteral("professional") << QStringLiteral("pro");

    // A board with several ports: its Match names the port it is used on.
    bool multiPort = false;
    for (const QString &m : m_deviceMatches)
        for (const QString &w : deviceWords(QString(m).remove(QLatin1Char('*')).remove(QLatin1Char('?'))))
            multiPort = multiPort || isPortWord(w);

    int best = 0;
    for (const QString &m : m_deviceMatches)
    {
        // The name as the system gives it, a glob: the strongest.
        const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(m.trimmed(), QRegularExpression::NonPathWildcardConversion),
                                    QRegularExpression::CaseInsensitiveOption);
        const QStringList pw = deviceWords(QString(m).remove(QLatin1Char('*')).remove(QLatin1Char('?')));
        if (re.match(name).hasMatch())
        {
            best = qMax(best, 1000 + int(pw.size()));
            continue;
        }
        /* Else the model's words anywhere in the name, case and the port's
           suffix aside; any other word must be a port's or the maker's
           ("Akai APC40 mkII MIDI 1"), never another model's ("APC40" is not
           in "APC40 mkII"). A port word of a board whose Match names its
           port means another of its ports ("APC64 Notes"). */
        if (pw.isEmpty() || pw.size() > words.size())
            continue;
        for (int i = 0; i + pw.size() <= words.size(); ++i)
        {
            if (words.mid(i, pw.size()) != pw)
                continue;
            bool ok = true;
            for (int j = 0; j < words.size() && ok; ++j)
            {
                if (j >= i && j < i + pw.size())
                    continue;
                const QString &w = words.at(j);
                if (maker.contains(w))
                    continue;
                ok = isPortWord(w) && !multiPort;
            }
            if (ok)
                best = qMax(best, 100 + int(pw.size()));
            break;
        }
    }
    return best;
}

bool QLCInputProfile::matchesDevice(const QString &deviceName) const
{
    return deviceMatchScore(deviceName) > 0;
}

bool QLCInputProfile::isOtherPortOf(const QString &deviceName) const
{
    if (m_deviceMatches.isEmpty() || matchesDevice(deviceName))
        return false;
    // A port the profile names outright ("X-Touch EXT": its 5-pin DIN jacks).
    {
        QString name = deviceName.trimmed();
        static const QRegularExpression unit(QStringLiteral("^\\d+- "));
        name.remove(unit);
        for (const QString &m : m_devicePorts)
            if (QRegularExpression(QRegularExpression::wildcardToRegularExpression(m.trimmed(), QRegularExpression::NonPathWildcardConversion),
                                   QRegularExpression::CaseInsensitiveOption).match(name).hasMatch())
                return true;
    }
    const QStringList words = deviceWords(deviceName);
    for (const QString &m : m_deviceMatches)
    {
        // The model: the Match without its port words ("APC64 DAW" -> "APC64").
        QStringList model;
        bool hadPort = false;
        for (const QString &w : deviceWords(QString(m).remove(QLatin1Char('*')).remove(QLatin1Char('?'))))
        {
            if (isPortWord(w))
                hadPort = true;
            else
                model << w;
        }
        if (!hadPort || model.isEmpty() || model.size() >= words.size())
            continue;
        for (int i = 0; i + model.size() <= words.size(); ++i)
            if (words.mid(i, model.size()) == model)
            {
                bool rest = true;
                for (int j = 0; j < words.size(); ++j)
                    if ((j < i || j >= i + model.size()) && !isPortWord(words.at(j)))
                        rest = false;
                if (rest)
                    return true;
            }
    }
    return false;
}

bool QLCInputProfile::asksForDevice(const QString &deviceName) const
{
    QString name = deviceName.trimmed();
    static const QRegularExpression unit(QStringLiteral("^\\d+- "));
    name.remove(unit);
    for (const QString &m : m_deviceAsks)
    {
        const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(m.trimmed(), QRegularExpression::NonPathWildcardConversion),
                                    QRegularExpression::CaseInsensitiveOption);
        if (re.match(name).hasMatch())
            return true;
    }
    return false;
}
