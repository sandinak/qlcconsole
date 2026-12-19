/*
  Q Light Controller Plus
  listrehearse.cpp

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

#include <QScopedPointer>
#include <QBoxLayout>
#include <QWidget>

#include "listrehearse.h"
#include "showmanager/rehearsebar.h"
#include "showtreecontroller.h"
#include "operatorvoice.h"
#include "cuelistclip.h"
#include "rehearsal.h"
#include "doc.h"

ListRehearse::ListRehearse(Doc *doc, QWidget *host, QBoxLayout *layout, int index)
    : QObject(host)
    , m_doc(doc)
    , m_host(host)
    , m_layout(layout)
    , m_index(index)
{
}

ListRehearse::~ListRehearse()
{
    end(false);
}

Rehearsal *ListRehearse::rehearsal() const
{
    return m_rehearsal.data();
}

bool ListRehearse::active() const
{
    return !m_rehearsal.isNull() && m_rehearsal->active();
}

QString ListRehearse::blockedReason(quint32 listId) const
{
    return Rehearsal::listBlockedReason(m_doc, listId);
}

bool ListRehearse::start(quint32 listId, QString *why)
{
    if (active())
        return true;
    const QString no = blockedReason(listId);
    if (!no.isEmpty())
    {
        if (why != nullptr)
            *why = no;
        emit said(no);
        return false;
    }
    const QList<Rehearsal::Call> calls = Rehearsal::callsOfList(m_doc, listId, 0);
    const QString how = Rehearsal::timingOf(m_doc, listId) == Rehearsal::Reference
                            ? tr("at the times kept from a run") : tr("at their timecode");
    const QString what = tr("%n cue(s) of %1, %2", "", calls.count()).arg(calls.first().listName, how);
    QScopedPointer<OperatorVoice> probe(OperatorVoice::create());
    RehearseStartDialog dlg(what, m_doc->teachingSettings()->rehearse(), probe->isAvailable(), m_host, true,
                            m_doc->isRehearsalMode());
    if (dlg.exec() != QDialog::Accepted)
        return false;
    RehearseStartDialog::setLastStudent(dlg.student());
    return begin(listId, dlg.student(), dlg.settings(), 0, why, dlg.onRig());
}

bool ListRehearse::begin(quint32 listId, const QString &student, const TeachingSettings::Rehearse &settings,
                         int fromCall, QString *why, bool onRig)
{
    if (active())
        return true;
    const QString no = blockedReason(listId);
    if (!no.isEmpty())
    {
        if (why != nullptr)
            *why = no;
        emit said(no);
        return false;
    }
    // The scoring is the show's (saved with it), as on the Shows tab.
    m_doc->teachingSettings()->setRehearse(settings);

    Rehearsal *r = new Rehearsal(m_doc, listId, student, this);
    r->setSettings(settings);
    r->setOnRig(onRig);
    quint32 from = 0;
    if (fromCall > 0)
    {
        // The calls are known once begun: begin, read where the cue is, begin there.
        if (!r->begin(0))
        {
            delete r;
            return false;
        }
        from = quint32(r->startOf(fromCall));
        r->end();
    }
    if (!r->begin(from) || r->next() < 0)
    {
        r->end();
        delete r;
        const QString text = tr("Rehearse: no cue to call.");
        if (why != nullptr)
            *why = text;
        emit said(text);
        return false;
    }
    m_rehearsal = r;
    // It ends itself once every call is scored; the report follows then too.
    connect(r, &Rehearsal::ended, this, [this, r]() {
        if (m_rehearsal == r)
            end(true);
    });

    if (settings.speak && m_voice == nullptr)
        m_voice = OperatorVoice::create(this);
    if (m_bar == nullptr && m_host != nullptr && m_layout != nullptr)
    {
        m_bar = new RehearseBar(m_host);
        m_layout->insertWidget(qBound(0, m_index, m_layout->count()), m_bar);
        // The bar's GO is the one GO path, as every other.
        connect(m_bar, &RehearseBar::goPressed, this, [this]() {
            if (m_rehearsal.isNull())
                return;
            ShowControl::Request go = { ShowControl::Go, QString(), QString() };
            const ShowTree::CueList *l = m_doc->showTree()->cueList(m_rehearsal->list());
            if (l != nullptr)
                go.chaser = l->chaser;
            m_doc->showControl()->run(go, ShowControl::RouteKey);
        });
        connect(m_bar, &RehearseBar::endPressed, this, [this]() { end(true); });
    }
    if (m_bar != nullptr)
    {
        m_bar->setRehearsal(r, m_voice);
        m_bar->show();
    }
    const QString text = (r->onRig()
                              ? tr("Rehearsing %1 on the rig: a count-in, then the calls. Each GO is scored "
                                   "and goes out.")
                              : tr("Rehearsing %1: a count-in, then the calls. Output held, GOs scored, "
                                   "not sent.")).arg(r->listNames());
    emit said(text);
    emit changed();
    return true;
}

void ListRehearse::end(bool report)
{
    if (m_rehearsal.isNull())
        return;
    Rehearsal *r = m_rehearsal.data();
    m_rehearsal.clear();
    r->end();       // output, show control and the GOs back as they were
    if (m_voice != nullptr)
        m_voice->stop();
    if (m_bar != nullptr)
    {
        m_bar->setRehearsal(nullptr, nullptr);
        m_bar->hide();
    }
    if (report && m_host != nullptr)
    {
        RehearseReportDialog *dlg = new RehearseReportDialog(r, m_host);
        m_report = dlg;
        dlg->show();
        emit said(tr("Rehearsal over: %1").arg(r->summary()));
    }
    r->deleteLater();
    emit changed();
}
