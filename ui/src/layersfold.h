/*
  Q Light Controller Plus
  layersfold.h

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

#ifndef LAYERSFOLD_H
#define LAYERSFOLD_H

#include <QToolButton>

namespace ShowTree
{
    struct ResolvedCue;
}

/** @addtogroup ui UI
 * @{
 */

/** The one line a cue's layers are beside the Show Tree, which has them all
 *  already (owner, 2026-12-28: "why do we list layers .. it's literally in the
 *  show tree next to it?"): "4 layers here, 4 tracked in ▸". Opened, it
 *  ends ▾ and the list it stands for shows: the cue page's Layers, or the
 *  rows of a Workbench docked on a cue. The page or the Workbench shows and
 *  hides its own list on toggled(); this keeps the words and remembers on
 *  this computer, per name, that it was opened or closed. */
class LayersFold final : public QToolButton
{
    Q_OBJECT

public:
    /** @p name tells one line from another ("page", "workbench"). */
    explicit LayersFold(const QString &name, QWidget *parent = nullptr);

    /** What is on stage in a cue, by where it comes from. */
    struct Counts
    {
        int own = 0;
        int tracked = 0;
        int included = 0;
        int base = 0;
        int all() const { return own + tracked + included + base; }
    };
    /** Of a cue with @p own layers (the tree lists each, on stage or not)
     *  that plays @p resolved. */
    static Counts countsOf(int own, const ShowTree::ResolvedCue &resolved);
    /** "4 layers here, 4 tracked in". */
    static QString textOf(const Counts &counts);
    void setCounts(const Counts &counts);
    const Counts &counts() const { return m_counts; }

    bool isOpen() const { return isChecked(); }
    /** Open or close it as a click does (remembered). */
    void setOpen(bool open);
    /** As it was left, or @p open while nobody has clicked it yet. */
    void restore(bool open);
    /** Open or closed for now: not remembered, and no toggled(). */
    void peek(bool open);

private:
    void updateText();
    QString settingsKey() const;

    QString m_name;
    Counts m_counts;
};

/** @} */

#endif
