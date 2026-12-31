/*
  Q Light Controller Plus - qlcconsole
  messagelog.cpp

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

#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>

#include "messagelog.h"

MessageLog::MessageLog()
    : QObject(nullptr)
{
}

MessageLog *MessageLog::instance()
{
    static MessageLog *inst = new MessageLog();
    return inst;
}

qint64 MessageLog::add(const QString &text, bool problem)
{
    if (text.trimmed().isEmpty())
        return 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();     // wall clock: the list says when
    int at = -1;
    for (int i = m_entries.size() - 1; i >= 0 && at < 0; --i)
        if (m_entries.at(i).problem && !m_entries.at(i).seen && m_entries.at(i).text == text)
            at = i;
    if (at >= 0 && !problem && now - m_entries.at(at).msecs < 2000)
        return m_entries.at(at).id;
    if (at < 0 && !m_entries.isEmpty() && m_entries.last().text == text && m_entries.last().problem == problem
        && now - m_entries.last().msecs < kRepeatMs)
        at = m_entries.size() - 1;

    Entry e;
    if (at >= 0)
    {
        e = m_entries.takeAt(at);
        e.count++;
    }
    else
    {
        e.id = ++m_lastId;
        e.text = text;
    }
    e.msecs = now;
    e.problem = e.problem || problem;
    if (problem)
        e.seen = false;
    m_entries << e;

    // The oldest go, a problem nobody has seen last.
    for (int i = 0; m_entries.size() > kSize; )
    {
        if (i >= m_entries.size())
            m_entries.removeFirst();
        else if (m_entries.at(i).problem && !m_entries.at(i).seen)
            ++i;
        else
            m_entries.removeAt(i);
    }
    emit added(text, problem);
    emit changed();
    return e.id;
}

MessageLog::Entry MessageLog::entry(qint64 id) const
{
    for (const Entry &e : m_entries)
        if (e.id == id)
            return e;
    return Entry();
}

int MessageLog::unseenProblems(const QList<qint64> &except) const
{
    int n = 0;
    for (const Entry &e : m_entries)
        if (e.problem && !e.seen && !except.contains(e.id))
            ++n;
    return n;
}

void MessageLog::markSeen(qint64 id)
{
    for (Entry &e : m_entries)
        if (e.id == id && !e.seen)
        {
            e.seen = true;
            emit changed();
            return;
        }
}

void MessageLog::markAnswered(const QString &text)
{
    // One entry at most: the same words again are counted on it (add()).
    for (const Entry &e : std::as_const(m_entries))
        if (e.problem && !e.seen && e.text == text)
        {
            markSeen(e.id);
            return;
        }
}

void MessageLog::markAllSeen()
{
    bool any = false;
    for (Entry &e : m_entries)
    {
        any = any || !e.seen;
        e.seen = true;
    }
    if (any)
        emit changed();
}

void MessageLog::clear()
{
    if (m_entries.isEmpty())
        return;
    m_entries.clear();
    emit changed();
}

QString MessageLog::line(const Entry &e)
{
    const QDateTime at = QDateTime::fromMSecsSinceEpoch(e.msecs);
    const bool half = QLocale().timeFormat(QLocale::ShortFormat).contains(QLatin1Char('A'), Qt::CaseInsensitive);
    QString when = QLocale().toString(at.time(), half ? QStringLiteral("h:mm:ss AP") : QStringLiteral("HH:mm:ss"));
    if (at.date() != QDate::currentDate())
        when = QLocale().toString(at.date(), QStringLiteral("d MMM ")) + when;
    const QString words = QStringLiteral("%1   %2").arg(when, e.text);
    return e.count > 1 ? QCoreApplication::translate("MessageLog", "%1  (%2 times)").arg(words).arg(e.count) : words;
}
