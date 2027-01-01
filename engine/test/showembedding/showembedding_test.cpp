/*
  Q Light Controller Plus - Unit test
  showembedding_test.cpp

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
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "showembedding_test.h"
#include "qlcfixturedefcache.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "qlcmodifierscache.h"
#include "channelmodifier.h"
#include "inputoutputmap.h"
#include "rgbscriptscache.h"
#include "universe.h"
#include "showembedding.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "rgbscriptv4.h"
#include "qlcpalette.h"
#include "monitorproperties.h"
#include "fixturerest.h"
#include "headlayout.h"
#include "rgbmatrix.h"
#include "rgbimage.h"
#include "truss.h"
#include "tower.h"
#include "fixture.h"
#include "qlcfile.h"
#include "doc.h"

#include "../common/resource_paths.h"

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
    typedef QList<QPair<QString, QStringList> > Modes;

    const QString kMake = QStringLiteral("Test Maker");
    const QString kModel = QStringLiteral("Step Row");
    const QString kKey = QStringLiteral("fixture:Test Maker|Step Row");

    Modes standardModes()
    {
        return Modes() << qMakePair(QStringLiteral("4ch"), QStringList() << "Dimmer" << "Red" << "Green" << "Blue")
                       << qMakePair(QStringLiteral("6ch"), QStringList() << "Dimmer" << "Red" << "Green"
                                                                         << "Blue" << "Pan" << "Tilt");
    }

    QByteArray qxf(const Modes &modes, const QString &note = QString())
    {
        static const QMap<QString, QString> presets = {
            { "Dimmer", "IntensityMasterDimmer" }, { "Red", "IntensityRed" },
            { "Green", "IntensityGreen" }, { "Blue", "IntensityBlue" },
            { "White", "IntensityWhite" }, { "Pan", "PositionPan" }, { "Tilt", "PositionTilt" } };
        QString x = "<?xml version='1.0' encoding='UTF-8'?>\n<!DOCTYPE FixtureDefinition>\n"
                    "<FixtureDefinition xmlns=\"http://www.qlcplus.org/FixtureDefinition\">\n"
                    " <Creator>\n  <Name>Q Light Controller Plus</Name>\n  <Version>4</Version>\n"
                    "  <Author>test</Author>\n </Creator>\n";
        if (!note.isEmpty())
            x += " <!-- " + note + " -->\n";
        x += " <Manufacturer>" + kMake + "</Manufacturer>\n <Model>" + kModel + "</Model>\n"
             " <Type>Color Changer</Type>\n";
        QStringList chans;
        for (const auto &m : modes)
            for (const QString &c : m.second)
                if (!chans.contains(c))
                    chans << c;
        for (const QString &c : chans)
            x += QString(" <Channel Name=\"%1\" Preset=\"%2\"/>\n")
                     .arg(c, presets.value(c, "IntensityMasterDimmer"));
        for (const auto &m : modes)
        {
            x += QString(" <Mode Name=\"%1\">\n").arg(m.first);
            for (int i = 0; i < m.second.size(); ++i)
                x += QString("  <Channel Number=\"%1\">%2</Channel>\n").arg(i).arg(m.second.at(i));
            x += " </Mode>\n";
        }
        x += "</FixtureDefinition>\n";
        return x.toUtf8();
    }

    /* CR LF line ends: what has to travel as base64 to come back exact. */
    QByteArray effectJs(bool withSpeed, const QString &note = QString())
    {
        QString s = "(function() {\n    var effect = new Object;\n    effect.apiVersion = 1;\n"
                    "    effect.name = \"My Chase\";\n    effect.fixtureTypes = [\"rgb\"];\n"
                    "    effect.parameters = [\n";
        if (withSpeed)
            s += "        { name: \"speed\", description: \"Speed\", min: 0.1, max: 3, defaultValue: 1 },\n";
        s += "        { name: \"mode\", description: \"Mode\", min: 0, max: 1, defaultValue: 0, values: [\"A\", \"B\"] }\n"
             "    ];\n";
        s += "    // " + note + "\n";
        s += "    effect.tick = function(fixtures, inputs, palettes, params, state) {\n"
             "        return fixtures.map(function(f) { return { dimmer: 1 }; });\n    };\n"
             "    return effect;\n})()\n";
        s.replace("\n", "\r\n");
        return s.toUtf8();
    }

    QByteArray rgbJs(const QString &note = QString())
    {
        QString s = "(function() {\n  var algo = new Object;\n  algo.apiVersion = 2;\n"
                    "  algo.name = \"My RGB\";\n  algo.author = \"test\";\n  algo.acceptColors = 1;\n"
                    "  algo.properties = new Array();\n  algo.size = 1;\n"
                    "  algo.properties.push(\"name:size|type:range|display:Size|values:1,10|write:setSize|read:getSize\");\n"
                    "  algo.setSize = function(s) { algo.size = s; };\n"
                    "  algo.getSize = function() { return algo.size; };\n"
                    "  algo.rgbMapStepCount = function(width, height) { return 2; };\n"
                    "  algo.rgbMap = function(width, height, rgb, step) {\n"
                    "    var map = new Array(height);\n"
                    "    for (var y = 0; y < height; y++) { map[y] = new Array(width);\n"
                    "      for (var x = 0; x < width; x++) map[y][x] = step ? rgb : 0; }\n"
                    "    return map;\n  };\n";
        s += "  // " + note + "\n  return algo;\n})()\n";
        return s.toUtf8();
    }

    bool write(const QString &path, const QByteArray &bytes)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
    }

    QByteArray read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    QString userFixture()
    {
        return QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath("Test-Maker-Step-Row.qxf");
    }
    QString userEffect()
    {
        return EffectScriptCache::userScriptsDirectory().absoluteFilePath("my-chase.js");
    }
    QString userRgb()
    {
        return RGBScriptsCache::userScriptsDirectory().absoluteFilePath("my-rgb.js");
    }

    Fixture *addFixture(Doc *doc, const QString &name, quint32 address,
                        const QString &make, const QString &model, const QString &mode)
    {
        QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(make, model);
        if (def == nullptr || def->mode(mode) == nullptr)
            return nullptr;
        Fixture *fx = new Fixture(doc);
        fx->setName(name);
        fx->setUniverse(0);
        fx->setAddress(address);
        fx->setFixtureDefinition(def, def->mode(mode));
        doc->addFixture(fx);
        return fx;
    }

    Fixture *fixtureNamed(Doc *doc, const QString &name)
    {
        foreach (Fixture *fx, doc->fixtures())
            if (fx->name() == name)
                return fx;
        return nullptr;
    }

    QLCPalette *lookNamed(Doc *doc, const QString &name)
    {
        foreach (QLCPalette *p, doc->palettes())
            if (p->name() == name)
                return p;
        return nullptr;
    }

    RGBMatrix *theMatrix(Doc *doc)
    {
        const QList<Function *> fs = doc->functionsByType(Function::RGBMatrixType);
        return fs.isEmpty() ? nullptr : qobject_cast<RGBMatrix *>(fs.first());
    }

    QString matrixScriptFile(Doc *doc)
    {
        RGBMatrix *m = theMatrix(doc);
        if (m == nullptr || m->algorithm() == nullptr || m->algorithm()->type() != RGBAlgorithm::Script)
            return QString();
        return static_cast<RGBScript *>(m->algorithm())->fileName();
    }

    const QString kNoStrobe = QStringLiteral("LED-No Strobe");
    const QString kModKey = QStringLiteral("modifier:LED-No Strobe");

    /* A straight curve that stops at @p top. */
    QByteArray limiter(int top, const QString &author = QStringLiteral("test"))
    {
        return QString("<?xml version='1.0' encoding='UTF-8'?>\n<!DOCTYPE ChannelModifier>\n"
                       "<ChannelModifier xmlns=\"http://www.qlcplus.org/ChannelModifier\">\n"
                       " <Creator>\n  <Name>Q Light Controller Plus</Name>\n  <Version>4</Version>\n"
                       "  <Author>%1</Author>\n </Creator>\n <Name>LED-No Strobe</Name>\n"
                       " <Handler Original=\"0\" Modified=\"0\"/>\n"
                       " <Handler Original=\"255\" Modified=\"%2\"/>\n</ChannelModifier>\n")
            .arg(author).arg(top).toUtf8();
    }

    QString userModifier()
    {
        return QLCModifiersCache::userTemplateDirectory().absoluteFilePath("LED-No Strobe.qxmt");
    }

    /* What universe 1 sends on @p channel for a full level. */
    int sentAtFull(Doc *doc, int channel)
    {
        const QList<Universe *> unis = doc->inputOutputMap()->claimUniverses();
        unis.first()->reset(channel, 1);
        unis.first()->write(channel, 255);
        const int sent = uchar(unis.first()->postGMValues()->at(channel));
        doc->inputOutputMap()->releaseUniverses(false);
        return sent;
    }

    bool under(const QString &path, const QString &dir)
    {
        const QString d = QFileInfo(dir).canonicalFilePath();
        const QString p = QFileInfo(path).canonicalFilePath();
        return !d.isEmpty() && !p.isEmpty() && p.startsWith(d + "/");
    }
}

/*****************************************************************************
 * Set up: computers and shows
 *****************************************************************************/

void ShowEmbedding_Test::initTestCase()
{
    m_realHome = qgetenv("HOME");
    m_realProfile = qgetenv("USERPROFILE");
    ShowEmbedding::setDeleteInsteadOfTrash(true);
}

void ShowEmbedding_Test::init()
{
    m_root.reset(new QTemporaryDir());
    QVERIFY(m_root->isValid());
    m_computers = 0;
    // The app's own scripts: one effect, in a folder of their own.
    m_shipped = m_root->filePath("app");
    QVERIFY(write(m_shipped + "/EffectScripts/shipped.js",
                  effectJs(false, "shipped").replace("My Chase", "Shipped Chase")));
    QVERIFY(QDir().mkpath(m_shipped + "/RGBScripts"));
    EffectScriptCache::setSystemDirectoriesOverride(m_shipped + "/EffectScripts", m_shipped + "/RGBScripts");
}

void ShowEmbedding_Test::cleanup()
{
    restoreHome(m_realHome, m_realProfile);
    EffectScriptCache::setSystemDirectoriesOverride(QString(), QString());
    m_root.reset();
}

void ShowEmbedding_Test::cleanupTestCase()
{
    restoreHome(m_realHome, m_realProfile);
    ShowEmbedding::setDeleteInsteadOfTrash(false);
}

QString ShowEmbedding_Test::newComputer()
{
    const QString home = m_root->filePath(QString("computer%1").arg(++m_computers));
    QDir().mkpath(home);
    setHome(home);
    return home;
}

Doc *ShowEmbedding_Test::startDoc()
{
    Doc *doc = new Doc(this);
    doc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
    doc->fixtureDefCache()->loadMap(QDir(INTERNAL_FIXTUREDIR));
    doc->modifiersCache()->load(QLCModifiersCache::userTemplateDirectory());
    doc->rgbScriptsCache()->load(RGBScriptsCache::userScriptsDirectory());
    doc->effectScriptRunner()->cache()->rescan();
    return doc;
}

void ShowEmbedding_Test::save(Doc *doc, const QString &path, bool embed)
{
    if (embed)
        doc->showEmbedding()->collect();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QXmlStreamWriter w(&f);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeDTD(QStringLiteral("<!DOCTYPE Workspace>"));
    w.writeStartElement(QStringLiteral("Workspace"));
    if (embed)
        doc->showEmbedding()->saveXML(&w);
    doc->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
}

/* What App::loadXML does: the show's copies first, then its contents. */
void ShowEmbedding_Test::open(Doc *doc, const QString &path)
{
    doc->clearContents();
    doc->setWorkspacePath(QFileInfo(path).absolutePath());
    QVERIFY(doc->showEmbedding()->readWorkspace(path));
    doc->showEmbedding()->apply(QFileInfo(path).absolutePath());
    QXmlStreamReader *xml = QLCFile::getXMLReader(path);
    QVERIFY(xml != nullptr);
    while (!xml->atEnd())
        if (xml->readNext() == QXmlStreamReader::DTD)
            break;
    QVERIFY(xml->readNextStartElement());
    while (xml->readNextStartElement())
    {
        if (xml->name() == QLatin1String("Engine"))
            doc->loadXML(*xml, false);
        else
            xml->skipCurrentElement();
    }
    QLCFile::releaseXMLReader(xml);
}

/* Computer A: one of its own definitions (two fixtures of it), a shipped
   one, its own effect script and RGB script, and a shipped script. */
QString ShowEmbedding_Test::buildShow()
{
    newComputer();
    write(userFixture(), qxf(standardModes()));
    write(userEffect(), effectJs(true));
    write(userRgb(), rgbJs());
    Doc *doc = startDoc();

    addFixture(doc, "Row 1", 0, kMake, kModel, "4ch");
    addFixture(doc, "Row 2", 10, kMake, kModel, "4ch");
    addFixture(doc, "Scanner", 100, "Futurelight", "DJScan250", "Mode 1");

    QLCPalette *look = new QLCPalette(QLCPalette::Effect, doc);
    look->setName("Chase look");
    look->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath("my-chase"));
    look->setEffectParamValue("speed", 2.0);
    look->setEffectParamValue("mode", 1.0);
    doc->addPalette(look);

    QLCPalette *shipped = new QLCPalette(QLCPalette::Effect, doc);
    shipped->setName("Shipped look");
    shipped->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath("shipped"));
    doc->addPalette(shipped);

    RGBMatrix *m = new RGBMatrix(doc);
    m->setName("Matrix");
    m->setAlgorithm(doc->rgbScriptsCache()->script("My RGB"));
    m->setProperty("size", "3");
    doc->addFunction(m);

    const QString path = m_root->filePath("shows/A/show.qlcc");
    save(doc, path, true);
    delete doc;
    return path;
}

/*****************************************************************************
 * Tests
 *****************************************************************************/

void ShowEmbedding_Test::onlyAQlccEmbeds()
{
    QVERIFY(ShowEmbedding::embedsIn("/x/show.qlcc"));
    QVERIFY(ShowEmbedding::embedsIn("/x/SHOW.QLCC"));
    QVERIFY(!ShowEmbedding::embedsIn("/x/show.qxw"));
    QVERIFY(!ShowEmbedding::embedsIn("/x/show.qlcc.autosave"));
}

void ShowEmbedding_Test::onlyAScriptGoesInAsOne()
{
    newComputer();
    const QString letter = m_root->filePath("letter.txt"), other = m_root->filePath("other.js"),
                  big = m_root->filePath("big.js"), mine = m_root->filePath("elsewhere/mine.js");
    QVERIFY(write(letter, "effect tick: private words"));
    QVERIFY(write(other, "var key = 'private words';"));
    QVERIFY(write(big, effectJs(true) + QByteArray(3 * 1024 * 1024, ' ')));
    QVERIFY(write(mine, effectJs(true)));
    Doc *doc = startDoc();
    for (const QString &file : { letter, other, big, mine, QStringLiteral("/dev/zero"), m_root->path() })
    {
        QLCPalette *look = new QLCPalette(QLCPalette::Effect, doc);
        look->setName(QFileInfo(file).fileName());
        look->setScriptPath(file);
        doc->addPalette(look);
    }
    const QString path = m_root->filePath("shows/A/show.qlcc");
    save(doc, path, true);
    QCOMPARE(int(doc->showEmbedding()->items().size()), 1);
    QCOMPARE(doc->showEmbedding()->items().first().file, QString("mine.js"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(!f.readAll().contains("private words"));
    delete doc;
}

void ShowEmbedding_Test::savesExactBytesOfWhatIsNotShipped()
{
    const QString path = buildShow();
    const QByteArray def = qxf(standardModes()), fx = effectJs(true), rgb = rgbJs();

    const QString text = QString::fromUtf8(read(path));
    QVERIFY(text.indexOf("<Embedded>") >= 0);
    QVERIFY2(text.indexOf("<Embedded>") < text.indexOf("<Engine"), "embedded comes first");
    QVERIFY(text.contains(ShowEmbedding::sha256(def)));
    QVERIFY(text.contains(ShowEmbedding::sha256(fx)));
    QVERIFY(text.contains(ShowEmbedding::sha256(rgb)));
    QVERIFY(text.contains("Encoding=\"base64\""));          // the CR LF script

    newComputer();
    Doc *doc = startDoc();
    QVERIFY(doc->showEmbedding()->readWorkspace(path));
    const QList<ShowEmbedding::Item> items = doc->showEmbedding()->items();
    QCOMPARE(items.size(), 3);                               // not the shipped ones
    for (const ShowEmbedding::Item &it : items)
    {
        if (it.kind == ShowEmbedding::FixtureDefinition)
        {
            QCOMPARE(it.bytes, def);
            QCOMPARE(it.manufacturer, kMake);
            QCOMPARE(it.from, QString("user"));
            QVERIFY(it.fromModified.isValid() && it.embedded.isValid());
        }
        else if (it.kind == ShowEmbedding::EffectScript)
        {
            QCOMPARE(it.bytes, fx);
            QCOMPARE(it.file, QString("my-chase.js"));
        }
        else
        {
            QCOMPARE(it.bytes, rgb);
            QCOMPARE(it.name, QString("My RGB"));
        }
        QCOMPARE(it.sha256, ShowEmbedding::sha256(it.bytes));
    }
    QVERIFY(!text.contains("Futurelight\" Model"));
    QVERIFY(!text.contains("File=\"shipped.js\""));

    // A .qxw is written as before: nothing embedded.
    const QString qxw = m_root->filePath("shows/A/show.qxw");
    open(doc, path);
    save(doc, qxw, false);
    QVERIFY(!QString::fromUtf8(read(qxw)).contains("<Embedded>"));
    delete doc;
}

void ShowEmbedding_Test::aScriptNoXmlCanHoldComesBackExact()
{
    for (const QString &note : { QString(QChar(0xffff)), QString(QChar(0xfffe)), QString(QChar(0x0b)),
                                 QStringLiteral("]]>"), QString::fromUtf8("é ▸ 😀") })
    {
        newComputer();
        write(userRgb(), rgbJs(note));
        Doc *doc = startDoc();
        RGBMatrix *m = new RGBMatrix(doc);
        m->setAlgorithm(doc->rgbScriptsCache()->script("My RGB"));
        doc->addFunction(m);
        const QString path = m_root->filePath("shows/B/show.qlcc");
        save(doc, path, true);
        delete doc;
        newComputer();
        doc = startDoc();
        QVERIFY(doc->showEmbedding()->readWorkspace(path));
        const QList<ShowEmbedding::Item> items = doc->showEmbedding()->items();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items.first().bytes, rgbJs(note));
        delete doc;
    }
}

void ShowEmbedding_Test::onlyScriptsAndPicturesAreTaken()
{
    newComputer();
    const QString other = m_root->filePath("home/notes");
    QVERIFY(write(other, "neither script nor picture"));
    Doc *doc = startDoc();
    QLCPalette *effect = new QLCPalette(QLCPalette::Effect, doc);
    effect->setScriptPath(other);
    QVERIFY(doc->addPalette(effect));
    Truss *truss = doc->monitorProperties()->addTruss();
    truss->setSock(true);
    truss->setSockPattern(other);
    const QString path = m_root->filePath("shows/B/show.qlcc");
    save(doc, path, true);
    QVERIFY(doc->showEmbedding()->items().isEmpty());
    QVERIFY(!read(path).contains(QByteArray("neither script nor picture").toBase64()) && !read(path).contains("neither script"));
    QVERIFY(doc->showEmbedding()->transferPictures(QStringList()).isEmpty());
    delete doc;
}

void ShowEmbedding_Test::aCleanComputerOpensTheShowComplete()
{
    const QString path = buildShow();
    newComputer();                          // nothing of A's
    Doc *doc = startDoc();
    QVERIFY(doc->fixtureDefCache()->fixtureDef(kMake, kModel) == nullptr);
    open(doc, path);

    ShowEmbedding *e = doc->showEmbedding();
    const QString work = e->workingDirectory();
    QVERIFY(!work.isEmpty());
    Fixture *row = fixtureNamed(doc, "Row 1");
    QVERIFY(row != nullptr);
    QVERIFY(!row->definitionUnavailable());
    QCOMPARE(row->fixtureDef()->model(), kModel);
    QCOMPARE(row->channels(), quint32(4));
    QVERIFY(under(row->fixtureDef()->definitionSourceFile(), work));

    QLCPalette *look = lookNamed(doc, "Chase look");
    QVERIFY(look != nullptr);
    QVERIFY(under(look->scriptPath(), work));
    QVERIFY(under(matrixScriptFile(doc), work));
    QCOMPARE(theMatrix(doc)->algorithm()->name(), QString("My RGB"));

    QCOMPARE(e->showOnly().size(), 3);
    QVERIFY(e->differences().isEmpty());
    delete doc;
}

void ShowEmbedding_Test::installPutsTheShowsCopiesOnThisComputer()
{
    const QString path = buildShow();
    newComputer();
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    foreach (const ShowEmbedding::Item &it, e->showOnly())
    {
        QString error;
        QVERIFY2(e->installShows(it.key(), &error), qPrintable(error));
    }
    QVERIFY(e->showOnly().isEmpty());
    QCOMPARE(read(userFixture()), qxf(standardModes()));
    QCOMPARE(read(userEffect()), effectJs(true));
    QCOMPARE(read(userRgb()), rgbJs());
    // In use now from where it was installed.
    QCOMPARE(QFileInfo(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile()).fileName(),
             QFileInfo(userFixture()).fileName());
    QVERIFY(under(lookNamed(doc, "Chase look")->scriptPath(), EffectScriptCache::userScriptsDirectory().absolutePath()));
    QVERIFY(under(matrixScriptFile(doc), RGBScriptsCache::userScriptsDirectory().absolutePath()));
    delete doc;

    // Next time: this computer has them, the same.
    doc = startDoc();
    open(doc, path);
    QVERIFY(doc->showEmbedding()->showOnly().isEmpty());
    QVERIFY(doc->showEmbedding()->differences().isEmpty());
    foreach (const ShowEmbedding::Item &it, doc->showEmbedding()->items())
        QCOMPARE(int(it.state), int(ShowEmbedding::Identical));
    delete doc;
}

void ShowEmbedding_Test::identicalCopiesSayNothing()
{
    const QString path = buildShow();         // computer A has them all, the same
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QVERIFY(e->differences().isEmpty());
    QVERIFY(e->showOnly().isEmpty());
    // This computer's own files are the ones in use.
    QCOMPARE(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile(), userFixture());
    QCOMPARE(lookNamed(doc, "Chase look")->scriptPath(), userEffect());
    delete doc;
}

void ShowEmbedding_Test::aDifferentCopyKeepsTheShows()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    write(userEffect(), effectJs(true, "edited here"));
    write(userRgb(), rgbJs("edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QCOMPARE(e->differences().size(), 3);
    QVERIFY(e->showOnly().isEmpty());
    const QString work = e->workingDirectory();
    QVERIFY(under(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile(), work));
    QVERIFY(under(lookNamed(doc, "Chase look")->scriptPath(), work));
    QVERIFY(under(matrixScriptFile(doc), work));
    // The computer's own files untouched.
    QCOMPARE(read(userFixture()), qxf(standardModes(), "edited here"));
    delete doc;
}

void ShowEmbedding_Test::theStricterCopyOfAHazardCounts()
{
    const QString path = buildShow();
    newComputer();
    auto marked = [](const char *kind) {
        QByteArray x = qxf(standardModes());
        x.replace("</FixtureDefinition>", QByteArray(" <Hazard Kind=\"") + kind
                  + "\"><Channel Name=\"Dimmer\" Reviewed=\"true\"><Output Min=\"1\" Max=\"255\"/></Channel>"
                    "</Hazard>\n</FixtureDefinition>");
        return x;
    };
    write(userFixture(), marked("HazardRunning"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    Fixture *row = fixtureNamed(doc, "Row 1");
    QVERIFY(under(row->fixtureDef()->definitionSourceFile(), e->workingDirectory()));   // the show's in use
    QVERIFY(!row->fixtureDef()->hazardMarks().isHazard());                              // which doesn't say
    QCOMPARE(FixtureRest::behaviour(row), Fixture::HazardRunningBehaviour);
    // Edited here while the show is open: at once.
    write(userFixture(), marked("HazardBurst"));
    e->computerFileChanged(userFixture());
    QCOMPARE(FixtureRest::behaviour(row), Fixture::HazardBurstBehaviour);
    // Its own marks, once this computer's is taken; the stricter again after Undo.
    QString error;
    QVERIFY2(e->useComputers(kKey, &error), qPrintable(error));
    QCOMPARE(FixtureRest::behaviour(row), Fixture::HazardBurstBehaviour);
    QVERIFY(e->undoChoices());
    QCOMPARE(FixtureRest::behaviour(row), Fixture::HazardBurstBehaviour);
    // The show's put over this computer's: the owner's choice, one copy left.
    QVERIFY2(e->installShows(kKey, &error), qPrintable(error));
    QVERIFY(!FixtureRest::declaredHazard(row).isHazard());
    delete doc;
}

void ShowEmbedding_Test::whichSideIsNewer()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    const ShowEmbedding::Item it = e->item(kKey);
    QVERIFY(it.fromModified.isValid());

    QFile f(userFixture());
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(it.fromModified.addDays(1), QFileDevice::FileModificationTime));
    f.close();
    QCOMPARE(int(e->newer(it)), int(ShowEmbedding::ComputerNewer));
    QCOMPARE(ShowEmbedding::newerText(ShowEmbedding::ComputerNewer),
             QString("Updated on this computer since the show was saved"));

    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(it.fromModified.addDays(-1), QFileDevice::FileModificationTime));
    f.close();
    QCOMPARE(int(e->newer(it)), int(ShowEmbedding::ShowNewer));

    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(it.fromModified, QFileDevice::FileModificationTime));
    f.close();
    QCOMPARE(int(e->newer(it)), int(ShowEmbedding::NewerUnknown));
    delete doc;
}

void ShowEmbedding_Test::definitionCompatibility()
{
    const QString path = buildShow();
    struct Case { const char *what; Modes modes; bool compatible; const char *says; };
    const QList<Case> cases = {
        { "a comment changed", standardModes(), true, "" },
        { "mode removed",
          Modes() << qMakePair(QString("6ch"), QStringList() << "Dimmer" << "Red" << "Green" << "Blue" << "Pan" << "Tilt"),
          false, "is not in this computer's copy" },
        { "channel count changed",
          Modes() << qMakePair(QString("4ch"), QStringList() << "Dimmer" << "Red" << "Green" << "Blue" << "White"),
          false, "goes 4 → 5 channels" },
        { "channel kind changed",
          Modes() << qMakePair(QString("4ch"), QStringList() << "Dimmer" << "Red" << "Green" << "White"),
          false, "channel 4 is" },
    };
    for (const Case &c : cases)
    {
        newComputer();
        write(userFixture(), qxf(c.modes, "edited here"));
        Doc *doc = startDoc();
        open(doc, path);
        const ShowEmbedding::Compatibility comp = doc->showEmbedding()->compatibility(kKey);
        QVERIFY2(comp.compatible == c.compatible, c.what);
        if (!c.compatible)
        {
            QCOMPARE(comp.problems.size(), 1);
            QVERIFY2(comp.problems.first().contains(c.says), qPrintable(comp.problems.first()));
            // The fixtures it affects, by name.
            QVERIFY2(comp.problems.first().contains("Row 1") && comp.problems.first().contains("Row 2"),
                     qPrintable(comp.problems.first()));
        }
        delete doc;
    }
}

void ShowEmbedding_Test::scriptCompatibility()
{
    const QString path = buildShow();
    newComputer();
    write(userEffect(), effectJs(false, "no speed here"));
    write(userRgb(), rgbJs("edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();

    const ShowEmbedding::Compatibility fx = e->compatibility("effect:my-chase.js");
    QVERIFY(!fx.compatible);
    QCOMPARE(fx.problems.size(), 1);
    QVERIFY2(fx.problems.first().contains("Chase look") && fx.problems.first().contains("speed"),
             qPrintable(fx.problems.first()));

    // Only a comment differs: the matrix's setting is still there.
    QVERIFY(e->compatibility("rgb:my-rgb.js").compatible);
    delete doc;
}

void ShowEmbedding_Test::useThisComputersSwitchesAndIsEmbedded()
{
    const QString path = buildShow();
    newComputer();
    const QByteArray mine = qxf(standardModes(), "edited here");
    const QByteArray myScript = effectJs(true, "edited here");
    const QByteArray myRgb = rgbJs("edited here");
    write(userFixture(), mine);
    write(userEffect(), myScript);
    write(userRgb(), myRgb);
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();

    QString error;
    QVERIFY2(e->useComputers(kKey, &error), qPrintable(error));
    QVERIFY2(e->useComputers("effect:my-chase.js", &error), qPrintable(error));
    QVERIFY2(e->useComputers("rgb:my-rgb.js", &error), qPrintable(error));
    QVERIFY(e->differences().isEmpty());
    QCOMPARE(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile(), userFixture());
    QCOMPARE(fixtureNamed(doc, "Row 2")->fixtureDef()->definitionSourceFile(), userFixture());
    QCOMPARE(lookNamed(doc, "Chase look")->scriptPath(), userEffect());
    QCOMPARE(matrixScriptFile(doc), userRgb());
    QCOMPARE(theMatrix(doc)->property("size"), QString("3"));
    QVERIFY(doc->isModified());

    // Saved: this computer's copies are what the show carries now.
    const QString again = m_root->filePath("shows/B/show.qlcc");
    save(doc, again, true);
    QCOMPARE(e->item(kKey).bytes, mine);
    QCOMPARE(e->item("effect:my-chase.js").bytes, myScript);
    QCOMPARE(e->item("rgb:my-rgb.js").bytes, myRgb);
    delete doc;

    doc = startDoc();
    open(doc, again);
    QVERIFY(doc->showEmbedding()->differences().isEmpty());
    delete doc;
}

void ShowEmbedding_Test::useThisComputersRefusesWhatWouldOverlap()
{
    const QString path = buildShow();          // Row 1 at 1, Row 2 at 11, 4 channels each
    newComputer();
    write(userFixture(), qxf(Modes() << qMakePair(QString("4ch"), QStringList() << "Dimmer" << "Red" << "Green"
                                                  << "Blue" << "White" << "Pan" << "Tilt" << "Extra 1"
                                                  << "Extra 2" << "Extra 3" << "Extra 4" << "Extra 5")));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QVERIFY(!e->compatibility(kKey).compatible);
    QString error;
    QVERIFY(!e->useComputers(kKey, &error));
    QVERIFY2(error.contains("Row 1") && error.contains("Row 2"), qPrintable(error));
    // Nothing changed.
    QCOMPARE(fixtureNamed(doc, "Row 1")->channels(), quint32(4));
    QCOMPARE(e->differences().size(), 1);
    delete doc;

    // Room to grow: switched (asked first, in the app), and re-sized.
    newComputer();
    write(userFixture(), qxf(Modes() << qMakePair(QString("4ch"), QStringList() << "Dimmer" << "Red" << "Green"
                                                  << "Blue" << "White")));
    doc = startDoc();
    open(doc, path);
    QVERIFY2(doc->showEmbedding()->useComputers(kKey, &error), qPrintable(error));
    QCOMPARE(fixtureNamed(doc, "Row 1")->channels(), quint32(5));
    delete doc;
}

void ShowEmbedding_Test::keepTheShowsIsRemembered()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QCOMPARE(e->differences().size(), 1);
    e->keepShows(kKey);
    QVERIFY(e->differences().isEmpty());
    QVERIFY(under(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile(), e->workingDirectory()));
    const QString again = m_root->filePath("shows/B/show.qlcc");
    save(doc, again, true);
    QVERIFY(QString::fromUtf8(read(again)).contains("KeptAgainst"));
    delete doc;

    doc = startDoc();
    open(doc, again);
    QVERIFY(doc->showEmbedding()->differences().isEmpty());
    delete doc;

    // This computer's copy changed again: it is worth a word again.
    write(userFixture(), qxf(standardModes(), "edited again"));
    doc = startDoc();
    open(doc, again);
    QCOMPARE(doc->showEmbedding()->differences().size(), 1);
    delete doc;
}

void ShowEmbedding_Test::installTheShowsReplacesThisComputersFile()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    write(userEffect(), effectJs(true, "edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QString error;
    QVERIFY2(e->installShows(kKey, &error), qPrintable(error));
    QVERIFY2(e->installShows("effect:my-chase.js", &error), qPrintable(error));
    QCOMPARE(read(userFixture()), qxf(standardModes()));
    QCOMPARE(read(userEffect()), effectJs(true));
    QVERIFY(e->differences().isEmpty());
    QCOMPARE(e->showOnly().size(), 1);                       // the RGB script: only the show's
    QCOMPARE(fixtureNamed(doc, "Row 1")->fixtureDef()->definitionSourceFile(), userFixture());
    QCOMPARE(lookNamed(doc, "Chase look")->scriptPath(), userEffect());
    delete doc;
}

void ShowEmbedding_Test::saveNeverSwapsVersions()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    write(userEffect(), effectJs(true, "edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    const QString again = m_root->filePath("shows/B/show.qlcc");
    save(doc, again, true);
    ShowEmbedding *e = doc->showEmbedding();
    QCOMPARE(e->item(kKey).bytes, qxf(standardModes()));
    QCOMPARE(e->item("effect:my-chase.js").bytes, effectJs(true));
    QCOMPARE(e->item(kKey).from, QString("user"));          // where it first came from
    QCOMPARE(e->differences().size(), 2);                    // still to be reviewed
    delete doc;
}

void ShowEmbedding_Test::closingPutsThisComputersBack()
{
    const QString path = buildShow();
    newComputer();
    write(userFixture(), qxf(standardModes(), "edited here"));
    write(userEffect(), effectJs(true, "edited here"));
    write(userRgb(), rgbJs("edited here"));
    Doc *doc = startDoc();
    open(doc, path);
    const QString work = doc->showEmbedding()->workingDirectory();
    QVERIFY(QDir(work).exists());
    doc->clearContents();
    QCOMPARE(doc->fixtureDefCache()->fixtureDef(kMake, kModel)->definitionSourceFile(), userFixture());
    QCOMPARE(doc->effectScriptRunner()->cache()->scriptPath("my-chase"), userEffect());
    QCOMPARE(doc->rgbScriptsCache()->scriptFile("My RGB"), userRgb());
    QVERIFY(doc->showEmbedding()->items().isEmpty());
    QVERIFY(!QDir(work).exists());
    delete doc;

    // A computer without them: gone with the show.
    newComputer();
    doc = startDoc();
    open(doc, path);
    doc->clearContents();
    QVERIFY(doc->fixtureDefCache()->fixtureDef(kMake, kModel) == nullptr);
    QVERIFY(doc->rgbScriptsCache()->scriptFile("My RGB").isEmpty());
    QVERIFY(doc->effectScriptRunner()->cache()->scriptPath("my-chase").isEmpty());
    delete doc;
}

void ShowEmbedding_Test::aFileThatIsNotAShowLeavesTheOpenOneAlone()
{
    const QString path = buildShow();
    newComputer();
    Doc *doc = startDoc();
    open(doc, path);
    QCOMPARE(doc->showEmbedding()->showOnly().size(), 3);
    QVERIFY(!doc->showEmbedding()->readWorkspace(m_root->filePath("not-there.qlcc")));
    QVERIFY(write(m_root->filePath("notes.qlcc"), "<?xml version='1.0'?><!DOCTYPE Notes><Notes/>"));
    QVERIFY(!doc->showEmbedding()->readWorkspace(m_root->filePath("notes.qlcc")));
    QCOMPARE(doc->showEmbedding()->showOnly().size(), 3);
    delete doc;
}

void ShowEmbedding_Test::aCollectedFolderOpensCompleteAsQxw()
{
    const QString path = buildShow();
    // On A: what it carries, collected into a folder beside a .qxw of it.
    Doc *doc = startDoc();
    open(doc, path);
    HeadLayout map;
    map.key = "Test Maker|Step Row|4ch";
    map.size = QSize(2, 2);
    map.cells << QPoint(0, 0) << QPoint(1, 0) << QPoint(0, 1) << QPoint(1, 1);
    doc->monitorProperties()->setHeadLayout(map);
    doc->showEmbedding()->collect();
    const QString folder = m_root->filePath("transfer/Show");
    QStringList written;
    QVERIFY(doc->showEmbedding()->writeTransferFolder(folder, &written));
    QCOMPARE(written.size(), 4);
    QVERIFY(QFile::exists(folder + "/HeadLayouts/" + HeadLayoutLibrary::fileNameFor(map.key)));
    QVERIFY(read(folder + "/HeadLayouts/" + HeadLayoutLibrary::fileNameFor(map.key)).contains("Test Maker|Step Row|4ch"));
    QVERIFY(QFile::exists(folder + "/Fixtures/Test-Maker-Step-Row.qxf"));
    QVERIFY(QFile::exists(folder + "/EffectScripts/my-chase.js"));
    QVERIFY(QFile::exists(folder + "/RGBScripts/my-rgb.js"));
    QCOMPARE(read(folder + "/EffectScripts/my-chase.js"), effectJs(true));
    save(doc, folder + "/Show.qxw", false);
    delete doc;

    // A clean computer: complete, from the folder.
    newComputer();
    doc = startDoc();
    open(doc, folder + "/Show.qxw");
    Fixture *row = fixtureNamed(doc, "Row 1");
    QVERIFY(row != nullptr && !row->definitionUnavailable());
    QCOMPARE(row->channels(), quint32(4));
    QVERIFY(under(row->fixtureDef()->definitionSourceFile(), folder));
    QVERIFY(under(lookNamed(doc, "Chase look")->scriptPath(), folder));
    QVERIFY(under(matrixScriptFile(doc), folder));
    QCOMPARE(doc->showEmbedding()->showOnly().size(), 3);
    foreach (const ShowEmbedding::Item &it, doc->showEmbedding()->showOnly())
    {
        QVERIFY(it.fromShowFolder);
        QCOMPARE(it.from, QString("showfolder"));
    }
    // Saved as a .qlcc from there: it carries them.
    save(doc, m_root->filePath("transfer/again.qlcc"), true);
    QCOMPARE(doc->showEmbedding()->items().size(), 3);
    delete doc;
    // ...and the folder's files were never touched by closing it.
    QVERIFY(QFile::exists(folder + "/Fixtures/Test-Maker-Step-Row.qxf"));
}

void ShowEmbedding_Test::transferPicturesHaveAPlaceEach()
{
    const QString show = m_root->filePath("Show");
    QVERIFY(write(show + "/images/pic.png", "pic"));
    QVERIFY(write(m_root->filePath("A/a.png"), "one"));
    QVERIFY(write(m_root->filePath("B/a.png"), "two"));
    QVERIFY(write(m_root->filePath("C/a.png"), "one"));
    Doc *doc = startDoc();
    doc->setWorkspacePath(show);
    MonitorProperties *mp = doc->monitorProperties();
    mp->addImage(m_root->filePath("A/a.png"));
    Tower *tower = mp->addTower();
    tower->setFaces(true);
    tower->setFacesPattern(m_root->filePath("B/a.png"));
    Truss *truss = mp->addTruss();
    truss->setSock(true);
    truss->setSockPattern(m_root->filePath("C/a.png"));
    mp->addImage(m_root->filePath("gone/missing.png"));
    RGBMatrix *matrix = new RGBMatrix(doc);
    RGBImage *image = new RGBImage(doc);
    image->setFilename(show + "/images/pic.png");
    matrix->setAlgorithm(image);
    QVERIFY(doc->addFunction(matrix));

    const QMap<QString, QString> places = doc->showEmbedding()->transferPictures(
        QStringList() << m_root->filePath("A/a.png"));
    QCOMPARE(places.size(), 4);
    QCOMPARE(places.value(QFileInfo(show + "/images/pic.png").absoluteFilePath()), QString("images/pic.png"));
    const QString a = places.value(QFileInfo(m_root->filePath("A/a.png")).absoluteFilePath());
    const QString b = places.value(QFileInfo(m_root->filePath("B/a.png")).absoluteFilePath());
    const QString c = places.value(QFileInfo(m_root->filePath("C/a.png")).absoluteFilePath());
    QCOMPARE(a, QString("images/a.png"));
    QCOMPARE(c, a);
    QCOMPARE(b, QString("images/a-2.png"));

    const QString folder = m_root->filePath("transfer/Show");
    QStringList written;
    QVERIFY(doc->showEmbedding()->writeTransferFolder(folder, &written, places));
    QCOMPARE(written.size(), 3);
    QCOMPARE(read(folder + "/images/pic.png"), QByteArray("pic"));
    QCOMPARE(read(folder + "/images/a.png"), QByteArray("one"));
    QCOMPARE(read(folder + "/images/a-2.png"), QByteArray("two"));

    // Written with them as its paths, the show names its copies.
    doc->setComponentPathOverrides(places);
    save(doc, folder + "/Show.qxw", false);
    doc->setComponentPathOverrides(QMap<QString, QString>());
    const QByteArray xml = read(folder + "/Show.qxw");
    QVERIFY2(xml.contains("Source=\"images/a.png\""), xml.constData());
    QVERIFY(xml.contains("FacesPattern=\"images/a-2.png\""));
    QVERIFY(xml.contains("SockPattern=\"images/a.png\""));
    QVERIFY(xml.contains("<Filename>images/pic.png</Filename>"));
    // ... and the open show still names its own, nothing copied beside it.
    QCOMPARE(tower->facesPattern(), m_root->filePath("B/a.png"));
    QVERIFY(!QFile::exists(show + "/images/a.png"));
    delete doc;
}

/* Computer A: a lamp whose dimmer (channel 1) has a modifier of A's own. */
QString ShowEmbedding_Test::buildModifierShow(bool embed)
{
    newComputer();
    write(userModifier(), limiter(134));
    Doc *doc = startDoc();
    Fixture *fx = new Fixture(doc);
    fx->setName("LM70 #1");
    fx->setChannels(3);
    fx->setAddress(20);
    ChannelModifier *mod = doc->modifiersCache()->modifier(kNoStrobe);
    if (mod != nullptr)
    {
        fx->setChannelModifier(2, mod);
        doc->addFixture(fx);
    }
    const QString path = m_root->filePath(embed ? "shows/A/lamp.qlcc" : "shows/A/lamp.qxw");
    save(doc, path, embed);
    delete doc;
    return path;
}

void ShowEmbedding_Test::aMissingModifierKeepsItsName()
{
    const QString path = buildModifierShow(false);
    QVERIFY(read(path).contains("Name=\"LED-No Strobe\""));

    newComputer();
    Doc *doc = startDoc();
    open(doc, path);
    Fixture *fx = fixtureNamed(doc, "LM70 #1");
    QVERIFY(fx != nullptr);
    QCOMPARE(fx->missingModifierChannels(), QList<quint32>() << 2);
    QVERIFY(fx->channelModifier(2) != nullptr);
    QCOMPARE(fx->channelModifier(2)->name(), kNoStrobe);
    for (int v = 0; v < 256; ++v)
        QCOMPARE(int(fx->channelModifier(2)->getValue(uchar(v))), v);
    QCOMPARE(sentAtFull(doc, 22), 255);

    // Saved as it was, in both kinds of file; the show has no curve to carry.
    const QString again = m_root->filePath("shows/B/lamp.qxw");
    save(doc, again, false);
    QVERIFY(read(again).contains("<Modifier Channel=\"2\" Name=\"LED-No Strobe\"/>"));
    const QString qlcc = m_root->filePath("shows/B/lamp.qlcc");
    save(doc, qlcc, true);
    QVERIFY(read(qlcc).contains("<Modifier Channel=\"2\" Name=\"LED-No Strobe\"/>"));
    QVERIFY(!doc->showEmbedding()->hasItem(kModKey));

    // The name does not outlive the show.
    doc->clearContents();
    QVERIFY(doc->modifiersCache()->modifier(kNoStrobe) == nullptr);
    delete doc;

    // With the file there, it is what it was, and the next save carries it.
    write(userModifier(), limiter(134));
    doc = startDoc();
    open(doc, qlcc);
    fx = fixtureNamed(doc, "LM70 #1");
    QVERIFY(fx->missingModifierChannels().isEmpty());
    QCOMPARE(sentAtFull(doc, 22), 134);
    save(doc, qlcc, true);
    QCOMPARE(doc->showEmbedding()->item(kModKey).bytes, limiter(134));
    delete doc;
}

void ShowEmbedding_Test::theShowCarriesItsModifiers()
{
    const QString path = buildModifierShow(true);
    newComputer();
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QCOMPARE(e->showOnly().size(), 1);
    QCOMPARE(e->showOnly().first().key(), kModKey);
    QCOMPARE(e->showOnly().first().displayName(), QString("LED-No Strobe (channel modifier)"));
    Fixture *fx = fixtureNamed(doc, "LM70 #1");
    QVERIFY(fx->missingModifierChannels().isEmpty());
    QCOMPARE(sentAtFull(doc, 22), 134);

    // Opened, played, saved: this computer's folder has nothing new.
    const QString again = m_root->filePath("shows/B/lamp.qlcc");
    save(doc, again, true);
    QCOMPARE(e->item(kModKey).bytes, limiter(134));
    QVERIFY(QLCModifiersCache::userTemplateDirectory().entryList(QDir::Files).isEmpty());

    // Collect for Transfer writes it out beside the show.
    QVERIFY(e->writeTransferFolder(m_root->filePath("transfer")));
    QCOMPARE(read(m_root->filePath("transfer/ChannelModifiers/LED-No Strobe.qxmt")), limiter(134));

    QString error;
    QVERIFY2(e->installShows(kModKey, &error), qPrintable(error));
    QCOMPARE(read(userModifier()), limiter(134));
    QVERIFY(e->showOnly().isEmpty());
    QCOMPARE(sentAtFull(doc, 22), 134);
    doc->clearContents();
    QVERIFY(doc->modifiersCache()->modifier(kNoStrobe) != nullptr);     // installed
    delete doc;

    // A copy that can't be read: said, the name kept, the copy kept.
    QByteArray bytes = read(again);
    bytes.replace("<Handler ", "<Handled ");
    write(again, bytes);
    newComputer();
    doc = startDoc();
    open(doc, again);
    QVERIFY(!doc->showEmbedding()->problems().isEmpty());
    QCOMPARE(fixtureNamed(doc, "LM70 #1")->missingModifierChannels(), QList<quint32>() << 2);
    save(doc, again, true);
    QVERIFY(doc->showEmbedding()->hasItem(kModKey));
    delete doc;

    // The folder beside a show without its own copy.
    const QString qxw = m_root->filePath("transfer/lamp.qxw");
    QVERIFY(QFile::copy(buildModifierShow(false), qxw));
    newComputer();
    doc = startDoc();
    open(doc, qxw);
    QCOMPARE(sentAtFull(doc, 22), 134);
    delete doc;
}

void ShowEmbedding_Test::aDifferentModifierUsesTheShows()
{
    const QString path = buildModifierShow(true);
    newComputer();
    write(userModifier(), limiter(200));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();
    QCOMPARE(e->differences().size(), 1);
    QCOMPARE(sentAtFull(doc, 22), 134);
    const ShowEmbedding::Compatibility c = e->compatibility(kModKey);
    QVERIFY(!c.compatible);
    QCOMPARE(c.problems.size(), 1);
    QVERIFY2(c.problems.first().startsWith("LM70 #1, channel 3 ")
             && c.problems.first().endsWith("at full it sends 134 now, 200 with this computer's"),
             qPrintable(c.problems.first()));

    QString error;
    e->clearUndo();
    QVERIFY2(e->useComputers(kModKey, &error), qPrintable(error));
    QCOMPARE(sentAtFull(doc, 22), 200);
    QVERIFY(e->differences().isEmpty());
    QVERIFY(e->undoChoices());
    QCOMPARE(sentAtFull(doc, 22), 134);
    QCOMPARE(e->differences().size(), 1);

    // Used and saved: the show carries this computer's.
    QVERIFY(e->useComputers(kModKey));
    const QString used = m_root->filePath("shows/B/lamp.qlcc");
    save(doc, used, true);
    QCOMPARE(e->item(kModKey).bytes, limiter(200));

    // Kept instead: not said again, on this computer.
    open(doc, path);
    QCOMPARE(e->differences().size(), 1);
    e->keepShows(kModKey);
    QVERIFY(e->differences().isEmpty());
    const QString kept = m_root->filePath("shows/C/lamp.qlcc");
    save(doc, kept, true);
    open(doc, kept);
    QVERIFY(e->differences().isEmpty());
    QCOMPARE(sentAtFull(doc, 22), 134);
    delete doc;

    // The same curve saved by somebody else is no difference.
    write(userModifier(), limiter(134, "somebody else"));
    doc = startDoc();
    open(doc, path);
    QVERIFY(doc->showEmbedding()->differences().isEmpty());
    QCOMPARE(int(doc->showEmbedding()->item(kModKey).state), int(ShowEmbedding::Identical));
    delete doc;
}

void ShowEmbedding_Test::aModifierEditedHereIsWhatTheShowCarries()
{
    const QString path = buildModifierShow(true);
    newComputer();
    write(userModifier(), limiter(200));
    Doc *doc = startDoc();
    open(doc, path);
    ShowEmbedding *e = doc->showEmbedding();

    // What the modifier window's Save does.
    write(userModifier(), limiter(120));
    ChannelModifier edited;
    QVERIFY(edited.fromXML(limiter(120), ChannelModifier::UserTemplate));
    ChannelModifier *mod = doc->modifiersCache()->modifier(kNoStrobe);
    mod->setModifierMap(edited.modifierMap());
    mod->setSourceFile(userModifier());
    e->modifierSaved(kNoStrobe);
    QVERIFY(doc->isModified());
    QVERIFY(e->differences().isEmpty());
    QCOMPARE(sentAtFull(doc, 22), 120);
    const QString again = m_root->filePath("shows/B/lamp.qlcc");
    save(doc, again, true);
    QCOMPARE(e->item(kModKey).bytes, limiter(120));

    // It is this computer's now: the next show gets it too.
    doc->clearContents();
    QCOMPARE(int(doc->modifiersCache()->modifier(kNoStrobe)->getValue(255)), 120);
    delete doc;
}

void ShowEmbedding_Test::closingPutsThisComputersModifiersBack()
{
    const QString path = buildModifierShow(true);
    newComputer();
    write(userModifier(), limiter(200));
    Doc *doc = startDoc();
    ChannelModifier *mine = doc->modifiersCache()->modifier(kNoStrobe);
    open(doc, path);
    QVERIFY(doc->modifiersCache()->modifier(kNoStrobe) != mine);
    doc->clearContents();
    QCOMPARE(doc->modifiersCache()->modifier(kNoStrobe), mine);
    QCOMPARE(int(mine->getValue(255)), 200);
    delete doc;
}

QTEST_MAIN(ShowEmbedding_Test)
