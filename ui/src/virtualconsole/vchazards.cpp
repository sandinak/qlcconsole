/*
  Q Light Controller Plus
  vchazards.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QLabel>
#include <QDebug>

#include "hazardpanel.h"
#include "vchazards.h"
#include "doc.h"

VCHazards::VCHazards(QWidget *parent, Doc *doc)
    : VCWidget(parent, doc)
    , m_panel(new HazardPanel(doc, HazardPanel::OnConsole, this))
    , m_none(new QLabel(tr("No fixture in this show is a hazard."), this))
{
    setObjectName(VCHazards::staticMetaObject.className());
    setType(VCWidget::HazardsWidget);
    setCaption(QString());
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(6, 6, 6, 6);
    v->addWidget(m_panel);
    m_none->setAlignment(Qt::AlignCenter);
    m_none->setWordWrap(true);
    v->addWidget(m_none);
    v->addStretch(1);
    resize(QSize(320, 260));
    connect(m_panel, &HazardPanel::changed, this, &VCHazards::fit);
    fit();
    slotModeChanged(m_doc->mode());
}

void VCHazards::setID(quint32 id)
{
    VCWidget::setID(id);
    if (caption().isEmpty())
        setCaption(tr("Hazards %1").arg(id));
}

void VCHazards::fit()
{
    const bool any = m_panel->hasHazards();
    m_panel->setVisible(any);
    m_none->setVisible(!any);
    const QMargins m = layout()->contentsMargins();
    const int around = m.top() + m.bottom();
    StateRows::Level level = StateRows::Full;
    while (level != StateRows::TwoColumns && m_panel->heightAt(level) > height() - around)
        level = StateRows::Level(level + 1);
    m_panel->setLevel(level);
    // Too small for every row even so: it grows, none is left out.
    setMinimumSize(200, any ? m_panel->heightAt(StateRows::TwoColumns) + around : 40);
}

void VCHazards::resizeEvent(QResizeEvent *ev)
{
    VCWidget::resizeEvent(ev);
    fit();
}

void VCHazards::enableWidgetUI(bool enable)
{
    // Design (and live edit): the mouse moves and sizes the widget.
    m_panel->setAttribute(Qt::WA_TransparentForMouseEvents, !enable);
    m_none->setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void VCHazards::slotModeChanged(Doc::Mode mode)
{
    enableWidgetUI(mode == Doc::Operate && !isDisabled());
    VCWidget::slotModeChanged(mode);
}

VCWidget *VCHazards::createCopy(VCWidget *parent) const
{
    Q_ASSERT(parent != NULL);
    VCHazards *copy = new VCHazards(parent, m_doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    return copy;
}

void VCHazards::editProperties()
{
    QMessageBox::information(this, tr("Hazards"),
                             tr("Nothing to set here: it always shows every hazard and every spotter in the show. "
                                "Who spots which hazard is in File ▸ Show Settings ▸ Hazards."));
}

bool VCHazards::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCVCHazards)
    {
        qWarning() << Q_FUNC_INFO << "Hazards node not found";
        return false;
    }
    loadXMLCommon(root);
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCWindowState)
        {
            int x = 0, y = 0, w = 0, h = 0;
            bool visible = true;
            loadXMLWindowState(root, &x, &y, &w, &h, &visible);
            setGeometry(x, y, w, h);
        }
        else if (root.name() == KXMLQLCVCWidgetAppearance)
        {
            loadXMLAppearance(root);
        }
        else
        {
            root.skipCurrentElement();
        }
    }
    return true;
}

bool VCHazards::saveXML(QXmlStreamWriter *doc)
{
    Q_ASSERT(doc != NULL);
    doc->writeStartElement(KXMLQLCVCHazards);
    saveXMLCommon(doc);
    saveXMLWindowState(doc);
    saveXMLAppearance(doc);
    doc->writeEndElement();
    return true;
}
