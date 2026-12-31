/*
  Q Light Controller Plus
  stagetarget.h

  A StageTarget represents a named point in 3-D stage space that lighting
  fixtures aim at.  It is stored in MonitorProperties alongside trusses and
  platforms and rendered as a crosshair marker on the 2-D floor plan.

  A QLCPalette of type PanTilt can optionally reference a StageTarget by ID
  to document "this palette points fixtures at this location."

  Coordinate convention (same as Truss/StagePlatform):
    X = stage left (+) / stage right (-)
    Y = downstage (+) / upstage (-)
    (These match how the app BEHAVES -- see barFaceVector() in
    monitorproperties.cpp and any real show: in stage-structures-demo.qxw the
    "SR Tower" sits at X=0.21 with the "SL Tower" at X=11.61, and the upstage
    platforms are at Y=1.53 against the downstage ones at Y=3.97. The plot
    draws +X rightward and +Y downward, which is the standard ground plan:
    audience at the bottom of the page, upstage at the top, stage right on the
    viewer's left. These comments used to say the opposite on both axes.)
    Z = height above stage floor (metres, >= 0; 0 = floor target)

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef STAGETARGET_H
#define STAGETARGET_H

#include <QObject>
#include <QColor>
#include <QVector3D>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QMutex>
#include <QVector>
#include <QHash>
#include <QList>
#include <atomic>
#include <climits>

class QXmlStreamReader;
class QXmlStreamWriter;

/** @addtogroup engine Engine
 * @{
 */

class StageTarget final : public QObject
{
    Q_OBJECT

public:
    static quint32 invalidId() { return UINT_MAX; }

    explicit StageTarget(quint32 id, QObject *parent = nullptr);

    /********************************************************************
     * Identity
     ********************************************************************/
    quint32 id()   const { return m_id; }
    QString name() const { return m_name; }
    void setName(const QString &n) { m_name = n; }

    /********************************************************************
     * Position (metres)
     ********************************************************************/
    // m_positionMutex guards m_position: applyDesignJoystick() writes it on the
    // GUI thread (50 Hz) while Scene::write()'s Aim expansion reads it on the
    // MasterTimer thread. A QVector3D (3 floats) is not read/written atomically.
    QVector3D position() const { QMutexLocker l(&m_positionMutex); return m_position; }
    void setPosition(const QVector3D &p) { QMutexLocker l(&m_positionMutex); m_position = p; }

    float x() const { QMutexLocker l(&m_positionMutex); return m_position.x(); }
    float y() const { QMutexLocker l(&m_positionMutex); return m_position.y(); }
    float z() const { QMutexLocker l(&m_positionMutex); return m_position.z(); }

    void setX(float v) { QMutexLocker l(&m_positionMutex); m_position.setX(v); }
    void setY(float v) { QMutexLocker l(&m_positionMutex); m_position.setY(v); }
    void setZ(float v) { QMutexLocker l(&m_positionMutex); m_position.setZ(v); }

    /********************************************************************
     * Appearance
     ********************************************************************/
    /********************************************************************
     * What this target IS
     ********************************************************************/
public:
    /** What a target stands for.
     *
     *  A kind is only worth having if it changes one of two things: the height
     *  light should be aimed at, or the shape drawn at the point. Anything else
     *  is a label, and a label in a file format is a liability.
     *
     *  Persisted as a STRING, deliberately. Storing an ordinal means a kind can
     *  never be reordered or removed without silently re-meaning every saved
     *  file -- exactly the trap StagePlatform::TopMaterial fell into, where
     *  value 2 is permanently burned because Recessed was withdrawn. An unknown
     *  name read from a newer file degrades to None rather than becoming
     *  whatever now sits at that index. */
    enum class Kind
    {
        None,        ///< a bare mark: aim at its own Z
        Person,      ///< a standing subject
        DrumKit,     ///< a kit: lower, and wide enough that a point lies
        Structure,   ///< bound to a truss/platform/tower -- follows it
        Area,        ///< a region of deck, not a point
        Line,        ///< a curve in space: each light gets its own point on it
        Keyboard,    ///< a keyboard on an X-stand: hands and face at 1.1 m
        GrandPiano,  ///< a grand, lid up: 1.5 x 1.8 m
        UprightPiano,///< an upright against a wall: 1.5 x 0.6 m
        Rack,        ///< an equipment / amp rack: 0.6 x 0.6 m, 1.2 m tall
        Speaker,     ///< a powered speaker on casters: 0.55 x 0.5 m, the box 1.0 m tall, 0.1 m up
        Staff,       ///< a hand prop: a pole a person can hold (propLength(), 1.8 m)
        Candle       ///< a hand prop: a flameless candle, lit by an IR remote (litBy())
    };

    /** The kinds a Person can hold, cue by cue, in a blocking
     *  (docs/design/BLOCKING.md, "Props someone holds"): small things a
     *  performer carries. Furniture, instruments, marks and shapes are not:
     *  nobody walks off with a grand piano, and an Area held in a hand is
     *  not an area. A Person is never one, so a hold can never loop. */
    static bool isHandPropKind(Kind k) { return k == Kind::Staff || k == Kind::Candle; }
    /** How long a hand prop is, metres: a staff 1.8, a candle 0.15. */
    static float defaultPropLength(Kind k);
    /** This prop's length: personHeight() when one is given (the Edit
     *  Target dialog's Height row), else the kind's. */
    float propLength() const
    { return m_personHeight > 0.0f ? m_personHeight : defaultPropLength(m_kind); }

    /** A candle's IR remote: the fixture whose SELECT channel the show sets
     *  (CandleRemote). UINT_MAX = the only one in the show. */
    quint32 litBy() const { return m_litBy; }
    void setLitBy(quint32 fid) { m_litBy = fid; }

    /** The band instruments (Keyboard, pianos, Rack): a kind with a real
     *  footprint, drawn as the thing itself on the plot and in the rig view. */
    static bool isBandKind(Kind k)
    { return k == Kind::Keyboard || k == Kind::GrandPiano || k == Kind::UprightPiano || k == Kind::Rack
             || k == Kind::Speaker; }
    /** Kinds that have a footprint to draw and to resize: Area, Drum Kit and the band kinds. */
    static bool hasFootprintKind(Kind k)
    { return k == Kind::Area || k == Kind::DrumKit || isBandKind(k); }
    /** The footprint (W x D, metres) a band kind starts with; empty for the others. */
    static QSizeF defaultFootprint(Kind k);
    /** How tall the instrument stands, metres (drawn in the rig view and the
     *  elevations); 0 for the kinds that are not drawn solid. */
    static float bodyHeight(Kind k);

    static QString kindToString(Kind k);
    static Kind    stringToKind(const QString &s, Kind fallback = Kind::None);

    Kind kind() const { return m_kind; }
    void setKind(Kind k) { m_kind = k; }

    /** Height above whatever the target is standing on that light should be
     *  aimed at, for this kind. 0 means "aim at the target's own Z".
     *
     *  A follow-spot wants a chest, not a pair of feet -- and a drum kit's
     *  chest is not a vocalist's. One global subject height applied to
     *  everything is what made every target the same height whatever was
     *  actually standing there. */
    static float defaultAimHeight(Kind k);

    /** Per-target override of the above, in metres. Negative = use the kind's
     *  default. One override removes the pressure to invent a new Kind for
     *  every one-off, which is how these lists go wrong. */
    float aimHeightOverride() const { return m_aimHeightOverride; }
    void  setAimHeightOverride(float m) { m_aimHeightOverride = m; }
    bool  hasAimHeightOverride() const { return m_aimHeightOverride >= 0.0f; }

    /** How tall a Person is, in metres, standing on whatever is under it:
     *  the figure is drawn this tall, and is aimed at its chest
     *  (chestShare() of it). Negative = not given: defaultPersonHeight(). The
     *  follow-spot aim height never sizes a person -- read as "how tall", it
     *  drew a 5'4" entry as a 6'8" figure. */
    float personHeight() const { return m_personHeight; }
    void  setPersonHeight(float m) { m_personHeight = m; }
    bool  hasPersonHeight() const { return m_personHeight > 0.0f; }
    /** personHeight(), or a usual height (1.75 m) when none is given. */
    float effectivePersonHeight() const
    { return hasPersonHeight() ? m_personHeight : defaultPersonHeight(); }
    static constexpr float defaultPersonHeight() { return 1.75f; }

    /** A performer line: a Line with people on it, @p n of them spread
     *  evenly along it, each standing on the highest stage surface under
     *  their feet (PerformerFill::people()). 0 = a plain line. Their height
     *  is personHeight() (the mean) give or take heightSpread(), each
     *  person's own drawn from seed() so it never reshuffles on reload. */
    int   performerCount() const { return m_performerCount; }
    void  setPerformerCount(int n) { m_performerCount = n > 0 ? n : 0; }
    bool  isPerformerLine() const { return m_kind == Kind::Line && m_performerCount > 0; }
    /** Metres either side of the mean height (0: all the same). */
    float heightSpread() const { return m_heightSpread; }
    void  setHeightSpread(float m) { m_heightSpread = m > 0.0f ? m : 0.0f; }
    quint32 seed() const { return m_seed; }
    void  setSeed(quint32 s) { m_seed = s; }

    /** What a Person wears: the colour the body takes light in, so a blue
     *  wash on a red robe reads dark in the rig view, as it would on stage.
     *  Invalid (the default) = the neutral body every person had before. */
    QColor costumeColor() const { return m_costume; }
    void   setCostumeColor(const QColor &c) { m_costume = c; }

    /** The mics this one is heard on, by live input name (LiveInputs): the
     *  Voices effect lights them while one of them is up. A person can have
     *  two; a hand-held can be two people's. At most mostMics(). Main thread. */
    QStringList mics() const { return m_mics; }
    void setMics(const QStringList &names);
    static constexpr int mostMics() { return 8; }

    /** Where on a person light is aimed, as a share of their height: the
     *  chest. */
    static constexpr float chestShare() { return 0.8f; }

    /** The height to aim at above the target's footing, override or default. */
    float effectiveAimHeight() const
    { return hasAimHeightOverride() ? m_aimHeightOverride : defaultAimHeight(m_kind); }


    /********************************************************************
     * Line (Kind::Line) -- docs/design/LINE_TARGET_DESIGN.md
     ********************************************************************/
public:
    bool isLine() const { return m_kind == Kind::Line; }

    /** The line's control points -- two ends and any mid points between --
     *  RELATIVE to position(), in metres. The position is the line's centre
     *  (half-way along it), so everything that moves a target (a drag, the
     *  design joystick, a binding) moves the whole line, and everything that
     *  reads a target's single point gets the centre. Guarded by the same
     *  mutex as the position: the DMX thread reads both. */
    QVector<QVector3D> linePoints() const { QMutexLocker l(&m_positionMutex); return m_linePoints; }
    void setLinePoints(const QVector<QVector3D> &pts) { QMutexLocker l(&m_positionMutex); m_linePoints = pts; }

    /** The points in world space (metres), around @p origin -- the target's
     *  point as MonitorProperties::targetAimPoint() resolves it. */
    QVector<QVector3D> linePointsAround(const QVector3D &origin) const;

    /** Shift the points so position() is again half-way along the curve,
     *  moving the position by the same amount: the line does not move. Done
     *  after every edit of the points. */
    void recentreLine();

    /** A new line: straight across the stage, 4 m long, centred. */
    static QVector<QVector3D> defaultLinePoints();

    /** Make this a line, giving it the default points if it has none. */
    void makeLine();

    /********************************************************************
     * Structure binding (Kind::Structure)
     ********************************************************************/
public:
    /** The structure this target follows: "platform", "truss" or "tower", and
     *  its id. A bound target is a RELATIONSHIP, not a coordinate -- move or
     *  restack the step and the target goes with it, which is what actually
     *  happens between load-ins. Empty type = not bound.
     *
     *  Typed by string for the same reason Kind is. */
    QString boundType() const { return m_boundType; }
    quint32 boundId()   const { return m_boundId; }
    void setBinding(const QString &type, quint32 id) { m_boundType = type; m_boundId = id; }
    void clearBinding() { m_boundType.clear(); m_boundId = invalidId(); }
    bool isBound() const { return m_boundType.isEmpty() == false && m_boundId != invalidId(); }

    /********************************************************************
     * Footprint (Kind::Area, and anything else with real extent)
     ********************************************************************/
public:
    /** Width (X) and depth (Y) in metres. A drum kit is not a point, and
     *  neither is a downstage-centre area: knowing a target is 1.6 m across is
     *  what lets you see whether an 8-degree beam actually covers it, which is
     *  the question this view is opened to answer. Zero = a point. */
    QSizeF footprint() const { return m_footprint; }

    /** Which way movable gear (a Speaker, an instrument) faces, degrees turned
     *  from facing the house, as the ] and [ keys turn it. Saved only when
     *  turned; other kinds ignore it. */
    float rotation() const { return m_rotation; }
    void  setRotation(float deg) { m_rotation = deg; }
    void   setFootprint(const QSizeF &s) { m_footprint = s; }

    QColor color() const { return m_color; }
    void   setColor(const QColor &c) { m_color = c; }

    /** When locked, the 2-D Monitor will not let the user drag this target. */
    bool locked() const { return m_locked; }
    void setLocked(bool l) { m_locked = l; }

    /** Organizational layer this item belongs to on the 2D map (0 = Default). */
    quint32 layerId() const { return m_layerId; }
    void setLayerId(quint32 id) { m_layerId = id; }

    /** Group this item belongs to on the 2D map (0 = ungrouped). Grouped items
     *  select and move together. */
    quint32 groupId() const { return m_groupId; }
    void setGroupId(quint32 id) { m_groupId = id; }

    /********************************************************************
     * Blocking (docs/design/BLOCKING.md, board Q211)
     ********************************************************************/
public:
    /** Where this target stands in one blocking set: an OFFSET from its
     *  Default position (so a venue moving the Default mark moves the
     *  blocked one with it), and, for a line or an area, its own shape.
     *  Anything not set is Default's. */
    /** Where a hand prop is in a blocking: Unset = what Default says (and
     *  in Default: its own place), at its own place, in a Person's hand
     *  (holder), or not on stage at all (not drawn). */
    enum class Hold { Unset, OwnPlace, HeldBy, OffStage };
    static QString holdToString(Hold h);
    static Hold stringToHold(const QString &s);

    struct Blocked
    {
        Hold hold = Hold::Unset;          ///< hand props only
        quint32 holder = UINT_MAX;        ///< hold == HeldBy: the Person
        bool hasOffset = false;
        QVector3D offset;
        bool hasLine = false;
        QVector<QVector3D> linePoints;   ///< relative to the centre, as linePoints()
        bool hasFootprint = false;
        QSizeF footprint;
        bool isEmpty() const { return !hasOffset && !hasLine && !hasFootprint && hold == Hold::Unset; }
    };

    /** The override for blocking @p set; an empty one when it has none. */
    Blocked blocked(quint32 set) const;
    /** Replace the override for @p set; an empty one removes it. Set 0
     *  (Default) keeps only a hold: Default's place is the target itself. */
    void setBlocked(quint32 set, const Blocked &b);
    void clearBlocked(quint32 set) { setBlocked(set, Blocked()); }
    bool isBlockedIn(quint32 set) const;
    /** The sets this target has an override in. */
    QList<quint32> blockedSets() const;
    /** Whether @p set puts it somewhere else than its home: another place,
     *  another line, in someone's hand. Off stage isn't: it isn't seen. */
    bool isMovedIn(quint32 set) const;
    /** Every override at once: taken before an edit, put back by its undo. */
    QHash<quint32, Blocked> allBlocked() const { QMutexLocker l(&m_positionMutex); return m_blocked; }
    void setAllBlocked(const QHash<quint32, Blocked> &b) { QMutexLocker l(&m_positionMutex); m_blocked = b; }
    /** Its home (Default) goes to @p pos; where a cue moved it to stays
     *  where it was recorded, so the new home shows in the cues that leave
     *  it there and in no other. With a venue applied (hasBasePosition())
     *  the recorded places go along, as a venue's fit carries them. */
    void moveHome(const QVector3D &pos);
    /** ... when it already went, by hand, from @p was. */
    void keepMovesFrom(const QVector3D &was);

    /** Its position, line points and footprint in blocking @p set (0 or a
     *  set it has no override in: Default). Read through
     *  MonitorProperties::targetPosition() and friends, which also follow a
     *  structure binding. No allocation: a lookup under the position mutex. */
    QVector3D positionIn(quint32 set) const;
    QVector<QVector3D> linePointsIn(quint32 set) const;
    QSizeF footprintIn(quint32 set) const;
    /** A hand prop's hold in @p set: the set's own, else Default's, else
     *  OwnPlace (never Unset). @p holder gets the Person's id when HeldBy.
     *  Read through MonitorProperties::targetHolder() / targetOnStage(). */
    Hold holdIn(quint32 set, quint32 *holder = nullptr) const;

    /** Try @p b in blocking @p set without recording it: what the readers
     *  above answer for that set until clearPreview(). Set 0 (Default) can be
     *  tried too. blocked() and what is saved don't change, nor does a cue
     *  read on its own (inside a BlockingScope: Blind, Show Review). */
    void setPreview(quint32 set, const Blocked &b);
    void clearPreview() { QMutexLocker l(&m_positionMutex); m_previewing = false; }
    bool isPreviewing() const { QMutexLocker l(&m_positionMutex); return m_previewing; }

    /** A follow spot has the subject at @p at, off where blocking @p set
     *  has it. It is a flight, never an edit: nothing recorded changes, it
     *  is never saved and no undo sees it. positionIn() answers with it in
     *  every set that has the target where @p set does, so a cue that says
     *  nothing about it carries it on; one that puts the target somewhere
     *  else wins, as does any edit of its place. A cue read on its own (an
     *  open BlockingScope) doesn't see it. It is remembered past its landing:
     *  heldIn(). Any thread, all of these. */
    void fly(quint32 set, const QVector3D &at);
    /** On its way back at @p at, flight @p flight; false: over, another took
     *  its place. Where it was followed to stays remembered. */
    bool glide(quint32 set, const QVector3D &at, int flight);
    /** Which flight it is: another number for each start (takeBack(),
     *  forget()), the same while a stick or a glide moves it. */
    int flight() const { QMutexLocker l(&m_positionMutex); return m_flight; }
    /** The flight is over: it stands where the show has it. */
    void land() { QMutexLocker l(&m_positionMutex); m_flown = false; }
    /** A cue, or a hand, put it somewhere: no flight, and nothing remembered
     *  for the next follow spot. True: it was flown. */
    bool forget();
    /** Over, and forgotten, unless @p set still has it where it took off;
     *  true: it was flown. */
    bool landIfMovedIn(quint32 set);
    /** @p was is this target before an undo put the rig back: go on with its
     *  flight, unless @p set now has it somewhere else. */
    void takeFlightOf(const StageTarget *was, quint32 set);
    /** It is flown, and @p set has it where it took off from. */
    bool isFlownIn(quint32 set) const;
    /** Where a follow spot last had it, while @p set has it where that flight
     *  took off: the next one on it starts there. False: nowhere. */
    bool heldIn(quint32 set, QVector3D *at = nullptr) const;
    /** Fly it to there again. True: that moved it. */
    bool takeBack(quint32 set);
    /** A follow spot is on it now (ProgrammerController): the next cue's
     *  carries on. */
    void setFollowed(bool on) { m_followed.store(on, std::memory_order_relaxed); }
    bool isFollowed() const { return m_followed.load(std::memory_order_relaxed); }
    /** Its place in @p set as the show has it: no flight, no move tried. */
    QVector3D recordedIn(quint32 set) const;

    /********************************************************************
     * Load & Save
     ********************************************************************/
    bool loadXML(QXmlStreamReader &root);
    bool saveXML(QXmlStreamWriter *doc) const;

    /** The show's own position, held while a venue moves the target (board
     *  Q128): saveXML() writes it in place of the venue's, so the show file
     *  never takes a venue's targets. */
    void setBasePosition(const QVector3D &p) { m_hasBase = true; m_base = p; }
    void clearBasePosition() { m_hasBase = false; }
    bool hasBasePosition() const { return m_hasBase; }
    QVector3D basePosition() const { return m_hasBase ? m_base : position(); }

private:
    quint32   m_id;
    QString   m_name;
    bool      m_hasBase = false;
    QVector3D m_base;
    QVector3D m_position;
    mutable QMutex m_positionMutex;   ///< guards m_position (GUI joystick vs DMX aim read)
    QColor    m_color;
    Kind      m_kind = Kind::None;
    float     m_aimHeightOverride = -1.0f;   ///< < 0 = use the kind's default
    float     m_personHeight = -1.0f;        ///< Person: how tall; < 0 = not given
    QColor    m_costume;                     ///< Person: costume; invalid = neutral
    QStringList m_mics;                      ///< live inputs it is heard on
    int       m_performerCount = 0;          ///< Line: people on it; 0 = none
    float     m_heightSpread = 0.0f;         ///< performer line: +/- metres
    quint32   m_seed = 0;                    ///< performer line: heights
    QString   m_boundType;                   ///< "platform" | "truss" | "tower"
    quint32   m_boundId = UINT_MAX;
    float     m_rotation = 0.0f;             ///< degrees, see rotation()
    QSizeF    m_footprint;                   ///< metres; empty = a point
    QVector<QVector3D> m_linePoints;         ///< Line: relative to m_position
    bool      m_locked = false;
    quint32   m_layerId = 0;   ///< 2D-map organizational layer (0 = Default)
    quint32   m_groupId = 0;   ///< 2D-map group (0 = ungrouped)
    quint32   m_litBy = UINT_MAX;            ///< Candle: its remote; UINT_MAX = the only one
    /** What @p set says, a preview first; nullptr: nothing. Under the mutex. */
    const Blocked *overrideIn(quint32 set) const;
    /** recordedIn() and isFlownIn(), under the mutex. */
    QVector3D recordedAt(quint32 set) const;
    static bool samePlace(const QVector3D &a, const QVector3D &b)
    { return (a - b).lengthSquared() < 0.005f * 0.005f; }
    bool flownAt(const QVector3D &recorded) const { return m_flown && samePlace(recorded, m_flownFrom); }
    bool m_flown = false;               ///< fly(); never saved
    QVector3D m_flownTo;
    QVector3D m_flownFrom;              ///< where the show had it when it took off
    int m_flight = 0;                   ///< flight()
    bool m_held = false;                ///< heldIn(); never saved
    QVector3D m_heldTo;
    QVector3D m_heldFrom;
    std::atomic<bool> m_followed { false };
    bool m_previewing = false;          ///< setPreview(); never saved
    quint32 m_previewSet = 0;
    Blocked m_preview;
    QHash<quint32, Blocked> m_blocked;   ///< by blocking set (0: Default's hold); guarded by m_positionMutex
};

/** @} */

#endif // STAGETARGET_H
