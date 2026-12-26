/*
  Q Light Controller Plus
  hazardlimitsdialog.h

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

#ifndef HAZARDLIMITSDIALOG_H
#define HAZARDLIMITSDIALOG_H

#include <QDialog>
#include <QList>

#include "qlcui_export.h"

class Doc;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class LengthSpinBox;

/** \addtogroup ui UI
 * @{
 */

/**
 * Fixture Properties' Edit Limits… on a hazard: how long a burst of it may
 * stay out, whether it needs a laser safety officer, how far everyone keeps
 * clear and notes for the crew. Each is the unit's own
 * (OutputRuleKeeper::setUnitLimits()); several hazards are set together, a
 * field they differ on reads "mixed" and changes nothing until it is set.
 *
 * OK sets them, one undo step. A longer or no limit, or no officer where one
 * was needed, asks the show's PIN when it has one. Design only.
 */
class QLC_UI_EXPORT HazardLimitsDialog final : public QDialog
{
    Q_OBJECT

public:
    /** @p fids: the fixtures; those that are no hazard are left out */
    HazardLimitsDialog(Doc *doc, const QList<quint32> &fids, QWidget *parent = nullptr);

    /** The hazards of @p fids, in their order */
    static QList<quint32> hazardsOf(const Doc *doc, const QList<quint32> &fids);
    /** What @p fid carries, in words: "cut after 2 s · keep clear 15' ·
     *  needs an LSO · Permit 12", or empty */
    static QString words(const Doc *doc, quint32 fid);

    QDoubleSpinBox *limitField() const { return m_limit; }
    QCheckBox *lsoBox() const { return m_lso; }
    LengthSpinBox *clearanceField() const { return m_clearance; }
    QLineEdit *notesField() const { return m_notes; }
    QLabel *messageLine() const { return m_message; }

public slots:
    void accept() override;

private:
    Doc *m_doc;
    QList<quint32> m_fids;
    QDoubleSpinBox *m_limit;
    QCheckBox *m_lso;
    LengthSpinBox *m_clearance;
    QLineEdit *m_notes;
    QLabel *m_message;
    /** Set by hand here (a mixed field left alone changes nothing) */
    bool m_limitSet = false;
    bool m_lsoSet = false;
    bool m_clearanceSet = false;
    bool m_notesSet = false;
};

/** @} */

#endif
