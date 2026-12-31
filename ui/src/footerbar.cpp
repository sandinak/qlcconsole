/*
  Q Light Controller Plus - qlcconsole
  footerbar.cpp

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

#include <QEvent>
#include <QLabel>
#include <QLayout>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QSizeGrip>
#include <QStyleOption>
#include <QTimer>
#include <QToolButton>

#include "footerbar.h"
#include "messagelog.h"
#include "statecolours.h"

FooterBar::FooterBar(QWidget *parent)
    : QStatusBar(parent)
{
    m_label = new QLabel(this);
    m_label->setObjectName(QStringLiteral("footerMessage"));
    m_label->setAutoFillBackground(true);
    m_label->setBackgroundRole(QPalette::Window);
    m_label->setContentsMargins(4, 0, 4, 0);
    m_label->setTextFormat(Qt::PlainText);
    m_label->hide();
    connect(this, &QStatusBar::messageChanged, this, &FooterBar::showText);

    m_problem = new QLabel(this);
    m_problem->setObjectName(QStringLiteral("footerProblem"));
    m_problem->setContentsMargins(4, 0, 4, 0);
    m_problem->setTextFormat(Qt::PlainText);
    m_problem->setCursor(Qt::PointingHandCursor);
    m_problem->installEventFilter(this);
    m_problem->hide();
    // None of them takes the keyboard: Space is GO.
    m_action = new QToolButton(this);
    m_action->setObjectName(QStringLiteral("footerProblemAction"));
    m_action->setFocusPolicy(Qt::NoFocus);
    m_action->hide();
    connect(m_action, &QToolButton::clicked, this, [this]() {
        const std::function<void()> run = m_actionRun;      // foldProblem() lets go of it
        foldProblem(true);
        if (run)
            run();
    });
    m_dismiss = new QToolButton(this);
    m_dismiss->setObjectName(QStringLiteral("footerProblemClose"));
    m_dismiss->setText(QStringLiteral("×"));
    m_dismiss->setToolTip(tr("Dismiss"));
    m_dismiss->setAccessibleName(tr("Dismiss this problem"));
    m_dismiss->setFocusPolicy(Qt::NoFocus);
    m_dismiss->hide();
    connect(m_dismiss, &QToolButton::clicked, this, [this]() { foldProblem(true); });
    m_missed = new QToolButton(this);
    m_missed->setObjectName(QStringLiteral("footerMissed"));
    m_missed->setFocusPolicy(Qt::NoFocus);
    connect(m_missed, &QToolButton::clicked, this, &FooterBar::recentRequested);
    addPermanentWidget(m_missed);
    m_missed->hide();
    styleProblems();
    connect(StateColours::instance(), &StateColours::changed, this, &FooterBar::styleProblems);
    m_foldTimer = new QTimer(this);
    m_foldTimer->setSingleShot(true);
    connect(m_foldTimer, &QTimer::timeout, this, [this]() { foldProblem(false); });
    connect(MessageLog::instance(), &MessageLog::changed, this, &FooterBar::updateMissed);
    updateMissed();
}

void FooterBar::styleProblems()
{
    const QString warn = StateColours::chipStyle(StateColours::Warn);
    m_problem->setStyleSheet(QStringLiteral("QLabel { %1 }").arg(warn));
    m_dismiss->setStyleSheet(QStringLiteral("QToolButton { border: none; %1 }").arg(warn));
    m_action->setStyleSheet(QStringLiteral("QToolButton { border: none; padding: 0 6px; text-decoration: underline; "
                                           "%1 }").arg(warn));
    m_missed->setStyleSheet(QStringLiteral("QToolButton { border: none; border-radius: 3px; padding: 0 5px; %1 }").arg(warn));
}

void FooterBar::showProblem(const QString &text, int ms)
{
    if (text.isEmpty())
        return;
    const qint64 id = MessageLog::instance()->add(text, true);
    m_problemId = id;
    m_actionRun = nullptr;
    m_action->setText(QString());
    m_foldTimer->start(m_problemMs);
    updateMissed();
    if (currentMessage() == text)
        clearMessage();         // said again: its time starts again
    showMessage(text, ms);
    place();
}

void FooterBar::showProblem(const QString &text, const QString &button, const std::function<void()> &action)
{
    if (text.isEmpty())
        return;
    showProblem(text);
    m_actionRun = action;
    m_action->setText(button);
    place();
}

void FooterBar::problem(QMainWindow *window, const QString &text, int ms)
{
    if (window == nullptr)
        return;
    if (FooterBar *bar = qobject_cast<FooterBar *>(window->statusBar()))
        bar->showProblem(text, ms);
    else
        window->statusBar()->showMessage(text, ms);
}

void FooterBar::showTip(const QString &tip)
{
    if (tip.isEmpty())
    {
        if (!m_tip.isEmpty() && currentMessage() == m_tip)
            clearMessage();
        m_tip.clear();
        return;
    }
    m_tip = tip;
    showMessage(tip);
}

void FooterBar::setShownElsewhere(qint64 id)
{
    m_elsewhereId = id;
    updateMissed();
}

void FooterBar::foldProblem(bool seen)
{
    const qint64 id = m_problemId;
    m_problemId = 0;
    m_actionRun = nullptr;
    m_action->setText(QString());
    m_foldTimer->stop();
    // Its words are not left behind as a plain message.
    if (id != 0 && currentMessage() == MessageLog::instance()->entry(id).text)
        clearMessage();
    if (seen)
        MessageLog::instance()->markSeen(id);
    updateMissed();
    place();
}

void FooterBar::updateMissed()
{
    const MessageLog *log = MessageLog::instance();
    // Seen in the list, or cleared: it need not stand here any longer.
    if (m_problemId != 0)
    {
        const MessageLog::Entry e = log->entry(m_problemId);
        if (e.id == 0 || e.seen)
        {
            foldProblem(false);
            return;
        }
    }
    const int n = log->unseenProblems({ m_problemId, m_elsewhereId });
    m_missed->setText(QStringLiteral("\u26A0 %1").arg(n));
    const QString what = tr("%n problem(s) you have not seen. Click to read them.", "", n);
    m_missed->setToolTip(what);
    m_missed->setAccessibleName(what);
    m_missed->setVisible(n > 0);
    /* Shown again it still has its old place until the layout runs: lay the
       row out now, so the message never lies over it. */
    if (layout() != nullptr)
        layout()->activate();
    place();
}

bool FooterBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_problem && event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
    {
        emit recentRequested();
        return true;
    }
    return QStatusBar::eventFilter(watched, event);
}

void FooterBar::showText(const QString &text)
{
    const MessageLog::Entry standing = MessageLog::instance()->entry(m_problemId);
    // The standing problem's own words are shown once, in amber.
    m_text = standing.id != 0 && standing.text == text ? QString() : text;
    if (!m_text.isEmpty() && m_text != m_tip)
        MessageLog::instance()->add(m_text, false);
    if (m_text.isEmpty())
        m_label->hide();
    place();
}

namespace
{
/* The row of QStatusBar's layout that holds the stretch between its normal
   and its permanent items (QStatusBar::reformat(): fixed spacings, the
   normal items, one stretch, the permanent items), and where the stretch is. */
QLayout *chipRow(QLayout *l, int &stretchAt)
{
    for (int i = 0; l != nullptr && i < l->count(); i++)
    {
        QLayoutItem *it = l->itemAt(i);
        if (QSpacerItem *sp = it->spacerItem())
        {
            if (sp->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag)
            {
                stretchAt = i;
                return l;
            }
        }
        else if (QLayout *inner = it->layout())
        {
            if (QLayout *found = chipRow(inner, stretchAt))
                return found;
        }
    }
    return nullptr;
}
}

QList<QWidget *> FooterBar::permanentChips() const
{
    QList<QWidget *> out;
    int at = -1;
    QLayout *row = chipRow(layout(), at);
    for (int i = at + 1; row != nullptr && i < row->count(); i++)
        if (QWidget *w = row->itemAt(i)->widget())
            out << w;
    return out;
}

bool FooterBar::isWords(const QWidget *w) const
{
    return w != nullptr && (w == m_label || w == m_problem || w == m_action || w == m_dismiss);
}

QString FooterBar::problemWords() const
{
    const MessageLog::Entry problem = MessageLog::instance()->entry(m_problemId);
    if (problem.id == 0)
        return QString();
    return QStringLiteral("\u26A0 ") + problem.text
            + (problem.count > 1 ? tr(" (%1 times)").arg(problem.count) : QString());
}

int FooterBar::problemButtonsWidth() const
{
    return m_dismiss->sizeHint().width() + (m_action->text().isEmpty() ? 0 : m_action->sizeHint().width());
}

int FooterBar::wordsWidth() const
{
    const int pad = m_label->contentsMargins().left() + m_label->contentsMargins().right() + 2;
    int w = 0;
    const QString problem = problemWords();
    if (!problem.isEmpty())
        w += m_problem->fontMetrics().horizontalAdvance(problem) + pad + problemButtonsWidth();
    if (!m_text.isEmpty())
        w += m_label->fontMetrics().horizontalAdvance(m_text) + pad + (w > 0 ? 6 : 0);
    return w;
}

void FooterBar::place()
{
    // Children are added while the constructor still makes them (event()).
    if (m_foldTimer == nullptr)
        return;
    if (const int words = wordsWidth(); words != m_wordsWidth)
    {
        m_wordsWidth = words;
        emit wordsChanged();
    }
    const MessageLog::Entry problem = MessageLog::instance()->entry(m_problemId);
    if (problem.id == 0)
    {
        m_problem->hide();
        m_action->hide();
        m_dismiss->hide();
        if (m_text.isEmpty())
            return;
    }
    /* The message stops short of the permanent chips shown now, not of the
       ones shown when it came: Edit Live, shown on going to Operate while a
       message was up, was drawn under it and its click went to the message
       (train/053s). A normal chip shown again meanwhile stays under it. */
    int right = width() - 2;
    for (QWidget *w : permanentChips())
        if (w != m_label && w->isVisibleTo(this))
            right = qMin(right, w->geometry().left() - 6);
    int left = 2;
    if (problem.id != 0)
    {
        /* The problem first, and beside it what was said since: all it
           needs if they both fit, never less than half. Alone, the row. */
        const QString words = problemWords();
        const int pad = m_problem->contentsMargins().left() + m_problem->contentsMargins().right();
        const int buttons = problemButtonsWidth(), close = m_dismiss->sizeHint().width();
        const int all = qMax(0, right - left);
        int w = all;
        if (!m_text.isEmpty())
        {
            const int message = m_label->fontMetrics().horizontalAdvance(m_text) + pad + 2;
            const int want = m_problem->fontMetrics().horizontalAdvance(words) + pad + buttons + 2;
            w = qMin(want, qMax(all / 2, all - message - 6));
        }
        const int textRoom = qMax(0, w - buttons);
        m_problem->setGeometry(left, 0, textRoom, height());
        m_problem->setText(m_problem->fontMetrics().elidedText(words, Qt::ElideRight, qMax(0, textRoom - pad)));
        m_problem->setToolTip(tr("%1\nClick for the recent messages.").arg(problem.text));
        m_action->setGeometry(left + textRoom, 0, buttons - close, height());
        m_dismiss->setGeometry(left + textRoom + buttons - close, 0, w - textRoom - (buttons - close), height());
        m_problem->setVisible(textRoom > pad);
        m_action->setVisible(textRoom > pad && !m_action->text().isEmpty());
        m_dismiss->setVisible(textRoom > pad);
        m_problem->raise();
        m_action->raise();
        m_dismiss->raise();
        left += w;
        if (m_text.isEmpty())
            return;
    }
    const QRect r(left, 0, qMax(0, right - left), height());
    m_label->setGeometry(r);
    const int room = r.width() - m_label->contentsMargins().left() - m_label->contentsMargins().right();
    m_label->setText(m_label->fontMetrics().elidedText(m_text, Qt::ElideRight, qMax(0, room)));
    m_label->setToolTip(m_label->text() != m_text ? m_text : QString());
    m_label->setVisible(room > 0 && !m_label->text().isEmpty());
    m_label->raise();
}

QSize FooterBar::minimumSizeHint() const
{
    return QSize(0, QStatusBar::minimumSizeHint().height());
}

void FooterBar::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    /* The bar's panel only: never QStatusBar's own message text, which it
       draws across the whole bar (under the permanent chips). */
    QPainter p(this);
    QStyleOption opt;
    opt.initFrom(this);
    style()->drawPrimitive(QStyle::PE_PanelStatusBar, &opt, &p, this);
}

void FooterBar::resizeEvent(QResizeEvent *event)
{
    QStatusBar::resizeEvent(event);
    place();
}

bool FooterBar::event(QEvent *event)
{
    const bool r = QStatusBar::event(event);
    // A chip came, went or changed size: the message's room follows.
    if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::ChildAdded)
        place();
    return r;
}
