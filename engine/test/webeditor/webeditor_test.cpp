/*
  Q Light Controller Plus - Unit test
  webeditor_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QFileInfo>
#include <QtTest>
#include <QFile>
#include <QDir>
#include <QSet>

#include "webeditor_test.h"
#include "resource_paths.h"
#include "showtreecontroller.h"
#include "qlcfixturedefcache.h"
#include "showembedding.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "function.h"
#include "fixture.h"
#include "qlcfile.h"
#include "doc.h"

namespace
{
    const char *kInstall =
        "node (20 or later) is needed by this test and was not found. Install it: "
        "macOS `brew install node`, Debian/Ubuntu `sudo apt install nodejs`, "
        "Windows https://nodejs.org (or set QLC_NODE=/path/to/node).";

    struct Counts
    {
        int fixtures = 0;
        int groups = 0;
        int palettes = 0;
        int functions = 0;      // not counting what the Show Tree generates
        int cues = 0;
    };

    Counts countsOf(const Doc *doc)
    {
        Counts c;
        c.fixtures = doc->fixtures().size();
        c.groups = doc->fixtureGroups().size();
        c.palettes = doc->palettes().size();
        for (const Function *f : doc->functions())
            if (doc->showTree() == nullptr || !doc->showTree()->isGenerated(f->id()))
                c.functions++;
        if (doc->showTree() != nullptr)
            for (const ShowTree::Production &p : doc->showTree()->productions())
                for (const ShowTree::CueList &l : p.lists)
                    c.cues += l.cues.size();
        return c;
    }

    /* The text of the first <name>...</name> in a file (the whole element). */
    QByteArray elementBytes(const QByteArray &file, const QByteArray &name)
    {
        const int s = file.indexOf("<" + name + ">");
        const int s2 = s >= 0 ? s : file.indexOf("<" + name + " ");
        if (s2 < 0)
            return QByteArray();
        const QByteArray close = "</" + name + ">";
        const int e = file.indexOf(close, s2);
        return e < 0 ? QByteArray() : file.mid(s2, e + close.size() - s2);
    }

    QByteArray readAll(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
}

void WebEditor_Test::initTestCase()
{
    QVERIFY(m_tmp.isValid());
    m_root = QDir::cleanPath(QStringLiteral(QLC_WEBEDITOR_SOURCE_ROOT));
    QVERIFY2(QFileInfo::exists(m_root + "/webeditor/tools/apply-edits.mjs"),
             qPrintable("no webeditor/ under " + m_root));

    m_node = qEnvironmentVariable("QLC_NODE");
    if (m_node.isEmpty())
        m_node = QStandardPaths::findExecutable(QStringLiteral("node"));
    if (m_node.isEmpty())
    {
        // A non-interactive shell (the gate over ssh) may not have these on PATH.
        m_node = QStandardPaths::findExecutable(QStringLiteral("node"),
                     QStringList() << "/opt/homebrew/bin" << "/usr/local/bin" << "/usr/bin"
                                   << "C:/Program Files/nodejs");
    }
    QVERIFY2(!m_node.isEmpty() && QFileInfo(m_node).isExecutable(), kInstall);

    int rc = -1;
    const QString version = runNode(QStringList() << "--version", &rc, 30000).trimmed();
    QVERIFY2(rc == 0, qPrintable(QString("%1 --version failed: %2").arg(m_node, version)));
    const int major = version.mid(1).section('.', 0, 0).toInt();
    QVERIFY2(version.startsWith('v') && major >= 20,
             qPrintable(QString("node %1 at %2 is too old (20 or later). %3").arg(version, m_node, kInstall)));
    qInfo() << "node" << version << "at" << m_node;
}

QString WebEditor_Test::runNode(const QStringList &args, int *exitCode, int timeoutMs) const
{
    QProcess p;
    p.setWorkingDirectory(m_root);
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(m_node, args);
    if (!p.waitForStarted(30000))
    {
        *exitCode = -1;
        return QStringLiteral("could not start %1: %2").arg(m_node, p.errorString());
    }
    if (!p.waitForFinished(timeoutMs))
    {
        p.kill();
        p.waitForFinished(5000);
        *exitCode = -2;
        return QStringLiteral("timed out: ") + QString::fromUtf8(p.readAll());
    }
    *exitCode = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -3;
    return QString::fromUtf8(p.readAll());
}

void WebEditor_Test::nodeUnitTests()
{
    const QDir dir(m_root + "/webeditor/test");
    const QStringList tests = dir.entryList(QStringList() << "*.test.mjs", QDir::Files, QDir::Name);
    QVERIFY2(tests.size() >= 5, qPrintable("webeditor/test has only " + tests.join(' ')));
    QStringList args;
    args << "--test";
    for (const QString &t : tests)
        args << dir.absoluteFilePath(t);
    int rc = -1;
    const QString out = runNode(args, &rc);
    if (rc != 0)
        qWarning().noquote() << out.right(8000);
    QVERIFY2(rc == 0, qPrintable(QString("node --test webeditor/test failed (exit %1)").arg(rc)));
    QVERIFY2(out.contains("# fail 0") || out.contains("fail 0"), qPrintable(out.right(2000)));
}

Doc *WebEditor_Test::newDoc()
{
    Doc *doc = new Doc(this);
    doc->fixtureDefCache()->loadMap(QDir(INTERNAL_FIXTUREDIR));
    return doc;
}

/* As App::loadXML: the show's embedded copies first, then <Engine>. */
bool WebEditor_Test::open(Doc *doc, const QString &path)
{
    doc->clearContents();
    doc->setWorkspacePath(QFileInfo(path).absolutePath());
    if (!doc->showEmbedding()->readWorkspace(path))
        return false;
    doc->showEmbedding()->apply(QFileInfo(path).absolutePath());
    QXmlStreamReader *xml = QLCFile::getXMLReader(path);
    if (xml == nullptr)
        return false;
    while (!xml->atEnd())
        if (xml->readNext() == QXmlStreamReader::DTD)
            break;
    bool ok = false;
    if (xml->readNextStartElement())
    {
        while (xml->readNextStartElement())
        {
            if (xml->name() == QLatin1String("Engine"))
                ok = doc->loadXML(*xml, false);
            else
                xml->skipCurrentElement();
        }
    }
    const bool err = xml->hasError();
    QLCFile::releaseXMLReader(xml);
    return ok && !err;
}

void WebEditor_Test::editsTakeAndNothingElseMoves_data()
{
    QTest::addColumn<QString>("show");
    QTest::newRow("PadBench (a Show Tree)") << "test-workspaces/PadBench.qlcc";
    QTest::newRow("DanceHysteria 0.1 (202 fixtures)") << "test-workspaces/DanceHysteria-0.1.qlcc";
    QTest::newRow("Sample.qxw") << "resources/samples/Sample.qxw";
}

void WebEditor_Test::editsTakeAndNothingElseMoves()
{
    QFETCH(QString, show);
    const QString in = m_root + "/" + show;
    QVERIFY2(QFileInfo::exists(in), qPrintable(in));

    // What the show holds, by the engine.
    Doc *doc = newDoc();
    QVERIFY2(open(doc, in), qPrintable("the engine does not open " + in));
    const Counts before = countsOf(doc);
    QVERIFY(before.fixtures > 0);
    const Fixture *first = doc->fixtures().first();
    const quint32 renamed = first->id();
    const QLCPalette *pal = doc->palettes().isEmpty() ? nullptr : doc->palettes().first();
    const quint32 palId = pal == nullptr ? QLCPalette::invalidId() : pal->id();
    quint32 cueId = 0, listId = 0;
    bool hasCue = false;
    if (doc->showTree() != nullptr)
        for (const ShowTree::Production &p : doc->showTree()->productions())
            for (const ShowTree::CueList &l : p.lists)
                if (!l.cues.isEmpty() && !hasCue)
                {
                    cueId = l.cues.first().id;
                    listId = l.id;
                    hasCue = true;
                }
    // A free 3-channel stretch in universe 1 for the new fixture.
    QSet<quint32> used;
    for (const Fixture *f : doc->fixtures())
        if (f->universe() == 0)
            for (quint32 c = 0; c < f->channels(); c++)
                used.insert(f->address() + c);
    quint32 address = 0;
    while (used.contains(address) || used.contains(address + 1) || used.contains(address + 2))
        address++;
    QVERIFY(address + 3 <= 512);

    QJsonArray edits;
    edits << QJsonObject{ { "op", "setChildText" }, { "target", QJsonObject{ { "fixture", int(renamed) } } },
                          { "child", "Name" }, { "value", "Web <Renamed> & \"Co\"" } };
    edits << QJsonObject{ { "op", "addFixture" }, { "manufacturer", "Chauvet" }, { "model", "SlimPAR 56" },
                          { "mode", "3-Ch" }, { "name", "Web Wash" }, { "universe", 0 }, { "address", int(address) } };
    edits << QJsonObject{ { "op", "addGroup" }, { "name", "Web Group" } };
    if (pal != nullptr)
        edits << QJsonObject{ { "op", "setAttr" }, { "target", QJsonObject{ { "palette", int(palId) } } },
                              { "name", "Name" }, { "value", "Web Palette" } };
    if (hasCue)
    {
        edits << QJsonObject{ { "op", "setAttr" }, { "target", QJsonObject{ { "cue", int(cueId) } } },
                              { "name", "Name" }, { "value", "Web Cue" } };
        // A new cue: the next tree id, no Collection (the app's bake makes it).
        edits << QJsonObject{ { "op", "addTreeNode" }, { "target", QJsonObject{ { "cueList", int(listId) } } },
                              { "element", QJsonObject{ { "name", "Cue" },
                                    { "attrs", QJsonArray{ QJsonArray{ "Number", "99" }, QJsonArray{ "Name", "Web New Cue" } } } } } };
    }
    const QString editsPath = m_tmp.filePath(QFileInfo(in).baseName() + ".edits.json");
    QFile ef(editsPath);
    QVERIFY(ef.open(QIODevice::WriteOnly));
    ef.write(QJsonDocument(edits).toJson());
    ef.close();

    // The page's code applies them.
    const QString out = m_tmp.filePath(QFileInfo(in).baseName() + ".web." + QFileInfo(in).suffix());
    int rc = -1;
    const QString log = runNode(QStringList() << m_root + "/webeditor/tools/apply-edits.mjs"
                                              << in << editsPath << out, &rc);
    QVERIFY2(rc == 0, qPrintable("apply-edits failed: " + log));
    const QJsonObject result = QJsonDocument::fromJson(log.trimmed().section('\n', -1).toUtf8()).object();
    QVERIFY2(result.value("ok").toBool(), qPrintable(log));
    const quint32 added = quint32(result.value("results").toArray().at(1).toObject().value("id").toInt(-1));
    const quint32 group = quint32(result.value("results").toArray().at(2).toObject().value("id").toInt(-1));
    const quint32 newCue = hasCue ? quint32(result.value("results").toArray().last().toObject().value("id").toInt(-1))
                                  : 0;

    // Outside the subset, byte for byte.
    const QByteArray inBytes = readAll(in), outBytes = readAll(out);
    for (const QByteArray &name : { QByteArray("InputOutputMap"), QByteArray("VirtualConsole"),
                                    QByteArray("SimpleDesk"), QByteArray("Monitor") })
        QCOMPARE(elementBytes(outBytes, name), elementBytes(inBytes, name));
    // Everything up to the end of <Creator> (the new <Embedded> goes after it).
    const int creatorEnd = inBytes.indexOf("</Creator>");
    QVERIFY(creatorEnd > 0);
    QCOMPARE(outBytes.left(creatorEnd), inBytes.left(creatorEnd));
    QCOMPARE(outBytes.contains("EditedBy=\"web\""), inBytes.contains("<ShowTree") && (pal != nullptr || hasCue));

    // The engine opens it, and the edits mean what they said.
    auto check = [&](Doc *d, const char *when) {
        const Counts now = countsOf(d);
        QVERIFY2(now.fixtures == before.fixtures + 1, when);
        QVERIFY2(now.groups == before.groups + 1, when);
        QVERIFY2(now.palettes == before.palettes, when);
        QVERIFY2(now.functions == before.functions, when);
        QVERIFY2(now.cues == before.cues + (hasCue ? 1 : 0), when);
        const Fixture *r = d->fixture(renamed);
        QVERIFY2(r != nullptr && r->name() == "Web <Renamed> & \"Co\"", when);
        const Fixture *n = d->fixture(added);
        QVERIFY2(n != nullptr, when);
        QCOMPARE(n->name(), QString("Web Wash"));
        QVERIFY2(n->fixtureDef() != nullptr && n->fixtureDef()->model() == "SlimPAR 56", when);
        QVERIFY2(n->fixtureMode() != nullptr && n->fixtureMode()->name() == "3-Ch", when);
        QCOMPARE(n->channels(), quint32(3));
        QCOMPARE(n->address(), address);
        const FixtureGroup *g = d->fixtureGroup(group);
        QVERIFY2(g != nullptr && g->name() == "Web Group", when);
        if (pal != nullptr)
            QVERIFY2(d->palette(palId) != nullptr && d->palette(palId)->name() == "Web Palette", when);
        if (hasCue)
        {
            const ShowTree::Cue *c = d->showTree()->cue(cueId);
            QVERIFY2(c != nullptr && c->name == "Web Cue", when);
            const ShowTree::Cue *nc = d->showTree()->cue(newCue);
            QVERIFY2(nc != nullptr && nc->name == "Web New Cue", when);
            QVERIFY2(d->showTree()->listOfCue(newCue) != nullptr && d->showTree()->listOfCue(newCue)->id == listId, when);
        }
        // Everything else is where it was.
        for (const Fixture *f : doc->fixtures())
            if (f->id() != renamed)
            {
                const Fixture *g2 = d->fixture(f->id());
                QVERIFY2(g2 != nullptr && g2->name() == f->name() && g2->address() == f->address()
                         && g2->universe() == f->universe() && g2->channels() == f->channels(), when);
            }
    };
    Doc *edited = newDoc();
    QVERIFY2(open(edited, out), qPrintable("the engine does not open the edited show:\n" + log));
    check(edited, "opened");
    if (QTest::currentTestFailed())
        return;
    // The embedded definition is the library's, intact.
    const ShowEmbedding::Item item = edited->showEmbedding()->item(QStringLiteral("fixture:Chauvet|SlimPAR 56"));
    QCOMPARE(item.manufacturer, QString("Chauvet"));
    QCOMPARE(item.bytes, readAll(QString(INTERNAL_FIXTUREDIR) + "Chauvet/Chauvet-SlimPAR-56.qxf"));
    QVERIFY(edited->showEmbedding()->problems().isEmpty());

    // The app saves it, and it opens the same again.
    const QString again = m_tmp.filePath(QFileInfo(in).baseName() + ".saved." + QFileInfo(in).suffix());
    {
        QFile f(again);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QXmlStreamWriter w(&f);
        w.setAutoFormatting(true);
        w.writeStartDocument();
        w.writeDTD(QStringLiteral("<!DOCTYPE Workspace>"));
        w.writeStartElement(QStringLiteral("Workspace"));
        edited->showEmbedding()->collect();
        edited->showEmbedding()->saveXML(&w);
        QVERIFY(edited->saveXML(&w));
        w.writeEndElement();
        w.writeEndDocument();
    }
    Doc *reopened = newDoc();
    QVERIFY(open(reopened, again));
    check(reopened, "saved by the engine and opened again");

    delete reopened;
    delete edited;
    delete doc;
}

QTEST_MAIN(WebEditor_Test)
