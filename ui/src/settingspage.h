/*
  qlcconsole
  settingspage.h

  Copyright (c) qlcconsole contributors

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

#ifndef SETTINGSPAGE_H
#define SETTINGSPAGE_H

#include <QGroupBox>
#include <QList>
#include <QPair>
#include <QVariant>
#include <QWidget>

#include <functional>

#include "qlcui_export.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QToolButton;
class QVBoxLayout;

/** @addtogroup ui UI
 * @{
 */

/**
 * A section of a page. One that opens at the Advanced level has its name in
 * teal, once for all it holds: its rows stay plain (docs/dev/STATE_COLOURS.md).
 */
class QLC_UI_EXPORT SettingsSection final : public QGroupBox
{
    Q_OBJECT

public:
    explicit SettingsSection(const QString &title, QWidget *parent = nullptr);

    /** Only Advanced opens it; @a what it is for, as the rest of a sentence
     *  ("which editor opens a script"), said on the mouse-over. */
    void setAdvanced(const QString &what);
    bool isAdvanced() const { return m_advanced; }

    /** The one picked in the list on the left: outlined, so it is found on
     *  a page that is all in view already */
    void setPicked(bool on);
    bool isPicked() const { return m_picked; }

protected:
    void initStyleOption(QStyleOptionGroupBox *option) const override;
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_advanced = false;
    bool m_picked = false;
};

/**
 * One page of Settings (AppSettings): sections of rows, one setting a row.
 *
 * A row is told how to read its setting, how to write it and what its
 * default is, and the page does the rest the same way for every one:
 * a change applies as it is made, a setting off its default carries a ↺
 * that says what the default is and goes back to it, the search and
 * "Changed only" find it, and a greyed control (a level's, or a show's
 * settings in Operate) is read and never written.
 */
class QLC_UI_EXPORT SettingsPage : public QWidget
{
    Q_OBJECT

public:
    /** What a choice offers: its words, and the value they stand for */
    typedef QList<QPair<QString, QVariant> > Choices;

    explicit SettingsPage(QWidget *parent = nullptr);

    /*********************************************************************
     * Building it: a section, then its rows
     *********************************************************************/
    /** Start a section; the rows added after it are its. @a name is its
     *  objectName, @a help the page of the help F1 opens there. */
    SettingsSection *addSection(const QString &title, const QString &name, const QString &help = QString());

    QCheckBox *addCheck(const QString &name, const QString &label, const QString &tip,
                        const std::function<bool()> &get, const std::function<void(bool)> &set,
                        bool byDefault);
    /** The same, its default asked for each time: one that isn't the same in
     *  every show */
    QCheckBox *addCheck(const QString &name, const QString &label, const QString &tip,
                        const std::function<bool()> &get, const std::function<void(bool)> &set,
                        const std::function<bool()> &byDefault);
    QComboBox *addChoice(const QString &name, const QString &label, const QString &tip,
                         const Choices &choices, const std::function<QVariant()> &get,
                         const std::function<void(const QVariant &)> &set, const QVariant &byDefault);
    /** @a spin comes with its range and suffix set */
    QSpinBox *addNumber(QSpinBox *spin, const QString &name, const QString &label, const QString &tip,
                        const std::function<int()> &get, const std::function<void(int)> &set, int byDefault);
    QDoubleSpinBox *addNumber(QDoubleSpinBox *spin, const QString &name, const QString &label,
                              const QString &tip, const std::function<double()> &get,
                              const std::function<void(double)> &set, double byDefault);
    /** Words typed in, taken when the field is left (or commit()) */
    QLineEdit *addText(const QString &name, const QString &label, const QString &tip,
                       const std::function<QString()> &get, const std::function<void(const QString &)> &set,
                       const QString &placeholder = QString());
    /** Something done at once, not a setting: @a words on the button */
    QPushButton *addButton(const QString &name, const QString &label, const QString &words,
                           const QString &tip, const std::function<void()> &pressed);
    /** What is so now, read again on every refresh(); wraps */
    QLabel *addInfo(const QString &name, const QString &label, const QString &tip,
                    const std::function<QString()> &text);
    /** A plain line under the rows */
    QLabel *addNote(const QString &text, const QString &name = QString());
    /** Any other control: @a label on the left (none: the control has the
     *  whole row). @a load reads it again. */
    QWidget *addRow(const QString &label, const QString &tip, QWidget *control,
                    const std::function<void()> &load = std::function<void()>());
    /** Run @a load with every refresh(), and now: what @a control's row says
     *  that its value alone doesn't (a button's words, what is greyed) */
    void onLoad(QWidget *control, const std::function<void()> &load);
    /** Give the row of @a control the ↺ mark: whether it is off its
     *  default, what the default is in words, and going back to it. */
    void track(QWidget *control, const std::function<bool()> &changed, const QString &byDefault,
               const std::function<void()> &reset);
    void track(QWidget *control, const std::function<bool()> &changed,
               const std::function<QString()> &byDefault, const std::function<void()> &reset);
    /** Say something else on the mouse-over of @a control's row: why it is
     *  greyed on this computer. Empty puts back what it was built with. */
    void setTip(QWidget *control, const QString &tip);
    /** More words the search finds the row of @a control by */
    void addSearchWords(QWidget *control, const QString &words);

    /*********************************************************************
     * Using it
     *********************************************************************/
    /** Read every setting again, and its mark */
    void refresh();
    /** Take what is typed and not yet taken (the window closes) */
    void commit();
    /** Read again whether each is off its default; emits changedCountChanged() */
    void updateMarks();
    /** Its sections that have something in them on this computer, from the
     *  top; one a search has hidden is still one of them */
    QList<SettingsSection *> sections() const;
    /** How many settings here are off their defaults */
    int changedCount() const;
    /** Show only the rows with every word of @a words (in the label, the
     *  mouse-over, the section or @a title), and, with @a changedOnly, off
     *  their defaults. Both empty: every row. Returns how many show. */
    int filter(const QString &title, const QString &words, bool changedOnly);
    /** The row of @a control is here or not: something this computer hasn't
     *  got. A section with no row left goes with it. */
    void setAvailable(QWidget *control, bool on);
    /** Greyed, and why, in a line at the top (a show's settings while it
     *  runs); an empty @a why lifts it. */
    void setReadOnly(const QString &why);
    bool isReadOnly() const { return m_readOnly; }
    /** The row of @a control stays usable on a read-only page: it opens
     *  something that is to read then, too */
    void setUsableReadOnly(QWidget *control);
    /** The ↺ of @a control's row, or null */
    QToolButton *backButton(const QWidget *control) const;

signals:
    void changedCountChanged();
    /** One of sections() came or went */
    void sectionsChanged();

private:
    struct Row
    {
        QWidget *box = nullptr;
        QWidget *control = nullptr;
        SettingsSection *section = nullptr;
        QToolButton *back = nullptr;
        /** Where a ↺ would be, in a row that has none */
        QWidget *gap = nullptr;
        QString label;
        QString tip;
        /** Said in its place (setTip()) */
        QString now;
        QString words;
        std::function<QString()> byDefault;
        bool note = false;
        bool available = true;
        bool usableReadOnly = false;
        std::function<void()> load;
        std::function<bool()> changed;
        std::function<void()> reset;
        std::function<void()> commit;
    };
    Row *rowOf(const QWidget *control);
    /** A greyed control's change is put back; @a set otherwise, then the marks */
    void write(QWidget *control, const std::function<void()> &set);
    void updateMark(Row &row);
    int backWidth() const;
    void updateLines();

private:
    QVBoxLayout *m_layout;
    SettingsSection *m_section = nullptr;
    QLabel *m_readOnlyNote = nullptr;
    QList<Row> m_rows;
    bool m_loading = false;
    bool m_readOnly = false;
};

/** @} */

#endif
