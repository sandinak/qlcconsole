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
 * web access and the PIN the phones need. Edits a copy; Show Settings' OK
 * (or Apply) applies it (CrewCalls::setPlan()).
 */
class QLC_UI_EXPORT CrewSettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit CrewSettingsPage(Doc *doc, QWidget *parent = nullptr);

    /** The crew PIN (its own, not the show's): Set Crew PIN… asks for
     *  one (twice, 4-8 digits), Remove takes it away; applied with the rest */
    bool setCrewPin(const QString &pin);
    QPushButton *setPinButton() const { return m_setPin; }
    QPushButton *removePinButton() const { return m_removePin; }

    CrewCalls::Plan plan() const { return m_plan; }
    /** The page was edited */
    bool changed() const { return m_plan != m_opened || m_network != m_networkOpened; }

    /** Phones' network: the subnet the crew's and spotters' phones are on
     *  ("10.20.0.0/24"; empty: Automatic), picked from this computer's
     *  interfaces and applied with the rest (ShowWebAccess::setCrewNetwork()) */
    QString phonesNetwork() const { return m_network; }
    bool setPhonesNetwork(const QString &cidr);
    QComboBox *networkPicker() const { return m_networkPick; }
    /** Apply: the plan into the show; the first station applied starts web
     *  access reachable from the network (as the spotters' phones do) */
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
    /** A QR is shown only once the station is in the show (applied) */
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
