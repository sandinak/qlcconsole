/*
  Q Light Controller Plus - qlcconsole
  cuecallsdialog.cpp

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

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "cuecallsdialog.h"
#include "showsettingsdialog.h"
#include "showtreecontroller.h"
#include "stagemachines.h"
#include "crewcalls.h"
#include "chaser.h"
#include "doc.h"

enum { ColStation = 0, ColStandby, ColGo };

CueCallsDialog::CueCallsDialog(Doc *doc, quint32 cueId, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_cue(cueId)
{
    setObjectName(QStringLiteral("cueCallsDialog"));
    setProperty("helpTopic", QStringLiteral("show-control.md#crew-calls"));
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::Cue *cue = st->cue(cueId);
    QString label;
    if (const ShowTree::CueList *l = st->listOfCue(cueId))
        label = st->cueLabel(*l, l->indexOf(cueId));
    setWindowTitle(tr("Crew Calls — %1").arg(label.isEmpty() && cue != nullptr ? cue->name : label));

    QVBoxLayout *root = new QVBoxLayout(this);
    QLabel *intro = new QLabel(tr("What each crew station hears for this cue: the standby as the cue comes up "
                                  "next (\"House to half\") and the GO when it fires (\"House out\"). The "
                                  "station's phone shows them and its Standing by appears on the Run tab. "
                                  "Leave a row empty for no call (at most %1 characters each). A call never holds GO.")
                                   .arg(int(ShowTree::CrewCall::kMaxWords)), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("cueCallsTable"));
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({ tr("Station"), tr("Standby"), tr("GO") });
    m_table->horizontalHeader()->setSectionResizeMode(ColStation, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(ColStandby, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColGo, QHeaderView::Stretch);
    m_table->verticalHeader()->hide();
    root->addWidget(m_table, 1);

    /* The curtain's own call (Moved by: a person): said, so nobody types it again. */
    {
        QStringList made;
        const ShowTree::CueList *list = st->listOfCue(cueId);
        const Chaser *ch = list == nullptr ? nullptr : qobject_cast<Chaser *>(m_doc->function(list->chaser));
        for (int step = 0; ch != nullptr && !list->isSubCues() && step < ch->stepsCount(); ++step)
            if (st->cueOfStep(list->id, step) == cueId)
                for (const StageMachines::HandMove &m : m_doc->stageMachines()->handMoves(ch, step))
                {
                    const QString who = m_doc->crewCalls()->stationName(m.station);
                    made << tr("%1 (%2)").arg(m.standbyText(), who.isEmpty() ? tr("no crew station") : who);
                }
        if (!made.isEmpty())
        {
            QLabel *own = new QLabel(tr("Called by itself: %1").arg(made.join(QStringLiteral("; "))), this);
            own->setObjectName(QStringLiteral("cueCallsMade"));
            own->setWordWrap(true);
            root->addWidget(own);
        }
    }

    m_none = new QLabel(tr("This show has no crew station yet. Name them in Settings ▸ Crew & Phones (House, Fly "
                           "rail, Spot 1…), then come back to give this cue its calls."), this);
    m_none->setObjectName(QStringLiteral("cueCallsNone"));
    m_none->setWordWrap(true);
    root->addWidget(m_none);

    const CrewCalls *crew = m_doc->crewCalls();
    const QList<CrewCalls::Station> stations = crew != nullptr ? crew->stations() : QList<CrewCalls::Station>();
    const QList<ShowTree::CrewCall> calls = st->cueCalls(cueId);
    m_table->setRowCount(stations.size());
    for (int r = 0; r < stations.size(); ++r)
    {
        QTableWidgetItem *name = new QTableWidgetItem(stations.at(r).name);
        name->setFlags(Qt::ItemIsEnabled);
        name->setData(Qt::UserRole, stations.at(r).id);
        m_table->setItem(r, ColStation, name);
        QString standby, go;
        for (const ShowTree::CrewCall &c : calls)
            if (c.station == stations.at(r).id)
            {
                standby = c.standby;
                go = c.go;
            }
        m_table->setItem(r, ColStandby, new QTableWidgetItem(standby));
        m_table->setItem(r, ColGo, new QTableWidgetItem(go));
    }
    m_table->setVisible(!stations.isEmpty());
    m_none->setVisible(stations.isEmpty());

    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *stationsBtn = btns->addButton(tr("Crew Stations…"), QDialogButtonBox::ActionRole);
    stationsBtn->setObjectName(QStringLiteral("cueCallsStations"));
    stationsBtn->setToolTip(tr("Name the show's crew stations and show their phones' QRs (Settings ▸ Crew & Phones)."));
    connect(stationsBtn, &QPushButton::clicked, this, [this]() {
        reject();
        ShowSettingsDialog::openPage(m_doc, parentWidget(), ShowSettingsDialog::Crew);
    });
    connect(btns, &QDialogButtonBox::accepted, this, &CueCallsDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, this, &CueCallsDialog::reject);
    btns->button(QDialogButtonBox::Ok)->setEnabled(!stations.isEmpty());
    root->addWidget(btns);
    resize(640, 360);
}

QList<ShowTree::CrewCall> CueCallsDialog::calls() const
{
    QList<ShowTree::CrewCall> out;
    // A station's call already on the cue keeps its place; new ones follow, in the stations' order.
    const QList<ShowTree::CrewCall> before = m_doc->showTree()->cueCalls(m_cue);
    QHash<quint32, ShowTree::CrewCall> typed;
    QList<quint32> order;
    for (int r = 0; r < m_table->rowCount(); ++r)
    {
        ShowTree::CrewCall c;
        c.station = m_table->item(r, ColStation)->data(Qt::UserRole).toUInt();
        const int most = ShowTree::CrewCall::kMaxWords;
        c.standby = m_table->item(r, ColStandby)->text().simplified().left(most);
        c.go = m_table->item(r, ColGo)->text().simplified().left(most);
        typed.insert(c.station, c);
        order << c.station;
    }
    for (const ShowTree::CrewCall &b : before)
        if (typed.contains(b.station))
        {
            const ShowTree::CrewCall c = typed.take(b.station);
            if (!c.standby.isEmpty() || !c.go.isEmpty())
                out << c;
        }
        else
            out << b;       // a station removed since: kept as it was
    for (quint32 id : std::as_const(order))
        if (typed.contains(id))
        {
            const ShowTree::CrewCall c = typed.value(id);
            if (!c.standby.isEmpty() || !c.go.isEmpty())
                out << c;
        }
    return out;
}

bool CueCallsDialog::apply()
{
    return m_doc->showTree()->setCueCalls(m_cue, calls());
}

void CueCallsDialog::accept()
{
    apply();
    QDialog::accept();
}

QString CueCallsDialog::summary(Doc *doc, quint32 cueId)
{
    const CrewCalls *crew = doc->crewCalls();
    QStringList names;
    // The typed ones and what its machinery calls by itself.
    for (const ShowTree::CrewCall &c : crew != nullptr ? crew->callsOf(cueId) : doc->showTree()->cueCalls(cueId))
    {
        const QString n = crew != nullptr ? crew->stationName(c.station) : QString();
        if (!n.isEmpty())
            names << n;
    }
    return names.isEmpty() ? tr("none") : names.join(QStringLiteral(", "));
}
