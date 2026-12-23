/*
  Q Light Controller Plus - qlcconsole
  controlsearch.cpp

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

#include <QBuffer>
#include <QKeySequence>
#include <QRegularExpression>
#include <QXmlStreamWriter>

#include <algorithm>

#include "vcframepageshortcut.h"
#include "boardtransport.h"
#include "vceffectcontrol.h"
#include "vcxypadfixture.h"
#include "virtualconsole.h"
#include "controlsearch.h"
#include "surfacelayout.h"
#include "surfacepages.h"
#include "fixturegroup.h"
#include "inputpatch.h"
#include "deskrecord.h"
#include "chaserstep.h"
#include "controlmap.h"
#include "efxfixture.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "scenevalue.h"
#include "surfacemap.h"
#include "patchlist.h"
#include "rgbmatrix.h"
#include "vcwidget.h"
#include "vcslider.h"
#include "vcxypad.h"
#include "vcindex.h"
#include "vcframe.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "efx.h"
#include "doc.h"

#include "showtreecontroller.h"

namespace
{
bool isMovement(int group)
{
    return group == QLCChannel::Pan || group == QLCChannel::Tilt;
}

bool isLight(int group)
{
    return group == QLCChannel::Intensity || group == QLCChannel::Colour;
}

/** The functions @p f plays: components() of a scene, an EFX or a matrix is
 *  its fixtures' ids, and those are no functions. */
QList<quint32> partsOf(const Function *f)
{
    if (f == nullptr || f->type() == Function::SceneType || f->type() == Function::EFXType
        || f->type() == Function::RGBMatrixType)
        return QList<quint32>();
    return f->components();
}

/** A listener of this computer's or the board's own: while it has a control,
 *  nothing of the show works there. */
bool isFixedOwner(ControlOwners::Kind kind)
{
    return kind == ControlOwners::Desk || kind == ControlOwners::Shift || kind == ControlOwners::StopChord
           || kind == ControlOwners::Pad;
}

/** What an effect's look can work on: everything but the fixture's setup. */
bool isLook(int group)
{
    return group != QLCChannel::Maintenance && group != QLCChannel::Nothing && group != QLCChannel::NoGroup;
}
}

ControlSearch::ControlSearch(Doc *doc, const QString &text)
    : m_doc(doc)
    , m_words(text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts))
{
    if (parseAddress(text, &m_universe, &m_channel))
    {
        m_address = true;
        const quint32 id = m_doc->fixtureForAddress((m_universe << 9) | m_channel);
        const Fixture *fx = m_doc->fixture(id);
        if (fx != nullptr)
        {
            m_fixtures.insert(id);
            m_fixtureChannel = m_channel - fx->address();
        }
    }
    else if (text.simplified().size() >= 3)     // two letters are in half the rig's names
    {
        for (const Fixture *fx : m_doc->fixtures())
            if (matches(fx->name()))
                m_fixtures.insert(fx->id());
    }
}

bool ControlSearch::parseAddress(const QString &text, quint32 *universe, quint32 *channel)
{
    // "3 45" alone could be anything; with a U it is an address.
    static const QRegularExpression dotted(QStringLiteral("^u?\\s*(\\d{1,4})\\s*[./]\\s*(\\d{1,3})$"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression spoken(QStringLiteral("^u(?:niverse)?\\s*(\\d{1,4})[\\s,]+(?:ch(?:annel)?\\s*)?"
                                                          "(\\d{1,3})$"),
                                           QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = dotted.match(text.trimmed());
    if (!m.hasMatch())
        m = spoken.match(text.trimmed());
    if (!m.hasMatch())
        return false;
    const quint32 u = m.captured(1).toUInt(), c = m.captured(2).toUInt();
    if (u < 1 || c < 1 || c > 512)
        return false;
    *universe = u - 1;
    *channel = c - 1;
    return true;
}

bool ControlSearch::matches(const QString &text) const
{
    if (m_words.isEmpty())
        return false;
    for (const QString &w : m_words)
        if (!text.contains(w, Qt::CaseInsensitive))
            return false;
    return true;
}

ControlSearch::Rank ControlSearch::nameRank(const QString &name) const
{
    const QString text = m_words.join(QLatin1Char(' '));
    return name.compare(text, Qt::CaseInsensitive) == 0 ? Exact
           : name.startsWith(text, Qt::CaseInsensitive) ? NameStart : Name;
}

/*****************************************************************************
 * What moves a fixture
 *****************************************************************************/

QString ControlSearch::fixtureText(quint32 fixture, quint32 channel) const
{
    const Fixture *fx = m_doc->fixture(fixture);
    if (fx == nullptr)
        return QString();
    return m_address ? tr("%1 (%2)").arg(fx->name(), PatchList::dmxAddress(fx->universe(),
                                                                          fx->address() + channel + 1))
                     : fx->name();
}

QString ControlSearch::movedByChannel(quint32 fixture, quint32 channel) const
{
    if (!m_fixtures.contains(fixture) || (m_address && channel != m_fixtureChannel))
        return QString();
    return fixtureText(fixture, channel);
}

QString ControlSearch::movedByValue(const SceneValue &value) const
{
    return movedByChannel(value.fxi, value.channel);
}

QString ControlSearch::movedByKind(quint32 fixture, bool (*kind)(int group)) const
{
    if (!m_fixtures.contains(fixture))
        return QString();
    if (m_address)
    {
        const Fixture *fx = m_doc->fixture(fixture);
        const QLCChannel *ch = fx != nullptr ? fx->channel(m_fixtureChannel) : nullptr;
        if (ch == nullptr || !kind(int(ch->group())))
            return QString();
    }
    return fixtureText(fixture, m_fixtureChannel);
}

QString ControlSearch::movedByGroup(quint32 groupId) const
{
    const FixtureGroup *g = m_doc->fixtureGroup(groupId);
    if (g == nullptr || m_fixtures.isEmpty())
        return QString();
    for (quint32 id : g->fixtureList())
    {
        const QString text = movedByKind(id, isLight);
        if (!text.isEmpty())
            return text;
    }
    return QString();
}

QString ControlSearch::movedBy(quint32 id)
{
    if (m_fixtures.isEmpty())
        return QString();
    const auto known = m_moved.constFind(id);
    if (known != m_moved.constEnd())
        return known.value();
    m_moved.insert(id, QString());          // a function that holds itself ends here
    const Function *f = m_doc->function(id);
    if (f == nullptr)
        return QString();

    QString text;
    if (const Scene *scene = qobject_cast<const Scene *>(f))
    {
        for (const SceneValue &v : scene->values())
            if (!(text = movedByValue(v)).isEmpty())
                break;
        // Its looks: only the ones that write a fixture asked for are worked out.
        const QList<quint32> looks = text.isEmpty() ? scene->palettes() : QList<quint32>();
        for (quint32 pid : looks)
        {
            QLCPalette *look = m_doc->palette(pid);
            if (look == nullptr)
                continue;
            QList<quint32> written;
            for (quint32 fx : scene->writtenFixtures(pid))
                if (m_fixtures.contains(fx))
                    written << fx;
            if (written.isEmpty())
                continue;
            if (look->type() == QLCPalette::Effect)
                text = movedByKind(written.first(), isLook);
            else
                for (const SceneValue &v : look->valuesFromFixtures(m_doc, written, scene))
                    if (!(text = movedByValue(v)).isEmpty())
                        break;
            if (!text.isEmpty())
                break;
        }
    }
    else if (const EFX *efx = qobject_cast<const EFX *>(f))
    {
        for (const EFXFixture *ef : efx->fixtures())
            if (!(text = movedByKind(ef->head().fxi, ef->mode() == EFXFixture::PanTilt ? isMovement : isLight)).isEmpty())
                break;
    }
    else if (const RGBMatrix *matrix = qobject_cast<const RGBMatrix *>(f))
        text = movedByGroup(matrix->fixtureGroup());
    else if (const Chaser *chaser = qobject_cast<const Chaser *>(f))
    {
        // A sequence keeps its values in its steps.
        for (const ChaserStep &step : chaser->steps())
        {
            for (const SceneValue &v : step.values)
                if (!(text = movedByValue(v)).isEmpty())
                    break;
            if (!text.isEmpty())
                break;
        }
    }
    if (text.isEmpty())
        for (quint32 part : partsOf(f))
            if (part != id && !(text = movedBy(part)).isEmpty())
                break;
    m_moved.insert(id, text);
    return text;
}

/*****************************************************************************
 * The Virtual Console
 *****************************************************************************/

QString ControlSearch::movedByWidget(const VcWidget &w, QObject *live)
{
    QString text;
    for (const QPair<quint32, quint32> &ch : w.levelChannels)
        if (w.mode == QLatin1String("Level") && !(text = movedByChannel(ch.first, ch.second)).isEmpty())
            return text;
    if (w.mode == QLatin1String("GroupMaster") && !(text = movedByGroup(w.group)).isEmpty())
        return text;
    if (const VCXYPad *pad = qobject_cast<const VCXYPad *>(live))
        for (const VCXYPadFixture &pf : pad->fixtures())
            if (!(text = movedByKind(pf.head().fxi, isMovement)).isEmpty())
                return text;
    for (quint32 f : w.allFunctions())
        if (!(text = movedBy(f)).isEmpty())
            return text;
    for (quint32 h : w.hits)
        if (!(text = movedBy(m_doc->showTree()->lookFunction(h))).isEmpty())
            return text;
    if (w.follows)
        if (const ShowTree::CueList *l = m_doc->showTree()->cueList(w.follow))
            return movedBy(l->chaser);
    return QString();
}

QList<ControlSearch::WidgetMatch> ControlSearch::widgets(VirtualConsole *vc)
{
    QList<WidgetMatch> out;
    if (vc == nullptr || m_words.isEmpty())
        return out;
    // What each widget runs and hears, as it saves it (the VcIndex Show Review reads).
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter writer(&buffer);
        vc->saveXML(&writer);
    }
    const VcIndex index = VcIndex::fromXml(xml);

    auto pageName = [vc](const VcWidget &frame, int page) {
        const VCFrame *f = qobject_cast<const VCFrame *>(vc->widget(frame.id));
        const QList<VCFramePageShortcut *> pages = f != nullptr ? f->shortcuts() : QList<VCFramePageShortcut *>();
        return page >= 0 && page < pages.size() ? pages.at(page)->name() : tr("Page %1").arg(page + 1);
    };
    // "Busking ▸ Page: 2 ▸ Movers": the frames round it, outermost first.
    auto whereOf = [&index, &pageName](int i) {
        QStringList parts;
        while (i >= 0 && i < index.widgets.size() && index.widgets.at(i).parent >= 0)
        {
            const VcWidget &frame = index.widgets.at(index.widgets.at(i).parent);
            if (frame.multipage)
                parts.prepend(pageName(frame, index.widgets.at(i).page));
            if (frame.parent >= 0)
                parts.prepend(frame.caption.isEmpty() ? tr("Frame") : frame.caption);
            i = index.widgets.at(i).parent;
        }
        return parts.join(QStringLiteral(" ▸ "));
    };
    const QString text = m_words.join(QLatin1Char(' '));
    ControlMap *cm = m_doc->controlMap();
    ShowTreeController *tree = m_doc->showTree();

    for (int i = 0; i < index.widgets.size(); ++i)
    {
        const VcWidget &w = index.widgets.at(i);
        VCWidget *live = vc->widget(w.id);
        if (live == nullptr)            // the console itself, its settings
            continue;
        const QString type = VCWidget::typeToString(live->type());

        // What it does, in the order a person would say it.
        QStringList jobs;
        for (quint32 h : w.hits)
            jobs << tr("Hit: %1").arg(tree->hitName(h));
        if (w.hits.isEmpty())
            for (quint32 f : w.allFunctions())
                if (const Function *fn = m_doc->function(f))
                    jobs << tr("%1: %2").arg(Function::typeToString(fn->type()), fn->name());
        if (w.type == QLatin1String("Button"))
        {
            if (w.action == QLatin1String("Blackout"))
                jobs = QStringList(tr("Blackout"));
            else if (w.action == QLatin1String("StopAll"))
                jobs = QStringList(tr("Stop all functions"));
        }
        else if (w.type == QLatin1String("CueRunner"))
        {
            const ShowTree::CueList *l = w.follows ? tree->cueList(w.follow) : nullptr;
            jobs << (l != nullptr ? tr("GO, Sub GO, Back: %1").arg(l->name)
                                  : tr("GO, Sub GO, Back: the current production"));
        }
        if (w.mode == QLatin1String("GroupMaster"))
        {
            const FixtureGroup *g = m_doc->fixtureGroup(w.group);
            jobs << tr("Group master: %1").arg(g != nullptr ? g->name() : tr("(gone)"));
        }
        else if (w.mode == QLatin1String("GrandMaster"))
            jobs << tr("Grand Master");
        else if (w.mode == QLatin1String("Submaster"))
            jobs << tr("Submaster");
        if (const VCSlider *slider = qobject_cast<const VCSlider *>(live))
            if (slider->sliderMode() == VCSlider::EffectControl)
            {
                const VCEffectControl c = slider->effectControl();
                const QLCPalette *p = c.target == VCEffectControl::TargetPalette ? m_doc->palette(c.palette) : nullptr;
                const FixtureGroup *g = m_doc->fixtureGroup(c.group);
                jobs << tr("Effect %1: %2").arg(VCEffectControl::roleName(c.role),
                                                p != nullptr ? p->name() : g != nullptr ? g->name()
                                                                                       : tr("the current effect"));
            }

        WidgetMatch m;
        m.widget = w.id;
        m.name = w.caption.simplified().isEmpty() ? type : w.caption.simplified();
        m.where = whereOf(i);
        m.what = jobs.isEmpty() ? type : jobs.join(QStringLiteral(", "));
        m.rank = Other + 1;
        auto better = [&m](Rank rank, const QString &what = QString()) {
            if (int(rank) >= m.rank)
                return;
            m.rank = rank;
            if (!what.isEmpty())
                m.what = what;
        };

        if (matches(w.caption))
            better(nameRank(w.caption));
        for (const VcBinding &b : w.bindings)
        {
            const QKeySequence seq(b.key);
            if (!b.key.isEmpty()
                && (b.key.compare(text, Qt::CaseInsensitive) == 0
                    || seq.toString(QKeySequence::NativeText).compare(text, Qt::CaseInsensitive) == 0))
                better(Key, tr("Key %1 · %2").arg(seq.toString(QKeySequence::NativeText), m.what));
            if (!b.hasInput || cm == nullptr)
                continue;
            const quint32 ch = b.channel & 0xFFFF;      // a paged input's page is in the upper bits
            const QString control = cm->controlName(b.universe, ch);
            if (m_address && b.universe == m_universe && ch == m_channel)
                better(Input, tr("On input %1.%2 (%3) · %4").arg(b.universe + 1).arg(ch + 1).arg(control, m.what));
            else if (matches(control))
                better(Input, tr("On %1 · %2").arg(control, m.what));
        }
        for (const QString &job : std::as_const(jobs))
            if (matches(job))
                better(Job, job);
        if (m_address && m.rank > Address)
        {
            // The slider or pad set on that very channel before what plays it.
            for (const QPair<quint32, quint32> &c : w.levelChannels)
                if (w.mode == QLatin1String("Level") && !movedByChannel(c.first, c.second).isEmpty())
                {
                    better(Address, tr("Sets %1").arg(movedByChannel(c.first, c.second)));
                    break;
                }
        }
        if (m.rank > Contents)
            // What it plays: a cue in its list, a scene in its collection.
            for (quint32 f : w.allFunctions())
            {
                for (quint32 part : partsOf(m_doc->function(f)))
                    if (const Function *p = m_doc->function(part))
                        if (matches(p->name()))
                        {
                            better(Contents, tr("Holds %1 · %2").arg(p->name(), m.what));
                            break;
                        }
            }
        if (m.rank > Moves)
        {
            const QString moved = movedByWidget(w, live);
            if (!moved.isEmpty())
                better(Moves, tr("Moves %1 · %2").arg(moved, m.what));
        }
        if (m.rank > Other && matches(m.name + QLatin1Char(' ') + type + QLatin1Char(' ') + m.what
                                      + QLatin1Char(' ') + m.where))
            better(Other);
        if (m.rank <= Other)
            out << m;

        // A page of it by its own name.
        const VCFrame *frame = w.multipage ? qobject_cast<const VCFrame *>(live) : nullptr;
        const QList<VCFramePageShortcut *> pages = frame != nullptr ? frame->shortcuts() : QList<VCFramePageShortcut *>();
        for (int p = 0; p < pages.size(); ++p)
            if (matches(pages.at(p)->name()))
            {
                WidgetMatch page;
                page.widget = w.id;
                page.page = p;
                page.name = pages.at(p)->name();
                page.what = tr("A page of %1").arg(m.name);
                page.where = whereOf(i);
                page.rank = nameRank(pages.at(p)->name());
                out << page;
            }
    }
    std::stable_sort(out.begin(), out.end(), [](const WidgetMatch &a, const WidgetMatch &b) { return a.rank < b.rank; });
    return out;
}

/*****************************************************************************
 * The boards
 *****************************************************************************/

QString ControlSearch::movedByOwner(const ControlOwners::Owner &owner)
{
    if (m_fixtures.isEmpty())
        return QString();
    ShowTreeController *tree = m_doc->showTree();
    if (owner.kind == ControlOwners::Trigger)
    {
        switch (owner.target.type)
        {
            case ControlMap::FunctionTarget:
                return movedBy(owner.target.id);
            case ControlMap::CueListTarget:
            case ControlMap::CueListBackTarget:
            {
                const ShowTree::CueList *l = tree->cueList(owner.target.id);
                return l != nullptr ? movedBy(l->chaser) : QString();
            }
            case ControlMap::CueTarget:
            case ControlMap::HitTarget:
            {
                const ShowTree::Cue *c = tree->cue(owner.target.id);
                return c != nullptr ? movedBy(c->collection) : QString();
            }
            case ControlMap::FlashGroupTarget:
            case ControlMap::GroupLevelTarget:
                return movedByGroup(owner.target.id);
            default:
                return QString();
        }
    }
    VirtualConsole *vc = VirtualConsole::instance();
    const VCWidget *widget = owner.kind == ControlOwners::VCInput ? qobject_cast<const VCWidget *>(owner.widget.data())
                                                                  : nullptr;
    if (widget == nullptr || vc == nullptr)
        return QString();
    // That widget, read as the Virtual Console's own search reads it.
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter writer(&buffer);
        writer.writeStartElement(QStringLiteral("VirtualConsole"));
        const_cast<VCWidget *>(widget)->saveXML(&writer);
        writer.writeEndElement();
    }
    const VcIndex index = VcIndex::fromXml(xml);
    return index.widgets.isEmpty() ? QString() : movedByWidget(index.widgets.first(), owner.widget.data());
}

QString ControlSearch::jobOf(const ControlOwners::Owner &owner) const
{
    if (owner.kind == ControlOwners::Desk && owner.index >= 0)
        return DeskRecord::roleName(DeskRecord::Role(owner.index));
    return owner.target.isValid() ? m_doc->controlMap()->targetName(owner.target) : owner.thing;
}

void ControlSearch::boardControls(const SurfaceMapView *view, QList<BoardMatch> *out)
{
    const quint32 universe = view->universe();
    const SurfaceLayout &layout = view->layout();
    const QList<SurfaceLayout::Control> controls = layout.controls();
    ControlMap *cm = m_doc->controlMap();
    DeskRecord *desk = m_doc->deskRecord();
    BoardTransport *bt = cm->transport();
    const PageSet pages = view->pageSet();
    const QString board = m_doc->inputOutputMap()->inputPatch(universe) != nullptr
                              ? m_doc->inputOutputMap()->inputPatch(universe)->profileName() : layout.name();

    QList<quint32> channels;
    for (const SurfaceLayout::Control &c : controls)
        channels << c.channel << c.also;
    const QHash<quint32, QList<ControlOwners::Owner>> owners = ControlOwners::ownersOn(m_doc, universe, channels);
    auto face = [&layout](quint32 ch) { return layout.faceHeardOn(ch); };

    // The board's modes, each with its name and the key that brings it.
    struct ModeKey { BoardTransport::Mode mode; QString name; QString key; };
    QList<ModeKey> modes;
    if (bt != nullptr && bt->isBoard(universe))
    {
        const quint32 toggle = layout.transportKey(QStringLiteral("mode"));
        auto keyOf = [&](const char *name) {
            for (auto it = layout.modeKeys().constBegin(); it != layout.modeKeys().constEnd(); ++it)
                if (it.value() == QLatin1String(name))
                    return face(it.key());
            return QString();
        };
        const QString two = toggle != 0xFFFFFFFF ? face(toggle) : QString();
        const QString cues = keyOf("cues"), timeline = keyOf("timeline"), showTree = keyOf("showtree"),
                      build = keyOf("build"), speed = keyOf("speed");
        modes << ModeKey{ BoardTransport::Cues, tr("Cues"), cues.isEmpty() ? two : cues };
        if (!timeline.isEmpty() || !two.isEmpty())
            modes << ModeKey{ BoardTransport::Timeline, tr("Timeline"), timeline.isEmpty() ? two : timeline };
        if (!showTree.isEmpty())
            modes << ModeKey{ BoardTransport::ShowTree, tr("Show Tree"), showTree };
        if (!build.isEmpty())
            modes << ModeKey{ BoardTransport::Build, tr("Build"), build };
        if (!speed.isEmpty())
            modes << ModeKey{ BoardTransport::Speed, tr("Speed"), speed };
    }
    const BoardTransport::Mode now = bt != nullptr ? bt->mode(universe) : BoardTransport::Cues;
    // "Show Tree mode: press F3 first"; several: "Cues or Timeline mode". Empty in the mode that is on.
    auto modeNeeds = [&modes, now](const QList<int> &in) {
        if (in.isEmpty() || in.size() == modes.size())
            return QString();
        QStringList names;
        for (int i : in)
        {
            if (modes.at(i).mode == now)
                return tr("%1 mode, on now").arg(modes.at(i).name);
            names << modes.at(i).name;
        }
        const ModeKey &first = modes.at(in.first());
        return first.key.isEmpty() ? tr("%1 mode").arg(names.join(tr(" or ")))
                                   : tr("%1 mode: press %2 first").arg(first.name, first.key);
    };

    for (const SurfaceLayout::Control &c : controls)
    {
        QList<BoardMatch> found;
        auto add = [&](const QString &job, const QString &needs, const ControlOwners::Owner *owner) {
            BoardMatch m;
            m.universe = universe;
            m.channel = c.channel;
            m.drawn = true;
            m.name = c.face;
            m.what = job;
            m.where = board;
            m.needs = needs;
            m.rank = Other + 1;
            if (owner != nullptr)
            {
                m.kind = owner->kind;
                m.role = owner->index;
            }
            const QString text = m_words.join(QLatin1Char(' '));
            if (matches(job))
                m.rank = nameRank(job);
            else if (matches(c.face))
                m.rank = c.face.compare(text, Qt::CaseInsensitive) == 0 ? Name : Job;
            else if (m_address && universe == m_universe && c.hears(m_channel))
            {
                m.rank = Input;
                m.what = tr("Input %1.%2 · %3").arg(universe + 1).arg(m_channel + 1).arg(job);
            }
            else if (owner != nullptr)
            {
                const QString moved = movedByOwner(*owner);
                if (!moved.isEmpty())
                {
                    m.rank = Moves;
                    m.what = tr("Moves %1 · %2").arg(moved, job);
                }
            }
            if (m.rank > Other && matches(c.face + QLatin1Char(' ') + job + QLatin1Char(' ') + needs
                                          + QLatin1Char(' ') + board))
                m.rank = Other;
            if (m.rank <= Other)
                found << m;
        };

        QList<ControlOwners::Owner> mine;
        const QList<quint32> heard = QList<quint32>(c.also) << c.channel;
        for (quint32 ch : heard)
            for (const ControlOwners::Owner &o : owners.value(ch))
            {
                bool seen = false;
                for (const ControlOwners::Owner &m : std::as_const(mine))
                    seen = seen || m.sameAs(o);
                if (!seen)
                    mine << o;
            }
        // This computer's own job on it, or the board's: the show's are kept but do nothing here.
        QString fixedJob;
        for (const ControlOwners::Owner &o : std::as_const(mine))
            if (isFixedOwner(o.kind) && fixedJob.isEmpty())
                fixedJob = jobOf(o);
        const bool triggered = std::any_of(mine.cbegin(), mine.cend(), [](const ControlOwners::Owner &o) {
            return o.kind == ControlOwners::Trigger;
        });

        // The board's modes: what the key does in each; its own job is there in the rest.
        QList<int> freeIn;
        QStringList words;
        QList<QList<int> > wordsIn;
        for (int i = 0; i < modes.size(); ++i)
        {
            QString w = bt->jobWords(universe, c.channel, modes.at(i).mode);
            // A job given to a strip's MUTE or SOLO stands before the group's.
            if (modes.at(i).mode == BoardTransport::Cues && triggered
                && (layout.strips().mute.contains(c.channel) || layout.strips().solo.contains(c.channel)))
                w.clear();
            // Build has F1 and F2 with SHIFT held; alone they keep the job they have.
            const bool onlyWithShift = modes.at(i).mode == BoardTransport::Build
                                       && (c.channel == layout.transportKey(QStringLiteral("addScene"))
                                           || c.channel == layout.transportKey(QStringLiteral("addEfx")));
            if (w.isEmpty() || onlyWithShift)
                freeIn << i;
            if (w.isEmpty())
                continue;
            const int at = int(words.indexOf(w));
            if (at < 0)
            {
                words << w;
                wordsIn << (QList<int>() << i);
            }
            else
                wordsIn[at] << i;
        }
        for (int i = 0; i < words.size(); ++i)
            add(words.at(i), modeNeeds(wordsIn.at(i)), nullptr);

        for (const ControlOwners::Owner &o : std::as_const(mine))
        {
            QStringList needs;
            bool everyMode = false;
            if (!fixedJob.isEmpty() && !isFixedOwner(o.kind))
            {
                add(jobOf(o), tr("not on this computer: the key is %1 here").arg(fixedJob), &o);
                continue;
            }
            if (o.kind == ControlOwners::Desk && o.index >= 0)
            {
                const DeskRecord::Role role = DeskRecord::Role(o.index);
                // The emergency stop and the hazard keys: no mode of the board takes them.
                everyMode = role == DeskRecord::Stop || DeskRecord::isHazardRole(role);
                if (role == DeskRecord::Stop && desk->chordGuardsStop(universe, c.channel))
                {
                    const quint32 partner = desk->chordPartnerOf(universe, c.channel);
                    if (partner != 0xFFFFFFFF)
                        needs << tr("hold %1 too").arg(face(partner));
                }
                else if (role == DeskRecord::Stop && desk->shiftGuardsStop(universe))
                    needs << tr("hold %1").arg(face(layout.shiftChannel()));
            }
            if (o.target.isValid() && ControlMap::isGuardedJob(o.target.type))
                needs << tr("hold %1").arg(desk->hasShift(universe) ? face(layout.shiftChannel()) : tr("Shift"));
            const QString mode = everyMode ? QString() : modeNeeds(freeIn);
            if (!mode.isEmpty())
                needs.prepend(mode);
            if (o.kind == ControlOwners::Trigger && !cm->isPlaceLive(o.place))
                needs << tr("works %1").arg(ControlOwners::placeName(m_doc, o.place));
            add(jobOf(o), needs.join(QStringLiteral(", ")), &o);
        }

        // Its surface pages (Design).
        for (const PageSet::Page &p : pages.pages())
            for (const PageSet::Binding &b : p.controls)
                if (c.hears(b.channel) && b.param != QLatin1String("none"))
                    add(b.text(), p.key != 0xFFFFFFFF ? tr("page %1 in Design: press %2 first").arg(p.name, face(p.key))
                                                      : tr("page %1 in Design").arg(p.name), nullptr);
        for (const PageSet::Binding &b : pages.always())
            if (c.hears(b.channel) && b.param != QLatin1String("none"))
                add(b.text(), tr("in Design"), nullptr);

        // Only the board's own word for it (a PMJ key), or none: found by its name.
        if (words.isEmpty() && mine.isEmpty())
            add(view->jobText(c.channel).isEmpty() ? tr("Free") : view->jobText(c.channel), QString(), nullptr);

        // One line for a job said twice (a page and its always).
        for (const BoardMatch &m : std::as_const(found))
        {
            const bool twice = std::any_of(out->cbegin(), out->cend(), [&m](const BoardMatch &o) {
                return o.universe == m.universe && o.channel == m.channel && o.what == m.what && o.needs == m.needs;
            });
            if (!twice)
                *out << m;
        }
    }
}

void ControlSearch::otherControls(const QSet<quint32> &drawn, QList<BoardMatch> *out)
{
    ControlMap *cm = m_doc->controlMap();
    QMap<quint32, QList<quint32> > byUniverse;
    for (quint64 key : ControlOwners::controls(m_doc))
        if (!drawn.contains(quint32(key >> 32)))
            byUniverse[quint32(key >> 32)] << quint32(key);
    for (auto it = byUniverse.constBegin(); it != byUniverse.constEnd(); ++it)
    {
        const QHash<quint32, QList<ControlOwners::Owner>> owners = ControlOwners::ownersOn(m_doc, it.key(), it.value());
        for (quint32 ch : it.value())
            for (const ControlOwners::Owner &o : owners.value(ch))
            {
                BoardMatch m;
                m.universe = it.key();
                m.channel = ch;
                m.kind = o.kind;
                m.role = o.index;
                m.name = cm->controlName(it.key(), ch);
                m.what = jobOf(o);
                m.where = it.key() == ControlMap::KeyboardUniverse ? tr("Computer keyboard")
                                                                  : tr("Universe %1").arg(it.key() + 1);
                m.rank = Other + 1;
                if (matches(m.what))
                    m.rank = nameRank(m.what);
                else if (matches(m.name))
                    m.rank = Job;
                else if (m_address && it.key() == m_universe && ch == m_channel)
                    m.rank = Input;
                else
                {
                    const QString moved = movedByOwner(o);
                    if (!moved.isEmpty())
                    {
                        m.rank = Moves;
                        m.what = tr("Moves %1 · %2").arg(moved, m.what);
                    }
                }
                if (m.rank <= Other)
                    *out << m;
            }
    }
}

QList<ControlSearch::BoardMatch> ControlSearch::controls(const QList<SurfaceMapView *> &views)
{
    QList<BoardMatch> out;
    if (m_words.isEmpty() || m_doc->controlMap() == nullptr)
        return out;
    QSet<quint32> drawn;
    for (const SurfaceMapView *view : views)
    {
        drawn.insert(view->universe());
        boardControls(view, &out);
    }
    otherControls(drawn, &out);
    std::stable_sort(out.begin(), out.end(), [](const BoardMatch &a, const BoardMatch &b) { return a.rank < b.rank; });
    return out;
}
