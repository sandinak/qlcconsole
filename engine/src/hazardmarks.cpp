/*
  Q Light Controller Plus - qlcconsole
  hazardmarks.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QRegularExpression>
#include <QDebug>

#include <algorithm>

#include "hazardmarks.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"

#define KXMLHazardKind      QStringLiteral("Kind")
#define KXMLHazardSource    QStringLiteral("Source")
#define KXMLHazardChannel   QStringLiteral("Channel")
#define KXMLHazardName      QStringLiteral("Name")
#define KXMLHazardReviewed  QStringLiteral("Reviewed")
#define KXMLHazardZero      QStringLiteral("Zero")
#define KXMLHazardOutput    QStringLiteral("Output")
#define KXMLHazardMin       QStringLiteral("Min")
#define KXMLHazardMax       QStringLiteral("Max")

bool HazardMarks::Channel::inRange(int value) const
{
    for (const Range &r : output)
        if (value >= r.min && value <= r.max)
            return true;
    return false;
}

void HazardMarks::Channel::normalize()
{
    QList<Range> in = output;
    for (Range &r : in)
    {
        r.min = qBound(0, r.min, 255);
        r.max = qBound(0, r.max, 255);
        if (r.min > r.max)
            std::swap(r.min, r.max);
    }
    std::sort(in.begin(), in.end(), [](const Range &a, const Range &b) { return a.min < b.min; });
    output.clear();
    for (const Range &r : std::as_const(in))
    {
        if (!output.isEmpty() && r.min <= output.last().max + 1)
            output.last().max = qMax(output.last().max, r.max);
        else
            output << r;
    }
}

bool HazardMarks::canCauseOutput(const QString &name, int value) const
{
    auto it = channels.constFind(name);
    if (it == channels.constEnd() || !it->reviewed || it->zeroUnknown)
        return true;
    return it->inRange(value);
}

int HazardMarks::offValue(const QString &name, bool *known) const
{
    for (int v = 0; v < 256; ++v)
        if (!canCauseOutput(name, v))
        {
            if (known != nullptr)
                *known = true;
            return v;
        }
    if (known != nullptr)
        *known = false;
    return 0;
}

bool HazardMarks::allReviewed(const QStringList &names) const
{
    for (const QString &n : names)
    {
        auto it = channels.constFind(n);
        if (it == channels.constEnd() || !it->reviewed || it->zeroUnknown)
            return false;
    }
    return true;
}

HazardMarks HazardMarks::stricter(const HazardMarks &a, const HazardMarks &b)
{
    if (!a.isHazard())
        return b;
    if (!b.isHazard())
        return a;
    HazardMarks out;
    out.kind = a.kind == Burst || b.kind == Burst ? Burst : Running;
    out.source = a.source == b.source ? a.source : QString();
    for (auto it = a.channels.constBegin(); it != a.channels.constEnd(); ++it)
    {
        auto other = b.channels.constFind(it.key());
        if (other == b.channels.constEnd())
            continue;           // no entry: not reviewed
        Channel c;
        c.reviewed = it->reviewed && other->reviewed;
        c.zeroUnknown = it->zeroUnknown || other->zeroUnknown;
        c.output = it->output + other->output;
        c.normalize();
        out.channels.insert(it.key(), c);
    }
    return out;
}

bool HazardMarks::isUnclassedLaser(const QLCFixtureDef *def, const QLCFixtureMode *mode)
{
    if (def == nullptr || def->type() != QLCFixtureDef::Laser)
        return false;
    const QLCPhysical p = mode != nullptr ? mode->physical() : def->physical();
    return p.laserClass() == QLCPhysical::NoLaserClass;
}

HazardMarks HazardMarks::declaredBy(const QLCFixtureDef *def, const QLCFixtureMode *mode)
{
    if (def == nullptr)
        return HazardMarks();
    HazardMarks out = def->hazardMarks();
    if (!out.isHazard())
    {
        auto dangerous = [def](const QLCFixtureMode *m) {
            const QLCPhysical p = m != nullptr ? m->physical() : def->physical();
            return QLCPhysical::isHazardousLaserClass(p.laserClass()) || isUnclassedLaser(def, m);
        };
        bool laser = dangerous(mode);
        if (mode == nullptr)
            for (const QLCFixtureMode *m : const_cast<QLCFixtureDef *>(def)->modes())
                laser = laser || dangerous(m);
        if (laser)
            out.kind = Running;
    }
    return stricter(out, def->otherCopyHazard());
}

/****************************************************************************
 * Suggestions
 ****************************************************************************/

namespace
{
QString trs(const char *text)
{
    return QCoreApplication::translate("HazardMarks", text);
}

bool says(const QString &text, const char *pattern)
{
    return text.contains(QRegularExpression(QLatin1String(pattern), QRegularExpression::CaseInsensitiveOption));
}

/** A range's name that says nothing comes out: "Off", "Blackout", "No
 *  strobe". "No function" does not: on some lasers the beam is on there. */
bool namesOff(const QString &name)
{
    return says(name, "\\b(off|blackout|black out|closed?|no (output|beam|light|laser|strobe|fog|haze|smoke)|"
                      "disabled?|stop(ped)?)\\b|\\b0 ?%|\\b0 ?(-|to|\\x{2013}) ?100 ?%")
        && !says(name, "\\b(sound|auto|random|music)\\b");
}
}

HazardMarks::Channel HazardMarks::suggestion(const QLCFixtureDef *def, const QLCChannel *ch, QString *why)
{
    Channel c;
    QString because;
    if (ch == nullptr)
        return c;
    const QString n = ch->name();
    const bool laser = def != nullptr && def->type() == QLCFixtureDef::Laser;

    /* The owner's rule (2026-12-23): any channel that can cause output is
       tagged. Only these few kinds are proposed as never. */
    const bool output = says(n, "smoke|fog|haze|volume|output|fire|flame|ignit|laser|macro|auto|timer|interval|sound|spark|co2");
    bool never = false;
    if (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt)
    {
        never = true;
        because = trs("Movement");
    }
    else if (!output && (ch->group() == QLCChannel::Prism || says(n, "\\bpris[mi]")))
    {
        never = true;
        because = trs("Prism");
    }
    else if (!output && says(n, "\\bheat"))
    {
        never = true;
        because = trs("Heater");
    }
    if (never)
    {
        if (why != nullptr)
            *why = because;
        return c;
    }

    if (says(n, "timer|interval"))
        because = trs("Timer: can start it by itself");
    else if (says(n, "smoke|fog|haze"))
        because = trs("Smoke");
    else if (says(n, "\\bfan\\b"))
        because = trs("Fan");
    else if (ch->group() == QLCChannel::Shutter)
        because = trs("Strobe or shutter");
    else if (ch->group() == QLCChannel::Colour
             || (ch->group() == QLCChannel::Intensity && ch->colour() != QLCChannel::NoColour))
        because = laser ? trs("Laser color") : trs("Color");
    else if (ch->group() == QLCChannel::Intensity)
        because = trs("Intensity");
    else if (says(n, "macro|auto|sound|program|effect|mode") || ch->group() == QLCChannel::Effect)
        because = trs("Can run by itself");
    else
        because = trs("Not known: tagged to be safe");

    /* From 0 up, or from where the range at 0 ends when the definition
       names that one as off. A dimmer preset is 0 to 100%. */
    int from = 1;
    c.zeroUnknown = true;
    if (ch->preset() == QLCChannel::IntensityMasterDimmer || ch->preset() == QLCChannel::IntensityDimmer)
        c.zeroUnknown = false;
    else if (QLCCapability *cap = ch->searchCapability(uchar(0)))
    {
        /* The question at 0 is the question about the whole range there. */
        const bool whole = cap->min() == 0 && cap->max() == 255;    // "0 to 100%"
        c.zeroUnknown = !namesOff(cap->name()) && cap->preset() != QLCCapability::ShutterClose;
        from = whole ? 1 : int(cap->max()) + 1;
        if (!whole && !cap->name().isEmpty())
            because += QStringLiteral("; ") + trs("0 to %1 is \"%2\"").arg(cap->max()).arg(cap->name());
    }
    if (from <= 255)
        c.output << Range { from, 255 };
    if (why != nullptr)
        *why = because;
    return c;
}

/****************************************************************************
 * Load & Save
 ****************************************************************************/

void HazardMarks::saveXML(QXmlStreamWriter *doc) const
{
    if (doc == nullptr || !isHazard())
        return;
    doc->writeStartElement(KXMLQLCHazard);
    // Fixture::behaviourToString()'s words for the two
    doc->writeAttribute(KXMLHazardKind, kind == Running ? QStringLiteral("HazardRunning")
                                                        : QStringLiteral("HazardBurst"));
    if (!source.isEmpty())
        doc->writeAttribute(KXMLHazardSource, source);
    for (auto it = channels.constBegin(); it != channels.constEnd(); ++it)
    {
        doc->writeStartElement(KXMLHazardChannel);
        doc->writeAttribute(KXMLHazardName, it.key());
        if (it->reviewed && !it->zeroUnknown)
            doc->writeAttribute(KXMLHazardReviewed, QStringLiteral("true"));
        if (it->zeroUnknown)
            doc->writeAttribute(KXMLHazardZero, QStringLiteral("Unknown"));
        for (const Range &r : it->output)
        {
            doc->writeStartElement(KXMLHazardOutput);
            doc->writeAttribute(KXMLHazardMin, QString::number(r.min));
            doc->writeAttribute(KXMLHazardMax, QString::number(r.max));
            doc->writeEndElement();
        }
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void HazardMarks::loadXML(QXmlStreamReader &doc)
{
    *this = HazardMarks();
    const QXmlStreamAttributes attrs = doc.attributes();
    /* A <Hazard> of a kind this version cannot read is still a hazard: the
       stricter of the two. */
    kind = attrs.value(KXMLHazardKind) == QLatin1String("HazardRunning") ? Running : Burst;
    source = attrs.value(KXMLHazardSource).toString();
    while (doc.readNextStartElement())
    {
        if (doc.name() != KXMLHazardChannel)
        {
            qWarning() << Q_FUNC_INFO << "Unknown Hazard tag:" << doc.name();
            doc.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes a = doc.attributes();
        const QString name = a.value(KXMLHazardName).toString();
        Channel c;
        c.reviewed = a.value(KXMLHazardReviewed) == QLatin1String("true");
        c.zeroUnknown = a.hasAttribute(KXMLHazardZero);
        while (doc.readNextStartElement())
        {
            const QXmlStreamAttributes r = doc.attributes();
            bool okMin = false, okMax = false;
            const int lo = r.value(KXMLHazardMin).toInt(&okMin);
            const int hi = r.value(KXMLHazardMax).toInt(&okMax);
            if (doc.name() == KXMLHazardOutput && okMin && okMax && lo >= 0 && hi <= 255 && lo <= hi)
                c.output << Range { lo, hi };
            else
            {
                // Something here that can't be read: nobody's word for it.
                qWarning() << Q_FUNC_INFO << "Unreadable hazard range on channel" << name;
                c.reviewed = false;
            }
            doc.skipCurrentElement();
        }
        c.normalize();
        // Said twice: neither is believed.
        if (channels.contains(name))
            c.reviewed = false;
        channels.insert(name, c);
    }
}
