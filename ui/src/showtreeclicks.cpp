/*
  Q Light Controller Plus
  showtreeclicks.cpp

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

/*
 * Clicks into a half-typed command (UX-92; CommandClicks has the mechanics):
 * what each row of the Show Tree and of its Library is to a command line.
 */

#include <QTreeWidget>
#include <QLabel>

#include "monitorproperties.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "commandclicks.h"
#include "commandkeys.h"
#include "commandterminal.h"
#include "showtreeview.h"
#include "stagetarget.h"
#include "function.h"
#include "doc.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

void ShowTreeView::setupCommandClicks()
{
    m_clicks = new CommandClicks(m_doc, m_command, m_commander, [this]() { return commandContext(); }, this);
    m_clicks->setIdle([this]() { return m_keys->isRefused(); });
    connect(m_keys, &CommandKeys::refusedChanged, m_clicks, &CommandClicks::refresh);

    m_clicks->watch(m_tree, [this](const QTreeWidgetItem *item) {
        const quint32 id = item->data(0, IdRole).toUInt(), cueId = item->data(0, CueRole).toUInt();
        switch (item->data(0, KindRole).toInt())
        {
            case ProductionNode:
                return CommandClicks::way(Cmd::ProductionChoice, id);
            case ListNode:
                return CommandClicks::way(Cmd::ListChoice, id);
            case CueNode:
                if (m_st->isLook(id))
                    return CommandClicks::way(Cmd::HitChoice, id) << CommandClicks::way(Cmd::CueChoice, id);
                return CommandClicks::way(Cmd::CueChoice, id);
            case LayerNode:
            {
                const Cue *cue = m_st->cue(cueId);
                const Layer *layer = cue == nullptr ? nullptr : cue->layer(id);
                return m_clicks->layerWays(cueId, id, layer == nullptr ? Target() : layer->target);
            }
            case TrackedLayerNode:
            {
                // As it stands in the cue: carried in, it has no row number.
                ResolvedCue cue;
                if (m_st->resolvedCue(cueId, &cue))
                    for (const ResolvedLayer &l : cue.layers)
                        if (!l.own && l.target.signature() == item->data(0, TargetRole).toString())
                            return m_clicks->layerWays(cueId, l.layerId, l.target);
                return CommandClicks::way(Cmd::CueChoice, cueId);
            }
            case LookFolderNode:
                return CommandClicks::way(Cmd::FolderChoice, invalidId(), item->data(0, FolderRole).toString());
            case SectionNode:
                for (const Section &s : m_st->sections(id))
                    if (!s.name.isEmpty() && sectionRole(s) == item->data(0, SectionRole).toString())
                        return CommandClicks::way(Cmd::SongChoice, invalidId(), s.name);
                break;
            case MoveNode:
                if (const MonitorProperties *mp = m_doc->monitorProperties())
                    if (const StageTarget *t = mp->stageTarget(item->data(0, TargetRole).toUInt()))
                        return CommandClicks::way(Cmd::PlaceChoice, invalidId(), t->name());
                break;
            default:
                break;
        }
        return CommandClicks::Ways();
    }, [this](QTreeWidgetItem *item, const QPoint &pos) {
        return levelButtonRect(item, 0).contains(pos) || levelButtonRect(item, 1).contains(pos);
    });

    m_clicks->watch(m_library, [this](const QTreeWidgetItem *item) {
        const quint32 id = item->data(0, IdRole).toUInt();
        const MonitorProperties *mp = m_doc->monitorProperties();
        Target t;
        switch (item->data(0, KindRole).toInt())
        {
            case LibGroup:
                return CommandClicks::way(Cmd::GroupChoice, id);
            case LibFixture:
                return CommandClicks::way(Cmd::FixtureChoice, id);
            case LibStage:
                return CommandClicks::way(Cmd::StageGroupChoice, id);
            case LibSet:
                t.sets << id;
                return CommandClicks::Ways { m_clicks->lightsOf(t) };
            case LibPalette:
                return CommandClicks::way(Cmd::PaletteChoice, id);
            case LibFunction:
                return CommandClicks::way(Cmd::FunctionChoice, id);
            case LibReusable:
                return CommandClicks::way(Cmd::ReusableChoice, id);
            case LibTarget:
                if (const StageTarget *target = mp == nullptr ? nullptr : mp->stageTarget(id))
                    return CommandClicks::way(Cmd::PlaceChoice, invalidId(), target->name());
                break;
            case LibBlocking:
                if (mp != nullptr)
                    return CommandClicks::way(Cmd::PlaceChoice, invalidId(), mp->blockingName(id));
                break;
            default:
                break;
        }
        return CommandClicks::Ways();
    });

    connect(m_tree, &QTreeWidget::itemSelectionChanged, m_clicks, &CommandClicks::refresh);
    connect(m_clicks, &CommandClicks::typed, this, [this]() {
        clearCommandError();
        m_terminal->settle();
    });
    connect(m_clicks, &CommandClicks::refused, this, [this](const QString &why) {
        ShowTreeCommand::Result r;
        r.message = why;
        showResult(r);
    });
}
