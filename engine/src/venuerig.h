/*
  Q Light Controller Plus
  venuerig.h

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

#ifndef VENUERIG_H
#define VENUERIG_H

#include <climits>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QList>
#include <QMap>
#include <QSet>
#include <QPointF>

#include "qlcengine_export.h"
#include "universe.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QTimer;
class Doc;
class MonitorProperties;

/** @addtogroup engine Engine
 * @{
 */

/**
 * What a venue owns (board Q137/Q138, docs/design/VENUES.md): its house rig -- the
 * room's own fixtures, their place on the plot, and which of them fill the
 * show's groups -- the output patch of every slot in this room, and the
 * universes or address ranges the room keeps for itself ("not ours").
 *
 * The data is kept per venue (Data, in VenueCorrections::Venue) and written
 * in the venue sidecar. This class puts one venue's on the rig and takes it
 * off again, follows owners while a venue is applied (a fixture set to
 * House moves into the venue, one set back to Tour moves into the show), and
 * runs the clash check. VenueCorrections owns it and calls it as it applies
 * and un-applies a venue.
 */
class QLC_ENGINE_EXPORT VenueRig final : public QObject
{
    Q_OBJECT

public:
    explicit VenueRig(Doc *doc, QObject *parent = nullptr);
    ~VenueRig() override;

    /** One house fixture as the venue keeps it: the fixture exactly as the
     *  show file would write it, and what the clash check and the venue
     *  page read without loading it. */
    struct HouseFixture
    {
        quint32 id = UINT_MAX;
        QString name;
        quint32 universe = 0;       //!< zero-based
        quint32 address = 0;        //!< zero-based within the universe
        quint32 channels = 0;
        bool patched = true;
        QByteArray xml;             //!< the <Fixture> element
    };

    /** A house head in one of the show's groups, at its cell. */
    struct FillHead
    {
        quint32 fixture = UINT_MAX;
        int head = 0;
        int x = 0;
        int y = 0;
    };

    /** Which house heads fill one of the show's groups in this venue. */
    struct Fill
    {
        quint32 group = UINT_MAX;
        QString groupName;          //!< found again by name if the id is gone
        QList<FillHead> heads;
    };

    /** A universe (whole) or addresses in one that the room keeps. */
    struct NotOurs
    {
        quint32 universe = 0;       //!< zero-based
        int from = -1;              //!< zero-based first channel; -1 = the whole universe
        int to = -1;                //!< zero-based last channel, inclusive
        bool whole() const { return from < 0; }
        bool operator==(const NotOurs &o) const
        { return universe == o.universe && from == o.from && to == o.to; }
    };

    /** A venue made from another show (docs/design/VENUE_FROM_SHOW.md): the
     *  one universe its house rig is on, the file it came from, what that
     *  file sent its fixtures' universe to, and its groups not matched to
     *  one of the show's yet. Unset for every other venue. */
    struct Room
    {
        quint32 universe = UINT_MAX;    //!< zero-based; UINT_MAX: none
        QString from;                   //!< the file's name
        QList<Universe::OfflinePatch> imported;
        /** The other show's groups, held by their own name (group stays
         *  UINT_MAX): they fill nothing until matched. */
        QList<Fill> groups;
        bool isSet() const { return universe != UINT_MAX; }
    };

    /** Where a room made from another show is lined up under the show
     *  (docs/design/VENUE_ROLES_DATUM.md section 2): its centre line and its
     *  drape line, in the room file's own plot coordinates (millimetres,
     *  the ones its house rig's places are kept in). Applied, the room is
     *  moved so its centre line is on the show's and its drape on the show's
     *  upstage line; the show's rig never moves. Unset: not lined up (the
     *  house rig stands where the room file had it, as before). */
    struct Datum
    {
        bool set = false;
        qint64 centreX = 0;         //!< mm, across (+ stage left)
        qint64 drape = 0;           //!< mm, up/down stage (+ downstage)
        /** What the drape line was taken from ("Cyclorama 2"): said on the
         *  venue page. Empty: not known. */
        QString piece;
        /** How far downstage of that piece the drape is (mm): the tour's
         *  drape on a pipe in front of the room's cyc. */
        qint64 downstage = 0;
        /** Elements inside <Datum> this build doesn't know, kept. */
        QList<QByteArray> unknown;

        bool isSet() const { return set; }
        bool operator==(const Datum &o) const
        { return set == o.set && centreX == o.centreX && drape == o.drape && piece == o.piece
                 && downstage == o.downstage && unknown == o.unknown; }
        bool operator!=(const Datum &o) const { return !(*this == o); }
    };

    /** Everything one venue owns. Empty: the venue behaves as before. */
    struct Data
    {
        QList<HouseFixture> fixtures;
        /** The house fixtures' plot items and rig props, as a <Monitor>. */
        QByteArray monitorXml;
        QList<Fill> fills;
        /** universe -> its output patch in this room (every slot, once
         *  recorded); empty: the show's patch. */
        QMap<quint32, QList<Universe::OfflinePatch>> patch;
        QList<NotOurs> notOurs;
        Room room;
        Datum datum;
        /** Elements inside <House> this build doesn't know (a newer build's),
         *  kept whole and written back. */
        QList<QByteArray> houseUnknown;

        bool hasHouse() const { return !fixtures.isEmpty(); }
        bool isEmpty() const { return fixtures.isEmpty() && fills.isEmpty() && patch.isEmpty()
                                      && notOurs.isEmpty() && !room.isSet() && room.groups.isEmpty()
                                      && !datum.isSet(); }
        QSet<quint32> fixtureIds() const;
    };

    /*********************************************************************
     * The sidecar
     *********************************************************************/
public:
    /*********************************************************************
     * Lining up the room (docs/design/VENUE_ROLES_DATUM.md section 2)
     *********************************************************************/
public:
    /** How far the room is moved to stand under the show (mm, x across,
     *  + toward stage left; y + downstage): the show's centre line and
     *  upstage line less the room's. Zero when @p datum is not set. */
    static QPointF offsetFor(const Datum &datum, const MonitorProperties *show);
    /** This show's Stage Group for one a venue names: @p id when it has that
     *  name, else the only one of the name; 0 for none. */
    static quint32 stageGroupNamed(const MonitorProperties *props, quint32 id, const QString &name);
    /** The offset the house rig on the rig now is placed by (mm). */
    QPointF offset() const { return m_offset; }
    /** With the venue applied: line its room up by @p datum now -- every
     *  house fixture moved by the change of offset, nothing of the show's. */
    void lineUp(const Datum &datum);
    /** "Lined up: the room's centre line on the show's, its drape
     *  (Cyclorama 2) on the show's upstage line. The room stands 10' 0"
     *  toward stage right and 6' 9" upstage of where its file has it." --
     *  in Settings > Units; "Not lined up with this show" when unset. */
    static QString datumText(const Datum &datum, const MonitorProperties *show);

    /** Write @p d inside the current <Venue> element; nothing for empty. */
    static void writeXml(QXmlStreamWriter &w, const Data &d);
    /** Read one of writeXml()'s elements (the reader is at its start:
     *  <House>, <Patch> or <NotOurs>) into @p d. False: not one of them
     *  (the reader is not moved). */
    static bool readXml(QXmlStreamReader &r, Data &d);

    /** One <Output> element (the reader on its start; left at its end). */
    static Universe::OfflinePatch readOutput(QXmlStreamReader &r);
    static void writeOutput(QXmlStreamWriter &w, const Universe::OfflinePatch &p);
    /** "Art-Net to 172.18.2.10 (from 172.18.2.219)", "DMX USB: Enttec Pro",
     *  "none": one line, for people. */
    static QString outputText(const QList<Universe::OfflinePatch> &patches);

    /** The element the reader is at, whole, as bytes; the reader is left
     *  at its end. For keeping what a newer build wrote. */
    static QByteArray keepElement(QXmlStreamReader &r);
    /** keepElement()'s bytes, each written into @p w where it is. */
    static void writeKept(QXmlStreamWriter &w, const QList<QByteArray> &kept);

    /*********************************************************************
     * On and off the rig
     *********************************************************************/
public:
    /** Put @p d on the rig: the house fixtures (renumbered when a show
     *  fixture took an id since -- @p d is updated to match), their plot
     *  places, their heads in the groups; the venue's patch over the show's
     *  (which is held for the show file), "not ours" on the universes.
     *  Never marks the show modified. */
    void apply(Data &d);
    /** Take it off: the house fixtures out of the rig, the show's patch
     *  back, nothing not ours. Capture first to keep changes. */
    void unapply();
    /** The rig as it is now into @p d: the house fixtures, their plot data,
     *  the fills (a fill for a group not in the show is kept). True when
     *  anything differs from what @p d had. */
    bool capture(Data &d) const;
    /** The doc was cleared: forget, without touching the rig. */
    void forget();

    /** Hold the house rig's bookkeeping through a batch of changes (Fill
     *  Roles: many lights into many groups): while held, a change is only
     *  noted; let go, it is followed once (one rigChanged()). Nests. */
    void hold(bool on);

    /** A venue is applied (its house rig is on, owners are followed). */
    bool isApplied() const { return m_applied; }

    /** @p id is a house fixture of the venue applied now. */
    bool isVenueFixture(quint32 id) const { return m_ids.contains(id); }
    QSet<quint32> venueFixtures() const { return m_ids; }

    /** The ids every venue's house rig uses: new show fixtures skip them. */
    void setReservedIds(const QSet<quint32> &ids) { m_reserved = ids; }
    bool isReservedId(quint32 id) const { return m_reserved.contains(id); }

    /** Fixtures in the show (not the venue's) that are House: with a
     *  venue applied, moveShowHouseIn() takes them into it. */
    QList<quint32> showHouseFixtures() const;
    /** Take them into the venue applied; how many moved. */
    int moveShowHouseIn();

    /** @p fill's heads into its group in the show (found again by name when
     *  the id has gone), each at its cell or the next free one; ids through
     *  @p remap. False when the show has no such group. */
    bool putFill(Fill &fill, const QMap<quint32, quint32> &remap = QMap<quint32, quint32>());

    /*********************************************************************
     * The venue's patch
     *********************************************************************/
public:
    /** Every universe's output patch as it is now. */
    QMap<quint32, QList<Universe::OfflinePatch>> currentPatch() const;
    /** The show's own patch, as the show file has it (the held base where
     *  one is held). */
    QMap<quint32, QList<Universe::OfflinePatch>> showPatch() const;
    /** With @p d applied: is the patch on the rig different from what @p d
     *  says (or, with none in @p d, from the show's)? */
    bool patchChanged(const Data &d) const;
    /** Put the show's own patch back on every universe (a venue's patch
     *  forgotten), holding it again as the base. */
    void restoreShowPatch();
    /** Put @p patch on universe @p universe now (a venue applied: its
     *  room's output chosen), not taken for an edit of the patch. */
    void putPatch(quint32 universe, const QList<Universe::OfflinePatch> &patch);
    static bool samePatch(const QList<Universe::OfflinePatch> &a, const QList<Universe::OfflinePatch> &b);
    /** The same place: the plugin and, for a network output, its target
     *  address and universe (whichever local interface it goes out of);
     *  else the same device. */
    static bool sameDestination(const QList<Universe::OfflinePatch> &a, const QList<Universe::OfflinePatch> &b);
    /** Venue @p d is applied and its own universe has an output open now
     *  (not waiting for its interface or network). */
    bool roomOutputLive(const Data &d) const;

    /** "Not ours" of @p d onto the universes (none for empty). */
    void applyNotOurs(const QList<NotOurs> &notOurs);
    /** "U1 401–512", "U6" -- one line of the list, 1-based. */
    static QString notOursText(const NotOurs &n);
    /** "401-512" / "" -> a range; false when it does not read. */
    static bool parseRange(const QString &text, int &from, int &to);

    /*********************************************************************
     * The clash check (docs/design/VENUES.md section 6)
     *********************************************************************/
public:
    struct Clash
    {
        enum Kind { Overlap, NotOursKind, Slot, Output };
        Kind kind = Overlap;
        quint32 universe = 0;       //!< zero-based
        quint32 address = 0;        //!< zero-based, where it starts
        quint32 channels = 0;
        QString text;               //!< one line, for people
    };
    /** What going live with @p d would clash on. @p applied: @p d is the
     *  venue on the rig now (its house fixtures are the doc's); else a dry
     *  run of @p d's against the show's tour package. */
    QList<Clash> clashes(const Data &d, bool applied) const;
    static QString kindName(Clash::Kind kind);

signals:
    /** While a venue is applied the house rig changed (a fixture moved in
     *  or out, a fill, a house fixture's place): VenueCorrections captures
     *  and writes the sidecar. @p soon: a burst (a drag) -- wait a little. */
    void rigChanged(bool soon);
    /** The output patch changed while a venue is applied. */
    void patchEdited();
    /** The house rig on the plot moved as a whole (lined up again, or the
     *  show's upstage line moved): the views put it where it is now. */
    void houseMoved();

private:
    void sync();
    /** Every house fixture on the plot moved by @p delta (mm). */
    void shiftHouse(const QPointF &delta);
    void followShowLines(bool moved);
    void watchUniverses();
    quint32 freeId(const QSet<quint32> &taken) const;
    void putFixture(HouseFixture &hf, QMap<quint32, quint32> &remap, const Data &d);
    /** Whether a house fixture at its address clashes with what the venue
        keeps (not ours) or with the show's slots (a Tour slot, when the show
        has House slots at all). Overlaps are Doc::addFixture()'s to refuse. */
    bool clashesOnPut(const Fixture *fx, const Data &d) const;
    void keepUnmodified(bool was);

private:
    Doc *m_doc;
    bool m_applied = false;
    bool m_writing = false;
    QSet<quint32> m_ids;
    /** House fixtures that could not be put in (a definition missing on
     *  this computer): kept in the venue as they were, never dropped. */
    QSet<quint32> m_unloaded;
    QSet<quint32> m_reserved;
    QSet<Universe *> m_watched;
    Datum m_datum;
    QPointF m_offset;
    int m_hold = 0;
    bool m_heldChange = false;
};

/** @} */

#endif
