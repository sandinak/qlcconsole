/*
  Q Light Controller Plus - Unit test
  showdifferences_test.cpp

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
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "channelmodifiereditor.h"
#include "showdifferencesdialog.h"
#include "channelsselection.h"
#include "qlcmodifierscache.h"
#include "channelmodifier.h"
#include "qlcfixturedefcache.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "fixturedefupdates.h"
#include "showembedding.h"
#include "qlcfixturedef.h"
#include "showstatus.h"
#include "qlcpalette.h"
#include "apputil.h"
#include "fixture.h"
#include "qlcfile.h"
#include "doc.h"
#include "monitorfixtureitem.h"
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QLineEdit>
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "showdifferences_test.h"

namespace
{
    /* The user folder is under HOME on macOS and Linux and USERPROFILE on
       Windows (QLCFile::userDirectory): point both, or on Windows the test
       reads the real user's definitions. */
    void setHome(const QString &home)
    {
        qputenv("HOME", home.toUtf8());
        qputenv("USERPROFILE", home.toUtf8());
    }

    void restoreHome(const QByteArray &home, const QByteArray &profile)
    {
        qputenv("HOME", home);
        if (profile.isEmpty())
            qunsetenv("USERPROFILE");
        else
            qputenv("USERPROFILE", profile);
    }
    QByteArray definition(const QString &note)
    {
        return QString("<?xml version='1.0' encoding='UTF-8'?>\n<!DOCTYPE FixtureDefinition>\n"
                       "<FixtureDefinition xmlns=\"http://www.qlcplus.org/FixtureDefinition\">\n"
                       " <!-- %1 -->\n"
                       " <Manufacturer>Test Maker</Manufacturer>\n <Model>Bar</Model>\n"
                       " <Type>Color Changer</Type>\n"
                       " <Channel Name=\"Dimmer\" Preset=\"IntensityMasterDimmer\"/>\n"
                       " <Channel Name=\"Red\" Preset=\"IntensityRed\"/>\n"
                       " <Mode Name=\"2ch\">\n  <Channel Number=\"0\">Dimmer</Channel>\n"
                       "  <Channel Number=\"1\">Red</Channel>\n </Mode>\n"
                       "</FixtureDefinition>\n").arg(note).toUtf8();
    }

    QByteArray script(bool withSpeed)
    {
        return QString("(function() {\n var effect = new Object;\n effect.apiVersion = 1;\n"
                       " effect.name = \"Bar Chase\";\n effect.parameters = [\n%1"
                       "  { name: \"mode\", description: \"Mode\", min: 0, max: 1, defaultValue: 0 }\n ];\n"
                       " effect.tick = function(fixtures) { return fixtures.map(function() { return {}; }); };\n"
                       " return effect;\n})()\n")
            .arg(withSpeed ? "  { name: \"speed\", description: \"Speed\", min: 0, max: 3, defaultValue: 1 },\n" : "")
            .toUtf8();
    }

    void write(const QString &path, const QByteArray &bytes)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(bytes);
    }

    /* A computer with these of its own, and a show open in it. */
    Doc *computer(QObject *parent, const QString &home, const QByteArray &def, const QByteArray &js)
    {
        setHome(home);
        if (!def.isEmpty())
            write(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf"), def);
        if (!js.isEmpty())
            write(EffectScriptCache::userScriptsDirectory().absoluteFilePath("bar-chase.js"), js);
        Doc *doc = new Doc(parent);
        doc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
        doc->effectScriptRunner()->cache()->rescan();
        return doc;
    }

    void save(Doc *doc, const QString &path)
    {
        doc->showEmbedding()->collect();
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return;
        QXmlStreamWriter w(&f);
        w.writeStartDocument();
        w.writeDTD(QStringLiteral("<!DOCTYPE Workspace>"));
        w.writeStartElement(QStringLiteral("Workspace"));
        doc->showEmbedding()->saveXML(&w);
        doc->saveXML(&w);
        w.writeEndElement();
        w.writeEndDocument();
    }

    void open(Doc *doc, const QString &path)
    {
        doc->clearContents();
        doc->setWorkspacePath(QFileInfo(path).absolutePath());
        doc->showEmbedding()->readWorkspace(path);
        doc->showEmbedding()->apply(QFileInfo(path).absolutePath());
        QXmlStreamReader *xml = QLCFile::getXMLReader(path);
        while (!xml->atEnd())
            if (xml->readNext() == QXmlStreamReader::DTD)
                break;
        xml->readNextStartElement();
        while (xml->readNextStartElement())
        {
            if (xml->name() == QLatin1String("Engine"))
                doc->loadXML(*xml, false);
            else
                xml->skipCurrentElement();
        }
        QLCFile::releaseXMLReader(xml);
    }

    /* Computer A's show: two fixtures of its own definition, a look on its
       own script. */
    QString buildShow(QObject *parent, const QString &root)
    {
        Doc *doc = computer(parent, root + "/A", definition("A"), script(true));
        QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Test Maker", "Bar");
        for (int i = 0; i < 2; ++i)
        {
            Fixture *fx = new Fixture(doc);
            fx->setName(QString("Bar %1").arg(i + 1));
            fx->setUniverse(0);
            fx->setAddress(quint32(i * 10));
            fx->setFixtureDefinition(def, def->mode("2ch"));
            doc->addFixture(fx);
        }
        QLCPalette *look = new QLCPalette(QLCPalette::Effect, doc);
        look->setName("Bar look");
        look->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath("bar-chase"));
        look->setEffectParamValue("speed", 2.0);
        doc->addPalette(look);
        const QString path = root + "/show.qlcc";
        save(doc, path);
        delete doc;
        return path;
    }

    ShowStatus::Entry entry(const QString &key)
    {
        foreach (const ShowStatus::Entry &e, ShowStatus::instance()->allEntries())
            if (e.key == key)
                return e;
        return ShowStatus::Entry();
    }
}

void ShowDifferences_Test::initTestCase()
{
    m_realHome = qgetenv("HOME");
    m_realProfile = qgetenv("USERPROFILE");
    ShowEmbedding::setDeleteInsteadOfTrash(true);
}

void ShowDifferences_Test::cleanupTestCase()
{
    restoreHome(m_realHome, m_realProfile);
    ShowEmbedding::setDeleteInsteadOfTrash(false);
}

void ShowDifferences_Test::theFooterSaysWhatCameWithTheShow()
{
    QTemporaryDir root;
    const QString path = buildShow(this, root.path());

    // A computer without them: information, not a problem.
    Doc *doc = computer(this, root.filePath("C"), QByteArray(), QByteArray());
    open(doc, path);
    AppUtil::updateShowEmbeddingStatus(doc);
    const ShowStatus::Entry info = entry("embedded.showonly");
    QCOMPARE(int(info.severity), int(ShowStatus::Ok));
    QVERIFY2(info.summary.contains("2 definition"), qPrintable(info.summary));
    QCOMPARE(info.items.size(), 2);
    QVERIFY(entry("embedded.differ").key.isEmpty());

    // Installed: nothing more to say.
    foreach (const QVariant &key, info.itemData)
        QVERIFY(doc->showEmbedding()->installShows(key.toString()));
    AppUtil::updateShowEmbeddingStatus(doc);
    QVERIFY(entry("embedded.showonly").key.isEmpty());
    QVERIFY(QFile::exists(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf")));
    delete doc;
    AppUtil::updateShowEmbeddingStatus(nullptr);
    restoreHome(m_realHome, m_realProfile);
}

void ShowDifferences_Test::reviewSwitchesTheCompatibleAndKeepsTheRest()
{
    QTemporaryDir root;
    const QString path = buildShow(this, root.path());

    // B: its own edit of the definition (same channels), and of the script
    // (without the look's "speed").
    Doc *doc = computer(this, root.filePath("B"), definition("B"), script(false));
    open(doc, path);
    AppUtil::updateShowEmbeddingStatus(doc);
    const ShowStatus::Entry warn = entry("embedded.differ");
    QCOMPARE(int(warn.severity), int(ShowStatus::Warning));
    QVERIFY2(warn.summary.contains("2 item"), qPrintable(warn.summary));

    ShowDifferencesDialog dlg(doc);
    QCOMPARE(dlg.keys().size(), 2);
    dlg.useComputersForAllCompatible();
    // The definition switched (compatible); the script did not.
    QCOMPARE(dlg.keys(), QStringList() << "effect:bar-chase.js");
    foreach (Fixture *fx, doc->fixtures())
        QVERIFY(!fx->fixtureDef()->definitionSourceFile().contains(doc->showEmbedding()->workingDirectory()));

    dlg.select(dlg.keys());
    dlg.keepShows();
    QVERIFY(dlg.keys().isEmpty());
    AppUtil::updateShowEmbeddingStatus(doc);
    QVERIFY(entry("embedded.differ").key.isEmpty());
    delete doc;
    restoreHome(m_realHome, m_realProfile);
}

/* The app itself: Save as .qlcc carries the show's own definitions, .qxw
   does not; opening it on a computer whose copy differs says so. */
void ShowDifferences_Test::theAppCarriesThemInAQlccOnly()
{
    QTemporaryDir root;
    setHome(root.filePath("A"));
    write(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf"), definition("A"));
    App *app = new App();
    app->init();
    Doc *doc = app->doc();
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Test Maker", "Bar");
    QVERIFY(def != nullptr);
    Fixture *fx = new Fixture(doc);
    fx->setName("Bar 1");
    fx->setUniverse(0);
    fx->setAddress(0);
    fx->setFixtureDefinition(def, def->mode("2ch"));
    QVERIFY(doc->addFixture(fx));

    const QString qlcc = root.filePath("show.qlcc"), qxw = root.filePath("show.qxw");
    QCOMPARE(app->saveXML(qlcc), QFile::NoError);
    QCOMPARE(app->saveXML(qxw), QFile::NoError);
    QFile a(qlcc), b(qxw);
    QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
    const QString withIt = QString::fromUtf8(a.readAll()), without = QString::fromUtf8(b.readAll());
    QVERIFY(withIt.contains("<Embedded>"));
    QVERIFY(withIt.contains(ShowEmbedding::sha256(definition("A"))));
    QVERIFY(!without.contains("<Embedded>"));

    // This computer's copy changes; the show, opened again, keeps its own.
    write(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf"), definition("A, edited"));
    app->clearDocument();
    QCOMPARE(app->loadXML(qlcc), QFile::NoError);
    QCOMPARE(doc->fixtures().size(), 1);
    QVERIFY(doc->fixtures().first()->fixtureDef()->definitionSourceFile()
                .startsWith(doc->showEmbedding()->workingDirectory()));
    QCOMPARE(int(entry("embedded.differ").severity), int(ShowStatus::Warning));

    app->clearDocument();
    QVERIFY(entry("embedded.differ").key.isEmpty());
    delete app;
    restoreHome(m_realHome, m_realProfile);
}

/* The laser edited on one computer, the show from another: which version each
   has, wherever they are compared. */
void ShowDifferences_Test::theVersionsAreSaidSideBySide()
{
    auto version = [](const QString &note, int number, const QString &when) {
        return definition(note).replace(" <Manufacturer>",
            QString(" <DefinitionVersion Saved=\"%1\">%2</DefinitionVersion>\n <Manufacturer>")
                .arg(when).arg(number).toUtf8());
    };
    const QString mon = "2026-12-21T18:00:00Z", tue = "2026-12-22T18:00:00Z";
    QTemporaryDir root;
    const QString key = "fixture:Test Maker|Bar";
    Doc *a = computer(this, root.filePath("A"), version("A", 2, mon), QByteArray());
    QLCFixtureDef *def = a->fixtureDefCache()->fixtureDef("Test Maker", "Bar");
    Fixture *fx = new Fixture(a);
    fx->setFixtureDefinition(def, def->mode("2ch"));
    a->addFixture(fx);
    const QString path = root.filePath("show.qlcc");
    save(a, path);
    delete a;

    struct Case { const char *home; QByteArray here; const char *row; int newer; };
    const QList<Case> cases = {
        { "B", version("B", 3, tue), "This computer's is newer: version 3, the show has 2", ShowEmbedding::ComputerNewer },
        { "C", version("C", 1, "2026-12-01T18:00:00Z"), "The show's is newer: version 2, this computer has 1", ShowEmbedding::ShowNewer },
        { "D", version("D", 2, tue), "Both are version 2; this computer's was saved later", ShowEmbedding::ComputerNewer },
        { "E", version("E", 4, "2026-12-01T18:00:00Z"), "Edited apart: version 2 in the show, 4 on this computer", ShowEmbedding::NewerUnknown },
    };
    for (const Case &c : cases)
    {
        Doc *doc = computer(this, root.filePath(c.home), c.here, QByteArray());
        open(doc, path);
        ShowEmbedding *e = doc->showEmbedding();
        QCOMPARE(int(e->newer(e->item(key))), c.newer);
        AppUtil::updateShowEmbeddingStatus(doc);
        const QStringList said = entry("embedded.differ").items;
        QVERIFY2(said.size() == 1 && said.first().endsWith(c.row), qPrintable(said.join('\n')));

        ShowDifferencesDialog dlg(doc, nullptr, true);
        QTreeWidget *tree = dlg.findChild<QTreeWidget *>();
        QCOMPARE(tree->topLevelItem(0)->text(1), QString(c.row));
        dlg.select({ key });
        QVERIFY2(dlg.detailText().contains("Show's: version 2, "), qPrintable(dlg.detailText()));
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
            QVERIFY(dlg.grab().save(QDir(shots).filePath(QString("versions-%1.png").arg(c.home))));

        // Taken: the list says which version the show has now.
        dlg.useComputers();
        QString row = tree->topLevelItem(0)->text(1);
        const QString number = QString::number(FixtureDefUpdates::infoFromBytes(c.here).version.number);
        QCOMPARE(row, QString("This computer's is in use (version %1)").arg(number));
        QVERIFY2(dlg.detailText().contains(QString("Fixture definition version %1, ").arg(number)),
                 qPrintable(dlg.detailText()));
        // Saved, and opened again: the same as this computer's, and which that is.
        const QString mine = root.filePath(QString("%1.qlcc").arg(c.home));
        save(doc, mine);
        open(doc, mine);
        ShowDifferencesDialog after(doc, nullptr, true);
        row = after.findChild<QTreeWidget *>()->topLevelItem(0)->text(1);
        QCOMPARE(row, QString("Same as this computer's (version %1)").arg(number));
        delete doc;
    }

    // One without a version: as it was, and said.
    Doc *doc = computer(this, root.filePath("F"), definition("F"), QByteArray());
    open(doc, path);
    ShowDifferencesDialog dlg(doc);
    dlg.select({ key });
    QVERIFY(!dlg.findChild<QTreeWidget *>()->topLevelItem(0)->text(1).contains("version 2"));
    QVERIFY2(dlg.detailText().contains("this computer's: unknown version"), qPrintable(dlg.detailText()));
    delete doc;
    AppUtil::updateShowEmbeddingStatus(nullptr);
    restoreHome(m_realHome, m_realProfile);
}

void ShowDifferences_Test::anOlderEmbeddedDefinitionIsSaidOnThePlot()
{
    QTemporaryDir root;
    setHome(root.filePath("A"));
    write(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf"), definition("A"));
    App *app = new App();
    app->init();
    Doc *doc = app->doc();
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Test Maker", "Bar");
    QVERIFY(def != nullptr);
    Fixture *fx = new Fixture(doc);
    fx->setName("Bar 1");
    fx->setUniverse(0);
    fx->setAddress(0);
    fx->setFixtureDefinition(def, def->mode("2ch"));
    QVERIFY(doc->addFixture(fx));
    const QString qlcc = root.filePath("show.qlcc");
    QCOMPARE(app->saveXML(qlcc), QFile::NoError);
    {
        // The same as this computer's: nothing to say.
        MonitorFixtureItem same(doc, fx->id());
        QVERIFY(!same.baseToolTip().contains("Definition:"));
        QVERIFY(!app->noticeDifferingDefinitions());
    }

    // This computer's copy is edited (newer); the show, opened again, keeps
    // its own -- and says so, on the plot and once as it opens.
    write(QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Bar.qxf"), definition("A, edited"));
    app->clearDocument();
    app->hideViewNotice();
    QCOMPARE(app->loadXML(qlcc), QFile::NoError);
    QCOMPARE(doc->fixtures().size(), 1);
    Fixture *loaded = doc->fixtures().first();
    QVERIFY(loaded->fixtureDef()->definitionSourceFile().startsWith(doc->showEmbedding()->workingDirectory()));
    QVERIFY(!app->m_viewNotice->isHidden());
    QVERIFY2(app->m_viewNoticeText->text().contains("use this show's own copy of Test Maker Bar"),
             qPrintable(app->m_viewNoticeText->text()));
    QCOMPARE(app->m_viewNoticeButton->text(), QString("Review…"));
    {
        MonitorFixtureItem item(doc, loaded->id());
        const QString tip = item.baseToolTip();
        // "a newer one" when this computer's file is known to be newer,
        // else "a different one".
        QVERIFY2(tip.contains("Definition: the show's copy — this computer has a ")
                 && tip.contains("Review… ▸ Use This Computer's to switch."), qPrintable(tip));
    }

    // Use This Computer's: both gone.
    ShowDifferencesDialog dlg(doc);
    dlg.useComputersForAllCompatible();
    QVERIFY(dlg.keys().isEmpty());
    {
        MonitorFixtureItem item(doc, doc->fixtures().first()->id());
        QVERIFY(!item.baseToolTip().contains("Definition:"));
    }
    QVERIFY(!app->noticeDifferingDefinitions());

    app->clearDocument();
    delete app;
    restoreHome(m_realHome, m_realProfile);
}

void ShowDifferences_Test::aMissingModifierSurvivesChannelBehaviour()
{
    QTemporaryDir root;
    const QString path = buildShow(this, root.path());
    QByteArray show;
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        show = f.readAll();
    }
    // Bar 1's dimmer, saved on a computer that had the modifier.
    const int at = int(show.indexOf("</Fixture>"));
    QVERIFY(at > 0);
    show.insert(at, "<Modifier Channel=\"0\" Name=\"LED-No Strobe\"/>");
    write(path, show);

    Doc *doc = computer(this, root.filePath("B"), QByteArray(), QByteArray());
    open(doc, path);
    Fixture *fx = nullptr;
    foreach (Fixture *f, doc->fixtures())
        if (!f->missingModifierChannels().isEmpty())
            fx = f;
    QVERIFY(fx != nullptr);
    AppUtil::updateFixtureReadiness(doc);
    ShowStatus::Entry e = entry("fixtures.nomodifier");
    QCOMPARE(int(e.severity), int(ShowStatus::Error));
    QCOMPARE(e.items, QStringList() << fx->name() + ", channel 1 Dimmer");
    QCOMPARE(e.itemData, QVariantList() << fx->id());

    {
        ChannelsSelection sel(doc, nullptr, ChannelsSelection::ConfigurationMode);
        QVERIFY(QMetaObject::invokeMethod(&sel, "accept"));       // OK
    }
    QVERIFY(fx->channelModifier(0) != nullptr);
    QCOMPARE(fx->channelModifier(0)->name(), QString("LED-No Strobe"));

    {
        // Its own window: listed and picked for this channel, and said.
        ChannelModifierEditor ed(doc, "LED-No Strobe");
        QVERIFY(!ed.findChild<QLabel *>("missingModifierNote")->isHidden());
        QCOMPARE(ed.selectedModifier(), fx->channelModifier(0));
        // Not offered to a channel that never had it.
        ChannelModifierEditor other(doc, QString());
        QCOMPARE(other.findChild<QTreeWidget *>("m_templatesTree")
                     ->findItems("LED-No Strobe", Qt::MatchExactly).size(), 0);
        ed.findChild<QToolButton *>("m_saveButton")->click();
        QVERIFY(ed.findChild<QLabel *>("missingModifierNote")->isHidden());
    }
    QVERIFY(fx->missingModifierChannels().isEmpty());
    AppUtil::updateFixtureReadiness(doc);
    QVERIFY(entry("fixtures.nomodifier").key.isEmpty());
    save(doc, path);
    QVERIFY(doc->showEmbedding()->hasItem("modifier:LED-No Strobe"));
    delete doc;
    restoreHome(m_realHome, m_realProfile);
}

QTEST_MAIN(ShowDifferences_Test)
