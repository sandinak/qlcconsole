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
     *  qlcconsole before 0.5.3 must not open it (a Running hazard armed from
     *  a phone: such a build would arm it on its desk alone). Both are read. */
    static QString workspaceRoot() { return QStringLiteral("Workspace"); }
    static QString newWorkspaceRoot() { return QStringLiteral("ShowWorkspace"); }
    static bool isWorkspaceRoot(QStringView name)
    {
        return name == QLatin1String("Workspace") || name == QLatin1String("ShowWorkspace");
    }
    /** The qlcconsole release that first reads a "ShowWorkspace" show:
     *  what such a show writes as its MinVersion */
    static QString newWorkspaceSince() { return QStringLiteral("0.5.3"); }
    /** The root attribute naming the qlcconsole release a show needs */
    static QString minVersionAttribute() { return QStringLiteral("MinVersion"); }
    /** Compare two dotted versions ("0.5.3", "4.14.4+qlcconsole.812": the
     *  build number after '+' counts last): <0, 0, >0. Unreadable parts
     *  count as 0. */
    static int compareVersions(const QString &a, const QString &b);
    /** Why this build cannot open the show at @p path, in words; empty when
     *  it can. Refused only when the file was written by a newer build than
     *  this one (its Creator/Version) AND names a MinVersion this release
     *  (QLCCONSOLE_VERSION) is below. Reads only the root and the Creator. */
    static QString showLoadRefusal(const QString &path);
    /** The same, from what the file says and this build's versions */
    static QString loadRefusal(const QString &fileVersion, const QString &minVersion,
                               const QString &appVersion, const QString &appRelease);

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
     * QSettings(settingsOrganisation(), "qlcconsole") is the app's own.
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
