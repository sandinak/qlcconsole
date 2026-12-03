/*
  Q Light Controller Plus
  loadbreakdown.cpp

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

#include <QFontMetrics>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "loadbreakdown.h"
#include "function.h"
#include "doc.h"

LoadBreakdown::LoadBreakdown(Doc *doc, QWidget *parent)
    : QFrame(parent, Qt::Popup)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("loadBreakdown"));
    setFrameShape(QFrame::StyledPanel);
    setAttribute(Qt::WA_DeleteOnClose, false);
    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(8, 6, 8, 6);
    lay->setSpacing(2);
    m_head = new QLabel(this);
    m_head->setObjectName(QStringLiteral("loadBreakdownHead"));
    lay->addWidget(m_head);
    m_rows = new QVBoxLayout;
    m_rows->setSpacing(0);
    lay->addLayout(m_rows);
    setMinimumWidth(QFontMetrics(font()).horizontalAdvance(QString(46, QLatin1Char('x'))));

    m_timer = new QTimer(this);
    m_timer->setInterval(500);
    connect(m_timer, &QTimer::timeout, this, &LoadBreakdown::refresh);
}

LoadBreakdown::~LoadBreakdown()
{
    // The probe was turned off when it was hidden (hideEvent()): a later
    // popup may be measuring by now, so it is not touched here.
}

void LoadBreakdown::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    m_doc->masterTimer()->setFunctionCostProbe(true);   // measure only while open
    m_head->setText(tr("Measuring the running functions…"));
    m_timer->start();
}

void LoadBreakdown::hideEvent(QHideEvent *event)
{
    QFrame::hideEvent(event);
    m_timer->stop();
    m_doc->masterTimer()->setFunctionCostProbe(false);
    emit closed();
    deleteLater();      // a click away or a row: one popup per click
}

void LoadBreakdown::refresh()
{
    const QList<MasterTimer::FunctionCost> costs = m_doc->masterTimer()->takeFunctionCosts(kRows);
    const double budget = double(MasterTimer::tick());
    auto clearRows = [this]() {
        while (QLayoutItem *item = m_rows->takeAt(0))
        {
            delete item->widget();
            delete item;
        }
    };
    if (costs.isEmpty())
    {
        clearRows();
        m_head->setText(tr("No function is running: the engine's load is the outputs and the DMX sources."));
        layout()->activate();
        adjustSize();
        return;
    }
    m_head->setText(tr("Heaviest running functions, ms per %1 ms tick (click to open):").arg(int(budget)));
    /* The same functions in the same order: the rows keep their buttons and
       only their numbers change (a click is not lost, a hover does not flicker) */
    bool same = m_rows->count() == costs.size();
    for (int i = 0; same && i < costs.size(); i++)
    {
        QWidget *w = m_rows->itemAt(i)->widget();
        same = w != nullptr && w->property("functionId").toUInt() == costs.at(i).id;
    }
    auto rowText = [this](const MasterTimer::FunctionCost &c) {
        const Function *f = m_doc->function(c.id);
        const QString name = f != nullptr ? f->name() : tr("(function %1)").arg(c.id);
        return tr("%1    %2 ms   %3%").arg(name).arg(c.msPerTick, 0, 'f', 3).arg(int(c.share * 100.0 + 0.5));
    };
    if (same)
    {
        for (int i = 0; i < costs.size(); i++)
        {
            QPushButton *row = static_cast<QPushButton *>(m_rows->itemAt(i)->widget());
            row->setText(rowText(costs.at(i)));
            row->setProperty("msPerTick", costs.at(i).msPerTick);
        }
        return;
    }
    clearRows();
    for (const MasterTimer::FunctionCost &c : costs)
    {
        const Function *f = m_doc->function(c.id);
        const QString name = f != nullptr ? f->name() : tr("(function %1)").arg(c.id);
        QPushButton *row = new QPushButton(
            tr("%1    %2 ms   %3%").arg(name).arg(c.msPerTick, 0, 'f', 3).arg(int(c.share * 100.0 + 0.5)), this);
        row->setObjectName(QStringLiteral("loadRow"));
        row->setProperty("functionId", c.id);
        row->setProperty("msPerTick", c.msPerTick);
        row->setFlat(true);
        row->setCursor(Qt::PointingHandCursor);
        row->setStyleSheet(QStringLiteral("QPushButton { text-align:left; padding:3px 4px; }"
                                          "QPushButton:hover { background: palette(highlight); color: palette(highlighted-text); }"));
        const quint32 id = c.id;
        connect(row, &QPushButton::clicked, this, [this, id]() {
            hide();
            emit jumpTo(id);
        });
        m_rows->addWidget(row);
        row->show();    // a child added to a shown parent is hidden until told, and adjustSize() skips it
    }
    layout()->activate();
    adjustSize();
}
