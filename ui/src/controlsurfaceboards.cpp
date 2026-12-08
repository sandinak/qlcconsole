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
#include <QListWidget>
#include <QStackedWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QPointer>
#include <QSet>
#include <QPushButton>
#include <QTimer>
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
        b.state = tr("OK");
        const QString daw = ss != nullptr ? ss->dawWarning(u) : QString();
        if (!daw.isEmpty())
        {
            b.warns = true;
            b.status = tr("Connected. Check: %1").arg(daw);
            b.state = tr("Check");
        }
        b.profileMissing = !b.current.isEmpty() && iom->profile(b.current) == nullptr;
        if (b.profileMissing)
            b.state = tr("Profile Missing");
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
            out << b;
        }
    if (ap != nullptr)
    {
        QList<quint32> offline = ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed);
        offline << ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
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
                Board b;
                b.universe = u;
                b.plugged = false;
                b.device = op.uid;
                b.plugin = op.plugin;
                b.current = op.profile;
                b.name = shortNameOf(op.profile, op.uid);
                b.declined = SurfaceAutoPatch::isDeclined(b.device);
                layoutsOf(b);
                b.status = tr("Not Connected");
                b.state = tr("Not Connected");
                b.warns = true;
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
                b.state = b.profileMissing ? tr("Profile Missing") : tr("OK");
            }
            else
            {
                b.plugged = false;
                b.device = kept.uid;
                b.plugin = kept.plugin;
                b.status = tr("In This Show, Not Connected");
                b.state = tr("Not Connected");
                b.warns = true;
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
        b.state = tr("Not Set Up");
        out << b;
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
                b.state = tr("OK");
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
            b.state = tr("Not Connected");
            b.patch = tr("Not connected");
            out << b;
        }
    }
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
        const QString profile = b.current.isEmpty() ? tr("no profile") : b.current;
        b.patch = b.universe == UINT_MAX ? tr("%1 · %2 · no universe yet").arg(plugin, b.device)
                                         : tr("%1 · %2 · universe %3 · %4").arg(plugin, b.device).arg(b.universe + 1).arg(profile);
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
    QLabel *intro = new QLabel(tr("The control surfaces this computer has found, plugged in or not. Pick a "
                                  "board: its layout, what each control does, its lamps and log are on the "
                                  "right, as the footer's Surfaces chip shows them. Game controllers come "
                                  "after the boards: their jobs, and a live test of every control."), this);
    intro->setObjectName(QStringLiteral("controlSurfaceBoardsIntro"));
    intro->setWordWrap(true);
    outer->addWidget(intro);
    m_empty = new QLabel(tr("No control surface or game controller found yet. Plug one in or switch it "
                            "on: a board this computer knows is listed here and offered a set-up; a game "
                            "controller is listed with its jobs."), this);
    m_empty->setObjectName(QStringLiteral("controlSurfaceBoardsEmpty"));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
    /* What's configured (his bench, build 5765: "I'd have expected a list
       somewhere with what is configured and how it's patched"): one line a
       board, what the show and this computer give it, and the fix. */
    m_overviewBox = new QWidget(this);
    m_overviewBox->setObjectName(QStringLiteral("controlSurfaceOverviewBox"));
    QVBoxLayout *ov = new QVBoxLayout(m_overviewBox);
    ov->setContentsMargins(0, 0, 0, 6);
    QLabel *ovTitle = new QLabel(tr("<b>What's configured</b> -- each board this show or this computer has, "
                                    "how it is patched and what it does. Pick a line to see the board below."),
                                 m_overviewBox);
    ovTitle->setObjectName(QStringLiteral("controlSurfaceOverviewTitle"));
    ovTitle->setWordWrap(true);
    ov->addWidget(ovTitle);
    m_overview = new QTableWidget(0, OverviewColumns, m_overviewBox);
    m_overview->setObjectName(QStringLiteral("controlSurfaceOverview"));
    m_overview->setAccessibleName(tr("What's configured"));
    m_overview->setHorizontalHeaderLabels({ tr("Board"), tr("Connected"), tr("Patched"), tr("Show's Jobs"),
                                            tr("This Computer's Jobs"), tr("Status"), QString() });
    m_overview->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_overview->setSelectionMode(QAbstractItemView::SingleSelection);
    m_overview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_overview->verticalHeader()->hide();
    m_overview->setWordWrap(true);
    m_overview->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (int col = 0; col < OverviewColumns; ++col)
        m_overview->horizontalHeader()->setSectionResizeMode(col, col == OverviewConnected || col == OverviewStatus
                                                                      || col == OverviewFix ? QHeaderView::ResizeToContents
                                                                                            : QHeaderView::Stretch);
    ov->addWidget(m_overview);
    outer->addWidget(m_overviewBox);
    // Its columns share the width: a line wraps, and its row grows to fit.
    connect(m_overview->horizontalHeader(), &QHeaderView::sectionResized, this, [this]() { fitOverview(); });
    // A line picks its board (the list follows; the list's pick never comes back here).
    connect(m_overview, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        if (m_syncing || row < 0 || row >= m_list->count() || m_list->currentRow() == row)
            return;
        m_list->setCurrentRow(row);         // its handler holds the guard
    });
    m_body = new QWidget(this);
    QHBoxLayout *cols = new QHBoxLayout(m_body);
    cols->setContentsMargins(0, 0, 0, 0);
    m_list = new QListWidget(m_body);
    m_list->setObjectName(QStringLiteral("controlSurfaceBoardList"));
    m_list->setAccessibleName(tr("Boards"));
    m_list->setFixedWidth(210);
    m_list->setWordWrap(true);
    m_list->setTextElideMode(Qt::ElideNone);
    cols->addWidget(m_list);
    QVBoxLayout *right = new QVBoxLayout();
    right->setContentsMargins(0, 0, 0, 0);
    m_right = right;
    m_stack = new QStackedWidget(m_body);
    m_stack->setObjectName(QStringLiteral("controlSurfaceBoardPages"));
    right->addWidget(m_stack, 0);
    // A game controller's test, under its page while it is on.
    m_testBox = new QWidget(m_body);
    m_testBox->setObjectName(QStringLiteral("controlSurfaceControllerTestBox"));
    QVBoxLayout *testLay = new QVBoxLayout(m_testBox);
    testLay->setContentsMargins(0, 0, 0, 0);
    m_testBox->hide();
    // The tab scrolls: the test keeps room for its picture and list in a small window.
    m_testBox->setMinimumHeight(fontMetrics().height() * 44);
    right->addWidget(m_testBox, 1);
    cols->addLayout(right, 1);
    outer->addWidget(m_body, 100);
    outer->addStretch(1);      // with no board, the two lines stay together at the top
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        /* The page switch moves the keyboard focus off the old page, and it
           can land on a Fix button of What's configured, which makes that
           button's line current there: it must not pick that line back in
           the list while this pick is under way (the list said P1-M over
           the APC mini's page). The window hiding the map for this board
           does the same, so announce() is inside too. */
        const bool was = m_syncing;
        m_syncing = true;
        if (row >= 0 && row < m_stack->count())
            m_stack->setCurrentIndex(row);
        announce();
        if (row >= 0 && row < m_overview->rowCount() && m_overview->currentRow() != row)
            m_overview->setCurrentCell(row, OverviewBoard);
        m_syncing = was;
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
    return m_list->currentRow();
}

bool ControlSurfaceBoards::selectUniverse(quint32 universe)
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (!m_rows.at(i).board.pad && m_rows.at(i).board.universe == universe)
        {
            m_list->setCurrentRow(i);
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
    const int row = m_list->currentRow();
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
            m_list->setCurrentRow(i);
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
    const int row = m_list->currentRow();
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
    const int was = m_list->currentRow();
    const QString keep = was >= 0 && was < m_rows.size() ? keyOf(m_rows.at(was).board) : QString();
    {
        QSignalBlocker block(m_list);
        m_list->clear();
    }
    for (const Row &r : std::as_const(m_rows))
    {
        // Not deleted here: this may run from one of the row's own buttons.
        m_stack->removeWidget(r.page);
        r.page->hide();
        r.page->deleteLater();
    }
    m_rows.clear();
    const QList<Board> boards = boardsOf(m_doc);
    m_empty->setVisible(boards.isEmpty());
    m_body->setVisible(!boards.isEmpty());
    m_overviewBox->setVisible(!boards.isEmpty());
    int pick = 0;
    for (int i = 0; i < boards.size(); ++i)
    {
        const Board &b = boards.at(i);
        Row r;
        r.board = b;
        const QString glyph = b.warns ? QStringLiteral("⚠ ") : QString();
        r.page = new QWidget(m_stack);
        r.page->setObjectName(QStringLiteral("controlSurfaceBoardPage"));
        if (b.pad)
        {
            buildPadPage(r);
            m_stack->addWidget(r.page);
            QListWidgetItem *item = new QListWidgetItem(b.name + QLatin1Char('\n') + b.status, m_list);
            item->setToolTip(b.plugged ? b.device : ControllerJobs::describe(b.identity));
            if (keyOf(b) == keep)
                pick = i;
            m_rows << r;
            continue;
        }
        QGridLayout *grid = new QGridLayout(r.page);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setColumnStretch(3, 1);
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
        grid->addWidget(r.status, 0, 1, 1, 4);
        grid->addWidget(layoutWord, 1, 0);
        FlowLayout *buttons = new FlowLayout(0, 6, 4);
        buttons->addWidget(r.layout);
        buttons->addWidget(r.setUp);
        buttons->addWidget(r.remove);
        buttons->addWidget(r.never);
        // Not here: where its patch is fixed (plug it in, or the port it is on).
        if (!b.plugged && b.universe != UINT_MAX)
        {
            r.patch = new QPushButton(tr("Patch It…"), r.page);
            r.patch->setObjectName(QStringLiteral("controlSurfaceBoardPatch"));
            r.patch->setToolTip(tr("Connections, on universe %1's input: plug the board in (it is set up again "
                                   "by itself), or patch the universe to the port it is on.").arg(b.universe + 1));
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
        grid->addLayout(buttons, 1, 1, 1, 4);
        /* No map drawn of it (not connected, or no layout for it): what
           the show maps on it, in words, and this computer's jobs. */
        if (b.universe != UINT_MAX && (!b.plugged || b.inShowOnly))
        {
            QStringList lines;
            lines << tr("<b>What this show maps on it:</b> %1")
                         .arg(b.showJobs.isEmpty() ? tr("nothing") : b.showJobs.toHtmlEscaped());
            const int shown = int(qMin(b.mapped.size(), qsizetype(12)));
            for (int m = 0; m < shown; ++m)
                lines << QStringLiteral("&nbsp;&nbsp;") + b.mapped.at(m).toHtmlEscaped();
            if (b.mapped.size() > shown)
                lines << tr("&nbsp;&nbsp;and %1 more (the Control Map tab)").arg(int(b.mapped.size()) - shown);
            lines << tr("<b>This computer:</b> %1")
                         .arg(b.computerJobs.isEmpty() ? tr("no desk roles on it") : b.computerJobs.toHtmlEscaped());
            r.mapped = new QLabel(lines.join(QStringLiteral("<br>")), r.page);
            r.mapped->setObjectName(QStringLiteral("controlSurfaceBoardMapped"));
            r.mapped->setTextFormat(Qt::RichText);
            r.mapped->setWordWrap(true);
            r.mapped->setTextInteractionFlags(Qt::TextSelectableByMouse);
            grid->addWidget(r.mapped, 2, 0, 1, 5);
        }
        connect(r.setUp, &QPushButton::clicked, this, [this, i]() { setUpRow(i); });
        connect(r.remove, &QPushButton::clicked, this, [this, i]() { removeRow(i); });
        connect(r.never, &QPushButton::clicked, this, [this, i]() { neverRow(i); });
        m_stack->addWidget(r.page);
        QListWidgetItem *item = new QListWidgetItem(glyph + b.name + QLatin1Char('\n') + b.status, m_list);
        item->setToolTip(b.universe != UINT_MAX ? tr("%1 (universe %2)").arg(b.device).arg(b.universe + 1) : b.device);
        if (keyOf(b) == keep)
            pick = i;
        m_rows << r;
    }
    refreshJobs();
    fillOverview();
    if (!boards.isEmpty())
    {
        QSignalBlocker block(m_list);
        m_list->setCurrentRow(pick);
        m_stack->setCurrentIndex(pick);
        const bool was = m_syncing;
        m_syncing = true;
        m_overview->setCurrentCell(pick, OverviewBoard);
        m_syncing = was;
    }
    announce();
}

void ControlSurfaceBoards::fillOverview()
{
    const QSignalBlocker block(m_overview);
    m_overview->setRowCount(0);         // its Fix buttons go (later: one may be the button pressed)
    m_overview->setRowCount(int(m_rows.size()));
    for (int i = 0; i < m_rows.size(); ++i)
    {
        const Board &b = m_rows.at(i).board;
        auto cell = [this, i](int col, const QString &text, const QString &tip = QString()) {
            QTableWidgetItem *item = new QTableWidgetItem(text);
            item->setToolTip(tip.isEmpty() ? text : tip);
            m_overview->setItem(i, col, item);
        };
        cell(OverviewBoard, (b.warns ? QStringLiteral("⚠ ") : QString()) + b.name, b.status);
        cell(OverviewConnected, b.plugged ? tr("Yes") : tr("No"));
        cell(OverviewPatch, b.patch);
        cell(OverviewShowJobs, b.pad ? tr("Not the show's (this computer's)")
                                     : b.showJobs.isEmpty() ? tr("None") : b.showJobs);
        cell(OverviewComputerJobs, b.computerJobs.isEmpty() ? tr("None") : b.computerJobs);
        cell(OverviewStatus, b.state, b.status);
        // The fix, where it is: the row's own Set Up, or Connections on its input.
        QPushButton *fix = nullptr;
        if (!b.pad && b.universe == UINT_MAX && b.plugged && !b.layouts.isEmpty())
        {
            fix = new QPushButton(tr("Set Up"), m_overview);
            fix->setToolTip(tr("Patch it with the layout picked on its page."));
            const QString key = keyOf(b);
            connect(fix, &QPushButton::clicked, this, [this, key]() {
                // After the click: the set-up reads the list again, and this button with it.
                QTimer::singleShot(0, this, [this, key]() {
                    for (int r = 0; r < m_rows.size(); ++r)
                        if (keyOf(m_rows.at(r).board) == key)
                        {
                            m_list->setCurrentRow(r);
                            setUpRow(r);
                            return;
                        }
                });
            });
        }
        else if (!b.pad && b.universe != UINT_MAX && (!b.plugged || b.profileMissing))
        {
            fix = new QPushButton(tr("Patch It…"), m_overview);
            fix->setToolTip(b.profileMissing
                ? tr("Connections, on universe %1's input: give it a profile this computer has.").arg(b.universe + 1)
                : tr("Connections, on universe %1's input: plug the board in, or patch the universe to the port it is on.")
                      .arg(b.universe + 1));
            const quint32 u = b.universe;
            connect(fix, &QPushButton::clicked, this, [this, u]() { emit patchRequested(u); });
        }
        if (fix != nullptr)
        {
            fix->setObjectName(QStringLiteral("controlSurfaceOverviewFix%1").arg(i));
            m_overview->setCellWidget(i, OverviewFix, fix);
        }
    }
    fitOverview();
}

void ControlSurfaceBoards::fitOverview()
{
    m_overview->resizeRowsToContents();
    // As tall as its lines (a few; more scroll), never a box of blank rows.
    int h = m_overview->horizontalHeader()->sizeHint().height() + 2 * m_overview->frameWidth();
    for (int i = 0; i < m_overview->rowCount() && i < 6; ++i)
        h += m_overview->rowHeight(i);
    m_overview->setFixedHeight(h);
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
