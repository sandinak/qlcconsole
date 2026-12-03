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
#include "monitorproperties.h"
#include "stagetarget.h"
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

    /* The bytes of `out` outside the page's changes are `in`'s, and each
       changed input range lies in an allowed element or is the insertion of
       one of the added tags. Empty when so, else what is wrong. */
    QString verifyChanges(const QByteArray &in, const QByteArray &out, const QJsonArray &changes,
                          const QList<QPair<int, int>> &allowed, const QList<QByteArray> &addedTags)
    {
        int pi = 0, po = 0;
        for (const QJsonValue &v : changes)
        {
            const QJsonArray ci = v.toObject().value("in").toArray(), co = v.toObject().value("out").toArray();
            const int i0 = ci.at(0).toInt(), i1 = ci.at(1).toInt(), o0 = co.at(0).toInt(), o1 = co.at(1).toInt();
            if (!(i0 >= pi && o0 >= po && i1 >= i0 && o1 >= o0))
                return QStringLiteral("changes out of order");
            if (out.mid(po, o0 - po) != in.mid(pi, i0 - pi))
                return QStringLiteral("bytes %1-%2 outside the changes differ").arg(pi).arg(i0);
            bool ok = false;
            if (i0 == i1)
            {
                const QByteArray what = out.mid(o0, o1 - o0).trimmed();
                for (const QByteArray &tag : addedTags)
                    ok = ok || what.startsWith(tag);
            }
            for (const QPair<int, int> &r : allowed)
                ok = ok || (r.first >= 0 && i0 >= r.first && i1 <= r.second);
            if (!ok)
                return QStringLiteral("input bytes %1-%2 changed, outside every edited element: %3")
                    .arg(i0).arg(i1).arg(QString::fromUtf8(in.mid(i0, qMin(i1 - i0, 200))));
            pi = i1;
            po = o1;
        }
        return out.mid(po) == in.mid(pi) ? QString() : QStringLiteral("the bytes after the last change differ");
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
    // Each by name: a file git never had (a .gitignore rule) is a failure,
    // not a silently smaller run.
    for (const char *name : { "xmldoc", "roundtrip", "show", "units", "pack", "applyedits", "review", "page", "patch", "groups", "cues", "palettes", "editpages", "pages" })
        QVERIFY2(tests.contains(QString("%1.test.mjs").arg(name)),
                 qPrintable(QString("webeditor/test/%1.test.mjs is missing").arg(name)));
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

Doc *WebEditor_Test::newDoc(bool library)
{
    Doc *doc = new Doc(this);
    if (library)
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
    QTest::addColumn<bool>("library");
    QTest::newRow("PadBench (a Show Tree)") << "test-workspaces/PadBench.qlcc" << true;
    QTest::newRow("DanceHysteria 0.1 (202 fixtures)") << "test-workspaces/DanceHysteria-0.1.qlcc" << true;
    QTest::newRow("Sample.qxw") << "resources/samples/Sample.qxw" << true;
    // No fixture library on this computer: the new fixture's definition can
    // only come from the show's embedded copy (materialized, loaded, matched).
    QTest::newRow("PadBench, no fixture library here") << "test-workspaces/PadBench.qlcc" << false;
}

void WebEditor_Test::editsTakeAndNothingElseMoves()
{
    QFETCH(QString, show);
    QFETCH(bool, library);
    const QString in = m_root + "/" + show;
    QVERIFY2(QFileInfo::exists(in), qPrintable(in));

    // What the show holds, by the engine.
    Doc *doc = newDoc(library);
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

    // Outside the edited elements, byte for byte: the page's changes are
    // [in) -> [out) ranges; every gap between them must be the input's, and
    // each changed input range must lie in an element an edit names (or be
    // a pure insertion of an element an edit adds).
    const QByteArray inBytes = readAll(in), outBytes = readAll(out);
    const QJsonArray changes = result.value("changes").toArray();
    QVERIFY2(!changes.isEmpty(), qPrintable(log));
    const auto lineAt = [&](const QByteArray &needle) -> QPair<int, int> {
        const int a = inBytes.indexOf(needle);
        if (a < 0)
            return qMakePair(-1, -1);
        const int e = inBytes.indexOf('\n', a);
        return qMakePair(a, e < 0 ? int(inBytes.size()) : e);
    };
    QList<QPair<int, int>> allowed;
    {
        // The renamed fixture: the first <Fixture> block holding its <ID>.
        const QByteArray idTag = "<ID>" + QByteArray::number(renamed) + "</ID>";
        for (int a = inBytes.indexOf("<Fixture>"); a >= 0; a = inBytes.indexOf("<Fixture>", a + 1))
        {
            const int e = inBytes.indexOf("</Fixture>", a);
            if (e > a && inBytes.mid(a, e - a).contains(idTag))
            {
                allowed << qMakePair(a, e + 10);
                break;
            }
        }
        if (pal != nullptr)
            allowed << lineAt("<Palette ID=\"" + QByteArray::number(palId) + "\" ");
        if (hasCue)
            allowed << lineAt("<Cue ID=\"" + QByteArray::number(cueId) + "\" ");
        // EditedBy="web" and NextId: the tree's start tag.
        if (inBytes.contains("<ShowTree "))
            allowed << lineAt("<ShowTree ");
    }
    const QList<QByteArray> addedTags = { "<Fixture>", "<FixtureGroup ", "<Embedded>", "<FixtureDefinition ", "<Cue " };
    int pi = 0, po = 0;
    for (const QJsonValue &v : changes)
    {
        const QJsonArray ci = v.toObject().value("in").toArray(), co = v.toObject().value("out").toArray();
        const int i0 = ci.at(0).toInt(), i1 = ci.at(1).toInt(), o0 = co.at(0).toInt(), o1 = co.at(1).toInt();
        QVERIFY2(i0 >= pi && o0 >= po && i1 >= i0 && o1 >= o0, "changes out of order");
        QVERIFY2(outBytes.mid(po, o0 - po) == inBytes.mid(pi, i0 - pi),
                 qPrintable(QString("bytes %1-%2 outside the changes differ").arg(pi).arg(i0)));
        bool ok = false;
        if (i0 == i1)
        {
            const QByteArray what = outBytes.mid(o0, o1 - o0).trimmed();
            for (const QByteArray &tag : addedTags)
                ok = ok || what.startsWith(tag);
        }
        for (const QPair<int, int> &r : allowed)
            ok = ok || (r.first >= 0 && i0 >= r.first && i1 <= r.second);
        QVERIFY2(ok, qPrintable(QString("input bytes %1-%2 changed, outside every edited element: %3")
                                .arg(i0).arg(i1).arg(QString::fromUtf8(inBytes.mid(i0, qMin(i1 - i0, 200))))));
        pi = i1;
        po = o1;
    }
    QVERIFY2(outBytes.mid(po) == inBytes.mid(pi), "the bytes after the last change differ");
    QCOMPARE(outBytes.contains("EditedBy=\"web\""), inBytes.contains("<ShowTree"));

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
    Doc *edited = newDoc(library);
    QVERIFY2(open(edited, out), qPrintable("the engine does not open the edited show:\n" + log));
    check(edited, "opened");
    if (QTest::currentTestFailed())
        return;
    // The embedded definition is the library's, intact.
    const ShowEmbedding::Item item = edited->showEmbedding()->item(QStringLiteral("fixture:Chauvet|SlimPAR 56"));
    QCOMPARE(item.manufacturer, QString("Chauvet"));
    QCOMPARE(item.bytes, readAll(QString(INTERNAL_FIXTUREDIR) + "Chauvet/Chauvet-SlimPAR-56.qxf"));
    QVERIFY(edited->showEmbedding()->problems().isEmpty());
    if (!library)
        QVERIFY2(item.usingShow, "with no library here, the show's own copy is the one in use");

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
    Doc *reopened = newDoc(library);
    QVERIFY(open(reopened, again));
    check(reopened, "saved by the engine and opened again");

    delete reopened;
    delete edited;
    delete doc;
}

void WebEditor_Test::patchAndGroupsThroughThePage_data()
{
    editsTakeAndNothingElseMoves_data();
}

void WebEditor_Test::patchAndGroupsThroughThePage()
{
    QFETCH(QString, show);
    QFETCH(bool, library);
    const QString in = m_root + "/" + show;
    QVERIFY2(QFileInfo::exists(in), qPrintable(in));

    Doc *doc = newDoc(library);
    QVERIFY2(open(doc, in), qPrintable("the engine does not open " + in));
    const Counts before = countsOf(doc);
    const Fixture *first = doc->fixtures().first();
    const quint32 firstId = first->id();
    const quint32 firstHeads = first->heads();
    // Nine free channels in universe 1 (file universe 0), 1-based address a.
    QSet<quint32> used;
    for (const Fixture *f : doc->fixtures())
        if (f->universe() == 0)
            for (quint32 c = 0; c < f->channels(); c++)
                used.insert(f->address() + c);
    quint32 at = 0;
    for (;;)
    {
        bool free = true;
        for (quint32 c = 0; c < 9; c++)
            free = free && !used.contains(at + c);
        if (free)
            break;
        at++;
    }
    QVERIFY(at + 9 <= 512);
    const int a = int(at) + 1;

    // Ids the page will give: the new fixtures are 0, 1 ... from its rule; read them back.
    QJsonArray edits;
    edits << QJsonObject{ { "op", "patch.add" }, { "manufacturer", "Chauvet" }, { "model", "SlimPAR 56" },
                          { "mode", "3-Ch" }, { "name", "Web Wash A" }, { "universe", 1 }, { "address", a } };
    edits << QJsonObject{ { "op", "patch.add" }, { "manufacturer", "Chauvet" }, { "model", "SlimPAR 56" },
                          { "mode", "3-Ch" }, { "name", "Web Wash B" }, { "universe", 1 }, { "address", a + 3 } };
    edits << QJsonObject{ { "op", "group.create" }, { "name", "Web <Front>" }, { "path", " Web // Front " } };
    const QString editsPath = m_tmp.filePath(QFileInfo(in).baseName() + ".patch.edits.json");
    auto runEdits = [&](const QJsonArray &list, QJsonObject *result) {
        QFile ef(editsPath);
        if (!ef.open(QIODevice::WriteOnly))
            return false;
        ef.write(QJsonDocument(list).toJson());
        ef.close();
        const QString out = m_tmp.filePath(QFileInfo(in).baseName() + ".patch.out." + QFileInfo(in).suffix());
        int rc = -1;
        const QString log = runNode(QStringList() << m_root + "/webeditor/tools/apply-edits.mjs" << in << editsPath << out, &rc);
        *result = QJsonDocument::fromJson(log.trimmed().section('\n', -1).toUtf8()).object();
        if (rc != 0 || !result->value("ok").toBool())
            qWarning().noquote() << log;
        return rc == 0 && result->value("ok").toBool();
    };
    QJsonObject r1;
    QVERIFY(runEdits(edits, &r1));
    const quint32 idA = quint32(r1.value("results").toArray().at(0).toObject().value("id").toInt(-1));
    const quint32 idB = quint32(r1.value("results").toArray().at(1).toObject().value("id").toInt(-1));
    const quint32 gid = quint32(r1.value("results").toArray().at(2).toObject().value("id").toInt(-1));
    QVERIFY(idA != idB && gid != quint32(-1));

    // The members, order and the rest, with the ids now known.
    edits << QJsonObject{ { "op", "patch.readdress" }, { "fixture", int(idB) }, { "address", a + 6 } };
    edits << QJsonObject{ { "op", "patch.rename" }, { "fixture", int(firstId) }, { "name", "Web <Renamed> & \"Co\"" } };
    edits << QJsonObject{ { "op", "group.addMember" }, { "group", int(gid) }, { "fixture", int(firstId) }, { "heads", int(firstHeads) } };
    edits << QJsonObject{ { "op", "group.addMember" }, { "group", int(gid) }, { "fixture", int(idA) } };
    edits << QJsonObject{ { "op", "group.addMember" }, { "group", int(gid) }, { "fixture", int(idB) } };
    edits << QJsonObject{ { "op", "group.moveMember" }, { "group", int(gid) }, { "fixture", int(idB) }, { "to", 0 } };
    edits << QJsonObject{ { "op", "group.removeMember" }, { "group", int(gid) }, { "fixture", int(idA) } };
    QJsonObject result;
    QVERIFY(runEdits(edits, &result));
    const QString out = m_tmp.filePath(QFileInfo(in).baseName() + ".patch.out." + QFileInfo(in).suffix());

    // Bytes: only the first fixture's block (renamed), the tree's start tag,
    // and new elements.
    const QByteArray inBytes = readAll(in), outBytes = readAll(out);
    QList<QPair<int, int>> allowed;
    {
        const QByteArray idTag = "<ID>" + QByteArray::number(firstId) + "</ID>";
        for (int p = inBytes.indexOf("<Fixture>"); p >= 0; p = inBytes.indexOf("<Fixture>", p + 1))
        {
            const int e = inBytes.indexOf("</Fixture>", p);
            if (e > p && inBytes.mid(p, e - p).contains(idTag))
            {
                allowed << qMakePair(p, e + 10);
                break;
            }
        }
        const int st = inBytes.indexOf("<ShowTree ");
        if (st >= 0)
        {
            const int e = inBytes.indexOf('\n', st);
            allowed << qMakePair(st, e < 0 ? int(inBytes.size()) : e);
        }
    }
    const QString bad = verifyChanges(inBytes, outBytes, result.value("changes").toArray(), allowed,
                                      { "<Fixture>", "<FixtureGroup ", "<Embedded>", "<FixtureDefinition " });
    QVERIFY2(bad.isEmpty(), qPrintable(bad));
    QCOMPARE(outBytes.contains("EditedBy=\"web\""), inBytes.contains("<ShowTree"));

    auto check = [&](Doc *d, const char *when) {
        const Counts now = countsOf(d);
        QVERIFY2(now.fixtures == before.fixtures + 2, when);        // A and B
        QVERIFY2(now.groups == before.groups + 1, when);
        QVERIFY2(now.functions == before.functions, when);
        const Fixture *fa = d->fixture(idA);
        QVERIFY2(fa != nullptr && fa->name() == "Web Wash A", when);
        QCOMPARE(fa->address(), at);
        QCOMPARE(fa->universe(), quint32(0));
        QCOMPARE(fa->channels(), quint32(3));
        QVERIFY2(fa->fixtureDef() != nullptr && fa->fixtureDef()->model() == "SlimPAR 56", when);
        QVERIFY2(fa->fixtureMode() != nullptr && fa->fixtureMode()->name() == "3-Ch", when);
        const Fixture *fb = d->fixture(idB);
        QVERIFY2(fb != nullptr && fb->address() == at + 6, when);   // readdressed
        const Fixture *fr = d->fixture(firstId);
        QVERIFY2(fr != nullptr && fr->name() == "Web <Renamed> & \"Co\"", when);
        const FixtureGroup *g = d->fixtureGroup(gid);
        QVERIFY2(g != nullptr && g->name() == "Web <Front>", when);
        QCOMPARE(g->path(), QString("Web/Front"));                  // folders normalized
        // Members in order: B first (moved), then the existing fixture; A was removed.
        const QList<GroupHead> heads = g->headList();
        QVERIFY2(!heads.isEmpty(), when);
        QCOMPARE(heads.first().fxi, idB);
        QCOMPARE(heads.size(), int(1 + firstHeads));
        QCOMPARE(heads.last().fxi, firstId);
        for (const GroupHead &h : heads)
            QVERIFY2(h.fxi != idA, when);
    };
    Doc *edited = newDoc(library);
    QVERIFY2(open(edited, out), "the engine does not open the edited show");
    check(edited, "opened");
    if (QTest::currentTestFailed())
        return;
    const ShowEmbedding::Item item = edited->showEmbedding()->item(QStringLiteral("fixture:Chauvet|SlimPAR 56"));
    QCOMPARE(item.bytes, readAll(QString(INTERNAL_FIXTUREDIR) + "Chauvet/Chauvet-SlimPAR-56.qxf"));
    QVERIFY(edited->showEmbedding()->problems().isEmpty());
    delete edited;
    delete doc;
}

void WebEditor_Test::cuesAndPalettesLoadInTheEngine()
{
    const QString in = m_root + "/test-workspaces/PadBench.qlcc";
    QVERIFY2(QFileInfo::exists(in), qPrintable(in));
    Doc *doc = newDoc(true);
    QVERIFY(open(doc, in));
    QVERIFY(doc->showTree() != nullptr);
    const ShowTree::CueList *list = nullptr;
    for (const ShowTree::Production &p : doc->showTree()->productions())
        for (const ShowTree::CueList &l : p.lists)
            if (list == nullptr && !l.looks && !l.isSubCues() && l.cues.size() >= 2)
                list = &l;
    QVERIFY(list != nullptr);
    const quint32 listId = list->id;
    const quint32 firstCue = list->cues.first().id;
    const int cuesBefore = list->cues.size();
    quint32 production = 0;
    for (const ShowTree::Production &p : doc->showTree()->productions())
        if (p.list(listId) != nullptr)
            production = p.id;
    const quint32 group = doc->fixtureGroups().first()->id();
    quint32 oldDimmer = QLCPalette::invalidId();
    for (const QLCPalette *p : doc->palettes())
        if (p->type() == QLCPalette::Dimmer && oldDimmer == QLCPalette::invalidId())
            oldDimmer = p->id();
    QVERIFY(oldDimmer != QLCPalette::invalidId());
    const int palettesBefore = doc->palettes().size();
    const int functionsBefore = countsOf(doc).functions;
    const QString paletteLine = QStringLiteral("<Palette ID=\"%1\" ").arg(oldDimmer);

    auto obj = [](std::initializer_list<QPair<QString, QJsonValue>> kv) {
        QJsonObject o;
        for (const auto &p : kv)
            o.insert(p.first, p.second);
        return o;
    };
    QJsonArray edits;
    // 0-3: palettes. 4: a list. 5-12: a cue with a layer and looks.
    edits << obj({ { "op", "palette.add" }, { "spec", obj({ { "type", "Color" }, { "name", "Web Red" }, { "rgb", "#FF0000" },
                   { "extras", QJsonArray{ 10, 20, 30 } }, { "folder", "Web/Reds" } }) } });
    edits << obj({ { "op", "palette.add" }, { "spec", obj({ { "type", "Dimmer" }, { "name", "Web 40" }, { "percent", 40 } }) } });
    edits << obj({ { "op", "palette.add" }, { "spec", obj({ { "type", "PanTilt" }, { "name", "Web Front" }, { "pan", 300 }, { "tilt", 100 } }) } });
    edits << obj({ { "op", "palette.add" }, { "spec", obj({ { "type", "Aim" }, { "name", "Web Aim" }, { "x", 3810 }, { "y", 2000 }, { "z", 0 } }) } });
    edits << obj({ { "op", "cueList.add" }, { "production", int(production) }, { "name", "08-Web List" }, { "mode", "Tracking" } });
    edits << obj({ { "op", "cue.add" }, { "list", int(listId) }, { "after", "first" }, { "name", "Web Cue" } });
    edits << obj({ { "op", "cue.set" }, { "cue", "$5" }, { "field", "fadeIn" }, { "value", "2.5" } });
    edits << obj({ { "op", "cue.set" }, { "cue", "$5" }, { "field", "fadeOut" }, { "value", "1" } });
    edits << obj({ { "op", "cue.set" }, { "cue", "$5" }, { "field", "hold" }, { "value", "4" } });
    edits << obj({ { "op", "cue.set" }, { "cue", "$5" }, { "field", "note" }, { "value", "from the web & <page>" } });
    edits << obj({ { "op", "layer.add" }, { "cue", "$5" }, { "groups", QJsonArray{ int(group) } }, { "name", "Web Layer" } });
    edits << obj({ { "op", "layer.look" }, { "layer", "$10" }, { "key", "Colour" }, { "palettes", QJsonArray{ "$0" } } });
    edits << obj({ { "op", "layer.look" }, { "layer", "$10" }, { "key", "Dimmer" }, { "palettes", QJsonArray{ "$1" } } });
    edits << obj({ { "op", "layer.look" }, { "layer", "$10" }, { "key", "Position" }, { "palettes", QJsonArray{ "$2", "$3" } } });
    edits << obj({ { "op", "layer.release" }, { "layer", "$10" }, { "release", true } });
    edits << obj({ { "op", "cue.add" }, { "list", "$4" }, { "name", "First in the new list" } });
    edits << obj({ { "op", "cue.add" }, { "list", int(listId) }, { "number", "99" }, { "name", "Typed 99" } });
    edits << obj({ { "op", "palette.set" }, { "palette", int(oldDimmer) }, { "spec", obj({ { "percent", 25 } }) } });
    edits << obj({ { "op", "cue.set" }, { "cue", int(firstCue) }, { "field", "name" }, { "value", "Renamed by the web" } });

    const QString editsPath = m_tmp.filePath("cues.edits.json");
    {
        QFile ef(editsPath);
        QVERIFY(ef.open(QIODevice::WriteOnly));
        ef.write(QJsonDocument(edits).toJson());
    }
    const QString out = m_tmp.filePath("PadBench.cues.qlcc");
    int rc = -1;
    const QString log = runNode(QStringList() << m_root + "/webeditor/tools/apply-edits.mjs" << in << editsPath << out, &rc);
    QVERIFY2(rc == 0, qPrintable("apply-edits failed: " + log));
    const QJsonObject result = QJsonDocument::fromJson(log.trimmed().section('\n', -1).toUtf8()).object();
    QVERIFY2(result.value("ok").toBool(), qPrintable(log));
    const QJsonArray res = result.value("results").toArray();
    auto id = [&](int i) { return quint32(res.at(i).toObject().value("id").toInt(-1)); };
    const quint32 pRed = id(0), pDim = id(1), pPan = id(2), pAim = id(3), newList = id(4), newCue = id(5),
                  layer = id(10), firstInList = id(15), typed = id(16);

    // Byte for byte outside what the edits name: the Show Tree, the one
    // edited palette's line, and the new palettes / stage point, which are
    // pure insertions.
    const QByteArray inBytes = readAll(in), outBytes = readAll(out);
    const int treeA = inBytes.indexOf("<ShowTree "), treeB = inBytes.indexOf("</ShowTree>") + 11;
    const int palA = inBytes.indexOf(paletteLine.toUtf8()), palB = inBytes.indexOf('\n', palA);
    QVERIFY(treeA > 0 && treeB > treeA && palA > 0);
    const QJsonArray changes = result.value("changes").toArray();
    QVERIFY(!changes.isEmpty());
    int pi = 0, po = 0;
    for (const QJsonValue &v : changes)
    {
        const QJsonArray ci = v.toObject().value("in").toArray(), co = v.toObject().value("out").toArray();
        const int i0 = ci.at(0).toInt(), i1 = ci.at(1).toInt(), o0 = co.at(0).toInt(), o1 = co.at(1).toInt();
        QVERIFY2(i0 >= pi && o0 >= po, "changes out of order");
        QVERIFY2(outBytes.mid(po, o0 - po) == inBytes.mid(pi, i0 - pi),
                 qPrintable(QString("bytes %1-%2 outside the changes differ").arg(pi).arg(i0)));
        const QByteArray what = outBytes.mid(o0, o1 - o0).trimmed();
        const bool insertion = i0 == i1 && (what.startsWith("<Palette ") || what.startsWith("<StageTarget "));
        const bool inTree = i0 >= treeA && i1 <= treeB;
        const bool editedPalette = i0 >= palA && i1 <= palB;
        QVERIFY2(insertion || inTree || editedPalette,
                 qPrintable(QString("input bytes %1-%2 changed outside the edits: %3")
                            .arg(i0).arg(i1).arg(QString::fromUtf8(inBytes.mid(i0, qMin(i1 - i0, 200))))));
        pi = i1;
        po = o1;
    }
    QVERIFY2(outBytes.mid(po) == inBytes.mid(pi), "the bytes after the last change differ");

    // What the page wrote, as text: the mark, and nothing the app makes.
    const int oTreeA = outBytes.indexOf("<ShowTree ");
    QVERIFY(outBytes.mid(oTreeA, outBytes.indexOf('>', oTreeA) - oTreeA).contains("EditedBy=\"web\""));
    const QByteArray newCueText = outBytes.mid(outBytes.indexOf("<Cue ID=\"" + QByteArray::number(newCue) + "\""));
    QVERIFY(!newCueText.left(newCueText.indexOf('>')).contains("Collection"));
    const QByteArray newListText = outBytes.mid(outBytes.indexOf("<CueList ID=\"" + QByteArray::number(newList) + "\""));
    QVERIFY(!newListText.left(newListText.indexOf('>')).contains("Chaser"));

    auto check = [&](Doc *d, const char *when) {
        const Counts now = countsOf(d);
        QVERIFY2(now.palettes == palettesBefore + 4, when);
        QVERIFY2(now.functions == functionsBefore, when);
        QVERIFY2(d->showTree()->cue(firstCue)->name == "Renamed by the web", when);
        const ShowTree::CueList *l = d->showTree()->listOfCue(newCue);
        QVERIFY2(l != nullptr && l->id == listId && l->cues.size() == cuesBefore + 2, when);
        QCOMPARE(l->cues.first().id, newCue);                       // "after first": first
        const ShowTree::Cue *c = d->showTree()->cue(newCue);
        QVERIFY2(c != nullptr && c->name == "Web Cue", when);
        QCOMPARE(c->fadeIn, 2500u);
        QCOMPARE(c->fadeOut, 1000u);
        QCOMPARE(c->hold, 4000u);
        QCOMPARE(c->note, QString("from the web & <page>"));
        // The page writes no Collection; the app bakes the web-edited tree as it
        // opens the file (EditedBy="web"), so the cue has its own by now.
        QVERIFY2(c->collection != ShowTree::invalidId(), when);
        QVERIFY2(!c->number.isEmpty() && ShowTree::compareCueNumbers(c->number, l->cues.at(1).number) < 0, when);
        QCOMPARE(c->layers.size(), 1);
        const ShowTree::Layer *ly = c->layer(layer);
        QVERIFY2(ly != nullptr && ly->name == "Web Layer" && ly->release, when);
        QCOMPARE(ly->target.groups, QList<quint32>() << group);
        QCOMPARE(ly->looks.size(), 3);
        QCOMPARE(ly->look("Colour")->palettes, QList<quint32>() << pRed);
        QCOMPARE(ly->look("Dimmer")->palettes, QList<quint32>() << pDim);
        QCOMPARE(ly->look("Position")->palettes, QList<quint32>() << pPan << pAim);
        QCOMPARE(d->showTree()->cue(typed)->number, QString("99"));
        QCOMPARE(d->showTree()->listOfCue(typed)->cues.last().id, typed);
        const ShowTree::CueList *nl = d->showTree()->listOfCue(firstInList);
        QVERIFY2(nl != nullptr && nl->id == newList && nl->name == "08-Web List" && nl->mode == ShowTree::ListMode::Tracking, when);
        QCOMPARE(nl->cues.first().number, QString("8.0.0"));        // the list's leading digits (D23)

        const QLCPalette *red = d->palette(pRed);
        QVERIFY2(red != nullptr && red->type() == QLCPalette::Color && red->name() == "Web Red", when);
        QCOMPARE(red->value().toString(), QString("#ff00000a141e"));
        QCOMPARE(red->path(), QString("Palettes/Web/Reds"));
        const QLCPalette *dim = d->palette(pDim);
        QVERIFY2(dim != nullptr && dim->type() == QLCPalette::Dimmer, when);
        QCOMPARE(dim->value().toInt(), 102);
        const QLCPalette *pt = d->palette(pPan);
        QVERIFY2(pt != nullptr && pt->type() == QLCPalette::PanTilt, when);
        QCOMPARE(pt->intValue1(), 300);
        QCOMPARE(pt->intValue2(), 100);
        const QLCPalette *aim = d->palette(pAim);
        QVERIFY2(aim != nullptr && aim->type() == QLCPalette::Aim, when);
        const StageTarget *target = d->monitorProperties()->stageTarget(aim->stageTargetId());
        QVERIFY2(target != nullptr, when);
        QVERIFY2(qAbs(target->position().x() - 3.810f) < 0.0005f && qAbs(target->position().y() - 2.000f) < 0.0005f, when);
        QCOMPARE(d->palette(oldDimmer)->value().toInt(), 64);
    };
    Doc *edited = newDoc(true);
    QVERIFY2(open(edited, out), qPrintable("the engine does not open the edited show:\n" + log));
    check(edited, "opened");
    if (QTest::currentTestFailed())
        return;
    const QString again = m_tmp.filePath("PadBench.cues.saved.qlcc");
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
    Doc *reopened = newDoc(true);
    QVERIFY(open(reopened, again));
    check(reopened, "saved by the engine and opened again");
    delete reopened;
    delete edited;
    delete doc;
}

QTEST_MAIN(WebEditor_Test)
