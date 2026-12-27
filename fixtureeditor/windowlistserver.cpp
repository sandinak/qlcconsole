/*
  Q Light Controller Plus
  windowlistserver.cpp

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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

#include "windowlistserver.h"

WindowListServer::WindowListServer(std::function<List()> list, std::function<void(int)> show,
                                   QObject *parent)
    : QObject(parent)
    , m_list(std::move(list))
    , m_show(std::move(show))
    , m_server(new QLocalServer(this))
{
    connect(m_server, &QLocalServer::newConnection, this, [this]() {
        while (QLocalSocket *client = m_server->nextPendingConnection())
        {
            connect(client, &QLocalSocket::readyRead, this, [this, client]() { read(client); });
            connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            read(client);       // what came with the connection
        }
    });
}

bool WindowListServer::listen(const QString &name)
{
    QLocalServer::removeServer(name);
    return m_server->listen(name);
}

void WindowListServer::read(QLocalSocket *client)
{
    while (client->canReadLine())
    {
        const QJsonObject message = QJsonDocument::fromJson(client->readLine()).object();
        if (message.contains(QStringLiteral("show")))
            m_show(message.value(QStringLiteral("show")).toInt());
        if (message.contains(QStringLiteral("list")) == false)
            continue;

        QJsonArray open;
        const List list = m_list();
        for (const QPair<int, QString> &one : list)
            open << QJsonObject{ { QStringLiteral("id"), one.first },
                                 { QStringLiteral("name"), one.second } };
        const QJsonObject answer{ { QStringLiteral("pid"), QCoreApplication::applicationPid() },
                                  { QStringLiteral("open"), open } };
        client->write(QJsonDocument(answer).toJson(QJsonDocument::Compact) + '\n');
        client->flush();
    }
}
