/*
  Q Light Controller Plus
  groupundo.h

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

#ifndef GROUPUNDO_H
#define GROUPUNDO_H

#include <QByteArray>
#include <QHash>

class Doc;

/** @addtogroup ui_fixtures
 * @{
 */

/** Around a change to who is in the fixture groups: done() after makes it one
 *  step of the rig's undo (⌘Z in the Lighting Studio and Fixtures), with
 *  redo. Every group counts, as one can bring lights to another. Inside
 *  another GroupUndo, only the outer one makes a step. */
class GroupUndo final
{
public:
    explicit GroupUndo(Doc *doc);
    ~GroupUndo();
    GroupUndo(const GroupUndo &) = delete;
    GroupUndo &operator=(const GroupUndo &) = delete;
    void done();

private:
    Doc *m_doc;
    QHash<quint32, QByteArray> m_before;
    bool m_open = true;
};

/** @} */

#endif
