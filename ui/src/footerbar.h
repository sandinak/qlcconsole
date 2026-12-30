/*
  Q Light Controller Plus - qlcconsole
  footerbar.h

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

#ifndef FOOTERBAR_H
#define FOOTERBAR_H

#include <QStatusBar>
#include <functional>
#include <QList>
#include "qlcui_export.h"

class QLabel;
class QToolButton;
class QMainWindow;
class QTimer;

/**
 * The main window's footer: a QStatusBar whose message (showMessage())
 * is one label, drawn on its own background over the left-hand chips and
 * stopping short of the permanent ones on the right.
 *
 * QStatusBar draws a message straight onto the bar, across its whole
 * width: under the permanent chips (whose text then sat on top of it,
 * bench 2026-11-27: "Design mode. The footer does not go live…" over
 * another chip's words), and under any left-hand chip that was shown
 * again while the message stood. Here a message is one label at a time:
 * a new one replaces the last, and nothing else is drawn under or over it.
 *
 * A problem (showProblem(): a press refused, a device gone) is another
 * matter: it stands in amber beside whatever is said after it, until its ×
 * or until problemTime() is up, when it folds into a small "⚠ 1" at the
 * right that stays until it is clicked. So a show's footer is never
 * covered for long, and a problem never goes unread (MessageLog).
 */
class QLC_UI_EXPORT FooterBar final : public QStatusBar
{
    Q_OBJECT

public:
    explicit FooterBar(QWidget *parent = nullptr);

    /** The label the message is shown in (hidden while there is none). */
    QLabel *messageLabel() const { return m_label; }

    /** No width of its own: the chips are fitted to the window (App::
     *  fitStatusBar() squeezes what does not fit), so the bar never holds
     *  the window wider than it is (viewlayout: 1073 px in a 900 px window). */
    QSize minimumSizeHint() const override;

    /** Show @p text as a problem (above), and as a message for @p ms too:
     *  currentMessage() and messageChanged() are as for any other. */
    void showProblem(const QString &text, int ms = 0);
    /** The same, with a button before the × that puts it right: @p button
     *  runs @p action and takes the problem down. It goes with the problem:
     *  @p text says where the setting is, for whoever reads it later under
     *  Recent messages. */
    void showProblem(const QString &text, const QString &button, const std::function<void()> &action);
    /** showProblem() on @p window's footer; a plain message on another bar. */
    static void problem(QMainWindow *window, const QString &text, int ms = 0);
    /** How long a problem stands in full before it folds (ms). */
    int problemTime() const { return m_problemMs; }
    void setProblemTime(int ms) { m_problemMs = ms; }
    static constexpr int kDesignMs = 60000;
    static constexpr int kOperateMs = 20000;    ///< its chips are the show's

    /** A menu item's hint (QStatusTipEvent). Leaving the menu takes away
     *  the hint only, never a message that came meanwhile, and a hint is
     *  no message to keep. */
    void showTip(const QString &tip);

    /** Problem @p id (MessageLog) is on screen somewhere else (the line
     *  above the tabs): not counted here while it is. 0: none. */
    void setShownElsewhere(qint64 id);

    /** The standing problem's label; the "⚠ 1" (hidden with none). */
    QLabel *problemLabel() const { return m_problem; }
    /** Its button (hidden while the problem standing has none). */
    QToolButton *problemButton() const { return m_action; }
    QToolButton *missedChip() const { return m_missed; }

    /** The permanent chips (addPermanentWidget()), shown or not. */
    QList<QWidget *> permanentChips() const;
    /** @p w is part of the words (the message, the problem and its ×): laid
     *  over the bar, it takes no chip's room of itself. */
    bool isWords(const QWidget *w) const;
    /** The width the words shown now would like, whole; 0 with none. It does
     *  not depend on the room they have. */
    int wordsWidth() const;

signals:
    /** wordsWidth() changed: words came, went or are others. */
    void wordsChanged();
    /** The problem or the "⚠ 1" was clicked: show Recent messages. */
    void recentRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *event) override;

private:
    void showText(const QString &text);
    void place();
    /** The warning colour of the theme shown now. */
    void styleProblems();
    /** Take the standing problem down: seen, or counted on the chip. */
    void foldProblem(bool seen);
    void updateMissed();
    /** How wide the buttons after the standing problem's words are. */
    int problemButtonsWidth() const;
    /** The standing problem as it is written, "" with none. */
    QString problemWords() const;

    QLabel *m_label = nullptr;
    QString m_text;
    QString m_tip;                      ///< the menu hint shown now

    QLabel *m_problem = nullptr;
    QToolButton *m_action = nullptr;    ///< puts the standing problem right
    std::function<void()> m_actionRun;
    QToolButton *m_dismiss = nullptr;
    QToolButton *m_missed = nullptr;
    QTimer *m_foldTimer = nullptr;
    int m_problemMs = kDesignMs;
    qint64 m_problemId = 0;             ///< the one standing (MessageLog); 0 none
    qint64 m_elsewhereId = 0;
    int m_wordsWidth = 0;               ///< as last told (wordsChanged())
};

#endif
