/*
  Q Light Controller Plus
  layersfold.cpp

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

#include <QSignalBlocker>
#include <QStringList>
#include <QSettings>

#include "showtreemodel.h"
#include "layersfold.h"

using namespace ShowTree;

LayersFold::LayersFold(const QString &name, QWidget *parent)
    : QToolButton(parent)
    , m_name(name)
{
    setCheckable(true);
    setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(this, &QToolButton::toggled, this, [this](bool open) {
        QSettings().setValue(settingsKey(), open);
        updateText();
    });
    restore(false);
}

LayersFold::Counts LayersFold::countsOf(int own, const ResolvedCue &resolved)
{
    Counts out;
    out.own = own;
    for (const ResolvedLayer &l : resolved.layers)
    {
        if (l.own)
            continue;
        int &from = l.origin == Origin::Included ? out.included : l.origin == Origin::Base ? out.base : out.tracked;
        ++from;
    }
    return out;
}

QString LayersFold::textOf(const Counts &c)
{
    if (c.all() == 0)
        return tr("No layers yet");
    QStringList out;
    if (c.own > 0)
        out << (c.own == 1 ? tr("1 layer here") : tr("%1 layers here").arg(c.own));
    if (c.tracked > 0)
        out << tr("%1 tracked in").arg(c.tracked);
    if (c.included > 0)
        out << tr("%1 included").arg(c.included);
    if (c.base > 0)
        out << tr("%1 from the base cue").arg(c.base);
    return out.join(QStringLiteral(", "));
}

void LayersFold::setCounts(const Counts &counts)
{
    m_counts = counts;
    updateText();
}

void LayersFold::setOpen(bool open)
{
    setChecked(open);
}

void LayersFold::restore(bool open)
{
    peek(QSettings().value(settingsKey(), open).toBool());
}

void LayersFold::peek(bool open)
{
    const QSignalBlocker block(this);
    setChecked(open);
    updateText();
}

QString LayersFold::settingsKey() const
{
    return QStringLiteral("showtree/layersOpen/%1").arg(m_name);
}

void LayersFold::updateText()
{
    const QString line = textOf(m_counts);
    setText(QStringLiteral("%1 %2").arg(line, isChecked() ? QStringLiteral("▾") : QStringLiteral("▸")));
    setAccessibleName(isChecked() ? tr("Layers, open: %1").arg(line) : tr("Layers, folded: %1").arg(line));
}
