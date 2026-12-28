/*
  Q Light Controller Plus
  fieldrow.h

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

#ifndef FIELDROW_H
#define FIELDROW_H

#include <QLabel>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>

#include "qlcui_export.h"

class FieldFlow;
class QComboBox;

/** @addtogroup ui UI
 * @{
 */

/**
 * The one mark of a setting that only the Advanced level shows unfolded: its
 * name is teal (StateColours::Advanced), never its value or its control
 * (docs/dev/STATE_COLOURS.md). Colour is not the only sign: the name's
 * tooltip starts "Advanced: " and says what the setting is for, and its
 * accessible name ends ", Advanced".
 *
 * Follows the theme, and is plain where levels don't apply (Classic QLC+).
 */
class QLC_UI_EXPORT AdvancedMark final : public QObject
{
    Q_OBJECT

public:
    /** Mark @p name: a label, a tick box or the button that holds advanced
     *  settings. Once is enough. */
    static AdvancedMark *put(QWidget *name);
    static bool isMarked(const QWidget *name);

    /** "Advanced: <what>. Folded at Standard (View ▸ Workspace).", for a
     *  setting that sits behind a page's More row below Advanced. */
    static QString foldedTip(const QString &what);

    /** The colour, in the theme there is now; @p enabled false: the same
     *  half way into the page, so a control that can't be used doesn't look
     *  like one that can. */
    static QColor ink(bool enabled = true);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit AdvancedMark(QWidget *name);
    void apply();

    QWidget *m_name;
    bool m_applying = false;
};

/** The name of a field in a FieldRow, or of a whole row (heading()): it says
 *  its field's tooltip, wears ● while the field is set away from its default,
 *  and may be marked Advanced. */
class QLC_UI_EXPORT FieldLabel final : public QLabel
{
    Q_OBJECT

public:
    explicit FieldLabel(const QString &name, QWidget *parent = nullptr);
    /** The name of a row of fields: a little stronger than theirs. */
    static FieldLabel *heading(const QString &name, QWidget *parent = nullptr);

    /** The name without its mark. */
    QString name() const { return m_name; }
    void setName(const QString &name);

    /** Only Advanced shows it unfolded; @p what it is for, as the rest of a
     *  sentence ("the colour this cue reads in"). */
    void setAdvanced(const QString &what);
    bool isAdvanced() const { return !m_advanced.isEmpty(); }

    /** ●: set, not its default. @p tip says so, after what the label says. */
    void setChanged(bool changed, const QString &tip = QString());
    bool isChanged() const { return m_changed; }

    /** Say @p field's tooltip from now on. */
    void follow(QWidget *field);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void refresh();

    QString m_name;
    QString m_advanced;
    QString m_changedTip;
    bool m_changed = false;
    QPointer<QWidget> m_field;
};

/**
 * One area of a page as a row: its fields side by side, each after its own
 * name, that flow on to the next line when the row is too narrow for them.
 * A field and its name never part, no field is cut, and a hidden field
 * leaves no gap.
 *
 * It goes in a QFormLayout beside a FieldLabel::heading(). The cue's Edit
 * page is made of them (docs/design/CUE_PAGE_ROWS.md).
 */
class QLC_UI_EXPORT FieldRow final : public QWidget
{
    Q_OBJECT

public:
    /** How wide a field is on its line. */
    enum Width
    {
        Natural,    ///< as wide as it asks to be
        Grow,       ///< takes what its line has left
        Line        ///< a line of its own (a sentence under the fields)
    };

    explicit FieldRow(QWidget *parent = nullptr);

    /** The row's own name, in the form beside it: kept level with the row's
     *  first line, however many lines it takes. */
    void setHeading(FieldLabel *heading);

    /** Add @p field after @p name (empty: no name, for a button that says
     *  what it does); its label, or null. */
    FieldLabel *add(const QString &name, QWidget *field, Width width = Natural);

    /** The fields, in order. */
    QList<QWidget *> fields() const;
    FieldLabel *labelOf(const QWidget *field) const;

    /** Show or hide @p field with its name. */
    void setFieldShown(QWidget *field, bool shown);
    /** A field is there to be seen (whether or not the row is). */
    bool anyShown() const;

    /** Wide enough for every field shown to stand on one line. */
    int naturalWidth() const;
    /** How tall its first line is: what a name beside the row stands level
     *  with. */
    int firstLineHeight() const;

    /** @p combo as wide as its longest item, as its list changes: never
     *  over @p most pixels, and @p least letters on a line too short for it. */
    static void sizeToItems(QComboBox *combo, int least, int most);

protected:
    bool event(QEvent *event) override;

private:
    void fitHeight();
    void levelHeading();

    FieldFlow *m_flow;
    QPointer<FieldLabel> m_heading;
};

/** @} */

#endif
