/*
  Q Light Controller Plus
  show.cpp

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
#include <QString>
#include <QDebug>
#include <QFile>
#include <QList>

#include <algorithm>

#include "showrunner.h"
#include "lastlookeffect.h"
#include "outputrulekeeper.h"
#include "function.h"
#include "fixture.h"
#include "universe.h"
#include "qlcfile.h"
#include "show.h"
#include "betweenframes.h"
#include "doc.h"
#include "speedmasters.h"
#include "genericfader.h"
#include "showcontrol.h"

#define KXMLQLCShowTimeDivision QStringLiteral("TimeDivision")
#define KXMLQLCShowTimeType     QStringLiteral("Type")
#define KXMLQLCShowTimeBPM      QStringLiteral("BPM")
#define KXMLQLCShowFollowTC     QStringLiteral("FollowTimecode")
#define KXMLQLCShowTCOffset     QStringLiteral("TimecodeOffset")
#define KXMLQLCShowDuration     QStringLiteral("Duration")
#define KXMLQLCShowMarker       QStringLiteral("Marker")
#define KXMLQLCShowMarkerTime   QStringLiteral("Time")
#define KXMLQLCShowMarkerStart  QStringLiteral("Start")
#define KXMLQLCShowMarkerEnd    QStringLiteral("End")
#define KXMLQLCShowMarkerColor  QStringLiteral("Color")
#define KXMLQLCShowMarkerCueList QStringLiteral("CueList")
#define KXMLQLCShowMarkerStopHere QStringLiteral("StopHere")
#define KXMLQLCShowMarkerFollow QStringLiteral("FollowCue")
#define KXMLQLCShowMarkerFollowOffset QStringLiteral("FollowOffset")

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Show::Show(Doc* doc) : Function(doc, Function::ShowType)
    , m_timeDivisionType(Time)
    , m_timeDivisionBPM(120)
    , m_latestTrackId(0)
    , m_latestShowFunctionID(0)
    , m_runner(NULL)
    , m_timecodeFollow(false)
    , m_timecodeOffset(0)
    , m_configuredDuration(0)
{
    setName(tr("New Show"));

    // Clear attributes here. I want attributes to be mapped
    // exactly like the Show tracks
    unregisterAttribute(tr("Intensity"));

    if (doc != NULL)
        connect(doc, &Doc::functionRemoved, this, &Show::slotFunctionRemoved);
}

Show::~Show()
{
    m_tracks.clear();
}

QIcon Show::getIcon() const
{
    return QIcon(":/show.png");
}

quint32 Show::contentDuration()
{
    quint32 totalDuration = 0;

    QMutexLocker locker(&m_tracksMutex);
    foreach (Track *track, m_tracks)
    {
        foreach (ShowFunction *sf, track->showFunctions())
        {
            if (sf->startTime() + sf->duration(doc()) > totalDuration)
                totalDuration = sf->startTime() + sf->duration(doc());
        }
    }

    return totalDuration;
}

quint32 Show::totalDuration()
{
    // The show's official length: an explicit configured duration overrides the
    // content end (Logic-style end marker); 0 = auto-fit the content.
    if (m_configuredDuration > 0)
        return m_configuredDuration;
    return contentDuration();
}

void Show::setConfiguredDuration(quint32 ms)
{
    m_configuredDuration = ms;
}

quint32 Show::configuredDuration() const
{
    return m_configuredDuration;
}

/*****************************************************************************
 * Copying
 *****************************************************************************/

Function* Show::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function* copy = new Show(doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    if (addToDoc == true && doc->addFunction(copy) == false)
    {
        delete copy;
        copy = NULL;
    }

    return copy;
}

bool Show::copyFrom(const Function* function)
{
    const Show* show = qobject_cast<const Show*> (function);
    if (show == NULL)
        return false;

    m_timeDivisionType = show->m_timeDivisionType;
    m_timeDivisionBPM = show->m_timeDivisionBPM;
    m_latestTrackId = show->m_latestTrackId;
    m_latestShowFunctionID = show->m_latestShowFunctionID;

    // create a copy of each track
    foreach (Track *track, show->tracks())
    {
        quint32 sceneID = track->getSceneID();
        Track* newTrack = new Track(sceneID, this);
        newTrack->setName(track->name());
        addTrack(newTrack);

        // create a copy of each sequence/audio in a track
        foreach (ShowFunction *sfunc, track->showFunctions())
        {
            Function* function = doc()->function(sfunc->functionID());
            if (function == NULL)
                continue;

            /* Attempt to create a copy of the function to Doc */
            Function* copy = function->createCopy(doc());
            if (copy != NULL)
            {
                copy->setName(tr("Copy of %1").arg(function->name()));
                ShowFunction *showFunc = newTrack->createShowFunction(copy->id());
                showFunc->setStartTime(sfunc->startTime());
                showFunc->setDuration(sfunc->duration());
                showFunc->setColor(sfunc->color());
                showFunc->setLocked(sfunc->isLocked());
                showFunc->copyTempoFrom(sfunc);
            }
        }
    }

    return Function::copyFrom(function);
}

bool Show::copyExactlyFrom(const Show *show)
{
    if (show == NULL || show == this)
        return show != NULL;

    /* Through the show's own XML: everything a track and an item hold,
       ids included, the way it is saved and loaded. */
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        show->saveXML(&w);
    }

    {
        BetweenFrames hold(doc());
        QList<quint32> ids;
        {
            QMutexLocker locker(&m_tracksMutex);
            ids = m_tracks.keys();
        }
        // Not under m_tracksMutex: removeTrack() takes a run's lock first
        for (quint32 id : std::as_const(ids))
            removeTrack(id);
    }
    m_markers.clear();
    refreshStopHere();
    m_timecodeFollow = false;
    m_timecodeOffset = 0;
    m_configuredDuration = 0;

    QXmlStreamReader r(xml);
    if (!r.readNextStartElement() || !loadXML(r))
        return false;
    // Item ids are made as they load (they aren't saved): never reuse one.
    m_latestTrackId = qMax(m_latestTrackId, show->m_latestTrackId);

    return Function::copyFrom(show);
}

/*********************************************************************
 * Time division
 *********************************************************************/

void Show::setTimeDivision(Show::TimeDivision type, int BPM)
{
    qDebug() << "[setTimeDivision] type:" << type << ", BPM:" << BPM;
    m_timeDivisionType = type;
    m_timeDivisionBPM = BPM;
}

Show::TimeDivision Show::timeDivisionType()
{
    return m_timeDivisionType;
}

int Show::beatsDivision()
{
    switch(m_timeDivisionType)
    {
        case BPM_2_4: return 2;
        case BPM_3_4: return 3;
        case BPM_4_4: return 4;
        default: return 0;
    }
}

void Show::setTimeDivisionType(TimeDivision type)
{
    m_timeDivisionType = type;
}

int Show::timeDivisionBPM()
{
    return m_timeDivisionBPM;
}

void Show::setTimeDivisionBPM(int BPM)
{
    m_timeDivisionBPM = BPM;
}

QString Show::tempoToString(Show::TimeDivision type)
{
    switch(type)
    {
        case Time: return QString("Time"); break;
        case BPM_4_4: return QString("BPM_4_4"); break;
        case BPM_3_4: return QString("BPM_3_4"); break;
        case BPM_2_4: return QString("BPM_2_4"); break;
        case Invalid:
        default:
            return QString("Invalid"); break;
    }
    return QString();
}

Show::TimeDivision Show::stringToTempo(QString tempo)
{
    if (tempo == "Time")
        return Time;
    else if (tempo == "BPM_4_4")
        return BPM_4_4;
    else if (tempo == "BPM_3_4")
        return BPM_3_4;
    else if (tempo == "BPM_2_4")
        return BPM_2_4;
    else
        return Invalid;
}

/*****************************************************************************
 * Tracks
 *****************************************************************************/

bool Show::addTrack(Track *track, quint32 id)
{
    Q_ASSERT(track != NULL);

    BetweenFrames hold(doc());      // before the lock: a frame takes them in that order
    QMutexLocker locker(&m_tracksMutex);

    // No ID given, this method can assign one
    if (id == Track::invalidId())
        id = createTrackId();

     track->setId(id);
     track->setShowId(this->id());
     track->setShow(this);
     m_tracks[id] = track;

     // The track's intensity attribute starts at its submaster (a loaded or
     // copied track keeps its level): one value, see setTrackIntensity().
     registerAttribute(QString("%1-%2").arg(track->name()).arg(track->id()),
                       Multiply, 0.0, 1.0, track->intensity());

     return true;
}

bool Show::removeTrack(quint32 id)
{
    BetweenFrames hold(doc());
    // A run of this show holds the track's clips. Before m_tracksMutex: a
    // run takes the two in that order.
    if (const Track *going = track(id))
        letGoOfClips(going->showFunctions());
    QMutexLocker locker(&m_tracksMutex);
    if (m_tracks.contains(id) == true)
    {
        Track* track = m_tracks.take(id);
        Q_ASSERT(track != NULL);

        unregisterAttribute(QString("%1-%2").arg(track->name()).arg(track->id()));

        //emit trackRemoved(id);
        delete track;

        return true;
    }
    else
    {
        qWarning() << Q_FUNC_INFO << "No track found with id" << id;
        return false;
    }
}

Track* Show::track(quint32 id) const
{
    QMutexLocker locker(&m_tracksMutex);
    return m_tracks.value(id, NULL);
}

Track* Show::getTrackFromSceneID(quint32 id)
{
    QMutexLocker locker(&m_tracksMutex);
    foreach (Track *track, m_tracks)
    {
        if (track->getSceneID() == id)
            return track;
    }
    return NULL;
}

Track *Show::getTrackFromShowFunctionID(quint32 id)
{
    QMutexLocker locker(&m_tracksMutex);
    foreach (Track *track, m_tracks)
        if (track->showFunction(id) != NULL)
            return track;

    return NULL;
}

int Show::getTracksCount()
{
    QMutexLocker locker(&m_tracksMutex);
    return m_tracks.size();
}

void Show::moveTrack(Track *track, int direction)
{
    if (track == NULL)
        return;

    QMutexLocker locker(&m_tracksMutex);

    qint32 trkID = track->id();
    if (trkID == 0 && direction == -1)
        return;
    qint32 maxID = -1;
    Track *swapTrack = NULL;
    qint32 swapID = -1;
    if (direction > 0) swapID = INT_MAX;

    foreach (quint32 id, m_tracks.keys())
    {
        qint32 signedID = (qint32)id;
        if (signedID > maxID) maxID = signedID;
        if (direction == -1 && signedID > swapID && signedID < trkID)
            swapID = signedID;
        else if (direction == 1 && signedID < swapID && signedID > trkID)
            swapID = signedID;
    }

    qDebug() << Q_FUNC_INFO << "Direction:" << direction << ", trackID:" << trkID << ", swapID:" << swapID;
    if (swapID == trkID || (direction > 0 && trkID == maxID))
        return;

    swapTrack = m_tracks[swapID];
    m_tracks[swapID] = track;
    m_tracks[trkID] = swapTrack;
    track->setId(swapID);
    swapTrack->setId(trkID);

    // A track's attribute goes by its place: keep each one on its track's level.
    int i = 0;
    const int attrCount = attributes().count();
    foreach (Track *t, m_tracks)
    {
        if (i >= attrCount)
            break;
        Function::adjustAttribute(t->intensity(), i++);
    }
}

QList <Track*> Show::tracks() const
{
    QMutexLocker locker(&m_tracksMutex);
    return m_tracks.values();
}

QList<Track *> Show::videoTracksOffScreen() const
{
    QList<Track *> out;
    if (doc() == NULL)
        return out;
    for (Track *t : tracks())
    {
        if (t->playsToScreen())
            continue;
        for (ShowFunction *sf : t->showFunctions())
        {
            Function *f = doc()->function(sf->functionID());
            if (f != NULL && f->type() == Function::VideoType)
            {
                out << t;
                break;
            }
        }
    }
    return out;
}

void Show::setTrackIntensity(quint32 trackId, qreal fraction)
{
    Track *track = this->track(trackId);   // locked lookup
    if (track == NULL)
        return;
    track->setIntensity(fraction);

    /* One source of truth: the track's attribute follows its fader (and
       adjustAttribute() on the attribute moves the fader), so whichever was
       set last is what preRun() starts the track at. A Virtual Console
       override on the attribute still multiplies on top. */
    const int idx = trackAttributeIndex(track);
    qreal level = track->intensity();
    if (idx >= 0)
    {
        Function::adjustAttribute(track->intensity(), idx);
        level = getAttributeValue(idx);
    }

    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->adjustIntensity(level, track); // live scale while running
}

void Show::trackRenamed(Track *track)
{
    if (track == NULL)
        return;
    const QString suffix = QString("-%1").arg(track->id());
    const QList<Attribute> attrs = attributes();
    for (int i = 0; i < attrs.count(); i++)
    {
        if (attrs.at(i).m_name.endsWith(suffix))
        {
            renameAttribute(i, QString("%1%2").arg(track->name(), suffix));
            return;
        }
    }
}

int Show::trackAttributeIndex(Track *track) const
{
    // The index preRun() and adjustAttribute() use: the track's place in
    // m_tracks, if there is an attribute for it.
    QMutexLocker locker(&m_tracksMutex);
    const int idx = m_tracks.values().indexOf(track);
    if (idx < 0 || idx >= attributes().count())
        return -1;
    return idx;
}

quint32 Show::createTrackId()
{
    QMutexLocker locker(&m_tracksMutex);
    while (m_tracks.contains(m_latestTrackId) == true ||
           m_latestTrackId == Track::invalidId())
    {
        m_latestTrackId++;
    }

    return m_latestTrackId;
}

/*********************************************************************
 * Show Functions
 *********************************************************************/

quint32 Show::getLatestShowFunctionId()
{
    return m_latestShowFunctionID++;
}

ShowFunction *Show::showFunction(quint32 id)
{
    QMutexLocker locker(&m_tracksMutex);
    foreach (Track *track, m_tracks)
    {
        ShowFunction *sf = track->showFunction(id);
        if (sf != NULL)
            return sf;
    }

    return NULL;
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool Show::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);

    doc->writeStartElement(KXMLQLCShowTimeDivision);
    doc->writeAttribute(KXMLQLCShowTimeType, tempoToString(m_timeDivisionType));
    doc->writeAttribute(KXMLQLCShowTimeBPM, QString::number(m_timeDivisionBPM));
    if (m_timecodeFollow)
        doc->writeAttribute(KXMLQLCShowFollowTC, KXMLQLCTrue);
    if (m_timecodeOffset != 0)
        doc->writeAttribute(KXMLQLCShowTCOffset, QString::number(m_timecodeOffset));
    if (m_configuredDuration != 0)
        doc->writeAttribute(KXMLQLCShowDuration, QString::number(m_configuredDuration));
    doc->writeEndElement();

    // Timeline markers (section regions)
    QMapIterator<quint32, ShowMarker> mit(m_markers);
    while (mit.hasNext())
    {
        mit.next();
        doc->writeStartElement(KXMLQLCShowMarker);
        doc->writeAttribute(KXMLQLCShowMarkerStart, QString::number(mit.key()));
        doc->writeAttribute(KXMLQLCShowMarkerEnd, QString::number(mit.value().end));
        if (mit.value().color.isValid())
            doc->writeAttribute(KXMLQLCShowMarkerColor, mit.value().color.name());
        if (mit.value().cueListId != Function::invalidId())
            doc->writeAttribute(KXMLQLCShowMarkerCueList,
                                QString::number(mit.value().cueListId));
        if (mit.value().stopHere)
            doc->writeAttribute(KXMLQLCShowMarkerStopHere, KXMLQLCTrue);
        if (mit.value().followFunction != Function::invalidId())
        {
            doc->writeAttribute(KXMLQLCShowMarkerFollow,
                                QString::number(mit.value().followFunction));
            doc->writeAttribute(KXMLQLCShowMarkerFollowOffset,
                                QString::number(mit.value().followOffset));
        }
        doc->writeCharacters(mit.value().label);
        doc->writeEndElement();
    }

    {
        QMutexLocker locker(&m_tracksMutex);
        foreach (Track *track, m_tracks)
            track->saveXML(doc);
    }

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

bool Show::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::ShowType))
    {
        qWarning() << Q_FUNC_INFO << root.attributes().value(KXMLQLCFunctionType).toString()
                   << "is not a show";
        return false;
    }

    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCShowTimeDivision)
        {
            QString type = root.attributes().value(KXMLQLCShowTimeType).toString();
            int bpm = root.attributes().value(KXMLQLCShowTimeBPM).toString().toInt();
            setTimeDivision(stringToTempo(type), bpm);
            if (root.attributes().hasAttribute(KXMLQLCShowFollowTC))
                m_timecodeFollow = (root.attributes().value(KXMLQLCShowFollowTC).toString() == KXMLQLCTrue);
            if (root.attributes().hasAttribute(KXMLQLCShowTCOffset))
                m_timecodeOffset = root.attributes().value(KXMLQLCShowTCOffset).toString().toUInt();
            if (root.attributes().hasAttribute(KXMLQLCShowDuration))
                m_configuredDuration = root.attributes().value(KXMLQLCShowDuration).toString().toUInt();
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCShowMarker)
        {
            QXmlStreamAttributes a = root.attributes();
            quint32 start = 0, end = 0;
            if (a.hasAttribute(KXMLQLCShowMarkerStart))
            {
                start = a.value(KXMLQLCShowMarkerStart).toString().toUInt();
                end = a.value(KXMLQLCShowMarkerEnd).toString().toUInt();
            }
            else // legacy point marker
            {
                start = a.value(KXMLQLCShowMarkerTime).toString().toUInt();
                end = start;
            }
            QColor color;
            if (a.hasAttribute(KXMLQLCShowMarkerColor))
                color = QColor(a.value(KXMLQLCShowMarkerColor).toString());
            quint32 cue = Function::invalidId();
            if (a.hasAttribute(KXMLQLCShowMarkerCueList))
                cue = a.value(KXMLQLCShowMarkerCueList).toString().toUInt();
            const bool stop = a.value(KXMLQLCShowMarkerStopHere).toString() == KXMLQLCTrue;
            quint32 follow = Function::invalidId();
            qint64 followOffset = 0;
            if (a.hasAttribute(KXMLQLCShowMarkerFollow))
            {
                follow = a.value(KXMLQLCShowMarkerFollow).toString().toUInt();
                followOffset = a.value(KXMLQLCShowMarkerFollowOffset).toString().toLongLong();
            }
            QString label = root.readElementText();
            if (label.isEmpty() == false)
            {
                ShowMarker m(end < start ? start : end, label, color, cue, stop);
                m.followFunction = follow;
                m.followOffset = followOffset;
                m_markers.insert(start, m);
            }
            refreshStopHere();
        }
        else if (root.name() == KXMLQLCTrack)
        {
            Track *trk = new Track(Function::invalidId(), this);
            if (trk->loadXML(root) == true)
                addTrack(trk, trk->id());
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown Show tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

void Show::postLoad()
{
    QMutexLocker locker(&m_tracksMutex);
    foreach (Track* track, m_tracks)
    {
        if (track->postLoad(doc()))
            doc()->setModified();
    }
}

bool Show::contains(quint32 functionId) const
{
    Doc *doc = this->doc();
    Q_ASSERT(doc != NULL);

    if (functionId == id())
        return true;

    QMutexLocker locker(&m_tracksMutex);
    foreach (Track* track, m_tracks)
    {
        if (track->contains(doc, functionId))
            return true;
    }

    return false;
}

QList<quint32> Show::components() const
{
    QList<quint32> ids;

    QMutexLocker locker(&m_tracksMutex);
    foreach (Track* track, m_tracks)
        ids.append(track->components());

    return ids;
}

/*****************************************************************************
 * Running
 *****************************************************************************/

void Show::preRun(MasterTimer* timer)
{
    Function::preRun(timer);
    m_runningChildren.clear();
    if (doc() != NULL && doc()->outputRuleKeeper() != NULL)
        m_stopAtStart = doc()->outputRuleKeeper()->stopAllCount();
    tellSpeedMastersTimeline();
    {
        QMutexLocker rlock(&m_runnerMutex);
        if (m_runner != NULL)
        {
            m_runner->stop();
            delete m_runner;
        }
        m_runner = new ShowRunner(doc(), this->id(), elapsed());
    }
    // Each track starts at its submaster (Track::intensity(), which its
    // attribute mirrors), or at what a Virtual Console override on that
    // attribute makes of it.
    int i = 0;
    QMutexLocker locker(&m_tracksMutex);
    const QList<Attribute> attrs = attributes();
    foreach (Track *track, m_tracks)
    {
        const bool overridden = i < attrs.count() && attrs.at(i).m_isOverridden;
        m_runner->adjustIntensity(overridden ? getAttributeValue(i) : track->intensity(), track);
        i++;
    }

    m_runner->setTimecodeFollow(m_timecodeFollow);

    connect(m_runner, SIGNAL(timeChanged(quint32)), this, SIGNAL(timeChanged(quint32)));
    connect(m_runner, SIGNAL(showFinished()), this, SIGNAL(showFinished()));
    connect(m_runner, SIGNAL(stoppedHere(quint32)), this, SIGNAL(stoppedHere(quint32)));
    m_runner->start();
}

void Show::setCycle(bool on, quint32 startMs, quint32 endMs)
{
    // Range first, then the switch: the runner never sees "on" with a stale
    // range.
    m_cycleStart.store(startMs, std::memory_order_relaxed);
    m_cycleEnd.store(endMs, std::memory_order_relaxed);
    m_cycleOn.store(on, std::memory_order_release);
}

bool Show::cycle(quint32 *startMs, quint32 *endMs) const
{
    if (m_cycleOn.load(std::memory_order_acquire) == false)
        return false;
    const quint32 a = m_cycleStart.load(std::memory_order_relaxed);
    const quint32 b = m_cycleEnd.load(std::memory_order_relaxed);
    if (startMs != nullptr)
        *startMs = a;
    if (endMs != nullptr)
        *endMs = b;
    return b > a;
}

void Show::seekRunning(quint32 ms)
{
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->requestSeek(ms);
}

void Show::setTimecodeFollow(bool enable)
{
    m_timecodeFollow = enable;
    /* Show only (R6-8): armed by the operator in Operate, for this session
       (All Off, another Operate or another show leave it old). */
    m_timecodeArmEpoch.store(enable && doc() != nullptr && doc()->mode() == Doc::Operate
                             ? GenericFader::stampEpoch() : 0, std::memory_order_relaxed);
    // Switched on again after a stop: timecode may play it (ShowControl).
    if (enable && doc() != nullptr && doc()->showControl() != nullptr)
        doc()->showControl()->letTimecodePlay();
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->setTimecodeFollow(enable);
}

bool Show::timecodeFollow() const
{
    return m_timecodeFollow;
}

void Show::letGoOfClips(const QList<ShowFunction *> &clips)
{
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->letGo(clips);
}

void Show::setExternalTime(quint32 ms)
{
    // Fires on every MTC frame from the GUI thread; the timer thread deletes
    // m_runner in postRun. Without the lock, a show-stop mid-timecode is a UAF.
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->setExternalTime(ms);
}

quint32 Show::runningTime() const
{
    QMutexLocker rlock(&m_runnerMutex);
    return m_runner != NULL ? m_runner->currentTime() : 0;
}

void Show::setTimelineSuspended(bool enable)
{
    // Suspend is a runtime-only takeover state; it is meaningful only while the
    // show is running, so there is nothing to remember when the runner is gone.
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->setSuspended(enable);
}

bool Show::isTimelineSuspended() const
{
    QMutexLocker rlock(&m_runnerMutex);
    return m_runner != NULL && m_runner->isSuspended();
}

void Show::setTimecodeOffset(quint32 ms)
{
    m_timecodeOffset = ms;
}

quint32 Show::timecodeOffset() const
{
    return m_timecodeOffset;
}

/*********************************************************************
 * Markers
 *********************************************************************/

void Show::setMarker(quint32 start, quint32 end, const QString &label, const QColor &color)
{
    if (label.isEmpty())
    {
        m_markers.remove(start);
        refreshStopHere();
        return;
    }
    // Preserve an existing marker's cue-list link and Stop Here across
    // relabel/recolour edits.
    const bool had = m_markers.contains(start);
    const quint32 cue = had ? m_markers.value(start).cueListId : Function::invalidId();
    const bool stop = had && m_markers.value(start).stopHere;
    ShowMarker m(end < start ? start : end, label, color, cue, stop);
    if (had)
    {
        m.followFunction = m_markers.value(start).followFunction;
        m.followOffset = m_markers.value(start).followOffset;
    }
    m_markers.insert(start, m);
    refreshStopHere();
}

void Show::setMarkerData(quint32 start, const ShowMarker &marker)
{
    if (marker.label.isEmpty())
        m_markers.remove(start);
    else
    {
        ShowMarker m = marker;
        if (m.end < start)
            m.end = start;
        m_markers.insert(start, m);
    }
    refreshStopHere();
}

bool Show::firstClipStart(quint32 functionId, quint32 *start) const
{
    bool found = false;
    quint32 best = 0;
    foreach (Track *track, tracks())
    {
        foreach (ShowFunction *sf, track->showFunctions())
        {
            if (sf->functionID() == functionId && (found == false || sf->startTime() < best))
            {
                best = sf->startTime();
                found = true;
            }
        }
    }
    if (found && start != nullptr)
        *start = best;
    return found;
}

bool Show::setMarkerFollow(quint32 start, quint32 functionId)
{
    quint32 clip = 0;
    if (m_markers.contains(start) == false || firstClipStart(functionId, &clip) == false)
        return false;
    m_markers[start].followFunction = functionId;
    m_markers[start].followOffset = qint64(start) - qint64(clip);
    return true;
}

void Show::clearMarkerFollow(quint32 start)
{
    if (m_markers.contains(start))
        m_markers[start].followFunction = Function::invalidId();
}

int Show::syncFollowedMarkers(QStringList *unbound)
{
    int changed = 0;
    QList<ShowMarker> moved;
    QList<quint32> movedFrom;
    QList<quint32> movedTo;
    for (auto it = m_markers.begin(); it != m_markers.end(); ++it)
    {
        if (it.value().followFunction == Function::invalidId())
            continue;
        quint32 clip = 0;
        if (firstClipStart(it.value().followFunction, &clip) == false)
        {
            // The cue is gone: the marker stays at its last time, free.
            it.value().followFunction = Function::invalidId();
            if (unbound != nullptr)
                unbound->append(it.value().label);
            changed++;
            continue;
        }
        const qint64 t = qMax<qint64>(0, qint64(clip) + it.value().followOffset);
        if (quint32(t) != it.key())
        {
            moved << it.value();
            movedFrom << it.key();
            movedTo << quint32(t);
        }
    }
    for (int i = 0; i < movedFrom.count(); ++i)
        m_markers.remove(movedFrom.at(i));
    for (int i = 0; i < movedFrom.count(); ++i)
    {
        ShowMarker m = moved.at(i);
        const quint32 len = m.end - movedFrom.at(i);
        quint32 to = movedTo.at(i);
        while (m_markers.contains(to))   // never on top of another marker
            to++;
        m.end = to + len;
        m_markers.insert(to, m);
        changed++;
    }
    if (changed > 0)
        refreshStopHere();
    return changed;
}

void Show::setMarkerStopHere(quint32 start, bool on)
{
    if (m_markers.contains(start) == false)
        return;
    m_markers[start].stopHere = on;
    refreshStopHere();
}

bool Show::markerStopHere(quint32 start) const
{
    return m_markers.contains(start) && m_markers.value(start).stopHere;
}

void Show::refreshStopHere()
{
    QList<quint32> times;
    for (auto it = m_markers.cbegin(); it != m_markers.cend(); ++it)
        if (it.value().stopHere)
            times << it.key();          // the map is sorted: so is the list
    QMutexLocker locker(&m_stopHereMutex);
    m_stopHereTimes = times;
}

bool Show::stopHereBetween(quint32 after, quint32 upTo, quint32 *at) const
{
    QMutexLocker locker(&m_stopHereMutex);
    for (quint32 t : m_stopHereTimes)
    {
        if (t > upTo)
            break;
        if (t > after)
        {
            if (at != nullptr)
                *at = t;
            return true;
        }
    }
    return false;
}

void Show::setMarkerCueList(quint32 start, quint32 cueListId)
{
    if (m_markers.contains(start) == false)
        return;
    ShowMarker m = m_markers.value(start);
    m.cueListId = cueListId;
    m_markers.insert(start, m);
}

quint32 Show::markerCueList(quint32 start) const
{
    if (m_markers.contains(start) == false)
        return Function::invalidId();
    return m_markers.value(start).cueListId;
}

void Show::removeMarker(quint32 start)
{
    m_markers.remove(start);
    refreshStopHere();
}

QList<ShowSongTempo> Show::songTempos() const
{
    QList<ShowFunction *> items;
    foreach (Track *track, tracks())
        items.append(track->showFunctions());
    return songTemposOf(items);
}

QList<ShowSongTempo> Show::songTemposOf(const QList<ShowFunction *> &items)
{
    QList<ShowSongTempo> songs;
    foreach (ShowFunction *sf, items)
    {
        if (sf == NULL || sf->hasTempo() == false || sf->duration() == 0)
            continue;
        ShowSongTempo t;
        t.start = sf->startTime();
        t.end = sf->startTime() + sf->duration();
        t.bpm = sf->tempoBpm();
        // the downbeat and the map are in the file; its time 0 is sourceOffset before the start
        const double fileZero = double(sf->startTime()) - double(sf->sourceOffset());
        t.originMs = fileZero + double(sf->downbeatMs());
        t.map = sf->tempoMap().shifted(fileZero);
        t.beatsPerBar = sf->beatsPerBar();
        songs.append(t);
    }
    std::sort(songs.begin(), songs.end(),
              [](const ShowSongTempo &a, const ShowSongTempo &b) { return a.start < b.start; });
    // An overlap: the earlier song ends where the later one starts.
    for (int i = 0; i + 1 < songs.count(); i++)
        if (songs[i].end > songs[i + 1].start)
            songs[i].end = songs[i + 1].start;
    return songs;
}

const ShowSongTempo *Show::songTempoAt(const QList<ShowSongTempo> &songs, quint32 ms)
{
    for (const ShowSongTempo &t : songs)
        if (t.contains(ms))
            return &t;
    return NULL;
}

void Show::tellSpeedMastersTimeline()
{
    SpeedMasters *sm = doc() != NULL ? doc()->speedMasters() : NULL;
    if (sm == NULL)
        return;
    // From where it starts (a start part way in, a resume)
    sm->timelineStarted(this, timeDivisionType() == Time ? 0.0 : double(timeDivisionBPM()),
                        elapsed(), songTempos());
}

void Show::songTemposChanged()
{
    // Only a show that is the timeline now: one stopping (postRun has let
    // it go) is never taken up again.
    if (SpeedMasters *sm = doc() != NULL ? doc()->speedMasters() : NULL)
        sm->timelineSongs(this, timeDivisionType() == Time ? 0.0 : double(timeDivisionBPM()),
                          songTempos());
}

QMap<quint32, ShowMarker> Show::markers() const
{
    return m_markers;
}

void Show::setPause(bool enable)
{
    {
        QMutexLocker rlock(&m_runnerMutex);
        if (m_runner != NULL)
            m_runner->setPause(enable);
    }
    Function::setPause(enable);
}

void Show::write(MasterTimer* timer, QList<Universe *> universes)
{
    if (isPaused())
    {
        // The runner's write() is skipped while paused, so hand it the pause
        // here: the children (a song above all) pause with the playhead.
        if (m_runner != NULL)
            m_runner->applyPendingPause();
        return;
    }

    m_runner->write(timer, universes);
    if (SpeedMasters *sm = doc() != NULL ? doc()->speedMasters() : NULL)
        sm->timelineAt(this, m_runner->currentTime());
}

void Show::postRun(MasterTimer* timer, QList<Universe *> universes)
{
    // Last-look persistence: before the runner releases its children (which
    // would let HTP intensity fall to 0 on the next tick), snapshot the show's
    // current per-channel output and hand it to the hold. Operate-only; a new
    // cue / blackout / →Design clears it. Captured here because postRun is the
    // single choke point (any stop reason) that still has the universes and
    // runs before release, on the timer thread.
    Doc *d = doc();
    // After a STOP ALL or a Fade and stop the stage goes dark, the look with it: only the
    // curtains it stopped are kept, so none drops at the next GO.
    const OutputRuleKeeper *rules = d != NULL ? d->outputRuleKeeper() : NULL;
    const bool stoppedByAll = rules != NULL && rules->stopAllCount() != m_stopAtStart;
    if (d != NULL && d->mode() == Doc::Operate && d->lastLookEnabled())
    {
        if (stoppedByAll)
        {
            const QSet<quint32> machinery = rules->stageMachineryHeldIds();
            d->captureLastLook(id(), universes, true, &machinery);
        }
        else
            d->captureLastLook(id(), universes);
    }

    if (SpeedMasters *sm = d != NULL ? d->speedMasters() : NULL)
        sm->timelineStopped(this);
    {
        QMutexLocker rlock(&m_runnerMutex);
        if (m_runner != NULL)
        {
            m_runner->stop();
            delete m_runner;
            m_runner = NULL;
        }
    }
    Function::postRun(timer, universes);
}

void Show::slotChildStopped(quint32 fid)
{
    Q_UNUSED(fid);
}

void Show::slotFunctionRemoved(quint32 fid)
{
    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->functionRemoved(fid);
}

/*****************************************************************************
 * Attributes
 *****************************************************************************/

int Show::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    // The attribute's own value (not a Virtual Console override, whose ids
    // start well past any track's index) is the track's submaster: move it.
    if (attrIndex >= 0 && attrIndex == attributeId)
    {
        QList<Track*> trkList = tracks();   // locked snapshot
        if (attrIndex < trkList.count() && trkList.at(attrIndex) != NULL)
            trkList.at(attrIndex)->setIntensity(attributes().at(attrIndex).m_value);
    }

    QMutexLocker rlock(&m_runnerMutex);
    if (m_runner != NULL)
    {
        QList<Track*> trkList = tracks();   // locked snapshot
        if (trkList.isEmpty() == false &&
            attrIndex >= 0 && attrIndex < trkList.count())
        {
            Track *track = trkList.at(attrIndex);
            if (track != NULL)
                m_runner->adjustIntensity(getAttributeValue(attrIndex), track);
        }
    }

    return attrIndex;
}

