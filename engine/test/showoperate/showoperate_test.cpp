/*
  Q Light Controller Plus
  showoperate_test.cpp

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


#include <QtTest>
#include <QElapsedTimer>
#include <QBuffer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "showoperate_test.h"
#include "showoperate.h"
#include "doc.h"

void ShowOperate_Test::init()
{
    m_doc = new Doc(this);
}

void ShowOperate_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void ShowOperate_Test::aPinIsHashedAndChecked()
{
    QVERIFY(ShowPin::isValid("1234"));
    QVERIFY(ShowPin::isValid("12345678"));
    QVERIFY(!ShowPin::isValid("123"));
    QVERIFY(!ShowPin::isValid("123456789"));
    QVERIFY(!ShowPin::isValid("12a4"));
    QVERIFY(!ShowPin::isValid(" 1234"));

    const QString h = ShowPin::hash("4321");
    QVERIFY(h.startsWith("pbkdf2-sha256$"));
    QVERIFY(!h.contains("4321"));
    QVERIFY(ShowPin::verify("4321", h));
    QVERIFY(!ShowPin::verify("1234", h));
    QVERIFY(!ShowPin::verify("", h));
    // A fresh salt every time: the same PIN never hashes the same twice
    QVERIFY(ShowPin::hash("4321") != h);
}

void ShowOperate_Test::aBadHashOpensNothing()
{
    QVERIFY(!ShowPin::verify("1234", QString()));
    QVERIFY(!ShowPin::verify("1234", "1234"));
    QVERIFY(!ShowPin::verify("1234", "md5$1$abc$def"));
    QVERIFY(!ShowPin::verify("1234", "pbkdf2-sha256$0$c2FsdA==$AAAA"));
    QVERIFY(!ShowPin::verify("1234", "pbkdf2-sha256$x$c2FsdA==$AAAA"));
    QVERIFY(!ShowPin::verify("1234", "pbkdf2-sha256$1000$$AAAA"));
    // One that asks for hours of work is refused at once
    QElapsedTimer t;
    t.start();
    const QString whole = QString::fromLatin1(QByteArray(32, 'x').toBase64());
    for (const char *many : { "10000000", "2147483647" })
        QVERIFY(!ShowPin::verify("1234", QStringLiteral("pbkdf2-sha256$%1$c2FsdA==$%2").arg(QLatin1String(many), whole)));
    QVERIFY2(t.elapsed() < 500, qPrintable(QString::number(t.elapsed())));
    // A hash cut short
    const QString h = ShowPin::hash("1234");
    QVERIFY(!ShowPin::verify("1234", h.left(h.size() - 4)));
}

void ShowOperate_Test::setAndRemoveThePin()
{
    ShowOperate *op = m_doc->operateSettings();
    QVERIFY(op != nullptr);
    QVERIFY(!op->hasPin());
    QVERIFY(op->checkPin(QString()));       // no PIN: nothing to check
    QVERIFY(!m_doc->isModified());

    QSignalSpy spy(op, SIGNAL(settingsChanged()));
    QVERIFY(op->setPin("2468"));
    QVERIFY(op->hasPin());
    QVERIFY(op->checkPin("2468"));
    QVERIFY(!op->checkPin("1357"));
    QVERIFY(m_doc->isModified());
    QCOMPARE(spy.count(), 1);

    // Not a PIN: nothing changes
    m_doc->resetModified();
    const QString before = op->pinHash();
    QVERIFY(!op->setPin("12"));
    QCOMPARE(op->pinHash(), before);
    QVERIFY(!m_doc->isModified());
    QCOMPARE(spy.count(), 1);

    QVERIFY(op->setPin(QString()));
    QVERIFY(!op->hasPin());
    QVERIFY(m_doc->isModified());

    op->setOpenInOperate(true);
    QVERIFY(op->openInOperate());
    QCOMPARE(spy.count(), 3);
}

static QString saved(Doc *doc)
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    w.writeStartElement("Root");
    doc->operateSettings()->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
    return QString::fromUtf8(buf.data());
}

void ShowOperate_Test::savedWithTheShowOnlyWhenSet()
{
    ShowOperate *op = m_doc->operateSettings();
    QVERIFY(!saved(m_doc).contains("<Operate"));

    op->setOpenInOperate(true);
    QVERIFY(op->setPin("9753"));
    const QString xml = saved(m_doc);
    QVERIFY2(xml.contains("<Operate OpenIn=\"1\" PinHash=\"pbkdf2-sha256$"), qPrintable(xml));
    QVERIFY(!xml.contains("9753"));

    // Read back into another show
    Doc other(this);
    QXmlStreamReader r(xml);
    while (!r.atEnd() && !(r.isStartElement() && r.name() == QLatin1String("Operate")))
        r.readNext();
    QVERIFY(r.isStartElement());
    other.operateSettings()->loadXML(r);
    QVERIFY(other.operateSettings()->openInOperate());
    QVERIFY(other.operateSettings()->checkPin("9753"));
    QVERIFY(!other.operateSettings()->checkPin("0000"));
    QVERIFY(!other.isModified());

    // A new show forgets it
    m_doc->clearContents();
    QVERIFY(!op->openInOperate());
    QVERIFY(!op->hasPin());
    QVERIFY(!saved(m_doc).contains("<Operate"));
}

void ShowOperate_Test::remoteGoIsOffAndSavedOnlyWhenOn()
{
    ShowOperate *op = m_doc->operateSettings();
    QVERIFY(!op->remoteGo());
    QVERIFY(!saved(m_doc).contains("<Operate"));

    op->setRemoteGo(true);
    QVERIFY(m_doc->isModified());
    const QString xml = saved(m_doc);
    QVERIFY2(xml.contains("<Operate RemoteGo=\"1\""), qPrintable(xml));

    Doc other(this);
    QXmlStreamReader r(xml);
    while (!r.atEnd() && !(r.isStartElement() && r.name() == QLatin1String("Operate")))
        r.readNext();
    QVERIFY(r.isStartElement());
    other.operateSettings()->loadXML(r);
    QVERIFY(other.operateSettings()->remoteGo());
    QVERIFY(!other.isModified());

    // A handout never carries it
    ShowOperate::SaveOverride handout;
    op->setSaveOverride(&handout);
    QVERIFY(!saved(m_doc).contains("RemoteGo"));
    op->setSaveOverride(nullptr);

    // A new show forgets it
    m_doc->clearContents();
    QVERIFY(!op->remoteGo());
    QVERIFY(!saved(m_doc).contains("<Operate"));
}

void ShowOperate_Test::thePatchLockIsSavedOnlyWhenOn()
{
    ShowOperate *op = m_doc->operateSettings();
    QVERIFY(!op->lockPatch());
    QVERIFY(!saved(m_doc).contains("<Operate"));

    QSignalSpy spy(op, SIGNAL(settingsChanged()));
    op->setLockPatch(true);
    op->setLockPatch(true);
    QCOMPARE(spy.count(), 1);
    QVERIFY(m_doc->isModified());
    const QString xml = saved(m_doc);
    QVERIFY2(xml.contains("<Operate LockPatch=\"1\""), qPrintable(xml));

    Doc other(this);
    QSignalSpy loaded(other.operateSettings(), SIGNAL(settingsChanged()));
    QXmlStreamReader r(xml);
    while (!r.atEnd() && !(r.isStartElement() && r.name() == QLatin1String("Operate")))
        r.readNext();
    QVERIFY(r.isStartElement());
    other.operateSettings()->loadXML(r);
    QVERIFY(other.operateSettings()->lockPatch());
    QVERIFY(loaded.count() >= 1);           // the pages lock as the show opens
    QVERIFY(!other.isModified());

    // A handout keeps it: the students' copy is locked too.
    ShowOperate::SaveOverride handout;
    op->setSaveOverride(&handout);
    QVERIFY(saved(m_doc).contains("LockPatch=\"1\""));
    op->setSaveOverride(nullptr);

    // A new show is not locked
    m_doc->clearContents();
    QVERIFY(!op->lockPatch());
    QVERIFY(!saved(m_doc).contains("<Operate"));
}

/* Board Q441: going to Operate offers Before the House Opens first, unless
   the show says not to -- on by default, saved only when off. */
void ShowOperate_Test::preshowFirstIsOnAndSavedOnlyWhenOff()
{
    ShowOperate *op = m_doc->operateSettings();
    QVERIFY(op->preshowFirst());
    QVERIFY(!saved(m_doc).contains("<Operate"));

    op->setPreshowFirst(false);
    QVERIFY(m_doc->isModified());
    const QString xml = saved(m_doc);
    QVERIFY2(xml.contains("<Operate PreshowFirst=\"0\""), qPrintable(xml));

    Doc other(this);
    QVERIFY(other.operateSettings()->preshowFirst());
    QXmlStreamReader r(xml);
    while (!r.atEnd() && !(r.isStartElement() && r.name() == QLatin1String("Operate")))
        r.readNext();
    QVERIFY(r.isStartElement());
    other.operateSettings()->loadXML(r);
    QVERIFY(!other.operateSettings()->preshowFirst());
    QVERIFY(!other.isModified());

    // A handout offers it again
    ShowOperate::SaveOverride handout;
    op->setSaveOverride(&handout);
    QVERIFY(!saved(m_doc).contains("PreshowFirst"));
    op->setSaveOverride(nullptr);

    // A new show offers it again
    m_doc->clearContents();
    QVERIFY(op->preshowFirst());
    QVERIFY(!saved(m_doc).contains("<Operate"));
}

QTEST_MAIN(ShowOperate_Test)
