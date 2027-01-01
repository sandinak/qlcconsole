/*
  Q Light Controller
  genericfader.cpp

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

#include <QDebug>
#include <QPair>
#include <QVarLengthArray>
#include <cmath>

#include "genericfader.h"
#include <chrono>
#include "fadechannel.h"
#include "fadeshape.h"
#include "doc.h"
#include "fixture.h"
#include "mastertimer.h"

GenericFader::GenericFader(QObject *parent)
    : QObject(parent)
    , m_fid(Function::invalidId())
    , m_priority(Universe::Auto)
    , m_handleSecondary(false)
    , m_intensity(1.0)
    , m_parentIntensity(1.0)
    , m_paused(false)
    , m_enabled(true)
    , m_fadeOut(false)
    , m_deleteRequest(false)
    , m_blendMode(Universe::NormalBlend)
    , m_monitoring(false)
{
    m_previewGate = creationGate() != nullptr ? *creationGate() : PreviewGate();
    m_gateStamp = creationStamp() != nullptr ? *creationStamp() : StampGate();
    m_rehearsalGate = creationRehearsal() != nullptr ? *creationRehearsal() : PreviewGate();
}

/* The faders made on this thread follow this gate (CreationScope). A plain
   static thread_local, not a class member: an exported class's
   thread_local member is refused by MSVC and misbehaves under MinGW. */
static thread_local const GenericFader::PreviewGate *t_creationGate = nullptr;
static thread_local const GenericFader::StampGate *t_creationStamp = nullptr;
static thread_local const GenericFader::PreviewGate *t_creationRehearsal = nullptr;
static thread_local quint32 t_creationFunction = 0xFFFFFFFF;
/* Show only's stamps: one counter that only grows (S0). A session starts
   at a stamp of its own. 32 bits: a stamp per operator action or control
   move, years of shows before it wraps. */
static std::atomic<quint32> s_stampCounter { 1 };
static std::atomic<quint32> s_liveEpoch { 1 };
static thread_local quint32 t_stampEpoch = 0;
static thread_local bool t_stampActive = false;

quint32 GenericFader::newStamp()
{
    return s_stampCounter.fetch_add(1, std::memory_order_acq_rel) + 1;
}

quint32 GenericFader::stampEpoch()
{
    return t_stampActive ? t_stampEpoch : newStamp();
}

bool GenericFader::stampOverridden()
{
    return t_stampActive;
}

GenericFader::StampScope::StampScope(quint32 stamp)
    : m_previous(t_stampEpoch)
    , m_previousActive(t_stampActive)
{
    t_stampEpoch = stamp;
    t_stampActive = true;
}

GenericFader::StampScope::~StampScope()
{
    t_stampEpoch = m_previous;
    t_stampActive = m_previousActive;
}

quint32 GenericFader::liveEpoch()
{
    return s_liveEpoch.load(std::memory_order_acquire);
}

void GenericFader::bumpLiveEpoch()
{
    s_liveEpoch.store(newStamp(), std::memory_order_release);
}

void GenericFader::setChannelLiveEpoch(int address, quint32 stamp)
{
    QMutexLocker locker(&m_channelEpochMutex);
    m_channelEpochs.insert(address, stamp);
    m_channelStamped.store(true, std::memory_order_relaxed);
}

quint32 GenericFader::channelStamp(int address) const
{
    QMutexLocker locker(&m_channelEpochMutex);
    return m_channelEpochs.value(address, 0);
}

const GenericFader::PreviewGate *GenericFader::creationGate()
{
    return t_creationGate;
}

const GenericFader::StampGate *GenericFader::creationStamp()
{
    return t_creationStamp;
}

GenericFader::PreviewGate GenericFader::creationGateOf(quint32 functionId)
{
    if (t_creationGate == nullptr || t_creationFunction != functionId)
        return PreviewGate();
    return *t_creationGate;
}

GenericFader::StampGate GenericFader::creationStampOf(quint32 functionId)
{
    if (t_creationStamp == nullptr || t_creationFunction != functionId)
        return StampGate();
    return *t_creationStamp;
}

const GenericFader::PreviewGate *GenericFader::creationRehearsal()
{
    return t_creationRehearsal;
}

GenericFader::PreviewGate GenericFader::creationRehearsalOf(quint32 functionId)
{
    if (t_creationRehearsal == nullptr || t_creationFunction != functionId)
        return PreviewGate();
    return *t_creationRehearsal;
}

GenericFader::CreationScope::CreationScope(const PreviewGate *gate, const StampGate *stamp, quint32 functionId,
                                           const PreviewGate *rehearsal)
    : m_previousGate(t_creationGate)
    , m_previousStamp(t_creationStamp)
    , m_previousFunction(t_creationFunction)
    , m_previousRehearsal(t_creationRehearsal)
{
    t_creationGate = gate;
    t_creationStamp = stamp;
    t_creationFunction = functionId;
    t_creationRehearsal = rehearsal;
}

GenericFader::CreationScope::~CreationScope()
{
    t_creationGate = m_previousGate;
    t_creationStamp = m_previousStamp;
    t_creationFunction = m_previousFunction;
    t_creationRehearsal = m_previousRehearsal;
}

GenericFader::~GenericFader()
{
    // What it was showing on unpatched fixtures goes out with it.
    foreach (const FadeChannel &fc, m_channels)
        if (fc.isInert())
            showOnFixture(fc, 0);
}

void GenericFader::showOnFixture(const FadeChannel &fc, quint32 value) const
{
    if (m_doc == nullptr)
        return;
    Fixture *fx = m_doc->fixture(fc.fixture());
    if (fx == nullptr || fx->isPatched())
        return;
    const int n = qMax(1, fc.channelCount());
    for (int i = 0; i < n; ++i)
        fx->setPreviewValue(fc.channel() + quint32(i), ((const uchar *)&value)[n - 1 - i]);
}

QString GenericFader::name() const
{
    return m_name;
}

void GenericFader::setName(QString name)
{
    m_name = name;
}

quint32 GenericFader::parentFunctionID() const
{
    return m_fid;
}

void GenericFader::setParentFunctionID(quint32 fid)
{
    m_fid = fid;
}

int GenericFader::priority() const
{
    return m_priority;
}

void GenericFader::setPriority(int priority)
{
    m_priority = priority;
}

bool GenericFader::handleSecondary()
{
    return m_handleSecondary;
}

void GenericFader::setHandleSecondary(bool enable)
{
    m_handleSecondary = enable;
}

quint32 GenericFader::channelHash(quint32 fixtureID, quint32 channel)
{
    return ((fixtureID & 0x0000FFFF) << 16) | (channel & 0x0000FFFF);
}

void GenericFader::add(const FadeChannel& ch)
{
    quint32 hash = channelHash(ch.fixture(), ch.channel());

    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QHash<quint32,FadeChannel>::iterator channelIterator = m_channels.find(hash);
    if (channelIterator != m_channels.end())
    {
        // perform a HTP check
        if (channelIterator.value().current() <= ch.current())
            channelIterator.value() = ch;
    }
    else
    {
        m_channels.insert(hash, ch);
        qDebug() << "Added new fader with hash" << hash;
    }
}

void GenericFader::replace(const FadeChannel &ch)
{
    quint32 hash = channelHash(ch.fixture(), ch.channel());
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    m_channels.insert(hash, ch);
}

bool GenericFader::currentValue(quint32 fixtureID, quint32 channel, quint32 *out) const
{
    const quint32 hash = channelHash(fixtureID, channel);
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    auto it = m_channels.constFind(hash);
    if (it == m_channels.constEnd())
        return false;
    if (out != nullptr)
        *out = it.value().current();
    return true;
}

int GenericFader::targetOf(quint32 fixtureID, quint32 channel) const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    const auto it = m_channels.constFind(channelHash(fixtureID, channel));
    return it == m_channels.constEnd() ? -1 : int(it.value().target());
}

bool GenericFader::runningFade(quint32 fixtureID, quint32 channel, RunningFade &out) const
{
    const quint32 hash = channelHash(fixtureID, channel);
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    auto it = m_channels.constFind(hash);
    if (it == m_channels.constEnd())
        return false;
    out = runningFade(it.value());
    return true;
}

GenericFader::RunningFade GenericFader::runningFade(const FadeChannel &fc)
{
    RunningFade out;
    out.current = fc.current();
    out.start = fc.start();
    out.shape = fc.fadeShape();
    out.crossFade = (fc.flags() & FadeChannel::CrossFade) && fc.fadeTime() == 0;
    out.delayLeft = out.fadeLeft = 0;
    if (out.crossFade || fc.current() == fc.target())
        return out;
    // The delay counts in elapsed (FadeChannel::calculateCurrent()).
    const uint elapsed = fc.elapsed();
    if (elapsed < fc.delay())
    {
        out.delayLeft = fc.delay() - elapsed;
        out.fadeLeft = fc.fadeTime();
    }
    else if (fc.delay() + fc.fadeTime() > elapsed)
        out.fadeLeft = fc.delay() + fc.fadeTime() - elapsed;
    return out;
}

bool GenericFader::fadeOf(quint32 fixtureID, quint32 channel, quint32 primary, FadeChannel &out) const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    auto it = m_channels.constFind(channelHash(fixtureID, channel));
    if (it == m_channels.constEnd() && primary != QLCChannel::invalid())
        it = m_channels.constFind(channelHash(fixtureID, primary));
    if (it == m_channels.constEnd())
        return false;
    out = it.value();
    return true;
}

void GenericFader::remove(FadeChannel *ch)
{
    if (ch == NULL)
        return;

    quint32 hash = channelHash(ch->fixture(), ch->channel());
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    if (m_channels.remove(hash) == 0)
        qDebug() << "No FadeChannel found with hash" << hash;
}

void GenericFader::removeAll()
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    foreach (const FadeChannel &fc, m_channels)
        if (fc.isInert())
            showOnFixture(fc, 0);
    m_channels.clear();
    m_shared.clear();
}

void GenericFader::replaceAllDistinct(const QList<FadeChannel> &channels, const QVector<SharedDimmer> &shared)
{
    // With or without them, a frame sees the channels and their bars together.
    if (!shared.isEmpty() || !m_shared.isEmpty())
    {
        std::lock_guard<ChannelsLock> l(m_channelsLock);
        m_shared.clear();
        replaceAllDistinct(channels);
        m_shared = shared;
        return;
    }
    /* The same channels as it holds (an effect's, tick after tick): each
       given its new values where it is. A whole new table a tick was a
       fifth of a burning rig's EffectScriptRunner::writeDMX(), 24,000
       nodes made and freed. Distinct, as many as it holds and every one
       found: the same set. The universe's thread reads them after the
       tick, under this lock. */
    {
        std::lock_guard<ChannelsLock> l(m_channelsLock);
        if (channels.size() == m_channels.size() && !channels.isEmpty())
        {
            bool same = true;
            for (const FadeChannel &fc : channels)
            {
                auto it = m_channels.find(channelHash(fc.fixture(), fc.channel()));
                if (it == m_channels.end())
                {
                    same = false;
                    break;
                }
                it.value() = fc;
            }
            if (same)
                return;
            /* Not the same set: swapped whole, still under the lock (it is
               recursive), so no frame sees it part way. */
            replaceAll(channels);
            return;
        }
    }
    replaceAll(channels);
}

void GenericFader::replaceAll(const QList<FadeChannel> &channels)
{
    QHash<quint32, FadeChannel> next;
    next.reserve(channels.size());
    for (const FadeChannel &fc : channels)
        next.insert(channelHash(fc.fixture(), fc.channel()), fc);

    std::lock_guard<ChannelsLock> l(m_channelsLock);
    // Unpatched channels dropped from the set go dark on the fixture.
    for (auto it = m_channels.constBegin(); it != m_channels.constEnd(); ++it)
        if (it.value().isInert() && !next.contains(it.key()))
            showOnFixture(it.value(), 0);
    m_channels.swap(next);
}

void GenericFader::setChannelsFlag(int flag, bool on)
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    for (auto it = m_channels.begin(); it != m_channels.end(); ++it)
    {
        if (on)
            it.value().addFlag(flag);
        else
            it.value().removeFlag(flag);
    }
}

bool GenericFader::deleteRequested()
{
    return m_deleteRequest.load(std::memory_order_acquire);
}

void GenericFader::requestDelete()
{
    m_deleteRequest.store(true, std::memory_order_release);
}

GenericFader::ChannelRef GenericFader::getChannelFader(const Doc *doc, Universe *universe, quint32 fixtureID, quint32 channel)
{
    FadeChannel fc(doc, fixtureID, channel);
    quint32 primary = fc.primaryChannel();
    quint32 hash;

    // calculate hash depending on primary channel presence
    if (handleSecondary() && primary != QLCChannel::invalid())
        hash = channelHash(fc.fixture(), primary);
    else
        hash = channelHash(fc.fixture(), fc.channel());

    // Held from the lookup until the caller is done with the channel: the
    // universe thread's write() steps and removes channels under this lock.
    std::unique_lock<ChannelsLock> lock(m_channelsLock);
    if (doc != nullptr)
        m_doc = doc;

    // search for existing FadeChannel
    QHash<quint32,FadeChannel>::iterator channelIterator = m_channels.find(hash);
    if (channelIterator != m_channels.end())
    {
        FadeChannel *fcFound = &channelIterator.value();

        if (handleSecondary() &&
            fcFound->channelCount() == 1 &&
            primary != QLCChannel::invalid())
        {
            //qDebug() << "Adding channel to primary" << channel;
            fcFound->addChannel(channel);
            // An inert channel (unpatched fixture) has no address to read.
            if (universe && fcFound->address() != QLCChannel::invalid())
                fcFound->setCurrent(universe->fadeStartValue(int(fcFound->address() + 1)), 1);
        }
        return ChannelRef(std::move(lock), fcFound);
    }

    // set current universe value -- none for an inert channel (a fixture in
    // the inventory): it has no address, and sends nothing.
    if (universe && fc.address() != QLCChannel::invalid())
        fc.setCurrent(universe->fadeStartValue(int(fc.address())));   // S0: a Show-only channel's last build

    // new channel. Add to GenericFader
    channelIterator = m_channels.insert(hash, fc);
    //qDebug() << "Added new fader with hash" << hash;

    return ChannelRef(std::move(lock), &channelIterator.value());
}

QHash<quint32, FadeChannel> GenericFader::channels() const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    return m_channels;
}

bool GenericFader::peekAddress(quint32 address, FadeChannel *out) const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    for (auto it = m_channels.constBegin(); it != m_channels.constEnd(); ++it)
    {
        const FadeChannel &fc = it.value();
        if (fc.isInert())
            continue;
        const quint32 base = fc.addressInUniverse();
        if (base == QLCChannel::invalid())
            continue;
        if (address >= base && address < base + quint32(fc.channelCount()))
        {
            if (out != nullptr)
                *out = fc;
            return true;
        }
    }
    return false;
}

void GenericFader::noteLetGo(Universe *universe) const
{
    if (universe == nullptr || m_token == 0)
        return;
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    for (auto it = m_channels.constBegin(); it != m_channels.constEnd(); ++it)
    {
        const FadeChannel &fc = it.value();
        const quint32 base = fc.addressInUniverse();
        if (fc.isInert() || base == QLCChannel::invalid())
            continue;
        universe->noteLetGo(int(base), qMax(1, fc.channelCount()), m_token);
    }
}

qreal GenericFader::overrideMix(bool *isHit) const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    if (isHit != nullptr)
        *isHit = m_mixMode != MixOff;
    return m_mixMode == MixOff ? 1.0 : m_mix;
}

int GenericFader::channelsCount() const
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    return m_channels.count();
}

void GenericFader::write(Universe *universe)
{
    // A gated fader (a hazard's fire layer) writes nothing while closed.
    if (m_gate != nullptr && !m_gate->open())
        return;
    if (m_zeroAll)
    {
        for (int c = 0; c < 512; ++c)
            universe->write(c, 0, true);
    }

    if (m_monitoring)
        emit preWriteData(universe->id(), universe->preGMValues());

    qreal compIntensity = intensity() * parentIntensity();

    //qDebug() << "[GenericFader] writing channels: " << this << m_channels.count();

    // iterate through all the channels handled by this fader
    std::lock_guard<ChannelsLock> l(m_channelsLock);

    // An override hit's mix, once a frame: in over its fade in, held, then
    // out over its fade out. Under the channels' lock, as the Scene sets it
    // from the MasterTimer thread.
    if (m_mixMode != MixOff && m_paused == false)
    {
        m_mixElapsed += MasterTimer::tick();
        const qreal t = m_mixTime == 0 || m_mixElapsed >= m_mixTime
                        ? 1.0 : FadeShape::at(m_mixShape, qreal(m_mixElapsed) / qreal(m_mixTime));
        m_mix = m_mixMode == MixIn ? t : m_mixFrom * (1.0 - t);
    }
    // Looked at once per channel below: read it once. An override hit's
    // fader never holds an effect's Mix channels (those are the
    // EffectScriptRunner's own Override fader, below it), so the two mixes
    // never apply to one write: the hit mixes over what the effect wrote.
    const bool hitMix = m_mixMode != MixOff;
    /* A bar of pixels with one dimmer, a ring on some of them: its channels
       go together (SharedDimmer), from what is under them now. */
    QVarLengthArray<QPair<int, uchar>, 64> bars;
    if (!m_shared.isEmpty() && !hitMix && !m_fadeOut)
        for (const SharedDimmer &bar : std::as_const(m_shared))
            bar.lay([universe, &bar](int c) { return universe->preGMValue(bar.first + c); },
                    [&bars, &bar](int c, uchar value) { bars.append(qMakePair(bar.first + c, value)); });
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());

        /* An unpatched (inventory) fixture's channel has no real address: it
           must not fall through to the bare-channel-number address below. It
           still fades and follows intensity -- and what it would be goes to
           the fixture, for the rig view, instead of to a universe. Removed
           when done like any other channel: kept forever, they held a fading
           fader open so it was never deleted. */
        if (fc.isInert())
        {
            if (m_paused == false)
                fc.nextStep(MasterTimer::tick());
            quint32 value = fc.current();
            const int iflags = fc.flags();
            if (fc.canFade() && (iflags & FadeChannel::Intensity))
                value = fc.current(compIntensity);
            showOnFixture(fc, value);
            const bool zeroDone = fc.current() == 0 && fc.target() == 0 && fc.isReady();
            if (((iflags & FadeChannel::Intensity) && (iflags & FadeChannel::HTP)
                 && m_blendMode == Universe::NormalBlend) || m_fadeOut
                || (iflags & FadeChannel::Release))
            {
                if (zeroDone)
                {
                    showOnFixture(fc, 0);
                    it.remove();
                    continue;
                }
            }
            if ((iflags & FadeChannel::AutoRemove) && value == fc.target())
                it.remove();
            continue;
        }

        int flags = fc.flags();
        quint32 address = fc.addressInUniverse();
        int channelCount = fc.channelCount();

        if (address == QLCChannel::invalid())
        {
            qWarning() << "Invalid channel found";
            continue;
        }

        if (flags & FadeChannel::SetTarget)
        {
            fc.removeFlag(FadeChannel::SetTarget);
            fc.addFlag(FadeChannel::AutoRemove);
            for (int i = 0; i < channelCount; i++)
                fc.setTarget(universe->preGMValue(address + i), i);
        }

        // Calculate the next step
        if (m_paused == false)
            fc.nextStep(MasterTimer::tick());

        quint32 value = fc.current();

        // Apply intensity to channels that can fade
        if (fc.canFade())
        {
            if ((flags & FadeChannel::CrossFade) && fc.fadeTime() == 0)
            {
                // morph start <-> target depending on intensities
                bool rampUp = fc.target() > fc.start() ? true : false;
                value = rampUp ? fc.target() - fc.start() : fc.start() - fc.target();
                value = qreal(value) * intensity();
                value = qreal(rampUp ? fc.start() + value : fc.start() - value) * parentIntensity();
            }
            else if (flags & FadeChannel::Intensity)
            {
                value = fc.current(compIntensity);
            }
        }

        //qDebug() << "[GenericFader] >>> uni:" << universe->id() << ", address:" << address << ", value:" << value << "int:" << compIntensity;
        if (hitMix)
        {
            // An override hit: over what plays, by its mix. Kept while it
            // plays, a 0 too (a blackout hit holds its zeros).
            universe->writeMix(int(address), value, channelCount, m_mix);
            continue;
        }
        if (flags & FadeChannel::Override)
        {
            // Every byte of a 16-bit channel (a fader handling secondary
            // channels holds both in one FadeChannel), MSB first.
            // An edit preview's scenes: HTP among themselves (as at Auto),
            // over everything else. Other overrides (an effect owning a
            // channel) write verbatim.
            // A parked channel goes past the Grand Master as well.
            const bool edit = flags & FadeChannel::EditOverride;
            const bool pastGM = flags & FadeChannel::PastGM;
            // The Simple Desk over a parked channel: the Grand Master's again.
            const bool desk = m_priority == Universe::Desk;
            if (flags & FadeChannel::Mix)
            {
                // An effect part way in or out: from what is under it
                // (written by the faders before this one) to its own. The
                // channel as one number: byte by byte, the fine byte of a
                // 16-bit one saw-toothed all the way through the mix.
                double under = 0.0, full = 1.0;
                for (int i = 0; i < channelCount; i++)
                {
                    under = under * 256.0 + universe->preGMValue(int(address) + i);
                    full *= 256.0;
                }
                under *= fc.mixScale();
                double own = channelCount == 1 ? double(uchar(value)) : double(value);
                if ((flags & FadeChannel::MixHTP) && under > own)
                    own = under;
                value = quint32(qBound(0.0, std::round(under + (own - under) * fc.mixDepth()), full - 1.0));
            }
            for (int i = 0; i < channelCount; i++)
            {
                const uchar b = channelCount == 1 ? uchar(value) : ((uchar *)&value)[channelCount - 1 - i];
                if (edit)
                    universe->writeOverride(address + i, b);
                else if (pastGM)
                    universe->writePastGM(int(address) + i, b);
                else if (desk)
                    universe->writeDesk(int(address) + i, b);
                else
                    universe->write(address + i, b, true);
            }
            /* An edit preview stopped while it still wins on stage (Fade and
               stop, STOP ALL in Design): gone once it is out. Kept, its zero
               stayed over everything and the next GO was dark. */
            if (edit && m_fadeOut && fc.isReady())
            {
                universe->noteLetGo(int(address), channelCount, m_token);
                it.remove();
            }
            continue;
        }
        else if (flags & FadeChannel::Relative)
        {
            universe->writeRelative(address, value, channelCount);
        }
        else if (flags & FadeChannel::Flashing)
        {
            for (int i = 0; i < channelCount; i++)
                universe->write(address + i, ((uchar *)&value)[channelCount - 1 - i],
                                flags & FadeChannel::ForceLTP ? true : false);
            continue;
        }
        else
        {
            // treat value as a whole, so do this just once per FadeChannel
            universe->writeBlended(address, value, channelCount, m_blendMode);
        }

        if (((flags & FadeChannel::Intensity) &&
            (flags & FadeChannel::HTP) &&
            m_blendMode == Universe::NormalBlend) || m_fadeOut
            || (flags & FadeChannel::Release))
        {
            // Remove all channels that reach their target _zero_ value.
            // They have no effect either way so removing them saves a bit of CPU.
            if (fc.current() == 0 && fc.target() == 0 && fc.isReady())
                it.remove();
        }

        if (flags & FadeChannel::AutoRemove && value == fc.target())
        {
            // A one-shot writer (slider, programmer edit) leaves the value
            // where it put it: still set, for auto-open shutters. A fade-out
            // (SetTarget) is a function letting go, not setting anything.
            if (m_fadeOut == false && (flags & FadeChannel::Release) == 0)
                universe->holdChannels(int(address), channelCount);
            // Who left it there, for "Why is this on?" (only now, not per frame)
            universe->noteLetGo(int(address), channelCount, m_token);
            it.remove();
        }
    }

    for (const QPair<int, uchar> &value : std::as_const(bars))
        universe->write(value.first, value.second, true);

    // An override hit let go of: gone once it is all the way out.
    if (m_mixMode == MixOut && m_mix <= 0.0)
    {
        m_mixMode = MixOff;
        m_fadeOut = false;
        requestDelete();
        return;
    }

    // self-request deletion when fadeout is complete
    if (m_fadeOut && m_channels.isEmpty())
    {
        m_fadeOut = false;
        requestDelete();
    }
}

qreal GenericFader::intensity() const
{
    return m_intensity;
}

void GenericFader::adjustIntensity(qreal fraction)
{
    //qDebug() << name() << "I FADER intensity" << fraction << ", PARENT:" << m_parentIntensity;
    m_intensity = fraction;
}

qreal GenericFader::parentIntensity() const
{
    return m_parentIntensity;
}

void GenericFader::setParentIntensity(qreal fraction)
{
    //qDebug() << name() << "P FADER intensity" << m_intensity << ", PARENT:" << fraction;
    m_parentIntensity = fraction;
}

bool GenericFader::isPaused() const
{
    return m_paused;
}

void GenericFader::setPaused(bool paused)
{
    m_paused = paused;
}

bool GenericFader::isEnabled() const
{
    return m_enabled.load(std::memory_order_relaxed);
}

void GenericFader::setEnabled(bool enable)
{
    m_enabled.store(enable, std::memory_order_relaxed);
}

void GenericFader::startOverrideMix(uint fadeInMs, int shape)
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    m_mixMode = MixIn;
    m_mixTime = fadeInMs;
    m_mixShape = shape;
    m_mixElapsed = 0;
    m_mix = fadeInMs == 0 ? 1.0 : 0.0;
}

void GenericFader::releaseOverrideMix(uint fadeOutMs, int shape)
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    if (m_mixMode == MixOff || m_stopping.load(std::memory_order_relaxed))
        return;
    m_mixFrom = m_mix;
    m_mixMode = MixOut;
    m_mixTime = fadeOutMs;
    m_mixShape = shape;
    m_mixElapsed = 0;
    // Kept by the Universe until it is out (write() asks for deletion), and
    // never stuck paused (a paused hit stopped).
    m_fadeOut = true;
    m_paused = false;
}

bool GenericFader::isFadingOut() const
{
    return m_fadeOut && !m_cutFadeOut.load(std::memory_order_relaxed);
}

bool GenericFader::isCutOut() const
{
    return m_fadeOut && m_cutFadeOut.load(std::memory_order_relaxed);
}

void GenericFader::glideOut(uint fadeTime)
{
    /* As an override hit lets go: from its own levels to what the faders
       under it write -- each frame's, so a cue still fading in under it is
       followed, never snapshotted -- then the fader goes. */
    startOverrideMix(0);
    releaseOverrideMix(fadeTime);
}

void GenericFader::fadeAndStop(uint fadeTime)
{
    m_stopping.store(false, std::memory_order_relaxed);
    setFadeOut(true, fadeTime);
    // A hazard's fire layer: its own fade out still ends it sooner.
    m_stopping.store(m_gate == nullptr, std::memory_order_relaxed);
}

void GenericFader::setFadeOut(bool enable, uint fadeTime, int shape)
{
    if (m_stopping.load(std::memory_order_relaxed))
        return;
    m_fadeOut = enable;

    // A paused fader never advances, so it would never complete the fade out
    // and would be kept by the Universe forever. This happens, for example,
    // when a paused Show is stopped.
    if (enable)
        m_paused = false;

    // Out in no time is still out: each channel lands on the next frame. (It
    // returned here with the fader kept and its levels up, until STOP ALL.)
    if (enable == false && fadeTime == 0)
        return;

    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());

        fc.setStart(fc.current());
        // if not HTP and/or flashing, request channels
        // to target the current universe value
        // (will be handled in the write method)
        if (((fc.flags() & FadeChannel::Flashing) == 0) &&
            ((fc.flags() & FadeChannel::Intensity) == 0))
            fc.addFlag(FadeChannel::SetTarget);
        fc.setTarget(0);
        fc.setElapsed(0);
        fc.setReady(false);
        fc.setFadeTime(fc.canFade() ? fadeTime : 0);
        fc.setFadeShape(shape);
        // if flashing, remove the flag and treat
        // it like a regular fade out to target
        fc.removeFlag(FadeChannel::Flashing);
    }
}

void GenericFader::setFadeOut(bool enable, uint fadeTime, const QHash<quint32, uint> &channelFadeTimes)
{
    if (m_stopping.load(std::memory_order_relaxed))
        return;
    m_fadeOut = enable;
    if (enable)
        m_paused = false;       // as above: stopped while paused

    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());

        fc.setStart(fc.current());
        if (((fc.flags() & FadeChannel::Flashing) == 0) &&
            ((fc.flags() & FadeChannel::Intensity) == 0))
            fc.addFlag(FadeChannel::SetTarget);
        fc.setTarget(0);
        fc.setElapsed(0);
        fc.setReady(false);
        // Per-channel override (keyed by channelHash) wins over the default.
        const uint t = channelFadeTimes.value(it.key(), fadeTime);
        fc.setFadeTime(fc.canFade() ? t : 0);
        fc.removeFlag(FadeChannel::Flashing);
    }
}

void GenericFader::setFadeShapes(int shape, const QHash<quint32, int> &channelShapes)
{
    if (m_stopping.load(std::memory_order_relaxed))
        return;
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    for (auto it = m_channels.begin(); it != m_channels.end(); ++it)
        it.value().setFadeShape(channelShapes.isEmpty() ? shape : channelShapes.value(it.key(), shape));
}

void GenericFader::release(const std::function<bool(const FadeChannel &)> &which, uint fadeTime)
{
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());
        if (!which(fc))
            continue;
        if (fadeTime == 0 || !fc.canFade())
        {
            // At once, as a stop with no fade: an intensity is zeroed by
            // the universe next frame, anything else keeps its value.
            if (fc.isInert())
                showOnFixture(fc, 0);
            it.remove();
            continue;
        }
        fc.setStart(fc.current());
        if (((fc.flags() & FadeChannel::Flashing) == 0) &&
            ((fc.flags() & FadeChannel::Intensity) == 0))
            fc.addFlag(FadeChannel::SetTarget);
        fc.setTarget(0);
        fc.setElapsed(0);
        fc.setReady(false);
        fc.setFadeTime(fadeTime);
        fc.setDelay(0);
        fc.removeFlag(FadeChannel::Flashing);
        fc.addFlag(FadeChannel::Release);
    }
}

void GenericFader::setChannelTimings(const std::function<bool(const FadeChannel &, uint &, uint &)> &timing)
{
    if (m_stopping.load(std::memory_order_relaxed))
        return;
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());
        uint fade = fc.fadeTime(), delay = 0;
        if (!timing(fc, fade, delay))
            continue;
        // Later or longer, on the same curve.
        const int shape = fc.fadeShape();
        fc.setFadeTime(fc.canFade() ? fade : 0);
        fc.setDelay(delay);
        fc.setFadeShape(shape);
    }
}

void GenericFader::setBlendMode(Universe::BlendMode mode)
{
    m_blendMode = mode;
}

void GenericFader::setMonitoring(bool enable)
{
    m_monitoring = enable;
}

void GenericFader::resetCrossfade()
{
    qDebug() << name() << "resetting crossfade channels";
    std::lock_guard<ChannelsLock> l(m_channelsLock);
    QMutableHashIterator <quint32,FadeChannel> it(m_channels);
    while (it.hasNext() == true)
    {
        FadeChannel& fc(it.next().value());
        fc.removeFlag(FadeChannel::CrossFade);
    }
}

qint64 FaderGate::nowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}
