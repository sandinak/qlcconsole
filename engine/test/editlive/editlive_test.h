/*
  Q Light Controller Plus - Unit test
  editlive_test.h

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

#ifndef EDITLIVE_TEST_H
#define EDITLIVE_TEST_H

#include <QTemporaryDir>
#include <QObject>
#include <QList>

class Doc;
namespace ShowTree { struct Layer; }
class Chaser;
class EditLive;
class IOPluginStub;
class SimMidiDevice;

/* Edit Live (Q337-Q339, docs/features/edit-live.md): a simulated APC40's
   page controls trim the running cue of a tracking show in Operate, and
   Store writes only what was trimmed into the look that sets it. */
class EditLive_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void offNothingHappens();
    void onlyInOperate();
    void aTrimMovesOnlyThatAttribute();
    void storeWritesOnlyTheTouchedAttributeIntoTheTrackingSource();
    void aFaderPicksUpThenTrims();
    void dropPutsTheCueBack();
    void goDropsTheTrimsAndTheNoticeStoresToTheRightCue();
    void theEmergencyStopClearsIt();
    void designTurnsItOff();
    void goingOnToOperateFromRehearsalTurnsItOff();

    /* The review of d01a79bfb: most fail there; stopAllDropsTheTrims,
       closingTheShowTurnsItOff, theGrandMasterStillAppliesOverTrims and
       anEvenMoveOfAFanKeepsTheFan held already and guard it */
    void aPartOfALayerGetsItsOwnException();
    void anEvenMoveOfAFanKeepsTheFan();
    void anUnevenMoveOfAFanStoresEachHead();
    void oneHeadOfAFanStoresWhereItIs();
    void theLayerThatSetsTheKeyIsTheOneStored();
    void theListMasterScalesTheTrimsAndNotTheStore();
    void theGrandMasterStillAppliesOverTrims();
    void stopAllDropsTheTrims();
    void closingTheShowTurnsItOff();
    void undoOfAStoreLetsGoOfTheStage();
    void dropAfterStoreLetsGoOfTheStage();
    void thePmjsFadersNeverTrim();
    void aSubCueGoDropsTheTrims();
    void anAttributeMovedBackIsNotPending();
    void aRefusedControlStaysTheShows();

    /* Layer rides (CONTROL_MAP_PLACES B3, §5): each fails without
       LayerRides' drop / follow / store */
    void aLayerRideDropsAtGo();
    void aRideIsGoneAtAllOffAndModeSwitch();
    void aRideWorksOverThePreviewInDesign();
    void aLayerRideFollowsTheListMaster();
    void storeKeepsALayerRide();

    /* The virtual dimmer (docs/design/VIRTUAL_DIMMER.md, bench NX2): each
       fails on b06de9e4c, where a layer of RGB-only fixtures had no dimmer
       to ride */
    void aColourOnlyLayerRidesItsVirtualDimmer();
    void aVirtualDimmerRideScalesWhatPlaysUnderIt();
    void aVirtualDimmerRidesUpFromBlack();
    void aMixedLayerRidesDimmersAndColourTogether();
    void storeOfAVirtualDimmerWritesADimmerLook();
    void aStoredVirtualDimmerHoldsInDesign();
    void anIntensityTrimOfAColourOnlyLightStoresADimmerLook();

    /* The review of 4835ca7c4: each fails there (anUnboundFaderStaysTheShows
       guards: an unbound control was never the page's) */
    void aWholeFanMovedAsOneMovesTheFan();
    void someHeadsWithOneResultAreOneException();
    /** 0.7 review: every stored level was "Edit Live level" in the Library. */
    void aStoredValueIsNamedForWhatItIsAndWhere();
    void twoKindsOfMoverStoreEachTheirOwnAngle();
    void theFirstTouchStartsFromTheStage();
    void undoingASecondStoreKeepsTheFirstHeld();
    void undoThenRedoHoldsAgain();
    void anUnboundFaderStaysTheShows();

    /* The review of c79f0e553: each fails there */
    void anUnsetFocusStoresWhatTheStageShows();

    /* The review of 5c48eaa11: each fails there */
    void anUnsetFocusStoredTwiceStaysWhereTheStageIs();
    void anUnsetZoomStoredTwiceStaysWhereTheStageIs();

    /* Round 5: fails on 48e8cefee (head 0's colour written to every head) */
    void aPixelBarWhoseHeadsDifferIsNotStored();

    /* Train 053o's cross-branch review: each fails on 72ae430a3 */
    void aSetupHoldOrAnAssignStandsItDown();
    void aSetupHoldGivesThePageLampsBack();

private:
    bool show();
    void go();
    void tick(int n = 1);
    QByteArray frame();
    QList<int> spotPan() const;
    QByteArray postFrame();
    const ShowTree::Layer *childOf(quint32 cue, quint32 group, quint32 fixture) const;
    int lookValue(const ShowTree::Layer *layer, const QString &key, int index = 0) const;
    void trimRed(int from, int to);
    int dimmerAt(quint32 fixture);
    quint32 layerId(quint32 cue, quint32 group) const;
    quint32 addBars(quint32 dimmerPalette);
    int blueAt(quint32 fixture);

    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    SimMidiDevice *m_apc = nullptr;
    EditLive *m_live = nullptr;
    QTemporaryDir m_settings;
    QList<quint32> m_selection;
    Chaser *m_chaser = nullptr;
    quint32 m_spot = 0, m_par1 = 0, m_par2 = 0, m_par3 = 0, m_spot2 = 0, m_spot3 = 0, m_spot4 = 0, m_alpha = 0;
    quint32 m_pars = 0, m_spots = 0, m_movers = 0, m_par1Only = 0, m_mixed = 0;
    quint32 m_c1 = 0, m_c2 = 0, m_c3 = 0, m_c4 = 0, m_s1 = 0, m_s2 = 0;
    quint32 m_bar1 = 0, m_bar2 = 0;
    quint32 m_red = 0, m_blue = 0, m_full = 0, m_front = 0, m_half = 0, m_fan = 0, m_dimFan = 0;
};

#endif
