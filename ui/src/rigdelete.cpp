/*
  qlcconsole
  rigdelete.cpp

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

#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSharedPointer>
#include <algorithm>

#include "rigdelete.h"

#include "deletedrig.h"
#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "fixturegroupusage.h"
#include "fixturemanager.h"
#include "groupedits.h"
#include "monitor.h"
#include "paletteops.h"
#include "programmercontroller.h"
#include "vcframe.h"
#include "vcslider.h"
#include "virtualconsole.h"

namespace
{
/** One delete, on the rig's history and the Show Tree's at once: undone from
 *  either, it is done with on the other. */
struct Step
{
    QPointer<Doc> doc;
    QList<quint32> fixtures, groups;
    DeletedRig rig;
    /** The Virtual Console sliders that moved a deleted light's channels */
    QList<QPair<QPointer<VCSlider>, QList<VCSlider::LevelChannel>>> sliders;
    bool deleted = false;
    quint64 stamp = 0;                  ///< on the shared history (PaletteOps)

    void take();
    void putBack();
};

void Step::take()
{
    if (doc.isNull() || deleted)
        return;
    sliders.clear();
    if (VirtualConsole *vc = VirtualConsole::instance())
        if (vc->contents() != nullptr)
            for (VCSlider *slider : vc->contents()->findChildren<VCSlider *>())
            {
                const QList<VCSlider::LevelChannel> all = slider->levelChannels();
                if (std::any_of(all.begin(), all.end(), [this](const VCSlider::LevelChannel &c) {
                        return fixtures.contains(c.fixture);
                    }))
                    sliders << qMakePair(QPointer<VCSlider>(slider), all);
            }
    rig = DeletedRig::take(doc.data(), fixtures, groups);
    deleted = true;
}

void Step::putBack()
{
    if (doc.isNull() || !deleted)
        return;
    deleted = false;
    const QStringList noAddress = rig.putBack(doc.data());
    for (const QPair<QPointer<VCSlider>, QList<VCSlider::LevelChannel>> &s : std::as_const(sliders))
        if (!s.first.isNull())
            for (const VCSlider::LevelChannel &c : s.second)
                if (fixtures.contains(c.fixture) && doc->fixture(c.fixture) != nullptr)
                    s.first->addLevelChannel(c.fixture, c.channel);
    if (Monitor *mon = Monitor::instance())
        mon->refreshFixturesOnPlot();
    if (FixtureManager *fm = FixtureManager::instance())
    {
        fm->refreshList();
        fm->revealRows(fixtures, groups);
    }
    if (!noAddress.isEmpty())
        GroupEdits::tell(noAddress.count() == 1
            ? RigDelete::tr("“%1” is back without its address: another fixture is on it now.").arg(noAddress.first())
            : RigDelete::tr("%1 fixtures are back without their address: other fixtures are on them now.")
                  .arg(noAddress.count()), std::function<void()>());
}

/** The first few of @a names. */
QString some(const QStringList &names)
{
    return names.count() > 6 ? RigDelete::tr("%1 and %2 more")
                                   .arg(QStringList(names.mid(0, 5)).join(QStringLiteral(", ")))
                                   .arg(names.count() - 5)
                             : names.join(QStringLiteral(", "));
}

QStringList fixtureNames(Doc *doc, const QList<quint32> &ids)
{
    QStringList out;
    for (quint32 id : ids)
        if (const Fixture *fxi = doc->fixture(id))
            out << fxi->name();
    return out;
}

QStringList groupNames(Doc *doc, const QList<quint32> &ids)
{
    QStringList out;
    for (quint32 id : ids)
        if (const FixtureGroup *grp = doc->fixtureGroup(id))
            out << grp->name();
    return out;
}
} // namespace

QString RigDelete::question(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups)
{
    const QStringList lights = fixtureNames(doc, fixtures), grps = groupNames(doc, groups);
    const QString l = lights.count() == 1 ? tr("the fixture “%1”").arg(lights.first())
                                          : tr("%1 fixtures").arg(lights.count());
    const QString g = grps.count() == 1 ? tr("the fixture group “%1”").arg(grps.first())
                                        : tr("%1 fixture groups").arg(grps.count());
    return lights.isEmpty() ? tr("Delete %1?").arg(g)
         : grps.isEmpty()   ? tr("Delete %1 from the show?").arg(l)
                            : tr("Delete %1 and %2 from the show?").arg(g, l);
}

QString RigDelete::details(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups)
{
    const QStringList lights = fixtureNames(doc, fixtures), grps = groupNames(doc, groups);
    QStringList out;
    if (grps.count() > 1)
        out << tr("Groups: %1.").arg(some(grps));
    if (lights.count() > 1)
        out << tr("Fixtures: %1.").arg(some(lights));
    if (!grps.isEmpty() && lights.isEmpty())
        out << (grps.count() == 1 ? tr("Its fixtures stay in the show. Only the group and its head layout go.")
                                  : tr("Their fixtures stay in the show. Only the groups and their head layouts go."));

    // The cues of both, each once.
    QStringList cues;
    if (ProgrammerController *pc = doc->programmer())
    {
        QList<FixtureGroupUsage::Use> uses = pc->groupUsage()->cues(groups);
        for (const FixtureGroupUsage::Use &u : pc->groupUsage()->fixtureCues(fixtures))
            if (std::none_of(uses.begin(), uses.end(), [&u](const FixtureGroupUsage::Use &o) { return o.id == u.id; }))
                uses << u;
        for (const FixtureGroupUsage::Use &u : std::as_const(uses))
            cues << u.name;
    }
    out << (!cues.isEmpty()                ? GroupEdits::cuesText(cues)
            : lights.count() + grps.count() == 1 ? tr("No cue uses it.")
                                                 : tr("No cue uses them."));
    out << (lights.count() + grps.count() == 1 ? tr("Undo brings it back.") : tr("Undo brings them back."));
    return out.join(QStringLiteral("\n\n"));
}

bool RigDelete::ask(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups, QWidget *parent)
{
    if (doc == nullptr || (fixtureNames(doc, fixtures).isEmpty() && groupNames(doc, groups).isEmpty()))
        return false;
    QMessageBox box(QMessageBox::Question,
                    groups.isEmpty()    ? tr("Delete Fixtures")
                    : fixtures.isEmpty() ? tr("Delete Fixture Group")
                                         : tr("Delete Fixtures and Groups"),
                    question(doc, fixtures, groups), QMessageBox::NoButton, parent);
    box.setObjectName(QStringLiteral("rigDelete"));
    box.setInformativeText(details(doc, fixtures, groups));
    QPushButton *yes = box.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    yes->setObjectName(QStringLiteral("rigDeleteYes"));
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == yes && run(doc, fixtures, groups);
}

bool RigDelete::run(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups)
{
    if (doc == nullptr)
        return false;
    QSharedPointer<Step> step(new Step);
    step->doc = doc;
    step->fixtures = fixtures;
    step->groups = groups;
    const QStringList names = groupNames(doc, groups) + fixtureNames(doc, fixtures);
    if (names.isEmpty())
        return false;
    step->take();

    const QString what = names.count() == 1 ? tr("Delete “%1”").arg(names.first())
                       : groups.isEmpty()   ? tr("Delete %1 fixtures").arg(names.count())
                       : fixtures.isEmpty() ? tr("Delete %1 fixture groups").arg(names.count())
                                            : tr("Delete %1 fixtures and groups").arg(names.count());
    if (PaletteOps *ops = doc->paletteOps())
        step->stamp = ops->outsideStep(what, [step](bool undone) {
            if (undone)
                step->putBack();
            else
                step->take();
        });
    /* Undone on the rig's history: off the shared one, or its next ⌘Z would
       find nothing to do. The other way round, the rig's history looks
       whether it is still done (the last one). */
    auto undo = [step]() {
        step->putBack();
        if (!step->doc.isNull() && step->doc->paletteOps() != nullptr)
            step->doc->paletteOps()->dropStep(step->stamp);
    };
    if (Monitor *mon = Monitor::instance())
        mon->pushUndoCallback(undo, [step]() { step->take(); }, [step]() { return step->deleted; });
    GroupEdits::tell(names.count() == 1 ? tr("Deleted “%1”").arg(names.first())
                     : groups.isEmpty()   ? tr("Deleted %1 fixtures").arg(names.count())
                     : fixtures.isEmpty() ? tr("Deleted %1 fixture groups").arg(names.count())
                                          : tr("Deleted %1 fixtures and groups").arg(names.count()),
                     [step, undo]() {
        // Fixtures come and go only in Design.
        if (step->deleted && !step->doc.isNull() && step->doc->mode() == Doc::Design)
            undo();
    });
    return true;
}
