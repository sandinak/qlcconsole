/*
  Q Light Controller Plus
  fixtureeditorlink.cpp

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

#if defined(WIN32) || defined(_WIN32)
#include <windows.h>
#endif

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

#include "fixtureeditorlink.h"

#if defined(Q_OS_MACOS)
// fixtureeditorlink_mac.mm
void fixtureEditorComeForward(qint64 pid);
#endif

static QString s_serverName;

static QString serverName()
{
    return s_serverName.isEmpty() ? FixtureEditorLink::defaultServerName() : s_serverName;
}

void FixtureEditorLink::setServerName(const QString &name)
{
    s_serverName = name;
}

static bool sendLine(QLocalSocket &socket, const QJsonObject &message, int timeoutMs)
{
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
    return socket.waitForBytesWritten(timeoutMs);
}

FixtureEditorLink::State FixtureEditorLink::ask(int timeoutMs)
{
    State state;
    // Off screen is a test: the editor of whoever is at the computer is not its.
    if (s_serverName.isEmpty() && QGuiApplication::platformName() == QLatin1String("offscreen"))
        return state;
    QElapsedTimer clock;
    clock.start();
    QLocalSocket socket;
    if (!sendLine(socket, { { QStringLiteral("list"), true } }, timeoutMs))
        return state;

    QByteArray answer;
    while (!answer.contains('\n'))
    {
        const int left = timeoutMs - int(clock.elapsed());
        if (left <= 0 || !socket.waitForReadyRead(left))
            return state;
        answer += socket.readAll();
    }

    const QJsonDocument doc = QJsonDocument::fromJson(answer.left(answer.indexOf('\n')));
    if (!doc.isObject())
        return state;
    state.running = true;
    state.pid = doc.object().value(QStringLiteral("pid")).toInteger();
    const QJsonArray open = doc.object().value(QStringLiteral("open")).toArray();
    for (const QJsonValue &v : open)
        state.open << Definition{ v.toObject().value(QStringLiteral("id")).toInt(),
                                  v.toObject().value(QStringLiteral("name")).toString() };
    return state;
}

bool FixtureEditorLink::show(const State &state, int id)
{
#if defined(Q_OS_WIN)
    /* Windows lets only the program in front hand the front to another. */
    if (state.pid > 0)
        AllowSetForegroundWindow(DWORD(state.pid));
#endif
    QLocalSocket socket;
    if (!sendLine(socket, { { QStringLiteral("show"), id } }, 500))
        return false;
#if defined(Q_OS_MACOS)
    // So does macOS, from 14 on.
    if (state.pid > 0)
        fixtureEditorComeForward(state.pid);
#else
    Q_UNUSED(state)
#endif
    return true;
}
