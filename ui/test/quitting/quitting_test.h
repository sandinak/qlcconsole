/*
  Q Light Controller Plus - qlcconsole
  quitting_test.h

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

#ifndef QUITTING_TEST_H
#define QUITTING_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

class Quitting_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Two crashes on ender, 2026-12-30: a curtain not at zero as the app quit. */
    void aCurtainLeftOpen_data();
    void aCurtainLeftOpen();
    /** A hit fired from the Run tab and left on. */
    void aHitLeftOn();
    /** Run in a window of its own, a cue picked there. */
    void runInAWindowOfItsOwn();
    /** Focus Mode on, its lights to be put back. */
    void focusModeLeftOn();
    /** Every tab shown once and every window of the menus open. */
    void everyWindowOpen();

private:
    /** A cue list whose second cue opens the curtain. */
    void makeShow();
    /** As a person quits: the window closed, then the App freed (main()). */
    void quit();

    App *m_app = nullptr;
    quint32 m_list = quint32(-1);
    QTemporaryDir m_plugins;    // none of this machine's
    QTemporaryDir m_home;
};

#endif
