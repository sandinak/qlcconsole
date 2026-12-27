/*
  Q Light Controller Plus - Test Unit
  modifierwalk_test.cpp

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

#include <QRegularExpression>
#include <QTemporaryDir>
#include <QApplication>
#include <QFileInfo>
#include <QtTest>
#include <QFile>
#include <QDir>
#include <memory>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "app.h"
#undef private
#include "channelmodifier.h"
#include "fixture.h"
#include "doc.h"
#include "qlcconfig.h"
#include "qlcmodifierscache.h"
#include "showembedding.h"

#include "modifierwalk_test.h"

namespace
{
    const QString kName = QStringLiteral("LED-No Strobe");

    QByteArray limiter()
    {
        return QByteArrayLiteral("<?xml version='1.0' encoding='UTF-8'?>\n<!DOCTYPE ChannelModifier>\n"
                                 "<ChannelModifier xmlns=\"http://www.qlcplus.org/ChannelModifier\">\n"
                                 " <Name>LED-No Strobe</Name>\n"
                                 " <Handler Original=\"0\" Modified=\"0\"/>\n"
                                 " <Handler Original=\"255\" Modified=\"134\"/>\n</ChannelModifier>\n");
    }

    QByteArray read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    bool write(const QString &path, const QByteArray &bytes)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
    }

    /* QLC+'s own folder for modifiers, under the test's HOME. */
    QString legacyModifiers(const QString &home)
    {
#if defined(WIN32) || defined(Q_OS_WIN)
        return home + QStringLiteral("/QLC+/ModifiersTemplates");
#elif defined(__APPLE__) || defined(Q_OS_MAC)
        return home + QStringLiteral("/Library/Application Support/QLC+/ModifiersTemplates");
#else
        return home + QStringLiteral("/.qlcplus/modifierstemplates");
#endif
    }

    /* As a show saved before shows carried modifiers: the names only. */
    QByteArray namesOnly(const QByteArray &show)
    {
        static const QRegularExpression carried(
            QStringLiteral("<ChannelModifier Name=.*?\\]\\]></ChannelModifier>"),
            QRegularExpression::DotMatchesEverythingOption);
        return QString::fromUtf8(show).remove(carried).toUtf8();
    }
}

void ModifierWalk_Test::initTestCase()
{
    /* A home of its own, set up as QLC+ left it. Here, not in main():
       common/testsettings.cpp gives every test program a new HOME when the
       application object is made. */
    QVERIFY(m_home.isValid());
    qputenv("HOME", m_home.path().toLocal8Bit());
    qputenv("USERPROFILE", m_home.path().toLocal8Bit());
    const QString legacy = legacyModifiers(m_home.path());
    QVERIFY(QDir().mkpath(legacy));
    const QString given = qEnvironmentVariable("QLC_WALK_MODIFIERS");
    if (given.isEmpty())
        QVERIFY(write(legacy + "/LED-No Strobe.qxmt", limiter()));
    else
        for (const QFileInfo &fi : QDir(given).entryInfoList({ "*.qxmt" }, QDir::Files))
            QVERIFY(QFile::copy(fi.canonicalFilePath(), legacy + "/" + fi.fileName()));

    m_app = new App();
    m_app->init();
}

void ModifierWalk_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void ModifierWalk_Test::aLinkedModifierGoesIntoTheShow()
{
    Doc *doc = m_app->doc();
    QTemporaryDir dir;
    const QString older = dir.filePath("older.qlcc");
    const QString saved = dir.filePath("saved.qlcc");

    // At start the App linked QLC+'s files into its own folder (Windows: copied).
    const QDir user = QLCModifiersCache::userTemplateDirectory();
    const QFileInfoList files = user.entryInfoList();
    QVERIFY2(!files.isEmpty(), qPrintable("no modifiers in " + user.absolutePath()));
#if !defined(WIN32) && !defined(Q_OS_WIN)
    for (const QFileInfo &fi : files)
        QVERIFY2(fi.isSymLink(), qPrintable(fi.filePath()));
#endif

    const QString given = qEnvironmentVariable("QLC_WALK_SHOW");
    if (given.isEmpty())
    {
        ChannelModifier *mod = doc->modifiersCache()->modifier(kName);
        QVERIFY(mod != nullptr);
        QCOMPARE(mod->type(), ChannelModifier::UserTemplate);
        Fixture *fx = new Fixture(doc);
        fx->setName("LM70 #1");
        fx->setChannels(3);
        fx->setChannelModifier(2, mod);
        QVERIFY(doc->addFixture(fx));
        QCOMPARE(m_app->saveXML(older), QFile::NoError);
        QVERIFY(write(older, namesOnly(read(older))));
        m_app->clearDocument();
    }
    else
        QVERIFY(write(older, namesOnly(read(given))));
    QVERIFY(!read(older).contains("<ChannelModifier Name="));

    QCOMPARE(m_app->loadXML(older), QFile::NoError);

    // What the lights use, and whether this computer has it.
    QMap<QString, ChannelModifier *> used;
    for (Fixture *fx : doc->fixtures())
    {
        QVERIFY2(fx->missingModifierChannels().isEmpty(),
                 qPrintable(fx->name() + ": its modifier has no file on this computer"));
        const QMap<quint32, ChannelModifier *> mods = fx->channelModifiers();
        for (ChannelModifier *mod : mods)
            if (mod->type() == ChannelModifier::UserTemplate)
                used.insert(mod->name(), mod);
    }
    QVERIFY2(!used.isEmpty(), "no light in the show uses a modifier of the user's own");

    QCOMPARE(m_app->saveXML(saved), QFile::NoError);
    const QByteArray bytes = read(saved);
    for (const QString &name : used.keys())
        QVERIFY2(bytes.contains("<ChannelModifier Name=\"" + name.toHtmlEscaped().toUtf8() + "\""),
                 qPrintable(name + " is not in the saved show"));

    // Another computer, with none of the files: the show's copy is the same curve.
    Doc other(nullptr);
    QVERIFY(other.showEmbedding()->readWorkspace(saved));
    other.showEmbedding()->apply(dir.path());
    for (auto it = used.constBegin(); it != used.constEnd(); ++it)
    {
        ChannelModifier *carried = other.modifiersCache()->modifier(it.key());
        QVERIFY2(carried != nullptr && !carried->isMissing(), qPrintable(it.key()));
        QVERIFY(carried->sameCurve(*it.value()));
        qInfo().noquote() << "carried in the show:" << it.key() << "- full sends"
                          << int(carried->getValue(255));
    }
}

int main(int argc, char **argv)
{
    QTemporaryDir plugins;                      // none: no real outputs or boards
    qputenv("QLC_IOPLUGIN_DIR", plugins.path().toLocal8Bit());

    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    ModifierWalk_Test test;
    return QTest::qExec(&test, argc, argv);
}
