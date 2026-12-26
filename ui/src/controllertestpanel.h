/*
  Q Light Controller Plus
  controllertestpanel.h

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

#ifndef CONTROLLERTESTPANEL_H
#define CONTROLLERTESTPANEL_H

#include <QWidget>
#include <QPointer>
#include <QHash>
#include <QList>
#include <memory>

#include "mappingcheck.h"

class FocusControlMap;
class PadRun;
class QTreeWidgetItem;
class QLCIOPlugin;
class QTreeWidget;
class QPushButton;
class QTimer;
class QLabel;
class QComboBox;
class QListWidget;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Controller test: every raw input a game controller sends, as it arrives --
 * the device, how it is connected and read, the element (its raw number or
 * name), the value, and the channel, gamepad role, action and Focus mode
 * control it feeds. Press everything once, then Copy or Save the log: it is
 * what is needed to check (or fix) a controller's mapping without the
 * controller in hand.
 *
 * Above the list, a picture of the controller shown lights each control
 * while it is held, fills each trigger as far as it is pulled and shows
 * where each stick is, marks every control that has answered, and names the
 * last input read as the role it was read as ("Button 3 → X"), so a control
 * read as the wrong one shows at once. It only reads: nothing it shows
 * reaches the show.
 *
 * It is a page of Control ▸ Control Surfaces… (board Q417 A): the controller's
 * page in Control ▸ Control Surfaces… shows its jobs and Test This Controller, which puts
 * this under them (ControlSurfaceBoards::startTest()); leaving the row, the
 * tab or the window ends it. While it exists the pad is being tested
 * (PadRun::setTesting(): the runner is disarmed, as the Controller Test
 * window did) and the plugins report raw input.
 *
 * It reads through QLCIOPlugin's diagnostics (setInputDiagnostics()), from
 * every controller a plugin can see, patched or not. One at a time.
 */
class ControllerTestPanel final : public QWidget
{
    Q_OBJECT

public:
    explicit ControllerTestPanel(Doc *doc, QWidget *parent = nullptr);
    ~ControllerTestPanel() override;

    /** The test shown now (in Control ▸ Control Surfaces…), or null. */
    static ControllerTestPanel *instance() { return s_instance.data(); }

    /** A game controller as this test (and Control Surfaces' list) knows one: an
     *  input line its plugin says how it is connected (inputConnectionInfo()). */
    static bool isController(QLCIOPlugin *plugin, quint32 input);

    /** The log, as Copy and Save give it. */
    QString logText() const;
    /** Inputs listed (one row each). */
    int rowCount() const;
    /** Plugins reporting to it. */
    int pluginCount() const { return m_plugins.size(); }

    /** Stick axes listed in the Sticks table (one row each). */
    int stickRowCount() const;
    /** Centre Sticks on every controller listed: their rests are learnt
     *  again once the sticks are let go. How many controllers it asked. */
    int centreSticks();

    /** Check Mapping: walk @p device (an input's name, as the plugin lists
     *  it; the first controller when empty) of @p pluginName through every
     *  control, one at a time. False when no such controller is connected. */
    bool startCheck(const QString &pluginName = QString(), const QString &device = QString());
    /** The walk, or null when none has been started. */
    const MappingCheck *mappingCheck() const { return m_check.get(); }

    /** Show @p device (an input's name, as the plugin lists it; the first
     *  controller when empty) of @p pluginName on the picture. False when
     *  no such controller is connected. */
    bool showController(const QString &pluginName = QString(), const QString &device = QString());
    /** Show input line @p input of @p pluginName on the picture (two
     *  controllers of one name told apart). False when it is not connected. */
    bool showInput(const QString &pluginName, quint32 input);
    /** The controller the picture shows (its name); empty when none. */
    QString shownController() const { return m_shown.name; }
    /** The picture, for tests. */
    FocusControlMap *picture() const { return m_picture; }

    /** The identity of the controller shown (ControllerJobs); empty when
     *  none is shown. Its jobs are on its page in Control Surfaces. */
    QString shownIdentity() const { return m_shownIdentity; }
    /** The picker's text for each controller (its identity beside its
     *  name, so two of a model read apart), for tests. */
    QStringList pickerTexts() const;
    /** The hit buttons' labels on the picture: the hit each plays now. */
    void refreshHitNotes();

private:
    void addInput(QLCIOPlugin *plugin, quint32 input, const QString &device,
                  const QString &connection, const QString &element, int raw,
                  int channel, int value);
    /** What @p channel of @p plugin's @p input is for: its name, gamepad
     *  role, action and what it does in Focus mode. */
    QString mapsTo(QLCIOPlugin *plugin, quint32 input, int channel) const;
    QString elementText(QLCIOPlugin *plugin, quint32 input, const QString &element, int channel) const;

private slots:
    /** A plugin's inputDiagnostic(): connected by name (see the constructor). */
    void slotInputDiagnostic(quint32 input, const QString &device, const QString &connection,
                             const QString &element, int raw, int channel, int value);
    void refreshStatus();
    /** The Sticks table: each stick's reading, rest, deadzone and output. */
    void refreshSticks();
    /** A plugin's inputSticksCentred() (by name). */
    void slotSticksCentred(quint32 input, int held);

private:
    struct Controller
    {
        QPointer<QLCIOPlugin> plugin;
        quint32 input = 0;
        QString name;
        QString info;
    };
    /** Every controller listed in the devices line. */
    QList<Controller> controllers() const;
    /** The picker: the controllers connected, the shown one kept. */
    void refreshPicker();
    int pickerIndex(const QString &pluginName, const QString &device) const;
    /** Show m_picker's @p index (a walk under way follows). */
    void showIndex(int index);
    /** Show m_picker's @p index on the picture (its controls, its family). */
    void pick(int index);
    /** The shown controller's controls (by role) and family, on the picture. */
    void loadControls();
    /** @p raw: as the element sent it (a button not in the layout, such as
     *  a back paddle, has no channel value: pressed is raw > 0). */
    void feedPicture(QLCIOPlugin *plugin, quint32 input, const QString &element,
                     int raw, int channel, int value);
    /** Reset Marks: no control has answered yet. */
    void resetPicture();
    void beginCheck(int controllerIndex);
    void archiveCheck();
    void refreshCheck();
    void feedCheck(QLCIOPlugin *plugin, quint32 input, int channel, int value);
    QString checkReport() const;

    /** The identity of the controller shown, kept with it. */
    void refreshIdentity();
    /** What the picker says for @p c: its model and how it is told apart. */
    QString pickerText(const Controller &c) const;

    void clear();
    void copyLog();
    void saveLog();

private:
    Doc *m_doc;
    QPointer<PadRun> m_padRun;        ///< told the pad is being tested, while open
    QList<QPointer<QLCIOPlugin>> m_plugins;
    QLabel *m_statusLabel;
    QLabel *m_devicesLabel;
    QPushButton *m_askButton;
    QPushButton *m_settingsButton;
    QTreeWidget *m_tree;
    QTreeWidget *m_sticks;
    QLabel *m_sticksNote;
    QPushButton *m_centreButton;
    QTimer *m_sticksTimer;
    FocusControlMap *m_actions;       ///< never shown: what a control does in Focus mode

    // The picture
    QComboBox *m_device;              ///< which controller: the picture's and the walk's (never shown: the list's line picks)
    FocusControlMap *m_picture;
    QLabel *m_lastRead;
    QPushButton *m_resetButton;
    QList<Controller> m_picker;       ///< what m_device lists
    Controller m_shown;
    qint64 m_lastReadAt = 0;          ///< when the last control was named (ms)
    QHash<QString, QTreeWidgetItem *> m_rows;
    QHash<QString, QString> m_connections;   ///< device -> how it is connected
    QStringList m_events;             ///< in order, for the log

    QString m_shownIdentity;

    // Check Mapping
    QPushButton *m_checkButton;
    QWidget *m_checkPanel;
    QLabel *m_checkPrompt;
    QListWidget *m_checkList;
    QPushButton *m_checkRetry;
    QPushButton *m_checkSkip;
    QPushButton *m_checkStop;
    QLabel *m_checkSummary;
    std::unique_ptr<MappingCheck> m_check;
    Controller m_checkController;
    bool m_checkArchived = true;
    QStringList m_checkReports;       ///< finished walks, for the log

    static QPointer<ControllerTestPanel> s_instance;
};

/** @} */

#endif
