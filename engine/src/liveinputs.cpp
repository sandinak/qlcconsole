/*
  Q Light Controller Plus
  liveinputs.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <cmath>

#include "monitorproperties.h"
#include "naturalcompare.h"
#include "fixturerest.h"
#include "stagetarget.h"
#include "liveinputs.h"
#include "oscvalues.h"
#include "showclock.h"
#include "doc.h"

#define KXMLLiveInput        QStringLiteral("Input")
#define KXMLLiveInputName    QStringLiteral("Name")
#define KXMLLiveInputAddress QStringLiteral("Address")
#define KXMLLiveInputKind    QStringLiteral("Kind")
#define KXMLLiveInputLow     QStringLiteral("Low")
#define KXMLLiveInputHigh    QStringLiteral("High")
#define KXMLLiveInputQuiet   QStringLiteral("Quiet")

LiveInputs::LiveInputs(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    // Trying one is for building: none is left on when the show runs.
    connect(doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
        if (mode == Doc::Design)
            return;
        for (Row &row : m_rows)
        {
            m_stamp += row.tried ? 1 : 0;
            row.tried = false;
        }
    });
}

/****************************************************************************
 * The rows
 ****************************************************************************/

QList<LiveInputs::Input> LiveInputs::inputs() const
{
    QList<Input> out;
    out.reserve(m_rows.size());
    for (const Row &row : m_rows)
        out << row.input;
    return out;
}

QStringList LiveInputs::names() const
{
    QStringList out;
    for (const Row &row : m_rows)
        out << row.input.name;
    return out;
}

void LiveInputs::index()
{
    m_byName.clear();
    m_byAddress.clear();
    for (int i = 0; i < m_rows.size(); ++i)
    {
        m_byName.insert(m_rows.at(i).input.name.toCaseFolded(), i);
        m_byAddress.insert(m_rows.at(i).input.address, i);
    }
}

int LiveInputs::indexOf(const QString &name) const
{
    return m_byName.value(name.toCaseFolded(), -1);
}

int LiveInputs::indexOfAddress(const QString &address) const
{
    return m_byAddress.value(address, -1);
}

QString LiveInputs::problem(const Input &input, int except) const
{
    if (input.name.trimmed().isEmpty())
        return tr("It needs a name.");
    if (input.name != OscValues::plainLabel(input.name))
        return tr("A name is one line of at most %1 letters.").arg(longestName());
    const int named = indexOf(input.name);
    if (named >= 0 && named != except)
        return tr("There is a live input called %1 already.").arg(m_rows.at(named).input.name);
    if (!OscValues::isAddress(input.address))
        return tr("An address starts with / and has no spaces, as /studiolive/line/1.");
    const int heard = indexOfAddress(input.address);
    if (heard >= 0 && heard != except)
        return tr("%1 is already heard on %2.").arg(m_rows.at(heard).input.name, input.address);
    if (!std::isfinite(input.low) || !std::isfinite(input.high)
        || std::fabs(input.high - input.low) < 1e-9)
        return tr("The numbers for nothing and for full must differ.");
    if (except < 0 && m_rows.size() >= mostInputs())
        return tr("A show has at most %1 live inputs.").arg(mostInputs());
    return QString();
}

QString LiveInputs::freeName(const QString &wanted) const
{
    QString base = OscValues::plainLabel(wanted);
    if (base.isEmpty())
        base = tr("Input");
    if (indexOf(base) < 0)
        return base;
    for (int n = 2;; ++n)
    {
        const QString tail = QStringLiteral(" %1").arg(n);
        const QString name = OscValues::plainLabel(base.left(longestName() - tail.size())) + tail;
        if (indexOf(name) < 0)
            return name;
    }
}

int LiveInputs::add(const Input &input)
{
    if (!problem(input).isEmpty())
        return -1;
    Row row;
    row.input = input;
    // What was heard on it already goes with it: its meter doesn't start dead.
    const auto was = m_strays.constFind(input.address);
    if (was != m_strays.constEnd())
    {
        row.raw = was->raw;
        row.at = was->at;
        row.from = was->from;
        row.label = was->label;
        m_strays.erase(was);
    }
    m_rows << row;
    index();
    ++m_stamp;
    m_doc->setModified();
    emit changed();
    return int(m_rows.size()) - 1;
}

bool LiveInputs::change(int at, const Input &input)
{
    if (at < 0 || at >= m_rows.size() || !problem(input, at).isEmpty())
        return false;
    Row &row = m_rows[at];
    if (row.input == input)
        return true;
    const QString was = row.input.name;
    if (row.input.address != input.address)
    {
        // Another address: nothing was heard on it yet.
        row.at = -1;
        row.raw = 0.0;
        row.from.clear();
        row.label.clear();
    }
    row.input = input;
    index();
    if (was != input.name)
        for (StageTarget *t : m_doc->monitorProperties()->stageTargets())
        {
            QStringList mics = t->mics();
            for (QString &mic : mics)
                if (mic.compare(was, Qt::CaseInsensitive) == 0)
                    mic = input.name;
            t->setMics(mics);
        }
    ++m_stamp;
    m_doc->setModified();
    emit changed();
    return true;
}

bool LiveInputs::remove(int at)
{
    if (at < 0 || at >= m_rows.size())
        return false;
    m_rows.removeAt(at);
    index();
    ++m_stamp;
    m_doc->setModified();
    emit changed();
    return true;
}

QList<quint32> LiveInputs::targetsOf(const QString &name) const
{
    QList<quint32> out;
    for (const StageTarget *t : m_doc->monitorProperties()->stageTargets())
        if (t->mics().contains(name, Qt::CaseInsensitive))
            out << t->id();
    return out;
}

void LiveInputs::setTargetsOf(const QString &name, const QList<quint32> &targets)
{
    bool some = false;
    for (StageTarget *t : m_doc->monitorProperties()->stageTargets())
    {
        QStringList mics = t->mics();
        const bool has = mics.contains(name, Qt::CaseInsensitive), wants = targets.contains(t->id());
        if (has == wants)
            continue;
        if (wants)
            mics << name;
        else
            mics.removeIf([&name](const QString &m) { return m.compare(name, Qt::CaseInsensitive) == 0; });
        t->setMics(mics);
        some = true;
    }
    if (!some)
        return;
    m_doc->setModified();
    emit changed();
}

bool LiveInputs::isUsed() const
{
    const QList<StageTarget *> targets = m_doc->monitorProperties()->stageTargets();
    return std::any_of(targets.begin(), targets.end(),
                       [](const StageTarget *t) { return !t->mics().isEmpty(); });
}

/****************************************************************************
 * Live
 ****************************************************************************/

void LiveInputs::hear(const QString &address, double value, const QString &label, const QString &from)
{
    if (!std::isfinite(value) || !OscValues::isAddress(address))
        return;
    const qint64 now = ShowClock::nowMs();
    const int at = indexOfAddress(address);
    if (at >= 0)
    {
        Row &row = m_rows[at];
        row.raw = value;
        row.at = now;
        row.from = from;
        row.label = label;
        ++m_stamp;
        return;
    }
    auto stray = m_strays.find(address);
    if (stray == m_strays.end())
    {
        if (m_strays.size() >= mostStrays())
        {
            // Room for it: the one quiet for longest goes.
            auto oldest = m_strays.begin();
            for (auto it = m_strays.begin(); it != m_strays.end(); ++it)
                if (it->at < oldest->at)
                    oldest = it;
            m_strays.erase(oldest);
        }
        stray = m_strays.insert(address, Unwanted());
    }
    stray->raw = value;
    stray->at = now;
    stray->from = from;
    stray->label = label;
}

bool LiveInputs::isHeard(const Row &row, qint64 now)
{
    return row.tried || (row.at >= 0 && now - row.at < quietMs());
}

double LiveInputs::levelOf(const Row &row, qint64 now)
{
    if (row.at < 0 || (row.input.quiet == Falls && now - row.at >= quietMs()))
        return row.tried ? tryLevel() : 0.0;
    const double share = (row.raw - row.input.low) / (row.input.high - row.input.low);
    return qMax(row.tried ? tryLevel() : 0.0, qBound(0.0, share, 1.0));
}

double LiveInputs::level(const QString &name) const
{
    const int at = indexOf(name);
    return at >= 0 ? levelOf(m_rows.at(at), ShowClock::nowMs()) : 0.0;
}

bool LiveInputs::heard(const QString &name) const
{
    const int at = indexOf(name);
    return at >= 0 && isHeard(m_rows.at(at), ShowClock::nowMs());
}

bool LiveInputs::anyHeard() const
{
    const qint64 now = ShowClock::nowMs();
    return std::any_of(m_rows.begin(), m_rows.end(), [now](const Row &row) { return isHeard(row, now); });
}

LiveInputs::State LiveInputs::state(int at) const
{
    State out;
    if (at < 0 || at >= m_rows.size())
        return out;
    const Row &row = m_rows.at(at);
    const qint64 now = ShowClock::nowMs();
    out.level = levelOf(row, now);
    out.raw = row.raw;
    out.heard = isHeard(row, now);
    out.tried = row.tried;
    out.agoMs = row.at < 0 ? -1 : now - row.at;
    out.from = row.from;
    out.label = row.label;
    return out;
}

QList<LiveInputs::Stray> LiveInputs::strays() const
{
    const qint64 now = ShowClock::nowMs();
    QList<Stray> out;
    for (auto it = m_strays.constBegin(); it != m_strays.constEnd(); ++it)
        if (now - it->at < strayMs())
            out << Stray{ it.key(), it->label, it->from, it->raw, now - it->at };
    std::sort(out.begin(), out.end(), [](const Stray &a, const Stray &b) {
        const int c = naturalCompare(a.address, b.address);
        return c != 0 ? c < 0 : a.address < b.address;
    });
    return out;
}

bool LiveInputs::setTried(const QString &name, bool on)
{
    const int at = indexOf(name);
    if (at < 0 || (on && m_doc->mode() != Doc::Design))
        return false;
    if (m_rows.at(at).tried == on)
        return true;
    Row &row = m_rows[at];
    row.tried = on;
    ++m_stamp;
    return true;
}

QVariantMap LiveInputs::scriptData() const
{
    const qint64 now = ShowClock::nowMs();
    QVariantMap level, heard;
    for (const Row &row : m_rows)
    {
        level.insert(row.input.name, levelOf(row, now));
        heard.insert(row.input.name, isHeard(row, now));
    }
    return { { QStringLiteral("level"), level }, { QStringLiteral("heard"), heard } };
}

bool LiveInputs::mayDrive(const Fixture *fx)
{
    return FixtureRest::takesStrobe(fx);
}

/****************************************************************************
 * Load & Save
 ****************************************************************************/

void LiveInputs::reset()
{
    // What arrives and has no row yet is the network's, not the last show's.
    const bool some = !m_rows.isEmpty();
    m_rows.clear();
    index();
    ++m_stamp;
    if (some)
        emit changed();
}

bool LiveInputs::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCLiveInputs)
        return false;
    m_rows.clear();
    index();
    int left = 0;
    while (root.readNextStartElement())
    {
        const QXmlStreamAttributes a = root.attributes();
        const bool isInput = root.name() == KXMLLiveInput;
        root.skipCurrentElement();
        if (!isInput)
            continue;
        auto number = [&a](const QString &key, double fallback) {
            bool ok = false;
            const double v = a.value(key).toDouble(&ok);
            return ok && std::isfinite(v) ? v : fallback;
        };
        Row row;
        row.input.name = OscValues::plainLabel(a.value(KXMLLiveInputName).toString());
        row.input.address = a.value(KXMLLiveInputAddress).toString();
        row.input.low = number(KXMLLiveInputLow, 0.0);
        row.input.high = number(KXMLLiveInputHigh, 1.0);
        row.input.quiet = a.value(KXMLLiveInputQuiet) == QLatin1String("hold") ? Holds : Falls;
        const QStringView kind = a.value(KXMLLiveInputKind);
        if ((!kind.isEmpty() && kind != QLatin1String("level")) || !problem(row.input).isEmpty())
        {
            ++left;
            continue;
        }
        m_rows << row;
        index();
    }
    if (left > 0)
        m_doc->appendToErrorLog(tr("%n live input(s) can't be read by this version and are left out.",
                                   nullptr, left));
    ++m_stamp;
    emit changed();
    return true;
}

bool LiveInputs::saveXML(QXmlStreamWriter *doc) const
{
    if (m_rows.isEmpty())
        return true;
    doc->writeStartElement(KXMLQLCLiveInputs);
    for (const Row &row : m_rows)
    {
        doc->writeStartElement(KXMLLiveInput);
        doc->writeAttribute(KXMLLiveInputName, row.input.name);
        doc->writeAttribute(KXMLLiveInputAddress, row.input.address);
        doc->writeAttribute(KXMLLiveInputKind, QStringLiteral("level"));
        if (row.input.low != 0.0)
            doc->writeAttribute(KXMLLiveInputLow, QString::number(row.input.low, 'g', 12));
        if (row.input.high != 1.0)
            doc->writeAttribute(KXMLLiveInputHigh, QString::number(row.input.high, 'g', 12));
        if (row.input.quiet == Holds)
            doc->writeAttribute(KXMLLiveInputQuiet, QStringLiteral("hold"));
        doc->writeEndElement();
    }
    doc->writeEndElement();
    return true;
}
