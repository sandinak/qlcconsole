/*
  Q Light Controller Plus - qlcconsole
  xbwalk_test.h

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

#ifndef XBWALK_TEST_H
#define XBWALK_TEST_H

#include <functional>

#include <QHash>
#include <QObject>
#include <QStringList>

class App;
class QTemporaryDir;
class QTimer;
class QLCChannel;
class QTreeWidgetItem;
class VirtualMidiBench;
class VirtualMidiPort;

/* The X-Touch bench steps of bench-1218.md ("evoms: 0.7, build 6812": the
   set-up, XB14-XB21, XB25, XB26) walked press by press on the virtual bench
   (ui/test/virtualbench: CoreMIDI ports named "X-Touch INT" / "X-Touch EXT",
   the real MIDI plugin, the whole app offscreen). After every press the App
   window is saved and what the board was sent is decoded into a text file
   beside it (QLC_SHOT_DIR: xb14-03-right.png / .txt): the lamps lit and
   blinking, the two-letter display, the eight scribble strips' words and
   colours, the fader motor targets, the footer, the Show Tree selection,
   the Workbench and the DMX. Each Pass of the page is a check; where the app
   does something else the check is pinned as a known difference (the page
   is what is wrong, or the app: said in the report), so a change either way
   shows here. macOS only (the virtual MIDI). */
class XBWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void setUpOnce();
    void xb14StepThroughLayers();
    void xb15GoIntoALayer();
    void xb16RideOneLightAndKeepIt();
    void xb17MoveAroundInsideAndComeOut();
    void xb18ATrackedLayerCantBeEntered();
    void xb19ColourOnTheFaders();
    void xb20EffectSettingsOnTheFaders();
    void xb21GoIntoLayersFromBuild();
    void xb25F1IsMomentary();
    void xb26ShiftDesignOperate();
    /** Spare keys steps 3 and 4 (draft): each light's V-Pot, AUX, BUSES, OUTPUTS, the jog. */
    void sparekeysOnTheMovers();
    /** SK1-SK12 as the bench page has them, on a copy of CoupDeGras-0.4. */
    void sparekeysOnTheBenchShow();
    void releasedLayersOnTheBenchShow();
    /** The X-Touch thread's DIAG3: the show copy again, no board input
     *  first; the faders' gates and keys; one synthetic mover on U1 and one
     *  on U3 in 0.0.1 Setup, each turned by its V-Pot */
    void diag3OnTheBenchShow();
    /** DIAG3 again on the less-edited copy (only target IPs moved to
     *  TEST-NET; every patch kept) */
    void diag3OnTheIpCopy();
    /** DIAG3 on the IP copy less U3's HID (DualSense) input, nothing else */
    void diag3OnTheNoInputCopy();

private:
    // The show (CoupDeGras-0.2's names, a small one).
    void makeShow();
    // The board.
    void press(const QString &label, int note);
    void hold(int note, bool down);
    void fader(int strip, int value);
    void touch(int strip, bool on);
    /** Fader @p strip moved slowly from where its motor is by @p by, a step
     *  of 3 at a time; a shot after the first and the last step. */
    void slowFader(const QString &label, int strip, int by, int step = 3,
                   const std::function<void(int)> &each = std::function<void(int)>());
    void jog(int clicks);
    // The screen.
    bool clickCue(quint32 cueId);
    bool openInWorkbenchFromMenu(quint32 cueId);
    QString treeSelection() const;
    QString workbenchText() const;
    QString editedCueText() const;
    QString cueText(quint32 cueId) const;
    // What the board shows now (decoded from every byte it was sent).
    void readBoard();
    void timingLine(const QString &what, qint64 wallMs, qint64 inputBefore);
    void sk2Diag(const QString &tag, int vpotIndex, int stripRead, int sentBefore, qint64 msSinceFirstClick);
    QString display() const;
    int lamp(int note) const { return m_notes.value(note, 0); }
    QString stripName(int strip) const;
    QString stripLower(int strip) const;
    int stripColour(int strip) const;
    int motor(int strip) const { return m_faders.value(strip, -1); }
    QString boardText() const;
    QByteArray dmx() const;
    QString dmxText() const;
    /** Saved after every press: <step>-<nn>-<label>.png and .txt. */
    void shot(const QString &label, const QString &what = QString());
    /** A Pass of the page: @p ok whether the app did it; @p knownDiff: the
     *  app does something else and that is pinned (the walk's finding). */
    void check(const QString &pass, bool ok, const QString &detail = QString(), bool knownDiff = false);
    void beginStep(const QString &step);
    void settle(int ms = 0);
    quint32 cueIdOf(const QString &number) const;
    quint32 layerNamed(quint32 cueId, const QString &name) const;
    void answerDialogs();
    // Spare keys: the movers, their DMX, a V-Pot turned.
    void makeMovers();
    QString spotsText() const;
    int spotValue(int spot, const QString &channel) const;
    void vpot(int strip, int clicks);
    QString layerEffect(quint32 cueId, quint32 layerId) const;
    QString lowers() const;
    int lightValue(quint32 fid, int type) const;
    int lightChannel(quint32 fid, const std::function<bool(const QLCChannel *)> &is) const;
    QString layerLooks(quint32 cueId, quint32 layerId) const;
    /** For the X-Touch thread: a light's channels, the session's pending
     *  writes and the universe's pre/post-GM values, into the summary */
    void diag(const QString &tag, const QList<quint32> &fids);
    /** The X-Touch thread's second pass: the session's layers and target,
     *  the light's Position look and cue position, its output rules, and
     *  every fader on its universe at @p addr (0-based in the universe) */
    void diag2(const QString &tag, quint32 fid, int addr);
    /** DIAG3: every fader on universe @p uni, its gate and holds, and its
     *  channels at addresses @p lo to @p hi in that universe (0xFFFFFFFF: all, AT-W-ALL only) */
    void faderDump(const QString &tag, quint32 uni, quint32 lo, quint32 hi);
    /** DIAG3: palettes 11, 4, 5, inline or not, shared ids or names, and
     *  AT1-36-2's stage (U3 324-331) */
    void paletteDump(const QString &tag);
    /** DIAG3 on @p file (in ~/qlc-walk-shows), lines tagged @p tag */
    void diag3Run(const QString &file, const QString &tag);
    QString layerRowText(quint32 cueId, const QString &layer) const;

    App *m_app = nullptr;
    QTemporaryDir *m_pluginDir = nullptr;
    VirtualMidiBench *m_bench = nullptr;
    VirtualMidiPort *m_xt = nullptr;
    QTimer *m_pump = nullptr;
    QTimer *m_dialogs = nullptr;
    quint32 m_u = 0xFFFFFFFF;
    QString m_shotDir;
    QString m_step;
    int m_shotNo = 0;
    QStringList m_footerSeen;       ///< footer messages since the last shot
    QStringList m_checks;           ///< this shot's checks
    QStringList m_unexpected;       ///< this step's checks that went the other way
    QStringList m_summary;          ///< every check, for walk-summary.txt
    QStringList m_dialogSeen;       ///< modal boxes since the last shot
    QStringList m_allDialogs;       ///< every modal box's text (cleared by a step)
    /** Answer for the next "Leave Operate" box: true Go to Design. */
    bool m_leaveOperateGo = false;
    // Decoded board state.
    int m_consumed = 0;
    QHash<int, int> m_notes;
    QHash<int, int> m_cc;
    QHash<int, int> m_faders;
    QByteArray m_lcd;
    qint64 m_longestMs = 0;     // WALK-ONLY timing
    QString m_longestWhat;
    QByteArray m_colours;
    // The show.
    QList<quint32> m_washes, m_atw, m_fronts, m_ahhh;
    quint32 m_podium = 0;
    quint32 m_prodList = 0, m_preList = 0;
    quint32 m_setup = 0, m_preshow = 0, m_announcer = 0, m_musicStart = 0;
    quint32 m_hitAhhh = 0, m_hitStab = 0;
    quint32 m_full = 0, m_violet = 0, m_breathe = 0;
    QList<quint32> m_spots;
    quint32 m_movers = 0, m_spotsLayer = 0, m_overture = 0;
};

#endif
