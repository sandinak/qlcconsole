/*
  Q Light Controller Plus - qlcconsole
  surfacemap.h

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

#ifndef SURFACEMAP_H
#define SURFACEMAP_H

#include <QWidget>
#include <QHash>
#include <QList>
#include <QSet>
#include <QMap>
#include <QElapsedTimer>
#include <functional>

#include "surfacelayout.h"
#include "pageset.h"
#include "qlcui_export.h"

class QVBoxLayout;
class QLineEdit;
class QTableWidget;
class QMenu;
class QLabel;
class QTimer;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * One control surface drawn as it is (docs/design/CONTROL_SCOPES.md section
 * 3, Q311): each control of its SurfaceLayout where it sits on the board,
 * labelled with its job now, in one of four looks --
 *  - Desk: this computer's STOP, Grand Master, GO or Back (DeskRecord), the
 *    strongest look, the role's name on it;
 *  - Board: what the board's own overlay does (the PMJ's), locked;
 *  - Show: what this show gives it (ControlOwners::ownersOn(): a trigger, a
 *    hit by place, a Virtual Console input, the encoder bank, a speed
 *    master, the show's Grand Master or emergency stop); a trigger whose
 *    place is not live now (a hit armed only in another cue) dimmer, its
 *    place in the tooltip;
 *  - Page: in Design, what the board's surface page on now gives it
 *    (SurfacePages: "Pan fine", a colour fader in its colour, the page
 *    keys); a show job on it is named as kept from it until Operate;
 *  - Free.
 * Live: a control pressed or moved on the board lights here, a fader or a
 * knob with its value; each lamp shows what the app last sent the board
 * (InputOutputMap::lastFeedback()). Read only. GUI thread.
 */
class QLC_UI_EXPORT SurfaceMapView final : public QWidget
{
    Q_OBJECT

public:
    enum Group { Free, Desk, Board, Show, Page };
    Q_ENUM(Group)

    SurfaceMapView(Doc *doc, quint32 universe, const SurfaceLayout &layout, QWidget *parent = nullptr);

    /** The smallest cell (pixels per grid unit) the drawing is squeezed to;
     *  kMinCell unless set (Control ▸ Control Surfaces… lets it shrink so its
     *  pane never scrolls sideways). */
    void setMinCell(int cell);
    int minCell() const { return m_minCell; }
    quint32 universe() const { return m_universe; }
    Doc *doc() const { return m_doc; }
    /** Why @p channel's light is on or off now, in words (its tooltip's last line). */
    QString lampWords(quint32 channel, bool boardOwns, bool hasJob) const;
    /** A job's brief word in fewer letters, from a small hand-made table that
     *  any board's map uses where a key has no room for it ("Blackout" is
     *  "B.Out", "Timeline" "Tline"); the word itself when it has no entry. */
    static QString shortWord(const QString &word);
    static QString shortFace(const QString &face);
    static QString dropNumber(const QString &face);
    /** "Tempo" as "Tmp": each word's first letter and its consonants; for the key with no room for the
     *  word and no table entry (never a word cut mid-way). */
    static QString abbreviate(const QString &text);
    const SurfaceLayout &layout() const { return m_layout; }

    /* What each control shows (by any channel it hears); for the tests. */
    Group group(quint32 channel) const;
    /** "GO", "Scene: Warm", "" (free) */
    QString jobText(quint32 channel) const;
    QString toolTipFor(quint32 channel) const;
    /** The desk role key on it ("go"), shown in the role's look; empty: none. */
    QString role(quint32 channel) const;
    /** Where its job is kept (board Q432): "this computer" (a desk role or
     *  console job, in every show), "this show" (the show's file), or empty
     *  (free, the board's own, a page's). */
    QString kept(quint32 channel) const;
    /** A show job whose place is not live now (drawn dimmer). */
    bool isDim(quint32 channel) const;
    /** Pressed or moved in the last moments. */
    bool isHighlighted(quint32 channel) const;
    /** Whether a control of the drawing hears profile channel @p channel. */
    bool knows(quint32 channel) const { return cellIndex(channel & 0xFFFF) >= 0; }
    /** The last value the board sent (0..255); -1: none yet. */
    int value(quint32 channel) const;
    /** The words drawn on the control: its job, else its name ("Fader 1"),
     *  never its value. */
    QString drawnWords(quint32 channel) const;
    /** The words painted on the control (a mixer board's brief ones:
     *  "Front", "Sub GO", "Mute 1"), as the last paint drew them. */
    QString paintedLabel(quint32 channel) const;
    /** Where a key's two-line words were drawn when they stand over its
     *  edges (a small key's "Shift+ / STOP"); empty when they fit on it. */
    QRectF spilledRect(quint32 channel) const { return m_spilled.value(channel); }
    /** What was last drawn small under the key on @a channel as the board's
     *  own second job ("sub"): empty when it has none or did not fit. */
    QString paintedSub(quint32 channel) const { return m_subPainted.value(channel); }
    /** The controls whose words the last paint had to cut (an ellipsis, or
     *  wider than the control at the smallest font): none on a board drawn
     *  to be read. For the tests. */
    QSet<quint32> elidedLabels() const { return m_elided; }
    /** A fader's value, drawn small under its slot ("75 %"); empty: none yet. */
    QString valueText(quint32 channel) const;
    /** The last value the app sent its light (0..255); -1: none. */
    int lamp(quint32 channel) const;
    /** The control's rectangle on the widget now. */
    QRect cellRect(quint32 channel) const;
    /** A label of the active surface page (the surface pages design), in
     *  place of a free control's own name; empty clears it. */
    void setPageLabels(const QHash<quint32, QString> &labels);
    /** The colour a page control is drawn in (a colour fader's); invalid:
     *  the page's own. For the tests. */
    QColor pageColour(quint32 channel) const;
    /** Pixels per grid unit now. */
    double scale() const;

    /** One line of the control table (Q354): what a control is and does
     *  now. */
    struct Row
    {
        quint32 channel = 0;
        QString control;    //!< its name on the board ("Clip 1-1")
        QString page;       //!< the surface page that gives it a job; empty: every page
        QString job;        //!< "GO", "Scene: Warm"; empty: free
        QString lamp;       //!< "On", "Off"; empty: no light
        QString picksUp;    //!< "Yes": it waits to reach the value before it moves it
        QString kept;       //!< "this computer", "this show"; empty: neither (Q432)
        Group group = Free;
    };
    QList<Row> rows() const;
    /** What a person calls @p channel's key: what the board prints on it,
     *  numbered when several in its row print the same ("SEL 3"). */
    QString keyName(quint32 channel) const;

    /** The board's page set now (invalid: none): the key label sheets go page by page. */
    PageSet pageSet() const;
    /** What the control does apart from the page on now (the desk's, the
     *  board's or the show's job); empty when the page gives it its job. */
    QString jobTextNoPage(quint32 channel) const;
    /** The few words of jobTextNoPage() a mixer board's drawing has room for
     *  ("Sub GO", "Shift+Fade"), a printed strip's; empty: none shorter. */
    QString briefTextNoPage(quint32 channel) const;
    /** The control the table and the drawing both have selected (-1: none). */
    qint64 selected() const { return m_selected; }
    void setSelected(qint64 channel);
    /** The control's own channel under widget point @p pos; -1: none. */
    qint64 controlAt(const QPoint &pos) const;

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    /** The smallest and largest grid unit drawn (px): below the smallest
     *  the map asks for its width and its page scrolls, never clipped. */
    static constexpr int kMinCell = 40;
    int m_minCell = kMinCell;
    static constexpr int kMaxCell = 100;

public slots:
    /** Read every control's job again. */
    void refresh();
    /** A value from the board (InputOutputMap::inputValueChanged). */
    void noteInput(quint32 universe, quint32 channel, uchar value);
    /** A value sent to the board's light (InputOutputMap::feedbackSent). */
    void noteLamp(quint32 universe, quint32 channel, uchar value);
    /** A value sent to a motor fader (feedback, as sent): its cap is drawn there. */
    void noteMotor(quint32 universe, quint32 channel, uchar value);
    /** A mixer board's level meters now (BoardTransport::meterLevels():
     *  strip by strip, 0-255, -1 nothing on it; empty: the board shows
     *  none): lit on the board's printed meters, left to right, as the
     *  board lights its own. */
    void setMeterLevels(const QList<int> &levels);

public:
    /** How many of strip @p strip's meter LEDs are drawn lit now (0: dark).
     *  Never the top, red one: a light at full is no overload. */
    int meterLit(int strip) const;
    /** The LEDs a meter of @p segments lights for @p level (0-255), as the
     *  board does from the Mackie value (BoardTransport::mcuMeterValue()). */
    static int litSegments(int level, int segments);

signals:
    /** A control was clicked (its own channel), at @p globalPos. */
    void controlClicked(quint32 channel, const QPoint &globalPos);
    /** A control was right-clicked or double-clicked: its jobs. */
    void menuRequested(quint32 channel, const QPoint &globalPos);
    /** The selection moved (-1: none): the table follows. */
    void selectionChanged(qint64 channel);
    /** The jobs were read again: the table follows. */
    void refreshed();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool event(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    QString wordsOf(int i) const;
    QString valueTextOf(int i) const;

private:
    struct Cell
    {
        Group group = Free;
        QString role;
        QString job;
        QString tip;
        /** The few words the drawing has room for (a mixer board's); empty: job. */
        QString brief;
        bool dim = false;
        QColor colour;      //!< a page's colour control: its colour
        QString kept;       //!< "this computer" / "this show" (Q432)
        int value = -1;
        int lamp = -1;
        qint64 movedAt = -1;
    };
    int cellIndex(quint32 channel) const { return m_layout.indexOf(channel); }
    /** A STOP that asks for Shift or its chord: said in @p cell's job and @p lines. */
    void sayStopGuard(const SurfaceLayout::Control &c, Cell &cell, QStringList &lines) const;
    /** Control @p i painted again, with what a fader draws past its travel. */
    void updateControl(int i);
    /** Whether cell @p i is a key held down now (its last value not 0). */
    bool isHeld(int i) const;
    QRectF toWidget(const QRectF &grid) const;
    QPointF origin() const;
    void paintCell(QPainter &p, int i);
    void paintPrinted(QPainter &p);
    void paintKeyName(QPainter &p, const SurfaceLayout::Control &c, const QString &words, bool hasJob);
    void paintSub(QPainter &p, const SurfaceLayout::Control &c, const QRectF &r);
    /** Free board beside a key (right of it, else under it) that holds \a need, clear of every other control. */
    QRectF freeBeside(const SurfaceLayout::Control &c, const QRectF &r, const QSizeF &need) const;

private:
    Doc *m_doc;
    quint32 m_universe;
    SurfaceLayout m_layout;
    QList<Cell> m_cells;
    QHash<quint32, QString> m_pageLabels;
    /** A mixer board (BoardTransport): brief words, a fader shows only its job. */
    bool m_stripBoard = false;
    mutable QSet<quint32> m_elided;
    mutable QHash<quint32, QString> m_painted;
    mutable QHash<quint32, QRectF> m_spilled;
    mutable QHash<quint32, QString> m_subPainted;
    void markCut(quint32 channel, const QString &shown, const QString &words, const QFont &font, double width) const;
    qint64 m_selected = -1;
    QList<int> m_meterLevels;   ///< setMeterLevels()
    /** The printed meters' indices in m_layout.printed(), left to right: strip 1's first. */
    QList<int> meterOrder() const;
    QElapsedTimer m_clock;
    QTimer *m_fade;
};

/**
 * The control table beside a map (Q354): one row per control -- Control,
 * Page, Job, Lamp, Picks up -- the Connections table's look: click a heading
 * to sort, type in the filter to narrow. A selected row is the control lit
 * on the drawing, and a control clicked on the drawing is the selected row.
 */
class QLC_UI_EXPORT SurfaceControlTable final : public QWidget
{
    Q_OBJECT

public:
    explicit SurfaceControlTable(SurfaceMapView *view, QWidget *parent = nullptr);

    QTableWidget *table() const { return m_table; }
    QLineEdit *filterBox() const { return m_filter; }
    /** The columns: Control, Page, Job, Lamp, Picks up, Kept (this computer /
     *  this show: board Q432). */
    static QStringList columns();
    /** Rows shown (after the filter). */
    int visibleRows() const;
    /** The row (as drawn now, after a sort) of @p channel; -1: none or filtered out. */
    int rowOfChannel(quint32 channel) const;
    /** Text of row @p row, column @p col, as shown. */
    QString text(int row, int col) const;
    void setFilter(const QString &text) { m_filterText = text; applyFilter(); }

private slots:
    void rebuild();
    void applyFilter();
    void rowSelected();
    void selectionFromMap(qint64 channel);

private:
    SurfaceMapView *m_view;
    QTableWidget *m_table;
    QLineEdit *m_filter;
    QString m_filterText;
    bool m_syncing = false;
    bool m_sorted = false;
};

/**
 * The hub's surface maps (Connections ▸ Control surfaces, Q311): for each
 * universe whose input is a surface with a layout, its name, the legend,
 * where GO, Back, STOP and the Grand Master are on it ("GO is PLAY") with
 * Set Up… for a role it lacks, and its SurfaceMapView. A surface patched
 * without a layout says so in one line: its jobs stay in the hub's rows.
 */
class QLC_UI_EXPORT SurfaceMaps final : public QWidget
{
    Q_OBJECT

public:
    explicit SurfaceMaps(Doc *doc, QWidget *parent = nullptr);

    /** The drawn boards, in universe order. */
    QList<SurfaceMapView *> views() const { return m_views.values(); }
    SurfaceMapView *view(quint32 universe) const { return m_views.value(universe); }
    /** "GO is PLAY · Back is RECORD · ..." for @p universe's board. */
    QString roleLine(quint32 universe) const;
    /** The board's header line: its name, universe and, for a mixer board
     *  (BoardTransport), its mode and strips ("Cues · 1-8"), live. */
    QString titleText(quint32 universe) const;
    /** "Pages: Build · on now: Move (Pan, Sends pick the page)" of
     *  @p universe's board; empty when it has no page set. */
    QString pageLine(quint32 universe) const;
    /** The line over @p universe's drawing: how to use it, or what the board
     *  last sent that no control of the drawing hears (bench 9.11, the P1-M:
     *  a press that lights nothing is named, not silent). */
    QString heardLine(quint32 universe) const;
    /** The offer of the show's own page set; empty when none. */
    QString offerLine(quint32 universe) const;
    /** Export @p universe's page set to @p path / import one (the Export…
     *  and Import… buttons, without their file dialogs: the tests). An
     *  import that passes is chosen for the board. False: @p error says why. */
    bool exportPageSet(quint32 universe, const QString &path, QString *error = nullptr) const;
    bool importPageSet(quint32 universe, const QString &path, QString *error = nullptr);
    /** The lines of surfaces patched with no layout. */
    QStringList fallbackLines() const;
    /** The control table of @p universe's board. */
    SurfaceControlTable *table(quint32 universe) const { return m_tables.value(universe); }

    /** The jobs a click on @p universe's control @p channel offers, as the
     *  menu lists them (Q355): key, text. A button: GO, Back, STOP (this
     *  computer's desk), the board jobs (Sub GO, Next / Previous song, Jump
     *  to cue N, Flash group N, Tap N, Blind, Edit Live: Store, and with
     *  Shift Blackout, Fade and stop and Clear the selection), Page ◀, Page ▶
     *  and one key per page; a fader: the Grand Master, a group's level,
     *  the effects' speed and size; each with "other" (Assign to Control…)
     *  and "none" (No job). A knob or encoder turns what the page says, so
     *  offers only those two. A job with an N lists its choices in a
     *  submenu (@a group). */
    struct Job
    {
        /** "go", "back", "stop", "gm", "page-prev", "page-next", "page:2",
         *  "subgo", "song-next", "song-prev", "cue:<cue id>", "flash:<group
         *  id>", "tap:<master>", "blind", "store", "blackout",
         *  "fadestop:<seconds>", "clear", "level:<group id>",
         *  "speed:<master>", "size", "spotter:<id>" (Spotter status of the spotter with that id),
         *  "other", "none" */
        QString key;
        QString text;
        bool checked = false;   //!< it is the control's job now
        bool enabled = true;
        /** The submenu it is listed in (empty: the menu itself). */
        QString group;
    };
    QList<Job> jobsFor(quint32 universe, quint32 channel) const;
    /** Give the control that job (the menu's click). Same models as the
     *  desk (GO, Back, STOP, GM: this computer's, DeskRecord) and the
     *  board's page keys (SurfacePages); kept as they keep it; one step of
     *  Undo. False: refused, and @p why says it (the PIN, a wrong kind of
     *  control). */
    bool applyJob(quint32 universe, quint32 channel, const QString &key, QString *why = nullptr);
    /** "Put the spotters on this board" (hazard workflow H4): a Spotter
     *  status job for each of the show's spotters on this board's free
     *  pads (ControlMap::putSpottersOn()), one step of Undo. It works in
     *  Operate (the PIN asked when the show has one) and is lamp-only: it
     *  never fires anything. @p summary says which pads, or why not
     *  (no spotters, no room). */
    bool putSpotters(quint32 universe, QString *summary = nullptr);
    /** The popover itself, at @p globalPos (not shown); for the tests. */
    QMenu *jobMenu(quint32 universe, quint32 channel);
    /** What Undo would take back; empty: nothing. */
    QString undoText() const { return m_undo.text; }
    bool undoLast();
    /** How the PIN is asked (the show's, once, for one change): the UI's
     *  dialog by default, a test's own otherwise. */
    using PinAsker = bool (*)(QWidget *, const QString &);
    static void setPinAsker(PinAsker asker);

    /** Every universe whose input is a surface with a layout. */
    static QList<quint32> surfaceUniverses(Doc *doc);

public slots:
    /** Build again (a patch, a profile, a load). */
    void rebuild();
    /** Read every map's jobs again. */
    void refresh();
    /** Scroll to @p universe's map (the footer's chip). */
    void showMap(quint32 universe);
    /** The footer chip's click: that board's map alone (the others hidden,
     *  an "All Boards" button to bring them back); the filter ends when the
     *  page is left. Connections ▸ Control surfaces lists every board. */
    void showOnly(quint32 universe);
    /** The universe shown alone; invalidUniverse() while every board is. */
    quint32 onlyUniverse() const { return m_only; }
    void showAll();
    bool isBoardShown(quint32 universe) const;
    /** Control ▸ Control Surfaces… picks the board in its own list: the map
     *  shows that board alone, with no "All Boards" button, and leaving the
     *  tab does not end the filter. Off by default (the footer's old click). */
    void setBoardPicker(bool on);
    /** Where a board's settings go in that window: the ones saved with the
     *  show, and the ones only this computer has (the Options tab's two
     *  groups). The block is then the Keys tab: Use as, the drawing, the
     *  colours. The window owns the layouts and outlives this. */
    void setOptionHosts(QVBoxLayout *show, QVBoxLayout *computer);
    /** The jobs of @p channel on @p universe's board, at @p globalPos. */
    void openJobMenu(quint32 universe, quint32 channel, const QPoint &globalPos);
    /** Show @p universe's map alone (as showOnly()); false when this board
     *  has no drawing, and nothing changed. */
    bool showBoard(quint32 universe);

signals:
    /** Set Up GO… (a DeskRecord::Role): the desk's own Learn. */
    void deskLearnRequested(int role);
    /** Set Up… in a board's options: its controller setup. */
    void controllerSetupRequested(quint32 universe);
    /** Lamp Test… in a board's options (a board that has one). */
    void lampTestRequested(quint32 universe);
    /** Open @p universe's Board Log. */
    void boardLogRequested(quint32 universe);
    /** Every view was made again (view() is another object). */
    void rebuilt();

protected:
    void hideEvent(QHideEvent *event) override;

private:
    void applyFilter();
    QWidget *buildBlock(quint32 universe, const SurfaceLayout &layout);
    void addPagesRow(QVBoxLayout *v, QWidget *block, quint32 universe);
    void buildPicked(QVBoxLayout *v, QWidget *block, quint32 universe, const SurfaceLayout &layout);
    void addLegend(QVBoxLayout *v, QWidget *block, quint32 universe);
    void addUseAs(class FlowLayout *h, QWidget *block, quint32 universe);
    void addSetUpAndLog(class FlowLayout *h, QWidget *block, quint32 universe, bool isHere);
    void addShiftGuards(class FlowLayout *h, QWidget *block, quint32 universe, const SurfaceLayout &layout);
    void addSpotters(class FlowLayout *h, QWidget *block, quint32 universe);
    void connectLabels(class QPushButton *labels, SurfaceMapView *mv, QWidget *block);
    void addOptionsRow(QVBoxLayout *v, QWidget *block, quint32 universe, const SurfaceLayout &layout);
    /** The pages row's words and the offer, as they are now. */
    void refreshPages();

private:
    Doc *m_doc;
    QVBoxLayout *m_box;
    QMap<quint32, SurfaceMapView *> m_views;
    QMap<quint32, QLabel *> m_roleLines;
    QMap<quint32, QLabel *> m_titles;
    void updateTitle(quint32 universe);
    QMap<quint32, QLabel *> m_pageLines;
    QMap<quint32, QLabel *> m_heardLines;
    QMap<quint32, QWidget *> m_offers;
    QMap<quint32, class QComboBox *> m_setBoxes;
    QMap<quint32, QPair<class QCheckBox *, class QCheckBox *>> m_guardBoxes;
    QMap<quint32, QWidget *> m_blocks;
    QVBoxLayout *m_showHost = nullptr;
    QVBoxLayout *m_computerHost = nullptr;
    QMap<quint32, QWidget *> m_showOptions;
    QMap<quint32, QWidget *> m_computerOptions;
    QMap<quint32, SurfaceControlTable *> m_tables;
    struct Undo
    {
        QString text;
        std::function<void()> undo;
    } m_undo;
    bool unlocked(const QString &why);
    void showJobMenu(quint32 universe, quint32 channel, const QPoint &globalPos);
    QList<QWidget *> m_parts;
    QStringList m_fallback;
    bool m_rebuildQueued = false;
    /** rebuild() waits for what is open on one of the drawings to be shut. */
    bool m_rebuildWaits = false;
    /** A window, question or menu opened from one of the boards' drawings. */
    bool hasSomethingOpen() const;
    quint32 m_only = 0xFFFFFFFF;
    bool m_picker = false;
    QMap<quint32, class QPushButton *> m_allButtons;
};

/** @} */

#endif
