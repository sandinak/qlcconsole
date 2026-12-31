/*
  Q Light Controller Plus
  groupedits.h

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

#ifndef GROUPEDITS_H
#define GROUPEDITS_H

#include <functional>
#include <memory>
#include <QByteArray>
#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QList>

#include "fixturegroup.h"
#include "groupundo.h"

class QWidget;
class Doc;

/** @addtogroup ui_fixtures
 * @{
 */

/** What changing a fixture group does to the cues that use it, said the same
 *  wherever it is changed: taking lights out asks first and names the cues;
 *  adding some goes ahead and says so, with Undo. The cues of the groups
 *  that keep up with it count too. */
class GroupEdits final
{
    Q_DECLARE_TR_FUNCTIONS(GroupEdits)

public:
    /** The line that says something and offers Undo, and @a other beside it
     *  ("" nothing): the app's notice line. */
    using Notice = std::function<void(const QString &text, const std::function<void()> &undo,
                                      const QString &other, const std::function<void()> &doOther)>;
    static void setNotice(const Notice &notice);
    /** Say @p text there, @p undo taking it back (empty: only said), and
     *  @p other, a button that has it otherwise. */
    static void tell(const QString &text, const std::function<void()> &undo, const QString &other = QString(),
                     const std::function<void()> &doOther = std::function<void()>());

    /** "This changes the lights in 3 cues: Act 1 · 2, …"; empty when no cue
     *  uses any of @a groupIds. */
    static QString cuesText(Doc *doc, const QList<quint32> &groupIds);
    /** The same about the cues called @a cues. */
    static QString cuesText(const QStringList &cues);

    /** Lights are about to leave @a groupId: false to leave them in. No
     *  question when no cue uses it. */
    static bool confirmTakingOut(Doc *doc, quint32 groupId, QWidget *parent);

    /** Around adding lights to a group: said() after, once. A step of the
     *  rig's undo too, unless @a step is false (the caller has its own). */
    class Adding
    {
    public:
        Adding(Doc *doc, quint32 groupId, bool step = true);
        /** Say which cues got the lights that came in, with Undo. Nothing
         *  when none did, or no cue uses the group. */
        void said() const;

    private:
        Doc *m_doc;
        std::unique_ptr<GroupUndo> m_step;
        quint32 m_group;
        QByteArray m_before;
        QList<quint32> m_had;
    };

    /** "Effects run across" in words. */
    static QString viewName(FixtureGroup::PlotView view);
    /** The three to choose from; "as they ran before" too where it is so now
     *  (a group made from a set, or from a layer of several groups). */
    static QList<FixtureGroup::PlotView> views(FixtureGroup::PlotView now);
    /** What the setting does, for its hover. */
    static QString viewTip();
};

/** @} */

#endif
