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

#include <QComboBox>
#include <QGridLayout>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QListWidget>
#include <QStackedWidget>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <climits>

#include "controlsurfaceboards.h"
#include "flowlayout.h"
#include "controlsurfacespanel.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "surfaceautopatch.h"
#include "surfacelayout.h"
#include "surfacemap.h"
#include "surfacesetup.h"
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
                b.warns = true;
                out << b;
                break;
            }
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
        b.status = b.declined ? tr("Connected, Never Set Up by Itself") : tr("Connected, Not Set Up");
        out << b;
    }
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
                                  "right, as the footer's Surfaces chip shows them."), this);
    intro->setObjectName(QStringLiteral("controlSurfaceBoardsIntro"));
    intro->setWordWrap(true);
    outer->addWidget(intro);
    m_empty = new QLabel(tr("No control surface found yet. Plug one in: a board this computer knows is "
                            "listed here, and offered a set-up."), this);
    m_empty->setObjectName(QStringLiteral("controlSurfaceBoardsEmpty"));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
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
    cols->addLayout(right, 1);
    outer->addWidget(m_body, 100);
    outer->addStretch(1);      // with no board, the two lines stay together at the top
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < m_stack->count())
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
        if (m_rows.at(i).board.universe == universe)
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
    if (row < 0 || row >= m_rows.size())
    {
        if (m_detail != nullptr)
            m_detail->hide();
        emit noBoard();
        return;
    }
    const Board &b = m_rows.at(row).board;
    emit boardSelected(b.universe, b.plugged);
}

void ControlSurfaceBoards::refresh()
{
    m_queued = false;
    // The board picked stays picked, by its device (its row may move).
    const int was = m_list->currentRow();
    const QString keep = was >= 0 && was < m_rows.size() ? m_rows.at(was).board.device : QString();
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
    int pick = 0;
    for (int i = 0; i < boards.size(); ++i)
    {
        const Board &b = boards.at(i);
        Row r;
        r.board = b;
        const QString glyph = b.warns ? QStringLiteral("⚠ ") : QString();
        r.page = new QWidget(m_stack);
        r.page->setObjectName(QStringLiteral("controlSurfaceBoardPage"));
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
            r.layout->addItem(l == b.defaultLayout ? tr("%1 (Default)").arg(l) : l, l);
            if (l == (b.current.isEmpty() ? b.defaultLayout : b.current))
                r.layout->setCurrentIndex(r.layout->count() - 1);
        }
        r.layout->setEnabled(!b.layouts.isEmpty());
        r.setUp = new QPushButton(tr("Set Up"), r.page);
        r.setUp->setObjectName(QStringLiteral("controlSurfaceBoardSetUp"));
        r.setUp->setEnabled(b.plugged && !b.layouts.isEmpty());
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
        grid->addLayout(buttons, 1, 1, 1, 4);
        connect(r.setUp, &QPushButton::clicked, this, [this, i]() { setUpRow(i); });
        connect(r.remove, &QPushButton::clicked, this, [this, i]() { removeRow(i); });
        connect(r.never, &QPushButton::clicked, this, [this, i]() { neverRow(i); });
        m_stack->addWidget(r.page);
        QListWidgetItem *item = new QListWidgetItem(glyph + b.name + QLatin1Char('\n') + b.status, m_list);
        item->setToolTip(b.universe != UINT_MAX ? tr("%1 (universe %2)").arg(b.device).arg(b.universe + 1) : b.device);
        if (b.device == keep)
            pick = i;
        m_rows << r;
    }
    if (!boards.isEmpty())
    {
        QSignalBlocker block(m_list);
        m_list->setCurrentRow(pick);
        m_stack->setCurrentIndex(pick);
    }
    announce();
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
