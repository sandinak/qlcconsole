/*
  Q Light Controller Plus - qlcconsole
  surfaceautopatch.cpp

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

#include <QDateTime>
#include <QPointer>
#include <QScopeGuard>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <climits>

#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "surfacelayout.h"
#include "surfacepages.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "surfacesetup.h"
#include "controllerjobs.h"
#include "deskrecord.h"
#include "fixturegroup.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "qlcinputprofile.h"
#include "qlcioplugin.h"
#include "outputpatch.h"
#include "patchundo.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "inputpatch.h"
#include "universe.h"
#include "doc.h"

namespace
{
QString keyOf(const QString &device)
{
    return QString(device.trimmed()).replace(QLatin1Char('/'), QLatin1Char('_'))
                                    .replace(QLatin1Char('\\'), QLatin1Char('_'));
}
const QString kLastUniverse = QStringLiteral("surfaces/lastUniverse/");
const QString kDeclined = QStringLiteral("surfaces/declined/");
const QString kSeen = QStringLiteral("surfaces/seen/");
/* The venues (by name) each device was live at on this computer; kNoVenue
   for none applied. A device seen at one venue only is that venue's own. */
const QString kSeenAt = QStringLiteral("surfaces/seenAt/");
const QString kNoVenue = QStringLiteral("<no venue>");
const QString kKeepPatch = QStringLiteral("surfaces/keepPatch/");
/* "Not Used on This Computer" (a person's word on a missing board), and
   when each device was last live here (UTC, ISO): a board not here for
   kQuietAfterDays is not missing any more. */
const QString kNotHere = QStringLiteral("surfaces/notHere/");
const QString kLastLive = QStringLiteral("surfaces/lastLive/");
/* A port a network MIDI session has (macOS "Network Session 1", a custom
   "Network RTP Session 1", rtpMIDI's): never a board's own feedback. */
bool isNetworkSession(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("\\b(session|rtp)\\b|rtpmidi"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re.match(name).hasMatch();
}
}

SurfaceAutoPatch::SurfaceAutoPatch(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::pluginConfigurationChanged, this,
            [this](const QString &name, bool) { slotPluginChanged(name); });
    // Patched by hand: the device may be set up by itself again later.
    connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 universe) {
        InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
        if (ip != nullptr && ip->plugin() != nullptr && !m_patched.contains(universe))
            setDeclined(ip->inputName(), false);
        /* A board, a game pad or any other device patched here and live, by
           anyone, is one this computer has seen, at the venue applied: a show
           opened here without it is then missing it (expectedHere()). While a
           show loads its venue may not be applied yet: Doc::loaded does it. */
        if (m_doc->loadStatus() != Doc::Loading)
            markLiveHere(universe);
        // Patched by anyone but the pad set-up: no longer its stand-in.
        if (!m_settingUpPad)
            m_padStandIns.remove(universe);
    });
    /* Once a show is in, and whenever another venue is applied, every device
       live now is seen here at that venue (a touring rack's own boards are
       then seen at each venue; a venue's own board only at its venue). */
    connect(m_doc, &Doc::loaded, this, [this]() { markLiveHere(); });
    /* When each board was last live here, kept while it stays plugged in
       (the app open for weeks) and the moment it goes: a board unplugged
       today is never taken for one gone a month. */
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this,
            [](quint32, const QString &, const QString &device) {
        if (seenHere(device))
            QSettings().setValue(kLastLive + keyOf(device), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    });
    QTimer *liveStamp = new QTimer(this);
    liveStamp->setInterval(60 * 60 * 1000);
    connect(liveStamp, &QTimer::timeout, this, [this]() { markLiveHere(); });
    liveStamp->start();
    if (ProgrammerController *pc = m_doc->programmer())
        if (VenueCorrections *vc = pc->venueCorrections())
        {
            connect(vc, &VenueCorrections::activeVenueChanged, this, [this]() { markLiveHere(); });
            connect(vc, &VenueCorrections::venueRenamed, this, &SurfaceAutoPatch::renameSeenVenue);
        }
    // The show given a controller slot of its own: a pad set up by itself
    // meanwhile is let go, and the slot takes it.
    connect(iom, &InputOutputMap::inputSlotChanged, this, &SurfaceAutoPatch::slotInputSlotChanged);
    // A group made later fills the strips a board holds empty for it.
    connect(m_doc, &Doc::fixtureGroupAdded, this, [this](quint32) {
        if (m_doc->loadStatus() != Doc::Loading)
            fillEmptyStrips();
    });
    connect(m_doc, &Doc::loaded, this, [this]() {
        moveOtherPortsOff();
        snapshot();
        if (m_enabled)
            QTimer::singleShot(m_delayMs, this, &SurfaceAutoPatch::scanNow);
    });
    snapshot();
}

void SurfaceAutoPatch::snapshot()
{
    m_present.clear();
    if (m_doc->ioPluginCache() == nullptr)
        return;
    for (QLCIOPlugin *p : m_doc->ioPluginCache()->plugins())
        if (p != nullptr && p->linesAreHardware() && (p->capabilities() & QLCIOPlugin::Input))
        {
            const QStringList lines = p->inputs();
            m_present.insert(p->name(), QSet<QString>(lines.begin(), lines.end()));
        }
}

void SurfaceAutoPatch::setEnabled(bool on, bool scan)
{
    m_enabled = on;
    snapshot();
    if (on && scan)
        scanNow();
}

bool SurfaceAutoPatch::seenHere(const QString &device)
{
    QSettings s;
    return s.value(kSeen + keyOf(device), false).toBool() || s.contains(kLastUniverse + keyOf(device));
}

QStringList SurfaceAutoPatch::layoutsFor(const QString &device) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString best = iom->profileForDevice(device);
    QStringList out;
    if (!best.isEmpty())
        out << best;
    for (const QString &pn : iom->profileNames())
        if (QLCInputProfile *p = iom->profile(pn))
            if (!out.contains(p->name()) && p->deviceMatchScore(device) > 0
                && SurfaceLayout::forProfile(p->name()).isValid())
                out << p->name();
    return out;
}

void SurfaceAutoPatch::markSeenHere(const QString &device, const QString &venue)
{
    if (device.trimmed().isEmpty())
        return;
    QSettings s;
    if (!s.value(kSeen + keyOf(device), false).toBool())
        s.setValue(kSeen + keyOf(device), true);
    // Live here: used here again, whatever was said of it when it was away.
    if (s.contains(kNotHere + keyOf(device)))
        s.remove(kNotHere + keyOf(device));
    s.setValue(kLastLive + keyOf(device), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    QStringList at = s.value(kSeenAt + keyOf(device)).toStringList();
    const QString v = venue.isEmpty() ? kNoVenue : venue;
    if (!at.contains(v))
    {
        at << v;
        s.setValue(kSeenAt + keyOf(device), at);
    }
}

bool SurfaceAutoPatch::travelsHere(const QString &device)
{
    if (!seenHere(device))
        return false;
    const QStringList at = QSettings().value(kSeenAt + keyOf(device)).toStringList();
    /* Seen before venues were kept (an older build), with no venue applied,
       or at two venues or more: it goes where this computer goes. */
    return at.isEmpty() || at.contains(kNoVenue) || at.count() > 1;
}

bool SurfaceAutoPatch::notUsedHere(const QString &device)
{
    return !device.trimmed().isEmpty() && QSettings().value(kNotHere + keyOf(device), false).toBool();
}

void SurfaceAutoPatch::setNotUsedHere(const QString &device, bool notUsed)
{
    if (device.trimmed().isEmpty())
        return;
    QSettings s;
    if (notUsed)
        s.setValue(kNotHere + keyOf(device), true);
    else
    {
        s.remove(kNotHere + keyOf(device));
        /* Used here again by hand: counted from now, or a board long away
           would stay quiet by its age alone. */
        if (seenHere(device))
            s.setValue(kLastLive + keyOf(device), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    }
}

QString SurfaceAutoPatch::awayDevice(const Doc *doc, quint32 universe)
{
    InputOutputMap *iom = doc != nullptr ? doc->inputOutputMap() : nullptr;
    Universe *uni = iom != nullptr ? iom->universe(universe) : nullptr;
    if (uni == nullptr)
        return QString();
    if (const InputPatch *ip = uni->inputPatch())
        if (ip->plugin() != nullptr)
            return QString();
    for (const Universe::OfflinePatch &op : uni->offlinePatches())
        if (op.tag == Universe::InputPatchTag && !op.uid.isEmpty())
            return op.uid;
    return QString();
}

QString SurfaceAutoPatch::setNotUsed(quint32 universe, bool notUsed)
{
    const QString device = awayDevice(m_doc, universe);
    if (device.isEmpty())
        return QString();
    setNotUsedHere(device, notUsed);
    // The name a desk role keeps (Windows' "2- " unit off), when it differs.
    const QString model = ControllerJobs::midiModelName(device);
    if (model != device)
        setNotUsedHere(model, notUsed);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        if (ss->boardLog() != nullptr)
            ss->boardLog()->note(universe, notUsed ? tr("%1: not used on this computer (said on its warning)").arg(device)
                                                   : tr("%1: used on this computer again").arg(device));
    if (DeskRecord *desk = m_doc->deskRecord())
        desk->awayChanged();
    emit devicesChanged();
    return device;
}

int SurfaceAutoPatch::daysSinceLiveHere(const QString &device)
{
    const QDateTime at = QDateTime::fromString(QSettings().value(kLastLive + keyOf(device)).toString(), Qt::ISODate);
    if (!at.isValid())
        return -1;
    return int(qMax<qint64>(0, at.daysTo(QDateTime::currentDateTimeUtc())));
}

QString SurfaceAutoPatch::notExpectedReason(const QString &device, const QString &venue)
{
    if (!seenHere(device) || expectedHere(device, venue))
        return QString();
    if (notUsedHere(device))
        return tr("Not used on this computer");
    const int days = daysSinceLiveHere(device);
    if (days >= kQuietAfterDays)
        return tr("Not plugged in here for %1 days").arg(days);
    return tr("Another venue's board");
}

bool SurfaceAutoPatch::expectedHere(const QString &device, const QString &venue)
{
    if (!seenHere(device))
        return false;               // another desk's
    if (notUsedHere(device))
        return false;               // a person said so, on this computer
    /* Plugged in once, long ago: not this computer's board. A device seen
       before the time was kept has none, and counts from the first load
       that has it (markLiveHere()). */
    const int days = daysSinceLiveHere(device);
    if (days >= kQuietAfterDays)
        return false;
    if (travelsHere(device))
        return true;                // this computer's, at every venue
    // Only ever here at one venue: that venue's own board.
    const QStringList at = QSettings().value(kSeenAt + keyOf(device)).toStringList();
    return !venue.isEmpty() && at.contains(venue);
}

QString SurfaceAutoPatch::venueOf(const Doc *doc)
{
    ProgrammerController *pc = doc != nullptr ? doc->programmer() : nullptr;
    VenueCorrections *vc = pc != nullptr ? pc->venueCorrections() : nullptr;
    return vc != nullptr ? vc->activeVenue() : QString();
}

bool SurfaceAutoPatch::expectedHere(const Doc *doc, const QString &device)
{
    return expectedHere(device, venueOf(doc));
}

bool SurfaceAutoPatch::belongsElsewhere(const Doc *doc, quint32 universe)
{
    InputOutputMap *iom = doc != nullptr ? doc->inputOutputMap() : nullptr;
    Universe *uni = iom != nullptr ? iom->universe(universe) : nullptr;
    if (uni == nullptr)
        return false;
    if (const InputPatch *ip = uni->inputPatch())
        if (ip->plugin() != nullptr)
            return false;       // live here
    for (const Universe::OfflinePatch &op : uni->offlinePatches())
        if (op.tag == Universe::InputPatchTag && !op.uid.isEmpty())
            return !expectedHere(doc, op.uid);
    return false;
}

void SurfaceAutoPatch::markLiveHere(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString venue = venueOf(m_doc);
    if (universe == UINT_MAX)
    {
        /* Seen before the time each was last live was kept: counted from
           now, so it is not quiet the day this build first runs. */
        QSettings s;
        s.beginGroup(kSeen.chopped(1));
        const QStringList seen = s.childKeys();
        s.endGroup();
        const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        for (const QString &k : seen)
            if (!s.contains(kLastLive + k))
                s.setValue(kLastLive + k, now);
    }
    for (quint32 u = 0; iom != nullptr && u < iom->universesCount(); ++u)
    {
        if (universe != UINT_MAX && u != universe)
            continue;
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
            continue;
        if (!ip->plugin()->linesAreHardware() && !SurfaceLayout::forProfile(ip->profileName()).isValid())
            continue;           // a protocol's line (Art-Net, OSC): no desk's device
        markSeenHere(ip->inputName(), venue);
        if (!ip->inputUID().isEmpty() && ip->inputUID() != ip->inputName())
            markSeenHere(ip->inputUID(), venue);
    }
}

void SurfaceAutoPatch::renameSeenVenue(const QString &from, const QString &to)
{
    QSettings s;
    s.beginGroup(kSeenAt.chopped(1));
    const QStringList keys = s.childKeys();
    for (const QString &k : keys)
    {
        QStringList at = s.value(k).toStringList();
        const int i = at.indexOf(from);
        if (i < 0)
            continue;
        at[i] = to;
        at.removeDuplicates();
        s.setValue(k, at);
    }
    s.endGroup();
}

bool SurfaceAutoPatch::isDeclined(const QString &device)
{
    return QSettings().value(kDeclined + keyOf(device), false).toBool();
}

void SurfaceAutoPatch::setDeclined(const QString &device, bool declined)
{
    QSettings s;
    if (declined)
        s.setValue(kDeclined + keyOf(device), true);
    else
        s.remove(kDeclined + keyOf(device));
}

void SurfaceAutoPatch::slotPluginChanged(const QString &pluginName)
{
    QLCIOPlugin *plugin = m_doc->ioPluginCache() != nullptr ? m_doc->ioPluginCache()->plugin(pluginName) : nullptr;
    if (plugin == nullptr || !plugin->linesAreHardware() || !(plugin->capabilities() & QLCIOPlugin::Input))
        return;
    const QStringList lines = plugin->inputs();
    const QSet<QString> now(lines.begin(), lines.end());
    const QSet<QString> before = m_present.value(pluginName);
    m_present.insert(pluginName, now);
    if (now != before)
        emit devicesChanged();
    /* Every port that comes or goes is said in the ports' log (any board's
       Board Log): a board plugged in that nothing happens to says why. */
    SurfaceBoardLog *log = m_doc->surfaceSetup() != nullptr ? m_doc->surfaceSetup()->boardLog() : nullptr;
    if (log != nullptr)
    {
        for (const QString &device : lines)
            if (!before.contains(device))
                log->notePort(tr("Port here: %1 (%2)").arg(device, pluginName));
        for (const QString &device : before)
            if (!now.contains(device))
            {
                log->notePort(tr("Port gone: %1 (%2)").arg(device, pluginName));
                m_said.remove(device);
            }
    }
    forgetGoneAsks();       // before the arrivals below are looked at
    if (!m_enabled)
    {
        if (log != nullptr && now != before)
            log->notePort(tr("The auto set-up is not on yet: a port here now is set up when it starts"));
        return;
    }
    for (const QString &device : now)
        if (!before.contains(device))
        {
            /* After a moment: the show's own patch (followInputDevices) or a
               person's goes first; then it is still free, or nothing is done. */
            QPointer<QLCIOPlugin> guard(plugin);
            QTimer::singleShot(m_delayMs, this, [this, guard, device]() {
                if (guard != nullptr)
                    consider(guard, device, true);
            });
        }
}

void SurfaceAutoPatch::forgetGoneAsks()
{
    /* A board unplugged is asked about again when it is plugged in (Not Now,
       board Q398 A). From the ports last seen (m_present): this runs inside
       a plugin's own change signal, where asking every other plugin for its
       lines is a call into code that may be mid-change (the pane's patch). */
    QSet<QString> here;
    for (const QSet<QString> &lines : std::as_const(m_present))
        here.unite(lines);
    for (const QString &d : QList<QString>(m_askedNew.begin(), m_askedNew.end()))
        if (!here.contains(d))
            m_askedNew.remove(d);
}

QString SurfaceAutoPatch::moveOtherPortsOff()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return QString();
    // Each universe's input: its port and profile, plugged in or kept offline.
    struct In { QString port, profile; int offline = -1; };
    auto inputOf = [iom](quint32 u) {
        In in;
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() != nullptr && !ip->inputName().isEmpty())
        {
            in.port = ip->inputName();
            in.profile = ip->profileName();
            return in;
        }
        if (Universe *uni = iom->universe(u))
        {
            const QList<Universe::OfflinePatch> ops = uni->offlinePatches();
            for (int i = 0; i < ops.size(); ++i)
                if (ops.at(i).tag == Universe::InputPatchTag)
                {
                    in.port = ops.at(i).uid;
                    in.profile = ops.at(i).profile;
                    in.offline = i;
                }
        }
        return in;
    };
    ControlMap *cm = m_doc->controlMap();
    QStringList said;
    for (quint32 e = 0; e < iom->universesCount(); ++e)
    {
        const In ext = inputOf(e);
        const QLCInputProfile *p = ext.profile.isEmpty() ? nullptr : iom->profile(ext.profile);
        if (p == nullptr || ext.port.isEmpty() || !p->isOtherPortOf(ext.port))
            continue;
        // The board's own port in this show (X-Touch INT), if it has one.
        quint32 board = UINT_MAX;
        for (quint32 u = 0; u < iom->universesCount() && board == UINT_MAX; ++u)
        {
            const In in = inputOf(u);
            if (u != e && in.profile == ext.profile && !in.port.isEmpty() && !p->isOtherPortOf(in.port))
                board = u;
        }
        QStringList moved;
        int kept = 0;
        if (EncoderBank *enc = cm != nullptr ? cm->encoderBank() : nullptr)
        {
            EncoderBank::Device d = enc->device();
            if (d.universe == e && board != UINT_MAX)
            {
                d.universe = board;
                enc->setDevice(d, enc->presetKey());
                moved << tr("the Encoder bank (V-Pots)");
            }
        }
        if (cm != nullptr)
        {
            int jobs = 0;
            for (const ControlMap::Binding &b : cm->bindings())
            {
                if (b.universe != e)
                    continue;
                if (board != UINT_MAX && cm->bindingsOn(board, b.channel).isEmpty())
                {
                    ControlMap::Binding to = b;
                    to.universe = board;
                    cm->setBinding(to);
                    ++jobs;
                }
                else
                    ++kept;     // the board's own port has a job there: this one stays on the DIN port
            }
            if (jobs > 0)
                moved << tr("%n job(s)", "", jobs);
        }
        // No longer a board; its patch (the DIN jacks) stays.
        if (ext.offline >= 0)
        {
            Universe *uni = iom->universe(e);
            Universe::OfflinePatch op = uni->offlinePatches().at(ext.offline);
            op.profile.clear();
            uni->removeOfflinePatch(ext.offline);
            uni->addOfflinePatch(op);
        }
        else
            iom->setInputProfile(e, QString());
        const QString boardName = p->model().isEmpty() ? ext.profile : p->model();
        QString text = tr("%1 on universe %2 is the %3's MIDI DIN port, not a board: it keeps its patch but is "
                          "no longer set up as one").arg(ext.port).arg(e + 1).arg(boardName);
        if (!moved.isEmpty())
            text += tr("; %1 moved to universe %2, the %3 itself").arg(moved.join(tr(" and "))).arg(board + 1).arg(boardName);
        if (kept > 0)
            text += tr("; %n job(s) left on it (the board's port has a job on the same control)", "", kept);
        text += QLatin1Char('.');
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
        {
            ss->boardLog()->note(e, text);
            if (board != UINT_MAX)
                ss->boardLog()->note(board, text);
        }
        said << text;
    }
    if (said.isEmpty())
        return QString();
    m_doc->setModified();
    const QString all = said.join(QLatin1Char(' '));
    emit otherPortMoved(all);
    return all;
}

void SurfaceAutoPatch::scanNow()
{
    if (m_doc->ioPluginCache() == nullptr)
        return;
    moveOtherPortsOff();
    forgetGoneAsks();
    for (QLCIOPlugin *p : m_doc->ioPluginCache()->plugins())
        if (p != nullptr && p->linesAreHardware() && (p->capabilities() & QLCIOPlugin::Input))
            for (const QString &device : p->inputs())
                consider(p, device);
}

bool SurfaceAutoPatch::known(QLCIOPlugin *plugin, const QString &device) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() == plugin && ip->inputName() == device)
            return true;
        if (Universe *uni = iom->universe(u))
            for (const Universe::OfflinePatch &op : uni->offlinePatches())
                if (op.tag == Universe::InputPatchTag && op.plugin == plugin->name() && op.uid == device)
                    return true;
    }
    return false;
}

void SurfaceAutoPatch::say(const QString &device, const QString &what, bool arrived)
{
    /* What became of a port, in the ports' log: each time it arrives, and
       from a scan (show loaded, app started) only when that changed. */
    if (!arrived && m_said.value(device) == what)
        return;
    m_said.insert(device, what);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->notePort(QStringLiteral("%1: %2").arg(device, what));
}

void SurfaceAutoPatch::consider(QLCIOPlugin *plugin, const QString &device, bool arrived)
{
    if (!m_enabled || device.trimmed().isEmpty())
        return;
    if (!plugin->inputs().contains(device))
    {
        if (arrived)
            say(device, tr("gone again before it could be set up"), arrived);
        return;
    }
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (known(plugin, device))
    {
        // Already patched: its patch put right where it is wrong.
        QStringList live, waits;
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip != nullptr && ip->plugin() == plugin && ip->inputName() == device)
            {
                live << QString::number(u + 1);
                repair(u);
                hearEveryChannel(u);
                seedIfNeverGiven(u);
            }
            else if (Universe *uni = iom->universe(u))
            {
                for (const Universe::OfflinePatch &op : uni->offlinePatches())
                    if (op.tag == Universe::InputPatchTag && op.plugin == plugin->name() && op.uid == device)
                        waits << QString::number(u + 1);
            }
        }
        if (!live.isEmpty())
        {
            if (arrived)    // a scan's board in its place is no news
                say(device, tr("the show's patch has it, on universe %1").arg(live.join(QStringLiteral(", "))), arrived);
        }
        else
            say(device, tr("universe %1 waits for it (the show's patch) but has not taken it: patch it there in "
                           "Connections ▸ Devices").arg(waits.join(QStringLiteral(", "))), arrived);
        return;
    }
    if (isDeclined(device))
    {
        say(device, tr("not set up by itself: its set-up was undone on this computer. "
                       "Control ▸ Control Surfaces…, the board ▸ Set Up sets it up"), arrived);
        return;
    }
    if (InputOutputMap::isNotSurface(device))
    {
        say(device, tr("not set up: marked Not a Control Surface on this computer"), arrived);
        return;
    }
    // A game pad: patched as the pad, no click (build 4910: the DualShock
    // 4 had to be patched and its profile set by hand).
    const int padLine = int(plugin->inputs().indexOf(device));
    if (padLine >= 0 && !plugin->inputDeviceKind(quint32(padLine)).isEmpty())
    {
        /* The pad: only while the show has none. A second one plugged in
           beside it is the footer's to offer (one click), never a second
           pad running the show by itself. */
        bool hasPad = false;
        ProgrammerController *pc = m_doc->programmer();
        for (quint32 u = 0; u < iom->universesCount() && !hasPad; ++u)
        {
            // A controller slot is the show's pad, a pad live in it or not.
            Universe *uni = iom->universe(u);
            hasPad = (uni != nullptr && uni->hasInputSlot()) || (pc != nullptr && pc->isPadUniverse(u));
        }
        const quint32 pu = hasPad ? UINT_MAX : setUpPad(plugin, device, quint32(padLine));
        if (hasPad)
            say(device, tr("a game pad; the show has its pad already"), arrived);
        else if (pu == UINT_MAX)
            say(device, tr("a game pad, not set up"), arrived);
        else
            say(device, tr("set up as the game pad on universe %1").arg(pu + 1), arrived);
        return;
    }
    const QString profile = iom->profileForDevice(device);
    if (profile.isEmpty())
    {
        const QString maybe = iom->profileToAskFor(device);
        const QString partOf = iom->profileOfOtherPort(device);
        if (!maybe.isEmpty())
            say(device, tr("may be a %1 (its name is shared): asked").arg(maybe), arrived);
        else if (!partOf.isEmpty())
            say(device, tr("another port of the %1, not the one it is used on").arg(partOf), arrived);
        else if (isNetworkSession(device))
            say(device, tr("a network MIDI session: its name says nothing of the board on it, so it is never "
                           "set up by itself. Control ▸ Control Surfaces…, the board ▸ Set Up picks its layout"),
                arrived);
        else
            say(device, tr("no board profile matches this name. Control ▸ Control Surfaces…, the board ▸ "
                           "Set Up picks one"), arrived);
        if (!maybe.isEmpty() && !m_asked.contains(device))
        {
            m_asked.insert(device);
            emit askToUse(plugin->name(), device, maybe);
        }
        return;
    }
    if (m_askNew && !seenHere(device))
    {
        // A board this computer has not set up before: asked once a session, never by itself.
        if (!m_askedNew.contains(device))
        {
            m_askedNew.insert(device);
            emit newBoard(plugin->name(), device, profile, layoutsFor(device));
        }
        say(device, tr("is the %1, new on this computer: asked before it is set up").arg(profile), arrived);
        return;
    }
    QString why;
    const quint32 u = setUp(plugin, device, profile, &why);
    if (u == UINT_MAX)
        say(device, tr("is the %1, but was not set up: %2").arg(profile, why), arrived);
    else
        say(device, tr("set up as the %1 on universe %2").arg(profile).arg(u + 1), arrived);
}

quint32 SurfaceAutoPatch::freeUniverse(const QString &device)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto isFree = [iom](quint32 u, bool noOutputs) {
        Universe *uni = iom->universe(u);
        if (uni == nullptr)
            return false;
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() != nullptr)
            return false;
        if (iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched())
            return false;
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            if (op.tag != Universe::OutputPatchTag || noOutputs)
                return false;
        if (noOutputs && uni->outputPatchesCount() > 0)
            return false;
        return true;
    };
    bool ok = false;
    const quint32 last = QSettings().value(kLastUniverse + keyOf(device)).toUInt(&ok);
    if (ok && last < iom->universesCount() && isFree(last, false))
        return last;
    // An empty universe first (no DMX going out of it), else one with no input.
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (isFree(u, true))
            return u;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (isFree(u, false))
            return u;
    if (!iom->addUniverse())
        return UINT_MAX;
    return iom->universesCount() - 1;
}

quint32 SurfaceAutoPatch::setUp(QLCIOPlugin *plugin, const QString &device, const QString &profileIn, QString *why)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString profile = profileIn.isEmpty() ? iom->profileForDevice(device) : profileIn;
    const int line = plugin != nullptr ? int(plugin->inputs().indexOf(device)) : -1;
    if (line < 0 || profile.isEmpty())
    {
        if (why != nullptr)
            *why = line < 0 ? tr("%1 is not connected").arg(device) : tr("no profile for %1").arg(device);
        return UINT_MAX;
    }
    const quint32 u = freeUniverse(device);
    if (u == UINT_MAX)
    {
        if (why != nullptr)
            *why = tr("no free universe");
        return UINT_MAX;
    }
    m_patched.insert(u, device);
    if (!iom->setInputPatch(u, plugin->name(), device, quint32(line), profile))
    {
        m_patched.remove(u);
        m_deskId.remove(u);
        if (why != nullptr)
            *why = tr("%1 could not be opened").arg(device);
        return UINT_MAX;
    }
    hearEveryChannel(u);
    const QString fb = iom->pairFeedback(u);
    iom->dropOrphanFeedback(u);         // never a second, stale feedback to it elsewhere
    QSettings().setValue(kLastUniverse + keyOf(device), u);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
    {
        ss->boardLog()->note(u, tr("Recognised %1 as %2: patched on universe %3, feedback %4")
                                    .arg(device, profile).arg(u + 1)
                                    .arg(fb.isEmpty() ? tr("none (no output of that name)") : fb));
        /* Its init now the feedback line is there too, unless it goes again
           in a moment anyway (it went once on the patch, out of the port of
           its name). */
        if (!ss->initAgainPending(u))
            ss->sendInit(u, tr("after the auto-patch"));
    }
    seedJobs(u);
    noteWhatWaits(u);
    if (DeskRecord *dr = m_doc->deskRecord())
        m_deskId.insert(u, dr->identityOfUniverse(u));
    // Its lights, now its jobs and desk roles are seeded: not only on the first press.
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->lampsAgain(u);
    emit autoPatched(u, profile, device);
    emit devicesChanged();
    return u;
}

void SurfaceAutoPatch::seedJobs(quint32 u)
{
    /* A board's defaults (its faders' jobs, its V-Pots as the Encoder bank)
       are given again every time the board is found, at start and at each
       open, so giving them is never an edit to the show: a show nobody
       changed is not asked about (bench 12-15, dink: the new workspace the
       app starts with, and a show just opened, asked to be saved because
       the X-Touch's V-Pots were seeded). What was given is in the Board Log,
       and a board set up by itself says so in the notice line. */
    const bool wasModified = m_doc->isModified();
    auto keep = qScopeGuard([this, wasModified]() {
        if (!wasModified && m_doc->isModified())
            m_doc->resetModified();
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(u);
    ControlMap *cm = m_doc->controlMap();
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip != nullptr ? ip->profileName() : QString());
    if (cm == nullptr || !layout.isValid())
        return;
    SurfaceBoardLog *log = m_doc->surfaceSetup() != nullptr ? m_doc->surfaceSetup()->boardLog() : nullptr;
    /* Its faders' default jobs (the iCON P1-M's: the show's first groups'
       levels), where the show has the groups and the controls are free. */
    if (!layout.jobSeeds().isEmpty())
    {
        const QList<ControlMap::Target> given = cm->seedBoardJobs(u);    // kept by the map (notePlaced())
        QStringList names;
        for (const ControlMap::Target &t : given)
            names << cm->targetName(t);
        if (log != nullptr)
        {
            if (!given.isEmpty())
                log->note(u, tr("Faders given: %1").arg(names.join(QStringLiteral(", "))));
            if (m_doc->fixtureGroups().isEmpty())
                log->note(u, tr("Faders and their keys left free: the show has no fixture group yet. "
                                "They take the show's first groups as you make them "
                                "(Fixture Manager \u25b8 groups)."));
            else if (given.isEmpty())
                log->note(u, tr("Faders left free: their controls, or the show's groups, already have jobs"));
        }
    }
    // Its encoders turn the Build selection, when the show has no Encoder bank yet.
    EncoderBank *enc = cm->encoderBank();
    const QString preset = layout.encoderPreset();
    EncoderBank::Device d;
    if (enc != nullptr && !preset.isEmpty() && enc->device().encoders < 0 && EncoderBank::preset(preset, &d))
    {
        d.universe = u;
        enc->setDevice(d, preset);
        m_seededEncoders.insert(u);
        if (log != nullptr)
            log->note(u, tr("Encoder bank set to %1").arg(EncoderBank::presetName(preset)));
    }
}

void SurfaceAutoPatch::seedIfNeverGiven(quint32 u)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(u);
    ControlMap *cm = m_doc->controlMap();
    if (ip == nullptr || cm == nullptr || m_doc->loadStatus() == Doc::Loading)
        return;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    /* A mixer board's strips are no group's by themselves (2026-12-07): it
       has no jobs to seed, but its V-Pots still turn the Build selection
       when the show has no Encoder bank. */
    const bool strips = layout.isValid() && layout.strips().count() > 0 && !layout.encoderPreset().isEmpty();
    if (!layout.isValid() || (layout.jobSeeds().isEmpty() && !strips))
        return;
    if (layout.jobSeeds().isEmpty() && cm->encoderBank() != nullptr && cm->encoderBank()->device().encoders >= 0)
        return;             // its encoders (or the show's) are set up already
    for (const SurfaceLayout::JobSeed &seed : layout.jobSeeds())
        if (cm->isPlaced(u, seed.channel) || !cm->bindingsOn(u, seed.channel).isEmpty())
            return;         // given before (or the show's own): left as it is
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(u, tr("%1 was patched here with no jobs of its own: its defaults given now")
                                    .arg(layout.shortName()));
    seedJobs(u);
    noteWhatWaits(u);
}

void SurfaceAutoPatch::fillEmptyStrips()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr)
        return;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr || cm->boardBank(u) != 0)
            continue;
        const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
        if (!layout.isValid())
            continue;
        // Only a board holding a strip empty (placed, no job): never a control a person freed.
        bool empty = false;
        for (const SurfaceLayout::JobSeed &seed : layout.jobSeeds())
            empty = empty || (cm->isPlaced(u, seed.channel) && !cm->placedOn(u, seed.channel).isValid()
                              && cm->bindingsOn(u, seed.channel).isEmpty());
        if (!empty)
            continue;
        const QList<ControlMap::Target> given = cm->seedBoardJobs(u);
        if (given.isEmpty())
            continue;
        QStringList names;
        for (const ControlMap::Target &t : given)
            names << cm->targetName(t);
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(u, tr("A new group: faders given %1").arg(names.join(QStringLiteral(", "))));
    }
}

void SurfaceAutoPatch::hearEveryChannel(quint32 u)
{
    static const int kOmni = 16;            // the MIDI plugin's "every channel"
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(u);
    if (ip == nullptr || ip->plugin() == nullptr || ip->pluginName() != QLatin1String("MIDI"))
        return;
    const QString device = ip->inputName();
    if (iom->profileForDevice(device).isEmpty())
        return;                             // not a board this app knows
    // What it listens on: the show's patch's own parameter, else this computer's setting for the port.
    const QString key = QStringLiteral("midiplugin/Input/%1/midichannel").arg(device);
    QSettings s;
    const QMap<QString, QVariant> pp = ip->getPluginParameters();
    const int was = pp.contains(QStringLiteral("midichannel")) ? pp.value(QStringLiteral("midichannel")).toInt()
                                                               : s.value(key, kOmni).toInt();
    if (was == kOmni && s.value(key, kOmni).toInt() == kOmni)
        return;
    ip->setPluginParameter(QStringLiteral("midichannel"), kOmni);
    s.setValue(key, kOmni);
    if (was != kOmni)
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(u, tr("%1 listened on MIDI channel %2 only (a setting from before), so its "
                                       "controls on other channels did nothing: it now hears every channel, "
                                       "as its profile needs").arg(device).arg(was + 1));
}

void SurfaceAutoPatch::noteWhatWaits(quint32 u)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(u);
    SurfaceSetup *ss = m_doc->surfaceSetup();
    if (ip == nullptr || ss == nullptr)
        return;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    if (!layout.isValid())
        return;
    if (DeskRecord *desk = m_doc->deskRecord())
    {
        const QString me = desk->identityOfUniverse(u);
        QMap<QString, QStringList> elsewhere;       // device -> its roles
        for (const SurfaceLayout::Role &lr : layout.roles())
        {
            if (!lr.seed)
                continue;
            for (DeskRecord::Role r : DeskRecord::roles())
            {
                if (DeskRecord::roleKey(r) != lr.role || !desk->isSet(r))
                    continue;
                const DeskRecord::Binding b = desk->binding(r);
                if (b.identity != me)
                    elsewhere[b.device.isEmpty() ? b.identity : b.device] << DeskRecord::roleName(r);
            }
        }
        for (auto it = elsewhere.constBegin(); it != elsewhere.constEnd(); ++it)
            ss->boardLog()->note(u, tr("Not given here: %1 (this computer's, on %2). One of each per computer: "
                                       "this board's keys for them say so in the footer; click them on its "
                                       "map to move them here.")
                                        .arg(it.value().join(QStringLiteral(", ")), it.key()));
    }
    if (!layout.setupNote().isEmpty())
        ss->boardLog()->note(u, layout.setupNote());
}

bool SurfaceAutoPatch::undo(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    const QString device = m_patched.value(universe, ip != nullptr ? ip->inputName() : QString());
    const QString profileName = ip != nullptr ? ip->profileName() : QString();     // before it is let go
    if (device.isEmpty())
        return false;
    m_patched.remove(universe);
    DeskRecord *desk = m_doc->deskRecord();
    QString deskId = desk != nullptr ? desk->identityOfUniverse(universe) : QString();
    if (deskId.isEmpty())
        deskId = m_deskId.value(universe);      // unplugged: as it was set up
    m_deskId.remove(universe);
    /* Its feedback too, kept offline as well (undone while it was
       unplugged): a universe left with it is not free, and the board's
       next set-up went to a fresh one. */
    OutputPatch *fb = iom->feedbackPatch(universe);
    bool feedbackKept = false;
    if (Universe *uni = iom->universe(universe))
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            feedbackKept = feedbackKept || op.tag == Universe::FeedbackPatchTag;
    if ((fb != nullptr && fb->isPatched()) || feedbackKept)
        iom->setOutputPatch(universe, KOutputNone, QString(), 0, true);
    iom->setInputPatch(universe, KInputNone, QString(), QLCIOPlugin::invalidLine());
    setDeclined(device, true);
    // The desk roles its set-up seeded go with it (not the ones a person bound).
    if (desk != nullptr)
        desk->releaseSeeded(deskId);
    // What the set-up gave the show goes with it: its faders' jobs, its Encoder bank.
    if (ControlMap *cm = m_doc->controlMap())
    {
        // Every job its set-up or its paging placed there and still has (ControlMap's record).
        const int n = cm->removePlaced(universe, profileName);
        if (n > 0)
            if (SurfaceSetup *ss = m_doc->surfaceSetup())
                ss->boardLog()->note(universe, tr("Undo: %1 job(s) the set-up and its paging gave taken off").arg(n));
        EncoderBank *enc = cm->encoderBank();
        if (m_seededEncoders.remove(universe) && enc != nullptr && enc->device().universe == universe)
            enc->setDevice(EncoderBank::Device());
    }
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("Auto-patch of %1 undone: not set up by itself again").arg(device));
    emit devicesChanged();
    return true;
}

QStringList SurfaceAutoPatch::usedBy(quint32 universe) const
{
    QStringList why;
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    if (iom == nullptr || cm == nullptr)
        return why;
    QString profile;
    if (const InputPatch *ip = iom->inputPatch(universe))
        profile = ip->profileName();
    if (profile.isEmpty())
        if (Universe *uni = iom->universe(universe))
            for (const Universe::OfflinePatch &op : uni->offlinePatches())
                if (op.tag == Universe::InputPatchTag && !op.profile.isEmpty())
                    profile = op.profile;
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
    if (cm->hasPersonalBindings(universe))
        why << tr("a trigger or job a person gave one of its controls");
    if (DeskRecord *desk = m_doc->deskRecord())
        for (DeskRecord::Role r : desk->rolesOn(universe))
        {
            bool isDefault = false;
            const DeskRecord::Binding b = desk->binding(r);
            for (const SurfaceLayout::Role &lr : layout.roles())
                if (lr.seed && lr.role == DeskRecord::roleKey(r) && lr.channel == b.channel)
                    isDefault = true;
            if (!isDefault)
                why << tr("this computer's %1 is on a control of its own choosing").arg(DeskRecord::roleName(r));
        }
    if (EncoderBank *enc = cm->encoderBank())
        if (enc->device().universe == universe && enc->device().encoders >= 0
            && (enc->presetKey().isEmpty() || enc->presetKey() != layout.encoderPreset()))
            why << tr("the show's Encoder bank is set up on it by hand");
    if (!profile.isEmpty() && cm->surfacePages() != nullptr && !cm->surfacePages()->showSet(profile).isEmpty())
        why << tr("the show names a page set for it");
    return why;
}

SurfaceAutoPatch::BoardState SurfaceAutoPatch::boardState(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr || universe >= iom->universesCount())
        return NoBoard;
    if (const InputPatch *ip = iom->inputPatch(universe))
        if (ip->plugin() != nullptr)
            return SurfaceLayout::forProfile(ip->profileName()).isValid() ? BoardPresent : NoBoard;
    Universe *uni = iom->universe(universe);
    if (uni == nullptr)
        return NoBoard;
    for (const Universe::OfflinePatch &op : uni->offlinePatches())
        if (op.tag == Universe::InputPatchTag && !op.uid.isEmpty() && SurfaceLayout::forProfile(op.profile).isValid())
        {
            /* Not expected here: never on this computer (the desk the show
               was written at had it), or only ever at another venue (that
               venue's own). Nothing is missing here, used or not. */
            if (!expectedHere(m_doc, op.uid))
                return BoardElsewhere;
            return isUsed(universe) ? BoardUnpluggedUsed : BoardUnpluggedDefaultOnly;
        }
    return NoBoard;
}

QList<quint32> SurfaceAutoPatch::boardsIn(BoardState state) const
{
    QList<quint32> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; iom != nullptr && u < iom->universesCount(); ++u)
        if (boardState(u) == state)
            out << u;
    return out;
}

bool SurfaceAutoPatch::removeFromShow(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *uni = iom != nullptr ? iom->universe(universe) : nullptr;
    if (uni == nullptr)
        return false;
    const InputPatch *ip = iom->inputPatch(universe);
    if (ip != nullptr && ip->plugin() != nullptr)
        return false;       // plugged in: not for this
    Removed r;
    QString profile, name;
    for (const Universe::OfflinePatch &op : uni->offlinePatches())
        if (op.tag == Universe::InputPatchTag || op.tag == Universe::FeedbackPatchTag)
        {
            r.patches << op;
            if (op.tag == Universe::InputPatchTag && profile.isEmpty())
            {
                profile = op.profile;
                name = op.uid;
            }
        }
    if (r.patches.isEmpty())
        return false;
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
    r.deskId = m_deskId.value(universe);
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr)
    {
        r.placed = cm->placedRecords(universe);
        r.bank = cm->boardBank(universe);
        cm->removePlaced(universe, profile);
        EncoderBank *enc = cm->encoderBank();
        if (enc != nullptr && enc->device().universe == universe && enc->device().encoders >= 0
            && enc->presetKey() == layout.encoderPreset() && !enc->presetKey().isEmpty())
        {
            r.hadEncoders = true;
            r.encoders = enc->device();
            r.encoderPreset = enc->presetKey();
            enc->setDevice(EncoderBank::Device());
        }
    }
    uni->clearOfflinePatches(Universe::InputPatchTag);
    uni->clearOfflinePatches(Universe::FeedbackPatchTag);
    m_patched.remove(universe);
    m_deskId.remove(universe);
    m_removed.insert(universe, r);
    m_doc->setModified();
    emit iom->offlinePatchesChanged();
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("%1 removed from this show").arg(name));
    emit boardRemoved(universe, layout.isValid() ? layout.shortName() : name);
    emit devicesChanged();
    return true;
}

bool SurfaceAutoPatch::undoRemove(quint32 universe)
{
    auto it = m_removed.find(universe);
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *uni = iom != nullptr ? iom->universe(universe) : nullptr;
    if (it == m_removed.end() || uni == nullptr)
        return false;
    const Removed r = it.value();
    m_removed.erase(it);
    uni->clearOfflinePatches(Universe::InputPatchTag);
    uni->clearOfflinePatches(Universe::FeedbackPatchTag);
    for (const Universe::OfflinePatch &op : r.patches)
        uni->addOfflinePatch(op);
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr)
    {
        cm->restorePlaced(universe, r.placed, r.bank);
        if (r.hadEncoders)
            cm->encoderBank()->setDevice(r.encoders, r.encoderPreset);
    }
    if (!r.deskId.isEmpty())
        m_deskId.insert(universe, r.deskId);
    m_doc->setModified();
    if (r.live)
    {
        // It is plugged in: opened again at once, not left waiting.
        setDeclined(r.device, r.declined);
        iom->retryOfflinePatches();
    }
    emit iom->offlinePatchesChanged();
    emit devicesChanged();
    return true;
}

bool SurfaceAutoPatch::takeOut(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *uni = iom != nullptr ? iom->universe(universe) : nullptr;
    if (uni == nullptr || m_doc->mode() == Doc::Operate)
        return false;
    InputPatch *ip = iom->inputPatch(universe);
    if (ip == nullptr || ip->plugin() == nullptr)
        return removeFromShow(universe);
    /* Plugged in: its patch is kept first as it would be if the board were
       pulled out, then taken out as an unplugged board's is. */
    Universe::OfflinePatch in;
    in.tag = Universe::InputPatchTag;
    in.plugin = ip->pluginName();
    in.uid = ip->inputUID().isEmpty() ? ip->inputName() : ip->inputUID();
    in.line = ip->input();
    in.profile = ip->profileName();
    in.usbId = ip->plugin()->inputUsbId(ip->input());
    in.params = ip->getPluginParameters();
    const QString device = ip->inputName();
    QList<Universe::OfflinePatch> keep;
    keep << in;
    OutputPatch *fb = iom->feedbackPatch(universe);
    if (fb != nullptr && fb->isPatched())
    {
        Universe::OfflinePatch out;
        out.tag = Universe::FeedbackPatchTag;
        out.plugin = fb->pluginName();
        out.uid = fb->outputName();
        out.line = fb->output();
        out.params = fb->getPluginParameters();
        keep << out;
    }
    const bool declined = isDeclined(device);
    if (fb != nullptr && fb->isPatched())
        iom->setOutputPatch(universe, KOutputNone, QString(), 0, true);
    iom->setInputPatch(universe, KInputNone, QString(), QLCIOPlugin::invalidLine());
    setDeclined(device, true);
    for (const Universe::OfflinePatch &op : std::as_const(keep))
        uni->addOfflinePatch(op);
    if (!removeFromShow(universe))
        return false;
    Removed &r = m_removed[universe];
    r.live = true;
    r.device = device;
    r.declined = declined;
    return true;
}

QStringList SurfaceAutoPatch::boardTypes() const
{
    QStringList out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (const QString &name : iom->profileNames())
        if (const QLCInputProfile *p = iom->profile(name))
            if (p->type() == QLCInputProfile::MIDI && SurfaceLayout::forProfile(name).isValid())
                out << name;
    out.sort(Qt::CaseInsensitive);
    return out;
}

quint32 SurfaceAutoPatch::addBoard(const QString &profileName, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return UINT_MAX;
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (m_doc->mode() == Doc::Operate)
        return refuse(tr("A board is added in Design."));
    const QLCInputProfile *profile = iom->profile(profileName);
    if (profile == nullptr || !SurfaceLayout::forProfile(profileName).isValid())
        return refuse(tr("This computer has no drawing of %1.").arg(profileName));
    /* The name it is kept under: as this computer has known a board of the
       type, else the one its profile expects, else the type's own. A board
       plugged in under another name is still this one, by its type. */
    QString uid;
    if (const DeskRecord *desk = m_doc->deskRecord())
        for (const QString &id : desk->seededDevices())
        {
            const QString device = id.section(QLatin1Char(':'), 1).section(QLatin1Char('@'), 0, 0);
            if (id.startsWith(QLatin1String("midi:"), Qt::CaseInsensitive) && iom->profileForDevice(device) == profileName)
                uid = device;
        }
    if (uid.isEmpty())
        for (const QString &match : profile->deviceMatches())
            if (!match.contains(QRegularExpression(QStringLiteral("[*?\\[]"))))
            {
                uid = match;
                break;
            }
    if (uid.isEmpty())
        uid = SurfaceLayout::forProfile(profileName).name();
    // A second board of the type: its own name, so the two are told apart.
    auto taken = [iom](const QString &name) {
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            Universe::OfflinePatch kept;
            const InputPatch *ip = iom->inputPatch(u);
            if ((ip != nullptr && ip->plugin() != nullptr && (ip->inputName() == name || ip->inputUID() == name))
                || (iom->keptInput(u, &kept) && kept.uid == name))
                return true;
        }
        return false;
    };
    const QString first = uid;
    for (int n = 2; taken(uid); ++n)
        uid = QStringLiteral("%1 (%2)").arg(first).arg(n);
    const quint32 u = freeUniverse(uid);
    if (u == UINT_MAX)
        return refuse(tr("There is no free universe for it."));
    Universe::OfflinePatch op;
    op.tag = Universe::InputPatchTag;
    op.plugin = QStringLiteral("MIDI");
    op.uid = uid;
    op.line = QLCIOPlugin::invalidLine();
    op.profile = profileName;
    m_removed.remove(u);
    iom->universe(u)->addOfflinePatch(op);
    m_doc->setModified();
    emit iom->offlinePatchesChanged();
    emit devicesChanged();
    return u;
}

quint32 SurfaceAutoPatch::useAs(QLCIOPlugin *plugin, const QString &device, const QString &profile)
{
    InputOutputMap::setConfirmedProfile(device, profile);
    InputOutputMap::setNotSurface(device, false);
    setDeclined(device, false);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Already patched (by hand, with no profile): given the profile there.
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() == plugin && ip->inputName() == device)
        {
            setProfile(u, profile);
            return u;
        }
    }
    return setUp(plugin, device, profile);
}

QString SurfaceAutoPatch::repair(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    QLCIOPlugin *plugin = ip != nullptr ? ip->plugin() : nullptr;
    if (plugin == nullptr || !plugin->linesAreHardware())
        return QString();
    const QString device = ip->inputName();
    if (device.trimmed().isEmpty() || !plugin->inputs().contains(device) || InputOutputMap::isNotSurface(device))
        return QString();
    if (!plugin->inputDeviceKind(ip->input()).isEmpty())
        return repairPad(universe);
    const QString want = iom->profileForDevice(device);
    if (want.isEmpty())
        return QString();          // not a board this app knows
    if (QSettings().value(kKeepPatch + keyOf(device), false).toBool())
        return QString();          // its repair was undone: left as it is

    // The profile: none, not installed, or another board's.
    bool fixProfile = false;
    const QString cur = ip->profileName();
    if (cur != want)
    {
        QLCInputProfile *cp = cur.isEmpty() ? nullptr : iom->profile(cur);
        fixProfile = cp == nullptr || (!cp->deviceMatches().isEmpty() && cp->deviceMatchScore(device) == 0);
    }

    // The feedback: none, another board, a network session, or a port gone.
    bool fixFeedback = false;
    QString was;
    const InputOutputMap::FeedbackLine own = iom->feedbackLineFor(universe);
    if (!own.plugin.isEmpty())
    {
        OutputPatch *fb = iom->feedbackPatch(universe);
        if (fb == nullptr || !fb->isPatched() || fb->plugin() == nullptr)
            fixFeedback = true;
        else if (!(fb->pluginName() == own.plugin && fb->output() == own.line))
        {
            was = fb->outputName();
            const QStringList outs = fb->plugin()->outputs();
            const bool gone = int(fb->output()) >= outs.size() || outs.at(int(fb->output())) != was;
            const bool board = !was.isEmpty() && was != device && !iom->profileForDevice(was).isEmpty();
            fixFeedback = gone || board || isNetworkSession(was);
        }
    }
    if (!fixProfile && !fixFeedback)
        return QString();

    QStringList what;
    if (fixFeedback)
        what << (was.isEmpty() ? tr("feedback set to its own port") : tr("feedback repaired to its own port"));
    if (fixProfile)
        what << tr("profile set to %1").arg(want);
    const QString text = what.join(tr(", "));
    const QString summary = tr("repair %1 on universe %2").arg(want).arg(universe + 1);
    if (PatchUndo *pu = iom->patchUndo())
    {
        pu->capture(QList<quint32>() << universe, summary);
        m_repairUndo.insert(universe, summary);
    }
    if (fixProfile)
        iom->setInputProfile(universe, want);
    if (fixFeedback)
        iom->setOutputPatch(universe, own.plugin, QString(), own.line, true, 0);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
    {
        ss->boardLog()->note(universe, tr("Repaired %1: %2%3").arg(want, text,
                                 was.isEmpty() ? QString() : tr(" (it was %1)").arg(was)));
        ss->sendInit(universe, tr("after the repair"));
    }
    emit repaired(universe, want, text);
    emit devicesChanged();
    return text;
}

quint32 SurfaceAutoPatch::setUpPad(QLCIOPlugin *plugin, const QString &device, quint32 line)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (plugin == nullptr || int(line) >= plugin->inputs().size() || plugin->inputs().at(int(line)) != device)
        return UINT_MAX;
    const QString kind = plugin->inputDeviceKind(line);
    const QString name = ProgrammerController::shortPadName(device, kind);
    const quint32 u = freeUniverse(device);
    if (u == UINT_MAX)
        return UINT_MAX;
    if (PatchUndo *pu = iom->patchUndo())
        pu->capture(QList<quint32>() << u, tr("set up %1 as the pad on universe %2").arg(name).arg(u + 1));
    m_patched.insert(u, device);
    m_settingUpPad = true;
    const bool patched = iom->setInputPatch(u, plugin->name(), device, line);
    m_settingUpPad = false;
    if (!patched)
    {
        m_patched.remove(u);
        m_deskId.remove(u);
        return UINT_MAX;
    }
    m_padStandIns.insert(u, device);
    QSettings().setValue(kLastUniverse + keyOf(device), u);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(u, tr("Recognised %1 as a game pad (%2): patched on universe %3; its light bar "
                                   "and rumble go back on its own line").arg(device.trimmed(), kind).arg(u + 1));
    m_doc->setModified();
    emit padPatched(u, name, device);
    emit devicesChanged();
    return u;
}

void SurfaceAutoPatch::slotInputSlotChanged(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *slotUni = iom->universe(universe);
    if (slotUni == nullptr || !slotUni->hasInputSlot() || m_padStandIns.isEmpty())
        return;
    /* A pad set up by itself stands in only while the show has no pad
       (consider()). The show has one now: its slot ("any game controller",
       or the pads it names) is what the show file keeps, never the pad
       that happened to be here, so the stand-in is let go -- not declined:
       the slot takes it, and it is set up again in a show with no pad. */
    bool released = false;
    const QHash<quint32, QString> standIns = m_padStandIns;
    for (auto it = standIns.constBegin(); it != standIns.constEnd(); ++it)
    {
        const quint32 u = it.key();
        if (u == universe)
            continue;
        m_padStandIns.remove(u);
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr || ip->inputName() != it.value())
            continue;       // repatched meanwhile: not the stand-in any more
        Universe *uni = iom->universe(u);
        if (uni != nullptr && uni->hasInputSlot())
            continue;       // a slot of its own: the show's
        m_patched.remove(u);
        m_deskId.remove(u);
        m_settingUpPad = true;
        iom->setInputPatch(u, KInputNone, QString(), QLCIOPlugin::invalidLine());
        m_settingUpPad = false;
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(u, tr("%1 let go of universe %2: the show's controller slot on universe %3 "
                                       "takes the pad").arg(it.value().trimmed()).arg(u + 1).arg(universe + 1));
        released = true;
    }
    if (!released)
        return;
    iom->applyInputSlots();
    emit devicesChanged();
}

QString SurfaceAutoPatch::repairPad(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    if (ip == nullptr || ip->plugin() == nullptr)
        return QString();
    const QString device = ip->inputName();
    if (QSettings().value(kKeepPatch + keyOf(device), false).toBool())
        return QString();
    const QString name = ProgrammerController::shortPadName(device, ip->plugin()->inputDeviceKind(ip->input()));
    // A board's input profile on a pad (a pad needs none: its HID profile has its roles).
    QLCInputProfile *cp = ip->profile();
    const bool fixProfile = cp != nullptr && !cp->deviceMatches().isEmpty();
    // A feedback patch left by a board: a pad's feedback goes on its own line.
    bool fixFeedback = false;
    QString was;
    OutputPatch *fb = iom->feedbackPatch(universe);
    if (fb != nullptr && fb->plugin() != nullptr && fb->isPatched())
    {
        was = fb->outputName();
        const QStringList outs = fb->plugin()->outputs();
        const bool gone = int(fb->output()) >= outs.size();
        const bool board = !was.isEmpty() && !iom->profileForDevice(was).isEmpty();
        fixFeedback = gone || board || isNetworkSession(was);
    }
    if (!fixProfile && !fixFeedback)
        return QString();
    QStringList what;
    if (fixFeedback)
        what << tr("feedback back on its own line");
    if (fixProfile)
        what << tr("board profile %1 taken off").arg(ip->profileName());
    const QString text = what.join(tr(", "));
    const QString summary = tr("repair %1 on universe %2").arg(name).arg(universe + 1);
    if (PatchUndo *pu = iom->patchUndo())
    {
        pu->capture(QList<quint32>() << universe, summary);
        m_repairUndo.insert(universe, summary);
    }
    if (fixProfile)
        iom->setInputProfile(universe, QString());
    if (fixFeedback)
        iom->setOutputPatch(universe, KOutputNone, QString(), 0, true);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("Repaired %1: %2%3").arg(name, text,
                                 was.isEmpty() ? QString() : tr(" (its feedback was %1)").arg(was)));
    emit repaired(universe, name, text);
    emit devicesChanged();
    return text;
}

bool SurfaceAutoPatch::undoRepair(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    PatchUndo *pu = iom->patchUndo();
    const QString summary = m_repairUndo.take(universe);
    if (pu == nullptr || summary.isEmpty() || !pu->canUndo() || pu->summary() != summary)
        return false;
    if (!pu->undo())
        return false;
    InputPatch *ip = iom->inputPatch(universe);
    const QString device = ip != nullptr ? ip->inputName() : QString();
    if (!device.isEmpty())
        QSettings().setValue(kKeepPatch + keyOf(device), true);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("Repair undone: this patch is left as it is on this computer"));
    emit devicesChanged();
    return true;
}

bool SurfaceAutoPatch::setFeedback(quint32 universe, const QString &output)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    if (output.isEmpty())
    {
        iom->setOutputPatch(universe, KOutputNone, QString(), 0, true);
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(universe, tr("Feedback: none"));
        return true;
    }
    if (ip == nullptr || ip->plugin() == nullptr)
        return false;
    const int line = int(ip->plugin()->outputs().indexOf(output));
    if (line < 0)
        return false;
    const bool ok = iom->setOutputPatch(universe, ip->plugin()->name(), output, quint32(line), true);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
    {
        ss->boardLog()->note(universe, tr("Feedback: %1").arg(output));
        ss->sendInit(universe, tr("after its feedback line was set"));
    }
    return ok;
}

bool SurfaceAutoPatch::setProfile(quint32 universe, const QString &profile)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    if (ip == nullptr || ip->plugin() == nullptr)
        return false;
    if (ip->profileName() == profile)
    {
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->sendInit(universe, tr("profile chosen again"));
        return true;
    }
    // The profile change sends the init (SurfaceSetup follows profileChanged).
    iom->setInputProfile(universe, profile);
    if (iom->feedbackPatch(universe) == nullptr || !iom->feedbackPatch(universe)->isPatched())
        iom->pairFeedback(universe);
    return true;
}
