/*
  Q Light Controller Plus - qlcconsole
  os2l_test.cpp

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

#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>
#include <vector>

#include "os2l_test.h"

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "os2lplugin.h"
#undef private
#undef protected

namespace
{
/** The plugin listening on a free port, and what it reported. */
struct Listening
{
    OS2LPlugin plugin;
    struct Heard { quint32 universe, channel; int value; QString key; };
    QList<Heard> heard;

    Listening()
    {
        plugin.init();
        QObject::connect(&plugin, &QLCIOPlugin::valueChanged, &plugin,
                         [this](quint32 universe, quint32, quint32 channel, uchar value, const QString &key) {
            heard << Heard{ universe, channel, value, key };
        });
        /* A port free a moment ago can be taken before the plugin opens it
           (another test program, overlapping gates): then another one. */
        for (int i = 0; i < 10 && !listening(); ++i)
        {
            {
                QTcpServer probe;
                probe.listen(QHostAddress::Any);
                plugin.m_hostPort = probe.serverPort();
            }
            plugin.closeInput(0, 3);
            plugin.openInput(0, 3);
        }
    }

    bool listening() const { return plugin.m_tcpServer != nullptr && plugin.m_tcpServer->isListening(); }

    std::unique_ptr<QTcpSocket> connection()
    {
        std::unique_ptr<QTcpSocket> s(new QTcpSocket);
        s->connectToHost(QHostAddress::LocalHost, plugin.m_hostPort);
        s->waitForConnected(5000);
        return s;
    }
};
}

void OS2L_Test::buttonsCommandsAndBeats()
{
    Listening l;
    QVERIFY(l.plugin.m_tcpServer->isListening());
    auto s = l.connection();
    s->write("{\"evt\":\"btn\",\"name\":\"Drop\",\"state\":\"on\"}{\"evt\":\"btn\",\"name\":\"Drop\",\"state\":\"off\"}"
             "{\"evt\":\"beat\",\"pos\":12}{\"evt\":\"other\"}{not json}"
             "{\"evt\":\"cmd\",\"id\":7,\"param\":42.5}");
    QTRY_COMPARE(l.heard.size(), 4);
    QCOMPARE(l.heard.at(0).universe, 3u);
    QCOMPARE(l.heard.at(0).key, QString("Drop"));
    QCOMPARE(l.heard.at(0).value, 255);
    QCOMPARE(l.heard.at(1).channel, l.heard.at(0).channel);
    QCOMPARE(l.heard.at(1).value, 0);
    QCOMPARE(l.heard.at(2).channel, 8341u);
    QCOMPARE(l.heard.at(3).channel, 7u);
    QCOMPARE(l.heard.at(3).value, 42);
    QCOMPARE(l.heard.at(3).key, QString("cmd7"));

    // A number that is no channel is no message; a level stays a level.
    l.heard.clear();
    s->write("{\"evt\":\"cmd\",\"id\":-1,\"param\":9}{\"evt\":\"cmd\",\"id\":70000,\"param\":9}{\"evt\":\"cmd\",\"param\":9}"
             "{\"evt\":\"cmd\",\"id\":8,\"param\":1e300}{\"evt\":\"cmd\",\"id\":9,\"param\":-5}");
    QTRY_COMPARE(l.heard.size(), 2);
    QCOMPARE(l.heard.at(0).value, 255);
    QCOMPARE(l.heard.at(1).value, 0);
}

void OS2L_Test::eachConnectionHasItsOwnMessages()
{
    Listening l;
    auto a = l.connection(), b = l.connection();
    a->write("{\"evt\":\"btn\",\"name\":\"fro");
    QVERIFY(a->waitForBytesWritten(5000));
    QTest::qWait(50);
    b->write("{\"evt\":\"cmd\",\"id\":5,\"param\":1}");
    QTRY_COMPARE(l.heard.size(), 1);
    QCOMPARE(l.heard.at(0).channel, 5u);
    a->write("m a\",\"state\":\"on\"}");
    QTRY_COMPARE(l.heard.size(), 2);
    QCOMPARE(l.heard.at(1).key, QString("from a"));

    // Half a message, then gone: the next one starts clean, and nothing is kept.
    b->write("{\"evt\":\"btn\",\"name\":\"half");
    QVERIFY(b->waitForBytesWritten(5000));
    b->disconnectFromHost();
    QTRY_COMPARE(l.plugin.m_tcpServer->findChildren<QTcpSocket *>().size(), 1);
    auto c = l.connection();
    c->write("{\"evt\":\"cmd\",\"id\":6,\"param\":1}");
    QTRY_COMPARE(l.heard.size(), 3);
    QCOMPARE(l.heard.at(2).channel, 6u);
}

void OS2L_Test::whatItKeepsHasALimit()
{
    Listening l;
    auto s = l.connection();
    const QByteArray noEnd(1024 * 1024, 'x');
    s->write(noEnd);
    QTRY_VERIFY(s->state() == QAbstractSocket::UnconnectedState);

    for (int i = 0; i < 6000; ++i)
        l.plugin.getHash(QStringLiteral("name %1").arg(i));
    QVERIFY(l.plugin.m_hashMap.size() <= 4096);
    QCOMPARE(l.plugin.getHash(QStringLiteral("name 5999")), l.plugin.getHash(QStringLiteral("name 5999")));

    // Many left open: the newest is still heard.
    std::vector<std::unique_ptr<QTcpSocket>> open;
    for (int i = 0; i < 30; ++i)
        open.push_back(l.connection());
    l.heard.clear();
    open.back()->write("{\"evt\":\"beat\"}");
    QTRY_COMPARE(l.heard.size(), 1);
    QTRY_VERIFY(l.plugin.m_tcpServer->findChildren<QTcpSocket *>().size() <= 8);
}

void OS2L_Test::openingTwiceListensOnce()
{
    Listening l;
    QVERIFY(l.plugin.openInput(0, 4));
    QVERIFY(l.plugin.m_tcpServer->isListening());
    QTRY_COMPARE(l.plugin.findChildren<QTcpServer *>().size(), 1);
    auto s = l.connection();
    s->write("{\"evt\":\"beat\"}");
    QTRY_COMPARE(l.heard.size(), 1);
    QCOMPARE(l.heard.at(0).universe, 4u);
    l.plugin.closeInput(0, 4);
    QVERIFY(l.plugin.m_tcpServer == nullptr);
    QTRY_VERIFY(s->state() == QAbstractSocket::UnconnectedState);
}

QTEST_MAIN(OS2L_Test)
