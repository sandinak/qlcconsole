/*
  Q Light Controller Plus
  groupedits.cpp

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
#include <QMessageBox>
#include <QPushButton>
#include <QPointer>

#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "fixturegroupusage.h"
#include "groupedits.h"
#include "fixture.h"
#include "doc.h"

static GroupEdits::Notice s_notice;

void GroupEdits::setNotice(const Notice &notice)
{
    s_notice = notice;
}

void GroupEdits::tell(const QString &text, const std::function<void()> &undo, const QString &other,
                      const std::function<void()> &doOther)
{
    if (s_notice)
        s_notice(text, undo, other, doOther);
}

static QStringList cueNames(Doc *doc, const QList<quint32> &groupIds)
{
    QStringList out;
    if (doc == nullptr || doc->programmer() == nullptr)
        return out;
    for (const FixtureGroupUsage::Use &u : doc->programmer()->groupUsage()->cues(groupIds))
        out << u.name;
    return out;
}

/** The first few of @a names. */
static QString some(const QStringList &names)
{
    return names.count() > 5 ? GroupEdits::tr("%1 and %2 more")
                                   .arg(QStringList(names.mid(0, 4)).join(QStringLiteral(", ")))
                                   .arg(names.count() - 4)
                             : names.join(QStringLiteral(", "));
}

QString GroupEdits::cuesText(Doc *doc, const QList<quint32> &groupIds)
{
    return cuesText(cueNames(doc, groupIds));
}

QString GroupEdits::cuesText(const QStringList &cues)
{
    return cues.isEmpty() ? QString()
         : cues.count() == 1 ? tr("This changes the lights in cue %1.").arg(cues.first())
                             : tr("This changes the lights in %1 cues: %2.").arg(cues.count()).arg(some(cues));
}

bool GroupEdits::confirmTakingOut(Doc *doc, quint32 groupId, QWidget *parent)
{
    const FixtureGroup *grp = doc != nullptr ? doc->fixtureGroup(groupId) : nullptr;
    const QString cues = cuesText(doc, { groupId });
    if (grp == nullptr || cues.isEmpty())
        return true;
    QMessageBox box(QMessageBox::Question, tr("Cues Use This Fixture Group"),
                    tr("Take the lights out of “%1”?").arg(grp->name()), QMessageBox::NoButton, parent);
    box.setObjectName(QStringLiteral("groupTakeOut"));
    box.setInformativeText(cues);
    QPushButton *take = box.addButton(tr("Take Them Out"), QMessageBox::AcceptRole);
    take->setObjectName(QStringLiteral("groupTakeOutYes"));
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == take;
}

GroupEdits::Adding::Adding(Doc *doc, quint32 groupId, bool step)
    : m_doc(doc)
    , m_step(step ? new GroupUndo(doc) : nullptr)
    , m_group(groupId)
{
    if (FixtureGroup *grp = doc->fixtureGroup(groupId))
    {
        m_before = ShowTreeController::groupXml(grp);
        m_had = grp->fixtureList();
    }
}

void GroupEdits::Adding::said() const
{
    if (m_step)
        m_step->done();
    FixtureGroup *grp = m_doc->fixtureGroup(m_group);
    if (grp == nullptr || !s_notice)
        return;
    QStringList lights;
    for (quint32 fid : grp->fixtureList())
        if (!m_had.contains(fid) && m_doc->fixture(fid) != nullptr)
            lights << m_doc->fixture(fid)->name();
    const int cues = int(cueNames(m_doc, { m_group }).count());
    if (lights.isEmpty() || cues == 0)
        return;
    const QString what = lights.count() == 1 ? tr("“%1” added to “%2”").arg(lights.first(), grp->name())
                                             : tr("%1 lights added to “%2”").arg(lights.count()).arg(grp->name());
    const QByteArray after = ShowTreeController::groupXml(grp);
    const QPointer<Doc> doc(m_doc);
    const quint32 id = m_group;
    const QByteArray before = m_before;
    tell(cues == 1 ? tr("%1. It is in 1 cue, which changes too").arg(what)
                   : tr("%1. It is in %2 cues, they change too").arg(what).arg(cues),
         [doc, id, before, after]() {
        FixtureGroup *g = doc.isNull() || doc->mode() != Doc::Design ? nullptr : doc->fixtureGroup(id);
        // Changed again since: that is not this one's to take back.
        if (g == nullptr || ShowTreeController::groupXml(g) != after)
            return;
        QXmlStreamReader r(before);
        FixtureGroup was(doc.data());
        if (!r.readNextStartElement() || !was.loadXML(r))
            return;
        g->copyFrom(&was);
        g->notifyChanged();
        doc->setModified();
    });
}

QString GroupEdits::viewName(FixtureGroup::PlotView view)
{
    switch (view)
    {
        case FixtureGroup::PlotFront: return tr("The stage, from the front");
        case FixtureGroup::PlotAbove: return tr("The stage, from above");
        case FixtureGroup::PlotAuto:  return tr("The stage, as they ran before");
        case FixtureGroup::NoPlotView: break;
    }
    return tr("This group's own grid");
}

QList<FixtureGroup::PlotView> GroupEdits::views(FixtureGroup::PlotView now)
{
    QList<FixtureGroup::PlotView> out { FixtureGroup::PlotFront, FixtureGroup::PlotAbove, FixtureGroup::NoPlotView };
    if (now == FixtureGroup::PlotAuto)
        out.prepend(now);
    return out;
}

QString GroupEdits::viewTip()
{
    return tr("Which way effects on this group run. The stage: by where its lights are in the Lighting "
              "Studio, moving with them. Its own grid: by the rows and columns here, wherever the "
              "lights are.");
}
