/*
  Q Light Controller Plus - Fixture Editor
  edithazard.h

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

#ifndef EDITHAZARD_H
#define EDITHAZARD_H

#include <QWidget>
#include <QList>
#include <QPair>

#include "hazardmarks.h"

class QLCFixtureDef;
class QTableWidget;
class QPushButton;
class QLineEdit;
class QCheckBox;
class QComboBox;
class QLabel;
class QMenu;

/** @addtogroup fixtureeditor Fixture Editor
 * @{
 */

/** One channel's values, 0 to 255: red where it can cause output, green
 *  where it can't. 0 has a block of its own at the left -- "0 off", "0 on"
 *  or "0 ?" when nobody has said. Drag the end of a red range, or across an
 *  empty stretch; right-click to add or remove a range. */
class HazardBar final : public QWidget
{
    Q_OBJECT

public:
    explicit HazardBar(QWidget *parent = nullptr);

    void setChannel(const HazardMarks::Channel &channel);
    HazardMarks::Channel channel() const { return m_channel; }

    /** The channel's own ranges in the definition: ends snap to them */
    void setDefined(const QList<QPair<int, int>> &ranges) { m_defined = ranges; }

    /** The answer to "is it off at 0?". What it is about is the whole range
     *  at 0, up to the first red one. */
    enum Zero { ZeroOff, ZeroOn, ZeroUnknown };
    Zero zero() const;
    void answerZero(Zero answer);

    /** Add Hazard Range at @p value: as big as the definition's range there */
    void addRangeAt(int value);
    void removeRangeAt(int value);

    /** Where @p value is drawn, and what is at @p x (0: the block) */
    QRectF rectOf(int min, int max) const;
    int valueAt(qreal x) const;

    /** The menu at @p value: a zero's answers, or Add / Remove */
    QMenu *menuFor(int value);

    QSize sizeHint() const override { return QSize(300, 30); }
    QSize minimumSizeHint() const override { return QSize(180, 26); }

signals:
    /** A person changed it (never setChannel()) */
    void edited();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    bool event(QEvent *e) override;

private:
    /** The end of a red range under @p x: its fixed end in @p anchor */
    bool edgeAt(qreal x, int *anchor, int *range) const;
    /** @p value moved to the nearest end of a defined range, if near:
     *  @p low for the first value of one, else the last */
    int snapped(int value, bool low) const;
    void change(const HazardMarks::Channel &to);

    HazardMarks::Channel m_channel;
    QList<QPair<int, int>> m_defined;
    /** While dragging: every other range, and the end that stays */
    QList<HazardMarks::Range> m_others;
    int m_anchor = -1;
    bool m_dragging = false;
    qreal m_pressX = 0;
};

/** The Hazard tab (docs/design/HAZARD_MARKS.md): whether the fixture is a
 *  hazard, its laser class, and for each channel the values at which it can
 *  cause output. What it proposes is only a suggestion until a person
 *  confirms it, and a channel not confirmed is locked at every value. */
class EditHazard final : public QWidget
{
    Q_OBJECT

public:
    EditHazard(QLCFixtureDef *def, QWidget *parent = nullptr);

    /** Show the definition as it is now (its channels, type or laser class
     *  may have changed on another tab) */
    void reload();

    /** Select @p channel's row */
    void selectChannel(const QString &channel);

    /** @p channel was edited: what was said about it is about something
     *  else now. Kept, under its new name, but not confirmed. */
    static void channelChanged(QLCFixtureDef *def, const QString &oldName, const QString &newName);
    static void channelRemoved(QLCFixtureDef *def, const QString &name);

    /** "10 - 255, 3": as typed in At values. False when it can't be read. */
    static bool parseValues(const QString &text, QList<HazardMarks::Range> *out);
    static QString valuesText(const QList<HazardMarks::Range> &ranges);

signals:
    /** The definition changed here */
    void edited();
    /** A laser class was picked: the Physical tab holds it */
    void laserClassPicked(int laserClass);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Row
    {
        QString name;
        HazardMarks::Channel channel;
        QString why;
        QCheckBox *output = nullptr;
        QLineEdit *values = nullptr;
        HazardBar *bar = nullptr;
    };

    void buildTable();
    void showRow(int row);
    /** Row @p row is now @p c, by a person: not confirmed */
    void rowEdited(int row, const HazardMarks::Channel &c);
    void showStatus();
    void confirmAll();
    /** What the tab shows, into the definition */
    void store();
    HazardMarks::Kind kind() const;

    QLCFixtureDef *m_def;
    QList<Row> m_rows;
    bool m_loading = false;

    QComboBox *m_kindCombo;
    QLabel *m_kindNote;
    QComboBox *m_classCombo;
    QLabel *m_classNote;
    QLineEdit *m_sourceEdit;
    QTableWidget *m_table;
    QLabel *m_legend;
    QLabel *m_alert;
    QLabel *m_status;
    QPushButton *m_confirm;
};

/** @} */

#endif
