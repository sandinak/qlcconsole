/*
  Q Light Controller Plus - qlcconsole
  cuecallsdialog.h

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

#ifndef CUECALLSDIALOG_H
#define CUECALLSDIALOG_H

#include <QDialog>

#include "showtreemodel.h"
#include "qlcui_export.h"

class QTableWidget;
class QPushButton;
class QLabel;
class Doc;

/** @addtogroup ui_showtree
 * @{
 */

/**
 * A cue's crew calls (docs/design/CREW_CALLS.md): a row per crew station
 * of the show, its standby words and its GO words; a row left empty is no
 * call. OK sets them as one undo step (ShowTreeController::setCueCalls()).
 * With no station yet it says so and opens Settings ▸ Crew & Phones.
 */
class QLC_UI_EXPORT CueCallsDialog final : public QDialog
{
    Q_OBJECT

public:
    CueCallsDialog(Doc *doc, quint32 cueId, QWidget *parent = nullptr);

    QTableWidget *table() const { return m_table; }
    /** The calls as typed, in the stations' order */
    QList<ShowTree::CrewCall> calls() const;
    /** Put them on the cue (OK does this) */
    bool apply();

    /** "House, Fly rail" for a cue's calls; "none" for none */
    static QString summary(Doc *doc, quint32 cueId);

public slots:
    void accept() override;

private:
    Doc *m_doc;
    quint32 m_cue;
    QTableWidget *m_table = nullptr;
    QLabel *m_none = nullptr;
};

/** @} */

#endif
