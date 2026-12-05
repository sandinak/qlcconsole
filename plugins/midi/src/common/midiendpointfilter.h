/*
  Q Light Controller Plus
  midiendpointfilter.h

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

#ifndef MIDIENDPOINTFILTER_H
#define MIDIENDPOINTFILTER_H

#include <QList>
#include <QString>
#include <QStringList>

/**
 * Which of the ports the operating system lists are boards that are here.
 *
 * Two kinds are listed that are not:
 *  - a board this computer has seen, unplugged: CoreMIDI keeps it, marked
 *    offline;
 *  - another program's test port. The virtual bench (ui/test/virtualbench)
 *    makes a board's ports as CoreMIDI virtual ports, by the board's real
 *    names ("APC40 mkII", "OpenDeck | PMJ_BLACK_1"), and every MIDI program
 *    on the computer lists them. The gate runs it on Macs people work on
 *    (evoms, 2026-12-04: the installed app, with nothing plugged in, asked
 *    "Set up PMJ on this computer?" while a gate ran there). The bench marks
 *    each port with its own process id (testBenchOwnerKey()); a marked port
 *    is a board only to the program that made it, the test's own app.
 *
 * Kept apart from CoreMIDI so the rule is tested with made-up lists.
 */
namespace MidiEndpointFilter
{
/** The CoreMIDI string property a test bench's port carries: the process
 *  id of the program that made it, in decimal. */
inline const char *testBenchOwnerKey()
{
    return "org.qlcconsole.testBenchOwner";
}

/** What the system says of one port. */
struct Endpoint
{
    QString name;
    bool offline = false;
    /** testBenchOwnerKey()'s value; empty on every port but a bench's. */
    QString benchOwner;
};

/** Whether @p e is a port of a board that is here, for the program whose
 *  process id is @p ownPid. */
inline bool isPresent(const Endpoint &e, qint64 ownPid)
{
    if (e.offline)
        return false;
    if (!e.benchOwner.isEmpty())
    {
        bool ok = false;
        const qint64 owner = e.benchOwner.toLongLong(&ok);
        // Another program's test port, or one whose maker can't be read.
        return ok && owner == ownPid;
    }
    return true;
}

/** The names of @p list's ports that are here (isPresent()), in order. */
inline QStringList presentNames(const QList<Endpoint> &list, qint64 ownPid)
{
    QStringList out;
    for (const Endpoint &e : list)
        if (isPresent(e, ownPid))
            out << e.name;
    return out;
}
}

#endif
