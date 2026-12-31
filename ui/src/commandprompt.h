/*
  Q Light Controller Plus - qlcconsole
  commandprompt.h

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


#ifndef COMMANDPROMPT_H
#define COMMANDPROMPT_H

#include <QStringList>
#include <QLabel>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The prompt before the Show Tree's command line, as a shell's is before its
 * own: the production, the cue list, the song and the cue (or cues, or a
 * layer) the line is in, as a path ("/Fall/Set 1/Thriller/1.0.2>"). It is the
 * tree's selection, so it says what a line acts on, and what a short cue
 * number and a new cue belong to (ShowTreeCommand::dirOf()).
 *
 * As it is set (Settings ▸ Editing ▸ Command Line), it says the last part
 * ("1.0.2>") or all of the path. That takes no more than its part of the bar: a
 * longer one loses its front ("…/1.0.2>"), for the end is what the line acts on.
 * The tooltip has all of it.
 */
class QLC_UI_EXPORT CommandPrompt final : public QLabel
{
    Q_OBJECT

public:
    /** In the bar @a parent: as wide as the path, up to its share of it. */
    explicit CommandPrompt(QWidget *parent);

    /** The names from the top down; none: the top of the tree. */
    void setPath(const QStringList &names);
    /** Lights picked on the plot or in the Rig Overview, after the place the
     *  line is in ("1.2.1 · USTs>"); empty: none. */
    void setLights(const QString &words);
    /** "/Fall/Set 1/Thriller", however short it is drawn. */
    QString path() const;
    const QStringList &names() const { return m_names; }
    /** All of the path, or its last part. */
    void setWhole(bool whole);

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;
    void changeEvent(QEvent *ev) override;

private:
    /** The path as it fits. */
    void fit();
    void describe();

    QStringList m_names;
    QString m_lights;
    bool m_whole = false;
};

/** @} */

#endif
