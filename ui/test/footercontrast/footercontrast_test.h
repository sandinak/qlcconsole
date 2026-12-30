/*
  Q Light Controller Plus
  footercontrast_test.h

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

#ifndef FOOTERCONTRAST_TEST_H
#define FOOTERCONTRAST_TEST_H

#include <QPalette>
#include <QObject>
#include <QMap>

class App;

/* The footer's chips read on every theme (bench, 2026-12-18: the venue chip
   and the cue in the middle of the footer were black on dark grey, on the
   Default theme with macOS in Dark). Measured from
   the pixels of the App window's footer, every chip's words, as the macOS
   style paints it: its own button face under any tool button whose sheet
   leaves the drawing to the style. */
class FooterContrast_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** Every chip, in each of its coloured states, 4.5:1 on what it sits on,
     *  on every theme with macOS in Light and in Dark, the window in front and
     *  behind another, one theme switched to the next in the running app */
    void everyChipReadsOnEveryTheme();
    /** The same in Blind, on the blue footer */
    void everyChipReadsInBlind();
    /** macOS from Light to Dark: the Default theme worked out again once, no
     *  loop; a chosen theme and an ordinary palette change left alone */
    void aMacOSSwitchAppliesTheThemeOnce();
    /** Any tool button in the App, the footer's or not: its words read behind
     *  another window as in front, and a disabled one's are fainter */
    void aToolButtonReadsBehindAnotherWindow();
    /** Switch Venue ▸ A, B, None from the chip's own menu: its words say
     *  which at once, on screen */
    void theVenueChipFollowsSwitchVenue();
    /** The bench's own case: macOS Dark, Default, another window in front */
    void theBenchVenueAndCueReadBehindAnotherWindow();
    /** The fader strips (Grand Master, Simple Desk, a fixture's console) are
     *  light in every theme: what is written on them reads in the dark ones
     *  too. Their numbers were a dark theme's own pale text, 1.2:1 */
    void theFaderStripsNumbersRead();

private:
    void useTheme(int theme, bool macDark);
    /** The App window the active one, or behind another window. */
    void setInFront(bool front);
    /** Every visible chip's contrast now, the worst kept in @p worst by name. */
    void measure(const QString &state, QMap<QString, QPair<double, QString>> &worst);
    /** Each chip shown in each coloured state, measured. */
    void sweep(QMap<QString, QPair<double, QString>> &worst);
    QString judge(const QString &where, const QMap<QString, QPair<double, QString>> &worst) const;

    App *m_app = nullptr;
    QWidget *m_other = nullptr;
    QPalette m_native;
};

#endif
