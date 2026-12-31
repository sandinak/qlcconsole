/*
  Q Light Controller Plus
  teachingsettings.cpp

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

#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "doc.h"

#define KXMLTeachingEnabled     QStringLiteral("Enabled")
#define KXMLTeachingAllowOutput QStringLiteral("AllowOutput")
#define KXMLTeachingShowControl QStringLiteral("AllowShowControl")
#define KXMLTeachingBlindControl QStringLiteral("BlindShowControl")
#define KXMLTeachingTips QStringLiteral("Tips")
#define KXMLTeachingLesson      QStringLiteral("Lesson")
#define KXMLTeachingLink        QStringLiteral("Link")
#define KXMLTeachingHandedOut   QStringLiteral("HandedOut")
#define KXMLRehearseOnTime      QStringLiteral("RehearseOnTime")
#define KXMLRehearseMissed      QStringLiteral("RehearseMissed")
#define KXMLRehearseStandby     QStringLiteral("RehearseStandby")
#define KXMLRehearseSpeak       QStringLiteral("RehearseSpeak")

TeachingSettings::TeachingSettings(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
}

void TeachingSettings::applyOutputHold()
{
    if (m_doc != nullptr && m_doc->inputOutputMap() != nullptr)
        m_doc->inputOutputMap()->setTeachingHold(holdsOutput());
}

void TeachingSettings::changed()
{
    applyOutputHold();
    if (m_doc != nullptr)
        m_doc->setModified();
    emit teachingChanged();
}

void TeachingSettings::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    changed();
}

void TeachingSettings::setAllowOutput(bool on)
{
    if (on == m_allowOutput)
        return;
    m_allowOutput = on;
    changed();
}

void TeachingSettings::setAllowShowControl(bool on)
{
    if (on == m_allowShowControl)
        return;
    m_allowShowControl = on;
    changed();
}

void TeachingSettings::setHoldShowControlInBlind(bool on)
{
    if (on == m_holdInBlind)
        return;
    m_holdInBlind = on;
    changed();
}

void TeachingSettings::setTipsForStudents(bool on)
{
    if (on == m_tipsForStudents)
        return;
    m_tipsForStudents = on;
    changed();
}

QString TeachingSettings::showControlHeldBecause(bool blind) const
{
    if (!m_enabled)
        return QString();
    if (!m_allowShowControl)
        return tr("Teaching");
    if (blind && m_holdInBlind)
        return tr("Blind (Teaching)");
    return QString();
}

QUrl TeachingSettings::handout() const
{
    const QUrl url = QUrl::fromUserInput(m_link);
    const bool web = url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http");
    return web && !url.host().isEmpty() ? url : QUrl();
}

void TeachingSettings::setLesson(const QString &lesson, const QString &link)
{
    if (lesson == m_lesson && link == m_link)
        return;
    m_lesson = lesson;
    m_link = link;
    changed();
}

TeachingSettings::Rehearse TeachingSettings::Rehearse::bounded() const
{
    Rehearse r = *this;
    r.onTimeMs = qBound(minOnTimeMs(), r.onTimeMs, maxOnTimeMs());
    r.missedMs = qBound(r.onTimeMs, r.missedMs, maxMissedMs());
    r.standbyMs = qBound(minStandbyMs(), r.standbyMs, maxStandbyMs());
    return r;
}

void TeachingSettings::setRehearse(const Rehearse &rehearse)
{
    const Rehearse r = rehearse.bounded();
    if (r == m_rehearse)
        return;
    m_rehearse = r;
    if (m_doc != nullptr)
        m_doc->setModified();
    emit teachingChanged();
}

void TeachingSettings::setHandedOut(const QString &when)
{
    if (when == m_handedOut)
        return;
    m_handedOut = when;
    changed();
}

void TeachingSettings::setHandoutSnapshot(const QByteArray &snapshot)
{
    if (snapshot == m_snapshot)
        return;
    m_snapshot = snapshot;
    emit teachingChanged();
}

QByteArray TeachingSettings::packSnapshot(const QByteArray &file)
{
    return qCompress(file, 9);
}

QByteArray TeachingSettings::unpackSnapshot(const QByteArray &snapshot)
{
    return snapshot.isEmpty() ? QByteArray() : qUncompress(snapshot);
}

void TeachingSettings::reset()
{
    if (!m_enabled && !m_allowOutput && !m_allowShowControl && !m_holdInBlind && !m_tipsForStudents && m_lesson.isEmpty() && m_link.isEmpty()
        && m_handedOut.isEmpty() && m_snapshot.isEmpty() && m_unknown.isEmpty() && m_rehearse == Rehearse())
        return;
    m_rehearse = Rehearse();
    m_enabled = false;
    m_allowOutput = false;
    m_allowShowControl = false;
    m_holdInBlind = false;
    m_tipsForStudents = false;
    m_lesson.clear();
    m_link.clear();
    m_handedOut.clear();
    m_snapshot.clear();
    m_unknown.clear();
    applyOutputHold();
    emit teachingChanged();
}

void TeachingSettings::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != nullptr);
    const bool enabled = m_saveOverride != nullptr ? m_saveOverride->enabled : m_enabled;
    const bool allow = m_saveOverride != nullptr ? m_saveOverride->allowOutput : m_allowOutput;
    const QString lesson = m_saveOverride != nullptr ? m_saveOverride->lesson : m_lesson;
    const QString link = m_saveOverride != nullptr ? m_saveOverride->link : m_link;
    const QString handedOut = m_saveOverride != nullptr ? m_saveOverride->handedOut : m_handedOut;
    const QByteArray snapshot = m_saveOverride != nullptr ? m_saveOverride->snapshot : m_snapshot;

    /* Off: nothing written, so a non-Teaching show's file is what it was
       -- unless Rehearse's settings were changed, which are kept here in
       any show (with no Enabled: an older build reads Teaching off). */
    const Rehearse defaults;
    if (!enabled && m_rehearse == defaults)
        return;

    auto writeRehearse = [&]() {
        if (m_rehearse.onTimeMs != defaults.onTimeMs)
            doc->writeAttribute(KXMLRehearseOnTime, QString::number(m_rehearse.onTimeMs));
        if (m_rehearse.missedMs != defaults.missedMs)
            doc->writeAttribute(KXMLRehearseMissed, QString::number(m_rehearse.missedMs));
        if (m_rehearse.standbyMs != defaults.standbyMs)
            doc->writeAttribute(KXMLRehearseStandby, QString::number(m_rehearse.standbyMs));
        if (m_rehearse.speak != defaults.speak)
            doc->writeAttribute(KXMLRehearseSpeak, m_rehearse.speak ? QStringLiteral("1") : QStringLiteral("0"));
    };

    doc->writeStartElement(KXMLQLCTeaching);
    if (!enabled)
    {
        writeRehearse();
        doc->writeEndElement();
        return;
    }
    doc->writeAttribute(KXMLTeachingEnabled, QStringLiteral("1"));
    if (allow)
        doc->writeAttribute(KXMLTeachingAllowOutput, QStringLiteral("1"));
    // A handout copy carries the safe defaults for the two show control flags.
    if (m_saveOverride == nullptr && m_allowShowControl)
        doc->writeAttribute(KXMLTeachingShowControl, QStringLiteral("1"));
    if (m_saveOverride == nullptr && m_holdInBlind)
        doc->writeAttribute(KXMLTeachingBlindControl, QStringLiteral("hold"));
    // Tips for students: the handout is for students, so it keeps it.
    if (m_tipsForStudents)
        doc->writeAttribute(KXMLTeachingTips, QStringLiteral("1"));
    if (!lesson.isEmpty())
        doc->writeAttribute(KXMLTeachingLesson, lesson);
    if (!link.isEmpty())
        doc->writeAttribute(KXMLTeachingLink, link);
    if (!handedOut.isEmpty())
        doc->writeAttribute(KXMLTeachingHandedOut, handedOut);
    writeRehearse();
    for (const QXmlStreamAttribute &a : m_unknown)
        doc->writeAttribute(a.qualifiedName().toString(), a.value().toString());
    if (!snapshot.isEmpty())
        doc->writeCharacters(QString::fromLatin1(snapshot.toBase64()));
    doc->writeEndElement();
}

void TeachingSettings::loadXML(QXmlStreamReader &root)
{
    const QXmlStreamAttributes attrs = root.attributes();
    m_enabled = attrs.value(KXMLTeachingEnabled) == QLatin1String("1");
    m_allowOutput = attrs.value(KXMLTeachingAllowOutput) == QLatin1String("1");
    m_allowShowControl = attrs.value(KXMLTeachingShowControl) == QLatin1String("1");
    m_holdInBlind = attrs.value(KXMLTeachingBlindControl) == QLatin1String("hold");
    m_tipsForStudents = attrs.value(KXMLTeachingTips) == QLatin1String("1");
    m_lesson = attrs.value(KXMLTeachingLesson).toString();
    m_link = attrs.value(KXMLTeachingLink).toString();
    m_handedOut = attrs.value(KXMLTeachingHandedOut).toString();
    Rehearse r;
    if (attrs.hasAttribute(KXMLRehearseOnTime))
        r.onTimeMs = attrs.value(KXMLRehearseOnTime).toInt();
    if (attrs.hasAttribute(KXMLRehearseMissed))
        r.missedMs = attrs.value(KXMLRehearseMissed).toInt();
    if (attrs.hasAttribute(KXMLRehearseStandby))
        r.standbyMs = attrs.value(KXMLRehearseStandby).toInt();
    if (attrs.hasAttribute(KXMLRehearseSpeak))
        r.speak = attrs.value(KXMLRehearseSpeak) == QLatin1String("1");
    m_rehearse = r.bounded();
    m_unknown.clear();
    for (const QXmlStreamAttribute &a : attrs)
    {
        const QString n = a.qualifiedName().toString();
        if (n != KXMLTeachingEnabled && n != KXMLTeachingAllowOutput && n != KXMLTeachingShowControl
            && n != KXMLTeachingBlindControl && n != KXMLTeachingTips && n != KXMLTeachingLesson
            && n != KXMLTeachingLink && n != KXMLTeachingHandedOut && n != KXMLRehearseOnTime
            && n != KXMLRehearseMissed && n != KXMLRehearseStandby && n != KXMLRehearseSpeak)
            m_unknown.append(a);
    }
    // The handout state, if this show came from one (text of the element)
    m_snapshot.clear();
    while (!root.atEnd())
    {
        const QXmlStreamReader::TokenType t = root.readNext();
        if (t == QXmlStreamReader::Characters && !root.isWhitespace())
            m_snapshot += root.text().toLatin1();
        else if (t == QXmlStreamReader::StartElement)
            root.skipCurrentElement();
        else if (t == QXmlStreamReader::EndElement)
            break;
    }
    m_snapshot = QByteArray::fromBase64(m_snapshot);

    // Loading doesn't modify the show.
    applyOutputHold();
    emit teachingChanged();
}
