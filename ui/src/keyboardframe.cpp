/*
  Q Light Controller Plus - qlcconsole
  keyboardframe.cpp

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

#include <QApplication>
#include <QVBoxLayout>
#include <QPainter>

#include "keyboardframe.h"
#include "statecolours.h"

static const int kWidth = 2;

KeyboardFrame::KeyboardFrame(QWidget *inside, QWidget *parent)
    : QWidget(parent)
    , m_inside(inside)
{
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(kWidth, kWidth, kWidth, kWidth);
    v->addWidget(inside);
    // It takes what room its part does.
    setSizePolicy(inside->sizePolicy());
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) { follow(now); });
    follow(QApplication::focusWidget());
}

void KeyboardFrame::setOutlining(bool on)
{
    if (on == m_outlining)
        return;
    m_outlining = on;
    const int width = on ? kWidth : 0;
    layout()->setContentsMargins(width, width, width, width);
    update();
}

QColor KeyboardFrame::colour() const
{
    const QColor page = palette().color(QPalette::Window), ink = palette().color(QPalette::WindowText);
    const QColor mark = palette().color(QPalette::Active, QPalette::Highlight);
    for (int part = 0; part < 100; part += 10)
    {
        const QColor c((mark.red() * (100 - part) + ink.red() * part) / 100,
                       (mark.green() * (100 - part) + ink.green() * part) / 100,
                       (mark.blue() * (100 - part) + ink.blue() * part) / 100);
        if (StateColours::contrast(c, page) >= 3.0)
            return c;
    }
    return ink;
}

void KeyboardFrame::follow(QWidget *focus)
{
    const bool has = focus != nullptr && (focus == m_inside || m_inside->isAncestorOf(focus));
    if (has == m_has)
        return;
    m_has = has;
    update();
}

void KeyboardFrame::paintEvent(QPaintEvent *)
{
    if (!m_has || !m_outlining)
        return;
    QPainter p(this);
    p.setPen(QPen(colour(), kWidth, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.drawRect(QRectF(rect()).adjusted(kWidth / 2.0, kWidth / 2.0, -kWidth / 2.0, -kWidth / 2.0));
}
