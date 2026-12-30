/*
  Q Light Controller Plus - qlcconsole
  cleanopen_test.h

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

#ifndef CLEANOPEN_TEST_H
#define CLEANOPEN_TEST_H

#include <QObject>
#include <QStringList>
#include <QTemporaryDir>
#include <QVector3D>

class App;
class IOPluginStub;

class CleanOpen_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    /** The show the app starts with has the stage grid File ▸ New gives
     *  one: it was in metres and 5 x 5 until the first New. */
    void theFirstShowHasNewShowsGrid();
    void aNewWorkspaceWithItsBoardIsNotModified();
    void aShowWithItsBoardOpensUnmodified();
    void aShowOpensUnmodifiedFromANewFolderAndAgain();
    void theBenchShowOpensUnmodified();

private:
    QString makeBoardShow(const QString &dir);
    bool openShow(const QString &path);
    void settle(int ms);
    QString why() const;

    int m_firstUnits = -1;      // the grid of the show the app starts with
    QVector3D m_firstGrid;
    App *m_app = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir *m_pluginDir = nullptr;
    QStringList m_marks;        // a stack for each setModified() since init()
};

#endif
