/*
  Q Light Controller Plus - Unit test
  effectfile_test.cpp

  An effect that goes from one person to another (EffectFile, .qxfx), two
  scripts with one name, and what a release promises to everybody who made
  an effect with it (promise.txt).

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QtTest>
#include <QJSEngine>
#include <QJSValueIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "effectfile_test.h"
#include "doc.h"
#include "effectfile.h"
#include "effectpresetcache.h"
#include "effectscript.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "qlcpalette.h"

static const QString kEffects = QStringLiteral(QLC_TEST_RESOURCE_ROOT "effectscripts");
static const QString kMatrix = QStringLiteral(QLC_TEST_RESOURCE_ROOT "rgbscripts");

static QByteArray script(const QString &name, int red, int api = 1)
{
    return QStringLiteral("(function() {\n"
                          "    var effect = new Object;\n"
                          "    effect.apiVersion = %3;\n"
                          "    effect.name = \"%1\";\n"
                          "    effect.fixtureTypes = [\"rgb\"];\n"
                          "    effect.tick = function(f) { return f.map(function() { return { r: %2 }; }); };\n"
                          "    return effect;\n"
                          "})()\n").arg(name).arg(red).arg(api).toUtf8();
}

void EffectFile_Test::init()
{
    m_home = new QTemporaryDir;
    QVERIFY(m_home->isValid());
    qputenv("HOME", m_home->path().toUtf8());
    qputenv("UserProfile", m_home->path().toUtf8());
    EffectScriptCache::setSystemDirectoriesOverride(kEffects, kMatrix);
    m_doc = new Doc(this);
    scripts()->rescan();
    presets()->rescan();
    QVERIFY(!scripts()->scriptPath(QStringLiteral("fire-spread")).isEmpty());
}

void EffectFile_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
    delete m_home;
    m_home = nullptr;
    EffectScriptCache::setSystemDirectoriesOverride(QString(), QString());
}

EffectScriptCache *EffectFile_Test::scripts() const { return m_doc->effectScriptRunner()->cache(); }
EffectPresetCache *EffectFile_Test::presets() const { return m_doc->effectScriptRunner()->presetCache(); }

QString EffectFile_Test::userScript(const QString &file) const
{
    return EffectScriptCache::userScriptsDirectory().filePath(file);
}

QStringList EffectFile_Test::userScripts() const
{
    return EffectScriptCache::userScriptsDirectory().entryList(QDir::Files);
}

void EffectFile_Test::put(const QString &path, const QByteArray &bytes)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).path()));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QCOMPARE(f.write(bytes), bytes.size());
}

QByteArray EffectFile_Test::get(const QString &path) const
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

/* A list of ours. Git gives it Windows line ends on Windows. */
QStringList EffectFile_Test::lines(const QString &path) const
{
    return QString::fromUtf8(get(path)).remove(QLatin1Char('\r')).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

QLCPalette *EffectFile_Test::effect(const QString &scriptPath, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, m_doc);
    p->setName(name);
    p->setScriptPath(scriptPath);
    m_doc->addPalette(p);
    return p;
}

void EffectFile_Test::everySettingTravels()
{
    QLCPalette *p = effect(scripts()->scriptPath(QStringLiteral("text")), QStringLiteral("Emerald City"));
    QVERIFY(!p->scriptPath().isEmpty());
    p->setEffectParamValue(QStringLiteral("speed"), 0.25);
    p->setEffectParamValue(QStringLiteral("__spreadAmount"), 0.5);
    p->setEffectStringParam(QStringLiteral("text"), QStringLiteral("WIZARD é"));

    EffectFile back;
    QString why;
    QVERIFY2(back.read(EffectFile::fromPalette(p, scripts()).write(), &why), qPrintable(why));
    QCOMPARE(back.name, QStringLiteral("Emerald City"));
    QCOMPARE(back.params, p->effectParamValues());
    QCOMPARE(back.strings, p->effectStringParams());
    QVERIFY(back.appsOwn);
    QVERIFY(!back.madeWith.isEmpty());

    // And through My Effects, as the next start of the app reads it.
    QVERIFY2(back.install(scripts(), presets(), &why), qPrintable(why));
    EffectPresetCache again;
    again.rescan();
    const EffectPresetCache::Preset kept = again.preset(QStringLiteral("Emerald City"));
    QVERIFY(kept.isValid());
    QCOMPARE(kept.params, p->effectParamValues());
    QCOMPARE(kept.strings, p->effectStringParams());
}

/* What 0.6 wrote: no word on whose script it is, or which version wrote it. */
void EffectFile_Test::aFileOfSixStillReads()
{
    const QByteArray old = QJsonDocument(QJsonObject{
        { QStringLiteral("qlcplusEffect"), 1 }, { QStringLiteral("name"), QStringLiteral("Slow fire") },
        { QStringLiteral("script"), QStringLiteral("fire-spread") },
        { QStringLiteral("scriptSource"), QStringLiteral("whatever 0.6 had") },
        { QStringLiteral("params"), QJsonObject{ { QStringLiteral("speed"), 0.2 } } } }).toJson();
    EffectFile file;
    QString why;
    QVERIFY2(file.read(old, &why), qPrintable(why));
    EffectFile::Script did = EffectFile::Installed;
    QVERIFY2(file.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::AlreadyHere);
    QCOMPARE(presets()->preset(QStringLiteral("Slow fire")).script, QStringLiteral("fire-spread"));
    QCOMPARE(presets()->preset(QStringLiteral("Slow fire")).params.value(QStringLiteral("speed")), 0.2);
    QVERIFY(userScripts().isEmpty());

    // One of somebody's own came with its script.
    QJsonObject own = QJsonDocument::fromJson(old).object();
    own[QStringLiteral("script")] = QStringLiteral("glow");
    own[QStringLiteral("scriptSource")] = QString::fromUtf8(script(QStringLiteral("Glow"), 7));
    QVERIFY(file.read(QJsonDocument(own).toJson(), &why));
    QVERIFY2(file.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::Installed);
    QCOMPARE(get(userScript(QStringLiteral("glow.js"))), script(QStringLiteral("Glow"), 7));
}

void EffectFile_Test::whatItCantReadItSays_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("says");
    QTest::newRow("no JSON") << QByteArray("RIFF....") << QStringLiteral("isn't an effect file");
    QTest::newRow("other JSON") << QByteArray("{\"name\":\"x\",\"script\":\"y\"}") << QStringLiteral("isn't an effect file");
    QTest::newRow("empty") << QByteArray() << QStringLiteral("isn't an effect file");
    QTest::newRow("newer") << QByteArray("{\"qlcplusEffect\":2,\"name\":\"x\",\"script\":\"fire-spread\"}")
                           << QStringLiteral("newer qlcconsole");
    QTest::newRow("no name") << QByteArray("{\"qlcplusEffect\":1,\"script\":\"fire-spread\"}") << QStringLiteral("no name");
}

void EffectFile_Test::whatItCantReadItSays()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QString, says);
    EffectFile file;
    QString why;
    QVERIFY(!file.read(bytes, &why));
    QVERIFY2(why.contains(says), qPrintable(why));
}

/* It would load, find none of what it asks for, and light nothing. */
void EffectFile_Test::aScriptForANewerAppIsRefused()
{
    const QByteArray next = script(QStringLiteral("Next"), 9, EffectScript::ApiVersion + 1);
    const QString path = m_home->filePath(QStringLiteral("next.js"));
    put(path, next);
    EffectScript s;
    QVERIFY(!s.load(path));
    QCOMPARE(s.lastError(), QStringLiteral("it needs a newer qlcconsole"));
    put(path, script(QStringLiteral("Now"), 9, EffectScript::ApiVersion));
    QVERIFY(s.load(path));

    EffectFile file;
    file.name = QStringLiteral("Next");
    file.script = QStringLiteral("next");
    file.scriptSource = QString::fromUtf8(next);
    file.saysWhose = true;
    QString why;
    QVERIFY(!file.install(scripts(), presets(), &why));
    QCOMPARE(why, QStringLiteral("it needs a newer qlcconsole"));
    QVERIFY(userScripts().isEmpty());
    QVERIFY(!presets()->contains(QStringLiteral("Next")));
}

/* New Script offers everybody "my-effect". */
void EffectFile_Test::twoScriptsWithOneName()
{
    const QString mine = userScript(QStringLiteral("my-effect.js"));
    put(mine, script(QStringLiteral("my-effect"), 1));
    scripts()->rescan();

    EffectFile hers;
    hers.name = QStringLiteral("Her red");
    hers.script = QStringLiteral("my-effect");
    hers.scriptSource = QString::fromUtf8(script(QStringLiteral("my-effect"), 255));
    hers.saysWhose = true;
    QString why;
    EffectFile::Script did = EffectFile::AlreadyHere;
    QVERIFY2(hers.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::InstalledBeside);
    QCOMPARE(get(mine), script(QStringLiteral("my-effect"), 1));
    const QString runs = presets()->preset(QStringLiteral("Her red")).script;
    QCOMPARE(get(scripts()->scriptPath(runs)), hers.scriptSource.toUtf8());
    QCOMPARE(scripts()->scriptPath(QStringLiteral("my-effect")), mine);
    QCOMPARE(scripts()->scriptNames().filter(QStringLiteral("my-effect")),
             QStringList({ QStringLiteral("my-effect"), QStringLiteral("my-effect (my-effect-2)") }));

    // Again, and from a Windows computer: it is there, no third one.
    hers.scriptSource.replace(QLatin1String("\n"), QLatin1String("\r\n"));
    QVERIFY2(hers.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::AlreadyHere);
    QCOMPARE(presets()->preset(QStringLiteral("Her red")).script, runs);
    QCOMPARE(userScripts().size(), 2);
}

/* A copy in the user's folder would be the one used from then on, also after
   an update with a better one. */
void EffectFile_Test::theAppsOwnIsNeverCopied()
{
    EffectFile file = EffectFile::fromPalette(
        effect(scripts()->scriptPath(QStringLiteral("fire-spread")), QStringLiteral("Act two")), scripts());
    QVERIFY(file.appsOwn);
    file.scriptSource += QStringLiteral("\n// as another version of the app has it\n");
    QString why;
    EffectFile::Script did = EffectFile::Installed;
    QVERIFY2(file.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::AlreadyHere);
    QVERIFY(userScripts().isEmpty());

    // One this version hasn't got yet.
    file.name = QStringLiteral("Act three");
    file.script = QStringLiteral("fire-spread-of-2031");
    QVERIFY(!file.install(scripts(), presets(), &why));
    QVERIFY2(why.contains(QStringLiteral("newer qlcconsole")), qPrintable(why));
    QVERIFY(userScripts().isEmpty());
    QVERIFY(!presets()->contains(QStringLiteral("Act three")));

    // Somebody's own with the file name of one of the app's stands beside it.
    file.script = QStringLiteral("fire-spread");
    file.scriptSource = QString::fromUtf8(script(QStringLiteral("My fire"), 3));
    file.appsOwn = false;
    QVERIFY2(file.install(scripts(), presets(), &why, &did), qPrintable(why));
    QCOMPARE(did, EffectFile::InstalledBeside);
    QCOMPARE(scripts()->scriptPath(QStringLiteral("fire-spread")), QDir(kEffects).filePath(QStringLiteral("fire-spread.js")));
}

void EffectFile_Test::anRgbMatrixScriptTravels()
{
    const QString name = QStringLiteral("rgb:fire");
    const QString theApps = scripts()->scriptPath(name);
    QVERIFY(!theApps.isEmpty());
    EffectFile file = EffectFile::fromPalette(effect(theApps, QStringLiteral("Flames")), scripts());
    QCOMPARE(file.script, name);
    QVERIFY(file.appsOwn);
    QString why;
    QVERIFY2(file.install(scripts(), presets(), &why), qPrintable(why));
    QCOMPARE(presets()->preset(QStringLiteral("Flames")).script, name);
    QVERIFY(userScripts().isEmpty());

    // Somebody's own one, kept with their scripts.
    file.script = QStringLiteral("rgb:sparks");
    file.scriptSource.replace(QStringLiteral("algo.name = \"Fire\""), QStringLiteral("algo.name = \"Sparks\""));
    file.name = QStringLiteral("Sparks");
    file.appsOwn = false;
    QVERIFY2(file.install(scripts(), presets(), &why), qPrintable(why));
    const QString kept = scripts()->scriptPath(presets()->preset(QStringLiteral("Sparks")).script);
    EffectScript runs;
    QVERIFY(runs.load(kept));
    QCOMPARE(scripts()->scriptPath(name), theApps);

    // Back where it came from: no copy of what is there.
    const QDir mine = EffectScriptCache::userRgbScriptsDirectory();
    put(mine.filePath(QStringLiteral("embers.js")), file.scriptSource.toUtf8().replace("Sparks", "Embers"));
    scripts()->rescan();
    file = EffectFile::fromPalette(effect(scripts()->scriptPath(QStringLiteral("rgb:embers")), QStringLiteral("Embers")), scripts());
    QVERIFY(!file.appsOwn);
    const int had = userScripts().size();
    QVERIFY2(file.install(scripts(), presets(), &why), qPrintable(why));
    QCOMPARE(presets()->preset(QStringLiteral("Embers")).script, QStringLiteral("rgb:embers"));
    QCOMPARE(userScripts().size(), had);
}

void EffectFile_Test::aNameIsNeverAPath()
{
    EffectFile file;
    file.name = QStringLiteral("Climber");
    file.script = QStringLiteral("../../climber");
    file.scriptSource = QString::fromUtf8(script(QStringLiteral("Climber"), 4));
    file.saysWhose = true;
    QString why;
    QVERIFY2(file.install(scripts(), presets(), &why), qPrintable(why));
    QCOMPARE(userScripts().size(), 1);
    QVERIFY(!QFile::exists(EffectScriptCache::userScriptsDirectory().filePath(QStringLiteral("../../climber.js"))));
}

/* A show asks for a script by its file's name. A copy of it somebody was
   given took that name too, as both are called the same inside: every look
   on the app's own stayed dark. */
void EffectFile_Test::aCopyWithTheSameNameHidesNothing()
{
    const QString file = QStringLiteral("fire-spread");
    const QString theApps = scripts()->scriptPath(file);
    const QString name = scripts()->scriptMeta(file).displayName;
    for (const QString &listed : scripts()->scriptNames())
        QVERIFY2(!listed.contains(QStringLiteral("built-in")), qPrintable(listed));
    put(userScript(QStringLiteral("carols-fire.js")), get(theApps));
    scripts()->rescan();
    QCOMPARE(scripts()->scriptPath(file), theApps);
    QCOMPARE(scripts()->scriptPath(QStringLiteral("carols-fire")), userScript(QStringLiteral("carols-fire.js")));
    // Both can be picked.
    const QStringList listed = scripts()->scriptNames();
    QVERIFY(listed.contains(name));
    QVERIFY(listed.contains(name + QStringLiteral(" (built-in)")));
    QCOMPARE(scripts()->scriptPath(name + QStringLiteral(" (built-in)")), theApps);
    QCOMPARE(listed.size(), QSet<QString>(listed.cbegin(), listed.cend()).size());

    // One that calls itself by the file name of the app's own.
    put(userScript(QStringLiteral("carols-fire.js")), script(file, 5));
    scripts()->rescan();
    QCOMPARE(scripts()->scriptPath(file), theApps);
    QCOMPARE(scripts()->scriptPath(QStringLiteral("carols-fire")), userScript(QStringLiteral("carols-fire.js")));

    // The user's own version of it, under its name, still goes first.
    put(userScript(QStringLiteral("fire-spread.js")), get(theApps));
    scripts()->rescan();
    QCOMPARE(scripts()->scriptPath(file), userScript(QStringLiteral("fire-spread.js")));
}

void EffectFile_Test::aScriptOnlyTheShowHas()
{
    const QString inShow = m_home->filePath(QStringLiteral("show/candle.js"));
    put(inShow, script(QStringLiteral("Candle"), 8));
    scripts()->setShowDirectories(QFileInfo(inShow).path(), QString(), QString(), QString());
    QCOMPARE(scripts()->scriptPath(QStringLiteral("candle")), inShow);
    QString why;
    const QString kept = EffectFile::keepScriptOf(effect(inShow, QStringLiteral("Candle")), scripts(), &why);
    QCOMPARE(kept, QStringLiteral("candle"));
    // Another show opens.
    scripts()->setShowDirectories(QString(), QString(), QString(), QString());
    QCOMPARE(get(scripts()->scriptPath(kept)), script(QStringLiteral("Candle"), 8));

    // One of the app's own, and the user's own, are where they were.
    QCOMPARE(EffectFile::keepScriptOf(effect(scripts()->scriptPath(QStringLiteral("ring")), QString()), scripts(), &why),
             QStringLiteral("ring"));
    QCOMPARE(EffectFile::keepScriptOf(effect(scripts()->scriptPath(kept), QString()), scripts(), &why), kept);
    QCOMPARE(userScripts().size(), 1);
}

void EffectFile_Test::aCopyToEdit()
{
    for (const QString &name : { QStringLiteral("fire-spread"), QStringLiteral("rgb:fire") })
    {
        const QString theApps = scripts()->scriptPath(name);
        const QByteArray before = get(theApps);
        const QString called = scripts()->scriptMeta(name).displayName;
        QString why;
        const QString mine = EffectFile::copyOfAppsOwn(theApps, scripts(), &why);
        QVERIFY2(!mine.isEmpty(), qPrintable(why));
        QVERIFY(mine.startsWith(m_home->path()));
        const EffectScriptCache::ScriptMeta meta = EffectScriptCache::parseMeta(mine);
        QVERIFY2(meta.displayName.startsWith(QStringLiteral("My ")), qPrintable(meta.displayName));
        EffectScript runs;
        QVERIFY(runs.load(mine));
        QCOMPARE(get(theApps), before);
        QCOMPARE(scripts()->scriptPath(name), theApps);
        QVERIFY(scripts()->scriptNames().contains(called));
        QVERIFY(scripts()->scriptNames().contains(meta.displayName));
        const QString second = EffectFile::copyOfAppsOwn(theApps, scripts(), &why);
        QVERIFY(!second.isEmpty() && second != mine);
    }
}

/* ---- What a release promises -------------------------------------------- */

static QString listOf(QStringList l)
{
    for (QString &s : l)
        s.replace(QLatin1Char(';'), QLatin1Char(',')).replace(QLatin1Char('|'), QLatin1Char('/'));
    return l.join(QLatin1Char(';'));
}

/* Every shipped effect with its settings, every preset, every function of
   the helper libraries, a line each. */
static QStringList asItIs()
{
    QStringList out;
    const QDir dir(kEffects);
    for (const QString &file : dir.entryList({ QStringLiteral("*.js") }, QDir::Files, QDir::Name))
    {
        const QString base = QFileInfo(file).completeBaseName();
        EffectScript s;
        if (!s.load(dir.filePath(file)))
            continue;
        out << QStringLiteral("effect|%1").arg(base);
        for (const EffectScript::ParamDef &d : s.paramDefs())
            out << QStringLiteral("setting|%1|%2|%3|%4|%5|%6|%7")
                       .arg(base, d.name, d.type.isEmpty() ? QStringLiteral("number") : d.type)
                       .arg(double(d.defaultValue)).arg(double(d.min)).arg(double(d.max)).arg(listOf(d.enumValues));
    }
    for (const QString &file : QDir(kMatrix).entryList({ QStringLiteral("*.js") }, QDir::Files, QDir::Name))
        out << QStringLiteral("matrix|%1").arg(QFileInfo(file).completeBaseName());
    const QDir presets(QStringLiteral(QLC_TEST_RESOURCE_ROOT "effectpresets"));
    for (const QString &file : presets.entryList({ QStringLiteral("*.json") }, QDir::Files, QDir::Name))
    {
        QFile f(presets.filePath(file));
        if (f.open(QIODevice::ReadOnly))
        {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            out << QStringLiteral("preset|%1|%2").arg(o.value(QStringLiteral("name")).toString(),
                                                      o.value(QStringLiteral("script")).toString());
        }
    }
    const QDir lib(kEffects + QStringLiteral("/lib"));
    for (const QString &file : lib.entryList({ QStringLiteral("*.js") }, QDir::Files, QDir::Name))
    {
        QJSEngine js;
        QSet<QString> had;
        for (QJSValueIterator it(js.globalObject()); it.hasNext();)
        {
            it.next();
            had << it.name();
        }
        QFile f(lib.filePath(file));
        if (f.open(QIODevice::ReadOnly))
            js.evaluate(QString::fromUtf8(f.readAll()), file);
        for (QJSValueIterator it(js.globalObject()); it.hasNext();)
        {
            it.next();
            if (had.contains(it.name()))
                continue;
            for (QJSValueIterator in(it.value()); in.hasNext();)
            {
                in.next();
                out << QStringLiteral("library|%1|%2").arg(it.name(), in.name());
            }
        }
    }
    out.removeDuplicates();
    return out;
}

/* Every effect anybody saved, in a show, in My Effects or in a file they gave
   away, names a script, its settings and the number of the option picked. So
   what was released once stays: an effect, a setting, its default (an effect
   keeps only the settings that were changed), its range, the order of its
   options. A setting with a better name lists the old one in `aliases`.

   promise.txt is what the releases so far promised; what is new since may
   still change. At a release, add its own: QLC_RECORD_PROMISE=1
   ./effectfile_test whatIsReleasedStays. By hand, change only the wording of
   an option there. */
void EffectFile_Test::whatIsReleasedStays()
{
    const QStringList now = asItIs();
    QVERIFY(now.size() > 500);
    QStringList promised = lines(QStringLiteral(PROMISE_FILE));

    QHash<QString, QStringList> settings;       // effect|setting -> its line
    for (const QString &line : now)
        if (line.startsWith(QLatin1String("setting|")))
        {
            const QStringList f = line.split(QLatin1Char('|'));
            settings.insert(f.at(1) + QLatin1Char('|') + f.at(2), f);
        }
    const QSet<QString> all(now.cbegin(), now.cend());

    QStringList broken;
    for (const QString &line : promised)
    {
        if (!line.startsWith(QLatin1String("setting|")))
        {
            if (!line.startsWith(QLatin1Char('#')) && !all.contains(line))
                broken << QStringLiteral("gone: ") + line;
            continue;
        }
        const QStringList was = line.split(QLatin1Char('|'));
        const QStringList is = settings.value(was.at(1) + QLatin1Char('|') + was.at(2));
        if (is.isEmpty())
        {
            EffectScript s;
            bool renamed = false;
            if (s.load(QDir(kEffects).filePath(was.at(1) + QStringLiteral(".js"))))
                for (const EffectScript::ParamDef &d : s.paramDefs())
                    renamed = renamed || d.aliases.contains(was.at(2));
            if (!renamed)
                broken << QStringLiteral("gone: ") + line;
            continue;
        }
        const QStringList optionsWas = was.at(7).split(QLatin1Char(';')), optionsAre = is.at(7).split(QLatin1Char(';'));
        if (was.at(3) != is.at(3) || was.at(4) != is.at(4) || is.at(5).toDouble() > was.at(5).toDouble()
            || is.at(6).toDouble() < was.at(6).toDouble() || optionsAre.mid(0, optionsWas.size()) != optionsWas)
            broken << QStringLiteral("changed: %1\n      now: %2").arg(line, is.join(QLatin1Char('|')));
    }
    if (!broken.isEmpty())
        QFAIL(qPrintable(QStringLiteral("effects saved with a released version would play differently:\n  ")
                         + broken.join(QStringLiteral("\n  "))));

    if (qEnvironmentVariableIsSet("QLC_RECORD_PROMISE"))
    {
        QStringList both = now;
        for (const QString &line : promised)
            if (!all.contains(line) && !line.startsWith(QLatin1String("setting|")))
                both << line;
        both.sort();
        put(QStringLiteral(PROMISE_FILE), (both.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
        promised = both;
    }
    QVERIFY(promised.size() > 500);
}

/* A script that uses what a version of the API brought says that version
   (api.txt), or an older app runs it without, and nobody is told why it
   lights nothing. */
void EffectFile_Test::aScriptSaysTheApiItUses()
{
    QMap<QString, int> brought;
    int newest = 0;
    for (const QString &line : lines(QStringLiteral(API_FILE)))
        if (!line.startsWith(QLatin1Char('#')))
        {
            brought.insert(line.section(QLatin1Char(' '), 1).trimmed(), line.section(QLatin1Char(' '), 0, 0).toInt());
            newest = qMax(newest, line.section(QLatin1Char(' '), 0, 0).toInt());
        }
    QCOMPARE(newest, EffectScript::ApiVersion);

    static const QRegularExpression manifest(QStringLiteral("\\beffect\\.(\\w+)\\s*=(?!=)"));
    static const QRegularExpression input(QStringLiteral("\\binputs\\.(_\\w+)"));
    static const QRegularExpression tags(QStringLiteral("\\beffect\\.fixtureTypes\\s*=\\s*\\[([^\\]]*)\\]"));
    static const QRegularExpression tag(QStringLiteral("[\"']([^\"']+)[\"']"));
    QStringList wrong;
    const QDir dir(kEffects);
    for (const QString &file : dir.entryList({ QStringLiteral("*.js") }, QDir::Files))
    {
        const QString src = QString::fromUtf8(get(dir.filePath(file)));
        EffectScript s;
        if (!s.load(dir.filePath(file)))
        {
            wrong << file + QStringLiteral(" doesn't load: ") + s.lastError();
            continue;
        }
        QSet<QString> uses;
        for (const QRegularExpressionMatch &m : manifest.globalMatch(src))
            uses << QStringLiteral("effect.") + m.captured(1);
        for (const QRegularExpressionMatch &m : input.globalMatch(src))
            uses << QStringLiteral("inputs.") + m.captured(1);
        for (const QRegularExpressionMatch &m : tag.globalMatch(tags.match(src).captured(1)))
            uses << QStringLiteral("tag.") + m.captured(1);
        // A fixture's own, whatever the script calls the fixture.
        for (auto it = brought.constBegin(); it != brought.constEnd(); ++it)
            if (it.key().startsWith(QLatin1String("fixture."))
                && QRegularExpression(QStringLiteral("\\.%1\\b").arg(it.key().mid(8))).match(src).hasMatch())
                uses << it.key();
        for (const QString &name : std::as_const(uses))
            if (!brought.contains(name))
                wrong << QStringLiteral("%1 uses %2, which isn't in api.txt: add it there and to "
                                        "docs/dev/EFFECTSCRIPT_API.md, with the version that brings it").arg(file, name);
            else if (brought.value(name) > s.apiVersion())
                wrong << QStringLiteral("%1 says apiVersion %2, but %3 came with %4")
                             .arg(file).arg(s.apiVersion()).arg(name).arg(brought.value(name));
    }
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char('\n'))));
}

QTEST_GUILESS_MAIN(EffectFile_Test)
