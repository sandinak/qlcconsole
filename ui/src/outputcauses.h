/*
  Q Light Controller Plus - qlcconsole
  outputcauses.h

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

#ifndef OUTPUTCAUSES_H
#define OUTPUTCAUSES_H

#include <QObject>
#include <QPair>
#include <QPointer>
#include <QHash>
#include <QMap>
#include <QSet>

#include "showstatus.h"

class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Why outputs go nowhere, by CAUSE. A laptop off the show's network has 37
 * universes that wait for it, WLEDs that don't answer and web pages that
 * can't start: that is one problem, not forty. read() looks at every output
 * (and kept input) once, finds what is wrong with each, and lists each cause
 * as one ShowStatus entry with what it explains under it (Entry::parts):
 *
 *  - the show's network isn't here ("output.offnetwork"): explains every
 *    patch that goes out on it, nodes and WLEDs on it, the web pages;
 *  - an interface unplugged ("output.device:"), a plugin not installed
 *    ("output.plugin:"), a line this computer hasn't ("output.noline:");
 *  - what holds output on purpose or by a rule: Teaching or Rehearse, Send
 *    DMX off for a connection, a patch that would go out on another
 *    network, a name instead of an address, a Show-only rule;
 *  - nothing on a network answers ("output.silent:"): explains each node;
 *  - a universe with no output ("universes.nooutput"): explains the network
 *    fixtures on it that nothing reaches.
 *
 * What has a cause of its own stays an entry of its own: a node that went
 * while others on its network answer, a port that reports a fault, a WLED
 * whose configuration differs. A cause that goes takes with it only what it
 * explained; what is still wrong then is listed by itself.
 */
class OutputCauses final : public QObject
{
    Q_OBJECT

public:
    struct Reading
    {
        /** Every problem of the outputs, one entry for each cause */
        QList<ShowStatus::Entry> entries;
        /** Why an output patch goes nowhere, short ("off the show's network
         *  (172.18.2.0/24)"), by universe index and patch index; only those
         *  a cause explains */
        QMap<QPair<quint32, int>, QString> why;
        /** The universes that wait for a cause that ends by itself (its
         *  network, its interface), by that entry's key */
        QMap<QString, QSet<quint32>> waiting;
        /** Every universe with an output that has something wrong */
        QSet<quint32> wrong;

        /** Universe @p u's first why; empty when no cause explains it */
        QString whyOf(quint32 u) const;
    };
    static Reading read(Doc *doc);

    /** Puts them in ShowStatus (and takes out what is over). Cheap enough
     *  for every change of a patch or a connection. */
    static void update(Doc *doc);

    /** The ShowStatus keys that are update()'s */
    static bool isKey(const QString &statusKey);

    static OutputCauses *instance();

    /** Another show: nothing of the last one's is coming back. */
    void forget();
    /** What a cause that ended leaves behind is looked at when the nodes
     *  and WLEDs had time to answer: this long after. */
    static const int kSettleMs = 10000;
    /** Now instead (a test) */
    void settleNow();

signals:
    /** A network or an interface came back: what sends again, and what is
     *  still wrong with the universes that waited for it. */
    void backAgain(const QString &text);

private:
    OutputCauses();
    void note(Doc *doc, const Reading &now);

    QPointer<Doc> m_doc;
    QMap<QString, QSet<quint32>> m_waiting;     ///< as last read
    QSet<quint32> m_back;                       ///< whose cause went
    QTimer *m_settle;
};

/** @} */

#endif
