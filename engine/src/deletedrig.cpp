/*
  qlcconsole
  deletedrig.cpp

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

#include <QSet>
#include <QSignalBlocker>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "deletedrig.h"

#include "channelsgroup.h"
#include "doc.h"
#include "efx.h"
#include "efxfixture.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "powerdistribution.h"
#include "programmercontroller.h"
#include "scene.h"
#include "sequence.h"
#include "showtreecontroller.h"
#include "universe.h"

namespace
{
template <typename T>
QByteArray toXml(T *thing)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    thing->saveXML(&w);
    return xml;
}

/** @a r on the element @a xml holds */
bool toElement(QXmlStreamReader &r)
{
    while (!r.atEnd() && !r.isStartElement())
        r.readNext();
    return r.isStartElement();
}

/** @a list without what is in @a gone */
QList<quint32> without(const QList<quint32> &list, const QSet<quint32> &gone)
{
    QList<quint32> out;
    for (quint32 id : list)
        if (!gone.contains(id))
            out << id;
    return out;
}

QList<SceneValue> without(const QList<SceneValue> &values, const QSet<quint32> &gone)
{
    QList<SceneValue> out;
    for (const SceneValue &v : values)
        if (!gone.contains(v.fxi))
            out << v;
    return out;
}

bool same(const QList<SceneValue> &a, const QList<SceneValue> &b)
{
    if (a.count() != b.count())
        return false;
    for (int i = 0; i < a.count(); ++i)     // SceneValue's own == leaves the value out
        if (a.at(i).fxi != b.at(i).fxi || a.at(i).channel != b.at(i).channel || a.at(i).value != b.at(i).value)
            return false;
    return true;
}

bool has(const QList<SceneValue> &values, const SceneValue &v)
{
    for (const SceneValue &o : values)
        if (o.fxi == v.fxi && o.channel == v.channel)
            return true;
    return false;
}

/** Nothing is left lit where @a fxi was: its channels, on every universe it
 *  takes. A light in Inventory has none: its address is another light's. */
void darken(Doc *doc, const Fixture *fxi)
{
    if (!fxi->isPatched())
        return;
    InputOutputMap *io = doc->inputOutputMap();
    const QList<Universe *> universes = io->claimUniverses();
    int universe = int(fxi->universe());
    int address = int(fxi->address());
    int left = int(fxi->channels());
    while (left > 0 && universe >= 0 && universe < universes.count())
    {
        universes.at(universe)->reset(address, left);
        left = fxi->crossUniverse() ? left - (UNIVERSE_SIZE - address) : 0;
        address = 0;
        ++universe;
    }
    io->releaseUniverses();
}
} // namespace

DeletedRig DeletedRig::take(Doc *doc, const QList<quint32> &fixtureIds, const QList<quint32> &groupIds)
{
    DeletedRig d;
    if (doc == nullptr)
        return d;
    MonitorProperties *props = doc->monitorProperties();
    PowerDistribution *power = doc->powerDistribution();
    ControlMap *cm = doc->controlMap();

    QSet<quint32> lights;
    for (quint32 id : fixtureIds)
    {
        Fixture *fxi = doc->fixture(id);
        if (fxi == nullptr || lights.contains(id))
            continue;
        lights.insert(id);
        Light l;
        l.id = id;
        l.xml = toXml(fxi);
        // A light on no plot has no item, and asking for one makes it.
        l.onPlot = props->containsFixture(id);
        if (l.onPlot)
            l.item = props->fixtureProperties(id);
        l.hasRig = props->hasFixtureRigProps(id);
        if (l.hasRig)
            l.rig = props->fixtureRigProps(id);
        l.hasTurn = props->hasShowTurn(id);
        l.turn = props->showTurn(id);
        l.gobos = props->goboSwaps(id);
        l.goboNames = props->goboNames(id);
        l.focus = props->focusObservationsFor(id);
        power->circuitOf(id, l.powerSource, l.powerCircuit);
        l.parked = doc->programmer()->parkedValues(id);
        d.m_fixtures << l;
    }

    QSet<quint32> groups;
    for (quint32 id : groupIds)
    {
        FixtureGroup *grp = doc->fixtureGroup(id);
        if (grp == nullptr || groups.contains(id))
            continue;
        groups.insert(id);
        Group g;
        g.id = id;
        g.xml = toXml(grp);
        for (const ControlMap::TargetType type : { ControlMap::GroupLevelTarget, ControlMap::FlashGroupTarget })
            if (const ControlMap::Binding *b = cm->binding(ControlMap::job(type, id)))
            {
                g.strips << *b;
                g.placed << (cm->isPlaced(b->universe, b->channel)
                             && cm->placedOn(b->universe, b->channel) == b->target);
            }
        d.m_groups << g;
    }
    if (d.isEmpty())
        return d;

    for (FixtureGroup *grp : doc->fixtureGroups())
    {
        if (groups.contains(grp->id()))
            continue;
        Member m;
        m.id = grp->id();
        const QMap<QLCPoint, GroupHead> heads = grp->headsMap();
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
            if (lights.contains(it.value().fxi))
            {
                m.heads.insert(it.key(), it.value());
                if (const quint32 tag = grp->headSubGroup(it.key()))
                    m.subGroups.insert(it.key(), tag);
            }
        bool followed = false;
        for (quint32 id : grp->follows())
            followed = followed || groups.contains(id);
        if (followed)
            m.follows = grp->follows();
        if (followed || !m.heads.isEmpty())
            d.m_members << m;
    }

    if (!lights.isEmpty())
    {
        for (ChannelsGroup *cg : doc->channelsGroups())
        {
            Channels c;
            c.id = cg->id();
            c.before = cg->getChannels();
            if (without(c.before, lights).count() != c.before.count())
                d.m_channels << c;
        }
        for (Function *f : doc->functions())
        {
            if (const Scene *scene = qobject_cast<Scene *>(f))
            {
                SceneLights s;
                s.id = f->id();
                s.before = scene->fixtures();
                for (const SceneValue &v : scene->values())
                    if (lights.contains(v.fxi))
                        s.values << v;
                if (!s.values.isEmpty() || without(s.before, lights).count() != s.before.count())
                    d.m_scenes << s;
            }
            else if (const EFX *efx = qobject_cast<EFX *>(f))
            {
                EfxLights e;
                e.id = f->id();
                const QList<EFXFixture *> all = efx->fixtures();
                for (int i = 0; i < all.count(); ++i)
                    if (lights.contains(all.at(i)->head().fxi))
                        e.lights << EfxLight { i, toXml(all.at(i)) };
                if (!e.lights.isEmpty())
                    d.m_efxs << e;
            }
            else if (const Sequence *seq = qobject_cast<Sequence *>(f))
            {
                SequenceValues s;
                s.id = f->id();
                bool named = false;
                for (const ChaserStep &step : seq->steps())
                {
                    s.before << step.values;
                    named = named || without(step.values, lights).count() != step.values.count();
                }
                if (named)
                    d.m_sequences << s;
            }
        }
    }

    // The groups first, so none is told of its lights going one by one.
    for (const Group &g : std::as_const(d.m_groups))
        doc->deleteFixtureGroup(g.id);
    for (const Light &l : std::as_const(d.m_fixtures))
    {
        darken(doc, doc->fixture(l.id));
        doc->deleteFixture(l.id);
    }
    return d;
}

QList<quint32> DeletedRig::fixtureIds() const
{
    QList<quint32> out;
    for (const Light &l : m_fixtures)
        out << l.id;
    return out;
}

QList<quint32> DeletedRig::groupIds() const
{
    QList<quint32> out;
    for (const Group &g : m_groups)
        out << g.id;
    return out;
}

QStringList DeletedRig::putBack(Doc *doc) const
{
    QStringList noAddress;
    if (doc == nullptr || isEmpty())
        return noAddress;
    /* N2 (outputpatch.h): one marking scope for all of them -- every Show
       only light is known before a non-network output is held. */
    InputOutputMap::ShowOnlyMarks marks(doc->inputOutputMap());
    MonitorProperties *props = doc->monitorProperties();

    for (const Light &l : m_fixtures)
    {
        QXmlStreamReader r(l.xml);
        // Fixture::loader keeps one whose address is taken, unpatched.
        if (doc->fixture(l.id) != nullptr || !toElement(r) || !Fixture::loader(r, doc))
            continue;
        const Fixture *fxi = doc->fixture(l.id);
        if (fxi == nullptr)
            continue;
        if (fxi->addressClash())
            noAddress << fxi->name();
        if (l.onPlot)
            props->setFixtureProperties(l.id, l.item);
        if (l.hasRig)
            props->setFixtureRigProps(l.id, l.rig);
        if (l.hasTurn)
            props->setShowTurn(l.id, l.turn);
        for (auto it = l.gobos.constBegin(); it != l.gobos.constEnd(); ++it)
            props->setGoboSwap(l.id, it.key().first, uchar(it.key().second), it.value());
        for (auto it = l.goboNames.constBegin(); it != l.goboNames.constEnd(); ++it)
            props->setGoboName(l.id, it.key().first, uchar(it.key().second), it.value());
        for (const FocusObservation &o : l.focus)
            props->addFocusObservation(o);
        if (l.powerSource >= 0 && l.powerCircuit >= 0)
            doc->powerDistribution()->assignFixture(l.id, l.powerSource, l.powerCircuit);
    }

    restoreGroups(doc);
    restoreFunctions(doc);

    for (const Light &l : m_fixtures)
        if (!l.parked.isEmpty() && doc->fixture(l.id) != nullptr)
            doc->programmer()->parkFixtureAt(l.id, l.parked);

    // The cues name the light again: what they play is worked out anew.
    if (ShowTreeController *tree = doc->showTree())
        tree->bakeForRig();
    doc->setModified();
    return noAddress;
}

void DeletedRig::restoreGroups(Doc *doc) const
{
    for (const Group &g : m_groups)
    {
        QXmlStreamReader r(g.xml);
        if (doc->fixtureGroup(g.id) == nullptr && toElement(r))
            FixtureGroup::loader(r, doc);
    }

    /* Twice: a group coming back whole hands its lights to the groups that
       follow it, at the next free place, before those are reached here. */
    for (int pass = 0; pass < 2; ++pass)
        for (const Member &m : m_members)
        {
            FixtureGroup *grp = doc->fixtureGroup(m.id);
            if (grp == nullptr)
                continue;
            QMap<QLCPoint, GroupHead> heads = grp->headsMap();
            QMap<QLCPoint, quint32> subGroups = grp->headSubGroupMap();
            bool changed = false;
            for (auto it = m.heads.constBegin(); it != m.heads.constEnd(); ++it)
            {
                if (heads.value(it.key()) == it.value() || doc->fixture(it.value().fxi) == nullptr)
                    continue;
                if (heads.contains(it.key()))
                {
                    // Another light has its place by now: the next free one.
                    if (!heads.values().contains(it.value()))
                    {
                        if (changed)
                            grp->restoreState(grp->size(), heads, subGroups);
                        grp->assignHead(QLCPoint(), it.value());
                        heads = grp->headsMap();
                        changed = false;
                    }
                    continue;
                }
                for (auto was = heads.begin(); was != heads.end(); )
                {
                    if (was.value() == it.value())
                    {
                        subGroups.remove(was.key());
                        was = heads.erase(was);
                    }
                    else
                        ++was;
                }
                heads.insert(it.key(), it.value());
                if (m.subGroups.contains(it.key()))
                    subGroups.insert(it.key(), m.subGroups.value(it.key()));
                changed = true;
            }
            if (changed)
                grp->restoreState(grp->size(), heads, subGroups);
            if (!m.follows.isEmpty())
            {
                QList<quint32> follows;
                for (quint32 id : m.follows)
                    if (doc->fixtureGroup(id) != nullptr)
                        follows << id;
                for (quint32 id : grp->follows())
                    if (!follows.contains(id))
                        follows << id;
                if (follows != grp->follows())
                    grp->setFollows(follows);
            }
        }

    // The board strips it was on, unless something else has them by now.
    ControlMap *cm = doc->controlMap();
    for (const Group &g : m_groups)
        for (int i = 0; i < g.strips.count(); ++i)
        {
            const ControlMap::Binding &b = g.strips.at(i);
            const ControlMap::Binding *now = cm->binding(b.target);
            if (doc->fixtureGroup(g.id) == nullptr || (now != nullptr && *now == b))
                continue;
            bool taken = false;
            for (const ControlMap::Binding &on : cm->bindingsOn(b.universe, b.channel))
                taken = taken || on.target != b.target;
            if (taken)
                continue;
            /* A board gives a new group its next empty strip as it comes:
               that one is empty again. */
            if (now != nullptr && cm->placedOn(now->universe, now->channel) == b.target)
                cm->notePlaced(now->universe, now->channel, ControlMap::Target());
            cm->setBinding(b);
            if (g.placed.at(i))
                cm->notePlaced(b.universe, b.channel, b.target);
        }

    const QList<quint32> ids = fixtureIds();
    const QSet<quint32> lights(ids.begin(), ids.end());
    for (const Channels &c : m_channels)
    {
        ChannelsGroup *cg = doc->channelsGroup(c.id);
        if (cg == nullptr)
            continue;
        QList<SceneValue> now = cg->getChannels();
        if (same(now, without(c.before, lights)))
        {
            cg->resetChannels();
            now.clear();
        }
        for (const SceneValue &v : c.before)
            if (!has(now, v) && doc->fixture(v.fxi) != nullptr)
                cg->addChannel(v.fxi, v.channel);
        emit cg->changed(cg->id());
    }
}

void DeletedRig::restoreFunctions(Doc *doc) const
{
    const QList<quint32> ids = fixtureIds();
    const QSet<quint32> lights(ids.begin(), ids.end());

    for (const SceneLights &s : m_scenes)
    {
        Scene *scene = qobject_cast<Scene *>(doc->function(s.id));
        if (scene == nullptr)
            continue;
        {
            /* Said once, below: a light can have dozens of values in a scene,
               and each changed() works its cue out again. */
            const QSignalBlocker quiet(scene);
            // In the order they were in, while nothing else moved.
            if (scene->fixtures() == without(s.before, lights))
                for (quint32 id : scene->fixtures())
                    scene->removeFixture(id);
            for (quint32 id : s.before)
                if (doc->fixture(id) != nullptr || !lights.contains(id))
                    scene->addFixture(id);
            for (const SceneValue &v : s.values)
                if (doc->fixture(v.fxi) != nullptr)
                    scene->setValue(v);
        }
        emit scene->changed(scene->id());
    }

    for (const EfxLights &e : m_efxs)
    {
        EFX *efx = qobject_cast<EFX *>(doc->function(e.id));
        if (efx == nullptr)
            continue;
        for (const EfxLight &l : e.lights)
        {
            // One deleted light can be in it several times, and all but the first stay.
            int have = 0, want = 0;
            for (const EFXFixture *there : efx->fixtures())
                have += toXml(there) == l.xml ? 1 : 0;
            for (const EfxLight &other : e.lights)
                want += other.xml == l.xml ? 1 : 0;
            if (have >= want)
                continue;
            EFXFixture *ef = new EFXFixture(efx);
            QXmlStreamReader r(l.xml);
            if (!toElement(r) || !ef->loadXML(r) || doc->fixture(ef->head().fxi) == nullptr)
            {
                delete ef;
                continue;
            }
            efx->addFixture(ef);
            // Where it was in the order: the effect runs across them in it.
            while (efx->fixtures().indexOf(ef) > l.index && efx->raiseFixture(ef)) { }
            while (efx->fixtures().indexOf(ef) < l.index && efx->lowerFixture(ef)) { }
        }
    }

    for (const SequenceValues &s : m_sequences)
    {
        Sequence *seq = qobject_cast<Sequence *>(doc->function(s.id));
        if (seq == nullptr || seq->stepsCount() != s.before.count())
            continue;       // steps came or went since: none can be told for another
        const QList<ChaserStep> steps = seq->steps();
        for (int i = 0; i < steps.count(); ++i)
        {
            ChaserStep step = steps.at(i);
            if (same(step.values, without(s.before.at(i), lights)))
                step.values = s.before.at(i);
            else
                for (const SceneValue &v : s.before.at(i))
                    if (lights.contains(v.fxi) && !has(step.values, v))
                        step.setValue(v);
            if (!same(step.values, steps.at(i).values))
                seq->replaceStep(step, i);
        }
    }
}
