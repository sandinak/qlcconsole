/*
  Q Light Controller Plus
  monitorproperties.cpp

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

#include <QDateTime>
#include <QSet>
#include <QScopeGuard>
#include <QXmlStreamReader>
#include <type_traits>
#include <QXmlStreamWriter>
#include <QDebug>
#include <QFont>
#include <QtMath>
#include <QFile>
#include <QTextStream>

#include <algorithm>
#include <functional>
#include <cmath>

#include <QLocale>
#include <QScopedValueRollback>
#include "monitorproperties.h"
#include "steadyclock.h"
#include "fixture.h"
#include "blocking.h"
#include "righeads.h"
#include "fountain.h"
#include "pixelpath.h"
#include "powerdistribution.h"
#include "networktopology.h"
#include "truss.h"
#include "stageplatform.h"
#include "stagetarget.h"
#include "qlcconfig.h"
#include "qlcfile.h"
#include "gobolibrary.h"
#include "lightmap.h"
#include "doc.h"

#define KXMLQLCMonitorDisplay       QStringLiteral("DisplayMode")
#define KXMLQLCMonitorChannels      QStringLiteral("ChannelStyle")
#define KXMLQLCMonitorValues        QStringLiteral("ValueStyle")
#define KXMLQLCMonitorFont          QStringLiteral("Font")
#define KXMLQLCMonitorGrid          QStringLiteral("Grid")
#define KXMLQLCMonitorGridWidth     QStringLiteral("Width")
#define KXMLQLCMonitorGridHeight    QStringLiteral("Height")
#define KXMLQLCMonitorGridDepth     QStringLiteral("Depth")
#define KXMLQLCMonitorGridExactWidth  QStringLiteral("ExactWidth")
#define KXMLQLCMonitorGridExactHeight QStringLiteral("ExactHeight")
#define KXMLQLCMonitorGridExactDepth  QStringLiteral("ExactDepth")
#define KXMLQLCMonitorGridUnits     QStringLiteral("Units")
#define KXMLQLCMonitorGridSubdiv    QStringLiteral("Subdivisions")
#define KXMLQLCMonitorPointOfView   QStringLiteral("POV")
#define KXMLQLCMonitorLayoutLocked  QStringLiteral("LayoutLocked")
#define KXMLQLCMonitorSnapDivisions QStringLiteral("SnapDivisions")
#define KXMLQLCMonitorAimSubjectHeight QStringLiteral("AimSubjectHeight")
#define KXMLQLCMonitorOcclusionKinds   QStringLiteral("OcclusionKinds")
#define KXMLQLCMonitorOcclusionMinSize QStringLiteral("OcclusionMinSize")
#define KXMLQLCMonitorLightMapHeight   QStringLiteral("LightMapHeight")
#define KXMLQLCMonitorLightMapDarkLux  QStringLiteral("LightMapDarkLux")
#define KXMLQLCMonitorOriginX       QStringLiteral("OriginX")
#define KXMLQLCMonitorOriginY       QStringLiteral("OriginY")
#define KXMLQLCMonitorItemID        QStringLiteral("ID")
#define KXMLQLCMonitorShowLabels    QStringLiteral("ShowLabels")
#define KXMLQLCMonitorLabelFields   QStringLiteral("LabelFields")
#define KXMLQLCMonitorAutoStageLooks QStringLiteral("AutoStageLooks")
#define KXMLQLCMonitorStageMarks    QStringLiteral("StageMarks")
#define KXMLQLCMonitorCurtainLineY  QStringLiteral("CurtainLineY")
#define KXMLQLCMonitorNumberLineY   QStringLiteral("NumberLineY")
#define KXMLQLCMonitorTargetPositions QStringLiteral("TargetPositions")
#define KXMLQLCMonitorItemLocks     QStringLiteral("ItemLocks")
#define KXMLQLCMonitorStagePieces   QStringLiteral("StagePieces")
#define KXMLQLCMonitorStagePiece    QStringLiteral("StagePiece")

#define KXMLQLCMonitorCommonBackground  QStringLiteral("Background")
#define KXMLQLCMonitorBgColor           QStringLiteral("BackgroundColor")
#define KXMLQLCMonitorCustomBgItem      QStringLiteral("BackgroundItem")

#define KXMLQLCMonitorFixtureItem   QStringLiteral("FxItem")
#define KXMLQLCMonitorStageItem     QStringLiteral("StageItem")
#define KXMLQLCMonitorMeshItem      QStringLiteral("MeshItem")
#define KXMLQLCMonitorItemName      QStringLiteral("Name")
#define KXMLQLCMonitorItemRes       QStringLiteral("Res")

#define KXMLQLCMonitorItemXPosition     QStringLiteral("XPos")
#define KXMLQLCMonitorItemYPosition     QStringLiteral("YPos")
#define KXMLQLCMonitorItemZPosition     QStringLiteral("ZPos")
#define KXMLQLCMonitorItemXRotation     QStringLiteral("XRot")
#define KXMLQLCMonitorItemYRotation     QStringLiteral("YRot")
#define KXMLQLCMonitorItemZRotation     QStringLiteral("ZRot")
#define KXMLQLCMonitorFixtureRotation   QStringLiteral("Rotation") // LEGACY
#define KXMLQLCMonitorItemXScale        QStringLiteral("XScale")
#define KXMLQLCMonitorItemYScale        QStringLiteral("YScale")
#define KXMLQLCMonitorItemZScale        QStringLiteral("ZScale")

#define KXMLQLCMonitorFixtureHeadIndex      QStringLiteral("Head")
#define KXMLQLCMonitorFixtureLinkedIndex    QStringLiteral("Linked")

#define KXMLQLCMonitorFixtureGelColor   QStringLiteral("GelColor")
#define KXMLQLCMonitorFixtureFixedZoom  QStringLiteral("FixedZoom")

#define KXMLQLCMonitorFixtureLayerId        QStringLiteral("LayerId")
#define KXMLQLCMonitorFixtureGroupId        QStringLiteral("GroupId")
#define KXMLQLCMonitorFixtureUnit           QStringLiteral("Unit")
#define KXMLQLCMonitorFixtureChannel        QStringLiteral("Chan")
#define KXMLQLCMonitorFixturePurpose        QStringLiteral("Purpose")
#define KXMLQLCMonitorFixtureVertStrip      QStringLiteral("VertStrip")
#define KXMLQLCMonitorFixtureHiddenFlag     QStringLiteral("Hidden")
#define KXMLQLCMonitorFixtureInvPanFlag     QStringLiteral("InvertedPan")
#define KXMLQLCMonitorFixtureInvTiltFlag    QStringLiteral("InvertedTilt")

#define KXMLQLCMonitorLayer          QStringLiteral("MonitorLayer")
#define KXMLQLCMonitorLayerID        QStringLiteral("ID")
#define KXMLQLCMonitorLayerName      QStringLiteral("Name")
#define KXMLQLCMonitorLayerVisible   QStringLiteral("Visible")
#define KXMLQLCMonitorLayerLocked    QStringLiteral("Locked")
#define KXMLQLCMonitorLayerOrder     QStringLiteral("Order")
// Plot Layers' order draws the plot. Absent: a show from before 0.7.
#define KXMLQLCMonitorDrawOrder      QStringLiteral("DrawOrder")
#define KXMLQLCMonitorActiveLayer    QStringLiteral("ActiveLayer")

#define KXMLQLCMonitorGroup          QStringLiteral("MonitorGroup")
#define KXMLQLCMonitorGroupID        QStringLiteral("ID")
#define KXMLQLCMonitorGroupName      QStringLiteral("Name")
#define KXMLQLCMonitorGroupLayer     QStringLiteral("LayerId")
#define KXMLQLCMonitorGroupParent    QStringLiteral("ParentId")

#define GRID_DEFAULT_WIDTH  5
#define GRID_DEFAULT_HEIGHT 3
#define GRID_DEFAULT_DEPTH  5

const quint32 MonitorProperties::defaultLayerId;

MonitorProperties::MonitorProperties()
    : m_font(QFont("Arial", 12))
    , m_displayMode(DMX)
    , m_channelStyle(DMXChannels)
    , m_valueStyle(DMXValues)
    , m_gridSize(QVector3D(GRID_DEFAULT_WIDTH, GRID_DEFAULT_HEIGHT, GRID_DEFAULT_DEPTH))
    , m_gridUnits(Meters)
    , m_pointOfView(Undefined)
    , m_stageType(StageSimple)
    , m_layoutLocked(false)
    , m_gridSubdivisions(1)
    , m_snapDivisions(0)
    , m_aimSubjectHeight(1.4f)
    , m_showLabels(true)
{
    ensureDefaultLayer();
}

MonitorProperties::~MonitorProperties()
{
    freeRetired(true);
}

void MonitorProperties::setAutoStageLooks(bool on)
{
    if (m_autoStageLooks.exchange(on, std::memory_order_relaxed) == on)
        return;
    emit autoStageLooksChanged(on);
}

void MonitorProperties::keepPatternsWithShow(const Doc *mainDocument)
{
    if (mainDocument == NULL)
        return;
    foreach (Truss *t, m_trusses)
    {
        const QString kept = mainDocument->keepWithShow(t->sockPattern());
        if (kept != t->sockPattern())
            t->setSockPattern(kept);
    }
    foreach (Tower *t, m_towers)
    {
        const QString kept = mainDocument->keepWithShow(t->facesPattern());
        if (kept != t->facesPattern())
            t->setFacesPattern(kept);
    }
    for (auto it = m_images.begin(); it != m_images.end(); ++it)
    {
        const QString kept = mainDocument->keepWithShow(it->source);
        if (kept != it->source)
            it->source = kept;
    }
}

QStringList MonitorProperties::picturePaths() const
{
    QStringList paths;
    auto add = [&paths](const QString &path) {
        if (!path.isEmpty() && !paths.contains(path))
            paths << path;
    };
    foreach (const Truss *t, m_trusses)
        add(t->sockPattern());
    foreach (const Tower *t, m_towers)
        add(t->facesPattern());
    foreach (const MonitorImage &img, m_images)
        add(img.source);
    add(m_commonBackgroundImage);
    for (auto it = m_customBackgroundImages.constBegin(); it != m_customBackgroundImages.constEnd(); ++it)
        add(it.value());
    // The gobo swaps' pictures: the operator's own (their gobo folder, or a
    // file elsewhere), not the app's library, which every computer has.
    for (auto fit = m_goboSwaps.constBegin(); fit != m_goboSwaps.constEnd(); ++fit)
        for (const QString &image : fit.value())
        {
            const QString file = GoboLibrary::resolve(image);
            if (!file.isEmpty() && !GoboLibrary::isBundled(file))
                add(file);
        }
    return paths;
}

void MonitorProperties::deleteStructure(QObject *structure)
{
    if (structure == nullptr)
        return;
    emit structureAboutToBeDeleted(structure);
    delete structure;
}

QByteArray MonitorProperties::snapshot(const Doc *mainDocument) const
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    saveXML(&w, mainDocument);
    return out;
}

void MonitorProperties::freeRetired(bool all)
{
    const qint64 now = SteadyClock::ms();
    for (int i = m_retired.count() - 1; i >= 0; --i)
    {
        // Long enough for any DMX frame that found one to be done with it.
        if (all || now - m_retired.at(i).first > 10000)
        {
            m_retired.at(i).second();
            m_retired.removeAt(i);
        }
    }
}

namespace
{
template <class T> QByteArray xmlOf(const T *obj)
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    obj->saveXML(&w);
    return out;
}
}

bool MonitorProperties::restoreSnapshot(const QByteArray &snap, const Doc *mainDocument)
{
    QXmlStreamReader r(snap);
    if (!r.readNextStartElement())
        return false;

    freeRetired(false);
    const qint64 now = SteadyClock::ms();
    auto retireList = [this, now](const auto &objs) {
        if (!objs.isEmpty())
            m_retired.append(qMakePair(now, std::function<void()>([objs]() { qDeleteAll(objs); })));
    };

    // No frame sees the stage half put back (a light aimed from nowhere).
    BetweenFrames hold(m_inDoc);
    // Set the structures aside (so reset() does not delete them) ...
    auto oldTrusses = m_trusses;         m_trusses.clear();
    auto oldPlatforms = m_platforms;     m_platforms.clear();
    auto oldPipes = m_pipes;             m_pipes.clear();
    auto oldStands = m_stands;           m_stands.clear();
    auto oldTowers = m_towers;           m_towers.clear();
    auto oldHangers = m_hangers;         m_hangers.clear();
    auto oldSceneries = m_sceneries;     m_sceneries.clear();
    auto oldTargets = m_stageTargets;    m_stageTargets.clear();

    const QList<quint32> before = m_rigProps.keys();
    const bool autoLooksWere = autoStageLooks();
    const quint32 liveWas = liveBlocking();     // what the stage plays is not the rig's undo
    const auto viewsWere = m_cameraViews;       // named cameras are not the rig's undo either
    reset();
    const bool ok = loadXML(r, mainDocument);
    m_cameraViews = viewsWere;
    if (liveWas == defaultBlocking() || m_blockingSets.contains(liveWas))
        m_liveBlocking.store(liveWas, std::memory_order_release);
    /* reset() clears it quietly and loadXML() only says so when it sets it
       on: an undo back to "off" has to be said too. */
    const bool autoLooksDiffer = autoStageLooks() != autoLooksWere;

    /* ... then keep every one the snapshot has just as it is: the same
       object, so whatever holds it -- an editor still open around the one
       that was cancelled, the DMX thread -- holds the real thing. Only what
       changed is replaced, and what is replaced is retired, not freed. */
    auto keep = [&retireList](auto &now, auto &old) {
        using Ptr = typename std::remove_reference<decltype(now)>::type::mapped_type;
        QList<Ptr> retired;
        for (auto it = now.begin(); it != now.end(); ++it)
        {
            Ptr was = old.value(it.key(), nullptr);
            if (was != nullptr && xmlOf(was) == xmlOf(it.value()))
            {
                retired << it.value();
                it.value() = was;
                old.remove(it.key());
            }
        }
        retired << old.values();
        retireList(retired);
    };
    keep(m_trusses, oldTrusses);
    keep(m_platforms, oldPlatforms);
    keep(m_pipes, oldPipes);
    keep(m_stands, oldStands);
    keep(m_towers, oldTowers);
    keep(m_hangers, oldHangers);
    keep(m_sceneries, oldSceneries);
    // Nor is where a follow spot has its subject: that stays with the spot.
    for (auto it = m_stageTargets.cbegin(); it != m_stageTargets.cend(); ++it)
        if (const StageTarget *was = oldTargets.value(it.key(), nullptr))
            it.value()->takeFlightOf(was, liveBlocking());
    keep(m_stageTargets, oldTargets);
    // What follows something else is worked out again: a kept bar whose
    // parent truss was replaced follows the parent as it is now.
    recomputeStandMounts();
    recomputeChildTrusses();
    recomputeHangers();
    recomputeAnchoredFrames();
    hold.done();

    if (autoLooksDiffer)
        emit autoStageLooksChanged(autoStageLooks());
    QSet<quint32> fids(before.begin(), before.end());
    foreach (quint32 fid, m_rigProps.keys())
        fids.insert(fid);
    foreach (quint32 fid, fids)
        emit rigPropsChanged(fid);
    emit stageTargetsChanged();
    emit stageGroupsChanged();
    emit stageLinesChanged(false);      // the plot as it was, its lines with it
    return ok;
}

void MonitorProperties::convertGridUnits(GridUnits units)
{
    if (units == m_gridUnits)
        return;

    /* Re-express the stage in the new unit WITHOUT re-quantising it: a 10 m
       stage is 32.8084 ft, not 33 (which is 10.058 m -- the stage would grow
       and everything on it shift against the grid). Positions are in mm and
       don't change. */
    const double factor = (units == Feet) ? 1.0 / 0.3048 : 0.3048;
    const QVector3D cur = m_gridSize;
    m_gridSize = QVector3D(float(qMax(0.001, cur.x() * factor)),
                           float(cur.y() * factor),
                           float(qMax(0.001, cur.z() * factor)));
    m_gridUnits = units;
    syncApron();        // an automatic curtain line is a typical apron in the unit
}

MonitorProperties::GridUnits MonitorProperties::gridUnitsFor(MeasurementUnits::LengthUnit unit)
{
    return MeasurementUnits::weightUnitFor(unit) == MeasurementUnits::Pounds ? Feet : Meters;
}

/*********************************************************************
 * Stage reference marks
 *********************************************************************/

void MonitorProperties::setStageMarks(int marks)
{
    m_stageMarks = marks & 0x3F;
    if (m_stageMarks & (CentreMarkFlag | CentreLineFlag))
        m_centreParts = m_stageMarks & (CentreMarkFlag | CentreLineFlag);
    syncApron();
}

void MonitorProperties::setStageMarkVisible(StageMark mark, bool on)
{
    setStageMarks(on ? (m_stageMarks | mark) : (m_stageMarks & ~mark));
}

bool MonitorProperties::stageMarkShown(StageMark mark) const
{
    return stageMarkVisible(mark) && (mark != ApronFlag || layer(apronLayerId()).visible);
}

QList<MonitorProperties::StagePiece> MonitorProperties::stagePieces()
{
    return QList<StagePiece>() << CentrePiece << CurtainPiece << NumberPiece << ApronPiece << UpstagePiece;
}

QList<MonitorProperties::StagePiece> MonitorProperties::stageLines()
{
    QList<StagePiece> lines = stagePieces();
    lines.removeAll(ApronPiece);
    return lines;
}

QString MonitorProperties::stagePieceName(StagePiece piece)
{
    switch (piece)
    {
        case CentrePiece:  return tr("Centre line / DSC mark");
        case CurtainPiece: return tr("Curtain line");
        case NumberPiece:  return tr("Number line");
        case ApronPiece:   return tr("Apron");
        case UpstagePiece: return tr("Upstage line");
    }
    return QString();
}

namespace
{
    int stagePieceFlags(MonitorProperties::StagePiece piece)
    {
        switch (piece)
        {
            case MonitorProperties::CentrePiece:
                return MonitorProperties::CentreMarkFlag | MonitorProperties::CentreLineFlag;
            case MonitorProperties::CurtainPiece: return MonitorProperties::CurtainLineFlag;
            case MonitorProperties::NumberPiece:  return MonitorProperties::NumberLineFlag;
            case MonitorProperties::ApronPiece:   return MonitorProperties::ApronFlag;
            case MonitorProperties::UpstagePiece: return MonitorProperties::UpstageLineFlag;
        }
        return 0;
    }
}

bool MonitorProperties::stagePieceVisible(StagePiece piece) const
{
    return (m_stageMarks & stagePieceFlags(piece)) != 0;
}

void MonitorProperties::setStagePieceVisible(StagePiece piece, bool on)
{
    if (stagePieceVisible(piece) == on)
        return;
    int marks = m_stageMarks & ~stagePieceFlags(piece);
    if (on)
        marks |= (piece == CentrePiece) ? (m_centreParts != 0 ? m_centreParts : int(CentreMarkFlag))
                                        : stagePieceFlags(piece);
    setStageMarks(marks);
}

void MonitorProperties::setStagePieceLocked(StagePiece piece, bool on)
{
    m_stagePieceLocks = on ? (m_stagePieceLocks | (1 << int(piece)))
                           : (m_stagePieceLocks & ~(1 << int(piece)));
}

bool MonitorProperties::stagePieceShown(StagePiece piece) const
{
    return stagePieceVisible(piece) && (piece != ApronPiece || layer(apronLayerId()).visible);
}

bool MonitorProperties::stagePieceMovable(StagePiece piece) const
{
    return stagePieceShown(piece) && !stagePieceLocked(piece)
           && (piece != ApronPiece || !layer(apronLayerId()).locked);
}

namespace
{
    /** One of the names the app itself gave the stage pieces' layer. */
    bool isStageLayerName(const QString &name)
    {
        return name == QLatin1String("Stage") || name == QLatin1String("Stage Lines")
               || name == MonitorProperties::tr("Stage") || name == MonitorProperties::tr("Stage Lines");
    }
}

quint32 MonitorProperties::apronLayerId() const
{
    const StagePlatform *deck = mainDeck();
    return (deck != nullptr && m_layers.contains(deck->layerId())) ? deck->layerId() : quint32(defaultLayerId);
}

void MonitorProperties::takeStagePiecesOffLayer(quint32 layerId)
{
    /* The layer is the app's own, or -- the bug 0.6.1 put right -- one of
       the show's ("Fly") the pieces were filed under. Either way the plot
       opens looking as it did: a piece that was on but hidden with the
       layer is off, one the layer held is locked. The show's own layer is
       left alone; the app's goes once it is known to be empty
       (dropOldStageLayer()). */
    m_oldStageLayerId = defaultLayerId;
    if (layerId == defaultLayerId || !m_layers.contains(layerId))
        return;
    const MonitorLayer was = layer(layerId);
    if (!was.visible)
        m_stageMarks = NoStageMarks;
    if (was.locked)
    {
        foreach (StagePiece piece, stagePieces())
            setStagePieceLocked(piece, true);
    }
    if (isStageLayerName(was.name))
        m_oldStageLayerId = layerId;
}

void MonitorProperties::dropOldStageLayer(const PowerDistribution *pd, const NetworkTopology *nt)
{
    const quint32 id = m_oldStageLayerId;
    m_oldStageLayerId = defaultLayerId;
    if (id != defaultLayerId && m_layers.contains(id) && !layerInUse(id, pd, nt))
        removeLayer(id);
}

namespace
{
    /** Square to the stage, front downstage: not turned (or a whole turn). */
    bool squareOn(float degrees)
    {
        const float r = std::fmod(std::fabs(degrees), 360.0f);
        return r < 0.5f || r > 359.5f;
    }
    /** Running across the stage: not turned, or turned half way round (a
     *  sheet has no front to lose). */
    bool acrossStage(float degrees)
    {
        const float r = std::fmod(std::fabs(degrees), 180.0f);
        return r < 0.5f || r > 179.5f;
    }
}

namespace
{
    /** The stage at the centre line: the biggest square-on deck across it
     *  first, then any platform butted against the front so far (within
     *  5 cm) that reaches further downstage -- an apron built as its own
     *  piece -- in order, upstage to downstage. Steps and risers stacked on
     *  a deck are not the stage. Empty on a bare floor. */
    QList<StagePlatform *> stageChain(const QList<StagePlatform *> &all, float cx,
                                      quint32 apronId)
    {
        QList<StagePlatform *> decks;
        foreach (StagePlatform *p, all)
        {
            if (p == nullptr || p->id() == apronId || p->isSteps() || p->stackable()
                || !squareOn(p->rotation()))
                continue;
            if (cx < p->originX() || cx > p->originX() + p->width())
                continue;
            decks.append(p);
        }
        QList<StagePlatform *> chain;
        if (decks.isEmpty())
            return chain;

        StagePlatform *deck = decks.first();
        foreach (StagePlatform *p, decks)
            if (p->width() * p->depth() > deck->width() * deck->depth())
                deck = p;
        chain << deck;
        decks.removeAll(deck);
        float front = deck->frontEdgeAt(cx);
        bool grew = true;
        while (grew)
        {
            grew = false;
            foreach (StagePlatform *p, decks)
            {
                if (std::fabs(p->originY() - front) <= 0.05f && p->frontEdgeAt(cx) > front)
                {
                    front = p->frontEdgeAt(cx);
                    chain << p;
                    decks.removeAll(p);
                    grew = true;
                    break;
                }
            }
        }
        return chain;
    }
}

float MonitorProperties::deckFrontY() const
{
    const float cx = stageCentre().x();
    const QList<StagePlatform *> chain = stageChain(m_platforms.values(), cx, m_apronPlatformId);
    if (chain.isEmpty())
        return m_gridSize.z() * gridUnitMetres();     // the grid's front edge
    return chain.last()->frontEdgeAt(cx);
}

float MonitorProperties::downstageEdgeY() const
{
    const float front = deckFrontY();
    const StagePlatform *apron = apronPlatform();
    if (apron != nullptr && stageMarkVisible(ApronFlag))
        return qMax(front, apron->frontEdgeAt(stageCentre().x()));
    return front;
}

QList<StagePlatform *> MonitorProperties::stageDecks() const
{
    return stageChain(m_platforms.values(), stageCentre().x(), m_apronPlatformId);
}

const StagePlatform *MonitorProperties::mainDeck() const
{
    const QList<StagePlatform *> chain = stageDecks();
    return chain.isEmpty() ? nullptr : chain.first();
}

StagePlatform *MonitorProperties::apronPlatform() const
{
    return m_platforms.value(m_apronPlatformId, nullptr);
}

void MonitorProperties::setApronAuto(bool on)
{
    if (!on && m_apronAuto)
    {
        // Set from here on: where it is now, to start from.
        m_apronDepth = qMax(0.0f, autoApronDepth());
        const StagePlatform *deck = mainDeck();
        m_apronFrontCurve = (deck != nullptr) ? deck->frontCurve() : 0.0f;
    }
    m_apronAuto = on;
    syncApron();
}

float MonitorProperties::autoApronDepth() const
{
    const StagePlatform *deck = mainDeck();
    const float front = (deck != nullptr) ? deck->frontEdgeAt(stageCentre().x())
                                          : m_gridSize.z() * gridUnitMetres();
    return front - curtainLineY();
}

float MonitorProperties::apronDepth() const
{
    return qMax(0.0f, m_apronAuto ? autoApronDepth() : m_apronDepth);
}

bool MonitorProperties::setApronDepth(float metres)
{
    if (!std::isfinite(metres) || metres < 0.0f)
        return false;
    if (m_apronAuto)
        setApronAuto(false);
    m_apronDepth = metres;
    syncApron();
    return true;
}

float MonitorProperties::apronFrontCurve() const
{
    if (m_apronAuto)
    {
        const StagePlatform *deck = mainDeck();
        return (deck != nullptr) ? deck->frontCurve() : 0.0f;
    }
    return m_apronFrontCurve;
}

void MonitorProperties::setApronFrontCurve(float metres)
{
    if (!std::isfinite(metres))
        return;
    if (m_apronAuto)
        setApronAuto(false);
    m_apronFrontCurve = qMax(0.0f, metres);
    syncApron();
}

float MonitorProperties::apronHeight() const
{
    if (m_apronHeightSet)
        return m_apronHeight;
    const StagePlatform *deck = mainDeck();
    return (deck != nullptr) ? deck->height() : 0.0f;
}

bool MonitorProperties::setApronHeight(float metres)
{
    if (!std::isfinite(metres) || metres < 0.0f)
        return false;
    m_apronHeightSet = true;
    m_apronHeight = metres;
    syncApron();
    return true;
}

void MonitorProperties::setApronHeightAuto()
{
    m_apronHeightSet = false;
    syncApron();
}

bool MonitorProperties::syncApron()
{
    BetweenFrames hold(m_inDoc);
    if (m_loadingXml)
        return false;
    const float depth = apronDepth();
    StagePlatform *apron = apronPlatform();
    /* Hidden is only how it looks (board Q155-2): a deck it has had stays,
       so a light stood or mounted on it keeps its height and its mount. It
       is made the first time it is shown, never for a show that never
       showed it; and it goes only when it has no depth (nothing to stand
       on). */
    const bool everShown = m_apronPlatformId != 0xFFFFFFFF;
    if (depth < 0.01f || (!stageMarkVisible(ApronFlag) && !everShown))
    {
        if (apron == nullptr)
            return false;
        removePlatform(apron->id());     // the id is kept, to come back as
        return true;
    }

    const StagePlatform *deck = mainDeck();
    const float unit = gridUnitMetres();
    const float x0 = (deck != nullptr) ? deck->originX() : 0.0f;
    const float width = (deck != nullptr) ? deck->width() : m_gridSize.x() * unit;
    const float height = apronHeight();
    const QColor colour = (deck != nullptr && deck->color().isValid()) ? deck->color() : QColor(70, 74, 84);
    const QColor finish = (deck != nullptr && deck->hasFinish()) ? deck->finish() : QColor();
    const float curve = apronFrontCurve();
    const float y0 = curtainLineY();
    const quint32 onLayer = apronLayerId();

    bool changed = false;
    if (apron == nullptr)
    {
        quint32 id = m_apronPlatformId;
        if (id == 0xFFFFFFFF || m_platforms.contains(id))
            id = nextPlatformId();
        apron = new StagePlatform(id, this);
        m_platforms.insert(id, apron);
        m_apronPlatformId = id;
        apron->setName(tr("Apron"));
        apron->setSolid(false);         // it lies over the deck, not beside it
        apron->setStackable(false);
        changed = true;
    }
    auto differs = [](float a, float b) { return std::fabs(a - b) > 1e-6f; };
    if (differs(apron->originX(), x0) || differs(apron->originY(), y0) || differs(apron->width(), width)
        || differs(apron->depth(), depth) || differs(apron->height(), height)
        || differs(apron->frontCurve(), qMin(curve, qMin(width / 2.0f, depth)))
        || apron->color() != colour || apron->hasFinish() != (finish.isValid())
        || (finish.isValid() && apron->finish() != finish) || apron->layerId() != onLayer
        || differs(apron->rotation(), 0.0f))
    {
        apron->setOriginX(x0);
        apron->setOriginY(y0);
        apron->setWidth(width);
        apron->setDepth(depth);
        apron->setHeight(height);
        apron->setFrontCurve(curve);
        apron->setColor(colour);
        apron->setFinish(finish);       // painted as the deck it extends
        apron->setRotation(0.0f);
        apron->setLayerId(onLayer);
        changed = true;
    }
    const bool locked = layer(onLayer).locked;
    if (apron->locked() != locked)
        apron->setLocked(locked);
    return changed;
}

namespace
{
    const char *stagePieceKind(MonitorProperties::StagePiece piece)
    {
        switch (piece)
        {
            case MonitorProperties::CentrePiece:  return "Centre";
            case MonitorProperties::CurtainPiece: return "Curtain";
            case MonitorProperties::NumberPiece:  return "Number";
            case MonitorProperties::ApronPiece:   return "Apron";
            case MonitorProperties::UpstagePiece: return "Upstage";
        }
        return "";
    }
    QString metresText(float m) { return QString::number(double(m)); }
}

void MonitorProperties::saveStagePieces(QXmlStreamWriter *doc) const
{
    /* Only once used -- a piece shown, moved, set or locked -- so a show
       that never used them saves as it always has. */
    const bool used = m_stageMarks != NoStageMarks || m_curtainLineSet || m_numberLineSet || m_upstageLineSet
                      || !m_apronAuto || m_apronHeightSet || m_stagePieceLocks != 0;
    if (!used)
        return;
    doc->writeStartElement(KXMLQLCMonitorStagePieces);
    /* On no layer. Said as 0, not left out: 0.6 then makes a layer of its own
       for them (0.6.0 took the show's first layer when it was left out). */
    doc->writeAttribute(QStringLiteral("Layer"), QStringLiteral("0"));
    foreach (StagePiece piece, stagePieces())
    {
        /* The upstage line came later: written only once used, so a show
           that has the other pieces saves as it did before it. */
        if (piece == UpstagePiece && !stagePieceVisible(piece) && !stagePieceLocked(piece) && !m_upstageLineSet)
            continue;
        doc->writeStartElement(KXMLQLCMonitorStagePiece);
        doc->writeAttribute(QStringLiteral("Kind"), QString::fromLatin1(stagePieceKind(piece)));
        doc->writeAttribute(QStringLiteral("Visible"), stagePieceVisible(piece) ? "1" : "0");
        if (stagePieceLocked(piece))
            doc->writeAttribute(QStringLiteral("Locked"), QStringLiteral("1"));
        switch (piece)
        {
            case CentrePiece:
            {
                const int parts = stagePieceVisible(piece) ? (m_stageMarks & (CentreMarkFlag | CentreLineFlag))
                                                           : m_centreParts;
                doc->writeAttribute(QStringLiteral("Mark"), (parts & CentreMarkFlag) ? "1" : "0");
                doc->writeAttribute(QStringLiteral("Line"), (parts & CentreLineFlag) ? "1" : "0");
            }
            break;
            case CurtainPiece:
                if (m_curtainLineSet)
                    doc->writeAttribute(QStringLiteral("Y"), metresText(m_curtainLineY));
            break;
            case UpstagePiece:
                // Whole millimetres (docs/design/VENUE_ROLES_DATUM.md section 2.2).
                if (m_upstageLineSet)
                    doc->writeAttribute(QStringLiteral("UpstageLine"),
                                        QString::number(qRound64(double(m_upstageLineY) * 1000.0)));
            break;
            case NumberPiece:
                if (m_numberLineSet)
                    doc->writeAttribute(QStringLiteral("Y"), metresText(m_numberLineY));
            break;
            case ApronPiece:
                doc->writeAttribute(QStringLiteral("Auto"), m_apronAuto ? "1" : "0");
                if (!m_apronAuto)
                {
                    doc->writeAttribute(QStringLiteral("Depth"), metresText(m_apronDepth));
                    doc->writeAttribute(QStringLiteral("FrontCurve"), metresText(m_apronFrontCurve));
                }
                if (m_apronHeightSet)
                    doc->writeAttribute(QStringLiteral("Height"), metresText(m_apronHeight));
                if (m_apronPlatformId != 0xFFFFFFFF)
                    doc->writeAttribute(QStringLiteral("Platform"), QString::number(m_apronPlatformId));
            break;
        }
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void MonitorProperties::loadStagePieces(QXmlStreamReader &root)
{
    int marks = NoStageMarks;
    auto number = [](const QXmlStreamAttributes &a, const QString &name) {
        return QLocale::c().toFloat(a.value(name).toString());
    };
    while (root.readNextStartElement())
    {
        if (root.name() != KXMLQLCMonitorStagePiece)
        {
            root.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes a = root.attributes();
        const QString kind = a.value(QStringLiteral("Kind")).toString();
        const bool visible = a.value(QStringLiteral("Visible")).toString() == QLatin1String("1");
        const bool locked = a.value(QStringLiteral("Locked")).toString() == QLatin1String("1");
        StagePiece piece = CentrePiece;
        bool known = true;
        if (kind == QLatin1String("Centre"))
        {
            piece = CentrePiece;
            int parts = 0;
            if (a.value(QStringLiteral("Mark")).toString() == QLatin1String("1")) parts |= CentreMarkFlag;
            if (a.value(QStringLiteral("Line")).toString() == QLatin1String("1")) parts |= CentreLineFlag;
            m_centreParts = (parts != 0) ? parts : int(CentreMarkFlag);
            if (visible)
                marks |= m_centreParts;
        }
        else if (kind == QLatin1String("Curtain"))
        {
            piece = CurtainPiece;
            if (visible) marks |= CurtainLineFlag;
            if (a.hasAttribute(QStringLiteral("Y"))) setCurtainLineY(number(a, QStringLiteral("Y")));
            else m_curtainLineSet = false;
        }
        else if (kind == QLatin1String("Upstage"))
        {
            piece = UpstagePiece;
            if (visible) marks |= UpstageLineFlag;
            m_upstageLineSet = a.hasAttribute(QStringLiteral("UpstageLine"));
            m_upstageLineY = m_upstageLineSet ? float(a.value(QStringLiteral("UpstageLine")).toLongLong()) / 1000.0f
                                              : 0.0f;
        }
        else if (kind == QLatin1String("Number"))
        {
            piece = NumberPiece;
            if (visible) marks |= NumberLineFlag;
            if (a.hasAttribute(QStringLiteral("Y"))) setNumberLineY(number(a, QStringLiteral("Y")));
            else m_numberLineSet = false;
        }
        else if (kind == QLatin1String("Apron"))
        {
            piece = ApronPiece;
            if (visible) marks |= ApronFlag;
            m_apronAuto = a.value(QStringLiteral("Auto")).toString() != QLatin1String("0");
            if (a.hasAttribute(QStringLiteral("Depth")))
                m_apronDepth = qMax(0.0f, number(a, QStringLiteral("Depth")));
            if (a.hasAttribute(QStringLiteral("FrontCurve")))
                m_apronFrontCurve = qMax(0.0f, number(a, QStringLiteral("FrontCurve")));
            m_apronHeightSet = a.hasAttribute(QStringLiteral("Height"));
            m_apronHeight = m_apronHeightSet ? qMax(0.0f, number(a, QStringLiteral("Height"))) : 0.0f;
            if (a.hasAttribute(QStringLiteral("Platform")))
                m_apronPlatformId = a.value(QStringLiteral("Platform")).toUInt();
        }
        else
            known = false;
        if (known)
            setStagePieceLocked(piece, locked);
        root.skipCurrentElement();
    }
    m_stageMarks = marks;
}

const Scenery *MonitorProperties::curtainLineScenery() const
{
    const float cx = stageCentre().x();
    const Scenery *best = nullptr;
    /* A main drape is the curtain line itself; a proscenium is where it is
       when there is no drape drawn. The most downstage of either kind. */
    foreach (int kind, QList<int>() << Scenery::MainDrape << Scenery::Proscenium)
    {
        foreach (const Scenery *sc, m_sceneries)
        {
            if (sc == nullptr || sc->kind() != kind || sc->outline() != Scenery::SheetOutline
                || !acrossStage(sc->rotation()))
                continue;
            if (std::fabs(sc->originX() - cx) > sc->width() / 2.0f)
                continue;   // not across the centre line
            if (best == nullptr || sc->originY() > best->originY())
                best = sc;
        }
        if (best != nullptr)
            return best;
    }
    return nullptr;
}

float MonitorProperties::autoCurtainLineY() const
{
    if (const Scenery *sc = curtainLineScenery())
        return sc->originY();
    const float apron = (m_gridUnits == Feet) ? 4.0f * 0.3048f : 1.2f;
    return qMax(0.0f, deckFrontY() - apron);
}

float MonitorProperties::curtainLineY() const
{
    return m_curtainLineSet ? m_curtainLineY : autoCurtainLineY();
}

void MonitorProperties::setCurtainLineY(float metres)
{
    if (!std::isfinite(metres))
        return;
    m_curtainLineY = metres;
    m_curtainLineSet = true;
    syncApron();             // the apron starts at it
}

void MonitorProperties::setCurtainLineAuto()
{
    m_curtainLineSet = false;
    syncApron();
}

const Scenery *MonitorProperties::upstageLineScenery() const
{
    const float cx = stageCentre().x();
    auto across = [cx](const Scenery *sc) {
        return sc != nullptr && sc->outline() == Scenery::SheetOutline && acrossStage(sc->rotation())
               && std::fabs(sc->originX() - cx) <= sc->width() / 2.0f;
    };
    /* The most upstage cloth across the centre line: a cyc, a traveler, a
       scrim (+Y is downstage, so the smallest Y). */
    const Scenery *best = nullptr;
    foreach (const Scenery *sc, m_sceneries)
    {
        if (!across(sc) || (sc->kind() != Scenery::Cyclorama && sc->kind() != Scenery::Traveler
                            && sc->kind() != Scenery::Scrim))
            continue;
        if (best == nullptr || sc->originY() < best->originY()
            || (sc->originY() == best->originY() && sc->id() < best->id()))
            best = sc;
    }
    if (best != nullptr)
        return best;
    // Else a back wall across it: the most downstage one (its face is the stage's end).
    foreach (const Scenery *sc, m_sceneries)
    {
        if (!across(sc) || sc->kind() != Scenery::BackWall)
            continue;
        if (best == nullptr || sc->originY() > best->originY())
            best = sc;
    }
    return best;
}

float MonitorProperties::autoUpstageLineY() const
{
    if (const Scenery *sc = upstageLineScenery())
        return sc->kind() == Scenery::BackWall ? sc->originY() + sc->thickness() / 2.0f : sc->originY();
    if (const StagePlatform *deck = mainDeck())
        return deck->originY();
    return 0.0f;
}

QString MonitorProperties::upstageLineSource() const
{
    if (!m_upstageLineSet)
    {
        if (const Scenery *sc = upstageLineScenery())
            return sc->name().isEmpty() ? Scenery::kindName(sc->kind()) : sc->name();
        if (mainDeck() != nullptr)
            return tr("the main deck's upstage edge");
        return tr("the stage grid's upstage edge");
    }
    return tr("the upstage line as set");
}

float MonitorProperties::upstageLineY() const
{
    return m_upstageLineSet ? m_upstageLineY : autoUpstageLineY();
}

void MonitorProperties::setUpstageLineY(float metres)
{
    if (!std::isfinite(metres))
        return;
    // Kept in whole millimetres, as it is saved.
    const float mm = float(qRound64(double(metres) * 1000.0)) / 1000.0f;
    if (m_upstageLineSet && mm == m_upstageLineY)
        return;
    m_upstageLineY = mm;
    m_upstageLineSet = true;
    emit stageLinesChanged(true);
}

void MonitorProperties::setUpstageLineAuto()
{
    if (!m_upstageLineSet)
        return;
    m_upstageLineSet = false;
    emit stageLinesChanged(true);
}

float MonitorProperties::numberLineY() const
{
    return m_numberLineSet ? m_numberLineY : stageFrontY();
}

/** The furthest downstage of the curtain line and the face of any proscenium
 *  across the centre line. */
static float stageFrameY(const MonitorProperties *props)
{
    float y = props->curtainLineY();
    const float cx = props->stageCentre().x();
    foreach (const Scenery *sc, props->sceneries())
        if (sc != nullptr && sc->kind() == Scenery::Proscenium && sc->outline() == Scenery::SheetOutline
            && acrossStage(sc->rotation()) && std::fabs(sc->originX() - cx) <= sc->width() / 2.0f)
            y = qMax(y, sc->originY() + sc->thickness() / 2.0f);
    return y;
}

float MonitorProperties::stageFrontY() const
{
    const float edge = downstageEdgeY(), frame = stageFrameY(this);
    return (edge > frame + 0.01f) ? edge : frame + 0.3048f;
}

float MonitorProperties::stageFloorZ() const
{
    const float cx = stageCentre().x();
    const float edge = downstageEdgeY();
    const QList<StagePlatform *> decks = stageDecks();
    /* A deck under half the stage wide, behind the curtain, is a riser on
       the stage and not the stage itself. */
    if (!decks.isEmpty() && edge <= stageFrameY(this) + 0.01f
        && decks.last()->width() < 0.5f * m_gridSize.x() * float(gridUnitMetres()))
        return platformHeightAt(cx, stageFrontY());
    return platformHeightAt(cx, edge - 0.01f);
}

void MonitorProperties::setNumberLineY(float metres)
{
    if (!std::isfinite(metres))
        return;
    m_numberLineY = metres;
    m_numberLineSet = true;
}

int MonitorProperties::numberLineStride(double unitPixels)
{
    const int strides[] = { 1, 2, 5, 10, 20, 50 };
    for (int st : strides)
        if (st * unitPixels >= 22.0)
            return st;
    return 50;
}

int MonitorProperties::numberLineReach() const
{
    // The grid is counted in units, centred on the centre line.
    return qMax(0, int(std::floor(m_gridSize.x() / 2.0f + 1e-4f)));
}

MonitorProperties::StageOffset MonitorProperties::stageOffset(const QVector3D &world) const
{
    StageOffset o;
    o.fromCurtainLine = stageMarkVisible(CurtainLineFlag) && !stageMarkVisible(NumberLineFlag);
    const float ref = o.fromCurtainLine ? curtainLineY() : numberLineY();
    o.across = world.x() - stageCentre().x();
    o.upstage = ref - world.y();            // +Y is downstage
    o.height = world.z();
    return o;
}

QString MonitorProperties::formatStageOffset(const StageOffset &offset, MeasurementUnits::LengthUnit unit,
                                             OffsetStyle style)
{
    using MU = MeasurementUnits;
    const bool feet = (unit == MU::Feet);
    const bool spoken = (style == SpokenOffset);
    const double per = MU::mmPer(unit) / 1000.0;     // metres in one unit
    /* Rounded to what is written: a tenth of a metre, a centimetre, a
       millimetre or an inch on screen (feet: the inch), a whole unit spoken.
       Zero is what rounds to nothing. */
    const double step = spoken ? 1.0
                               : (feet ? 1.0 / 12.0 : (unit == MU::Metres ? 0.1 : 1.0));
    auto rounded = [per, step](float metres) {
        // A damaged show's place: not a number, or further than is kept.
        const double inUnits = (qIsNaN(metres) ? 0.0 : qBound(-2.0e6, double(metres), 2.0e6)) / per;
        return std::round(std::fabs(inUnits) / step) * step;
    };
    auto number = [feet, spoken, unit](double v) {
        if (spoken)
            return QString::number(qRound(v));
        if (!feet)
            return QString::number(v, 'f', unit == MU::Metres ? 1 : 0);
        const int inches = qRound(v * 12.0);
        return (inches % 12) == 0 ? QStringLiteral("%1'").arg(inches / 12)
                                  : QStringLiteral("%1' %2\"").arg(inches / 12).arg(inches % 12);
    };

    QStringList parts;
    int lastNumber = -1;
    const double across = rounded(offset.across);
    if (across <= 0.0)
        parts << QStringLiteral("CL");
    else
    {
        parts << QStringLiteral("%1 %2").arg(offset.across > 0.0f ? QStringLiteral("SL") : QStringLiteral("SR"),
                                             number(across));
        lastNumber = 0;
    }
    const double up = rounded(offset.upstage);
    if (up <= 0.0)
    {
        if (spoken)
            parts << (offset.fromCurtainLine ? tr("on the curtain line") : tr("on the number line"));
        else
            parts << tr("on line");
    }
    else
    {
        parts << QStringLiteral("%1 %2").arg(offset.upstage > 0.0f ? QStringLiteral("US") : QStringLiteral("DS"),
                                             number(up));
        lastNumber = parts.size() - 1;
    }
    const double high = rounded(offset.height);
    if (high > 0.0 && offset.height > 0.0f)
    {
        parts << (spoken ? tr("%1 up").arg(number(high))
                         : QStringLiteral("↑ %1").arg(number(high)));
        lastNumber = parts.size() - 1;
    }
    // The unit once, after the last number (feet carry their own marks).
    if (!feet && !spoken && lastNumber >= 0)
        parts[lastNumber] += QLatin1Char(' ') + MU::symbol(unit);
    return parts.join(spoken ? QStringLiteral(", ") : QStringLiteral(" · "));
}

double MonitorProperties::roundStageDistance(double metres, MeasurementUnits::LengthUnit unit)
{
    using MU = MeasurementUnits;
    // A tenth of a metre, else one of the unit (feet: the inch).
    const double step = unit == MU::Metres ? 0.1
                      : MU::isImperial(unit) ? 0.0254
                      : MU::mmPer(unit) / 1000.0;
    return std::round(std::fabs(metres) / step) * step;
}

QString MonitorProperties::formatStageDistance(float metres, MeasurementUnits::LengthUnit unit)
{
    return MeasurementUnits::formatLength(roundStageDistance(double(metres), unit) * 1000.0, unit);
}

QString MonitorProperties::formatCurtainLineOffset(float downstage, MeasurementUnits::LengthUnit unit)
{
    // Rounded to what is written.
    if (roundStageDistance(double(downstage), unit) == 0.0)
        return tr("on the curtain line");
    return downstage > 0.0f ? tr("%1 DS of curtain line").arg(formatStageDistance(downstage, unit))
                            : tr("%1 US of curtain line").arg(formatStageDistance(downstage, unit));
}

QList<FocusObservation> MonitorProperties::focusObservationsFor(quint32 fixtureId) const
{
    QList<FocusObservation> out;
    for (const FocusObservation &o : m_focusObservations)
        if (o.fixtureId == fixtureId)
            out << o;
    return out;
}

void MonitorProperties::addFocusObservation(const FocusObservation &o)
{
    if (!o.isValid())
        return;
    m_focusObservations.erase(std::remove_if(m_focusObservations.begin(), m_focusObservations.end(),
                                             [&o](const FocusObservation &k) {
                                                 return k.fixtureId == o.fixtureId && k.targetId == o.targetId;
                                             }),
                              m_focusObservations.end());
    m_focusObservations.append(o);
}

void MonitorProperties::clearFocusObservations(quint32 fixtureId)
{
    if (fixtureId == UINT_MAX)
    {
        m_focusObservations.clear();
        return;
    }
    m_focusObservations.erase(std::remove_if(m_focusObservations.begin(), m_focusObservations.end(),
                                             [fixtureId](const FocusObservation &k) {
                                                 return k.fixtureId == fixtureId;
                                             }),
                              m_focusObservations.end());
}

void MonitorProperties::reset()
{
    m_focusObservations.clear();
    m_blockingSets.clear();
    m_liveBlocking.store(defaultBlocking(), std::memory_order_release);
    m_gridSize = QVector3D(GRID_DEFAULT_WIDTH, GRID_DEFAULT_HEIGHT, GRID_DEFAULT_DEPTH);
    m_gridUnits = Meters;
    m_pointOfView = Undefined;
    m_stageType = StageSimple;
    m_layoutLocked = false;
    m_gridSubdivisions = 1;
    m_snapDivisions = 0;
    m_aimSubjectHeight = 1.4f;
    m_occlusionKinds = BeamOcclusion::defaultKinds();
    m_occlusionMinSize = BeamOcclusion::defaultMinSize();
    m_lightMapHeight = float(LightMap::defaultHeight());
    m_lightMapDarkLux = float(LightMap::defaultDarkLux());
    m_occlusion.clear();
    m_stageOrigin = QPointF(0, 0);
    m_stageMarks = NoStageMarks;
    m_centreParts = CentreMarkFlag;
    m_stagePieceLocks = 0;
    m_oldStageLayerId = defaultLayerId;
    m_itemLocksOwn = true;
    m_apronAuto = true;
    m_apronDepth = 0.0f;
    m_apronFrontCurve = 0.0f;
    m_apronHeightSet = false;
    m_apronHeight = 0.0f;
    m_apronPlatformId = 0xFFFFFFFF;
    m_curtainLineSet = false;
    m_curtainLineY = 0.0f;
    m_upstageLineSet = false;
    m_upstageLineY = 0.0f;
    m_numberLineSet = false;
    m_numberLineY = 0.0f;
    m_targetPositionsVisible = true;
    m_showLabels = true;
    m_labelFields = 1;
    /* Quietly: a load or an undo snapshot sets it again straight after, and
       its setter says so then if it differs. */
    m_autoStageLooks.store(false, std::memory_order_relaxed);
    m_fixtureItems.clear();
    m_genericItems.clear();
    m_commonBackgroundImage = QString();
    for (QObject *o : std::as_const(m_trusses))
        deleteStructure(o);
    m_trusses.clear();
    for (QObject *o : std::as_const(m_platforms))
        deleteStructure(o);
    m_platforms.clear();
    for (QObject *o : std::as_const(m_pipes))
        deleteStructure(o);
    m_pipes.clear();
    for (QObject *o : std::as_const(m_stands))
        deleteStructure(o);
    m_stands.clear();
    for (QObject *o : std::as_const(m_towers))
        deleteStructure(o);
    m_towers.clear();
    for (QObject *o : std::as_const(m_hangers))
        deleteStructure(o);
    m_hangers.clear();
    for (QObject *o : std::as_const(m_sceneries))
        deleteStructure(o);
    m_sceneries.clear();
    Fixture::invalidateGuesses(this);
    for (QObject *o : std::as_const(m_stageTargets))
        deleteStructure(o);
    m_stageTargets.clear();
    m_rigProps.clear();
    m_calibrationBase.clear();
    m_showTurn.clear();
    m_goboSwaps.clear();
    {
        QMutexLocker lock(&m_goboNameMutex);
        m_goboNames.clear();
    }
    {
        QMutexLocker lock(&m_headLayoutMutex);
        m_headLayouts.clear();
    }
    HeadLayoutLibrary::bumpGeneration();        // caches of resolved layouts
    m_layers.clear();
    m_activeLayerId = defaultLayerId;
    m_listOrderDraws = true;
    m_drawOrder.clear();
    ensureDefaultLayer();
    m_groups.clear();
    m_images.clear();
    m_zones.clear();
    m_houseAreas.clear();
    m_cameraViews.clear();
}

/********************************************************************
 * Environment
 ********************************************************************/

void MonitorProperties::setPointOfView(MonitorProperties::PointOfView pov)
{
    if (pov == m_pointOfView)
        return;

    if (m_pointOfView == Undefined)
    {
        QVector3D gSize = gridSize();
        float units = gridUnits() == MonitorProperties::Meters ? 1000.0 : 304.8;

        if (gSize.z() == 0)
        {
            // convert the grid size first
            switch (pov)
            {
                case TopView:
                    setGridSize(QVector3D(gSize.x(), GRID_DEFAULT_HEIGHT, gSize.y()));
                break;
                case RightSideView:
                case LeftSideView:
                    setGridSize(QVector3D(GRID_DEFAULT_WIDTH, gSize.x(), gSize.x()));
                break;
                default:
                break;
            }
        }

        foreach (quint32 fid, fixtureItemsID())
        {
            foreach (quint32 subID, fixtureIDList(fid))
            {
                QVector3D pos = fixturePosition(fid, fixtureHeadIndex(subID), fixtureLinkedIndex(subID));
                QVector3D newPos;

                switch (pov)
                {
                    case TopView:
                    {
                        newPos = QVector3D(pos.x(), 1000, pos.y());
                    }
                    break;
                    case RightSideView:
                    {
                        newPos = QVector3D(0, pos.y(), (gridSize().z() * units) - pos.x());
                    }
                    break;
                    case LeftSideView:
                    {
                        newPos = QVector3D(0, pos.y(), pos.x());
                    }
                    break;
                    default:
                        newPos = QVector3D(pos.x(), (gridSize().y() * units) - pos.y(), 1000);
                    break;
                }
                setFixturePosition(fid, fixtureHeadIndex(subID), fixtureLinkedIndex(subID), newPos);
            }
        }
    }
    m_pointOfView = pov;
}

/********************************************************************
 * Fixture items
 ********************************************************************/

void MonitorProperties::setGoboSwap(quint32 fid, quint32 channel, uchar slotMin,
                                    const QString &image)
{
    BetweenFrames hold(m_inDoc);
    const QPair<quint32, int> key(channel, int(slotMin));
    if (image.isEmpty())
    {
        auto it = m_goboSwaps.find(fid);
        if (it == m_goboSwaps.end())
            return;
        it.value().remove(key);
        if (it.value().isEmpty())
            m_goboSwaps.erase(it);
        return;
    }
    m_goboSwaps[fid].insert(key, image);
}

void MonitorProperties::setGoboName(quint32 fid, quint32 channel, uchar slotMin,
                                    const QString &name)
{
    const QPair<quint32, int> key(channel, int(slotMin));
    const QString n = name.trimmed();
    QMutexLocker lock(&m_goboNameMutex);
    if (n.isEmpty())
    {
        auto it = m_goboNames.find(fid);
        if (it == m_goboNames.end())
            return;
        it.value().remove(key);
        if (it.value().isEmpty())
            m_goboNames.erase(it);
        return;
    }
    m_goboNames[fid].insert(key, n);
}

QString MonitorProperties::goboName(quint32 fid, quint32 channel, uchar slotMin) const
{
    QMutexLocker lock(&m_goboNameMutex);
    auto it = m_goboNames.constFind(fid);
    return it == m_goboNames.constEnd() ? QString() : it.value().value(qMakePair(channel, int(slotMin)));
}

QMap<QPair<quint32, int>, QString> MonitorProperties::goboNames(quint32 fid) const
{
    QMutexLocker lock(&m_goboNameMutex);
    return m_goboNames.value(fid);
}

void MonitorProperties::clearGoboSwaps(quint32 fid)
{
    BetweenFrames hold(m_inDoc);
    m_goboSwaps.remove(fid);
    QMutexLocker lock(&m_goboNameMutex);
    m_goboNames.remove(fid);
}

QString MonitorProperties::goboSwap(quint32 fid, quint32 channel, uchar slotMin) const
{
    return m_goboSwaps.value(fid).value(qMakePair(channel, int(slotMin)));
}

QMap<QPair<quint32, int>, QString> MonitorProperties::goboSwaps(quint32 fid) const
{
    return m_goboSwaps.value(fid);
}

void MonitorProperties::removeFixture(quint32 fid)
{
    BetweenFrames hold(m_inDoc);
    if (m_fixtureItems.contains(fid))
        m_fixtureItems.take(fid);

    /* Drop the rig props with it. Two separate bugs came from keeping them:

       - Leaving a MOUNT behind stranded the fixture -- no item means it
         vanishes from everything driven by fixtureItemsID() (the Layers tree,
         the 2D plot), while the studio editor still listed it on its
         truss/pipe/tower from the rig props alone: visible in one place,
         unreachable in every other.
       - Fixture ids are REUSED (Doc::createFixtureId() hands back any free id),
         so a stale entry is inherited wholesale by the NEXT fixture to take
         that id -- which silently arrives pre-mounted on a structure, at some
         dead fixture's offset and drop height. */
    m_rigProps.remove(fid);
    m_showTurn.remove(fid);
}

void MonitorProperties::removeFixture(quint32 fid, quint16 head, quint16 linked)
{
    BetweenFrames hold(m_inDoc);
    if (m_fixtureItems.contains(fid) == false)
        return;

    // if no sub items are present,
    // the fixture can be removed completely
    if (m_fixtureItems[fid].m_subItems.count() == 0)
    {
        m_fixtureItems.take(fid);
        return;
    }

    quint32 subID = fixtureSubID(head, linked);
    m_fixtureItems[fid].m_subItems.remove(subID);
}

quint32 MonitorProperties::fixtureSubID(quint32 headIndex, quint32 linkedIndex) const
{
    return ((headIndex << 16) | linkedIndex);
}

quint16 MonitorProperties::fixtureHeadIndex(quint32 mapID) const
{
    return (quint16)(mapID >> 16);
}

quint16 MonitorProperties::fixtureLinkedIndex(quint32 mapID) const
{
    return (quint16)(mapID & 0x0000FFFF);
}

bool MonitorProperties::containsItem(quint32 fid, quint16 head, quint16 linked)
{
    if (m_fixtureItems.contains(fid) == false)
        return false;

    if (head == 0 && linked == 0)
        return true;

    quint32 subID = fixtureSubID(head, linked);
    return m_fixtureItems[fid].m_subItems.contains(subID);
}

void MonitorProperties::setFixturePosition(quint32 fid, quint16 head, quint16 linked, QVector3D pos)
{
    BetweenFrames hold(m_inDoc);
    //qDebug() << Q_FUNC_INFO << "X:" << pos.x() << "Y:" << pos.y();
    if (head == 0 && linked == 0)
    {
        QVector3D &at = m_fixtureItems[fid].m_baseItem.m_position;
        if (at == pos)
            return;
        at = pos;
        hold.done();
        emit fixturePositionChanged(fid);
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_position = pos;
    }
}

QVector3D MonitorProperties::fixturePosition(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_position;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_position;
    }
}

void MonitorProperties::setFixtureRotation(quint32 fid, quint16 head, quint16 linked, QVector3D degrees)
{
    BetweenFrames hold(m_inDoc);
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem.m_rotation = degrees;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_rotation = degrees;
    }
}

QVector3D MonitorProperties::fixtureRotation(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_rotation;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_rotation;
    }
}

void MonitorProperties::setFixtureGelColor(quint32 fid, quint16 head, quint16 linked, QColor col)
{
    BetweenFrames hold(m_inDoc);
    //qDebug() << Q_FUNC_INFO << "Gel color:" << col;
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem.m_color = col;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_color = col;
    }
}

QColor MonitorProperties::fixtureGelColor(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_color;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_color;
    }
}

void MonitorProperties::setFixtureUnit(quint32 fid, int unit)
{
    BetweenFrames hold(m_inDoc);
    m_fixtureItems[fid].m_baseItem.m_unit = qMax(0, unit);
}

int MonitorProperties::fixtureUnit(quint32 fid) const
{
    const auto it = m_fixtureItems.constFind(fid);
    return it == m_fixtureItems.constEnd() ? 0 : it->m_baseItem.m_unit;
}

void MonitorProperties::setFixtureChannel(quint32 fid, int channel)
{
    BetweenFrames hold(m_inDoc);
    m_fixtureItems[fid].m_baseItem.m_channel = qMax(0, channel);
}

int MonitorProperties::fixtureChannel(quint32 fid) const
{
    const auto it = m_fixtureItems.constFind(fid);
    return it == m_fixtureItems.constEnd() ? 0 : it->m_baseItem.m_channel;
}

void MonitorProperties::setFixturePurpose(quint32 fid, const QString &purpose)
{
    BetweenFrames hold(m_inDoc);
    m_fixtureItems[fid].m_baseItem.m_purpose = purpose;
}

QString MonitorProperties::fixturePurpose(quint32 fid) const
{
    const auto it = m_fixtureItems.constFind(fid);
    return it == m_fixtureItems.constEnd() ? QString() : it->m_baseItem.m_purpose;
}

void MonitorProperties::setFixtureFixedZoom(quint32 fid, quint16 head, quint16 linked, int degrees)
{
    BetweenFrames hold(m_inDoc);
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem.m_zoom = degrees;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_zoom = degrees;
    }
}

int MonitorProperties::fixtureFixedZoom(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_zoom;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_zoom;
    }
}

void MonitorProperties::setFixtureName(quint32 fid, quint16 head, quint16 linked, QString name)
{
    BetweenFrames hold(m_inDoc);
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem.m_name = name;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_name = name;
    }
}

QString MonitorProperties::fixtureName(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_name;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_name;
    }
}

void MonitorProperties::setFixtureFlags(quint32 fid, quint16 head, quint16 linked, quint32 flags)
{
    BetweenFrames hold(m_inDoc);
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem.m_flags = flags;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID].m_flags = flags;
    }
}

quint32 MonitorProperties::fixtureFlags(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem.m_flags;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID].m_flags;
    }
}

void MonitorProperties::setFixtureLayer(quint32 fid, quint32 layerId)
{
    BetweenFrames hold(m_inDoc);
    m_fixtureItems[fid].m_baseItem.m_layerId = layerId;
}

quint32 MonitorProperties::fixtureLayer(quint32 fid) const
{
    if (!m_fixtureItems.contains(fid))
        return defaultLayerId;
    return m_fixtureItems[fid].m_baseItem.m_layerId;
}

QList<quint32> MonitorProperties::fixturesUnder(quint32 gid) const
{
    QList<quint32> out;
    for (auto it = m_fixtureItems.constBegin(); it != m_fixtureItems.constEnd(); ++it)
        if (groupHolds(gid, it.value().m_baseItem.m_groupId))
            out << it.key();
    return out;
}

MonitorProperties::Placed MonitorProperties::placedIn(const QList<quint32> &fids) const
{
    Placed out;
    for (quint32 fid : fids)
        out.insert(fid, qMakePair(fixtureFrameGroup(fid), fixtureRigPosition(fid)));
    return out;
}

void MonitorProperties::keepPlaces(const Placed &before)
{
    BetweenFrames hold(m_inDoc);
    for (auto it = before.constBegin(); it != before.constEnd(); ++it)
    {
        const quint32 fid = it.key();
        const quint32 frame = fixtureFrameGroup(fid);
        // What it is mounted on places it, whatever group it is in.
        if (frame == it.value().first || fixtureRigProps(fid).isMounted())
            continue;
        const QVector3D at = it.value().second;     // metres
        if (frame != 0)
            m_rigProps[fid].groupLocal = worldToGroupLocal(frame, at);
        else
            m_fixtureItems[fid].m_baseItem.m_position = QVector3D(at.x() * 1000.0f, at.y() * 1000.0f, at.z());
    }
}

void MonitorProperties::setFixtureGroup(quint32 fid, quint32 groupId)
{
    BetweenFrames hold(m_inDoc);
    if (fixtureGroup(fid) == groupId && m_fixtureItems.contains(fid))
        return;
    const Placed before = m_fixtureItems.contains(fid) ? placedIn({ fid }) : Placed();
    m_fixtureItems[fid].m_baseItem.m_groupId = groupId;
    keepPlaces(before);
    hold.done();
    emit stageGroupsChanged();
}

bool MonitorProperties::groupHolds(quint32 gid, quint32 inner) const
{
    QSet<quint32> seen;     // a damaged file's groups can go round
    while (inner != 0 && !seen.contains(inner))
    {
        if (inner == gid)
            return true;
        seen.insert(inner);
        inner = m_groups.value(inner).parentGroupId;
    }
    return false;
}

quint32 MonitorProperties::stageGroupOf(quint32 fid) const
{
    const quint32 own = fixtureGroup(fid);
    const FixtureRigProps rp = fixtureRigProps(fid);
    auto on = [](const auto *feature) { return feature != nullptr ? feature->groupId() : 0u; };
    quint32 host = 0;
    switch (rp.primaryMount())
    {
        case FixtureRigProps::HangerMount:
            // What the hanger itself hangs off.
            if (const Hanger *hg = hanger(rp.hangerId))
                host = hg->parentKind() == Hanger::OnTruss ? on(truss(hg->parentId())) : on(tower(hg->parentId()));
            break;
        case FixtureRigProps::TrussMount: host = on(truss(rp.trussId)); break;
        case FixtureRigProps::PipeMount:  host = on(pipe(rp.pipeId)); break;
        case FixtureRigProps::TowerMount: host = on(tower(rp.towerId)); break;
        case FixtureRigProps::DeckMount:  host = on(platform(rp.deckPlatformId)); break;
        case FixtureRigProps::RiserMount: host = on(platform(rp.riserPlatformId)); break;
        case FixtureRigProps::NoMount: break;
    }
    if (host == 0 || !hasGroup(host) || groupHolds(host, own))
        return own;
    return host;
}

QList<quint32> MonitorProperties::fixturesInStageGroup(quint32 gid) const
{
    QList<quint32> out;
    if (gid == 0 || !hasGroup(gid))
        return out;
    QSet<quint32> all;
    for (auto it = m_fixtureItems.constBegin(); it != m_fixtureItems.constEnd(); ++it)
        all.insert(it.key());
    for (auto it = m_rigProps.constBegin(); it != m_rigProps.constEnd(); ++it)
        all.insert(it.key());
    for (quint32 fid : std::as_const(all))
        if (groupHolds(gid, stageGroupOf(fid)))
            out << fid;
    std::sort(out.begin(), out.end());
    return out;
}

bool MonitorProperties::seenFromFront(const QList<quint32> &fids) const
{
    float y0 = 1e9f, y1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (quint32 fid : fids)
    {
        const QVector3D p = fixtureRigPosition(fid);
        if (p.isNull())
            continue;
        y0 = qMin(y0, p.y()); y1 = qMax(y1, p.y());
        z0 = qMin(z0, p.z()); z1 = qMax(z1, p.z());
    }
    return (z1 - z0) >= (y1 - y0);
}

quint32 MonitorProperties::fixtureGroup(quint32 fid) const
{
    if (!m_fixtureItems.contains(fid))
        return 0;
    return m_fixtureItems[fid].m_baseItem.m_groupId;
}

PreviewItem MonitorProperties::fixtureItem(quint32 fid, quint16 head, quint16 linked) const
{
    if (head == 0 && linked == 0)
    {
        return m_fixtureItems[fid].m_baseItem;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        return m_fixtureItems[fid].m_subItems[subID];
    }
}

void MonitorProperties::setFixtureItem(quint32 fid, quint16 head, quint16 linked, PreviewItem props)
{
    BetweenFrames hold(m_inDoc);
    if (head == 0 && linked == 0)
    {
        m_fixtureItems[fid].m_baseItem = props;
    }
    else
    {
        quint32 subID = fixtureSubID(head, linked);
        m_fixtureItems[fid].m_subItems[subID] = props;
    }
}

QList<quint32> MonitorProperties::fixtureIDList(quint32 fid) const
{
    QList<quint32> list;

    // always add the basic fixture item ID
    list.append(0);

    if (m_fixtureItems.contains(fid) == false)
        return list;

    FixturePreviewItem fxItem = m_fixtureItems[fid];
    list.append(fxItem.m_subItems.keys());

    return list;
}

/********************************************************************
 * Generic items
 ********************************************************************/

QList<quint32> MonitorProperties::genericItemsID()
{
    return m_genericItems.keys();
}

QString MonitorProperties::itemName(quint32 itemID)
{
    if (m_genericItems[itemID].m_name.isEmpty())
    {
        QFileInfo rName(m_genericItems[itemID].m_resource);
        return rName.baseName();
    }

    return m_genericItems[itemID].m_name;
}

void MonitorProperties::setItemName(quint32 itemID, QString name)
{
    m_genericItems[itemID].m_name = name;
}

QString MonitorProperties::itemResource(quint32 itemID)
{
    return m_genericItems[itemID].m_resource;
}

void MonitorProperties::setItemResource(quint32 itemID, QString resource)
{
    m_genericItems[itemID].m_resource = resource;
}

QVector3D MonitorProperties::itemPosition(quint32 itemID)
{
    return m_genericItems[itemID].m_position;
}

void MonitorProperties::setItemPosition(quint32 itemID, QVector3D pos)
{
    m_genericItems[itemID].m_position = pos;
}

QVector3D MonitorProperties::itemRotation(quint32 itemID)
{
    return m_genericItems[itemID].m_rotation;
}

void MonitorProperties::setItemRotation(quint32 itemID, QVector3D rot)
{
    m_genericItems[itemID].m_rotation = rot;
}

QVector3D MonitorProperties::itemScale(quint32 itemID)
{
    if (m_genericItems[itemID].m_scale.isNull())
        return QVector3D(1.0, 1.0, 1.0);

    return m_genericItems[itemID].m_scale;
}

void MonitorProperties::setItemScale(quint32 itemID, QVector3D scale)
{
    m_genericItems[itemID].m_scale = scale;
}

quint32 MonitorProperties::itemFlags(quint32 itemID)
{
    return m_genericItems[itemID].m_flags;
}

void MonitorProperties::setItemFlags(quint32 itemID, quint32 flags)
{
    m_genericItems[itemID].m_flags = flags;
}

/********************************************************************
 * 2D view background
 ********************************************************************/

QString MonitorProperties::customBackground(quint32 fid)
{
    return m_customBackgroundImages.value(fid, QString());
}

/*********************************************************************
 * Layers
 *********************************************************************/

void MonitorProperties::ensureDefaultLayer()
{
    if (m_layers.contains(defaultLayerId))
        return;

    MonitorLayer def;
    def.id      = defaultLayerId;
    def.name    = QStringLiteral("Default");
    def.visible = true;
    def.locked  = false;
    def.order   = 0;
    m_layers.insert(def.id, def);
}

QList<MonitorProperties::MonitorLayer> MonitorProperties::layers() const
{
    QList<MonitorLayer> list = m_layers.values();
    std::sort(list.begin(), list.end(), [](const MonitorLayer &a, const MonitorLayer &b) {
        if (a.order != b.order)
            return a.order < b.order;
        return a.id < b.id;
    });
    return list;
}

MonitorProperties::MonitorLayer MonitorProperties::layer(quint32 id) const
{
    // Unknown ids resolve to Default so items on a deleted layer still render.
    return m_layers.value(id, m_layers.value(defaultLayerId));
}

quint32 MonitorProperties::nextLayerId() const
{
    quint32 id = 1; // 0 is reserved for Default
    while (m_layers.contains(id))
        ++id;
    return id;
}

quint32 MonitorProperties::addLayer(const QString &name)
{
    MonitorLayer l;
    l.id      = nextLayerId();
    l.name    = name;
    l.visible = true;
    l.locked  = false;
    // At the end of the list -- or, where the list's order draws, at the top:
    // a new layer under the decks would hide what is put on it.
    int maxOrder = -1;
    foreach (const MonitorLayer &m, m_layers)
        maxOrder = qMax(maxOrder, m.order);
    l.order = maxOrder + 1;
    m_layers.insert(l.id, l);
    if (m_listOrderDraws)
        setLayersOrder(QList<quint32>() << l.id);
    return l.id;
}

void MonitorProperties::setLayersOrder(const QList<quint32> &ids)
{
    QList<quint32> all;
    foreach (quint32 id, ids)
        if (m_layers.contains(id) && !all.contains(id))
            all << id;
    foreach (const MonitorLayer &l, layers())
        if (!all.contains(l.id))
            all << l.id;
    for (int i = 0; i < all.size(); i++)
        m_layers[all.at(i)].order = i;
}

quint32 MonitorProperties::placementLayerId() const
{
    if (!layer(m_activeLayerId).locked)
        return m_activeLayerId;
    foreach (const MonitorLayer &l, layers())
        if (!l.locked)
            return l.id;
    return m_activeLayerId;
}

void MonitorProperties::removeLayer(quint32 id)
{
    if (id == defaultLayerId)
        return; // Default is permanent
    m_layers.remove(id);
    if (m_activeLayerId == id)
        m_activeLayerId = defaultLayerId;
}

void MonitorProperties::setLayerName(quint32 id, const QString &name)
{
    if (m_layers.contains(id))
        m_layers[id].name = name;
}

void MonitorProperties::setLayerVisible(quint32 id, bool visible)
{
    if (m_layers.contains(id))
        m_layers[id].visible = visible;
}

void MonitorProperties::setLayerLocked(quint32 id, bool locked)
{
    if (m_layers.contains(id))
        m_layers[id].locked = locked;
}

int MonitorProperties::unlockLayer(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    if (!m_layers.contains(id))
        return 0;
    m_layers[id].locked = false;
    int freed = 0;
    QSet<quint32> assemblies;           // each is one thing, unlocked as a whole
    // Whether to unlock this one here: on the layer, locked, and not a part.
    auto takes = [&](quint32 layerId, quint32 groupId, bool locked) {
        if (layerId != id || !locked)
            return false;
        if (const quint32 a = assemblyOf(groupId))
        {
            assemblies.insert(a);
            return false;
        }
        freed++;
        return true;
    };
    foreach (Truss *t, m_trusses)            if (takes(t->layerId(), t->groupId(), t->locked())) t->setLocked(false);
    foreach (StagePlatform *p, m_platforms)
        if (p == apronPlatform())
            { if (p->layerId() == id) p->setLocked(false); }        // its layer's lock, copied onto it
        else if (takes(p->layerId(), p->groupId(), p->locked()))
            p->setLocked(false);
    foreach (Pipe *p, m_pipes)               if (takes(p->layerId(), p->groupId(), p->locked())) p->setLocked(false);
    foreach (Stand *s, m_stands)             if (takes(s->layerId(), s->groupId(), s->locked())) s->setLocked(false);
    foreach (Tower *t, m_towers)             if (takes(t->layerId(), t->groupId(), t->locked())) t->setLocked(false);
    foreach (Scenery *s, m_sceneries)        if (takes(s->layerId(), s->groupId(), s->locked())) s->setLocked(false);
    foreach (StageTarget *t, m_stageTargets) if (takes(t->layerId(), t->groupId(), t->locked())) t->setLocked(false);
    foreach (MonitorImage img, m_images)
        if (takes(img.layerId, img.groupId, img.locked))
        {
            img.locked = false;
            setImage(img);
        }
    foreach (quint32 fid, m_fixtureItems.keys())
        if (takes(fixtureLayer(fid), fixtureGroup(fid), fixtureLocked(fid)))
            setFixtureLocked(fid, false);
    foreach (quint32 a, assemblies)
        setGroupLocked(a, false);
    return freed + int(assemblies.size());
}

void MonitorProperties::setLayerLabels(quint32 id, bool labels)
{
    if (m_layers.contains(id))
        m_layers[id].labels = labels;
}

void MonitorProperties::setLayerOrder(quint32 id, int order)
{
    if (m_layers.contains(id))
        m_layers[id].order = order;
}

/*********************************************************************
 * Groups
 *********************************************************************/

quint32 MonitorProperties::nextGroupId() const
{
    quint32 id = 1; // 0 means "ungrouped"
    while (m_groups.contains(id))
        ++id;
    return id;
}

void MonitorProperties::createGroup(quint32 id, const QString &name,
                                    quint32 layerId, quint32 parentGroupId)
{
    BetweenFrames hold(m_inDoc);
    if (id == 0)
        return;
    MonitorGroup g;
    g.id            = id;
    g.name          = name;
    g.layerId       = layerId;
    g.parentGroupId = parentGroupId;
    m_groups.insert(id, g);
    hold.done();
    emit stageGroupsChanged();
}

void MonitorProperties::ensureGroup(quint32 id, quint32 layerId)
{
    if (id == 0 || m_groups.contains(id))
        return;
    createGroup(id, QStringLiteral("Group %1").arg(id), layerId, 0);
}

void MonitorProperties::removeGroup(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    if (!m_groups.contains(id))
        return;
    const Placed before = m_groups.value(id).hasFrame ? placedIn(fixturesUnder(id)) : Placed();
    m_groups.remove(id);
    keepPlaces(before);
    hold.done();
    emit stageGroupsChanged();
}

void MonitorProperties::setGroupName(quint32 id, const QString &name)
{
    BetweenFrames hold(m_inDoc);
    if (!m_groups.contains(id) || m_groups.value(id).name == name)
        return;
    m_groups[id].name = name;
    hold.done();
    emit stageGroupsChanged();
}

void MonitorProperties::setGroupLayer(quint32 id, quint32 layerId)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
        m_groups[id].layerId = layerId;
}

void MonitorProperties::setGroupParent(quint32 id, quint32 parentGroupId)
{
    BetweenFrames hold(m_inDoc);
    if (!m_groups.contains(id) || m_groups.value(id).parentGroupId == parentGroupId)
        return;
    const Placed before = placedIn(fixturesUnder(id));
    m_groups[id].parentGroupId = parentGroupId;
    keepPlaces(before);
    hold.done();
    emit stageGroupsChanged();
}

void MonitorProperties::setGroupAnchor(quint32 id, const QString &kind, quint32 anchorId)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
    {
        m_groups[id].anchorKind = kind;
        m_groups[id].anchorId   = anchorId;
    }
}

QList<MonitorProperties::MonitorGroup> MonitorProperties::childGroups(quint32 parentGroupId) const
{
    QList<MonitorGroup> out;
    foreach (const MonitorGroup &g, m_groups)
        if (g.parentGroupId == parentGroupId)
            out << g;
    return out;
}

void MonitorProperties::setGroupAssembly(quint32 gid, bool on)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(gid))
        m_groups[gid].assembly = on;
}

quint32 MonitorProperties::assemblyOf(quint32 gid) const
{
    int guard = 0;
    while (gid != 0 && m_groups.contains(gid) && guard++ < 64)
    {
        const MonitorGroup &g = m_groups[gid];
        if (g.assembly)
            return gid;
        gid = g.parentGroupId;
    }
    return 0;
}

bool MonitorProperties::groupIsIn(quint32 gid, quint32 top) const
{
    int guard = 0;   // cycle safety
    while (gid != 0 && top != 0 && guard++ < 64)
    {
        if (gid == top)
            return true;
        if (!m_groups.contains(gid))
            return false;
        gid = m_groups[gid].parentGroupId;
    }
    return false;
}

void MonitorProperties::setGroupLocked(quint32 gid, bool locked)
{
    if (!m_groups.contains(gid))
        return;
    foreach (Truss *t, m_trusses)            if (groupIsIn(t->groupId(), gid)) t->setLocked(locked);
    foreach (StagePlatform *p, m_platforms)  if (groupIsIn(p->groupId(), gid)) p->setLocked(locked);
    foreach (Pipe *p, m_pipes)               if (groupIsIn(p->groupId(), gid)) p->setLocked(locked);
    foreach (Stand *s, m_stands)             if (groupIsIn(s->groupId(), gid)) s->setLocked(locked);
    foreach (Tower *t, m_towers)             if (groupIsIn(t->groupId(), gid)) t->setLocked(locked);
    foreach (Scenery *s, m_sceneries)        if (groupIsIn(s->groupId(), gid)) s->setLocked(locked);
    foreach (StageTarget *t, m_stageTargets) if (groupIsIn(t->groupId(), gid)) t->setLocked(locked);
    foreach (MonitorImage img, m_images)
        if (img.locked != locked && groupIsIn(img.groupId, gid))
        {
            img.locked = locked;
            setImage(img);
        }
    foreach (quint32 fid, m_fixtureItems.keys())
        if (groupIsIn(fixtureGroup(fid), gid))
            setFixtureLocked(fid, locked);
}

QString MonitorProperties::groupContents(quint32 gid)
{
    if (!m_groups.contains(gid))
        return QString();
    QSet<quint32> fountains;            // each is one thing: not its base and walls
    foreach (const StagePlatform *p, m_platforms)
        if (groupIsIn(p->groupId(), gid))
        {
            const Fountain::Parts f = Fountain::ofBase(this, p->id());
            if (f.isValid())
                fountains.insert(f.groupId);
        }
    QSet<QString> kinds;
    auto found = [&](quint32 itemGroup, const QString &kind) {
        if (!groupIsIn(itemGroup, gid))
            return;
        for (quint32 g : fountains)
            if (groupIsIn(itemGroup, g))
            {
                kinds.insert(QStringLiteral("fountain"));
                return;
            }
        kinds.insert(kind);
    };
    const QString tower = QStringLiteral("tower"), boom = QStringLiteral("boom"),
                  truss = QStringLiteral("truss"), other = QStringLiteral("other");
    foreach (const Truss *t, m_trusses)
        if (t->parentTrussId() == Truss::invalidId())
            found(t->groupId(), t->type() == Truss::Vertical ? tower : truss);
    foreach (const Tower *t, m_towers)             found(t->groupId(), tower);
    foreach (const Stand *s, m_stands)             found(s->groupId(), boom);
    foreach (const Pipe *p, m_pipes)
        if (p->isVertical())
            found(p->groupId(), boom);
        else if (p->parentPipeId() == Pipe::invalidId() && p->parentTrussId() == Truss::invalidId())
            found(p->groupId(), other);
    foreach (const StagePlatform *p, m_platforms)  found(p->groupId(), QStringLiteral("platform"));
    foreach (const Scenery *s, m_sceneries)        found(s->groupId(), QStringLiteral("scenery"));
    foreach (const StageTarget *t, m_stageTargets) found(t->groupId(), other);
    foreach (const MonitorImage &img, m_images)    found(img.groupId, other);
    const QString only = kinds.size() == 1 ? *kinds.constBegin() : QString();
    return only == other ? QString() : only;
}

MonitorProperties::GroupLocks MonitorProperties::groupLocks(quint32 gid) const
{
    GroupLocks out;
    if (!m_groups.contains(gid))
        return out;
    // An assembly's parts are the one thing they make: locked when all are.
    QHash<quint32, bool> assemblies;
    auto count = [&](quint32 itemGroup, bool locked) {
        if (!groupIsIn(itemGroup, gid))
            return;
        if (const quint32 a = assemblyOf(itemGroup))
        {
            assemblies.insert(a, assemblies.value(a, true) && locked);
            return;
        }
        out.total++;
        out.locked += locked ? 1 : 0;
    };
    foreach (const Truss *t, m_trusses)            count(t->groupId(), t->locked());
    foreach (const StagePlatform *p, m_platforms)  count(p->groupId(), p->locked());
    foreach (const Pipe *p, m_pipes)               count(p->groupId(), p->locked());
    foreach (const Stand *s, m_stands)             count(s->groupId(), s->locked());
    foreach (const Tower *t, m_towers)             count(t->groupId(), t->locked());
    foreach (const Scenery *s, m_sceneries)        count(s->groupId(), s->locked());
    foreach (const StageTarget *t, m_stageTargets) count(t->groupId(), t->locked());
    foreach (const MonitorImage &img, m_images)    count(img.groupId, img.locked);
    foreach (quint32 fid, m_fixtureItems.keys())
        if (!m_rigProps.value(fid).isMounted())
            count(fixtureGroup(fid), fixtureLocked(fid));
    out.total += assemblies.size();
    foreach (bool held, assemblies)
        out.locked += held ? 1 : 0;
    return out;
}

void MonitorProperties::setFixtureLocked(quint32 fid, bool locked)
{
    BetweenFrames hold(m_inDoc);
    if (fixtureLocked(fid) == locked || m_rigProps.value(fid).isMounted())
        return;
    m_rigProps[fid].locked = locked;
}

bool MonitorProperties::fixtureLocked(quint32 fid) const
{
    const FixtureRigProps rp = m_rigProps.value(fid);
    return rp.locked && !rp.isMounted();
}

void MonitorProperties::setGroupHasFrame(quint32 id, bool on)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
        m_groups[id].hasFrame = on;
}

void MonitorProperties::setGroupFrame(quint32 id, const QVector3D &origin, float rotationDeg)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
    {
        m_groups[id].origin   = origin;
        m_groups[id].rotation = rotationDeg;
    }
}

void MonitorProperties::setGroupOrigin(quint32 id, const QVector3D &origin)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
        m_groups[id].origin = origin;
}

void MonitorProperties::setGroupRotation(quint32 id, float rotationDeg)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
        m_groups[id].rotation = rotationDeg;
}

void MonitorProperties::setGroupBinding(quint32 id, quint32 fxGroupId, float pitchX, float pitchY)
{
    BetweenFrames hold(m_inDoc);
    if (m_groups.contains(id))
    {
        m_groups[id].boundFxGroup = fxGroupId;
        m_groups[id].pitchX = pitchX;
        m_groups[id].pitchY = pitchY;
    }
}

quint32 MonitorProperties::fixtureFrameGroup(quint32 fid) const
{
    if (!m_fixtureItems.contains(fid))
        return 0;
    quint32 gid = m_fixtureItems[fid].m_baseItem.m_groupId;
    int guard = 0;   // cycle safety
    while (gid != 0 && m_groups.contains(gid) && guard++ < 64)
    {
        const MonitorGroup &g = m_groups[gid];
        if (g.hasFrame)
            return gid;
        gid = g.parentGroupId;
    }
    return 0;
}

QVector3D MonitorProperties::groupLocalToWorld(quint32 groupId, const QVector3D &local) const
{
    if (!m_groups.contains(groupId))
        return local;
    const MonitorGroup &g = m_groups[groupId];
    const float r = qDegreesToRadians(g.rotation);
    const float c = qCos(r), s = qSin(r);
    return QVector3D(g.origin.x() + local.x() * c - local.y() * s,
                     g.origin.y() + local.x() * s + local.y() * c,
                     g.origin.z() + local.z());
}

QVector3D MonitorProperties::worldToGroupLocal(quint32 groupId, const QVector3D &world) const
{
    if (!m_groups.contains(groupId))
        return world;
    const MonitorGroup &g = m_groups[groupId];
    const float r = qDegreesToRadians(g.rotation);
    const float c = qCos(r), s = qSin(r);
    const float dx = world.x() - g.origin.x();
    const float dy = world.y() - g.origin.y();
    return QVector3D(dx * c + dy * s,
                     -dx * s + dy * c,
                     world.z() - g.origin.z());
}

/*********************************************************************
 * Trusses
 *********************************************************************/

quint32 MonitorProperties::nextTrussId() const
{
    quint32 id = 0;
    while (m_trusses.contains(id))
        ++id;
    return id;
}

Truss *MonitorProperties::addTruss()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextTrussId();
    Truss *t = new Truss(id, this);
    m_trusses.insert(id, t);
    return t;
}

// Unit stage-space vector pointing OUT of a truss face.
//
// Stage convention, as the app actually behaves: +X = stage LEFT, +Y = downstage
// (toward the audience), +Z = up. Confirmed against real shows -- in
// stage-structures-demo.qxw the "SR Tower" is at X=0.21 and the "SL Tower" at
// X=11.61 -- and it is what puts the plot in the standard ground-plan
// orientation (audience at the bottom, upstage at the top, stage right on the
// viewer's left).
//
// KNOWN INCONSISTENCY, left alone deliberately: the two X cases below are
// therefore named backwards -- FaceStageRight returns +X, which is stage LEFT.
// Correcting the mapping would MOVE every bar already placed via those faces
// when its workspace is reloaded, so it is a deliberate call not to silently
// change saved shows. Fix it only alongside a migration.
static QVector3D barFaceVector(int face)
{
    switch (face)
    {
        case Truss::FaceTop:        return QVector3D(0, 0,  1);
        case Truss::FaceDownstage:  return QVector3D(0,  1, 0);
        case Truss::FaceUpstage:    return QVector3D(0, -1, 0);
        case Truss::FaceStageRight: return QVector3D( 1, 0, 0);   // see above: actually stage LEFT
        case Truss::FaceStageLeft:  return QVector3D(-1, 0, 0);   // see above: actually stage RIGHT
        case Truss::FaceBottom:
        default:                    return QVector3D(0, 0, -1);
    }
}

void MonitorProperties::recomputeAnchoredFrames()
{
    BetweenFrames hold(m_inDoc);
    // A studio group anchored to a platform is SLAVED to it: its local frame
    // origin tracks the platform's reference corner (upstage-left) and turns
    // with it, so the frame's axes are the platform's own. The origin Z is the platform's BASE
    // — the floor, or the deck of a platform it's stacked on — so members stored
    // in group-local metres follow the platform in height as well as plan when it
    // moves/resizes/stacks, and the group's Front plane IS the riser face. Call
    // after any platform move and once after load.
    for (auto it = m_groups.begin(); it != m_groups.end(); ++it)
    {
        MonitorGroup &g = it.value();
        if (!g.hasFrame || g.anchorKind != QStringLiteral("platform"))
            continue;
        const StagePlatform *pl = m_platforms.value(g.anchorId, nullptr);
        if (pl == nullptr)
            continue;
        const QPointF corner = pl->toWorld(QPointF(double(pl->originX()), double(pl->originY())));
        g.origin   = QVector3D(float(corner.x()), float(corner.y()), platformBaseZ(pl->id()));
        g.rotation = pl->rotation();
    }
}

void MonitorProperties::turnFixtureFacing(quint32 fid, float deltaDeg)
{
    if (deltaDeg == 0.0f)
        return;
    FixtureRigProps rp = fixtureRigProps(fid);
    double y = std::fmod(double(rp.studioYaw + deltaDeg), 360.0);
    if (y > 180.0) y -= 360.0;
    if (y <= -180.0) y += 360.0;
    rp.studioYaw = (qAbs(y) < 1e-4) ? 0.0f : float(y);
    double pz = std::fmod(double(rp.panZeroDir + deltaDeg), 360.0);
    if (pz < 0.0) pz += 360.0;
    rp.panZeroDir = float(pz);
    setFixtureRigProps(fid, rp);
}

void MonitorProperties::turnPlatform(quint32 id, float deg)
{
    BetweenFrames hold(m_inDoc);
    StagePlatform *pl = m_platforms.value(id, nullptr);
    if (pl == nullptr)
        return;
    const float before = pl->rotation();
    pl->setRotation(deg);
    const float delta = pl->rotation() - before;
    if (delta == 0.0f)
        return;
    const QPointF c = pl->centre();
    const double r = qDegreesToRadians(double(delta));
    const double cs = qCos(r), sn = qSin(r);

    QList<quint32> fids = m_rigProps.keys();
    foreach (quint32 fid, fids)
    {
        const FixtureRigProps rp = m_rigProps.value(fid);
        bool turns = (rp.riserPlatformId == id);
        if (rp.deckPlatformId == id && m_fixtureItems.contains(fid))
        {
            // Standing on the deck: round its centre (the stored position is mm).
            QVector3D &p = m_fixtureItems[fid].m_baseItem.m_position;
            const double dx = double(p.x()) / 1000.0 - c.x(), dy = double(p.y()) / 1000.0 - c.y();
            p.setX(float((c.x() + dx * cs - dy * sn) * 1000.0));
            p.setY(float((c.y() + dx * sn + dy * cs) * 1000.0));
            turns = true;
        }
        const quint32 fg = fixtureFrameGroup(fid);
        if (fg != 0 && m_groups.value(fg).anchorKind == QStringLiteral("platform")
            && m_groups.value(fg).anchorId == id)
            turns = true;
        if (turns)
            turnFixtureFacing(fid, delta);
    }
    recomputeAnchoredFrames();
}

void MonitorProperties::turnTower(quint32 id, float deg)
{
    Tower *tw = m_towers.value(id, nullptr);
    if (tw == nullptr)
        return;
    const float before = tw->rotation();
    tw->setRotation(deg);
    const float delta = tw->rotation() - before;
    if (delta == 0.0f)
        return;
    QList<quint32> fids = m_rigProps.keys();
    foreach (quint32 fid, fids)
        if (m_rigProps.value(fid).towerId == id)
            turnFixtureFacing(fid, delta);
    // A hanger's angle runs the other way round (0 downstage, 90 stage left).
    foreach (Hanger *h, hangersOn(Hanger::OnTower, id))
        h->setAngle(h->angle() - delta);
    recomputeHangers();
}

void MonitorProperties::recomputeChildTrusses()
{
    // Derive each bar's full world geometry (origin/direction/type) from its
    // truss-LOCAL mount params: Along (parentOffset) · Face · Stand-off · Run.
    // A few passes let a bar-on-a-bar settle; the cap guards accidental cycles.
    for (int pass = 0; pass < 4; ++pass)
    {
        bool changed = false;
        foreach (Truss *t, m_trusses)
        {
            if (!t->isChildBar())
                continue;
            Truss *parent = m_trusses.value(t->parentTrussId(), nullptr);
            if (parent == nullptr || parent == t)
                continue;

            const QVector3D attach = parent->positionAt(t->parentOffset());
            const QVector3D faceN  = barFaceVector(t->barFace());
            const float half = parent->width() * 0.5f;
            const QVector3D base = attach + faceN * (half + t->barStandoff());

            QVector3D newOrigin;
            Truss::TrussType newType;
            QPointF newDir = parent->direction();

            if (t->barRun() == Truss::RunDrop)
            {
                // Hangs straight down from the attach face (child Vertical goes
                // downward — see Truss::positionAt).
                newType   = Truss::Vertical;
                newOrigin = base;
            }
            else
            {
                newType = Truss::Horizontal;
                if (t->barRun() == Truss::RunAcross)
                {
                    // A crossbar runs perpendicular to BOTH the truss axis and the
                    // mount face — i.e. across the face horizontally. On a tower's
                    // downstage face that's stage-left↔right (X), not toward the
                    // audience. cross = trussAxis × faceNormal.
                    const QVector3D trussAxis = (parent->type() == Truss::Vertical)
                        ? QVector3D(0, 0, 1)
                        : QVector3D(parent->direction().x(), parent->direction().y(), 0);
                    const QVector3D c = QVector3D::crossProduct(trussAxis, faceN);
                    if (!qFuzzyIsNull(c.x()) || !qFuzzyIsNull(c.y()))
                        newDir = QPointF(c.x(), c.y());
                    else
                        newDir = QPointF(-parent->direction().y(), parent->direction().x());
                }
                // else RunAlong → parallel to the parent (newDir already set).
                const double dl = std::hypot(newDir.x(), newDir.y());
                if (dl > 0.0) newDir /= dl;
                // Centre the bar on the attach point along its run, then apply the
                // cross-shift (slides the bar left/right so the truss meets it
                // off-centre).
                const QVector3D runVec(float(newDir.x()), float(newDir.y()), 0.0f);
                newOrigin = base - runVec * (t->length() * 0.5f - t->barCrossShift());
            }

            if (newOrigin != t->origin() || newType != t->type()
                || newDir != t->direction())
            {
                t->setOrigin(newOrigin);
                t->setType(newType);
                t->setDirection(newDir);
                changed = true;
            }
        }
        if (!changed)
            break;
    }
    // Stands first (they set a stand-mounted boom's base), then pipe anchors
    // (truss-hung + bars-on-pipes, which derive from a parent whose base the
    // above passes have already resolved).
    recomputeStandMounts();
    recomputePipeAnchors();
    recomputeHangers();         // on trusses that the passes above just placed
}

void MonitorProperties::recomputePipeAnchors()
{
    foreach (Pipe *b, m_pipes)
    {
        if (!b->isTrussHung())
            continue;
        Truss *t = m_trusses.value(b->parentTrussId(), nullptr);
        if (t == nullptr)
            continue;
        // Pipe TOP sits at the truss point; the base (bottom) hangs below it by
        // the pipe height. A truss-hung pipe has no stand.
        const QVector3D p = t->positionAt(b->trussOffset());
        b->setOriginX(p.x());
        b->setOriginY(p.y());
        b->setBaseZ(qMax(0.0f, p.z() - b->height()));
        b->setBaseRadius(0.0f);
    }

    // Bars/crossbars hung on another pipe (e.g. a horizontal crossbar on a
    // vertical boom). Separate pass so the parent's base — possibly itself
    // stand-mounted or truss-hung above — is already resolved.
    foreach (Pipe *b, m_pipes)
    {
        if (!b->isBarOnPipe())
            continue;
        Pipe *parent = m_pipes.value(b->parentPipeId(), nullptr);
        if (parent == nullptr || parent == b)
            continue;
        QVector3D p = parent->positionAt(b->parentPipeOffset());
        /* Perpendicular to the crossbar's OWN run (rotates with its
         * runAngle), not the parent's -- so it steps sideways clear of the
         * parent's own point rather than exactly on top of it. Zero
         * standoff (the historical default) leaves p unchanged, which is
         * why a fresh crossbar used to be exactly coincident with its boom
         * in Top view (docs/dev/WORKFLOW-SUBTLETIES.md #14) -- the same reason a
         * Truss bar has barStandoff. */
        if (b->crossbarStandoff() != 0.0f)
        {
            const double rad = qDegreesToRadians(double(b->runAngle()));
            p.setX(p.x() - float(qSin(rad)) * b->crossbarStandoff());
            p.setY(p.y() + float(qCos(rad)) * b->crossbarStandoff());
        }
        b->setOriginX(p.x());
        b->setOriginY(p.y());
        b->setBaseZ(p.z());
        b->setBaseRadius(0.0f);   // the parent pipe carries it
    }
}

void MonitorProperties::removeTruss(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    // The group the truss anchored (its bound fixtures live here).
    quint32 gid = 0;
    if (Truss *t = m_trusses.value(id, nullptr))
        gid = t->groupId();

    // Un-assign any fixtures that were on this truss.
    for (auto it = m_rigProps.begin(); it != m_rigProps.end(); ++it)
        if (it->trussId == id)
            it->trussId = Truss::invalidId();
    // Its hangers go with it (what hung on them stays, unmounted).
    foreach (Hanger *h, hangersOn(Hanger::OnTruss, id))
        removeHanger(h->id());

    // Detach any child bars hung on this truss — they become free trusses in
    // place (their last derived origin is kept).
    foreach (Truss *t, m_trusses)
        if (t->parentTrussId() == id)
        {
            t->setParentTrussId(Truss::invalidId());
            t->setParentOffset(0.0f);
            t->setBarStandoff(0.0f);
        }

    // Deleting the truss out from under its fixtures also DISASSOCIATES them
    // from its group — otherwise they'd be left orphaned in a phantom folder
    // whose anchor (the truss) no longer exists. Pull every member out and, if
    // that group was dedicated to this truss, drop the group itself.
    if (gid != 0)
    {
        for (auto it = m_fixtureItems.begin(); it != m_fixtureItems.end(); ++it)
            if (it->m_baseItem.m_groupId == gid)
                it->m_baseItem.m_groupId = 0;
        const MonitorGroup g = m_groups.value(gid);
        if (g.anchorKind == QStringLiteral("truss") && g.anchorId == id)
            m_groups.remove(gid);
    }

    Truss *gone = m_trusses.take(id);
    hold.done();
    deleteStructure(gone);
}

/*********************************************************************
 * Stage platforms
 *********************************************************************/

quint32 MonitorProperties::nextPlatformId() const
{
    quint32 id = 0;
    // The apron's id stays its own while it is hidden.
    while (m_platforms.contains(id) || id == m_apronPlatformId)
        ++id;
    return id;
}

StagePlatform *MonitorProperties::addPlatform()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextPlatformId();
    StagePlatform *p = new StagePlatform(id, this);
    m_platforms.insert(id, p);
    return p;
}

void MonitorProperties::removePlatform(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    // Un-mount any fixtures that were rigged on this riser (face or deck).
    for (auto it = m_rigProps.begin(); it != m_rigProps.end(); ++it)
    {
        if (it->riserPlatformId == id)
            it->riserPlatformId = FixtureRigProps::invalidPlatformId();
        if (it->deckPlatformId == id)
            it->deckPlatformId = FixtureRigProps::invalidPlatformId();
    }

    // A studio frame group anchored to this platform (e.g. a step block's LED
    // strips) would be orphaned once the platform is gone — pull every member out
    // and drop the group, so those fixtures detach cleanly in place (mirrors
    // removeTruss).
    for (auto git = m_groups.begin(); git != m_groups.end(); )
    {
        if (git->anchorKind == QStringLiteral("platform") && git->anchorId == id)
        {
            const quint32 gid = git.key();
            for (auto it = m_fixtureItems.begin(); it != m_fixtureItems.end(); ++it)
                if (it->m_baseItem.m_groupId == gid)
                    it->m_baseItem.m_groupId = 0;
            git = m_groups.erase(git);
        }
        else
        {
            ++git;
        }
    }

    StagePlatform *gone = m_platforms.take(id);
    hold.done();
    deleteStructure(gone);
}

quint32 MonitorProperties::nextPipeId() const
{
    quint32 id = 0;
    while (m_pipes.contains(id))
        ++id;
    return id;
}

Pipe *MonitorProperties::addPipe()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextPipeId();
    Pipe *b = new Pipe(id, this);
    m_pipes.insert(id, b);
    return b;
}

void MonitorProperties::removePipe(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    // Un-mount any fixtures that were rigged on this pipe.
    for (auto it = m_rigProps.begin(); it != m_rigProps.end(); ++it)
        if (it->pipeId == id)
            it->pipeId = UINT_MAX;

    // Detach any crossbars hung on this pipe — they stay put as free bars.
    foreach (Pipe *p, m_pipes)
        if (p->parentPipeId() == id)
            p->setParentPipeId(Pipe::invalidId());

    Pipe *gone = m_pipes.take(id);
    hold.done();
    deleteStructure(gone);
}

quint32 MonitorProperties::nextStandId() const
{
    quint32 id = 0;
    while (m_stands.contains(id))
        ++id;
    return id;
}

int MonitorProperties::migrateLegacyLocks(PowerDistribution *pd, NetworkTopology *nt)
{
    /* A group's own lock (saved by 0.6) goes to what is in it -- last, once
       the locks that only repeated a layer's have been cleared below. */
    auto groupLocksToMembers = qScopeGuard([this]() {
        foreach (quint32 gid, m_groups.keys())
            if (m_groups.value(gid).locked)
            {
                m_groups[gid].locked = false;
                setGroupLocked(gid, true);
            }
    });
    if (m_itemLocksOwn)
        return 0;
    m_itemLocksOwn = true;

    /* Saved while an object's own flag only mirrored its layer: a lock that
       repeats a locked layer is that layer's, not the object's. Cleared, so
       unlocking the layer frees it as it did when the show was saved. */
    auto mirrored = [this](bool locked, quint32 layerId) {
        return locked && layer(layerId).locked;
    };
    foreach (Truss *t, m_trusses)            if (mirrored(t->locked(), t->layerId())) t->setLocked(false);
    foreach (StagePlatform *p, m_platforms)  if (mirrored(p->locked(), p->layerId())) p->setLocked(false);
    foreach (Pipe *p, m_pipes)               if (mirrored(p->locked(), p->layerId())) p->setLocked(false);
    foreach (Stand *s, m_stands)             if (mirrored(s->locked(), s->layerId())) s->setLocked(false);
    foreach (Tower *t, m_towers)             if (mirrored(t->locked(), t->layerId())) t->setLocked(false);
    foreach (StageTarget *t, m_stageTargets) if (mirrored(t->locked(), t->layerId())) t->setLocked(false);
    foreach (Scenery *s, m_sceneries)        if (mirrored(s->locked(), s->layerId())) s->setLocked(false);
    foreach (MonitorImage img, m_images)
        if (mirrored(img.locked, img.layerId))
        {
            img.locked = false;
            setImage(img);
        }
    if (pd != nullptr)
        for (int i = 0; i < pd->sources().size(); ++i)
            if (mirrored(pd->sources().at(i).locked, pd->sources().at(i).layerId))
                pd->sources()[i].locked = false;
    if (nt != nullptr)
        for (int i = 0; i < nt->nodes().size(); ++i)
            if (mirrored(nt->nodes().at(i).locked, nt->nodes().at(i).layerId))
                nt->nodes()[i].locked = false;

    /* The layer the old load made for objects locked on their own. */
    quint32 L = defaultLayerId;
    bool found = false;
    foreach (const MonitorLayer &l, layers())
        if (l.id != defaultLayerId && l.name == QStringLiteral("Locked"))
        {
            L = l.id;
            found = true;
            break;
        }
    if (!found)
        return 0;

    // Whatever it held keeps that hold, as its own lock.
    const bool held = layer(L).locked;
    if (held)
    {
        foreach (Truss *t, m_trusses)            if (t->layerId() == L) t->setLocked(true);
        foreach (StagePlatform *p, m_platforms)  if (p->layerId() == L) p->setLocked(true);
        foreach (Pipe *p, m_pipes)               if (p->layerId() == L) p->setLocked(true);
        foreach (Stand *s, m_stands)             if (s->layerId() == L) s->setLocked(true);
        foreach (Tower *t, m_towers)             if (t->layerId() == L) t->setLocked(true);
        foreach (StageTarget *t, m_stageTargets) if (t->layerId() == L) t->setLocked(true);
        foreach (Scenery *s, m_sceneries)        if (s->layerId() == L) s->setLocked(true);
        foreach (MonitorImage img, m_images)
            if (img.layerId == L && !img.locked)
            {
                img.locked = true;
                setImage(img);
            }
        if (pd != nullptr)
            for (int i = 0; i < pd->sources().size(); ++i)
                if (pd->sources().at(i).layerId == L)
                    pd->sources()[i].locked = true;
        if (nt != nullptr)
            for (int i = 0; i < nt->nodes().size(); ++i)
                if (nt->nodes().at(i).layerId == L)
                    nt->nodes()[i].locked = true;
        setLayerLocked(L, false);
    }

    /* Where each one came from, where the show still says: the old load
       moved the object alone, so its folder, what it is mounted on and what
       is mounted on it stayed on the layer it was on. Unknown stays put. */
    auto groupLayer = [this, L](quint32 gid) -> quint32 {
        if (gid != 0 && m_groups.contains(gid) && m_groups.value(gid).layerId != L
            && m_layers.contains(m_groups.value(gid).layerId))
            return m_groups.value(gid).layerId;
        return L;
    };
    auto fixturesLayer = [this, L](const std::function<bool(const FixtureRigProps &)> &on) -> quint32 {
        for (auto it = m_rigProps.constBegin(); it != m_rigProps.constEnd(); ++it)
        {
            if (!on(it.value()) || !m_fixtureItems.contains(it.key()))
                continue;
            const quint32 fl = fixtureLayer(it.key());
            if (fl != L && m_layers.contains(fl))
                return fl;
        }
        return L;
    };
    auto layerOfTruss = [this](quint32 id) { return m_trusses.contains(id) ? m_trusses.value(id)->layerId() : UINT_MAX; };
    int moved = 0;
    /* A structure shown as its folder ("T-2 · on truss") whose folder is on
       "Locked" too: the folder and all in it go with the structure. */
    std::function<void(quint32, quint32)> carryGroup = [&](quint32 gid, quint32 to) {
        if (!m_groups.contains(gid) || m_groups.value(gid).layerId != L)
            return;
        m_groups[gid].layerId = to;
        foreach (Truss *t, m_trusses)            if (t->groupId() == gid && t->layerId() == L) { t->setLayerId(to); moved++; }
        foreach (StagePlatform *p, m_platforms)  if (p->groupId() == gid && p->layerId() == L) { p->setLayerId(to); moved++; }
        foreach (Pipe *p, m_pipes)               if (p->groupId() == gid && p->layerId() == L) { p->setLayerId(to); moved++; }
        foreach (Stand *st, m_stands)            if (st->groupId() == gid && st->layerId() == L) { st->setLayerId(to); moved++; }
        foreach (Tower *t, m_towers)             if (t->groupId() == gid && t->layerId() == L) { t->setLayerId(to); moved++; }
        foreach (StageTarget *t, m_stageTargets) if (t->groupId() == gid && t->layerId() == L) { t->setLayerId(to); moved++; }
        foreach (Scenery *sc, m_sceneries)       if (sc->groupId() == gid && sc->layerId() == L) { sc->setLayerId(to); moved++; }
        foreach (quint32 fid, m_fixtureItems.keys())
        {
            if (fixtureGroup(fid) == gid && fixtureLayer(fid) == L)
                setFixtureLayer(fid, to);
        }
        foreach (const MonitorGroup &c, childGroups(gid))
            carryGroup(c.id, to);
    };
    auto carry = [&](const QString &kind, quint32 id, quint32 gid, quint32 to) {
        if (gid != 0 && m_groups.contains(gid) && m_groups.value(gid).anchorKind == kind
            && m_groups.value(gid).anchorId == id)
            carryGroup(gid, to);
    };
    for (int pass = 0; pass < 3; ++pass)        // a bar follows its truss home
    {
        foreach (Truss *t, m_trusses)
        {
            if (t->layerId() != L)
                continue;
            quint32 to = groupLayer(t->groupId());
            const quint32 tid = t->id();
            if (to == L)
                to = fixturesLayer([tid](const FixtureRigProps &r) { return r.trussId == tid; });
            if (to == L && t->isChildBar() && layerOfTruss(t->parentTrussId()) != L
                && m_layers.contains(layerOfTruss(t->parentTrussId())))
                to = layerOfTruss(t->parentTrussId());
            if (to == L && t->isStandMounted() && m_stands.contains(t->standId())
                && m_stands.value(t->standId())->layerId() != L)
                to = m_stands.value(t->standId())->layerId();
            if (to != L) { t->setLayerId(to); moved++; carry(QStringLiteral("truss"), tid, t->groupId(), to); }
        }
        foreach (StagePlatform *p, m_platforms)
        {
            if (p->layerId() != L)
                continue;
            quint32 to = groupLayer(p->groupId());
            const quint32 pid = p->id();
            if (to == L)
                to = fixturesLayer([pid](const FixtureRigProps &r) { return r.riserPlatformId == pid || r.deckPlatformId == pid; });
            if (to != L) { p->setLayerId(to); moved++; carry(QStringLiteral("platform"), pid, p->groupId(), to); }
        }
        foreach (Pipe *p, m_pipes)
        {
            if (p->layerId() != L)
                continue;
            quint32 to = groupLayer(p->groupId());
            const quint32 pid = p->id();
            if (to == L)
                to = fixturesLayer([pid](const FixtureRigProps &r) { return r.pipeId == pid; });
            if (to == L && p->isBarOnPipe() && m_pipes.contains(p->parentPipeId())
                && m_pipes.value(p->parentPipeId())->layerId() != L)
                to = m_pipes.value(p->parentPipeId())->layerId();
            if (to != L) { p->setLayerId(to); moved++; carry(QStringLiteral("pipe"), pid, p->groupId(), to); }
        }
        foreach (Tower *t, m_towers)
        {
            if (t->layerId() != L)
                continue;
            quint32 to = groupLayer(t->groupId());
            const quint32 tid = t->id();
            if (to == L)
                to = fixturesLayer([tid](const FixtureRigProps &r) { return r.towerId == tid; });
            if (to != L) { t->setLayerId(to); moved++; carry(QStringLiteral("tower"), tid, t->groupId(), to); }
        }
        foreach (Stand *s, m_stands)
        {
            if (s->layerId() != L)
                continue;
            quint32 to = groupLayer(s->groupId());
            if (to == L)
            {
                foreach (Truss *t, m_trusses)
                {
                    if (t->standId() == s->id() && t->layerId() != L)
                    {
                        to = t->layerId();
                        break;
                    }
                }
            }
            if (to != L) { s->setLayerId(to); moved++; }
        }
    }
    foreach (StageTarget *t, m_stageTargets)
        if (t->layerId() == L && groupLayer(t->groupId()) != L) { t->setLayerId(groupLayer(t->groupId())); moved++; }
    foreach (Scenery *s, m_sceneries)
        if (s->layerId() == L && groupLayer(s->groupId()) != L) { s->setLayerId(groupLayer(s->groupId())); moved++; }
    foreach (MonitorImage img, m_images)
        if (img.layerId == L && groupLayer(img.groupId) != L)
        {
            img.layerId = groupLayer(img.groupId);
            setImage(img);
            moved++;
        }
    if (pd != nullptr)
        for (int i = 0; i < pd->sources().size(); ++i)
            if (pd->sources().at(i).layerId == L && groupLayer(pd->sources().at(i).groupId) != L)
            { pd->sources()[i].layerId = groupLayer(pd->sources().at(i).groupId); moved++; }
    if (nt != nullptr)
        for (int i = 0; i < nt->nodes().size(); ++i)
            if (nt->nodes().at(i).layerId == L && groupLayer(nt->nodes().at(i).groupId) != L)
            { nt->nodes()[i].layerId = groupLayer(nt->nodes().at(i).groupId); moved++; }
    // A hanger goes with what it hangs off.
    foreach (Hanger *h, m_hangers)
    {
        if (h->layerId() != L)
            continue;
        quint32 to = L;
        if (h->parentKind() == Hanger::OnTruss && m_trusses.contains(h->parentId()))
            to = m_trusses.value(h->parentId())->layerId();
        else if (h->parentKind() == Hanger::OnTower && m_towers.contains(h->parentId()))
            to = m_towers.value(h->parentId())->layerId();
        if (to != L) h->setLayerId(to);
    }

    // Nothing left on it: it goes. Otherwise it is a layer like any other.
    if (!layerInUse(L, pd, nt))
        removeLayer(L);
    return moved;
}

bool MonitorProperties::layerInUse(quint32 id, const PowerDistribution *pd, const NetworkTopology *nt) const
{
    bool used = false;
    foreach (Truss *t, m_trusses)            used = used || t->layerId() == id;
    foreach (StagePlatform *p, m_platforms)  used = used || p->layerId() == id;
    foreach (Pipe *p, m_pipes)               used = used || p->layerId() == id;
    foreach (Stand *s, m_stands)             used = used || s->layerId() == id;
    foreach (Tower *t, m_towers)             used = used || t->layerId() == id;
    foreach (StageTarget *t, m_stageTargets) used = used || t->layerId() == id;
    foreach (Scenery *s, m_sceneries)        used = used || s->layerId() == id;
    foreach (Hanger *h, m_hangers)           used = used || h->layerId() == id;
    foreach (const MonitorImage &img, m_images) used = used || img.layerId == id;
    foreach (const MonitorGroup &g, m_groups)   used = used || g.layerId == id;
    foreach (quint32 fid, m_fixtureItems.keys()) used = used || fixtureLayer(fid) == id;
    if (pd != nullptr)
    {
        foreach (const PowerSource &ps, pd->sources()) used = used || ps.layerId == id;
    }
    if (nt != nullptr)
    {
        foreach (const NetworkNode &n, nt->nodes()) used = used || n.layerId == id;
    }
    return used;
}

quint32 MonitorProperties::nextSceneryId() const
{
    quint32 id = 0;
    while (m_sceneries.contains(id))
        ++id;
    return id;
}

Scenery *MonitorProperties::addScenery()
{
    BetweenFrames hold(m_inDoc);
    Scenery *s = new Scenery(nextSceneryId(), this);
    m_sceneries.insert(s->id(), s);
    Fixture::invalidateGuesses(this);
    return s;
}

void MonitorProperties::removeScenery(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    Scenery *gone = m_sceneries.take(id);
    hold.done();
    deleteStructure(gone);
    Fixture::invalidateGuesses(this);
}

Stand *MonitorProperties::addStand()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextStandId();
    Stand *s = new Stand(id, this);
    m_stands.insert(id, s);
    return s;
}

void MonitorProperties::removeStand(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    // Detach any pipes that stood on it (they revert to their own base).
    foreach (Pipe *p, m_pipes)
        if (p->standId() == id)
            p->setStandId(Stand::invalidId());
    // …and any trusses that stood on it (they stay put at their last origin).
    foreach (Truss *t, m_trusses)
    {
        if (t->standId() == id)
            t->setStandId(Stand::invalidId());
        if (t->endStandId() == id)
            t->setEndStandId(Stand::invalidId());   // the other end stays where it was
    }
    Stand *gone = m_stands.take(id);
    hold.done();
    deleteStructure(gone);
}

void MonitorProperties::recomputeStandMounts()
{
    foreach (Pipe *p, m_pipes)
    {
        if (!p->isStandMounted())
            continue;
        Stand *s = m_stands.value(p->standId(), nullptr);
        if (s == nullptr)
            continue;
        const QVector3D top = s->topPos();
        p->setOriginX(top.x());
        p->setOriginY(top.y());
        // Mount at the stand top by default, or anywhere up the post if the
        // pipe carries an explicit stand offset (a bar clamped along the height).
        const float z = p->hasStandOffset()
                            ? qBound(0.0f, p->standOffset(), s->height())
                            : top.z();
        p->setBaseZ(z);
        p->setBaseRadius(0.0f);   // the stand provides the base
    }

    // Trusses standing ON a stand: origin rides the stand top. The truss keeps
    // its own type/direction/length (a vertical truss rises from there; a
    // horizontal one lies at that height).
    foreach (Truss *t, m_trusses)
    {
        if (!t->isStandMounted())
            continue;
        Stand *s = m_stands.value(t->standId(), nullptr);
        if (s == nullptr)
            continue;
        t->setOrigin(s->topPos());
        /* Spanning two stands: from this one's top to the other's -- the
           truss's run and length follow them, at the first stand's height
           (a truss lies level; two stands at different heights still meet it
           at the first one's). */
        Stand *e = t->spansStands() ? m_stands.value(t->endStandId(), nullptr) : nullptr;
        if (e == nullptr)
            continue;
        const QVector3D a = s->topPos(), b = e->topPos();
        const QPointF run(double(b.x() - a.x()), double(b.y() - a.y()));
        const double len = qSqrt(run.x() * run.x() + run.y() * run.y());
        if (len < 0.1)
            continue;
        t->setDirection(run / len);
        t->setLength(float(len));
    }
}

quint32 MonitorProperties::nextTowerId() const
{
    quint32 id = 0;
    while (m_towers.contains(id))
        ++id;
    return id;
}

Tower *MonitorProperties::addTower()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextTowerId();
    Tower *t = new Tower(id, this);
    m_towers.insert(id, t);
    return t;
}

quint32 MonitorProperties::nextHangerId() const
{
    quint32 id = 0;
    while (m_hangers.contains(id))
        ++id;
    return id;
}

Hanger *MonitorProperties::addHanger(Hanger::ParentKind kind, quint32 parentId)
{
    BetweenFrames hold(m_inDoc);
    const quint32 id = nextHangerId();
    Hanger *h = new Hanger(id, this);
    h->setName(QStringLiteral("Hanger %1").arg(id + 1));
    h->setParent(kind, parentId);
    if (kind == Hanger::OnTruss)
    {
        if (const Truss *t = m_trusses.value(parentId, nullptr))
            h->setLayerId(t->layerId());
    }
    else if (const Tower *tw = m_towers.value(parentId, nullptr))
        h->setLayerId(tw->layerId());
    m_hangers.insert(id, h);
    recomputeHangers();
    return h;
}

bool MonitorProperties::adoptHanger(Hanger *h)
{
    BetweenFrames hold(m_inDoc);
    if (h == nullptr || m_hangers.contains(h->id()))
        return false;
    m_hangers.insert(h->id(), h);
    recomputeHangers();
    return true;
}

bool MonitorProperties::adoptTruss(Truss *t)
{
    BetweenFrames hold(m_inDoc);
    if (t == nullptr || m_trusses.contains(t->id()))
        return false;
    m_trusses.insert(t->id(), t);
    return true;
}

void MonitorProperties::removeHanger(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    if (!m_hangers.contains(id))
        return;
    // What hung on it stays where it was, unmounted.
    for (auto it = m_rigProps.begin(); it != m_rigProps.end(); ++it)
        if (it->hangerId == id)
        {
            const QVector3D at = m_hangers.value(id)->hook();
            it->hangerId = UINT_MAX;
            if (m_fixtureItems.contains(it.key()))
                m_fixtureItems[it.key()].m_baseItem.m_position =
                    QVector3D(at.x() * 1000.0f, at.y() * 1000.0f, at.z() * 1000.0f);
        }
    Hanger *gone = m_hangers.take(id);
    hold.done();
    deleteStructure(gone);
}

QList<Hanger*> MonitorProperties::hangersOn(Hanger::ParentKind kind, quint32 parentId) const
{
    QList<Hanger*> out;
    foreach (Hanger *h, m_hangers)
        if (h->parentKind() == kind && h->parentId() == parentId)
            out << h;
    return out;
}

quint32 MonitorProperties::fixtureOnHanger(quint32 id) const
{
    for (auto it = m_rigProps.constBegin(); it != m_rigProps.constEnd(); ++it)
        if (it->hangerId == id)
            return it.key();
    return UINT_MAX;
}

void MonitorProperties::recomputeHangers()
{
    foreach (Hanger *h, m_hangers)
    {
        const QVector3D dir = h->direction();
        if (h->parentKind() == Hanger::OnTruss)
        {
            const Truss *t = m_trusses.value(h->parentId(), nullptr);
            if (t == nullptr)
                continue;
            /* Clamped to the truss's FACE in the arm's direction, so the arm is
               measured from the steel: on a tower, out from the side it points
               through; on a horizontal run, out from the side chord. */
            QVector3D at = t->positionAt(h->along());
            const float half = t->width() * 0.5f;
            if (t->type() == Truss::Vertical)
            {
                const float reach = qMax(qAbs(dir.x()), qAbs(dir.y()));
                if (reach > 1e-4f)
                    at += dir * (half / reach);
            }
            else
                at += dir * half;
            h->setFastened(at);
        }
        else
        {
            const Tower *tw = m_towers.value(h->parentId(), nullptr);
            if (tw == nullptr)
                continue;
            const QVector3D centre(float(tw->centre().x()), float(tw->centre().y()), h->along());
            // Out to its side, measured in the tower's own (turned) axes.
            const double r = -qDegreesToRadians(double(tw->rotation()));
            const float lx = float(double(dir.x()) * qCos(r) - double(dir.y()) * qSin(r));
            const float ly = float(double(dir.x()) * qSin(r) + double(dir.y()) * qCos(r));
            const float tx = qAbs(lx) > 1e-4f ? (tw->width() * 0.5f) / qAbs(lx) : 1e9f;
            const float ty = qAbs(ly) > 1e-4f ? (tw->depth() * 0.5f) / qAbs(ly) : 1e9f;
            h->setFastened(centre + dir * qMin(tx, ty));
        }
    }
}

void MonitorProperties::removeTower(quint32 id)
{
    foreach (Hanger *h, hangersOn(Hanger::OnTower, id))
        removeHanger(h->id());
    BetweenFrames hold(m_inDoc);
    for (auto it = m_rigProps.begin(); it != m_rigProps.end(); ++it)
        if (it->towerId == id)
            it->towerId = UINT_MAX;
    Tower *gone = m_towers.take(id);
    hold.done();
    deleteStructure(gone);
}

float MonitorProperties::platformHeightAt(float xMetres, float yMetres) const
{
    // The ground: the deck (0), or a house area's floor in the house.
    float h = m_houseAreas.isEmpty() ? 0.0f : groundHeightAt(xMetres, yMetres);
    foreach (const StagePlatform *p, m_platforms)
    {
        if (p->containsPoint(xMetres, yMetres))   // absolute deck top -- the tread, on steps
            h = qMax(h, platformBaseZ(p->id()) + p->topAt(xMetres, yMetres));
    }
    return h;
}

QVector3D MonitorProperties::targetPosition(const StageTarget *t, quint32 blocking) const
{
    if (t == nullptr)
        return QVector3D();
    blocking = resolveBlocking(blocking);

    /* A prop someone holds is in their hand, wherever the blocking puts
       them. Only a hand prop is asked (a kind compare), so every other
       target reads exactly as before. */
    if (StageTarget::isHandPropKind(t->kind()))
        if (const StageTarget *holder = targetHolder(t, blocking))
            return handPoint(holder, blocking);

    QVector3D p = t->positionIn(blocking);

    /* A BOUND target is a relationship, not a coordinate. Read the structure
       every time rather than copying its position at bind time: a step gets
       moved, restacked and re-heighted between load-ins, and a target that
       remembers where the step USED to be is worse than no target at all. */
    if (t->isBound())
    {
        const QString type = t->boundType();
        if (type == QLatin1String("platform"))
        {
            if (StagePlatform *pl = platform(t->boundId()))
            {
                const float cx = pl->originX() + pl->width() * 0.5f;
                const float cy = pl->originY() + pl->depth() * 0.5f;
                p = QVector3D(cx, cy, platformBaseZ(pl->id()) + pl->topAt(cx, cy));
            }
        }
        else if (type == QLatin1String("truss"))
        {
            if (Truss *tr = truss(t->boundId()))
            {
                const QVector3D o = tr->origin();
                const QPointF d = tr->direction();
                p = QVector3D(o.x() + float(d.x()) * tr->length() * 0.5f,
                              o.y() + float(d.y()) * tr->length() * 0.5f,
                              o.z());
            }
        }
        else if (type == QLatin1String("tower"))
        {
            if (Tower *tw = tower(t->boundId()))
                p = QVector3D(float(tw->centre().x()), float(tw->centre().y()), tw->height() * 0.5f);
        }
        else if (type == QLatin1String("fixture"))
        {
            /* On a light (an uplight as a focus point): where the light is
               now, so a light moved on the plot takes its target along. */
            QVector3D at;
            if (m_fixturePoint && m_fixturePoint(t->boundId(), at))
                p = at;
        }
        /* A blocking moves a bound target off its structure by its offset:
           "on the step, a metre to the left" in that number. */
        if (t->isPreviewing()
            || (blocking != defaultBlocking() && (t->isBlockedIn(blocking) || t->isFlownIn(blocking))))
            p += t->positionIn(blocking) - t->position();
    }
    return p;
}

void MonitorProperties::setTargetPositionIn(StageTarget *t, quint32 blocking, const QVector3D &p)
{
    if (t == nullptr)
        return;
    t->clearPreview();          // moved for real now
    t->forget();
    if (blocking == defaultBlocking() || !m_blockingSets.contains(blocking))
    {
        t->setPosition(p);
        return;
    }
    // Its own coordinates (StageTarget::positionIn()), as the stick reads
    // them: the offset is from where Default puts it.
    StageTarget::Blocked b = t->blocked(blocking);
    b.offset = p - t->position();
    b.hasOffset = true;
    t->setBlocked(blocking, b);
}

const StageTarget *MonitorProperties::targetHolder(const StageTarget *t, quint32 blocking) const
{
    if (t == nullptr || !StageTarget::isHandPropKind(t->kind()))
        return nullptr;
    quint32 who = UINT_MAX;
    if (t->holdIn(resolveBlocking(blocking), &who) != StageTarget::Hold::HeldBy)
        return nullptr;
    const StageTarget *holder = m_stageTargets.value(who, nullptr);
    // Only a Person holds; a Person is never a hand prop, so no loop.
    return holder != nullptr && holder->kind() == StageTarget::Kind::Person ? holder : nullptr;
}

bool MonitorProperties::targetOnStage(const StageTarget *t, quint32 blocking) const
{
    if (t == nullptr)
        return false;
    const quint32 set = resolveBlocking(blocking);
    if (StageTarget::isHandPropKind(t->kind()))
    {
        if (t->holdIn(set) == StageTarget::Hold::OffStage)
            return false;
    }
    else if (set != defaultBlocking() && t->blocked(set).hold == StageTarget::Hold::OffStage)
        return false;       // only a blocking's own say: Default is always on stage
    /* A prop in the hand of someone who is off stage goes with them. */
    if (StageTarget::isHandPropKind(t->kind()))
        if (const StageTarget *holder = targetHolder(t, set))
            return targetOnStage(holder, set);
    return true;
}

QVector3D MonitorProperties::holderFeet(const StageTarget *p, quint32 blocking) const
{
    const QVector3D at = targetPosition(p, blocking);
    // On the deck under them, as targetAimPoint() stands a Person.
    return QVector3D(at.x(), at.y(), platformHeightAt(at.x(), at.y()));
}

QVector3D MonitorProperties::handPoint(const StageTarget *p, quint32 blocking) const
{
    if (p == nullptr)
        return QVector3D();
    static constexpr float kHandShare = 0.55f;    // the hand, arm at the side, of a 1.75 m person ~0.96 m
    const QVector3D feet = holderFeet(p, blocking);
    return QVector3D(feet.x() - 0.25f, feet.y() + 0.10f,
                     feet.z() + p->effectivePersonHeight() * kHandShare);
}

QVector3D MonitorProperties::propTop(const StageTarget *t, quint32 blocking) const
{
    if (t == nullptr || !StageTarget::isHandPropKind(t->kind()))
        return targetAimPoint(t, false, blocking);
    QVector3D at = targetPosition(t, blocking);
    if (t->kind() == StageTarget::Kind::Staff)
        if (const StageTarget *holder = targetHolder(t, blocking))
            at.setZ(holderFeet(holder, blocking).z() + 0.02f);      // held upright, its foot by theirs
    return at + QVector3D(0.0f, 0.0f, t->propLength());
}

void MonitorProperties::setTargetHold(StageTarget *t, quint32 blocking, int hold, quint32 holder)
{
    if (t == nullptr)
        return;
    if (blocking != defaultBlocking() && !m_blockingSets.contains(blocking))
        blocking = defaultBlocking();
    const bool prop = StageTarget::isHandPropKind(t->kind());
    if (!prop)
    {
        /* Anything else is on stage unless a blocking says it is not: no
           holding, and Default is always on stage (BLOCKING.md, "Off the
           stage"). "Back on stage" is no hold at all. */
        const bool off = StageTarget::Hold(hold) == StageTarget::Hold::OffStage;
        if (off && blocking == defaultBlocking())
            return;
        hold = int(off ? StageTarget::Hold::OffStage : StageTarget::Hold::Unset);
        holder = UINT_MAX;
    }
    StageTarget::Blocked b = t->blocked(blocking);
    b.hold = StageTarget::Hold(hold);
    b.holder = b.hold == StageTarget::Hold::HeldBy ? holder : UINT_MAX;
    /* In Default, its own place is the plain state: nothing to store. */
    if (blocking == defaultBlocking() && b.hold == StageTarget::Hold::OwnPlace)
        b.hold = StageTarget::Hold::Unset;
    t->setBlocked(blocking, b);
}

void MonitorProperties::setTargetOffStage(StageTarget *t, quint32 blocking, bool off)
{
    if (t == nullptr || blocking == defaultBlocking())
        return;
    if (StageTarget::isHandPropKind(t->kind()))
        setTargetHold(t, blocking, int(off ? StageTarget::Hold::OffStage : StageTarget::Hold::OwnPlace));
    else
        setTargetHold(t, blocking, int(off ? StageTarget::Hold::OffStage : StageTarget::Hold::Unset));
}

QSizeF MonitorProperties::targetFootprint(const StageTarget *t, quint32 blocking) const
{
    return t == nullptr ? QSizeF() : t->footprintIn(resolveBlocking(blocking));
}

QVector3D MonitorProperties::targetAimPoint(const StageTarget *t, bool subjectMode, quint32 blocking) const
{
    if (t == nullptr)
        return QVector3D();

    QVector3D p = targetPosition(t, blocking);

    /* A line's points carry their own heights; an aim height would lift
       the whole curve off the heights it was drawn at. */
    if (t->isLine())
        return p;

    const float above = targetAimHeight(t, subjectMode);
    if (above > 0.0f)
        p.setZ(platformHeightAt(p.x(), p.y()) + above);

    return p;
}

QVector<QVector3D> MonitorProperties::targetLinePoints(const StageTarget *t, quint32 blocking) const
{
    if (t == nullptr || !t->isLine())
        return QVector<QVector3D>();
    blocking = resolveBlocking(blocking);
    const QVector3D origin = targetAimPoint(t, false, blocking);
    QVector<QVector3D> pts = t->linePointsIn(blocking);
    for (QVector3D &p : pts)
        p += origin;
    return pts;
}

/****************************************************************************
 * Blocking
 ****************************************************************************/

QList<MonitorProperties::BlockingSet> MonitorProperties::blockingSets() const
{
    QList<BlockingSet> out;
    for (auto it = m_blockingSets.constBegin(); it != m_blockingSets.constEnd(); ++it)
        out << BlockingSet{ it.key(), it.value() };
    return out;
}

bool MonitorProperties::hasBlockingSet(quint32 id) const
{
    return m_blockingSets.contains(id);
}

QString MonitorProperties::blockingName(quint32 id) const
{
    if (id == defaultBlocking())
        return tr("Default");
    return m_blockingSets.value(id);
}

quint32 MonitorProperties::addBlockingSet(const QString &name)
{
    BetweenFrames hold(m_inDoc);
    quint32 id = 1;
    while (m_blockingSets.contains(id))
        ++id;
    QString n = name.trimmed().isEmpty() ? tr("Blocking") : name.trimmed();
    const QString stem = n;
    for (int k = 2; n == tr("Default") || m_blockingSets.values().contains(n); ++k)
        n = QStringLiteral("%1 %2").arg(stem).arg(k);
    m_blockingSets.insert(id, n);
    hold.done();
    emit blockingSetsChanged();
    return id;
}

bool MonitorProperties::renameBlockingSet(quint32 id, const QString &name)
{
    BetweenFrames hold(m_inDoc);
    const QString n = name.trimmed();
    if (!m_blockingSets.contains(id) || n.isEmpty() || n == m_blockingSets.value(id)
        || n == tr("Default") || m_blockingSets.values().contains(n))
        return false;
    m_blockingSets.insert(id, n);
    hold.done();
    emit blockingSetsChanged();
    return true;
}

void MonitorProperties::restoreBlockingSet(quint32 id, const QString &name)
{
    BetweenFrames hold(m_inDoc);
    if (id == defaultBlocking() || m_blockingSets.value(id) == name)
        return;
    m_blockingSets.insert(id, name);
    hold.done();
    emit blockingSetsChanged();
}

void MonitorProperties::removeBlockingSet(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    if (!m_blockingSets.remove(id))
        return;
    hold.done();
    for (StageTarget *t : std::as_const(m_stageTargets))
        t->clearBlocked(id);
    if (liveBlocking() == id)
        setLiveBlocking(defaultBlocking());
    emit blockingSetsChanged();
    emit stageTargetsChanged();
}

bool MonitorProperties::setLiveBlocking(quint32 id, uint fadeMs)
{
    const quint32 was = m_liveBlocking.exchange(id, std::memory_order_acq_rel);
    if (was == id)
        return false;
    emit liveBlockingChanged(was, id, fadeMs);
    return true;
}

void MonitorProperties::noteSpotted(quint32 targetId)
{
    QMutexLocker l(&m_spottedMutex);
    m_spotted.insert(targetId);
}

QList<quint32> MonitorProperties::spottedTargets() const
{
    QMutexLocker l(&m_spottedMutex);
    return m_spotted.values();
}

void MonitorProperties::dropSpotted(quint32 targetId)
{
    QMutexLocker l(&m_spottedMutex);
    m_spotted.remove(targetId);
}

quint32 MonitorProperties::currentBlocking() const
{
    return BlockingScope::active() ? BlockingScope::current() : liveBlocking();
}

QVector3D MonitorProperties::targetAimPointFor(const StageTarget *t, bool subjectMode,
                                               const QVector3D &from, double beamDeg, bool framed) const
{
    const QVector3D chest = targetAimPoint(t, subjectMode);
    if (t == nullptr || !subjectMode || t->kind() != StageTarget::Kind::Person || beamDeg <= 0.0)
        return chest;
    const double tall = double(targetFigureHeight(t));
    const double foot = double(chest.z()) - double(targetAimHeight(t, true));
    const double waist = foot + 0.5 * tall;
    if (double(chest.z()) <= waist)
        return chest;                           // aimed low already (an override)

    const QVector3D toSubject = chest - from;
    const double dist = double(toSubject.length());
    if (dist < 0.1)
        return chest;
    /* The spot's half-height on a standing body: its radius at that throw,
       stretched by how steeply it comes down onto something upright. */
    const double radius = dist * qTan(qDegreesToRadians(beamDeg * 0.5));
    const double level = std::hypot(double(toSubject.x()), double(toSubject.y())) / dist;
    const double halfHeight = radius / qMax(0.25, level);
    // Its top edge a little over the head, and no lower than the waist.
    // Framed (head and shoulders, waist up, full body): at any size, so a
    // tight beam rises above the chest to the head; else no higher than
    // the chest.
    const double top = foot + tall * 1.05;
    const double z = qBound(waist, top - halfHeight, framed ? foot + tall : double(chest.z()));
    return QVector3D(chest.x(), chest.y(), float(z));
}

float MonitorProperties::targetAimHeight(const StageTarget *t, bool subjectMode) const
{
    if (t == nullptr)
        return 0.0f;
    if (t->hasAimHeightOverride())
        return t->aimHeightOverride();

    /* A Person is aimed at the chest of its own height (a usual one when it
       has none). A plain mark takes the show's follow-spot aim height, but
       only when the caller says this is a follow-spot aim -- which is what
       every show built before target kinds relies on. */
    switch (t->kind())
    {
    case StageTarget::Kind::Person:
        return t->effectivePersonHeight() * StageTarget::chestShare();
    case StageTarget::Kind::None:
        return subjectMode ? m_aimSubjectHeight : 0.0f;
    default:
        return StageTarget::defaultAimHeight(t->kind());
    }
}

float MonitorProperties::targetFigureHeight(const StageTarget *t) const
{
    if (t == nullptr || t->kind() != StageTarget::Kind::Person)
        return 0.0f;
    return t->effectivePersonHeight();
}

float MonitorProperties::platformBaseZ(quint32 id) const
{
    const StagePlatform *b = m_platforms.value(id, nullptr);
    if (b == nullptr || id == m_apronPlatformId)
        return 0.0f;        // the apron is deck itself, from the floor, over or beside the deck
    // A platform sits ON the deck of another when its CENTRE falls inside that
    // other footprint — a small step block on a big deck rides the deck even
    // though the block is shorter. Height does NOT decide the relationship:
    // abutting tiers (a US deck behind a CS deck, neither centre inside the
    // other) each stay solid from the floor. Pick the tallest such deck; 0 =
    // floor.
    const float bcx = b->originX() + b->width() * 0.5f;
    const float bcy = b->originY() + b->depth() * 0.5f;
    /* On the ground under its centre: the deck, 0, or a house area's floor
       (a riser on the audience floor stands on that floor). */
    const float ground = m_houseAreas.isEmpty() ? 0.0f : groundHeightAt(bcx, bcy);
    float base = ground;
    foreach (const StagePlatform *a, m_platforms)
    {
        if (a == b)
            continue;
        const float acx = a->originX() + a->width() * 0.5f;
        const float acy = a->originY() + a->depth() * 0.5f;
        if (!a->containsPoint(bcx, bcy))
            continue;                                   // b is not over a
        // Near-coincident footprints (each centre inside the other): the taller
        // one is on top, so only ride a if a is the LOWER of the two.
        if (b->containsPoint(acx, acy) && a->height() >= b->height())
            continue;
        base = qMax(base, ground + a->height());
    }
    return base;
}

quint32 MonitorProperties::nextImageId() const
{
    quint32 id = 0;
    while (m_images.contains(id))
        ++id;
    return id;
}

quint32 MonitorProperties::addImage(const QString &source)
{
    MonitorImage img;
    img.id = nextImageId();
    img.source = source;
    img.name = QStringLiteral("Image %1").arg(img.id + 1);
    m_images.insert(img.id, img);
    return img.id;
}

int MonitorProperties::MonitorImage::numberLineMarks() const
{
    return spacing > 0.0f ? qBound(0, int(std::floor(width / 2.0f / spacing + 1e-3f)), 500) : 0;
}

quint32 MonitorProperties::addNumberLine(float y)
{
    MonitorImage img;
    img.id = nextImageId();
    img.numberLine = true;
    img.name = tr("Number Line");
    img.layerId = placementLayerId();
    img.spacing = gridUnitMetres();
    img.width = qMax(1, numberLineReach()) * 2 * img.spacing;
    img.height = 0.3048f;
    img.originX = float(stageCentre().x()) - img.width / 2.0f;
    img.originY = y - img.height / 2.0f;
    m_images.insert(img.id, img);
    return img.id;
}

void MonitorProperties::setImage(const MonitorImage &img)
{
    m_images.insert(img.id, img);
}

void MonitorProperties::removeImage(quint32 id)
{
    m_images.remove(id);
}

int MonitorProperties::cameraViewIndex(const QString &name) const
{
    for (int i = 0; i < m_cameraViews.size(); ++i)
        if (m_cameraViews.at(i).name.compare(name, Qt::CaseInsensitive) == 0)
            return i;
    return -1;
}

void MonitorProperties::setCameraView(const CameraView &v)
{
    if (v.name.trimmed().isEmpty())
        return;
    const int i = cameraViewIndex(v.name);
    if (i >= 0)
        m_cameraViews[i] = v;
    else
        m_cameraViews.append(v);
}

bool MonitorProperties::renameCameraView(const QString &from, const QString &to)
{
    const int i = cameraViewIndex(from);
    if (i < 0 || to.trimmed().isEmpty())
        return false;
    const int clash = cameraViewIndex(to);
    if (clash >= 0 && clash != i)
        return false;
    m_cameraViews[i].name = to.trimmed();
    return true;
}

bool MonitorProperties::removeCameraView(const QString &name)
{
    const int i = cameraViewIndex(name);
    if (i < 0)
        return false;
    m_cameraViews.removeAt(i);
    return true;
}

quint32 MonitorProperties::nextNoLightZoneId() const
{
    quint32 id = 0;
    while (m_zones.contains(id))
        ++id;
    return id;
}

quint32 MonitorProperties::addNoLightZone(float x, float y)
{
    NoLightZone z;
    z.id = nextNoLightZoneId();
    z.name = QStringLiteral("Zone %1").arg(z.id + 1);
    z.x = x;
    z.y = y;
    m_zones.insert(z.id, z);
    return z.id;
}

void MonitorProperties::setNoLightZone(const NoLightZone &z)
{
    m_zones.insert(z.id, z);
}

void MonitorProperties::removeNoLightZone(quint32 id)
{
    m_zones.remove(id);
}

HouseArea MonitorProperties::houseArea(quint32 id) const
{
    for (const HouseArea &a : m_houseAreas)
        if (a.id == id)
            return a;
    return HouseArea();
}

bool MonitorProperties::hasHouseArea(quint32 id) const
{
    for (const HouseArea &a : m_houseAreas)
        if (a.id == id)
            return true;
    return false;
}

quint32 MonitorProperties::nextHouseAreaId() const
{
    quint32 id = 0;
    while (hasHouseArea(id))
        ++id;
    return id;
}

quint32 MonitorProperties::addHouseArea(int kind, float x, float y)
{
    HouseArea a;
    a.id = nextHouseAreaId();
    a.kind = kind;
    a.name = HouseArea::defaultName(kind);
    a.x = x;
    a.y = y;
    /* Starting heights, from the deck: a house floor a little under a
       typical school stage, a rake from there up to about the deck at the
       back, a pit deep enough for a player to sit in. */
    switch (kind)
    {
        case HouseArea::Rake:
            a.height = -1.0f;
            a.backHeight = 0.5f;
            break;
        case HouseArea::Pit:
            a.height = -2.4f;
            a.backHeight = a.height;
            a.depth = 3.0f;
            a.width = 9.0f;
            break;
        default:
            a.height = -1.0f;
            a.backHeight = a.height;
            break;
    }
    setHouseArea(a);
    return a.id;
}

void MonitorProperties::setHouseArea(const HouseArea &a)
{
    for (int i = 0; i < m_houseAreas.size(); ++i)
    {
        if (m_houseAreas.at(i).id == a.id)
        {
            m_houseAreas[i] = a;
            return;
        }
    }
    // Kept in id order: a later area lies on top.
    int at = 0;
    while (at < m_houseAreas.size() && m_houseAreas.at(at).id < a.id)
        ++at;
    m_houseAreas.insert(at, a);
}

void MonitorProperties::removeHouseArea(quint32 id)
{
    for (int i = 0; i < m_houseAreas.size(); ++i)
    {
        if (m_houseAreas.at(i).id == id)
        {
            m_houseAreas.removeAt(i);
            return;
        }
    }
}

float MonitorProperties::groundHeightAt(float xMetres, float yMetres) const
{
    return HouseGround::heightAt(m_houseAreas, xMetres, yMetres);
}

float MonitorProperties::lowestGround() const
{
    return HouseGround::lowest(m_houseAreas);
}

bool MonitorProperties::groundRayHit(const QVector3D &p, const QVector3D &d, double minT, double maxT,
                                     double &t, QVector3D *normal) const
{
    return HouseGround::rayHit(m_houseAreas, p, d, minT, maxT, t, normal);
}

quint32 MonitorProperties::platformIdAt(float xMetres, float yMetres) const
{
    quint32 best = FixtureRigProps::invalidPlatformId();
    float bestH = -1.0f;
    foreach (const StagePlatform *p, m_platforms)
    {
        if (p->containsPoint(xMetres, yMetres) && p->topAt(xMetres, yMetres) > bestH)
        {
            bestH = p->topAt(xMetres, yMetres);
            best = p->id();
        }
    }
    return best;
}

/*********************************************************************
 * Stage targets
 *********************************************************************/

quint32 MonitorProperties::nextStageTargetId() const
{
    quint32 id = 0;
    while (m_stageTargets.contains(id))
        ++id;
    return id;
}

StageTarget *MonitorProperties::addStageTarget()
{
    BetweenFrames hold(m_inDoc);
    quint32 id = nextStageTargetId();
    StageTarget *t = new StageTarget(id, this);
    m_stageTargets.insert(id, t);
    hold.done();
    emit stageTargetsChanged();
    return t;
}

void MonitorProperties::removeStageTarget(quint32 id)
{
    BetweenFrames hold(m_inDoc);
    /* What they held is put back at its own place, in every blocking: a
       later target given the same id must not inherit their props. */
    for (StageTarget *o : std::as_const(m_stageTargets))
        if (o != nullptr && o->id() != id && StageTarget::isHandPropKind(o->kind()))
            for (quint32 set : o->blockedSets())
            {
                StageTarget::Blocked b = o->blocked(set);
                if (b.hold == StageTarget::Hold::HeldBy && b.holder == id)
                {
                    b.hold = set == defaultBlocking() ? StageTarget::Hold::Unset : StageTarget::Hold::OwnPlace;
                    b.holder = UINT_MAX;
                    o->setBlocked(set, b);
                }
            }
    StageTarget *gone = m_stageTargets.take(id);
    hold.done();
    deleteStructure(gone);
    emit stageTargetsChanged();
}

/*********************************************************************
 * Fixture rig properties
 *********************************************************************/

/* What a fixture is mounted ON, in words.
 *
   ONE wording, because the Lighting Studio inspector needs to say it too. That
   inspector showed Face and Placement -- "Top", "Inside" -- but never WHICH
   thing those were relative to, so a fixture decked on a riser read as
   "Top / Inside" with no riser in sight, and the same fixture described two
   different ways in two different panels. */
QString MonitorProperties::mountDescription(const FixtureRigProps &rp, quint32 fid) const
{
    if (rp.onHanger())
    {
        Hanger *h = hanger(rp.hangerId);
        QString on;
        if (h != nullptr && h->parentKind() == Hanger::OnTruss)
        {
            if (Truss *t = truss(h->parentId())) on = t->name();
        }
        else if (h != nullptr)
        {
            if (Tower *tw = tower(h->parentId())) on = tw->name();
        }
        return on.isEmpty() ? tr("Hanger %1").arg(h ? h->name() : QString())
                            : tr("%1 on %2").arg(h ? h->name() : tr("Hanger"), on);
    }
    if (rp.trussId != Truss::invalidId())
    {
        Truss *t = truss(rp.trussId);
        return tr("Truss %1 · %2 along").arg(t ? t->name() : QString(),
                                             MeasurementUnits::formatMetres(double(rp.trussOffset)));
    }
    if (rp.pipeId != Pipe::invalidId())
    {
        Pipe *p = pipe(rp.pipeId);
        return tr("Bar %1").arg(p ? p->name() : QString());
    }
    if (rp.towerId != Tower::invalidId())
    {
        Tower *t = tower(rp.towerId);
        const QString tn = t ? t->name() : QString();
        if (rp.towerMountSide == FixtureRigProps::TowerTop)    return tr("Tower %1 · top").arg(tn);
        if (rp.towerMountSide == FixtureRigProps::TowerBottom) return tr("Tower %1 · bottom").arg(tn);
        return tr("Tower %1 · shelf %2").arg(tn).arg(rp.towerShelf + 1);
    }
    if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId())
    {
        StagePlatform *pl = platform(rp.riserPlatformId);
        return tr("Riser %1 · %2").arg(pl ? pl->name() : QString())
               .arg(rp.riserFace == FixtureRigProps::RiserTop ? tr("top") : tr("front face"));
    }
    if (rp.deckPlatformId != FixtureRigProps::invalidPlatformId())
    {
        StagePlatform *pl = platform(rp.deckPlatformId);
        return tr("On deck %1").arg(pl ? pl->name() : QString());
    }
    if (const quint32 g = fixtureFrameGroup(fid))
        return tr("Stage Group %1").arg(group(g).name);
    return tr("free / on the floor");
}

QString MonitorProperties::mountDescription(quint32 fid) const
{
    return mountDescription(fixtureRigProps(fid), fid);
}

FixtureRigProps MonitorProperties::fixtureRigProps(quint32 fid) const
{
    return m_rigProps.value(fid, FixtureRigProps());
}

void MonitorProperties::setFixtureRigProps(quint32 fid, const FixtureRigProps &props)
{
    BetweenFrames hold(m_inDoc);
    m_rigProps[fid] = props;
    if (props.isMounted())
        m_rigProps[fid].locked = false;     // its feature holds it now
    Fixture::invalidateGuesses(this);       // a symbol, a laser class: Behaves as

    /* A mount implies a place on the plot.
     *
       Both the rig view and the Layers tree enumerate fixtureItemsID(), so a
       fixture that has a structural mount but no PreviewItem is listed only by
       whichever structure editor mounted it, and is invisible everywhere else --
       on the truss, absent from the tree beneath it, absent from the rig.

       repairOrphanedMounts() has always rebuilt these, but only when a workspace
       is LOADED, which is no use during the session that creates them. The mount
       already says where the fixture is, so build the item now, the same way.

       Only for a REAL mount: an unmounted fixture has nothing to derive a
       position from, and inventing one would put it at the origin. */
    if (m_fixtureItems.contains(fid) == false
        && props.primaryMount() != FixtureRigProps::NoMount)
    {
        const QVector3D w = fixtureRigPosition(fid);   // metres, from the mount
        PreviewItem item;
        item.m_position = QVector3D(w.x() * 1000.0f, w.y() * 1000.0f, w.z());
        m_fixtureItems[fid].m_baseItem = item;
    }

    hold.done();
    emit rigPropsChanged(fid);
}

QVector3D MonitorProperties::fixtureRigPosition(quint32 fid) const
{
    /* On a hanger: at its hook, wherever the hanger's parent has gone. */
    const FixtureRigProps &rp = m_rigProps.value(fid, FixtureRigProps());
    if (rp.onHanger())
        if (const Hanger *h = m_hangers.value(rp.hangerId, nullptr))
            return h->hook();
    /* A wand held by a person: in their hand, wherever they are. */
    if (rp.isHeld())
        if (const StageTarget *t = m_stageTargets.value(rp.heldBy, nullptr))
            return PixelPath::heldCentre(this, t, rp);
    return fixtureBasePosition(fid);
}

QVector3D MonitorProperties::fixtureBasePosition(quint32 fid) const
{
    /* NB: NO m_fixtureItems guard up here. A truss/pipe/tower/riser mount
       derives the world position ENTIRELY from the structure's geometry plus
       the mount offsets, so it is well defined whether or not the fixture also
       has a 2D-plot item. It used to return a null vector for a fixture with no
       item, which pinned a genuinely truss-mounted fixture to the world origin:
       it drew far from its truss in the studio editor, and dragging it there
       updated trussOffset/trussCross while the reported position stayed (0,0,0)
       -- so it never appeared to move. Only the free-placed and deck branches
       actually read m_fixtureItems, and they check for themselves. */
    const FixtureRigProps &rp = m_rigProps.value(fid, FixtureRigProps());

    const Truss *t = (rp.trussId != Truss::invalidId()) ? m_trusses.value(rp.trussId, nullptr) : nullptr;
    if (t != nullptr)
    {
        QVector3D p = t->positionAt(rp.trussOffset);
        /* Offset Z by the mount side: half the truss thickness, so a fixture
           sits on the top chord or hangs from the bottom one.
         *
           Horizontal runs only. A tower's width is HORIZONTAL -- its run is
           the Z axis, and the offset along it already is the height. Nudging
           it anyway put a followspot set on top of a 3.048 m tower at 3.193 m,
           floating a truss-width above it ("T1 shows above the truss"), and
           left every tower fixture on the default side 0.145 m below the
           offset its own properties showed. */
        const float half = t->width() * 0.5f;
        if (t->type() != Truss::Vertical)
        {
            if (rp.trussMountSide == FixtureRigProps::TopMounted)
                p.setZ(p.z() + half);
            else if (rp.trussMountSide == FixtureRigProps::UnderHung)
                p.setZ(p.z() - half);
        }
        // Centered: leave on the chord.
        // Horizontal cross-position: slide across the truss width, perpendicular
        // to the run in the horizontal plane (Left/Right chord vs centred).
        if (t->type() == Truss::Vertical)
        {
            /* A tower's run IS the Z axis, so both horizontals are free around
               it — one scalar cannot say which face of the tower a fixture is
               clamped to. trussCross is X, trussCrossY is Y. Without the second
               one, a lateral drag in the SIDE view (whose horizontal screen
               axis is Y) had nowhere to go and the fixture would not move. */
            p.setX(p.x() + rp.trussCross);
            p.setY(p.y() + rp.trussCrossY);
        }
        else if (rp.trussCross != 0.0f)
        {
            {
                const QPointF d = t->direction();
                const double dl = std::hypot(d.x(), d.y());
                if (dl > 0.0)
                {
                    const float px = float(-d.y() / dl), py = float(d.x() / dl);
                    p.setX(p.x() + px * rp.trussCross);
                    p.setY(p.y() + py * rp.trussCross);
                }
            }
        }
        p.setZ(p.z() + rp.mountZOffset);   // fine height nudge (e.g. followspot on top)
        return p;
    }

    // Boom mount: rides a pipe pipe at pipeOffset up from the base, nudged to the
    // pipe surface in the facing direction. Derived so it follows the pipe.
    const Pipe *bm = (rp.pipeId != Pipe::invalidId()) ? m_pipes.value(rp.pipeId, nullptr) : nullptr;
    if (bm != nullptr)
    {
        QVector3D p = bm->positionAt(rp.pipeOffset);   // pipe centre at that height
        const double th = qDegreesToRadians(double(rp.pipeAngle));
        const float r = bm->diameter() * 0.5f;
        p.setX(p.x() + r * float(qSin(th)));   // 0° = downstage (-Y)
        p.setY(p.y() - r * float(qCos(th)));
        p.setZ(p.z() + rp.mountZOffset);
        return p;
    }

    // Tower-shelf mount: sits on a tower shelf at (towerU, towerV) in the
    // footprint, at the shelf height. Derived so it follows the tower.
    const Tower *tw = (rp.towerId != Tower::invalidId()) ? m_towers.value(rp.towerId, nullptr) : nullptr;
    if (tw != nullptr)
    {
        QVector3D p;
        const QPointF at = tw->toWorld(QPointF(double(tw->originX() + rp.towerU),
                                               double(tw->originY() + rp.towerV)));
        if (rp.towerMountSide == FixtureRigProps::TowerTop)
            p = QVector3D(float(at.x()), float(at.y()), tw->height());
        else if (rp.towerMountSide == FixtureRigProps::TowerBottom)
            p = QVector3D(float(at.x()), float(at.y()), 0.0f);
        else
            p = tw->shelfPos(rp.towerShelf, rp.towerU, rp.towerV);
        p.setZ(p.z() + rp.mountZOffset);
        // Hung (base on top) = hangs UNDER the shelf; drop it a little below.
        // Meaningless for Top/Bottom (nothing to hang under/from there) --
        // the context menu already forces mountingType back to FloorMounted
        // when picking either, so this only ever fires for a real shelf.
        if (rp.mountingType == Truss::TopHung)
            p.setZ(qMax(0.0f, p.z() - 0.15f));
        return p;
    }

    // Deck mount: standing on top of a platform. Keep the free XY, derive Z from
    // the platform's top height (+ offset) so it follows the platform.
    if (rp.onDeck())
    {
        const StagePlatform *pl = m_platforms.value(rp.deckPlatformId, nullptr);
        if (pl != nullptr && m_fixtureItems.contains(fid))
        {
            const QVector3D p = m_fixtureItems[fid].m_baseItem.m_position;   // mm
            const float base = platformBaseZ(pl->id());
            // Inside: measured up from the platform's floor, same as a riser
            // mount above -- a deck-mounted light can be in the box too.
            // On steps, the tread it stands on -- not the top of the flight.
            const float top = pl->isSteps() ? pl->topAt(p.x() / 1000.0f, p.y() / 1000.0f)
                                            : pl->height();
            if (rp.placement == FixtureRigProps::Inside)
                return QVector3D(p.x() / 1000.0f, p.y() / 1000.0f,
                                 base + qBound(0.0f, rp.deckHeightOffset, top));
            return QVector3D(p.x() / 1000.0f, p.y() / 1000.0f,
                             base + top + rp.deckHeightOffset);
        }
    }

    // Riser (platform) face mount: derive the world position from the platform
    // geometry so the fixture follows the riser. (metres)
    if (rp.onRiser())
    {
        const StagePlatform *pl = m_platforms.value(rp.riserPlatformId, nullptr);
        if (pl != nullptr)
        {
            if (rp.riserFace == FixtureRigProps::RiserTop)
            {
                const float base = platformBaseZ(pl->id());
                /* INSIDE the step, not on it.
                 *
                 * placement only told the RENDERER not to seat the fixture out
                 * onto the surface; the position was still derived as
                 * base + height, i.e. on the deck. So a light "inside" a
                 * clear-topped step still sat on the glass. Inside measures up
                 * from the platform's own floor instead, so 0 rests on the
                 * bottom of the box shining up through the top, and
                 * mountZOffset raises it within the box. Clamped, because a
                 * fixture that is inside something should not poke out of it. */
                const QPointF at = pl->toWorld(QPointF(double(pl->originX() + rp.riserU),
                                                       double(pl->originY() + rp.riserV)));
                if (rp.placement == FixtureRigProps::Inside)
                    return QVector3D(float(at.x()), float(at.y()),
                                     base + qBound(0.0f, rp.mountZOffset, pl->height()));
                return QVector3D(float(at.x()), float(at.y()), base + pl->height());
            }
            // Front (downstage) face: Y = the DOWNSTAGE edge (originY + depth —
            // originY is the upstage edge in this plan view), X across the
            // width, Z = up the face FROM the platform base (which may sit on a
            // lower platform, not the floor).
            const QPointF at = pl->toWorld(QPointF(double(pl->originX() + rp.riserU),
                                                   double(pl->originY() + pl->depth())));
            return QVector3D(float(at.x()), float(at.y()), platformBaseZ(pl->id()) + rp.riserV);
        }
    }

    // Studio frame: derived from the group's local frame (origin + Rz(rotation)
    // * groupLocal, see MonitorGroup::hasFrame) -- but only as a FALLBACK, once
    // none of the structural mounts above matched. This used to run FIRST,
    // unconditionally, which broke every truss/pipe/tower/riser-mounted fixture
    // silently: attaching a fixture to a truss (attachFixtureToTruss()) ALSO
    // makes it a member of that truss's own auto-created frame group, purely so
    // the Layers tree/canvas can select them together -- not to redefine how
    // the fixture is positioned. With frame-group checked first, that side
    // effect permanently overrode the real trussOffset-based position with
    // frame-local math that was never meant to compete with it, and dragging
    // (StructureStudioView::dragFixtureTo(), which checks frame-group first for
    // the same historical reason) silently moved the WRONG coordinate instead
    // of sliding it along the truss.
    const quint32 frameGid = fixtureFrameGroup(fid);
    if (frameGid != 0)
        return groupLocalToWorld(frameGid, rp.groupLocal);

    // Free-placed: stored X/Y are in MILLIMETRES (see setFixturePosition callers,
    // which pass raw mm), but this function must return METRES to match the truss
    // branch above and the target/platform world coordinates that callers (aim
    // solver, effect engine, Aim palette) subtract it from. Convert X/Y; Z is
    // already in metres (always 0 today).
    if (!m_fixtureItems.contains(fid))
        return QVector3D();   // free-placed with nowhere recorded to be
    const QVector3D p = m_fixtureItems[fid].m_baseItem.m_position;
    return QVector3D(p.x() / 1000.0f, p.y() / 1000.0f, p.z());
}

/*********************************************************************
 * Load & Save
 *********************************************************************/

bool MonitorProperties::loadXML(QXmlStreamReader &root, const Doc *mainDocument)
{
    if (root.name() != KXMLQLCMonitorProperties)
    {
        qWarning() << Q_FUNC_INFO << "Monitor node not found";
        return false;
    }

    QXmlStreamAttributes attrs = root.attributes();

    if (attrs.hasAttribute(KXMLQLCMonitorDisplay) == false)
    {
        qWarning() << Q_FUNC_INFO << "Cannot determine Monitor display mode !";
        return false;
    }
    // The apron's deck is made once the platforms and the stage are in.
    QScopedValueRollback<bool> loading(m_loadingXml, true);
    m_listOrderDraws = false;       // until it says so (DrawOrder)
    m_drawOrder.clear();
    bool stagePiecesRead = false;
    quint32 stagePiecesLayer = defaultLayerId;     // a show from 0.6

    setDisplayMode(DisplayMode(attrs.value(KXMLQLCMonitorDisplay).toString().toInt()));
    if (attrs.hasAttribute(KXMLQLCMonitorShowLabels))
    {
        if (attrs.value(KXMLQLCMonitorShowLabels).toString() == "1")
            setLabelsVisible(true);
        else
            setLabelsVisible(false);
    }
    if (attrs.hasAttribute(KXMLQLCMonitorLabelFields))
        setLabelFields(qBound(0, attrs.value(KXMLQLCMonitorLabelFields).toString().toInt(), 255));

    if (attrs.hasAttribute(KXMLQLCMonitorAutoStageLooks))
        setAutoStageLooks(attrs.value(KXMLQLCMonitorAutoStageLooks).toString() == "1");

    if (attrs.hasAttribute(KXMLQLCMonitorLayoutLocked))
        setLayoutLocked(attrs.value(KXMLQLCMonitorLayoutLocked).toString() == "1");

    if (attrs.hasAttribute(KXMLQLCMonitorSnapDivisions))
        setSnapDivisions(attrs.value(KXMLQLCMonitorSnapDivisions).toString().toInt());

    if (attrs.hasAttribute(KXMLQLCMonitorAimSubjectHeight))
        setAimSubjectHeight(float(QLCFile::number(attrs.value(KXMLQLCMonitorAimSubjectHeight).toString())));
    if (attrs.hasAttribute(KXMLQLCMonitorOcclusionKinds))
        setOcclusionKinds(attrs.value(KXMLQLCMonitorOcclusionKinds).toString().toInt());
    if (attrs.hasAttribute(KXMLQLCMonitorOcclusionMinSize))
        setOcclusionMinSize(float(QLCFile::number(attrs.value(KXMLQLCMonitorOcclusionMinSize).toString())));
    if (attrs.hasAttribute(KXMLQLCMonitorLightMapHeight))
        setLightMapHeight(float(QLCFile::number(attrs.value(KXMLQLCMonitorLightMapHeight).toString())));
    if (attrs.hasAttribute(KXMLQLCMonitorLightMapDarkLux))
        setLightMapDarkLux(float(QLCFile::number(attrs.value(KXMLQLCMonitorLightMapDarkLux).toString())));

    if (attrs.hasAttribute(KXMLQLCMonitorOriginX) || attrs.hasAttribute(KXMLQLCMonitorOriginY))
        setStageOrigin(QPointF(QLCFile::number(attrs.value(KXMLQLCMonitorOriginX).toString()),
                               QLCFile::number(attrs.value(KXMLQLCMonitorOriginY).toString())));

    /* The stage marks as a show saved them before they were stage pieces
       (Show ▸ Stage marks): read into the pieces below, unless the show has
       its StagePieces too. */
    if (attrs.hasAttribute(KXMLQLCMonitorStageMarks))
        setStageMarks(attrs.value(KXMLQLCMonitorStageMarks).toString().toInt() & 0x0F);
    if (attrs.hasAttribute(KXMLQLCMonitorCurtainLineY))
        setCurtainLineY(QLocale::c().toFloat(attrs.value(KXMLQLCMonitorCurtainLineY).toString()));
    if (attrs.hasAttribute(KXMLQLCMonitorNumberLineY))
        setNumberLineY(QLocale::c().toFloat(attrs.value(KXMLQLCMonitorNumberLineY).toString()));
    if (attrs.hasAttribute(KXMLQLCMonitorTargetPositions))
        setTargetPositionsVisible(attrs.value(KXMLQLCMonitorTargetPositions).toString().toInt() != 0);
    // An object's own lock is its own (migrateLegacyLocks()).
    m_itemLocksOwn = attrs.value(KXMLQLCMonitorItemLocks).toString().toInt() != 0;

    while (root.readNextStartElement())
    {
        QXmlStreamAttributes tAttrs = root.attributes();
        if (root.name() == KXMLQLCMonitorFont)
        {
            QFont fn;
            fn.fromString(root.readElementText());
            setFont(fn);
        }
        else if (root.name() == KXMLQLCMonitorChannels)
            setChannelStyle(ChannelStyle(root.readElementText().toInt()));
        else if (root.name() == KXMLQLCMonitorValues)
            setValueStyle(ValueStyle(root.readElementText().toInt()));
        else if (root.name() == KXMLQLCMonitorCommonBackground)
            setCommonBackgroundImage(mainDocument->denormalizeComponentPath(root.readElementText()));
        else if (root.name() == KXMLQLCMonitorBgColor)
            setCommonBackgroundColor(QColor(root.readElementText()));
        else if (root.name() == KXMLQLCMonitorCustomBgItem)
        {
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemID))
            {
                quint32 fid = tAttrs.value(KXMLQLCMonitorItemID).toString().toUInt();
                setCustomBackgroundItem(fid, mainDocument->denormalizeComponentPath(root.readElementText()));
            }
        }
        else if (root.name() == KXMLQLCMonitorGrid)
        {
            /* The extent in the show's unit: whole numbers in Width/Height/
               Depth (all older readers understand), the exact value -- a
               stage converted between metres and feet -- in Exact*. Read as
               a number, not an int: "32.8084" read with toInt() was 0. */
            // One no stage has (a damaged number): the default, too.
            auto extent = [&tAttrs](const QString &exact, const QString &whole, double def) {
                double v = def;
                if (tAttrs.hasAttribute(exact))
                    v = QLocale::c().toDouble(tAttrs.value(exact).toString());
                else if (tAttrs.hasAttribute(whole))
                    v = QLocale::c().toDouble(tAttrs.value(whole).toString());
                return v >= 0 && v <= 100000 ? v : def;
            };
            double w = extent(KXMLQLCMonitorGridExactWidth, KXMLQLCMonitorGridWidth, 5);
            double h = extent(KXMLQLCMonitorGridExactHeight, KXMLQLCMonitorGridHeight, 3);
            double d = (tAttrs.hasAttribute(KXMLQLCMonitorGridDepth)
                        || tAttrs.hasAttribute(KXMLQLCMonitorGridExactDepth))
                    ? extent(KXMLQLCMonitorGridExactDepth, KXMLQLCMonitorGridDepth, 5)
                    : h; // backward compatibility

            if (tAttrs.hasAttribute(KXMLQLCMonitorGridUnits))
                setGridUnits(GridUnits(tAttrs.value(KXMLQLCMonitorGridUnits).toString().toInt()));

            if (tAttrs.hasAttribute(KXMLQLCMonitorGridSubdiv))
                setGridSubdivisions(tAttrs.value(KXMLQLCMonitorGridSubdiv).toString().toInt());

            if (tAttrs.hasAttribute(KXMLQLCMonitorPointOfView))
                setPointOfView(PointOfView(tAttrs.value(KXMLQLCMonitorPointOfView).toString().toInt()));
            else
                setPointOfView(Undefined);

            setGridSize(QVector3D(float(w), float(h), float(d)));
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCMonitorStageItem)
        {
            setStageType(StageType(root.readElementText().toInt()));
        }
        else if (root.name() == KXMLQLCMonitorStagePieces)
        {
            stagePiecesLayer = tAttrs.value(QStringLiteral("Layer")).toUInt();
            loadStagePieces(root);
            stagePiecesRead = true;
        }
        else if (root.name() == KXMLQLCMonitorFixtureItem)
        {
            // Fixture ID is mandatory. Skip the whole entry if not found.
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemID) == false)
            {
                root.skipCurrentElement();
                continue;
            }

            PreviewItem item;
            quint32 fid = tAttrs.value(KXMLQLCMonitorItemID).toString().toUInt();
            quint16 headIndex = 0;
            quint16 linkedIndex = 0;
            QVector3D pos(0, 0, 0);
            QVector3D rot(0, 0, 0);

            item.m_flags = 0;
            item.m_zoom = 0;

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureHeadIndex))
                headIndex = tAttrs.value(KXMLQLCMonitorFixtureHeadIndex).toString().toUInt();

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureLinkedIndex))
            {
                linkedIndex = tAttrs.value(KXMLQLCMonitorFixtureLinkedIndex).toString().toUInt();

                if (tAttrs.hasAttribute(KXMLQLCMonitorItemName))
                    item.m_name = tAttrs.value(KXMLQLCMonitorItemName).toString();
            }

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemXPosition))
                pos.setX(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemXPosition).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemYPosition))
                pos.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemYPosition).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemZPosition))
            {
                double z = QLCFile::number(tAttrs.value(KXMLQLCMonitorItemZPosition).toString());
                /* Z is METRES (X/Y are millimetres -- see fixtureRigPosition).
                   A run of builds wrote millimetres into it, so workspaces in
                   the wild carry hang heights of 2500 "metres": the fixture is
                   drawn kilometres above the stage and simply cannot be found
                   in the elevation views. No venue is 100 m tall, so anything
                   past that is confidently the mm bug -- repair it on load
                   rather than making the operator hunt for an invisible light. */
                if (qAbs(z) > 100.0)
                    z /= 1000.0;
                pos.setZ(z);
            }
            item.m_position = pos;

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureRotation)) // check legacy first
            {
                rot.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorFixtureRotation).toString()));
            }
            else
            {
                if (tAttrs.hasAttribute(KXMLQLCMonitorItemXRotation))
                    rot.setX(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemXRotation).toString()));
                if (tAttrs.hasAttribute(KXMLQLCMonitorItemYRotation))
                    rot.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemYRotation).toString()));
                if (tAttrs.hasAttribute(KXMLQLCMonitorItemZRotation))
                    rot.setZ(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemZRotation).toString()));
            }
            item.m_rotation = rot;

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureGelColor))
                item.m_color = QColor(tAttrs.value(KXMLQLCMonitorFixtureGelColor).toString());

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureFixedZoom))
                item.m_zoom = tAttrs.value(KXMLQLCMonitorFixtureFixedZoom).toString().toInt();

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureHiddenFlag))
                item.m_flags |= HiddenFlag;
            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureInvPanFlag))
                item.m_flags |= InvertedPanFlag;
            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureInvTiltFlag))
                item.m_flags |= InvertedTiltFlag;
            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureVertStrip))
                item.m_flags |= VerticalStripFlag;

            /* A fixed zoom is a beam angle. Before 0.3.0 a mounted fixture's
               rebuilt plot item left its zoom and flags uninitialised (test
               matrix SA1), and shows saved them: FixedZoom="1804114660" with
               Hidden / InvertedPan / InvertedTilt that nobody set. An angle no
               lens has is that garbage, and so are the flags that came with
               it: drop both, or the light opens hidden and inverted in a 3D
               view. */
            if (item.m_zoom < 0 || item.m_zoom > 360)
            {
                qDebug() << "[Monitor] fixture" << fid << "had an uninitialised fixed zoom"
                         << item.m_zoom << "and flags" << item.m_flags << "-- cleared";
                item.m_zoom = 0;
                item.m_flags = 0;
            }

            // Layer & group membership are per-fixture (base item) properties.
            if (headIndex == 0 && linkedIndex == 0
                    && tAttrs.hasAttribute(KXMLQLCMonitorFixtureLayerId))
                item.m_layerId = tAttrs.value(KXMLQLCMonitorFixtureLayerId).toString().toUInt();
            if (headIndex == 0 && linkedIndex == 0
                    && tAttrs.hasAttribute(KXMLQLCMonitorFixtureGroupId))
                item.m_groupId = tAttrs.value(KXMLQLCMonitorFixtureGroupId).toString().toUInt();
            if (headIndex == 0 && linkedIndex == 0)
            {
                item.m_unit = tAttrs.value(KXMLQLCMonitorFixtureUnit).toString().toInt();
                item.m_channel = tAttrs.value(KXMLQLCMonitorFixtureChannel).toString().toInt();
                item.m_purpose = tAttrs.value(KXMLQLCMonitorFixturePurpose).toString();
            }

            setFixtureItem(fid, headIndex, linkedIndex, item);
            root.skipCurrentElement();

        }
        else if (root.name() == KXMLQLCMonitorMeshItem)
        {
            // Item ID is mandatory. Skip the whole entry if not found.
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemID) == false)
            {
                root.skipCurrentElement();
                continue;
            }

            PreviewItem item;
            quint32 itemID = tAttrs.value(KXMLQLCMonitorItemID).toString().toUInt();
            QVector3D pos(0, 0, 0);
            QVector3D rot(0, 0, 0);
            QVector3D scale(1.0, 1.0, 1.0);

            item.m_flags = 0;

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemXPosition))
                pos.setX(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemXPosition).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemYPosition))
                pos.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemYPosition).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemZPosition))
            {
                double z = QLCFile::number(tAttrs.value(KXMLQLCMonitorItemZPosition).toString());
                /* Z is METRES (X/Y are millimetres -- see fixtureRigPosition).
                   A run of builds wrote millimetres into it, so workspaces in
                   the wild carry hang heights of 2500 "metres": the fixture is
                   drawn kilometres above the stage and simply cannot be found
                   in the elevation views. No venue is 100 m tall, so anything
                   past that is confidently the mm bug -- repair it on load
                   rather than making the operator hunt for an invisible light. */
                if (qAbs(z) > 100.0)
                    z /= 1000.0;
                pos.setZ(z);
            }
            item.m_position = pos;

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemXRotation))
                rot.setX(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemXRotation).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemYRotation))
                rot.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemYRotation).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemZRotation))
                rot.setZ(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemZRotation).toString()));
            item.m_rotation = rot;

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemXScale))
                scale.setX(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemXScale).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemYScale))
                scale.setY(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemYScale).toString()));
            if (tAttrs.hasAttribute(KXMLQLCMonitorItemZScale))
                scale.setZ(QLCFile::number(tAttrs.value(KXMLQLCMonitorItemZScale).toString()));
            item.m_scale = scale;

            if (tAttrs.hasAttribute(KXMLQLCMonitorFixtureHiddenFlag))
                item.m_flags |= HiddenFlag;

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemRes))
                item.m_resource = tAttrs.value(KXMLQLCMonitorItemRes).toString();

            if (tAttrs.hasAttribute(KXMLQLCMonitorItemName))
                item.m_name = tAttrs.value(KXMLQLCMonitorItemName).toString();

            m_genericItems[itemID] = item;
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCMonitorLayer)
        {
            QXmlStreamAttributes a = root.attributes();
            MonitorLayer l;
            l.id      = a.value(KXMLQLCMonitorLayerID).toUInt();
            l.name    = a.value(KXMLQLCMonitorLayerName).toString();
            // Absent Visible defaults to true (older files / hand edits).
            l.visible = a.hasAttribute(KXMLQLCMonitorLayerVisible)
                            ? a.value(KXMLQLCMonitorLayerVisible).toInt() != 0
                            : true;
            l.locked  = a.value(KXMLQLCMonitorLayerLocked).toInt() != 0;
            // Absent Labels defaults to true (older files / hand edits).
            l.labels  = a.hasAttribute(QStringLiteral("Labels"))
                            ? a.value(QStringLiteral("Labels")).toInt() != 0
                            : true;
            l.order   = a.value(KXMLQLCMonitorLayerOrder).toInt();
            if (l.name.isEmpty())
                l.name = (l.id == defaultLayerId) ? QStringLiteral("Default")
                                                  : QStringLiteral("Layer %1").arg(l.id);
            m_layers.insert(l.id, l); // overwrites the pristine Default if id 0
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCMonitorDrawOrder)
        {
            m_listOrderDraws = true;
            m_drawOrder = root.readElementText().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        }
        else if (root.name() == KXMLQLCMonitorActiveLayer)
        {
            m_activeLayerId = root.attributes().value(KXMLQLCMonitorLayerID).toUInt();
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCMonitorGroup)
        {
            QXmlStreamAttributes a = root.attributes();
            const quint32 gid = a.value(KXMLQLCMonitorGroupID).toUInt();
            if (gid != 0)
            {
                MonitorGroup g;
                g.id            = gid;
                g.name          = a.value(KXMLQLCMonitorGroupName).toString();
                g.layerId       = a.value(KXMLQLCMonitorGroupLayer).toUInt();
                g.parentGroupId = a.value(KXMLQLCMonitorGroupParent).toUInt();
                g.anchorKind    = a.value(QStringLiteral("AnchorKind")).toString();
                g.anchorId      = a.value(QStringLiteral("AnchorId")).toUInt();
                g.locked        = a.value(QStringLiteral("Locked")).toInt() != 0;
                g.assembly      = a.value(QStringLiteral("Assembly")).toInt() != 0;
                g.hasFrame      = a.value(QStringLiteral("Frame")).toInt() != 0;
                if (g.hasFrame)
                {
                    g.origin   = QVector3D(float(QLCFile::number(a.value(QStringLiteral("OX")))),
                                           float(QLCFile::number(a.value(QStringLiteral("OY")))),
                                           float(QLCFile::number(a.value(QStringLiteral("OZ")))));
                    g.rotation = float(QLCFile::number(a.value(QStringLiteral("Rot"))));
                }
                if (a.hasAttribute(QStringLiteral("BoundFG")))
                {
                    g.boundFxGroup = a.value(QStringLiteral("BoundFG")).toUInt();
                    g.pitchX = float(QLCFile::number(a.value(QStringLiteral("PitchX"))));
                    g.pitchY = float(QLCFile::number(a.value(QStringLiteral("PitchY"))));
                }
                if (g.name.isEmpty())
                    g.name = QStringLiteral("Group %1").arg(gid);
                m_groups.insert(gid, g);
            }
            root.skipCurrentElement();
        }
        else if (root.name() == QStringLiteral("CameraView"))
        {
            const QXmlStreamAttributes a = root.attributes();
            CameraView v;
            v.name = a.value(QStringLiteral("Name")).toString();
            v.plane = a.value(QStringLiteral("Plane")).toInt();
            v.rotation = a.value(QStringLiteral("Rot")).toInt();
            v.azimuth = QLCFile::number(a.value(QStringLiteral("Az")));
            v.elevation = QLCFile::number(a.value(QStringLiteral("El")));
            v.zoomed = a.value(QStringLiteral("Zoomed")).toInt() != 0;
            v.scale = QLCFile::number(a.value(QStringLiteral("Scale")));
            v.originX = QLCFile::number(a.value(QStringLiteral("OX")));
            v.originY = QLCFile::number(a.value(QStringLiteral("OY")));
            v.width = a.value(QStringLiteral("W")).toInt();
            v.height = a.value(QStringLiteral("H")).toInt();
            if (!v.name.isEmpty() && cameraViewIndex(v.name) < 0)
                m_cameraViews.append(v);
            root.skipCurrentElement();
        }
        else if (root.name() == QStringLiteral("NoLightZone"))
        {
            NoLightZone z;
            if (NoLightZone::loadXML(root, z) && !m_zones.contains(z.id))
                m_zones.insert(z.id, z);
        }
        else if (root.name() == QStringLiteral("HouseArea"))
        {
            HouseArea a;
            if (HouseArea::loadXML(root, a) && !hasHouseArea(a.id))
                setHouseArea(a);
        }
        else if (root.name() == QStringLiteral("MonitorImage")
                 || root.name() == QStringLiteral("FloorNumberLine"))
        {
            QXmlStreamAttributes a = root.attributes();
            MonitorImage img;
            img.numberLine = root.name() == QStringLiteral("FloorNumberLine");
            if (const float every = float(QLCFile::number(a.value(QStringLiteral("Spacing")))); every > 0.0f)
                img.spacing = every;
            img.id      = a.value(QStringLiteral("ID")).toUInt();
            img.name    = a.value(QStringLiteral("Name")).toString();
            // Saved relative to the show when it's in the show's folder.
            img.source  = a.value(QStringLiteral("Source")).toString();
            if (mainDocument != NULL && !img.source.isEmpty())
                img.source = mainDocument->denormalizeComponentPath(img.source);
            img.plane   = a.value(QStringLiteral("Plane")).toInt();
            img.originX = float(QLCFile::number(a.value(QStringLiteral("X"))));
            img.originY = float(QLCFile::number(a.value(QStringLiteral("Y"))));
            img.originZ = float(QLCFile::number(a.value(QStringLiteral("Z"))));
            img.width   = float(QLCFile::number(a.value(QStringLiteral("W"))));
            img.height  = float(QLCFile::number(a.value(QStringLiteral("H"))));
            img.rotation = float(QLCFile::number(a.value(QStringLiteral("Rot"))));
            img.layerId = a.value(QStringLiteral("LayerId")).toUInt();
            img.groupId = a.value(QStringLiteral("GroupId")).toUInt();
            img.locked  = a.value(QStringLiteral("Locked")).toInt() != 0;
            if (img.name.isEmpty())
                img.name = img.numberLine ? tr("Number Line") : QStringLiteral("Image %1").arg(img.id + 1);
            m_images.insert(img.id, img);
            root.skipCurrentElement();
        }
        else if (root.name() == QStringLiteral("Truss"))
        {
            Truss *t = new Truss(nextTrussId(), this);
            if (t->loadXML(root))
            {
                // Saved relative to the show when it's in the show's folder.
                if (mainDocument != NULL && !t->sockPattern().isEmpty())
                    t->setSockPattern(mainDocument->denormalizeComponentPath(t->sockPattern()));
                m_trusses.insert(t->id(), t);
            }
            else
                delete t;
        }
        else if (root.name() == QStringLiteral("StagePlatform"))
        {
            StagePlatform *p = new StagePlatform(nextPlatformId(), this);
            // Ids now come from the file, so a malformed/hand-edited workspace
            // can repeat one. insert() would overwrite and leak the first.
            if (p->loadXML(root) && !m_platforms.contains(p->id()))
            {
                m_platforms.insert(p->id(), p);
            }
            else
            {
                qWarning() << "Discarding stage platform with missing or duplicate id" << p->id();
                delete p;
            }
        }
        else if (root.name() == QStringLiteral("Pipe") || root.name() == QStringLiteral("Boom"))
        {
            Pipe *b = new Pipe(nextPipeId(), this);
            if (b->loadXML(root) && !m_pipes.contains(b->id()))
            {
                m_pipes.insert(b->id(), b);
            }
            else
            {
                qWarning() << "Discarding pipe with missing or duplicate id" << b->id();
                delete b;
            }
        }
        else if (root.name() == QStringLiteral("Stand"))
        {
            Stand *s = new Stand(nextStandId(), this);
            if (s->loadXML(root) && !m_stands.contains(s->id()))
            {
                m_stands.insert(s->id(), s);
            }
            else
            {
                qWarning() << "Discarding stand with missing or duplicate id" << s->id();
                delete s;
            }
        }
        else if (root.name() == KXMLScenery)
        {
            Scenery *s = new Scenery(nextSceneryId(), this);
            if (s->loadXML(root) && !m_sceneries.contains(s->id()))
            {
                m_sceneries.insert(s->id(), s);
                Fixture::invalidateGuesses(this);
            }
            else
            {
                qWarning() << "Discarding scenery with missing or duplicate id" << s->id();
                delete s;
            }
        }
        else if (root.name() == QStringLiteral("Hanger"))
        {
            const quint32 hid = root.attributes().value(QStringLiteral("ID")).toUInt();
            Hanger *h = new Hanger(hid, this);
            if (h->loadXML(root) && !m_hangers.contains(hid))
                m_hangers.insert(hid, h);
            else
            {
                qWarning() << "Discarding hanger with duplicate id" << hid;
                delete h;
            }
        }
        else if (root.name() == QStringLiteral("Tower"))
        {
            Tower *t = new Tower(nextTowerId(), this);
            if (t->loadXML(root) && !m_towers.contains(t->id()))
            {
                if (mainDocument != NULL && !t->facesPattern().isEmpty())
                    t->setFacesPattern(mainDocument->denormalizeComponentPath(t->facesPattern()));
                m_towers.insert(t->id(), t);
            }
            else
            {
                qWarning() << "Discarding tower with missing or duplicate id" << t->id();
                delete t;
            }
        }
        else if (root.name() == QStringLiteral("Blocking"))
        {
            // A blocking set (docs/design/BLOCKING.md); the targets carry
            // where they stand in it.
            const QXmlStreamAttributes a = root.attributes();
            const quint32 id = a.value(QStringLiteral("ID")).toUInt();
            if (id != defaultBlocking() && id < currentBlockingMarker())
                m_blockingSets.insert(id, a.value(QStringLiteral("Name")).toString());
            root.skipCurrentElement();
        }
        else if (root.name() == QStringLiteral("FocusObservation"))
        {
            FocusObservation o;
            if (o.loadXML(root))
                m_focusObservations.append(o);
        }
        else if (root.name() == QStringLiteral("StageTarget"))
        {
            StageTarget *t = new StageTarget(nextStageTargetId(), this);
            if (t->loadXML(root) && !m_stageTargets.contains(t->id()))
            {
                m_stageTargets.insert(t->id(), t);
            }
            else
            {
                qWarning() << "Discarding stage target with missing or duplicate id" << t->id();
                delete t;
            }
        }
        else if (root.name() == QStringLiteral("HeadLayout"))
        {
            // Key="Mfr|Model|Mode" Cols Rows, and "c,r c,r ..." per head.
            const QXmlStreamAttributes a = root.attributes();
            HeadLayout l;
            l.key = a.value("Key").toString();
            l.size = QSize(a.value("Cols").toInt(), a.value("Rows").toInt());
            const QStringList cells = root.readElementText().split(QLatin1Char(' '), Qt::SkipEmptyParts);
            foreach (const QString &c, cells)
            {
                const QStringList xy = c.split(QLatin1Char(','));
                l.cells << QPoint(xy.value(0).toInt(), xy.value(1, QStringLiteral("-1")).toInt());
            }
            if (l.isValid())
                setHeadLayout(l);
        }
        else if (root.name() == QStringLiteral("GoboSwap"))
        {
            const QXmlStreamAttributes a = root.attributes();
            const int slot = a.value("Slot").toInt();
            /* A name in the gobo library, or a picture of the show's own
               saved relative to it (saveXML(), Collect for Transfer) */
            QString image = a.value("Image").toString();
            if (mainDocument != NULL && !image.isEmpty() && QFileInfo(image).isRelative()
                && GoboLibrary::resolve(image).isEmpty())
            {
                const QString beside = mainDocument->denormalizeComponentPath(image);
                if (QFileInfo(beside).isFile())
                    image = beside;
            }
            if (slot >= 0 && slot <= 255)
            {
                setGoboSwap(a.value("Fixture").toUInt(), a.value("Channel").toUInt(),
                            uchar(slot), image);
                // What the loaded glass is called (newer shows; optional).
                setGoboName(a.value("Fixture").toUInt(), a.value("Channel").toUInt(),
                            uchar(slot), a.value("Name").toString());
            }
            root.skipCurrentElement();
        }
        else if (root.name() == QStringLiteral("FixtureRig"))
        {
            QXmlStreamAttributes a = root.attributes();
            quint32 fid = a.value("FID").toUInt();
            FixtureRigProps rp;
            // No Truss attribute means free-placed, which is what the default
            // (Truss::invalidId()) encodes. toUInt() on a missing attribute
            // returns 0 — a VALID truss id — which would make the fixture read
            // as hung on truss 0 and flip the tilt sign in AimSolver.
            if (a.hasAttribute("Truss"))
                rp.trussId = a.value("Truss").toUInt();
            rp.trussOffset    = float(QLCFile::number(a.value("Offset")));
            rp.mountingType   = Truss::stringToMounting(a.value("Mounting").toString());
            rp.panZeroDir     = float(QLCFile::number(a.value("PanZero")));
            rp.panOffsetDeg   = float(QLCFile::number(a.value("PanOfs")));
            rp.tiltOffsetDeg  = float(QLCFile::number(a.value("TiltOfs")));
            rp.panInvert      = a.value("PanInv").toString() == QStringLiteral("1");
            rp.tiltInvert     = a.value("TiltInv").toString() == QStringLiteral("1");
            // No PanTurn: an older show, on the turn it always answered in.
            rp.panTurn        = a.value("PanTurn").toInt();
            if (a.hasAttribute("Lens"))
                rp.lensDeg = float(QLCFile::number(a.value("Lens")));
            rp.maskTop = float(QLCFile::number(a.value("MaskTop")));
            rp.maskBottom = float(QLCFile::number(a.value("MaskBottom")));
            rp.maskLeft = float(QLCFile::number(a.value("MaskLeft")));
            rp.maskRight = float(QLCFile::number(a.value("MaskRight")));
            rp.laserClass = a.value("LaserClass").toInt();
            if (a.hasAttribute("AimDown"))
            {
                rp.fixedAim = true;
                rp.aimDown = float(QLCFile::number(a.value("AimDown")));
            }
            if (a.hasAttribute("Riser"))
            {
                rp.riserPlatformId = a.value("Riser").toUInt();
                rp.riserFace       = a.value("RiserFace").toInt();
                rp.riserU          = float(QLCFile::number(a.value("RiserU")));
                rp.riserV          = float(QLCFile::number(a.value("RiserV")));
            }
            if (a.hasAttribute("TrussSide"))
                rp.trussMountSide = a.value("TrussSide").toInt();
            if (a.hasAttribute("TrussCross"))
                rp.trussCross = float(QLCFile::number(a.value("TrussCross")));
            if (a.hasAttribute("TrussCrossY"))
                rp.trussCrossY = float(QLCFile::number(a.value("TrussCrossY")));
            if (a.hasAttribute("Placement"))
            {
                // Anything not a placement we still have (the retired Recessed
                // was 2) reads as OnSurface rather than as some other mode.
                const int pv = a.value("Placement").toInt();
                rp.placement = (pv == FixtureRigProps::Inside)
                             ? int(FixtureRigProps::Inside)
                             : int(FixtureRigProps::OnSurface);
            }
            if (a.hasAttribute("MountZ"))
                rp.mountZOffset = float(QLCFile::number(a.value("MountZ")));
            if (a.hasAttribute("Hanger"))
                rp.hangerId = a.value("Hanger").toUInt();
            if (a.hasAttribute("LEDs"))
                rp.lightLeds = qMax(-1, a.value("LEDs").toInt());
            if (a.hasAttribute("LEDLayout"))
                rp.lightLayout = qBound(-1, a.value("LEDLayout").toInt(), 1);
            if (a.hasAttribute("Glass"))
                rp.lightGlass = qBound(-1, a.value("Glass").toInt(), 1);
            if (a.hasAttribute("Flame"))
                rp.flameHeight = float(QLCFile::number(a.value("Flame")));
            if (a.hasAttribute("PixPath"))
                rp.pixelPath = qMax(0, a.value("PixPath").toInt());
            if (a.hasAttribute("PixTurns"))
                rp.pixelTurns = qMax(0.0f, float(QLCFile::number(a.value("PixTurns"))));
            if (a.hasAttribute("WandLen"))
                rp.wandLength = qMax(0.1f, float(QLCFile::number(a.value("WandLen"))));
            if (a.hasAttribute("WandStrip"))
                rp.wandStripLength = qMax(0.0f, float(QLCFile::number(a.value("WandStrip"))));
            if (a.hasAttribute("LedSupplyV"))
                rp.ledSupplyVolts = qMax(0.0f, float(QLCFile::number(a.value("LedSupplyV"))));
            if (a.hasAttribute("WandDia"))
                rp.wandDiameter = qMax(0.005f, float(QLCFile::number(a.value("WandDia"))));
            if (a.hasAttribute("WandTop"))
                rp.wandFromTop = a.value("WandTop").toInt() != 0;
            if (a.hasAttribute("HeldBy"))
                rp.heldBy = a.value("HeldBy").toUInt();
            if (a.hasAttribute("HoldH"))
                rp.holdHeight = float(QLCFile::number(a.value("HoldH")));
            if (a.hasAttribute("HoldTilt"))
                rp.holdTilt = float(QLCFile::number(a.value("HoldTilt")));
            if (a.hasAttribute("SprPts"))
                rp.sprinklePoints = qMax(1, a.value("SprPts").toInt());
            if (a.hasAttribute("SprPer"))
                rp.sprinkleSpansPerPoint = qMax(1, a.value("SprPer").toInt());
            if (a.hasAttribute("SprSpans"))
                rp.sprinkleSpans = PixelPath::sprinkleSpansFromString(a.value("SprSpans").toString());
            if (a.hasAttribute("StrAnchors"))
                rp.stringAnchors = PixelPath::stringAnchorsFromString(a.value("StrAnchors").toString());
            rp.locked = a.value("Locked").toInt() != 0;
            if (a.hasAttribute("Deck"))
            {
                rp.deckPlatformId   = a.value("Deck").toUInt();
                rp.deckHeightOffset = float(QLCFile::number(a.value("DeckH")));
            }
            if (a.hasAttribute("GLX") || a.hasAttribute("GLY") || a.hasAttribute("GLZ"))
                rp.groupLocal = QVector3D(float(QLCFile::number(a.value("GLX"))),
                                          float(QLCFile::number(a.value("GLY"))),
                                          float(QLCFile::number(a.value("GLZ"))));
            if (a.hasAttribute("SM"))
            {
                rp.studioMount = a.value("SM").toInt();
                rp.studioFaceChosen = true;
            }
            if (a.hasAttribute("SA")) rp.studioAngle = float(QLCFile::number(a.value("SA")));
            if (a.hasAttribute("ST")) rp.studioTilt = float(QLCFile::number(a.value("ST")));
            if (a.hasAttribute("SY")) rp.studioYaw = float(QLCFile::number(a.value("SY")));
            if (a.hasAttribute("SF")) rp.studioFlip = (a.value("SF").toInt() != 0);
            /* ST is the roll in the file's sense, as every show has always
               saved it: toward -H, which on the Back or Stage left face
               tipped the light DOWN. In memory a positive roll tips it up on
               any upright face (RigHeads::tiltSign()); converted here and
               back on save, so a show keeps every bar where it was, and an
               older qlcconsole still reads what this one writes. */
            if (!qFuzzyIsNull(rp.studioTilt))
                rp.studioTilt *= RigHeads::tiltSign(rp);
            if (a.hasAttribute("Boom"))
            {
                rp.pipeId     = a.value("Boom").toUInt();
                rp.pipeOffset = float(QLCFile::number(a.value("BoomOfs")));
                rp.pipeAngle  = float(QLCFile::number(a.value("BoomAng")));
            }
            if (a.hasAttribute("Tower"))
            {
                rp.towerId    = a.value("Tower").toUInt();
                rp.towerShelf = a.value("TShelf").toInt();
                rp.towerU     = float(QLCFile::number(a.value("TU")));
                rp.towerV     = float(QLCFile::number(a.value("TV")));
                // Absent in a file saved before Top/Bottom mounting existed --
                // defaults to TowerShelf (0), preserving old files' meaning.
                rp.towerMountSide = a.hasAttribute("TSide")
                    ? a.value("TSide").toInt() : FixtureRigProps::TowerShelf;
            }
            m_rigProps[fid] = rp;
            Fixture::invalidateGuesses(this);
            root.skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown MonitorProperties tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    // Guarantee the Default layer survives even if the file listed none, and
    // that the active layer references something that actually exists.
    ensureDefaultLayer();
    if (!m_layers.contains(m_activeLayerId))
        m_activeLayerId = defaultLayerId;

    /* MIGRATION: a show saved with Show ▸ Stage marks (attributes only).
       The marks it had on are the pieces shown, at the same places; with
       the curtain line on, the deck downstage of it was tinted as the
       apron, which is now the apron piece, Auto: the same deck, from the
       curtain line to the front. */
    if (!stagePiecesRead && (m_stageMarks & CurtainLineFlag))
        m_stageMarks |= ApronFlag;
    if (m_platforms.contains(m_apronPlatformId))
        m_apronPlatformId = 0xFFFFFFFF;     // a platform of the show's own: not the apron
    m_loadingXml = false;
    takeStagePiecesOffLayer(stagePiecesLayer);
    syncApron();

    // MIGRATION: the old single global background image is now a placeable Floor
    // image object. Convert it (once) so existing workspaces keep their plot.
    if (!m_commonBackgroundImage.isEmpty())
    {
        MonitorImage img;
        img.id     = nextImageId();
        img.name   = QStringLiteral("Background");
        img.source = m_commonBackgroundImage;
        img.plane  = MonitorImage::Floor;
        img.originX = 0.0f;
        img.originY = 0.0f;
        img.width   = m_gridSize.x();   // span the whole grid (metres/feet cells)
        img.height  = m_gridSize.z();
        m_images.insert(img.id, img);
        m_commonBackgroundImage.clear();
    }

    // Sync child-bar truss origins to their parents.
    recomputeChildTrusses();
    // Re-slave platform-anchored studio frames to their platforms.
    recomputeAnchoredFrames();
    // Give any structurally-mounted fixture that lost its plot item one back,
    // and drop any second mount left behind by an earlier attach.
    repairOrphanedMounts();
    // Re-agree riser faces with the planes their fixtures are drawn on.
    repairMountPlanes();
    // Fountains: what stands in one is in its group; flames get a fire height.
    Fountain::repair(mainDocument, this);

    return true;
}

void MonitorProperties::repairOrphanedMounts()
{
    /* A fixture can end up rigged on a truss/pipe/tower/riser while having no
       FxItem at all -- removeFixture() drops the item but leaves the rig props,
       so any path that takes a mounted fixture off the 2D plot strands it. The
       result is a fixture that is invisible everywhere the UI enumerates
       fixtureItemsID() (the Layers tree, the plot) while still being listed on
       its structure by the studio editor. stage-structures-demo.qxw shipped
       with exactly this: fixture 7 (an XL-450) mounted on truss 2 with no item.

       The mount already says where it is, so rebuild the item from
       fixtureRigPosition() (metres -> the mm this map stores) and let it show
       up again. */
    /* First: collapse any fixture carrying MORE THAN ONE structural mount down
       to its primary one. The mounts are mutually exclusive, but
       attachFixtureToTruss()/...ToTower() used to set their own id without
       clearing a previous one, so e.g. a fixture moved from a deck onto a truss
       kept both. Nothing crashed -- it just meant two different bits of code
       could pick two different structures for the same fixture, and the plot's
       double-click opened the wrong editor. */
    QMutableMapIterator<quint32, FixtureRigProps> mit(m_rigProps);
    while (mit.hasNext())
    {
        mit.next();
        FixtureRigProps rp = mit.value();
        const FixtureRigProps::MountKind keep = rp.primaryMount();
        if (keep == FixtureRigProps::NoMount)
            continue;
        const int mounts = int(rp.trussId != Truss::invalidId()) + int(rp.onPipe())
                         + int(rp.onTower()) + int(rp.onDeck()) + int(rp.onRiser())
                         + int(rp.onHanger());
        if (mounts < 2)
            continue;

        const quint32 truss = rp.trussId, pipe = rp.pipeId, tower = rp.towerId;
        const quint32 deck = rp.deckPlatformId, riser = rp.riserPlatformId;
        const quint32 hanger = rp.hangerId;
        rp.clearMounts();
        switch (keep)
        {
        case FixtureRigProps::HangerMount: rp.hangerId = hanger;      break;
        case FixtureRigProps::TrussMount: rp.trussId = truss;         break;
        case FixtureRigProps::PipeMount:  rp.pipeId = pipe;           break;
        case FixtureRigProps::TowerMount: rp.towerId = tower;         break;
        case FixtureRigProps::DeckMount:  rp.deckPlatformId = deck;   break;
        case FixtureRigProps::RiserMount: rp.riserPlatformId = riser; break;
        default: break;
        }
        mit.setValue(rp);
        qDebug() << "[Monitor] fixture" << mit.key() << "carried" << mounts
                 << "structural mounts; kept the one it is drawn on";
    }

    QMapIterator<quint32, FixtureRigProps> it(m_rigProps);
    while (it.hasNext())
    {
        it.next();
        const quint32 fid = it.key();
        const FixtureRigProps &rp = it.value();
        if (m_fixtureItems.contains(fid))
            continue;
        if (rp.trussId == Truss::invalidId() && !rp.onPipe() && !rp.onTower()
            && !rp.onRiser() && !rp.onDeck())
            continue;

        const QVector3D w = fixtureRigPosition(fid);   // metres, from the mount
        PreviewItem item;
        item.m_position = QVector3D(w.x() * 1000.0f, w.y() * 1000.0f, w.z());
        m_fixtureItems[fid].m_baseItem = item;
        qDebug() << "[Monitor] rebuilt the missing plot item for mounted fixture"
                 << fid << "at" << w;
    }
}

void MonitorProperties::repairMountPlanes()
{
    /* A riser mount stores which surface of the step it is on TWICE: riserFace
       decides where fixtureRigPosition() puts it, studioMount decides which
       plane it is drawn in. They are numbered oppositely and, before
       FixtureRigProps::setStudioMount() existed, every "Face" control in the UI
       wrote one and left the other -- so a strip could be positioned along a
       step's front nosing while being drawn flat on its tread, firing up.

       That is not a rendering bug and no amount of looking at the renderer
       finds it: both halves do exactly what they are told by a fixture that is
       telling them two different things. Reconcile it here, on load, so every
       file already carrying the contradiction comes right.

       riserFace wins, because it is the half with consequences beyond drawing:
       it is what the position is derived from, and the position is the half
       that was observably correct.

       studioMount 2 (Side) is left alone. The riser model has a front and a
       top and no third surface, so a strip run along a step's END is not a
       contradiction to resolve -- it is something this model cannot say.

       A deck mount has no face to disagree about, but it has the same stray
       default a riser does: studioMount is 1 ("front face") unless something
       set it otherwise, because that is FixtureRigProps' general default, not
       anything chosen for a deck. A fixture never walked through the Face
       combo (drag to a platform is the common path, not the properties
       dialog) keeps that wrong default forever: fixtureBoxCorners() builds
       its box on the Front/face axes -- seats it along world Y instead of
       lifting it along Z, and swaps Height for Depth as the vertical extent
       -- so Top (X-Y) still looks right while Front (X-Z) shows it
       straddling the deck surface instead of standing on it ("front view of
       UST1 is STILL putting it off the platform .. when the top view shows
       it's clearly entirely on the platform"). Correct that specific stray
       default to 0 (Top); Side (2) is left alone exactly as a riser's is --
       a fixture deliberately lying on its side on the deck is a real fixture,
       not the accident 1 always is.

       A truss or pipe mount has the same stray default again, but the
       correct plane now depends on which way the thing it's mounted to
       runs: fillOrientationCombo() already treats a HORIZONTAL truss/pipe
       like a deck -- "On top" / "Underhung" -- because a fixture riding a
       horizontal bar lifts or hangs along Z exactly as one sitting on a
       platform does, so studioMount needs the same Top correction there.
       A VERTICAL truss/pipe is different: fillOrientationCombo() offers
       "Sideways (clamped)" / "Upright (on top)", the fixture's free axis
       is Z, and the default Front/face plane (1) is already the right one
       -- that is why fixtures mounted straight onto a tower or vertical
       truss render correctly with no correction at all. Only the
       horizontal case is stray; Side (2) is, again, left alone. */
    QMutableMapIterator<quint32, FixtureRigProps> it(m_rigProps);
    while (it.hasNext())
    {
        it.next();
        FixtureRigProps rp = it.value();
        repairMountPlane(rp);
        it.setValue(rp);
    }
}

HeadLayout MonitorProperties::headLayoutFor(const Fixture *fx) const
{
    const QString key = HeadLayout::keyFor(fx);
    if (key.isEmpty())
        return HeadLayout();
    {
        QMutexLocker lock(&m_headLayoutMutex);
        if (m_headLayouts.contains(key))
            return m_headLayouts.value(key);
    }
    const HeadLayout lib = HeadLayoutLibrary::load(key);
    if (lib.isValid())
        return lib;
    return HeadLayout::headOrder(fx);
}

bool MonitorProperties::hasHeadLayout(const Fixture *fx) const
{
    const QString key = HeadLayout::keyFor(fx);
    return !key.isEmpty() && (hasShowHeadLayout(key) || HeadLayoutLibrary::load(key).isValid());
}

bool MonitorProperties::hasShowHeadLayout(const QString &key) const
{
    QMutexLocker lock(&m_headLayoutMutex);
    return m_headLayouts.contains(key);
}

void MonitorProperties::setHeadLayout(const HeadLayout &layout)
{
    BetweenFrames hold(m_inDoc);
    if (!layout.isValid())
        return;
    {
        QMutexLocker lock(&m_headLayoutMutex);
        auto it = m_headLayouts.constFind(layout.key);
        if (it != m_headLayouts.constEnd() && it.value() == layout)
            return;
        m_headLayouts.insert(layout.key, layout);
    }
    HeadLayoutLibrary::bumpGeneration();        // caches of resolved layouts
    hold.done();
    emit headLayoutChanged(layout.key);
}

QList<HeadLayout> MonitorProperties::headLayouts() const
{
    QMutexLocker lock(&m_headLayoutMutex);
    return m_headLayouts.values();
}

void MonitorProperties::setFixtureFace(FixtureRigProps &rp, FixtureRigProps::Face face) const
{
    const int mount = (face == FixtureRigProps::FaceTop || face == FixtureRigProps::FaceBottom) ? 0
                    : (face == FixtureRigProps::FaceFront || face == FixtureRigProps::FaceBack) ? 1 : 2;
    rp.setStudioMount(mount);
    rp.studioFaceChosen = true;
    rp.studioFlip = (face == FixtureRigProps::FaceBottom || face == FixtureRigProps::FaceBack
                     || face == FixtureRigProps::FaceStageRight);

    const Truss *t = (rp.trussId != Truss::invalidId()) ? m_trusses.value(rp.trussId, nullptr) : nullptr;
    if (t == nullptr || rp.placement == FixtureRigProps::Inside)
        return;
    const float half = t->width() * 0.5f;
    // +X is stage left, +Y downstage.
    if (t->type() == Truss::Vertical)
    {
        switch (face)
        {
        case FixtureRigProps::FaceFront:      rp.trussCrossY =  half; break;
        case FixtureRigProps::FaceBack:       rp.trussCrossY = -half; break;
        case FixtureRigProps::FaceStageLeft:  rp.trussCross  =  half; break;
        case FixtureRigProps::FaceStageRight: rp.trussCross  = -half; break;
        default: break;                      // its top or bottom: the run's ends
        }
        return;
    }

    if (face == FixtureRigProps::FaceTop || face == FixtureRigProps::FaceBottom)
    {
        rp.trussMountSide = (face == FixtureRigProps::FaceTop) ? FixtureRigProps::TopMounted
                                                               : FixtureRigProps::UnderHung;
        rp.trussCross = 0.0f;
        return;
    }
    /* A side of a horizontal run: across it, on the chord that faces that
       way -- when the run goes that way at all. A run up and down stage has
       no downstage chord; one across stage has no stage-left one. */
    const QPointF d = t->direction();
    const double dl = std::hypot(d.x(), d.y());
    if (dl <= 0.0)
        return;
    const double cx = -d.y() / dl, cy = d.x() / dl;   // the cross direction trussCross runs
    double along = 0.0;
    if (face == FixtureRigProps::FaceFront)          along = cy;
    else if (face == FixtureRigProps::FaceBack)      along = -cy;
    else if (face == FixtureRigProps::FaceStageLeft) along = cx;
    else                                             along = -cx;
    if (qAbs(along) < 0.5)
        return;
    rp.trussCross = (along > 0.0) ? half : -half;
    rp.trussMountSide = FixtureRigProps::Centered;
}

bool MonitorProperties::trussSideFace(const FixtureRigProps &rp, FixtureRigProps::Face &face) const
{
    const Truss *t = (rp.trussId != Truss::invalidId()) ? m_trusses.value(rp.trussId, nullptr) : nullptr;
    if (t == nullptr || t->type() == Truss::Vertical || rp.placement == FixtureRigProps::Inside)
        return false;
    if (qAbs(rp.trussCross) < qMax(0.02f, t->width() * 0.25f))
        return false;                       // on the centreline: hung under it
    const QPointF d = t->direction();
    const double dl = std::hypot(d.x(), d.y());
    if (dl <= 0.0)
        return false;
    // The way trussCross runs (as setFixtureFace() puts it): +X stage left, +Y downstage.
    const double s = (rp.trussCross > 0.0f) ? 1.0 : -1.0;
    const double ox = -d.y() / dl * s, oy = d.x() / dl * s;
    if (qAbs(oy) >= qAbs(ox))
        face = (oy > 0.0) ? FixtureRigProps::FaceFront : FixtureRigProps::FaceBack;
    else
        face = (ox > 0.0) ? FixtureRigProps::FaceStageLeft : FixtureRigProps::FaceStageRight;
    return true;
}

void MonitorProperties::repairMountPlane(FixtureRigProps &rp) const
{
    /* A fixture on a hanger hangs from its chain: it has no face, whatever it
       was given on what it hung from before. One left on the Top plane from
       an earlier truss mount was drawn lying on its side -- three of six
       lanterns on their hooks as dark squares beside three that looked like
       lanterns ("why do the lanterns not all look the same"). */
    if (rp.onHanger())
    {
        if (rp.studioMount != 1 || rp.studioAngle != 0.0f || rp.studioTilt != 0.0f)
        {
            qDebug() << "[Monitor] fixture hangs from a hanger"
                     << "but kept the face of an earlier mount (plane" << rp.studioMount
                     << ") -- hangs straight now";
            rp.studioMount = 1;
            rp.studioAngle = 0.0f;
            rp.studioTilt = 0.0f;
        }
        return;
    }

    if (rp.onDeck() && rp.studioMount == 1 && !rp.studioFaceChosen)
    {
        qDebug() << "[Monitor] fixture is standing on a deck"
                 << "but was left on the default Front/face plane"
                 << "-- corrected to 0 (Top)";
        rp.studioMount = 0;
        return;
    }

    if (rp.studioMount == 1 && !rp.studioFaceChosen &&
        ((rp.trussId != Truss::invalidId() && truss(rp.trussId) &&
          truss(rp.trussId)->type() != Truss::Vertical) ||
         (rp.onPipe() && pipe(rp.pipeId) && !pipe(rp.pipeId)->isVertical())))
    {
        qDebug() << "[Monitor] fixture rides a horizontal truss/pipe"
                 << "but was left on the default Front/face plane"
                 << "-- corrected to 0 (Top)";
        rp.studioMount = 0;
        return;
    }

    if (rp.onRiser() == false || rp.studioMount == 2)
        return;

    const int plane = FixtureRigProps::studioMountForRiserFace(rp.riserFace);
    if (rp.studioMount == plane)
        return;

    qDebug() << "[Monitor] fixture is bolted to a riser's"
             << (rp.riserFace == FixtureRigProps::RiserTop ? "top" : "front face")
             << "but was drawn on plane" << rp.studioMount
             << "-- corrected to" << plane;
    rp.studioMount = plane;
}

bool MonitorProperties::saveXML(QXmlStreamWriter *doc, const Doc *mainDocument, bool showFile) const
{
    // A venue's house fixture is in the venue's file, not the show's.
    auto venueOnly = [showFile, mainDocument](quint32 fid) {
        return showFile && mainDocument != NULL && mainDocument->isVenueFixture(fid);
    };
    Q_ASSERT(doc != NULL);

    /* Create the master Monitor node */
    doc->writeStartElement(KXMLQLCMonitorProperties);
    doc->writeAttribute(KXMLQLCMonitorDisplay, QString::number(displayMode()));
    doc->writeAttribute(KXMLQLCMonitorShowLabels, QString::number(labelsVisible()));
    if (labelFields() != LabelName)
        doc->writeAttribute(KXMLQLCMonitorLabelFields, QString::number(labelFields()));
    // Only when on: a show that never turned it on saves as it always has.
    if (autoStageLooks())
        doc->writeAttribute(KXMLQLCMonitorAutoStageLooks, QString::number(1));
    if (layoutLocked())
        doc->writeAttribute(KXMLQLCMonitorLayoutLocked, QString::number(1));
    if (snapDivisions() > 0)
        doc->writeAttribute(KXMLQLCMonitorSnapDivisions, QString::number(snapDivisions()));
    // NOT part of the snapDivisions branch above -- it only looked that way.
    // Written unconditionally, which is the behaviour every existing .qxw was
    // saved with, so the indentation is what's wrong here, not the logic.
    doc->writeAttribute(KXMLQLCMonitorAimSubjectHeight, QString::number(aimSubjectHeight()));
    // Line of sight: only when not the default, so existing files are unchanged.
    if (occlusionKinds() != BeamOcclusion::defaultKinds())
        doc->writeAttribute(KXMLQLCMonitorOcclusionKinds, QString::number(occlusionKinds()));
    if (!qFuzzyCompare(occlusionMinSize(), BeamOcclusion::defaultMinSize()))
        doc->writeAttribute(KXMLQLCMonitorOcclusionMinSize, QString::number(double(occlusionMinSize())));
    if (qAbs(double(lightMapHeight()) - LightMap::defaultHeight()) > 1e-4)
        doc->writeAttribute(KXMLQLCMonitorLightMapHeight, QString::number(double(lightMapHeight())));
    if (qAbs(double(lightMapDarkLux()) - LightMap::defaultDarkLux()) > 1e-3)
        doc->writeAttribute(KXMLQLCMonitorLightMapDarkLux, QString::number(double(lightMapDarkLux())));
    if (!stageOrigin().isNull())
    {
        doc->writeAttribute(KXMLQLCMonitorOriginX, QString::number(stageOrigin().x()));
        doc->writeAttribute(KXMLQLCMonitorOriginY, QString::number(stageOrigin().y()));
    }
    // The stage pieces are a StagePieces element below; this is a view setting.
    if (!targetPositionsVisible())
        doc->writeAttribute(KXMLQLCMonitorTargetPositions, QStringLiteral("0"));
    // Each object's Locked is its own, not a copy of its layer's.
    doc->writeAttribute(KXMLQLCMonitorItemLocks, QStringLiteral("1"));

    /* Font */
    doc->writeTextElement(KXMLQLCMonitorFont, font().toString());
    /* Channels style */
    doc->writeTextElement(KXMLQLCMonitorChannels, QString::number(channelStyle()));
    /* Values style */
    doc->writeTextElement(KXMLQLCMonitorValues, QString::number(valueStyle()));

    /* Background */
    if (commonBackgroundImage().isEmpty() == false)
    {
        doc->writeTextElement(KXMLQLCMonitorCommonBackground,
                              mainDocument->normalizeComponentPath(commonBackgroundImage()));
    }
    if (commonBackgroundColor().isValid())
        doc->writeTextElement(KXMLQLCMonitorBgColor, commonBackgroundColor().name());
    else if (customBackgroundList().isEmpty() == false)
    {
        QMapIterator <quint32, QString> it(customBackgroundList());
        while (it.hasNext() == true)
        {
            it.next();
            doc->writeStartElement(KXMLQLCMonitorCustomBgItem);
            quint32 fid = it.key();
            doc->writeAttribute(KXMLQLCMonitorItemID, QString::number(fid));
            doc->writeCharacters(mainDocument->normalizeComponentPath(it.value()));
            doc->writeEndElement();
        }
    }

    doc->writeStartElement(KXMLQLCMonitorGrid);
    /* Whole numbers where older readers look (they read them as int), the
       exact extent beside them when it isn't whole. The unit is the person's
       (Settings -> Units, applied on load), so an older qlcconsole or QLC+
       shows the stage in it too. */
    const QVector3D gs = gridSize();
    const QString exactKeys[3] = { KXMLQLCMonitorGridExactWidth, KXMLQLCMonitorGridExactHeight,
                                   KXMLQLCMonitorGridExactDepth };
    const QString wholeKeys[3] = { KXMLQLCMonitorGridWidth, KXMLQLCMonitorGridHeight,
                                   KXMLQLCMonitorGridDepth };
    for (int i = 0; i < 3; i++)
        doc->writeAttribute(wholeKeys[i], QString::number(qRound(gs[i])));
    for (int i = 0; i < 3; i++)
        if (qAbs(gs[i] - float(qRound(gs[i]))) > 1e-4f)
            doc->writeAttribute(exactKeys[i], QLocale::c().toString(double(gs[i]), 'g', 7));
    doc->writeAttribute(KXMLQLCMonitorGridUnits, QString::number(gridUnits()));
    if (gridSubdivisions() > 1)
        doc->writeAttribute(KXMLQLCMonitorGridSubdiv, QString::number(gridSubdivisions()));
    if (m_pointOfView != Undefined)
        doc->writeAttribute(KXMLQLCMonitorPointOfView, QString::number(pointOfView()));

    doc->writeEndElement();

#ifdef QMLUI
    doc->writeTextElement(KXMLQLCMonitorStageItem, QString::number(stageType()));
#endif

    // ***********************************************************
    // *                write fixtures information               *
    // ***********************************************************

    foreach (quint32 fid, fixtureItemsID())
    {
        if (venueOnly(fid))
            continue;
        foreach (quint32 subID, fixtureIDList(fid))
        {
            quint16 headIndex = fixtureHeadIndex(subID);
            quint16 linkedIndex = fixtureLinkedIndex(subID);
            PreviewItem item = fixtureItem(fid, headIndex, linkedIndex);

            doc->writeStartElement(KXMLQLCMonitorFixtureItem);
            doc->writeAttribute(KXMLQLCMonitorItemID, QString::number(fid));

            if (headIndex)
                doc->writeAttribute(KXMLQLCMonitorFixtureHeadIndex, QString::number(headIndex));

            if (linkedIndex)
            {
                doc->writeAttribute(KXMLQLCMonitorFixtureLinkedIndex, QString::number(linkedIndex));
                if (item.m_name.isEmpty() == false)
                    doc->writeAttribute(KXMLQLCMonitorItemName, item.m_name);
            }

            // write flags, if present
            if (item.m_flags & HiddenFlag)
                doc->writeAttribute(KXMLQLCMonitorFixtureHiddenFlag, KXMLQLCTrue);
            if (item.m_flags & InvertedPanFlag)
                doc->writeAttribute(KXMLQLCMonitorFixtureInvPanFlag, KXMLQLCTrue);
            if (item.m_flags & InvertedTiltFlag)
                doc->writeAttribute(KXMLQLCMonitorFixtureInvTiltFlag, KXMLQLCTrue);
            if (item.m_flags & VerticalStripFlag)
                doc->writeAttribute(KXMLQLCMonitorFixtureVertStrip, KXMLQLCTrue);

            // always write position
            doc->writeAttribute(KXMLQLCMonitorItemXPosition, QString::number(item.m_position.x()));
            doc->writeAttribute(KXMLQLCMonitorItemYPosition, QString::number(item.m_position.y()));

#ifndef QMLUI
            // Persist the mounting height (Z) in the widgets build too — the
            // elevation views use it. Only when set, to keep files clean.
            if (headIndex == 0 && linkedIndex == 0 && item.m_position.z() != 0.0)
                doc->writeAttribute(KXMLQLCMonitorItemZPosition, QString::number(item.m_position.z()));
#endif

#ifdef QMLUI
            doc->writeAttribute(KXMLQLCMonitorItemZPosition, QString::number(item.m_position.z()));

            // write rotation, if set
            if (item.m_rotation.x() != 0)
                doc->writeAttribute(KXMLQLCMonitorItemXRotation, QString::number(item.m_rotation.x()));
            if (item.m_rotation.y() != 0)
                doc->writeAttribute(KXMLQLCMonitorItemYRotation, QString::number(item.m_rotation.y()));
            if (item.m_rotation.z() != 0)
                doc->writeAttribute(KXMLQLCMonitorItemZRotation, QString::number(item.m_rotation.z()));
#else
            if (item.m_rotation != QVector3D(0, 0, 0))
                doc->writeAttribute(KXMLQLCMonitorFixtureRotation, QString::number(item.m_rotation.y()));
#endif
            if (item.m_color.isValid())
                doc->writeAttribute(KXMLQLCMonitorFixtureGelColor, item.m_color.name());

            if (item.m_zoom > 0)
                doc->writeAttribute(KXMLQLCMonitorFixtureFixedZoom, QString::number(item.m_zoom));

            // Layer & group membership are per-fixture (base item) properties.
            if (headIndex == 0 && linkedIndex == 0 && item.m_layerId != 0)
                doc->writeAttribute(KXMLQLCMonitorFixtureLayerId, QString::number(item.m_layerId));
            if (headIndex == 0 && linkedIndex == 0 && item.m_groupId != 0)
                doc->writeAttribute(KXMLQLCMonitorFixtureGroupId, QString::number(item.m_groupId));
            if (headIndex == 0 && linkedIndex == 0 && item.m_unit != 0)
                doc->writeAttribute(KXMLQLCMonitorFixtureUnit, QString::number(item.m_unit));
            if (headIndex == 0 && linkedIndex == 0 && item.m_channel != 0)
                doc->writeAttribute(KXMLQLCMonitorFixtureChannel, QString::number(item.m_channel));
            if (headIndex == 0 && linkedIndex == 0 && !item.m_purpose.isEmpty())
                doc->writeAttribute(KXMLQLCMonitorFixturePurpose, item.m_purpose);

            doc->writeEndElement();
        }
    }
#ifdef QMLUI
    QDir dir = QDir::cleanPath(QLCFile::systemDirectory(MESHESDIR).path());
    QString meshDirAbsPath = dir.absolutePath() + QDir::separator();
#endif

    // ***********************************************************
    // *             write generic items information             *
    // ***********************************************************
    QMapIterator<quint32, PreviewItem> it(m_genericItems);
    while (it.hasNext())
    {
        it.next();
        quint32 itemID = it.key();
        PreviewItem item = it.value();

        doc->writeStartElement(KXMLQLCMonitorMeshItem);
        doc->writeAttribute(KXMLQLCMonitorItemID, QString::number(itemID));

        // write flags, if present
        if (item.m_flags & HiddenFlag)
            doc->writeAttribute(KXMLQLCMonitorFixtureHiddenFlag, KXMLQLCTrue);

        // always write position
        doc->writeAttribute(KXMLQLCMonitorItemXPosition, QString::number(item.m_position.x()));
        doc->writeAttribute(KXMLQLCMonitorItemYPosition, QString::number(item.m_position.y()));
        doc->writeAttribute(KXMLQLCMonitorItemZPosition, QString::number(item.m_position.z()));

        // write rotation, if set
        if (item.m_rotation.x() != 0)
            doc->writeAttribute(KXMLQLCMonitorItemXRotation, QString::number(item.m_rotation.x()));
        if (item.m_rotation.y() != 0)
            doc->writeAttribute(KXMLQLCMonitorItemYRotation, QString::number(item.m_rotation.y()));
        if (item.m_rotation.z() != 0)
            doc->writeAttribute(KXMLQLCMonitorItemZRotation, QString::number(item.m_rotation.z()));

        // write scale, if set
        if (item.m_scale.x() != 1.0)
            doc->writeAttribute(KXMLQLCMonitorItemXScale, QString::number(item.m_scale.x()));
        if (item.m_scale.y() != 1.0)
            doc->writeAttribute(KXMLQLCMonitorItemYScale, QString::number(item.m_scale.y()));
        if (item.m_scale.z() != 1.0)
            doc->writeAttribute(KXMLQLCMonitorItemZScale, QString::number(item.m_scale.z()));

        if (item.m_resource.isEmpty() == false)
        {
            // perform normalization depending on the mesh location
            // (mesh folder, project path, absolute path)
            QFileInfo res(item.m_resource);

            if (res.isRelative())
            {
                doc->writeAttribute(KXMLQLCMonitorItemRes, item.m_resource);
            }
#ifdef QMLUI
            else if (item.m_resource.startsWith(meshDirAbsPath))
            {
                item.m_resource.remove(meshDirAbsPath);
                doc->writeAttribute(KXMLQLCMonitorItemRes, item.m_resource);
            }
#endif
            else
            {
                doc->writeAttribute(KXMLQLCMonitorItemRes, mainDocument->normalizeComponentPath(item.m_resource));
            }
        }

        if (item.m_name.isEmpty() == false)
            doc->writeAttribute(KXMLQLCMonitorItemName, item.m_name);

        doc->writeEndElement();
    }

    // Layers. Skip entirely when the layer system is untouched (only a
    // pristine Default, active layer = Default) so non-users get no XML noise.
    {
        const MonitorLayer def = m_layers.value(defaultLayerId);
        const bool pristine = m_layers.size() == 1
                && m_activeLayerId == defaultLayerId
                && def.visible && !def.locked && def.order == 0
                && def.name == QStringLiteral("Default");
        if (!pristine)
        {
            foreach (const MonitorLayer &l, layers())
            {
                doc->writeStartElement(KXMLQLCMonitorLayer);
                doc->writeAttribute(KXMLQLCMonitorLayerID,      QString::number(l.id));
                doc->writeAttribute(KXMLQLCMonitorLayerName,    l.name);
                doc->writeAttribute(KXMLQLCMonitorLayerVisible, QString::number(l.visible ? 1 : 0));
                if (l.locked)
                    doc->writeAttribute(KXMLQLCMonitorLayerLocked, QStringLiteral("1"));
                if (!l.labels)   // labels default on; only persist when hidden
                    doc->writeAttribute(QStringLiteral("Labels"), QStringLiteral("0"));
                doc->writeAttribute(KXMLQLCMonitorLayerOrder,   QString::number(l.order));
                doc->writeEndElement();
            }
            if (m_activeLayerId != defaultLayerId)
            {
                doc->writeStartElement(KXMLQLCMonitorActiveLayer);
                doc->writeAttribute(KXMLQLCMonitorLayerID, QString::number(m_activeLayerId));
                doc->writeEndElement();
            }
        }
    }

    if (m_listOrderDraws)
        doc->writeTextElement(KXMLQLCMonitorDrawOrder, m_drawOrder.join(QLatin1Char(' ')));

    // Groups (structural — always written).
    foreach (const MonitorGroup &g, m_groups)
    {
        doc->writeStartElement(KXMLQLCMonitorGroup);
        doc->writeAttribute(KXMLQLCMonitorGroupID,    QString::number(g.id));
        doc->writeAttribute(KXMLQLCMonitorGroupName,  g.name);
        doc->writeAttribute(KXMLQLCMonitorGroupLayer, QString::number(g.layerId));
        if (g.parentGroupId != 0)
            doc->writeAttribute(KXMLQLCMonitorGroupParent, QString::number(g.parentGroupId));
        if (!g.anchorKind.isEmpty())
        {
            doc->writeAttribute(QStringLiteral("AnchorKind"), g.anchorKind);
            doc->writeAttribute(QStringLiteral("AnchorId"),   QString::number(g.anchorId));
        }
        if (g.assembly)
            doc->writeAttribute(QStringLiteral("Assembly"), QStringLiteral("1"));
        if (g.hasFrame)
        {
            doc->writeAttribute(QStringLiteral("Frame"), QStringLiteral("1"));
            doc->writeAttribute(QStringLiteral("OX"), QString::number(double(g.origin.x()), 'f', 3));
            doc->writeAttribute(QStringLiteral("OY"), QString::number(double(g.origin.y()), 'f', 3));
            doc->writeAttribute(QStringLiteral("OZ"), QString::number(double(g.origin.z()), 'f', 3));
            doc->writeAttribute(QStringLiteral("Rot"), QString::number(double(g.rotation), 'f', 3));
        }
        if (g.boundFxGroup != 0)
        {
            doc->writeAttribute(QStringLiteral("BoundFG"), QString::number(g.boundFxGroup));
            doc->writeAttribute(QStringLiteral("PitchX"), QString::number(double(g.pitchX), 'f', 3));
            doc->writeAttribute(QStringLiteral("PitchY"), QString::number(double(g.pitchY), 'f', 3));
        }
        doc->writeEndElement();
    }

    // Placeable images
    foreach (const MonitorImage &img, m_images)
    {
        /* An element of its own for a number line: 0.6 skips it, where a
           picture with no file would be drawn as "image not found". */
        doc->writeStartElement(img.numberLine ? QStringLiteral("FloorNumberLine")
                                              : QStringLiteral("MonitorImage"));
        doc->writeAttribute(QStringLiteral("ID"),     QString::number(img.id));
        doc->writeAttribute(QStringLiteral("Name"),   img.name);
        if (img.numberLine)
        {
            doc->writeAttribute(QStringLiteral("Spacing"), QString::number(double(img.spacing), 'f', 4));
        }
        else
        {
            doc->writeAttribute(QStringLiteral("Source"), mainDocument != NULL
                                  ? mainDocument->normalizeComponentPath(img.source) : img.source);
            doc->writeAttribute(QStringLiteral("Plane"),  QString::number(img.plane));
        }
        doc->writeAttribute(QStringLiteral("X"),      QString::number(double(img.originX), 'f', 3));
        doc->writeAttribute(QStringLiteral("Y"),      QString::number(double(img.originY), 'f', 3));
        doc->writeAttribute(QStringLiteral("Z"),      QString::number(double(img.originZ), 'f', 3));
        doc->writeAttribute(QStringLiteral("W"),      QString::number(double(img.width),  'f', 3));
        doc->writeAttribute(QStringLiteral("H"),      QString::number(double(img.height), 'f', 3));
        if (img.rotation != 0.0f)
            doc->writeAttribute(QStringLiteral("Rot"), QString::number(double(img.rotation), 'f', 1));
        if (img.layerId != 0)
            doc->writeAttribute(QStringLiteral("LayerId"), QString::number(img.layerId));
        if (img.groupId != 0)
            doc->writeAttribute(QStringLiteral("GroupId"), QString::number(img.groupId));
        if (img.locked)
            doc->writeAttribute(QStringLiteral("Locked"), QStringLiteral("1"));
        doc->writeEndElement();
    }

    // No-light zones
    foreach (const NoLightZone &z, m_zones)
        z.saveXML(doc);

    // House areas (floors of the house off the deck's height)
    for (const HouseArea &a : m_houseAreas)
        a.saveXML(doc);

    // Named cameras of the Rig Overview
    foreach (const CameraView &v, m_cameraViews)
    {
        doc->writeStartElement(QStringLiteral("CameraView"));
        doc->writeAttribute(QStringLiteral("Name"), v.name);
        doc->writeAttribute(QStringLiteral("Plane"), QString::number(v.plane));
        doc->writeAttribute(QStringLiteral("Rot"), QString::number(v.rotation));
        doc->writeAttribute(QStringLiteral("Az"), QString::number(v.azimuth, 'g', 10));
        doc->writeAttribute(QStringLiteral("El"), QString::number(v.elevation, 'g', 10));
        doc->writeAttribute(QStringLiteral("Zoomed"), v.zoomed ? QStringLiteral("1") : QStringLiteral("0"));
        doc->writeAttribute(QStringLiteral("Scale"), QString::number(v.scale, 'g', 10));
        doc->writeAttribute(QStringLiteral("OX"), QString::number(v.originX, 'g', 10));
        doc->writeAttribute(QStringLiteral("OY"), QString::number(v.originY, 'g', 10));
        doc->writeAttribute(QStringLiteral("W"), QString::number(v.width));
        doc->writeAttribute(QStringLiteral("H"), QString::number(v.height));
        doc->writeEndElement();
    }

    // Trusses
    foreach (const Truss *t, m_trusses)
        t->saveXML(doc, mainDocument);

    // Stage platforms (the apron's deck is the apron's, saved with it)
    foreach (const StagePlatform *p, m_platforms)
        if (p->id() != m_apronPlatformId)
            p->saveXML(doc);
    saveStagePieces(doc);

    // Booms
    foreach (const Pipe *b, m_pipes)
        b->saveXML(doc);

    // Stands
    foreach (const Stand *s, m_stands)
        s->saveXML(doc);

    // Towers
    foreach (const Tower *t, m_towers)
        t->saveXML(doc, mainDocument);

    // Hangers (after what they hang on)
    foreach (const Hanger *h, m_hangers)
        h->saveXML(doc);

    // Scenery
    foreach (const Scenery *s, m_sceneries)
        s->saveXML(doc);

    // Stage targets
    foreach (const StageTarget *t, m_stageTargets)
        t->saveXML(doc);

    // Focus observations (FocusObservation): none, nothing written.
    for (const FocusObservation &o : m_focusObservations)
        o.saveXML(doc);

    // Blocking sets (docs/design/BLOCKING.md): only when there are some, so
    // a show without blocking saves as it did.
    for (auto it = m_blockingSets.constBegin(); it != m_blockingSets.constEnd(); ++it)
    {
        doc->writeStartElement(QStringLiteral("Blocking"));
        doc->writeAttribute(QStringLiteral("ID"), QString::number(it.key()));
        doc->writeAttribute(QStringLiteral("Name"), it.value());
        doc->writeEndElement();
    }

    // Gobo swaps: a slot's own picture and/or what its glass is called.
    QMap<quint32, QSet<QPair<quint32, int> > > goboSlots;
    for (auto fit = m_goboSwaps.constBegin(); fit != m_goboSwaps.constEnd(); ++fit)
        for (auto sit = fit.value().constBegin(); sit != fit.value().constEnd(); ++sit)
            goboSlots[fit.key()].insert(sit.key());
    QMap<quint32, QMap<QPair<quint32, int>, QString> > names;
    {
        QMutexLocker lock(&m_goboNameMutex);
        names = m_goboNames;
    }
    for (auto fit = names.constBegin(); fit != names.constEnd(); ++fit)
        for (auto sit = fit.value().constBegin(); sit != fit.value().constEnd(); ++sit)
            goboSlots[fit.key()].insert(sit.key());
    for (auto fit = goboSlots.constBegin(); fit != goboSlots.constEnd(); ++fit)
    {
        if (venueOnly(fit.key()))
            continue;
        QList<QPair<quint32, int> > keys = fit.value().values();
        std::sort(keys.begin(), keys.end());
        for (const QPair<quint32, int> &key : keys)
        {
            doc->writeStartElement(QStringLiteral("GoboSwap"));
            doc->writeAttribute(QStringLiteral("Fixture"), QString::number(fit.key()));
            doc->writeAttribute(QStringLiteral("Channel"), QString::number(key.first));
            doc->writeAttribute(QStringLiteral("Slot"),    QString::number(key.second));
            /* A name in the gobo library stays a name. A file is written
               relative to the show when it is beside it -- and, in Collect
               for Transfer's copy, as the copy that goes with it. */
            QString image = goboSwap(fit.key(), key.first, uchar(key.second));
            if (mainDocument != NULL && !image.isEmpty())
            {
                /* Only a file that is there: a path that isn't stays exactly as
                   it was given (normalizing "/abs/x.svg" made it "D:/abs/x.svg"
                   on Windows). */
                const QString file = GoboLibrary::resolve(image);
                if (!file.isEmpty()
                    && (QFileInfo(image).isAbsolute() || mainDocument->hasComponentPathOverride(file)))
                    image = mainDocument->normalizeComponentPath(file);
            }
            doc->writeAttribute(QStringLiteral("Image"),   image);
            const QString name = names.value(fit.key()).value(key);
            if (!name.isEmpty())
                doc->writeAttribute(QStringLiteral("Name"), name);
            doc->writeEndElement();
        }
    }

    // LED maps the show uses (see HeadLayout), by key for a stable file.
    {
        QMutexLocker lock(&m_headLayoutMutex);
        QStringList keys = m_headLayouts.keys();
        keys.sort();
        foreach (const QString &k, keys)
        {
            const HeadLayout l = m_headLayouts.value(k);
            QStringList cells;
            foreach (const QPoint &p, l.cells)
                cells << QStringLiteral("%1,%2").arg(p.x()).arg(p.y());
            doc->writeStartElement(QStringLiteral("HeadLayout"));
            doc->writeAttribute(QStringLiteral("Key"), l.key);
            doc->writeAttribute(QStringLiteral("Cols"), QString::number(l.size.width()));
            doc->writeAttribute(QStringLiteral("Rows"), QString::number(l.size.height()));
            doc->writeCharacters(cells.join(QLatin1Char(' ')));
            doc->writeEndElement();
        }
    }

    // Fixture rig props (only write entries that differ from defaults)
    for (auto it = m_rigProps.constBegin(); it != m_rigProps.constEnd(); ++it)
    {
        if (venueOnly(it.key()))
            continue;
        /* A venue's corrections are not the show's: with a venue applied,
           the show's own calibration is what goes in the file. */
        FixtureRigProps rp = it.value();
        const auto base = m_calibrationBase.constFind(it.key());
        if (base != m_calibrationBase.constEnd())
            base->applyTo(rp);
        // A venue's turn still on a live head (left in Operate): the show's own.
        const auto own = m_showTurn.constFind(it.key());
        if (own != m_showTurn.constEnd())
            rp.panTurn = own.value();
        doc->writeStartElement(QStringLiteral("FixtureRig"));
        doc->writeAttribute(QStringLiteral("FID"),     QString::number(it.key()));
        doc->writeAttribute(QStringLiteral("Truss"),   QString::number(rp.trussId));
        doc->writeAttribute(QStringLiteral("Offset"),  QString::number(double(rp.trussOffset), 'f', 3));
        doc->writeAttribute(QStringLiteral("Mounting"), Truss::mountingToString(rp.mountingType));
        doc->writeAttribute(QStringLiteral("PanZero"),  QString::number(double(rp.panZeroDir),     'f', 1));
        if (rp.fixedAim)
            doc->writeAttribute(QStringLiteral("AimDown"), QString::number(double(rp.aimDown), 'f', 1));
        if (rp.lensDeg > 0.0f)
            doc->writeAttribute(QStringLiteral("Lens"), QString::number(double(rp.lensDeg), 'f', 1));
        if (rp.maskTop > 0.0f)
            doc->writeAttribute(QStringLiteral("MaskTop"), QString::number(double(rp.maskTop), 'f', 1));
        if (rp.maskBottom > 0.0f)
            doc->writeAttribute(QStringLiteral("MaskBottom"), QString::number(double(rp.maskBottom), 'f', 1));
        if (rp.maskLeft > 0.0f)
            doc->writeAttribute(QStringLiteral("MaskLeft"), QString::number(double(rp.maskLeft), 'f', 1));
        if (rp.maskRight > 0.0f)
            doc->writeAttribute(QStringLiteral("MaskRight"), QString::number(double(rp.maskRight), 'f', 1));
        if (rp.laserClass > 0)
            doc->writeAttribute(QStringLiteral("LaserClass"), QString::number(rp.laserClass));
        if (rp.panOffsetDeg  != 0.0f)
            doc->writeAttribute(QStringLiteral("PanOfs"),  QString::number(double(rp.panOffsetDeg),  'f', 2));
        if (rp.tiltOffsetDeg != 0.0f)
            doc->writeAttribute(QStringLiteral("TiltOfs"), QString::number(double(rp.tiltOffsetDeg), 'f', 2));
        if (rp.panInvert)
            doc->writeAttribute(QStringLiteral("PanInv"),  QStringLiteral("1"));
        if (rp.tiltInvert)
            doc->writeAttribute(QStringLiteral("TiltInv"), QStringLiteral("1"));
        if (rp.panTurn != 0)
            doc->writeAttribute(QStringLiteral("PanTurn"), QString::number(rp.panTurn));
        if (rp.onRiser())
        {
            doc->writeAttribute(QStringLiteral("Riser"),     QString::number(rp.riserPlatformId));
            doc->writeAttribute(QStringLiteral("RiserFace"), QString::number(rp.riserFace));
            doc->writeAttribute(QStringLiteral("RiserU"),    QString::number(double(rp.riserU), 'f', 3));
            doc->writeAttribute(QStringLiteral("RiserV"),    QString::number(double(rp.riserV), 'f', 3));
        }
        if (rp.trussMountSide != FixtureRigProps::UnderHung)
            doc->writeAttribute(QStringLiteral("TrussSide"), QString::number(rp.trussMountSide));
        if (rp.trussCross != 0.0f)
            doc->writeAttribute(QStringLiteral("TrussCross"), QString::number(double(rp.trussCross), 'f', 3));
        /* NOT inside the TrussCross branch above, though they were indented as
           if they were -- the same trap as KXMLQLCMonitorAimSubjectHeight
           further up this function. A tower's cross-Y offset and a fixture's
           placement are properties of the mount in their own right; tying
           either to a non-zero trussCross would drop them from most files.
           Indentation corrected, behaviour deliberately unchanged. */
        if (!qFuzzyIsNull(rp.trussCrossY))
            doc->writeAttribute(QStringLiteral("TrussCrossY"), QString::number(double(rp.trussCrossY), 'f', 3));
        // Only when it is not the default, so existing files stay byte-identical.
        if (rp.placement != FixtureRigProps::OnSurface)
            doc->writeAttribute(QStringLiteral("Placement"), QString::number(rp.placement));
        if (rp.mountZOffset != 0.0f)
            doc->writeAttribute(QStringLiteral("MountZ"), QString::number(double(rp.mountZOffset), 'f', 3));
        if (rp.onHanger())
            doc->writeAttribute(QStringLiteral("Hanger"), QString::number(rp.hangerId));
        if (rp.lightLeds >= 0)
            doc->writeAttribute(QStringLiteral("LEDs"), QString::number(rp.lightLeds));
        if (rp.lightLayout >= 0)
            doc->writeAttribute(QStringLiteral("LEDLayout"), QString::number(rp.lightLayout));
        if (rp.lightGlass >= 0)
            doc->writeAttribute(QStringLiteral("Glass"), QString::number(rp.lightGlass));
        if (rp.flameHeight >= 0.0f)
            doc->writeAttribute(QStringLiteral("Flame"), QString::number(double(rp.flameHeight), 'f', 3));
        if (rp.pixelPath != 0)
            doc->writeAttribute(QStringLiteral("PixPath"), QString::number(rp.pixelPath));
        if (rp.pixelTurns > 0.0f)
            doc->writeAttribute(QStringLiteral("PixTurns"), QString::number(double(rp.pixelTurns), 'f', 2));
        if (rp.wandLength != 1.2f)
            doc->writeAttribute(QStringLiteral("WandLen"), QString::number(double(rp.wandLength), 'f', 3));
        if (rp.wandStripLength > 0.0f)
            doc->writeAttribute(QStringLiteral("WandStrip"), QString::number(double(rp.wandStripLength), 'f', 3));
        if (qAbs(rp.ledSupplyVolts - 5.0f) > 1e-5f)   // 5 V is the default; 0 (not known) is written
            doc->writeAttribute(QStringLiteral("LedSupplyV"), QString::number(double(rp.ledSupplyVolts), 'f', 1));
        if (qAbs(rp.wandDiameter - 0.025f) > 1e-5f)
            doc->writeAttribute(QStringLiteral("WandDia"), QString::number(double(rp.wandDiameter), 'f', 4));
        if (rp.wandFromTop)
            doc->writeAttribute(QStringLiteral("WandTop"), QStringLiteral("1"));
        if (rp.isHeld())
            doc->writeAttribute(QStringLiteral("HeldBy"), QString::number(rp.heldBy));
        if (rp.holdHeight != 1.0f)
            doc->writeAttribute(QStringLiteral("HoldH"), QString::number(double(rp.holdHeight), 'f', 3));
        if (rp.holdTilt != 20.0f)
            doc->writeAttribute(QStringLiteral("HoldTilt"), QString::number(double(rp.holdTilt), 'f', 1));
        if (rp.sprinklePoints != 6)
            doc->writeAttribute(QStringLiteral("SprPts"), QString::number(rp.sprinklePoints));
        if (rp.sprinkleSpansPerPoint != 4)
            doc->writeAttribute(QStringLiteral("SprPer"), QString::number(rp.sprinkleSpansPerPoint));
        if (!rp.sprinkleSpans.isEmpty())
            doc->writeAttribute(QStringLiteral("SprSpans"), PixelPath::sprinkleSpansToString(rp.sprinkleSpans));
        if (!rp.stringAnchors.isEmpty())
            doc->writeAttribute(QStringLiteral("StrAnchors"), PixelPath::stringAnchorsToString(rp.stringAnchors));
        if (rp.locked && !rp.isMounted())
            doc->writeAttribute(QStringLiteral("Locked"), QStringLiteral("1"));
        if (rp.onDeck())
        {
            doc->writeAttribute(QStringLiteral("Deck"),  QString::number(rp.deckPlatformId));
            doc->writeAttribute(QStringLiteral("DeckH"), QString::number(double(rp.deckHeightOffset), 'f', 3));
        }
        if (rp.onPipe())
        {
            doc->writeAttribute(QStringLiteral("Boom"),    QString::number(rp.pipeId));
            doc->writeAttribute(QStringLiteral("BoomOfs"), QString::number(double(rp.pipeOffset), 'f', 3));
            doc->writeAttribute(QStringLiteral("BoomAng"), QString::number(double(rp.pipeAngle), 'f', 1));
        }
        if (rp.onTower())
        {
            doc->writeAttribute(QStringLiteral("Tower"),  QString::number(rp.towerId));
            doc->writeAttribute(QStringLiteral("TShelf"), QString::number(rp.towerShelf));
            doc->writeAttribute(QStringLiteral("TU"),     QString::number(double(rp.towerU), 'f', 3));
            doc->writeAttribute(QStringLiteral("TV"),     QString::number(double(rp.towerV), 'f', 3));
            doc->writeAttribute(QStringLiteral("TSide"),  QString::number(rp.towerMountSide));
        }
        if (!rp.groupLocal.isNull())
        {
            doc->writeAttribute(QStringLiteral("GLX"), QString::number(double(rp.groupLocal.x()), 'f', 3));
            doc->writeAttribute(QStringLiteral("GLY"), QString::number(double(rp.groupLocal.y()), 'f', 3));
            doc->writeAttribute(QStringLiteral("GLZ"), QString::number(double(rp.groupLocal.z()), 'f', 3));
        }
        /* NOT part of the groupLocal branch, though they lived inside it for a
           long time. The plane a linear fixture lies in and the angle it runs
           at are properties of the FIXTURE, not of studio-frame membership: a
           bar clamped to a truss and set to run vertically is saying something
           about itself. Tying them to groupLocal meant those two controls did
           nothing at all for every fixture outside a frame -- set the face,
           save, reopen, and it is back on the front plane at 0 degrees, with no
           hint as to why. The loader has always read them unconditionally.

           Written only when they differ from the default so no existing file
           gains attributes it did not have. */
        if (rp.studioMount != 1 || rp.studioFaceChosen)   // a chosen Front is named
            doc->writeAttribute(QStringLiteral("SM"), QString::number(rp.studioMount));
        if (!qFuzzyIsNull(rp.studioAngle))
            doc->writeAttribute(QStringLiteral("SA"), QString::number(double(rp.studioAngle), 'f', 1));
        if (!qFuzzyIsNull(rp.studioTilt))
            doc->writeAttribute(QStringLiteral("ST"), QString::number(double(rp.studioTilt * RigHeads::tiltSign(rp)), 'f', 1));
        if (!qFuzzyIsNull(rp.studioYaw))
            doc->writeAttribute(QStringLiteral("SY"), QString::number(double(rp.studioYaw), 'f', 2));
        if (rp.studioFlip)
            doc->writeAttribute(QStringLiteral("SF"), QStringLiteral("1"));
        doc->writeEndElement();
    }

    doc->writeEndElement();

    return true;
}
