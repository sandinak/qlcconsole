/*
  Q Light Controller Plus
  severalcuespage.h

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

#ifndef SEVERALCUESPAGE_H
#define SEVERALCUESPAGE_H

#include <QList>
#include <QScrollArea>
#include <QSet>
#include <QString>

#include "qlcui_export.h"

class Doc;
class FieldLabel;
class FieldRow;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QPushButton;
class ShowTreeCommand;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Show Tree's page for several cues (or hits) selected together, as the
 * page for several layers is: their fades, what the next one waits for, Mode,
 * Skip, and one look on a group in all of them. A field the cues don't agree
 * on says "mixed" and leaves them alone until it is set.
 *
 * Each change is the line that types it (commandPicked(): "fade in 2 1.0.5
 * thru 1.0.8"), run as if it had been typed: the same result, the same
 * question, one undo step (UX-92).
 */
class QLC_UI_EXPORT SeveralCuesPage final : public QScrollArea
{
    Q_OBJECT

public:
    SeveralCuesPage(Doc *doc, const ShowTreeCommand *commander, QWidget *parent = nullptr);

    /** Show @p cues: of one kind (cues or hits), two or more. */
    void setCues(const QList<quint32> &cues);
    const QList<quint32> &cues() const { return m_cues; }

    /** Student: the fades, the next cue, Skip and the look on a group. */
    void setSimple(bool simple);

    /** A time typed and not yet left: set it now, on the cues it was typed
     *  for. */
    void commit();

    /** Why the last change was refused; empty: it wasn't. */
    void say(const QString &problem);

signals:
    /** Run @p line on @p cues, which it names where a line can. */
    void commandPicked(const QString &line, const QList<quint32> &cues);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QDoubleSpinBox *timeField(const char *name, const QString &tip);
    /** A time as the line takes it. */
    static QString typed(double seconds);
    void showTime(QDoubleSpinBox *field, bool same, double seconds);
    /** "skip" + the cues. */
    void pick(const QString &words);
    void refresh();
    void fillGroups();
    void fillPalettes();
    void updateSet();
    /** "Towers dimmer Half"; empty: something is not picked yet. */
    QString lookLine() const;

    Doc *m_doc;
    const ShowTreeCommand *m_commander;
    QList<quint32> m_cues;
    QString m_where;            //!< "1.0.5 thru 1.0.8"; empty: no line names them together
    bool m_hits = false;
    bool m_simple = false;
    QSet<QObject *> m_typing;   //!< changed, not yet set

    QFormLayout *m_form;
    QLabel *m_title;
    QLabel *m_problem;
    FieldRow *m_fades;
    QDoubleSpinBox *m_fadeIn;
    QDoubleSpinBox *m_fadeOut;
    QComboBox *m_curve;
    FieldRow *m_next;
    FieldLabel *m_nextHeading;
    QComboBox *m_nextMode;
    QDoubleSpinBox *m_hold;
    FieldRow *m_playing;
    QComboBox *m_mode;
    QCheckBox *m_skip;
    QCheckBox *m_noMib;
    QComboBox *m_group;
    QComboBox *m_attribute;
    QComboBox *m_palette;
    QPushButton *m_set;
};

/** @} */

#endif
