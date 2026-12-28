/*
  qlcconsole
  phonewifi.h

  Copyright (c) qlcconsole contributors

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

#ifndef PHONEWIFI_H
#define PHONEWIFI_H

#include <QCoreApplication>
#include <QString>

#include "qlcui_export.h"

class ShowWebAccess;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Wi-Fi a phone joins to reach this computer: its name and its password,
 * so a phone sheet carries a code that joins it beside the code that opens
 * the page (Settings ▸ Network; the owner, 2026-12-27).
 *
 * Kept on this computer, by network ("10.20.0.0/24"), so each place has its
 * own -- never in the show, which gets copied and handed to students. For a
 * Wi-Fi with one password for everyone: one where each person signs in with
 * their own account can't be joined by a code.
 */
struct QLC_UI_EXPORT PhoneWifi
{
    Q_DECLARE_TR_FUNCTIONS(PhoneWifi)

public:
    QString name;           //!< the SSID, up to 32 bytes
    QString password;       //!< 8 to 63 characters; empty: an open Wi-Fi

    bool isSet() const { return !name.isEmpty(); }
    /** What the code says, "WIFI:T:WPA;S:House;P:secret123;;": a phone's
     *  camera offers to join it. Empty with no name, or a password that
     *  can't be one (passwordProblem()). */
    QString code() const;

    /** The one kept for @a network; unset when there is none */
    static PhoneWifi on(const QString &network);
    /** Keep @a wifi for @a network; no name forgets it */
    static void keep(const QString &network, const PhoneWifi &wifi);
    /** Why a phone can't join with @a password; empty when it can */
    static QString passwordProblem(const QString &password);

    /** The network the show's QR codes send phones to, "10.20.0.0/24":
     *  the one picked, else the one the codes' address is on. Empty: none. */
    static QString networkOf(const ShowWebAccess *web);
};

/** @} */

#endif
