/*
  Q Light Controller Plus - qlcconsole
  hazardpanel.h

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

#ifndef HAZARDPANEL_H
#define HAZARDPANEL_H

#include <QColor>
#include <QList>
#include <QSet>
#include <QWidget>

#include "qlcui_export.h"
#include "hazardviz.h"

class OutputRuleKeeper;
class QPushButton;
class QMenu;
class QToolButton;
class QAction;
class QLabel;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Rows of "a name and the state it is in": the name at the left, its state
 * as a word on a badge at the right, and a line of detail under them. The
 * Run tab's side column lists hazards, spotters, crew and remotes with it,
 * and the Virtual Console the first two, so they line up and read alike.
 *
 * Every row is always drawn: short of room it gives up the details, then
 * goes to two columns (setLevel()), and never leaves one out.
 */
class QLC_UI_EXPORT StateRows final : public QWidget
{
    Q_OBJECT

public:
    struct Row
    {
        QString name;
        QString word;       ///< on the badge
        QColor fill;        ///< the badge's; invalid: an outline in ink
        QColor ink;
        QString tag;        ///< a word that qualifies the badge, before it ("DRY")
        QString note;       ///< quiet words beside the badge, while the name fits too ("Sent 7:02 PM")
        QString shortNote;  ///< what stands for them with less room ("7:02 PM"); then "✓"
        QString detail;     ///< under the name, while there is room
        QString tip;
        /** The ready check's tick before the name (Doc::readyCheck()): none
         *  while no check is on */
        enum Mark { NoMark, NotInPlace, InPlace } mark = NoMark;
        quint32 id = 0xFFFFFFFF;
        bool operator==(const Row &o) const
        {
            return name == o.name && word == o.word && fill == o.fill && ink == o.ink && tag == o.tag && note == o.note && shortNote == o.shortNote && detail == o.detail
                   && tip == o.tip && mark == o.mark && id == o.id;
        }
    };

    explicit StateRows(const QString &caption, QWidget *parent = nullptr);

    /** Hidden with none. */
    void setRows(const QList<Row> &rows);
    QList<Row> rows() const { return m_rows; }
    /** "SL-LASER · ARMED · On from its next cue", a line a row: what a
     *  screen reader and the tests read */
    QString text() const;

    enum Level { Full = 0, NoDetail, TwoColumns, LevelCount };
    void setLevel(Level level);
    Level level() const { return m_level; }
    /** The height it would have at @p level, @p width wide */
    int heightAt(Level level) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    /** A row's tick clicked: @p inPlace is what it asks for */
    void markClicked(quint32 id, bool inPlace);

protected:
    void mousePressEvent(QMouseEvent *ev) override;
    void paintEvent(QPaintEvent *ev) override;
    bool event(QEvent *ev) override;
    void changeEvent(QEvent *ev) override;

private:
    QRect cell(int row) const;
    QRect markRect(int row) const;
    int cellHeight(Level level) const;
    int captionHeight(Level level) const;
    QFont badgeFont() const;
    QFont detailFont() const;

    QString m_caption;
    QList<Row> m_rows;
    Level m_level = Full;
};

/**
 * The show's hazards and their spotters, at a glance: Lock Out Hazards, the
 * standby call, a row per hazard and a row per spotter, all of them always
 * (the owner, 2026-12-23: "we want all spotters and hazards visual on run
 * page"). On the Run tab's side column, and as a Virtual Console widget.
 *
 * It arms and fires nothing, anywhere. On the Virtual Console it can lock
 * the hazards out and not unlock them: that is the Run tab's.
 */
class QLC_UI_EXPORT HazardPanel final : public QWidget
{
    Q_OBJECT

public:
    enum Place { OnRun, OnConsole };
    explicit HazardPanel(Doc *doc, Place place, QWidget *parent = nullptr);

    /** Asked once before a hazard is made Live; made dry at once. Its
     *  spotters clear it either way (OutputRuleKeeper::setFiringNow()). */
    void switchFiring(quint32 fixtureId, bool live);

    StateRows *hazardRows() const { return m_hazards; }
    StateRows *spotterRows() const { return m_spotters; }
    QPushButton *lockoutButton() const { return m_lockout; }

    /** The show has a hazard, or somebody to spot one: there is something to show */
    bool hasHazards() const { return m_any; }

    void setLevel(StateRows::Level level);
    /** Its height at @p level, as wide as it is */
    int heightAt(StateRows::Level level) const;

    /** What the next cue (GO's) does with the show's hazards, in one line:
     *  "Fires SL-LASER, SR-LASER", "SL-LASER stays off: needs SL-SP2",
     *  "No hazards in the next cue". Empty with none in the show. */
    struct Next
    {
        QString text;
        HazardViz::Look look = HazardViz::LookCount;    ///< its badge; LookCount: plain
    };
    static Next next(const Doc *doc);

public slots:
    void refresh();
    /** Another show: no phone has been here yet. */
    void forget();

signals:
    /** Something it shows changed (its height too, perhaps) */
    void changed();

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private:
    StateRows::Row hazardRow(const OutputRuleKeeper *k, quint32 id) const;
    QList<StateRows::Row> spotterRowsNow(const OutputRuleKeeper *k);
    void fillFiringMenu(QMenu *menu);
    void refreshCall(const OutputRuleKeeper *k);

    Doc *m_doc;
    const Place m_place;
    bool m_any = false;
    QPushButton *m_lockout = nullptr;
    QToolButton *m_setUp = nullptr;
    QAction *m_keys = nullptr;
    QWidget *m_callBox = nullptr;
    QLabel *m_badge = nullptr;
    QLabel *m_call = nullptr;
    QPushButton *m_firing = nullptr;        ///< Dry or Live, for the moment
    QLabel *m_alert = nullptr;      ///< FIRES FOR REAL / DRY RUN, steady while it lasts
    QLabel *m_dead = nullptr;       ///< hazard keys nobody can press now
    StateRows *m_hazards = nullptr;
    StateRows *m_spotters = nullptr;
    QSet<quint32> m_seen;           ///< spotters whose phone has been here, this show
    QTimer *m_poll = nullptr;       ///< what comes out follows a fade: no signal
    QList<quint32> m_liveSaid;
};

/** @} */

#endif
