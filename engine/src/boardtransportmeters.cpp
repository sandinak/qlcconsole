/*
  Q Light Controller Plus - qlcconsole
  boardtransportmeters.cpp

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

/*
 * A board's level meters (the owner 2026-12-25: "can we use that to show
 * active settings per layer?"). The X-Touch has one per strip, four green
 * LEDs, three orange and a red one; the P1-M twelve segments. Both are
 * Mackie Control meters: channel pressure D0 on MIDI channel 1, its data
 * byte the strip (high nibble) and a level 0-12 (low nibble: 0xC is 100 %,
 * the X-Touch's top orange LED; it lights a LED at 1, 3, 5, 7, 9, 11 and
 * 12). The board lets a meter fall by itself, and fast: sent again every
 * 200 ms, each held meter's top light blinked, all in step (the owner's
 * X-Touch, 2026-12-26; others' X-Touch code resends a held level every
 * 125 ms, or every frame). So a lit meter is sent on every tick.
 *
 * In Show Tree and Build mode the fader is the level SET and the meter the
 * level OUT: the brightest of the strip's lights on the output now. A
 * chase, an effect, a fade or a hit moves the meter while the fader holds
 * still; a layer ridden to 60 % reads 60 % on both once the fade is done.
 *
 *  - The cue's layers: each layer's lights (each one's dimmer, every
 *    head's, else its colour emitters). With the colour V-Pots up (AUX)
 *    the strip's colour part instead (red, green...), as its lower line
 *    says. A hit's strip: its lights.
 *  - Inside a layer: each light's own. At the Colour level each part's
 *    (the brightest red of the layer's lights...).
 *  - Nothing: a hazard's layer (fog, haze, a laser: a meter never says
 *    one is out), stage machinery (a curtain), a layer muted, or quiet
 *    while another is soloed, one released with no lights, a target's
 *    move, the Effect level's faders, and the Cues, Timeline and Speed
 *    modes.
 *  - Lights shared by two layers show the same output on both: the
 *    output does not say which layer lit them.
 *
 * Cost: what each strip reads (the universe and address of each channel)
 * is worked out in refresh(), already under the Show Tree's read cache,
 * and again only for a strip whose lights changed; each light's channels
 * once, until the patch changes (a pixel bar is 192 of them: the February
 * show's pixel cues read 24,000 channels on eight strips). A tick (every
 * 50 ms, only while a board shows meters) copies the last finished frame
 * of each universe it reads -- or, while one is being built, keeps the
 * last it had: a meter never waits for the lights, so it never holds up a
 * key's press behind it -- and takes the brightest byte of each strip, its
 * channels sorted so each frame is found once. A lit meter is sent each
 * tick, a dark one once. None of it goes in the Board Log (that
 * would be tens of lines a second): the log says when meters go on and
 * off, and the longest tick.
 */

#include "boardtransport.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "boardcueedit.h"
#include "surfacelayout.h"
#include "fixturerest.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "universe.h"
#include "collection.h"
#include "function.h"
#include "fixture.h"
#include "doc.h"

#include <QElapsedTimer>
#include <QDateTime>
#include <QTimer>
#include <algorithm>
#include <cmath>

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;
// The MIDI plugin's channel pressure (plugins/midi/src/common/midiprotocol.h), MIDI channel 1.
constexpr quint32 kChannelPressure = 512;

quint64 addressKey(const Fixture *f, quint32 channel)
{
    return (quint64(f->universe()) << 32) | quint32(f->address() + channel);
}

/** Light @p f's level channels: its dimmer (each head's when it has no
 *  master), else its colour emitters (a light with no dimmer). None: a
 *  hazard, stage machinery, no fixture mode. */
QList<quint64> intensityOf(const Fixture *f)
{
    QList<quint64> out;
    if (f == nullptr || f->fixtureMode() == nullptr || FixtureRest::isHazard(f) || FixtureRest::freezesOnStop(f))
        return out;
    const quint32 master = f->masterIntensityChannel();
    if (master != QLCChannel::invalid())
        return { addressKey(f, master) };
    for (int h = 0; h < f->heads(); ++h)
    {
        const quint32 ch = f->channelNumber(QLCChannel::Intensity, QLCChannel::MSB, h);
        if (ch != QLCChannel::invalid())
            out << addressKey(f, ch);
    }
    if (!out.isEmpty())
        return out;
    for (quint32 ch : QLCPalette::virtualDimmerChannels(f))
        out << addressKey(f, ch);
    return out;
}

/** Light @p f's colour part @p part (0-5: R G B W A UV), every head's. */
QList<quint64> colourOf(const Fixture *f, int part)
{
    static const int kColours[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue,
                                    QLCChannel::White, QLCChannel::Amber, QLCChannel::UV };
    QList<quint64> out;
    if (f == nullptr || f->fixtureMode() == nullptr || part < 0 || part > 5 || FixtureRest::isHazard(f))
        return out;
    for (int h = 0; h < f->heads(); ++h)
    {
        const quint32 ch = f->channelNumber(kColours[part], QLCChannel::MSB, h);
        if (ch != QLCChannel::invalid())
            out << addressKey(f, ch);
    }
    return out;
}
}

uchar BoardTransport::mcuMeterValue(int level)
{
    // A level that reads 0 % on the strip (0 or 1 of 255) is dark.
    if (level <= 1)
        return 0;
    // 1-12 (0xC, 100 %: the X-Touch's top orange LED; 0xD lit its red one): any light on lights the first.
    return uchar(qBound(1, int(std::lround(qMin(level, 255) * 12.0 / 255.0)), 12));
}

bool BoardTransport::showsMeters(quint32 universe) const
{
    return m_meters.contains(universe);
}

QList<int> BoardTransport::meterLevels(quint32 universe) const
{
    return m_meters.value(universe).levels;
}

BoardTransport::MeterSpec BoardTransport::meterSpec(quint32 universe, int strip) const
{
    MeterSpec spec;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return spec;
    auto partOf = [this, universe, strip]() {
        const int part = vpotFamily(universe) == VPots::Colour ? vpotPart(universe, strip) : -1;
        return part >= BoardCueEdit::Red && part <= BoardCueEdit::UV ? part - BoardCueEdit::Red : -1;
    };
    const Level lv = level(universe);
    if (lv == Level::Cue)
    {
        const quint32 layer = stripLayer(universe, strip);
        if (layer == kNone)
        {
            /* A hit's strip: its lights (hitFixtures() leaves a hazard's
               out), while it plays: dark until it fires, though the cue
               lights them too. A move, a spare: nothing. */
            const quint32 hit = mode(universe) == ShowTree ? stripHit(universe, strip) : kNone;
            if (hit != kNone && !st->isPreviewHitMuted(hit))
            {
                spec.fixtures = hitFixtures(hit);
                spec.gate = st->lookFunction(hit);
                if (const Collection *c = qobject_cast<const Collection *>(m_doc->function(spec.gate)))
                    for (quint32 fid : c->functions())
                        spec.gateParts.insert(fid);
            }
            return spec;
        }
        const quint32 cue = stripCue(universe, strip);
        // Muted, or quiet while another layer is soloed: it plays nothing.
        if (st->isPreviewMuted(cue, layer))
            return spec;
        if (st->previewSoloLayer() != kNone && st->previewedCue() == cue && st->previewSoloLayer() != layer)
            return spec;
        // The lights its V-Pot may turn: none for a hazard's, a curtain's, an opaque one.
        spec.fixtures = layerVPotLights(universe, strip);
        spec.part = partOf();
        return spec;
    }
    if (lv == Level::Layer)
    {
        const quint32 fid = stripFixture(universe, strip);
        if (fid != kNone)
            spec.fixtures = { fid };
        spec.part = partOf();
        return spec;
    }
    if (lv == Level::Colour)
    {
        spec.part = colourParts(universe).value(strip, -1);
        if (spec.part >= 0)
            spec.fixtures = colourFixtures(universe);
        return spec;
    }
    return spec;    // the Effect level: a setting's fader has no output of its own
}

QList<quint64> BoardTransport::meterKeys(const MeterSpec &spec) const
{
    QList<quint64> out;
    for (quint32 fid : spec.fixtures)
    {
        // Each light's channels once (a pixel bar is 192 of them), until the patch changes.
        const quint64 key = (quint64(fid) << 8) | quint64(spec.part + 1);
        auto it = m_meterKeys.constFind(key);
        if (it == m_meterKeys.constEnd())
        {
            const Fixture *f = m_doc->fixture(fid);
            it = m_meterKeys.insert(key, spec.part < 0 ? intensityOf(f) : colourOf(f, spec.part));
        }
        out << *it;
    }
    // Sorted, each once: a tick finds each universe's frame once.
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void BoardTransport::meterSources(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    const bool want = l.strips().mcuMeters && isEditMode(mode(universe));
    if (!want)
    {
        const auto it = m_meters.constFind(universe);
        if (it == m_meters.constEnd())
            return;
        /* Off: each meter that was lit dark at once (the board would let it
           fall over 2 s), also one resend() left to be sent again. */
        for (int s = 0; s < it->sent.size(); ++s)
            if (it->sent.at(s) > 0 || it->levels.value(s) > 0)
                sendMeter(universe, s, 0);
        note(universe, tr("Meters off; the longest reading took %1 ms")   // units-ok: level meters, and milliseconds
                           .arg(double(m_meterTickMaxNs) / 1e6, 0, 'f', 2));
        m_meters.remove(universe);
        emit metersChanged(universe);
        updateMeterTimer();
        return;
    }
    const bool fresh = !m_meters.contains(universe);
    Meters &m = m_meters[universe];
    const int n = l.strips().count();
    m.specs.resize(n);
    m.sources.resize(n);
    m.stripUniverses.resize(n);
    m.tail.resize(n);
    for (int s = 0; s < n; ++s)
    {
        /* Worked out again only when what the strip reads changed (a fader
           ridden, a key lit, refreshes the board; the lights it reads stay). */
        MeterSpec spec = meterSpec(universe, s);
        if (!m.stale && spec == m.specs.at(s))
            continue;
        m.sources[s] = meterKeys(spec);
        if (spec.gate != m.specs.at(s).gate)
            m.tail[s] = false;      // another hit on the strip (or none): not lit by the last one's fade
        m.specs[s] = spec;
        QList<quint32> on;
        for (quint64 k : std::as_const(m.sources.at(s)))
            if (on.isEmpty() || on.constLast() != quint32(k >> 32))
                on << quint32(k >> 32);
        m.stripUniverses[s] = on;
    }
    m.stale = false;
    m.universes.clear();
    for (const QList<quint32> &on : std::as_const(m.stripUniverses))
        for (quint32 u : on)
            m.universes.insert(u);
    while (m.levels.size() < n)
        m.levels << -1;
    while (m.sent.size() < n)
        m.sent << -1;
    if (fresh)
    {
        m_meterTickMaxNs = 0;
        // units-ok: level meters, and milliseconds
        note(universe, tr("Meters on: each strip's output now, read every %1 ms (not logged)").arg(kMeterTickMs));
    }
    updateMeterTimer();
}

void BoardTransport::meterPatchChanged()
{
    // A light added, gone, moved or given another mode: every strip's channels worked out again.
    m_meterKeys.clear();
    if (m_meters.isEmpty())
        return;
    for (Meters &m : m_meters)
        m.stale = true;     // read as they were until then: no meter drops for a turn
    // A turn later, once for a run of changes (a patch edit), not at the board's next press.
    if (m_meterRefreshQueued)
        return;
    m_meterRefreshQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_meterRefreshQueued = false;
        const QList<quint32> boards = m_meters.keys();
        for (quint32 u : boards)
            refresh(u);
    });
}

void BoardTransport::updateMeterTimer()
{
    const bool want = !m_meters.isEmpty() && !m_meterTimerHeld;
    if (want && m_meterTimer == nullptr)
    {
        m_meterTimer = new QTimer(this);
        m_meterTimer->setInterval(kMeterTickMs);
        connect(m_meterTimer, &QTimer::timeout, this, &BoardTransport::meterTick);
    }
    if (m_meterTimer == nullptr)
        return;
    if (want && !m_meterTimer->isActive())
        m_meterTimer->start();
    else if (!want && m_meterTimer->isActive())
        m_meterTimer->stop();
}

bool BoardTransport::sendMeter(quint32 universe, int strip, uchar value)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    // The data byte goes through the plugin's DMX-to-MIDI halving: twice it.
    if (iom == nullptr || !iom->sendMeter(universe, kChannelPressure, uchar(mcuMeterByte(strip, value) << 1)))
        return false;
    ++m_meterMessages;
    return true;
}

void BoardTransport::meterTick()
{
    if (m_meters.isEmpty())
    {
        updateMeterTimer();
        return;
    }
    QElapsedTimer took;
    took.start();
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    // Each universe a meter reads: its last finished frame, never waited for.
    QSet<quint32> wanted;
    for (const Meters &m : std::as_const(m_meters))
        wanted.unite(m.universes);
    for (quint32 u : std::as_const(wanted))
        if (Universe *uni = iom->universe(u))
            uni->tryPreGMValues(&m_meterFrames[u]);     // busy: the last one it had (none yet: empty)
    for (auto it = m_meterFrames.begin(); it != m_meterFrames.end();)
        it = wanted.contains(it.key()) ? std::next(it) : m_meterFrames.erase(it);
    for (auto it = m_meters.begin(); it != m_meters.end(); ++it)
    {
        Meters &m = it.value();
        bool changed = false;
        for (int s = 0; s < m.sources.size(); ++s)
        {
            const QList<quint64> &src = m.sources.at(s);
            int level = src.isEmpty() ? -1 : 0;
            /* A hit's: while it plays, and on while its lights fade out after
               (the owner 12-26: the meter "doesn't appear to match timing" --
               it went dark at the hit's stop, its fade out still to come). A
               look that stopped with it keeps its fader on the universe until
               it is dark; one the cue plays too (the same look on the same
               lights is one scene) plays on for the cue, and is not the hit's. */
            const MeterSpec &spec = m.specs.at(s);
            const Function *gf = spec.gate != kNone ? m_doc->function(spec.gate) : nullptr;
            bool open = spec.gate == kNone || (gf != nullptr && gf->isRunning());
            if (open || spec.gateParts.isEmpty())
                m.tail[s] = open && spec.gate != kNone;
            else if (m.tail.at(s))
            {
                QSet<quint32> fading;
                bool tail = false, seen = true;
                for (quint32 fid : spec.gateParts)
                    if (const Function *part = m_doc->function(fid))
                    {
                        if (part->isRunning() && part->stopped())
                            tail = true;            // stopping this tick: its fade out next
                        else if (!part->isRunning())
                            fading.insert(fid);
                    }
                for (int i = 0; !tail && !fading.isEmpty() && i < m.stripUniverses.at(s).size(); ++i)
                {
                    Universe *uni = iom->universe(m.stripUniverses.at(s).at(i));
                    bool has = false;
                    if (uni == nullptr)
                        continue;
                    if (!uni->tryHasFadersOf(fading, &has))
                        seen = false;               // being worked this moment: as it was
                    else
                        tail = has;
                }
                if (seen || tail)
                    m.tail[s] = tail;
                open = m.tail.at(s);
            }
            // Sorted by universe (meterKeys()): each frame found once, done at full.
            quint32 at = kNone;
            const uchar *frame = nullptr;
            int size = 0;
            for (int i = 0; open && level < 255 && i < src.size(); ++i)
            {
                const quint64 k = src.at(i);
                if (quint32(k >> 32) != at)
                {
                    at = quint32(k >> 32);
                    const auto f = m_meterFrames.constFind(at);
                    frame = f != m_meterFrames.constEnd() ? reinterpret_cast<const uchar *>(f->constData()) : nullptr;
                    size = f != m_meterFrames.constEnd() ? int(f->size()) : 0;
                }
                const int addr = int(quint32(k));
                if (frame != nullptr && addr < size && frame[addr] > level)
                    level = frame[addr];
            }
            if (m.levels.at(s) != level)
            {
                m.levels[s] = level;
                changed = true;
            }
            const int v = mcuMeterValue(level);
            // A change at once; a lit meter each tick, before the board lets it fall.
            if (v != m.sent.at(s) || v > 0)
                if (sendMeter(it.key(), s, uchar(v)))
                    m.sent[s] = v;
        }
        if (changed)
            emit metersChanged(it.key());
    }
    m_meterTickNs = took.nsecsElapsed();
    m_meterTickMaxNs = qMax(m_meterTickMaxNs, m_meterTickNs);
}
