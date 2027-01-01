/*
  Q Light Controller Plus - qlcconsole fork
  showfuzz.cpp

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

/* Every kind of file the engine reads, damaged and read, over and over
   (libFuzzer: what reaches new code is kept and damaged further). README.md
   says how to build and run it. SHOWFUZZ says which kind of file. */

#include "../../engine/test/common/stdprelude.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#define private public
#define protected public
#include "cueresume.h"
#include "effectpresetcache.h"
#include "mastertimer.h"
#undef protected
#undef private

#include "audiodecoder.h"
#include "audioplugincache.h"
#include "avolitesd4parser.h"
#include "channelmodifier.h"
#include "deskrecord.h"
#include "doc.h"
#include "scriptwatch.h"
#include "effectscript.h"
#include "eosimporter.h"
#include "eosmagicsheetparser.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "fixtureindex.h"
#include "function.h"
#include "headlayout.h"
#include "inputoutputmap.h"
#include "matriximage.h"
#include "midimarkers.h"
#include "mutate.h"
#include "opendecklink.h"
#include "pageset.h"
#include "pixelpath.h"
#include "programmercontroller.h"
#include "qlcbundle.h"
#include "qlcfile.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcinputprofile.h"
#include "qxwimporter.h"
#include "rgbscriptv4.h"
#include "surfacelayout.h"
#include "truss.h"
#include "venue.h"
#include "venuecorrections.h"
#include "venueimport.h"

namespace
{
    QByteArray kind;
    QTemporaryDir *home = nullptr;

    void quiet(QtMsgType, const QMessageLogContext &, const QString &) {}

    /* @p data as a file named @p name, in memory where there is a /dev/shm. */
    QString file(const QByteArray &data, const QString &name)
    {
        const QString path = home->filePath(name);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write(data);
        return path;
    }

    QByteArray saved(Doc *doc)
    {
        QByteArray out;
        QXmlStreamWriter w(&out);
        w.writeStartDocument();
        w.writeStartElement("Workspace");
        doc->saveXML(&w);
        w.writeEndDocument();
        return out;
    }

    bool load(Doc *doc, const QByteArray &xml)
    {
        QXmlStreamReader r(xml);
        if (!r.readNextStartElement())
            return false;
        bool read = false;
        while (r.readNextStartElement())
        {
            if (r.name() == QStringLiteral("Engine"))
                read = doc->loadXML(r) || read;
            else
                r.skipCurrentElement();
        }
        return read;
    }

    Doc *newDoc()
    {
        Doc *doc = new Doc(nullptr);
        for (int i = 0; i < 4; ++i)
            doc->inputOutputMap()->addUniverse();
        return doc;
    }

    /* A show: read, played a little, saved, and what was saved read again. */
    void show(const QByteArray &xml)
    {
        static Doc *doc = nullptr;
        static int uses = 0;
        if (doc == nullptr || ++uses > 200)
        {
            delete doc;
            doc = newDoc();
            uses = 0;
        }
        const auto clear = qScopeGuard([]() { doc->clearContents(); });
        if (!load(doc, xml))
            return;

        int started = 0;
        for (Function *f : doc->functions())
        {
            if (++started > 40)
                break;
            f->start(doc->masterTimer(), FunctionParent::master());
        }
        for (int i = 0; i < 4; ++i)
            doc->masterTimer()->timerTick();
        QCoreApplication::processEvents();
        // stopAllFunctions() waits for a tick of its own thread: there is none here.
        doc->masterTimer()->m_stopAllFunctions = true;
        doc->masterTimer()->timerTick();
        doc->masterTimer()->timerTick();
        doc->masterTimer()->m_stopAllFunctions = false;

        const QByteArray first = saved(doc);
        doc->clearContents();
        load(doc, first);
    }

    /* Everything a show has, brought into another one. */
    void importInto(const QByteArray &xml)
    {
        Doc *from = newDoc(), *to = newDoc();
        const auto done = qScopeGuard([from, to]() { delete from; delete to; });
        if (!load(from, xml))
            return;
        QFile f(qEnvironmentVariable("SHOWFUZZ_SHOW"));
        if (f.open(QIODevice::ReadOnly))
            load(to, f.readAll());
        QList<quint32> fixtures, groups, functions, palettes;
        for (const Fixture *fixture : from->fixtures())
            fixtures << fixture->id();
        for (const FixtureGroup *group : from->fixtureGroups())
            groups << group->id();
        for (const Function *function : from->functions())
            functions << function->id();
        for (const QLCPalette *palette : from->palettes())
            palettes << palette->id();
        QxwImporter::import(from, to, fixtures, groups, functions, palettes);
        saved(to);
    }

    void definition(const QByteArray &xml)
    {
        QLCFixtureDef *def = new QLCFixtureDef;
        if (!def->loadXMLData(xml))
        {
            delete def;
            return;
        }
        Doc doc(nullptr);
        doc.inputOutputMap()->addUniverse();
        for (QLCFixtureMode *mode : def->modes())
        {
            Fixture *fx = new Fixture(&doc);
            fx->setFixtureDefinition(def, mode);
            fx->setUniverse(0);
            fx->setAddress(0);
            if (!doc.addFixture(fx))
                delete fx;
        }
        def->saveXML(home->filePath("again.qxf"));
        saved(&doc);
        doc.clearContents();
        delete def;
    }

    void script(const QByteArray &js)
    {
        EffectScript s;
        s.load(file(js, "effect.js"));
    }

    void rgbScript(const QByteArray &js)
    {
        Doc doc(nullptr);
        RGBScript s(&doc);
        file(js, "matrix.js");
        if (!s.load(home->filePath("matrix.js")))
            return;
        RGBMap map;
        const QSize size(8, 5);
        const int steps = s.rgbMapStepCount(size);
        for (int i = 0; i < qMin(steps, 3); ++i)
            s.rgbMap(size, 0xff8800, i, map);
    }

    void audio(const QByteArray &bytes, const QString &name)
    {
        static AudioPluginCache *cache = []() {
            AudioPluginCache *c = new AudioPluginCache(nullptr);
            c->load(QDir(qEnvironmentVariable("SHOWFUZZ_AUDIO")));
            if (c->getSupportedFormats().isEmpty())
            {
                fprintf(stderr, "SHOWFUZZ_AUDIO: no sound decoder there\n");
                exit(2);
            }
            return c;
        }();
        AudioDecoder *dec = cache->getDecoderForFile(file(bytes, name));
        if (dec == nullptr)
            return;
        dec->totalTime();
        QByteArray buf(8192, 0);
        for (int i = 0; i < 20 && dec->read(buf.data(), buf.size()) > 0; ++i)
            ;
        dec->seek(dec->totalTime() / 2);
        dec->read(buf.data(), buf.size());
        dec->seek(dec->totalTime() * 2 + 1000);
        dec->read(buf.data(), buf.size());
        delete dec;
    }

    void eos(const QByteArray &asc)
    {
        EosImportBundle b;
        b.asciiPath = file(asc, "show.asc");
        EosImportResult r;
        Doc into(nullptr);
        EosImporter::load(b, r, nullptr, &into);
        saved(&into);
    }

    void venueRig(const QByteArray &xml)
    {
        VenueImport::Source src;
        if (!VenueImport::readXml(xml, src))
            return;
        Doc doc(nullptr);
        for (int i = 0; i < 4; ++i)
            doc.inputOutputMap()->addUniverse();
        VenueImport::Options opt;
        VenueImport::suggest(src, &doc);
        VenueImport::datum(src, &doc);
        VenueImport::build(src, &doc, opt, {});
    }

    void corrections(const QByteArray &xml)
    {
        static Doc *doc = nullptr;
        if (doc == nullptr)
        {
            doc = newDoc();
            QFile f(qEnvironmentVariable("SHOWFUZZ_SHOW"));
            if (f.open(QIODevice::ReadOnly))
                load(doc, f.readAll());
        }
        VenueCorrections *v = doc->programmer()->venueCorrections();
        v->importFrom(file(xml, "show.venues.xml"));
        for (const QString &name : v->venueNames())
            v->setActiveVenue(name);
        v->setActiveVenue(QString());
    }

    void one(const QByteArray &data)
    {
        if (kind == "show")
            show(data);
        else if (kind == "import")
            importInto(data);
        else if (kind == "qxf")
            definition(data);
        else if (kind == "d4")
        {
            QLCFixtureDef def;
            AvolitesD4Parser parser;
            parser.loadXML(file(data, "a.d4"), &def);
        }
        else if (kind == "script")
            script(data);
        else if (kind == "rgbscript")
            rgbScript(data);
        else if (kind == "profile")
        {
            QLCInputProfile *p = QLCInputProfile::loader(file(data, "a.qxi"));
            if (p != nullptr)
                p->saveXML(home->filePath("again.qxi"));
            delete p;
        }
        else if (kind == "modifier")
        {
            ChannelModifier m;
            if (m.fromXML(data, ChannelModifier::UserTemplate))
                for (int i = 0; i < 256; ++i)
                    m.getValue(uchar(i));
        }
        else if (kind == "json")
        {
            // The small JSON files, each of which refuses another's.
            const QString path = file(data, "a.json");
            QLCBundle::fromFile(path);
            EffectPresetCache::parsePreset(path);
            PageSet::fromJson(data);
            SurfaceLayout::fromJson(data);
            OpenDeckLink::Tables tables;
            OpenDeckLink::loadBackup(path, &tables);
            FixtureIndex().parse(data);
            QVector<SprinkleSpan> spans;
            int points = 0;
            PixelPath::sprinkleSpansFromWled(data, 2, spans, points, nullptr);
            const QString key = QJsonDocument::fromJson(data).object().value(QLatin1String("key")).toString();
            HeadLayoutLibrary::setUserDirectoryOverride(home->path());      // empties what it has read, too
            file(data, HeadLayoutLibrary::fileNameFor(key));
            const HeadLayout layout = HeadLayoutLibrary::load(key);
            if (layout.isValid())
                HeadLayoutLibrary::toJson(layout);
        }
        else if (kind == "resume")
        {
            Doc doc(nullptr);
            CueResume(&doc, file(data, "resume.json")).readFile();
        }
        else if (kind == "desk")
        {
            static Doc *doc = newDoc();
            const QString path = file(data, "a.qdesk");
            doc->deskRecord()->importReplaces(path);
            if (doc->deskRecord()->importFrom(path))
                doc->deskRecord()->exportTo(home->filePath("again.qdesk"));
        }
        else if (kind == "eos")
            eos(data);
        else if (kind == "sheet")
        {
            // Read, and its channels placed on the plot of a show that has lights.
            Doc doc(nullptr);
            for (quint32 id : { 51u, 52u })
            {
                Fixture *fx = new Fixture(&doc);
                fx->setChannels(1);
                fx->setAddress(id);
                if (!doc.addFixture(fx, id))
                    delete fx;
            }
            QStringList warnings;
            EosImportResult r;
            EosImporter::placeMagicSheet(EosMagicSheetParser().parse(file(data, "a.xml"), warnings), &doc, r);
            saved(&doc);
        }
        else if (kind == "midi")
            MidiMarkers::read(data);
        else if (kind == "venue")
        {
            Doc doc(nullptr);
            Venue::importFromFile(&doc, file(data, "a.venue"));
            saved(&doc);
        }
        else if (kind == "rig")
            venueRig(data);
        else if (kind == "corrections")
            corrections(data);
        else if (kind == "image")
        {
            const QString text = MatrixImage::fromBytes(data, "a.gif");
            if (!text.isEmpty())
                MatrixImage::decode(text);
        }
        else if (kind == "wav")
            audio(data, "a.wav");
        else if (kind == "mp3")
            audio(data, "a.mp3");
        else
        {
            fprintf(stderr, "SHOWFUZZ=%s: no such kind of file\n", kind.constData());
            exit(2);
        }
    }

    bool isXml()
    {
        static const QByteArrayList xml = { "show", "import", "desk", "qxf", "d4", "profile", "modifier", "sheet", "venue", "rig", "corrections" };
        return xml.contains(kind);
    }
}

extern "C" size_t LLVMFuzzerMutate(uint8_t *data, size_t size, size_t max);

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static QGuiApplication app(*argc, *argv);
    kind = qgetenv("SHOWFUZZ");
    ScriptWatch::setPatience(0.1);      // a script that never ends costs half a second here, not five
    if (qEnvironmentVariableIsEmpty("SHOWFUZZ_LOUD"))
        qInstallMessageHandler(quiet);
    // Settings and user files of its own, never the user's.
    home = new QTemporaryDir(QFileInfo::exists("/dev/shm") ? "/dev/shm/showfuzz" : QString());
    QDir::setCurrent(home->path());
    qputenv("HOME", home->path().toUtf8());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home->path());
    QStandardPaths::setTestModeEnabled(true);
    return 0;
}

/* XML: mostly damage that is still XML (mutate.h), which goes further in than
   flipped bytes do. */
extern "C" size_t LLVMFuzzerCustomMutator(uint8_t *data, size_t size, size_t max, unsigned int seed)
{
    if (!isXml() || seed % 4 == 0)
        return LLVMFuzzerMutate(data, size, max);
    const QByteArray out = Mutator(QByteArray(reinterpret_cast<const char *>(data), qsizetype(size)), seed).run();
    if (size_t(out.size()) > max)
        return LLVMFuzzerMutate(data, size, max);
    memcpy(data, out.constData(), size_t(out.size()));
    return size_t(out.size());
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    one(QByteArray(reinterpret_cast<const char *>(data), qsizetype(size)));
    return 0;
}
