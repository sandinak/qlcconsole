/*
  Q Light Controller Plus - Unit test
  showreview_test.h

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

#ifndef SHOWREVIEW_TEST_H
#define SHOWREVIEW_TEST_H

#include <QObject>
#include <QSet>
#include <QTemporaryDir>

#include "showreview.h"

class FixtureGroup;
class QLCPalette;
class Fixture;
class Doc;
#include "qlcphysical.h"
#include <QVector3D>

class ShowReview_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* One test per check: a tiny show that trips it, and the near miss
       that must not (docs/design/SHOW_REVIEW.md section 6). */
    void howToFixCoversEveryCheck();
    void pat01();
    void pat02();
    void pat03();
    void pat04();
    void pat06();
    void fix01();
    void fix03();
    void fix30();
    void fix05();
    void fix07();
    void fix17();
    void fix19();
    void fix14();
    void fix15();
    void fix15Geometry();
    void aLightOfADamagedShowIsInNoDeck();
    void fix16();
    void fix16Rows();
    void fix18();
    void fix18SameNameTwoDefinitions();
    void fix16Single();
    void fix16Sources();
    void fix16Save();
    void fx07();
    void pwr01();
    void pwr01Palette();
    void pwr03();
    void pwr05();
    void pwr05Effects();
    void pwr06();
    /** Board Q351: Behaves as set by hand (FIX-20) and a 3R+ laser as a
     *  Light (FIX-21) */
    void fix20fix21();
    /** A laser with no class, or with no off value at 0 (FIX-26) */
    void aLaserThatMayNotBeHeldOff();
    void fix31();
    /** Board Q352/Q353: hazard cues with no spotter's control (FIX-22, an
     *  error); every hazard and switch with its kind (FIX-23, notes) */
    void fix22fix23();
    /** Hazard workflow H1: FIX-22 on each hazard's list of spotters -- the
     *  Board operator's needs this computer's keys (Control ▸ Control Surfaces…), a phone
     *  spotter's needs a PIN, nobody on it never fires (Show Settings ▸
     *  Hazards). */
    void fix22SpotterLists();
    void file01();
    void file02();
    void file07();
    /** FILE-08: a video track in Build or Train (Q444 B) */
    void file08();
    void name01();
    void name02();
    void pal01();
    void pal02();
    void pal03();
    void pal05();
    void cue01();
    void cue02();
    void songsFlowOrStartClean();
    void aSongNotWrittenYetIsNoCarryOver();
    void anOldAcceptancePerAttributeStillCounts();
    void cue04();
    void cue05();
    void cue06();
    void cue07();
    void cue08();
    void cue11();
    void vc01();
    void teach01();
    void pwr09();
    void pwr09UsesTheHouseFloors();
    void zonesSaveAndLoad();
    void zoneGeometry();
    void laserWindowAndPwr09();
    void pwr10();
    void pwr11();
    void pwr11Mover();
    void maskCutsTheWindow();
    void laserClassPwr09();
    void pwr11Band();
    void pwr13LaserInZone();
    void pwr11BehindCyc();
    void pwr11BandedPan();
    void pwr12Backwash();
    void pwr14DarkActingArea();
    void pwr12Meant();
    void pwr12WarnStates();
    void pwr12AimAtCyc();
    void pwr12Curtain();
    void sceneryOnPurposeSaves();
    void cue03();
    void cue12();
    void pat05();
    void fix02();
    void fix08();
    void fx02();
    void fx03();
    void file03();
    void moveSpeed();
    void moveSpeedUsesThePointingBand();
    void mov01();
    void mov02();
    void mov08();
    void mov13();
    void mov14();
    void mov15();
    void mov15Held();
    /** The VcIndex reads the Virtual Console without it */
    void vcIndexReads();
    void vc03();
    /** A hit with a button of its own is one somebody can fire: H1 to H4
     *  and Show 1 to 4 on the game controller, more on this show's boards */
    void vc03KnowsTheHitButtons();
    void vc04();
    void vc05();
    void vc06();
    void vc08();
    void cue13();
    void vc02();
    void vc13();
    void vc07();
    void vc09();
    /** Phase R: the stop's device missing (CTL-01). */
    void stopDeviceMissing();
    void cue15();
    /** CUE-17: a press (the candles' Dim) that tracks; quiet released */
    void cue17();
    void cue18();
    void cue19();
    void ven01();
    void ven02();
    void ven05();
    void ven09();
    void ven10();
    /** VEN-11: a standard house cue whose every role is empty in the
     *  venue applied; one with a light is not said */
    void ven11();
    void blk01();
    void blk02();
    /** CUE-12's Virtual Console button */
    void cue12Vc();

    /** Accept -> saved -> loaded: quiet; what it read changes: Changed with
     *  the note; something else changes: still accepted; the subject gone:
     *  dropped at save */
    void acceptanceRoundTrip();
    /** A note is required; reopen; turn a check off and on */
    void acceptRules();
    /** Nothing accepted: nothing written; unknown attributes kept */
    void xmlIsQuietAndKeepsTheUnknown();
    /** The same show gives the same fingerprints, loaded twice */
    void fingerprintsAreStable();
    /** The footer's design entries map to catalog ids; runtime ones don't */
    void footerFoldsUnderCatalogIds();
    /** A footer entry whose every item was marked Not a Problem is
     *  answered; one item that wasn't, or that changed, and it isn't */
    void aFooterEntryIsAnsweredByItsFindings();
    /** Every jump of a finding names a place, and what it hands over is
     *  that kind of thing: a palette's look never opens a light */
    void aFixThatChangesHowACuePlaysIsAskedFor();
    /** --review: exit codes, text and JSON, the show never written */
    void cli();

    /** Every check in the catalog fired in a test above, and kept quiet in one */
    void everyCheckIsTested();

private:
    QList<ReviewFinding> findings(const QString &check, const ShowReview::Options &options = ShowReview::Options());
    bool fires(const QString &check, const ShowReview::Options &options = ShowReview::Options());
    bool quiet(const QString &check, const ShowReview::Options &options = ShowReview::Options());
    Fixture *par(const QString &name, quint32 address, quint32 universe = 0);
    Fixture *dimmer(const QString &name, quint32 address);
    Fixture *mover(const QString &name, quint32 address);
    /** A laser (or star projector) on the plot at @a at, thrown @a aimDown degrees below
     *  level toward the audience; @a beamDeg its lens */
    Fixture *laser(const QString &name, quint32 address, QLCPhysical::Emission emission,
                   double beamDeg, const QVector3D &at, double aimDown);
    FixtureGroup *group(const QString &name, const QList<Fixture *> &members);
    QLCPalette *colour(const QColor &c);
    /** Rewrite the Show Tree's saved XML and load it back */
    void editTree(const std::function<void(QString &)> &edit);
    QString saveShow() const;
    /** Give the Doc a Virtual Console of @a widgets (inside its top frame) */
    void console(const QString &widgets, const QString &properties = QString());
    bool loadShow(Doc *doc, const QString &xml) const;

private:
    Doc *m_doc = nullptr;
    QTemporaryDir m_dir;
    static QSet<QString> s_fired;
    static QSet<QString> s_quiet;
};

#endif
