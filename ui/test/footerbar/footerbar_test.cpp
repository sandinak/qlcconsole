/*
  Q Light Controller Plus - qlcconsole
  footerbar_test.cpp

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

#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QSignalSpy>
#include <QToolButton>
#include <QtTest>

#include "footerbar.h"
#include "messagelog.h"
#include "footerbar_test.h"

namespace
{
struct Window
{
    QMainWindow mw;
    FooterBar *bar = nullptr;
    QLabel *normal = nullptr;
    QLabel *permanent = nullptr;

    Window()
    {
        MessageLog::instance()->clear();
        bar = new FooterBar(&mw);
        mw.setStatusBar(bar);
        mw.setCentralWidget(new QWidget(&mw));
        normal = new QLabel(QStringLiteral("Show Status: what time is it?"), bar);
        normal->setObjectName(QStringLiteral("normalChip"));
        bar->addWidget(normal);
        permanent = new QLabel(QStringLiteral("Operate chip words"), bar);
        permanent->setObjectName(QStringLiteral("permanentChip"));
        bar->addPermanentWidget(permanent);
        mw.resize(900, 300);
        mw.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mw));
    }

    QList<QLabel *> shownMessages() const
    {
        QList<QLabel *> out;
        for (QLabel *l : bar->findChildren<QLabel *>(QStringLiteral("footerMessage")))
            if (l->isVisible())
                out << l;
        return out;
    }
};

QRect inBar(QWidget *w, QWidget *bar)
{
    return QRect(w->mapTo(bar, QPoint(0, 0)), w->size());
}
}

void FooterBar_Test::twoMessagesShowOneAtATime()
{
    Window w;
    w.bar->showMessage(QStringLiteral("Design mode. The footer does not go live: use Control ▸ Operate (⌘F12)."), 6000);
    w.bar->showMessage(QStringLiteral("FaderPort: Shift+Stop stops."), 4000);
    QCoreApplication::processEvents();
    const QList<QLabel *> shown = w.shownMessages();
    QCOMPARE(shown.size(), 1);
    QCOMPARE(shown.first()->text(), QStringLiteral("FaderPort: Shift+Stop stops."));
    // No other label shows words where the message is.
    for (QLabel *l : w.bar->findChildren<QLabel *>())
        if (l != shown.first() && l->isVisible())
            QVERIFY2(!inBar(l, w.bar).intersects(inBar(shown.first(), w.bar)),
                     qPrintable(l->objectName() + QStringLiteral(" overlaps the message")));
    w.bar->clearMessage();
    QVERIFY(w.shownMessages().isEmpty());
    QVERIFY(w.normal->isVisible());
}

void FooterBar_Test::theMessageIsNeverUnderAPermanentChip()
{
    Window w;
    QCoreApplication::processEvents();
    const QRect chip = inBar(w.permanent, w.bar);
    const QImage before = w.bar->grab().toImage();
    w.bar->showMessage(QString(400, QLatin1Char('W')));
    QCoreApplication::processEvents();
    const QList<QLabel *> shown = w.shownMessages();
    QCOMPARE(shown.size(), 1);
    QVERIFY(!inBar(shown.first(), w.bar).intersects(chip));
    // The permanent chip's pixels are what they were: no message under its words.
    const QImage after = w.bar->grab().toImage();
    const qreal dpr = after.devicePixelRatio();
    const QRect px(QPoint(int(chip.left() * dpr), int(chip.top() * dpr)),
                   QPoint(int((chip.right() + 1) * dpr) - 1, int((chip.bottom() + 1) * dpr) - 1));
    QCOMPARE(after.copy(px), before.copy(px));
}

void FooterBar_Test::aChipShownDuringAMessageIsNotDrawnOverIt()
{
    Window w;
    w.bar->showMessage(QStringLiteral("FaderPort: Shift+Stop stops."));
    QCoreApplication::processEvents();
    QVERIFY(!w.normal->isVisible());        // QStatusBar hides it for the message
    w.normal->show();                       // a chip's own update shows it again
    QCoreApplication::processEvents();
    QLabel *msg = w.shownMessages().value(0);
    QVERIFY(msg != nullptr);
    const QPoint inChip = w.normal->mapTo(w.bar, w.normal->rect().center());
    QVERIFY(msg->geometry().contains(inChip));
    QCOMPARE(w.bar->childAt(inChip), static_cast<QWidget *>(msg));
}

void FooterBar_Test::aPermanentChipShownDuringAMessageTakesItsClick()
{
    Window w;
    QLabel *late = new QLabel(QStringLiteral("Edit Live · Standard"), w.bar);
    late->setObjectName(QStringLiteral("lateChip"));
    w.bar->insertPermanentWidget(0, late);
    late->hide();
    QCoreApplication::processEvents();
    w.bar->showMessage(QStringLiteral("This show was saved on Functions, which is at the Standard level."));
    QCoreApplication::processEvents();
    late->show();                           // Operate shows it, the message still up
    QCoreApplication::processEvents();
    const QPoint inChip = late->mapTo(w.bar, late->rect().center());
    QCOMPARE(w.bar->childAt(inChip), static_cast<QWidget *>(late));
    QLabel *msg = w.shownMessages().value(0);
    QVERIFY(msg != nullptr);
    QVERIFY(!msg->geometry().intersects(inBar(late, w.bar)));
    // The normal chip shown again meanwhile is still under the message.
    w.normal->show();
    QCoreApplication::processEvents();
    msg = w.shownMessages().value(0);
    QVERIFY(msg != nullptr);
    QCOMPARE(w.bar->childAt(w.normal->mapTo(w.bar, w.normal->rect().center())), static_cast<QWidget *>(msg));
}

void FooterBar_Test::aLongMessageIsElided()
{
    Window w;
    const QString longText = QStringLiteral("A very long footer message ") + QString(300, QLatin1Char('x'));
    w.bar->showMessage(longText);
    QCoreApplication::processEvents();
    QLabel *msg = w.shownMessages().value(0);
    QVERIFY(msg != nullptr);
    QVERIFY(msg->text() != longText);
    QVERIFY(msg->text().endsWith(QChar(0x2026)));
    QCOMPARE(msg->toolTip(), longText);
}

namespace
{
const QString kRefused = QStringLiteral("X-Touch: Lanterns is not a Show Tree cue's layer.");
}

void FooterBar_Test::aProblemStaysBesideLaterMessages()
{
    Window w;
    w.bar->showProblem(kRefused, 50);
    QTRY_VERIFY(w.bar->currentMessage().isEmpty());     // its own seconds are over
    QVERIFY(w.bar->problemLabel()->isVisible());
    QVERIFY(w.bar->problemLabel()->text().contains(kRefused));
    QVERIFY(!w.bar->missedChip()->isVisible());         // it is on screen

    w.bar->showMessage(QStringLiteral("X-Touch ready on universe 3"), 4000);
    QCoreApplication::processEvents();
    QVERIFY(w.bar->problemLabel()->isVisible());
    QVERIFY(w.bar->problemLabel()->text().contains(kRefused));
    QLabel *msg = w.shownMessages().value(0);
    QVERIFY(msg != nullptr);
    QCOMPARE(msg->text(), QStringLiteral("X-Touch ready on universe 3"));
    QVERIFY(!msg->geometry().intersects(w.bar->problemLabel()->geometry()));
    QVERIFY(!msg->geometry().intersects(inBar(w.permanent, w.bar)));

    // Both too long: the problem keeps half.
    w.bar->showMessage(QString(400, QLatin1Char('W')));
    QCoreApplication::processEvents();
    QVERIFY(w.bar->problemLabel()->text().contains(QStringLiteral("Lanterns")));
    QVERIFY(!w.shownMessages().isEmpty());
}

void FooterBar_Test::aProblemFoldsAndIsCountedUntilSeen()
{
    Window w;
    w.bar->setProblemTime(80);
    w.bar->showProblem(kRefused, 5000);
    QTRY_VERIFY(!w.bar->problemLabel()->isVisible());
    QVERIFY(w.shownMessages().isEmpty());       // the chips are back
    QVERIFY(w.normal->isVisible());
    QVERIFY(w.bar->missedChip()->isVisible());
    QVERIFY(w.bar->missedChip()->text().endsWith(QStringLiteral("1")));
    QCOMPARE(w.bar->missedChip()->focusPolicy(), Qt::NoFocus);      // Space is GO
    w.bar->showMessage(QStringLiteral("GO Act 1"));
    QVERIFY(w.bar->missedChip()->isVisible());

    QSignalSpy recent(w.bar, &FooterBar::recentRequested);
    w.bar->missedChip()->click();
    QCOMPARE(recent.count(), 1);
    MessageLog::instance()->markAllSeen();      // what the list does as it opens
    QVERIFY(!w.bar->missedChip()->isVisible());

    // ×: seen, nothing left to count.
    w.bar->setProblemTime(60000);
    w.bar->showProblem(kRefused);
    QToolButton *close = w.bar->findChild<QToolButton *>(QStringLiteral("footerProblemClose"));
    QVERIFY(close != nullptr && close->isVisible());
    close->click();
    QVERIFY(!w.bar->problemLabel()->isVisible());
    QVERIFY(!w.bar->missedChip()->isVisible());
    QCOMPARE(MessageLog::instance()->unseenProblems(), 0);
}

void FooterBar_Test::aProblemAnsweredGoesByItself()
{
    Window w;
    const QString held = QStringLiteral("X-Touch One: STOP held by the double-GO guard. Press it again.");
    w.bar->showProblem(kRefused);
    w.bar->showProblem(held, 5000);
    QVERIFY(w.bar->problemLabel()->text().contains(held));
    MessageLog::instance()->markAnswered(QStringLiteral("Something else"));
    QVERIFY(w.bar->problemLabel()->isVisible());

    MessageLog::instance()->markAnswered(held);
    QVERIFY(!w.bar->problemLabel()->isVisible());
    QVERIFY(w.bar->currentMessage().isEmpty());
    // The other one is still to be read, and the list has both.
    QCOMPARE(MessageLog::instance()->unseenProblems(), 1);
    QVERIFY(w.bar->missedChip()->text().endsWith(QStringLiteral("1")));
    QCOMPARE(MessageLog::instance()->entries().size(), 2);
    // Folded already: no longer counted either.
    MessageLog::instance()->markAnswered(kRefused);
    QVERIFY(!w.bar->missedChip()->isVisible());
}

void FooterBar_Test::repeatsAreCountedAndANewerProblemKeepsTheFirst()
{
    Window w;
    w.bar->showProblem(kRefused);
    w.bar->showProblem(kRefused);
    QCOMPARE(MessageLog::instance()->entries().size(), 1);
    QCOMPARE(MessageLog::instance()->entries().first().count, 2);
    QVERIFY(w.bar->problemLabel()->text().contains(QStringLiteral("2 times")));
    w.bar->showProblem(QStringLiteral("Not fired: Hit: Stab."));
    QVERIFY(w.bar->problemLabel()->text().contains(QStringLiteral("Stab")));
    QVERIFY(w.bar->missedChip()->isVisible());
    QVERIFY(w.bar->missedChip()->text().endsWith(QStringLiteral("1")));
    // Seen in the list: it goes from the footer too.
    MessageLog::instance()->markAllSeen();
    QVERIFY(!w.bar->problemLabel()->isVisible());
    QVERIFY(!w.bar->missedChip()->isVisible());
}

void FooterBar_Test::aProblemsButtonPutsItRight()
{
    Window w;
    QToolButton *button = w.bar->problemButton();
    QToolButton *close = w.bar->findChild<QToolButton *>(QStringLiteral("footerProblemClose"));
    QVERIFY(button != nullptr && close != nullptr);
    int ran = 0;
    for (const QString &text : { QStringLiteral("This show turned on web pages."), QString(400, QLatin1Char('W')) })
    {
        const int before = ran;
        w.bar->showProblem(text, QStringLiteral("Turn Off"), [&ran]() { ++ran; });
        w.bar->showMessage(QStringLiteral("X-Touch ready on universe 3"), 4000);
        QCoreApplication::processEvents();
        QVERIFY(button->isVisible());
        QCOMPARE(button->focusPolicy(), Qt::NoFocus);       // Space is GO
        QVERIFY(button->width() >= button->sizeHint().width());
        const QRect words = w.bar->problemLabel()->geometry();
        QVERIFY(words.right() < button->geometry().left() && button->geometry().right() < close->geometry().left());
        QVERIFY(!close->geometry().intersects(inBar(w.permanent, w.bar)));
        QVERIFY(!w.shownMessages().value(0)->geometry().intersects(close->geometry()));
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(ran, before + 1);
        QVERIFY(!button->isVisible() && !w.bar->problemLabel()->isVisible());
        QCOMPARE(MessageLog::instance()->unseenProblems(), 0);
    }
    // The next problem has none of its own, and × runs nothing.
    w.bar->showProblem(kRefused, QStringLiteral("Turn Off"), [&ran]() { ++ran; });
    w.bar->showProblem(QStringLiteral("Not fired: Hit: Stab."));
    QVERIFY(w.bar->problemLabel()->isVisible());
    QVERIFY(!button->isVisible());
    w.bar->showProblem(kRefused, QStringLiteral("Turn Off"), [&ran]() { ++ran; });
    QVERIFY(button->isVisible());
    close->click();
    QVERIFY(!button->isVisible());
    QCOMPARE(ran, 2);
}

void FooterBar_Test::aProblemShownElsewhereIsCountedOnceItIsNot()
{
    Window w;
    const qint64 id = MessageLog::instance()->add(QStringLiteral("MIDI device 'X-Touch INT' disconnected"), true);
    w.bar->setShownElsewhere(id);
    QVERIFY(!w.bar->missedChip()->isVisible());
    w.bar->setShownElsewhere(0);
    QVERIFY(w.bar->missedChip()->isVisible());

    // Shown again beside a long message: clear of it at once, not after the layout's turn.
    w.bar->setShownElsewhere(id);
    w.bar->showMessage(QString(400, QLatin1Char('x')));
    QCoreApplication::sendPostedEvents();
    w.bar->setShownElsewhere(0);
    QVERIFY(w.bar->rect().contains(w.bar->missedChip()->geometry()));
    QVERIFY(w.bar->messageLabel()->isVisible());
    QVERIFY(!w.bar->missedChip()->geometry().intersects(w.bar->messageLabel()->geometry()));
}

void FooterBar_Test::aMenuHintIsNotAMessage()
{
    Window w;
    w.bar->showMessage(QStringLiteral("GO Act 1"));
    w.bar->showTip(QString());                  // a menu item with no hint
    QCOMPARE(w.bar->currentMessage(), QStringLiteral("GO Act 1"));
    w.bar->showTip(QStringLiteral("Opens the Build tab"));
    QCOMPARE(w.shownMessages().value(0)->text(), QStringLiteral("Opens the Build tab"));
    w.bar->showTip(QString());
    QVERIFY(w.shownMessages().isEmpty());
    QCOMPARE(MessageLog::instance()->entries().size(), 1);
}

void FooterBar_Test::messagesAreKept()
{
    Window w;
    MessageLog *log = MessageLog::instance();
    w.bar->showProblem(kRefused);
    for (int i = 0; i < MessageLog::kSize + 20; ++i)
        w.bar->showMessage(QStringLiteral("Message %1").arg(i));
    QCOMPARE(log->entries().size(), int(MessageLog::kSize));
    QCOMPARE(log->entries().last().text, QStringLiteral("Message %1").arg(MessageLog::kSize + 19));
    QCOMPARE(log->entries().first().text, kRefused);    // nobody has seen it
    const MessageLog::Entry e = log->entries().last();
    QVERIFY(e.msecs > 0);
    QVERIFY(MessageLog::line(e).contains(QLatin1Char(':')));
    QVERIFY(MessageLog::line(e).endsWith(e.text));
}

QTEST_MAIN(FooterBar_Test)
