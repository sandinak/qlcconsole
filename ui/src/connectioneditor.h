/*
  Q Light Controller Plus - qlcconsole
  connectioneditor.h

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

#ifndef CONNECTIONEDITOR_H
#define CONNECTIONEDITOR_H

#include <climits>

#include <QDialog>
#include <QList>
#include <QPair>
#include <QString>

#include "universepatcher.h"

class QLCIOPlugin;
class QStackedWidget;
class QPushButton;
class QGroupBox;
class QComboBox;
class QLineEdit;
class QCheckBox;
class QSpinBox;
class QLabel;
class Doc;

/**
 * One window for a universe's connection: the universe, the protocol, the
 * interface, and below them that protocol's own settings -- Art-Net's node
 * and port address and transmit mode, sACN's universe, priority and
 * multicast or unicast, MIDI's output mode, a USB widget's device -- with
 * the universe's input, profile, feedback and passthrough under that.
 *
 * It stands in for the cascade the Connections tab used to ask (protocol?
 * interface? port? each its own little dialog) and for the dozen editing
 * entries on a universe's right-click: patching a universe and editing a
 * patched one open the same window, the second filled in.
 *
 * Nothing changes until OK, and then as ONE step of Undo Patch Change. A
 * plugin's own settings window (Configure…) and WLED's devices are still
 * their own windows, opened from here.
 *
 * Only the qlcconsole views use it; Classic QLC+'s Universes page keeps
 * QLC+'s own patch editor.
 */
class ConnectionEditor final : public QDialog
{
    Q_OBJECT
    friend class ConnectionsTree;     // its By universe cells edit through this form

public:
    /** What the lower part shows for a protocol. */
    enum Kind
    {
        KindNone,       ///< not patched
        KindTargets,    ///< sends to a node and port (Art-Net)
        KindSacn,       ///< E1.31: universe, priority, multicast/unicast
        KindWled,       ///< WLED: its devices, in their own window
        KindMidi,       ///< MIDI: the output mode
        KindDevice      ///< the interface IS the device (USB widgets, ...)
    };

    /** Edit @p universe's output leg on @p pluginName / @p line, or, with no
     *  plugin, its first output leg (none: a new patch). */
    ConnectionEditor(Doc *doc, quint32 universe, const QString &pluginName = QString(),
                     quint32 line = 0, QWidget *parent = nullptr);

    /** The same form as a pane inside another page (Connections ▸ By
     *  universe, beside the list): no OK/Cancel and no universe picker --
     *  each change is made as it is committed (a field left, a list
     *  picked), one undo step each, and a refusal says why in the pane. */
    static ConnectionEditor *createPane(Doc *doc, QWidget *parent);
    bool isPane() const { return m_pane; }

    /** Show (pane) or edit another universe's leg. */
    void setUniverse(quint32 universe, const QString &pluginName = QString(), quint32 line = 0);
    /** Which of a universe's outputs the form edits (Connections ▸ By
     *  universe, an output row under a universe sent two ways): its live
     *  output @p index, its kept one (an interface not here), its kept
     *  record among Universe::offlinePatches(), or a new one beside the
     *  others, which sends nothing until it is told where. */
    enum LegPick { PickAuto, PickLive, PickKept, PickRecord, PickNew };
    void setLeg(quint32 universe, LegPick pick, int index = -1);
    LegPick legPick() const { return m_legPick; }
    int legPickIndex() const { return m_legPickIndex; }
    /** The output the form edits, by what it is (legIdentity()). */
    QString legId() const { return m_legPickId; }
    /** Which output a row or the form means, by what it is rather than
     *  where it sits in the lists -- apply() and the kept-patch retry
     *  reorder them: a patch (live or kept) or a record, its protocol,
     *  interface, destination and universe, and "#n" for the n-th the
     *  same. Empty when @p index names none. */
    static QString legIdentity(class Universe *u, LegPick pick, int index);
    /** Where the output @p identity names is now: live, kept or a record,
     *  and its index there. False when it is gone or has changed. */
    static bool findLeg(class Universe *u, const QString &identity, LegPick *pick, int *index);
    /** The universe's outputs in the order Connections lists them (its
     *  patches, then its output records): each one's pick and index. */
    static QList<QPair<LegPick, int> > outputLegs(class Universe *u);
    /** Where one output sends, for the broadcast-and-unicast rule: a
     *  broadcast on a network ("192.168.20.0/23", the interface's, or a kept
     *  one's saved network) or a unicast to an address; neither for
     *  protocols without the two. */
    struct LegReach
    {
        QString plugin;
        bool broadcast = false;
        QString network;        //!< the broadcast's
        QString unicast;        //!< the node's address
    };
    static LegReach legReach(class Doc *doc, class Universe *u, LegPick pick, int index);
    /** The two cannot both be outputs of one universe: one broadcasts on a
     *  network and the other unicasts to a node on it (the node would get
     *  the same data twice). Says so, with @p added the output being made
     *  (empty when neither is new); empty when they can. */
    static QString broadcastClash(const LegReach &added, const LegReach &other);
    /** Fill again from the patch, unless something typed is not made yet. */
    void reloadIfClean();
    /** Let go of what was typed and show the universe as it is (a Remove
     *  from a menu wins over an edit the pane refused). */
    void discardPending();
    /** Make what is typed but not made yet, now. False if it is refused
     *  (the pane says why). */
    bool commitPending();
    ~ConnectionEditor();

    /** Open it over @p parent and make the change on OK. @p section: "input",
     *  "feedback" or "passthrough" to open with that part in view. True if
     *  anything changed. */
    static bool edit(Doc *doc, quint32 universe, const QString &pluginName, quint32 line,
                     QWidget *parent, const QString &section = QString());

    /** The lower part a plugin gets. */
    static Kind kindOf(const QLCIOPlugin *plugin);

    /** Make the change the form describes, as one undo step. False when it is
     *  refused (error() says why); nothing has changed then. */
    bool apply();
    QString error() const { return m_error; }

    /** Bring "input", "feedback" or "passthrough" into view and give it
     *  the focus. */
    void focusSection(const QString &section);

    /** The universe being edited. */
    quint32 universe() const { return m_universe; }

signals:
    /** A pane made a change (after it, once). */
    void changed();
    /** A refusal named another output of the universe: the tree shows it. */
    void showOutputRequested(quint32 universe, const QString &legId);
    /** Something done beside the edit, for the list's footer. */
    void footerNote(const QString &text);

public slots:
    void accept() override;
    void reject() override;

private slots:
    void slotUniverseChanged();
    void slotProtocolChanged();
    void slotInterfaceChanged();
    void slotTargetChanged();
    void slotTargetTyped();
    void slotPortCommitted();
    void slotChooseInterface();
    void slotSacnTyped();
    /** A pane: make what was committed, if anything changed. */
    void slotCommit();
    void slotSacnMulticastToggled();
    void slotInputChanged();
    void slotFeedbackChanged();
    /** The board's "Stop needs Shift" (board Q392), shown for the profile
     *  chosen: a board with a Shift key, or its two-key stop, else hidden. */
    void updateStopShift();
    void slotConfigurePlugin();
    /** Make a new input profile (as the Universes tab's New…) and use it here. */
    void slotNewProfile();
    /** Delete the chosen input profile's file (as the Universes tab's Delete). */
    void slotDeleteProfile();
    void slotWledDevices();

private:
    void buildForm();
    /** The Input and Feedback lists, from the lines there are now; what is
     *  picked kept by its name. */
    void fillLineLists();
    /** The line @p combo has picked, still there under its name: its line
     *  now (UINT_MAX: gone since the list was filled). */
    quint32 pickedLineNow(const class QComboBox *combo, bool output) const;
    /** Fill everything from the universe as it is now. */
    void load();
    /** The plugin picked in the protocol list, or nullptr. */
    QLCIOPlugin *pickedPlugin() const;
    QString pickedPluginName() const;
    quint32 pickedLine() const;
    /** The lines of @p p as the interface list reads them (alias first). */
    QStringList lineLabels(QLCIOPlugin *p, bool output) const;
    /** Fill the lower part for the plugin and line picked. */
    void loadSettings();
    void loadTargets();
    /** The output leg being edited, or nullptr (none / pending). */
    class OutputPatch *editedPatch() const;
    QVariant origParam(const QString &key) const;
    void showSettingsFor(Kind kind);
    /** The destination the protocol's settings name now (Art-Net's Send
     *  To, sACN's unicast address). */
    UniversePatcher::Destination destination() const;
    /** Pick the interface from the destination, when that is automatic,
     *  and say which and why. */
    void updateInterface();
    /** The Send To line under the field: what it will do, or why not. */
    void updateTargetNote();
    /** "Not connected" / "Not available" beside Send To. */
    void updateTargetReach();
    /** Every value of the form, to tell an edit from none. */
    QString formState() const;
    /** The output leg's own fields (protocol, interface, where it goes, its
     *  mode): only an edit of these touches the leg. */
    QString outputFormState() const;
    /** Everything else: name, slot, input, feedback, passthrough. */
    QString otherFormState() const;
    bool isClean() const;
    void markClean();
    /** A protocol that sends to nodes, picked for a new leg, with nothing in
     *  Send To and Broadcast not picked from its list: nothing is applied
     *  until one of them is (no broadcast by default). */
    bool awaitingDestination() const;
    /** Send To names a node on no network this computer is on now ("Not
     *  connected" beside it), with the interface automatic and the node not
     *  heard on any interface: applied, the leg is kept as typed and sends
     *  nothing until an interface on that network appears
     *  (InputOutputMap::retryOfflinePatches()). */
    bool destinationNotConnected() const;
    /** The leg load() found (m_origIndex, or m_pend's record), found again
     *  where it is now: a kept record can be reconnected, removed or moved by
     *  InputOutputMap::retryOfflinePatches() (a timer, also during a dialog's
     *  own event loop) or a show reload while the form is open. False: it is
     *  gone or another one is there -- nothing may be changed by index. */
    bool refindLeg();
    QString legChangedNote() const;
    /** The kept leg (m_pend) is about to be patched again on @p line, to
     *  @p where ("192.0.2.77, universe 0:0:1", "broadcast..."): says which
     *  interface it will send from and asks. Cancel (the default): no. */
    bool confirmRebind(QLCIOPlugin *plugin, quint32 line, const QString &where);
    void schedulePaneCommit();
    /** Refuse what can't be done; empty when it can. */
    QString validate(QString &address, quint32 &portAddress,
                     QString &fbAddress, quint32 &fbPort) const;

private:
    Doc *m_doc;
    UniversePatcher *m_patcher;
    quint32 m_universe;
    /** The leg as it was when opened: its plugin and line, its index among
     *  the universe's output patches (-1: none). */
    QString m_origPlugin;
    quint32 m_origLine = 0;
    int m_origIndex = -1;
    LegPick m_legPick = PickAuto;           //!< see setLeg()
    int m_legPickIndex = -1;
    QString m_legPickId;                    //!< legIdentity() of the pick
    /** A leg patched on an interface that is not on this computer now (a show
     *  made on another Mac), or held off the rig network: what it was saved
     *  as, shown and editable here. Left exactly as saved (its interface
     *  too) until an output field is edited and the interface it would
     *  then send from is confirmed (confirmRebind()). Empty plugin: none. */
    struct PendingLeg
    {
        QString plugin, uid;
        QString held;               //!< why the rig network holds it; empty: not held
        QMap<QString, QVariant> params;
        int opIndex = -1;           //!< the pending OutputPatch, or -1 for an offline record
        int offlineIndex = -1;      //!< that offline record among Universe::offlinePatches()
        quint32 line = UINT_MAX;    //!< the offline record's saved line (refindLeg())
        QString network;            //!< and its saved network
    } m_pend;
    bool m_loading = false;
    /** The input picked before the last pick (plugin, line name). */
    QPair<QString, QString> m_prevInput;
    QString m_error;
    bool m_pane = false;
    bool m_commitQueued = false;
    QString m_cleanOutput, m_cleanOther;
    /** The interface follows the destination (plugins whose lines are local
     *  addresses), until someone chooses one. */
    bool m_autoInterface = true;

    QComboBox *m_universeCombo = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_slotCombo = nullptr;       ///< Slot: Tour or House
    QComboBox *m_protocolCombo = nullptr;
    QComboBox *m_interfaceCombo = nullptr;
    QLabel *m_interfaceAuto = nullptr;
    QPushButton *m_interfaceChoose = nullptr;
    QWidget *m_interfaceRow = nullptr;
    QLabel *m_paneNote = nullptr;
    class QPushButton *m_goOutputButton = nullptr;
    QString m_errorGoLeg, m_errorGoText;    //!< the output a refusal names, and its button
    QList<int> m_dropCopies;                //!< exact copies of the edited output, removed with the edit
    quint32 firstFreePort(const QString &plugin, const QString &address) const;
    static bool isExactCopy(class OutputPatch *a, class OutputPatch *b);
    bool eventFilter(QObject *o, QEvent *e) override;
    QLabel *m_paneTitle = nullptr;
    class QDialogButtonBox *m_buttons = nullptr;
    class QFormLayout *m_topForm = nullptr;
    QLabel *m_pendingNote = nullptr;
    QLabel *m_otherLegs = nullptr;

    QGroupBox *m_settingsBox = nullptr;
    QStackedWidget *m_settings = nullptr;
    QPushButton *m_configureButton = nullptr;

    // Art-Net (a node and port)
    QComboBox *m_targetCombo = nullptr;
    QLineEdit *m_targetIP = nullptr;        ///< Send To's own text field
    QLabel *m_targetNote = nullptr;
    QLabel *m_targetReach = nullptr;   // "Not connected" / "Not available" by Send To
    /** The line each of m_ports was heard on. */
    QList<quint32> m_portLines;
    QLineEdit *m_targetPort = nullptr;
    QComboBox *m_transmitMode = nullptr;
    QList<UniversePatcher::TargetPortChoice> m_ports;

    // sACN
    QCheckBox *m_sacnMulticast = nullptr;
    QLineEdit *m_sacnIP = nullptr;
    QSpinBox *m_sacnUniverse = nullptr;
    QSpinBox *m_sacnPriority = nullptr;
    QComboBox *m_sacnMode = nullptr;

    /** Whether the OLA node at the address typed takes what this universe
     *  sends (OlaNodeCheck), under Art-Net's and sACN's settings; hidden
     *  when the address is not an OLA node (or names none). */
    QLabel *m_targetOla = nullptr;
    QLabel *m_sacnOla = nullptr;
    void updateOlaStatus();

    // MIDI
    QComboBox *m_midiMode = nullptr;

    // WLED
    QPushButton *m_wledButton = nullptr;
    QLabel *m_wledNote = nullptr;
    /** How setting the WLED devices up for this show went (patching a
     *  universe to WLED does it): WledConfigCheck::writeStatus(), red when
     *  it could not be done. */
    QLabel *m_wledStatus = nullptr;
    QPushButton *m_wledSendThere = nullptr;   ///< WledConfigCheck::sendThere()
    void updateWledStatus();

    // A device (USB, ...)
    QLabel *m_deviceNote = nullptr;

    // The universe: input, profile, feedback, passthrough
    QGroupBox *m_inputBox = nullptr;
    QComboBox *m_inputCombo = nullptr;
    QComboBox *m_profileCombo = nullptr;
    class QPushButton *m_profileEdit = nullptr;
    class QPushButton *m_profileNew = nullptr;
    class QPushButton *m_profileDelete = nullptr;
    QComboBox *m_midiChannel = nullptr;
    QSpinBox *m_artnetInUni = nullptr;
    QComboBox *m_feedbackCombo = nullptr;
    QLineEdit *m_feedbackIP = nullptr;
    QLineEdit *m_feedbackPort = nullptr;
    QCheckBox *m_passthrough = nullptr;
    QCheckBox *m_stopShift = nullptr;
};

#endif
