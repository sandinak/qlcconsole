/*
  Q Light Controller Plus - qlcconsole
  fixtureindex.cpp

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
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimeZone>

#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixtureindex.h"

namespace
{
    QString tr(const char *text)
    {
        return QCoreApplication::translate("FixtureIndex", text);
    }

    QString norm(const QString &text)
    {
        QString out;
        out.reserve(text.size());
        for (const QChar c : text)
            if (c.isLetterOrNumber())
                out += c.toLower();
        return out;
    }
}

bool FixtureIndex::parse(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
    {
        if (error)
            *error = tr("The fixture index isn't readable (%1).").arg(pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    const int format = root.value(QStringLiteral("format")).toInt();
    if (format != Format)
    {
        if (error)
            *error = tr("The fixture index is in format %1; this version reads format %2.")
                         .arg(format).arg(Format);
        return false;
    }

    QList<Entry> entries;
    const QJsonArray fixtures = root.value(QStringLiteral("fixtures")).toArray();
    entries.reserve(fixtures.size());
    for (const QJsonValue &v : fixtures)
    {
        const QJsonObject o = v.toObject();
        Entry e;
        e.source = o.value(QStringLiteral("source")).toString();
        e.manufacturer = o.value(QStringLiteral("manufacturer")).toString();
        e.model = o.value(QStringLiteral("model")).toString();
        e.type = o.value(QStringLiteral("type")).toString();
        e.file = o.value(QStringLiteral("file")).toString();
        e.url = o.value(QStringLiteral("url")).toString();
        e.sha256 = o.value(QStringLiteral("sha256")).toString().toLower();
        e.size = qint64(o.value(QStringLiteral("size")).toDouble());
        e.author = o.value(QStringLiteral("author")).toString();
        for (const QJsonValue &m : o.value(QStringLiteral("modes")).toArray())
        {
            Mode mode;
            mode.name = m.toObject().value(QStringLiteral("name")).toString();
            mode.channels = m.toObject().value(QStringLiteral("channels")).toInt();
            e.modes.append(mode);
        }
        // An entry without what install() needs is skipped, not fatal.
        if (e.manufacturer.isEmpty() || e.model.isEmpty() || e.url.isEmpty()
            || e.sha256.size() != 64)
            continue;
        entries.append(e);
    }

    QHash<QString, Source> sources;
    const QJsonObject so = root.value(QStringLiteral("sources")).toObject();
    for (auto it = so.begin(); it != so.end(); ++it)
    {
        const QJsonObject o = it.value().toObject();
        Source s;
        s.name = o.value(QStringLiteral("name")).toString();
        s.license = o.value(QStringLiteral("license")).toString();
        s.commit = o.value(QStringLiteral("commit")).toString();
        s.home = o.value(QStringLiteral("home")).toString();
        sources.insert(it.key(), s);
    }

    m_entries = entries;
    m_sources = sources;
    m_generated = root.value(QStringLiteral("generated")).toString();
    return true;
}

QDateTime FixtureIndex::generatedAt() const
{
    QDateTime t = QDateTime::fromString(m_generated, Qt::ISODate);
    if (t.isValid())
        t.setTimeZone(QTimeZone::UTC);
    return t;
}

bool FixtureIndex::isStale(const QDateTime &now, int days) const
{
    const QDateTime t = generatedAt();
    return !t.isValid() || t.addDays(days) < now;
}

QString FixtureIndex::sourceLabel(const QString &source)
{
    if (source == QLatin1String("qlcplus"))
        return tr("QLC+ library");
    if (source == QLatin1String("ofl"))
        return tr("Open Fixture Library");
    return source;
}

QList<FixtureIndex::Entry> FixtureIndex::search(const QString &text, int limit) const
{
    QStringList words;
    for (const QString &w : text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts))
    {
        const QString n = norm(w);
        if (!n.isEmpty())
            words << n;
    }
    QList<Entry> out;
    if (words.isEmpty() || (words.size() == 1 && words.first().size() < 2))
        return out;
    for (const Entry &e : m_entries)
    {
        const QString hay = norm(e.manufacturer) + QLatin1Char(' ') + norm(e.model);
        bool all = true;
        for (const QString &w : words)
            if (!hay.contains(w))
            {
                all = false;
                break;
            }
        if (all)
        {
            out.append(e);
            if (out.size() >= limit)
                break;
        }
    }
    return out;
}

QUrl FixtureIndex::fileUrl(const QUrl &indexUrl, const Entry &entry)
{
    const QUrl u(entry.url);
    return u.isRelative() ? indexUrl.resolved(u) : u;
}

QString FixtureIndex::sha256(const QByteArray &data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

QString FixtureIndex::check(const Entry &entry, const QByteArray &data)
{
    if (sha256(data) != entry.sha256)
        return tr("The file for %1 %2 isn't the one the fixture library lists "
                  "(its checksum differs), so it wasn't used.")
            .arg(entry.manufacturer, entry.model);

    QLCFixtureDef def;
    if (!def.loadXMLData(data))
        return tr("%1 %2 isn't a fixture definition qlcconsole can read.")
            .arg(entry.manufacturer, entry.model);
    if (def.modes().isEmpty())
        return tr("%1 %2 has no modes.").arg(entry.manufacturer, entry.model);
    for (const QLCFixtureMode *mode : def.modes())
        if (mode->channels().isEmpty())
            return tr("%1 %2: mode \"%3\" has no channels.")
                .arg(entry.manufacturer, entry.model, mode->name());
    if (norm(def.manufacturer()) != norm(entry.manufacturer)
        || norm(def.model()) != norm(entry.model))
        return tr("The file listed as %1 %2 describes %3 %4, so it wasn't used.")
            .arg(entry.manufacturer, entry.model, def.manufacturer(), def.model());
    return QString();
}

QString FixtureIndex::fileName(const Entry &entry)
{
    QString base = entry.manufacturer + QLatin1Char('-') + entry.model;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]+")), QStringLiteral("-"));
    base.replace(QRegularExpression(QStringLiteral("-{2,}")), QStringLiteral("-"));
    while (base.startsWith(QLatin1Char('-')) || base.startsWith(QLatin1Char('.')))
        base.remove(0, 1);
    if (base.isEmpty())
        base = QStringLiteral("fixture");
    return base + QStringLiteral(".qxf");
}

QLCFixtureDef *FixtureIndex::install(QLCFixtureDefCache *cache, const Entry &entry,
                                     const QByteArray &data, QString *error)
{
    if (cache == nullptr)
        return nullptr;
    const QString why = check(entry, data);
    if (!why.isEmpty())
    {
        if (error)
            *error = why;
        return nullptr;
    }

    // The file's own names are what the cache keys on.
    QLCFixtureDef probe;
    probe.loadXMLData(data);
    if (QLCFixtureDef *have = cache->fixtureDef(probe.manufacturer(), probe.model()))
        return have;

    /* Another light's file may have this name already ("Par 56" and "Par-56";
       capitals alone, on a Mac or Windows): it stays, this one gets a number. */
    const QDir folder = QLCFixtureDefCache::userDefinitionDirectory();
    const QString plain = fileName(entry);
    QString name = plain;
    for (int n = 2; folder.exists(name); ++n)
        name = QStringLiteral("%1-%2.qxf").arg(plain.chopped(4)).arg(n);
    if (!cache->storeFixtureDef(name, QString::fromUtf8(data)))
    {
        if (error)
            *error = tr("%1 %2 couldn't be saved in your Fixtures folder (%3).")
                         .arg(entry.manufacturer, entry.model,
                              QLCFixtureDefCache::userDefinitionDirectory().absolutePath());
        return nullptr;
    }
    QLCFixtureDef *def = cache->fixtureDef(probe.manufacturer(), probe.model());
    if (def == nullptr && error)
        *error = tr("%1 %2 was saved but didn't load.").arg(entry.manufacturer, entry.model);
    return def;
}
