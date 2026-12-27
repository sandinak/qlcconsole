/*
  Q Light Controller Plus - qlcconsole
  readycheckpanel.cpp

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

#include <QHBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QLabel>

#include "outputrulekeeper.h"
#include "readycheckpanel.h"
#include "statecolours.h"
#include "flowlayout.h"
#include "crewcalls.h"
#include "doc.h"

ReadyCheckPanel::ReadyCheckPanel(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("readyCheckPanel"));
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    QHBoxLayout *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    m_ask = new QPushButton(tr("Ready Check"), this);
    m_ask->setObjectName(QStringLiteral("readyCheckAsk"));
    row->addWidget(m_ask, 0, Qt::AlignTop);
    m_line = new QLabel(this);
    m_line->setObjectName(QStringLiteral("readyCheckLine"));
    m_line->setWordWrap(true);
    // Read across the booth.
    QFont f = m_line->font();
    if (f.pointSizeF() > 0)
        f.setPointSizeF(f.pointSizeF() * 1.2);
    else if (f.pixelSize() > 0)
        f.setPixelSize(qRound(f.pixelSize() * 1.2));
    m_line->setFont(f);
    row->addWidget(m_line, 1, Qt::AlignVCenter);
    m_end = new QPushButton(tr("End Check"), this);
    m_end->setObjectName(QStringLiteral("readyCheckEnd"));
    m_end->setToolTip(tr("Stop asking, and clear the answers"));
    row->addWidget(m_end, 0, Qt::AlignTop);
    v->addLayout(row);
    m_list = new QWidget(this);
    m_list->setObjectName(QStringLiteral("readyCheckPeople"));
    new FlowLayout(m_list, 0, 6, 4);
    v->addWidget(m_list);

    // Space and Return stay GO's in the Run tab: these never take the focus.
    m_ask->setFocusPolicy(Qt::NoFocus);
    m_end->setFocusPolicy(Qt::NoFocus);

    ReadyCheck *check = m_doc->readyCheck();
    connect(m_ask, &QPushButton::clicked, check, &ReadyCheck::start);
    connect(m_end, &QPushButton::clicked, check, &ReadyCheck::stop);
    connect(check, &ReadyCheck::changed, this, &ReadyCheckPanel::refresh);
    // Who there is to ask changes with no check on too.
    if (CrewCalls *crew = m_doc->crewCalls())
        connect(crew, &CrewCalls::stationsChanged, this, &ReadyCheckPanel::refresh);
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &ReadyCheckPanel::refresh);
    connect(StateColours::instance(), &StateColours::changed, this, &ReadyCheckPanel::refresh, Qt::QueuedConnection);
    refresh();
}

void ReadyCheckPanel::setListShown(bool shown)
{
    m_listShown = shown;
    refresh();
}

QString ReadyCheckPanel::text(const ReadyCheck::Person &p)
{
    switch (p.state)
    {
        case ReadyCheck::InPlace: return tr("✓ %1").arg(p.name);
        case ReadyCheck::ByHand: return tr("✓ %1 (by hand)").arg(p.name);
        case ReadyCheck::NoAnswer: return tr("%1: no answer yet").arg(p.name);
        case ReadyCheck::NoPhone: return tr("%1: no phone").arg(p.name);
        case ReadyCheck::Left: return tr("%1: phone gone").arg(p.name);
        case ReadyCheck::NotAsked: break;
    }
    return p.name;
}

QColor ReadyCheckPanel::onInPlace(const QPalette &pal)
{
    const QColor fill = inPlaceFill(pal);
    return StateColours::contrast(Qt::white, fill) > StateColours::contrast(Qt::black, fill) ? QColor(Qt::white)
                                                                                            : QColor(Qt::black);
}

void ReadyCheckPanel::rebuild(const QList<ReadyCheck::Person> &people)
{
    while (m_people.size() > people.size())
        delete m_people.takeLast();
    while (m_people.size() < people.size())
    {
        QToolButton *b = new QToolButton(m_list);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, b]() {
            const ReadyCheck::Kind kind = ReadyCheck::Kind(b->property("kind").toInt());
            const quint32 id = b->property("person").toUInt();
            ReadyCheck *check = m_doc->readyCheck();
            const ReadyCheck::State s = check->state(kind, id);
            check->setByHand(kind, id, s != ReadyCheck::InPlace && s != ReadyCheck::ByHand);
        });
        m_list->layout()->addWidget(b);
        b->show();
        m_people << b;
    }
}

void ReadyCheckPanel::refresh()
{
    const ReadyCheck *check = m_doc->readyCheck();
    const QList<ReadyCheck::Person> people = check->people();
    const bool on = check->isOn();
    setVisible(!people.isEmpty());
    m_ask->setText(on ? tr("Ask Again") : tr("Ready Check"));
    m_ask->setToolTip(on ? tr("Ask everyone again, from the start. The ticks are cleared.")
                         : tr("Ask every crew station's and hazard spotter's phone \"Are you ready?\" and show who "
                              "has answered. It never holds GO and never arms a hazard."));
    m_line->setText(on ? check->summary() : tr("Ask the crew and spotters if they're in place"));
    m_end->setVisible(on);
    m_list->setVisible(on && m_listShown);
    rebuild(m_listShown ? people : QList<ReadyCheck::Person>());
    if (!m_listShown)
        return;
    const QString in = QStringLiteral("QToolButton { background: %1; color: %2; font-weight: bold; border: 1px solid %1; "
                                      "border-radius: 3px; padding: 3px 8px; }")
                           .arg(inPlaceFill(palette()).name(), onInPlace(palette()).name());
    const QString out = QStringLiteral("QToolButton { background: transparent; border: 1px solid %1; border-radius: 3px; "
                                       "padding: 3px 8px; }").arg(StateColours::text(StateColours::Muted, palette()).name());
    const QString gone = QStringLiteral("QToolButton { background: %1; color: %2; font-weight: bold; border: 1px solid %1; "
                                        "border-radius: 3px; padding: 3px 8px; }")
                             .arg(StateColours::fill(StateColours::Warn, palette()).name(),
                                  StateColours::onFill(StateColours::Warn, palette()).name());
    for (int i = 0; i < people.size(); ++i)
    {
        const ReadyCheck::Person &p = people.at(i);
        QToolButton *b = m_people.at(i);
        b->setProperty("kind", int(p.kind));
        b->setProperty("person", p.id);
        b->setObjectName(QStringLiteral("readyCheck_%1_%2").arg(p.kind == ReadyCheck::Crew ? QStringLiteral("crew")
                                                                                         : QStringLiteral("spotter"))
                             .arg(p.id));
        b->setText(text(p));
        b->setToolTip(p.inPlace() ? tr("Click to take the tick back")
                                  : tr("Click to tick them by hand, when they've told you on the radio"));
        const QString style = p.inPlace() ? in : p.state == ReadyCheck::Left ? gone : out;
        if (b->styleSheet() != style)
            b->setStyleSheet(style);
    }
}
