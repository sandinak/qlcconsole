/*
  Q Light Controller Plus
  layerrides.h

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

#ifndef LAYERRIDES_H
#define LAYERRIDES_H

#include <QObject>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>

#include "faderpickup.h"
#include "outputlayer.h"
#include "qlcengine_export.h"

class EditLive;
class Fixture;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Layer rides (docs/design/CONTROL_MAP_PLACES.md B3, decisions Q321, Q427;
 * docs/features/layer-rides.md): a fader on one Show Tree layer sets the
 * intensity of that layer's fixtures in the cue on stage, as a value. It
 * picks up at the level the layer plays now (Q299) and can go to full
 * (Q427 B).
 *
 * The cue on stage is the running cue in Operate (EditLive::liveCue()),
 * and in Design the previewed one (the Show Tree's selection), or the
 * running cue while a run holds the preview.
 *
 * The rides are an OutputLayer at Edit Live's priority (the Simple Desk's,
 * Override): over the cue lists and the preview, under Highlight, Flash,
 * Focus and Park; the Grand Master and Blackout still apply. Only the
 * dimmer channels of the ridden layers' fixtures are on it, and they
 * follow the list master the way Edit Live's trims do (from where it was
 * when the ride was picked up), so a ride is never brighter than its value
 * at the master it started under.
 *
 * A ride drops -- cleared at once, no fade, the cue plays as written --
 * when the cue on stage changes (a GO, Back, a stop; in Design another cue
 * previewed or the preview stopped), at ALL OFF, at a switch of mode
 * (Design / Operate, or the board's own: drop()), when the show closes and
 * when its layer leaves the cue. A held fader is not followed after that
 * until it is picked up again.
 *
 * A fixture with no dimmer but colour emitters (an RGB bar) is ridden by
 * its virtual dimmer (docs/design/VIRTUAL_DIMMER.md): its level is the
 * one its look's Dimmer gives it, and the ride scales what is on its
 * emitters (a colour effect keeps moving under it) -- or, from a level of
 * 0, lights the cue's colour at the ride's level. Store writes a Dimmer
 * look on it, never a Colour one.
 *
 * Store writes the rides into the looks that set them, as one undo step,
 * through Edit Live's store path (EditLive::storeRide()); a layer that
 * tracks in is set in the cue on stage (its own layer), unless asked to
 * write the cue it tracks from. GUI thread.
 */
class QLC_ENGINE_EXPORT LayerRides final : public QObject
{
    Q_OBJECT

public:
    LayerRides(Doc *doc, EditLive *editLive, QObject *parent = nullptr);
    ~LayerRides() override;

    /** The cue the rides act on now (invalid: none on stage). */
    quint32 stageCue() const;
    /** The cue the rides are on (invalid: none yet). */
    quint32 cue() const { return m_cue; }

    /** Ride layer @p layerId of the cue on stage to @p value (0-255). From
     *  a fader, @p universe / @p channel name it: it picks up first, and a
     *  motor fader asks (*@p sendBack) to be sent level(). False with a
     *  message(): refused, or waiting to be picked up. @p faderAt: where
     *  the fader stood before this move, when known (a motor put it there;
     *  -1: not known), so a quick push from the layer's level is taken. */
    bool ride(quint32 layerId, uchar value, quint32 universe = UINT_MAX, quint32 channel = UINT_MAX,
              bool *sendBack = nullptr, int faderAt = -1);

    /** What layer @p layerId plays at now (0-255): its ride's value, else
     *  the highest of its fixtures' dimmers on stage (-1: it is not in the
     *  cue on stage, or lights no dimmer). */
    int level(quint32 layerId) const;
    /** Whether layer @p layerId is ridden now. */
    bool isRiding(quint32 layerId) const { return m_rides.contains(layerId) && m_rides.value(layerId).value >= 0; }
    /** The layers ridden now, in the order first moved. */
    QList<quint32> riddenLayers() const;
    bool hasRides() const;
    /** A ride moved since it was picked up or stored: what Store keeps. */
    bool hasPending() const;
    /** Layer @p layerId's ride moved since it was picked up or stored. */
    bool isPending(quint32 layerId) const;

    /** Store the pending rides (one undo step). False (@p why): nothing.
     *  A ridden layer that tracks in from an earlier cue is set in the cue
     *  on stage, an own layer with just its level (its other values keep
     *  tracking; docs/design/SURFACE_STATE_COLOURS.md §1); @p atSource
     *  (the board's SHIFT + ENTER) writes it into the cue it tracks from. */
    bool store(QString *why = nullptr, bool atSource = false);
    /** Drop every ride at once (no fade); @p reason for dropped(). */
    void drop(const QString &reason = QString());

    /** The board on @p universe went or came back: where its faders are is
     *  not known any more, so each is picked up afresh. The rides stay. */
    void forgetFaders(quint32 universe);

    /** The fixtures a layer of the cue on stage lights that have a dimmer,
     *  real or virtual (what a ride of it moves). */
    QList<quint32> layerFixtures(quint32 layerId) const;

public slots:
    /** The cue on stage may have changed: the rides drop if it did. */
    void checkCue();

signals:
    /** The rides changed (moved, dropped, stored). */
    void changed();
    /** Rides that had moved were let go of (@p layers' names) because of
     *  @p reason ("GO", "ALL OFF", ...), for the footer and the Board Log. */
    void dropped(const QStringList &layers, const QString &reason);
    /** A refusal or a hint ("move up to 62 % to pick up"). */
    void message(const QString &text);
    /** A Store's note. */
    void stored(const QString &note);

private:
    struct Ride
    {
        QList<quint32> fixtures;
        QHash<quint32, uchar> base;     //!< each fixture's dimmer on stage when picked up (or stored)
        QHash<quint32, quint32> channel;//!< each fixture's dimmer channel (EditLive::VirtualDimmer: none)
        /** A fixture with no dimmer (its virtual dimmer): its colour
         *  emitters at full in the cue, to light them from black. */
        QHash<quint32, QHash<quint32, uchar>> full;
        /** A virtual dimmer's level under the ride when picked up: what its
         *  scale is worked out from (kept through a Store, as the stage
         *  plays the old look until the cue changes). */
        QHash<quint32, uchar> under;
        qreal scale = 1.0;              //!< the list master when picked up
        int value = -1;                 //!< the ride's value (-1: picked up, not moved)
        QString name;
    };

    bool liveIsStage() const;
    qreal masterOf(quint32 cueId) const;
    void connectSources();
    void connectMaster();
    void push();
    QString layerName(quint32 layerId) const;
    /** The level an effect on layer @a layerId works from: its Dimmer look,
     *  else full; under list master @a master. */
    int effectBase(quint32 layerId, qreal master) const;
    /** An effect is moving a colour emitter of @a f now. */
    bool isEffectOnEmitters(const Fixture *f) const;
    bool seed(quint32 layerId, Ride *out) const;
    void treeChanged();
    /** In Design: each virtual dimmer's level under its ride read again
     *  from the previewed cue (it plays an edit at once). Whether one moved. */
    bool reseatVirtual();

private:
    Doc *m_doc;
    /** Guarded: the Control Map's children go in the order they were made. */
    QPointer<EditLive> m_editLive;
    OutputLayer m_layer;
    quint32 m_cue;
    bool m_sourcesConnected = false;
    QHash<quint32, Ride> m_rides;
    QList<quint32> m_order;
    QHash<quint64, FaderPickup> m_pickups;
    QList<QMetaObject::Connection> m_masterConnections;
};

/** @} */

#endif
