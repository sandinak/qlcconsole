/*
  Q Light Controller Plus
  showtreecontrolshere.cpp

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

/* "Controls here" (docs/design/CONTROL_MAP_PLACES.md A5, the audit's
   §5.5): the page of a cue, a song and a cue list names, on one read-only
   line, each trigger that works there -- at that place, at a place around
   it (its song, its list, its production), and the one everywhere that a
   control here takes over. A name opens Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control
   Map at its row. Nothing is edited here: Assign to Control… stays on the
   right-click. Hidden when there is nothing to name. */

#include <QFormLayout>
#include <QStringList>
#include <QLabel>

#include "showtreeview.h"
#include "controlsurfaceswindow.h"
#include "controlmappanel.h"
#include "showfeatures.h"
#include "controlmap.h"
#include "doc.h"

namespace
{
const char *kScopeProp = "controlsHereScope";
const char *kIdProp = "controlsHereId";
const char *kSongProp = "controlsHereSong";
}

QLabel *ShowTreeView::makeControlsHereLabel(QWidget *parent, const QString &objectName)
{
    QLabel *label = new QLabel(parent);
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    label->setToolTip(tr("The controls that fire something here: at this place, at a place around it (said in "
                         "brackets), and one that does something else everywhere but here. Click one to open it "
                         "in Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control Map. Assign to Control… on the right-click gives "
                         "this a control."));
    label->setProperty(kScopeProp, int(ControlMap::Everywhere));
    connect(label, &QLabel::linkActivated, this, &ShowTreeView::controlsHereLinkActivated);
    // A trigger learned, moved or removed: each line follows.
    if (m_cueControls == nullptr && m_listControls == nullptr && m_sectionControls == nullptr)
        connect(m_doc->controlMap(), &ControlMap::bindingsChanged, this, &ShowTreeView::refreshControlsHere);
    return label;
}

bool ShowTreeView::updateControlsHere(QLabel *label, int scope, quint32 id, const QString &song)
{
    if (label == nullptr)
        return false;
    label->setProperty(kScopeProp, scope);
    label->setProperty(kIdProp, id);
    label->setProperty(kSongProp, song);
    ControlMap *cm = m_doc->controlMap();
    ControlMap::Place here(ControlMap::PlaceScope(scope), id);
    if (here.scope == ControlMap::SectionPlace)
        here = ControlMap::inSong(id, song);
    QStringList parts;
    if (cm != nullptr && here.scope != ControlMap::Everywhere && ShowFeatures::isOn(ShowFeatures::ControlSurfaces))
        for (const ControlMap::HereLine &line : cm->controlsHere(here))
            parts << QStringLiteral("<a href=\"%1:%2\">%3</a>")
                         .arg(int(line.binding.target.type))
                         .arg(line.binding.target.id)
                         .arg(line.text.toHtmlEscaped());
    label->setText(parts.join(QStringLiteral(" · ")));
    const bool shown = !parts.isEmpty();
    if (label == m_cueControls)
        setCueRow(label, shown);
    else if (label == m_listControls && m_listForm != nullptr)
        m_listForm->setRowVisible(label, shown);
    else if (QFormLayout *f = qobject_cast<QFormLayout *>(label->parentWidget()->layout()))
        f->setRowVisible(label, shown);
    return shown;
}

void ShowTreeView::refreshControlsHere()
{
    // A hit's page: what fires it follows too (a hit put on the pad's RT, Q439).
    if (m_lookFiredBy != nullptr && m_lookFiredBy->property("hitId").isValid() && m_st->isLook(
            m_lookFiredBy->property("hitId").toUInt()))
        setLookFiredByText(m_lookFiredBy->property("hitId").toUInt());
    for (QLabel *label : { m_cueControls, m_listControls, m_sectionControls })
    {
        if (label == nullptr)
            continue;
        const int scope = label->property(kScopeProp).toInt();
        if (scope == int(ControlMap::Everywhere))
            continue;           // its page shows no place now
        updateControlsHere(label, scope, label->property(kIdProp).toUInt(), label->property(kSongProp).toString());
    }
}

void ShowTreeView::controlsHereLinkActivated(const QString &link)
{
    const QStringList parts = link.split(QLatin1Char(':'));
    if (parts.count() != 2)
        return;
    bool okT = false, okI = false;
    const int type = parts.at(0).toInt(&okT);
    const quint32 id = parts.at(1).toUInt(&okI);
    if (!okT || !okI)
        return;
    ControlSurfacesWindow *w = ControlSurfacesWindow::openControlMap(m_doc, this, QStringLiteral("map"));
    if (w != nullptr && w->controlMap() != nullptr)
        w->controlMap()->selectTarget(ControlMap::Target{ ControlMap::TargetType(type), id });
}
