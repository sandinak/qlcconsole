/*
  Q Light Controller Plus
  cuescreen.cpp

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

#include <QTimer>

#include "cuescreen.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "boardtransport.h"
#include "inputoutputmap.h"
#include "surfacelayout.h"
#include "outputpatch.h"
#include "qlcioplugin.h"
#include "showcontrol.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "chaser.h"
#include "doc.h"

namespace
{
const int kStrips = 8;              // a Mackie desk's, each 7 characters of a 56-character line
const quint32 kLeftmostDigit = 73;  // CC 73 the leftmost digit of the time display to CC 64
}

CueScreen::CueScreen(Doc *doc, ControlMap *map)
    : QObject(map)
    , m_doc(doc)
    , m_map(map)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(PollMs);
    connect(m_timer, &QTimer::timeout, this, &CueScreen::refresh);
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 u) { resend(u); });
    connect(iom, &InputOutputMap::profileChanged, this, [this](quint32 u) { resend(u); });
    connect(iom, &InputOutputMap::feedbackPatchChanged, this, [this](quint32 u) { resend(u); });
    connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 u) { resend(u); });
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 u) { resend(u); });
    connect(iom, &InputOutputMap::universeRemoved, this, [this]() { m_shown.clear(); watch(); });
    connect(iom, &InputOutputMap::inputValueChanged, this,
            [this](quint32 u, quint32 ch, uchar v, const QString &) { slotInput(u, ch, v); });
    connect(m_doc, &Doc::loaded, this, [this]() { m_shown.clear(); watch(); });
}

bool CueScreen::isCueScreen(quint32 universe) const
{
    const InputOutputMap *iom = m_doc->inputOutputMap();
    return iom != nullptr && iom->inputPatch(universe) != nullptr
           && SurfaceLayout::forProfile(iom->boardProfileName(universe)).showsCues();
}

void CueScreen::watch()
{
    const InputOutputMap *iom = m_doc->inputOutputMap();
    bool any = false;
    for (quint32 u = 0; iom != nullptr && u < iom->universesCount() && !any; ++u)
        any = isCueScreen(u);
    if (any && !m_timer->isActive())
        m_timer->start();
    else if (!any)
        m_timer->stop();
}

CueScreen::Page CueScreen::page() const
{
    Page p;
    p.colour = White;
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st != nullptr ? st->cueList(m_map->runList()) : nullptr;
    const Chaser *chaser = list != nullptr ? qobject_cast<Chaser *>(m_doc->function(list->chaser)) : nullptr;
    const ShowControl *sc = m_doc->showControl();
    const bool stopped = m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped();
    if (chaser == nullptr || sc == nullptr)
    {
        // GO here says "the Run tab has no cue list": so does the strip.
        p.top = stopped ? tr("STOPPED") : tr("NO CUE");
        p.bottom = stopped ? QString() : tr("LIST");
        p.colour = stopped ? Red : White;
        return p;
    }
    if (chaser->isRunning())
        p.now = ShowControl::cueName(chaser, chaser->currentStepIndex(), chaser->currentSubCueIndex());
    const int step = sc->standbyStep(chaser);
    const int sub = sc->standbySubCue(chaser);
    const QString next = step < 0 ? QString() : ShowControl::cueName(chaser, step, sub);
    if (stopped)
    {
        // One GO lets go of the stop and plays this cue.
        p.top = tr("STOPPED");
        p.bottom = next;
        p.colour = Red;
    }
    else if (step < 0)
    {
        p.top = tr("END");
        p.bottom = tr("of list");
    }
    else
    {
        p.top = next;
        p.bottom = ShowControl::cueTitle(chaser, step, sub);
    }
    return p;
}

QByteArray CueScreen::line(const QString &text)
{
    // Accents off ("José" -> "Jose"), then printable ASCII only: the strip has no more.
    QByteArray out;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD).simplified())
        if (c >= QLatin1Char(' ') && c <= QLatin1Char('~'))
            out.append(c.toLatin1());
    return out.left(LineChars).leftJustified(LineChars, ' ');
}

QByteArray CueScreen::lineMessage(const QString &text, int row)
{
    QByteArray m = QByteArray::fromHex(row == 1 ? "F0000066141238" : "F0000066141200");
    const QByteArray cell = line(text);
    for (int i = 0; i < kStrips; ++i)
        m.append(cell);
    m.append(char(0xF7));
    return m;
}

QByteArray CueScreen::digits(const QString &text)
{
    QByteArray out;
    for (const QChar c : text.simplified())
    {
        if (c == QLatin1Char('.') && !out.isEmpty() && (uchar(out.back()) & 0x40) == 0)
            out.back() = char(uchar(out.back()) | 0x40);
        else
            out.append(char(BoardTransport::mcuSegment(c)));
    }
    return out.left(Digits).rightJustified(Digits, char(BoardTransport::mcuSegment(QLatin1Char(' '))));
}

void CueScreen::refresh()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    BoardTransport *board = m_map->transport();
    if (iom == nullptr || board == nullptr)
        return;
    Page now;
    bool read = false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        if (!isCueScreen(u))
            continue;
        const OutputPatch *fb = iom->feedbackPatch(u);
        if (fb == nullptr || fb->plugin() == nullptr || fb->output() == QLCIOPlugin::invalidLine()
            || iom->isSetupHeld(u))
            continue;       // no line to it yet, or a lamp test has it: sent when it is ours
        if (!read)
            now = page();
        read = true;
        const bool busking = m_doc->deskRecord() != nullptr && m_doc->deskRecord()->isBusking(u);
        const Page want = busking ? Page() : now;
        const bool first = !m_shown.contains(u);
        const Page was = m_shown.value(u);
        if (!first && was == want)
            continue;
        m_shown.insert(u, want);
        if (first || was.top != want.top || was.bottom != want.bottom)
        {
            board->mcuSysEx(u, lineMessage(want.top, 0), tr("cue screen: %1").arg(want.top));
            board->mcuSysEx(u, lineMessage(want.bottom, 1), tr("cue screen, lower line: %1").arg(want.bottom));
        }
        if ((first || was.colour != want.colour) && SurfaceLayout::forProfile(iom->boardProfileName(u)).cueScreenHasColour())
            board->mcuSysEx(u, BoardTransport::xtouchStripColours(QList<uchar>(kStrips, uchar(want.colour))),
                            want.colour == Red ? tr("cue screen: red") : tr("cue screen: its colour"));
        if (first || was.now != want.now)
        {
            const QByteArray d = digits(want.now);
            for (int i = 0; i < d.size(); ++i)
                iom->sendFeedBack(u, kLeftmostDigit - quint32(i), uchar(uchar(d.at(i)) << 1), QVariant());
        }
    }
}

void CueScreen::resend(quint32 universe)
{
    m_shown.remove(universe);
    watch();
    if (m_timer->isActive())
        QTimer::singleShot(0, this, &CueScreen::refresh);
}

void CueScreen::slotInput(quint32 universe, quint32 channel, uchar value)
{
    if (value == 0 || !m_timer->isActive() || !isCueScreen(universe))
        return;
    const SurfaceLayout l = SurfaceLayout::forProfile(m_doc->inputOutputMap()->boardProfileName(universe));
    if (l.cueScreenRedrawKeys().contains(channel))
        QTimer::singleShot(RedrawMs, this, [this, universe]() { resend(universe); });
}
