/*
  Q Light Controller Plus
  showtreecommandchange.cpp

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

/* After a change made with the mouse, a key or a board: the line that would
   have made the same one (UX-92). The two trees, before and after, are read,
   so a menu, a drag, a page's field and a fader all say it without knowing
   the words. The line has to explain the whole change: what it says is made
   on a copy of the tree before, which must then be the tree after, else
   there is no line. */

#include <QXmlStreamWriter>
#include <algorithm>
#include <QBuffer>
#include <QSet>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "monitorproperties.h"
#include "timecodesource.h"
#include "timecodecues.h"
#include "cuelistclip.h"
#include "crewcalls.h"
#include "rehearsal.h"
#include "fadeshape.h"
#include "function.h"
#include "doc.h"

using namespace ShowTree;

/** What one cue's change reads as, and where its cues are said. */
struct ShowTreeCommand::CueWords
{
    enum Where
    {
        After,          //!< skip 1.0.5 thru 1.0.8
        Before,         //!< cue 1.0.5 thru 1.0.8 Towers dimmer Half; not named when selected
        CueLook,        //!< cue look colour Blue, cue 1.0.5 thru 1.0.8 look colour Blue
        Selected,       //!< the selected cue only: link 1.0.9
        Whole           //!< with its cue at kCue: note 1.0.5 "Wait"
    };
    Where where;
    QString words;
    bool operator==(const CueWords &o) const { return where == o.where && words == o.words; }
};

/** Where a line that names its cue itself says it. */
static constexpr QChar kCue(0x1);

static QString secondsText(uint ms)
{
    return QString::number(ms / 1000.0, 'g', 6);
}

static bool isPlain(const QString &text)
{
    return !text.isEmpty() && text == text.simplified() && !text.contains(QLatin1Char('"'));
}

static QByteArray textOf(QList<Production> productions)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartElement(QStringLiteral("ShowTree"));
    for (Production &p : productions)
    {
        for (CueList &l : p.lists)
        {
            // What a bake makes is not the change.
            l.chaser = Function::invalidId();
            for (Cue &c : l.cues)
                c.collection = Function::invalidId();
        }
        saveXML(&w, p);
    }
    w.writeEndElement();
    return xml;
}

QList<quint32> ShowTreeCommand::cuesReached(const QList<Production> &before, const QList<quint32> &cues) const
{
    auto text = [](const Cue &cue) {
        CueList list;
        list.cues << cue;
        Production p;
        p.lists << list;
        return textOf({ p });
    };
    QHash<quint32, const Cue *> was;
    for (const Production &p : before)
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                was.insert(c.id, &c);
    QList<quint32> out;
    for (quint32 id : cues)
    {
        const Cue *now = m_st->cue(id), *old = was.value(id, nullptr);
        if (now != nullptr && old != nullptr && text(*old) == text(*now))
            out << id;
    }
    return out;
}

QString ShowTreeCommand::typedLooks(const QList<Look> &was, const QList<Look> &now, QList<Look> *made) const
{
    auto in = [](const QList<Look> &looks, const QString &key) -> const Look * {
        for (const Look &l : looks)
            if (l.key == key)
                return &l;
        return nullptr;
    };
    auto effects = [](const QList<Look> &looks) {
        return std::count_if(looks.begin(), looks.end(), [](const Look &l) { return isEffectKey(l.key); });
    };
    QStringList words;
    for (const Look &l : was)
    {
        if (in(now, l.key) != nullptr)
            continue;
        const QString word = typedAttribute(l.key);
        // `effect clear` is every effect there.
        if (word.isEmpty() || (isEffectKey(l.key) && (effects(was) != 1 || effects(now) != 0)))
            return QString();
        words << word + QStringLiteral(" clear");
    }
    for (const Look &l : now)
    {
        const Look *old = in(was, l.key);
        if (old != nullptr && *old == l)
            continue;
        QString said;
        const bool sameValue = old != nullptr && old->palettes == l.palettes && old->own == l.own
                               && old->none == l.none && old->value == l.value;
        if (sameValue || (old != nullptr && isEffectKey(l.key) && old->own == l.own && old->sameTiming(l)))
        {
            // Only its times, or an effect's own settings.
            QString word = typedAttribute(l.key);
            if (isEffectKey(l.key) && l.palettes.count() == 1)
            {
                const quint32 source = m_effectSettings.source ? m_effectSettings.source(l.palettes.first())
                                                               : l.palettes.first();
                word = typedPalette(source);
            }
            if (sameValue)
            {
                said = typedTiming(l, *old);
            }
            else if (m_effectSettings.typed && l.palettes.count() == 1 && old->palettes.count() == 1)
            {
                said = m_effectSettings.typed(old->palettes.first(), l.palettes.first());
                if (effects(now) == 1)
                    word = typedAttribute(l.key);       // effect speed 2: the one there
            }
            said = said.isEmpty() || word.isEmpty() ? QString() : word + QLatin1Char(' ') + said;
        }
        if (said.isEmpty() && !sameValue)
        {
            Look value = l;
            if (old != nullptr && old->sameTiming(l))
                value.takeTiming(Look());               // what is there keeps its times
            said = typedLook(value);
        }
        if (said.isEmpty())
            return QString();
        words << said;
    }
    *made = now;
    return words.join(QLatin1Char(' '));
}

QString ShowTreeCommand::typedLayers(const Cue &was, const Cue &now, const Context &context, QList<Layer> *made,
                                     bool *selected) const
{
    *selected = false;
    QList<const Layer *> gone, come;
    QList<QPair<const Layer *, const Layer *>> changed;
    for (const Layer &l : was.layers)
        if (now.layer(l.id) == nullptr)
            gone << &l;
    for (const Layer &l : now.layers)
    {
        const Layer *old = was.layer(l.id);
        if (old == nullptr)
            come << &l;
        else if (old->looks != l.looks || old->release != l.release || old->name != l.name
                 || !(old->target == l.target) || old->reusable != l.reusable)
            changed << qMakePair(old, &l);
    }
    // One layer for several, or several for one: the same lights as before.
    auto lights = [](const QList<const Layer *> &layers) {
        QStringList out;
        for (const Layer *l : layers)
            for (const Target &t : l->pieces())
                out << t.signature();
        out.sort();
        return out;
    };
    QList<const Layer *> from = gone, to = come;
    for (const QPair<const Layer *, const Layer *> &p : changed)
    {
        from << p.first;
        to << p.second;
    }
    auto names = [this](const QList<const Layer *> &layers) {
        QStringList out;
        for (const Layer *l : layers)
        {
            const QString t = typedTarget(l->target);
            if (t.isEmpty())
                return QStringList();
            out << t;
        }
        return out;
    };
    if (from.count() != to.count() && !from.isEmpty() && !to.isEmpty() && qMin(from.count(), to.count()) == 1
        && lights(from) == lights(to))
    {
        *made = now.layers;
        *selected = true;
        const QStringList said = names(from);
        return said.isEmpty() ? QString()
                              : (from.count() == 1 ? QStringLiteral("split ") : QStringLiteral("merge "))
                                    + said.join(QStringLiteral(", "));
    }
    if ((gone.isEmpty() ? 0 : 1) + (come.isEmpty() ? 0 : 1) + (changed.isEmpty() ? 0 : 1) != 1)
        return QString();

    if (!gone.isEmpty())
    {
        // A child goes with its parent.
        QList<const Layer *> top;
        for (const Layer *l : gone)
            if (l->parent == invalidId() || now.layer(l->parent) != nullptr)
                top << l;
        for (const Layer *l : gone)
            made->removeIf([l](const Layer &m) { return m.id == l->id; });
        const QStringList said = names(top);
        return said.isEmpty() ? QString() : QStringLiteral("delete layer ") + said.join(QStringLiteral(", "));
    }

    if (!come.isEmpty())
    {
        QStringList targets;
        QString words;
        for (const Layer *l : come)
        {
            QString target, does;
            if (l->reusable != invalidId())
            {
                const ReusableLayer *r = m_st->reusableLayer(l->reusable);
                if (r == nullptr || come.count() > 1)
                    return QString();
                *made = now.layers;
                *selected = true;
                const QString name = typedName(r->name, reusableNames());
                return name.isEmpty() ? QString() : QStringLiteral("use ") + name;
            }
            if (l->target.isOpaque())
            {
                const Function *f = m_doc->function(l->target.function);
                target = f == nullptr ? QString() : typedName(f->name(), functionNames());
                does = QStringLiteral("function");
            }
            else
            {
                target = typedTarget(l->target);
                if (l->parent != invalidId())
                {
                    const Layer *parent = now.layer(l->parent);
                    const QString in = parent == nullptr ? QString() : typedTarget(parent->target);
                    target = target.isEmpty() || in.isEmpty() || come.count() > 1 ? QString()
                                                                                  : target + QStringLiteral(" in ") + in;
                }
                QList<Look> looks;
                does = typedLooks(QList<Look>(), l->looks, &looks);
                if (does.isEmpty() && !l->looks.isEmpty())
                    return QString();
            }
            if (target.isEmpty() || (!targets.isEmpty() && does != words))
                return QString();
            targets << target;
            words = does;
            // Only what the line makes: a name, a Release or a place it
            // carries on from is not in it.
            Layer m;
            m.id = l->id;
            m.target = l->target;
            m.looks = l->looks;
            m.parent = l->parent;
            made->insert(qMin(int(l - now.layers.constData()), int(made->count())), m);
        }
        const QString who = targets.join(QStringLiteral(", "));
        if (words == QLatin1String("function"))
            return QStringLiteral("function ") + who;
        return words.isEmpty() ? QStringLiteral("layer ") + who : who + QLatin1Char(' ') + words;
    }

    QStringList targets;
    QList<quint32> ids;
    QString words, verb;
    for (const QPair<const Layer *, const Layer *> &p : changed)
    {
        const Layer &a = *p.first, &b = *p.second;
        const int kinds = (a.looks != b.looks ? 1 : 0) + (a.release != b.release ? 1 : 0) + (a.name != b.name ? 1 : 0)
                          + (!(a.target == b.target) ? 1 : 0) + (a.reusable != b.reusable ? 1 : 0);
        Layer *m = nullptr;
        for (Layer &l : *made)
            if (l.id == a.id)
                m = &l;
        if (kinds != 1 || m == nullptr)
            return QString();
        QString does, v;
        if (a.looks != b.looks)
        {
            does = typedLooks(a.looks, b.looks, &m->looks);
            if (does.isEmpty())
                return QString();
        }
        else if (a.release != b.release)
        {
            v = QStringLiteral("release ");
            m->release = b.release;
        }
        else if (a.reusable != b.reusable)
        {
            if (b.reusable != invalidId() || context.layer != a.id)
                return QString();
            m->reusable = b.reusable;
            m->unlinkedFrom = b.unlinkedFrom;
            *selected = true;
            return QStringLiteral("unlink");
        }
        else if (a.name != b.name)
        {
            if (context.layer != a.id || (!b.name.isEmpty() && !isPlain(b.name)))
                return QString();
            m->name = b.name;
            *selected = true;
            return QStringLiteral("name \"%1\"").arg(b.name);
        }
        else
        {
            // Groups put in or taken out: all of one kind.
            auto minus = [](const Target &x, const Target &y) {
                Target d = x;
                for (quint32 g : y.groups)
                    d.groups.removeAll(g);
                for (quint32 s : y.sets)
                    d.sets.removeAll(s);
                for (quint32 f : y.fixtures)
                    d.fixtures.removeAll(f);
                return d;
            };
            const Target in = minus(b.target, a.target), out = minus(a.target, b.target);
            if (changed.count() > 1 || in.isEmpty() == out.isEmpty())
                return QString();
            m->target = b.target;
            m->continues = b.continues;
            *selected = true;
            const QString what = typedTarget(in.isEmpty() ? out : in), where = typedTarget(a.target);
            if (what.isEmpty() || where.isEmpty())
                return QString();
            return in.isEmpty() ? QStringLiteral("remove %1 from %2").arg(what, where)
                                : QStringLiteral("add %1 to %2").arg(what, where);
        }
        if (!targets.isEmpty() && (does != words || v != verb))
            return QString();
        words = does;
        verb = v;
        ids << a.id;
        const QString target = a.target.isOpaque() ? QString() : typedTarget(a.target);
        if (target.isEmpty())
            return QString();
        targets << target;
    }
    const QString who = targets.join(QStringLiteral(", "));
    if (!verb.isEmpty())
    {
        *selected = true;
        return verb + who;
    }
    // The layers selected take a line that starts with the attribute.
    if (context.layers.count() > 1 && context.layers.count() == ids.count())
    {
        bool all = true;
        for (const QPair<quint32, quint32> &l : context.layers)
            all = all && l.first == now.id && ids.contains(l.second);
        if (all)
        {
            *selected = true;
            return words;
        }
    }
    return who + QLatin1Char(' ') + words;
}

QString ShowTreeCommand::typedTextColour(const QString &hex)
{
    if (hex.isEmpty())
        return QStringLiteral("none");
    const QString name = textColourName(hex).toLower();
    QString back;
    return !name.contains(QLatin1Char(' ')) && parseTextColour(name, &back) && back == hex ? name : hex;
}

bool ShowTreeCommand::typedCue(const CueList &list, const Cue &was, const Cue &now, const Context &context, Cue *made,
                               QList<CueWords> *said) const
{
    bool ok = true;
    auto add = [&](CueWords::Where where, const QString &words) {
        ok = ok && !words.isEmpty();
        *said << CueWords { where, words };
    };
    auto onOff = [&](bool Cue::*field, const QString &on, const QString &off) {
        if (was.*field == now.*field)
            return;
        made->*field = now.*field;
        add(CueWords::After, now.*field ? on : off);
    };
    onOff(&Cue::skip, QStringLiteral("skip"), QStringLiteral("unskip"));
    onOff(&Cue::noMoveInBlack, QStringLiteral("nomib"), QStringLiteral("allowmib"));
    onOff(&Cue::needsWork, QStringLiteral("needswork"), QStringLiteral("needswork off"));
    onOff(&Cue::fast, QStringLiteral("fast"), QStringLiteral("fast off"));
    onOff(&Cue::mixOverlap, QStringLiteral("mix"), QStringLiteral("mix off"));
    onOff(&Cue::tcAnchor, QStringLiteral("anchor"), QStringLiteral("anchor off"));
    onOff(&Cue::focusCall, QStringLiteral("venuefocus"), QStringLiteral("venuefocus off"));
    onOff(&Cue::override, QStringLiteral("override"), QStringLiteral("override off"));
    if (was.subGo != now.subGo)
    {
        made->subGo = now.subGo;
        add(CueWords::Selected, now.subGo ? QStringLiteral("subgo") : QStringLiteral("subgo off"));
    }
    if (was.mode != now.mode)
    {
        made->mode = now.mode;
        add(CueWords::After, now.mode == CueMode::Track ? QStringLiteral("track")
                             : now.mode == CueMode::Block ? QStringLiteral("block")
                             : now.mode == CueMode::CueOnly ? QStringLiteral("cueonly") : QStringLiteral("default"));
    }
    if (was.fadeIn != now.fadeIn || was.fadeOut != now.fadeOut)
    {
        made->fadeIn = now.fadeIn;
        made->fadeOut = now.fadeOut;
        const QString in = secondsText(now.fadeIn), out = secondsText(now.fadeOut);
        add(CueWords::After, was.fadeOut == now.fadeOut ? QStringLiteral("fade in ") + in
                             : was.fadeIn == now.fadeIn ? QStringLiteral("fade out ") + out
                             : in == out ? QStringLiteral("fade ") + in
                                         : QStringLiteral("fade in %1 out %2").arg(in, out));
    }
    if (was.fadeShape != now.fadeShape)
    {
        made->fadeShape = now.fadeShape;
        const QString curve = typedCurve(now.fadeShape);
        add(CueWords::After, curve.isEmpty() ? QString() : QStringLiteral("curve ") + curve);
    }
    if (was.hold != now.hold)
    {
        made->hold = now.hold;
        add(CueWords::After, now.hold == Function::infiniteSpeed() ? QStringLiteral("hold go")
                                                                   : QStringLiteral("hold ") + secondsText(now.hold));
    }
    if (was.follow != now.follow || was.wait != now.wait)
    {
        made->follow = now.follow;
        made->wait = now.wait;
        add(CueWords::Before, !list.isSubCues() ? QString()
                              : !now.follow ? QStringLiteral("subgo")
                              : now.wait == 0 ? QStringLiteral("follow")
                                              : QStringLiteral("follow ") + secondsText(now.wait));
    }
    if (was.colour != now.colour)
    {
        made->colour = now.colour;
        add(CueWords::After, QStringLiteral("textcolour ") + typedTextColour(now.colour));
    }
    if (was.blocking != now.blocking)
    {
        made->blocking = now.blocking;
        QString name;
        if (now.blocking == invalidId())
            name = QStringLiteral("track");
        else if (now.blocking == MonitorProperties::defaultBlocking())
            name = QStringLiteral("default");
        else
            for (const MonitorProperties::BlockingSet &b : m_doc->monitorProperties()->blockingSets())
                if (b.id == now.blocking && isPlain(b.name))
                    name = QStringLiteral("\"%1\"").arg(b.name);
        add(CueWords::After, name.isEmpty() ? QString() : QStringLiteral("blocking ") + name);
    }
    if (was.link != now.link || was.loop != now.loop)
    {
        made->link = now.link;
        made->loop = now.loop;
        const QString to = numbersOf(list, { now.link });
        add(now.isLoop() ? CueWords::Whole : CueWords::Selected,
            now.link == invalidId() ? (was.isLoop() ? QStringLiteral("loop off") : QStringLiteral("link off"))
            : to.isEmpty() ? QString()
            : now.isLink() ? QStringLiteral("link ") + to
                           : QStringLiteral("loop %1 thru %2 %3").arg(to, kCue, now.loop == Cue::LoopUntilGo
                                                                                   ? QStringLiteral("go")
                                                                                   : QString::number(now.loop)));
    }
    if (was.timecode != now.timecode)
    {
        made->timecode = now.timecode;
        const int fps = m_doc->timecodeSource() != nullptr ? m_doc->timecodeSource()->fps() : 30;
        qint32 back = -1;
        const QString at = TimecodeCues::format(now.timecode, fps);
        add(CueWords::After, now.timecode < 0 ? QStringLiteral("timecode none")
                             : TimecodeCues::parse(at, fps, &back) && back == now.timecode
                                 ? QStringLiteral("timecode ") + at : QString());
    }
    if (was.calledAt != now.calledAt)
    {
        made->calledAt = now.calledAt;
        qint32 back = -1;
        const QString at = CueListClip::formatTime(now.calledAt);
        add(CueWords::After, now.calledAt < 0 ? QStringLiteral("called none")
                             : Rehearsal::parseTime(at, &back) && back == now.calledAt
                                 ? QStringLiteral("called at ") + at : QString());
    }
    if (was.timelineAction != now.timelineAction || was.timelineShow != now.timelineShow
        || was.timelineAt != now.timelineAt)
    {
        made->timelineAction = now.timelineAction;
        made->timelineShow = now.timelineShow;
        made->timelineAt = now.timelineAt;
        const Function *show = m_doc->function(now.timelineShow);
        QString does;
        if (now.timelineAction == TimelineAction::None)
            does = QStringLiteral("none");
        else if (now.timelineAction == TimelineAction::Stop)
            does = QStringLiteral("stop");
        else if (now.timelineAction == TimelineAction::Jump)
            does = isPlain(now.timelineAt) ? QStringLiteral("jump \"%1\"").arg(now.timelineAt) : QString();
        else if ((show == nullptr || isPlain(show->name())) && (now.timelineAt.isEmpty() || isPlain(now.timelineAt)))
            does = QStringLiteral("play")
                   + (show == nullptr ? QString() : QStringLiteral(" \"%1\"").arg(show->name()))
                   + (now.timelineAt.isEmpty() ? QString() : QStringLiteral(" from \"%1\"").arg(now.timelineAt));
        add(CueWords::Selected, does.isEmpty() ? QString() : QStringLiteral("timeline ") + does);
    }
    if (was.calls != now.calls)
    {
        made->calls = now.calls;
        add(CueWords::After, typedCall(was.calls, now.calls));
    }
    if (was.name != now.name)
    {
        made->name = now.name;
        // A hit by the word for what is selected: not each has a number.
        add(list.looks ? CueWords::Selected : CueWords::Whole,
            !isPlain(now.name) ? QString() : list.looks ? QStringLiteral("name \"%1\"").arg(now.name)
                                                        : QStringLiteral("cue %1 rename \"%2\"").arg(kCue, now.name));
    }
    if (was.note != now.note)
    {
        made->note = now.note;
        add(CueWords::Whole, !now.note.isEmpty() && !isPlain(now.note)
                                 ? QString() : QStringLiteral("note %1 \"%2\"").arg(kCue, now.note));
    }
    if (was.folder != now.folder)
    {
        // Into a folder that has a hit already, or out of them all.
        made->folder = now.folder;
        add(CueWords::Selected, !isPlain(now.name) || (!now.folder.isEmpty() && !isPlain(now.folder))
                                    ? QString() : QStringLiteral("hit \"%1\" in \"%2\"").arg(now.name, now.folder));
    }
    if (was.includes != now.includes)
    {
        // One cue put in at the end, or one taken out: the word does both.
        made->includes = now.includes;
        QList<quint32> less = was.includes, more = now.includes;
        if (less.count() > more.count())
            std::swap(less, more);
        QList<quint32> other = more;
        for (quint32 id : less)
            other.removeOne(id);
        const bool one = other.count() == 1 && more.count() == less.count() + 1
                         && (now.includes.count() < was.includes.count() || now.includes.last() == other.first());
        const QString number = one ? numbersOf(list, other) : QString();
        add(CueWords::Selected, number.isEmpty() ? QString() : QStringLiteral("include ") + number);
    }
    if (was.looks != now.looks)
    {
        const QString looks = typedLooks(was.looks, now.looks, &made->looks);
        add(CueWords::CueLook, looks.isEmpty() ? QString() : QStringLiteral("look ") + looks);
    }
    bool layers = was.layers.count() != now.layers.count();
    for (int i = 0; !layers && i < now.layers.count(); ++i)
    {
        const Layer &a = was.layers.at(i), &b = now.layers.at(i);
        layers = a.id != b.id || a.looks != b.looks || a.release != b.release || a.name != b.name
                 || !(a.target == b.target) || a.reusable != b.reusable;
    }
    if (layers)
    {
        bool selected = false;
        const QString words = typedLayers(was, now, context, &made->layers, &selected);
        add(selected ? CueWords::Selected : CueWords::Before, words);
    }
    return ok;
}

QString ShowTreeCommand::typedCall(const QList<CrewCall> &was, const QList<CrewCall> &now) const
{
    // One station's call: put in, changed or taken away.
    auto of = [](const QList<CrewCall> &calls, quint32 station) {
        for (const CrewCall &c : calls)
            if (c.station == station)
                return c;
        return CrewCall();
    };
    QList<quint32> stations;
    for (const QList<CrewCall> &calls : { was, now })
        for (const CrewCall &c : calls)
            if (!stations.contains(c.station) && !(of(was, c.station) == of(now, c.station)))
                stations << c.station;
    if (stations.count() != 1 || m_doc->crewCalls() == nullptr)
        return QString();
    QString name;
    for (const CrewCalls::Station &s : m_doc->crewCalls()->stations())
        if (s.id == stations.first())
            name = s.name;
    if (!isPlain(name))
        return QString();
    const CrewCall a = of(was, stations.first()), b = of(now, stations.first());
    QString line = QStringLiteral("call \"%1\"").arg(name);
    if (b.station == invalidId())
        return line + QStringLiteral(" none");
    for (const auto &part : { qMakePair(QStringLiteral("standby"), &CrewCall::standby),
                              qMakePair(QStringLiteral("go"), &CrewCall::go) })
        if (a.*part.second != b.*part.second)
        {
            if (!(b.*part.second).isEmpty() && !isPlain(b.*part.second))
                return QString();
            line += QStringLiteral(" %1 \"%2\"").arg(part.first, b.*part.second);
        }
    return line;
}

bool ShowTreeCommand::typedSong(const CueList &was, const CueList &now, const QList<quint32> &added,
                                const Context &context, CueList *made, QString *line) const
{
    auto same = [](const SectionHead &a, const SectionHead &b) {
        return a.key == b.key && a.cue == b.cue && a.name == b.name && a.start == b.start && a.note == b.note;
    };
    QList<const SectionHead *> changed;     // as they are now
    for (const SectionHead &n : now.sections)
        if (std::none_of(was.sections.begin(), was.sections.end(), [&](const SectionHead &o) { return same(o, n); }))
            changed << &n;
    if (changed.isEmpty() && now.sections.count() == was.sections.count())
        return true;
    made->sections = now.sections;
    if (changed.count() != 1 || now.sections.count() < was.sections.count())
        return false;
    const SectionHead &n = *changed.first();
    SectionHead o;                          // a scheme's song needs none until it has a name
    o.key = n.key;
    o.cue = n.cue;
    for (const SectionHead &h : was.sections)
        if (h.key == n.key && h.cue == n.cue)
            o = h;
    if (n.start != o.start || (n.name != o.name) == (n.note != o.note) || (!n.name.isEmpty() && !isPlain(n.name)))
        return false;
    if (!added.isEmpty())
    {
        // + Section, at the end of the list.
        if (added.count() != 1 || now.cues.last().id != added.first() || context.list != now.id || n.name.isEmpty()
            || !now.cues.last().looks.isEmpty() || !now.cues.last().layers.isEmpty())
            return false;
        *line = QStringLiteral("section \"%1\"").arg(n.name);
        return true;
    }
    const QList<Section> song = context.list == now.id ? songsCalled(now.id, QString(), context) : QList<Section>();
    const bool selected = song.count() == 1
                          && (n.key.isEmpty() ? song.first().headCue == n.cue : song.first().key == n.key);
    if (!selected || (!n.note.isEmpty() && n.note != o.note && !isPlain(n.note)))
        return false;
    *line = n.name != o.name ? QStringLiteral("section rename \"%1\"").arg(n.name)
                             : QStringLiteral("note song \"%1\"").arg(n.note);
    return true;
}

QString ShowTreeCommand::typedNewCues(const QList<Production> &before, const CueList &was, const CueList &now,
                                      const QList<quint32> &added) const
{
    const int first = now.indexOf(added.first()), n = int(added.count());
    for (int i = 0; i < n; ++i)
        if (first + i >= now.cues.count() || now.cues.at(first + i).id != added.at(i))
            return QString();
    // Nothing in it yet: + Cue's.
    const Cue &made = now.cues.at(first);
    if (n == 1 && made.looks.isEmpty() && made.layers.isEmpty() && made.includes.isEmpty() && made.note.isEmpty()
        && !made.follow && made.reusable == invalidId())
    {
        const QString plus = now.isSubCues() ? QStringLiteral("sub +") : QStringLiteral("cue +");
        return made.name.isEmpty() ? plus : isPlain(made.name) ? QStringLiteral("%1 \"%2\"").arg(plus, made.name)
                                                                : QString();
    }
    // A reusable cue put in.
    if (n == 1 && made.reusable != invalidId() && !now.isSubCues())
    {
        const ReusableCue *r = m_st->reusableCue(made.reusable);
        const QString name = r == nullptr ? QString() : typedName(r->name, reusableNames());
        return name.isEmpty() ? QString() : QStringLiteral("use ") + name;
    }
    // The cues before them once more: dup.
    if (first < n)
        return QString();
    auto sameLooks = [](const QList<Look> &a, const QList<Look> &b) {
        // An effect's or a value's one-off is the copy's own.
        bool same = a.count() == b.count();
        for (int i = 0; same && i < a.count(); ++i)
            same = a.at(i).key == b.at(i).key && a.at(i).palettes.count() == b.at(i).palettes.count()
                   && a.at(i).none == b.at(i).none && a.at(i).value == b.at(i).value && a.at(i).sameTiming(b.at(i));
        return same;
    };
    for (int i = 0; i < n; ++i)
    {
        const Cue &a = now.cues.at(first - n + i), &b = now.cues.at(first + i);
        bool same = was.cue(a.id) != nullptr && a.name == b.name && a.mode == b.mode && a.fadeIn == b.fadeIn
                    && a.fadeOut == b.fadeOut && a.hold == b.hold && a.layers.count() == b.layers.count()
                    && sameLooks(a.looks, b.looks);
        for (int l = 0; same && l < a.layers.count(); ++l)
            same = a.layers.at(l).target == b.layers.at(l).target && a.layers.at(l).release == b.layers.at(l).release
                   && sameLooks(a.layers.at(l).looks, b.layers.at(l).looks);
        if (!same)
            return QString();
    }
    // On point numbers where the others could have made room: that is what it asks.
    const bool asks = !ShowTreeController::pasteInsertionIn(before, n, now.cues.at(first - 1).id, true,
                                                            ShowTreeController::MakeRoom).others.isEmpty();
    return asks ? QStringLiteral("dup points") : QStringLiteral("dup");
}

bool ShowTreeCommand::typedMove(const QList<Production> &before, const CueList &was, const CueList &now,
                                CueList *made, QString *line) const
{
    QList<int> at;          // the cues as they are, by their place before
    QList<quint32> renamed;
    for (const Cue &c : now.cues)
    {
        at << was.indexOf(c.id);
        if (was.cues.at(at.last()).number != c.number)
            renamed << c.id;
    }
    const bool moved = !std::is_sorted(at.begin(), at.end());
    if (!moved && renamed.isEmpty())
        return true;
    for (int i = 0; i < now.cues.count(); ++i)
    {
        const Cue *c = made->cue(now.cues.at(i).id);
        Cue m = *c;
        m.number = now.cues.at(i).number;
        made->cues.removeAt(made->indexOf(m.id));
        made->cues.insert(i, m);
    }
    if (now.looks)
        return false;
    // As one drag: the block that moved, after the cue it is after now.
    if (moved && !renamed.isEmpty())
    {
        const int first = now.indexOf(renamed.first()), n = int(renamed.count());
        for (const bool after : { true, false })
        {
            const int anchor = after ? first - 1 : first + n;
            QList<Production> ps = before;
            if (anchor < 0 || anchor >= now.cues.count()
                || !ShowTreeController::moveCuesIn(ps, renamed, now.cues.at(anchor).id, after))
                continue;
            for (const Production &p : std::as_const(ps))
                if (const CueList *l = p.list(now.id))
                {
                    bool same = l->cues.count() == now.cues.count();
                    for (int i = 0; same && i < now.cues.count(); ++i)
                        same = l->cues.at(i).id == now.cues.at(i).id && l->cues.at(i).number == now.cues.at(i).number;
                    if (same)
                    {
                        // Typed, it would ask whether the others make room.
                        const bool asks = !ShowTreeController::moveInsertionIn(before, renamed, now.cues.at(anchor).id, after,
                                                                               ShowTreeController::MakeRoom).others.isEmpty();
                        *line = QStringLiteral("move %1 %2 %3")
                                    .arg(numbersOf(was, renamed),
                                         after ? QStringLiteral("after") : QStringLiteral("before"),
                                         numbersOf(was, { now.cues.at(anchor).id }));
                        if (asks)
                            *line += QStringLiteral(" points");
                        return true;
                    }
                }
        }
    }
    // One cue's number typed, or dragged where only its number says it.
    if (renamed.count() != 1 || now.isSubCues() || now.cue(renamed.first())->number.isEmpty())
        return false;
    *line = QStringLiteral("renumber %1 to %2").arg(numbersOf(was, renamed), now.cue(renamed.first())->number);
    return true;
}

QString ShowTreeCommand::typedChange(const QList<Production> &before, const Context &context) const
{
    const QList<Production> &after = m_st->productions();
    QList<Production> made = before;
    if (before.count() != after.count())
        return QString();

    QString line;           // a list's own change, or cues made, gone or moved
    const CueList *in = nullptr;
    QList<quint32> cues;    // the cues changed, all of list in
    QList<CueWords> words;  // what each of them reads as
    auto one = [&line](const QString &text) {
        const bool first = line.isEmpty();
        line = text;
        return first && !text.isEmpty();
    };
    for (int pi = 0; pi < after.count(); ++pi)
    {
        const Production &was = before.at(pi), &now = after.at(pi);
        Production &m = made[pi];
        if (was.id != now.id)
            return QString();
        if (was.name != now.name)
        {
            m.name = now.name;
            if (!one(isPlain(was.name) && isPlain(now.name)
                         ? QStringLiteral("production \"%1\" rename \"%2\"").arg(was.name, now.name) : QString()))
                return QString();
        }
        if (was.mainList != now.mainList)
        {
            m.mainList = now.mainList;
            if (!one(context.list == now.mainList ? QStringLiteral("main") : QString()))
                return QString();
        }
        // Cues deleted take their sub-cues and hits with them.
        QSet<quint32> gone;
        for (const CueList &l : was.lists)
        {
            const CueList *n = now.list(l.id);
            for (const Cue &c : l.cues)
                if (n == nullptr ? !l.isSubCues() : n->cue(c.id) == nullptr)
                    gone.insert(c.id);
        }
        for (const CueList &l : was.lists)
            if (now.list(l.id) == nullptr)
            {
                if (!l.isSubCues() || !gone.contains(l.subOf))
                    return QString();
                m.lists.removeIf([&l](const CueList &x) { return x.id == l.id; });
            }
        // A first song gives a production its numbering in the same step.
        const CueList *selected = now.list(context.list);
        const bool firstSong = selected != nullptr && was.list(context.list) != nullptr
                               && was.numbering == Numbering::None && now.numbering == Numbering::ShowPartIteration
                               && selected->sections.count() > was.list(context.list)->sections.count();
        if (was.numbering != now.numbering)
        {
            m.numbering = now.numbering;
            const QString how = now.numbering == Numbering::ShowPartIteration ? QStringLiteral("show.part.iteration")
                                : now.numbering == Numbering::Hundreds ? QStringLiteral("hundreds")
                                : now.numbering == Numbering::Manual ? QStringLiteral("free") : QStringLiteral("none");
            if (!firstSong && !one(context.production != now.id ? QString() : QStringLiteral("numbering ") + how))
                return QString();
        }
        for (const CueList &n : now.lists)
        {
            const CueList *o = was.list(n.id);
            if (o == nullptr)
            {
                // A new cue list, or a cue's first sub-cue.
                const bool sub = n.isSubCues() && n.cues.count() == 1 && n.cues.first().layers.isEmpty()
                                 && n.cues.first().looks.isEmpty() && !n.cues.first().follow;
                const bool plain = !n.isSubCues() && !n.looks && n.cues.isEmpty() && isPlain(n.name);
                if (!one(sub ? QStringLiteral("sub +") : plain ? QStringLiteral("list \"%1\"").arg(n.name) : QString()))
                    return QString();
                m.lists.insert(qMin(int(&n - now.lists.constData()), int(m.lists.count())), n);
                continue;
            }
            CueList *ml = m.list(n.id);
            const bool selectedList = context.list == n.id;
            if (o->name != n.name)
            {
                ml->name = n.name;
                if (n.looks || n.isSubCues() || !isPlain(o->name) || !isPlain(n.name)
                    || !one(QStringLiteral("list \"%1\" rename \"%2\"").arg(o->name, n.name)))
                    return QString();
            }
            if (o->moveInBlack != n.moveInBlack)
            {
                ml->moveInBlack = n.moveInBlack;
                if (!one(!selectedList ? QString()
                         : n.moveInBlack == MoveInBlack::On ? QStringLiteral("mib on list")
                         : n.moveInBlack == MoveInBlack::Off ? QStringLiteral("mib off list")
                                                             : QStringLiteral("mib show list")))
                    return QString();
            }
            if (o->mode != n.mode)
            {
                ml->mode = n.mode;
                if (!one(!selectedList ? QString() : n.mode == ListMode::Tracking ? QStringLiteral("track list")
                                                                                 : QStringLiteral("block list")))
                    return QString();
            }
            if (o->note != n.note)
            {
                ml->note = n.note;
                if (!one(!selectedList || (!n.note.isEmpty() && !isPlain(n.note))
                             ? QString() : QStringLiteral("note list \"%1\"").arg(n.note)))
                    return QString();
            }
            if (o->folders != n.folders && n.looks)
            {
                // New Folder; the first hit in one takes it off this list.
                ml->folders = n.folders;
                const bool made = context.production == now.id && n.folders.count() == o->folders.count() + 1
                                  && n.folders.mid(0, o->folders.count()) == o->folders && isPlain(n.folders.last());
                if (n.folders.count() >= o->folders.count()
                    && !one(made ? QStringLiteral("hit folder \"%1\"").arg(n.folders.last()) : QString()))
                    return QString();
            }
            if (o->colour != n.colour)
            {
                ml->colour = n.colour;
                if (!one(!selectedList ? QString()
                                       : QStringLiteral("textcolour %1 list").arg(typedTextColour(n.colour))))
                    return QString();
            }
            if (o->baseCue != n.baseCue)
            {
                ml->baseCue = n.baseCue;
                if (!one(n.baseCue != invalidId() && context.cue == n.baseCue ? QStringLiteral("base") : QString()))
                    return QString();
            }
            if (o->loop != n.loop && n.isSubCues())
            {
                ml->loop = n.loop;
                if (!one(!selectedList && context.cue != n.subOf ? QString()
                         : n.loop ? QStringLiteral("subend loop") : QStringLiteral("subend stop")))
                    return QString();
            }
            if (o->followTimecode != n.followTimecode || o->timecodeClock != n.timecodeClock)
            {
                ml->followTimecode = n.followTimecode;
                ml->timecodeClock = n.timecodeClock;
                const QString clock = n.timecodeClock == TimecodeClock::Timeline ? QStringLiteral("timeline follow")
                                                                                 : QStringLiteral("timecode follow");
                if (!one(!selectedList || (o->timecodeClock != n.timecodeClock && !n.followTimecode) ? QString()
                         : n.followTimecode ? clock : clock + QStringLiteral(" off")))
                    return QString();
            }

            // Cues gone.
            QList<quint32> removed, added;
            for (const Cue &c : o->cues)
                if (n.cue(c.id) == nullptr)
                    removed << c.id;
            for (const Cue &c : n.cues)
                if (o->cue(c.id) == nullptr)
                    added << c.id;
            if (!removed.isEmpty())
            {
                QList<quint32> named;
                for (quint32 id : removed)
                {
                    const Cue *c = o->cue(id);
                    if (!o->looks || c->scope != HitScope::Cue || !gone.contains(c->scopeOf))
                        named << id;
                    ml->cues.removeIf([id](const Cue &x) { return x.id == id; });
                }
                // A hit's number went with it: its name isn't enough.
                if (!named.isEmpty()
                    && (o->looks || !one(QStringLiteral("delete ") + numbersOf(*o, named))))
                    return QString();
            }
            QString song;           // made, renamed, its note
            if (!typedSong(*o, n, added, context, ml, &song) || (!song.isEmpty() && !one(song)))
                return QString();
            if (!added.isEmpty())
            {
                if (song.isEmpty() && !one(removed.isEmpty() && !n.looks ? typedNewCues(before, *o, n, added) : QString()))
                    return QString();
                for (quint32 id : added)
                    ml->cues.insert(qMin(n.indexOf(id), int(ml->cues.count())), *n.cue(id));
            }

            // Cues in another order: the fewest that moved.
            if (removed.isEmpty() && added.isEmpty())
            {
                QString moves;
                if (!typedMove(before, *o, n, ml, &moves) || (!moves.isEmpty() && !one(moves)))
                    return QString();
            }

            // Cues as they were, but for what the line says.
            for (const Cue &c : n.cues)
            {
                const Cue *w = o->cue(c.id);
                Cue *mc = ml->cue(c.id);
                if (w == nullptr || mc == nullptr)
                    continue;
                QList<CueWords> said;
                if (!typedCue(*o, *w, c, context, mc, &said))
                    return QString();
                if (said.isEmpty())
                    continue;
                if (said.count() > 1 || !line.isEmpty() || (in != nullptr && in != o)
                    || (!words.isEmpty() && !(words.first() == said.first())))
                    return QString();
                in = o;
                words << said.first();
                cues << c.id;
            }
        }
    }

    if (!cues.isEmpty())
    {
        const CueWords w = words.first();
        QList<quint32> selected = context.cues.count() > 1 ? context.cues : QList<quint32>({ context.cue });
        std::sort(selected.begin(), selected.end());
        QList<quint32> these = cues;
        std::sort(these.begin(), these.end());
        const bool isSelected = these == selected;
        const QString numbers = numbersOf(*in, cues);
        // A hit that is no cue's has none: said where it is the one selected.
        if (numbers.isEmpty() && !(isSelected && (w.where == CueWords::Before || w.where == CueWords::Selected)))
            return QString();
        // A look typed on several cues goes only where it doesn't track in.
        const CueList *now = m_st->cueList(in->id);
        if ((w.where == CueWords::Before || w.where == CueWords::CueLook) && cues.count() > 1 && now != nullptr
            && oneTracksItAlready(*in, *now, cues))
            return QString();
        switch (w.where)
        {
        case CueWords::After:
            line = w.words + QLatin1Char(' ') + numbers;
            break;
        case CueWords::Before:
            // One cue not selected: `cue 1.0.5 Towers…` would name it.
            if (!isSelected && cues.count() < 2)
                return QString();
            line = isSelected ? w.words : QStringLiteral("cue %1 %2").arg(numbers, w.words);
            break;
        case CueWords::CueLook:
            if (!isSelected && cues.count() < 2)
                return QString();
            line = cues.count() < 2 ? QStringLiteral("cue ") + w.words
                                    : QStringLiteral("cue %1 %2").arg(numbers, w.words);
            break;
        case CueWords::Selected:
            if (!isSelected || cues.count() > 1)
                return QString();
            line = w.words;
            break;
        case CueWords::Whole:
            if (cues.count() > 1)
                return QString();
            line = QString(w.words).replace(kCue, numbers);
            break;
        }
    }
    // Nothing else changed that the line doesn't say.
    return !line.isEmpty() && textOf(made) == textOf(after) ? line : QString();
}
