/*
  Q Light Controller Plus
  simpledeskengine.cpp

  Copyright (c) Heikki Junnila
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
#include <QMutexLocker>
#include <QVariant>
#include <QDebug>
#include <QThread>

#include "simpledeskengine.h"
#include "genericfader.h"
#include "mastertimer.h"
#include <utility>
#include "fadechannel.h"
#include "cuestack.h"
#include "universe.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "outputrulekeeper.h"
#include "fixturerest.h"

#define PROP_ID "id"

/****************************************************************************
 * Initialization
 ****************************************************************************/

SimpleDeskEngine::SimpleDeskEngine(Doc* doc)
    : QObject(doc)
    , m_doc(doc)
{
    qDebug() << Q_FUNC_INFO;
    Q_ASSERT(doc != NULL);
    doc->masterTimer()->registerDMXSource(this);
    /* The emergency stop (STOP ALL) is over the Simple Desk (owner,
       2026-12-23): everything it had up and not moved since is let go of,
       its playbacks stopped -- a level held with nothing running is what
       STOP ALL is for (E7: told later if the
       stop came from another thread, so a channel pushed again in the
       meantime keeps its new value). */
    if (OutputRuleKeeper *rules = doc->outputRuleKeeper())
        connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, [this](quint32 session) {
            releaseForStop(session);
        });
    /* A fixture patched, moved or unpatched under a channel the desk holds:
       the desk's channel there was made for what was patched before (its
       fader channel is keyed by fixture and channel), and a second one for
       the new fixture would write the same address -- the output then
       followed hash order. Rebuilt from the desk's values at the next
       write, one channel an address. */
    auto repatched = [this](quint32) {
        QMutexLocker locker(&m_mutex);
        if (m_values.isEmpty())
            return;
        m_repatched = true;
        setChanged(true);
        locker.unlock();
        dropHazardLevels();
        publishLevels(true);
    };
    connect(doc, &Doc::fixtureAdded, this, repatched);
    connect(doc, &Doc::fixtureChanged, this, repatched);
    connect(doc, &Doc::fixtureRemoved, this, repatched);
    // A held light that is a hazard from now on: never left up.
    if (doc->outputRuleKeeper() != nullptr)
    {
        connect(doc->outputRuleKeeper(), &OutputRuleKeeper::hazardsChanged, this,
                &SimpleDeskEngine::dropHazardLevels);
        connect(doc->outputRuleKeeper(), &OutputRuleKeeper::hazardsChanged, this, &SimpleDeskEngine::readHand);
    }
    connect(doc, &Doc::modeChanged, this, &SimpleDeskEngine::checkMode);
    connect(doc, &Doc::rehearsalModeChanged, this, &SimpleDeskEngine::checkMode);
    m_shut.store(lookOnly());
}

bool SimpleDeskEngine::lookOnly() const
{
    return m_doc->isLocked();
}

void SimpleDeskEngine::checkMode()
{
    m_shut.store(lookOnly(), std::memory_order_release);
    if (!lookOnly())
        return;
    const int held = int(heldChannels().size());
    // As a stop does: heads and curtains stay, the playbacks are stopped,
    // and a hazard kept off here stays off until a GO fires it.
    releaseForStop(UINT_MAX);
    if (held > 0)
        emit letGoForOperate(held);
}

void SimpleDeskEngine::readHand()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return;
    const QMap<uint, uchar> now = k->handLevels();
    QMutexLocker locker(&m_mutex);
    const bool changed = m_hand.keys() != now.keys();
    m_hand = now;
    locker.unlock();
    if (changed)
        emit heldChannelsChanged();
}

void SimpleDeskEngine::releaseForStop(quint32 session)
{
    QList<uint> drop;
    QList<CueStack*> running;
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
            if (m_channelEpochs.value(it.key()) < session)      // else pushed after the stop: the hand's
                drop << it.key();
        for (CueStack *cs : std::as_const(m_cueStacks))
            if (cs->isRunning())
                running << cs;
    }
    for (CueStack *cs : std::as_const(running))
        cs->stop();
    /* Pan, tilt and machinery stay where the desk had them, as STOP ALL
       leaves every one (FixtureRest): reset, the channel would fall to its
       definition's default and the head swing across the stage. */
    for (uint ch : std::as_const(drop))
        letGo(ch, FixtureRest::holdsPositionAt(m_doc, ch) || movesMachinery(ch));
}

SimpleDeskEngine::~SimpleDeskEngine()
{
    qDebug() << Q_FUNC_INFO;

    clearContents();
    m_doc->masterTimer()->unregisterDMXSource(this);
}

void SimpleDeskEngine::clearContents()
{
    qDebug() << Q_FUNC_INFO;

    /* Stop all cuestacks. The timer's next frame ends each of them; when it
       isn't running (App::clearDocument() stops it before it gets here) no
       frame ever comes, and waiting for one hung the app for good: what they
       light is let go of as they are deleted. */
    MasterTimer *timer = m_doc->masterTimer();
    foreach (CueStack* cs, m_cueStacks)
    {
        cs->stop();
        while (cs->isStarted() && !cs->isFlashing() && timer != NULL && timer->running())
            QThread::msleep(1);
    }

    // Deleted with the lock let go: each takes the timer's list of sources,
    // which the timer holds as it asks this engine (writeDMX()).
    QMutexLocker locker(&m_mutex);
    const QList<CueStack*> gone = m_cueStacks.values();
    m_cueStacks.clear();
    m_values.clear();
    m_hand.clear();
    m_channelEpochs.clear();
    m_commandQueue.clear();
    m_resetKeeps.clear();
    // Its faders go too: they held this show's channels into the next one.
    for (auto it = m_fadersMap.constBegin(); it != m_fadersMap.constEnd(); ++it)
        m_commandQueue.append(QPair<int,quint32>(DropFader, it.key()));
    locker.unlock();
    qDeleteAll(gone);
    publishLevels();
    emit heldChannelsChanged();
}

/****************************************************************************
 * Universe Values
 ****************************************************************************/

quint32 SimpleDeskEngine::refusedHazard(uint channel) const
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    return k != nullptr ? k->hazardAt(channel) : Fixture::invalidId();
}

bool SimpleDeskEngine::movesMachinery(uint channel) const
{
    const Fixture *fx = m_doc->fixture(m_doc->fixtureForAddress(channel));
    return fx != nullptr && FixtureRest::freezesOnStop(fx);
}

void SimpleDeskEngine::publishLevels(bool repatched)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return;
    QMap<uint, uchar> levels;
    {
        QMutexLocker locker(&m_mutex);
        levels = m_values;
    }
    k->setDeskLevels(levels, repatched);
}

void SimpleDeskEngine::dropHazardLevels()
{
    QList<uint> drop;
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
            if (it.value() > 0)
                drop << it.key();
    }
    for (uint ch : std::as_const(drop))
        if (refusedHazard(ch) != Fixture::invalidId())
            resetChannel(ch);
}

bool SimpleDeskEngine::keepsOff(quint32 fixtureId) const
{
    const Fixture *fx = m_doc->fixture(fixtureId);
    if (fx == nullptr)
        return false;
    QMutexLocker locker(&m_mutex);
    const auto it = m_values.lowerBound(fx->universeAddress());
    return it != m_values.constEnd() && it.key() < fx->universeAddress() + fx->channels();
}

bool SimpleDeskEngine::setByHand(uint channel, uchar value, QString *why)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 hazard = refusedHazard(channel);
    if (lookOnly())
    {
        if (why != nullptr)
            *why = tr("Operate: Simple Desk only shows what goes out. Change it in Rehearsal or Design.");
        return false;
    }
    bool up = false;
    {
        QMutexLocker locker(&m_mutex);
        up = m_hand.contains(channel);
    }
    if (hazard == Fixture::invalidId() || k == nullptr || (value == 0 && !up))
        return setValue(channel, value);
    const bool done = k->setHandLevel(channel, value, why);
    readHand();
    return done;
}

bool SimpleDeskEngine::setValue(uint channel, uchar value)
{
    if (lookOnly())
        return false;
    //qDebug() << Q_FUNC_INFO << "channel:" << channel << ", value:" << value;

    /* A hazard is turned off here, never on: nothing above 0 is ever kept,
       so arming it, a hold or a mode change finds nothing to let out. */
    if (value > 0 && refusedHazard(channel) != Fixture::invalidId())
        return false;

    QMutexLocker locker(&m_mutex);
    const bool taken = !m_values.contains(channel);
    /* Show only (S3): a channel really moved -- a new value, from the
       desk's fader or its input -- is the show from now on; the same value
       again (an echo, a page reload) stamps nothing. A stamp given before a
       Show-only fixture came onto the address does not count there (S0:
       the channel's own stamp is later). */
    if (taken || m_values.value(channel) != value)
        m_channelEpochs.insert(channel, GenericFader::stampEpoch());
    m_values[channel] = value;
    setChanged(true);
    locker.unlock();
    publishLevels();
    if (taken)
        emit heldChannelsChanged();
    return true;
}

QList<uint> SimpleDeskEngine::heldChannels() const
{
    QMutexLocker locker(&m_mutex);
    QList<uint> held = m_values.keys();
    for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
        if (!m_values.contains(it.key()))
            held << it.key();
    return held;
}

uchar SimpleDeskEngine::value(uint channel) const
{
    QMutexLocker locker(&m_mutex);
    if (m_values.contains(channel) == true)
        return m_values[channel];
    else
        return m_hand.value(channel, 0);
}

bool SimpleDeskEngine::hasChannel(uint channel)
{
    QMutexLocker locker(&m_mutex);
    return m_values.contains(channel) || m_hand.contains(channel);
}

void SimpleDeskEngine::setCue(const Cue& cue)
{
    qDebug() << Q_FUNC_INFO;

    if (lookOnly())
        return;
    QMap<uint, uchar> values = cue.values();
    for (auto it = values.begin(); it != values.end();)
        it = it.value() > 0 && refusedHazard(it.key()) != Fixture::invalidId() ? values.erase(it) : std::next(it);

    QMutexLocker locker(&m_mutex);
    m_values = values;
    setChanged(true);
    locker.unlock();
    publishLevels();
    emit heldChannelsChanged();
}

Cue SimpleDeskEngine::cue() const
{
    QMutexLocker locker(&m_mutex);
    return Cue(m_values);
}

void SimpleDeskEngine::resetUniverse(int universe)
{
    qDebug() << Q_FUNC_INFO;

    if (lookOnly())
        return;                 // it holds nothing, and changes nothing
    QSet<quint32> hands;
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
            if (int(it.key() >> 9) == universe)
                hands.insert(it.key());
    }
    for (quint32 ch : std::as_const(hands))
        if (m_doc->outputRuleKeeper() != nullptr)
            m_doc->outputRuleKeeper()->releaseHand(refusedHazard(ch));

    // A curtain stays where it is: a reset to 0 would run its motor.
    QSet<quint32> keeps;
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && fx->isPatched() && FixtureRest::freezesOnStop(fx))
            for (quint32 i = 0; i < fx->channels(); ++i)
                if (int((fx->universeAddress() + i) >> 9) == universe)
                    keeps.insert(fx->universeAddress() + i);

    // remove values previously set on universe
    QMutexLocker locker(&m_mutex);
    m_resetKeeps += keeps;
    QMapIterator <uint,uchar> it(m_values);
    while (it.hasNext() == true)
    {
        it.next();
        int uni = it.key() >> 9;
        if (uni == universe)
            m_values.remove(it.key());
    }

    // add command to queue. Will be taken care of at the next writeDMX call
    m_commandQueue.append(QPair<int,quint32>(ResetUniverse, universe));
    setChanged(true);
    locker.unlock();
    publishLevels();
    emit heldChannelsChanged();
}

void SimpleDeskEngine::releaseAll()
{
    const QList<uint> held = heldChannels();
    for (uint ch : held)
        resetChannel(ch);
}

void SimpleDeskEngine::resetChannel(uint channel)
{
    if (lookOnly())
        return;                 // it holds nothing, and changes nothing
    const quint32 hazard = refusedHazard(channel);
    const Fixture *fx = hazard != Fixture::invalidId() ? m_doc->fixture(hazard) : nullptr;
    if (fx == nullptr)
    {
        letGo(channel, movesMachinery(channel));
        return;
    }
    // A hazard is held whole, by hand or kept off: let go of whole.
    m_doc->outputRuleKeeper()->releaseHand(hazard);
    readHand();
    QList<uint> kept;
    {
        QMutexLocker locker(&m_mutex);
        for (quint32 c = 0; c < fx->channels(); ++c)
            if (m_values.contains(fx->universeAddress() + c))
                kept << fx->universeAddress() + c;
    }
    for (uint ch : std::as_const(kept))
        letGo(ch, false);
}

void SimpleDeskEngine::letGo(uint channel, bool stays)
{
    QMutexLocker locker(&m_mutex);
    if (m_values.contains(channel))
        m_values.remove(channel);

    // add command to queue. Will be taken care of at the next writeDMX call
    m_commandQueue.append(QPair<int,quint32>(stays ? ReleaseChannel : ResetChannel, channel));
    setChanged(true);
    locker.unlock();
    publishLevels();
    emit heldChannelsChanged();
}

/****************************************************************************
 * Cue Stacks
 ****************************************************************************/

CueStack* SimpleDeskEngine::cueStack(uint stack)
{
    QMutexLocker locker(&m_mutex);

    if (m_cueStacks.contains(stack) == false)
    {
        m_cueStacks[stack] = createCueStack();
        m_cueStacks[stack]->setProperty(PROP_ID, stack);
    }

    return m_cueStacks[stack];
}

CueStack* SimpleDeskEngine::createCueStack()
{
    qDebug() << Q_FUNC_INFO;

    CueStack* cs = new CueStack(m_doc);
    Q_ASSERT(cs != NULL);
    connect(cs, SIGNAL(currentCueChanged(int)), this, SLOT(slotCurrentCueChanged(int)));
    connect(cs, SIGNAL(started()), this, SLOT(slotCueStackStarted()));
    connect(cs, SIGNAL(stopped()), this, SLOT(slotCueStackStopped()));
    return cs;
}

void SimpleDeskEngine::slotCurrentCueChanged(int index)
{
    qDebug() << Q_FUNC_INFO;

    if (sender() == NULL)
        return;

    uint stack = sender()->property(PROP_ID).toUInt();
    emit currentCueChanged(stack, index);
}

void SimpleDeskEngine::slotCueStackStarted()
{
    qDebug() << Q_FUNC_INFO;

    if (sender() == NULL)
        return;

    uint stack = sender()->property(PROP_ID).toUInt();
    emit cueStackStarted(stack);
}

void SimpleDeskEngine::slotCueStackStopped()
{
    qDebug() << Q_FUNC_INFO;

    if (sender() == NULL)
        return;

    uint stack = sender()->property(PROP_ID).toUInt();
    emit cueStackStopped(stack);
}

/************************************************************************
 * Save & Load
 ************************************************************************/

bool SimpleDeskEngine::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCSimpleDeskEngine)
    {
        qWarning() << Q_FUNC_INFO << "Simple Desk Engine node not found";
        return false;
    }

    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCCueStack)
        {
            uint id = CueStack::loadXMLID(root);
            if (id != UINT_MAX)
            {
                CueStack* cs = cueStack(id);
                cs->loadXML(root);
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "Missing CueStack ID!";
            }
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unrecognized Simple Desk Engine tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

bool SimpleDeskEngine::saveXML(QXmlStreamWriter *doc) const
{
    qDebug() << Q_FUNC_INFO;
    Q_ASSERT(doc != NULL);

    doc->writeStartElement(KXMLQLCSimpleDeskEngine);

    QMutexLocker locker(&m_mutex);

    QHashIterator <uint,CueStack*> it(m_cueStacks);
    while (it.hasNext() == true)
    {
        it.next();

        // Save CueStack only if it contains something
        const CueStack* cs = it.value();
        if (cs->cues().size() > 0)
            cs->saveXML(doc, it.key());
    }

    /* End the <Engine> tag */
    doc->writeEndElement();

    return true;
}

/****************************************************************************
 * DMXSource
 ****************************************************************************/

GenericFader::ChannelRef SimpleDeskEngine::getFader(QList<Universe *> universes, quint32 universeID,
                                                     quint32 fixtureID, quint32 channel)
{
    // get the universe Fader first. If doesn't exist, create it
    QSharedPointer<GenericFader> fader = m_fadersMap.value(universeID, QSharedPointer<GenericFader>());
    if (fader.isNull())
    {
        fader = universes[universeID]->requestFader(Universe::Desk);     // over everything but safety
        fader->setName(QStringLiteral("Simple Desk"));     // WhyOn names it
        m_fadersMap[universeID] = fader;
    }

    return fader->getChannelFader(m_doc, universes[universeID], fixtureID, channel);
}

void SimpleDeskEngine::writeDMX(MasterTimer *timer, QList<Universe *> ua)
{
    QMutexLocker locker(&m_mutex);

    if (int(ua.count()) != m_universeCount)
    {
        // The fader of a universe deleted went with it: one brought back
        // gets its own, and the levels still held.
        while (!m_fadersMap.isEmpty() && m_fadersMap.lastKey() >= quint32(ua.count()))
            m_fadersMap.remove(m_fadersMap.lastKey());
        m_universeCount = int(ua.count());
        setChanged(true);
    }

    if (m_commandQueue.isEmpty() == false)
    {
        for (int i = 0; i < m_commandQueue.count(); i++)
        {
            QPair<int,quint32> command = m_commandQueue.at(i);
            if (command.first == ResetUniverse)
            {
                quint32 universe = command.second;
                if (universe >= (quint32)ua.count())
                    continue;

                // Around the machinery: its channels stay as they are.
                for (int from = 0; from < 512;)
                {
                    if (m_resetKeeps.contains((universe << 9) | quint32(from)))
                    {
                        ++from;
                        continue;
                    }
                    int to = from + 1;
                    while (to < 512 && !m_resetKeeps.contains((universe << 9) | quint32(to)))
                        ++to;
                    ua[universe]->reset(from, to - from);
                    from = to;
                }

                QSharedPointer<GenericFader> fader = m_fadersMap.value(universe, QSharedPointer<GenericFader>());
                if (!fader.isNull())
                {
                    // loop through all active fadechannels and restore defualt values
                    QHashIterator<quint32, FadeChannel> it(fader->channels());
                    while (it.hasNext() == true)
                    {
                        it.next();
                        FadeChannel fc = it.value();
                        Fixture *fixture = m_doc->fixture(fc.fixture());
                        quint32 chIndex = fc.channel();

                        if (fixture != NULL && fixture->isPatched()
                            && !m_resetKeeps.contains(fixture->universeAddress() + chIndex))
                        {
                            const QLCChannel *ch = fixture->channel(chIndex);
                            if (ch != NULL)
                            {
                                qDebug() << "Restoring default value of fixture" << fixture->id()
                                         << "channel" << chIndex << "value" << ch->defaultValue();
                                chIndex += fixture->address();

                                if (fixture->crossUniverse() && chIndex > 511)
                                    chIndex -= 512;

                                ua[universe]->setChannelDefaultValue(chIndex, ch->defaultValue());
                            }
                        }
                    }
                    ua[universe]->dismissFader(fader);
                    m_fadersMap.remove(universe);
                }
            }
            else if (command.first == DropFader)
            {
                QSharedPointer<GenericFader> fader = m_fadersMap.take(command.second);
                if (!fader.isNull() && command.second < (quint32)ua.count())
                    ua[command.second]->dismissFader(fader);
            }
            else if (command.first == ReleaseChannel)
            {
                QSharedPointer<GenericFader> fader = m_fadersMap.value(command.second >> 9, QSharedPointer<GenericFader>());
                if (!fader.isNull())
                {
                    FadeChannel fc(m_doc, Fixture::invalidId(), command.second);
                    fader->remove(&fc);
                }
            }
            else if (command.first == ResetChannel)
            {
                quint32 channel = command.second;
                quint32 universe = channel >> 9;
                QSharedPointer<GenericFader> fader = m_fadersMap.value(universe, QSharedPointer<GenericFader>());
                if (!fader.isNull())        // so the universe is there
                {
                    FadeChannel fc(m_doc, Fixture::invalidId(), channel);
                    Fixture *fixture = m_doc->fixture(fc.fixture());
                    quint32 chIndex = fc.channel();
                    fader->remove(&fc);

                    channel &= 0x01FF;      // on its universe
                    ua[universe]->reset(int(channel), 1);

                    if (fixture != NULL)
                    {
                        const QLCChannel *ch = fixture->channel(chIndex);
                        if (ch != NULL)
                        {
                            qDebug() << "Restoring default value of fixture" << fixture->id()
                                     << "channel" << chIndex << "value" << ch->defaultValue();
                            ua[universe]->setChannelDefaultValue(channel, ch->defaultValue());
                        }
                    }
                }
            }
        }
        m_commandQueue.clear();
        m_resetKeeps.clear();
    }

    if (hasChanged())
    {
        if (m_repatched)
        {
            for (const QSharedPointer<GenericFader> &f : std::as_const(m_fadersMap))
                if (!f.isNull())
                    f->removeAll();
            m_repatched = false;
        }
        QMapIterator <uint,uchar> it(m_values);
        while (it.hasNext() == true)
        {
            it.next();
            int uni = it.key() >> 9;
            int address = it.key();
            uchar value = it.value();
            if (uni >= ua.count())
                continue;       // deleted with its levels held
            GenericFader::ChannelRef fc = getFader(ua, uni, Fixture::invalidId(), address);
            fc->setCurrent(value);
            fc->setTarget(value);
            fc->addFlag(FadeChannel::Override);
            fc.release();
            // Its control's stamp (S3), channel by channel.
            QSharedPointer<GenericFader> fader = m_fadersMap.value(quint32(uni));
            if (!fader.isNull())
                fader->setChannelLiveEpoch(address & 0x1FF, m_channelEpochs.value(it.key()));
        }
        setChanged(false);
    }

    const bool shut = m_shut.load(std::memory_order_acquire);
    foreach (CueStack *cueStack, m_cueStacks)
    {
        if (cueStack == NULL)
            continue;

        // Operate: nothing here plays, not one frame, however it was started.
        if (shut && cueStack->isRunning())
            cueStack->stop();

        if (cueStack->isRunning())
        {
            if (!cueStack->isStarted())
                cueStack->preRun();

            cueStack->write(ua);
        }
        else
        {
            if (cueStack->isStarted())
                cueStack->postRun(timer, ua);
        }
    }
}
