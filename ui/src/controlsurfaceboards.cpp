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
#include <QRegularExpression>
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
        const QString daw = ss != nullptr ? ss->dawWarning(u) : QString();
        if (!daw.isEmpty())
        {
            b.warns = true;
            b.status = tr("Connected. Check: %1").arg(daw);
        }
        b.profileMissing = !b.current.isEmpty() && iom->profile(b.current) == nullptr;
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
            b.status = tr("Connected, no map drawn");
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
                b.status = tr("Not connected");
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
                b.status = tr("Connected, no map drawn");
                b.profileMissing = !profile.isEmpty() && iom->profile(profile) == nullptr;
            }
            else
            {
                b.plugged = false;
                b.device = kept.uid;
                b.plugin = kept.plugin;
                b.status = tr("Not connected");
                b.warns = true;
            }
            b.name = profile.isEmpty() ? b.device : shortNameOf(profile, b.device);
            b.declined = SurfaceAutoPatch::isDeclined(b.device);
            layoutsOf(b);
            out << b;
        }
    }
    // Known boards plugged in that no universe has yet.
    for (const ControlSurfacesPanel::FreeDevice &d : ControlSurfacesPanel::freeDevices(doc))
    {
        if (d.pad || d.profile.isEmpty())
            continue;
        Board b;
        b.plugged = true;
        b.device = d.name;
        b.plugin = d.plugin != nullptr ? d.plugin->name() : QString();
        b.name = shortNameOf(d.profile, d.name);
        b.declined = SurfaceAutoPatch::isDeclined(d.name);
        layoutsOf(b);
        b.status = b.declined ? tr("Connected, never set up by itself") : tr("Connected, not set up");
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
                b.status = tr("Game controller, connected");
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
            b.status = tr("Game controller, not connected");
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
            b.computerJobCount = int(names.size());
            continue;
        }
        const QString plugin = b.plugin.isEmpty() ? tr("no plugin") : b.plugin;
        const QString profile = b.current.isEmpty() ? tr("no profile") : b.current;
        b.patch = b.universe == UINT_MAX ? tr("%1 · %2 · no universe yet").arg(plugin, b.device)
                                         : tr("%1 · %2 · universe %3 · %4").arg(plugin, b.device).arg(b.universe + 1).arg(profile);
        if (b.universe != UINT_MAX)
        {
            b.showJobs = showJobsOf(doc, b.universe, b.current, &b.showJobCount);
            b.computerJobs = computerJobsOf(doc, b.universe, &b.computerJobCount);
            b.mapped = mappedOf(doc, b.universe);
        }
    }
    /* The list says a board by its short name; its serial or address is
       its tooltip. Two of one model keep theirs, to be told apart. */
    QHash<QString, int> names;
    for (const Board &b : std::as_const(out))
        if (!b.pad)
            names[shortName(b.name)] += 1;
    for (Board &b : out)
        if (!b.pad && names.value(shortName(b.name)) == 1)
            b.name = shortName(b.name);
    return out;
}

QString ControlSurfaceBoards::shortName(const QString &name)
{
    // "DualSense Wireless Controller (4C:B9:50:A9:F7:91)", "Board (0x1A2B3C4D)": the serial goes.
    static const QRegularExpression serial(QStringLiteral("\\s*\\((0x)?[0-9A-Fa-f]{2}[0-9A-Fa-f:._-]{6,}\\)\\s*$"));
    QString out = name;
    out.remove(serial);
    return out.isEmpty() ? name : out;
}

QString ControlSurfaceBoards::statusText(const Board &b)
{
    if (!b.plugged)
        return tr("Not connected");
    return b.warns ? tr("Connected ⚠") : tr("Connected");
}

QString ControlSurfaceBoards::patchedText(const Board &b)
{
    if (b.pad)
        return tr("Game controller");
    if (b.universe == UINT_MAX)
        return tr("Not patched");
    return b.profileMissing ? tr("Universe %1 ⚠ profile missing").arg(b.universe + 1)
                            : tr("Universe %1").arg(b.universe + 1);
}

QString ControlSurfaceBoards::jobsText(const Board &b)
{
    QStringList parts;
    if (b.showJobCount > 0)
        parts << tr("%1 in this show").arg(b.showJobCount);
    if (b.computerJobCount > 0)
        parts << tr("%1 on this computer").arg(b.computerJobCount);
    return parts.isEmpty() ? tr("None") : parts.join(QStringLiteral(" · "));
}

QString ControlSurfaceBoards::showJobsOf(Doc *doc, quint32 universe, const QString &profile, int *count)
{
    QStringList out;
    if (count != nullptr)
        *count = 0;
    ControlMap *cm = doc->controlMap();
    if (cm == nullptr)
        return QString();
    int n = 0;
    int triggers = 0;
    for (const ControlMap::Binding &b : cm->bindings())
        triggers += b.universe == universe ? 1 : 0;
    if (triggers > 0)
        out << (triggers == 1 ? tr("1 trigger") : tr("%1 triggers").arg(triggers));
    n += triggers;
    if (EncoderBank *enc = cm->encoderBank())
        if (enc->device().universe == universe && enc->device().encoders >= 0)
        {
            out << tr("the Encoder bank");
            ++n;
        }
    if (!profile.isEmpty() && cm->surfacePages() != nullptr && !cm->surfacePages()->showSet(profile).isEmpty())
    {
        out << tr("a page set");
        ++n;
    }
    if (count != nullptr)
        *count = n;
    return out.join(QStringLiteral(", "));
}

QString ControlSurfaceBoards::computerJobsOf(Doc *doc, quint32 universe, int *count)
{
    QStringList out;
    if (DeskRecord *desk = doc->deskRecord())
        for (DeskRecord::Role r : desk->rolesOn(universe))
            out << DeskRecord::roleName(r);
    if (count != nullptr)
        *count = int(out.size());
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

namespace
{
/* A secondary act (Remove, Never Set Up by Itself): a small text button,
   not one the size of the main acts beside it. */
QPushButton *textButton(const QString &text, QWidget *parent)
{
    QPushButton *b = new QPushButton(text, parent);
    b->setFlat(true);
    b->setCursor(Qt::PointingHandCursor);
    QFont f = b->font();
    f.setPointSizeF(f.pointSizeF() > 0 ? f.pointSizeF() * 0.9 : f.pointSizeF());
    b->setFont(f);
    return b;
}

/* A row's label in the page's left column, right-aligned to its value. */
QLabel *rowLabel(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setAlignment(Qt::AlignRight | Qt::AlignTop);
    return l;
}

/* A row's value: words that wrap, and links that open another tab. */
QLabel *rowValue(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setTextFormat(Qt::RichText);
    l->setTextInteractionFlags(Qt::TextBrowserInteraction);
    l->setOpenExternalLinks(false);
    return l;
}

QString linkTo(int tab, const QString &text)
{
    return QStringLiteral("<a href=\"tab:%1\">%2</a>").arg(tab).arg(text.toHtmlEscaped());
}
}

ControlSurfaceBoards::ControlSurfaceBoards(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("controlSurfaceBoards"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-control-surfaces-window"));
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 6, 0, 0);
    QLabel *intro = new QLabel(tr("Boards and game controllers this computer or this show knows. "
                                  "Pick one to set it up."), this);
    intro->setObjectName(QStringLiteral("controlSurfaceBoardsIntro"));
    intro->setWordWrap(true);
    outer->addWidget(intro);
    m_empty = new QLabel(tr("No board or game controller yet. Plug one in or switch it on, and it is "
                            "listed here."), this);
    m_empty->setObjectName(QStringLiteral("controlSurfaceBoardsEmpty"));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
    m_body = new QWidget(this);
    QVBoxLayout *body = new QVBoxLayout(m_body);
    body->setContentsMargins(0, 0, 0, 0);
    /* The one list (his bench, build aae500e0c: the board was listed twice,
       its status four times): a line a board, its facts in words. */
    m_list = new QTableWidget(0, Columns, m_body);
    m_list->setObjectName(QStringLiteral("controlSurfaceBoardList"));
    m_list->setAccessibleName(tr("Boards"));
    m_list->setHorizontalHeaderLabels({ tr("Board"), tr("Status"), tr("Patched to"), tr("Jobs") });
    m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->verticalHeader()->hide();
    m_list->setWordWrap(false);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_list->horizontalHeader()->setSectionResizeMode(BoardColumn, QHeaderView::Stretch);
    for (int col = StatusColumn; col < Columns; ++col)
        m_list->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    body->addWidget(m_list);
    QVBoxLayout *right = new QVBoxLayout();
    right->setContentsMargins(0, 6, 0, 0);
    m_right = right;
    m_stack = new QStackedWidget(m_body);
    m_stack->setObjectName(QStringLiteral("controlSurfaceBoardPages"));
    // Never taller than the page shown: the spare height goes to the map under it.
    m_stack->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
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
    body->addLayout(right, 1);
    outer->addWidget(m_body, 100);
    outer->addStretch(1);      // with no board, the two lines stay together at the top
    connect(m_list, &QTableWidget::currentCellChanged, this, [this](int row, int, int previous, int) {
        if (row == previous)
            return;
        if (row >= 0 && row < m_stack->count())
            showPage(row);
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

void ControlSurfaceBoards::setCurrentRow(int row)
{
    if (row >= 0 && row < m_list->rowCount())
        m_list->setCurrentCell(row, BoardColumn);
}

bool ControlSurfaceBoards::selectUniverse(quint32 universe)
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (!m_rows.at(i).board.pad && m_rows.at(i).board.universe == universe)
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

void ControlSurfaceBoards::buildHeading(Row &r, QGridLayout *grid, const QString &tip)
{
    const Board &b = r.board;
    QWidget *head = new QWidget(r.page);
    QHBoxLayout *hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 4);
    r.name = new QLabel(QStringLiteral("<b>%1</b>").arg(b.name.toHtmlEscaped()), head);
    r.name->setObjectName(QStringLiteral("controlSurfaceBoardName"));
    r.name->setToolTip(tip);
    QFont big = r.name->font();
    big.setPointSizeF(big.pointSizeF() > 0 ? big.pointSizeF() * 1.15 : big.pointSizeF());
    r.name->setFont(big);
    r.status = new QLabel((b.warns ? QStringLiteral("⚠ ") : QString()) + b.status, head);
    r.status->setObjectName(QStringLiteral("controlSurfaceBoardStatus"));
    r.status->setWordWrap(true);
    hl->addWidget(r.name);
    hl->addWidget(r.status, 1);
    grid->addWidget(head, 0, 0, 1, 2);
}

void ControlSurfaceBoards::buildBoardPage(Row &r, int index)
{
    const Board &b = r.board;
    QGridLayout *grid = new QGridLayout(r.page);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(10);
    grid->setColumnStretch(1, 1);
    buildHeading(r, grid, b.universe != UINT_MAX ? tr("%1 (universe %2)").arg(b.device).arg(b.universe + 1) : b.device);

    // Layout: the menu, Set Up, and why Set Up is off when it is.
    r.layout = new QComboBox(r.page);
    r.layout->setObjectName(QStringLiteral("controlSurfaceBoardLayout"));
    r.layout->setAccessibleName(tr("Layout of %1").arg(b.name));
    r.layout->setSizeAdjustPolicy(QComboBox::AdjustToContents);     // "(Default)" is never cut off
    for (const QString &l : b.layouts)
    {
        r.layout->addItem(l == b.defaultLayout ? tr("%1 (Default)").arg(l) : l, l);
        if (l == (b.current.isEmpty() ? b.defaultLayout : b.current))
            r.layout->setCurrentIndex(r.layout->count() - 1);
    }
    if (b.layouts.isEmpty())
        r.layout->addItem(tr("None for this board"));
    r.layout->setEnabled(!b.layouts.isEmpty());
    r.setUp = new QPushButton(tr("Set Up"), r.page);
    r.setUp->setObjectName(QStringLiteral("controlSurfaceBoardSetUp"));
    r.setUp->setEnabled(b.plugged && !b.layouts.isEmpty());
    r.setUp->setToolTip(!b.plugged ? tr("Plug it in to set it up.")
                        : b.universe == UINT_MAX ? tr("Patch it with the layout picked.")
                                                 : tr("Give it the layout picked (or send its set-up to the board again)."));
    r.setUpWhy = new QLabel(!b.plugged ? tr("Plug it in to set it up.")
                            : b.layouts.isEmpty() ? tr("No layout fits this board yet.") : QString(), r.page);
    r.setUpWhy->setObjectName(QStringLiteral("controlSurfaceBoardSetUpWhy"));
    r.setUpWhy->setWordWrap(true);
    r.setUpWhy->setEnabled(false);       // drawn as a hint, in the style's own muted colour
    r.setUpWhy->setVisible(!r.setUp->isEnabled() && !r.setUpWhy->text().isEmpty());
    QLabel *layoutWord = rowLabel(tr("Layout:"), r.page);
    layoutWord->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layoutWord->setBuddy(r.layout);
    QHBoxLayout *layoutRow = new QHBoxLayout;
    layoutRow->setSpacing(6);
    layoutRow->addWidget(r.layout);
    layoutRow->addWidget(r.setUp);
    layoutRow->addWidget(r.setUpWhy);
    layoutRow->addStretch(1);
    grid->addWidget(layoutWord, 1, 0);
    grid->addLayout(layoutRow, 1, 1);

    // Patched to: its universe, and Patch It… where the fix is in Connections.
    r.patched = new QLabel(patchedText(b), r.page);
    r.patched->setObjectName(QStringLiteral("controlSurfaceBoardPatched"));
    r.patched->setToolTip(b.patch);
    QHBoxLayout *patchRow = new QHBoxLayout;
    patchRow->setSpacing(6);
    patchRow->addWidget(r.patched);
    if (b.universe != UINT_MAX && (!b.plugged || b.profileMissing))
    {
        r.patch = new QPushButton(tr("Patch It…"), r.page);
        r.patch->setObjectName(QStringLiteral("controlSurfaceBoardPatch"));
        r.patch->setToolTip(b.profileMissing && b.plugged
            ? tr("Connections, on universe %1's input: give it a profile this computer has.").arg(b.universe + 1)
            : tr("Connections, on universe %1's input: plug the board in (it is set up again "
                 "by itself), or patch the universe to the port it is on.").arg(b.universe + 1));
        const quint32 u = b.universe;
        connect(r.patch, &QPushButton::clicked, this, [this, u]() { emit patchRequested(u); });
        patchRow->addWidget(r.patch);
    }
    else if (b.universe == UINT_MAX)
    {
        QLabel *how = new QLabel(tr("Set Up patches it."), r.page);
        how->setEnabled(false);
        patchRow->addWidget(how);
    }
    patchRow->addStretch(1);
    grid->addWidget(rowLabel(tr("Patched to:"), r.page), 2, 0, Qt::AlignVCenter);
    grid->addLayout(patchRow, 2, 1);

    // In this show: what the Control Map has on it (each trigger, with no map drawn to show it).
    if (b.universe != UINT_MAX)
    {
        QStringList lines;
        lines << tr("%1 · %2 · %3")
                     .arg(b.showJobs.isEmpty() ? tr("nothing mapped") : b.showJobs.toHtmlEscaped(),
                          linkTo(1, tr("Control Map")), linkTo(2, tr("Triggers and Jobs")));
        if (!b.plugged || b.inShowOnly)
        {
            const int shown = int(qMin(b.mapped.size(), qsizetype(12)));
            for (int m = 0; m < shown; ++m)
                lines << b.mapped.at(m).toHtmlEscaped();
            if (b.mapped.size() > shown)
                lines << tr("and %1 more").arg(int(b.mapped.size()) - shown);
        }
        r.mapped = rowValue(lines.join(QStringLiteral("<br>")), r.page);
        r.mapped->setObjectName(QStringLiteral("controlSurfaceBoardMapped"));
        connect(r.mapped, &QLabel::linkActivated, this, [this](const QString &link) {
            emit tabRequested(link.section(QLatin1Char(':'), 1).toInt());
        });
        grid->addWidget(rowLabel(tr("In this show:"), r.page), 3, 0);
        grid->addWidget(r.mapped, 3, 1);

        // On this computer: its desk roles, and a board's own roles offered (Surfaces S3a).
        r.computer = rowValue(tr("%1 · %2").arg(b.computerJobs.isEmpty() ? tr("no desk roles")
                                                                          : b.computerJobs.toHtmlEscaped(),
                                                 linkTo(4, tr("Desk Roles"))), r.page);
        r.computer->setObjectName(QStringLiteral("controlSurfaceBoardComputer"));
        connect(r.computer, &QLabel::linkActivated, this, [this](const QString &link) {
            emit tabRequested(link.section(QLatin1Char(':'), 1).toInt());
        });
        QHBoxLayout *mine = new QHBoxLayout;
        mine->setSpacing(6);
        mine->addWidget(r.computer, 1);
        /* A board with no drawing (the APC mini mk1, a fader box): its type's
           GO, Back and Grand Master are offered here, never taken by themselves
           on a connect (Surfaces S3a). */
        if (b.plugged && m_doc->deskRecord() != nullptr && !m_doc->deskRecord()->offeredTypeRoles(b.universe).isEmpty())
        {
            r.typeRoles = new QPushButton(tr("Use Its Desk Roles…"), r.page);
            r.typeRoles->setObjectName(QStringLiteral("controlSurfaceBoardTypeRoles"));
            r.typeRoles->setToolTip(tr("Make this board's own GO, Back and Grand Master (as its profile names them) "
                                       "this computer's. A control the show uses is left to it and named. STOP is "
                                       "learned in Desk Roles."));
            r.typeRoles->setEnabled(m_doc->mode() != Doc::Operate);
            mine->addWidget(r.typeRoles);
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
        grid->addWidget(rowLabel(tr("On this computer:"), r.page), 4, 0, Qt::AlignVCenter);
        grid->addLayout(mine, 4, 1);
    }

    // The secondary acts, small: never the size of Set Up.
    r.remove = textButton(tr("Remove from Show"), r.page);
    r.remove->setObjectName(QStringLiteral("controlSurfaceBoardRemove"));
    r.remove->setEnabled(!b.plugged && b.universe != UINT_MAX);
    r.remove->setToolTip(!b.plugged ? tr("Take this unplugged board out of the show. Undo is offered.")
                         : b.universe == UINT_MAX ? tr("This board is not in this show yet: there is nothing to remove.")
                                                  : tr("Off while it is plugged in: unplug the board to remove it from this show."));
    r.never = textButton(b.declined ? tr("Set Up by Itself Again") : tr("Never Set Up by Itself"), r.page);
    r.never->setObjectName(QStringLiteral("controlSurfaceBoardNever"));
    r.never->setToolTip(b.declined ? tr("Let this computer set this board up by itself again when it is plugged in.")
                                   : tr("Never set this board up by itself on this computer. Set Up here still does it."));
    QHBoxLayout *more = new QHBoxLayout;
    more->setContentsMargins(0, 4, 0, 0);
    more->setSpacing(12);
    more->addWidget(r.remove);
    more->addWidget(r.never);
    more->addStretch(1);
    grid->addLayout(more, 5, 1);
    grid->setRowStretch(6, 1);       // the rows stay together at the top

    connect(r.setUp, &QPushButton::clicked, this, [this, index]() { setUpRow(index); });
    connect(r.remove, &QPushButton::clicked, this, [this, index]() { removeRow(index); });
    connect(r.never, &QPushButton::clicked, this, [this, index]() { neverRow(index); });
}

void ControlSurfaceBoards::buildPadPage(Row &r)
{
    const Board &b = r.board;
    QGridLayout *grid = new QGridLayout(r.page);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(10);
    grid->setColumnStretch(1, 1);
    buildHeading(r, grid, b.plugged ? b.device : ControllerJobs::describe(b.identity));

    /* Its jobs on this computer (docs/design/CONTROLLER_JOBS.md): what it
       is for, saved at once with this computer, not the show. */
    QWidget *jobsRow = new QWidget(r.page);
    jobsRow->setObjectName(QStringLiteral("controlSurfaceControllerJobs"));
    jobsRow->setToolTip(tr("What this controller is for, on this computer (not saved with the "
                           "show). The emergency stop (both bumpers and both triggers) works "
                           "on every controller, whatever its jobs."));
    FlowLayout *jobsLay = new FlowLayout(jobsRow, 0, 12, 4);
    QLabel *jobsWord = rowLabel(tr("Jobs on this computer:"), r.page);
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
    jobsWord->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    jobsWord->setBuddy(r.jobs.value(int(ControllerJobs::RunCues)));
    grid->addWidget(jobsWord, 1, 0);
    grid->addWidget(jobsRow, 1, 1);

    r.knownAs = new QLabel(r.page);
    r.knownAs->setObjectName(QStringLiteral("controlSurfaceControllerKnownAs"));
    r.knownAs->setWordWrap(true);
    r.knownAs->setTextInteractionFlags(Qt::TextSelectableByMouse);
    r.knownAs->setText(ControllerJobs::describe(b.identity));
    r.knownAs->setToolTip(ControllerJobs::isNameOnly(b.identity)
        ? tr("This controller sends no Bluetooth address and its plugin gives no port: another "
             "of its model shares these jobs.")
        : tr("How this controller is told from another of its model. Its jobs follow it."));
    grid->addWidget(rowLabel(tr("Known as:"), r.page), 2, 0);
    grid->addWidget(r.knownAs, 2, 1);

    if (!b.plugged)
    {
        QLabel *away = new QLabel(tr("Not connected. Its jobs are kept on this computer and are its "
                                     "own again when it is switched on or plugged in."), r.page);
        away->setObjectName(QStringLiteral("controlSurfaceControllerAway"));
        away->setWordWrap(true);
        grid->addWidget(away, 3, 1);
        grid->setRowStretch(4, 1);
        return;
    }
    /* The test takes the pad (the runner disarms, as the Controller Test
       window did): only this button starts it, never picking the row. */
    QHBoxLayout *testRow = new QHBoxLayout;
    testRow->setSpacing(6);
    r.test = new QPushButton(r.page);
    r.test->setObjectName(QStringLiteral("controlSurfaceControllerTest"));
    testRow->addWidget(r.test);
    QLabel *testNote = new QLabel(tr("Its live picture, every input, its sticks and Check Mapping. "
                                     "The pad that runs cues is disarmed while the test is on."), r.page);
    testNote->setObjectName(QStringLiteral("controlSurfaceControllerTestNote"));
    testNote->setWordWrap(true);
    testNote->setEnabled(false);       // a hint, muted
    testRow->addWidget(testNote, 1);
    QLabel *testWord = rowLabel(tr("Test:"), r.page);
    testWord->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    grid->addWidget(testWord, 3, 0);
    grid->addLayout(testRow, 3, 1);
    grid->setRowStretch(4, 1);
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
    int pick = 0;
    for (int i = 0; i < boards.size(); ++i)
    {
        Row r;
        r.board = boards.at(i);
        r.page = new QWidget(m_stack);
        r.page->setObjectName(QStringLiteral("controlSurfaceBoardPage"));
        if (r.board.pad)
            buildPadPage(r);
        else
            buildBoardPage(r, i);
        m_stack->addWidget(r.page);
        if (keyOf(r.board) == keep)
            pick = i;
        m_rows << r;
    }
    refreshJobs();
    fillList();
    if (!boards.isEmpty())
    {
        QSignalBlocker block(m_list);
        m_list->setCurrentCell(pick, BoardColumn);
        showPage(pick);
    }
    announce();
}

void ControlSurfaceBoards::showPage(int row)
{
    // As tall as the page shown, not the tallest page: its rows stay together, the map right under them.
    for (int i = 0; i < m_stack->count(); ++i)
        m_stack->widget(i)->setSizePolicy(QSizePolicy::Preferred, i == row ? QSizePolicy::Preferred
                                                                           : QSizePolicy::Ignored);
    m_stack->setCurrentIndex(row);
    /* The pages hidden when their policy changed told no layout: the tab's
       layout kept the last page's height, a band between these rows and the map. */
    if (QWidget *page = m_stack->widget(row))
        page->updateGeometry();
    m_stack->updateGeometry();
}

void ControlSurfaceBoards::fillList()
{
    const QSignalBlocker block(m_list);
    m_list->setRowCount(0);
    m_list->setRowCount(int(m_rows.size()));
    for (int i = 0; i < m_rows.size(); ++i)
    {
        const Board &b = m_rows.at(i).board;
        auto cell = [this, i](int col, const QString &text, const QString &tip) {
            QTableWidgetItem *item = new QTableWidgetItem(text);
            item->setToolTip(tip);
            m_list->setItem(i, col, item);
        };
        const QString known = b.pad ? (b.plugged ? b.device : ControllerJobs::describe(b.identity))
                                    : (b.universe != UINT_MAX ? tr("%1 (universe %2)").arg(b.device).arg(b.universe + 1)
                                                              : b.device);
        cell(BoardColumn, b.name, known);
        cell(StatusColumn, statusText(b), (b.warns ? QStringLiteral("⚠ ") : QString()) + b.status);
        cell(PatchedColumn, patchedText(b), b.patch);
        QStringList tip;
        if (!b.pad)
            tip << tr("This show: %1").arg(b.showJobs.isEmpty() ? tr("nothing mapped") : b.showJobs);
        tip << tr("This computer: %1").arg(b.computerJobs.isEmpty() ? tr("nothing") : b.computerJobs);
        cell(JobsColumn, jobsText(b), tip.join(QLatin1Char('\n')));
    }
    fitList();
}

void ControlSurfaceBoards::fitList()
{
    m_list->resizeRowsToContents();
    // As tall as its lines (a few; more scroll), never a box of blank rows.
    int h = m_list->horizontalHeader()->sizeHint().height() + 2 * m_list->frameWidth();
    for (int i = 0; i < m_list->rowCount() && i < 6; ++i)
        h += m_list->rowHeight(i);
    m_list->setFixedHeight(h);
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
