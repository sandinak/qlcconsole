/*
  Q Light Controller Plus - qlcconsole
  crewcallswindow.h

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

#ifndef CREWCALLSWINDOW_H
#define CREWCALLSWINDOW_H

#include <QTableWidget>
#include <QDialog>
#include <QTimer>
#include <QList>

#include "showtreemodel.h"
#include "qlcui_export.h"

class QPushButton;
class QToolButton;
class QComboBox;
class QCheckBox;
class QLabel;
class QMenu;
class Doc;

/** @addtogroup ui_showtree
 * @{
 */

/** The window's table: Tab goes from one cell to type in to the next, Return
 *  opens the cell it is on, Esc closes the window. */
class QLC_UI_EXPORT CrewCallsTable final : public QTableWidget
{
    Q_OBJECT

public:
    explicit CrewCallsTable(QWidget *parent = nullptr);

    /** Whether a cell is being typed in */
    bool isEditing() const { return state() == QAbstractItemView::EditingState; }

signals:
    /** Return on a cell that is not typed in */
    void opened(int row, int column);
    /** Delete or Backspace */
    void clearAsked();
    /** The editor over a cell closed */
    void editingDone();

protected:
    QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override;
    void keyPressEvent(QKeyEvent *event) override;

protected slots:
    void closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hint) override;
};

/**
 * Window ▸ Crew Calls… (the owner, 2026-12-28: "we should have a window or
 * menu item for calls if we're gonna manage them .. having that buried in the
 * cue stack makes it really hard to find"): every crew call of a cue list in
 * one table (docs/design/CREW_CALLS.md), a row per call -- cue, name,
 * station, standby words, GO words -- in the list's order under its songs,
 * typed in place. A cue with no call has a row too, to give it one.
 *
 * Picking a station leaves that station's calls: then every cue's row takes
 * its words straight away. What a machine moved by a person calls by itself
 * shows with them and can't be typed over.
 *
 * Each edit is one undo step (ShowTreeController::setCueCall()). A new call
 * is only here until it has words. In Operate it only shows. Not modal, one
 * per window; the cue page's Calls… opens it at that cue.
 */
class QLC_UI_EXPORT CrewCallsWindow final : public QDialog
{
    Q_OBJECT

public:
    enum Column { ColCue = 0, ColName, ColStation, ColStandby, ColGo, ColumnCount };

    explicit CrewCallsWindow(Doc *doc, QWidget *parent = nullptr);
    ~CrewCallsWindow() override;

    /** Show the window (one; raised when it is open already), at @p cueId's
     *  first call when given. */
    static CrewCallsWindow *open(Doc *doc, QWidget *parent, quint32 cueId = ShowTree::invalidId());

    /** "House, Fly rail" for a cue's calls; "none" for none */
    static QString summary(Doc *doc, quint32 cueId);

    /** Go to @p cueId: its list, with a filter that hides it let go */
    void showCue(quint32 cueId);

    /** What a row is */
    enum RowKind
    {
        Song,       //!< a song's heading
        Call,       //!< a call typed on the cue, or one still without words
        Made,       //!< what a machine moved by a person calls by itself
        NoCall      //!< a cue nobody is called for
    };
    struct Row
    {
        RowKind kind = Song;
        quint32 cue = ShowTree::invalidId();    //!< a song: its first cue
        quint32 station = 0;
        /** Made: the machine */
        quint32 fixture = ShowTree::invalidId();
        bool first = true;                      //!< the cue's first row (it says the cue)
        QString number;                         //!< a song: its title
        QString name;
        QString standby;
        QString go;
        bool skipped = false;

        /** The same row, whatever it says now */
        bool sameAs(const Row &o) const
        { return kind == o.kind && cue == o.cue && station == o.station && fixture == o.fixture && first == o.first; }
    };
    const QList<Row> &rows() const { return m_rows; }
    CrewCallsTable *table() const { return m_table; }

    /** The list shown (invalid: the show has none) */
    quint32 listId() const { return m_list; }
    void setListId(quint32 listId);
    /** The station whose calls are shown (0: everyone's) */
    quint32 station() const;
    void setStation(quint32 station);

    /** Give @p cues a call for @p station (without words until they are
     *  typed) and put the cursor in the first */
    void addCall(const QList<quint32> &cues, quint32 station, int column = ColStandby);
    /** Take the selected calls off their cues, as one undo step */
    void removeSelected();

public slots:
    /** Show what the show says now */
    void refresh();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    /** A call with no words yet: the show keeps none, so it is only here */
    struct Draft
    {
        quint32 cue;
        quint32 station;
        bool operator==(const Draft &o) const { return cue == o.cue && station == o.station; }
    };

    void queueRefresh();
    void fillLists();
    void fillStations();
    QList<Row> rowsNow();
    void writeRow(int r);
    void updateNotice();
    void updateButtons();
    void slotItemChanged(QTableWidgetItem *item);
    void slotOpened(int row, int column);
    /** The stations as a menu at the cell: a new call's, or call @p row's */
    void askStation(int row, int column);
    void changeStation(const Row &row, quint32 station);
    /** The stations with no call on @p cue yet */
    QList<quint32> stationsLeft(quint32 cue) const;
    /** The cues of the selected rows (else the current one's) */
    QList<quint32> selectedCues() const;
    QList<int> selectedCalls() const;
    void clearSelectedWords();
    void openInTree(int row);
    int rowOf(quint32 cue, quint32 station) const;
    bool readOnly() const;

    Doc *m_doc;
    QLabel *m_listLabel;
    QComboBox *m_lists;
    QLabel *m_stationLabel;
    QComboBox *m_stations;
    QCheckBox *m_onlyWithCalls;
    QLabel *m_notice;
    CrewCallsTable *m_table;
    QLabel *m_summary;
    QToolButton *m_add;
    QMenu *m_addMenu;
    QPushButton *m_remove;
    QPushButton *m_crew;
    QPushButton *m_manager;

    quint32 m_list = ShowTree::invalidId();
    QList<Row> m_rows;
    QList<Draft> m_drafts;
    QTimer m_refresh;
    bool m_filling = false;
};

/** @} */

#endif
