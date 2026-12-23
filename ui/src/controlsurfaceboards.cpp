/*
  Q Light Controller Plus - qlcconsole
  controlsurfaceboards.cpp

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

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QHeaderView>
#include <QResizeEvent>
#include <QScrollArea>
#include <QLabel>
#include <QPointer>
#include <QSet>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidgetItemIterator>
#include <QStyle>
#include <QVBoxLayout>
#include <climits>

#include "controlsurfaceboards.h"
#include "flowlayout.h"
#include "controlsurfacespanel.h"
#include "controllertestpanel.h"
#include "controllerjobs.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "encoderbank.h"
#include "surfacepages.h"
#include "qlcinputprofile.h"
#include "programmercontroller.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "outputpatch.h"
#include "patchundo.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "surfaceautopatch.h"
#include "surfacelayout.h"
#include "surfacemap.h"
#include "surfacesetup.h"
#include "showsettingsdialog.h"
#include "controlowners.h"
#include "consolejobsoffer.h"
#include "deskrecord.h"
#include "showoperate.h"
#include <QMessageBox>
#include "universe.h"

namespace
{
SurfaceAutoPatch *autoPatchOf(Doc *doc)
{
    SurfaceSetup *ss = doc->surfaceSetup();
    return ss != nullptr ? ss->autoPatch() : nullptr;
}

QString shortNameOf(const QString &profile, const QString &fallback)
{
    const SurfaceLayout l = SurfaceLayout::forProfile(profile);
    return l.isValid() ? l.shortName() : fallback;
}

ControllerJobs *jobsOf(Doc *doc)
{
    return doc->programmer() != nullptr ? doc->programmer()->controllerJobs() : nullptr;
}

/* What a row is kept by across a refresh: a board by its device, a game
   controller by its plugin, line and identity (two of one model share a
   name). */
QString keyOf(const ControlSurfaceBoards::Board &b)
{
    if (!b.pad)
        return b.device;
    return QStringLiteral("pad:%1:%2:%3").arg(b.plugin).arg(b.line).arg(b.identity);
}

/* The port @p universe's input listens to: live, its plugin, line and name;
   kept for a board not here, the same as the show saved it. Two universes
   with one key hear the same messages. Empty: no input. */
QString portKeyOf(InputOutputMap *iom, quint32 universe)
{
    const InputPatch *ip = iom->inputPatch(universe);
    if (ip != nullptr && ip->plugin() != nullptr)
        return QStringLiteral("%1|%2|%3").arg(ip->pluginName(), ip->inputName()).arg(ip->input());
    if (Universe *uni = iom->universe(universe))
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            if (op.tag == Universe::InputPatchTag && !op.uid.isEmpty() && op.hidProfile.isEmpty())
                return op.line == QLCIOPlugin::invalidLine()
                    ? QStringLiteral("%1|%2|").arg(op.plugin, op.uid)
                    : QStringLiteral("%1|%2|%3").arg(op.plugin, op.uid).arg(op.line);
    return QString();
}

/* Which of two rows on one port is the board: the one with a layout drawn,
   then one with a profile. */
int boardScore(const ControlSurfaceBoards::Board &b)
{
    return SurfaceLayout::forProfile(b.current).isValid() ? 2 : (b.current.isEmpty() ? 0 : 1);
}

const int RowRole = Qt::UserRole + 1;
}

QString ControlSurfaceBoards::sectionTitle(Section section)
{
    switch (section)
    {
        case PluggedIn: return tr("Plugged in");
        case NotSetUp: return tr("Not set up");
        case NotHere: return tr("This show's boards, not plugged in here");
        case KeptHere: return tr("This computer's boards, not plugged in");
        case Controllers: return tr("Game controllers");
        default: return QString();
    }
}

QList<ControlSurfaceBoards::Board> ControlSurfaceBoards::boardsOf(Doc *doc)
{
    QList<Board> out;
    InputOutputMap *iom = doc->inputOutputMap();
    SurfaceSetup *ss = doc->surfaceSetup();
    SurfaceAutoPatch *ap = autoPatchOf(doc);
    if (iom == nullptr)
        return out;
    auto layoutsOf = [ap, iom](Board &b) {
        b.layouts = ap != nullptr ? ap->layoutsFor(b.device) : QStringList();
        if (!b.current.isEmpty() && !b.layouts.contains(b.current))
            b.layouts << b.current;
        b.defaultLayout = !iom->profileForDevice(b.device).isEmpty() ? iom->profileForDevice(b.device)
                          : (b.layouts.isEmpty() ? QString() : b.layouts.first());
    };
    // A board is its plugin's line, not a universe's (two universes of one board: one row).
    QList<const InputPatch *> seen;
    for (quint32 u : SurfaceMaps::surfaceUniverses(doc))
    {
        const InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr)
            continue;
        bool dup = false;
        for (const InputPatch *s : std::as_const(seen))
            dup = dup || (s->plugin() == ip->plugin() && s->input() == ip->input());
        if (dup)
            continue;
        seen << ip;
        Board b;
        b.universe = u;
        b.plugged = true;
        b.device = ip->inputName();
        b.plugin = ip->plugin() != nullptr ? ip->plugin()->name() : QString();
        b.current = ip->profileName();
        b.name = shortNameOf(b.current, b.device);
        b.declined = SurfaceAutoPatch::isDeclined(b.device);
        layoutsOf(b);
        b.status = tr("Connected");
        b.state = tr("Connected");
        const QString daw = ss != nullptr ? ss->dawWarning(u) : QString();
        if (!daw.isEmpty())
        {
            b.warns = true;
            b.status = tr("Connected. Check: %1").arg(daw);
            b.state = tr("Check");
        }
        b.profileMissing = !b.current.isEmpty() && iom->profile(b.current) == nullptr;
        if (b.profileMissing)
        {
            b.warns = true;
            b.state = tr("Profile missing");
        }
        out << b;
    }
    /* A board with no drawing whose profile names this computer's roles (the
       APC mini mk1, a fader box): listed too, for its Use Its Desk Roles…
       (Surfaces S3a: never taken by themselves on a connect). */
    if (DeskRecord *desk = doc->deskRecord())
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            const InputPatch *ip = iom->inputPatch(u);
            if (ip == nullptr || desk->offeredTypeRoles(u).isEmpty())
                continue;
            bool dup = false;
            for (const InputPatch *s2 : std::as_const(seen))
                dup = dup || (s2->plugin() == ip->plugin() && s2->input() == ip->input());
            if (dup)
                continue;
            seen << ip;
            Board b;
            b.universe = u;
            b.plugged = true;
            b.device = ip->inputName();
            b.plugin = ip->plugin() != nullptr ? ip->plugin()->name() : QString();
            b.current = ip->profileName();
            b.name = shortNameOf(b.current, b.device);
            b.declined = SurfaceAutoPatch::isDeclined(b.device);
            layoutsOf(b);
            b.status = tr("Connected (no drawing)");
            b.state = tr("Connected");
            out << b;
        }
    if (ap != nullptr)
    {
        QList<quint32> offline = ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed);
        offline << ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
        // Another desk's or venue's (not expected here): listed the same, calmly -- not plugged in here.
        offline << ap->boardsIn(SurfaceAutoPatch::BoardElsewhere);
        std::sort(offline.begin(), offline.end());
        for (quint32 u : std::as_const(offline))
        {
            Universe *uni = iom->universe(u);
            if (uni == nullptr)
                continue;
            for (const Universe::OfflinePatch &op : uni->offlinePatches())
            {
                if (op.tag != Universe::InputPatchTag || op.uid.isEmpty() || !SurfaceLayout::forProfile(op.profile).isValid())
                    continue;
                // The board's other port (X-Touch EXT): not a board of its own.
                if (const QLCInputProfile *p = iom->profile(op.profile); p != nullptr && p->isOtherPortOf(op.uid))
                    continue;
                Board b;
                b.universe = u;
                b.plugged = false;
                b.device = op.uid;
                b.plugin = op.plugin;
                b.current = op.profile;
                b.name = shortNameOf(op.profile, op.uid);
                b.declined = SurfaceAutoPatch::isDeclined(b.device);
                layoutsOf(b);
                /* Not plugged in here: what a show opened on another
                   computer is, calmly (no warning sign: nothing is wrong). */
                b.status = tr("Not plugged in here");
                b.state = tr("Not plugged in here");
                out << b;
                break;
            }
        }
    }
    /* Every other board the show has (his bench, build 5765: "the show file
       has mapped surfaces ... I don't see their configuration"): a patch
       kept for a device that is not here, of a board with no layout drawn
       or no profile; one patched and connected with no layout, with jobs
       on it. A game controller is its own row, after the boards. */
    {
        QSet<quint32> listed;
        for (const Board &b : std::as_const(out))
            listed << b.universe;
        ProgrammerController *pc = doc->programmer();
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            if (listed.contains(u))
                continue;
            const InputPatch *ip = iom->inputPatch(u);
            const bool live = ip != nullptr && ip->plugin() != nullptr;
            if (live && ((pc != nullptr && pc->isPadUniverse(u)) || ControllerTestPanel::isController(ip->plugin(), ip->input())))
                continue;
            Universe *uni = iom->universe(u);
            Universe::OfflinePatch kept;
            bool hasKept = false;
            if (!live && uni != nullptr)
                for (const Universe::OfflinePatch &op : uni->offlinePatches())
                    if (op.tag == Universe::InputPatchTag && !op.uid.isEmpty() && op.hidProfile.isEmpty())
                    {
                        kept = op;
                        hasKept = true;
                        break;
                    }
            const QString profile = live ? ip->profileName() : kept.profile;
            const QString showJobs = showJobsOf(doc, u, profile);
            const QString mine = computerJobsOf(doc, u);
            if (!hasKept && (!live || (showJobs.isEmpty() && mine.isEmpty())))
                continue;
            Board b;
            b.universe = u;
            b.inShowOnly = true;
            b.current = profile;
            if (live)
            {
                b.plugged = true;
                b.device = ip->inputName();
                b.plugin = ip->pluginName();
                b.status = tr("Connected, No Map Drawn");
                b.profileMissing = !profile.isEmpty() && iom->profile(profile) == nullptr;
                b.warns = b.profileMissing;
                b.state = b.profileMissing ? tr("Profile missing") : tr("Connected");
            }
            else
            {
                b.plugged = false;
                b.device = kept.uid;
                b.plugin = kept.plugin;
                b.status = tr("Not plugged in here");
                b.state = tr("Not plugged in here");
            }
            b.name = profile.isEmpty() ? b.device : shortNameOf(profile, b.device);
            b.declined = SurfaceAutoPatch::isDeclined(b.device);
            layoutsOf(b);
            out << b;
        }
    }
    // Known boards plugged in that no universe has yet.
    for (const ControlSurfacesPanel::FreeDevice &d : ControlSurfacesPanel::freeDevices(doc, true))
    {
        if (d.pad)
            continue;
        Board b;
        b.plugged = true;
        b.device = d.name;
        b.plugin = d.plugin != nullptr ? d.plugin->name() : QString();
        b.name = d.profile.isEmpty() ? d.name : shortNameOf(d.profile, d.name);
        b.declined = SurfaceAutoPatch::isDeclined(d.name);
        layoutsOf(b);
        if (d.profile.isEmpty())
        {
            /* A name no profile claims ("X-Touch INT" before it had a Match):
               listed as Connections lists it, and Set Up asks which profile
               it is: the one it may be first, then every MIDI profile. */
            b.unknown = true;
            b.layouts.clear();
            if (!d.maybe.isEmpty())
                b.layouts << d.maybe;
            else
                b.layouts << QString();     // "Pick a profile…": Set Up waits for a pick
            for (const QString &pn : iom->profileNames())
                if (QLCInputProfile *p = iom->profile(pn))
                    if (p->type() == QLCInputProfile::MIDI && !b.layouts.contains(pn))
                        b.layouts << pn;
            b.defaultLayout = d.maybe;
        }
        b.status = (b.declined || d.network) ? tr("Connected, Never Set Up by Itself") : tr("Connected, Not Set Up");
        b.state = (b.declined || d.network) ? tr("Not set up (by hand only)") : tr("Not set up");
        out << b;
    }
    /* What this computer's desk calls each board, and its console keys on it;
       then the boards it keeps keys for that are neither here nor in this
       show (his P1-M, 2026-12-23: Show Review said "8 console jobs" and no
       page had them). A spare port's are nobody's (X-Touch EXT). */
    if (const DeskRecord *desk = doc->deskRecord())
    {
        QStringList listed;
        for (Board &b : out)
        {
            if (b.universe != UINT_MAX && b.plugged)
                b.identity = desk->identityOfUniverse(b.universe);
            else
                for (const QString &id : desk->jobBoards())
                    if (desk->jobsOf(id).first().device == b.device && !listed.contains(id))
                        b.identity = id;
            if (b.identity.isEmpty())
                continue;
            listed << b.identity;
            b.consoleKeys = consoleKeysOf(doc, b.identity);
        }
        for (const QString &id : desk->jobBoards())
        {
            if (listed.contains(id) || desk->isSparePort(id))
                continue;
            const DeskRecord::Job first = desk->jobsOf(id).first();
            Board b;
            b.kept = true;
            b.plugged = false;
            b.identity = id;
            b.device = first.device.isEmpty() ? id : first.device;
            b.plugin = first.plugin;
            b.name = shortNameOf(iom->profileForDevice(b.device), b.device);
            b.status = tr("Not plugged in, and not in this show");
            b.state = tr("Not plugged in");
            b.consoleKeys = consoleKeysOf(doc, id);
            out << b;
        }
    }
    /* Game controllers (board Q417 A): each one connected, as the
       controller test finds them, then each one this computer keeps jobs
       for that is not here. */
    QStringList here;
    if (doc->ioPluginCache() != nullptr)
    {
        for (QLCIOPlugin *plugin : doc->ioPluginCache()->plugins())
        {
            if (plugin == nullptr || (plugin->capabilities() & QLCIOPlugin::Input) == 0)
                continue;
            const QStringList lines = plugin->inputs();
            for (int l = 0; l < lines.size(); ++l)
            {
                if (!ControllerTestPanel::isController(plugin, quint32(l)))
                    continue;
                Board b;
                b.pad = true;
                b.plugged = true;
                b.line = quint32(l);
                b.device = lines.at(l).trimmed();
                b.plugin = plugin->name();
                b.identity = ControllerJobs::identityOf(plugin, quint32(l));
                b.name = ControllerJobs::shortName(b.device, b.identity);
                b.status = tr("Game Controller, Connected");
                b.state = tr("Connected");
                b.patch = tr("%1 · %2").arg(b.plugin, b.device);
                here << b.identity;
                out << b;
            }
        }
    }
    if (ControllerJobs *jobs = jobsOf(doc))
    {
        for (const QString &id : jobs->saved())
        {
            if (here.contains(id) || id.startsWith(QLatin1String("midi:")))
                continue;
            Board b;
            b.pad = true;
            b.plugged = false;
            b.identity = id;
            // "name:<plugin>:<its name>": the name; else the address or port says which.
            const QString named = id.startsWith(QLatin1String("name:")) ? id.section(QLatin1Char(':'), 2)
                                                                       : tr("Game Controller");
            b.device = id;
            b.plugin = id.startsWith(QLatin1String("mac:")) ? QString() : id.section(QLatin1Char(':'), 1, 1);
            b.name = ControllerJobs::shortName(named, id);
            b.status = tr("Game Controller, Not Connected");
            b.state = tr("Not connected");
            b.patch = tr("Not connected");
            out << b;
        }
    }
    /* One row a port (his show: universe 2, no profile, and universe 79,
       the MaizeDMX, both on USB2.0-MIDI Port 1 were two boards): the row of
       the board it is -- a layout, else a profile -- with the other
       universes on its port named, for the warning and its fix. */
    {
        QHash<QString, QList<quint32>> byPort;
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            const QString key = portKeyOf(iom, u);
            if (!key.isEmpty())
                byPort[key] << u;
        }
        QList<Board> merged;
        QHash<QString, int> at;
        for (const Board &b : std::as_const(out))
        {
            const QString key = b.pad || b.universe == UINT_MAX ? QString() : portKeyOf(iom, b.universe);
            if (key.isEmpty())
            {
                merged << b;
                continue;
            }
            auto it = at.constFind(key);
            if (it == at.constEnd())
            {
                at.insert(key, int(merged.size()));
                merged << b;
            }
            else if (boardScore(b) > boardScore(merged.at(it.value())))
                merged[it.value()] = b;
        }
        for (auto it = at.constBegin(); it != at.constEnd(); ++it)
        {
            Board &b = merged[it.value()];
            for (quint32 u : byPort.value(it.key()))
                if (u != b.universe)
                    b.shared << u;
            if (!b.shared.isEmpty())
            {
                b.warns = true;
                b.state = tr("Port shared");
            }
        }
        out = merged;
    }
    // A board's other ports plugged in here ("APC64 Notes (APC64)"): folded under it.
    for (Board &b : out)
    {
        if (b.pad || !b.plugged || b.current.isEmpty() || doc->ioPluginCache() == nullptr)
            continue;
        QLCIOPlugin *plugin = doc->ioPluginCache()->plugin(b.plugin);
        if (plugin == nullptr)
            continue;
        for (const QString &line : plugin->inputs())
            if (line != b.device && !b.otherPorts.contains(line) && iom->profileOfOtherPort(line) == b.current)
                b.otherPorts << line;
    }
    // Each in its section, in the sections' order (the tree's).
    for (Board &b : out)
        b.section = b.pad ? Controllers : b.kept ? KeptHere : b.universe == UINT_MAX ? NotSetUp : !b.plugged ? NotHere : PluggedIn;
    std::stable_sort(out.begin(), out.end(), [](const Board &a, const Board &b) { return a.section < b.section; });

    // What each board is patched as, what the show and this computer give it.
    ControllerJobs *padJobs = jobsOf(doc);
    for (Board &b : out)
    {
        if (b.pad)
        {
            QStringList names;
            const ControllerJobs::Jobs jobs = padJobs != nullptr ? padJobs->jobsOf(b.identity)
                                                                 : ControllerJobs::Jobs(ControllerJobs::AllJobs);
            for (const ControllerJobs::Job job : ControllerJobs::jobs())
                if (jobs.testFlag(job))
                    names << ControllerJobs::jobName(job);
            b.computerJobs = names.join(QStringLiteral(", "));
            continue;
        }
        const QString plugin = b.plugin.isEmpty() ? tr("no plugin") : b.plugin;
        // One line: the profile is the Layout menu's.
        b.patch = b.kept ? tr("not in this show")
                : b.universe == UINT_MAX ? tr("%1 · %2 · no universe yet").arg(plugin, b.device)
                                         : tr("%1 · %2 · universe %3").arg(plugin, b.device).arg(b.universe + 1);
        if (b.profileMissing)
            b.status = tr("%1. Its profile, %2, is not on this computer: Patch It… gives it one that is.")
                           .arg(b.plugged ? tr("Connected") : tr("Not plugged in here"), b.current);
        if (b.universe != UINT_MAX)
        {
            b.showJobs = showJobsOf(doc, b.universe, b.current);
            b.computerJobs = computerJobsOf(doc, b.universe);
            b.mapped = mappedOf(doc, b.universe);
        }
    }
    return out;
}

QString ControlSurfaceBoards::showJobsOf(Doc *doc, quint32 universe, const QString &profile)
{
    QStringList out;
    ControlMap *cm = doc->controlMap();
    if (cm == nullptr)
        return QString();
    int triggers = 0;
    for (const ControlMap::Binding &b : cm->bindings())
        triggers += b.universe == universe ? 1 : 0;
    if (triggers > 0)
        out << (triggers == 1 ? tr("1 trigger") : tr("%1 triggers").arg(triggers));
    if (EncoderBank *enc = cm->encoderBank())
        if (enc->device().universe == universe && enc->device().encoders >= 0)
            out << tr("the Encoder bank");
    if (!profile.isEmpty() && cm->surfacePages() != nullptr && !cm->surfacePages()->showSet(profile).isEmpty())
        out << tr("a page set");
    return out.join(QStringLiteral(", "));
}

QString ControlSurfaceBoards::computerJobsOf(Doc *doc, quint32 universe)
{
    QStringList out;
    if (DeskRecord *desk = doc->deskRecord())
        for (DeskRecord::Role r : desk->rolesOn(universe))
            out << DeskRecord::roleName(r);
    return out.join(QStringLiteral(", "));
}

QStringList ControlSurfaceBoards::consoleKeysOf(Doc *doc, const QString &identity)
{
    QStringList out;
    if (const DeskRecord *desk = doc->deskRecord())
        for (const DeskRecord::Job &j : desk->jobsOf(identity))
            out << tr("%1: %2").arg(j.control, desk->jobName(j.job));
    return out;
}

bool ControlSurfaceBoards::selectIdentity(const QString &identity)
{
    for (int i = 0; i < m_rows.size() && !identity.isEmpty(); ++i)
        if (!m_rows.at(i).board.pad && m_rows.at(i).board.identity == identity)
        {
            setCurrentRow(i);
            return true;
        }
    return false;
}

bool ControlSurfaceBoards::forgetBoard(const QString &identity)
{
    DeskRecord *desk = m_doc->deskRecord();
    if (desk == nullptr || desk->jobsOf(identity).isEmpty())
        return false;
    // Q436: this computer's console keys ask for the show's PIN, as every desk change.
    const bool wasLocked = desk->isLocked();
    if (wasLocked)
    {
        if (!ShowSettingsDialog::askForPin(this, m_doc->operateSettings()->pinHash(),
                                           tr("Enter the show's PIN to change this computer's console keys.")))
            return false;
        desk->setUnlocked(true);
    }
    QList<DeskRecord::Job> rest;
    for (const DeskRecord::Job &j : desk->jobs())
        if (j.identity != identity)
            rest << j;
    const bool done = desk->setJobs(rest);
    if (wasLocked)
        desk->relock();
    refresh();
    return done;
}

QStringList ControlSurfaceBoards::mappedOf(Doc *doc, quint32 universe)
{
    QStringList out;
    ControlMap *cm = doc->controlMap();
    if (cm == nullptr)
        return out;
    for (const ControlMap::Binding &b : cm->bindings())
        if (b.universe == universe)
            out << tr("%1: %2 (%3)").arg(cm->controlName(b.universe, b.channel), cm->targetName(b.target),
                                         ControlMap::modeName(b.mode, b.target.type));
    return out;
}

ControlSurfaceBoards::ControlSurfaceBoards(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("controlSurfaceBoards"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-control-surfaces-window"));
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 6, 0, 0);
    QLabel *intro = new QLabel(tr("Every control surface this show or this computer has, plugged in or not. "
                                  "Pick a board: its layout, its patch, what it does, its lamps and log are "
                                  "beside the list, as the footer's Surfaces chip shows them."), this);
    intro->setObjectName(QStringLiteral("controlSurfaceBoardsIntro"));
    intro->setWordWrap(true);
    outer->addWidget(intro);
    m_empty = new QLabel(tr("No control surface or game controller found yet. Plug one in or switch it "
                            "on: a board this computer knows is listed here and offered a set-up; a game "
                            "controller is listed with its jobs."), this);
    m_empty->setObjectName(QStringLiteral("controlSurfaceBoardsEmpty"));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
    /* The app's usual layout (Connections ▸ Devices, the Show Tree): the
       tree of boards, by section, and the board picked in the workspace
       beside it -- below it when the window is narrow (fitDirection()).
       His bench, 2026-12-07: a table of the boards over a list of the same
       boards "shows the same board twice". */
    m_body = new QWidget(this);
    m_cols = new QBoxLayout(QBoxLayout::LeftToRight, m_body);
    m_cols->setContentsMargins(0, 0, 0, 0);
    m_tree = new QTreeWidget(m_body);
    m_tree->setObjectName(QStringLiteral("controlSurfaceBoardList"));
    m_tree->setAccessibleName(tr("Boards"));
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels({ tr("Board"), tr("Status") });
    m_tree->setRootIsDecorated(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setWordWrap(false);
    m_tree->setTextElideMode(Qt::ElideRight);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_cols->addWidget(m_tree, 0, Qt::Alignment());
    m_workspace = new QWidget(m_body);
    m_workspace->setObjectName(QStringLiteral("controlSurfaceBoardWorkspace"));
    QVBoxLayout *right = new QVBoxLayout(m_workspace);
    right->setContentsMargins(0, 0, 0, 0);
    m_right = right;
    m_stack = new QStackedWidget(m_workspace);
    m_stack->setObjectName(QStringLiteral("controlSurfaceBoardPages"));
    right->addWidget(m_stack, 0);
    // A game controller's test, under its page while it is on.
    m_testBox = new QWidget(m_workspace);
    m_testBox->setObjectName(QStringLiteral("controlSurfaceControllerTestBox"));
    QVBoxLayout *testLay = new QVBoxLayout(m_testBox);
    testLay->setContentsMargins(0, 0, 0, 0);
    m_testBox->hide();
    // The tab scrolls: the test keeps room for its picture and list in a small window.
    m_testBox->setMinimumHeight(fontMetrics().height() * 44);
    right->addWidget(m_testBox, 1);
    m_cols->addWidget(m_workspace, 1);
    outer->addWidget(m_body, 100);
    outer->addStretch(1);      // with no board, the two lines stay together at the top
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        const int row = item != nullptr ? item->data(0, RowRole).toInt() : -1;
        if (item == nullptr)
            return;
        if (row < 0 || row >= m_rows.size())
        {
            // A section's title: its first board instead.
            if (item->childCount() > 0)
                m_tree->setCurrentItem(item->child(0));
            return;
        }
        if (row == m_current && m_stack->currentIndex() == row)
            return;         // another port of the board picked: its page already
        m_current = row;
        m_stack->setCurrentIndex(row);
        announce();
    });

    auto queue = [this]() {
        if (m_queued)
            return;
        m_queued = true;
        QTimer::singleShot(0, this, &ControlSurfaceBoards::refresh);
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::inputPatchChanged, this, queue);
    connect(iom, &InputOutputMap::profileChanged, this, queue);
    connect(iom, &InputOutputMap::offlinePatchesChanged, this, queue);
    connect(iom, &InputOutputMap::inputDeviceConnected, this, queue);
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this, queue);
    connect(iom, &InputOutputMap::universeAdded, this, queue);
    connect(iom, &InputOutputMap::universeRemoved, this, queue);
    connect(m_doc, &Doc::loaded, this, queue);
    // Design or Operate: what may be set up now (Use Its Desk Roles… is Design's).
    connect(m_doc, &Doc::modeChanged, this, queue);
    // A game controller switched on or off: the plugin says its lines changed.
    if (m_doc->ioPluginCache() != nullptr)
        connect(m_doc->ioPluginCache(), &IOPluginCache::pluginConfigurationChanged, this, queue);
    if (ControllerJobs *jobs = jobsOf(m_doc))
        connect(jobs, &ControllerJobs::jobsChanged, this, &ControlSurfaceBoards::refreshJobs);
    /* A board kept only for its console keys comes and goes with them. Any
       other change of the desk is the picked board's map's to show: reading
       the rows again would set the map up anew under a click. */
    if (DeskRecord *desk = m_doc->deskRecord())
        connect(desk, &DeskRecord::changed, this, [this, queue]() {
            if (m_doc->deskRecord()->jobBoards() != m_keptIds)
                queue();
        });
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
    {
        connect(ss, &SurfaceSetup::dawWarningChanged, this, queue);
        if (SurfaceAutoPatch *ap = ss->autoPatch())
        {
            connect(ap, &SurfaceAutoPatch::devicesChanged, this, queue);
            connect(ap, &SurfaceAutoPatch::boardRemoved, this, queue);
            connect(ap, &SurfaceAutoPatch::autoPatched, this, queue);
        }
    }
    refresh();
}

int ControlSurfaceBoards::currentRow() const
{
    return m_current;
}

QTreeWidgetItem *ControlSurfaceBoards::itemOf(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).item : nullptr;
}

QTreeWidgetItem *ControlSurfaceBoards::sectionItem(Section section) const
{
    return int(section) >= 0 && int(section) < m_sections.size() ? m_sections.at(int(section)) : nullptr;
}

QString ControlSurfaceBoards::rowText(int row) const
{
    const QTreeWidgetItem *item = itemOf(row);
    return item != nullptr ? item->text(0) + QStringLiteral("  ") + item->text(1) : QString();
}

void ControlSurfaceBoards::setCurrentRow(int row)
{
    if (QTreeWidgetItem *item = itemOf(row))
        m_tree->setCurrentItem(item);
}

bool ControlSurfaceBoards::selectUniverse(quint32 universe)
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (!m_rows.at(i).board.pad && (m_rows.at(i).board.universe == universe
                                        || m_rows.at(i).board.shared.contains(universe)))
        {
            setCurrentRow(i);
            return true;
        }
    return false;
}

void ControlSurfaceBoards::setDetail(QWidget *detail)
{
    m_detail = detail;
    m_right->addWidget(detail, 1);
    announce();
}

void ControlSurfaceBoards::announce()
{
    const int row = m_current;
    // The test is of the row it started on: another row ends it.
    if (m_test != nullptr && (row < 0 || row >= m_rows.size() || keyOf(m_rows.at(row).board) != m_testKey))
        stopTest();
    if (row < 0 || row >= m_rows.size())
    {
        if (m_detail != nullptr)
            m_detail->hide();
        emit noBoard();
        return;
    }
    const Board &b = m_rows.at(row).board;
    if (b.pad)
    {
        emit controllerSelected(b.plugged);
        return;
    }
    // A board again after an empty list (the first plugged in, or one plugged back): its map, jobs, lamps.
    if (m_detail != nullptr)
        m_detail->show();
    emit boardSelected(b.universe, b.plugged);
}

bool ControlSurfaceBoards::selectController(const QString &plugin, const QString &device)
{
    for (int i = 0; i < m_rows.size(); ++i)
    {
        const Board &b = m_rows.at(i).board;
        if (b.pad && b.plugged && (plugin.isEmpty() || b.plugin == plugin)
            && (device.isEmpty() || b.device == device.trimmed()))
        {
            setCurrentRow(i);
            return true;
        }
    }
    return false;
}

QCheckBox *ControlSurfaceBoards::jobSwitch(int row, int job) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).jobs.value(job) : nullptr;
}

void ControlSurfaceBoards::buildPadPage(Row &r)
{
    const Board &b = r.board;
    QGridLayout *grid = new QGridLayout(r.page);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);
    r.name = new QLabel(QStringLiteral("<b>%1</b>").arg(b.name.toHtmlEscaped()), r.page);
    r.name->setObjectName(QStringLiteral("controlSurfaceBoardName"));
    r.name->setToolTip(b.plugged ? b.device : ControllerJobs::describe(b.identity));
    r.status = new QLabel(b.status, r.page);
    r.status->setObjectName(QStringLiteral("controlSurfaceBoardStatus"));
    r.status->setWordWrap(true);
    grid->addWidget(r.name, 0, 0);
    grid->addWidget(r.status, 0, 1);

    /* Its jobs on this computer (docs/design/CONTROLLER_JOBS.md): what it
       is for, saved at once with this computer, not the show. */
    QWidget *jobsRow = new QWidget(r.page);
    jobsRow->setObjectName(QStringLiteral("controlSurfaceControllerJobs"));
    jobsRow->setToolTip(tr("What this controller is for, on this computer (not saved with the "
                           "show). The emergency stop (both bumpers and both triggers) works "
                           "on every controller, whatever its jobs."));
    FlowLayout *jobsLay = new FlowLayout(jobsRow, 0, 12, 4);
    QLabel *jobsWord = new QLabel(tr("Jobs:"), jobsRow);
    jobsLay->addWidget(jobsWord);
    ControllerJobs *store = jobsOf(m_doc);
    for (const ControllerJobs::Job job : ControllerJobs::jobs())
    {
        QCheckBox *box = new QCheckBox(ControllerJobs::jobName(job), jobsRow);
        box->setObjectName(QStringLiteral("controlSurfaceControllerJob_%1").arg(ControllerJobs::jobKey(job)));
        switch (job)
        {
            case ControllerJobs::RunCues:
                box->setToolTip(tr("Arm and run cues from this controller. One controller runs "
                                   "cues at a time: the first to arm, until it disarms."));
                break;
            case ControllerJobs::FollowSpot:
                box->setToolTip(tr("This controller's sticks steer the follow spot."));
                break;
            default:
                box->setToolTip(tr("This controller works venue focus, Focus mode and Focus "
                                   "this cue."));
                break;
        }
        box->setEnabled(store != nullptr && !b.identity.isEmpty());
        jobsLay->addWidget(box);
        r.jobs.insert(int(job), box);
        const QString identity = b.identity;
        connect(box, &QCheckBox::toggled, this, [this, identity, job](bool on) {
            if (ControllerJobs *jobs = jobsOf(m_doc))
                jobs->setJob(identity, job, on);
        });
    }
    jobsWord->setBuddy(r.jobs.value(int(ControllerJobs::RunCues)));
    grid->addWidget(jobsRow, 1, 0, 1, 2);

    r.knownAs = new QLabel(r.page);
    r.knownAs->setObjectName(QStringLiteral("controlSurfaceControllerKnownAs"));
    r.knownAs->setWordWrap(true);
    r.knownAs->setTextInteractionFlags(Qt::TextSelectableByMouse);
    r.knownAs->setText(tr("Known as: %1").arg(ControllerJobs::describe(b.identity)));
    r.knownAs->setToolTip(ControllerJobs::isNameOnly(b.identity)
        ? tr("This controller sends no Bluetooth address and its plugin gives no port: another "
             "of its model shares these jobs.")
        : tr("How this controller is told from another of its model. Its jobs follow it."));
    grid->addWidget(r.knownAs, 2, 0, 1, 2);

    if (!b.plugged)
    {
        QLabel *away = new QLabel(tr("Not connected. Its jobs are kept on this computer and are its "
                                     "own again when it is switched on or plugged in."), r.page);
        away->setObjectName(QStringLiteral("controlSurfaceControllerAway"));
        away->setWordWrap(true);
        grid->addWidget(away, 3, 0, 1, 2);
        return;
    }
    /* The test takes the pad (the runner disarms, as the Controller Test
       window did): only this button starts it, never picking the row. */
    QHBoxLayout *testRow = new QHBoxLayout;
    r.test = new QPushButton(r.page);
    r.test->setObjectName(QStringLiteral("controlSurfaceControllerTest"));
    testRow->addWidget(r.test);
    QLabel *testNote = new QLabel(tr("A live picture of it, every input it sends, its sticks and "
                                     "Check Mapping. The pad that runs cues is disarmed while the "
                                     "test is on."), r.page);
    testNote->setObjectName(QStringLiteral("controlSurfaceControllerTestNote"));
    testNote->setWordWrap(true);
    testRow->addWidget(testNote, 1);
    grid->addLayout(testRow, 3, 0, 1, 2);
    const QString key = keyOf(b);
    connect(r.test, &QPushButton::clicked, this, [this, key]() {
        if (m_test != nullptr && m_testKey == key)
            stopTest();
        else
            startTest();
    });
}

void ControlSurfaceBoards::refreshJobs()
{
    ControllerJobs *store = jobsOf(m_doc);
    for (Row &r : m_rows)
    {
        if (!r.board.pad)
            continue;
        const ControllerJobs::Jobs jobs = store != nullptr ? store->jobsOf(r.board.identity)
                                                           : ControllerJobs::Jobs(ControllerJobs::AllJobs);
        for (auto it = r.jobs.constBegin(); it != r.jobs.constEnd(); ++it)
        {
            const QSignalBlocker block(it.value());
            it.value()->setChecked(jobs.testFlag(ControllerJobs::Job(it.key())));
        }
        if (r.test != nullptr)
        {
            const bool on = m_test != nullptr && m_testKey == keyOf(r.board);
            r.test->setText(on ? tr("Stop Test") : tr("Test This Controller"));
            r.test->setToolTip(on ? tr("End the test: the pad is the runner's again (arm it with both bumpers).")
                                  : tr("Show its live picture, every input, its sticks and Check Mapping here. "
                                       "The pad that runs cues is disarmed while the test is on."));
        }
    }
}

ControllerTestPanel *ControlSurfaceBoards::controllerTest() const
{
    return qobject_cast<ControllerTestPanel *>(m_test.data());
}

ControllerTestPanel *ControlSurfaceBoards::startTest()
{
    const int row = m_current;
    if (row < 0 || row >= m_rows.size() || !m_rows.at(row).board.pad || !m_rows.at(row).board.plugged)
        return nullptr;
    const Board b = m_rows.at(row).board;
    if (m_test != nullptr && m_testKey == keyOf(b))
        return controllerTest();
    stopTest();
    ControllerTestPanel *test = new ControllerTestPanel(m_doc, m_testBox);
    m_test = test;
    m_testBox->layout()->addWidget(test);
    m_testKey = keyOf(b);
    test->showInput(b.plugin, b.line);
    m_testBox->show();
    refreshJobs();
    return test;
}

void ControlSurfaceBoards::stopTest()
{
    if (m_test == nullptr)
        return;
    // At once: the pad is the runner's again the moment the test ends.
    delete m_test.data();
    m_testKey.clear();
    m_testBox->hide();
    refreshJobs();
}

void ControlSurfaceBoards::refresh()
{
    m_queued = false;
    // The board picked stays picked, by its device (its row may move).
    const int was = m_current;
    const QString keep = was >= 0 && was < m_rows.size() ? keyOf(m_rows.at(was).board) : QString();
    {
        QSignalBlocker block(m_tree);
        m_tree->clear();
    }
    m_current = -1;
    for (const Row &r : std::as_const(m_rows))
    {
        // Not deleted here: this may run from one of the row's own buttons.
        m_stack->removeWidget(r.page);
        r.page->hide();
        r.page->deleteLater();
    }
    m_rows.clear();
    const QList<Board> boards = boardsOf(m_doc);
    m_keptIds = m_doc->deskRecord() != nullptr ? m_doc->deskRecord()->jobBoards() : QStringList();
    m_empty->setVisible(boards.isEmpty());
    m_body->setVisible(!boards.isEmpty());
    int pick = 0;
    for (int i = 0; i < boards.size(); ++i)
    {
        const Board &b = boards.at(i);
        Row r;
        r.board = b;
        // On its status only where the status says what is wrong (a shared port says so below).
        const QString glyph = b.warns && b.shared.isEmpty() ? QStringLiteral("⚠ ") : QString();
        r.page = new QWidget(m_stack);
        r.page->setObjectName(QStringLiteral("controlSurfaceBoardPage"));
        if (keyOf(b) == keep)
            pick = i;
        if (b.pad)
        {
            buildPadPage(r);
            m_stack->addWidget(r.page);
            m_rows << r;
            continue;
        }
        QGridLayout *grid = new QGridLayout(r.page);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setColumnStretch(1, 1);
        // The header: its name, its status in words.
        r.name = new QLabel(QStringLiteral("<b>%1</b>").arg(b.name.toHtmlEscaped()), r.page);
        r.name->setObjectName(QStringLiteral("controlSurfaceBoardName"));
        r.name->setToolTip(b.universe != UINT_MAX ? tr("%1 (universe %2)").arg(b.device).arg(b.universe + 1) : b.device);
        r.status = new QLabel(glyph + b.status, r.page);
        r.status->setObjectName(QStringLiteral("controlSurfaceBoardStatus"));
        r.status->setWordWrap(true);
        r.layout = new QComboBox(r.page);
        r.layout->setObjectName(QStringLiteral("controlSurfaceBoardLayout"));
        r.layout->setAccessibleName(tr("Layout of %1").arg(b.name));
        r.layout->setSizeAdjustPolicy(QComboBox::AdjustToContents);     // "(Default)" is never cut off
        for (const QString &l : b.layouts)
        {
            r.layout->addItem(l.isEmpty() ? tr("Pick a profile…")
                              : (l == b.defaultLayout ? tr("%1 (Default)").arg(l) : l), l);
            if (l == (b.current.isEmpty() ? b.defaultLayout : b.current))
                r.layout->setCurrentIndex(r.layout->count() - 1);
        }
        r.layout->setEnabled(!b.layouts.isEmpty());
        r.setUp = new QPushButton(tr("Set Up"), r.page);
        r.setUp->setObjectName(QStringLiteral("controlSurfaceBoardSetUp"));
        r.setUp->setEnabled(b.plugged && !b.layouts.isEmpty()
                            && !(b.unknown && r.layout->currentData().toString().isEmpty()));
        if (b.unknown)
        {
            QPushButton *setUp = r.setUp;
            connect(r.layout, QOverload<int>::of(&QComboBox::currentIndexChanged), setUp, [setUp, layout = r.layout]() {
                setUp->setEnabled(!layout->currentData().toString().isEmpty());
            });
        }
        r.setUp->setToolTip(!b.plugged ? tr("Plug it in to set it up.")
                            : b.universe == UINT_MAX ? tr("Patch it with the layout picked.")
                                                     : tr("Give it the layout picked (or send its set-up to the board again)."));
        r.remove = new QPushButton(tr("Remove"), r.page);
        r.remove->setObjectName(QStringLiteral("controlSurfaceBoardRemove"));
        r.remove->setEnabled(!b.plugged && b.universe != UINT_MAX);
        r.remove->setToolTip(!b.plugged ? tr("Take this unplugged board out of the show. Undo is offered.")
                             : b.universe == UINT_MAX ? tr("This board is not in this show yet: there is nothing to remove.")
                                                      : tr("Unplug the board to remove it from this show"));
        r.never = new QPushButton(b.declined ? tr("Allow Set-Up by Itself") : tr("Never for This Board"), r.page);
        r.never->setObjectName(QStringLiteral("controlSurfaceBoardNever"));
        r.never->setToolTip(b.declined ? tr("Let this computer set this board up by itself again when it is plugged in.")
                                       : tr("Never set this board up by itself on this computer. Set Up here still does it."));
        QLabel *layoutWord = new QLabel(tr("Layout:"), r.page);
        layoutWord->setBuddy(r.layout);
        grid->addWidget(r.name, 0, 0);
        grid->addWidget(r.status, 0, 1);
        grid->addWidget(layoutWord, 1, 0);
        FlowLayout *buttons = new FlowLayout(0, 6, 4);
        buttons->addWidget(r.layout);
        buttons->addWidget(r.setUp);
        buttons->addWidget(r.remove);
        buttons->addWidget(r.never);
        if (b.kept)
        {
            // Nothing of it is here: only its keys, to keep or to forget.
            for (QWidget *w : { static_cast<QWidget *>(layoutWord), static_cast<QWidget *>(r.layout),
                                static_cast<QWidget *>(r.setUp), static_cast<QWidget *>(r.remove),
                                static_cast<QWidget *>(r.never) })
                w->hide();
        }
        if (!b.plugged && !b.consoleKeys.isEmpty())
        {
            r.forget = new QPushButton(tr("Forget This Board…"), r.page);
            r.forget->setObjectName(QStringLiteral("controlSurfaceBoardForget"));
            r.forget->setToolTip(tr("Take its console keys off this computer. Set up again, it gets its usual ones."));
            buttons->addWidget(r.forget);
            const QString id = b.identity, name = b.name;
            const int keys = int(b.consoleKeys.size());
            connect(r.forget, &QPushButton::clicked, this, [this, id, name, keys]() {
                QMessageBox *box = new QMessageBox(QMessageBox::Question, tr("Forget This Board"),
                    tr("Take %1's %2 console keys off this computer? The show is not changed.").arg(name).arg(keys),
                    QMessageBox::Cancel, this);
                box->setObjectName(QStringLiteral("controlSurfaceForgetBoard"));
                box->setAttribute(Qt::WA_DeleteOnClose);
                QPushButton *yes = box->addButton(tr("Forget It"), QMessageBox::DestructiveRole);
                connect(yes, &QPushButton::clicked, this, [this, id]() { forgetBoard(id); });
                box->open();
            });
        }
        // Not here, or its profile not on this computer: where its patch is fixed. The only Patch It….
        if (b.universe != UINT_MAX && (!b.plugged || b.profileMissing))
        {
            r.patch = new QPushButton(tr("Patch It…"), r.page);
            r.patch->setObjectName(QStringLiteral("controlSurfaceBoardPatch"));
            r.patch->setToolTip(b.profileMissing && b.plugged
                ? tr("Connections, on universe %1's input: give it a profile this computer has.").arg(b.universe + 1)
                : tr("Connections, on universe %1's input: plug the board in (it is set up again by itself), "
                     "or patch the universe to the port it is on.").arg(b.universe + 1));
            const quint32 u = b.universe;
            connect(r.patch, &QPushButton::clicked, this, [this, u]() { emit patchRequested(u); });
            buttons->addWidget(r.patch);
        }
        /* A board with no drawing (the APC mini mk1, a fader box): its type's
           GO, Back and Grand Master are offered here, never taken by themselves
           on a connect (Surfaces S3a). */
        if (b.plugged && b.universe != UINT_MAX && m_doc->deskRecord() != nullptr
            && !m_doc->deskRecord()->offeredTypeRoles(b.universe).isEmpty())
        {
            r.typeRoles = new QPushButton(tr("Use Its Desk Roles…"), r.page);
            r.typeRoles->setObjectName(QStringLiteral("controlSurfaceBoardTypeRoles"));
            r.typeRoles->setToolTip(tr("Make this board's own GO, Back and Grand Master (as its profile names them) "
                                       "this computer's. A control the show uses is left to it and named. STOP is "
                                       "learned in Desk Roles."));
            r.typeRoles->setEnabled(m_doc->mode() != Doc::Operate);
            buttons->addWidget(r.typeRoles);
            const quint32 u = b.universe;
            connect(r.typeRoles, &QPushButton::clicked, this, [this, u]() {
                QStringList notes;
                useTypeRoles(m_doc, u, this, &notes);
                QMessageBox *box = new QMessageBox(QMessageBox::Information, tr("This Computer's Desk"),
                                                   notes.join(QLatin1Char('\n')), QMessageBox::Ok, this);
                box->setObjectName(QStringLiteral("controlSurfaceTypeRolesResult"));
                box->setAttribute(Qt::WA_DeleteOnClose);
                box->open();
                refresh();
            });
        }
        grid->addLayout(buttons, 1, 1);
        // Its patch, one line; the show's jobs and this computer's.
        r.patchLine = new QLabel(tr("<b>Patch:</b> %1").arg(b.patch.toHtmlEscaped()), r.page);
        r.patchLine->setObjectName(QStringLiteral("controlSurfaceBoardPatchLine"));
        r.patchLine->setTextFormat(Qt::RichText);
        r.patchLine->setWordWrap(true);
        r.patchLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
        r.patchLine->setToolTip(b.current.isEmpty() ? tr("No profile") : tr("Profile: %1").arg(b.current));
        grid->addWidget(r.patchLine, 2, 0, 1, 2);
        if (b.universe != UINT_MAX)
        {
            r.jobsLine = new QLabel(tr("<b>The show's jobs on it:</b> %1<br><b>This computer's jobs on it:</b> %2")
                                        .arg(b.showJobs.isEmpty() ? tr("none") : b.showJobs.toHtmlEscaped(),
                                             b.computerJobs.isEmpty() ? tr("none") : b.computerJobs.toHtmlEscaped()),
                                    r.page);
            r.jobsLine->setObjectName(QStringLiteral("controlSurfaceBoardJobs"));
            r.jobsLine->setTextFormat(Qt::RichText);
            r.jobsLine->setWordWrap(true);
            r.jobsLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
            grid->addWidget(r.jobsLine, 3, 0, 1, 2);
        }
        /* Two universes on its port (his show: universe 2, no profile, and
           universe 79, the MaizeDMX, on USB2.0-MIDI Port 1): each message
           reaches both. Said here, with the fix in one click. */
        if (!b.shared.isEmpty())
        {
            QList<quint32> all = b.shared;
            all << b.universe;
            std::sort(all.begin(), all.end());
            QStringList nums;
            for (quint32 u : std::as_const(all))
                nums << QString::number(u + 1);
            const QString last = nums.takeLast();
            const QString who = all.size() == 2
                ? tr("Universe %1 and universe %2 both listen to %3").arg(nums.first(), last, b.device)
                : tr("Universes %1 and %2 all listen to %3").arg(nums.join(QStringLiteral(", ")), last, b.device);
            r.shared = new QLabel(QStringLiteral("⚠ ") + who
                                  + tr(": each message from it reaches every one of them. Unpatch the one "
                                       "that should not hear it."), r.page);
            r.shared->setObjectName(QStringLiteral("controlSurfaceBoardShared"));
            r.shared->setWordWrap(true);
            grid->addWidget(r.shared, 4, 0, 1, 2);
            FlowLayout *fixes = new FlowLayout(0, 6, 4);
            for (quint32 s : std::as_const(b.shared))
            {
                QPushButton *fix = new QPushButton(tr("Unpatch Universe %1").arg(s + 1), r.page);
                fix->setObjectName(QStringLiteral("controlSurfaceBoardUnpatchShared"));
                const QString jobs = showJobsOf(m_doc, s, QString());
                fix->setToolTip(tr("Take universe %1 off %2: universe %3 (%4) is then the only one listening. %5"
                                   "Undo is offered.")
                                    .arg(s + 1).arg(b.device).arg(b.universe + 1)
                                    .arg(b.current.isEmpty() ? b.name : b.current)
                                    .arg(jobs.isEmpty() ? QString()
                                                        : tr("Universe %1's %2 hear nothing until it is patched again. ")
                                                              .arg(s + 1).arg(jobs)));
                connect(fix, &QPushButton::clicked, this, [this, s]() { unpatchShared(s); });
                fixes->addWidget(fix);
                r.unpatch << fix;
            }
            grid->addLayout(fixes, 5, 0, 1, 2);
        }
        // The last such fix on this board's port: said, with its Undo.
        if (m_unpatched.universe != UINT_MAX && m_unpatched.device == b.device)
        {
            QHBoxLayout *undoRow = new QHBoxLayout;
            QLabel *done = new QLabel(tr("Universe %1 no longer listens to %2.").arg(m_unpatched.universe + 1).arg(b.device),
                                      r.page);
            done->setObjectName(QStringLiteral("controlSurfaceBoardUnpatchedNote"));
            done->setWordWrap(true);
            r.undoUnpatch = new QPushButton(tr("Undo"), r.page);
            r.undoUnpatch->setObjectName(QStringLiteral("controlSurfaceBoardUndoUnpatch"));
            r.undoUnpatch->setToolTip(tr("Patch universe %1 to %2 again.").arg(m_unpatched.universe + 1).arg(b.device));
            connect(r.undoUnpatch, &QPushButton::clicked, this, [this]() { undoUnpatchShared(); });
            undoRow->addWidget(done, 1);
            undoRow->addWidget(r.undoUnpatch);
            grid->addLayout(undoRow, 6, 0, 1, 2);
        }
        // Not here, so no map of it shows them: this computer's console keys, in words.
        if (!b.plugged && !b.consoleKeys.isEmpty())
        {
            QStringList lines { tr("<b>Its console keys on this computer:</b>") };
            for (const QString &key : b.consoleKeys)
                lines << QStringLiteral("&nbsp;&nbsp;") + key.toHtmlEscaped();
            lines << tr("They work again, in every show, when it is plugged in.");
            r.consoleKeys = new QLabel(lines.join(QStringLiteral("<br>")), r.page);
            r.consoleKeys->setObjectName(QStringLiteral("controlSurfaceBoardConsoleKeys"));
            r.consoleKeys->setTextFormat(Qt::RichText);
            r.consoleKeys->setWordWrap(true);
            r.consoleKeys->setTextInteractionFlags(Qt::TextSelectableByMouse);
            grid->addWidget(r.consoleKeys, 8, 0, 1, 2);
        }
        /* No map drawn of it (not connected, or no layout for it): what
           the show maps on it, in words. */
        if (b.universe != UINT_MAX && (!b.plugged || b.inShowOnly) && !b.mapped.isEmpty())
        {
            QStringList lines;
            lines << tr("<b>What this show maps on it:</b>");
            const int shown = int(qMin(b.mapped.size(), qsizetype(12)));
            for (int m = 0; m < shown; ++m)
                lines << QStringLiteral("&nbsp;&nbsp;") + b.mapped.at(m).toHtmlEscaped();
            if (b.mapped.size() > shown)
                lines << tr("&nbsp;&nbsp;and %1 more (the Control Map tab)").arg(int(b.mapped.size()) - shown);
            r.mapped = new QLabel(lines.join(QStringLiteral("<br>")), r.page);
            r.mapped->setObjectName(QStringLiteral("controlSurfaceBoardMapped"));
            r.mapped->setTextFormat(Qt::RichText);
            r.mapped->setWordWrap(true);
            r.mapped->setTextInteractionFlags(Qt::TextSelectableByMouse);
            grid->addWidget(r.mapped, 7, 0, 1, 2);
        }
        grid->setRowStretch(9, 1);      // its lines at the top, never spread down the page
        connect(r.setUp, &QPushButton::clicked, this, [this, i]() { setUpRow(i); });
        connect(r.remove, &QPushButton::clicked, this, [this, i]() { removeRow(i); });
        connect(r.never, &QPushButton::clicked, this, [this, i]() { neverRow(i); });
        m_stack->addWidget(r.page);
        m_rows << r;
    }
    refreshJobs();
    fillTree(boards.isEmpty() ? -1 : pick);
    announce();
}

void ControlSurfaceBoards::fillTree(int pick)
{
    const QSignalBlocker block(m_tree);
    m_tree->clear();
    m_sections = QList<QTreeWidgetItem *>(Sections, nullptr);
    QFont bold = m_tree->font();
    bold.setBold(true);
    for (int i = 0; i < m_rows.size(); ++i)
    {
        Row &r = m_rows[i];
        const Board &b = r.board;
        QTreeWidgetItem *&section = m_sections[int(b.section)];
        if (section == nullptr)
        {
            section = new QTreeWidgetItem(m_tree);
            section->setFlags(Qt::ItemIsEnabled);
            section->setFont(0, bold);
            section->setData(0, RowRole, -1);
            section->setFirstColumnSpanned(true);
        }
        r.item = new QTreeWidgetItem(section);
        r.item->setText(0, b.name);
        r.item->setText(1, (b.warns ? QStringLiteral("⚠ ") : QString()) + b.state);
        r.item->setData(0, RowRole, i);
        const QString tip = b.pad ? (b.plugged ? b.device : ControllerJobs::describe(b.identity))
                                  : b.status + QLatin1Char('\n') + b.patch;
        r.item->setToolTip(0, tip);
        r.item->setToolTip(1, b.status);
        // Its other ports plugged in here: under it, picking it.
        for (const QString &port : b.otherPorts)
        {
            QTreeWidgetItem *child = new QTreeWidgetItem(r.item);
            child->setText(0, port);
            child->setText(1, tr("Not used"));
            child->setToolTip(0, tr("Another port of %1: this show does not use it.").arg(b.name));
            child->setData(0, RowRole, i);
        }
    }
    for (int s = 0; s < Sections; ++s)
        if (QTreeWidgetItem *section = m_sections.at(s))
            section->setText(0, tr("%1 (%2)").arg(sectionTitle(Section(s))).arg(section->childCount()));
    m_tree->expandAll();
    if (pick >= 0 && pick < m_rows.size())
    {
        m_current = pick;
        m_tree->setCurrentItem(m_rows.at(pick).item);
        m_stack->setCurrentIndex(pick);
    }
    fitDirection();
}

void ControlSurfaceBoards::fitDirection()
{
    /* Narrow (a small window): the workspace under the tree. The tab
       scrolls, so it is the room it is shown in that says, not its own
       width (never under what it needs). */
    const int room = m_viewport != nullptr ? m_viewport->width() : width();
    const bool narrow = room < fontMetrics().averageCharWidth() * 90;
    m_cols->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    const int frame = 2 * m_tree->frameWidth();
    if (narrow)
    {
        // As tall as its lines (a few more scroll), never a box of blank rows.
        int lines = 0;
        for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
            ++lines;
        const int rowH = qMax(m_tree->sizeHintForRow(0), fontMetrics().height() + 4);
        m_tree->setMinimumWidth(0);
        m_tree->setMaximumWidth(QWIDGETSIZE_MAX);
        m_tree->setFixedHeight(m_tree->header()->sizeHint().height() + frame + rowH * qMin(lines, 8));
    }
    else
    {
        // Narrow columns: as wide as its names and words, within reason.
        const QFontMetrics fm(m_tree->font());
        int c0 = 0, c1 = 0, title = 0;
        for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
        {
            if ((*it)->parent() == nullptr)
            {
                // A section's title spans both columns (bold).
                QFont bold = m_tree->font();
                bold.setBold(true);
                title = qMax(title, QFontMetrics(bold).horizontalAdvance((*it)->text(0)));
                continue;
            }
            int depth = 0;
            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                ++depth;
            c0 = qMax(c0, fm.horizontalAdvance((*it)->text(0)) + depth * m_tree->indentation());
            c1 = qMax(c1, fm.horizontalAdvance((*it)->text(1)));
        }
        const int want = qMax(c0 + c1 + 40, title + 24) + m_tree->indentation() + frame
                         + m_tree->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        const int em = fontMetrics().averageCharWidth();
        m_tree->setFixedWidth(qBound(em * 30, want, em * 52));
        m_tree->setMinimumHeight(fontMetrics().height() * 10);
        m_tree->setMaximumHeight(QWIDGETSIZE_MAX);
    }
}

void ControlSurfaceBoards::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_viewport == nullptr)
        for (QWidget *p = parentWidget(); p != nullptr; p = p->parentWidget())
            if (QScrollArea *area = qobject_cast<QScrollArea *>(p))
            {
                m_viewport = area->viewport();
                m_viewport->installEventFilter(this);
                break;
            }
    fitDirection();
}

bool ControlSurfaceBoards::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_viewport && event->type() == QEvent::Resize && m_tree != nullptr)
        fitDirection();
    return QWidget::eventFilter(watched, event);
}

void ControlSurfaceBoards::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_tree != nullptr)
        fitDirection();
}

bool ControlSurfaceBoards::unpatchShared(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString key = portKeyOf(iom, universe);
    if (key.isEmpty())
        return false;
    bool shared = false;
    for (quint32 u = 0; u < iom->universesCount() && !shared; ++u)
        shared = u != universe && portKeyOf(iom, u) == key;
    if (!shared)
        return false;
    Unpatched was;
    was.universe = universe;
    const InputPatch *ip = iom->inputPatch(universe);
    if (ip != nullptr && ip->plugin() != nullptr)
    {
        was.live = true;
        was.device = ip->inputName();
        was.plugin = ip->pluginName();
        was.line = ip->input();
        was.profile = ip->profileName();
        // Edit ▸ Undo has it too (the patch's own undo step).
        if (iom->patchUndo() != nullptr)
            iom->patchUndo()->capture(QList<quint32>() << universe,
                                      tr("unpatch universe %1 from %2").arg(universe + 1).arg(was.device));
        // Its own feedback on that port goes with it (never lamps from two universes).
        const InputOutputMap::FeedbackLine fbLine = iom->feedbackLineFor(universe);
        iom->setInputPatch(universe, QString(), QString(), 0);
        OutputPatch *fb = iom->feedbackPatch(universe);
        if (!fbLine.plugin.isEmpty() && fb != nullptr && fb->isPatched() && fb->pluginName() == fbLine.plugin
            && fb->output() == fbLine.line)
            iom->setOutputPatch(universe, KOutputNone, QString(), 0, true);
    }
    else if (Universe *uni = iom->universe(universe))
    {
        // A board not here: its kept input (and feedback) patch.
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            if (op.tag == Universe::InputPatchTag || op.tag == Universe::FeedbackPatchTag)
            {
                was.kept << op;
                if (op.tag == Universe::InputPatchTag && was.device.isEmpty())
                    was.device = op.uid;
            }
        uni->clearOfflinePatches(Universe::InputPatchTag);
        uni->clearOfflinePatches(Universe::FeedbackPatchTag);
        emit iom->offlinePatchesChanged();
    }
    m_unpatched = was;
    m_doc->setModified();
    refresh();
    return true;
}

bool ControlSurfaceBoards::undoUnpatchShared()
{
    const Unpatched was = m_unpatched;
    if (was.universe == UINT_MAX)
        return false;
    m_unpatched = Unpatched();
    InputOutputMap *iom = m_doc->inputOutputMap();
    PatchUndo *pu = iom->patchUndo();
    if (was.live)
    {
        const QString summary = tr("unpatch universe %1 from %2").arg(was.universe + 1).arg(was.device);
        if (pu != nullptr && pu->canUndo() && pu->summary() == summary)
            pu->undo();
        else
            iom->setInputPatch(was.universe, was.plugin, QString(), was.line, was.profile);
    }
    else if (Universe *uni = iom->universe(was.universe))
    {
        for (const Universe::OfflinePatch &op : was.kept)
            uni->addOfflinePatch(op);
        emit iom->offlinePatchesChanged();
    }
    m_doc->setModified();
    refresh();
    return true;
}

void ControlSurfaceBoards::setUpRow(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    const Row r = m_rows.at(row);
    SurfaceAutoPatch *ap = autoPatchOf(m_doc);
    if (ap == nullptr || !r.board.plugged)
        return;
    const QString picked = r.layout->currentData().toString();
    if (r.board.universe == UINT_MAX)
    {
        QLCIOPlugin *plugin = m_doc->ioPluginCache() != nullptr ? m_doc->ioPluginCache()->plugin(r.board.plugin) : nullptr;
        if (r.board.unknown)
        {
            if (picked.isEmpty())
                return;
            ap->useAs(plugin, r.board.device, picked);     // and this computer remembers the answer
        }
        else
            ap->setUp(plugin, r.board.device, picked);
    }
    else if (picked != r.board.current)
        ap->setProfile(r.board.universe, picked);
    else if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->sendToBoardAgain(r.board.universe, tr("asked from Control Surfaces"));
    refresh();
}

void ControlSurfaceBoards::removeRow(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    SurfaceAutoPatch *ap = autoPatchOf(m_doc);
    const Board b = m_rows.at(row).board;
    if (ap != nullptr && !b.plugged && b.universe != UINT_MAX)
        ap->removeFromShow(b.universe);
    refresh();
}

void ControlSurfaceBoards::neverRow(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    const Board b = m_rows.at(row).board;
    SurfaceAutoPatch::setDeclined(b.device, !b.declined);
    refresh();
}

int ControlSurfaceBoards::useTypeRoles(Doc *doc, quint32 universe, QWidget *parent, QStringList *notes)
{
    DeskRecord *desk = doc != nullptr ? doc->deskRecord() : nullptr;
    if (desk == nullptr)
        return 0;
    // What the show has on each offered control: a trigger, a Virtual Console widget, its Grand Master input.
    // The one "taken" lookup (Move's and a first set-up's); the Control Map's triggers the desk checks itself.
    QSet<quint32> taken;
    QList<quint32> channels;
    for (const SurfaceLayout::Role &r : desk->offeredTypeRoles(universe))
        channels << r.channel;
    const QHash<quint32, QString> on = ConsoleJobsOffer::listenersOn(doc, universe, channels);
    for (auto it = on.constBegin(); it != on.constEnd(); ++it)
    {
        taken.insert(it.key());
        if (notes != nullptr)
            *notes << tr("%1: %2").arg(ControlOwners::controlName(doc, universe, it.key()), it.value());
    }
    if (desk->isLocked())
    {
        const QString why = tr("Enter the show's PIN to change this computer's desk.");
        if (!ShowSettingsDialog::askForPin(parent, doc->operateSettings()->pinHash(), why))
            return 0;
        desk->setUnlocked(true);
    }
    const int n = int(desk->useTypeRoles(universe, taken, notes).size());
    desk->relock();
    return n;
}
