/*
  Q Light Controller Plus
  simpledeskengine.h

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#ifndef SIMPLEDESKENGINE_H
#define SIMPLEDESKENGINE_H

#include <atomic>
#include <QObject>
#include "qlcui_export.h"
#include <QMutex>
#include <QHash>
#include <QSet>
#include <QList>
#include <QMap>

#include "dmxsource.h"
#include "cue.h"
#include "genericfader.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class MasterTimer;
class FadeChannel;
class CueStack;
class Doc;

/** @addtogroup ui_simpledesk
 * @{
 */

#define KXMLQLCSimpleDeskEngine QStringLiteral("Engine")

class QLC_UI_EXPORT SimpleDeskEngine final : public QObject, public DMXSource
{
    Q_OBJECT

    /************************************************************************
     * Initialization
     ************************************************************************/
public:
    SimpleDeskEngine(Doc* doc);
    virtual ~SimpleDeskEngine();

    /** The emergency stop that started session @p session: let go of every
     *  channel it holds (Show only or not) that was not moved since, and
     *  its playbacks stopped. Pan, tilt and machinery stay where they are. */
    void releaseForStop(quint32 session);

    /** Start from scratch; clear everything */
    void clearContents();

private:
    Doc *m_doc;

    /************************************************************************
     * Universe Values
     ************************************************************************/
public:
    enum SimpleDeskCommand
    {
        ResetChannel,
        ResetUniverse,
        /** Let go of a curtain's channel (any machinery): it stays where it
         *  is unless something plays it -- never sent to 0 or its default,
         *  which would run the motor */
        ReleaseChannel,
        /** Another show: the desk's fader on this universe goes, and with
         *  it what it held for the show before */
        DropFader
    };

    /** Operate (not Rehearsal): the desk shows what goes out and changes
     *  nothing (owner, 2026-12-23). Going there lets go of all it holds
     *  (letGoForOperate()). */
    bool lookOnly() const;

    /** A channel moved by hand on the desk's own fader: as setValue(), and
     *  an armed hazard's too, in Rehearsal (OutputRuleKeeper::
     *  setHandLevel()). False, and @p why, when it may not be. */
    bool setByHand(uint channel, uchar value, QString *why = nullptr);
    /** Whether the desk keeps hazard @p fixtureId off (its Off button) */
    bool keepsOff(quint32 fixtureId) const;

    /** Set the value of a single channel: over everything that plays, until
     *  let go of (Universe::Desk). False, and nothing set, for a value above
     *  0 on a hazard's channel, armed or not: see refusedHazard(). */
    bool setValue(uint channel, uchar value);

    /** The hazard a value above 0 on @p channel is refused for, else
     *  Fixture::invalidId() */
    quint32 refusedHazard(uint channel) const;

    /** Get the value of a single channel */
    uchar value(uint channel) const;

    bool hasChannel(uint channel);

    /** Every channel the desk holds (absolute: universe << 9 | address). */
    QList<uint> heldChannels() const;

    /** Set a complete cue to universe */
    void setCue(const Cue& cue);

    /** Get universe contents as a Cue */
    Cue cue() const;

    /** Reset the values of the given universe to zero */
    void resetUniverse(int universe);

    /** Reset the value of the specified channel */
    void resetChannel(uint channel);

    /** Let go of every channel the desk holds */
    void releaseAll();

private:
    /** Tell the output rules what the desk holds now (OutputRuleKeeper::
     *  setDeskLevels()); m_mutex not held */
    void publishLevels(bool repatched = false);
    /** Forget every value above 0 held on a hazard: a held light set to
     *  Behave as a hazard, one patched under a held channel */
    void dropHazardLevels();
    /** Whether @p channel moves a curtain or other machinery */
    bool movesMachinery(uint channel) const;
    /** Let go of @p channel; @p stays: left at the desk's value until
     *  something else drives it, else back to its default */
    void letGo(uint channel, bool stays);
    /** The mode changed: into Operate, everything held is let go of */
    void checkMode();
    /** lookOnly(), for the output's thread */
    std::atomic<bool> m_shut{false};
    /** m_hand read again from the output rules */
    void readHand();
    /** What the hand has up on armed hazards (OutputRuleKeeper::
     *  handLevels()): held here, never one of m_values (m_mutex) */
    QMap <uint,uchar> m_hand;
    /** A map of channel absolute addresses and their values.
      * Note that only channels overridden by Simple Desk are here */
    QMap <uint,uchar> m_values;
    /** Show only: the session each channel was last really moved in */
    QHash <uint,quint32> m_channelEpochs;
    /** A fixture was patched, moved or unpatched: the desk's fader channels
     *  are rebuilt from m_values at the next write (under m_mutex) */
    bool m_repatched = false;

    /** A list of commands to be executed on writeDMX.
     *  This is used to sync reset requests with mastertimer ticks */
    QList< QPair<int,quint32> > m_commandQueue;
    /** The machinery's channels (absolute) a queued ResetUniverse leaves
     *  as they are (m_mutex) */
    QSet<quint32> m_resetKeeps;

    /************************************************************************
     * Cue Stacks
     ************************************************************************/
public:
    /** Get (and create if necessary) a cue stack with the given stack ID */
    CueStack* cueStack(uint stack);

signals:
    /** Operate began: it let go of @p channels channels */
    void letGoForOperate(int channels);

    /** Which channels the desk holds has changed: one taken, released, or
     *  a universe's or a cue's worth at once. */
    void heldChannelsChanged();

    /** Tells that the current cue within cuestack $stack has changed to $index */
    void currentCueChanged(uint stack, int index);

    /** Tells that the cuestack $stack was started */
    void cueStackStarted(uint stack);

    /** Tells that the cuestack $stack was stopped */
    void cueStackStopped(uint stack);

private:
    CueStack* createCueStack();

private slots:
    void slotCurrentCueChanged(int index);
    void slotCueStackStarted();
    void slotCueStackStopped();

private:
    QHash <uint,CueStack*> m_cueStacks;
    mutable QMutex m_mutex;

    /************************************************************************
     * Save & Load
     ************************************************************************/
public:
    /** Load SimpleDeskEngine contents from the given XML $root tag */
    bool loadXML(QXmlStreamReader &root);

    /** Save SimpleDeskEngine content to the given XML $doc */
    bool saveXML(QXmlStreamWriter *doc) const;

    /************************************************************************
     * DMXSource
     ************************************************************************/
public:
    /** @reimpl */
    void writeDMX(MasterTimer* timer, QList<Universe*> ua) override;

private:
    GenericFader::ChannelRef getFader(QList<Universe *> universes, quint32 universeID,
                          quint32 fixtureID, quint32 channel);

private:
    /** Map used to lookup a GenericFader instance for a Universe ID */
    QMap<quint32, QSharedPointer<GenericFader> > m_fadersMap;
    /** How many universes the last frame had */
    int m_universeCount = 0;
};

/** @} */

#endif
