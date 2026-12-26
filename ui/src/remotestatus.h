/*
  Q Light Controller Plus
  remotestatus.h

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

#ifndef REMOTESTATUS_H
#define REMOTESTATUS_H

#include <QCoreApplication>
#include <QString>
#include <QHash>
#include <QList>

#include "qlcui_export.h"

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Everything but a hazard spotter's phone that works the show from outside
 * this window, and whether it is there now, for the Run tab's Remotes row
 * (the owner, 2026-12-23: "any other remote control status as well during
 * the run"): the control surfaces and game controllers this show is patched
 * to (InputDeviceNotices), the crew stations' phones (CrewCalls), the phone
 * Run page with Companion, and the phone focus remote (ShowWebAccess).
 *
 * A protocol's input (OSC, Art-Net, MSC, timecode) never says whether
 * anyone is there, so it is not listed.
 */
class QLC_UI_EXPORT RemoteStatus
{
    Q_DECLARE_TR_FUNCTIONS(RemoteStatus)

public:
    enum State
    {
        Here,           ///< connected
        StandingBy,     ///< a crew station that stood by for the next cue
        NotHere,        ///< not connected since the show opened
        Wanted,         ///< not connected, and the next cue calls it
        DroppedPhone,   ///< a phone that was here and has gone: it holds nothing
        DroppedDevice   ///< a board or controller that was here and has gone
    };

    struct Remote
    {
        QString name;
        /** A crew station (whom the show calls), not a board or a page */
        bool crew = false;
        quint32 station = 0;    ///< CrewCalls' id of it
        State state = Here;
        /** How many are connected (the web pages; else 1) */
        int count = 1;
    };

    /** Each remote as it is now. Remembers which have been here, so one that
     *  goes says so until it is back, or taken out of the show. */
    QList<Remote> read(const Doc *doc);

    /** Another show: nobody has been here yet. */
    void forget() { m_seen.clear(); }

    /** "HERE", "DROPPED"... */
    static QString word(const Remote &r);

private:
    /** What has been here ("dev\nMIDI\nX-Touch INT", "crew3", "run"): its name */
    QHash<QString, QString> m_seen;
};

/** @} */

#endif
