/*
  Q Light Controller Plus - Unit test
  keylabels_test.h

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

#ifndef KEYLABELS_TEST_H
#define KEYLABELS_TEST_H

#include <QObject>

/* Print Key Labels (S7 of docs/design/SURFACE_DEFAULTS.md): the PDF's page
   size, each key cut at the size measured off the board, a legend page for
   each page set, fader strips, and the label types of the board's surface. */
class KeyLabels_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Letter and A4: the PDF's media box, and one PDF page for each page of the plan. */
    void thePdfIsOnTheChosenPaper();
    /** The APC mini mk2, APC64 and APC40 mkII pads and the APC40's clip-stop row, cut at
     *  the measured size and laid out at the measured pitch (within half a millimetre). */
    void eachMeasuredPadIsCutAtItsRealSize();
    void theMiniSceneAndTrackKeysAreCutAt7mm();
    /** One legend page for each page set, after that set's labels. */
    void oneLegendPageForEachPageSet();
    /** Frosted, solid and cap boards are offered the types that suit them; the cut and the
     *  ink follow (clear ink has no box, a full cover is the whole cap, filled). */
    void theLabelTypeFollowsTheSurface();
    /** A strip a row of faders, 12 mm high, as wide as the row, in pieces the paper takes. */
    void aFaderRowHasItsStrip();
    /** A printed legend is never cut short with an ellipsis: on every board's sheet (cuts and strip
     *  cells) and legend card, and for long words in small boxes. It shrinks, wraps, abbreviates. */
    void noLegendIsEverElided();
    /** The X-Touch's F1 to F8 and MIDI to USER rows (its layout's label strips): a strip from the
     *  first key whose job is not its printed name to the last, a cell a key at the drawing's spacing. */
    void aRowOfPrintedNamesGetsAStripWhereTheJobsDiffer();
    /** No strip where every job is the printed name (any case or punctuation) or there is none. */
    void noStripWhereTheNamesFit();
    /** A spacing measured on the board ("pitchMm") beats the drawing's. */
    void aMeasuredSpacingWins();
    /** On tape: 180 dpi, the tape's printable height, cut lines at the ends, a PDF page a strip
     *  the strip's length by the tape's width, a PNG a strip. */
    void aStripPrintsAtTheTapesSize();
    /** A saved tape picture says how long it is (P-touch Editor places it at that size). */
    void aSavedPictureCarriesItsRealSize();
    /** The PT-P710BT's bytes: the settings, a line of 128 dots a column with the picture centred on
     *  what the tape prints, and the end of a page and of the job. */
    void aPTouchPageIsWhatThePrinterTakes();
    /** A page at a time, the next one only once the printer has said it is done. */
    void thePTouchPrintsAPageAtATime();
    /** Wrong tape, no tape, an open cover: said before any tape is used. */
    void thePTouchSaysWhyItCantPrint();
    /** Unplugged mid-print, silent, in use elsewhere, answering rubbish: it ends, and says so. */
    void aPTouchThatMisbehavesEndsThePrint();
    /** Print asks first, prints off the GUI thread and says how it went; with none on USB it says how
     *  to connect it, or saves the pictures. */
    void printAsksThenPrintsOrSaysHowToConnect();
    /** The MaizeDMX, iCON P1-M and nanoKONTROL2: a strip beside each row whose names are on the keys,
     *  the hits' names on it, at the spacing found and on tape that fits the gap; the MaizeDMX's
     *  spacing is not measured, and says so. */
    void theOtherBoardsHaveTheirStrips();
    /** 6 mm tape: 4.5 mm of print, the words still at least 6 pt high. */
    void aSixMillimetreTapeIsReadable();
    /** Sample PDFs and pictures for the bench (QLC_SHOT_DIR). */
    void samples();
};

#endif
