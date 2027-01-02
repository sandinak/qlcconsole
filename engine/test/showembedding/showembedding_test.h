/*
  Q Light Controller Plus - Unit test
  showembedding_test.h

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

#ifndef SHOWEMBEDDING_TEST_H
#define SHOWEMBEDDING_TEST_H

#include <QObject>
#include <QTemporaryDir>
#include <QByteArray>

#include <memory>

class Doc;

/* Each "computer" is a home folder of its own (HOME pointed at a temporary
   folder): none of these read or write the real one. */
class ShowEmbedding_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void onlyAQlccEmbeds();
    void savesExactBytesOfWhatIsNotShipped();
    /** A look may name any path: only a script's content is kept. */
    void onlyAScriptGoesInAsOne();
    /** A script with a character XML can't hold comes back byte for byte */
    void aScriptNoXmlCanHoldComesBackExact();
    /** Save and Collect for Transfer take scripts and pictures, no other
     *  kind of file */
    void onlyScriptsAndPicturesAreTaken();
    void aCleanComputerOpensTheShowComplete();
    void installPutsTheShowsCopiesOnThisComputer();
    void identicalCopiesSayNothing();
    void aDifferentCopyKeepsTheShows();
    /** This computer's definition marks a hazard, the show's older copy
     *  doesn't: the stricter counts, until one copy is chosen. */
    void theStricterCopyOfAHazardCounts();
    void whichSideIsNewer();
    void definitionCompatibility();
    void scriptCompatibility();
    void useThisComputersSwitchesAndIsEmbedded();
    void useThisComputersRefusesWhatWouldOverlap();
    void keepTheShowsIsRemembered();
    void installTheShowsReplacesThisComputersFile();
    void saveNeverSwapsVersions();
    void closingPutsThisComputersBack();
    void aFileThatIsNotAShowLeavesTheOpenOneAlone();
    void aCollectedFolderOpensCompleteAsQxw();
    /* Channel modifiers */
    /** No file here and no copy in the show: the name stays on the channel,
     *  its values go out unchanged, and the next save writes it back. */
    void aMissingModifierKeepsItsName();
    /** A .qlcc carries the curve: it works on a computer without the file,
     *  whose own folder is not written to until Install. */
    void theShowCarriesItsModifiers();
    /** Both have one of the name: the show's is what is sent, until Use This
     *  Computer's; Undo, Keep and the same curve saved again. */
    void aDifferentModifierUsesTheShows();
    void aModifierEditedHereIsWhatTheShowCarries();
    void closingPutsThisComputersModifiersBack();
    /** transferPictures(): one in the show's folder keeps its place, one
     *  from elsewhere goes into images/, a different picture of the same
     *  name gets "-2", the same picture shares its copy, a missing file is
     *  left out; RGB matrix images count; the folder gets them all. */
    void transferPicturesHaveAPlaceEach();

private:
    /** A computer: HOME at a fresh folder, with these user files. */
    QString newComputer();
    Doc *startDoc();
    /** Computer A's show, saved as a .qlcc in m_shows. */
    QString buildModifierShow(bool embed);
    QString buildShow();
    void save(Doc *doc, const QString &path, bool embed);
    void open(Doc *doc, const QString &path);

    QByteArray m_realHome;
    QByteArray m_realProfile;
    std::unique_ptr<QTemporaryDir> m_root;   ///< every computer and show of a test
    QString m_shipped;                       ///< the app's own scripts (override)
    int m_computers = 0;
};

#endif
