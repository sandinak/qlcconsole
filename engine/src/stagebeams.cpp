/*
  Q Light Controller Plus
  stagebeams.cpp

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

#include <QColor>
#include <QMutexLocker>
#include <QtMath>
#include <algorithm>
#include <cmath>

#include "stagebeams.h"
#include "monitorproperties.h"
#include "inputoutputmap.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlccapability.h"
#include "fixturerest.h"
#include "floorfollow.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "aimsolver.h"
#include "areacover.h"
#include "righeads.h"
#include "universe.h"
#include "fixture.h"
#include "doc.h"

/** The lights that can point are looked for again after this long, for a
 *  mode or a behaviour changed while an effect runs (a light added or gone
 *  shows at once). */
static const qint64 kMoversMs = 1000;

/** Looks started within this long are one GO (keep()). */
static const qint64 kOneGoMs = 100;

/** A head turns once it is this far (a chord, so near enough radians) from
 *  where it pointed: a quarter of a degree. */
static const float kTurned = 0.0044f;

/** Not looked at for this long, a head is met anew: what it did meanwhile is
 *  not a turn seen now. */
static const qint64 kMetAnewMs = 500;

/** The stage before a GO counts for effects heard of within this long. */
static const qint64 kKeptMs = 250;

float StageBeams::Beam::radiusAt(const QVector3D &point) const
{
    return qMax(0.05f, QVector3D::dotProduct(point - origin, dir) * tanHalf);
}

StageBeams::StageBeams(Doc *doc)
    : m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
}

void StageBeams::begin(qint64 nowMs)
{
    ++m_tick;
    m_nowMs = nowMs;
}

void StageBeams::keep(const QList<Universe *> &universes, qint64 nowMs)
{
    QMutexLocker locker(&m_keptMutex);
    if (m_keptAt >= 0 && nowMs >= m_keptAt && nowMs - m_keptAt < kOneGoMs)
        return;                         // the same GO: the stage as it was before all of it
    m_keptAt = nowMs;
    for (const Universe *uni : universes)
    {
        Frame &f = m_kept[uni->id()];
        if (!uni->tryFrames(&f.before, &f.sent))
        {
            f.before.clear();
            f.sent.clear();
        }
    }
}

void StageBeams::beginBefore(qint64 nowMs)
{
    QMutexLocker locker(&m_keptMutex);
    if (m_keptAt < 0 || nowMs < m_keptAt || nowMs - m_keptAt >= kKeptMs)
    {
        begin(nowMs);
        return;
    }
    begin(m_keptAt);
    for (auto it = m_kept.constBegin(); it != m_kept.constEnd(); ++it)
    {
        if (it->sent.isEmpty())
            continue;
        m_frames[it.key()] = it.value();
        m_frames[it.key()].tick = m_tick;
    }
}

QHash<quint32, QByteArray> StageBeams::before(const QList<quint32> &fids, qint64 nowMs)
{
    beginBefore(nowMs);
    QHash<quint32, QByteArray> out;
    for (quint32 fid : fids)
    {
        QByteArray values;
        if (valuesOf(m_doc->fixture(fid), values))
            out.insert(fid, values);
    }
    begin(nowMs);
    return out;
}

void StageBeams::watch(const QList<quint32> &fids, qint64 nowMs)
{
    beginBefore(nowMs);
    for (quint32 fid : fids)
        beamsOf(fid);                   // (one already being followed is further on: left as it is)
    begin(nowMs);
    for (quint32 fid : fids)
        beamsOf(fid);
}

void StageBeams::leaveStage()
{
    m_offStage = true;
    m_given.clear();
    m_heads.clear();
    m_followers.clear();
    m_turns.clear();
    ++m_tick;
}

void StageBeams::setValues(const QHash<quint32, QByteArray> &values)
{
    m_offStage = true;
    m_given = values;
    ++m_tick;
}

const BeamOcclusion::Model &StageBeams::sight()
{
    if (m_sight.isNull() || m_sightTick != m_tick)
    {
        m_sightTick = m_tick;
        const MonitorProperties *mp = m_doc->monitorProperties();
        if (mp != nullptr)
            m_sight = mp->occlusionModel(m_doc);
        if (m_sight.isNull())
            m_sight = BeamOcclusion::ModelPtr(new BeamOcclusion::Model());
    }
    return *m_sight;
}

const StageBeams::Frame *StageBeams::frame(quint32 index)
{
    Frame &f = m_frames[index];
    if (f.tick != m_tick)
    {
        f.tick = m_tick;
        InputOutputMap *iom = m_doc->inputOutputMap();
        Universe *uni = iom != nullptr ? iom->universe(index) : nullptr;
        // Being built this moment: the last one it had, nothing waited for.
        if (uni != nullptr)
            uni->tryFrames(&f.before, &f.sent);
    }
    return f.sent.isEmpty() ? nullptr : &f;
}

bool StageBeams::valuesOf(const Fixture *fx, QByteArray &values)
{
    const QLCFixtureMode *mode = fx != nullptr ? fx->fixtureMode() : nullptr;
    if (mode == nullptr)
        return false;
    const int n = int(fx->channels());
    if (m_offStage)
    {
        const auto it = m_given.constFind(fx->id());
        if (it == m_given.constEnd() || it->size() < n)
            return false;
        values = *it;
        return true;
    }
    if (!fx->isPatched())
        return false;
    values.resize(n);
    const QVector<QLCChannel *> chans = mode->channels();
    const quint32 first = fx->universeAddress();
    const Frame *f = nullptr;
    quint32 at = 0xFFFFFFFF;
    for (int c = 0; c < n; ++c)
    {
        const quint32 abs = first + quint32(c);     // on into the next universe, if it crosses
        if ((abs >> 9) != at)
        {
            at = abs >> 9;
            f = frame(at);
            if (f == nullptr)
                return false;
        }
        const int a = int(abs & 511);
        const QLCChannel *ch = c < chans.size() ? chans.at(c) : nullptr;
        // How lit it is, before the Grand Master; everything else as sent.
        const QByteArray &from = ch != nullptr && ch->group() == QLCChannel::Intensity ? f->before : f->sent;
        values[c] = a < from.size() ? from.at(a) : char(0);
    }
    return true;
}

const QList<quint32> &StageBeams::movers()
{
    const QList<Fixture *> fixtures = m_doc->fixtures();
    quint64 key = quint64(fixtures.size());
    for (const Fixture *fx : fixtures)
        key = key * 1099511628211ull + quint64(fx->id());
    if (m_moversAt >= 0 && key == m_moversKey && m_nowMs - m_moversAt < kMoversMs && m_nowMs >= m_moversAt)
        return m_movers;
    m_moversKey = key;
    m_moversAt = m_nowMs;
    m_movers.clear();
    for (const Fixture *fx : fixtures)
        if (fx->fixtureMode() != nullptr && !FloorFollow::cannotPoint(fx) && FixtureRest::takesStrobe(fx))
            m_movers << fx->id();
    m_canPoint = QSet<quint32>(m_movers.constBegin(), m_movers.constEnd());
    return m_movers;
}

void StageBeams::step(const Fixture *fx, int head, const QByteArray &values, double &pan, double &tilt)
{
    const QLCFixtureMode *mode = fx->fixtureMode();
    const QLCFixtureHead *h = &mode->heads().at(head >= 0 && head < mode->heads().size() ? head : 0);
    if (h->channelNumber(QLCChannel::Pan, QLCChannel::MSB) == QLCChannel::invalid()
        && h->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) == QLCChannel::invalid())
        h = &mode->heads().first();
    // The DMX fraction, fine byte too: what headDirection() takes back.
    auto fraction = [&values, h](QLCChannel::Group g) {
        const quint32 msb = h->channelNumber(g, QLCChannel::MSB), lsb = h->channelNumber(g, QLCChannel::LSB);
        if (msb == QLCChannel::invalid() || msb >= quint32(values.size()))
            return 0.0;
        double v = double(uchar(values.at(int(msb))));
        if (lsb != QLCChannel::invalid() && lsb < quint32(values.size()))
            v += double(uchar(values.at(int(lsb)))) / 256.0;
        return v / 255.0;
    };
    MoveSpeed::Follower &f = m_followers[(quint64(fx->id()) << 32) | quint32(head + 1)];
    f.step(fx, fraction(QLCChannel::Pan), fraction(QLCChannel::Tilt), m_nowMs);
    pan = f.pan;
    tilt = f.tilt;
}

bool StageBeams::moves(quint32 fid, int head, const QVector3D &dir)
{
    Turn &t = m_turns[(quint64(fid) << 32) | quint32(head + 1)];
    if (t.seen < 0 || m_nowMs < t.seen || m_nowMs - t.seen > kMetAnewMs)
    {
        t.dir = dir;
        t.turned = -1;
    }
    else if ((dir - t.dir).lengthSquared() > kTurned * kTurned)
    {
        t.dir = dir;
        t.turned = m_nowMs;
    }
    t.seen = m_nowMs;
    return t.turned >= 0 && m_nowMs - t.turned < parkedMs();
}

const QVector<StageBeams::Beam> &StageBeams::beamsOf(quint32 fid)
{
    Head &known = m_heads[fid];
    if (known.tick == m_tick)
        return known.beams;
    known.tick = m_tick;

    movers();
    const Fixture *fx = m_canPoint.contains(fid) ? m_doc->fixture(fid) : nullptr;
    MonitorProperties *mp = m_doc->monitorProperties();
    if (fx == nullptr || mp == nullptr || fx->fixtureMode() == nullptr || fx->fixtureMode()->heads().isEmpty()
        || !valuesOf(fx, m_scratch))
    {
        known.beams.clear();
        return known.beams;
    }
    QVector<int> heads = AimSolver::arms(fx);
    const bool arms = !heads.isEmpty();
    if (!arms)
        heads << -1;
    const FixtureRigProps rp = mp->fixtureRigProps(fid);
    known.beams.resize(heads.size());
    int out = 0;
    for (int head : std::as_const(heads))
    {
        AimSolver::Frame frame;
        if (!AimSolver::frameFor(m_doc, GroupHead(fid, head), frame))
            continue;
        /* Followed even while it is dark: a head swings to its next place
           with its light out, and is there or not when it comes up. */
        double pan = 0.0, tilt = 0.0;
        step(fx, head, m_scratch, pan, tilt);
        QVector3D dir;
        if (!AimSolver::headDirection(fx, m_scratch, head, rp, dir, &pan, &tilt))
            continue;
        Beam &b = known.beams[out++];
        ++m_workedOut;
        b.fixture = fid;
        b.head = head;
        light(fx, m_scratch, head, b.level, b.r, b.g, b.b);
        const double deg = RigHeads::beamAngle(fx, m_scratch);
        b.tanHalf = float(qTan(qDegreesToRadians((deg > 0.0 ? deg : AreaCover::defaultBeamDegrees()) * 0.5)));
        // Where it lands: worked out again only as it turns, moves, or
        // what stands in its way does.
        const BeamOcclusion::Model &model = sight();
        BeamOcclusion::ownMounts(mp, fid, m_mounts);
        b.origin = frame.position;
        b.dir = dir;
        b.moving = moves(fid, head, dir);
        b.lands = b.level > 0.0f && landing(m_doc, model, b.origin, b.dir, m_mounts, b.at, b.onFloor);
    }
    known.beams.resize(out);
    return known.beams;
}

bool StageBeams::landing(Doc *doc, const BeamOcclusion::Model &model, const QVector3D &origin,
                         const QVector3D &dir, const QVector<BeamOcclusion::Exclude> &exclude,
                         QVector3D &at, bool &onFloor)
{
    onFloor = false;
    const MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (mp == nullptr)
        return false;
    double nearest = double(reach());
    bool lands = false;
    double t = 0.0;
    if (dir.z() < -1e-3f && mp->groundRayHit(origin, dir, 1e-4, double(reach()), t))
    {
        nearest = t;
        lands = onFloor = true;
        /* Once more to the top of the platform there: the line of sight
           model leaves platforms out when the stage says they don't count. */
        const QVector3D p = origin + dir * float(t);
        const float deck = mp->platformHeightAt(p.x(), p.y());
        if (deck > p.z() + 1e-4f && deck < origin.z())
            nearest = double((deck - origin.z()) / dir.z());
    }
    if (!model.isEmpty())
    {
        const BeamOcclusion::Hit hit = model.ray(origin, dir, float(nearest), exclude);
        if (hit.blocked && double(hit.distance) < nearest)
        {
            nearest = double(hit.distance);
            lands = true;
            const QVector3D p = origin + dir * float(nearest);
            // A riser's top is a floor; its side, a wall and a drape are not.
            onFloor = hit.kind == BeamOcclusion::Platforms
                      && std::fabs(mp->platformHeightAt(p.x() + dir.x() * 0.02f, p.y() + dir.y() * 0.02f) - p.z()) < 0.03f;
        }
    }
    at = origin + dir * float(nearest);
    return lands;
}

/** The colour the slot at @p value of colour wheel @p ch lets through; an
 *  open slot, one with no colour given or a spin: white. */
static QColor wheelColour(const QLCChannel *ch, uchar value)
{
    QLCCapability *cap = ch->searchCapability(value);
    if (cap == nullptr)
        return QColor(Qt::white);
    QColor c = cap->resource(0).value<QColor>();
    if (!c.isValid())
        c = QColor(cap->name().trimmed());
    return c.isValid() && c != QColor(Qt::black) ? c : QColor(Qt::white);
}

void StageBeams::light(const Fixture *fx, const QByteArray &values, int head,
                       float &level, float &r, float &g, float &b)
{
    level = 0.0f;
    r = g = b = 1.0f;
    const QLCFixtureMode *mode = fx != nullptr ? fx->fixtureMode() : nullptr;
    if (mode == nullptr)
        return;
    const QVector<QLCFixtureHead> &heads = mode->heads();
    if (head < 0 && heads.size() > 1)
    {
        // One yoke, several heads (a moving bar of pixels): its brightest.
        for (int h = 0; h < heads.size(); ++h)
        {
            float l, hr, hg, hb;
            light(fx, values, h, l, hr, hg, hb);
            if (l > level)
            {
                level = l;
                r = hr; g = hg; b = hb;
            }
        }
        return;
    }
    const int h = qMax(0, head);
    auto at = [&values](quint32 c) {
        return c < quint32(values.size()) ? float(uchar(values.at(int(c)))) / 255.0f : 0.0f;
    };
    /* Its own channels, and those in no head at all: the ones every head of
       the fixture shares (its master dimmer, its shutter, a wheel). */
    auto mine = [&heads, h](quint32 c) {
        bool inAny = false;
        for (int i = 0; i < heads.size(); ++i)
            if (heads.at(i).channels().contains(c))
            {
                if (i == h)
                    return true;
                inAny = true;
            }
        return !inAny;
    };
    const quint32 master = fx->masterIntensityChannel();
    float lit = master != QLCChannel::invalid() ? at(master) : 1.0f;
    float red = 0.0f, green = 0.0f, blue = 0.0f;
    float cyan = 0.0f, magenta = 0.0f, yellow = 0.0f;
    bool emitters = false, filters = false;
    QColor wheel(Qt::white);
    const QVector<QLCChannel *> chans = mode->channels();
    for (int i = 0; i < chans.size(); ++i)
    {
        const quint32 c = quint32(i);
        const QLCChannel *ch = chans.at(i);
        if (ch == nullptr || c == master || ch->controlByte() != QLCChannel::MSB)
            continue;
        if (ch->group() != QLCChannel::Intensity && ch->group() != QLCChannel::Colour
            && ch->group() != QLCChannel::Shutter)
            continue;
        if (!mine(c))
            continue;
        const float v = at(c);
        if (ch->group() == QLCChannel::Shutter)
        {
            if (QLCPalette::channelShutterIntent(ch, qRound(v * 255.0f)) == QLCPalette::ShutterIntentClosed)
                return;     // shut: dark, whatever its dimmer says
            continue;
        }
        switch (ch->colour())
        {
        case QLCChannel::Red:     red += v; emitters = true; break;
        case QLCChannel::Green:   green += v; emitters = true; break;
        case QLCChannel::Blue:    blue += v; emitters = true; break;
        case QLCChannel::White:   red += v; green += v; blue += v; emitters = true; break;
        case QLCChannel::Amber:   red += v; green += v * 0.494f; emitters = true; break;
        case QLCChannel::UV:      blue += v * 0.6f; red += v * 0.25f; emitters = true; break;
        case QLCChannel::Lime:    green += v; red += v * 0.75f; emitters = true; break;
        case QLCChannel::Indigo:  blue += v; red += v * 0.3f; emitters = true; break;
        case QLCChannel::Cyan:    cyan = v; filters = true; break;
        case QLCChannel::Magenta: magenta = v; filters = true; break;
        case QLCChannel::Yellow:  yellow = v; filters = true; break;
        case QLCChannel::NoColour:
            if (ch->group() == QLCChannel::Intensity)
                lit *= v;                   // its own dimmer
            else if (const QColor slot = wheelColour(ch, uchar(qRound(v * 255.0f))); slot != QColor(Qt::white))
                wheel = QColor::fromRgbF(wheel.redF() * slot.redF(), wheel.greenF() * slot.greenF(),
                                         wheel.blueF() * slot.blueF());
            break;
        default: break;
        }
    }
    r = emitters ? red : 1.0f;
    g = emitters ? green : 1.0f;
    b = emitters ? blue : 1.0f;
    if (filters)
    {
        r *= 1.0f - cyan;
        g *= 1.0f - magenta;
        b *= 1.0f - yellow;
    }
    const float peak = qMax(r, qMax(g, b));
    if (peak <= 0.0f)
    {
        r = g = b = 1.0f;
        return;
    }
    level = qBound(0.0f, lit * qMin(1.0f, peak), 1.0f);
    // A wheel's slot is a colour, not a dimmer: how deep it is does not count.
    r *= wheel.redF();
    g *= wheel.greenF();
    b *= wheel.blueF();
    const float full = qMax(1e-4f, qMax(r, qMax(g, b)));
    r /= full;
    g /= full;
    b /= full;
}
