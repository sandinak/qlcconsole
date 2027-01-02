/*
  Q Light Controller Plus
  fixture.cpp

  Copyright (C) Heikki Junnila
                Massimo Callegari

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
#include <QXmlStreamWriter>
#include <QString>
#include <QtMath>
#include <algorithm>
#include <utility>
#include <QDebug>
#include "outputrulekeeper.h"
#include <QMutex>
#include <QCoreApplication>

#include "qlcfixturedefcache.h"
#include "fixturedefcheck.h"
#include "channelmodifier.h"
#include "qlcmodifierscache.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfile.h"
#include "inputoutputmap.h"

#include "wledfixture.h"
#include "fixture.h"
#include "betweenframes.h"
#include "fixturerest.h"
#include "doc.h"

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Fixture::Fixture(QObject* parent)
    : QObject(parent)
    , m_id(Fixture::invalidId())
    , m_address(0)
    , m_patched(true)
    , m_addressClash(false)
    , m_connection(Dmx)
    , m_crossUniverse(false)
    , m_channels(0)
    , m_fixtureDef(NULL)
    , m_fixtureMode(NULL)
{
}

Fixture::~Fixture()
{
    /* A generic dimmer's definition is this fixture's own (genericDimmerDef()
       makes one per fixture, setFixtureDefinition() deletes the one it
       replaces): the last one goes with the fixture. It leaked, about 50 KB
       per show open. Known from the flag, never by asking the definition:
       a cached one may be gone already (the Doc deletes its cache before
       its child fixtures). */
    if (m_ownsFixtureDef)
        delete m_fixtureDef;
}

bool Fixture::operator<(const Fixture& fxi)
{
    if (m_address < fxi.m_address)
        return true;
    else
        return false;
}

/*****************************************************************************
 * Fixture ID
 *****************************************************************************/

void Fixture::setID(quint32 id)
{
    m_id = id;
    emit changed(m_id);
}

quint32 Fixture::id() const
{
    return m_id;
}

quint32 Fixture::invalidId()
{
    return UINT_MAX;
}

/*****************************************************************************
 * Name
 *****************************************************************************/

std::atomic<quint32> Fixture::s_guessEpoch { 1 };

namespace
{
QMutex &guessListenersMutex()
{
    static QMutex m;
    return m;
}
QList<QPair<const void *, std::function<void(const void *)>>> &guessListeners()
{
    static QList<QPair<const void *, std::function<void(const void *)>>> l;
    return l;
}
}

void Fixture::invalidateGuesses(const void *context)
{
    s_guessEpoch.fetch_add(1, std::memory_order_relaxed);
    QList<QPair<const void *, std::function<void(const void *)>>> copy;
    {
        QMutexLocker locker(&guessListenersMutex());
        copy = guessListeners();
    }
    for (const auto &l : copy)
        l.second(context);
}

void Fixture::addGuessListener(const void *owner, const std::function<void(const void *)> &listener)
{
    QMutexLocker locker(&guessListenersMutex());
    guessListeners().append(qMakePair(owner, listener));
}

void Fixture::removeGuessListener(const void *owner)
{
    QMutexLocker locker(&guessListenersMutex());
    auto &l = guessListeners();
    for (int i = int(l.size()) - 1; i >= 0; --i)
        if (l.at(i).first == owner)
            l.removeAt(i);
}

void Fixture::setName(const QString& name)
{
    m_name = name;
    invalidateGuess();
    emit changed(m_id);
}

QString Fixture::name() const
{
    return m_name;
}

/*****************************************************************************
 * Fixture type
 *****************************************************************************/

QString Fixture::typeString()
{
    if (m_fixtureDef != NULL)
        return m_fixtureDef->typeToString(m_fixtureDef->type());
    else
        return QString(KXMLFixtureDimmer);
}

QLCFixtureDef::FixtureType Fixture::type() const
{
    if (m_fixtureDef != NULL)
        return m_fixtureDef->type();
    else
        return QLCFixtureDef::Dimmer;
}

/*****************************************************************************
 * Universe
 *****************************************************************************/

void Fixture::setUniverse(quint32 universe)
{
    /* The universe part is stored above the lowest 9 bits */
    m_address = (m_address & 0x01FF) | (universe << 9);

    emit changed(m_id);
}

quint32 Fixture::universe() const
{
    /* The universe part is stored above the lowest 9 bits */
    return (m_address >> 9);
}

void Fixture::setCrossUniverse(bool enable)
{
    m_crossUniverse = enable;
}

bool Fixture::crossUniverse() const
{
    return m_crossUniverse;
}

/*****************************************************************************
 * Address
 *****************************************************************************/

void Fixture::setAddress(quint32 address)
{
    /* Don't allow more than 512 channels per universe */
    if (address > 511)
        return;

    /* The address part is stored in the lowest 9 bits. Keep every bit
       above them: masking with 0xFE00 kept only 7 bits of the universe,
       so re-addressing a fixture on universe 128+ moved it 128 down. */
    m_address = (m_address & ~quint32(0x01FF)) | (address & 0x01FF);

    emit changed(m_id);
}

quint32 Fixture::address() const
{
    /* The address part is stored in the lowest 9 bits */
    return (m_address & 0x01FF);
}

quint32 Fixture::universeAddress() const
{
    return m_address;
}

/*****************************************************************************
 * Channels
 *****************************************************************************/

void Fixture::setChannels(quint32 channels)
{
    if (m_fixtureDef == NULL && m_fixtureMode == NULL)
    {
        QLCFixtureDef *fixtureDef = genericDimmerDef(channels);
        QLCFixtureMode *fixtureMode = genericDimmerMode(fixtureDef, channels);
        setFixtureDefinition(fixtureDef, fixtureMode);
    }
    else
    {
        if ((quint32)m_fixtureMode->channels().size() != channels)
        {
            QLCFixtureDef *fixtureDef = genericDimmerDef(channels);
            QLCFixtureMode *fixtureMode = genericDimmerMode(fixtureDef, channels);
            setFixtureDefinition(fixtureDef, fixtureMode);
        }
    }

    m_channels = channels;

    emit changed(m_id);
}

quint32 Fixture::channels() const
{
    if (m_fixtureDef != NULL && m_fixtureMode != NULL)
        return m_fixtureMode->channels().size();
    else
        return m_channels;
}

const QLCChannel* Fixture::channel(quint32 channel) const
{
    if (m_fixtureDef != NULL && m_fixtureMode != NULL)
        return m_fixtureMode->channel(channel);
    else
        return NULL;
}

quint32 Fixture::channelAddress(quint32 channel) const
{
    if (channel < channels())
        return universeAddress() + channel;
    else
        return QLCChannel::invalid();
}

quint32 Fixture::channel(QLCChannel::Group group,
    QLCChannel::PrimaryColour color) const
{
    if (m_fixtureDef == NULL && m_fixtureMode == NULL)
    {
        /* There's just one generic channel object with "Intensity" as
           its name that is the same for all channel numbers. So
           there's really no point in returning 0 or any otherwise
           valid channel number here. Which one of them the user would
           want to get? */
        return QLCChannel::invalid();
    }
    else
    {
        /* Search for the channel name (and group) from our list */
        for (quint32 i = 0; i < quint32(m_fixtureMode->channels().size()); i++)
        {
            const QLCChannel* ch = m_fixtureMode->channel(i);
            Q_ASSERT(ch != NULL);

            if (group != QLCChannel::NoGroup && ch->group() != group)
            {
                /* Given group name doesn't match */
                continue;
            }
            else if (group != QLCChannel::Intensity || ch->colour() == color)
            {
                /* Found the channel */
                return i;
            }
        }

        /* Went thru all channels but a match was not found */
        return QLCChannel::invalid();
    }
}

QSet <quint32> Fixture::channels(QLCChannel::Group group, QLCChannel::PrimaryColour color) const
{
    QSet <quint32> set;
    if (m_fixtureDef != NULL && m_fixtureMode != NULL)
    {
        /* Search for the channel name (and group) from our list */
        for (quint32 i = 0; i < quint32(m_fixtureMode->channels().size()); i++)
        {
            const QLCChannel* ch = m_fixtureMode->channel(i);
            Q_ASSERT(ch != NULL);

            if (group != QLCChannel::NoGroup && ch->group() != group)
            {
                /* Given group name doesn't match */
                continue;
            }
            else if (group != QLCChannel::Intensity || ch->colour() == color)
            {
                /* Found the channel */
                set << i;
            }
        }
    }

    return set;
}

quint32 Fixture::channelNumber(int type, int controlByte, int head) const
{
    if (m_fixtureMode == NULL || head < 0 || head >= m_fixtureMode->heads().size())
        return QLCChannel::invalid();

    return m_fixtureMode->heads().at(head).channelNumber(type, controlByte);
}

quint32 Fixture::masterIntensityChannel() const
{
    if (m_fixtureMode == NULL)
        return QLCChannel::invalid();

    return m_fixtureMode->masterIntensityChannel();
}

QVector <quint32> Fixture::rgbChannels(int head) const
{
    if (m_fixtureMode == NULL || head < 0 || head >= m_fixtureMode->heads().size())
        return QVector <quint32> ();

    return m_fixtureMode->heads().at(head).rgbChannels();
}

QVector<QVector<quint32> > Fixture::rgbChannelSets(int head) const
{
    if (m_fixtureMode == NULL || head < 0 || head >= m_fixtureMode->heads().size())
        return QVector<QVector<quint32> > ();

    return m_fixtureMode->heads().at(head).rgbChannelSets();
}

QVector <quint32> Fixture::cmyChannels(int head) const
{
    if (m_fixtureMode == NULL || head < 0 || head >= m_fixtureMode->heads().size())
        return QVector <quint32> ();

    return m_fixtureMode->heads().at(head).cmyChannels();
}

/**
 * Some moving heads map only a sub-range of their Pan/Tilt channel to absolute
 * (indexed) positioning, reserving the rest of the range for continuous
 * rotation at variable speed/direction (e.g. the Junman 2-head: DMX 0-127 =
 * indexed position, 128-255 = spin). When such a band is declared in the
 * fixture definition with a RotationIndexed capability, position math must
 * scale the physical degree range across THAT band only — otherwise a computed
 * angle spills into the rotation zone and the head spins instead of pointing.
 *
 * Returns the 16-bit [lo, hi] band the degrees should map into. Defaults to the
 * full 0..65535 range when no indexed capability is present, which reproduces
 * stock QLC+ behaviour for every ordinary fixture.
 */
static void indexedPositionBand(const QLCChannel *msbChannel, quint32 &lo16, quint32 &hi16)
{
    lo16 = 0;
    hi16 = 65535;

    if (msbChannel == NULL)
        return;

    foreach (const QLCCapability *cap, msbChannel->capabilities())
    {
        if (cap->preset() == QLCCapability::RotationIndexed)
        {
            // Capability min/max are 8-bit DMX values on the MSB channel.
            lo16 = quint32(cap->min()) << 8;
            hi16 = (quint32(cap->max()) << 8) | 0x00FF;
            return;
        }
    }
}

bool Fixture::positionBand(const QLCChannel *ch, uchar &lo, uchar &hi)
{
    quint32 lo16, hi16;
    indexedPositionBand(ch, lo16, hi16);
    lo = uchar(lo16 >> 8);
    hi = uchar(hi16 >> 8);
    return lo != 0 || hi != 255;
}

double Fixture::positionFraction(const QLCChannel *ch, double dmx, bool fine)
{
    uchar lo = 0, hi = 255;
    positionBand(ch, lo, hi);
    if (hi <= lo)
        return 0.0;
    /* With a fine byte the band runs to the top of its last coarse step
       (positionToValues() spreads it over lo16..hi16, hi16 = hi:255): over
       hi - lo alone, a 540 degree head read back up to 2 degrees long. */
    const double span = double(hi - lo) + (fine ? 255.0 / 256.0 : 0.0);
    return qBound(0.0, (dmx - double(lo)) / span, 1.0);
}

/* The 16-bit value @p frac (0..1) of the way across band [lo16, hi16]. A
   coarse-only channel with an indexed band is placed on the NEAREST step, the
   exact inverse of Fixture::positionFraction(): truncated, a two-arm beam's
   128 steps for 360 degrees put every head up to 2.8 degrees short, about
   30 cm at a 6 m throw. A full-range channel keeps stock QLC+'s mapping. */
static quint16 bandValue(qreal frac, quint32 lo16, quint32 hi16, bool hasFine)
{
    if (!hasFine && (lo16 != 0 || hi16 != 65535))
    {
        const int lo = int(lo16 >> 8), hi = int(hi16 >> 8);
        return quint16(qBound(lo, qRound(lo + frac * (hi - lo)), hi) << 8);
    }
    return static_cast<quint16>(lo16 + frac * (hi16 - lo16));
}

QList<SceneValue> Fixture::positionToValues(int type, float degrees, bool isRelative, int head)
{
    QList<SceneValue> posList;
    // cache a list of channels processed, to avoid duplicates
    QList<quint32> chDone;

    if (m_fixtureMode == NULL)
        return posList;

    QLCPhysical phy = fixtureMode()->physical();
    qreal headDegrees = degrees, maxDegrees;

    if (type == QLCChannel::Pan)
    {
        maxDegrees = effectiveBeam().panMax;
        if (maxDegrees <= 0) maxDegrees = 360;      // no pan channel: nothing below uses it

        for (int i = 0; i < heads(); i++)
        {
            if (head >= 0 && i != head)
                continue;
            quint32 panMSB = channelNumber(QLCChannel::Pan, QLCChannel::MSB, i);
            if (panMSB == QLCChannel::invalid() || chDone.contains(panMSB))
                continue;
            quint32 panLSB = channelNumber(QLCChannel::Pan, QLCChannel::LSB, i);

            // Honour an indexed-position band if the fixture declares one
            // (otherwise lo/hi span the full 0..65535 channel range).
            quint32 lo16, hi16;
            indexedPositionBand(m_fixtureMode->channel(panMSB), lo16, hi16);

            if (isRelative)
            {
                // degrees is a relative value upon the current value.
                // Recalculate absolute degrees from the current channel value,
                // inverting the band mapping.
                quint32 cur = quint32(channelValueAt(panMSB)) << 8;
                if (panLSB != QLCChannel::invalid())
                    cur |= channelValueAt(panLSB);

                qreal chDegrees = (hi16 > lo16)
                    ? maxDegrees * (qreal(qBound(lo16, cur, hi16)) - lo16) / (hi16 - lo16)
                    : 0.0;
                headDegrees = qBound(0.0, chDegrees + qreal(degrees), maxDegrees);
            }

            // Clamp to the band so an out-of-range angle can never spill into
            // the rotation zone of a split channel.
            qreal frac = qBound(0.0, headDegrees / maxDegrees, 1.0);
            quint16 degToDmx = bandValue(frac, lo16, hi16, panLSB != QLCChannel::invalid());
            posList.append(SceneValue(id(), panMSB, static_cast<uchar>(degToDmx >> 8)));

            if (panLSB != QLCChannel::invalid())
                posList.append(SceneValue(id(), panLSB, static_cast<uchar>(degToDmx & 0x00FF)));

            qDebug() << "[positionToValues] Pan MSB idx:" << panMSB << "LSB idx:" << panLSB << "value" << QString::number(degToDmx, 16);

            chDone.append(panMSB);
        }
    }
    else if (type == QLCChannel::Tilt)
    {
        maxDegrees = effectiveBeam().tiltMax;
        if (maxDegrees <= 0) maxDegrees = 270;

        for (int i = 0; i < heads(); i++)
        {
            if (head >= 0 && i != head)
                continue;
            quint32 tiltMSB = channelNumber(QLCChannel::Tilt, QLCChannel::MSB, i);
            if (tiltMSB == QLCChannel::invalid() || chDone.contains(tiltMSB))
                continue;
            quint32 tiltLSB = channelNumber(QLCChannel::Tilt, QLCChannel::LSB, i);

            // Honour an indexed-position band if the fixture declares one
            // (otherwise lo/hi span the full 0..65535 channel range).
            quint32 lo16, hi16;
            indexedPositionBand(m_fixtureMode->channel(tiltMSB), lo16, hi16);

            if (isRelative)
            {
                // degrees is a relative value upon the current value.
                // Recalculate absolute degrees from the current channel value,
                // inverting the band mapping.
                quint32 cur = quint32(channelValueAt(tiltMSB)) << 8;
                if (tiltLSB != QLCChannel::invalid())
                    cur |= channelValueAt(tiltLSB);

                qreal chDegrees = (hi16 > lo16)
                    ? maxDegrees * (qreal(qBound(lo16, cur, hi16)) - lo16) / (hi16 - lo16)
                    : 0.0;
                headDegrees = qBound(0.0, chDegrees + qreal(degrees), maxDegrees);
            }

            // Clamp to the band so an out-of-range angle can never spill into
            // the rotation zone of a split channel.
            qreal frac = qBound(0.0, headDegrees / maxDegrees, 1.0);
            quint16 degToDmx = bandValue(frac, lo16, hi16, tiltLSB != QLCChannel::invalid());
            posList.append(SceneValue(id(), tiltMSB, static_cast<uchar>(degToDmx >> 8)));

            if (tiltLSB != QLCChannel::invalid())
                posList.append(SceneValue(id(), tiltLSB, static_cast<uchar>(degToDmx & 0x00FF)));

            qDebug() << "[positionToValues] Tilt MSB idx:" << tiltMSB << "LSB idx:" << tiltLSB << "value" << QString::number(degToDmx, 16);

            chDone.append(tiltMSB);
        }

    }

    return posList;
}

QList<SceneValue> Fixture::zoomToValues(float degrees, bool isRelative)
{
    QList<SceneValue> chList;

    if (m_fixtureMode == NULL)
        return chList;

    QLCPhysical phy = fixtureMode()->physical();
    if (!isRelative)
        degrees = qBound(float(phy.lensDegreesMin()), degrees, float(phy.lensDegreesMax()));

    float deltaDegrees = phy.lensDegreesMax() - phy.lensDegreesMin();
    // delta : 0xFFFF = deg : x
    quint16 degToDmx = ((qAbs(degrees) - (isRelative ? 0 : float(phy.lensDegreesMin()))) * 65535.0) / deltaDegrees;
    qDebug() << "Degrees" << degrees << "DMX" << QString::number(degToDmx, 16);

    for (quint32 i = 0; i < quint32(m_fixtureMode->channels().size()); i++)
    {
        const QLCChannel *ch = m_fixtureMode->channel(i);

        if (ch->group() != QLCChannel::Beam)
            continue;

        if (ch->preset() != QLCChannel::BeamZoomBigSmall &&
            ch->preset() != QLCChannel::BeamZoomSmallBig &&
            ch->preset() != QLCChannel::BeamZoomFine)
            continue;

        if (isRelative)
        {
            // degrees is a relative value upon the current value.
            // Recalculate absolute degrees here
            qreal divider = ch->controlByte() == QLCChannel::MSB ? 256.0 : 65536.0;
            uchar currDmxValue = ch->preset() == QLCChannel::BeamZoomBigSmall ? UCHAR_MAX - channelValueAt(i) : channelValueAt(i);
            float chDegrees = float((phy.lensDegreesMax() - phy.lensDegreesMin()) / divider) * float(currDmxValue);

            qDebug() << "Relative channel degrees:" << chDegrees << "MSB?" << ch->controlByte();

            quint16 currDmxVal = (chDegrees * 65535.0) / deltaDegrees;
            if (degrees > 0)
                degToDmx = qBound(0, currDmxVal + degToDmx, 65535);
            else
                degToDmx = qBound(0, currDmxVal - degToDmx, 65535);
        }

        if (ch->controlByte() == QLCChannel::MSB)
        {
            if (ch->preset() == QLCChannel::BeamZoomBigSmall)
                chList.append(SceneValue(id(), i, static_cast<uchar>(UCHAR_MAX - (degToDmx >> 8))));
            else
                chList.append(SceneValue(id(), i, static_cast<uchar>(degToDmx >> 8)));
        }
        else if (ch->controlByte() == QLCChannel::LSB)
        {
            chList.append(SceneValue(id(), i, static_cast<uchar>(degToDmx & 0x00FF)));
        }
    }

    return chList;
}

void Fixture::setExcludeFadeChannels(QList<int> indices)
{
    if (indices.count() > (int)channels())
        return;

    m_excludeFadeIndices = indices;
}

QList<int> Fixture::excludeFadeChannels()
{
    return m_excludeFadeIndices;
}

void Fixture::setChannelCanFade(int idx, bool canFade)
{
    if (canFade == false && m_excludeFadeIndices.contains(idx) == false)
    {
        m_excludeFadeIndices.append(idx);
        std::sort(m_excludeFadeIndices.begin(), m_excludeFadeIndices.end());
    }
    else if (canFade == true && m_excludeFadeIndices.contains(idx) == true)
    {
        m_excludeFadeIndices.removeOne(idx);
    }
}

bool Fixture::channelCanFade(int index)
{
    if (m_excludeFadeIndices.contains(index))
        return false;

    return true;
}

void Fixture::setForcedHTPChannels(QList<int> indices)
{
    if (indices.count() > (int)channels())
        return;
    m_forcedHTPIndices = indices;
    // cross check: if a channel is forced HTP it must be removed from
    // the forced LTP list (if present)
    for (int i = 0; i < m_forcedHTPIndices.count(); i++)
        m_forcedLTPIndices.removeAll(m_forcedHTPIndices.at(i));
}

QList<int> Fixture::forcedHTPChannels()
{
    return m_forcedHTPIndices;
}

void Fixture::setForcedLTPChannels(QList<int> indices)
{
    if (indices.count() > (int)channels())
        return;
    m_forcedLTPIndices = indices;
    // cross check: if a channel is forced LTP it must be removed from
    // the forced HTP list (if present)
    for (int i = 0; i < m_forcedLTPIndices.count(); i++)
        m_forcedHTPIndices.removeAll(m_forcedLTPIndices.at(i));
}

QList<int> Fixture::forcedLTPChannels()
{
    return m_forcedLTPIndices;
}

void Fixture::setChannelModifier(quint32 idx, ChannelModifier *mod)
{
    if (idx >= channels())
        return;

    if (mod == NULL)
    {
        m_channelModifiers.remove(idx);
        return;
    }

    qDebug() << Q_FUNC_INFO << idx << mod->name();
    m_channelModifiers[idx] = mod;
}

ChannelModifier *Fixture::channelModifier(quint32 idx) const
{
    return m_channelModifiers.value(idx, NULL);
}

QList<quint32> Fixture::missingModifierChannels() const
{
    QList<quint32> list;
    for (auto it = m_channelModifiers.constBegin(); it != m_channelModifiers.constEnd(); ++it)
        if (it.value() != NULL && it.value()->isMissing())
            list << it.key();
    return list;
}

uchar Fixture::levelCeiling(quint32 idx) const
{
    const QLCChannel *ch = channel(idx);
    if (ch == NULL || ch->group() != QLCChannel::Intensity)
        return UCHAR_MAX;
    const uchar ceiling = ch->dimmerCeiling();
    const ChannelModifier *mod = ceiling < UCHAR_MAX ? m_channelModifiers.value(idx, NULL) : NULL;
    if (mod == NULL)
        return ceiling;
    int top = -1;
    while (top < UCHAR_MAX && mod->getValue(uchar(top + 1)) <= ceiling)
        top++;
    return top > 0 ? uchar(top) : ceiling;
}

uchar Fixture::levelToValue(quint32 idx, uchar level) const
{
    return uchar(int(level) * int(levelCeiling(idx)) / UCHAR_MAX);
}

/*********************************************************************
 * Channel info
 *********************************************************************/

void Fixture::setPreviewValue(quint32 channel, uchar value)
{
    if (isPatched())
        return;
    {
        QMutexLocker locker(&m_channelsInfoMutex);
        if (int(channel) >= m_values.size() || uchar(m_values.at(int(channel))) == value)
            return;
        m_values[int(channel)] = char(value);
    }
    emit valuesChanged();
}

bool Fixture::setChannelValues(const QByteArray &values)
{
    const int addr = address();
    if (addr >= values.size())
        return false;

    const int chNum = qMin(values.size() - addr, (int)channels());
    bool changed = false;

    // Most of the times there are no changes,
    // so the lock is inside the cycle
    for (int i = 0; i < chNum; i++)
    {
        if (m_values.at(i) != values.at(i + addr))
        {
            changed = true;
            QMutexLocker locker(&m_channelsInfoMutex);
            m_values[i] = values.at(i + addr);
            checkAlias(i, m_values[i]);
        }
    }

    if (changed == true)
        emit valuesChanged();

    return changed;
}

bool Fixture::setUniverseChannelValues(quint32 universe, const QByteArray &values)
{
    if (universe == this->universe())
        return setChannelValues(values);
    const quint32 first = universeAddress();
    const quint32 n = channels();
    const quint32 from = universe << 9;
    if (n == 0 || from + 512 <= first || from >= first + n)
        return false;
    // Its channels in this universe: from (its index there) on.
    const int offset = int(from - first);
    const int chNum = qMin(values.size(), int(qMin(quint32(512), first + n - from)));
    bool changed = false;
    for (int i = 0; i < chNum; i++)
    {
        const int idx = offset + i;
        if (idx >= m_values.size())
            break;
        if (m_values.at(idx) != values.at(i))
        {
            changed = true;
            QMutexLocker locker(&m_channelsInfoMutex);
            m_values[idx] = values.at(i);
            checkAlias(idx, m_values[idx]);
        }
    }
    if (changed)
        emit valuesChanged();
    return changed;
}

bool Fixture::setOwnChannelValues(const QByteArray &values)
{
    const int chNum = qMin(int(values.size()), int(m_values.size()));
    bool changed = false;
    for (int i = 0; i < chNum; i++)
    {
        if (m_values.at(i) != values.at(i))
        {
            changed = true;
            QMutexLocker locker(&m_channelsInfoMutex);
            m_values[i] = values.at(i);
            checkAlias(i, m_values[i]);
        }
    }

    if (changed == true)
        emit valuesChanged();

    return changed;
}

QByteArray Fixture::channelValues()
{
    QMutexLocker locker(&m_channelsInfoMutex);
    return m_values;
}

uchar Fixture::channelValueAt(int idx)
{
    QMutexLocker locker(&m_channelsInfoMutex);
    if (idx >= 0 && idx < m_values.length())
        return (uchar)m_values.at(idx);
    return 0;
}

void Fixture::checkAlias(int chIndex, uchar value)
{
    if (chIndex < 0 || chIndex >= m_aliasInfo.count() ||
        m_aliasInfo[chIndex].m_hasAlias == false)
        return;

    // If the channel @chIndex has aliases, check
    // if replacements are to be done
    QLCCapability *cap = m_fixtureMode->channel(chIndex)->searchCapability(value);
    if (cap == NULL || cap == m_aliasInfo[chIndex].m_currCap)
        return;

    // first, revert any channel replaced to the original channel set
    foreach (AliasInfo alias, m_aliasInfo[chIndex].m_currCap->aliasList())
    {
        QLCFixtureMode *mode = m_fixtureDef->mode(alias.targetMode);
        if (mode != m_fixtureMode)
            continue;

        QLCChannel *currChannel = m_fixtureMode->channel(alias.targetChannel);
        QLCChannel *origChannel = m_fixtureDef->channel(alias.sourceChannel);

        m_fixtureMode->replaceChannel(currChannel, origChannel);
    }

    // now, apply the current alias changes
    foreach (AliasInfo alias, cap->aliasList())
    {
        QLCFixtureMode *mode = m_fixtureDef->mode(alias.targetMode);
        if (mode != m_fixtureMode)
            continue;

        QLCChannel *currChannel = m_fixtureMode->channel(alias.sourceChannel);
        QLCChannel *newChannel = m_fixtureDef->channel(alias.targetChannel);

        m_fixtureMode->replaceChannel(currChannel, newChannel);
    }

    emit aliasChanged();

    m_aliasInfo[chIndex].m_currCap = cap;

}

/*****************************************************************************
 * Fixture definition
 *****************************************************************************/

QList<Fixture::ChannelKey> Fixture::channelKeys(const QLCFixtureMode *mode)
{
    QList<ChannelKey> keys;
    if (mode == NULL)
        return keys;
    QHash<QString, int> seen;
    const QVector<QLCChannel *> channels = mode->channels();
    for (const QLCChannel *channel : channels)
    {
        const QString name = channel != NULL ? channel->name() : QString();
        keys << ChannelKey(name, seen[name]++);
    }
    return keys;
}

void Fixture::carryChannelSetups(const QList<ChannelKey> &was, const std::function<int(int)> &renamed)
{
    const QList<ChannelKey> now = channelKeys(m_fixtureMode);
    if (now == was)
        return;

    QMap<ChannelKey, ChannelSetup> setups = std::exchange(m_awaySetups, {});
    QMap<int, ChannelSetup> placed;
    for (int i = 0; i < was.size(); ++i)
    {
        ChannelSetup setup;
        setup.cantFade = m_excludeFadeIndices.contains(i);
        setup.htp = m_forcedHTPIndices.contains(i);
        setup.ltp = m_forcedLTPIndices.contains(i);
        setup.modifier = m_channelModifiers.value(quint32(i), NULL);
        if (setup.modifier != NULL)
            setup.modifierName = setup.modifier->name();
        setups.remove(was.at(i));
        if (!setup.cantFade && !setup.htp && !setup.ltp && setup.modifier == NULL)
            continue;
        if (const int to = now.contains(was.at(i)) ? -1 : renamed(i); to >= 0)
            placed.insert(to, setup);
        else
            setups.insert(was.at(i), setup);
    }

    m_excludeFadeIndices.clear();
    m_forcedHTPIndices.clear();
    m_forcedLTPIndices.clear();
    m_channelModifiers.clear();
    for (int i = 0; i < now.size(); ++i)
        if (setups.contains(now.at(i)))
            placed.insert(i, setups.take(now.at(i)));
    m_awaySetups = setups;
    Doc *doc = qobject_cast<Doc *>(parent());
    for (auto it = placed.constBegin(); it != placed.constEnd(); ++it)
    {
        if (it->cantFade)
            m_excludeFadeIndices << it.key();
        if (it->htp)
            m_forcedHTPIndices << it.key();
        if (it->ltp)
            m_forcedLTPIndices << it.key();
        // By name: the show may have another copy of it since it went away.
        ChannelModifier *modifier = it->modifier;
        if (modifier != NULL && doc != NULL && doc->modifiersCache() != NULL)
            if (ChannelModifier *current = doc->modifiersCache()->modifier(it->modifierName))
                modifier = current;
        if (modifier != NULL)
            m_channelModifiers.insert(quint32(it.key()), modifier);
    }
}

void Fixture::setFixtureDefinition(QLCFixtureDef* fixtureDef,
                                   QLCFixtureMode* fixtureMode)
{
    invalidateGuess();
    /* What each channel was, read before a definition of its own goes. One
       standing in for a missing definition has the channels of the real one
       by number, but not their names: its settings stay by number. */
    const bool stoodIn = definitionUnavailable();
    const QList<ChannelKey> channelsWere = m_fixtureMode != NULL ? channelKeys(m_fixtureMode) : m_keysWithoutMode;
    struct Kind { int group; int colour; int byte; };
    QList<Kind> kindsWere;
    if (m_fixtureMode != NULL && fixtureDef != m_fixtureDef)
        for (const QLCChannel *channel : m_fixtureMode->channels())
            kindsWere << (channel != NULL ? Kind { int(channel->group()), int(channel->colour()), int(channel->controlByte()) }
                                          : Kind { -1, -1, -1 });
    // What a frame reads a light by: changed between two.
    BetweenFrames hold(qobject_cast<Doc *>(parent()));
    // Given a definition: it is no longer standing in for a missing one.
    m_unavailableManufacturer.clear();
    m_unavailableModel.clear();
    m_unavailableMode.clear();
    m_movesCache = -1;

    /* A WLED pixel definition is made for one fixture: another's is copied
       (a duplicate, a remap), never shared -- each deletes its own. */
    const bool adopting = m_adoptNext;
    m_adoptNext = false;
    if (!adopting && fixtureDef != NULL && fixtureMode != NULL && fixtureDef != m_fixtureDef
        && WledFixture::isPixelDefinition(fixtureDef))
    {
        QLCFixtureDef *copy = WledFixture::copyPixelDefinition(fixtureDef);
        if (copy != NULL)
        {
            fixtureDef = copy;
            fixtureMode = copy->modes().first();
        }
    }

    if (fixtureDef != NULL && fixtureMode != NULL)
    {
        int i, chNum;

        if (m_ownsFixtureDef && m_fixtureDef != fixtureDef)
            delete m_fixtureDef;

        m_fixtureDef = fixtureDef;
        m_fixtureMode = fixtureMode;
        // One made by genericDimmerDef(): never a definition from a file
        m_ownsFixtureDef = (fixtureDef->manufacturer() == KXMLFixtureGeneric &&
                            fixtureDef->model() == KXMLFixtureGeneric &&
                            fixtureDef->definitionSourceFile().isEmpty())
                           || WledFixture::isPixelDefinition(fixtureDef);
        chNum = fixtureMode->channels().size();

        // If there are no head entries in the mode, create one that contains
        // all channels. This const_cast is a bit heretic, but it's easier this
        // way, than to change everything def & mode related non-const, which would
        // be worse than one constness violation here.
        if (fixtureMode->heads().size() == 0)
        {
            QLCFixtureHead head;
            for (i = 0; i < chNum; i++)
                head.addChannel(i);
            fixtureMode->insertHead(-1, head);
        }

        m_aliasInfo.resize(chNum);

        /* Its values are the new mode's: appended to the old ones, a fixture
           whose mode changed reported its old channels first. */
        {
            QMutexLocker locker(&m_channelsInfoMutex);
            m_values.clear();
        }

        for (i = 0; i < chNum; i++)
        {
            QLCChannel *channel = fixtureMode->channel(i);
            const QList <QLCCapability*> capsList = channel->capabilities();

            // initialize values with the channel default
            m_values.append(channel->defaultValue());

            // look for aliases
            m_aliasInfo[i].m_hasAlias = false;
            m_aliasInfo[i].m_currCap = capsList.count() ? capsList.at(0) : NULL;

            foreach (QLCCapability *cap, capsList)
            {
                if (cap->preset() == QLCCapability::Alias)
                    m_aliasInfo[i].m_hasAlias = true;
            }
        }

        // Cache all head channels
        fixtureMode->cacheHeads();

        m_keysWithoutMode.clear();
        if (!stoodIn && !channelsWere.isEmpty())
            carryChannelSetups(channelsWere, [&](int i) {
                /* A newer copy of its definition may call a channel something
                   else: the same number and the same kind, and a name the old
                   one didn't have. */
                const QLCChannel *channel = i < kindsWere.size() ? fixtureMode->channel(quint32(i)) : NULL;
                if (channel == NULL || int(channel->group()) != kindsWere.at(i).group
                    || int(channel->colour()) != kindsWere.at(i).colour
                    || int(channel->controlByte()) != kindsWere.at(i).byte)
                    return -1;
                const QString name = channel->name();
                return std::any_of(channelsWere.cbegin(), channelsWere.cend(),
                                   [&](const ChannelKey &key) { return key.first == name; }) ? -1 : i;
            });
    }
    else
    {
        if (!stoodIn)
            m_keysWithoutMode = channelsWere;
        // (an own generic definition is let go, not deleted, as before:
        // a caller clearing it may still be reading it)
        m_fixtureDef = NULL;
        m_fixtureMode = NULL;
        m_ownsFixtureDef = false;
    }

    m_autoStageLook.store(int(computeAutoStageLook()), std::memory_order_relaxed);
    m_hasDimmer.store(computeHasDimmer(), std::memory_order_relaxed);
    hold.done();
    emit changed(m_id);
}

void Fixture::adoptFixtureDefinition(QLCFixtureDef *fixtureDef, QLCFixtureMode *fixtureMode)
{
    m_adoptNext = true;
    setFixtureDefinition(fixtureDef, fixtureMode);
}

QLCFixtureDef* Fixture::fixtureDef() const
{
    return m_fixtureDef;
}

QLCFixtureMode* Fixture::fixtureMode() const
{
    return m_fixtureMode;
}

int Fixture::heads() const
{
    return m_fixtureMode->heads().size();
}

QLCFixtureHead Fixture::head(int index) const
{
    if (index < m_fixtureMode->heads().size())
        return m_fixtureMode->heads().at(index);
    else
        return QLCFixtureHead();
}

QString Fixture::iconResource(bool svg) const
{
    const QString look = stageLookIconResource(stageLook(), svg);
    if (!look.isEmpty())
        return look;
    return typeIconResource(svg);
}

QString Fixture::typeIconResource(bool svg) const
{
    QString prefix = svg ? "qrc" : "";
    QString ext = svg ? "svg" : "png";

    switch(type())
    {
        case QLCFixtureDef::ColorChanger: return QString("%1:/fixture.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Dimmer: return QString("%1:/dimmer.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Effect: return QString("%1:/effect.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Fan: return QString("%1:/fan.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Flower: return QString("%1:/flower.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Hazer: return QString("%1:/hazer.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Laser: return QString("%1:/laser.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::MovingHead: return QString("%1:/movinghead.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Scanner: return QString("%1:/scanner.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Smoke: return QString("%1:/smoke.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::Strobe: return QString("%1:/strobe.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::LEDBarBeams: return QString("%1:/ledbar_beams.%2").arg(prefix).arg(ext);
        case QLCFixtureDef::LEDBarPixels: return QString("%1:/ledbar_pixels.%2").arg(prefix).arg(ext);
        default: break;
    }

    return QString("%1:/other.%2").arg(prefix).arg(ext);
}

/*****************************************************************************
 * Stage look
 *****************************************************************************/

void Fixture::setStageLook(StageLook look)
{
    if (int(look) < int(AutoLook) || int(look) > int(LaserLook))
        look = AutoLook;
    if (m_stageLook.exchange(int(look), std::memory_order_relaxed) == int(look))
        return;
    invalidateGuess();      // the Curtain look is Machinery (Behaves as)
    emit changed(m_id);
}

/*****************************************************************************
 * Behaves as
 *****************************************************************************/

void Fixture::setHazardKeep(uint limitMs, bool lso)
{
    if (limitMs == m_keepLimitMs && lso == m_keepLso)
        return;
    m_keepLimitMs = limitMs;
    m_keepLso = lso;
    emit changed(m_id);
}

void Fixture::setHazardWords(double clearanceMm, const QString &notes)
{
    if (!qIsFinite(clearanceMm) || clearanceMm < 0.0 || clearanceMm > OutputRuleKeeper::kTypeClearanceMaxMm)
        clearanceMm = 0.0;
    if (qAbs(clearanceMm - m_hazardClearanceMm) < 0.01 && notes == m_hazardNotes)
        return;
    m_hazardClearanceMm = clearanceMm;
    m_hazardNotes = notes;
    emit changed(m_id);
}

void Fixture::setBehaviourSetting(int behaviour)
{
    if (behaviour < int(LightBehaviour) || behaviour > int(HazardRunningBehaviour))
        behaviour = -1;
    if (m_behaviour.exchange(behaviour, std::memory_order_relaxed) == behaviour)
        return;
    emit changed(m_id);
}

void Fixture::setMovedByPerson(bool person, quint32 station)
{
    if (!person)
        station = 0;
    if (m_movedByPerson == person && m_movedByStation == station)
        return;
    m_movedByPerson = person;
    m_movedByStation = station;
    emit changed(m_id);
}

QList<Fixture::Behaviour> Fixture::behaviours()
{
    return { LightBehaviour, MachineryBehaviour, OneShotBehaviour, SwitchBehaviour,
             HazardBurstBehaviour, HazardRunningBehaviour };
}

QString Fixture::behaviourToString(Behaviour behaviour)
{
    switch (behaviour)
    {
        case MachineryBehaviour: return QStringLiteral("Machinery");
        case OneShotBehaviour: return QStringLiteral("OneShot");
        case SwitchBehaviour: return QStringLiteral("Switch");
        case HazardBurstBehaviour: return QStringLiteral("HazardBurst");
        case HazardRunningBehaviour: return QStringLiteral("HazardRunning");
        case LightBehaviour:
        default: return QStringLiteral("Light");
    }
}

int Fixture::stringToBehaviour(const QString &key)
{
    for (Behaviour b : behaviours())
        if (key == behaviourToString(b))
            return int(b);
    if (key == QLatin1String("Hazard"))
        return kHazardOfGuessedKind;
    return -1;
}

QString Fixture::behaviourName(Behaviour behaviour)
{
    switch (behaviour)
    {
        case MachineryBehaviour: return tr("Machinery");
        case OneShotBehaviour: return tr("One-shot");
        case SwitchBehaviour: return tr("Switch");
        case HazardBurstBehaviour: return tr("Hazard — Burst");
        case HazardRunningBehaviour: return tr("Hazard — Running");
        case LightBehaviour:
        default: return tr("Light");
    }
}

QString Fixture::normalizedRdmUid(const QString &uid)
{
    QString hex = uid.trimmed().toUpper();
    hex.remove(QLatin1Char(':'));
    if (hex.length() != 12)
        return QString();
    for (const QChar c : hex)
        if (!((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('A') && c <= QLatin1Char('F'))))
            return QString();
    return hex;
}

void Fixture::setRdmUid(const QString &uid)
{
    const QString n = normalizedRdmUid(uid);
    if (n == m_rdmUid)
        return;
    m_rdmUid = n;
    emit changed(m_id);
}

void Fixture::setOwner(RigOwner::Owner owner)
{
    if (int(owner) < int(RigOwner::Unset) || int(owner) > int(RigOwner::Rental))
        owner = RigOwner::Unset;
    if (m_owner.exchange(int(owner), std::memory_order_relaxed) == int(owner))
        return;
    emit changed(m_id);
}

QList<Fixture::StageLook> Fixture::stageLooks()
{
    return { AutoLook,
             // Moving
             MovingSpotLook, MovingRoundWashLook, MovingSquareWashLook,
             // Fixed conventional
             ParCanLook, EllipsoidalLook, FresnelLook, FollowspotLook,
             // Fixed LED
             LedParLook, SquareWashLook, BarWashLook, UplightWashLook, CycStripLook,
             StrobeLook,
             // Effects: lasers and star projectors
             LaserLook,
             // Practicals: lights that are part of the set
             LanternLook, StaffLook,
             // Scenery: not a light, something on stage a channel moves
             CurtainLook };
}

int Fixture::stageLookSection(StageLook look)
{
    switch (look)
    {
        case MovingSpotLook: case MovingRoundWashLook: case MovingSquareWashLook:
            return MovingSection;
        case ParCanLook: case EllipsoidalLook: case FresnelLook: case FollowspotLook:
            return ConventionalSection;
        case LedParLook: case SquareWashLook: case BarWashLook: case UplightWashLook:
        case CycStripLook: case StrobeLook:
            return LedSection;
        case LanternLook: case StaffLook:
            return PracticalSection;
        case CurtainLook:
            return ScenerySection;
        case LaserLook:
            return EffectsSection;
        case AutoLook:
        default:
            return -1;
    }
}

QString Fixture::stageLookSectionName(StageLookSection section)
{
    switch (section)
    {
        case MovingSection:       return tr("Moving");
        case ConventionalSection: return tr("Fixed conventional");
        case LedSection:          return tr("Fixed LED");
        case ScenerySection:      return tr("Scenery");
        case EffectsSection:      return tr("Effects");
        case PracticalSection:
        default:                  return tr("Practicals");
    }
}

bool Fixture::computeHasDimmer() const
{
    if (m_fixtureMode == NULL)
        return false;
    if (masterIntensityChannel() != QLCChannel::invalid())
        return true;
    for (int h = 0; h < heads(); h++)
    {
        const quint32 ch = channelNumber(QLCChannel::Intensity, QLCChannel::MSB, h);
        const QLCChannel *c = ch != QLCChannel::invalid() ? channel(ch) : NULL;
        if (c != NULL && c->colour() == QLCChannel::NoColour)
            return true;
    }
    return false;
}

Fixture::StageLook Fixture::computeAutoStageLook() const
{
    if (m_fixtureDef == NULL)
        return EllipsoidalLook;                 // a generic dimmer: a conventional
    switch (m_fixtureDef->type())
    {
        case QLCFixtureDef::ColorChanger: return LedParLook;
        case QLCFixtureDef::LEDBarBeams:
        case QLCFixtureDef::LEDBarPixels: return BarWashLook;
        case QLCFixtureDef::Strobe:       return StrobeLook;
        case QLCFixtureDef::Laser:        return LaserLook;
        /* A dimmer channel: a conventional, and the one on most rigs is
           an ellipsoidal (a lantern is a practical now, not a theatre
           lantern). */
        case QLCFixtureDef::Dimmer:       return EllipsoidalLook;
        case QLCFixtureDef::Scanner:      return MovingSpotLook;
        case QLCFixtureDef::MovingHead:   break;
        default:                          return AutoLook;
    }

    /* A moving head: its channels first (a gobo or an iris is a spot; a zoom
       with neither is a wash), then what the definition calls itself. */
    bool gobo = false, zoom = false;
    for (quint32 i = 0; m_fixtureMode != NULL && i < channels(); ++i)
    {
        const QLCChannel *ch = channel(i);
        if (ch == NULL)
            continue;
        if (ch->group() == QLCChannel::Gobo || ch->group() == QLCChannel::Prism
            || ch->preset() == QLCChannel::ShutterIrisMinToMax
            || ch->preset() == QLCChannel::ShutterIrisMaxToMin)
            gobo = true;
        if (ch->preset() == QLCChannel::BeamZoomSmallBig || ch->preset() == QLCChannel::BeamZoomBigSmall
            || ch->preset() == QLCChannel::BeamZoomFine)
            zoom = true;
    }
    const QString name = (m_fixtureDef->model() + QLatin1Char(' ')
                          + (m_fixtureMode != NULL ? m_fixtureMode->name() : QString())).toLower();
    if (gobo)
        return MovingSpotLook;
    if (name.contains(QLatin1String("square")) || name.contains(QLatin1String("matrix"))
        || name.contains(QLatin1String("panel")))
        return MovingSquareWashLook;
    if (zoom || name.contains(QLatin1String("wash")))
        return MovingRoundWashLook;
    return MovingSpotLook;
}

QString Fixture::stageLookToString(StageLook look)
{
    switch (look)
    {
        case FollowspotLook:       return QStringLiteral("Followspot");
        case MovingSpotLook:       return QStringLiteral("MovingSpot");
        case MovingRoundWashLook:  return QStringLiteral("MovingRoundWash");
        case MovingSquareWashLook: return QStringLiteral("MovingSquareWash");
        case LanternLook:          return QStringLiteral("Lantern");
        case StaffLook:            return QStringLiteral("Staff");
        case SquareWashLook:       return QStringLiteral("SquareWash");
        case BarWashLook:          return QStringLiteral("BarWash");
        case UplightWashLook:      return QStringLiteral("UplightWash");
        case ParCanLook:           return QStringLiteral("ParCan");
        case EllipsoidalLook:      return QStringLiteral("Ellipsoidal");
        case FresnelLook:          return QStringLiteral("Fresnel");
        case LedParLook:           return QStringLiteral("LedPar");
        case CycStripLook:         return QStringLiteral("CycStrip");
        case StrobeLook:           return QStringLiteral("Strobe");
        case CurtainLook:          return QStringLiteral("Curtain");
        case LaserLook:            return QStringLiteral("Laser");
        case AutoLook:
        default:                   return QStringLiteral("Auto");
    }
}

Fixture::StageLook Fixture::stringToStageLook(const QString &key)
{
    foreach (StageLook look, stageLooks())
        if (key.compare(stageLookToString(look), Qt::CaseInsensitive) == 0)
            return look;
    return AutoLook;
}

QString Fixture::stageLookName(StageLook look)
{
    switch (look)
    {
        case FollowspotLook:       return tr("Followspot");
        case MovingSpotLook:       return tr("Moving head spot");
        case MovingRoundWashLook:  return tr("Moving head round wash");
        case MovingSquareWashLook: return tr("Moving head square wash");
        case LanternLook:          return tr("Lantern");
        case StaffLook:            return tr("Staff");
        case SquareWashLook:       return tr("Square wash");
        case BarWashLook:          return tr("Bar wash");
        case UplightWashLook:      return tr("Uplight wash");
        case ParCanLook:           return tr("PAR can");
        case EllipsoidalLook:      return tr("Ellipsoidal / profile spot");
        case FresnelLook:          return tr("Fresnel");
        case LedParLook:           return tr("LED PAR / round multi-LED wash");
        case CycStripLook:         return tr("Cyc / strip light");
        case StrobeLook:           return tr("Strobe / blinder");
        case CurtainLook:          return tr("Curtain");
        case LaserLook:            return tr("Laser / star projector");
        case AutoLook:
        default:                   return tr("Auto");
    }
}

QString Fixture::stageLookIconResource(StageLook look, bool svg)
{
    if (look == AutoLook)
        return QString();
    // A curtain is the curtain icon the auto-detected ones already show.
    if (look == CurtainLook)
        return svg ? QStringLiteral("qrc:/curtain.svg") : QStringLiteral(":/curtain.png");
    return QStringLiteral("%1:/look_%2.%3").arg(svg ? QStringLiteral("qrc") : QString())
                                          .arg(stageLookToString(look).toLower())
                                          .arg(svg ? QStringLiteral("svg") : QStringLiteral("png"));
}

QString Fixture::groupingManufacturer() const
{
    if (m_fixtureDef == NULL || m_fixtureDef->manufacturer().isEmpty())
        return KXMLFixtureGeneric;
    return m_fixtureDef->manufacturer();
}

QString Fixture::groupingModel() const
{
    if (m_fixtureDef == NULL || m_fixtureDef->model() == KXMLFixtureGeneric)
        return QStringLiteral("Dimmer, %1 ch").arg(channels());
    if (m_fixtureDef->model() == KXMLFixtureRGBPanel)
        return QStringLiteral("RGB panel");
    return m_fixtureDef->model();
}

QIcon Fixture::getIconFromType() const
{
    return QIcon(iconResource());
}

double Fixture::defaultLensDegrees(QLCFixtureDef::FixtureType type)
{
    switch (type)
    {
        case QLCFixtureDef::MovingHead:
        case QLCFixtureDef::Scanner:
            return 15.0;
        case QLCFixtureDef::ColorChanger:
            return 25.0;
        case QLCFixtureDef::Effect:
            return 6.0;
        case QLCFixtureDef::LEDBarBeams:
        case QLCFixtureDef::LEDBarPixels:
            return 40.0;
        case QLCFixtureDef::Fan:
        case QLCFixtureDef::Flower:
        case QLCFixtureDef::Hazer:
        case QLCFixtureDef::Smoke:
        case QLCFixtureDef::Laser:
            return 0.0;                 // not a lens
        default:
            return 20.0;
    }
}

Fixture::EffectiveBeam Fixture::effectiveLens() const
{
    EffectiveBeam e;
    if (m_fixtureMode == NULL)
        return e;
    const QLCPhysical &phy = m_fixtureMode->physical();
    e.lensMin = qMin(phy.lensDegreesMin(), phy.lensDegreesMax());
    e.lensMax = qMax(phy.lensDegreesMin(), phy.lensDegreesMax());
    if (e.lensMax > 0.0 || m_fixtureDef == NULL
        || phy.emission() != QLCPhysical::BeamEmission
        || !FixtureDefCheck::expectsLight(m_fixtureMode))
        return e;
    const double d = defaultLensDegrees(m_fixtureDef->type());
    if (d > 0.0)
    {
        e.lensMin = e.lensMax = d;
        e.lensAssumed = true;
    }
    return e;
}

Fixture::EffectiveBeam Fixture::effectiveBeam() const
{
    EffectiveBeam e = effectiveLens();
    if (m_fixtureMode == NULL)
        return e;
    const QLCPhysical &phy = m_fixtureMode->physical();
    e.panMax = phy.focusPanMax();
    e.tiltMax = phy.focusTiltMax();
    /* One pass over the mode's channels, once (a pixel bar has hundreds of
       heads; the per-frame callers must not scan). */
    if (m_movesCache < 0)
    {
        int bits = 0;
        const QList<QLCChannel *> chans = m_fixtureMode->channels();
        for (const QLCChannel *ch : chans)
        {
            if (ch == NULL)
                continue;
            if (ch->group() == QLCChannel::Pan)
                bits |= 1;
            if (ch->group() == QLCChannel::Tilt)
                bits |= 2;
            if (bits == 3)
                break;
        }
        m_movesCache = bits;
    }
    const bool hasPan = (m_movesCache & 1) != 0;
    const bool hasTilt = (m_movesCache & 2) != 0;
    const bool head = (type() == QLCFixtureDef::MovingHead);
    if (e.panMax <= 0.0)
    {
        e.panMax = hasPan ? (head ? 540.0 : 360.0) : 0.0;
        e.panAssumed = hasPan;
    }
    if (e.tiltMax <= 0.0)
    {
        e.tiltMax = hasTilt ? 270.0 : 0.0;
        e.tiltAssumed = hasTilt;
    }
    return e;
}

QString Fixture::assumedText(double degrees, bool assumed)
{
    const QString v = QString::number(degrees, 'g', 4);
    return assumed ? QCoreApplication::translate("Fixture", "%1° (assumed: the definition says 0)").arg(v)
                   : QCoreApplication::translate("Fixture", "%1°").arg(v);
}

QRectF Fixture::degreesRange(int head) const
{
    // TODO: handle fixtures with only pan or tilt

    if (m_fixtureMode != NULL && head < m_fixtureMode->heads().size())
    {
        const EffectiveBeam eb = effectiveBeam();
        qreal pan = eb.panMax;
        qreal tilt = eb.tiltMax;

        if (pan != 0 && tilt != 0)
        {
            return QRectF(-pan/2, -tilt/2, pan, tilt);
        }
    }

    return QRectF();
}

/*********************************************************************
 * Generic Dimmer
 *********************************************************************/

QLCFixtureDef *Fixture::genericDimmerDef(int channels)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(KXMLFixtureGeneric);
    def->setModel(KXMLFixtureGeneric);
    def->setType(QLCFixtureDef::Dimmer);
    def->setAuthor("QLC+");

    for (int i = 0; i < channels; i++)
    {
        QLCChannel *intensity = new QLCChannel();
        intensity->setGroup(QLCChannel::Intensity);
        intensity->setName(tr("Dimmer #%1").arg(i + 1));
        intensity->addCapability(new QLCCapability(0, UCHAR_MAX, tr("Intensity")));
        def->addChannel(intensity);
    }

    return def;
}

QLCFixtureMode *Fixture::genericDimmerMode(QLCFixtureDef *def, int channels)
{
    Q_ASSERT(def != NULL);
    QLCFixtureMode *mode = new QLCFixtureMode(def);

    mode->setName(QString("%1 Channel").arg(channels));
    QList<QLCChannel *>chList = def->channels();
    for (int i = 0; i < chList.count(); i++)
    {
        QLCChannel *ch = chList.at(i);
        mode->insertChannel(ch, i);
        QLCFixtureHead head;
        head.addChannel(i);
        mode->insertHead(-1, head);
    }

    QLCPhysical physical;
    physical.setWidth(300 * channels);
    physical.setHeight(300);
    physical.setDepth(300);

    mode->setPhysical(physical);
    def->addMode(mode);

    return mode;
}

/*********************************************************************
 * Generic RGB panel
 *********************************************************************/

QString Fixture::componentsToString(Components comp, bool is16bit)
{
    QString compStr;

    switch (comp)
    {
        case BGR:
            compStr = "BGR";
        break;
        case BRG:
            compStr = "BRG";
        break;
        case GBR:
            compStr = "GBR";
        break;
        case GRB:
            compStr = "GRB";
        break;
        case RBG:
            compStr = "RBG";
        break;
        case RGBW:
            compStr = "RGBW";
        break;
        default:
            compStr = "RGB";
        break;
    }

    if (is16bit)
        compStr += " 16bit";

    return compStr;
}

Fixture::Components Fixture::stringToComponents(QString str, bool &is16bit)
{
    QStringList strToken = str.split(' ');
    is16bit = false;

    if (strToken.count() == 2)
    {
        if (strToken.at(1) == "16bit")
            is16bit = true;
    }

    if (strToken.at(0) == "BGR") return BGR;
    else if (strToken.at(0) == "BRG") return BRG;
    else if (strToken.at(0) == "GBR") return GBR;
    else if (strToken.at(0) == "GRB") return GRB;
    else if (strToken.at(0) == "RBG") return RBG;
    else if (strToken.at(0) == "RGBW") return RGBW;
    else return RGB;
}

QLCFixtureDef *Fixture::genericRGBPanelDef(int columns, Components components, bool is16bit)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(KXMLFixtureGeneric);
    def->setModel(KXMLFixtureRGBPanel);
    def->setType(QLCFixtureDef::LEDBarPixels);
    def->setAuthor("QLC+");

    for (int i = 0; i < columns; i++)
    {
        QLCChannel *red = new QLCChannel();
        red->setName(QString("Red %1").arg(i + 1));
        red->setGroup(QLCChannel::Intensity);
        red->setColour(QLCChannel::Red);

        QLCChannel *green = new QLCChannel();
        green->setName(QString("Green %1").arg(i + 1));
        green->setGroup(QLCChannel::Intensity);
        green->setColour(QLCChannel::Green);

        QLCChannel *blue = new QLCChannel();
        blue->setName(QString("Blue %1").arg(i + 1));
        blue->setGroup(QLCChannel::Intensity);
        blue->setColour(QLCChannel::Blue);

        QLCChannel *redFine = NULL;
        QLCChannel *greenFine = NULL;
        QLCChannel *blueFine = NULL;

        if (is16bit)
        {
            redFine = new QLCChannel();
            redFine->setName(QString("Red Fine %1").arg(i + 1));
            redFine->setGroup(QLCChannel::Intensity);
            redFine->setColour(QLCChannel::Red);
            redFine->setControlByte(QLCChannel::LSB);

            greenFine = new QLCChannel();
            greenFine->setName(QString("Green Fine %1").arg(i + 1));
            greenFine->setGroup(QLCChannel::Intensity);
            greenFine->setColour(QLCChannel::Green);
            greenFine->setControlByte(QLCChannel::LSB);

            blueFine = new QLCChannel();
            blueFine->setName(QString("Blue Fine %1").arg(i + 1));
            blueFine->setGroup(QLCChannel::Intensity);
            blueFine->setColour(QLCChannel::Blue);
            blueFine->setControlByte(QLCChannel::LSB);
        }

        if (components == BGR)
        {
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
        }
        else if (components == BRG)
        {
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
        }
        else if (components == GBR)
        {
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
        }
        else if (components == GRB)
        {
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
        }
        else if (components == RBG)
        {
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
        }
        else if (components == RGBW)
        {
            QLCChannel *white = new QLCChannel();
            white->setName(QString("White %1").arg(i + 1));
            white->setGroup(QLCChannel::Intensity);
            white->setColour(QLCChannel::White);

            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
            def->addChannel(white);

            if (is16bit)
            {
                QLCChannel *whiteFine = new QLCChannel();
                whiteFine->setName(QString("White Fine %1").arg(i + 1));
                whiteFine->setGroup(QLCChannel::Intensity);
                whiteFine->setColour(QLCChannel::White);
                whiteFine->setControlByte(QLCChannel::LSB);
                def->addChannel(whiteFine);
            }
        }
        else
        {
            def->addChannel(red);
            if (is16bit) def->addChannel(redFine);
            def->addChannel(green);
            if (is16bit) def->addChannel(greenFine);
            def->addChannel(blue);
            if (is16bit) def->addChannel(blueFine);
        }
    }

    return def;
}

QLCFixtureMode *Fixture::genericRGBPanelMode(QLCFixtureDef *def, Components components, bool is16bit,
                                             quint32 width, quint32 height)
{
    Q_ASSERT(def != NULL);

    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QString modeName = componentsToString(components, is16bit);
    mode->setName(modeName);

    int compNum = components == RGBW ? 4 : 3;
    if (is16bit)
        compNum *= 2;

    QList<QLCChannel *>channels = def->channels();
    int i = 0;

    // add channels and heads
    for (int h = 0; h < channels.count() / compNum; h++)
    {
        QLCFixtureHead head;

        for (int c = 0; c < compNum; c++, i++)
        {
            QLCChannel *ch = channels.at(i);
            mode->insertChannel(ch, i);
            head.addChannel(i);
        }

        mode->insertHead(-1, head);
    }

    QLCPhysical physical;
    physical.setWidth(width);
    physical.setHeight(height);
    physical.setDepth(height);
    physical.setLayoutSize(QSize(mode->heads().count(), 1));

    mode->setPhysical(physical);
    def->addMode(mode);

    return mode;
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool Fixture::loader(QXmlStreamReader &root, Doc* doc)
{
    bool result = false;

    Fixture* fxi = new Fixture(doc);
    Q_ASSERT(fxi != NULL);

    const bool read = fxi->loadXML(root, doc, doc->fixtureDefCache());
    if (read && root.hasError())
    {
        /* The file ends, or breaks, inside it: without its address or mode it
           would stand at channel 1, under another light's control. */
        qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name() << "is only partly there; left out";
        delete fxi;
    }
    else if (read)
    {
        if (doc->addFixture(fxi, fxi->id(), fxi->crossUniverse()) == true)
        {
            /* Success */
            result = true;
        }
        else if (fxi->isPatched() && doc->fixture(fxi->id()) == NULL)
        {
            /* Its id is free, so what was refused is its ADDRESS: it overlaps
               a fixture loaded before it. Deleting it took it out of every
               group, scene and cue that used it, with nothing on screen to
               say so. Keep it, unpatched, and say what it wanted. */
            qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name()
                       << "overlaps another fixture's address; loaded unpatched";
            fxi->setPatched(false);
            fxi->setAddressClash(true);
            result = doc->addFixture(fxi, fxi->id(), fxi->crossUniverse());
            if (!result)
                delete fxi;
        }
        else
        {
            /* Doc is full */
            qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name()
                       << "cannot be created.";
            delete fxi;
        }
    }
    else
    {
        qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name() << "cannot be loaded.";
        delete fxi;
    }

    return result;
}

bool Fixture::loadXML(QXmlStreamReader &xmlDoc, Doc *doc,
                      QLCFixtureDefCache *fixtureDefCache)
{
    QLCFixtureDef* fixtureDef = NULL;
    QLCFixtureMode* fixtureMode = NULL;
    QLCFixtureDef* pixelDef = NULL;     // a WLED pixel definition made here: this fixture's
    QString manufacturer;
    QString model;
    QString modeName;
    QString name;
    quint32 id = Fixture::invalidId();
    quint32 universe = 0;
    QString universeText = QStringLiteral("0");
    bool universeOk = true;
    quint32 address = 0;
    bool patched = true;
    Connection connection = Dmx;
    QString ipAddress;
    QString macAddress;
    Transport transport = ArtNetTransport;
    StageLook stageLook = AutoLook;
    quint32 channels = 0;
    quint32 width = 0, height = 0;
    QList<int> excludeList;
    QList<int> forcedHTP;
    QList<int> forcedLTP;
    OutputRules outputRules;
    int behaviour = -1;     // absent: guessed, as before there was one
    bool behavesByDefinition = false;
    QList<quint32>modifierIndices;
    QList<ChannelModifier *>modifierPointers;

    if (xmlDoc.name() != KXMLFixture)
    {
        qWarning() << Q_FUNC_INFO << "Fixture node not found";
        return false;
    }

    while (xmlDoc.readNextStartElement())
    {
        if (xmlDoc.name() == KXMLQLCFixtureDefManufacturer)
        {
            manufacturer = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureDefModel)
        {
            model = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureMode)
        {
            modeName = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLQLCPhysicalDimensionsWidth)
        {
            width = xmlDoc.readElementText().toUInt();
        }
        else if (xmlDoc.name() == KXMLQLCPhysicalDimensionsHeight)
        {
            height = xmlDoc.readElementText().toUInt();
        }
        else if (xmlDoc.name() == KXMLFixtureID)
        {
            id = xmlDoc.readElementText().toUInt();
        }
        else if (xmlDoc.name() == KXMLFixtureName)
        {
            name = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLFixtureUniverse)
        {
            universeText = xmlDoc.readElementText().trimmed();
            universeOk = false;
            universe = universeText.toUInt(&universeOk);
        }
        else if (xmlDoc.name() == KXMLFixturePatched)
        {
            patched = (xmlDoc.readElementText() != KXMLQLCFalse);
        }
        else if (xmlDoc.name() == KXMLFixtureConnection)
        {
            connection = xmlDoc.readElementText() == QLatin1String("Network") ? Network : Dmx;
        }
        else if (xmlDoc.name() == KXMLFixtureIPAddress)
        {
            macAddress = xmlDoc.attributes().value(KXMLFixtureMacAddress).toString();
            ipAddress = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLFixturePower)
        {
            PowerProfile pp;
            pp.loadXML(xmlDoc);
            m_powerProfile = pp;
        }
        else if (xmlDoc.name() == KXMLFixtureTransport)
        {
            const QString t = xmlDoc.readElementText();
            transport = t == QLatin1String("WLED") ? WledTransport
                      : t == QLatin1String("DDP")  ? DdpTransport
                                                   : ArtNetTransport;
        }
        else if (xmlDoc.name() == KXMLFixtureStageLook)
        {
            stageLook = stringToStageLook(xmlDoc.readElementText());
        }
        else if (xmlDoc.name() == KXMLFixtureCrossUniverse)
        {
            xmlDoc.readElementText();
            setCrossUniverse(true);
        }
        else if (xmlDoc.name() == KXMLFixtureAddress)
        {
            address = xmlDoc.readElementText().toInt();
        }
        else if (xmlDoc.name() == KXMLFixtureChannels)
        {
            channels = xmlDoc.readElementText().toInt();
        }
        else if (xmlDoc.name() == KXMLFixtureExcludeFade)
        {
            QString list = xmlDoc.readElementText();
            QStringList values = list.split(",");

            for (int i = 0; i < values.count(); i++)
                excludeList.append(values.at(i).toInt());
        }
        else if (xmlDoc.name() == KXMLFixtureForcedHTP)
        {
            QString list = xmlDoc.readElementText();
            QStringList values = list.split(",");

            for (int i = 0; i < values.count(); i++)
                forcedHTP.append(values.at(i).toInt());
        }
        else if (xmlDoc.name() == KXMLFixtureForcedLTP)
        {
            QString list = xmlDoc.readElementText();
            QStringList values = list.split(",");

            for (int i = 0; i < values.count(); i++)
                forcedLTP.append(values.at(i).toInt());
        }
        else if (xmlDoc.name() == KXMLFixtureOutputRules)
        {
            outputRules = stringToOutputRules(xmlDoc.readElementText());
        }
        else if (xmlDoc.name() == KXMLFixtureBehavesAs)
        {
            behavesByDefinition = xmlDoc.attributes().value(QStringLiteral("From")) == QLatin1String("Definition");
            behaviour = stringToBehaviour(xmlDoc.readElementText().trimmed());
        }
        else if (xmlDoc.name() == KXMLFixtureMovedBy)
        {
            const quint32 station = xmlDoc.attributes().value(QStringLiteral("Station")).toUInt();
            if (xmlDoc.readElementText().trimmed() == QLatin1String("Person"))
                setMovedByPerson(true, station);
        }
        else if (xmlDoc.name() == KXMLFixtureHazardKeep)
        {
            /* Read the stricter way: a limit below the shortest (100 ms) or
               unreadable is the shortest; an Lso not plainly off is on. */
            const QXmlStreamAttributes a = xmlDoc.attributes();
            if (a.hasAttribute(QStringLiteral("LimitMs")))
            {
                bool ok = false;
                const double limit = a.value(QStringLiteral("LimitMs")).toDouble(&ok);
                // OutputRuleKeeper::kTypeLimitMinMs / kTypeLimitMaxMs (by value)
                const uint lo = OutputRuleKeeper::kTypeLimitMinMs, hi = OutputRuleKeeper::kTypeLimitMaxMs;
                m_keepLimitMs = !ok || !qIsFinite(limit) || limit < double(lo)
                                    ? lo : uint(qMin(qFloor(limit), int(hi)));
            }
            const QString lso = a.value(QStringLiteral("Lso")).toString().trimmed().toLower();
            m_keepLso = a.hasAttribute(QStringLiteral("Lso")) && lso != QLatin1String("0")
                        && lso != QLatin1String("false") && lso != QLatin1String("no")
                        && lso != QLatin1String("off");
            // Unreadable or out of range: not said, never a wrong distance.
            setHazardWords(a.value(QStringLiteral("ClearanceMm")).toDouble(),
                           a.value(QStringLiteral("Notes")).toString());
            xmlDoc.skipCurrentElement();
        }
        else if (xmlDoc.name() == KXMLFixtureOwner)
        {
            m_owner.store(int(RigOwner::fromXmlName(xmlDoc.readElementText())), std::memory_order_relaxed);
        }
        else if (xmlDoc.name() == KXMLFixtureRdmUid)
        {
            m_rdmUid = normalizedRdmUid(xmlDoc.readElementText());
        }
        else if (xmlDoc.name() == KXMLFixtureChannelModifier)
        {
            QXmlStreamAttributes attrs = xmlDoc.attributes();
            if (attrs.hasAttribute(KXMLFixtureChannelIndex) &&
                attrs.hasAttribute(KXMLFixtureModifierName))
            {
                quint32 chIdx = attrs.value(KXMLFixtureChannelIndex).toString().toUInt();
                QString modName = attrs.value(KXMLFixtureModifierName).toString();
                /* One this computer has no file of, and the show no copy
                   of, keeps its name: the next save writes it back. */
                if (!modName.isEmpty())
                {
                    modifierIndices.append(chIdx);
                    modifierPointers.append(doc->modifiersCache()->modifierOrMissing(modName));
                }
            }
            xmlDoc.skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown fixture tag:" << xmlDoc.name();
            xmlDoc.skipCurrentElement();
        }
    }

    /* Find the given fixture definition, unless its a generic dimmer */
    if (model != KXMLFixtureGeneric && model != KXMLFixtureRGBPanel)
    {
        fixtureDef = fixtureDefCache->fixtureDef(manufacturer, model);
        if (fixtureDef == NULL)
        {
            // fallback to project local path
            QString man(manufacturer);
            QString mod(model);
            QString path = QString("%1%2%3-%4%5")
                    .arg(doc->workspacePath()).arg(QDir::separator())
                    .arg(man.replace(" ", "-")).arg(mod.replace(" ", "-")).arg(KExtFixture);

            qDebug() << "Fixture not found. Fallback to:" << path;

            if (fixtureDefCache->loadQXF(path, true) == false)
                qDebug() << "Failed to load definition" << path;

            fixtureDef = fixtureDefCache->fixtureDef(manufacturer, model);
            if (fixtureDef == NULL)
            {
                doc->appendToErrorLog(QString("No fixture definition found for <b>%1</b> <b>%2</b>")
                                      .arg(manufacturer).arg(model));
            }
        }

        if (fixtureDef != NULL)
        {
            /* Find the given fixture mode */
            fixtureMode = fixtureDef->mode(modeName);
            bool pixelsRgbw = false;
            if (fixtureMode == NULL && channels > 0
                && fixtureDef->manufacturer().compare(QLatin1String("WLED"), Qt::CaseInsensitive) == 0
                && WledFixture::isPixelModeName(modeName, &pixelsRgbw))
            {
                /* A WLED patched as its LEDs: the definition is made for
                   it again, as many LEDs as its channels hold, laid over
                   universes from its address as it was saved. */
                /* Only Art-Net/sACN (and DMX) lay LEDs over 512-channel
                   universes; DDP and WLED's API take one run. */
                const bool universes = connection != Network || transport == ArtNetTransport;
                const int leds = WledFixture::ledsForChannels(int(channels), pixelsRgbw, address, universes);
                pixelDef = WledFixture::pixelDefinition(fixtureDef, leds, pixelsRgbw,
                                                        universes ? int(address) : -1);
                fixtureDef = pixelDef;
                fixtureMode = pixelDef->modes().first();
            }
            if (fixtureMode == NULL)
            {
                doc->appendToErrorLog(QString("Fixture mode <b>%1</b> not found for <b>%2</b> <b>%3</b>")
                                      .arg(modeName).arg(manufacturer).arg(model));

                /* Set this also NULL so that a generic dimmer will be
                   created instead as a backup. */
                fixtureDef = NULL;
            }
        }
    }

    /* Number of channels. No light has more than some universes of them (a
       WLED's most is 2048 LEDs); a damaged number, or a negative one, had
       that many made one by one, and the show never finished opening. */
    static const quint32 mostChannels = 32 * UNIVERSE_SIZE;
    if (channels <= 0 || channels > mostChannels)
    {
        doc->appendToErrorLog(QString("%1 channels of fixture <b>%2</b> are out of bounds")
                              .arg(QString::number(channels))
                              .arg(name));
        channels = 1;
    }

    /* A universe this show can have: not a number, negative (-1 read as
       4294967295) or past the limit, the load would add universes up to it
       one at a time and hang, or abort. Kept, unpatched, and said. */
    if (!universeOk || universe >= InputOutputMap::maxUniverses())
    {
        qWarning() << Q_FUNC_INFO << "Fixture" << name << "has universe" << universeText
                   << "out of range; loaded unpatched";
        doc->appendToErrorLog(tr("Fixture <b>%1</b> names universe \"%2\", which this show "
                                 "can't have (1 to %3): it is loaded unpatched.")
                              .arg(name.toHtmlEscaped(), universeText.toHtmlEscaped())
                              .arg(InputOutputMap::maxUniverses()));
        universe = 0;
        patched = false;
    }

    /* Check that the invalid ID is not used */
    if (id == Fixture::invalidId())
    {
        qWarning() << Q_FUNC_INFO << "Fixture ID" << id << "is not allowed.";
        return false;
    }

    if (model == KXMLFixtureGeneric)
    {
        fixtureDef = genericDimmerDef(channels);
        fixtureMode = genericDimmerMode(fixtureDef, channels);
    }
    else if (model == KXMLFixtureRGBPanel)
    {
        bool is16bit = false;
        Components components = stringToComponents(modeName, is16bit);
        int compNum = components == RGBW ? 4 : 3;
        if (is16bit)
            compNum *= 2;

        fixtureDef = genericRGBPanelDef(channels / compNum, components, is16bit);
        fixtureMode = genericRGBPanelMode(fixtureDef, components, is16bit, width, height);
    }

    if (fixtureDef != NULL && fixtureMode != NULL)
    {
        /* Assign fixtureDef & mode only if BOTH are not NULL */
        if (fixtureDef == pixelDef)
            adoptFixtureDefinition(fixtureDef, fixtureMode);
        else
            setFixtureDefinition(fixtureDef, fixtureMode);
    }
    else
    {
        /* Otherwise set just the channel count */
        setChannels(channels);
    }

    /* Standing in for a definition that could not be found: remember what it
       really is, so a save writes that back rather than "Generic". */
    if (model != KXMLFixtureGeneric && model != KXMLFixtureRGBPanel
        && (fixtureDef == NULL || fixtureMode == NULL || fixtureDef->model() == KXMLFixtureGeneric))
    {
        m_unavailableManufacturer = manufacturer;
        m_unavailableModel = model;
        m_unavailableMode = modeName;
    }

    /* What it really has: the mode's channels, not only <Channels> */
    const quint32 fitChannels = qMax(1u, this->channels());

    /* More channels than a universe holds: no address fits it, and the
       universe writes (Doc::applyFixtureToUniverses) would run past the
       512-channel buffers. Kept, unpatched, and said, as a universe out of
       range is above. */
    if (!crossUniverse() && fitChannels > 512)
    {
        qWarning() << Q_FUNC_INFO << "Fixture" << name << "has" << fitChannels
                   << "channels, more than a universe holds; loaded unpatched";
        doc->appendToErrorLog(tr("Fixture <b>%1</b> has %2 channels, more than a universe "
                                 "holds (512): it is loaded unpatched.")
                              .arg(name.toHtmlEscaped()).arg(fitChannels));
        address = 0;
        patched = false;
    }
    /* Make sure that address is something sensible */
    else if (!crossUniverse() && (address > 511 || address + (fitChannels - 1) > 511))
    {
        doc->appendToErrorLog(QString("Fixture address range %1-%2 is out of DMX bounds")
                              .arg(QString::number(address))
                              .arg(QString::number(address + fitChannels - 1)));
        address = 0;
    }

    setAddress(address);
    setUniverse(universe);
    setPatched(patched);
    setConnection(connection);
    setIPAddress(ipAddress);
    setMacAddress(macAddress);
    setTransport(transport);
    m_stageLook.store(int(stageLook), std::memory_order_relaxed);
    setName(name);
    setExcludeFadeChannels(excludeList);
    setForcedHTPChannels(forcedHTP);
    setForcedLTPChannels(forcedLTP);
    m_outputRules.storeRelaxed(int(outputRules));
    invalidateGuess();
    /* 0.5.3's first builds had one kind of Hazard: set by hand, so it
       stays a hazard -- of the kind its definition and name suggest. */
    if (behaviour == kHazardOfGuessedKind)
        behaviour = int(FixtureRest::guessHazardKind(this));
    /* Written for older versions, which cannot read a definition's marks:
       its definition says it again here. One that no longer does (another
       computer's, an edited one, none at all) leaves it a hazard, as if set
       by hand: it never quietly becomes a light. */
    if (behavesByDefinition && HazardMarks::declaredBy(m_fixtureDef, m_fixtureMode).isHazard())
        behaviour = -1;
    m_behaviour.store(behaviour, std::memory_order_relaxed);
    for (int i = 0; i < modifierIndices.count(); i++)
        setChannelModifier(modifierIndices.at(i), modifierPointers.at(i));
    setID(id);

    return true;
}

bool Fixture::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Fixture Instance entry */
    doc->writeStartElement(KXMLFixture);

    if (definitionUnavailable())
    {
        /* What it really is, though its definition was not to hand: the
           generic dimmer standing in for it is never written over it. */
        doc->writeTextElement(KXMLQLCFixtureDefManufacturer, m_unavailableManufacturer);
        doc->writeTextElement(KXMLQLCFixtureDefModel, m_unavailableModel);
        doc->writeTextElement(KXMLQLCFixtureMode, m_unavailableMode);
    }
    else
    {
    /* Manufacturer */
    if (m_fixtureDef != NULL)
        doc->writeTextElement(KXMLQLCFixtureDefManufacturer, m_fixtureDef->manufacturer());
    else
        doc->writeTextElement(KXMLQLCFixtureDefManufacturer, KXMLFixtureGeneric);

    /* Model */
    if (m_fixtureDef != NULL)
        doc->writeTextElement(KXMLQLCFixtureDefModel, m_fixtureDef->model());
    else
        doc->writeTextElement(KXMLQLCFixtureDefModel, KXMLFixtureGeneric);

    /* Fixture mode */
    if (m_fixtureMode != NULL)
        doc->writeTextElement(KXMLQLCFixtureMode, m_fixtureMode->name());
    else
        doc->writeTextElement(KXMLQLCFixtureMode, KXMLFixtureGeneric);
    }

    /* RGB Panel physical dimensions */
    if (m_fixtureDef != NULL && m_fixtureDef->model() == KXMLFixtureRGBPanel && m_fixtureMode != NULL)
    {
        doc->writeTextElement(KXMLQLCPhysicalDimensionsWidth,
                              QString::number(m_fixtureMode->physical().width()));

        doc->writeTextElement(KXMLQLCPhysicalDimensionsHeight,
                              QString::number(m_fixtureMode->physical().height()));
    }

    /* ID */
    doc->writeTextElement(KXMLFixtureID, QString::number(id()));
    /* Name */
    doc->writeTextElement(KXMLFixtureName, m_name);
    /* Universe */
    doc->writeTextElement(KXMLFixtureUniverse, QString::number(universe()));
    if (crossUniverse())
        doc->writeTextElement(KXMLFixtureCrossUniverse, KXMLQLCTrue);
    /* Address */
    doc->writeTextElement(KXMLFixtureAddress, QString::number(address()));
    /* Only what differs from the default is written, so a file with no
       inventory fixtures and no network fixtures is byte-identical. */
    if (!m_patched && !m_addressClash)   // a clash still wants its address
        doc->writeTextElement(KXMLFixturePatched, KXMLQLCFalse);
    if (m_connection == Network)
        doc->writeTextElement(KXMLFixtureConnection, QStringLiteral("Network"));
    if (!m_ipAddress.isEmpty())
    {
        doc->writeStartElement(KXMLFixtureIPAddress);
        if (!m_macAddress.isEmpty())
            doc->writeAttribute(KXMLFixtureMacAddress, m_macAddress);
        doc->writeCharacters(m_ipAddress);
        doc->writeEndElement();
    }
    if (m_transport == WledTransport)
        doc->writeTextElement(KXMLFixtureTransport, QStringLiteral("WLED"));
    else if (m_transport == DdpTransport)
        doc->writeTextElement(KXMLFixtureTransport, QStringLiteral("DDP"));
    /* Upstream QLC+ skips a tag it does not know, so a show with looks set
       still opens there; Auto writes nothing, so a show without is unchanged. */
    if (stageLook() != AutoLook)
        doc->writeTextElement(KXMLFixtureStageLook, stageLookToString(stageLook()));
    /* Who it belongs to (docs/design/VENUES.md): only when set, so a show that never
       says is byte-identical. */
    if (owner() != RigOwner::Unset)
        doc->writeTextElement(KXMLFixtureOwner, RigOwner::xmlName(owner()));
    /* The RDM unit it is matched to: only when known (upstream skips it) */
    if (m_rdmUid.isEmpty() == false)
        doc->writeTextElement(KXMLFixtureRdmUid,
                              QStringLiteral("%1:%2").arg(m_rdmUid.left(4), m_rdmUid.mid(4)));
    /* Channel count */
    doc->writeTextElement(KXMLFixtureChannels, QString::number(channels()));

    if (m_excludeFadeIndices.count() > 0)
    {
        QString list;
        for (int i = 0; i < m_excludeFadeIndices.count(); i++)
        {
            if (list.isEmpty() == false)
                list.append(QString(","));
            list.append(QString("%1").arg(m_excludeFadeIndices.at(i)));
        }
        doc->writeTextElement(KXMLFixtureExcludeFade, list);
    }

    if (m_forcedHTPIndices.count() > 0)
    {
        QString list;
        for (int i = 0; i < m_forcedHTPIndices.count(); i++)
        {
            if (list.isEmpty() == false)
                list.append(QString(","));
            list.append(QString("%1").arg(m_forcedHTPIndices.at(i)));
        }
        doc->writeTextElement(KXMLFixtureForcedHTP, list);
    }

    if (m_forcedLTPIndices.count() > 0)
    {
        QString list;
        for (int i = 0; i < m_forcedLTPIndices.count(); i++)
        {
            if (list.isEmpty() == false)
                list.append(QString(","));
            list.append(QString("%1").arg(m_forcedLTPIndices.at(i)));
        }
        doc->writeTextElement(KXMLFixtureForcedLTP, list);
    }

    {
        QMapIterator<quint32, ChannelModifier *> it(m_channelModifiers);
        while (it.hasNext())
        {
            it.next();
            quint32 ch = it.key();
            ChannelModifier *mod = it.value();
            if (mod != NULL)
            {
                doc->writeStartElement(KXMLFixtureChannelModifier);
                doc->writeAttribute(KXMLFixtureChannelIndex, QString::number(ch));
                doc->writeAttribute(KXMLFixtureModifierName, mod->name());
                doc->writeEndElement();
            }
        }
    }

    /* What it draws, and the most it may */
    m_powerProfile.saveXML(doc);

    /* Only when it has any: a show without them is byte-identical, and a
       reader that does not know the tag skips it (it did before this). */
    if (outputRules() != OutputRules())
        doc->writeTextElement(KXMLFixtureOutputRules, outputRulesToString(outputRules()));
    /* Only when the LD said: guessed, it stays guessed on the next load */
    const bool declared = HazardMarks::declaredBy(m_fixtureDef, m_fixtureMode).isHazard();
    if (declared && (!behaviourOverridden() || FixtureRest::behaviourRefused(this)))
    {
        /* Its definition makes it a hazard: said here too, since 0.6 reads
           this and not a definition's marks. */
        doc->writeStartElement(KXMLFixtureBehavesAs);
        doc->writeAttribute(QStringLiteral("From"), QStringLiteral("Definition"));
        doc->writeCharacters(behaviourToString(FixtureRest::behaviour(this)));
        doc->writeEndElement();
    }
    else if (behaviourOverridden())
        doc->writeTextElement(KXMLFixtureBehavesAs, behaviourToString(Behaviour(behaviourSetting())));
    if (isMovedByPerson())
    {
        doc->writeStartElement(KXMLFixtureMovedBy);
        if (movedByStation() != 0)
            doc->writeAttribute(QStringLiteral("Station"), QString::number(movedByStation()));
        doc->writeCharacters(QStringLiteral("Person"));
        doc->writeEndElement();
    }
    /* H3: what it kept of a hazard type row it left (an older build skips it) */
    if (hasHazardKeep() || m_hazardClearanceMm > 0.0 || !m_hazardNotes.isEmpty())
    {
        doc->writeStartElement(KXMLFixtureHazardKeep);
        if (m_keepLimitMs > 0)
            doc->writeAttribute(QStringLiteral("LimitMs"), QString::number(m_keepLimitMs));
        if (m_keepLso)
            doc->writeAttribute(QStringLiteral("Lso"), QStringLiteral("1"));
        if (m_hazardClearanceMm > 0.0)
            doc->writeAttribute(QStringLiteral("ClearanceMm"), QString::number(m_hazardClearanceMm, 'f', 1));
        if (!m_hazardNotes.isEmpty())
            doc->writeAttribute(QStringLiteral("Notes"), m_hazardNotes);
        doc->writeEndElement();
    }

    /* End the <Fixture> tag */
    doc->writeEndElement();

    return true;
}

void Fixture::setPowerProfile(const PowerProfile &profile)
{
    if (profile == m_powerProfile)
        return;
    m_powerProfile = profile;
    emit changed(m_id);
}

void Fixture::setOutputRules(OutputRules rules)
{
    if (rules == outputRules())
        return;
    invalidateGuess();
    m_outputRules.storeRelaxed(int(rules));
    emit changed(m_id);
}

QString Fixture::outputRulesToString(OutputRules rules)
{
    QStringList out;
    if (rules & ExemptBlackout)
        out << QStringLiteral("Blackout");
    if (rules & ExemptGrandMaster)
        out << QStringLiteral("GrandMaster");
    if (rules & Switch)
        out << QStringLiteral("Switch");
    if (rules & OnAtOpen)
        out << QStringLiteral("OnAtOpen");
    if (rules & ShowOnly)
        out << QStringLiteral("ShowOnly");
    return out.join(QLatin1Char(','));
}

Fixture::OutputRules Fixture::stringToOutputRules(const QString &str)
{
    OutputRules rules;
    foreach (const QString &word, str.split(QLatin1Char(','), Qt::SkipEmptyParts))
    {
        const QString w = word.trimmed();
        if (w == QLatin1String("Blackout"))
            rules |= ExemptBlackout;
        else if (w == QLatin1String("GrandMaster"))
            rules |= ExemptGrandMaster;
        else if (w == QLatin1String("Switch"))
            rules |= Switch;
        else if (w == QLatin1String("OnAtOpen"))
            rules |= OnAtOpen;
        else if (w == QLatin1String("ShowOnly"))
            rules |= ShowOnly;
        else
            qWarning() << Q_FUNC_INFO << "Unknown output rule:" << w;
    }
    return rules;
}
