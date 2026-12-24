/*
  Q Light Controller Plus - qlcconsole
  crewsettingspage.h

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

#ifndef CREWSETTINGSPAGE_H
#define CREWSETTINGSPAGE_H

#include <QWidget>
#include <functional>

#include "crewcalls.h"
#include "qlcui_export.h"

class QListWidget;
class QComboBox;
class QLineEdit;
class QPushButton;
class QLabel;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * File ▸ Show Settings ▸ Crew (docs/design/CREW_CALLS.md): the show's crew
 * stations -- House, Fly rail, Spot 1 -- each with the QR that pairs its
 * phone to the /crew page, which shows the station's calls (standby, GO)
 * and a "Standing by" button. Add, Rename, Remove, New QR; the state of
 * web access and the PIN the phones need. What a phone needs works at once,
 * each its own step (setStepSink(): Show Settings' Cancel and its Undo take
 * it back): Add (its QR drawn there and then, web access started if it is
 * off), New QR, Set Crew PIN… and Remove Crew PIN. Rename and Remove edit a
 * copy that Show Settings' OK (or Apply) applies (CrewCalls::setPlan()).
 */
class QLC_UI_EXPORT CrewSettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit CrewSettingsPage(Doc *doc, QWidget *parent = nullptr);

    /** Where a change that works at once is recorded, with what takes it
     *  back: Show Settings' Cancel and Undo. Without one (the page alone)
     *  nothing is recorded. */
    using StepSink = std::function<void(const QString &what, const std::function<void()> &undo)>;
    void setStepSink(const StepSink &sink) { m_sink = sink; }
    /** The crew PIN when it was set in this window (it is kept hashed, so
     *  one set before is not known): the phone sheets print it */
    QString pinSetHere() const { return m_pinHere; }
    /** Print Sheets…: what runs it (Show Settings, with both tabs' phones).
     *  It answers what to say on the page (empty: printed or cancelled).
     *  Without one the button is hidden. */
    void setPrinter(const std::function<QString()> &print);
    /** A line on the page's message line (Show Settings' Undo says what it took back) */
    void notify(const QString &text) { say(text); }
    QPushButton *printButton() const { return m_print; }

    /** The crew PIN (its own, not the show's): Set Crew PIN… asks for
     *  one (twice, 4-8 digits), Remove takes it away; in the show at once */
    bool setCrewPin(const QString &pin);
    QPushButton *setPinButton() const { return m_setPin; }
    QPushButton *removePinButton() const { return m_removePin; }

    CrewCalls::Plan plan() const { return m_plan; }
    /** The page holds a Rename, a Remove or a Phones' network the show does not have yet */
    bool changed() const { return m_plan != m_opened || m_network != m_networkOpened; }

    /** Phones' network: the subnet the crew's and spotters' phones are on
     *  ("10.20.0.0/24"; empty: Automatic), picked from this computer's
     *  interfaces and applied with the rest (ShowWebAccess::setCrewNetwork()) */
    QString phonesNetwork() const { return m_network; }
    bool setPhonesNetwork(const QString &cidr);
    QComboBox *networkPicker() const { return m_networkPick; }
    /** Apply: a Rename, a Remove or the Phones' network into the show */
    void apply();
    void reload();
    void setReadOnly(bool readOnly);

    bool addStation(const QString &name);
    bool renameStation(quint32 id, const QString &name);
    void removeStation(quint32 id);
    bool reissue(quint32 id);
    /** What a station's QR says: "http://172.18.2.10:9999/crew?w=…&c=3&t=…".
     *  Empty with no reachable address, or for no such station. */
    QString stationLink(quint32 id) const;
    /** The same without the secrets: "http://172.18.2.10:9999/crew" */
    QString crewAddress() const;
    /** The station's QR works: it is in the show with this token */
    bool qrLive(quint32 id) const;

    QListWidget *stationList() const { return m_list; }
    QLabel *qrLabel() const { return m_qr; }
    QLabel *qrCaption() const { return m_qrCaption; }
    QLabel *statusLabel() const { return m_status; }
    QLabel *messageLine() const { return m_message; }
    QPushButton *startWebButton() const { return m_startWeb; }

private:
    void rebuildList();
    /** The Phones' network picker: Automatic, this computer's interfaces,
     *  and the show's network when this computer is not on it */
    void rebuildNetworks();
    void refreshStatus();
    void updateButtons();
    void showQr();
    void say(const QString &text);
    bool hasPin() const;
    /** @p edit made on the show's plan, this page's and the plan it opened
     *  with (so changed() still means a pending Rename or Remove only) */
    void editLive(const std::function<void(CrewCalls::Plan &)> &edit);
    void step(const QString &what, const std::function<void()> &undo);

private:
    Doc *m_doc;
    CrewCalls::Plan m_plan;
    CrewCalls::Plan m_opened;
    bool m_readOnly = false;
    bool m_updating = false;
    QListWidget *m_list = nullptr;
    QLineEdit *m_name = nullptr;
    QPushButton *m_add = nullptr;
    QPushButton *m_rename = nullptr;
    QPushButton *m_remove = nullptr;
    QPushButton *m_newQr = nullptr;
    QPushButton *m_setPin = nullptr;
    QPushButton *m_removePin = nullptr;
    QPushButton *m_startWeb = nullptr;
    QPushButton *m_print = nullptr;
    StepSink m_sink;
    std::function<QString()> m_printer;
    QString m_pinHere;
    QLabel *m_status = nullptr;
    QLabel *m_qr = nullptr;
    QLabel *m_qrCaption = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_readOnlyLine = nullptr;
    QComboBox *m_networkPick = nullptr;
    QString m_network;
    QString m_networkOpened;
};

/** @} */

#endif
