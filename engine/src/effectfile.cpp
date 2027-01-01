/*
  Q Light Controller Plus
  effectfile.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>

#include <cmath>

#include "effectfile.h"
#include "effectpresetcache.h"
#include "effectscript.h"
#include "effectscriptcache.h"
#include "qlcfile.h"
#include "qlcconfig.h"
#include "qlcpalette.h"
#include "showembedding.h"

namespace
{
const QString kFormatKey = QStringLiteral("qlcplusEffect");

QString words(const char *text)
{
    return QCoreApplication::translate("EffectFile", text);
}

/* With its line ends made one: a copy that went through a Windows computer is
   the same script. */
QByteArray sameEnds(QByteArray text)
{
    return text.replace("\r\n", "\n").trimmed();
}

QByteArray contents(const QString &path)
{
    return EffectScriptCache::source(path).toUtf8();
}

/* The app's own script called @p base, or nothing: a build that isn't
   installed has the RGB Matrix ones a folder further down. */
QString theAppsOwn(const QString &base, bool matrix)
{
    const QDir dir = matrix ? EffectScriptCache::systemRgbScriptsDirectory()
                            : EffectScriptCache::systemScriptsDirectory();
    const QString file = base + QStringLiteral(".js");
    if (base.isEmpty() || !dir.exists())
        return QString();
    if (dir.exists(file))
        return dir.filePath(file);
    for (const QString &sub : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (matrix && QFile::exists(dir.filePath(sub + QLatin1Char('/') + file)))
            return dir.filePath(sub + QLatin1Char('/') + file);
    return QString();
}

/* A file name and nothing else: a name out of a file could say "../.." */
QString fileName(QString base)
{
    return base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")), QStringLiteral("-"));
}
}

EffectFile EffectFile::fromPalette(const QLCPalette *palette, const EffectScriptCache *scripts)
{
    EffectFile file;
    if (palette == nullptr || scripts == nullptr)
        return file;
    file.script = EffectScriptCache::portableName(palette->scriptPath());
    const EffectScriptCache::ScriptMeta meta = scripts->scriptMeta(file.script);
    file.name = !palette->effectPreset().isEmpty() ? palette->effectPreset()
              : !palette->name().isEmpty() ? palette->name() : file.script;
    file.category = EffectScriptCache::categoryForTypes(meta.fixtureTypes);
    file.description = meta.description;
    // From the folders scripts are in, never from wherever a look says.
    file.scriptSource = EffectScriptCache::source(meta.path);
    file.appsOwn = ShowEmbedding::isShippedScript(meta.path, meta.rgb);
    file.saysWhose = true;
    file.madeWith = QStringLiteral(APPVERSION);
    file.params = palette->effectParamValues();
    file.strings = palette->effectStringParams();
    return file;
}

bool EffectFile::read(const QByteArray &bytes, QString *why)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    const QJsonObject o = doc.object();
    if (error.error != QJsonParseError::NoError || !o.contains(kFormatKey))
    {
        *why = words("it isn't an effect file");
        return false;
    }
    if (o.value(kFormatKey).toInt(Format + 1) > Format)
    {
        *why = words("it was made by a newer qlcconsole. Update this one to use it");
        return false;
    }
    name = o.value(QStringLiteral("name")).toString().trimmed();
    script = o.value(QStringLiteral("script")).toString();
    scriptSource = o.value(QStringLiteral("scriptSource")).toString();
    const QString from = o.value(QStringLiteral("scriptFrom")).toString();
    saysWhose = !from.isEmpty();
    appsOwn = from == QLatin1String("app");
    madeWith = o.value(QStringLiteral("madeWith")).toString();
    category = o.value(QStringLiteral("category")).toString();
    description = o.value(QStringLiteral("description")).toString();
    params.clear();
    strings.clear();
    const QJsonObject numbers = o.value(QStringLiteral("params")).toObject();
    for (auto it = numbers.constBegin(); it != numbers.constEnd(); ++it)
        if (it.value().isDouble() && std::isfinite(it.value().toDouble()))
            params.insert(it.key(), it.value().toDouble());
    const QJsonObject texts = o.value(QStringLiteral("stringParams")).toObject();
    for (auto it = texts.constBegin(); it != texts.constEnd(); ++it)
        strings.insert(it.key(), it.value().toString());
    if (name.isEmpty() || fileName(script).isEmpty())
    {
        *why = words("it has no name, or doesn't say which script it runs");
        return false;
    }
    return true;
}

QByteArray EffectFile::write() const
{
    QJsonObject o;
    o.insert(kFormatKey, Format);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("script"), script);
    o.insert(QStringLiteral("scriptFrom"), appsOwn ? QStringLiteral("app") : QStringLiteral("user"));
    o.insert(QStringLiteral("madeWith"), madeWith);
    o.insert(QStringLiteral("category"), category);
    o.insert(QStringLiteral("description"), description);
    o.insert(QStringLiteral("scriptSource"), scriptSource);
    QJsonObject numbers, texts;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        numbers.insert(it.key(), it.value());
    for (auto it = strings.constBegin(); it != strings.constEnd(); ++it)
        texts.insert(it.key(), it.value());
    o.insert(QStringLiteral("params"), numbers);
    o.insert(QStringLiteral("stringParams"), texts);
    return QJsonDocument(o).toJson(QJsonDocument::Indented);
}

QString EffectFile::keepScript(const QString &base, const QByteArray &source, EffectScriptCache *scripts,
                               QString *why, Script *did)
{
    /* As the app would read it, before anything is kept: one made for a
       newer app, or with a mistake in it, says so here and not in a cue. */
    QTemporaryDir trying;
    const QString tried = trying.filePath(QStringLiteral("effect.js"));
    EffectScript script;
    if (!trying.isValid() || QLCFile::writeWhole(tried, source, why) != QFile::NoError)
        return QString();
    if (!script.load(tried))
    {
        *why = script.lastError().isEmpty() ? words("its script doesn't work here") : script.lastError();
        return QString();
    }

    const QDir folder = EffectScriptCache::userScriptsDirectory();
    if (!folder.exists() && !folder.mkpath(QStringLiteral(".")))
    {
        *why = words("the folder for your own scripts can't be made");
        return QString();
    }
    const QString wanted = fileName(base);
    for (int n = 1; n < 1000; ++n)
    {
        const QString kept = n == 1 ? wanted : QStringLiteral("%1-%2").arg(wanted).arg(n);
        const QString mine = folder.filePath(kept + QStringLiteral(".js"));
        const QString theApps = theAppsOwn(kept, false);
        const bool there = QFile::exists(mine);
        // In the user's folder the name would be the one used, over the app's.
        if ((there || !theApps.isEmpty()) && sameEnds(contents(there ? mine : theApps)) == sameEnds(source))
        {
            if (did != nullptr)
                *did = AlreadyHere;
            return kept;
        }
        if (there || !theApps.isEmpty())
            continue;
        if (QLCFile::writeWhole(mine, source, why) != QFile::NoError)
            return QString();
        scripts->rescan();
        if (did != nullptr)
            *did = n == 1 ? Installed : InstalledBeside;
        return kept;
    }
    *why = words("too many scripts are called that");
    return QString();
}

QString EffectFile::keepScriptOf(const QLCPalette *palette, EffectScriptCache *scripts, QString *why)
{
    const QString path = palette->scriptPath();
    const QString name = EffectScriptCache::portableName(path);
    const bool matrix = EffectScriptCache::isRgbScriptPath(path);
    const QDir mine = matrix ? EffectScriptCache::userRgbScriptsDirectory()
                             : EffectScriptCache::userScriptsDirectory();
    if (!QFileInfo(path).isAbsolute() || ShowEmbedding::isShippedScript(path, matrix)
        || QFileInfo(path).absolutePath() == mine.absolutePath())
        return name;
    const QByteArray source = contents(path);
    if (source.isEmpty())
    {
        *why = words("it can't be read");
        return QString();
    }
    return keepScript(matrix ? QStringLiteral("matrix-") + name.mid(4) : name, source, scripts, why);
}

QString EffectFile::copyOfAppsOwn(const QString &path, EffectScriptCache *scripts, QString *why)
{
    QString source = QString::fromUtf8(contents(path));
    const bool matrix = EffectScriptCache::isRgbScriptPath(path);
    const QDir folder = matrix ? EffectScriptCache::userRgbScriptsDirectory()
                               : EffectScriptCache::userScriptsDirectory();
    if (source.isEmpty() || (!folder.exists() && !folder.mkpath(QStringLiteral("."))))
    {
        *why = words(source.isEmpty() ? "it can't be read" : "the folder for your own scripts can't be made");
        return QString();
    }
    const QString base = QFileInfo(path).completeBaseName();
    const QString called = EffectScriptCache::parseMeta(path).displayName;
    for (int n = 1; n < 1000; ++n)
    {
        const QString number = n == 1 ? QString() : QString::number(n);
        const QString file = QStringLiteral("my-") + base + (n == 1 ? QString() : QLatin1Char('-') + number);
        const QString name = (words("My %1").arg(called) + QLatin1Char(' ') + number).trimmed();
        if (!scripts->scriptPath(file).isEmpty() || !scripts->scriptPath(name).isEmpty()
            || QFile::exists(folder.filePath(file + QStringLiteral(".js"))))
            continue;
        /* Its own name inside too: with the app's, the two would be one line
           in every list. */
        static const QRegularExpression named(QStringLiteral(
            "((?:effect|algo)\\.name\\s*=\\s*)(?:\"(?:[^\"\\\\\\n]|\\\\.)*\"|'(?:[^'\\\\\\n]|\\\\.)*')"));
        const QRegularExpressionMatch at = named.match(source);
        if (at.hasMatch())
        {
            QString quoted = name;
            quoted.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\""));
            source.replace(at.capturedStart(), at.capturedLength(),
                           at.captured(1) + QLatin1Char('"') + quoted + QLatin1Char('"'));
        }
        const QString mine = folder.filePath(file + QStringLiteral(".js"));
        if (QLCFile::writeWhole(mine, source.toUtf8(), why) != QFile::NoError)
            return QString();
        scripts->rescan();
        return mine;
    }
    *why = words("too many scripts are called that");
    return QString();
}

bool EffectFile::install(EffectScriptCache *scripts, EffectPresetCache *presets, QString *why, Script *did)
{
    const QString here = scripts->scriptPath(script);
    const bool matrix = script.startsWith(QLatin1String("rgb:"));
    const QString base = matrix ? script.mid(4) : script;
    const bool comesWithThisApp = base == fileName(base) && !theAppsOwn(base, matrix).isEmpty();
    QString runs = script;
    Script what = AlreadyHere;
    if (comesWithThisApp && (appsOwn || !saysWhose))
    {
        /* The app's own, as this version has it: its settings keep their
           names and meaning from version to version (EffectPromise_Test). */
    }
    else if (appsOwn)
    {
        *why = words("its effect comes with a newer qlcconsole. Update this one to use it");
        return false;
    }
    else if (matrix && QFileInfo(here).absolutePath() == EffectScriptCache::userRgbScriptsDirectory().absolutePath()
             && sameEnds(contents(here)) == sameEnds(scriptSource.toUtf8()))
    {
        // Among their RGB Matrix scripts already.
    }
    else if (!scriptSource.isEmpty())
    {
        // Under a name that no RGB Matrix script or effect of the app's has.
        runs = keepScript(matrix ? QStringLiteral("matrix-") + base : base, scriptSource.toUtf8(), scripts, why, &what);
        if (runs.isEmpty())
            return false;
    }
    else if (here.isEmpty())
    {
        *why = words("it runs the script \"%1\", which isn't on this computer or in the file").arg(script);
        return false;
    }

    EffectPresetCache::Preset preset;
    preset.name = name;
    preset.script = runs;
    preset.category = category;
    preset.description = description;
    preset.params = params;
    preset.strings = strings;
    if (!presets->savePreset(preset))
    {
        *why = words("My Effects can't be written. Check the folder's permissions");
        return false;
    }
    if (did != nullptr)
        *did = what;
    return true;
}
