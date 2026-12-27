/*
  Q Light Controller Plus - qlcconsole
  controlsearch.h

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

#ifndef CONTROLSEARCH_H
#define CONTROLSEARCH_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include "controlowners.h"
#include "qlcui_export.h"

class VirtualConsole;
class SurfaceMapView;
struct VcWidget;
class SceneValue;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Finds a control by what it does: the Virtual Console's search and the one
 * in Control ▸ Control Surfaces…. The text is matched against a control's
 * own name, the function, cue list, cue, hit or job it has, its computer key
 * and board control, and what it moves: a fixture by name ("curtain") or by
 * its DMX address ("3.45": universe 3, channel 45, as the app writes them;
 * "U3.045" too). An address is also a control's own input channel.
 *
 * It reads the models once per search and keeps nothing; it never plays,
 * sends or changes anything (GUI thread only).
 */
class QLC_UI_EXPORT ControlSearch final
{
    Q_DECLARE_TR_FUNCTIONS(ControlSearch)

public:
    ControlSearch(Doc *doc, const QString &text);

    /** "3.45", "3/45", "U3.045", "u3 45", "U3 ch 45": universe 3, channel
     *  45, both zero-based in @p universe and @p channel. */
    static bool parseAddress(const QString &text, quint32 *universe, quint32 *channel);

    /** Every word of the search is in @p text. */
    bool matches(const QString &text) const;

    /** What function @p id moves of what was searched for: "Curtain", or
     *  "Curtain (U3.045)" for an address; empty: nothing of it. Through a
     *  cue list, a cue, an effect, however deep. */
    QString movedBy(quint32 id);
    QString movedByGroup(quint32 groupId) const;
    QString movedByChannel(quint32 fixture, quint32 channel) const;

    /** A Virtual Console widget found, or a page of a frame. */
    struct WidgetMatch
    {
        quint32 widget = 0xFFFFFFFF;
        int page = -1;          //!< a frame's page (0-based); -1: the widget itself
        QString name, what, where;
        int rank = 0;           //!< the lower the better a match
    };
    /** Best first; equal ones in the console's own order. */
    QList<WidgetMatch> widgets(VirtualConsole *vc);

    /** A board's control (or a computer key) found, with one job of it. */
    struct BoardMatch
    {
        quint32 universe = 0xFFFFFFFF;
        quint32 channel = 0xFFFFFFFF;
        bool drawn = false;     //!< it is on a map: it can be shown there
        ControlOwners::Kind kind = ControlOwners::Trigger;
        int role = -1;          //!< a DeskRecord::Role
        QString name, what, where;
        /** What the job takes besides the control: "hold SHIFT", "Show Tree
         *  mode: press F3 first"; empty: nothing. */
        QString needs;
        int rank = 0;
    };
    /** The jobs of every control of @p views in every mode and page of its
     *  board, then those on boards with no drawing and on computer keys. */
    QList<BoardMatch> controls(const QList<SurfaceMapView *> &views);

private:
    enum Rank { Exact, NameStart, Name, Key, Address, Job, Input, Contents, Moves, Other };

    /** How good a match a name that matches() is. */
    Rank nameRank(const QString &name) const;
    QString fixtureText(quint32 fixture, quint32 channel) const;
    /** @p fixture is searched for, and with an address its channel is one
     *  an effect works on (@p groups: which kinds). */
    QString movedByKind(quint32 fixture, bool (*kind)(int group)) const;
    QString movedByValue(const SceneValue &value) const;
    QString movedByWidget(const VcWidget &w, QObject *live);
    void boardControls(const SurfaceMapView *view, QList<BoardMatch> *out);
    void otherControls(const QSet<quint32> &drawn, QList<BoardMatch> *out);
    /** Its job in words: "Hazard hold", "Blind", "Scene: Warm". */
    QString jobOf(const ControlOwners::Owner &owner) const;
    /** What @p owner's control moves of what was searched for. */
    QString movedByOwner(const ControlOwners::Owner &owner);

    Doc *m_doc;
    QStringList m_words;
    QSet<quint32> m_fixtures;           //!< the fixtures searched for
    bool m_address = false;
    quint32 m_universe = 0, m_channel = 0;      //!< the address typed, zero-based
    quint32 m_fixtureChannel = 0xFFFFFFFF;      //!< its channel in that fixture
    QHash<quint32, QString> m_moved;    //!< movedBy(), per function
};

/** @} */

#endif
