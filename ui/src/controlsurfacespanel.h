/*
  Q Light Controller Plus - qlcconsole
  controlsurfacespanel.h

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

#ifndef CONTROLSURFACESPANEL_H
#define CONTROLSURFACESPANEL_H

#include <QWidget>
#include <QStringList>
#include <QMap>
#include <QList>
#include <QPair>

#include "qlcui_export.h"

class QLabel;
class QPushButton;
class QTabWidget;
class SurfaceMaps;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Every place
 * a control surface is set up, one row each -- what it is, what is set up
 * now, and a Set up… button that goes to the place. It keeps no settings of
 * its own: each status line is read live from the model that owns the answer
 * (docs/features/control-surfaces.md, "What hears a control").
 *
 * Where it is shown (board Q417, refined by the user 2026-12-04: what a
 * board does is set up in Control ▸ Control Surfaces…, not in Connections):
 * Window is Control ▸ Control Surfaces…'s own copy, whose rows are on
 * All Surfaces ▸ Options there (those a board's own page has are taken out,
 * hideRow()) and whose map page is a board's Keys tab; Pointer is what Connections ▸ Devices ▸ Show control &
 * sync ▸ Control surfaces shows, a line and a button to the window, and the
 * two device rows (Game pads, Other connected devices); Full is every part
 * in one widget (the tabs Map, Board Options, Triggers and Jobs).
 */
class QLC_UI_EXPORT ControlSurfacesPanel final : public QWidget
{
    Q_OBJECT

public:
    enum Layout { Full, Window, Pointer };

    /** @p host (Window only): the window's tabs, which this panel adds its
     *  Board Options and Triggers and Jobs pages to. */
    explicit ControlSurfacesPanel(Doc *doc, QWidget *parent = nullptr, Layout layout = Full,
                                  QTabWidget *host = nullptr);

    Layout layout() const { return m_layout; }
    /** The Map page's content (the boards' maps and the press-any line):
     *  Window gives it to a board's Keys tab; null in Pointer. */
    QWidget *mapPage() const { return m_mapPage; }
    /** Stop reading the show: the window that owns this panel was closed and
     *  waits to be deleted (the show may be gone before it is). */
    void detach() { m_detached = true; }
    /** Read the show again: the window was shown again after detach(). */
    void attach() { m_detached = false; }
    bool isDetached() const { return m_detached; }
    /** Pointer: the board picked in Connections (UINT_MAX: none), named in its line. */
    void setBoard(quint32 universe);

    /** The row keys, in order: "map", "estop", "encoder", "vc", "masters",
     *  "gm", "pmj", "setup" (Controller setup: what a controller needs set
     *  on the device itself, SurfaceSetup; with Rescan), "web", "pads", "devices" (a device plugged in that no
     *  input has), "collisions" (Who has it now: every control
     *  two listeners have, with how to fix it; no Set Up…, and shown only
     *  while there is one), "places" (Triggers by place: each control with
     *  a trigger at a place, what it does where and which trigger has it
     *  now, Q296; read only, shown only while there is one). */
    static QStringList keys();

    /** The status line of row @p key, as the row shows it. */
    QString status(const QString &key) const;
    /** True while row @p key's status is an open warning, drawn amber
     *  (the stop that stops nothing: UX-32). */
    bool statusWarns(const QString &key) const;
    QPushButton *setUpButton(const QString &key) const { return m_buttons.value(key); }
    /** The PMJ row's Lamp Log… button. */
    QPushButton *pmjLampLogButton() const { return m_pmjLampLog; }
    /** Patch Feedback on the PMJ row: there while the board has no feedback line. */
    QPushButton *pmjFeedbackButton() const { return m_pmjFeedback; }
    /** Open the PMJ's lamp log (PmjLampLogDialog). */
    void openPmjLampLog();
    QPushButton *rescanButton() const { return m_rescan; }
    /** The page's tabs: Map, Board Options, Triggers and Jobs. */
    QTabWidget *tabs() const { return m_tabs; }
    /** Bring a tab forward by its page's object name (surfacesMapPage,
     *  surfacesOptionsPage, surfacesJobsPage). */
    void showTab(const QString &name);
    /** Each patched board drawn (SurfaceMaps). */
    SurfaceMaps *surfaceMaps() const { return m_maps; }

    /** The "Press or move any control" line: who has the control pressed
     *  last (phase A), or how to use it before a press. */
    QString pressAnyText() const;

    /** One line for the Devices row: "3 triggers · emergency stop not learned". */
    QString summary() const;

public slots:
    /** Control ▸ Control Surfaces… (ControlSurfacesWindow::Tab @p tab; -1: as it was left). */
    void openControlSurfaces(int tab = -1);
    /** Read every status line again. */
    void refresh();
    /** Look for controllers now; what came of it is said on the setup row. */
    void rescan();

public:
    /** Pair each board's lamps with its own output; with no single match,
     *  patchFeedbackRequested(). */
    void patchFeedbackFor(const QList<quint32> &universes);
    /** Take @p key's row out of the page: the window has it elsewhere (a
     *  board's own page, or the list). Its status is still read. */
    void hideRow(const QString &key);
    /** The "Press or move any control" line itself. */
    QLabel *pressAnyLabel() const { return m_pressAny; }

signals:
    /** A Set up… was pressed. */
    void setUpRequested(const QString &key);
    /** No single output matches this board: Connections, on @p universe's input. */
    void patchFeedbackRequested(quint32 universe);
    /** Some status line changed (the Devices row follows). */
    void summaryChanged();

private:
    static QString pressAnyIdleText();
    /** A control was pressed or moved: the line names its owners. */
    void pressedAny(quint32 universe, quint32 channel);
    QString triggersText() const;
    QString padsText() const;
    QString pmjText() const;
    /** The universe whose PMJ Black 1 input has no feedback line (UINT_MAX: none). */
    quint32 pmjNoFeedbackUniverse() const;
    void patchPmjFeedback();
    /** Universes with a profiled hardware board and no feedback line. */
    QList<quint32> noFeedbackUniverses() const;
    QString setupText() const;
    /** What the PMJ's lit lamps mean (the help's "What the lamps mean"). */
    static QString pmjLampsText();
    QString vcText() const;
    QString mastersText() const;
    QString grandMasterText() const;
    QString devicesText() const;
    /** Each hardware input device plugged in that no universe's input
     *  has: its name, and whether it is a game pad. */
    QList<QPair<QString, bool>> unpatchedDevices() const;
public:
    /** A hardware input device plugged in that no universe has. */
    struct FreeDevice
    {
        class QLCIOPlugin *plugin = nullptr;
        QString name;
        bool pad = false;
        QString profile;    ///< the known board it is (its name fits); empty: unknown
        QString maybe;      ///< a board it may be (a shared port name): ask
        bool network = false;   ///< a network (RTP) MIDI session: never set up by itself
    };
    /** Every such device (not another port of a known board, nor one said
     *  not to be a control surface). @p withNetwork also lists a network
     *  MIDI session (Control Surfaces lists it: it can be set up by hand). */
    static QList<FreeDevice> freeDevices(Doc *doc, bool withNetwork = false);
private:
    QString webText() const;
    QString encoderText() const;
    QString stopText() const;
    QString collisionsText() const;
    QString placesText() const;
    /** The Triggers by place row only (who has each control now). */
    void refreshPlaces();

protected:
    void showEvent(QShowEvent *event) override;

private:

    Doc *m_doc;
    Layout m_layout = Full;
    bool m_detached = false;
    QWidget *m_mapPage = nullptr;
    QLabel *m_pointer = nullptr;
    quint32 m_board = 0xFFFFFFFF;
    QTabWidget *m_tabs = nullptr;
    SurfaceMaps *m_maps = nullptr;
    QLabel *m_featureOff = nullptr;
    QLabel *m_pressAny = nullptr;
    /** the control the line names (universe << 32 | channel) */
    quint64 m_pressedKey = ~quint64(0);
    QMap<QString, QLabel *> m_status;
    QMap<QString, QLabel *> m_what;
    QMap<QString, QPushButton *> m_buttons;
    QMap<QString, QWidget *> m_beside;      ///< what holds the row's button, when more than the button
    QStringList m_hiddenRows;
    QPushButton *m_pmjLampLog = nullptr;
    QPushButton *m_pmjFeedback = nullptr;
    QString m_lastSummary;
    QPushButton *m_rescan = nullptr;
    /** What the last Rescan found (cleared when a device connects). */
    QString m_rescanNote;
};

/** @} */

#endif
