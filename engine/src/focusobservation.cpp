/*
  Q Light Controller Plus
  focusobservation.cpp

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
#include <cmath>

#include "focusobservation.h"

#define KXMLFocusObservation QStringLiteral("FocusObservation")

bool FocusObservation::operator==(const FocusObservation &o) const
{
    return fixtureId == o.fixtureId && targetId == o.targetId && point == o.point
           && panDeg == o.panDeg && tiltDeg == o.tiltDeg && panOffsetDeg == o.panOffsetDeg
           && tiltOffsetDeg == o.tiltOffsetDeg && source == o.source && when == o.when;
}

QString FocusObservation::sourceToString(Source s)
{
    switch (s)
    {
        case Fixture: return QStringLiteral("Fixture");
        case Camera:  return QStringLiteral("Camera");
        case Manual:  break;
    }
    return QStringLiteral("Manual");
}

FocusObservation::Source FocusObservation::stringToSource(const QString &s)
{
    if (s == QLatin1String("Fixture"))
        return Fixture;
    if (s == QLatin1String("Camera"))
        return Camera;
    return Manual;
}

static QString mm(float metres)
{
    return QString::number(qRound(double(metres) * 1000.0));
}

static QString deg(float d)
{
    // Hundredths of a degree: what a nudge can tell apart, and it reads back
    // the same.
    return QString::number(std::round(double(d) * 100.0) / 100.0, 'f', 2);
}

void FocusObservation::saveXML(QXmlStreamWriter *doc) const
{
    if (doc == nullptr || !isValid())
        return;
    doc->writeStartElement(KXMLFocusObservation);
    doc->writeAttribute(QStringLiteral("Fixture"), QString::number(fixtureId));
    if (targetId != UINT_MAX)
        doc->writeAttribute(QStringLiteral("Target"), QString::number(targetId));
    doc->writeAttribute(QStringLiteral("X"), mm(point.x()));
    doc->writeAttribute(QStringLiteral("Y"), mm(point.y()));
    doc->writeAttribute(QStringLiteral("Z"), mm(point.z()));
    doc->writeAttribute(QStringLiteral("Pan"), deg(panDeg));
    doc->writeAttribute(QStringLiteral("Tilt"), deg(tiltDeg));
    if (panOffsetDeg != 0.0f)
        doc->writeAttribute(QStringLiteral("PanOffset"), deg(panOffsetDeg));
    if (tiltOffsetDeg != 0.0f)
        doc->writeAttribute(QStringLiteral("TiltOffset"), deg(tiltOffsetDeg));
    doc->writeAttribute(QStringLiteral("Source"), sourceToString(source));
    if (when.isValid())
        doc->writeAttribute(QStringLiteral("When"), when.toUTC().toString(Qt::ISODate));
    doc->writeEndElement();
}

bool FocusObservation::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLFocusObservation)
        return false;
    const QXmlStreamAttributes a = root.attributes();
    bool ok = false;
    const quint32 fid = a.value(QStringLiteral("Fixture")).toUInt(&ok);
    root.skipCurrentElement();
    if (!ok)
        return false;
    *this = FocusObservation();
    fixtureId = fid;
    if (a.hasAttribute(QStringLiteral("Target")))
        targetId = a.value(QStringLiteral("Target")).toUInt();
    point = QVector3D(a.value(QStringLiteral("X")).toFloat() / 1000.0f,
                      a.value(QStringLiteral("Y")).toFloat() / 1000.0f,
                      a.value(QStringLiteral("Z")).toFloat() / 1000.0f);
    panDeg = a.value(QStringLiteral("Pan")).toFloat();
    tiltDeg = a.value(QStringLiteral("Tilt")).toFloat();
    panOffsetDeg = a.value(QStringLiteral("PanOffset")).toFloat();
    tiltOffsetDeg = a.value(QStringLiteral("TiltOffset")).toFloat();
    source = stringToSource(a.value(QStringLiteral("Source")).toString());
    if (a.hasAttribute(QStringLiteral("When")))
        when = QDateTime::fromString(a.value(QStringLiteral("When")).toString(), Qt::ISODate);
    return true;
}
