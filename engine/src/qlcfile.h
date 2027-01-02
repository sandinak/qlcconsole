/*
  Q Light Controller Plus
  qlcfile.h

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#ifndef QLCFILE_H
#define QLCFILE_H

#include <QFile>
#include <QDir>

class QXmlStreamReader;
class QXmlStreamWriter;
#ifdef QT_XML_LIB
class QDomDocument;
class QDomElement;
#endif
class QString;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCplusNamespace QStringLiteral("http://www.qlcplus.org/")

// File extensions
#define KExtFixture             QStringLiteral(".qxf")   // 'Q'LC+ 'X'ml 'F'ixture
#define KExtFixtureList         QStringLiteral(".qxfl")  // 'Q'LC+ 'X'ml 'F'ixture 'L'ist
#define KExtWorkspace           QStringLiteral(".qxw")   // 'Q'LC+ 'X'ml 'W'orkspace (import/read)
#define KExtWorkspaceConsole    QStringLiteral(".qlcc")  // qlcconsole workspace (native save format)
#define KExtInputProfile     QStringLiteral(".qxi")  // 'Q'LC+ 'X'ml 'I'nput profile
#define KExtModifierTemplate QStringLiteral(".qxmt") // 'Q'LC+ 'X'ml 'M'odifier 'T'emplate
#define KExtColorFilters     QStringLiteral(".qxcf") // 'Q'LC+ 'X'ml 'C'olor 'F'ilters

#if defined(WIN32) || defined(Q_OS_WIN)
#   define KExtPlugin    QStringLiteral(".dll")   // Dynamic-Link Library
#elif defined(__APPLE__) || defined(Q_OS_MAC)
#   define KExtPlugin    QStringLiteral(".dylib") // DYnamic LIBrary
#else
#   define KExtPlugin    QStringLiteral(".so")    // Shared Object
#endif

// Generic XML tags common for all documents
#define KXMLQLCCreator          QStringLiteral("Creator")
#define KXMLQLCCreatorName      QStringLiteral("Name")
#define KXMLQLCCreatorVersion   QStringLiteral("Version")
#define KXMLQLCCreatorAuthor    QStringLiteral("Author")

// share fixture list tag
#define KXMLQLCFixturesList QStringLiteral("FixtureList")

// True and false
#define KXMLQLCTrue  QStringLiteral("True")
#define KXMLQLCFalse QStringLiteral("False")

class QLCFile final
{
public:
    /**
     * Request a QXmlStreamReader for an XML file
     *
     * @param path Path to the file to read
     * @return QXmlStreamReader (unitialized if not successful)
     */
    static QXmlStreamReader *getXMLReader(const QString& path);

    /*********************************************************************
     * A show's root and the version it needs (hazard workflow H1, board
     * Q419 C; docs/design/HAZARD_WORKFLOW.md)
     *********************************************************************/
    /** A show is saved with root "Workspace" -- or "ShowWorkspace" when a
     *  qlcconsole before 0.5.3 must not open it (OutputRuleKeeper::
     *  hazardsOlderBuildsCannotHonour(): released 0.5.0-0.5.2 have no hazard
     *  arming at all and play every hazard on its cue, ungated). Both are
     *  read; 0.5.x refuses the second ("Workspace node not found"). */
    static QString workspaceRoot() { return QStringLiteral("Workspace"); }
    static QString newWorkspaceRoot() { return QStringLiteral("ShowWorkspace"); }
    static bool isWorkspaceRoot(QStringView name)
    {
        return name == QLatin1String("Workspace") || name == QLatin1String("ShowWorkspace");
    }
    /** The qlcconsole release that first reads a "ShowWorkspace" show */
    static QString newWorkspaceSince() { return QStringLiteral("0.5.3"); }
    /** What a "ShowWorkspace" show writes as its MinVersion: that release,
     *  never above this build's own (QLCCONSOLE_VERSION), so a build always
     *  opens what it wrote (a development build before the VERSION bump). */
    static QString newWorkspaceMinVersion();
    /** The root attribute naming the qlcconsole release a show needs */
    static QString minVersionAttribute() { return QStringLiteral("MinVersion"); }
    /** Whether @p v reads as a release: "0.5.3", "0.6", "1", each part
     *  digits, a "-rc1" style suffix allowed */
    static bool isReleaseVersion(const QString &v);
    /** Compare two releases by their numbers (a "-rc1" suffix ignored):
     *  <0, 0, >0. Missing parts count as 0. */
    static int compareVersions(const QString &a, const QString &b);
    /** Why this build cannot open the show at @p path, in words; empty when
     *  it can. Fails closed (safety review of Q419 C, S1): a MinVersion on
     *  its root above this release (QLCCONSOLE_VERSION), or one that does
     *  not read as a release, refuses. Reads only the root. */
    static QString showLoadRefusal(const QString &path);
    /** The same, for a show held in memory (a web-access upload, an
     *  import): checked before anything is cleared */
    static QString showDataRefusal(const QByteArray &xml);
    /** Why the file at @p path is no show at all, in words with its name:
     *  empty, unreadable, or something else (a fixture definition, a
     *  picture...). Empty for a show, a damaged one too: it opens as far as
     *  it can be read. Reads only as far as the root. */
    static QString notAShow(const QString &path);
    /** Why the XML file at @p path can't be taken whole, in words with its
     *  name: unreadable, empty, or where it breaks off. Empty when it reads
     *  to its end. An import asks this before it changes anything. */
    static QString damage(const QString &path);
    /** @p text of a show or a venue as a length, an angle, a size, a speed.
     *  0, and @p ok false, when it is none: no number, no end to it ("nan"
     *  and "inf" read as numbers), or past @p most (10 km in mm). */
    static double number(QStringView text, bool *ok = nullptr, double most = 1e7);
    /** The rule itself: @p minVersion (the root's attribute, empty: none)
     *  against @p appRelease */
    static QString loadRefusal(const QString &minVersion, const QString &appRelease);

    /**
     * Release an existing instance of an XML reader, by closing
     * the device file, and freeing the resources
     */
    static void releaseXMLReader(QXmlStreamReader *reader);

    /**
     * Write a common XML header on the given document
     *
     * @param xml The instance of a XML writer
     * @param content The content type (Settings, Workspace)
     * @param author The file's author (overridden by current user name if empty)
     * @return true on success, false on failure
     */
    static bool writeXMLHeader(QXmlStreamWriter *xml, const QString& content, const QString& author = QString());

    /**
     * Write @p contents as the whole of the file at @p path, in one step.
     * The file there stays as it was until all of this is on the disk: a
     * full disk, a folder gone or a crash leaves the old one, never a
     * cut-off one. A link is followed: what it points at is written.
     *
     * @param why What went wrong, in words
     * @param with QIODevice::Text for text (Windows' line ends)
     * @return NoError when it is written
     */
    static QFile::FileError writeWhole(const QString &path, const QByteArray &contents, QString *why = nullptr,
                                       QIODevice::OpenMode with = {});

    /**
     * Get a string that gives a textual description for the given file
     * error code.
     *
     * @param error The error code to get description for
     * @return Short description of the given file error
     */
    static QString errorString(QFile::FileError error);

    /**
     * Get the current user name (to be written in a file's "Author" tags).
     * On unix, the user name is whatever's been written to the user's passwd
     * entry.
     *
     * @return Current user name.
     */
    static QString currentUserName();

    /**
     * The organisation a plain QSettings() names qlcconsole's settings by,
     * for code that has to name them itself (the engine, the fixture
     * editor): on macOS the domain, "qlcplus.org" (the
     * org.qlcplus.qlcconsole plist); elsewhere the name, "qlcplus".
     * QSettings(settingsOrganisation(), appSettingsName()) is the app's own
     * ("qlcconsole", or a bench build's "qlcconsole-xtbench").
     */
    static QString settingsOrganisation();

    /**
     * Method called just once to set the m_hasWindowManager flag
     */
    static void setHasWindowManager(bool enable);

    /**
     * Return if the current platform provides a window manager
     */
    static bool hasWindowManager();

    /**
     * @brief systemDirectory returns a system dependant QDir based
     *        on a QLC+ hardcoded path and a QLC+ hardcoded extension
     * @param path
     * @param extension
     * @return
     */
    static QDir systemDirectory(QString path, QString extension = QString());

    /**
     * @brief systemDirectory returns a system dependant QDir based
     *        on a QLC+ hardcoded path and a list of QLC+ hardcoded extensions
     * @param path
     * @param extension
     * @return
     */
    static QDir userDirectory(QString path, QString fallBackPath, QStringList extensions);

    /**
     * @brief One-time overlay: symlink resource files (Fixtures, RGBScripts,
     *        MidiTemplates, ModifiersTemplates, InputProfiles, ColorFilters,
     *        Bundles, EffectScripts, EffectPresets) that exist only under the
     *        old QLC+-named user data root into the current (qlcconsole)
     *        root, so the USERDATADIR rename doesn't orphan existing user
     *        content. A file already present under the new root by name
     *        always wins; no-op once both roots are the same or the old
     *        root doesn't exist. What it links is remembered (a ".legacy-
     *        linked" list in the new root), so a link removed afterwards is
     *        not put back; files new to the old root still are linked.
     */
    static void mergeLegacyUserData();

    /** Which platform's folder layout legacyUserDataRoots() describes */
    enum class LegacyPlatform { Windows, MacOS, Unix };

    /** The old QLC+ and the new user data roots, the folders merged, and
     *  whether files are copied (Windows) instead of symlinked */
    struct LegacyRoots
    {
        QString oldRoot;
        QString newRoot;
        QStringList subdirs;
        bool copy = false;
    };

    /** The roots for @a platform: under @a userProfile on Windows (HOME is
     *  not set there in a desktop session), under @a home elsewhere. Empty
     *  roots when that folder is unknown: nothing is merged then. */
    static LegacyRoots legacyUserDataRoots(LegacyPlatform platform,
                                           const QString &home,
                                           const QString &userProfile);

    /** The merge itself, between explicit roots (for tests) */
    static void mergeLegacyUserData(const LegacyRoots &roots);

    /** True when @a path holds a Windows shell link (.lnk) */
    static bool isWindowsShortcut(const QString &path);

    /** Where QLC_SHOW_DEBUG=1 writes its show-runner log: the user's own
     *  data folder. It was a fixed name in the shared /tmp, where another
     *  user could plant a link first. */
    static QString showDebugLogPath();

    /*********************************************************************
     * A bench build (docs/dev/BENCH_APP.md)
     *********************************************************************/
    /** QSettings' application name for a build with @a benchSuffix:
     *  @a appName, or "appName-suffix" for a bench build */
    static QString settingsName(const QString &appName, const QString &benchSuffix);

    /** The user data folder (under the home folder) for a build with
     *  @a benchSuffix: @a userDataDir, or "userDataDir-suffix" */
    static QString userDataDirName(const QString &userDataDir, const QString &benchSuffix);

    /** True in a bench build (built with QLC_BENCH_SUFFIX) */
    static bool isBenchBuild();

    /** This build's QSettings application name (QLC_SETTINGS_NAME) */
    static QString appSettingsName();

    /** A bench build's name ("X-Touch bench"); empty in a normal build */
    static QString benchName();

    /** @brief Return a OS dependent prefix used for local file URLs.
      *        Linux and macOS needs "file://", while Windows needs "file:///" */
    static QString fileUrlPrefix();

    /**
     * @brief getQtVersion get the runtime Qt version as number. E.g. 50602
     */
    static quint32 getQtRuntimeVersion();

    /**
     * Whether @p path is a cloud-storage placeholder: listed like any file,
     * its contents not on this machine (macOS "dataless" -- Synology Drive,
     * iCloud Drive, OneDrive, Dropbox on demand; Windows' recall-on-access).
     * READING one waits for the cloud to send it, and with the cloud out of
     * reach that wait is the whole startup. This only looks at its flags --
     * it never fetches it. Follows symlinks.
     */
    static bool isOnlineOnly(const QString &path);

    /** What @p path holds now, as a fingerprint: SHA-256 in hex. Empty when
     *  there is no such file; "unreadable" when it is there and can't be
     *  read. Compared by contents, never by date: a synced folder changes
     *  the dates of files that are the same. */
    static QByteArray fingerprint(const QString &path);
    static QByteArray fingerprintOf(const QByteArray &contents);

    /** A free name beside @p path for the version another computer wrote:
     *  "Show (other copy 20261224-101500).qlcc". @p ending is the part that
     *  stays last (".venues.xml"); empty = the file's own. */
    static QString otherCopyName(const QString &path, const QString &ending = QString());

    /** A file a loader skipped for being online-only (isOnlineOnly()), and
     *  every one skipped so far -- for the readiness footer. Thread-safe. */
    static void noteSkippedOnlineOnly(const QString &path);
    static QStringList skippedOnlineOnly();
    /** Forget @p path (it is on this machine now), or all of them. */
    static void forgetSkippedOnlineOnly(const QString &path = QString());

private:
    static bool m_hasWindowManager;
};

/** @} */

#endif
