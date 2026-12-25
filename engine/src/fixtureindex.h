/*
  Q Light Controller Plus - qlcconsole
  fixtureindex.h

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

#ifndef FIXTUREINDEX_H
#define FIXTUREINDEX_H

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QList>
#include <QHash>
#include <QUrl>

#include "qlcengine_export.h"

class QLCFixtureDefCache;
class QLCFixtureDef;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The online fixture library's index (tools/fixture-index.py builds it,
 * .github/workflows/fixture-index.yml publishes it): which definitions the
 * QLC+ fixture library and the Open Fixture Library offer, where each file
 * is and its SHA-256. No network here: the UI fetches the bytes
 * (OnlineFixtureLibrary) and this checks and installs them.
 *
 * A downloaded file reaches a show only after install(): its SHA-256 matches
 * the index, it loads in our engine, it is the fixture the index named, and
 * it is then written to the user's Fixtures folder, so the show embeds it
 * on save like any other definition (ShowEmbedding).
 */
class QLC_ENGINE_EXPORT FixtureIndex
{
public:
    struct Mode
    {
        QString name;
        int channels = 0;
    };

    struct Entry
    {
        QString source;         ///< "qlcplus" or "ofl"
        QString manufacturer;
        QString model;
        QString type;
        QList<Mode> modes;
        QString file;           ///< path in its source: "Showtec/Showtec-Acrobat.qxf"
        QString url;            ///< absolute, or relative to the index
        QString sha256;         ///< lower-case hex
        qint64 size = 0;
        QString author;
    };

    struct Source
    {
        QString name;           ///< "QLC+ fixture library"
        QString license;
        QString commit;
        QString home;
    };

    /** The index format this build reads. */
    static const int Format = 1;

    /** Parse fixture-index.json. False (and @p error) when it is not an
     *  index this build can read; the previous contents are then kept. */
    bool parse(const QByteArray &json, QString *error = nullptr);

    bool isEmpty() const { return m_entries.isEmpty(); }
    const QList<Entry> &entries() const { return m_entries; }
    QHash<QString, Source> sources() const { return m_sources; }
    QString generated() const { return m_generated; }

    /** When the index was built (UTC); invalid when it doesn't say. */
    QDateTime generatedAt() const;
    /** Built more than @p days before @p now (or doesn't say when): the
     *  nightly job has stopped publishing, and Add Fixture says so. */
    bool isStale(const QDateTime &now, int days = StaleDays) const;
    static const int StaleDays = 7;

    /** A source's display name: "QLC+ library", "Open Fixture Library". */
    static QString sourceLabel(const QString &source);

    /** Entries whose manufacturer + model hold every word of @p text, case
     *  aside; at most @p limit. Words shorter than 2 letters match nothing
     *  on their own. */
    QList<Entry> search(const QString &text, int limit = 200) const;

    /** Where @p entry is fetched from: its url, resolved against the
     *  index's own address when relative. */
    static QUrl fileUrl(const QUrl &indexUrl, const Entry &entry);

    /** Hex SHA-256 of @p data, lower case. */
    static QString sha256(const QByteArray &data);

    /** The checks a download passes before it is used: the SHA-256 is the
     *  index's, it loads as a fixture definition in our engine, and it is
     *  the manufacturer and model the index named. Empty when it passes,
     *  else the reason, for a person. */
    static QString check(const Entry &entry, const QByteArray &data);

    /** check(), then store @p data in the user's Fixtures folder and load
     *  it into @p cache. Returns the cache's definition, or null with
     *  @p error. A definition the cache already has (same manufacturer and
     *  model) is returned as it is: nothing is overwritten -- a newer copy
     *  is Definition Updates' business. */
    static QLCFixtureDef *install(QLCFixtureDefCache *cache, const Entry &entry,
                                  const QByteArray &data, QString *error = nullptr);

    /** The file name install() writes: "Manufacturer-Model.qxf", only
     *  letters, digits, '-', '_' and '.'. */
    static QString fileName(const Entry &entry);

private:
    QList<Entry> m_entries;
    QHash<QString, Source> m_sources;
    QString m_generated;
};

/** @} */

#endif
