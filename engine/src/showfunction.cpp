/*
  Q Light Controller Plus
  showfunction.cpp

  Copyright (c) Massimo Callegari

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
#include <QDebug>

#include "showfunction.h"
#include <algorithm>

#include "function.h"
#include "doc.h"
#include "qlcfile.h"

#define KXMLShowFunctionID QStringLiteral("ID")
#define KXMLShowFunctionStartTime QStringLiteral("StartTime")
#define KXMLShowFunctionSourceOffset QStringLiteral("SourceOffset")
#define KXMLShowFunctionDuration QStringLiteral("Duration")
#define KXMLShowFunctionColor QStringLiteral("Color")
#define KXMLShowFunctionLocked QStringLiteral("Locked")
#define KXMLShowFunctionTempo QStringLiteral("Tempo")
#define KXMLShowFunctionDownbeat QStringLiteral("Downbeat")
#define KXMLShowFunctionTempoSource QStringLiteral("TempoSource")
#define KXMLShowFunctionTempoMap QStringLiteral("TempoMap")
#define KXMLShowFunctionTempoFrom QStringLiteral("TempoFrom")
#define KXMLShowFunctionMeter QStringLiteral("Meter")
#define KXMLShowFunctionCueTimes QStringLiteral("CueTimes")

ShowFunction::ShowFunction(quint32 id, QObject *parent)
    : QObject(parent)
    , m_id(id)
    , m_functionId(Function::invalidId())
    , m_startTime(UINT_MAX)
    , m_duration(0)
    , m_color(QColor())
    , m_locked(false)
    , m_intensityOverrideId(-1)
    , m_tempoBpm(0)
    , m_downbeatMs(0)
    , m_tempoSource(TempoUnknown)
    , m_tempoSteadyFrom(0)
{
}

quint32 ShowFunction::id() const
{
    return m_id;
}

void ShowFunction::setFunctionID(quint32 id)
{
    if (id == m_functionId)
        return;

    m_functionId = id;
    emit functionIDChanged();
}

quint32 ShowFunction::functionID() const
{
    return m_functionId;
}

void ShowFunction::setStartTime(quint32 time)
{
    if (time == m_startTime)
        return;

    m_startTime = time;
    emit startTimeChanged();
}

void ShowFunction::setSourceOffset(quint32 ms)
{
    if (ms == m_sourceOffset)
        return;
    m_sourceOffset = ms;
    emit sourceOffsetChanged();
}

quint32 ShowFunction::startTime() const
{
    return m_startTime;
}

void ShowFunction::setDuration(quint32 duration)
{
    if (duration == m_duration)
        return;

    m_duration = duration;
    emit durationChanged();
}

quint32 ShowFunction::duration() const
{
    return m_duration;
}

quint32 ShowFunction::duration(const Doc *doc) const
{
    if (m_duration)
        return m_duration;

    if (doc == NULL)
        return 0;

    Function *f = doc->function(m_functionId);
    if (f == NULL)
        return 0;

    return f->totalDuration();
}

void ShowFunction::setColor(QColor color)
{
    if (color == m_color)
        return;

    m_color = color;
    emit colorChanged();
}

QColor ShowFunction::color() const
{
    return m_color;
}

QColor ShowFunction::defaultColor(Function::Type type)
{
    switch (type)
    {
        case Function::ChaserType:    return QColor(85, 107, 128);
        case Function::AudioType:     return QColor(96, 128, 83);
        case Function::RGBMatrixType: return QColor(101, 155, 155);
        case Function::EFXType:       return QColor(128, 60, 60);
        case Function::VideoType:     return QColor(147, 140, 20);
        case Function::CollectionType: return QColor(120, 80, 140);
        case Function::SceneType:     return QColor(70, 110, 150);
        default: return QColor(100, 100, 100);
    }
}

void ShowFunction::setLocked(bool locked)
{
    if (locked == m_locked)
        return;

    m_locked = locked;
    emit lockedChanged();
}

bool ShowFunction::isLocked() const
{
    return m_locked;
}

int ShowFunction::intensityOverrideId() const
{
    return m_intensityOverrideId;
}

void ShowFunction::setIntensityOverrideId(int id)
{
    m_intensityOverrideId = id;
}

/************************************************************************
 * Song tempo
 ***********************************************************************/

void ShowFunction::setTempo(double bpm, qint32 downbeatMs, TempoSource source)
{
    if (bpm < 0 || bpm > 999)
        bpm = 0;
    // two decimals, as saved
    bpm = qRound(bpm * 100.0) / 100.0;
    const bool clearMap = (bpm <= 0) && (m_tempoPoints.isEmpty() == false || m_tempoSteadyFrom != 0);
    if (qFuzzyCompare(bpm + 1.0, m_tempoBpm + 1.0) && downbeatMs == m_downbeatMs
        && source == m_tempoSource && clearMap == false)
        return;
    m_tempoBpm = bpm;
    m_downbeatMs = downbeatMs;
    m_tempoSource = source;
    if (clearMap)
    {
        m_tempoPoints.clear();
        m_tempoSteadyFrom = 0;
    }
    emit tempoChanged();
}

void ShowFunction::setTempoMap(const QVector<TempoPoint> &points, qint32 steadyFromMs)
{
    // two decimals, as saved; by time
    QVector<TempoPoint> pts;
    for (TempoPoint p : points)
    {
        if (!(p.bpm > 0 && p.bpm <= 999) || qAbs(qint64(p.ms)) > TempoPoint::MaxMs)
            continue;
        p.bpm = qRound(p.bpm * 100.0) / 100.0;
        pts.append(p);
    }
    std::stable_sort(pts.begin(), pts.end(),
                     [](const TempoPoint &a, const TempoPoint &b) { return a.ms < b.ms; });
    steadyFromMs = qMax(0, steadyFromMs);
    if (pts == m_tempoPoints && steadyFromMs == m_tempoSteadyFrom)
        return;
    m_tempoPoints = pts;
    m_tempoSteadyFrom = steadyFromMs;
    emit tempoChanged();
}

TempoMap ShowFunction::tempoMap() const
{
    if (hasTempo() == false)
        return TempoMap();
    if (m_tempoPoints.isEmpty())
        return TempoMap::constant(m_tempoBpm, double(m_downbeatMs));
    return TempoMap(m_tempoPoints, double(m_downbeatMs));
}

bool ShowFunction::hasTempo() const
{
    return m_tempoBpm > 0 && (m_tempoSource == TempoDetected || m_tempoSource == TempoManual);
}

void ShowFunction::setBeatsPerBar(int beats)
{
    beats = (beats >= 2 && beats <= 12) ? beats : 0;
    if (beats == m_beatsPerBar)
        return;
    m_beatsPerBar = beats;
    emit tempoChanged();
}

void ShowFunction::copyTempoFrom(const ShowFunction *other)
{
    if (other != NULL)
    {
        setTempo(other->m_tempoBpm, other->m_downbeatMs, other->m_tempoSource);
        setTempoMap(other->m_tempoPoints, other->m_tempoSteadyFrom);
        setBeatsPerBar(other->m_beatsPerBar);
    }
    if (other != NULL)
        setSourceOffset(other->m_sourceOffset);
}

/************************************************************************
 * Load & Save
 ***********************************************************************/

bool ShowFunction::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLShowFunction)
    {
        qWarning() << Q_FUNC_INFO << "ShowFunction node not found";
        return false;
    }

    QXmlStreamAttributes attrs = root.attributes();

    if (attrs.hasAttribute(KXMLShowFunctionID))
        setFunctionID(attrs.value(KXMLShowFunctionID).toString().toUInt());
    if (attrs.hasAttribute(KXMLShowFunctionStartTime))
        setStartTime(attrs.value(KXMLShowFunctionStartTime).toString().toUInt());
    if (attrs.hasAttribute(KXMLShowFunctionDuration))
        setDuration(attrs.value(KXMLShowFunctionDuration).toString().toUInt());
    if (attrs.hasAttribute(KXMLShowFunctionSourceOffset))
        setSourceOffset(attrs.value(KXMLShowFunctionSourceOffset).toString().toUInt());
    if (attrs.hasAttribute(KXMLShowFunctionColor))
        setColor(QColor(attrs.value(KXMLShowFunctionColor).toString()));
    if (attrs.hasAttribute(KXMLShowFunctionLocked))
        setLocked(true);
    if (attrs.value(KXMLShowFunctionCueTimes) == QLatin1String("1"))
        setCueTimes(true);
    if (attrs.hasAttribute(KXMLShowFunctionTempoSource))
    {
        const QString src = attrs.value(KXMLShowFunctionTempoSource).toString();
        TempoSource source = TempoUnknown;
        if (src == QLatin1String("Manual"))
            source = TempoManual;
        else if (src == QLatin1String("Detected"))
            source = TempoDetected;
        else if (src == QLatin1String("None"))
            source = TempoNone;
        setTempo(QLCFile::number(attrs.value(KXMLShowFunctionTempo)),
                 attrs.value(KXMLShowFunctionDownbeat).toString().toInt(), source);
        // A map (Q400 tempo map): an older show has the one tempo
        if (attrs.hasAttribute(KXMLShowFunctionTempoMap) && tempoBpm() > 0)
            setTempoMap(TempoMap::pointsFromString(attrs.value(KXMLShowFunctionTempoMap).toString()),
                        attrs.value(KXMLShowFunctionTempoFrom).toString().toInt());
        if (attrs.hasAttribute(KXMLShowFunctionMeter))
            setBeatsPerBar(attrs.value(KXMLShowFunctionMeter).toString().toInt());
    }

    root.skipCurrentElement();

    return true;
}

bool ShowFunction::saveXML(QXmlStreamWriter *doc, quint32 trackId) const
{
    Q_ASSERT(doc != NULL);

    /* Main tag */
    doc->writeStartElement(KXMLShowFunction);

    /* Attributes */
    if (trackId != UINT_MAX)
    {
        doc->writeAttribute(KXMLShowFunctionUid, QString::number(m_id));
        doc->writeAttribute(KXMLShowFunctionTrackId, QString::number(trackId));
    }
    doc->writeAttribute(KXMLShowFunctionID, QString::number(functionID()));
    doc->writeAttribute(KXMLShowFunctionStartTime, QString::number(startTime()));
    if (m_duration)
        doc->writeAttribute(KXMLShowFunctionDuration, QString::number(m_duration));
    if (m_sourceOffset)
        doc->writeAttribute(KXMLShowFunctionSourceOffset, QString::number(m_sourceOffset));
    if (color().isValid())
        doc->writeAttribute(KXMLShowFunctionColor, color().name());
    if (isLocked())
        doc->writeAttribute(KXMLShowFunctionLocked, QString::number(m_locked));
    if (cueTimes())
        doc->writeAttribute(KXMLShowFunctionCueTimes, QStringLiteral("1"));
    if (m_tempoSource != TempoUnknown)
    {
        static const char *const names[] = { "", "None", "Detected", "Manual" };
        doc->writeAttribute(KXMLShowFunctionTempoSource, QString::fromLatin1(names[m_tempoSource]));
        if (m_tempoBpm > 0)
        {
            doc->writeAttribute(KXMLShowFunctionTempo, QString::number(m_tempoBpm, 'f', 2));
            doc->writeAttribute(KXMLShowFunctionDownbeat, QString::number(m_downbeatMs));
            if (m_tempoPoints.isEmpty() == false)
                doc->writeAttribute(KXMLShowFunctionTempoMap, TempoMap::pointsToString(m_tempoPoints));
            if (m_tempoSteadyFrom > 0)
                doc->writeAttribute(KXMLShowFunctionTempoFrom, QString::number(m_tempoSteadyFrom));
            if (m_beatsPerBar > 0)
                doc->writeAttribute(KXMLShowFunctionMeter, QString::number(m_beatsPerBar));
        }
    }

    doc->writeEndElement();

    return true;
}
