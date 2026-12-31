/*
  Q Light Controller Plus - qlcconsole
  showstatus.cpp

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

#include <algorithm>

#include "showstatus.h"

ShowStatus::ShowStatus()
    : QObject(nullptr)
{
}

ShowStatus *ShowStatus::instance()
{
    static ShowStatus *inst = new ShowStatus();
    return inst;
}

void ShowStatus::setStatus(const QString &key, Severity severity, const QString &summary,
                           const QString &detail, const QStringList &items,
                           const QVariantList &itemData, const QStringList &itemGroups)
{
    Entry e;
    e.key = key;
    e.severity = severity;
    e.summary = summary;
    e.detail = detail;
    e.items = items;
    e.itemData = itemData;
    e.itemGroups = itemGroups;

    const QMap<QString, Entry>::const_iterator existing = m_entries.constFind(key);
    const bool isChange = existing == m_entries.constEnd() || !(existing.value() == e);

    m_entries.insert(key, e);
    if (isChange)
        emit changed();
}

bool ShowStatus::replace(const std::function<bool(const QString &key)> &owned, const QList<Entry> &entries)
{
    QMap<QString, Entry> now;
    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it)
        if (!owned(it.key()))
            now.insert(it.key(), it.value());
    for (const Entry &e : entries)
        now.insert(e.key, e);
    if (now == m_entries)
        return false;
    m_entries = now;
    emit changed();
    return true;
}

void ShowStatus::clearStatus(const QString &key)
{
    if (m_entries.remove(key) > 0)
        emit changed();
}

ShowStatus::Entry ShowStatus::worst() const
{
    Entry best;
    best.severity = Ok;

    for (QMap<QString, Entry>::const_iterator it = m_entries.constBegin();
         it != m_entries.constEnd(); ++it)
    {
        if (it.value().severity > best.severity)
            best = it.value();
    }

    return best;
}

QList<ShowStatus::Entry> ShowStatus::allEntries() const
{
    QList<Entry> list = m_entries.values();
    // The worst first, and of those the one that explains the most.
    auto explains = [](const Entry &e) {
        qsizetype n = 0;
        for (const Part &p : e.parts)
            n += p.items.size();
        return n;
    };
    std::stable_sort(list.begin(), list.end(), [&explains](const Entry &a, const Entry &b) {
        return a.severity != b.severity ? a.severity > b.severity : explains(a) > explains(b);
    });
    return list;
}

void ShowStatus::setAcceptedTest(const AcceptedTest &test)
{
    m_accepted = test;
}

bool ShowStatus::isAccepted(const Entry &entry) const
{
    return entry.severity != Ok && m_accepted && m_accepted(entry);
}

QStringList ShowStatus::acceptedKeys() const
{
    QStringList keys;
    for (const Entry &e : m_entries)
        if (isAccepted(e))
            keys << e.key;
    return keys;
}

void ShowStatus::setAction(const QString &key, const QString &label, const Action &action)
{
    QList<QPair<QString, Action> > list;
    if (!label.isEmpty() && action)
        list << qMakePair(label, action);
    m_actions.insert(key, list);
}

void ShowStatus::addAction(const QString &key, const QString &label, const Action &action)
{
    if (!label.isEmpty() && action)
        m_actions[key] << qMakePair(label, action);
}

void ShowStatus::removeAction(const QString &key, const QString &label)
{
    if (m_actions.contains(key))
        m_actions[key].removeIf([&label](const QPair<QString, Action> &a) { return a.first == label; });
}

void ShowStatus::setActionAnyLevel(const QString &key, const QString &label)
{
    if (!m_anyLevel.value(key).contains(label))
        m_anyLevel[key] << label;
}

QString ShowStatus::actionLabel(const QString &key) const
{
    const QList<QPair<QString, Action> > list = m_actions.value(actionKey(key));
    return list.isEmpty() ? QString() : list.first().first;
}

QStringList ShowStatus::actionLabels(const QString &key) const
{
    QStringList out;
    foreach (const auto &a, m_actions.value(actionKey(key)))
        out << a.first;
    return out;
}

namespace
{
ShowStatus::LevelShown s_levelShown;
ShowStatus::LevelOffer s_levelOffer;
}

void ShowStatus::setLevelGate(const LevelShown &shown, const LevelOffer &offer)
{
    s_levelShown = shown;
    s_levelOffer = offer;
}

void ShowStatus::setActionLevel(const QString &key, const QString &levelKey)
{
    if (levelKey.isEmpty())
        m_actionLevels.remove(key);
    else
        m_actionLevels.insert(key, levelKey);
}

QString ShowStatus::actionLevel(const QString &key) const
{
    return m_actionLevels.value(actionKey(key));
}

bool ShowStatus::actionShown(const QString &key) const
{
    const QString level = m_actionLevels.value(actionKey(key));
    return level.isEmpty() || !s_levelShown || s_levelShown(level);
}

bool ShowStatus::runAction(const QString &key, QWidget *parent, const QVariantList &items, int index) const
{
    const QList<QPair<QString, Action> > list = m_actions.value(actionKey(key));
    if (index < 0 || index >= list.size() || !list.at(index).second)
        return false;
    /* A fix that opens a place the level hides is never a dead end, and
       never a way round the level: the notice says it, with the switch. */
    if (!actionShown(key) && !m_anyLevel.value(actionKey(key)).contains(list.at(index).first))
    {
        if (s_levelOffer)
            s_levelOffer(m_actionLevels.value(actionKey(key)));
        return true;
    }
    list.at(index).second(parent, items);
    return true;
}
