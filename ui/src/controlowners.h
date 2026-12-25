/*
  Q Light Controller Plus
  controlowners.h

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

#ifndef CONTROLOWNERS_H
#define CONTROLOWNERS_H

#include <QCoreApplication>
#include <QSharedPointer>
#include <QPointer>
#include <QString>
#include <QList>
#include <QHash>
#include <QSet>
#include <functional>

#include "controlmap.h"
#include "qlcui_export.h"

class QLCInputSource;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Who listens to a control (docs/design/CONTROL_SCOPES.md §1, §8 phase 1,
 * board Q297): the one answer every Learn asks before it takes a MIDI note
 * or CC, an OSC message or a computer key. The listeners are the Control
 * Map's triggers and its emergency stop, the encoder bank, every Virtual
 * Console widget's external inputs, the speed masters' and the Grand
 * Master's inputs, the channel groups' inputs and the PMJ Black 1 overlay.
 *
 * One job per control: a control another listener has is refused at Learn,
 * naming it (refusal()), with Move It Here (release()) -- except where the
 * owner can't let go: the PMJ's controls come with its profile, the encoder
 * bank's runs (its encoders, pushes and bank buttons) are set up together,
 * and nothing takes the emergency stop's control (its own Learn can take a
 * control from anything except those). In a window that applies on OK, Move
 * It Here takes the control only when it is accepted.
 *
 * Every owner has a place. A Control Map trigger has its own (a cue, a cue
 * list, a production or everywhere: phase 3, Q295, Q296); every other
 * listener is everywhere. Two triggers at different places share a control
 * (the narrowest armed one fires), so only two at the same place collide --
 * and those may step through instead (Q303). A trigger and any other
 * listener always collide.
 *
 * Two owners are this computer's, not the show's, and are asked only for
 * one control at a time (owners(), never collisions()): a game pad's
 * buttons and triggers are its Run map (Pad: "Cross is GO with L2 held on
 * the pad"; hits have their own buttons, RT held), and a computer key the app
 * already uses (Keyboard). Neither can be moved.
 *
 * Reads the models live and keeps nothing (GUI thread only).
 */
class QLC_UI_EXPORT ControlOwners final
{
    Q_DECLARE_TR_FUNCTIONS(ControlOwners)

public:
    /** The listeners. */
    enum Kind
    {
        Trigger,        //!< a Control Map binding
        EmergencyStop,  //!< the Control Map's emergency stop
        Encoder,        //!< a control of the encoder bank's device
        VCInput,        //!< one external input of a Virtual Console widget
        SpeedMaster,    //!< a speed master's Tap, Rate or Pause input
        GrandMaster,    //!< the Grand Master's input
        ChannelGroup,   //!< a channel group's input
        Pmj,            //!< the PMJ Black 1 overlay (fixed by its profile)
        /** A game pad's control: the pad's Run map (board Q324). This
         *  computer's, not the show's; never moved. Refuses a Control Map
         *  trigger and the stop only -- a one-press show trigger on a pad
         *  would skip the arm and the safety. */
        Pad,
        /** A computer key the app already uses: a menu shortcut, an edit
         *  key, a dialog's key, a Virtual Console widget's key. Never moved;
         *  refuses a Control Map trigger. */
        Keyboard,
        /** This computer's desk: its STOP, Grand Master, GO or Back
         *  (DeskRecord, Q309). Never moved; refuses everything of the show
         *  -- a trigger there is kept in the show but not armed here. */
        Desk,
        /** A board's Shift key (its layout's shiftChannel(); ctlmap-3 A4):
         *  held with STOP, GO and the Shift+ jobs. Never moved; refuses a
         *  show trigger and the stop -- one there would fire each time the
         *  operator reaches for Shift+STOP. */
        Shift,
        /** A key of a board's stop chord (its layout's stopChord(): the
         *  P1-M's STOP + RECORD, the MaizeDMX's X10 + X9) that has no other
         *  owner here (the desk's STOP, the PMJ's own keys are theirs).
         *  Never moved; refuses a show trigger and the stop: it is in the
         *  stop. */
        StopChord,
        /** A trigger a newer build wrote that this one keeps but can't run
         *  (ControlMap::keptTriggers(); index: which). Its control is still
         *  its: never moved from here (Remove it in the Control Map table);
         *  refuses a trigger and the stop. */
        KeptTrigger
    };

    /** The encoder bank's parts that listen (its rings and lamps are
     *  feedback lines and hear nothing). */
    enum EncoderPart { EncoderTurn, EncoderPush, BankNext, BankPrevious, BankDirect };

    struct Owner
    {
        Kind kind = Trigger;
        /** Where it is live (Q295): a trigger's own; everywhere for the rest. */
        ControlMap::Place place;
        /** What it does, as a person reads it ("Scene: Warm wash",
         *  "Speed master 1 Tap"). */
        QString thing;
        /** Where it is set up ("Control Map", "Virtual Console"). */
        QString where;
        /** Where to go to change it, for the "Who has it now" list. */
        QString fix;
        /** false: it can't give the control up (refusal() says why). */
        bool movable = true;
        QString fixedWhy;
        /** KeptTrigger: a song's trigger kept with songs off
         *  (ControlMap::KeptTrigger::song): it shares its control with show
         *  triggers at other places as it did, so collisions() never lists
         *  that pair; Learn and Assign still refuse its control. */
        bool keptSong = false;
        /** The rule that makes it a second job here, said after the refusal
         *  (a GO that is never shadowed, Q423); empty: none. */
        QString rule;
        /** Trigger: the control it is on (a hit may be on the pad's RT and a
         *  board control, Q440: taking one leaves the other). */
        quint32 universe = 0xFFFFFFFF;
        quint32 channel = 0xFFFFFFFF;

        /* Which one: per kind */
        ControlMap::Target target;      //!< Trigger, EmergencyStop
        int part = -1;                  //!< Encoder: EncoderPart; SpeedMaster: its Control
        int index = -1;                 //!< Encoder: slot; SpeedMaster: master; ChannelGroup: id; Pad: its role; Desk: DeskRecord::Role; KeptTrigger: which
        QPointer<QObject> widget;       //!< VCInput: the VCWidget
        quint8 inputId = 0;             //!< VCInput
        QSharedPointer<QLCInputSource> source;   //!< VCInput: the widget's source itself

        /** The same listener (the same trigger, widget input, master...). */
        bool sameAs(const Owner &o) const;
    };

    /** The place in words ("everywhere", "in cue 2.3"). */
    static QString placeName(Doc *doc, const ControlMap::Place &place);

    /** Everything that listens to @a channel of @a universe now
     *  (KeyboardUniverse: a computer key). A Virtual Console channel's
     *  page bits are left out: a widget on any page is the owner. */
    static QList<Owner> owners(Doc *doc, quint32 universe, quint32 channel);
    /** owners() of each of @a channels of @a universe, with ONE walk of
     *  the show however many are asked (the surface map draws a whole
     *  board at once). */
    static QHash<quint32, QList<Owner>> ownersOn(Doc *doc, quint32 universe, const QList<quint32> &channels);
    /** The channels of @a universe that a listener other than the PMJ
     *  overlay has now (a trigger, the stop, a widget...): the PMJ leaves
     *  their lamps to that listener (one lamp writer per control). One
     *  walk of the show, however many channels are asked about. */
    static QSet<quint32> showControls(Doc *doc, quint32 universe);
    /** Every control a listener has now, as (universe << 32 | channel),
     *  in universe and channel order (computer keys last): the show's
     *  listeners and this computer's desk roles. What Assign to Control…
     *  lists, each with its owners, before anything is pressed (phase A). */
    static QList<quint64> controls(Doc *doc);
    /** @a owners in words, for a list: "Scene: Warm (Control Map); Grand
     *  Master (Virtual Console)", or "Free" when there are none. */
    static QString ownersText(const QList<Owner> &owners);

    /** owners(), without @a self (the listener that is learning). */
    static QList<Owner> others(Doc *doc, quint32 universe, quint32 channel, const Owner &self);

    /** Whether @a a and @a b on one control is two jobs on it: two
     *  triggers at the same place (Q296: at different places they share
     *  it), a trigger and another listener, or two other listeners -- but
     *  not two Virtual Console widgets (Show Review's VC-06 has their page
     *  and job rules) and not two parts of the encoder bank's own device. */
    static bool collides(const Owner &a, const Owner &b);
    /** Whether every one of @a owners is a trigger (not the stop): a
     *  button may then step through them (Q303). */
    static bool allTriggers(const QList<Owner> &owners);

    /** "<control> already does <thing> (<where>). One job per control.",
     *  one line per owner, and the reason when one of them can't let go. */
    static QString refusal(Doc *doc, quint32 universe, quint32 channel, const QList<Owner> &owners);
    /** refusal() for a run of controls (the encoder bank's encoders,
     *  pushes, bank buttons): each owner named with its own control
     *  ("CC 10 already does A (where); CC 12 already does B (where)."),
     *  owners of one control together. @a taken: (channel, owner). */
    static QString runRefusal(Doc *doc, quint32 universe, const QList<QPair<quint32, Owner>> &taken);
    /** Whether Move It Here may take the control from all of @a owners. */
    static bool canMove(const QList<Owner> &owners);
    /** What Move It Here does on the undo side, in words: the app's undo
     *  doesn't cover inputs, so it says how to put it back. */
    static QString moveNote();
    /** moveNote() in a window that applies on OK (a widget's Properties,
     *  a speed master's Inputs…, the Virtual Console's Properties): the
     *  control is taken only when it is accepted. */
    static QString moveOnOkNote();

    /** Takes the control away from @a owner (it no longer reacts to it).
     *  false: it can't let go, or it is gone. */
    static bool release(Doc *doc, const Owner &owner);
    /** Whether release() of @a owner would work now: it can let go and it
     *  is still there (the trigger, the widget, the channel group...). */
    static bool canRelease(Doc *doc, const Owner &owner);
    /** release() for each of @a owners, all or nothing: false when any
     *  can't let go, and then every one keeps its control (none is
     *  released, or those released before one failed are put back). */
    static bool releaseAll(Doc *doc, const QList<Owner> &owners);

    /** The control in words ("MIDI · CC 7, MIDI ch 1", "Key · F5"). */
    static QString controlName(Doc *doc, quint32 universe, quint32 channel);

    /** The first button of @a universe's board (its input profile, in
     *  channel order) that nothing listens to now, beside @a besides: what
     *  a refusal offers instead (build 4910: "no recommended fix"). A page
     *  in @a besides' upper bits is kept. UINT_MAX: none (no profile, or
     *  every button has a job). */
    static quint32 firstFreeButton(Doc *doc, quint32 universe, quint32 besides);
    /** The refusal's plain fix, one line: use @a freeChannel (a free button
     *  on this board; UINT_MAX: none) and/or Move It Here from @a owners. */
    static QString recommendedFix(Doc *doc, quint32 universe, quint32 freeChannel, const QList<Owner> &owners);

    /** A control two or more listeners have now (a show saved before the
     *  refusal, or set up in files). */
    struct Collision
    {
        quint32 universe = 0;
        quint32 channel = 0;
        QList<Owner> owners;
        /** A trigger kept but never armed, and why (a show list's GO has its
         *  control, Q423): collisionText() says it. Empty: two jobs. */
        QString why;
    };
    /** Every control with two jobs, in universe and channel order. Two
     *  triggers at one place are not: they are there only because someone
     *  chose Step Through Them (Q303). */
    static QList<Collision> collisions(Doc *doc);
    /** One collision in words, with how to fix it. */
    static QString collisionText(Doc *doc, const Collision &c);

    /** Test hook: the PMJ channel names, so owners() can be checked
     *  without an overlay. Empty when @a channel isn't the PMJ's. */
    static QString pmjControlName(quint32 channel);

    /** What a game pad's control @a role (GamepadRole::Role) does on the
     *  pad, in @a family's words (PadNames::Family): "GO with L2 held",
     *  "the arm, with R1", "the hit buttons, held with A, B, X, Y or the D-pad". */
    static QString padJob(int role, int family);

    /** One job a control has now, for a person (jobsFor()). */
    struct Job
    {
        /** "Grand Master", "Main Tap", "page Move: Pan". */
        QString name;
        /** Extra: "on page Move only", "this computer's desk". */
        QString note;
        /** A surface page's job (not a listener: never refuses or moves). */
        bool isPage = false;
        /** The listener behind it (unused for a page job). */
        Owner owner;
    };
    /** The ONE read-only query: every job @a channel of @a universe has now
     *  -- the show's listeners (owners()), this computer's desk roles and
     *  the surface pages' controls. Empty: free. */
    static QList<Job> jobsFor(Doc *doc, quint32 universe, quint32 channel);
    /** @a jobs in words ("Grand Master (this computer's desk)"), or "free". */
    static QString jobsText(const QList<Job> &jobs);
    /** The surface-page jobs of @a jobs, in words (empty: none). */
    static QString pageJobsText(const QList<Job> &jobs);
    /** The listeners of @a jobs, with this computer's desk roles made
     *  movable: what a picker's Move It Here takes the control from (the
     *  desk role is cleared). A locked desk stays put. */
    static QList<Owner> listenersOf(Doc *doc, const QList<Job> &jobs);
    /** releaseAll() that hands back how to put it all back (empty:
     *  nothing was released). */
    static std::function<void()> releaseAllUndoable(Doc *doc, const QList<Owner> &owners);

    /** The desk owner of @a universe / @a channel when it is one of this
     *  computer's desk roles. */
    static bool deskOwner(Doc *doc, quint32 universe, quint32 channel, Owner *out);
    /** The board's own owner of @a channel of @a universe: its Shift key, or
     *  a key of its stop chord (A4; ControlMap::boardKeyOf(), the one rule
     *  the engine disarms a file's trigger by). False: neither. Every path
     *  that gives a control a show trigger or job asks this: Assign to
     *  Control… (owners()), the surface map's jobs, a refusal's free button. */
    static bool boardKeyOwner(Doc *doc, quint32 universe, quint32 channel, Owner *out);

    /** What the show's listeners on @a universe do, in words, for a notice
     *  that names what an unplugged device or a repatch takes with it
     *  (phase R): "Emergency Stop", "Grand Master", "GO of Main", then the
     *  other triggers, the Virtual Console's controls (counted past two),
     *  the encoder bank, the speed masters and the channel groups. The PMJ
     *  overlay's own controls are not jobs of the show. This computer's
     *  desk roles whose device is the universe's come first (deskJobsOn()),
     *  unless @a withDesk is false. */
    static QStringList jobsOn(Doc *doc, quint32 universe, bool withDesk = true);
    /** This computer's desk roles whose device is @a universe's, live or
     *  waiting for it (DeskRecord::rolesOn(): matched by the device, so a
     *  role whose device was just unplugged is still named):
     *  "this computer's STOP", ... */
    static QStringList deskJobsOn(Doc *doc, quint32 universe);

private:
    /** Every listener of the show with the control it hears, as
     *  (universe << 32 | channel): the one walk behind owners() and
     *  collisions(). */
    static QList<QPair<quint64, Owner>> owned(Doc *doc);
    /** owners() of one control, from @a all (owned()). */
    static QList<Owner> ownersFrom(Doc *doc, quint32 universe, quint32 channel,
                                   const QList<QPair<quint64, Owner>> &all);
};

/** @} */

#endif
