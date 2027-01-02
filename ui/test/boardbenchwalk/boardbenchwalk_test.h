/*
  Q Light Controller Plus - qlcconsole
  boardbenchwalk_test.h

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

#ifndef BOARDBENCHWALK_TEST_H
#define BOARDBENCHWALK_TEST_H

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

class App;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class WalkBoard;

/* The bench list's X-Touch checks, walked on a copy of a real show before a
   person is asked to do them (owner rule 2026-12-20). Nothing runs without
   $QLC_WALK_SHOW (the show: never in the repository). The keys come from a
   script, $QLC_WALK_SCRIPT, else walks/xtouch.walk here: one command a line,
   what a person does ("click 1.0.1", "tap DROP", "push 1 50") and what they
   should see ("expect footer ~ H1"). "-" reads commands from standard input as
   they come, to try steps by hand. After each "shot" the window and the
   board's state are saved to $QLC_SHOT_DIR. Strips differ from show to show:
   "seek REGEX" banks to the one that reads it and "$S" is its number after.
   $QLC_WALK_DESKKEYS ("arm=LATCH hold=TOUCH kill=GROUP") are hazard keys this
   computer learned earlier. On a Mac the X-Touch is a CoreMIDI
   port and the real MIDI plugin; elsewhere the simulated one. */
class BoardBenchWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void theScriptedWalk();

private:
    void run(const QString &line);
    QStringList readScript(bool *fromStdin) const;
    void say(const QString &text);
    void wrong(const QString &text);
    void settle(int ms);

    // The screen.
    QTreeWidgetItem *cueItem(const QString &number) const;
    QTreeWidgetItem *rowLike(const QString &pattern) const;
    bool click(QTreeWidgetItem *item, bool right = false);
    void printRows() const;
    void printButtons(const QString &pattern);
    bool clickButton(const QString &pattern);
    bool choose(const QString &path);
    void contextMenu(const QString &pattern, const QString &entry);
    void shot(const QString &name);
    void answerDialogs();

    // What a person sees, by name: footer, display, strip 1, lamp DROP, motor 1, meter 1, cue, mode, hits, log.
    QString value(const QString &name);
    QString footerNow() const;
    QString state();

    App *m_app = nullptr;
    WalkBoard *m_board = nullptr;
    QTemporaryDir m_dir;
    QTimer *m_dialogs = nullptr;
    QString m_shotDir;
    QString m_section;
    quint32 m_universe = 0xFFFFFFFF;
    int m_logFrom = 0;
    int m_seek = 0;             //!< $S: the strip the last seek found
    QStringList m_said;         ///< footer messages since the last press
    QStringList m_wrong;
    QStringList m_log;
    QString m_answer;           ///< the button to press in the next box ("" = Cancel)
};

#endif
