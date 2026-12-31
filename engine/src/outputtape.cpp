/*
  Q Light Controller Plus
  outputtape.cpp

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

#include <algorithm>
#include <climits>
#include <cstring>
#include <limits>

#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "inputoutputmap.h"
#include "outputtape.h"
#include "fixturerest.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "showclock.h"
#include "universe.h"
#include "fixture.h"
#include "doc.h"

/****************************************************************************
 * One universe's
 ****************************************************************************/

void UniverseTape::setAllowed(const QByteArray &mask)
{
    QMutexLocker locker(&m_mutex);
    m_allowed = mask;
    m_frames.clear();
}

void UniverseTape::record(const uchar *values, int size, qint64 now)
{
    QMutexLocker locker(&m_mutex);
    size = qMin(size, int(m_allowed.size()));
    if (size <= 0)
        return;
    // What may not be on it never is, whoever reads it.
    m_scratch.resize(size);
    uchar *to = reinterpret_cast<uchar *>(m_scratch.data());
    const uchar *mask = reinterpret_cast<const uchar *>(m_allowed.constData());
    for (int i = 0; i < size; ++i)
        to[i] = values[i] & mask[i];

    // The clock was put back (a test's): what came after now never was.
    while (!m_frames.isEmpty() && m_frames.constLast().from > now)
        m_frames.removeLast();
    // A still look is one frame, however long it stands.
    if (!m_frames.isEmpty() && m_frames.constLast().values.size() == size
        && std::memcmp(m_frames.constLast().values.constData(), m_scratch.constData(), size_t(size)) == 0)
        return;

    TapeFrame frame;
    frame.from = now;
    frame.values = QByteArray(m_scratch.constData(), size);
    m_frames.append(frame);
    // The oldest goes once the next one is older than all that is asked for.
    int gone = 0;
    while (gone + 1 < m_frames.size() && m_frames.at(gone + 1).from <= now - kKeptMs)
        ++gone;
    if (gone > 0)
        m_frames.remove(0, gone);
}

void UniverseTape::erase()
{
    QMutexLocker locker(&m_mutex);
    m_frames.clear();
}

QList<TapeFrame> UniverseTape::frames() const
{
    QMutexLocker locker(&m_mutex);
    return m_frames;
}

qint64 UniverseTape::begins() const
{
    QMutexLocker locker(&m_mutex);
    return m_frames.isEmpty() ? std::numeric_limits<qint64>::max() : m_frames.constFirst().from;
}

QByteArray UniverseTape::at(qint64 ms) const
{
    QMutexLocker locker(&m_mutex);
    return at(m_frames, ms);
}

QByteArray UniverseTape::at(const QList<TapeFrame> &frames, qint64 ms)
{
    if (frames.isEmpty())
        return QByteArray();
    const auto after = std::upper_bound(frames.constBegin(), frames.constEnd(), ms,
                                        [](qint64 t, const TapeFrame &f) { return t < f.from; });
    return after == frames.constBegin() ? after->values : std::prev(after)->values;
}

/****************************************************************************
 * The show's
 ****************************************************************************/

OutputTape::OutputTape(Doc *doc)
    : QObject(nullptr)
    , m_doc(doc)
{
    connect(doc, &Doc::fixtureAdded, this, &OutputTape::slotPatchChanged);
    connect(doc, &Doc::fixtureRemoved, this, &OutputTape::slotPatchChanged);
    connect(doc, &Doc::fixtureChanged, this, &OutputTape::slotPatchChanged);
}

OutputTape::~OutputTape()
{
    setRunning(false);
}

void OutputTape::setRunning(bool on)
{
    if (on == m_running)
        return;
    m_running = on;
    if (on)
    {
        m_patchChanged = false;
        attach();
        return;
    }
    if (InputOutputMap *io = m_doc->inputOutputMap())
        for (Universe *u : io->universes())
            if (u != nullptr)
                u->setTape(QSharedPointer<UniverseTape>());
    m_tapes.clear();
}

void OutputTape::attach()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    if (io == nullptr)
        return;
    const QList<Universe *> universes = io->universes();
    m_tapes.clear();
    for (int i = 0; i < universes.size(); ++i)
        m_tapes << QSharedPointer<UniverseTape>(new UniverseTape);
    setMasks();                     // before a universe can write on one
    for (int i = 0; i < universes.size(); ++i)
        if (universes.at(i) != nullptr)
            universes.at(i)->setTape(m_tapes.at(i));
}

void OutputTape::setMasks()
{
    QVector<QByteArray> masks(m_tapes.size(), QByteArray(UNIVERSE_SIZE, char(0)));
    for (const Fixture *fx : m_doc->fixtures())
    {
        const int u = fx != nullptr ? int(fx->universe()) : -1;
        if (u < 0 || u >= masks.size())
            continue;
        const TapeLight light = lightOf(fx);
        const auto allow = [&masks, u, fx](const QVector<TapeChannel> &channels) {
            for (const TapeChannel &c : channels)
                if (int(fx->address() + c.channel) < UNIVERSE_SIZE)
                    masks[u][int(fx->address() + c.channel)] = char(0xFF);
        };
        allow(light.shared);
        for (const QVector<TapeChannel> &head : light.heads)
            allow(head);
    }
    /* Two fixtures patched on one address, one of them a hazer or a curtain:
       it is that one's. */
    for (const Fixture *fx : m_doc->fixtures())
    {
        const int u = fx != nullptr && !takes(fx) ? int(fx->universe()) : -1;
        if (u < 0 || u >= masks.size())
            continue;
        for (quint32 c = 0; c < fx->channels() && int(fx->address() + c) < UNIVERSE_SIZE; ++c)
            masks[u][int(fx->address() + c)] = 0;
    }
    m_masks = masks;
    for (int i = 0; i < m_tapes.size(); ++i)
        m_tapes.at(i)->setAllowed(masks.at(i));
}

bool OutputTape::has(int u, int channel) const
{
    return u >= 0 && u < m_masks.size() && channel >= 0 && channel < m_masks.at(u).size()
        && m_masks.at(u).at(channel) != 0;
}

void OutputTape::follow()
{
    if (!m_running || m_doc->inputOutputMap() == nullptr)
        return;
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    bool same = universes.size() == m_tapes.size();
    for (int i = 0; same && i < universes.size(); ++i)
        same = universes.at(i) == nullptr || universes.at(i)->tape() == m_tapes.at(i);
    if (!same)
    {
        ++m_patchVersion;
        attach();
    }
    else if (m_patchChanged)
        setMasks();
    m_patchChanged = false;
}

void OutputTape::slotPatchChanged()
{
    ++m_patchVersion;
    if (!m_running || m_patchChanged)
        return;
    /* The bytes at an address are another light's now: nothing is kept until
       follow() has read the patch again, once for however many changed. */
    m_patchChanged = true;
    for (const QSharedPointer<UniverseTape> &tape : std::as_const(m_tapes))
        tape->setAllowed(QByteArray());
}

void OutputTape::erase()
{
    for (const QSharedPointer<UniverseTape> &tape : std::as_const(m_tapes))
        tape->erase();
}

void OutputTape::mark(qint64 now)
{
    const qint64 was = m_mark.load();
    if (now < was || now - was > kOneGoMs)
        m_mark.store(now);
}

OutputTape::Reel OutputTape::reel(qint64 now) const
{
    Reel reel;
    const qint64 mark = m_mark.load();
    const bool started = now >= mark && now - mark <= kStartMs;
    reel.pressed = started ? mark : now;
    for (const QSharedPointer<UniverseTape> &tape : m_tapes)
    {
        QList<TapeFrame> frames = tape->frames();
        // What it started with has been going out for a frame or two.
        while (started && !frames.isEmpty() && frames.constLast().from >= mark)
            frames.removeLast();
        reel.universes << frames;
    }
    return reel;
}

QByteArray OutputTape::Reel::at(int u, qint64 ms) const
{
    return u >= 0 && u < universes.size() ? UniverseTape::at(universes.at(u), ms) : QByteArray();
}

QByteArray OutputTape::at(int u, qint64 ms) const
{
    return u >= 0 && u < m_tapes.size() ? m_tapes.at(u)->at(ms) : QByteArray();
}

qint64 OutputTape::begins(int u) const
{
    return u >= 0 && u < m_tapes.size() ? m_tapes.at(u)->begins() : std::numeric_limits<qint64>::max();
}

/****************************************************************************
 * What of a light
 ****************************************************************************/

bool OutputTape::takes(const Fixture *fx)
{
    // Hazards are no Light by behaviour(); said again, as this one matters.
    return fx != nullptr && FixtureRest::takesStrobe(fx) && !FixtureRest::isHazard(fx)
        && !fx->outputRules().testFlag(Fixture::ShowOnly) && !fx->outputRules().testFlag(Fixture::Switch);
}

/** Channel @p ch of a light has no place on a tape. */
static bool neverOnTape(const QLCChannel *ch)
{
    if (ch == nullptr || ch->group() == QLCChannel::Maintenance || ch->group() == QLCChannel::Nothing
        || ch->group() == QLCChannel::NoGroup || FixtureRest::isAtmosphereChannel(ch))
        return true;
    const QString name = ch->name();
    const auto named = [&name](std::initializer_list<const char *> words) {
        return std::any_of(words.begin(), words.end(), [&name](const char *w) {
            return name.contains(QLatin1String(w), Qt::CaseInsensitive);
        });
    };
    // Something else built into the light.
    if (named({ "laser", "flame", "spark", "pyro" }))
        return true;
    // Its upkeep filed under another group (a dimmer may well be a "Lamp 1").
    return ch->group() != QLCChannel::Intensity && named({ "reset", "lamp", "ignit" });
}

static TapeChannel tapeChannel(quint32 c, const QLCChannel *ch)
{
    TapeChannel t;
    t.channel = c;
    t.fine = ch->controlByte() != QLCChannel::MSB;
    switch (ch->group())
    {
    case QLCChannel::Intensity:
    case QLCChannel::Colour:
        switch (ch->colour())
        {
        case QLCChannel::NoColour:
            t.kind = ch->group() == QLCChannel::Intensity ? TapeChannel::Level : TapeChannel::Step;
            break;
        case QLCChannel::Cyan:
        case QLCChannel::Magenta:
        case QLCChannel::Yellow:
            t.kind = TapeChannel::Filter;
            break;
        default:
            t.kind = TapeChannel::Emitter;
            break;
        }
        break;
    case QLCChannel::Pan:
    case QLCChannel::Tilt:
    case QLCChannel::Beam:
    case QLCChannel::Speed:
        t.kind = TapeChannel::Move;
        break;
    default:
        t.kind = TapeChannel::Step;
        break;
    }
    if (ch->group() == QLCChannel::Shutter)
    {
        t.closed = QByteArray(256, char(0));
        for (int v = 0; v < 256; ++v)
            if (QLCPalette::channelShutterIntent(ch, v) == QLCPalette::ShutterIntentClosed)
                t.closed[v] = char(1);
    }
    return t;
}

TapeLight OutputTape::lightOf(const Fixture *fx)
{
    TapeLight light;
    const QLCFixtureMode *mode = takes(fx) ? fx->fixtureMode() : nullptr;
    if (mode == nullptr)
        return light;
    const QVector<QLCChannel *> channels = mode->channels();
    const QVector<QLCFixtureHead> &heads = mode->heads();
    QVector<int> headOf(channels.size(), -1);
    // A light of one head: all of it is that head's, its master dimmer too.
    if (heads.size() <= 1)
        headOf.fill(0);
    for (int h = 0; h < heads.size(); ++h)
        for (quint32 c : heads.at(h).channels())
            if (int(c) < headOf.size())
                headOf[int(c)] = h;
    light.heads.resize(qMax(1, int(heads.size())));
    const quint32 master = heads.size() > 1 ? fx->masterIntensityChannel() : QLCChannel::invalid();
    for (int c = 0; c < channels.size(); ++c)
    {
        if (neverOnTape(channels.at(c)))
            continue;
        const int h = quint32(c) == master ? -1 : headOf.at(c);
        (h < 0 ? light.shared : light.heads[h]) << tapeChannel(quint32(c), channels.at(c));
    }
    return light;
}
