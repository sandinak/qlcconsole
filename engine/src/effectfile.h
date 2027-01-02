/*
  Q Light Controller Plus
  effectfile.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef EFFECTFILE_H
#define EFFECTFILE_H

#include <QByteArray>
#include <QMap>
#include <QString>

#include "qlcengine_export.h"

class EffectPresetCache;
class EffectScriptCache;
class QLCPalette;

/** @addtogroup engine Engine
 * @{
 */

/**
 * One effect as a file that goes from one person to another (.qxfx): its
 * name, every setting, and the script it runs, so it plays where that script
 * isn't. Export writes one, Import reads one and keeps it in My Effects.
 *
 * Nothing in it is trusted, and nothing of the computer's own is changed by
 * it: a script it brings never goes over one that is there, and never takes
 * the place of one of the app's.
 */
class QLC_ENGINE_EXPORT EffectFile final
{
public:
    /** The format this app writes, and the newest it reads. A file that says
     *  more is refused, in words: what it holds would be lost in silence.
     *  Raise it only for a change an older app would get wrong. */
    static constexpr int Format = 1;

    QString name;                       ///< what it is called
    QString script;                     ///< its script's name (EffectScriptCache::portableName())
    QString scriptSource;               ///< the script itself
    bool appsOwn = false;               ///< the script is one that comes with the app
    bool saysWhose = false;             ///< the file says whose it is (0.6's didn't)
    QString madeWith;                   ///< the version that wrote it
    QString category;
    QString description;
    QMap<QString, double> params;       ///< its settings
    QMap<QString, QString> strings;     ///< words, a drawn path, a picture

    /** @p palette as a file, its script read from where it is. */
    static EffectFile fromPalette(const QLCPalette *palette, const EffectScriptCache *scripts);

    /** Read @p bytes. False, with @p why in words, when it isn't an effect
     *  or was made by a newer app. */
    bool read(const QByteArray &bytes, QString *why);
    QByteArray write() const;

    /** What install() did with the script. */
    enum Script
    {
        AlreadyHere,    ///< this computer has the same one
        Installed,      ///< it is in the user's folder now
        InstalledBeside ///< another one has its name: it is there under a new one
    };

    /**
     * Keep it: its script where this computer hasn't the same one, and the
     * effect in My Effects. One of the app's own scripts is never kept as a
     * copy: it would be the one used from then on, also after an update that
     * brings a better one. False, with @p why, and nothing kept, when the
     * script doesn't work in this app or can't be written.
     */
    bool install(EffectScriptCache *scripts, EffectPresetCache *presets, QString *why, Script *did = nullptr);

    /** @p source kept in the user's scripts folder as @p base, or as the
     *  next free name when a different one is there or the app has one called
     *  that. The name it is kept under; empty, with @p why, when it can't
     *  be. */
    static QString keepScript(const QString &base, const QByteArray &source, EffectScriptCache *scripts,
                              QString *why, Script *did = nullptr);

    /** The name @p palette's script is found under in any show: as it is,
     *  or kept in the user's folder first when only the open show has it.
     *  Empty, with @p why, when it can't be. */
    static QString keepScriptOf(const QLCPalette *palette, EffectScriptCache *scripts, QString *why);

    /** A copy of the app's own script at @p path for the user to change,
     *  called "My <its name>": where it is, or empty, with @p why. */
    static QString copyOfAppsOwn(const QString &path, EffectScriptCache *scripts, QString *why);
};

/** @} */

#endif
