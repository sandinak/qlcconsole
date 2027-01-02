/*
  Q Light Controller Plus
  effectscriptcache.h

  Scans the well-known effect-script directories for .js files and
  maintains a name → absolute-path map that the UI and engine use.

  Search order (first found wins on name collision):
    1. the open show's own copies            — embedded in it (setShowDirectories)
    2. <user folder>/EffectScripts/          — user scripts
    3. <app>/Resources/EffectScripts/        — bundled
    4. RGB Matrix scripts, user then bundled
    5. added directories, then the show's folder (EffectScripts/, RGBScripts/)

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTSCRIPTCACHE_H
#define EFFECTSCRIPTCACHE_H

#include <QObject>
#include <QMap>
#include <QDir>
#include <QString>
#include <QStringList>

class EffectScriptCache : public QObject
{
    Q_OBJECT

public:
    /** Lightweight metadata extracted from each .js file without full JS eval. */
    struct ScriptMeta {
        QString path;
        QString displayName;    //!< effect.name
        QString description;    //!< effect.description (one-liner)
        QString notes;          //!< effect.notes (longer paragraph)
        QStringList fixtureTypes; //!< effect.fixtureTypes array
        QString wled;           //!< effect.wled: the WLED effect it ports
        bool hidden = false;    //!< effect.hidden = true: resolvable, never listed
        QString tab;            //!< effect.tab: the effect browser tab it is filed under
        bool rgb = false;       //!< from the RGB Matrix library
    };

    explicit EffectScriptCache(QObject *parent = nullptr);

    /** Scan all default directories and rebuild the cache. */
    void rescan();

    /** Add a project-local directory to the search set and rescan; @p rgb
     *  for a folder of RGB Matrix scripts. */
    void addDirectory(const QDir &dir, bool rgb = false);

    /** The open show's own copies of scripts (docs/design/SHOW_EMBEDDING_DESIGN.md):
     *  @p effects and @p rgb are searched BEFORE every other folder, so the
     *  show's version is the one used. @p fallbackEffects / @p fallbackRgb
     *  (the show's own folder) are searched after every other, for what this
     *  computer does not have. Rescans. Empty strings: none. */
    void setShowDirectories(const QString &effects, const QString &rgb,
                            const QString &fallbackEffects = QString(),
                            const QString &fallbackRgb = QString());

    /** Display names of all discovered scripts (sorted, from effect.name). */
    QStringList scriptNames() const;

    /** Absolute path for display @p name, or empty string if not found. */
    QString scriptPath(const QString &name) const;

    /** Full metadata for display @p name, or empty struct if not found. */
    ScriptMeta scriptMeta(const QString &name) const;

    /** The script porting WLED's effect @p wledName ("Chase", any case), or
     *  an empty string when none does. */
    QString scriptPathForWled(const QString &wledName) const;

    /** Whether @p path is an RGB Matrix library script. A look saves one as
     *  "rgb:<file name>", because a file name alone can be an effect
     *  script's too (both libraries have a fire.js). */
    static bool isRgbScriptPath(const QString &path);
    /** The name a look saves @p path under: its file name, or for an RGB
     *  Matrix script "rgb:" and its file name. scriptPath() resolves both. */
    static QString portableName(const QString &path);

    /** Infer a script name from its file basename (strips .js). */
    static QString nameFromPath(const QString &path);

    /** Picker/folder category ("Color"/"Dimmer"/"Position"/"Beam"/"Other")
     *  inferred from a script's fixtureTypes. */
    static QString categoryForTypes(const QStringList &fixtureTypes);

    /** The effect browser's tab for a script, by what the effect DOES
     *  (Color, Intensity, Pixels, Movement, Beam, Spread, Nature, Sound &
     *  MIDI, Lasers, RGB Matrix, Tests): the script's own effect.tab, else
     *  one worked out from its fixture types. Only the browser files by it;
     *  categoryForTypes() still says what kind of look an effect covers. */
    static QString browserTab(const ScriptMeta &meta);
    /** The browser's tabs in the order it shows them. */
    static QStringList browserTabOrder();
    /** A test effect (the Tests tab: Grid Probe, Step Test Pattern): for
     *  checking a rig, not for a show. The browser lists one only with Show
     *  All Effects, and anything that steps through effects on its own
     *  (a board's jog) skips it. */
    static bool isTestEffect(const ScriptMeta &meta);

    /** Larger than any script: a bigger file isn't read as one. */
    static constexpr qint64 kLargestScript = 2 * 1024 * 1024;
    /** The text of the script at @p path, its lines ended by \n. A look names
     *  its script, so everything that reads one reads it with this: only a
     *  file, and only one of a script's size. Null, with @p why, for any
     *  other. From any thread. */
    static QString source(const QString &path, QString *why = nullptr);

    // --- Standard search directories ---
    static QDir systemScriptsDirectory();
    static QDir userScriptsDirectory();
    // RGBScript (QLC+ RGB Matrix) library — run via the EffectScript compat host.
    static QDir systemRgbScriptsDirectory();
    static QDir userRgbScriptsDirectory();
    /** Tests: the app's own (shipped) script folders somewhere else; empty
     *  strings restore them. */
    static void setSystemDirectoriesOverride(const QString &effects, const QString &rgb);

    /** What the script at @p path says of itself, read without running it. */
    static ScriptMeta parseMeta(const QString &path);

private:
    void scanDir(const QDir &dir, bool rgb = false);
    /** Scan an RGBScript directory and its immediate subdirs (the dev build
     *  symlinks the source dir one level down; production has .js directly). */
    void scanRgbDir(const QDir &dir);
    static QString extractField(const QString &src, const QString &field);

    // By file name without its ending, which goes first: what shows store.
    QMap<QString, ScriptMeta> m_files;
    // By display name (effect.name), for the lists and for workspaces that
    // stored that; the RGB Matrix ones by file name and "rgb:<file>" too.
    QMap<QString, ScriptMeta> m_scripts;
    // Canonical display names for the picker — one entry per script, no
    // filename aliases (scriptNames() returns these, sorted).
    QStringList               m_displayNames;
    QList<QDir>               m_extraDirs;
    QList<QDir>               m_extraRgbDirs;
    QString                   m_showDir, m_showRgbDir;
    QString                   m_fallbackDir, m_fallbackRgbDir;
};

#endif // EFFECTSCRIPTCACHE_H
