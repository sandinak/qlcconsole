/*
  Q Light Controller Plus - qlcconsole
  commandmessage.cpp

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

#include <QPainter>
#include <QEvent>

#include "commandmessage.h"

CommandMessage::CommandMessage(QWidget *parent)
    : QLabel(parent)
{
    setWordWrap(true);
    setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    setContentsMargins(2, 0, 2, 0);
}

QSize CommandMessage::sizeHint() const
{
    return text().isEmpty() ? QSize(0, 0) : QLabel::sizeHint();
}

QSize CommandMessage::minimumSizeHint() const
{
    return text().isEmpty() ? QSize(0, 0) : QLabel::minimumSizeHint();
}

int CommandMessage::heightForWidth(int width) const
{
    return text().isEmpty() ? 0 : QLabel::heightForWidth(width);
}

QString CommandMessage::errorMark()
{
    return QString::fromUtf8("✕");
}

int CommandMessage::indent(const QFont &font)
{
    return QFontMetrics(font).horizontalAdvance(QStringLiteral("00")) + 6;
}

bool CommandMessage::isError() const
{
    const QColor c = palette().color(QPalette::WindowText);
    return c == QColor(Qt::red) || (m_inTerminal && c == m_error);
}

void CommandMessage::setInTerminal(bool on, const QColor &said, const QColor &error)
{
    const bool wrong = isError();
    m_inTerminal = on;
    m_said = said;
    m_error = error;
    setContentsMargins(on ? indent(font()) : 2, 0, 2, 0);
    // Out of the terminal it keeps no colour but an error's: the window's own
    // can still be the last theme's here, and would stay (black on dark).
    QPalette pal = on ? palette() : QPalette();
    if (on)
        pal.setColor(QPalette::WindowText, wrong ? error : said);
    else if (wrong)
        pal.setColor(QPalette::WindowText, QColor(Qt::red));
    setPalette(pal);
}

void CommandMessage::colour()
{
    if (!m_inTerminal)
        return;
    const QColor want = isError() ? m_error : m_said;
    if (palette().color(QPalette::WindowText) == want)
        return;
    QPalette pal = palette();
    pal.setColor(QPalette::WindowText, want);
    setPalette(pal);
}

void CommandMessage::changeEvent(QEvent *ev)
{
    QLabel::changeEvent(ev);
    if (ev->type() == QEvent::PaletteChange)
        colour();
}

void CommandMessage::paintEvent(QPaintEvent *ev)
{
    QLabel::paintEvent(ev);
    if (!m_inTerminal || text().isEmpty() || !isError())
        return;
    QPainter p(this);
    p.setPen(m_error);
    p.drawText(QRect(6, 0, contentsMargins().left(), fontMetrics().height()), Qt::AlignLeft | Qt::AlignVCenter, errorMark());
}
