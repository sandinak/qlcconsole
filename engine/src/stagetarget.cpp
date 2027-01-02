/*
  Q Light Controller Plus
  stagetarget.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "stagetarget.h"
#include "liveinputs.h"
#include "blocking.h"
#include "linecurve.h"
#include "qlcfile.h"

#define KXMLStageTarget        QStringLiteral("StageTarget")
#define KXMLStageTargetID      QStringLiteral("ID")
#define KXMLStageTargetName    QStringLiteral("Name")
#define KXMLStageTargetX       QStringLiteral("X")
#define KXMLStageTargetY       QStringLiteral("Y")
#define KXMLStageTargetZ       QStringLiteral("Z")
#define KXMLStageTargetColor   QStringLiteral("Color")
#define KXMLStageTargetRotation QStringLiteral("Rotation")
#define KXMLStageTargetLocked  QStringLiteral("Locked")
#define KXMLStageTargetLayerId QStringLiteral("LayerId")
#define KXMLStageTargetGroupId QStringLiteral("GroupId")
#define KXMLStageTargetKind      QStringLiteral("Kind")
#define KXMLStageTargetAimHeight QStringLiteral("AimHeight")
#define KXMLStageTargetPersonHeight QStringLiteral("PersonHeight")
#define KXMLStageTargetCostume   QStringLiteral("Costume")
#define KXMLStageTargetPeople    QStringLiteral("People")
#define KXMLStageTargetSpread    QStringLiteral("HeightSpread")
#define KXMLStageTargetSeed      QStringLiteral("Seed")
#define KXMLStageTargetBoundType QStringLiteral("BoundType")
#define KXMLStageTargetBoundId   QStringLiteral("BoundId")
#define KXMLStageTargetW         QStringLiteral("W")
#define KXMLStageTargetD         QStringLiteral("D")
#define KXMLStageTargetLinePoint QStringLiteral("LinePoint")
#define KXMLStageTargetBlocked   QStringLiteral("Blocked")
#define KXMLStageTargetSet       QStringLiteral("Set")
#define KXMLStageTargetDX        QStringLiteral("DX")
#define KXMLStageTargetDY        QStringLiteral("DY")
#define KXMLStageTargetDZ        QStringLiteral("DZ")
#define KXMLStageTargetHold      QStringLiteral("Hold")
#define KXMLStageTargetHeldBy    QStringLiteral("HeldBy")
#define KXMLStageTargetLitBy     QStringLiteral("LitBy")
#define KXMLStageTargetMic       QStringLiteral("Mic")

StageTarget::StageTarget(quint32 id, QObject *parent)
    : QObject(parent)
    , m_id(id)
    , m_position(0.0f, 0.0f, 0.0f)
    , m_color(QColor(255, 180, 0, 220))  // amber
{
}

bool StageTarget::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLStageTarget)
        return false;

    QXmlStreamAttributes a = root.attributes();
    // Restore the PERSISTED id. saveXML() writes it, and Aim palettes /
    // followspot bindings reference targets by it — so if it is not read back,
    // the loader's sequentially-assigned id silently re-numbers the targets and
    // every stored reference points at the wrong target (or none). Files older
    // than the ID attribute fall back to the id the caller assigned.
    if (a.hasAttribute(KXMLStageTargetID))    m_id   = a.value(KXMLStageTargetID).toUInt();
    if (a.hasAttribute(KXMLStageTargetName))  m_name = a.value(KXMLStageTargetName).toString();
    if (a.hasAttribute(KXMLStageTargetX))     m_position.setX(float(QLCFile::number(a.value(KXMLStageTargetX))));
    if (a.hasAttribute(KXMLStageTargetY))     m_position.setY(float(QLCFile::number(a.value(KXMLStageTargetY))));
    if (a.hasAttribute(KXMLStageTargetZ))     m_position.setZ(float(QLCFile::number(a.value(KXMLStageTargetZ))));
    if (a.hasAttribute(KXMLStageTargetColor)) m_color = QColor(a.value(KXMLStageTargetColor).toString());
    if (a.hasAttribute(KXMLStageTargetLocked)) m_locked = (a.value(KXMLStageTargetLocked).toString() == "true");
    if (a.hasAttribute(KXMLStageTargetLayerId)) m_layerId = a.value(KXMLStageTargetLayerId).toUInt();
    if (a.hasAttribute(KXMLStageTargetGroupId)) m_groupId = a.value(KXMLStageTargetGroupId).toUInt();
    if (a.hasAttribute(KXMLStageTargetKind))
        m_kind = stringToKind(a.value(KXMLStageTargetKind).toString());
    if (a.hasAttribute(KXMLStageTargetAimHeight))
        m_aimHeightOverride = float(QLCFile::number(a.value(KXMLStageTargetAimHeight)));
    if (a.hasAttribute(KXMLStageTargetPersonHeight))
        m_personHeight = float(QLCFile::number(a.value(KXMLStageTargetPersonHeight)));
    if (a.hasAttribute(KXMLStageTargetCostume))
        m_costume = QColor(a.value(KXMLStageTargetCostume).toString());
    if (a.hasAttribute(KXMLStageTargetPeople))
        setPerformerCount(a.value(KXMLStageTargetPeople).toInt());
    if (a.hasAttribute(KXMLStageTargetSpread))
        setHeightSpread(float(QLCFile::number(a.value(KXMLStageTargetSpread))));
    if (a.hasAttribute(KXMLStageTargetSeed))
        m_seed = a.value(KXMLStageTargetSeed).toUInt();
    if (a.hasAttribute(KXMLStageTargetBoundType))
        m_boundType = a.value(KXMLStageTargetBoundType).toString();
    if (a.hasAttribute(KXMLStageTargetBoundId))
        m_boundId = a.value(KXMLStageTargetBoundId).toUInt();
    if (a.hasAttribute(KXMLStageTargetRotation))
        m_rotation = float(QLCFile::number(a.value(KXMLStageTargetRotation)));
    if (a.hasAttribute(KXMLStageTargetLitBy))
        m_litBy = a.value(KXMLStageTargetLitBy).toUInt();
    if (a.hasAttribute(KXMLStageTargetW) || a.hasAttribute(KXMLStageTargetD))
        m_footprint = QSizeF(QLCFile::number(a.value(KXMLStageTargetW)),
                             QLCFile::number(a.value(KXMLStageTargetD)));

    /* A line's points are child elements, relative to X/Y/Z. A build that
       predates lines skips them (and reads Kind="line" as a plain mark), so
       it sees a point at the line's centre. */
    QVector<QVector3D> pts;
    QStringList mics;
    m_blocked.clear();
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLStageTargetLinePoint)
        {
            const QXmlStreamAttributes pa = root.attributes();
            pts << QVector3D(float(QLCFile::number(pa.value(KXMLStageTargetX))),
                             float(QLCFile::number(pa.value(KXMLStageTargetY))),
                             float(QLCFile::number(pa.value(KXMLStageTargetZ))));
        }
        else if (root.name() == KXMLStageTargetMic)
        {
            // An older build skips it.
            if (mics.size() < mostMics())
                mics << root.attributes().value(KXMLStageTargetName).toString().left(LiveInputs::longestName());
        }
        else if (root.name() == KXMLStageTargetBlocked)
        {
            /* Where it stands in a blocking set (docs/design/BLOCKING.md):
               an older build skips it and sees Default. */
            const QXmlStreamAttributes ba = root.attributes();
            const quint32 set = ba.value(KXMLStageTargetSet).toUInt();
            Blocked b;
            /* A hand prop's hold (Set="0" is Default's). An older build reads
               a Blocked with only a Hold as empty, and Set="0" not at all:
               the prop stands at its own Default place. */
            if (ba.hasAttribute(KXMLStageTargetHold))
            {
                b.hold = stringToHold(ba.value(KXMLStageTargetHold).toString());
                if (b.hold == Hold::HeldBy)
                    b.holder = ba.value(KXMLStageTargetHeldBy).toUInt();
            }
            if (ba.hasAttribute(KXMLStageTargetDX) || ba.hasAttribute(KXMLStageTargetDY)
                || ba.hasAttribute(KXMLStageTargetDZ))
            {
                b.hasOffset = true;
                b.offset = QVector3D(float(QLCFile::number(ba.value(KXMLStageTargetDX))),
                                     float(QLCFile::number(ba.value(KXMLStageTargetDY))),
                                     float(QLCFile::number(ba.value(KXMLStageTargetDZ))));
            }
            if (ba.hasAttribute(KXMLStageTargetW) || ba.hasAttribute(KXMLStageTargetD))
            {
                b.hasFootprint = true;
                b.footprint = QSizeF(QLCFile::number(ba.value(KXMLStageTargetW)),
                                     QLCFile::number(ba.value(KXMLStageTargetD)));
            }
            while (root.readNextStartElement())
            {
                if (root.name() == KXMLStageTargetLinePoint)
                {
                    const QXmlStreamAttributes pa = root.attributes();
                    b.linePoints << QVector3D(float(QLCFile::number(pa.value(KXMLStageTargetX))),
                                              float(QLCFile::number(pa.value(KXMLStageTargetY))),
                                              float(QLCFile::number(pa.value(KXMLStageTargetZ))));
                }
                root.skipCurrentElement();
            }
            b.hasLine = b.linePoints.size() >= 2;
            if (!b.hasLine)
                b.linePoints.clear();
            if (set == 0)
            {
                Blocked hold;               // Default's place is the target's own
                hold.hold = b.hold;
                hold.holder = b.holder;
                b = hold;
            }
            if (!b.isEmpty())
                m_blocked.insert(set, b);
            continue;       // its end element is read
        }
        root.skipCurrentElement();
    }
    if (m_kind == Kind::Line)
        m_linePoints = pts.size() >= 2 ? pts : defaultLinePoints();
    setMics(mics);
    return true;
}

void StageTarget::setMics(const QStringList &names)
{
    m_mics.clear();
    for (const QString &name : names)
        if (!name.trimmed().isEmpty() && !m_mics.contains(name, Qt::CaseInsensitive)
            && m_mics.size() < mostMics())
            m_mics << name;
}

QString StageTarget::kindToString(Kind k)
{
    switch (k)
    {
    case Kind::Person:    return QStringLiteral("person");
    case Kind::DrumKit:   return QStringLiteral("drumkit");
    case Kind::Structure: return QStringLiteral("structure");
    case Kind::Area:      return QStringLiteral("area");
    case Kind::Line:      return QStringLiteral("line");
    case Kind::Keyboard:  return QStringLiteral("keyboard");
    case Kind::GrandPiano:   return QStringLiteral("grandpiano");
    case Kind::UprightPiano: return QStringLiteral("uprightpiano");
    case Kind::Rack:      return QStringLiteral("rack");
    case Kind::Speaker:   return QStringLiteral("speaker");
    case Kind::Staff:     return QStringLiteral("staff");
    case Kind::Candle:    return QStringLiteral("candle");
    case Kind::None:
    default:              return QStringLiteral("none");
    }
}

StageTarget::Kind StageTarget::stringToKind(const QString &s, Kind fallback)
{
    const QString k = s.trimmed().toLower();
    if (k == QLatin1String("person"))    return Kind::Person;
    if (k == QLatin1String("drumkit"))   return Kind::DrumKit;
    if (k == QLatin1String("structure")) return Kind::Structure;
    if (k == QLatin1String("area"))      return Kind::Area;
    if (k == QLatin1String("line"))      return Kind::Line;
    if (k == QLatin1String("keyboard"))  return Kind::Keyboard;
    if (k == QLatin1String("grandpiano")) return Kind::GrandPiano;
    if (k == QLatin1String("uprightpiano")) return Kind::UprightPiano;
    if (k == QLatin1String("rack"))      return Kind::Rack;
    if (k == QLatin1String("speaker"))   return Kind::Speaker;
    if (k == QLatin1String("staff"))     return Kind::Staff;
    if (k == QLatin1String("candle"))    return Kind::Candle;
    if (k == QLatin1String("none"))      return Kind::None;
    /* Anything else came from a newer file than this build. Degrade to the
       fallback rather than guessing -- the whole reason these are names and not
       ordinals is so an unknown one is recognisably unknown. */
    return fallback;
}

float StageTarget::defaultAimHeight(Kind k)
{
    switch (k)
    {
    case Kind::Person:  return 1.4f;    ///< chest, not feet
    case Kind::DrumKit: return 1.0f;    ///< around the rims and cymbals
    case Kind::Keyboard:     return 1.1f;   ///< the hands and face of the player
    case Kind::GrandPiano:   return 1.1f;
    case Kind::UprightPiano: return 1.2f;
    case Kind::Rack:         return 1.0f;
    case Kind::Speaker:      return 0.8f;   ///< the cone, on its casters
    case Kind::None:
    case Kind::Structure:
    case Kind::Area:
    case Kind::Line:                    ///< its points carry their own heights
    default:            return 0.0f;    ///< the surface itself
    }
}

QSizeF StageTarget::defaultFootprint(Kind k)
{
    switch (k)
    {
    case Kind::Keyboard:     return QSizeF(1.4, 0.5);
    case Kind::GrandPiano:   return QSizeF(1.5, 1.8);
    case Kind::UprightPiano: return QSizeF(1.5, 0.6);
    case Kind::Rack:         return QSizeF(0.6, 0.6);
    case Kind::Speaker:      return QSizeF(0.55, 0.5);
    default:                 return QSizeF();
    }
}

float StageTarget::defaultPropLength(Kind k)
{
    switch (k)
    {
    case Kind::Staff:  return 1.8f;
    case Kind::Candle: return 0.15f;
    default:           return 0.0f;
    }
}

QString StageTarget::holdToString(Hold h)
{
    switch (h)
    {
    case Hold::OwnPlace: return QStringLiteral("place");
    case Hold::HeldBy:   return QStringLiteral("held");
    case Hold::OffStage: return QStringLiteral("off");
    case Hold::Unset:
    default:             return QString();
    }
}

StageTarget::Hold StageTarget::stringToHold(const QString &s)
{
    const QString h = s.trimmed().toLower();
    if (h == QLatin1String("place")) return Hold::OwnPlace;
    if (h == QLatin1String("held"))  return Hold::HeldBy;
    if (h == QLatin1String("off"))   return Hold::OffStage;
    return Hold::Unset;     // from a newer file: what Default says
}

float StageTarget::bodyHeight(Kind k)
{
    switch (k)
    {
    case Kind::Keyboard:     return 0.95f;  ///< the keybed on its stand
    case Kind::GrandPiano:   return 1.0f;   ///< the case; the lid goes higher
    case Kind::UprightPiano: return 1.3f;
    case Kind::Rack:         return 1.2f;
    case Kind::Speaker:      return 1.1f;   ///< 1.0 m box on 0.1 m casters
    default:                 return 0.0f;
    }
}

bool StageTarget::saveXML(QXmlStreamWriter *doc) const
{
    doc->writeStartElement(KXMLStageTarget);
    doc->writeAttribute(KXMLStageTargetID,    QString::number(m_id));
    doc->writeAttribute(KXMLStageTargetName,  m_name);
    // A venue's position is the venue's (Q128): the show keeps its own.
    const QVector3D saved = m_hasBase ? m_base : position();
    doc->writeAttribute(KXMLStageTargetX,     QString::number(double(saved.x()), 'f', 3));
    doc->writeAttribute(KXMLStageTargetY,     QString::number(double(saved.y()), 'f', 3));
    doc->writeAttribute(KXMLStageTargetZ,     QString::number(double(saved.z()), 'f', 3));
    if (m_color.isValid())
        doc->writeAttribute(KXMLStageTargetColor, m_color.name());
    if (m_locked)
        doc->writeAttribute(KXMLStageTargetLocked, "true");
    if (m_layerId != 0)
        doc->writeAttribute(KXMLStageTargetLayerId, QString::number(m_layerId));
    if (m_groupId != 0)
        doc->writeAttribute(KXMLStageTargetGroupId, QString::number(m_groupId));
    /* Only written when they say something. A file full of Kind="none" and
       zero footprints is noise, and an older build reading this one should see
       exactly the target it used to. */
    if (m_kind != Kind::None)
        doc->writeAttribute(KXMLStageTargetKind, kindToString(m_kind));
    if (hasAimHeightOverride())
        doc->writeAttribute(KXMLStageTargetAimHeight,
                            QString::number(double(m_aimHeightOverride), 'f', 3));
    if (hasPersonHeight())
        doc->writeAttribute(KXMLStageTargetPersonHeight,
                            QString::number(double(m_personHeight), 'f', 3));
    if (m_costume.isValid())
        doc->writeAttribute(KXMLStageTargetCostume, m_costume.name());
    /* People on a line: an older build reads it as the plain line it is. */
    if (m_performerCount > 0)
    {
        doc->writeAttribute(KXMLStageTargetPeople, QString::number(m_performerCount));
        if (m_heightSpread > 0.0f)
            doc->writeAttribute(KXMLStageTargetSpread, QString::number(double(m_heightSpread), 'f', 3));
        doc->writeAttribute(KXMLStageTargetSeed, QString::number(m_seed));
    }
    if (isBound())
    {
        doc->writeAttribute(KXMLStageTargetBoundType, m_boundType);
        doc->writeAttribute(KXMLStageTargetBoundId, QString::number(m_boundId));
    }
    if (!qFuzzyIsNull(m_rotation))
        doc->writeAttribute(KXMLStageTargetRotation, QString::number(double(m_rotation), 'f', 2));
    if (m_litBy != UINT_MAX)
        doc->writeAttribute(KXMLStageTargetLitBy, QString::number(m_litBy));
    if (m_footprint.isEmpty() == false)
    {
        doc->writeAttribute(KXMLStageTargetW,
                            QString::number(m_footprint.width(), 'f', 3));
        doc->writeAttribute(KXMLStageTargetD,
                            QString::number(m_footprint.height(), 'f', 3));
    }
    if (m_kind == Kind::Line)
    {
        foreach (const QVector3D &p, linePoints())
        {
            doc->writeStartElement(KXMLStageTargetLinePoint);
            doc->writeAttribute(KXMLStageTargetX, QString::number(double(p.x()), 'f', 3));
            doc->writeAttribute(KXMLStageTargetY, QString::number(double(p.y()), 'f', 3));
            doc->writeAttribute(KXMLStageTargetZ, QString::number(double(p.z()), 'f', 3));
            doc->writeEndElement();
        }
    }
    for (const QString &mic : m_mics)
    {
        doc->writeStartElement(KXMLStageTargetMic);
        doc->writeAttribute(KXMLStageTargetName, mic);
        doc->writeEndElement();
    }
    /* Blocking overrides, by set id: in id order, so a save is stable. */
    QList<quint32> sets = blockedSets();
    std::sort(sets.begin(), sets.end());
    for (quint32 set : sets)
    {
        const Blocked b = blocked(set);
        doc->writeStartElement(KXMLStageTargetBlocked);
        doc->writeAttribute(KXMLStageTargetSet, QString::number(set));
        if (b.hold != Hold::Unset)
        {
            doc->writeAttribute(KXMLStageTargetHold, holdToString(b.hold));
            if (b.hold == Hold::HeldBy)
                doc->writeAttribute(KXMLStageTargetHeldBy, QString::number(b.holder));
        }
        if (b.hasOffset)
        {
            doc->writeAttribute(KXMLStageTargetDX, QString::number(double(b.offset.x()), 'f', 3));
            doc->writeAttribute(KXMLStageTargetDY, QString::number(double(b.offset.y()), 'f', 3));
            doc->writeAttribute(KXMLStageTargetDZ, QString::number(double(b.offset.z()), 'f', 3));
        }
        if (b.hasFootprint)
        {
            doc->writeAttribute(KXMLStageTargetW, QString::number(b.footprint.width(), 'f', 3));
            doc->writeAttribute(KXMLStageTargetD, QString::number(b.footprint.height(), 'f', 3));
        }
        if (b.hasLine)
            for (const QVector3D &p : b.linePoints)
            {
                doc->writeStartElement(KXMLStageTargetLinePoint);
                doc->writeAttribute(KXMLStageTargetX, QString::number(double(p.x()), 'f', 3));
                doc->writeAttribute(KXMLStageTargetY, QString::number(double(p.y()), 'f', 3));
                doc->writeAttribute(KXMLStageTargetZ, QString::number(double(p.z()), 'f', 3));
                doc->writeEndElement();
            }
        doc->writeEndElement();
    }
    doc->writeEndElement();
    return true;
}

/****************************************************************************
 * Blocking
 ****************************************************************************/

StageTarget::Blocked StageTarget::blocked(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    return m_blocked.value(set);
}

void StageTarget::setBlocked(quint32 set, const Blocked &b)
{
    Blocked kept = b;
    if (set == 0)
    {
        // Default's place is the target itself: only a hold is kept here.
        kept = Blocked();
        kept.hold = b.hold;
        kept.holder = b.holder;
    }
    QMutexLocker l(&m_positionMutex);
    if (kept.isEmpty())
        m_blocked.remove(set);
    else
        m_blocked.insert(set, kept);
}

StageTarget::Hold StageTarget::holdIn(quint32 set, quint32 *holder) const
{
    QMutexLocker l(&m_positionMutex);
    Hold h = Hold::Unset;
    quint32 who = UINT_MAX;
    const bool trying = m_previewing && m_previewSet == set && !BlockingScope::scoped();
    if (trying && m_preview.hold != Hold::Unset)
    {
        h = m_preview.hold;
        who = m_preview.holder;
    }
    else if (!m_blocked.isEmpty())
    {
        auto it = trying ? m_blocked.constEnd() : m_blocked.constFind(set);
        if (it != m_blocked.constEnd() && it->hold != Hold::Unset)
        {
            h = it->hold;
            who = it->holder;
        }
        else if (set != 0 || trying)
        {
            // A set that says nothing: Default's.
            auto def = m_blocked.constFind(0);
            if (def != m_blocked.constEnd())
            {
                h = def->hold;
                who = def->holder;
            }
        }
    }
    if (h == Hold::Unset)
        h = Hold::OwnPlace;
    if (holder != nullptr)
        *holder = h == Hold::HeldBy ? who : UINT_MAX;
    return h;
}

bool StageTarget::isBlockedIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    return m_blocked.contains(set);
}

QList<quint32> StageTarget::blockedSets() const
{
    QMutexLocker l(&m_positionMutex);
    return m_blocked.keys();
}

bool StageTarget::isMovedIn(quint32 set) const
{
    if (set == 0)
        return false;
    const Blocked b = blocked(set);
    if (isHandPropKind(kind()))
    {
        quint32 who = UINT_MAX, home = UINT_MAX;
        const Hold here = holdIn(set, &who);
        return here != holdIn(0, &home) || who != home
               || (here == Hold::OwnPlace && b.hasOffset && b.offset.length() >= 0.005f);
    }
    return (b.hasOffset && b.offset.length() >= 0.005f) || b.hold == Hold::HeldBy
           || (b.hasLine && b.linePoints != linePoints());
}

void StageTarget::moveHome(const QVector3D &pos)
{
    const QVector3D was = position();
    setPosition(pos);
    keepMovesFrom(was);
}

void StageTarget::keepMovesFrom(const QVector3D &was)
{
    if (m_hasBase)
        return;
    QMutexLocker l(&m_positionMutex);
    const QVector3D by = m_position - was;
    for (Blocked &b : m_blocked)
        if (b.hasOffset && b.offset.length() >= 0.005f)     // shorter: it isn't moved there
            b.offset -= by;
}

void StageTarget::setPreview(quint32 set, const Blocked &b)
{
    QMutexLocker l(&m_positionMutex);
    m_previewing = true;
    m_previewSet = set;
    m_preview = b;
}

const StageTarget::Blocked *StageTarget::overrideIn(quint32 set) const
{
    if (m_previewing && m_previewSet == set && !BlockingScope::scoped())
        return &m_preview;
    if (set == 0 || m_blocked.isEmpty())
        return nullptr;                 // Default's place is the target itself
    auto it = m_blocked.constFind(set);
    return it == m_blocked.constEnd() ? nullptr : &it.value();
}

QVector3D StageTarget::positionIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    const Blocked *b = overrideIn(set);
    const QVector3D at = b != nullptr && b->hasOffset ? m_position + b->offset : m_position;
    // A cue asked for as its GO will start it: where that puts it.
    QVector3D start;
    if (BlockingScope::startsAt(id(), start))
        return start;
    // A move being tried goes before a flight: it is the later hand on it.
    if (m_flown && !BlockingScope::scoped() && b != &m_preview && flownAt(at))
        return m_flownTo;
    return at;
}

QVector3D StageTarget::recordedAt(quint32 set) const
{
    if (set != 0 && !m_blocked.isEmpty())
    {
        auto it = m_blocked.constFind(set);
        if (it != m_blocked.constEnd() && it->hasOffset)
            return m_position + it->offset;
    }
    return m_position;
}

QVector3D StageTarget::recordedIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    return recordedAt(set);
}

void StageTarget::fly(quint32 set, const QVector3D &at)
{
    QMutexLocker l(&m_positionMutex);
    m_previewing = false;           // it goes on from where that showed it
    m_flown = m_held = true;
    m_flownTo = m_heldTo = at;
    m_flownFrom = m_heldFrom = recordedAt(set);
}

bool StageTarget::glide(quint32 set, const QVector3D &at, int flight)
{
    QMutexLocker l(&m_positionMutex);
    if (flight != m_flight || !flownAt(recordedAt(set)))
        return false;
    m_flownTo = at;
    return true;
}

bool StageTarget::forget()
{
    QMutexLocker l(&m_positionMutex);
    const bool was = m_flown;
    m_flown = m_held = false;
    ++m_flight;
    return was;
}

void StageTarget::takeFlightOf(const StageTarget *was, quint32 set)
{
    // Read first: never both locks at once.
    bool flown, held;
    QVector3D to, from, heldTo, heldFrom;
    int flight;
    {
        QMutexLocker l(&was->m_positionMutex);
        flown = was->m_flown;
        to = was->m_flownTo;
        from = was->m_flownFrom;
        held = was->m_held;
        heldTo = was->m_heldTo;
        heldFrom = was->m_heldFrom;
        flight = was->m_flight;
    }
    setFollowed(was->isFollowed());
    QMutexLocker l(&m_positionMutex);
    const QVector3D here = recordedAt(set);
    m_flownTo = to;
    m_flownFrom = from;
    m_flown = flown && samePlace(here, from);
    m_heldTo = heldTo;
    m_heldFrom = heldFrom;
    m_held = held && samePlace(here, heldFrom);
    m_flight = flight;
}

bool StageTarget::isFlownIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    return flownAt(recordedAt(set));
}

bool StageTarget::heldIn(quint32 set, QVector3D *at) const
{
    QMutexLocker l(&m_positionMutex);
    if (!m_held || !samePlace(recordedAt(set), m_heldFrom))
        return false;
    if (at != nullptr)
        *at = m_heldTo;
    return true;
}

bool StageTarget::takeBack(quint32 set)
{
    QMutexLocker l(&m_positionMutex);
    const QVector3D here = recordedAt(set);
    if (!m_held || !samePlace(here, m_heldFrom))
        return false;
    const QVector3D was = flownAt(here) ? m_flownTo : here;
    m_flown = true;
    m_flownTo = m_heldTo;
    m_flownFrom = m_heldFrom;
    ++m_flight;                     // a glide back is over
    return !samePlace(was, m_flownTo);
}

bool StageTarget::landIfMovedIn(quint32 set)
{
    QMutexLocker l(&m_positionMutex);
    const QVector3D here = recordedAt(set);
    if (m_held && !samePlace(here, m_heldFrom))
        m_held = false;
    if (!m_flown || flownAt(here))
        return false;
    m_flown = false;
    ++m_flight;
    return true;
}

QVector<QVector3D> StageTarget::linePointsIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    const Blocked *b = overrideIn(set);
    if (b != nullptr && b->hasLine)
        return b->linePoints;
    return m_linePoints;
}

QSizeF StageTarget::footprintIn(quint32 set) const
{
    QMutexLocker l(&m_positionMutex);
    const Blocked *b = overrideIn(set);
    if (b != nullptr && b->hasFootprint)
        return b->footprint;
    return m_footprint;
}

QVector<QVector3D> StageTarget::linePointsAround(const QVector3D &origin) const
{
    QVector<QVector3D> pts = linePoints();
    for (QVector3D &p : pts)
        p += origin;
    return pts;
}

void StageTarget::recentreLine()
{
    QMutexLocker l(&m_positionMutex);
    if (m_linePoints.size() < 2)
        return;
    QVector3D shift;
    m_linePoints = LineCurve::recentred(m_linePoints, &shift);
    m_position += shift;
}

QVector<QVector3D> StageTarget::defaultLinePoints()
{
    return { QVector3D(-2.0f, 0.0f, 0.0f), QVector3D(2.0f, 0.0f, 0.0f) };
}

void StageTarget::makeLine()
{
    m_kind = Kind::Line;
    QMutexLocker l(&m_positionMutex);
    if (m_linePoints.size() < 2)
        m_linePoints = defaultLinePoints();
}
