/*
  Q Light Controller Plus - qlcconsole
  xtouchbuild_test.h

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

#ifndef XTOUCHBUILD_TEST_H
#define XTOUCHBUILD_TEST_H

#include <QObject>
#include <QStringList>

class App;
class IOPluginStub;
class QTemporaryDir;
class SimMidiDevice;

/* The X-Touch's Build mode (A.INST) in the whole app: the real Build tab's
   Workbench and the real Show Tree, the board through its MIDI (bench NX7,
   NX8, NX9 on evoms, build 6627: the strips came up empty and no key did
   anything). */
class XTouchBuild_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    /** NX7: a collection of two scenes in Build's Workbench; A.INST names
     *  them on the strips with -- under them; fader 1 has no job (said in
     *  the footer); SEL 2 selects row 2 and its lamp blinks. */
    void theStripsAreTheCollectionsScenes();
    /** NX8: SHIFT + F1 adds a scene layer; UNDO takes it away; F1 alone
     *  adds nothing. */
    void shiftF1AddsASceneAndUndoTakesItAway();
    /** NX7 / NX8 in the qlcconsole view (no Build tab): the collection
     *  opened in the Show Tree's docked Workbench. */
    void aCollectionOpenedInTheShowTreeIsOnTheStrips();
    /** NX9: a cue opened in the Workbench from the Show Tree: the strips
     *  are its layers, fader 1 rides the first, CANCEL lets it go. */
    void aCueOpenedFromTheShowTreeIsOnTheStrips();
    /** A collection open in the Show Tree's Workbench comes back with the
     *  tab (left and come back to): Build mode's strips name its scenes. */
    void aCollectionComesBackWithTheShowTreeTab();
    /** NX9: a cue's right-click Open in Workbench opens it in the docked
     *  Workbench (none docked, or a collection docked). */
    void openInWorkbenchFromTheTreesMenuOpensTheCue();
    /** The strips in the tree's order of a cue's layers (own, then carried
     *  in), in Build and Show Tree mode. */
    void theStripsGoInTheTreesOrder();
    /** NX7 then NX9 through the tree's own right-click: the collection from
     *  the layer that plays it, then the cue's Open in Workbench. */
    void theCueOpensFromItsMenuAfterItsLayersCollection();
    /** Nothing in the Workbench: A.INST again, SEL and SHIFT + F1 say so
     *  in the footer and the Board Log. */
    void nothingInTheWorkbenchIsSaidInTheBoardLog();
    /** The bench's CoupDeGras (XTOUCHBUILD_SHOW): NX7 and NX9 on it. */
    void theBenchShowIsOnTheStrips();

private:
    void makeShow();
    bool key(int note);
    QStringList stripLine(int line) const;
    QString footer() const;

    App *m_app = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir *m_pluginDir = nullptr;
    SimMidiDevice *m_xt = nullptr;
    quint32 m_collection = 0;
    quint32 m_cue = 0;
    quint32 m_front = 0;
    quint32 m_playsCollection = 0;  //!< a cue playing the collection as a layer
    quint32 m_opaqueLayer = 0;      //!< that layer
    quint32 m_tracked = 0;          //!< T2 of the tracking list
    quint32 m_trackedFront = 0;     //!< T2's own Front
};

#endif
