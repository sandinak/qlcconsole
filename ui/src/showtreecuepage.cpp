/*
  Q Light Controller Plus
  showtreecuepage.cpp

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

/* The cue page's Edit tab in rows (docs/design/CUE_PAGE_ROWS.md): Cue,
   Cueing, Fades, Links and Blocking are an area each, their fields side by
   side while there is room and under each other when there isn't. Two groups
   of them, with a line between: the cue and when it goes, then what is on
   stage in it (Blocking, with the Layers and Cue looks). The order is the
   same at every level; what only Advanced shows unfolded has its name in
   teal, and More Cue Settings opens it where it belongs. */

#include <QDoubleSpinBox>
#include <QStyleOptionFrame>
#include <QFormLayout>
#include <QToolButton>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QListWidget>
#include <QPushButton>
#include <QTabBar>
#include <QLabel>

#include "showtreeview.h"
#include "fieldrow.h"
#include "layersfold.h"
#include "morefold.h"

void ShowTreeView::addCueAreas(QWidget *inner)
{
    auto area = [this, inner](const QString &name, const char *objectName) {
        FieldRow *row = new FieldRow(inner);
        row->setObjectName(QLatin1String(objectName));
        FieldLabel *heading = FieldLabel::heading(name, inner);
        row->setHeading(heading);
        m_cueForm->addRow(heading, row);
        return row;
    };
    m_cueAreaCue = area(tr("Cue"), "stCueAreaCue");
    m_cueAreaCueing = area(tr("Cueing"), "stCueAreaCueing");
    m_cueAreaFades = area(tr("Fades"), "stCueAreaFades");
    m_cueAreaLinks = area(tr("Links"), "stCueAreaLinks");

    // Redesign B, then the depth plan (D1): at Student and Standard, what the
    // cue page keeps folded (closed). Open, each is in its own area above.
    m_cueMore = new MoreFold(tr("Cue Settings"), QString(), inner);
    m_cueMore->setObjectName("stCueMore");
    m_cueMore->setToolTip(tr("Advanced: the settings most cues never need, such as the text colour, the fade "
                             "curve and a jump to another cue. View ▸ Workspace ▸ Advanced shows them all the "
                             "time."));
    AdvancedMark::put(m_cueMore);
    connect(m_cueMore, &QToolButton::toggled, this, &ShowTreeView::setCueMoreOpen);
    m_cueForm->addRow(QString(), m_cueMore);
    m_cueMoreLevel = new QLabel(inner);
    m_cueMoreLevel->setObjectName("stCueMoreLevel");
    m_cueMoreLevel->setWordWrap(true);
    m_cueMoreLevel->setText(tr("The greyed ones are Standard level: View ▸ Workspace ▸ Standard."));
    m_cueForm->addRow(QString(), m_cueMoreLevel);

    m_cueBlockingRow = area(tr("Blocking"), "stCueAreaBlocking");
}

FieldLabel *ShowTreeView::addCueField(FieldRow *row, const QString &name, QWidget *field, int width)
{
    m_cueFieldRow.insert(field, row);
    return row->add(name, field, FieldRow::Width(width));
}

void ShowTreeView::layOutCueAreas()
{
    // Cue: a number is short, the name has the rest of the line.
    {
        QStyleOptionFrame opt;
        opt.initFrom(m_cueNumber);
        const QFontMetrics fm(m_cueNumber->font());
        const QSize text(fm.horizontalAdvance(QStringLiteral("000.00.00.00")) + 6, fm.height());
        m_cueNumber->setFixedWidth(m_cueNumber->style()->sizeFromContents(QStyle::CT_LineEdit, &opt, text,
                                                                          m_cueNumber).width());
    }
    addCueField(m_cueAreaCue, tr("Number"), m_cueNumber);
    addCueField(m_cueAreaCue, tr("Name"), m_cueName, FieldRow::Grow);
    addCueField(m_cueAreaCue, tr("Text colour"), m_cueColour)
        ->setAdvanced(tr("the colour this cue reads in, here and on the Run tab"));
    addCueField(m_cueAreaCue, QString(), m_cueFocusState, FieldRow::Line);

    addCueField(m_cueAreaFades, tr("In"), m_cueFadeIn);
    addCueField(m_cueAreaFades, tr("Out"), m_cueFadeOut);
    addCueField(m_cueAreaFades, tr("Hold"), m_cueHold);         // a hit's: a cue's is "Next cue plays on"
    addCueField(m_cueAreaFades, tr("Curve"), m_cueCurve)
        ->setAdvanced(tr("how the fades get there, such as a gentle start and end"));
    // Said on their own, "In" and "Out" are nothing.
    m_cueFadeIn->setAccessibleName(tr("Fade in"));
    m_cueFadeOut->setAccessibleName(tr("Fade out"));
    m_cueCurve->setAccessibleName(tr("Fade curve"));

    addCueField(m_cueAreaCueing, tr("Next cue plays on"), m_cueFollowRow);
    addCueField(m_cueAreaCueing, tr("Then"), m_cueThenRow)
        ->setAdvanced(tr("jump to another cue, or loop back to an earlier one"));
    addCueField(m_cueAreaCueing, tr("Calls"), m_cueCallsRow);
    addCueField(m_cueAreaCueing, tr("Fired by"), m_lookFiredBy, FieldRow::Line);
    addCueField(m_cueAreaCueing, tr("When"), m_hitWhen, FieldRow::Line);
    addCueField(m_cueAreaCueing, tr("Control"), m_hitLearn);
    addCueField(m_cueAreaCueing, tr("Sub GO"), m_cueSubGoRow, FieldRow::Line)
        ->setAdvanced(tr("which of this cue's hits Sub GO fires, and in what order"));
    addCueField(m_cueAreaCueing, QString(), m_hitOverride);
    AdvancedMark::put(m_hitOverride);
    m_hitOverride->setToolTip(AdvancedMark::foldedTip(tr("this hit wins over everything the show plays on its "
                                                         "channels, intensity too, as for a blackout or house "
                                                         "lights")));
    m_hitOverride->setAccessibleName(tr("%1, Advanced").arg(m_hitOverride->text()));

    addCueField(m_cueAreaLinks, tr("Controls here"), m_cueControls);
    addCueField(m_cueAreaLinks, tr("Reuse"), m_cueReuse);
    // The whole area is Advanced, so its heading says it, once.
    if (FieldLabel *links = qobject_cast<FieldLabel *>(m_cueForm->labelForField(m_cueAreaLinks)))
        links->setAdvanced(tr("the controls that act at this cue, and using the cue in several lists"));

    // Tab goes along each row, then down.
    const QList<QWidget *> chain = { m_cueTabBar, m_cueNumber, m_cueName, m_cueColour,
                                     m_cueFollowMode, m_cueFollowSecs, m_cueThen, m_cueThenCue, m_cueThenTimes,
                                     m_cueCallsEdit, m_lookFiredBy, m_hitLearn, m_cueSubGoHits, m_hitOverride,
                                     m_cueFadeIn, m_cueFadeOut, m_cueHold, m_cueCurve, m_cueControls, m_cueReuse,
                                     m_cueMore, m_cueBlocking, m_cueBlockingRename, m_cueBlockingNew,
                                     m_cueLayersFold };
    for (int i = 1; i < chain.count(); ++i)
        setTabOrder(chain.at(i - 1), chain.at(i));
}

QLabel *ShowTreeView::cueRowLabel(QWidget *w) const
{
    if (const FieldRow *row = m_cueFieldRow.value(w))
        return row->labelOf(w);
    return m_cueForm == nullptr ? nullptr : qobject_cast<QLabel *>(m_cueForm->labelForField(w));
}

void ShowTreeView::showCueField(QWidget *w, bool shown)
{
    FieldRow *row = m_cueFieldRow.value(w);
    if (row == nullptr)
    {
        m_cueForm->setRowVisible(w, shown);
        return;
    }
    // An area with nothing to show goes, heading and all.
    row->setFieldShown(w, shown);
    m_cueForm->setRowVisible(row, row->anyShown());
}

void ShowTreeView::nameCueAreas(bool hit)
{
    if (FieldLabel *l = qobject_cast<FieldLabel *>(cueRowLabel(m_cueAreaCue)))
        l->setName(hit ? tr("Hit") : tr("Cue"));
    if (FieldLabel *l = qobject_cast<FieldLabel *>(cueRowLabel(m_cueAreaCueing)))
        l->setName(hit ? tr("Firing") : tr("Cueing"));
}
