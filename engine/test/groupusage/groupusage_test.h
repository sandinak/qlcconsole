/*
  Q Light Controller Plus - Test Unit
  groupusage_test.h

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

#ifndef GROUPUSAGE_TEST_H
#define GROUPUSAGE_TEST_H

#include <QObject>

class Doc;

class GroupUsage_Test final : public QObject
{
    Q_OBJECT

private:
    Doc *m_doc = nullptr;

private slots:
    void init();
    void cleanup();

    /** An unused group counts 0 and lists nothing. */
    void anUnusedGroupIsZero();
    /** A scene's groups and a look's scope count once per scene; a hidden
     *  scene (the Show Tree's own) counts for nothing. */
    void scenesCountOncePerScene();
    /** An RGB Matrix on a group. */
    void anEffectCounts();
    /** A Show Tree layer on the group, directly or through a set, counts
     *  once per layer; the set it is in counts too; a Looks section's look
     *  is a look. */
    void showTreeLayersSetsAndLooksCount();
    /** Its master, a fader or flash binding, a focus call. */
    void mastersSurfacesAndFocusCallsCount();
    /** A group holding it as a sub-group, and a stage group bound to it. */
    void subGroupsAndStageGroupsCount();
    /** What a source adds (the Virtual Console's sliders) counts, until its
     *  owner is gone. */
    void aSourceAddsItsUses();
    /** Built once and kept; an edit marks it stale (once) and the next read
     *  has the new count: a scene deleted drops the count. */
    void theIndexIsCachedAndFollowsEdits();
    /** The uses of a group come by kind, then name. */
    void usesAreOrderedByKind();
    /** The cues a change to a group reaches: its own, and those of the groups
     *  that keep up with it, each once */
    void cuesAreCountedThroughTheGroupsThatFollow();
};

#endif
