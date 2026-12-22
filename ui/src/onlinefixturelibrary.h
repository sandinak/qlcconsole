/*
  Q Light Controller Plus - qlcconsole
  onlinefixturelibrary.h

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

#ifndef ONLINEFIXTURELIBRARY_H
#define ONLINEFIXTURELIBRARY_H

#include <QObject>
#include <QString>
#include <QUrl>

#include "fixtureindex.h"
#include "qlcui_export.h"

class QNetworkAccessManager;
class QNetworkReply;
class QLCFixtureDefCache;
class QLCFixtureDef;

/**
 * "Search online" in Add Fixture: the fixture definitions the QLC+ fixture
 * library and the Open Fixture Library offer, through the index this
 * project publishes nightly (docs/features/fixture-library.md). Fetches the
 * index (kept for a day in the cache folder, so a venue with no network
 * still searches yesterday's list) and a chosen file, which FixtureIndex
 * checks and installs in the user's Fixtures folder.
 *
 * Nothing here runs until a person turns "Search online" on. The default
 * address is overridden with QLC_FIXTURE_INDEX_URL (tests use a file:
 * URL).
 */
class QLC_UI_EXPORT OnlineFixtureLibrary : public QObject
{
    Q_OBJECT

public:
    explicit OnlineFixtureLibrary(QObject *parent = nullptr);
    ~OnlineFixtureLibrary();

    /** The one shared instance (the index is kept between dialogs). */
    static OnlineFixtureLibrary *instance();

    static QUrl defaultIndexUrl();
    QUrl indexUrl() const { return m_indexUrl; }
    void setIndexUrl(const QUrl &url) { m_indexUrl = url; }

    /** "Search online" is remembered (QSettings), off by default. */
    static bool enabled();
    static void setEnabled(bool on);

    const FixtureIndex &index() const { return m_index; }
    bool isLoading() const { return m_indexReply != nullptr; }
    QString lastError() const { return m_lastError; }

    /** Read the cached index, then fetch a fresh one when the cache is
     *  missing, over a day old, or @p force. indexReady() or indexFailed()
     *  follows (indexReady() at once too when the cache was read). */
    void load(bool force = false);

    /** Fetch @p entry's file and install it into @p cache. installed() or
     *  failed() follows. One download at a time; a new one cancels the
     *  last. */
    void download(const FixtureIndex::Entry &entry, QLCFixtureDefCache *cache);
    bool isDownloading() const { return m_fileReply != nullptr; }

    static QString cacheFile();

signals:
    void indexReady();
    void indexFailed(const QString &reason);
    void installed(QLCFixtureDef *def);
    void failed(const QString &reason);

private slots:
    void slotIndexFinished();
    void slotFileFinished();

private:
    bool readCache();

    QNetworkAccessManager *m_nam;
    QNetworkReply *m_indexReply = nullptr;
    QNetworkReply *m_fileReply = nullptr;
    QUrl m_indexUrl;
    FixtureIndex m_index;
    FixtureIndex::Entry m_pending;
    QLCFixtureDefCache *m_pendingCache = nullptr;
    QString m_lastError;
};

#endif
