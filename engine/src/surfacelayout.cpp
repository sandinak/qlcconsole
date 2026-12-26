/*
  Q Light Controller Plus
  surfacelayout.cpp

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

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDirIterator>
#include <QFile>
#include <QSet>
#include <QFileInfo>
#include <QScopedPointer>

#include "surfacelayout.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"

/* The layouts are a resource of the engine (surfacelayouts.qrc): a shared
   library registers it by itself, a static build here. */
static void initLayoutResources()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    Q_INIT_RESOURCE(surfacelayouts);
}

namespace
{
const QString kDir = QStringLiteral(":/surfacelayouts");

SurfaceLayout::Kind kindOf(const QString &k, bool *ok)
{
    *ok = true;
    if (k == QLatin1String("button")) return SurfaceLayout::Button;
    if (k == QLatin1String("pad")) return SurfaceLayout::Pad;
    if (k == QLatin1String("fader")) return SurfaceLayout::Fader;
    if (k == QLatin1String("xfader")) return SurfaceLayout::CrossFader;
    if (k == QLatin1String("knob")) return SurfaceLayout::Knob;
    if (k == QLatin1String("encoder")) return SurfaceLayout::Encoder;
    if (k == QLatin1String("led")) return SurfaceLayout::Indicator;
    *ok = false;
    return SurfaceLayout::Button;
}

QRectF rectOf(const QJsonObject &o)
{
    return QRectF(o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble(),
                  o.value(QStringLiteral("w")).toDouble(1.0), o.value(QStringLiteral("h")).toDouble(1.0));
}

/* A layout's "jobs" (ControlMap::seedBoardJobs()): the first two take
   the show's Nth group. */
bool knownJob(const QString &j)
{
    static const QStringList jobs = { QStringLiteral("groupLevel"), QStringLiteral("flashGroup"),
                                      QStringLiteral("subGo"), QStringLiteral("nextSong"),
                                      QStringLiteral("previousSong"), QStringLiteral("blind"),
                                      QStringLiteral("editLiveStore"), QStringLiteral("blackout"),
                                      QStringLiteral("fadeStop"), QStringLiteral("clearSelection") };
    return jobs.contains(j);
}

bool knownRole(const QString &r)
{
    return r == QLatin1String("go") || r == QLatin1String("back") || r == QLatin1String("stop")
           || r == QLatin1String("gm");
}
}

int SurfaceLayout::indexOf(quint32 channel) const
{
    return m_index.value(channel, -1);
}

QString SurfaceLayout::roleOn(quint32 channel) const
{
    const int i = indexOf(channel);
    if (i < 0)
        return QString();
    for (const Role &r : m_roles)
        if (m_controls.at(i).hears(r.channel))
            return r.role;
    return QString();
}

quint32 SurfaceLayout::touchOf(quint32 fader) const
{
    const int i = indexOf(fader);
    if (i < 0)
        return 0xFFFFFFFF;
    return m_controls.at(i).touchAlso.value(fader, m_controls.at(i).touch);
}

quint32 SurfaceLayout::faderOfTouch(quint32 touch) const
{
    if (touch == 0xFFFFFFFF)
        return 0xFFFFFFFF;
    for (const Control &c : m_controls)
    {
        if (c.touch == touch)
            return c.channel;
        for (auto it = c.touchAlso.begin(); it != c.touchAlso.end(); ++it)
            if (it.value() == touch)
                return it.key();
    }
    return 0xFFFFFFFF;
}

int SurfaceLayout::countOf(const QString &kind) const
{
    int n = 0;
    for (const Control &c : m_controls)
    {
        if (kind == QLatin1String("fader"))
            n += c.isFader() ? 1 : 0;
        else if (kind == QLatin1String("encoder"))
            n += c.turns() ? 1 : 0;
        else if (kind == QLatin1String("panel"))
            n += c.shape == Panel ? 1 : 0;
        else if (kind == QLatin1String("key"))
            n += (c.kind == Button || c.kind == Pad) && c.shape != Panel && !c.sensor ? 1 : 0;
    }
    for (const Printed &p : m_printed)
        n += p.kind == kind ? 1 : 0;
    return n;
}

QString SurfaceLayout::faceHeardOn(quint32 channel) const
{
    const int i = indexOf(channel);
    if (i < 0)
        return QStringLiteral("#%1").arg(channel);
    const Control &c = m_controls.at(i);
    return c.channel != channel && !c.alsoFace.isEmpty() ? c.alsoFace : c.face;
}

quint32 SurfaceLayout::roleChannel(const QString &role) const
{
    for (const Role &r : m_roles)
        if (r.role == role)
            return r.channel;
    return 0xFFFFFFFF;
}

QColor SurfaceLayout::lampColour(uchar sent) const
{
    const int v = sent >> 1;    // a MIDI velocity is half the value sent
    if (v < 0 || v >= m_lampColours.size())
        return QColor();
    return m_lampColours.at(v);
}

SurfaceLayout::LampLevels SurfaceLayout::lampLevels(quint32 channel) const
{
    const int i = indexOf(channel);
    return i >= 0 && m_controls.at(i).lamp == Rgb ? m_rgbLevels : m_ledLevels;
}

int SurfaceLayout::keySizeIndex(const Control &c) const
{
    const QString kind = c.kind == Pad ? QStringLiteral("pad") : c.kind == Button ? QStringLiteral("button") : QString();
    for (int i = 0; i < m_keySizes.size(); ++i)
    {
        const KeySize &k = m_keySizes.at(i);
        if (!k.kind.isEmpty() && k.kind != kind)
            continue;
        if (!k.facePrefix.isEmpty() && !c.face.startsWith(k.facePrefix))
            continue;
        if (k.maxW > 0 && c.rect.width() > k.maxW)
            continue;
        return i;
    }
    return -1;
}

SurfaceLayout SurfaceLayout::fromFile(const QString &path, QString *error)
{
    initLayoutResources();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
    {
        if (error != nullptr)
            *error = QStringLiteral("%1: can't be read").arg(path);
        return SurfaceLayout();
    }
    SurfaceLayout l = fromJson(f.readAll(), error);
    /* A shipped layout's roles are its type's (board Q435 A): the profile
       built in beside it, "<name>.layout.json" -> ":/surfacetypes/<name>.qxi". */
    if (l.isValid() && path.startsWith(kDir + QLatin1Char('/')))
    {
        QString name = QFileInfo(path).fileName();
        name.chop(int(qstrlen(".layout.json")));
        const QString qxi = builtInTypePath(name + QStringLiteral(".qxi"));
        if (QFile::exists(qxi))
        {
            QScopedPointer<QLCInputProfile> prof(QLCInputProfile::loader(qxi));
            if (!prof.isNull())
                l.takeTypeRoles(prof.data());
        }
    }
    return l;
}

QString SurfaceLayout::deskRoleKey(const QString &profileRole)
{
    if (profileRole == QLatin1String("GrandMaster"))
        return QStringLiteral("gm");
    if (profileRole == QLatin1String("Go"))
        return QStringLiteral("go");
    if (profileRole == QLatin1String("Back"))
        return QStringLiteral("back");
    if (profileRole == QLatin1String("EmergencyStop"))
        return QStringLiteral("stop");
    return QString();
}

bool SurfaceLayout::isConsoleRole(const QString &profileRole)
{
    static const QStringList kinds = { QStringLiteral("Blackout"), QStringLiteral("Blind"), QStringLiteral("SubGo"),
                                       QStringLiteral("NextSong"), QStringLiteral("PrevSong"), QStringLiteral("FadeStop"),
                                       QStringLiteral("ClearSelection"), QStringLiteral("EditLiveStore"),
                                       QStringLiteral("EffectSize"), QStringLiteral("TimelineCycle"),
                                       QStringLiteral("SpeedTap"), QStringLiteral("SpeedRate"),
                                       QStringLiteral("RecordCue"), QStringLiteral("UpdateCue"),
                                       QStringLiteral("FireHit") };
    return QLCInputChannel::isValidRole(profileRole) && kinds.contains(profileRole.section(QLatin1Char(' '), 0, 0));
}

void SurfaceLayout::typeRolesOf(const QLCInputProfile *profile, bool seed, QList<Role> *roles, QList<Role> *console)
{
    if (profile == nullptr)
        return;
    const QMap<quint32, QLCInputChannel *> chs = profile->channels();
    for (auto it = chs.constBegin(); it != chs.constEnd(); ++it)
    {
        const QString role = it.value()->role();
        if (role.isEmpty())
            continue;
        Role r;
        r.channel = it.key();
        r.seed = seed;
        const QString desk = deskRoleKey(role);
        if (!desk.isEmpty() && roles != nullptr)
        {
            r.role = desk;
            *roles << r;
        }
        else if (isConsoleRole(role) && console != nullptr)
        {
            r.role = role;
            *console << r;
        }
    }
}

void SurfaceLayout::takeTypeRoles(const QLCInputProfile *profile)
{
    QList<Role> roles, console;
    typeRolesOf(profile, m_seedRoles, &roles, &console);
    if (roles.isEmpty() && console.isEmpty())
        return;
    m_roles = roles;
    m_consoleRoles = console;
}

SurfaceLayout SurfaceLayout::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
    {
        if (error != nullptr)
            *error = QStringLiteral("not a layout: %1").arg(pe.errorString());
        return SurfaceLayout();
    }
    const QJsonObject root = doc.object();
    SurfaceLayout l;
    l.m_profile = root.value(QStringLiteral("profile")).toString();
    l.m_name = root.value(QStringLiteral("name")).toString(l.m_profile);
    l.m_short = root.value(QStringLiteral("short")).toString();
    l.m_daw = root.value(QStringLiteral("daw")).toString();
    l.m_setupNote = root.value(QStringLiteral("setupNote")).toString();
    l.m_lampKind = root.value(QStringLiteral("lampKind")).toString();
    // "shift": the modifier's channel; "guards": what it guards by default.
    l.m_shift = quint32(root.value(QStringLiteral("shift")).toInt(-1));
    // "gmTouch": a channel, or a list (the first is the touch; the others count too).
    const QJsonValue gmTouch = root.value(QStringLiteral("gmTouch"));
    if (gmTouch.isArray())
    {
        for (const QJsonValue &v : gmTouch.toArray())
        {
            if (l.m_gmTouch == 0xFFFFFFFF)
                l.m_gmTouch = quint32(v.toInt(-1));
            else
                l.m_gmTouchAlso << quint32(v.toInt(-1));
        }
    }
    else
        l.m_gmTouch = quint32(gmTouch.toInt(-1));
    l.m_touchPickup = root.value(QStringLiteral("touchPickup")).toBool();
    // "shiftLamp": the host lights the Shift key while it is held (the board does not).
    l.m_shiftLamp = root.value(QStringLiteral("shiftLamp")).toBool();
    // "stopChord": the controls that stop only held together (see stopChord()).
    for (const QJsonValue &v : root.value(QStringLiteral("stopChord")).toArray())
        l.m_stopChord << quint32(v.toInt(-1));
    // "guardWords": {"stop": "Pad 1 + Pad 8", "release": "Pad 1 + Pad 4"} (the LPD8's).
    const QJsonObject words = root.value(QStringLiteral("guardWords")).toObject();
    l.m_guardedStop = words.value(QStringLiteral("stop")).toString();
    l.m_guardedRelease = words.value(QStringLiteral("release")).toString();
    for (const QJsonValue &g : root.value(QStringLiteral("guards")).toArray())
    {
        l.m_guardStop = l.m_guardStop || g.toString() == QLatin1String("stop");
        l.m_guardRelease = l.m_guardRelease || g.toString() == QLatin1String("release");
    }
    const QJsonObject display = root.value(QStringLiteral("display")).toObject();
    l.m_displayLines = display.value(QStringLiteral("lines")).toInt();
    l.m_displayChars = display.value(QStringLiteral("chars")).toInt();
    for (const QJsonValue &v : display.value(QStringLiteral("shows")).toArray())
        l.m_displayShows << v.toString();
    l.m_unitMm = root.value(QStringLiteral("unitMm")).toDouble();
    const QJsonArray faderCap = root.value(QStringLiteral("faderCapMm")).toArray();
    if (faderCap.size() == 2)
        l.m_faderCapMm = QSizeF(faderCap.at(0).toDouble(), faderCap.at(1).toDouble());
    // "keys": what the labels are stuck on, and the real size of each kind of key.
    {
        auto surfaceOf = [](const QString &s) {
            return s == QLatin1String("frosted") ? Frosted : s == QLatin1String("solid") ? Solid
                   : s == QLatin1String("keycap") ? Keycap : s == QLatin1String("prelabelled") ? Prelabelled
                   : SurfaceUnknown;
        };
        auto pairOf = [](const QJsonValue &v) {
            const QJsonArray a = v.toArray();
            return a.size() == 2 ? QSizeF(a.at(0).toDouble(), a.at(1).toDouble()) : QSizeF();
        };
        // The layout's own "keys", else the board's in the shared keys.json (by profile name).
        QJsonObject keys = root.value(QStringLiteral("keys")).toObject();
        if (keys.isEmpty())
        {
            static QJsonObject shared;
            static bool read = false;
            if (!read)
            {
                read = true;
                QFile kf(kDir + QStringLiteral("/keys.json"));
                if (kf.open(QIODevice::ReadOnly))
                    shared = QJsonDocument::fromJson(kf.readAll()).object();
            }
            keys = shared.value(l.m_profile).toObject();
        }
        l.m_keySurface = surfaceOf(keys.value(QStringLiteral("surface")).toString());
        for (const QJsonValue &v : keys.value(QStringLiteral("sizes")).toArray())
        {
            const QJsonObject o = v.toObject();
            KeySize k;
            k.kind = o.value(QStringLiteral("kind")).toString();
            k.facePrefix = o.value(QStringLiteral("face")).toString();
            k.maxW = o.value(QStringLiteral("maxW")).toDouble();
            k.mm = pairOf(o.value(QStringLiteral("mm")));      // units-ok: the file's key, millimetres as stored
            k.cover = pairOf(o.value(QStringLiteral("coverMm")));
            k.pitch = pairOf(o.value(QStringLiteral("pitchMm")));
            k.surface = o.contains(QStringLiteral("surface")) ? surfaceOf(o.value(QStringLiteral("surface")).toString())
                                                              : l.m_keySurface;
            l.m_keySizes << k;
        }
        for (const QJsonValue &v : keys.value(QStringLiteral("strips")).toArray())
        {
            const QJsonObject o = v.toObject();
            LabelStrip st;
            st.name = o.value(QStringLiteral("name")).toString();
            for (const QJsonValue &c : o.value(QStringLiteral("keys")).toArray())
                st.channels << quint32(c.toInt());
            st.pitchMm = o.value(QStringLiteral("pitchMm")).toDouble();
            st.bandMm = o.value(QStringLiteral("bandMm")).toDouble();
            st.tapeMm = o.value(QStringLiteral("tapeMm")).toInt();
            st.place = o.value(QStringLiteral("place")).toString();
            for (const QJsonValue &c : o.value(QStringLiteral("upper")).toArray())
                st.upper << quint32(c.toInt());
            if (!st.upper.isEmpty() && st.upper.size() != st.channels.size())
                st.upper.clear();       // key over key, or not at all
            if (st.channels.size() >= 2)
                l.m_labelStrips << st;
        }
    }
    l.m_size = QSizeF(root.value(QStringLiteral("width")).toDouble(), root.value(QStringLiteral("height")).toDouble());

    for (const QJsonValue &v : root.value(QStringLiteral("sections")).toArray())
    {
        const QJsonObject o = v.toObject();
        Section s;
        s.label = o.value(QStringLiteral("label")).toString();
        s.rect = rectOf(o);
        l.m_sections << s;
    }
    for (const QJsonValue &v : root.value(QStringLiteral("printed")).toArray())
    {
        const QJsonObject o = v.toObject();
        Printed pr;
        pr.kind = o.value(QStringLiteral("kind")).toString();
        pr.face = o.value(QStringLiteral("face")).toString();
        pr.rect = rectOf(o);
        pr.colour = QColor(o.value(QStringLiteral("colour")).toString());
        pr.round = o.value(QStringLiteral("shape")).toString() == QLatin1String("round");
        const QJsonArray band = o.value(QStringLiteral("band")).toArray();
        if (band.size() == 4)
            pr.band = QRectF(band.at(0).toDouble(), band.at(1).toDouble(), band.at(2).toDouble(), band.at(3).toDouble());
        pr.local = o.value(QStringLiteral("local")).toBool();
        pr.segments = qBound(2, o.value(QStringLiteral("segments")).toInt(12), 24);
        l.m_printed << pr;
    }
    const QJsonObject pub = root.value(QStringLiteral("published")).toObject();
    l.m_published.source = pub.value(QStringLiteral("source")).toString();
    l.m_published.widthMm = pub.value(QStringLiteral("widthMm")).toDouble();
    l.m_published.heightMm = pub.value(QStringLiteral("heightMm")).toDouble();
    const QJsonArray drawnMm = pub.value(QStringLiteral("drawnMm")).toArray();
    if (drawnMm.size() == 2)
        l.m_published.drawnMm = QSizeF(drawnMm.at(0).toDouble(), drawnMm.at(1).toDouble());
    const QJsonObject pubCounts = pub.value(QStringLiteral("counts")).toObject();
    for (auto it = pubCounts.begin(); it != pubCounts.end(); ++it)
        l.m_published.counts.insert(it.key(), it.value().toInt());
    for (const QJsonValue &v : root.value(QStringLiteral("controls")).toArray())
    {
        const QJsonObject o = v.toObject();
        Control c;
        c.channel = quint32(o.value(QStringLiteral("ch")).toInt(-1));
        for (const QJsonValue &a : o.value(QStringLiteral("also")).toArray())
            c.also << quint32(a.toInt());
        c.rect = rectOf(o);
        bool ok = false;
        c.kind = kindOf(o.value(QStringLiteral("kind")).toString(), &ok);
        if (!ok)
        {
            if (error != nullptr)
                *error = QStringLiteral("channel %1: unknown kind '%2'")
                             .arg(c.channel).arg(o.value(QStringLiteral("kind")).toString());
            return SurfaceLayout();
        }
        c.face = o.value(QStringLiteral("face")).toString();
        c.job = o.value(QStringLiteral("job")).toString();
        const QString lamp = o.value(QStringLiteral("lamp")).toString();
        c.lamp = lamp == QLatin1String("rgb") ? Rgb : lamp == QLatin1String("led") ? Led : NoLamp;
        const QString shape = o.value(QStringLiteral("shape")).toString();
        c.shape = shape == QLatin1String("round") ? Round : shape == QLatin1String("panel") ? Panel : Rectangle;
        c.touch = quint32(o.value(QStringLiteral("touch")).toInt(-1));
        const QJsonObject touchAlso = o.value(QStringLiteral("touchAlso")).toObject();
        for (auto it = touchAlso.begin(); it != touchAlso.end(); ++it)
            c.touchAlso.insert(it.key().toUInt(), quint32(it.value().toInt(-1)));
        const QJsonArray band = o.value(QStringLiteral("band")).toArray();
        if (band.size() == 4)
            c.band = QRectF(band.at(0).toDouble(), band.at(1).toDouble(), band.at(2).toDouble(), band.at(3).toDouble());
        c.cap = o.value(QStringLiteral("cap")).toString();
        c.legend = o.value(QStringLiteral("legend")).toString();
        c.sub = o.value(QStringLiteral("sub")).toString();
        c.alsoFace = o.value(QStringLiteral("alsoFace")).toString();
        c.sensor = o.value(QStringLiteral("sensor")).toBool();
        l.m_controls << c;
    }
    for (int i = 0; i < l.m_controls.size(); ++i)
    {
        // The first place wins here; selfTest() says a channel placed twice.
        if (!l.m_index.contains(l.m_controls.at(i).channel))
            l.m_index.insert(l.m_controls.at(i).channel, i);
        for (quint32 a : l.m_controls.at(i).also)
            if (!l.m_index.contains(a))
                l.m_index.insert(a, i);
    }
    for (const QJsonValue &v : root.value(QStringLiteral("roles")).toArray())
    {
        const QJsonObject o = v.toObject();
        Role r;
        r.role = o.value(QStringLiteral("role")).toString();
        r.channel = quint32(o.value(QStringLiteral("ch")).toInt(-1));
        r.seed = o.value(QStringLiteral("seed")).toBool();
        l.m_roles << r;
    }
    // "jobs": [{"ch": 513, "job": "groupLevel", "n": 1}] (the iCON P1-M's faders).
    for (const QJsonValue &v : root.value(QStringLiteral("jobs")).toArray())
    {
        const QJsonObject o = v.toObject();
        JobSeed j;
        j.channel = quint32(o.value(QStringLiteral("ch")).toInt(-1));
        j.job = o.value(QStringLiteral("job")).toString();
        j.n = quint32(qMax(0, o.value(QStringLiteral("n")).toInt()));
        l.m_jobSeeds << j;
    }
    l.m_seedRoles = root.value(QStringLiteral("seedRoles")).toBool(true);
    // A layout that still names roles (not a shipped one): the "seed" each says.
    l.m_encoderPreset = root.value(QStringLiteral("encoderBank")).toString();
    const QJsonObject strips = root.value(QStringLiteral("strips")).toObject();
    auto chans = [&strips](const char *key) {
        QList<quint32> out;
        for (const QJsonValue &v : strips.value(QLatin1String(key)).toArray())
            out << quint32(v.toInt(-1));
        return out;
    };
    l.m_strips.faders = chans("faders");
    l.m_strips.sel = chans("sel");
    l.m_strips.mute = chans("mute");
    l.m_strips.solo = chans("solo");
    l.m_strips.rec = chans("rec");
    l.m_strips.vpots = chans("vpots");
    l.m_strips.vpush = chans("vpush");
    // "display": "mcu", or {"kind": "mcu", "colour": "xtouch"} (a board that says what it can show).
    const QJsonValue stripDisplay = strips.value(QStringLiteral("display"));
    if (stripDisplay.isObject())
    {
        l.m_strips.mcuDisplay = stripDisplay.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("mcu");
        l.m_strips.displayColour = stripDisplay.toObject().value(QStringLiteral("colour")).toString();
    }
    else
        l.m_strips.mcuDisplay = stripDisplay.toString() == QLatin1String("mcu");
    // units-ok: the file's key for a board's level meters
    l.m_strips.mcuMeters = strips.value(QStringLiteral("meters")).toString() == QLatin1String("mcu");
    const QJsonObject transport = root.value(QStringLiteral("transport")).toObject();
    for (auto it = transport.begin(); it != transport.end(); ++it)
        l.m_transport.insert(it.key(), quint32(it.value().toInt(-1)));
    const QJsonObject modeKeys = root.value(QStringLiteral("modeKeys")).toObject();
    for (auto it = modeKeys.begin(); it != modeKeys.end(); ++it)
    {
        bool ok = false;
        const quint32 ch = it.key().toUInt(&ok);
        if (ok)
            l.m_modeKeys.insert(ch, it.value().toString());
    }
    l.m_mcuTimecode = root.value(QStringLiteral("timecodeDisplay")).toString() == QLatin1String("mcu");
    auto channelsOf = [](const QJsonValue &v) {
        QList<quint32> out;
        for (const QJsonValue &c : v.toArray())
            out << quint32(c.toInt(-1));
        return out;
    };
    for (const QJsonValue &v : root.value(QStringLiteral("folds")).toArray())
    {
        const QJsonObject o = v.toObject();
        Fold f;
        f.channel = quint32(o.value(QStringLiteral("ch")).toInt(-1));
        f.others = channelsOf(o.value(QStringLiteral("others")));
        f.lampFirst = o.value(QStringLiteral("lamp")).toString() == QLatin1String("first");
        l.m_folds << f;
    }
    const QJsonObject cueDisplay = root.value(QStringLiteral("cueDisplay")).toObject();
    l.m_showsCues = cueDisplay.value(QStringLiteral("kind")).toString() == QLatin1String("mcu");
    l.m_cueScreenColour = cueDisplay.value(QStringLiteral("colour")).toString() == QLatin1String("xtouch");
    l.m_cueScreenRedraw = channelsOf(cueDisplay.value(QStringLiteral("redrawKeys")));
    const QJsonObject wrongMode = root.value(QStringLiteral("wrongMode")).toObject();
    l.m_wrongModeChannels = channelsOf(wrongMode.value(QStringLiteral("channels")));
    l.m_wrongModeWords = wrongMode.value(QStringLiteral("say")).toString();
    for (const QJsonValue &v : root.value(QStringLiteral("pages")).toArray())
    {
        const QJsonObject o = v.toObject();
        Page p;
        p.name = o.value(QStringLiteral("name")).toString();
        const QJsonObject labels = o.value(QStringLiteral("labels")).toObject();
        for (auto it = labels.begin(); it != labels.end(); ++it)
            p.labels.insert(it.key().toUInt(), it.value().toString());
        l.m_pages << p;
    }
    for (const QJsonValue &v : root.value(QStringLiteral("lampColours")).toArray())
        l.m_lampColours << QColor(v.toString());
    // "lampLevels": what each kind of lamp is sent for dark / live / engaged (lampLevels()).
    const QJsonObject levels = root.value(QStringLiteral("lampLevels")).toObject();
    auto readLevels = [&levels](const QString &kind, LampLevels *out) {
        if (!levels.contains(kind))
            return;
        const QJsonObject o = levels.value(kind).toObject();
        out->given = true;
        out->live = o.value(QStringLiteral("live")).toInt(out->live);
        out->engaged = o.value(QStringLiteral("engaged")).toInt(out->engaged);
        out->on = o.value(QStringLiteral("on")).toInt(qMax(out->live, out->engaged));
        out->liveChannel = o.value(QStringLiteral("liveChannel")).toInt(-1);
        out->engagedChannel = o.value(QStringLiteral("engagedChannel")).toInt(-1);
        out->dimColour = o.value(QStringLiteral("dimColour")).toBool();
        out->dims = o.value(QStringLiteral("dims")).toBool(true);
        out->engagedBlinks = o.value(QStringLiteral("engagedBlinks")).toBool();
    };
    readLevels(QStringLiteral("led"), &l.m_ledLevels);
    readLevels(QStringLiteral("rgb"), &l.m_rgbLevels);

    if (!l.isValid() && error != nullptr)
        *error = QStringLiteral("a layout names its profile and has controls");
    return l;
}

QStringList SurfaceLayout::builtInFiles()
{
    initLayoutResources();
    QStringList out;
    QDirIterator it(kDir, QStringList() << QStringLiteral("*.layout.json"), QDir::Files);
    while (it.hasNext())
        out << it.next();
    out.sort();
    return out;
}

QString SurfaceLayout::builtInTypePath(const QString &fileName)
{
    initLayoutResources();
    return QStringLiteral(":/surfacetypes/") + fileName;
}

QStringList SurfaceLayout::builtInTypes()
{
    QStringList out;
    QDirIterator it(builtInTypePath(QString()), QStringList() << QStringLiteral("*.qxi"), QDir::Files);
    while (it.hasNext())
        out << it.next();
    out.sort();
    return out;
}

QString SurfaceLayout::boardName(const QString &profileName)
{
    const SurfaceLayout l = forProfile(profileName);
    // "APC40 mkII" is the Akai APC40 mkII: the profile's fuller name.
    return l.isValid() && !profileName.contains(l.name(), Qt::CaseInsensitive) ? l.name() : profileName;
}

SurfaceLayout SurfaceLayout::forProfile(const QString &profileName)
{
    if (profileName.isEmpty())
        return SurfaceLayout();
    // A handful of small files, read once.
    static QHash<QString, SurfaceLayout> cache;
    static bool loaded = false;
    if (!loaded)
    {
        loaded = true;
        for (const QString &file : builtInFiles())
        {
            const SurfaceLayout l = fromFile(file);
            if (l.isValid())
                cache.insert(l.profileName(), l);
        }
    }
    return cache.value(profileName);
}

QStringList SurfaceLayout::selfTest(const QLCInputProfile *profile) const
{
    QStringList out;
    if (profile == nullptr)
        return QStringList() << QStringLiteral("no profile");
    if (profile->name() != m_profile)
        out << QStringLiteral("the layout is of '%1', the profile is '%2'").arg(m_profile, profile->name());

    const QMap<quint32, QLCInputChannel *> chs = profile->channels();
    QHash<quint32, int> placed;
    for (const Control &c : m_controls)
    {
        placed[c.channel]++;
        for (quint32 a : c.also)
            placed[a]++;
    }
    for (auto it = chs.begin(); it != chs.end(); ++it)
    {
        const int n = placed.value(it.key());
        if (n == 0)
            out << QStringLiteral("channel %1 (%2) is not placed").arg(it.key()).arg(it.value()->name());
        else if (n > 1)
            out << QStringLiteral("channel %1 (%2) is placed %3 times").arg(it.key()).arg(it.value()->name()).arg(n);
    }
    for (auto it = placed.begin(); it != placed.end(); ++it)
        if (!chs.contains(it.key()))
            out << QStringLiteral("channel %1 is not in the profile").arg(it.key());

    const QRectF board(QPointF(0, 0), m_size);
    for (int i = 0; i < m_controls.size(); ++i)
    {
        const Control &a = m_controls.at(i);
        if (a.rect.width() <= 0 || a.rect.height() <= 0)
            out << QStringLiteral("channel %1 has no size").arg(a.channel);
        if (!board.contains(a.rect))
            out << QStringLiteral("channel %1 is off the board").arg(a.channel);
        if (!a.band.isNull())
        {
            if (!board.contains(a.band))
                out << QStringLiteral("channel %1's name band is off the board").arg(a.channel);
            for (const Control &o : m_controls)
                if (&o != &a && a.band.intersected(o.rect).width() > 1e-6 && a.band.intersected(o.rect).height() > 1e-6)
                    out << QStringLiteral("channel %1's name band overlaps channel %2").arg(a.channel).arg(o.channel);
            for (int j = i + 1; j < m_controls.size(); ++j)
            {
                const QRectF both = a.band.intersected(m_controls.at(j).band);
                if (both.width() > 1e-6 && both.height() > 1e-6)
                    out << QStringLiteral("the name bands of channels %1 and %2 overlap").arg(a.channel).arg(m_controls.at(j).channel);
            }
            for (const Printed &pr : m_printed)
                if (a.band.intersected(pr.rect).width() > 1e-6 && a.band.intersected(pr.rect).height() > 1e-6)
                    out << QStringLiteral("channel %1's name band overlaps '%2'").arg(a.channel).arg(pr.face);
        }
        for (int j = i + 1; j < m_controls.size(); ++j)
        {
            const QRectF both = a.rect.intersected(m_controls.at(j).rect);
            // Edges may touch; any area shared is an overlap.
            if (both.width() > 1e-6 && both.height() > 1e-6)
                out << QStringLiteral("channels %1 and %2 overlap").arg(a.channel).arg(m_controls.at(j).channel);
        }
    }
    for (int i = 0; i < m_printed.size(); ++i)
    {
        const Printed &a = m_printed.at(i);
        if (!board.contains(a.rect))
            out << QStringLiteral("printed '%1' is off the board").arg(a.face);
        for (const Control &c : m_controls)
            if (a.rect.intersected(c.rect).width() > 1e-6 && a.rect.intersected(c.rect).height() > 1e-6)
                out << QStringLiteral("printed '%1' overlaps channel %2").arg(a.face).arg(c.channel);
        for (int j = i + 1; j < m_printed.size(); ++j)
        {
            const QRectF both = a.rect.intersected(m_printed.at(j).rect);
            if (both.width() > 1e-6 && both.height() > 1e-6)
                out << QStringLiteral("printed '%1' and '%2' overlap").arg(a.face, m_printed.at(j).face);
        }
    }
    if (m_published.hasCounts())
        for (auto it = m_published.counts.begin(); it != m_published.counts.end(); ++it)
            if (countOf(it.key()) != it.value())
                out << QStringLiteral("drawn %1 %2, the maker publishes %3").arg(countOf(it.key())).arg(it.key()).arg(it.value());
    if (m_published.isValid())
    {
        const double drawn = m_size.width() / m_size.height();
        const QSizeF mm = m_published.sizeMm();
        const double real = mm.width() / mm.height();
        if (qAbs(drawn / real - 1.0) > 0.02)
            out << QStringLiteral("drawn %1 : 1, the board is %2 : 1").arg(drawn, 0, 'f', 3).arg(real, 0, 'f', 3);
    }
    if (m_shift != 0xFFFFFFFF && indexOf(m_shift) < 0)
        out << QStringLiteral("shift is on channel %1, which no control has").arg(m_shift);
    if (m_gmTouch != 0xFFFFFFFF && indexOf(m_gmTouch) < 0)
        out << QStringLiteral("gmTouch is on channel %1, which no control has").arg(m_gmTouch);
    for (quint32 t : m_gmTouchAlso)
        if (indexOf(t) < 0)
            out << QStringLiteral("gmTouch is on channel %1, which no control has").arg(t);
    if (m_touchPickup && m_gmTouch == 0xFFFFFFFF)
        out << QStringLiteral("touchPickup needs a gmTouch");
    if (m_shiftLamp && m_shift == 0xFFFFFFFF)
        out << QStringLiteral("shiftLamp needs a shift");
    if (!m_stopChord.isEmpty() && m_stopChord.size() != 2)
        out << QStringLiteral("stopChord is two controls, not %1").arg(m_stopChord.size());
    for (const quint32 ch : m_stopChord)
        if (indexOf(ch) < 0)
            out << QStringLiteral("stopChord is on channel %1, which no control has").arg(ch);
    QSet<quint32> folded;
    for (const Fold &f : m_folds)
    {
        if (indexOf(f.channel) < 0)
            out << QStringLiteral("folds: channel %1, which no control has").arg(f.channel);
        for (quint32 other : f.others)
        {
            if (indexOf(other) >= 0)
                out << QStringLiteral("folds: channel %1 has a control of its own").arg(other);
            if (folded.contains(other))
                out << QStringLiteral("folds: channel %1 is folded twice").arg(other);
            folded.insert(other);
        }
    }
    if (m_showsCues && !m_mcuTimecode)
        out << QStringLiteral("cueDisplay needs the Mackie timecodeDisplay");
    for (quint32 ch : m_cueScreenRedraw)
        if (indexOf(ch) < 0)
            out << QStringLiteral("cueDisplay redraws on channel %1, which no control has").arg(ch);
    for (quint32 ch : m_wrongModeChannels)
        if (indexOf(ch) >= 0)
            out << QStringLiteral("wrongMode: channel %1 is a control's").arg(ch);
    for (const Control &c : m_controls)
    {
        if (c.touch == 0xFFFFFFFF)
            continue;
        if (!c.isFader())
            out << QStringLiteral("channel %1 has a touch sensor but is not a fader").arg(c.channel);
        if (indexOf(c.touch) < 0)
            out << QStringLiteral("channel %1's touch is on channel %2, which no control has").arg(c.channel).arg(c.touch);
    }
    for (const QList<quint32> *keys : { &m_strips.faders, &m_strips.sel, &m_strips.mute, &m_strips.solo, &m_strips.rec,
                                        &m_strips.vpots, &m_strips.vpush })
    {
        if (!keys->isEmpty() && keys->size() != m_strips.faders.size())
            out << QStringLiteral("strips: %1 keys for %2 faders").arg(keys->size()).arg(m_strips.faders.size());
        for (quint32 ch : *keys)
            if (indexOf(ch) < 0)
                out << QStringLiteral("strips: channel %1, which no control has").arg(ch);
    }
    for (auto it = m_transport.begin(); it != m_transport.end(); ++it)
        if (indexOf(it.value()) < 0)
            out << QStringLiteral("transport '%1' is on channel %2, which no control has").arg(it.key()).arg(it.value());
    for (auto it = m_modeKeys.begin(); it != m_modeKeys.end(); ++it)
    {
        if (indexOf(it.key()) < 0)
            out << QStringLiteral("modeKeys: channel %1, which no control has").arg(it.key());
        if (it.value() != QLatin1String("cues") && it.value() != QLatin1String("timeline")
            && it.value() != QLatin1String("showtree") && it.value() != QLatin1String("build")
            && it.value() != QLatin1String("speed"))
            out << QStringLiteral("modeKeys: unknown mode '%1' on channel %2").arg(it.value()).arg(it.key());
    }
    for (const JobSeed &j : m_jobSeeds)
    {
        const bool takesGroup = j.job == QLatin1String("groupLevel") || j.job == QLatin1String("flashGroup");
        if (!knownJob(j.job) || (takesGroup && j.n == 0))
            out << QStringLiteral("unknown job '%1' (n %2) on channel %3").arg(j.job).arg(j.n).arg(j.channel);
        const int i = indexOf(j.channel);
        if (i < 0)
            out << QStringLiteral("job '%1' is on channel %2, which no control has").arg(j.job).arg(j.channel);
        else if (m_controls.at(i).isFader() != (j.job == QLatin1String("groupLevel")))
            out << QStringLiteral("job '%1' is on channel %2, a %3").arg(j.job).arg(j.channel)
                       .arg(m_controls.at(i).isFader() ? QStringLiteral("fader") : QStringLiteral("key"));
        bool jobOnRole = false;      // the role's own channel; a fader that also speaks as the master is fine
        for (const Role &r : m_roles)
            jobOnRole = jobOnRole || r.channel == j.channel;
        if (jobOnRole)
            out << QStringLiteral("job '%1' is on channel %2, which has a role").arg(j.job).arg(j.channel);
    }
    /* The type's console keys (board Q431): a key (a fader for the
       Effect size and speed), never a role's, the Shift or a stop chord's
       ("Blackout and GO on one key"). */
    for (const Role &r : m_consoleRoles)
    {
        const int i = indexOf(r.channel);
        if (i < 0)
        {
            out << QStringLiteral("console job '%1' is on channel %2, which no control has").arg(r.role).arg(r.channel);
            continue;
        }
        const bool fader = r.role.startsWith(QLatin1String("SpeedRate")) || r.role == QLatin1String("EffectSize");
        if (m_controls.at(i).isFader() != fader)
            out << QStringLiteral("console job '%1' is on channel %2, a %3").arg(r.role).arg(r.channel)
                       .arg(m_controls.at(i).isFader() ? QStringLiteral("fader") : QStringLiteral("key"));
        for (const Role &d : m_roles)
            if (d.channel == r.channel)
                out << QStringLiteral("console job '%1' and role '%2' on one control (channel %3)").arg(r.role, d.role).arg(r.channel);
        // The board's own overlay (the PMJ's, "seedRoles": false) keeps its keys: its O is Blackout and half the stop.
        if (!m_seedRoles)
            continue;
        if (r.channel == m_shift)
            out << QStringLiteral("console job '%1' is on the Shift key").arg(r.role);
        if (m_stopChord.contains(r.channel))
            out << QStringLiteral("console job '%1' is on a key of the stop chord").arg(r.role);
    }
    QSet<QString> roles;
    for (const Role &r : m_roles)
    {
        if (!knownRole(r.role))
            out << QStringLiteral("unknown role '%1'").arg(r.role);
        if (roles.contains(r.role))
            out << QStringLiteral("role '%1' is given twice").arg(r.role);
        roles.insert(r.role);
        if (indexOf(r.channel) < 0)
            out << QStringLiteral("role '%1' is on channel %2, which no control has").arg(r.role).arg(r.channel);
        else if (QLCInputChannel *ich = chs.value(r.channel))
        {
            // The Grand Master takes a fader, the others a button (DeskRecord's learn rule).
            const bool fader = ich->type() == QLCInputChannel::Slider;
            if ((r.role == QLatin1String("gm")) != fader)
                out << QStringLiteral("role '%1' is on %2, a %3").arg(r.role, ich->name(),
                                                                       fader ? QStringLiteral("fader")
                                                                             : QStringLiteral("button"));
        }
    }
    for (const Page &p : m_pages)
        for (auto it = p.labels.begin(); it != p.labels.end(); ++it)
            if (indexOf(it.key()) < 0)
                out << QStringLiteral("page '%1' labels channel %2, which no control has").arg(p.name).arg(it.key());
    return out;
}
