/*
  Q Light Controller Plus - Unit test
  doc_test.h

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

#ifndef DOC_TEST_H
#define DOC_TEST_H

#include <QObject>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

class Doc;
class Fixture;
class QLCFixtureDef;
class Doc_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void patchedFinePairScalesAsOneValue();
    void adjacentFixturesAreNotAPair();
    /** A mode change that moves a light's dimmer: Blackout and the Grand
     *  Master hold it where it is now, at once, and not the channel it was
     *  on. The 16-bit pair of the old mode is gone, a channel that stayed
     *  what it was keeps its level, one that is new starts at its default. */
    void aModeChangeStaysUnderTheMasters();
    /** The same for a light given a new address in Fixture Properties. */
    void aNewAddressStaysUnderTheMasters();
    /** ... and of one whose channels run on into the next universe. */
    void aLightAcrossTwoUniversesStaysUnderTheMasters();
    /** Its definition cleared, then a new one, as Fixture Properties does it. */
    void aLightBetweenDefinitionsStaysUnderTheMasters();
    /** ... and after Remap Fixtures (replaceFixtures()). */
    void remappedFixturesStayUnderTheMasters();
    /** Another light's channels are left alone, even while a light passes
     *  over them (its universe set before its address). */
    void aLightPassingOverAnotherLeavesItAlone();
    /** A channel modifier ("No strobe"), HTP/LTP and Can fade stay on their
     *  channel when a mode change moves it, and wait for it while the mode
     *  has no such channel. */
    void aLimitFollowsItsChannelToTheNewMode();

    void normalizeComponentPath();
    void denormalizeComponentPath();
    void fixtureNamesAreUnique();

    void defaults();
    void mode();

    void createFixtureId();
    void addFixture();
    /** A fixture past the most universes a show can have is refused, said,
     *  not added with no universe under it (pb2: an RGB matrix on one
     *  crashed). Its last channel counts, for one running over the end. */
    void addFixturePastUniverseLimit();
    /** A patched fixture moved past the limit goes back where it was. */
    void moveFixturePastUniverseLimit();
    /** Re-addressing a patched fixture on universe 128+ keeps it there (pb1). */
    void readdressHighUniverseFixture();
    void deleteFixture();
    void replaceFixtures();
    void fixture();
    void totalPowerConsumption();

    void addFixtureGroup();
    void removeFixtureGroup();
    void aDeletedGroupsNumberIsNotGivenAgain();
    void aGroupNumberASceneNamesIsNotGivenAgain();
    void aDeletedFixturesNumberIsNotGivenAgain();
    void aFixtureNumberACueNamesIsNotGivenAgain();
    void deletedFixturesAndGroupsComeBackWhole();
    void deletedFixturesComeBackAroundWhatChanged();

    void channelGroups();
    void palettes();

    void monitorProperties();

    void addFunction();
    void deleteFunction();
    void function();
    void usage();

    void load();
    void loadWrongRoot();
    void aShowsOwnPaletteWinsItsIdAtLoad();
    /** A file cut short loads what came before the cut, and says so:
     *  loadXML() is false and the error log names the line (F2). */
    void loadTruncated();
    /** One function, or group, that can't be read loses nothing that comes
     *  after it, and is said */
    void whatCantBeReadIsLeftOutAlone();
    /** Functions that would play themselves, straight or round about: cut
     *  where they come round, and only there */
    void aFunctionNeverPlaysItself();
    /** A sound's volume, an effect's setting and a track's level that are
     *  no number, or have no end: their defaults */
    void numbersThatAreNone();
    /** A Show Tree with ids gone, given twice or going round: each its own */
    void aTreesIdsAreItsOwn();
    /** A fixture on a universe the show can't have (past the limit,
     *  negative, not a number) loads unpatched, said, at once -- not a
     *  hang adding universes up to it, nor an abort (F1). */
    void loadUniverseOutOfRange_data();
    void loadUniverseOutOfRange();
    void save();
    void newAndOpenForgetTheStartupFunction();

private:
    /** A light whose dimmer is on another channel in each mode, its
     *  definition in the doc's cache. */
    QLCFixtureDef *twoModeDef();
    Fixture *addTwoMode(const QString &mode, quint32 universe, quint32 address);
    /** What goes out at @p address of @p universe when @p value is written there. */
    int outAt(int universe, int address, int value);

    void createFixtureNode(QXmlStreamWriter &doc, quint32 id, quint32 address, quint32 channels,
                           const QString &universe = QStringLiteral("3"));
    void createFixtureGroupNode(QXmlStreamWriter &doc, quint32 id);
    void createCollectionNode(QXmlStreamWriter &doc, quint32 id);
    void createBusNode(QXmlStreamWriter &doc, quint32 id, quint32 value);

private:
    Doc* m_doc;
    int m_currentAddr;
};

#endif
