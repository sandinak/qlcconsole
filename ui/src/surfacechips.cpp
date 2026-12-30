/*
  Q Light Controller Plus - qlcconsole
  surfacechips.cpp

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

#include <QToolButton>
#include <QHBoxLayout>
#include <QTimer>
#include <QPainter>
#include <QPixmap>
#include <QIcon>
#include <QApplication>
#include <QPalette>

#include "surfacechips.h"
#include "statecolours.h"
#include <QPointer>
#include <QPushButton>
#include <QMessageBox>
#include "inputdevicenotices.h"
#include "footericons.h"
#include "boardtransport.h"
#include "surfacelayout.h"
#include "inputoutputmap.h"
#include "surfacemap.h"
#include "inputpatch.h"
#include "qlcioplugin.h"
#include "surfacepages.h"
#include "controlmap.h"
#include "doc.h"
#include "deskrecord.h"
#include "surfacesetup.h"
#include "deskrecord.h"
#include "surfaceautopatch.h"
#include "qlcinputprofile.h"
#include "outputpatch.h"
#include "universe.h"
#include "controlowners.h"
#include "controlsurfaceswindow.h"
#include "qlcinputprofile.h"
#include <QFontMetrics>
#include <QMenu>
#include <QAction>

void SurfaceChips::fillPages(QMenu *into, quint32 universe)
{
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const PageSet set = pages->pageSet(universe);
    for (int i = 0; i < set.pages().size(); ++i)
    {
        QAction *a = into->addAction(set.pages().at(i).name);
        a->setCheckable(true);
        a->setChecked(i == pages->page(universe));
        connect(a, &QAction::triggered, this, [pages, universe, i]() { pages->setPage(universe, i); });
    }
}

QMenu *SurfaceChips::pageMenu(quint32 universe)
{
    if (!m_doc->controlMap()->surfacePages()->pageSet(universe).isValid())
        return nullptr;
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("footerSurfacePages%1").arg(universe));
    fillPages(menu, universe);
    return menu;
}

const SurfaceChips::Board *SurfaceChips::boardOf(quint32 universe) const
{
    for (const Board &b : m_boards)
        if (b.universe == universe)
            return &b;
    return nullptr;
}

QString SurfaceChips::boardName(quint32 universe) const
{
    const Board *b = boardOf(universe);
    return b != nullptr ? b->name : QString();
}

QList<quint32> SurfaceChips::universes() const
{
    QList<quint32> out;
    for (const Board &b : m_boards)
        out << b.universe;
    return out;
}

bool SurfaceChips::isPlugged(quint32 universe) const
{
    const Board *b = boardOf(universe);
    return b != nullptr && b->plugged;
}

QString SurfaceChips::chipText() const
{
    // A quiet board is not counted beside one that is here or missed.
    QStringList names, quiet;
    for (const Board &b : m_boards)
        (b.quiet ? quiet : names) << b.name;
    if (!names.isEmpty())
        return names.size() == 1 ? names.first() : tr("%1 Surfaces").arg(names.size());
    if (quiet.isEmpty())
        return QString();
    return tr("%1 (Not Connected)").arg(quiet.size() == 1 ? quiet.first() : tr("%1 Surfaces").arg(quiet.size()));
}

bool SurfaceChips::isQuiet() const
{
    for (const Board &b : m_boards)
        if (!b.quiet)
            return false;
    return !m_boards.isEmpty();
}

QString SurfaceChips::sharedWithText() const
{
    QStringList names;
    for (const Board &b : m_boards)
        for (const QString &n : b.daws)
            if (!names.contains(n))
                names << n;
    if (names.isEmpty())
        return QString();
    return QStringLiteral(" · ") + (names.size() == 1 ? names.first() : tr("%1 +%2").arg(names.first()).arg(names.size() - 1));
}

QString SurfaceChips::hoverText() const
{
    QStringList lines;
    for (const Board &b : m_boards)
        for (const QString &p : b.problems)
            lines << QStringLiteral("%1: %2").arg(b.name, p);
    if (!lines.isEmpty())
    {
        if (!m_stopWarn.isEmpty())
            lines << tr("STOP is one key on a board whose own default guards it (see Control ▸ Control Surfaces…).");
        return lines.join(QLatin1Char('\n'));
    }
    for (const Board &b : m_boards)
    {
        if (b.quiet)
        {
            lines << tr("%1 (universe %2): not connected. It works as soon as it is plugged in.")
                         .arg(b.name).arg(b.universe + 1);
            continue;
        }
        QString line = tr("%1 (universe %2): %3").arg(b.name).arg(b.universe + 1).arg(b.layoutName);
        if (!b.mode.isEmpty())
            line += tr(", now %1").arg(b.mode);
        lines << line;
    }
    if (!m_stopWarn.isEmpty())
        lines << tr("STOP is one key on a board whose own default guards it (see Control ▸ Control Surfaces…).");
    lines << tr("Click for the map (what each control does now); the arrow or a right-click lists every board.");
    return lines.join(QLatin1Char('\n'));
}

QMenu *SurfaceChips::boardMenu(quint32 universe)
{
    const Board *bd = boardOf(universe);
    if (bd == nullptr)
        return nullptr;
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceSetup *ss = m_doc->surfaceSetup();
    InputPatch *ip = iom->inputPatch(universe);
    SurfaceAutoPatch *ap = ss != nullptr ? ss->autoPatch() : nullptr;
    const bool live = bd->plugged && ip != nullptr && ip->plugin() != nullptr && ss != nullptr;
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("footerSurfaceMenu%1").arg(universe));
    menu->setToolTipsVisible(true);

    QAction *map = menu->addAction(tr("Map"));
    map->setObjectName(QStringLiteral("chipMenuMap"));
    connect(map, &QAction::triggered, this, [this, universe]() { emit mapRequested(universe); });

    if (live)
    {
        /* Send to Board Again: its init when it has one, then its lamps, motor
           faders and the Grand Master's motor -- a board another program drove
           meanwhile (a DAW) is put right. */
        const QString again = ss->sendAgainText(universe);
        QAction *init = menu->addAction(tr("Send to Board Again"));
        init->setObjectName(QStringLiteral("chipMenuSendAgain"));
        init->setEnabled(!again.isEmpty());
        init->setToolTip(!again.isEmpty()
                             ? tr("Send the board %1 again, as after a replug. It is in the Board Log.").arg(again)
                             : tr("Nothing to send: it needs no init and has no feedback line (Feedback ▸ Pair first)."));
        connect(init, &QAction::triggered, this, [ss, universe]() { ss->sendToBoardAgain(universe, tr("asked from its chip")); });

        // The profiles that fit this device, the one in use ticked.
        QMenu *prof = menu->addMenu(tr("Profile"));
        prof->setObjectName(QStringLiteral("chipMenuProfile"));
        QStringList names;
        for (const QString &pn : iom->profileNames())
            if (QLCInputProfile *p = iom->profile(pn))
                if (p->deviceMatchScore(ip->inputName()) > 0 || p->asksForDevice(ip->inputName()))
                    names << p->name();
        if (!ip->profileName().isEmpty() && !names.contains(ip->profileName()))
            names.prepend(ip->profileName());
        for (const QString &n : std::as_const(names))
        {
            QAction *a = prof->addAction(n);
            a->setCheckable(true);
            a->setChecked(n == ip->profileName());
            connect(a, &QAction::triggered, this, [ap, universe, n]() { ap->setProfile(universe, n); });
        }

        QMenu *fb = menu->addMenu(tr("Feedback"));
        fb->setObjectName(QStringLiteral("chipMenuFeedback"));
        OutputPatch *op = iom->feedbackPatch(universe);
        const bool paired = op != nullptr && op->isPatched();
        if (paired)
        {
            QAction *a = fb->addAction(tr("Paired to %1").arg(op->outputName()));
            a->setCheckable(true);
            a->setChecked(true);
            a->setEnabled(false);
        }
        const InputOutputMap::FeedbackLine line = iom->feedbackLineFor(universe);
        QAction *pair = fb->addAction(line.plugin.isEmpty() ? tr("Pair (No Output of This Name)")
                                                             : tr("Pair to %1").arg(line.name));
        pair->setObjectName(QStringLiteral("chipMenuPair"));
        pair->setEnabled(!line.plugin.isEmpty() && !(paired && op->outputName() == line.name));
        connect(pair, &QAction::triggered, this, [ap, universe, line]() { ap->setFeedback(universe, line.name); });
        QAction *none = fb->addAction(tr("None"));
        none->setObjectName(QStringLiteral("chipMenuFeedbackNone"));
        none->setCheckable(true);
        none->setChecked(!paired);
        none->setEnabled(paired);
        connect(none, &QAction::triggered, this, [ap, universe]() { ap->setFeedback(universe, QString()); });

        QAction *lamp = menu->addAction(tr("Lamp Test"));
        lamp->setObjectName(QStringLiteral("chipMenuLampTest"));
        lamp->setEnabled(paired);
        lamp->setToolTip(paired ? tr("Light each lamp in turn (its Board Log opens).")
                                : tr("It has no feedback line: Feedback ▸ Pair first."));
        connect(lamp, &QAction::triggered, this, [this, universe]() { emit lampTestRequested(universe); });
    }

    QAction *log = menu->addAction(tr("Board Log…"));
    log->setObjectName(QStringLiteral("chipMenuBoardLog"));
    connect(log, &QAction::triggered, this, [this, universe]() { emit boardLogRequested(universe); });

    if (live && m_doc->controlMap()->surfacePages()->pageSet(universe).isValid())
    {
        QMenu *pg = menu->addMenu(tr("Page"));
        pg->setObjectName(QStringLiteral("chipMenuPage"));
        fillPages(pg, universe);
    }

    // Its stop guard: Shift's, per board, or the two keys its own chord asks.
    DeskRecord *desk = m_doc->deskRecord();
    const QString profile = ip != nullptr && ip->plugin() != nullptr ? ip->profileName() : QString();
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile.isEmpty() ? bd->layoutName : profile);
    if (desk != nullptr && layout.isValid() && !layout.stopChord().isEmpty())
    {
        const QString words = layout.guardedStopWords().isEmpty() ? tr("Two Keys Together") : layout.guardedStopWords();
        QAction *g = menu->addAction(tr("Stop Needs %1").arg(words));
        g->setObjectName(QStringLiteral("chipMenuStopGuard"));
        g->setCheckable(true);
        g->setChecked(true);
        g->setEnabled(false);
        g->setToolTip(tr("This board stops only with its two stop keys held together. There is no setting to make it one key."));
    }
    else if (desk != nullptr && layout.isValid() && layout.shiftChannel() != 0xFFFFFFFF)
    {
        ControlMap *cm = m_doc->controlMap();
        const QString board = layout.profileName();
        QAction *g = menu->addAction(tr("Stop Needs Shift"));
        g->setObjectName(QStringLiteral("chipMenuStopGuard"));
        g->setCheckable(true);
        const int set = cm->shiftGuardStopSetting(board);
        g->setChecked(set == ControlMap::GuardAuto ? layout.shiftGuardsStop() : set == ControlMap::GuardOn);
        g->setToolTip(tr("On: STOP alone does nothing, Shift with STOP stops everything. Off: STOP is one key. "
                         "Saved with this show, for this board only."));
        connect(g, &QAction::triggered, this, [cm, board](bool on) {
            cm->setShiftGuardStop(board, on ? ControlMap::GuardOn : ControlMap::GuardOff);
        });
    }

    if (!bd->plugged && ap != nullptr)
    {
        menu->addSeparator();
        QAction *rm = menu->addAction(tr("Remove from This Show"));
        rm->setObjectName(QStringLiteral("chipMenuRemove"));
        rm->setToolTip(tr("Take this unplugged board out of the show. Undo is offered."));
        connect(rm, &QAction::triggered, this, [ap, universe]() { ap->removeFromShow(universe); });
        /* This computer's word, not the show's: the chip goes, the show keeps
           the board, and it is used again by itself when plugged in here. */
        QAction *nu = menu->addAction(tr("Not Used on This Computer"));
        nu->setObjectName(QStringLiteral("chipMenuNotUsed"));
        nu->setToolTip(tr("No warning on this computer while this board is not plugged in here. The show keeps it."));
        QPointer<Doc> doc(m_doc);
        QPointer<QWidget> self(this);
        connect(nu, &QAction::triggered, this, [ap, universe, doc, self]() {
            const QString device = ap->setNotUsed(universe, true);
            if (doc.isNull() || device.isEmpty())
                return;
            if (const QString text = InputDeviceNotices::hazardKeysOn(doc.data(), { device }); !text.isEmpty())
            {
                QMessageBox box(QMessageBox::Warning, tr("Hazard Keys"), text, QMessageBox::NoButton,
                                self.isNull() ? nullptr : self->window());
                box.setInformativeText(tr("Learn them on a control this computer has, in Control ▸ Control Surfaces… ▸ "
                                          "All Surfaces. Until then hazards on the Board operator's list can't be armed "
                                          "from this computer."));
                QPushButton *learn = box.addButton(tr("Open Hazards…"), QMessageBox::AcceptRole);
                box.addButton(tr("Later"), QMessageBox::RejectRole);
                box.setDefaultButton(learn);
                box.exec();
                if (box.clickedButton() == learn && !doc.isNull())
                    ControlSurfacesWindow::open(doc.data(), self.isNull() ? nullptr : self->window(),
                                                ControlSurfacesWindow::HazardsTab);
            }
        });
    }
    return menu;
}

QMenu *SurfaceChips::menu()
{
    if (m_boards.isEmpty())
        return nullptr;
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("footerSurfacesMenu"));
    menu->setToolTipsVisible(true);
    for (const Board &b : std::as_const(m_boards))
    {
        QString title = b.name;
        if (!b.plugged)
            title = tr("%1 (Not Connected)").arg(b.name);
        else if (b.conflict)
            title = QStringLiteral("%1 %2").arg(warningGlyph(), b.name);
        if (m_boards.size() > 1)
            title = tr("%1 · Universe %2").arg(title).arg(b.universe + 1);
        QMenu *sub = boardMenu(b.universe);
        if (sub == nullptr)
            continue;
        sub->setTitle(title);
        sub->setParent(menu, Qt::Popup);
        QAction *a = menu->addMenu(sub);
        a->setObjectName(QStringLiteral("chipBoard%1").arg(b.universe));
        if (!b.problems.isEmpty())
            a->setToolTip(b.problems.join(QLatin1Char('\n')));
    }
    menu->addSeparator();
    QAction *desk = menu->addAction(tr("Control Surfaces…"));
    desk->setObjectName(QStringLiteral("chipMenuControlSurfaces"));
    desk->setToolTip(tr("Control ▸ Control Surfaces…: every board this computer has found, its desk and its hazard keys."));
    connect(desk, &QAction::triggered, this, [this]() { emit controlSurfacesRequested(); });
    return menu;
}

void SurfaceChips::popupMenu()
{
    if (m_chip == nullptr)
        return;
    m_lastMenu = menu();
    if (QMenu *m = m_lastMenu)
    {
        m->setAttribute(Qt::WA_DeleteOnClose);
        m->popup(m_chip->mapToGlobal(QPoint(0, m_chip->height())));
    }
}

/* A generic controller: a board with a fader slot, two knobs and a row of
   keys. Drawn in the footer's text colour, never a brand's mark. */
QIcon SurfaceChips::boardIcon(const QColor &colour, int size)
{
    const qreal dpr = qApp != nullptr ? qApp->devicePixelRatio() : 1.0;
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(colour, 1.2);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const qreal u = size / 14.0;
    p.drawRoundedRect(QRectF(1 * u, 2 * u, 12 * u, 10 * u), 1.5 * u, 1.5 * u);
    p.setBrush(colour);
    p.drawRect(QRectF(3 * u, 4 * u, 1.2 * u, 6 * u));      // the fader slot
    p.drawEllipse(QPointF(8 * u, 5.5 * u), 1.1 * u, 1.1 * u);   // two knobs
    p.drawEllipse(QPointF(11 * u, 5.5 * u), 1.1 * u, 1.1 * u);
    p.drawRect(QRectF(7 * u, 8.5 * u, 1.6 * u, 1.6 * u));   // keys
    p.drawRect(QRectF(10 * u, 8.5 * u, 1.6 * u, 1.6 * u));
    p.end();
    return QIcon(pm);
}

SurfaceChips::SurfaceChips(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_box(new QHBoxLayout(this))
{
    setObjectName(QStringLiteral("footerSurfaces"));
    m_box->setContentsMargins(0, 0, 0, 0);
    m_box->setSpacing(0);
    auto queue = [this]() {
        if (m_queued)
            return;
        m_queued = true;
        QTimer::singleShot(0, this, &SurfaceChips::rebuild);
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::inputPatchChanged, this, queue);
    connect(iom, &InputOutputMap::profileChanged, this, queue);
    connect(iom, &InputOutputMap::universeAdded, this, queue);
    connect(m_doc->controlMap(), &ControlMap::bindingsChanged, this, queue);
    connect(m_doc->controlMap(), &ControlMap::shiftGuardsChanged, this, queue);
    connect(iom, &InputOutputMap::universeRemoved, this, queue);
    // A board unplugged (its patch kept offline) or back: its chip greys or lights.
    connect(iom, &InputOutputMap::offlinePatchesChanged, this, queue);
    connect(iom, &InputOutputMap::inputDeviceConnected, this, queue);
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this, queue);
    connect(m_doc, &Doc::loaded, this, queue);
    // A board said not used here (or used again): its chip goes or comes.
    if (m_doc->surfaceSetup() != nullptr && m_doc->surfaceSetup()->autoPatch() != nullptr)
        connect(m_doc->surfaceSetup()->autoPatch(), &SurfaceAutoPatch::devicesChanged, this, queue);
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    // A page change, a mixer board's Cues / Timeline switch and its bank: the chip lit for a second.
    auto flash = [this, queue](quint32 u) {
        queue();
        m_flash.insert(u);
        const quint64 serial = ++m_flashSerial[u];
        QTimer::singleShot(1000, this, [this, u, queue, serial]() {
            if (m_flashSerial.value(u) != serial)
                return;     // a later flash has its own second
            m_flash.remove(u);
            queue();
        });
    };
    connect(pages, &SurfacePages::pageChanged, this, [flash](quint32 u) { flash(u); });
    connect(pages, &SurfacePages::setsChanged, this, queue);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        connect(ss, &SurfaceSetup::dawWarningChanged, this, queue);
    BoardTransport *transport = m_doc->controlMap()->transport();
    connect(transport, &BoardTransport::modeChanged, this, flash);
    connect(transport, &BoardTransport::pageChanged, this, flash);
    connect(transport, &BoardTransport::chipChanged, this, queue);
    /* Into Operate with a board's STOP one key that its own default guards
       (board Q392): its chip says so, red and blinking, for a few seconds.
       Operate is not held up. */
    m_stopWarnTimer = new QTimer(this);
    m_stopWarnTimer->setInterval(500);
    connect(m_stopWarnTimer, &QTimer::timeout, this, [this, queue]() {
        m_stopWarnLit = !m_stopWarnLit;
        if (++m_stopWarnTicks * m_stopWarnTimer->interval() >= kStopWarnMs)
        {
            m_stopWarnTimer->stop();
            m_stopWarn.clear();
        }
        queue();
    });
    connect(m_doc, &Doc::modeChanged, this, [this, queue](Doc::Mode mode) {
        m_stopWarn.clear();
        m_stopWarnTimer->stop();
        DeskRecord *desk = m_doc->deskRecord();
        if (mode == Doc::Operate && desk != nullptr)
            for (quint32 u : SurfaceMaps::surfaceUniverses(m_doc))
            {
                const SurfaceLayout l = SurfaceLayout::forProfile(m_doc->inputOutputMap()->inputPatch(u)->profileName());
                if (l.shiftGuardsStop() && !desk->shiftGuardsStop(u))
                    m_stopWarn.insert(u);
            }
        if (!m_stopWarn.isEmpty())
        {
            m_stopWarnLit = true;
            m_stopWarnTicks = 0;
            m_stopWarnTimer->start();
        }
        queue();
    });
    rebuild();
}


void SurfaceChips::setChipHeight(int h)
{
    m_height = h;
    if (m_chip != nullptr)
        m_chip->setFixedHeight(h);
    if (m_menuButton != nullptr)
        m_menuButton->setFixedHeight(h);
}

void SurfaceChips::rebuild()
{
    m_queued = false;
    delete m_chip;
    m_chip = nullptr;
    delete m_menuButton;
    m_menuButton = nullptr;
    // A list open said what was; closed, the next click opens the new one.
    if (m_lastMenu != nullptr && m_lastMenu->objectName() == QLatin1String("footerSurfacesMenu"))
        m_lastMenu->close();
    m_boards.clear();
    m_state = Normal;
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceSetup *ss = m_doc->surfaceSetup();
    SurfaceAutoPatch *ap = ss != nullptr ? ss->autoPatch() : nullptr;
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    QList<ControlOwners::Collision> collisions;
    bool collisionsRead = false;

    /* A board is its plugin's line, not a universe's (the bench, build 5368:
       the FaderPort's feedback unpatched and patched again, and the footer
       had two FaderPort chips). Two of one model are two lines of one name. */
    QList<InputPatch *> live;
    auto sameBoard = [](const InputPatch *a, const InputPatch *b) {
        return a->plugin() == b->plugin() && a->input() == b->input();
    };
    for (quint32 u : SurfaceMaps::surfaceUniverses(m_doc))
    {
        InputPatch *ip = iom->inputPatch(u);
        bool shown = false;
        for (const InputPatch *seen : std::as_const(live))
            shown = shown || sameBoard(seen, ip);
        if (shown)
            continue;       // on an earlier universe's entry already
        live << ip;
        const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
        Board b;
        b.universe = u;
        b.name = layout.shortName();
        b.layoutName = layout.name();
        const QString mode = m_doc->controlMap()->transport()->chipText(u);
        b.mode = !mode.isEmpty() ? mode : pages->chipText(u);
        const QString daw = ss != nullptr ? ss->dawWarning(u) : QString();
        if (!daw.isEmpty())
        {
            b.conflict = true;
            b.problems << daw;
            b.daws = ss->dawNames(u);
        }
        if (!collisionsRead)      // only with a board to say it of
        {
            collisions = ControlOwners::collisions(m_doc);
            collisionsRead = true;
        }
        int clashes = 0;
        for (const ControlOwners::Collision &c : collisions)
            clashes += c.universe == u ? 1 : 0;
        if (clashes > 0)
        {
            b.conflict = true;
            b.problems << tr("%n control(s) on universe %1 have two jobs (Control ▸ Control Surfaces… ▸ All Surfaces ▸ Options ▸ Who has it now).", nullptr, clashes)
                              .arg(u + 1);
        }
        m_boards << b;
    }
    /* A board unplugged keeps its patch (offline) and takes it back when it
       is plugged in again. One the show uses is a warning; one holding just
       its automatic set-up, or another desk's or venue's, is listed without
       one (left out, the footer's Control surfaces was ticked and nothing
       stood there: the owner's X-Touch, 2026-12-25). One said not used on
       this computer is not listed. */
    QList<quint32> unplugged;
    if (ap != nullptr)
        unplugged = ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed)
                    + ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedDefaultOnly)
                    + ap->boardsIn(SurfaceAutoPatch::BoardElsewhere);
    if (ap != nullptr)
        for (quint32 u : std::as_const(unplugged))
        {
            Universe *uni = iom->universe(u);
            if (uni == nullptr)
                continue;
            for (const Universe::OfflinePatch &op : uni->offlinePatches())
            {
                if (op.tag != Universe::InputPatchTag || op.uid.isEmpty())
                    continue;
                const SurfaceLayout layout = SurfaceLayout::forProfile(op.profile);
                if (!layout.isValid())
                    continue;
                if (SurfaceAutoPatch::notUsedHere(op.uid))
                    continue;
                Board b;
                b.universe = u;
                b.plugged = false;
                b.quiet = ap->boardState(u) != SurfaceAutoPatch::BoardUnpluggedUsed;
                b.missing = !b.quiet;
                b.name = layout.shortName();
                b.layoutName = layout.name();
                // One of its model is here: what is left of a second is no news.
                bool twin = false;
                for (const Board &other : std::as_const(m_boards))
                    twin = twin || other.layoutName == b.layoutName;
                if (b.quiet && twin)
                    break;
                if (b.missing)
                {
                    b.problems << tr("not connected (universe %1, set up as %2): plug it in, or remove it from this show.")
                                  .arg(u + 1).arg(SurfaceLayout::boardName(op.profile));
                    // XT-27: its own USB doesn't come back after a cable replug, only with its power.
                    if (b.layoutName.contains(QLatin1String("X-Touch")))
                        b.problems.last() += QLatin1Char(' ')
                            + tr("Plugged in and still not here? Switch it off and on: an X-Touch only comes back that way.");
                }
                m_boards << b;
                break;
            }
        }
    std::sort(m_boards.begin(), m_boards.end(), [](const Board &a, const Board &b) { return a.universe < b.universe; });
    if (m_boards.isEmpty())
    {
        setVisible(false);
        return;
    }
    for (const Board &b : std::as_const(m_boards))
    {
        if (b.missing)
            m_state = Missing;
        else if (b.conflict && m_state != Missing)
            m_state = Conflict;
    }
    // A one-key STOP (board Q392) is a red warning of its own.
    const bool stopRed = !m_stopWarn.isEmpty();
    if (stopRed && m_state == Normal)
        m_state = Missing;
    const bool flashing = !m_flash.isEmpty();

    QToolButton *b = new QToolButton(this);
    b->setObjectName(QStringLiteral("footerSurfaces1"));
    b->setAutoRaise(true);
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setIconSize(QSize(14, 14));
    b->setCursor(Qt::PointingHandCursor);
    b->setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-surface-map"));
    b->setProperty("surfaceState", m_state == Missing ? QStringLiteral("missing")
                                   : m_state == Conflict ? QStringLiteral("conflict") : QStringLiteral("ok"));
    b->setProperty("notConnected", m_state == Missing && !stopRed);
    // Another app may drive a board: named on the chip, not only on hover.
    const QString words = chipText() + sharedWithText();
    b->setText(m_state == Normal ? words : warningGlyph() + QLatin1Char(' ') + words);
    b->setToolTip(hoverText());
    b->setAccessibleName(m_state == Normal ? tr("Control surfaces: %1").arg(words)
                         : tr("Control surfaces: %1, needs attention").arg(words));
    const QString base = QStringLiteral("QToolButton { font-weight: bold; padding: 0 6px 0 4px; border: none; ");
    const bool blinkLit = m_stopWarnLit;
    QString style;
    if (m_state == Missing)
    {
        // Red; a one-key STOP blinks.
        style = (!stopRed || blinkLit) ? base + QStringLiteral("background: #b3261e; color: white; border-radius: 3px; }")
                                       : base + QStringLiteral("color: #b3261e; }");
    }
    else if (m_state == Conflict)
        style = base + QStringLiteral("background: #f2c230; color: #1d1d1d; border-radius: 3px; }");   // the same in either theme
    else if (flashing)
        style = base + QStringLiteral("background: #5b4a9e; color: white; border-radius: 3px; }");
    else if (isQuiet())
        style = base + StateColours::textStyle(StateColours::Muted) + QStringLiteral(" }");
    else
        style = base + QStringLiteral("}");
    FooterChips::setStyle(b, style);
    const QColor ink = m_state == Conflict ? QColor(0x1d, 0x1d, 0x1d)
                       : (m_state == Missing && (!stopRed || blinkLit)) || flashing ? QColor(Qt::white)
                       : b->palette().color(QPalette::WindowText);
    b->setIcon(boardIcon(ink));
    if (m_height > 0)
        b->setFixedHeight(m_height);
    connect(b, &QToolButton::clicked, this, [this]() {
        // A board missing: the warning opens on that board's row (what the show has on it, Patch It…).
        for (const Board &mb : std::as_const(m_boards))
            if (mb.missing)
            {
                emit mapRequested(mb.universe);
                return;
            }
        emit mapRequested(m_boards.size() == 1 ? m_boards.first().universe : UINT_MAX);
    });
    m_box->addWidget(b);
    m_chip = b;

    // The arrow beside it: every board's menu (a right-click has it too: App::footerItemMenu()).
    QToolButton *m = new QToolButton(this);
    m->setObjectName(QStringLiteral("footerSurfacesMenuButton"));
    m->setAutoRaise(true);
    m->setText(QStringLiteral("▾"));
    m->setCursor(Qt::PointingHandCursor);
    m->setToolTip(tr("Every control surface set up on this show: its map, send to the board again, profile, "
                     "feedback, lamp test, board log and stop guard; Control Surfaces."));
    m->setAccessibleName(tr("Menu of the control surfaces"));
    m->setStyleSheet(QStringLiteral("QToolButton { padding: 0 4px 0 0; border: none; }"));
    if (m_height > 0)
        m->setFixedHeight(m_height);
    connect(m, &QToolButton::clicked, this, [this]() { popupMenu(); });
    m_box->addWidget(m);
    m_menuButton = m;
    setVisible(true);
}
