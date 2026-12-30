/*
  Q Light Controller Plus - qlcconsole
  commandprompt.cpp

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

#include "commandprompt.h"

/** The part of the bar the path may take: the line keeps the rest. */
static const int kMostPercent = 40;

CommandPrompt::CommandPrompt(QWidget *parent)
    : QLabel(parent)
{
    setObjectName(QStringLiteral("stCommandPrompt"));
    setTextFormat(Qt::PlainText);           // a name is a name, "<" and all
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    setContentsMargins(0, 0, 6, 0);
    parent->installEventFilter(this);
    setPath(QStringList());
}

void CommandPrompt::setPath(const QStringList &names)
{
    if (names == m_names && !text().isEmpty())
        return;
    m_names = names;
    const QString where = names.isEmpty() ? tr("the top of the tree: nothing is selected") : path();
    setToolTip(tr("Where the command line is: %1\n\nIt is what is selected in the tree: a click moves it, down to a cue "
                  "and its layer. cd goes to a production, a cue list, a song or a layer by its name and to a cue by "
                  "its number, cd .. one up; ls lists what is there. In a song, cue 3 is that song's.").arg(where));
    setAccessibleName(tr("The command line is in %1").arg(where));
    fit();
}

QString CommandPrompt::path() const
{
    return QLatin1Char('/') + m_names.join(QLatin1Char('/'));
}

void CommandPrompt::setWhole(bool whole)
{
    m_whole = whole;
    fit();
}

void CommandPrompt::fit()
{
    const QFontMetrics fm(font());
    const int most = parentWidget()->width() * kMostPercent / 100;
    const QString end = QStringLiteral(">");
    QString shown = (m_whole || m_names.isEmpty() ? path() : m_names.last()) + end;
    // …/Set 1/Thriller, then …/Thriller, then the front of the song's name.
    for (int from = 1; m_whole && from < m_names.count() && fm.horizontalAdvance(shown) > most; ++from)
        shown = QStringLiteral("…/") + m_names.mid(from).join(QLatin1Char('/')) + end;
    if (fm.horizontalAdvance(shown) > most)
        shown = fm.elidedText(shown.chopped(end.length()), Qt::ElideRight, most - fm.horizontalAdvance(end)) + end;
    setText(shown);
    setFixedWidth(fm.horizontalAdvance(shown) + contentsMargins().right());
}

bool CommandPrompt::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == parentWidget() && ev->type() == QEvent::Resize)
        fit();
    return QLabel::eventFilter(obj, ev);
}

void CommandPrompt::changeEvent(QEvent *ev)
{
    QLabel::changeEvent(ev);
    if (ev->type() == QEvent::FontChange || ev->type() == QEvent::StyleChange)
        fit();
}
