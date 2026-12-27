/*
  Q Light Controller Plus - qlcconsole
  surfacekeylabels.h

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

#ifndef SURFACEKEYLABELS_H
#define SURFACEKEYLABELS_H

#include <QDialog>
#include <QImage>
#include <QList>
#include <QPair>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include <functional>

#include "qlcui_export.h"

class QPagedPaintDevice;
class QComboBox;
class QCheckBox;
class QLabel;
class QPrinter;
class SurfaceMapView;
class SurfaceLayout;
class PageSet;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Keycap labels (Q357): what each key of a board does, on paper cut to the
 * key. A sheet is a PDF with a cut-out square at the board's real key size
 * for each key, the job in it, one set per surface page; or one label per
 * key on tape (12, 18 or 24 mm TZe) at the Brother P-touch CUBE's 180 dpi,
 * written as a PDF or PNGs (that carry their real size), or printed: on a
 * Mac straight to a PT-P710BT over USB (PTouch: Brother has no Mac printer
 * driver), else through the system's print dialog.
 *
 * A key's size is its drawing's size times the layout's "unitMm"
 * (SurfaceLayout::unitMm(), measured off the published size: check it with
 * a rule before cutting). A control that is not a button or a pad has no
 * label.
 */
class QLC_UI_EXPORT SurfaceKeyLabels
{
public:
    /** The paper of a sheet. */
    enum Paper { A4, Letter };
    /** How a label is made (what the pad or key is):
     *  OnTop: paper or vinyl cut to the key, opaque ink (a frosted pad's colour
     *  still shows round it; the LPD8's solid pads take it as it is);
     *  ClearInk: ink only, for clear film or clear tape on a backlit pad or
     *  cap: crop marks, no box, the legend centred on the light;
     *  FullCover: an opaque cover the size of the whole cap, that hides the
     *  maker's legend (a pre-labelled key, a cap to be replaced).
     *  Auto: the board's own default (defaultCover()). */
    enum Cover { Auto, OnTop, ClearInk, FullCover };

    /** US and Canada: Letter, anywhere else A4. */
    static Paper paperForLocale();

    struct Options
    {
        Paper paper = paperForLocale();
        Cover cover = Auto;
        bool strips = true;     //!< a strip for each row of faders
        bool card = true;       //!< a legend card for each page
    };

    struct Key
    {
        quint32 channel = 0;
        QString face;       //!< what the board prints on it
        QString text;       //!< what the label says; empty: the face, grey
        QString brief;      //!< the few words of it the map draws ("Sub GO"); empty: none shorter
        QSizeF mm;          //!< the real key (the label's cut)
        QSizeF cover;       //!< the whole cap, for a full cover; the key's when not given
        QSizeF pitch;       //!< one key's start to the next, across and down; empty: not given
        bool screen = false; //!< a key on a touch screen: it takes no tape
        QPointF at;         //!< the drawing's centre, grid units (the grid a sheet keeps)
        int group = -1;     //!< the layout's size rule it came from (a sheet keeps a group's grid)
    };
    /** A strip of tape over a row of the names printed on the board
     *  (SurfaceLayout::labelStrips()): from the first key of the row whose
     *  job is not its printed name to the last, a cell a key at the board's
     *  spacing. A key between them prints its job, its name when the two
     *  agree, nothing when it has no job. */
    struct Strip
    {
        QString name;               //!< the board's name for the row ("F1 to F8")
        QString page;               //!< the surface page it is of
        QList<Key> keys;            //!< the keys it covers, left to right
        QList<double> centresMm;    //!< each key's centre from the strip's left end
        double lengthMm = 0;
        double pitchMm = 0;         //!< one key's centre to the next
        double bandMm = 0;          //!< the printed names' height; 0: not measured
        bool measured = false;      //!< the spacing was measured on the board, not taken off the drawing
        QString place;              //!< "above" or "below" the keys; empty: over the names beside them
        int tapeMm = 0;             //!< the tape its row takes (keys.json "tapeMm"); 0: the one chosen
        /** The key above each (keys.json "upper"): a second line, ▲ its words
         *  over ▼ this row's; empty: one line. A key with none has an empty face. */
        QList<Key> upper;
        bool twoLines() const { return !upper.isEmpty(); }
    };
    /** One control as the legend card draws it. */
    struct Cell
    {
        QRectF rect;        //!< grid units
        int kind = 0;       //!< SurfaceLayout::Kind
        QString face;
        QString text;
    };
    /** The keys of one surface page (or "Now" for a board with none). */
    struct Page
    {
        QString name;
        QList<Key> keys;
        // The board, for the strips and the card.
        QString board;
        QSizeF size;                //!< grid units
        double unitMm = 0;
        int surface = 0;            //!< SurfaceLayout::KeySurface
        QList<Cell> cells;
        QList<QPair<QString, QRectF> > sections;
        QList<Strip> strips;        //!< only the rows that need one (stripNeeded())
    };

    /** A cut on a printed page: the key, a fader strip (with its @a parts). */
    struct Cut
    {
        QRectF mm;          //!< on the page, inside its margins
        QString text;       //!< what it says (the face when the job is empty)
        bool grey = false;  //!< the face, no job
        QList<Cut> parts;   //!< a strip's fader cells
        bool strip = false;
        double room = 5;    //!< free paper round it, millimetres: crop marks are kept inside it
    };
    /** One page of the PDF. */
    struct OutPage
    {
        enum Kind { Labels, Legend };
        Kind kind = Labels;
        QString set;        //!< the surface page it is of
        QList<Cut> cuts;
        double scale = 0;   //!< Legend: millimetres a grid unit is drawn
        bool trueSize = false;
    };

    /** The paper's size, millimetres (inside no margin). */
    static QSizeF paperMm(Paper paper);
    /** The margin all round, millimetres. */
    static double marginMm() { return 10; }
    /** The words of a legend, in lines, fitted to a box @p boxMm (millimetres) at
     *  no more than @p maxMm high: a printed label never ends in an ellipsis.
     *  In this order: the whole text on one line shrunk to the printable minimum
     *  (6 pt); on two lines, broken at a space or a hyphen; its words
     *  abbreviated (Down = Dn, Load = Ld ...), again on one line and on two;
     *  and last the abbreviation cut to the letters that fit. @p usedMm is
     *  the size it was fitted at (the text's height). */
    static QStringList fitLegend(const QString &text, const QSizeF &boxMm, double maxMm, double *usedMm = nullptr);
    /** The box a key's (or a strip cell's) legend gets inside its cut. */
    static QSizeF legendBoxMm(const QRectF &cutMm, bool stripCell);
    /** The box a control's legend gets on the card (@p scale: millimetres a grid unit). */
    static QSizeF cardBoxMm(const Cell &cell, double scale);
    /** The shortest words a legend may be made of (the card's and the cuts'). */
    static QString abbreviated(const QString &text);

    /** What a board's labels are made as, by default; the ones offered. */
    static Cover defaultCover(int surface);
    static QList<Cover> coversFor(int surface);
    static QString coverName(Cover cover);

    /** The pages of @p view's board: every key with its job on that page
     *  (the page's own label, else what the desk or the show gives it now). */
    static QList<Page> pages(const SurfaceMapView *view);
    /** The same for any layout and page set; @p jobText gives a channel's
     *  job when the page has none of its own. */
    static QList<Page> pagesOf(const SurfaceLayout &layout, const PageSet &set,
                               const std::function<QString(quint32)> &jobText,
                               const std::function<QString(quint32)> &briefText = nullptr);

    /** What the PDF holds, page by page: for each surface page its key
     *  cuts (laid out at the board's real pitch where it is known) and
     *  fader strips on as many pages as they take, then its legend card. */
    static QList<OutPage> plan(const QList<Page> &pages, const Options &options);

    /** A sheet: a cut-out per key, strips, a card per page, on Letter or A4.
     *  False, with @p error, when it can't be written or the board's key
     *  size is not known. */
    static bool writeSheet(const QString &path, const QString &title, const QList<Page> &pages,
                           QString *error = nullptr);
    static bool writeSheet(const QString &path, const QString &title, const QList<Page> &pages,
                           const Options &options, QString *error = nullptr);

    /** The same, drawn on @p device (a QPdfWriter, or a printer on the paper). */
    static bool paintSheet(QPagedPaintDevice *device, const QString &title, const QList<Page> &pages,
                           QString *error = nullptr);
    static bool paintSheet(QPagedPaintDevice *device, const QString &title, const QList<Page> &pages,
                           const Options &options, QString *error = nullptr);
    /** One page of a plan, as a picture @p pxPerMm dense (the dialog's preview). */
    static QImage previewPage(const QString &title, const QList<Page> &pages, const Options &options,
                              int outPage, double pxPerMm);

    /** The tape widths there are, in millimetres. */
    static QList<int> tapeWidths();
    /** What a tape prints across it (a 12 mm TZe prints 9 mm, 18 mm 12, 24 mm 18). */
    static double printableMm(int tapeMm);
    /** The Brother P-touch CUBE's resolution. */
    static constexpr int kTapeDpi = 180;
    /** One label on tape: as long as the key, @p tapeMm's printable width
     *  high, @p kTapeDpi, black on white. */
    static QImage tapeLabel(const Key &key, int tapeMm);
    /** The label's length on the tape, mm (the key's, and at least 8). */
    static double tapeLengthMm(const Key &key);
    /** True when @p key's job is not the name printed on it: a key with no
     *  job, or one whose job is its name (any case, any punctuation), needs no label. */
    static bool needsLabel(const Key &key);
    /** What a strip says over @p key: its job in the map's few words (its
     *  whole words when there are none shorter), nothing when it has none. */
    static QString stripText(const Key &key);
    /** The strips of @p pages, the same strip of two pages once. */
    static QList<Strip> stripsOf(const QList<Page> &pages);
    /** The tape @p strip is printed on: its row's own (a narrow gap's 9 mm), else @p chosenMm. */
    static int tapeFor(const Strip &strip, int chosenMm);
    /** @p strips by the tape each takes, @p chosenMm's first, so a print is one tape swap a width. */
    static QList<QPair<int, QList<Strip>>> byTape(const QList<Strip> &strips, int chosenMm);
    /** Which tape to load for which rows ("Load 12 mm tape: F1 to F8, MIDI to USER. Then 9 mm: SAVE to ENTER."). */
    static QString loadLine(const QList<Strip> &strips, int chosenMm);
    /** Where the strips of a board with its names on the keys go ("Stick these
     *  just above their keys: S 1 to S 8."); empty when they go over names
     *  printed beside the keys. */
    static QString placeLine(const QList<Strip> &strips);
    /** What each strip says, by row ("F1 to F8" -> its keys' words), to tell a reprint by. */
    static QHash<QString, QStringList> stripWords(const QList<Strip> &strips);
    /** One strip on tape: as long as the row, @p tapeMm's printable width
     *  high, @p kTapeDpi, black on white, a cut line at each end and a tick
     *  between keys at the edges. */
    static QImage stripLabel(const Strip &strip, int tapeMm);
    /** Strips a PDF page each, to a PDF or a printer set up with setUpStripPrinter(). */
    static bool paintStrips(QPagedPaintDevice *device, const QList<Strip> &strips, int tapeMm,
                            QString *error = nullptr);
    static bool writeStripPdf(const QString &path, const QList<Strip> &strips, int tapeMm, QString *error = nullptr);
    /** A PNG a strip in @p dir, named by the board's row ("F1_to_F8-tape12.png"). The paths made. */
    static QStringList writeStripPngs(const QString &dir, const QList<Strip> &strips, int tapeMm,
                                      QString *error = nullptr);
    static void setUpStripPrinter(QPrinter *printer, const QList<Strip> &strips, int tapeMm);
    /** One tape label a PDF page, to a PDF or a printer set up with the
     *  tape's page (setUpPrinter()). */
    static bool paintTape(QPagedPaintDevice *device, const QList<Key> &keys, int tapeMm,
                          QString *error = nullptr);
    static bool writeTapePdf(const QString &path, const QList<Key> &keys, int tapeMm, QString *error = nullptr);
    /** A PNG a label in @p dir, named by page and face. The paths made. */
    static QStringList writeTapePngs(const QString &dir, const QList<Key> &keys, int tapeMm,
                                     QString *error = nullptr);
    /** The printer set to the tape: its page the longest label by the
     *  tape's width, full page, the Brother when one is installed. */
    static void setUpPrinter(QPrinter *printer, const QList<Key> &keys, int tapeMm);
};

/**
 * Print Key Labels… on a map: the sheet or the tape, the page, the sizes
 * (in Settings ▸ Units), Save PDF…, Save PNGs… and Print…
 */
class QLC_UI_EXPORT SurfaceKeyLabelsDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit SurfaceKeyLabelsDialog(const SurfaceMapView *view, QWidget *parent = nullptr);

    /** 0: the sheet; 12, 18, 24: tape of that width. */
    int tapeMm() const;
    void setTapeMm(int mm);
    /** On tape: a strip over each row of printed names that needs one
     *  (the default when the board has any), else one label a key. */
    bool rowStrips() const;
    void setRowStrips(bool on);
    /** The strips that would be made, of the page chosen (every page's, once),
     *  the rows of one tape together (SurfaceKeyLabels::byTape()). */
    QList<SurfaceKeyLabels::Strip> strips() const;
    /** Only these rows (a reprint of the ones whose keys changed); empty: every row. */
    void setOnlyRows(const QStringList &rows);
    /** Which tape to load for which rows (SurfaceKeyLabels::loadLine()). */
    QString loadLine() const;
    /** The keys that would be labelled, of the page chosen (all pages for a sheet). */
    QList<SurfaceKeyLabels::Key> keys() const;
    /** The words the dialog says of the sizes ("Keys: 14 mm x 13 mm ..."). */
    QString sizeLine() const;
    /** What the PDF is made as: the paper, the label type, strips and card. */
    SurfaceKeyLabels::Options options() const;
    void setPaper(SurfaceKeyLabels::Paper paper);
    void setCover(SurfaceKeyLabels::Cover cover);
    /** The label types this board offers (its stock). */
    QList<SurfaceKeyLabels::Cover> covers() const;
    /** What the board's labels are stuck on, in words, and the tape to buy. */
    QString stockLine() const;
    /** The labels on tape as they print, one a label (none for a sheet). */
    QList<QImage> tapePictures() const;
    bool savePdf(const QString &path, QString *error = nullptr) const;
    bool savePngs(const QString &dir, QStringList *made = nullptr, QString *error = nullptr) const;

private slots:
    void update();
    void slotSavePdf();
    void slotSavePngs();
    void slotPrint();

private:
    /** The strips made: what they say kept on this computer (LabelStripOffer::notePrinted()). */
    void notePrinted() const;
    /** Print @p strips on @p printer, set up for their tape. */
    bool printStrips(QPrinter *printer, const QList<SurfaceKeyLabels::Strip> &strips, int mm, QString *error);
    /** Rows by the tape they take (SurfaceKeyLabels::byTape()). */
    using TapeGroups = QList<QPair<int, QList<SurfaceKeyLabels::Strip>>>;
    /** The first of @p groups straight to the P-touch, then the next once it
     *  is out, its tape asked for; one that fails is asked for again.
     *  @p before: how the one before went. */
    void pTouchStrips(const TapeGroups &groups, const QString &before = QString());
    /** @p groups through the system's print dialog, a job a tape. */
    void systemPrintStrips(const TapeGroups &groups);

    QList<SurfaceKeyLabels::Page> m_pages;
    QString m_title;
    QString m_profile;
    QString m_mode;
    QStringList m_onlyRows;
    QComboBox *m_stock;
    QComboBox *m_tapeKind;
    QLabel *m_tapeKindLabel;
    QComboBox *m_page;
    QComboBox *m_paper;
    QComboBox *m_cover;
    QCheckBox *m_strips;
    QCheckBox *m_card;
    QLabel *m_paperLabel;
    QLabel *m_coverLabel;
    QLabel *m_outputLabel;
    QLabel *m_stockLine;
    QLabel *m_sizes;
    QLabel *m_preview;
    QLabel *m_printStatus;
};

/**
 * The first time a board is set up on this computer whose keys do other
 * jobs here than the names printed beside them (its layout's label strips:
 * the X-Touch's F1 to F8): "Print label strips for the X-Touch?" Print
 * Label Strips… opens Print Key Labels on its strips; Not Now asks again
 * the next time the board is set up; Don't Ask Again remembers it, on this
 * computer. Not modal and it does not take the keyboard, so a board set up
 * mid-show never stops the show. Print Key Labels… on the board's map does
 * the same any time.
 */
class QLC_UI_EXPORT LabelStripOffer final : public QDialog
{
    Q_OBJECT

public:
    enum Answer { Pending, Print, NotNow, Never };

    /** The window for @p universe's board, shown, or nullptr when it is not
     *  due: the board's printed names all fit, or this computer was told
     *  not to ask, or it has printed them. */
    static LabelStripOffer *offer(Doc *doc, quint32 universe, const QString &profile, QWidget *parent);
    /** Asked for @p profile on this computer (no "Don't Ask Again" or print yet). */
    static bool due(const QString &profile);
    static QString settingKey(const QString &profile);
    /** Where what the printed strips say is kept (stripWords() by row, with the board's mode). */
    static QString wordsKey(const QString &profile);
    /** The board's mode its keys' words were read in ("" when it has none). */
    static QString modeOf(Doc *doc, quint32 universe);
    /** @p strips were printed (or saved): what they say, kept for this computer. */
    static void notePrinted(const QString &profile, const QString &mode, const QList<SurfaceKeyLabels::Strip> &strips);
    /** Since the strips were printed, the keys whose job changed, in words
     *  ("LATCH: Hazard arm, was Hazard hold"); @p rows gets the rows to print
     *  again. Rows read in another mode of the board are not compared. */
    static QStringList changes(const QString &profile, const QString &mode,
                               const QList<SurfaceKeyLabels::Strip> &now, QStringList *rows = nullptr);

    LabelStripOffer(Doc *doc, quint32 universe, const SurfaceLayout &layout, QWidget *parent = nullptr);

    /** The strips the board needs, of the rows whose spacing is known: a
     *  row not measured yet (keys.json "pitchMm") is never offered, only
     *  printed on request from Print Key Labels. */
    QList<SurfaceKeyLabels::Strip> strips() const;
    Answer answer() const { return m_answer; }
    const SurfaceMapView *view() const { return m_view; }
    /** A reprint: the strips were printed and these keys' jobs changed since (empty: the first offer). */
    QStringList changedKeys() const { return m_changed; }
    QStringList changedRows() const { return m_changedRows; }

public slots:
    /** Opens Print Key Labels on the strips (12 mm tape) and asks no more. */
    void print();
    void notNow();
    void never();

private:
    QString m_profile;
    SurfaceMapView *m_view;
    QStringList m_changed;
    QStringList m_changedRows;
    Answer m_answer = Pending;
};

/** @} */

#endif
