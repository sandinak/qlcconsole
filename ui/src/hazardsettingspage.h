/*
  Q Light Controller Plus
  hazardsettingspage.h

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

#ifndef HAZARDSETTINGSPAGE_H
#define HAZARDSETTINGSPAGE_H

#include <QWidget>
#include <QHash>

#include "outputrulekeeper.h"
#include "qlcui_export.h"

class QListWidget;
class QListWidgetItem;
class QLineEdit;
class QPushButton;
class QToolButton;
class QLabel;
class QGridLayout;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * File ▸ Show Settings ▸ Hazards (hazard workflow H1, board Q406): the one
 * place a show's spotters are named and given their hazards. The spotters
 * list (the built-in Board operator, who holds with this computer's keys,
 * and the people who hold from their phones: add, rename, remove), each
 * hazard's spotters as chips (every one ticked must hold it), and the cues
 * that fire hazards with whom each needs. Edits a copy; Show Settings' OK
 * applies it (OutputRuleKeeper::setSpotterPlan()).
 */
class QLC_UI_EXPORT HazardSettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit HazardSettingsPage(Doc *doc, QWidget *parent = nullptr);

    /** What OK applies */
    OutputRuleKeeper::SpotterPlan plan() const { return m_plan; }
    /** Whether the page itself was edited (not whether the show's plan
     *  moved on meanwhile: OK then applies the other tabs alone) */
    bool changed() const;
    /** Read-only (Operate: spotters change in Design) */
    void setReadOnly(bool readOnly);
    bool isReadOnly() const { return m_readOnly; }

    /** Add a spotter called @p name (Add with the name typed): false, said
     *  on the page, for an empty or taken name or one past the most. */
    bool addSpotter(const QString &name);
    bool renameSpotter(quint32 id, const QString &name);
    void removeSpotter(quint32 id);
    /** Tick (or untick) spotter @p id on hazard @p fixtureId's list */
    void setOnList(quint32 fixtureId, quint32 id, bool on);

    /** The chip for spotter @p id on hazard @p fixtureId's row */
    QToolButton *chip(quint32 fixtureId, quint32 id) const;
    /** The row's words: "needs: Board operator and SL pyro" */
    QLabel *needsLabel(quint32 fixtureId) const;
    QListWidget *spotterList() const { return m_list; }
    QListWidget *cueList() const { return m_cues; }
    QLabel *problemLine() const { return m_problems; }
    QLabel *messageLine() const { return m_message; }

private:
    void rebuild();
    void rebuildList();
    void rebuildRows();
    void rebuildCues();
    void updateButtons();
    void say(const QString &text);
    QString nameOf(quint32 id) const;
    QString namesOf(const QList<quint32> &ids) const;

private:
    Doc *m_doc;
    OutputRuleKeeper::SpotterPlan m_plan;
    /** The plan as the page opened: changed() is the page's own edits */
    OutputRuleKeeper::SpotterPlan m_opened;
    bool m_readOnly = false;
    QListWidget *m_list = nullptr;
    QLineEdit *m_name = nullptr;
    QPushButton *m_add = nullptr;
    QPushButton *m_rename = nullptr;
    QPushButton *m_remove = nullptr;
    QWidget *m_rowsHost = nullptr;
    QGridLayout *m_rows = nullptr;
    QLabel *m_noHazards = nullptr;
    QListWidget *m_cues = nullptr;
    QLabel *m_problems = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_readOnlyLine = nullptr;
    QHash<QPair<quint32, quint32>, QToolButton *> m_chips;
    QHash<quint32, QLabel *> m_needs;
};

/** @} */

#endif
