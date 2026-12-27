/*
  Q Light Controller Plus - Unit test
  show_test.h

  Copyright (c) Massimo Callegari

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

#ifndef SHOW_TEST_H
#define SHOW_TEST_H

#include <QObject>

class Doc;

class Show_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void defaults();
    void copy();
    void copyExactly();
    void aSceneDeletedWhileTheShowPlaysLeavesTheRestPlaying();
    /** The transport's cycle (A-B repeat): at B the playhead goes back to A
     *  and what plays at A starts again; what is past B never starts; off,
     *  the show plays through. */
    void theCycleLoopsFromBBackToA();
    void timeDivision();
    void tracks();
    void duration();
    void load();
    void aShowNeverHoldsItself();
    void save();
    void followTimecode();
    void markers();
    /** Stop Here: on a marker, kept across a relabel, saved and loaded
     *  (an older show loads with none) */
    void stopHereMarkers();
    void markersFollowACue();

private:
    Doc *m_doc;
};

#endif
