/*
  Q Light Controller Plus
  markeffect.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDebug>

#include "markeffect.h"
#include "doc.h"
#include "fixture.h"
#include "qlcfixturemode.h"
#include "mastertimer.h"
#include "universe.h"
#include "qlcchannel.h"
#include "wledfixture.h"
#include "shutterautoopen.h"

MarkEffect::MarkEffect(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
    , m_layer(doc, Universe::Hold, 0, QStringLiteral("Mark"))
    , m_wledLayer(doc, Universe::Override, 0, QStringLiteral("Mark"))
{
    // Auto-handoff crosses threads: writeDMX (MasterTimer thread) emits, this
    // slot releases the mark on the GUI thread.
    connect(this, SIGNAL(fixtureRevealed(quint32)),
            this, SLOT(slotFixtureRevealed(quint32)), Qt::QueuedConnection);
}

MarkEffect::~MarkEffect()
{
    if (m_registered && m_doc && m_doc->masterTimer())
        m_doc->masterTimer()->unregisterDMXSource(this);
}

void MarkEffect::markFixture(quint32 fixtureId, const QHash<quint32, uchar> &values)
{
    if (values.isEmpty())
    {
        unmarkFixture(fixtureId);
        return;
    }
    m_marked.insert(fixtureId, values);
    rebuild(fixtureId);
}

void MarkEffect::unmarkFixture(quint32 fixtureId)
{
    if (m_marked.remove(fixtureId) > 0)
        rebuild();
}

void MarkEffect::unmarkAll()
{
    if (m_marked.isEmpty())
        return;
    m_marked.clear();
    rebuild();
}

bool MarkEffect::isMarked(quint32 fixtureId) const
{
    return m_marked.contains(fixtureId);
}

QList<quint32> MarkEffect::markedFixtures() const
{
    return m_marked.keys();
}

bool MarkEffect::isEmpty() const
{
    return m_marked.isEmpty();
}

void MarkEffect::slotFixtureRevealed(quint32 fixtureId)
{
    // The cue that lit the fixture now owns it — drop the mark.
    unmarkFixture(fixtureId);
}

void MarkEffect::rebuild(quint32 renewFixture)
{
    QList<FixEntry> entries;

    for (QHash<quint32, QHash<quint32, uchar>>::const_iterator it = m_marked.constBegin();
         it != m_marked.constEnd(); ++it)
    {
        Fixture *fxi = m_doc->fixture(it.key());
        if (fxi == NULL || !fxi->isPatched())
            continue;

        FixEntry entry;
        entry.fixtureId = it.key();
        entry.universeId = (int)fxi->universe();

        // What says it is lit (for auto-handoff), at absolute addresses.
        for (CueOutput::LightChannel l : CueOutput::lightChannels(fxi))
        {
            // A ring this mark holds itself (marked by hand): no cue's doing.
            if (l.ring && it.value().contains(l.channel))
                continue;
            l.channel += fxi->address();
            if (l.channel < UNIVERSE_SIZE)
                entry.light.append(l);
        }
        // Its shutters that can close: closed keeps it dark too.
        for (quint32 c : ShutterAutoOpen::closingShutters(fxi))
        {
            const int absAddr = (int)fxi->address() + (int)c;
            if (absAddr < 0 || absAddr >= UNIVERSE_SIZE)
                continue;
            entry.shutters.append({ absAddr, ShutterAutoOpen::closedRanges(fxi->channel(c)) });
        }

        const QHash<quint32, uchar> &vals = it.value();
        for (QHash<quint32, uchar>::const_iterator vit = vals.constBegin();
             vit != vals.constEnd(); ++vit)
        {
            if (vit.key() >= fxi->channels())
                continue;
            int absAddr = (int)fxi->address() + (int)vit.key();
            if (absAddr < 0 || absAddr >= UNIVERSE_SIZE)
                continue;
            entry.writes.append(qMakePair(absAddr, vit.value()));
        }

        if (!entry.writes.isEmpty())
            entries.append(entry);
    }

    /* The held values, as one layer under everything. A fixture a cue has
       revealed is let go of by then (slotFixtureRevealed() unmarks it). */
    QList<OutputLayer::Level> levels, wledLevels;
    for (const FixEntry &e : entries)
    {
        Fixture *fxi = m_doc->fixture(e.fixtureId);
        if (fxi == nullptr)
            continue;
        /* A WLED running effects is dark by its Master Dimmer alone (off,
           on its own API): its colours are settings, held like its effect,
           so the GO is only its brightness. */
        const bool wled = WledFixture::runsEffects(fxi);
        const quint32 master = fxi->masterIntensityChannel();
        for (const auto &w : e.writes)
        {
            // Never an intensity (a colour mix too): a mark is dark. (Written
            // straight to the universe, one was zeroed by the next frame.)
            const quint32 ch = quint32(w.first) - fxi->address();
            const QLCChannel *qch = fxi->channel(ch);
            if (wled ? ch == master
                     : (qch != nullptr && qch->group() == QLCChannel::Intensity))
                continue;
            (wled ? wledLevels : levels).append({ e.fixtureId, ch, w.second });
        }
    }
    // Show only: the fixture just marked is set now; the others keep the
    // session they were marked in (an auto-unmark rebuild renews nothing).
    auto renewed = [renewFixture](const OutputLayer::Level &l) { return l.fixtureId == renewFixture; };
    m_layer.set(levels, renewed);
    m_wledLayer.set(wledLevels, renewed);

    {
        QMutexLocker locker(&m_mutex);
        m_entries = entries;
        // Forget reveal edges for fixtures no longer (or freshly re-) marked.
        QSet<quint32> live;
        for (const FixEntry &e : entries) live.insert(e.fixtureId);
        m_revealed.intersect(live);
    }

    bool hasWork = !m_marked.isEmpty();
    if (hasWork && !m_registered && m_doc && m_doc->masterTimer())
    {
        m_doc->masterTimer()->registerDMXSource(this);
        m_registered = true;
    }
    else if (!hasWork && m_registered && m_doc && m_doc->masterTimer())
    {
        m_doc->masterTimer()->unregisterDMXSource(this);
        m_registered = false;
    }
}

void MarkEffect::writeDMX(MasterTimer *timer, QList<Universe*> universes)
{
    Q_UNUSED(timer)
    QMutexLocker locker(&m_mutex);

    for (const FixEntry &e : m_entries)
    {
        if (e.universeId < 0 || e.universeId >= universes.size())
            continue;
        Universe *uni = universes.at(e.universeId);
        if (!uni)
            continue;

        // Auto-handoff: a real cue is lighting this fixture → stop forcing its
        // pre-position and release the mark (once). The cue was pre-set to these
        // same values, so the take-over is seamless.
        if (isLit(e, uni))
        {
            if (!m_revealed.contains(e.fixtureId))
            {
                m_revealed.insert(e.fixtureId);
                emit fixtureRevealed(e.fixtureId);   // queued → slotFixtureRevealed
            }
            continue;
        }

        // The values themselves go out through m_layer (a fader).
    }
}

bool MarkEffect::isLit(const FixEntry &e, const Universe *uni)
{
    if (e.light.isEmpty() && e.shutters.isEmpty())
        return false;                    // nothing says it is lit
    bool up = e.light.isEmpty();
    for (const CueOutput::LightChannel &l : e.light)
    {
        if (l.darkAt(uni->preGMValue(int(l.channel))))
            continue;
        if (l.ring)
            return true;                 // on, whatever the dimmer and shutter
        up = true;
    }
    if (!up)
        return false;
    /* Closed when every shutter that can close is: read after the Grand
       Master and auto-open (ShutterAutoOpen), as it goes out -- a cue that
       brings the level up and lets auto-open open the shutter lights it. */
    for (const ShutterGate &g : e.shutters)
    {
        const uchar v = uni->postGMValue(g.addr);
        bool closed = false;
        for (const QPair<uchar, uchar> &r : g.closed)
            if (v >= r.first && v <= r.second)
            {
                closed = true;
                break;
            }
        if (!closed)
            return true;                 // a shutter is open
    }
    return e.shutters.isEmpty();
}

bool MarkEffect::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    if (m_marked.isEmpty())
        return true;

    doc->writeStartElement(KXMLQLCMark);

    for (QHash<quint32, QHash<quint32, uchar>>::const_iterator it = m_marked.constBegin();
         it != m_marked.constEnd(); ++it)
    {
        doc->writeStartElement(KXMLQLCMarkFixture);
        doc->writeAttribute(KXMLQLCMarkFixtureID, QString::number(it.key()));

        const QHash<quint32, uchar> &vals = it.value();
        for (QHash<quint32, uchar>::const_iterator vit = vals.constBegin();
             vit != vals.constEnd(); ++vit)
        {
            doc->writeStartElement(KXMLQLCMarkChannel);
            doc->writeAttribute(KXMLQLCMarkChannelNum, QString::number(vit.key()));
            doc->writeCharacters(QString::number(vit.value()));
            doc->writeEndElement();
        }
        doc->writeEndElement();
    }

    doc->writeEndElement();
    return true;
}

bool MarkEffect::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCMark)
    {
        qWarning() << Q_FUNC_INFO << "Mark node not found";
        return false;
    }

    m_marked.clear();

    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCMarkFixture)
        {
            bool ok = false;
            quint32 fid = root.attributes().value(KXMLQLCMarkFixtureID).toString().toUInt(&ok);
            QHash<quint32, uchar> vals;

            while (root.readNextStartElement())
            {
                if (root.name() == KXMLQLCMarkChannel)
                {
                    quint32 ch = root.attributes().value(KXMLQLCMarkChannelNum).toString().toUInt();
                    uchar v = (uchar)root.readElementText().toUInt();
                    vals.insert(ch, v);
                }
                else
                {
                    root.skipCurrentElement();
                }
            }

            if (ok && !vals.isEmpty())
                m_marked.insert(fid, vals);
        }
        else
        {
            root.skipCurrentElement();
        }
    }

    rebuild();
    return true;
}
