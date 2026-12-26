/*
  Q Light Controller Plus
  surfacepages.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSettings>
#include <QUrl>
#include <climits>

#include "surfacepages.h"
#include "surfacelamps.h"
#include "editlive.h"
#include "inputoutputmap.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "encoderbank.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "inputpatch.h"
#include "controllerjobs.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "doc.h"

#define KXMLProfile QStringLiteral("Profile")
#define KXMLName QStringLiteral("Name")

namespace
{
const quint32 kNone = 0xFFFFFFFF;

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}
}

SurfacePages::SurfacePages(Doc *doc)
    : QObject(nullptr)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        connect(iom, &InputOutputMap::inputValueChanged, this,
                [this](quint32 u, quint32 ch, uchar v, const QString &) { handleInput(u, ch, v); });
        connect(iom, &InputOutputMap::inputPatchChanged, this, &SurfacePages::rescan);
        connect(iom, &InputOutputMap::profileChanged, this, &SurfacePages::rescan);
        connect(iom, &InputOutputMap::universeRemoved, this, &SurfacePages::rescan);
        connect(iom, &InputOutputMap::offlinePatchesChanged, this, &SurfacePages::rescan);
        // A board set up here before it was ever plugged in: its page set and page keys go with it.
        connect(iom, &InputOutputMap::keptInputAdopted, this,
                [this](quint32 universe, const QString &pluginName, const QString &, quint32 line) {
            const Board *b = board(universe);
            QLCIOPlugin *plugin = m_doc->ioPluginCache() != nullptr ? m_doc->ioPluginCache()->plugin(pluginName) : nullptr;
            if (b == nullptr || plugin == nullptr)
                return;
            Board to = *b;
            to.identity = ControllerJobs::deskIdentityOf(plugin, line);
            QSettings s;
            if (to.identity == b->identity || s.contains(settingsKey(to)))
                return;
            if (s.contains(settingsKey(*b)))
                s.setValue(settingsKey(to), s.value(settingsKey(*b)));
            s.beginGroup(keysGroup(*b));
            const QStringList keys = s.childKeys();
            QHash<QString, QVariant> was;
            for (const QString &k : keys)
                was.insert(k, s.value(k));
            s.endGroup();
            s.beginGroup(keysGroup(to));
            for (auto it = was.constBegin(); it != was.constEnd(); ++it)
                s.setValue(it.key(), it.value());
            s.endGroup();
        });
        /* A setup's hold ended (Identify, 053m): the board's lamps were its;
           the page keys' lights are this one's again (the Control Map
           leaves a page control alone). */
        connect(iom, &InputOutputMap::boardLampsReleased, this, [this](quint32 universe) {
            if (board(universe) != nullptr)
                sendLamps(universe);
        });
        connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 universe) {
            forgetHeldKeys(universe);       // a key held when it went: its release never came
            if (board(universe) != nullptr)
                sendLamps(universe);
        });
    }
    connect(m_doc, &Doc::loaded, this, &SurfacePages::rescan);

    connect(m_doc, &Doc::modeChanged, this, [this]() {
        forgetHeldKeys(UINT_MAX);
        for (Board &b : m_boards)
            b.last.clear();
        applyStatic();
        for (quint32 u : m_boards.keys())
            sendLamps(u);
        emit setsChanged();
    });
}

/*****************************************************************************
 * Boards
 *****************************************************************************/

void SurfacePages::rescan()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    QMap<quint32, Board> was = m_boards;
    m_boards.clear();
    forgetHeldKeys(UINT_MAX);
    DeskRecord *desk = m_doc->deskRecord();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        // One whose board is not plugged in has its pages too, to be set up on its drawing.
        const QString profile = iom->boardProfileName(u);
        if (profile.isEmpty())
            continue;
        Board b;
        b.profile = profile;
        b.here = iom->inputPatch(u) != nullptr;
        b.layout = SurfaceLayout::forProfile(b.profile);
        if (!b.layout.isValid())
            continue;
        b.identity = desk != nullptr ? desk->boardIdentity(u) : QString();
        b.set = setFor(b);
        if (!b.set.isValid())
            continue;
        applyKeyChoices(b);
        // The same board with the same set: on the page it was on.
        const auto old = was.constFind(u);
        if (old != was.constEnd() && old->profile == b.profile && old->set.name() == b.set.name())
        {
            b.page = qBound(0, old->page, int(b.set.pages().size()) - 1);
            b.lampsOurs = old->lampsOurs;
        }
        m_boards.insert(u, b);
    }
    applyStatic();
    for (quint32 u : m_boards.keys())
        sendLamps(u);
    emit setsChanged();
}

SurfacePages::Board *SurfacePages::board(quint32 universe)
{
    auto it = m_boards.find(universe);
    return it == m_boards.end() ? nullptr : &it.value();
}

const SurfacePages::Board *SurfacePages::board(quint32 universe) const
{
    auto it = m_boards.constFind(universe);
    return it == m_boards.constEnd() ? nullptr : &it.value();
}

QList<quint32> SurfacePages::universes() const
{
    QList<quint32> out;
    for (auto it = m_boards.constBegin(); it != m_boards.constEnd(); ++it)
        if (it->here)
            out << it.key();
    return out;
}

PageSet SurfacePages::pageSet(quint32 universe) const
{
    const Board *b = board(universe);
    return b != nullptr ? b->set : PageSet();
}

int SurfacePages::page(quint32 universe) const
{
    const Board *b = board(universe);
    return b != nullptr ? b->page : 0;
}

QString SurfacePages::pageName(quint32 universe) const
{
    const Board *b = board(universe);
    if (b == nullptr || b->page < 0 || b->page >= b->set.pages().size())
        return QString();
    return b->set.pages().at(b->page).name;
}

bool SurfacePages::pageIsEmpty(quint32 universe) const
{
    const Board *b = board(universe);
    if (b == nullptr || b->page < 0 || b->page >= b->set.pages().size())
        return false;
    for (const PageSet::Binding &x : b->set.pages().at(b->page).controls)
        if (x.param != QLatin1String("none"))
            return false;
    return true;
}

QString SurfacePages::pageText(quint32 universe) const
{
    const QString name = pageName(universe);
    return pageIsEmpty(universe) ? tr("%1: coming").arg(name) : name;
}

QString SurfacePages::chipText(quint32 universe) const
{
    const Board *b = board(universe);
    if (b == nullptr)
        return QString();
    return QStringLiteral("%1 · %2").arg(b->layout.shortName(), pageText(universe));
}

void SurfacePages::setPage(quint32 universe, int page)
{
    Board *b = board(universe);
    if (b == nullptr || page < 0 || page >= b->set.pages().size() || page == b->page)
        return;
    b->page = page;
    b->last.clear();    // a knob's first move on the new page is read from there
    applyStatic();
    sendLamps(universe);
    emit pageChanged(universe, pageName(universe));
    /* TODO(feat/053-surface-setup-init): the APC64's screen line 3 shows the
       page ("the page or role", its layout's display) once device setup's
       display writer is on main; pageChanged() is what it will listen to. */
}

bool SurfacePages::pressKey(quint32 universe, quint32 key)
{
    Board *b = board(universe);
    if (b == nullptr || !b->set.keys().contains(key))
        return false;
    if (key == b->set.nextKey())
        stepPage(universe, 1);
    else if (key == b->set.previousKey())
        stepPage(universe, -1);
    else
        setPage(universe, b->set.pageForKey(key, b->page));
    // Its page's key again: the lights too (a board patched before its feedback line).
    sendLamps(universe);
    return true;
}

void SurfacePages::forgetHeldKeys(quint32 universe)
{
    auto mine = [universe](quint64 k) { return universe == UINT_MAX || quint32(k >> 32) == universe; };
    for (auto it = m_chordKeyPending.begin(); it != m_chordKeyPending.end();)
        it = mine(it.key()) ? m_chordKeyPending.erase(it) : std::next(it);
    for (auto it = m_down.begin(); it != m_down.end();)
        it = mine(*it) ? m_down.erase(it) : std::next(it);
}

void SurfacePages::stepPage(quint32 universe, int direction)
{
    Board *b = board(universe);
    if (b == nullptr || b->set.pages().isEmpty() || direction == 0)
        return;
    const int n = int(b->set.pages().size());
    setPage(universe, ((b->page + (direction > 0 ? 1 : -1)) % n + n) % n);
}

QHash<quint32, QString> SurfacePages::labels(quint32 universe) const
{
    const Board *b = board(universe);
    return b != nullptr ? b->set.labels(b->page) : QHash<quint32, QString>();
}

const PageSet::Binding *SurfacePages::bindingFor(quint32 universe, quint32 channel) const
{
    const Board *b = board(universe);
    if (b == nullptr)
        return nullptr;
    const int i = b->layout.indexOf(channel);
    if (i < 0)
        return nullptr;
    return b->set.binding(b->page, b->layout.controls().at(i).channel);
}

bool SurfacePages::owns(quint32 universe, quint32 channel) const
{
    const Board *b = board(universe);
    if (b == nullptr || !isActive(universe))
        return false;
    const int i = b->layout.indexOf(channel);
    return i >= 0 && b->set.controlsOn(b->page).contains(b->layout.controls().at(i).channel);
}

bool SurfacePages::encoderBankOn(quint32 universe) const
{
    ControlMap *cm = m_doc->controlMap();
    EncoderBank *enc = cm != nullptr ? cm->encoderBank() : nullptr;
    return enc != nullptr && enc->isEnabled() && enc->device().universe == universe;
}

bool SurfacePages::isActive(quint32 universe) const
{
    return board(universe) != nullptr && (m_doc->mode() == Doc::Design || m_live)
           && !encoderBankOn(universe);
}

void SurfacePages::setLive(bool live)
{
    if (m_live == live)
        return;
    /* A knob is followed on every value, Operate too (handleInput()): its
       first turn after Edit Live goes on is that turn, never a jump. */
    m_live = live;
    applyStatic();
    for (quint32 u : m_boards.keys())
        sendLamps(u);
    emit setsChanged();
}

bool SurfacePages::isOverlaid(quint32 universe) const
{
    const Board *b = board(universe);
    return b != nullptr && m_overlaid.contains(b->profile);
}

void SurfacePages::setOverlaid(const QString &profileName)
{
    m_overlaid.insert(profileName);
    applyStatic();
}

void SurfacePages::deskChanged()
{
    applyStatic();
}

void SurfacePages::applyStatic()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    /* In Design the page has its controls: no show listener (a trigger, a
       VC widget, a channel group) hears them. In Operate they are the
       show's again (Q332 a). A board whose overlay reads its controls (the
       PMJ) keeps hearing them; the overlay knows the page. */
    QSet<quint64> controls;
    for (auto it = m_boards.constBegin(); it != m_boards.constEnd(); ++it)
    {
        if (!it->here || !isActive(it.key()) || m_overlaid.contains(it->profile))
            continue;
        const bool live = m_doc->mode() != Doc::Design;
        for (quint32 ch : it->set.controlsOn(it->page))
        {
            // Never the desk's GO, Back, STOP or GM, whatever a set says.
            if (!it->layout.roleOn(ch).isEmpty())
                continue;
            /* Nor a key this computer's console job has live (Surfaces S3):
               the pages act only on keys with none (in Design a page key's
               job is off, so the page key is the page's there). */
            if (m_doc->deskRecord() != nullptr && m_doc->deskRecord()->isDeskJobControl(it.key(), ch))
                continue;
            /* Edit Live (Operate) takes only what it trims; a wheel, a
               strobe or an overlay's rule stays the show's. */
            if (live)
            {
                const PageSet::Binding *bind = it->set.binding(it->page, ch);
                int bank = 0, slot = 0;
                if (bind != nullptr && (!PageSet::bankSlot(bind->param, &bank, &slot)
                                        || !EditLive::canTrim(bank, slot)))
                    continue;
            }
            controls.insert(keyOf(it.key(), ch));
            const int i = it->layout.indexOf(ch);
            if (i >= 0)
                for (quint32 a : it->layout.controls().at(i).also)
                    if (m_doc->deskRecord() == nullptr || !m_doc->deskRecord()->isDeskJobControl(it.key(), a))
                        controls.insert(keyOf(it.key(), a));
        }
    }
    iom->setPageControls(controls);
}

void SurfacePages::sendLamps(quint32 universe)
{
    Board *b = board(universe);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // The PMJ's page keys are its overlay's to light.
    if (b == nullptr || !b->here || iom == nullptr || m_overlaid.contains(b->profile))
        return;
    /* A key this computer's console job has live is that job's light (the
       Control Map's): the page never lights it nor darkens it (Surfaces S3). */
    DeskRecord *desk = m_doc->deskRecord();
    // The lamp rule (SurfaceLamps): the board's own dim, bright and blink for each state.
    auto send = [&](quint32 k, SurfaceLamps::State state) {
        if (k == kNone || (desk != nullptr && desk->isDeskJobControl(universe, k)))
            return;
        const SurfaceLamps::Wire w = SurfaceLamps::wire(b->layout, k, state);
        iom->sendFeedBack(universe, k, w.value, w.midiChannel >= 0 ? QVariant(w.midiChannel) : QVariant());
    };
    /* One owner per light: in Design the page has its keys' lights (the
       Control Map leaves a page control alone); out of Design they go
       dark and the show's own lights come back. */
    if (!isActive(universe))
    {
        if (!b->lampsOurs)
            return;
        b->lampsOurs = false;
        for (const PageSet::Page &p : b->set.pages())
            send(p.key, SurfaceLamps::Dark);
        for (quint32 k : { b->set.nextKey(), b->set.previousKey() })
            send(k, SurfaceLamps::Dark);
        if (ControlMap *cm = m_doc->controlMap())
            cm->resendFeedback();
        return;
    }
    b->lampsOurs = true;
    const quint32 on = b->page >= 0 && b->page < b->set.pages().size() ? b->set.pages().at(b->page).key : kNone;
    /* The page on now is engaged; every other page key would switch to its
       page, so it is live (dim, or on where the board cannot dim). */
    for (const PageSet::Page &p : b->set.pages())
        send(p.key, p.key == on ? SurfaceLamps::Engaged : SurfaceLamps::Live);
    // Page ◀ and ▶ (the APC mini's Left and Right) are live while there is a page that way (the pages go round).
    const SurfaceLamps::State step = b->set.pages().size() > 1 ? SurfaceLamps::Live : SurfaceLamps::Dark;
    for (quint32 k : { b->set.previousKey(), b->set.nextKey() })
        send(k, step);
}

/*****************************************************************************
 * Input
 *****************************************************************************/

int SurfacePages::turnDetents(Board &b, quint32 channel, uchar value, int knobDelta)
{
    int detents = knobDelta;
    QLCInputProfile *profile = m_doc->inputOutputMap()->profile(b.profile);
    const QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    if (ich != nullptr && ich->movementType() == QLCInputChannel::Relative)
        detents = EncoderBank::decode(EncoderBank::Encoding(int(ich->relativeEncoding())), value);
    else if (knobDelta == kNotAKnob)
        detents = EncoderBank::decode(EncoderBank::TwosComplement, value);
    return b.set.invertTurns() ? -detents : detents;
}

bool SurfacePages::standsDown() const
{
    // A learn of any kind hears the board, not a page: the desk's, the show's.
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    /* An Assign to Control... window too (053m's AssignInputGate): a control
       moved to find it in the list fires nothing, Edit Live's trims included. */
    return (iom != nullptr && (iom->deskLearning() || iom->assignListening()))
           || (cm != nullptr && cm->isListening());
}

void SurfacePages::handleInput(quint32 universe, quint32 channel, uchar value)
{
    Board *b = board(universe);
    if (b == nullptr)
        return;
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int ci = b->layout.indexOf(channel);
    if (ci < 0)
        return;
    const SurfaceLayout::Control &c = b->layout.controls().at(ci);
    const quint32 own = c.channel;
    QLCInputProfile *profile = iom->profile(b->profile);
    if (channel != own)
    {
        // One control on another channel (the APC40's device knob on the
        // track's MIDI channel) is the same control; a strip's touch is not
        // its value.
        const QLCInputChannel *a = profile != nullptr ? profile->channel(channel) : nullptr;
        const QLCInputChannel *o = profile != nullptr ? profile->channel(own) : nullptr;
        if (a == nullptr || o == nullptr || a->type() != o->type())
            return;
    }

    /* A knob that sends where it is (the APC40's) is followed on every
       value, whoever has it now (Operate, a learn, a page where it has no
       job): its first turn on a page is then the turn, never the whole
       way from where it was last heard. */
    int knobDelta = kNotAKnob;
    const QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    if (c.kind == SurfaceLayout::Knob && (ich == nullptr || ich->movementType() != QLCInputChannel::Relative))
    {
        const int midi = value == 255 ? 127 : value >> 1;
        const int last = b->last.value(own, -1);
        b->last.insert(own, midi);
        knobDelta = last < 0 ? 0 : midi - last;
    }

    // A key's release always lets go, in any mode (held across a switch).
    const quint64 k = keyOf(universe, own);

    /* A page key in the board's stop chord (the MaizeDMX's X9, with X10)
       switches on its release, and only when the chord's other key was not
       pressed while it was held: X9 then X10 is the stop, never a page. */
    const QList<quint32> chord = b->layout.stopChord();
    if (chord.size() == 2 && chord.contains(own))
    {
        const quint64 partner = keyOf(universe, chord.first() == own ? chord.last() : chord.first());
        auto spoiled = m_chordKeyPending.find(partner);
        if (value > 0 && spoiled != m_chordKeyPending.end())
            spoiled.value() = true;
        auto pending = m_chordKeyPending.find(k);
        if (value == 0 && pending != m_chordKeyPending.end())
        {
            const bool chorded = pending.value();
            m_chordKeyPending.erase(pending);
            m_down.remove(k);
            // As at its press: the page has the key now (mode, Edit Live, a learn, a setup, the desk).
            if (!chorded && isActive(universe) && !standsDown() && !m_overlaid.contains(b->profile)
                && !iom->isStaticControl(universe, channel) && !iom->isSetupHeld(universe)
                && b->layout.roleOn(own).isEmpty() && b->set.keys().contains(own))
                pressKey(universe, own);
            return;
        }
    }

    if (value == 0 && m_down.remove(k))
        return;

    // The desk's own (a role learned on any control), a learn, the show's encoder bank.
    if (standsDown() || iom->isStaticControl(universe, channel) || encoderBankOn(universe))
        return;
    /* A controller's setup holds this board (Identify, a mode check): a
       press pairs a lamp, it never switches a page or trims (Edit Live). */
    if (value > 0 && iom->isSetupHeld(universe))
        return;
    // Never the desk's GO, Back, STOP or GM, whatever a set says.
    if (!b->layout.roleOn(own).isEmpty())
        return;
    const bool design = m_doc->mode() == Doc::Design;
    // Operate with Edit Live on: the page trims the running stage.
    const bool live = !design && m_live;
    const bool overlaid = m_overlaid.contains(b->profile);
    // Operate: the controls are the show's (the PMJ's keys are its overlay's),
    // unless Edit Live has the page trim the running stage. A board whose
    // overlay reads its faders (the PMJ) never trims: its faders are the
    // overlay's and the show's, and would act twice.
    if (!design && (!live || overlaid))
        return;

    if (own == b->set.stepper())
    {
        const int d = turnDetents(*b, channel, value, knobDelta);
        if (d != 0)
            stepPage(universe, d);
        return;
    }
    if (b->set.keys().contains(own))
    {
        // An overlay's keys are the overlay's to press (pressKey()).
        if (overlaid || value == 0)
            return;
        if (m_down.contains(k))
            return;     // a held key resending is the one press
        m_down.insert(k);
        if (chord.size() == 2 && chord.contains(own))
        {
            // Its chord's other key is down: this press is the stop's.
            DeskRecord *desk = m_doc->deskRecord();
            const bool partnerHeld = desk != nullptr && desk->chordPartnerDown(universe, own);
            m_chordKeyPending.insert(k, partnerHeld);
            return;
        }
        pressKey(universe, own);
        return;
    }
    const PageSet::Binding *bind = b->set.binding(b->page, own);
    int bank = 0, slot = 0;
    if (bind == nullptr || !PageSet::bankSlot(bind->param, &bank, &slot))
        return;     // nothing here, or one of the overlay's rules
    // Edit Live leaves what it doesn't trim to the show (applyStatic()).
    if (live && !EditLive::canTrim(bank, slot))
        return;
    if (c.isFader())
    {
        if (live)
            emit liveLevelSet(universe, own, bank, slot, value);
        else
            emit levelSet(universe, own, bank, slot, value);
    }
    else if (c.turns())
    {
        const int d = turnDetents(*b, channel, value, knobDelta);
        if (d != 0)
        {
            if (live)
                emit liveAdjusted(bank, slot, d, bind->fine);
            else
                emit adjusted(bank, slot, d, bind->fine);
        }
    }
}

/*****************************************************************************
 * The set, per computer
 *****************************************************************************/

QString SurfacePages::settingsGroup()
{
    return QStringLiteral("SurfacePages");
}

QString SurfacePages::settingsKey(const Board &b) const
{
    // By the device's identity (DeskRecord's), else by its type.
    const QString who = b.identity.isEmpty() ? QStringLiteral("type:") + b.profile : b.identity;
    return settingsGroup() + QLatin1Char('/')
           + QString::fromLatin1(QUrl::toPercentEncoding(who + QLatin1Char('|') + b.profile));
}

PageSet SurfacePages::setFor(const Board &b) const
{
    const QString name = QSettings().value(settingsKey(b)).toString();
    if (!name.isEmpty())
    {
        const PageSet s = PageSet::find(b.profile, name);
        if (s.isValid())
            return s;
    }
    return PageSet::defaultFor(b.profile);
}

/*****************************************************************************
 * The keys, per computer (Q356)
 *****************************************************************************/

QString SurfacePages::keysGroup(const Board &b) const
{
    return QStringLiteral("SurfacePageKeys/")
           + QString::fromLatin1(QUrl::toPercentEncoding(
                 (b.identity.isEmpty() ? QStringLiteral("type:") + b.profile : b.identity)
                 + QLatin1Char('|') + b.profile + QLatin1Char('|') + b.set.name()));
}

void SurfacePages::applyKeyChoices(Board &b) const
{
    QSettings s;
    s.beginGroup(keysGroup(b));
    auto get = [&s](const QString &k, quint32 *out) {
        if (s.contains(k))
            *out = quint32(s.value(k).toUInt());
    };
    quint32 k = kNone;
    if (s.contains(QStringLiteral("next")))
    {
        get(QStringLiteral("next"), &k);
        b.set.setNextKey(k);
    }
    if (s.contains(QStringLiteral("previous")))
    {
        get(QStringLiteral("previous"), &k);
        b.set.setPreviousKey(k);
    }
    for (int i = 0; i < b.set.pages().size(); ++i)
        if (s.contains(QStringLiteral("page%1").arg(i)))
        {
            get(QStringLiteral("page%1").arg(i), &k);
            b.set.setPageKey(i, k);
        }
}

quint32 SurfacePages::stepKey(quint32 universe, int direction) const
{
    const Board *b = board(universe);
    if (b == nullptr)
        return kNone;
    return direction > 0 ? b->set.nextKey() : b->set.previousKey();
}

quint32 SurfacePages::pageKey(quint32 universe, int page) const
{
    const Board *b = board(universe);
    return b == nullptr || page < 0 || page >= b->set.pages().size() ? kNone : b->set.pages().at(page).key;
}

QString SurfacePages::keyJob(quint32 universe, quint32 channel) const
{
    const Board *b = board(universe);
    if (b == nullptr)
        return QString();
    if (channel == b->set.nextKey())
        return tr("Next page");
    if (channel == b->set.previousKey())
        return tr("Previous page");
    for (const PageSet::Page &p : b->set.pages())
        if (p.key == channel)
            return p.name;
    return QString();
}

SurfacePages::KeyState SurfacePages::keyState(quint32 universe) const
{
    KeyState k;
    const Board *b = board(universe);
    if (b == nullptr)
        return k;
    k.previous = b->set.previousKey();
    k.next = b->set.nextKey();
    for (const PageSet::Page &p : b->set.pages())
        k.pages << p.key;
    return k;
}

void SurfacePages::setKeyState(quint32 universe, const KeyState &state)
{
    Board *b = board(universe);
    if (b == nullptr)
        return;
    QSettings s;
    s.beginGroup(keysGroup(*b));
    b->set.setPreviousKey(state.previous);
    b->set.setNextKey(state.next);
    s.setValue(QStringLiteral("previous"), uint(state.previous));
    s.setValue(QStringLiteral("next"), uint(state.next));
    for (int i = 0; i < state.pages.size() && i < b->set.pages().size(); ++i)
    {
        b->set.setPageKey(i, state.pages.at(i));
        s.setValue(QStringLiteral("page%1").arg(i), uint(state.pages.at(i)));
    }
    s.endGroup();
    applyStatic();
    sendLamps(universe);
    emit pageChanged(universe, pageName(universe));
    emit setsChanged();
}

bool SurfacePages::clearKey(quint32 universe, quint32 channel)
{
    Board *b = board(universe);
    if (b == nullptr || keyJob(universe, channel).isEmpty())
        return false;
    QSettings s;
    s.beginGroup(keysGroup(*b));
    if (b->set.nextKey() == channel)
    {
        b->set.setNextKey(kNone);
        s.setValue(QStringLiteral("next"), uint(kNone));
    }
    if (b->set.previousKey() == channel)
    {
        b->set.setPreviousKey(kNone);
        s.setValue(QStringLiteral("previous"), uint(kNone));
    }
    for (int i = 0; i < b->set.pages().size(); ++i)
        if (b->set.pages().at(i).key == channel)
        {
            b->set.setPageKey(i, kNone);
            s.setValue(QStringLiteral("page%1").arg(i), uint(kNone));
        }
    s.endGroup();
    // The key's light was the page's: dark now (the Control Map has it again).
    if (b->lampsOurs)
        if (InputOutputMap *iom = m_doc->inputOutputMap())
            iom->sendFeedBack(universe, channel, 0, QVariant());
    applyStatic();
    sendLamps(universe);
    emit pageChanged(universe, pageName(universe));
    emit setsChanged();
    return true;
}

bool SurfacePages::assignKey(quint32 universe, quint32 channel, int slot)
{
    Board *b = board(universe);
    if (b == nullptr || channel == kNone)
        return false;
    const int i = b->layout.indexOf(channel);
    if (i < 0)
        return false;
    const SurfaceLayout::Control &c = b->layout.controls().at(i);
    if (c.kind != SurfaceLayout::Button && c.kind != SurfaceLayout::Pad)
        return false;
    // Never the desk's GO, Back, STOP or GM.
    if (!b->layout.roleOn(channel).isEmpty())
        return false;
    const quint32 own = c.channel;
    /* Nor a key this computer keeps a console job on (Surfaces S3): the
       person clears it first ("No job"), so a key never has two jobs. */
    if (m_doc->deskRecord() != nullptr && m_doc->deskRecord()->hasJobOn(universe, own))
        return false;
    // One job a key: it leaves another page job first.
    const bool had = !keyJob(universe, own).isEmpty();
    if (had)
        clearKey(universe, own);
    QSettings s;
    s.beginGroup(keysGroup(*b));
    if (slot == kSlotNext)
    {
        b->set.setNextKey(own);
        s.setValue(QStringLiteral("next"), uint(own));
    }
    else if (slot == kSlotPrevious)
    {
        b->set.setPreviousKey(own);
        s.setValue(QStringLiteral("previous"), uint(own));
    }
    else
    {
        b->set.setPageKey(slot, own);
        s.setValue(QStringLiteral("page%1").arg(slot), uint(own));
    }
    s.endGroup();
    applyStatic();
    sendLamps(universe);
    emit pageChanged(universe, pageName(universe));
    emit setsChanged();
    return true;
}

bool SurfacePages::setStepKey(quint32 universe, int direction, quint32 channel)
{
    return assignKey(universe, channel, direction > 0 ? kSlotNext : kSlotPrevious);
}

bool SurfacePages::setPageKey(quint32 universe, int page, quint32 channel)
{
    const Board *b = board(universe);
    if (b == nullptr || page < 0 || page >= b->set.pages().size())
        return false;
    return assignKey(universe, channel, page);
}

QString SurfacePages::chosenSet(quint32 universe) const
{
    const Board *b = board(universe);
    return b != nullptr ? b->set.name() : QString();
}

bool SurfacePages::chooseSet(quint32 universe, const QString &name)
{
    m_refusal.clear();      // said only for the call that was refused
    Board *b = board(universe);
    if (b == nullptr)
        return false;
    const PageSet s = PageSet::find(b->profile, name);
    if (!s.isValid())
        return false;
    /* In Operate a page set never lands a page key on a key that is this
       computer's console key now (its GO, its Blackout): the key would go
       dead mid-show. Said, and done in Design (Surfaces S3). */
    if (m_doc->mode() == Doc::Operate && m_doc->deskRecord() != nullptr)
    {
        Board next = *b;
        next.set = s;
        applyKeyChoices(next);
        QList<quint32> keys = { next.set.nextKey(), next.set.previousKey() };
        for (const PageSet::Page &p : next.set.pages())
            keys << p.key;
        for (quint32 k : std::as_const(keys))
        {
            QString job;
            if (k == kNone || !m_doc->deskRecord()->isDeskJobControl(universe, k, &job))
                continue;
            const QString control = m_doc->controlMap() != nullptr ? m_doc->controlMap()->controlName(universe, k)
                                                                   : QString::number(k);
            m_refusal = tr("%1 is %2 on this computer: change page sets in Design.")
                            .arg(control, m_doc->deskRecord()->jobName(job));
            emit refused(m_refusal);
            return false;
        }
    }
    QSettings().setValue(settingsKey(*b), name);
    b->set = s;
    applyKeyChoices(*b);
    b->page = 0;
    applyStatic();
    sendLamps(universe);
    emit pageChanged(universe, pageName(universe));
    emit setsChanged();
    return true;
}

/*****************************************************************************
 * The show's sets
 *****************************************************************************/

QString SurfacePages::offeredSet(quint32 universe) const
{
    const Board *b = board(universe);
    if (b == nullptr || m_declined.contains(universe))
        return QString();
    const QString name = m_showSets.value(b->profile);
    if (name.isEmpty() || name == b->set.name() || !PageSet::find(b->profile, name).isValid())
        return QString();
    return name;
}

void SurfacePages::useShowSet(quint32 universe)
{
    const QString name = offeredSet(universe);
    if (!name.isEmpty())
        chooseSet(universe, name);
}

void SurfacePages::declineShowSet(quint32 universe)
{
    m_declined.insert(universe);
    emit setsChanged();
}

bool SurfacePages::hasShowSets() const
{
    if (!m_showSets.isEmpty())
        return true;
    for (const Board &b : m_boards)
        if (b.set.name() != PageSet::defaultFor(b.profile).name())
            return true;
    return false;
}

bool SurfacePages::saveXML(QXmlStreamWriter *doc) const
{
    if (doc == nullptr)
        return false;
    /* The set each board was built with here, when it is not the board's
       own default; a board not patched now keeps what the show said. */
    QHash<QString, QString> sets = m_showSets;
    for (const Board &b : m_boards)
    {
        // One that is not plugged in: what the show says of it stays.
        if (!b.here && (sets.contains(b.profile) || b.set.name() == PageSet::defaultFor(b.profile).name()))
            continue;
        if (b.set.name() != PageSet::defaultFor(b.profile).name())
            sets.insert(b.profile, b.set.name());
        else
            sets.remove(b.profile);
    }
    QStringList profiles = sets.keys();
    profiles.sort();
    for (const QString &p : profiles)
    {
        doc->writeStartElement(KXMLQLCSurfacePageSet);
        doc->writeAttribute(KXMLProfile, p);
        doc->writeAttribute(KXMLName, sets.value(p));
        doc->writeEndElement();
    }
    return true;
}

void SurfacePages::loadXML(QXmlStreamReader &root)
{
    const QXmlStreamAttributes attrs = root.attributes();
    const QString profile = attrs.value(KXMLProfile).toString();
    const QString name = attrs.value(KXMLName).toString();
    if (!profile.isEmpty() && !name.isEmpty())
        m_showSets.insert(profile, name);
    root.skipCurrentElement();
    m_declined.clear();
    emit setsChanged();
}

void SurfacePages::reset()
{
    m_showSets.clear();
    m_declined.clear();
    emit setsChanged();
}
