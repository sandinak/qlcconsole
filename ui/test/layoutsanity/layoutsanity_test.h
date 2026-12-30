/*
  Q Light Controller Plus - Test Unit
  layoutsanity_test.h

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

#ifndef LAYOUTSANITY_TEST_H
#define LAYOUTSANITY_TEST_H

#include <QObject>
#include <QStringList>

class App;
class QWidget;

/* Every screen the app builds -- the tabs, the editors, the dialogs, the
   panels -- opened at its minimum, a laptop (1280x800) and a wide
   (1920x1080) size, offscreen, and checked for widgets laid over one
   another, cut off by their window, text cut short and controls squeezed
   to nothing (board Q207). One row per screen in screens(); see
   docs/dev/TEST_MAP.md ("Adding a screen to layoutsanity_test"). */
class LayoutSanity_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** The checker itself: a hand-made overlap, a cut-off button and a
     *  squeezed label are found; a stacked page, a scroll area's content
     *  and a marked overlay are not. */
    void theCheckerFindsWhatItShould();

    /** Fresh settings, 1280x800 and 1024x640: the Show Tree's pane shows a
     *  cue's number AND its name (not "0.0.2 ..."), and the page beside it
     *  keeps room (wfaudit W1-28). */
    void theShowTreeShowsCueNamesWithFreshSettings();
    /** A layer's page (in the Show Tree, and lent to the Workbench) at
     *  1280x800, 1470x956 and 1920x1080, light and dark: every section
     *  (Colour, Dimmer, Position, Gobo, Beam, Shutter, an effect) has its
     *  title with an icon and its band behind it, the bands alternate and
     *  the text reads on them; Release is in the "This cue" strip right
     *  under Play / Solo; the page's links are in the theme's Link colour,
     *  4.5:1 on Window and Base; with no notes the notes pane is its header, one
     *  line and the add box, and at 1470x956 the rows through the effect
     *  show without scrolling. */
    void theLayerPageShowsItsSections();

    /** With QLC_SHOT_DIR: the Show Tree's cue page and its Reuse row ("Make
     *  reusable…") at 1440x900: light, dark after a palette change alone (as
     *  a macOS appearance switch or a test's setPalette makes it), light
     *  again, and dark from Settings ▸ Appearance (UX review). */
    void theCueReuseRowShots();
    void theShowTreePagesDontExplain();
    void theCommandLinesAnswerReads();
    /** Every theme's Link colour is 4.5:1 on its page and in a field; on
     *  each page of the app window every visible label with a link draws it
     *  in the Link colour its text reads now, after a theme switch and after
     *  a palette change alone, and at 4.5:1 on what is drawn behind it, in
     *  the light theme and a dark one (the cue page's "Make reusable…" was
     *  the light theme's blue on dark grey). */
    void everyLinkReadsInBothThemes();
    /** Build with a scene open: the Workbench's Record as a Cue is a button
     *  as Play beside it; with QLC_SHOT_DIR, pictures of it light and dark,
     *  at 1440x900 and 1024x640. */
    void theRecordPointerReadsAsAButton();
    /** It reads on every theme, with and without the pointer on it. */
    void theRecordPointerReadsInEveryTheme();

    /** The Lighting Studio editors (Tower, Truss, Platform, Pipe) on a
     *  1024x640 laptop: the dialog fits the screen with OK and Cancel in
     *  view, its sides scroll, nothing in it is cut or laid over another,
     *  and the plot's edge labels are clear of its measurements (UX-34/36). */
    void theStudioEditorsFitALaptop();

    /** A tool button whose menu opens on a click ("+ Effect ▾") is wide
     *  enough for its text and its arrow, and draws the text clear of the
     *  arrow, under the app's style (UX-34). */
    void menuButtonsKeepTheirArrowOffTheText();

    /** Scene group looks at its smallest: a look's name is not cut to a
     *  letter beside the fades (UX-36). */
    void theSceneGroupLooksShowNamesAtTheSmallest();

    /** A body that scrolls (AppUtil::verticalScroller): the wheel over a
     *  spin box or choice without the focus scrolls the body and leaves its
     *  value; one with the focus takes the wheel; the area is no Tab stop. */
    void scrollingBodiesTakeTheWheel();

    /** At 1024x640 the primary actions of a tab's toolbar are on it, not
     *  folded into its » menu: Build's Save Positions (UX-36). */
    void primaryActionsStayOnTheBarAt1024();

    /** The Shows timeline's transport bar (docs/design/TIMELINE_TRANSPORT.md):
     *  go to start, play chip, cycle, A, B, count-in and click all on the
     *  bar and inside it at 1024x640, 1440x900 and 1920x1080, none
     *  overlapping. */
    void theTimelineTransportStaysOnTheBar();
    void everyShowsToolbarControlIsReachable();
    void everyTabsToolsStayOnTheTopBarLineAt1470x956();

    /** Small things that must be there at a screen's smallest: the Effects
     *  navigator's filter reads "Filter…", each speed master shows its beat
     *  light from the moment the panel is built. */
    void smallThingsStayReadable();

    /** The footer at 1024 wide and at the window's own minimum: no two
     *  chips overlap, the stage chip and Unsaved stay (wfaudit W1-30). */
    void theFooterChipsNeverOverlap();
    /** The footer with its icons, at 1024x640 in Design and in Operate: no
     *  chip or icon clipped by the window or by a neighbour */
    void theFooterIconsFitAt1024x640InDesignAndOperate();
    void aLongBuildBarReplyWrapsAndLeavesTheLine();
    /** Connections ▸ Show control & sync ▸ Web access: the status (a long
     *  failure message) wraps full width and is as tall as its text at
     *  1024x640, 1440x900 and 1920x1080 -- never squashed (bench, dink).
     *  Shots of the box at each size. */
    void theWebAccessStatusIsReadable();

    /** The tab strip in Auto mode, in each tool view at 1920 to the window's
     *  minimum: every tab whole (no scroll buttons, no elision), Run in
     *  view, full names before short before icons as the width falls, a
     *  tooltip with the full name on every tab, and the explicit modes
     *  unchanged. TABFIT_SHOTS=dir (+ TABFIT_TAG) saves pictures. */
    void theTabStripFitsTheWindow();
    /** Each level (Student, Standard, Advanced) in the qlcconsole and
     *  Everything views at 1024 wide and the minimum: no footer chips
     *  overlap, the tab strip never scrolls, the level chip fits. */
    void eachLevelLaysOutCleanly();

    /** The 0.4.4 UX nits at 1024x640, 1280x800 and 1920x1080: the Everything
     *  view's tab strip fits with no scroll arrow, the footer has no "Venue:
     *  none" chip, and a sub-cue hint in the Show Tree is not cut. With
     *  UXNIT_SHOTS=<dir> (and UXNIT_TAG=before|after) it also saves the
     *  pictures; UXNIT_BEFORE=1 only reports. */
    void theUxNitsAtThreeSizes();

    /** Every screen at every size: no overlaps, nothing clipped. */
    void everyScreenIsLaidOutCleanly_data();
    void everyScreenIsLaidOutCleanly();

private:
    App *m_app = nullptr;
    QStringList m_seenKnown;
};

#endif
