/*
  Q Light Controller Plus - Unit test
  hazardmarks_test.h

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

#ifndef HAZARDMARKS_TEST_H
#define HAZARDMARKS_TEST_H

#include <QObject>

class QLCFixtureDef;
class Fixture;
class Doc;

/* What a definition says is dangerous, by channel and value
   (docs/design/HAZARD_MARKS.md). */
class HazardMarks_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Saved in a .qxf and read back whole; nothing written by a definition
     *  that is no hazard. */
    void savedAndLoaded();
    /** Whatever can't be read, isn't confirmed or isn't there is dangerous
     *  at every value. */
    void whatNobodySaidIsDangerous();
    /** Ranges sort, join and stay in 0-255. */
    void rangesJoin();
    /** Of two copies: the Burst, both copies' ranges, and only what both
     *  confirmed. */
    void theStricterOfTwo();
    /** The owner's own definition: what is proposed, and never confirmed. */
    void proposalsForTheStarry();
    /** A laser with no class is a hazard; class 1 to 2M in the definition
     *  is a light; the unit's class can raise it, not lower it. */
    void aLaserWithNoClassIsAHazard();
    /** Behaves as can only make a declared hazard more hazardous. */
    void aUnitCannotBeMadeLess();
    /** canCauseOutput(), hazardOffValue(), restValue() by channel and value. */
    void byChannelAndValue();
    /** The show says a declared hazard is one, for 0.6; and one whose
     *  definition no longer says so stays one. */
    void theShowSaysItForOlderVersions();
    /** Show Review: FIX-21, FIX-27 and FIX-28. */
    void showReviewSaysIt();

private:
    /** A definition: channels Intensity, Prism, Mode; one mode with all */
    QLCFixtureDef *makeDef(const QString &model, int type);
    Fixture *patch(QLCFixtureDef *def, const QString &name, int address);

    Doc *m_doc = nullptr;
};

#endif
