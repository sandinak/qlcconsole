/*
  Q Light Controller Plus
  leaveoperate.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TEST_LEAVEOPERATE_H
#define TEST_LEAVEOPERATE_H

#include <QAbstractButton>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QPointer>
#include <QString>
#include <QTimer>

#include "fixtureeditor.h"

/** Answers the next "Leave Operate" question (App::slotModeDesignAsked(),
 *  bench XT25: leaving Operate always asks) from a timer, as a person
 *  would: Go to Design when @p go, else Stay in Operate. Arm it just before
 *  the press that leaves Operate. @p asked (if given) is set once the
 *  question was seen, with its text. A box that never comes is no answer:
 *  the timer gives up after 5 s and the test's own check fails. */
inline void answerLeaveOperate(bool go = true, QString *asked = nullptr)
{
    QTimer::singleShot(0, [go, asked]() {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000)
        {
            QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
            if (box != nullptr && box->objectName() == QLatin1String("leaveOperateBox"))
            {
                if (asked != nullptr)
                    *asked = box->text();
                if (QAbstractButton *b = box->findChild<QAbstractButton *>(
                        go ? QStringLiteral("goToDesign") : QStringLiteral("stayInOperate")))
                    b->click();
                else
                    box->reject();
                return;
            }
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
    });
}

#endif
