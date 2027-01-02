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
#include <QCoreApplication>
#include <QtMath>
#include <cmath>

#include "monitorproperties.h"
#include "focusobservation.h"
#include "programmercontroller.h"
#include "qlcfile.h"
#include "venuecorrections.h"
#include "aimsolver.h"
#include "doc.h"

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
    point = QVector3D(float(QLCFile::number(a.value(QStringLiteral("X")))) / 1000.0f,
                      float(QLCFile::number(a.value(QStringLiteral("Y")))) / 1000.0f,
                      float(QLCFile::number(a.value(QStringLiteral("Z")))) / 1000.0f);
    panDeg = float(QLCFile::number(a.value(QStringLiteral("Pan"))));
    tiltDeg = float(QLCFile::number(a.value(QStringLiteral("Tilt"))));
    panOffsetDeg = float(QLCFile::number(a.value(QStringLiteral("PanOffset"))));
    tiltOffsetDeg = float(QLCFile::number(a.value(QStringLiteral("TiltOffset"))));
    source = stringToSource(a.value(QStringLiteral("Source")).toString());
    if (a.hasAttribute(QStringLiteral("When")))
        when = QDateTime::fromString(a.value(QStringLiteral("When")).toString(), Qt::ISODate);
    return true;
}

/*****************************************************************************
 * FocusFit
 *****************************************************************************/

namespace
{

double wrap180(double d)
{
    d = std::fmod(d + 180.0, 360.0);
    if (d < 0.0)
        d += 360.0;
    return d - 180.0;
}

/* The bearing and tilt (AimSolver::intendedAngles()'s terms: from the head's
   facing, from its home) that point a head at @p frame.position along @p dir,
   the inverse of AimSolver::beamDirection() with no offsets. */
void anglesFor(const AimSolver::Frame &frame, const QVector3D &dir,
               double &panRel, double &tiltRel)
{
    const double elevDeg = qRadiansToDegrees(std::asin(qBound(-1.0, double(dir.z()), 1.0)));
    const double yawDeg = qRadiansToDegrees(std::atan2(-double(dir.x()), double(dir.y())));
    panRel = wrap180(yawDeg - double(frame.panZeroDir));
    tiltRel = frame.floorMounted ? elevDeg - 90.0 : elevDeg + 90.0;
}

}

float FocusFit::changeDeg() const
{
    return float(qMax(qAbs(wrap180(double(panOffsetDeg - nowPanOffsetDeg))),
                      qAbs(double(tiltOffsetDeg - nowTiltOffsetDeg))));
}

FocusFit FocusFit::fit(Doc *doc, quint32 fid)
{
    FocusFit f;
    f.fixtureId = fid;
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    AimSolver::Frame frame;
    if (mp == nullptr || !AimSolver::frameFor(doc, fid, frame))
        return f;
    FixtureRigProps rp = mp->fixtureRigProps(fid);
    f.nowPanOffsetDeg = rp.panOffsetDeg;
    f.nowTiltOffsetDeg = rp.tiltOffsetDeg;
    FixtureRigProps bare = rp;
    bare.panOffsetDeg = 0.0f;
    bare.tiltOffsetDeg = 0.0f;

    /* Each observation's offsets: what it was sent (mirrors undone, no
       offsets taken out) less what the plot says points there. A head
       reaches a direction two ways -- the pan half a turn round and the tilt
       the other side of home -- so of the two, the one closer to no offset
       at all (offsets are a few degrees, never half a turn). */
    const QList<FocusObservation> obs = mp->focusObservationsFor(fid);
    QList<int> used;
    QList<double> pans, tilts;
    for (int i = 0; i < obs.size(); ++i)
    {
        const FocusObservation &o = obs.at(i);
        const QVector3D to = o.point - frame.position;
        if (to.length() < 1e-3f)
            continue;
        double sentPan = 0.0, sentTilt = 0.0;
        AimSolver::intendedAngles(bare, double(o.panDeg) - double(frame.panMax) / 2.0,
                                  double(o.tiltDeg) - double(frame.tiltMax) / 2.0, sentPan, sentTilt);
        double gPan = 0.0, gTilt = 0.0;
        anglesFor(frame, to.normalized(), gPan, gTilt);
        const double dPanA = wrap180(sentPan - gPan), dTiltA = sentTilt - gTilt;
        const double dPanB = wrap180(sentPan - (gPan + 180.0)), dTiltB = sentTilt + gTilt;
        const bool a = dPanA * dPanA + dTiltA * dTiltA <= dPanB * dPanB + dTiltB * dTiltB;
        used << i;
        pans << (a ? dPanA : dPanB);
        tilts << (a ? dTiltA : dTiltB);
    }
    f.points = used.size();
    if (used.isEmpty())
        return f;

    // The mean, pans unwrapped round the first so +179 and -179 average to 180.
    double sumPan = 0.0, sumTilt = 0.0;
    for (int k = 0; k < used.size(); ++k)
    {
        sumPan += pans.first() + wrap180(pans.at(k) - pans.first());
        sumTilt += tilts.at(k);
    }
    f.panOffsetDeg = float(wrap180(sumPan / used.size()));
    f.tiltOffsetDeg = float(sumTilt / used.size());

    /* How far each point is then missed: the beam the fitted offsets say
       its sent pan and tilt make, against the line to the point, as the
       distance across at the point. */
    FixtureRigProps fitted = rp;
    fitted.panOffsetDeg = f.panOffsetDeg;
    fitted.tiltOffsetDeg = f.tiltOffsetDeg;
    f.missM = QList<float>(obs.size(), -1.0f);
    double sumMiss = 0.0;
    for (int i : std::as_const(used))
    {
        const FocusObservation &o = obs.at(i);
        const QVector3D to = o.point - frame.position;
        QVector3D beam;
        float miss = 0.0f;
        if (AimSolver::beamDirection(fitted, double(o.panDeg) - double(frame.panMax) / 2.0,
                                     double(o.tiltDeg) - double(frame.tiltMax) / 2.0, beam))
        {
            const double cosA = qBound(-1.0, double(QVector3D::dotProduct(beam, to.normalized())), 1.0);
            miss = float(std::sin(std::acos(cosA)) * double(to.length()));
            if (cosA < 0.0)
                miss = to.length();     // pointing away: missed by all of it
        }
        f.missM[i] = miss;
        sumMiss += miss;
        f.worstMissM = qMax(f.worstMissM, miss);
    }
    f.meanMissM = float(sumMiss / used.size());
    return f;
}

bool FocusFit::apply(Doc *doc, QString *why) const
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (mp == nullptr || doc->fixture(fixtureId) == nullptr)
        return refuse(QCoreApplication::translate("FocusFit", "The light is gone."));
    if (!isFit())
        return refuse(QCoreApplication::translate("FocusFit", "Focus it to two or more points first."));
    if (!changesOffsets())
        return refuse(QCoreApplication::translate("FocusFit", "Its offsets already fit its points."));
    if (doc->mode() == Doc::Operate)
        return refuse(QCoreApplication::translate("FocusFit", "Not while the show runs: the lights are live."));
    const VenueCorrections *venues = doc->programmer() != nullptr ? doc->programmer()->venueCorrections() : nullptr;
    if (venues != nullptr && venues->isPracticeActive())
        return refuse(QCoreApplication::translate("FocusFit", "Not during a practice: its offsets are scrambled."));
    FixtureRigProps rp = mp->fixtureRigProps(fixtureId);
    if (rp.panOffsetDeg != nowPanOffsetDeg || rp.tiltOffsetDeg != nowTiltOffsetDeg)
        return refuse(QCoreApplication::translate("FocusFit", "Its offsets changed since the fit: fit it again."));
    setHeadOffsets(doc, fixtureId, panOffsetDeg, tiltOffsetDeg);
    return true;
}

void FocusFit::setHeadOffsets(Doc *doc, quint32 fid, float panDeg, float tiltDeg)
{
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (mp == nullptr || doc->fixture(fid) == nullptr)
        return;
    VenueCorrections *venues = doc->programmer() != nullptr ? doc->programmer()->venueCorrections() : nullptr;
    const bool inVenue = venues != nullptr && venues->isActive();
    // A venue keeps the show's own calibration out of its correction.
    if (inVenue)
        venues->ensureBase(fid);
    FixtureRigProps rp = mp->fixtureRigProps(fid);
    rp.panOffsetDeg = panDeg;
    rp.tiltOffsetDeg = tiltDeg;
    mp->setFixtureRigProps(fid, rp);
    if (inVenue)
        venues->record(fid);
    doc->setModified();
}
