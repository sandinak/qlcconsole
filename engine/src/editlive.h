/*
  Q Light Controller Plus
  editlive.h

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

#ifndef EDITLIVE_H
#define EDITLIVE_H

#include <QObject>
#include <QPointer>
#include <QHash>
#include <QList>
#include <QSet>
#include <functional>

#include "faderpickup.h"
#include "outputlayer.h"
#include "scene.h"
#include "qlcengine_export.h"

class SurfacePages;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Edit Live (Q337-Q339, docs/features/edit-live.md): in Operate, the
 * surface pages' knobs and faders trim what the running cue puts on the
 * selected fixtures, and Store writes only what was trimmed into the look
 * that sets it now -- the cue's own layer, or the earlier cue it tracks
 * from -- as one undo step.
 *
 * The trims are an OutputLayer (as Park, Highlight and Refine reach the
 * rig) at the Simple Desk's priority, Override: over the cue lists and the
 * override hits, under Highlight, Flash, Focus and Park; the Grand Master
 * and Blackout still apply. Only the channels a trim moved are on it, and
 * the show file is not touched until Store.
 *
 * GO is never held (Q338 a): when the running cue changes, the trims go at
 * once and are kept for leftBehindMs() as "left behind", which
 * storeLeftBehind() still stores into the cue they were made on.
 *
 * On only in Operate; it turns off (dropping the trims) on a switch to
 * Design, when the show is closed, and at the emergency stop. Who may
 * turn it on (the show PIN) is the UI's to ask. GUI thread.
 */
class QLC_ENGINE_EXPORT EditLive final : public QObject
{
    Q_OBJECT

public:
    EditLive(Doc *doc, SurfacePages *pages, QObject *parent = nullptr);
    ~EditLive() override;

    /** One trimmed setting: a fixture's attribute (an encoder bank slot),
     *  from and to (0-1), as the popup lists them. */
    struct Trim
    {
        quint32 fixture = 0;
        int bank = 0;
        int slot = 0;
        float from = 0.0f;
        float to = 0.0f;
    };

    bool isOn() const { return m_on; }
    /** On (Operate only: false and @p why otherwise) or off (drops the
     *  trims). */
    bool setOn(bool on, QString *why = nullptr);

    /** The cue the trims are on (invalid: none yet). */
    quint32 cue() const { return m_cue; }
    /** The cue running now in the show's current production (the first
     *  running list when none is current). */
    quint32 liveCue() const;
    /** "1.0.2 Chorus" */
    QString cueText(quint32 cueId) const;

    /** The pending settings, in the order they were first touched. */
    QList<Trim> trims() const;
    bool hasTrims() const { return !m_pending.isEmpty(); }
    /** Stored trims still held on the rig until the cue changes (the
     *  running cue plays the stored looks from its next GO). Drop lets go
     *  of them; an undo of the Store does too. */
    bool isHolding() const;
    /** Drop has something to let go of: pending trims, or held ones. */
    bool canDrop() const { return hasTrims() || isHolding(); }
    /** What the cue list plays its intensity at now (its master, 0-1):
     *  the trims' intensity channels follow it, so what Edit Live puts on
     *  stage is never brighter than the cue would play. */
    qreal listIntensity() const;
    /** The same for the list(s) of cue @p cueId (1.0: none). */
    qreal listIntensityOf(quint32 cueId) const;
    /** "Spot 1 · Red · 40% → 62%" */
    QString trimText(const Trim &t) const;

    /** Whether Edit Live trims what @p slot of @p bank means (intensity,
     *  colour, position, zoom, focus, iris, frost; not wheels or strobe). */
    static bool canTrim(int bank, int slot);

    /** The fixtures a trim acts on: the programmer selection (a test
     *  stands in with @p probe; empty: the selection). */
    void setSelectionProbe(const std::function<QList<quint32>()> &probe) { m_selection = probe; }

    /*********************************************************************
     * Trimming (the board's pages, through SurfacePages)
     *********************************************************************/
public slots:
    /** A knob or encoder on a page turned. False (message()): refused. */
    bool adjust(int bank, int slot, int detents, bool fine);
    /** A fader on a page moved to @p value (0-255): it picks up first. */
    bool level(quint32 universe, quint32 channel, int bank, int slot, uchar value);

    /*********************************************************************
     * Store and Drop
     *********************************************************************/
public:
    /** Store the pending trims into the looks that set them in the running
     *  cue: one undo step, and a note (stored()). They stay on the rig
     *  until the cue changes (the running cue plays the stored look from
     *  its next GO). False (@p why): nothing stored. */
    bool store(QString *why = nullptr);
    /** The pending trims go at once (no fade); with none pending, the held
     *  (stored) ones go back to what the cue plays. */
    void drop();

    /** After a GO: the trims that went with the old cue, for leftBehindMs(). */
    bool hasLeftBehind() const { return !m_left.values.isEmpty(); }
    quint32 leftBehindCue() const { return m_left.cue; }
    int leftBehindCount() const { return m_left.trims.size(); }
    /** "Store to Cue N": into the looks that set them in that cue. */
    bool storeLeftBehind(QString *why = nullptr);
    void forgetLeftBehind();
    static int leftBehindMs() { return 30000; }

    /** One fixture of a layer ride (LayerRides, CONTROL_MAP_PLACES B3):
     *  its dimmer on stage before (@p from) and with (@p to) the ride, at
     *  the list master @p scale it was picked up at; @p layer the ridden
     *  layer. */
    struct RideLevel
    {
        quint32 fixture = 0;
        quint32 layer = 0xFFFFFFFF;
        uchar from = 0;
        uchar to = 0;
        qreal scale = 1.0;
    };
    /** The channel a RideLevel's level is on, for a fixture with no dimmer:
     *  its virtual dimmer (the colour emitters scaled together,
     *  QLCPalette::virtualDimmerChannels()), stored as a Dimmer look. */
    static constexpr quint32 VirtualDimmer = 0xFFFFFFFE;
    /** The channel a level is on for @p f: its dimmer (the master, else
     *  the first head's), else VirtualDimmer when it has colour emitters,
     *  else QLCChannel::invalid(). */
    static quint32 levelChannel(const Fixture *f);

    /** Store layer rides into cue @p cueId: each fixture's dimmer into the
     *  look that sets it there -- the ridden layer when it sets it -- through
     *  the trims' own path, as one undo step. A value that tracks in from an
     *  earlier cue (docs/design/SURFACE_STATE_COLOURS.md §1): with
     *  @p inThisCue, set in @p cueId on an own layer of that target holding
     *  only what was ridden (made when the cue has none; the layer's other
     *  values keep tracking), else written into the earlier cue it tracks
     *  from (SHIFT + ENTER, D22's Update). Works in Design and Operate (who
     *  may store is the caller's to ask); does not need Edit Live on.
     *  False (@p why): nothing stored. */
    bool storeRide(quint32 cueId, const QList<RideLevel> &levels, QString *why = nullptr, bool inThisCue = false);

    /** The last Store's note ("Stored Intensity into Warm in cue 1.0.1"). */
    QString lastNote() const { return m_note; }

public slots:
    /** The running cue may have changed (a GO, a stop): the trims drop. */
    void checkCue();

signals:
    void onChanged(bool on);
    /** The trims (or what is held) changed. */
    void changed();
    /** A refusal or a hint, for the footer ("select fixtures to trim"). */
    void message(const QString &text);
    /** A GO took the trims with the old cue @p cueId (@p count settings). */
    void leftBehind(quint32 cueId, int count);
    void stored(const QString &note);

private:
    /** What a Store writes: the trims as deltas, over the look's levels. */
    struct Snapshot
    {
        quint32 cue = 0xFFFFFFFF;
        QList<Trim> trims;
        QHash<quint64, uchar> values;   //!< (fixture << 32 | channel) -> trimmed, on stage
        QHash<quint64, uchar> base;     //!< on stage before the trim
        QHash<quint64, int> look;       //!< the look's level (cueLevels())
        QHash<quint32, qreal> scale;    //!< the list master when the fixture was first touched
        /** A layer ride's: per fixture, the layer stored into when it sets
         *  the key (none: the layer that sets it, as for a trim). */
        QHash<quint32, quint32> layerOf;
        QString label;                  //!< the undo step's (empty: the trims')
        /** A value tracked in from an earlier cue is set in this cue (an
         *  own layer), not in the cue it tracks from (storeRide()). */
        bool inThisCue = false;
    };
    /** A Store, held on stage until the cue changes: its undo step (by
     *  stamp) and what it put there. In the undo history: held (unless
     *  Drop let go of it); undone: let go; redone: held again. */
    struct Hold
    {
        quint64 stamp = 0;
        QHash<quint64, uchar> stage;    //!< channel -> on stage
        QHash<quint64, int> look;       //!< channel -> the look's level now
        bool dropped = false;
    };

    QList<quint32> selection() const;
    bool begin(int bank, int slot, QList<quint32> *fixtures);
    void seed(const QList<quint32> &fixtures);
    QHash<quint64, uchar> valuesOf(const QList<quint32> &fixtures) const;
    void noteMoved(const QHash<quint64, uchar> &before, int bank, int slot);
    void afterEdit();
    void push();
    Snapshot snapshot() const;
    /** @p written: each channel's look level as written (the hold's). */
    bool storeSnapshot(const Snapshot &snap, QString *why, QHash<quint64, int> *written = nullptr);
    void clearAll();
    void connectSources();
    void connectMaster();
    void recomputePending();
    void applyHolds();
    void treeChanged();
    bool isIntensity(quint32 fixture, quint32 channel) const;

private:
    Doc *m_doc;
    SurfacePages *m_pages;
    bool m_on = false;
    bool m_sourcesConnected = false;
    quint32 m_cue;
    OutputLayer m_layer;
    /** What is on stage where the trims start (seeded from the output, so
     *  the first touch never jumps), and where they are now: scratch
     *  scenes, never the show's. */
    QPointer<Scene> m_base;
    QPointer<Scene> m_trim;
    /** What the stage had before any trim, per channel. */
    QHash<quint64, uchar> m_original;
    /** The look's level per channel (cueLevels(), 0 included), and as the
     *  stores held now have made it: what a Store adds the trim to. */
    QHash<quint64, int> m_lookOriginal;
    QHash<quint64, int> m_look;
    /** The list master when each fixture was first touched. */
    QHash<quint32, qreal> m_seedScale;
    QSet<quint32> m_seeded;
    /** (fixture, bank, slot) pending, in the order first touched. */
    QList<quint64> m_pending;
    /** The channels each (fixture, bank, slot) moved: an attribute moved
     *  back to where it was is no longer pending, whatever else moved. */
    QHash<quint64, QSet<quint32>> m_slotChannels;
    QList<Hold> m_holds;
    /** The list master's attribute signals (the cue's list and its parent's). */
    QList<QMetaObject::Connection> m_masterConnections;
    /** A Store to Cue offer's generation: an old offer's timer is not the
     *  new one's. */
    quint32 m_leftGeneration = 0;
    QHash<quint64, FaderPickup> m_pickups;
    Snapshot m_left;
    QString m_note;
    std::function<QList<quint32>()> m_selection;
};

/** @} */

#endif
