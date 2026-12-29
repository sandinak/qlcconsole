/*
  Q Light Controller Plus
  onview.cpp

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

#include <QAbstractScrollArea>
#include <QCoreApplication>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <type_traits>
#include <utility>

#include "onview.h"
#include "showtreecontroller.h"
#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "showcontrol.h"
#include "chaserstep.h"
#include "collection.h"
#include "function.h"
#include "apputil.h"
#include "chaser.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
bool s_blindView = false;

const QString kDot = QStringLiteral(" \u00b7 ");

QString tr(const char *text)
{
    return QCoreApplication::translate("OnView", text);
}

QString labelOf(const ShowTreeController *st, quint32 cueId)
{
    const CueList *l = st->listOfCue(cueId);
    return l == nullptr ? QString() : st->cueLabel(*l, l->indexOf(cueId));
}

/* Two things the controller is getting on branches of their own: the cue a
   previewed hit is shown over (previewUnderCue(), PR 118) and Replay
   (isReplaying()). Said as soon as the controller has them, whichever
   branch lands first; until then a hit plays alone and nothing replays.
   Plain calls once both are in. */
template <class T, class = void> struct HasUnderCue : std::false_type {};
template <class T> struct HasUnderCue<T, std::void_t<decltype(std::declval<const T &>().previewUnderCue())>>
    : std::true_type {};
template <class T, class = void> struct HasReplay : std::false_type {};
template <class T> struct HasReplay<T, std::void_t<decltype(std::declval<const T &>().isReplaying())>>
    : std::true_type {};

template <class T> bool replaying(const T *st)
{
    if constexpr (HasReplay<T>::value)
        return st->isReplaying();
    else
        return st == nullptr;
}

template <class T> quint32 underCue(const T *st)
{
    if constexpr (HasUnderCue<T>::value)
        return st->previewUnderCue();
    else
        return st == nullptr ? 0 : invalidId();
}

QString layerLabel(const ShowTreeController *st, quint32 cueId, quint32 layerId)
{
    if (const Cue *c = st->cue(cueId))
        for (const Layer &l : c->layers)
            if (l.id == layerId)
                return st->targetLabel(l.target);
    // A layer it includes or tracks: named where it was made.
    for (const Production &p : st->productions())
        for (const CueList &cl : p.lists)
            for (const Cue &c : cl.cues)
                for (const Layer &l : c.layers)
                    if (l.id == layerId)
                        return st->targetLabel(l.target);
    return tr("one layer");
}

/* The Show Tree's cue (a hit) or cue list whose function @a f is; empty: f
   isn't the tree's. */
QString treeName(const ShowTreeController *st, const Function *f)
{
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.chaser == f->id())
                return l.name;
            for (int i = 0; i < l.cues.count(); ++i)
                if (l.cues.at(i).collection == f->id())
                    return st->cueLabel(l, i);
        }
    return QString();
}

QString timelineName(const Show *show)
{
    const quint32 s = show->runningTime() / 1000;
    return tr("Timeline %1 %2:%3").arg(show->name()).arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString joined(const QStringList &names)
{
    if (names.size() > 2)
        return tr("%1 + %2 more").arg(names.first()).arg(names.size() - 1);
    return names.join(QStringLiteral(" + "));
}

/* What runs on its own (not inside something else that runs): */
struct Tops
{
    QStringList timelines;
    QStringList edits;      //!< started only as a preview (Build, a Test)
    QStringList others;     //!< a hit, a button, a function
};

Tops topsRunning(const Doc *doc, const ShowTreeController *st, const QSet<quint32> &known)
{
    Tops t;
    for (Function *f : doc->functions())
    {
        /* One told to stop ends at the next tick: gone already. Asked last:
           Function::stop() drops the parent and sets the stop under one
           lock, so a child seen without its parent is seen as stopped, and
           so is a preview seen without its. The other way round a child read
           as playing by itself, and a preview as LIVE, for one look. */
        if (f == nullptr || !f->isRunning() || known.contains(f->id()) || f->startedAsChild())
            continue;
        const bool preview = f->startedOnlyByPreview();
        if (f->stopped())
            continue;
        if (const Show *show = qobject_cast<const Show *>(f))
        {
            t.timelines << timelineName(show);
            continue;
        }
        const QString named = treeName(st, f);
        (preview ? t.edits : t.others) << (named.isEmpty() ? f->name() : named);
    }
    t.timelines.sort();
    t.edits.sort();
    t.others.sort();
    return t;
}
}   // namespace

QString OnView::State::text() const
{
    return lead.isEmpty() ? what : lead + kDot + what;
}

void OnView::setBlindView(bool on)
{
    s_blindView = on;
}

bool OnView::blindOn(const Doc *doc)
{
    if (doc == nullptr)
        return false;
    return (s_blindView && doc->isLocked())
           || (doc->inputOutputMap() != nullptr && doc->inputOutputMap()->outputInhibited());
}

OnView::State OnView::now(const Doc *doc)
{
    State s;
    s.what = tr("Nothing playing");
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr)
        return s;

    if (s_blindView && doc->isLocked())
    {
        s.kind = BlindCue;
        s.lead = tr("BLIND");
        s.role = StateColours::Blind;
        s.cue = st->editedCue();
        s.what = s.cue == invalidId() ? tr("no cue selected") : labelOf(st, s.cue);
        return s;
    }

    typedef ShowTreeController::PreviewState PS;
    QSet<quint32> known;        // said already, or held off the picture
    QStringList names;
    const bool treeCue = st->previewState() == PS::Playing || st->previewState() == PS::Dark;
    if (st->soloPlaying())
    {
        // The Workbench's Solo: that layer's scene, and nothing of the cue.
        s.kind = Preview;
        const Function *f = doc->function(st->soloFunction());
        QString layer;
        if (f != nullptr)
            layer = st->soloName().isEmpty() ? f->name() : st->soloName();
        names << (f == nullptr ? tr("Solo: no layer selected") : tr("Solo: %1").arg(layer));
        known.insert(st->soloFunction());
    }
    else if (treeCue)
    {
        s.kind = Preview;
        s.cue = st->previewedCue();
        QString name = labelOf(st, s.cue);
        const quint32 under = underCue(st);
        if (st->previewSoloLayer() != invalidId() && st->previewSoloCue() == s.cue)
            name = tr("Solo: %1 in %2").arg(layerLabel(st, s.cue, st->previewSoloLayer()), name);
        else if (under != invalidId())
            name = tr("%1 over %2").arg(name, labelOf(st, under));
        const QSet<quint32> muted = st->previewMuteCue() == s.cue ? st->previewMutedLayers() : QSet<quint32>();
        if (muted.size() == 1)
            name = tr("%1 without %2").arg(name, layerLabel(st, s.cue, *muted.constBegin()));
        else if (!muted.isEmpty())
            name = tr("%1 without %2 layers").arg(name).arg(muted.size());
        if (st->previewState() == PS::Dark)
            name = tr("%1 (plays nothing)").arg(name);
        names << name;
        for (quint32 id : st->previewFunctions())
            known.insert(id);
    }

    // The cue lists running for real: the current production's first.
    QStringList cues;
    QList<const Production *> order;
    for (const Production &p : st->productions())
        p.id == doc->currentProduction() ? order.prepend(&p) : order.append(&p);
    for (const Production *p : std::as_const(order))
        for (const CueList &l : p->lists)
        {
            const Function *f = l.isSubCues() ? nullptr : doc->function(l.chaser);
            if (f == nullptr || !f->isRunning())
                continue;
            known.insert(l.chaser);
            if (s.kind == Preview)
                continue;       // held off the picture while an edit is on it
            const quint32 c = st->runningCue(l.id);
            if (cues.isEmpty())
                s.cue = c;
            cues << (c == invalidId() ? l.name : labelOf(st, c));
        }

    const Tops tops = topsRunning(doc, st, known);
    if (!tops.edits.isEmpty())
    {
        // Build's Workbench, or an editor's Test, over whatever runs -- or
        // beside the cue previewed.
        if (s.kind != Preview)
            s.cue = invalidId();
        s.kind = Preview;
        names << tops.edits;
    }
    names << tops.timelines << cues << tops.others;
    if (doc->hasProgrammerValues())
        names << tr("Programmer");
    if (names.isEmpty())
        s.what = doc->isLocked() ? tr("nothing playing") : tr("Nothing playing");
    else
    {
        s.what = joined(names);
        if (s.kind == Nothing)
            s.kind = Running;
    }

    // Whether the lights do what the picture shows.
    const InputOutputMap *io = doc->inputOutputMap();
    const TeachingSettings *teach = doc->teachingSettings();
    if (s.kind == Nothing && !doc->isLocked())
        ;       // "Nothing playing" says it all
    else if (io != nullptr && io->outputInhibited())
    {
        s.lead = tr("BLIND");
        s.role = StateColours::Blind;
    }
    else if (teach != nullptr && teach->holdsOutput())
    {
        s.lead = tr("HELD");
        s.role = StateColours::Warn;
    }
    else if (s.kind == Preview)
    {
        s.lead = treeCue && replaying(st) ? tr("REPLAY") : tr("PREVIEW");
        s.role = StateColours::Standby;
    }
    else
    {
        s.lead = tr("LIVE");
        s.role = StateColours::Live;
    }
    if (io != nullptr && io->blackout())
        s.what += kDot + tr("Blackout is on");
    return s;
}

QString OnView::whyNextIsNot(const Doc *doc)
{
    // Operate and Rehearsal: the footer's cue is what GO plays, never in doubt.
    if (doc == nullptr || doc->mode() != Doc::Design || doc->showControl() == nullptr)
        return QString();
    const ShowControl *sc = doc->showControl();
    const Chaser *list = sc->cueList(QString());
    const State s = now(doc);
    if (list == nullptr || s.kind == Nothing)
        return QString();
    if (s.kind == Running && list->isRunning())
        return QString();       // that list is what shows: its next is next
    const int next = sc->standbyStep(list);
    if (next >= 0 && next < list->steps().count() && sc->standbySubCue(list) < 0)
        if (const Cue *c = doc->showTree()->cue(s.cue))
            if (c->collection == list->steps().at(next).fid)
                return QString();       // the very cue on view
    return tr("Grey: the rig pictures show something else now (%1). GO still plays this.").arg(s.what);
}

/****************************************************************************
 * The tag
 ****************************************************************************/

namespace
{
const QColor kBacking(18, 20, 26, 225);
constexpr int kPad = 6;
constexpr int kCamera = 17;
}

OnViewTag::OnViewTag(Doc *doc, QWidget *picture)
    : QWidget(picture)
    , m_doc(doc)
    , m_picture(picture)
    , m_timer(new QTimer(this))
{
    setObjectName(QStringLiteral("onViewTag"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    QFont f = font();
    f.setPixelSize(12);
    setFont(f);
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, &OnViewTag::refresh);
    // At once on a pick; the rest at the next tick.
    if (ShowTreeController *st = m_doc->showTree())
    {
        connect(st, &ShowTreeController::previewChanged, this, &OnViewTag::refresh);
        connect(st, &ShowTreeController::editedCueChanged, this, &OnViewTag::refresh);
    }
    picture->installEventFilter(this);
    if (QAbstractScrollArea *scroll = qobject_cast<QAbstractScrollArea *>(picture))
        scroll->viewport()->installEventFilter(this);
    refresh();
}

void OnViewTag::setMargins(int left, int bottom)
{
    if (left == m_left && bottom == m_bottom)
        return;
    m_left = left;
    m_bottom = bottom;
    place();
}

void OnViewTag::setFollowsOutput(bool on)
{
    m_follows = on;
    m_text.clear();
    refresh();
}

QFont OnViewTag::leadFont() const
{
    QFont f = font();
    f.setBold(true);
    return f;
}

void OnViewTag::refresh()
{
    if (!m_text.isEmpty() && !isVisible())
        return;         // showEvent() catches up
    OnView::State s;
    if (m_follows)
        s = OnView::now(m_doc);
    else
        s.what = tr("Live is off: the lights' own colours, no cue");
    const QColor ink = AppUtil::readableColor(StateColours::fill(s.role), kBacking.toRgb(), kBacking.toRgb());
    if (s.text() == m_text && ink == m_ink)
        return;
    m_text = s.text();
    m_lead = s.lead;
    m_what = s.what;
    m_ink = ink;
    setAccessibleName(tr("On view: %1").arg(m_text));
    place();
    update();
}

void OnViewTag::place()
{
    // The plot scrolls under its scroll bars: the corner of what shows.
    const QAbstractScrollArea *scroll = qobject_cast<const QAbstractScrollArea *>(m_picture);
    const QRect area = scroll != nullptr ? scroll->viewport()->geometry() : m_picture->rect();
    const int lead = m_lead.isEmpty() ? 0 : QFontMetrics(leadFont()).horizontalAdvance(m_lead) + kPad;
    const int want = kPad + kCamera + kPad + lead + fontMetrics().horizontalAdvance(m_what) + kPad + 2;
    // Never over the middle of the picture, where the stage is.
    const int most = qMax(120, area.width() / 2 - m_left - 30);
    const int h = fontMetrics().height() + 6;
    setGeometry(area.left() + m_left, area.bottom() + 1 - h - m_bottom, qMin(want, most), h);
}

void OnViewTag::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(kBacking);
    p.drawRoundedRect(rect(), 4, 4);

    // A video camera, side on: its body and its lens.
    p.setBrush(m_ink);
    const qreal cy = height() / 2.0;
    p.drawRoundedRect(QRectF(kPad, cy - 4.5, 11, 9), 2, 2);
    QPainterPath lens;
    lens.moveTo(kPad + 12, cy);
    lens.lineTo(kPad + 17, cy - 4);
    lens.lineTo(kPad + 17, cy + 4);
    lens.closeSubpath();
    p.drawPath(lens);

    int x = kPad + kCamera + kPad;
    if (!m_lead.isEmpty())
    {
        p.setFont(leadFont());
        p.setPen(m_ink);
        p.drawText(QRect(x, 0, width() - x, height()), Qt::AlignVCenter | Qt::AlignLeft, m_lead);
        x += p.fontMetrics().horizontalAdvance(m_lead) + kPad;
    }
    p.setFont(font());
    p.setPen(QColor(225, 228, 235));
    const int room = width() - x - kPad;
    p.drawText(QRect(x, 0, room, height()), Qt::AlignVCenter | Qt::AlignLeft,
               fontMetrics().elidedText(m_what, Qt::ElideRight, room));
}

void OnViewTag::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    refresh();
    m_timer->start();
}

void OnViewTag::hideEvent(QHideEvent *ev)
{
    m_timer->stop();
    QWidget::hideEvent(ev);
}

bool OnViewTag::eventFilter(QObject *watched, QEvent *ev)
{
    if (watched != this && ev->type() == QEvent::Resize)
        place();
    return QWidget::eventFilter(watched, ev);
}
