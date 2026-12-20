/*
  Q Light Controller Plus
  tipchip.h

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

#ifndef TIPCHIP_H
#define TIPCHIP_H

#include <QFrame>
#include <QString>

#include "qlcui_export.h"

class QToolButton;
class QPushButton;
class QLabel;
class QTimer;
class QMenu;

/** @addtogroup ui UI
 * @{
 */

/**
 * The tip on screen (Tips, docs/design/TIPS.md): a chip at the left end of
 * the footer, "Tip: <sentence>  [Show Me] [Got It] ⋯". The footer is
 * always there, so a tip coming or going never moves anything under the
 * mouse.
 *
 *  - Show Me does the tip's Show Me (Tips::showMe()); the tip is seen.
 *  - Got It puts it away; it never shows again on this computer.
 *  - ⋯ has Don't Show This Tip and Turn Off Tips (in a Teaching show
 *    whose instructor turned tips on: a line saying so instead).
 *  - Esc does nothing: only a click puts a tip away.
 *  - It counts as seen once it has been on screen seenMs() with the window
 *    in front; it fades after lifeMs(). It goes at once when the show
 *    leaves Design, a list runs or a rehearsal starts (Tips::mayStay()).
 */
class QLC_UI_EXPORT TipChip final : public QFrame
{
    Q_OBJECT

public:
    explicit TipChip(QWidget *parent = nullptr);

    /** The tip on screen, or empty. */
    QString tipId() const { return m_id; }
    QString text() const;

    static constexpr int seenMs() { return 10 * 1000; }
    static constexpr int lifeMs() { return 60 * 1000; }

    /** One tick of @p ms, the window in front (@p active) or not. The
     *  chip's own timer calls it each second; a test calls it directly. */
    void tick(int ms, bool active);

    /* The chip's buttons (tests). */
    QPushButton *showMeButton() const { return m_showMe; }
    QPushButton *gotItButton() const { return m_gotIt; }
    QToolButton *moreButton() const { return m_more; }
    QMenu *moreMenu() const { return m_menu; }

public slots:
    void showTip(const QString &id);
    /** Put it away unseen (Operate, a run, a rehearsal). */
    void withdraw();
    void gotIt();
    void showMe();
    void dontShowThisTip();
    void turnOffTips();

private:
    void close(bool seen);
    void fillMenu();

    QString m_id;
    QLabel *m_lead = nullptr;
    QLabel *m_text = nullptr;
    QPushButton *m_showMe = nullptr;
    QPushButton *m_gotIt = nullptr;
    QToolButton *m_more = nullptr;
    QMenu *m_menu = nullptr;
    QTimer *m_timer = nullptr;
    int m_upMs = 0;
    int m_activeMs = 0;
    bool m_seen = false;
};

/** @} */

#endif
