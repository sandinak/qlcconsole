/*
  Q Light Controller Plus
  devicehttp.h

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

#ifndef DEVICEHTTP_H
#define DEVICEHTTP_H

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

/**
 * What a WLED (or another small device on the show network) is asked over
 * HTTP. Whatever answers at its address is not trusted to be one:
 *
 *  - only http://<host>/json/... is asked: an "IP address" in a show that
 *    holds more than an address asks nothing;
 *  - the answer is a small JSON: past kMost it is given up, and so is one
 *    not whole after kTotalMs (setTransferTimeout() counts silence only);
 *  - a redirect is not followed.
 *
 * A request given up ends as any failed one does: finished(), with an error.
 */
class DeviceHttp final : public QNetworkAccessManager
{
public:
    static constexpr qint64 kMost = 1024 * 1024;
    static constexpr int kTotalMs = 10000;

    explicit DeviceHttp(QObject *parent = nullptr)
        : QNetworkAccessManager(parent)
    {
    }

    /** The longest one request may take in all (tests make it quick) */
    void setTotalMs(int ms) { m_totalMs = ms; }

    /** @a url is one a device is asked at */
    static bool isDeviceUrl(const QUrl &url)
    {
        return url.isValid() && url.scheme() == QLatin1String("http") && !url.host().isEmpty()
                && url.userInfo().isEmpty() && url.path().startsWith(QLatin1String("/json/"));
    }

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request, QIODevice *data) override
    {
        QNetworkRequest req(request);
        if (!isDeviceUrl(req.url()))
            req.setUrl(QUrl());             // finished() with an error, asking nobody
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        QNetworkReply *reply = QNetworkAccessManager::createRequest(op, req, data);
        // No more than this is ever held; full, it is too much.
        reply->setReadBufferSize(kMost);
        QObject::connect(reply, &QIODevice::readyRead, reply, [reply]() {
            if (reply->bytesAvailable() >= kMost)
                reply->abort();
        });
        QTimer::singleShot(m_totalMs, reply, [reply]() {
            if (reply->isRunning())
                reply->abort();
        });
        return reply;
    }

private:
    int m_totalMs = kTotalMs;
};

#endif
