/*
  Q Light Controller Plus - qlcconsole
  onlinefixturelibrary.cpp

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

#include <QNetworkAccessManager>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSettings>
#include <QFileInfo>
#include <QDateTime>
#include <QDir>

#include "onlinefixturelibrary.h"

#define SETTINGS_ENABLED "FixtureLibrary/searchOnline"
#define DEFAULT_INDEX_URL \
    "https://raw.githubusercontent.com/sandinak/qlcconsole/fixture-library/fixture-index.json"

namespace
{
    const int kTimeoutMs = 20000;
    const qint64 kMaxAgeSecs = 24 * 3600;
    const qint64 kMaxIndexBytes = 64 * 1024 * 1024;
    const qint64 kMaxFileBytes = 1024 * 1024;

    QNetworkRequest request(const QUrl &url)
    {
        QNetworkRequest req(url);
        // Names the program and nothing more (no version, no machine).
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("qlcconsole"));
        req.setTransferTimeout(kTimeoutMs);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
        return req;
    }
}

OnlineFixtureLibrary::OnlineFixtureLibrary(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_indexUrl(defaultIndexUrl())
{
}

OnlineFixtureLibrary::~OnlineFixtureLibrary()
{
    for (QNetworkReply *r : {m_indexReply, m_fileReply})
        if (r != nullptr)
        {
            r->disconnect(this);
            r->abort();
            r->deleteLater();
        }
}

OnlineFixtureLibrary *OnlineFixtureLibrary::instance()
{
    static OnlineFixtureLibrary *lib = nullptr;
    if (lib == nullptr)
        lib = new OnlineFixtureLibrary(QCoreApplication::instance());
    return lib;
}

QUrl OnlineFixtureLibrary::defaultIndexUrl()
{
    const QString env = qEnvironmentVariable("QLC_FIXTURE_INDEX_URL");
    return QUrl(env.isEmpty() ? QStringLiteral(DEFAULT_INDEX_URL) : env);
}

bool OnlineFixtureLibrary::enabled()
{
    return QSettings().value(SETTINGS_ENABLED, false).toBool();
}

void OnlineFixtureLibrary::setEnabled(bool on)
{
    QSettings().setValue(SETTINGS_ENABLED, on);
}

QString OnlineFixtureLibrary::cacheFile()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    return QDir(dir).absoluteFilePath(QStringLiteral("fixture-index.json"));
}

bool OnlineFixtureLibrary::readCache()
{
    QFile f(cacheFile());
    if (!f.open(QIODevice::ReadOnly))
        return false;
    return m_index.parse(f.readAll());
}

void OnlineFixtureLibrary::load(bool force)
{
    if (m_index.isEmpty() && readCache())
        emit indexReady();

    const QFileInfo cached(cacheFile());
    const bool fresh = cached.exists()
        && cached.lastModified().secsTo(QDateTime::currentDateTime()) < kMaxAgeSecs;
    if ((fresh && !m_index.isEmpty() && !force) || m_indexReply != nullptr)
        return;

    m_indexReply = m_nam->get(request(m_indexUrl));
    connect(m_indexReply, &QNetworkReply::finished, this, &OnlineFixtureLibrary::slotIndexFinished);
}

void OnlineFixtureLibrary::slotIndexFinished()
{
    QNetworkReply *reply = m_indexReply;
    m_indexReply = nullptr;
    if (reply == nullptr)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        m_lastError = tr("The online fixture list couldn't be reached (%1).").arg(reply->errorString());
        emit indexFailed(m_lastError);
        return;
    }
    const QByteArray data = reply->read(kMaxIndexBytes);
    QString error;
    if (!m_index.parse(data, &error))
    {
        m_lastError = error;
        emit indexFailed(m_lastError);
        return;
    }
    QDir().mkpath(QFileInfo(cacheFile()).absolutePath());
    QSaveFile out(cacheFile());
    if (out.open(QIODevice::WriteOnly))
    {
        out.write(data);
        out.commit();
    }
    m_lastError.clear();
    emit indexReady();
}

void OnlineFixtureLibrary::download(const FixtureIndex::Entry &entry, QLCFixtureDefCache *cache)
{
    if (m_fileReply != nullptr)
    {
        m_fileReply->disconnect(this);
        m_fileReply->abort();
        m_fileReply->deleteLater();
    }
    m_pending = entry;
    m_pendingCache = cache;
    m_fileReply = m_nam->get(request(FixtureIndex::fileUrl(m_indexUrl, entry)));
    connect(m_fileReply, &QNetworkReply::finished, this, &OnlineFixtureLibrary::slotFileFinished);
}

void OnlineFixtureLibrary::slotFileFinished()
{
    QNetworkReply *reply = m_fileReply;
    m_fileReply = nullptr;
    if (reply == nullptr)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit failed(tr("%1 %2 couldn't be downloaded (%3).")
                        .arg(m_pending.manufacturer, m_pending.model, reply->errorString()));
        return;
    }
    const QByteArray data = reply->read(kMaxFileBytes + 1);
    QString error;
    QLCFixtureDef *def = data.size() > kMaxFileBytes ? nullptr
        : FixtureIndex::install(m_pendingCache, m_pending, data, &error);
    if (def == nullptr)
    {
        emit failed(error.isEmpty() ? tr("%1 %2 is too large to be a fixture definition.")
                                          .arg(m_pending.manufacturer, m_pending.model)
                                    : error);
        return;
    }
    emit installed(def);
}
