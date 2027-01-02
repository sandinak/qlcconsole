/*
  Q Light Controller Plus - qlcconsole
  showembedding.h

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

#ifndef SHOWEMBEDDING_H
#define SHOWEMBEDDING_H

#include <QObject>
#include <QDateTime>
#include <QStringList>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QDir>

#include <memory>
#include "fixturedefupdates.h"
#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QTemporaryDir;
class ChannelModifier;
class QLCFixtureDef;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLShowEmbedded QStringLiteral("Embedded")

/**
 * A show that carries its own definitions and scripts
 * (docs/design/SHOW_EMBEDDING_DESIGN.md).
 *
 * Saving a .qlcc embeds, byte for byte, every fixture definition, effect
 * script, RGB script and channel modifier the show uses that is not part of
 * the app (a modifier is the same when its curve is: saving one again only
 * changes who saved it). Opening
 * one compares each with this computer's copy:
 *
 *  - only the show has it: the show's is used (and can be installed);
 *  - both, identical: nothing to say;
 *  - both, different: the SHOW's is used until the operator chooses --
 *    nothing changes under a patched rig by itself.
 *
 * The show's copies are written to a working folder of their own for as
 * long as the show is open, and put in the caches in place of this
 * computer's; closing the show (Doc::clearContents()) puts this computer's
 * back. Saving embeds the version in use -- never quietly this computer's.
 */
class QLC_ENGINE_EXPORT ShowEmbedding final : public QObject
{
    Q_OBJECT

public:
    enum Kind { FixtureDefinition, EffectScript, RGBScript, Modifier };
    enum State
    {
        ShowOnly,       ///< this computer has none
        Identical,      ///< this computer's is the same, byte for byte
        Different       ///< this computer's is not the show's
    };
    enum Newer
    {
        NewerUnknown,   ///< can't tell
        ComputerNewer,  ///< this computer's file changed after it was embedded
        ShowNewer       ///< this computer has an older copy
    };

    struct Item
    {
        Kind kind = FixtureDefinition;
        QString manufacturer;   ///< a fixture definition's
        QString model;          ///< a fixture definition's
        QString name;           ///< an RGB script's (algo.name), a modifier's
        QString file;           ///< its file name
        QByteArray bytes;       ///< the file, unchanged
        QString sha256;         ///< of @a bytes, hex
        QString from;           ///< user, legacy, showcache, showfolder
        QDateTime fromModified; ///< the source file's time when embedded
        QDateTime embedded;     ///< when it was embedded
        QString keptAgainst;    ///< "Keep the show's": this computer's SHA-256 then

        /* While the show is open -- not saved. */
        State state = ShowOnly;
        bool fromShowFolder = false; ///< found in the show's folder, not embedded
        QString showPath;       ///< the show's copy, on disk
        QString computerPath;   ///< this computer's file, when it has one
        QString computerSha;    ///< of that file
        bool usingShow = false; ///< the show's copy is the one in use

        /** "fixture:Make|Model", "effect:file.js", "rgb:file.js",
         *  "modifier:Name". */
        QString key() const;
        /** "PHS Chorus Step Row 64 Heads (fixture definition)". */
        QString displayName() const;
        /** A difference the operator has not dealt with. */
        bool isUnreviewedDifference() const
        { return state == Different && usingShow && keptAgainst != computerSha; }
    };

    struct Compatibility
    {
        bool compatible = true;
        QStringList problems;   ///< one line each, naming the fixtures or looks
    };

    explicit ShowEmbedding(Doc *doc);
    ~ShowEmbedding() override;

    /*********************************************************************
     * The file
     *********************************************************************/
    /** Read the <Embedded> section of workspace @p fileName (it comes
     *  before <Engine>, so only the start of the file is read). False, and
     *  nothing changed, when it is not a workspace that can be read; true,
     *  with no items, when it has none. */
    bool readWorkspace(const QString &fileName);
    /** Read an <Embedded> element (the reader on its start). */
    bool loadXML(QXmlStreamReader &xml);
    /** Write the items as an <Embedded> element; nothing when there are none. */
    void saveXML(QXmlStreamWriter *xml) const;

    /*********************************************************************
     * Opening
     *********************************************************************/
    /** Before the show's contents load: each item compared with this
     *  computer's, and the show's put in use where this computer has none
     *  or a different one. Then @p showFolder's Fixtures/, EffectScripts/
     *  RGBScripts/ and ChannelModifiers/ for what neither has. */
    void apply(const QString &showFolder = QString());
    /** This computer's copies back, the show's working folder gone. */
    void restoreComputer();

    /*********************************************************************
     * Saving
     *********************************************************************/
    /** The items become what the show uses now that is not part of the
     *  app, each as it is in use: the show's copy where that is in use. */
    void collect();

    QList<Item> items() const { return m_items; }
    bool hasItem(const QString &key) const;
    /** RC8: the fixture definition @a manufacturer @a model in use is the
     *  show's own copy, and this computer has a different one the operator
     *  has not dealt with (Item::isUnreviewedDifference()). @a newer, when
     *  given, says which looks newer. Never switches anything. */
    bool definitionDiffers(const QString &manufacturer, const QString &model,
                           Newer *newer = nullptr) const;
    Item item(const QString &key) const;
    /** What went wrong reading the show's copies (one line each): an
     *  altered copy, one that does not load. Cleared with the show. */
    QStringList problems() const { return m_problems; }
    /** The differences not dealt with (not kept, show's in use). */
    QList<Item> differences() const;
    /** What only the show has, in use and not installed. */
    QList<Item> showOnly() const;

    /** Which side looks newer, from the times. */
    Newer newer(const Item &item) const;
    static QString newerText(Newer n);
    /** The same for @p item, with the versions when both copies have one:
     *  "This computer's is newer: version 3, the show has 2". */
    QString newerText(const Item &item) const;
    /** Whether switching @p key to this computer's copy keeps everything the
     *  show uses working: every mode its fixtures use, with the same channels
     *  in the same order; every parameter its looks set, of the same kind. */
    Compatibility compatibility(const QString &key) const;
    /** What switching definition @p key to this computer's copy would do to
     *  the show's fixtures (nothing, when the show's isn't in use). */
    FixtureDefUpdates::Impact definitionImpact(const QString &key) const;

    /*********************************************************************
     * The operator's choices
     *********************************************************************/
    /** Switch to this computer's copy now (embedded at the next save).
     *  False, with @p error, when it cannot be done without re-patching. */
    bool useComputers(const QString &key, QString *error = nullptr);
    /** Stop warning about @p key (remembered in the show). */
    void keepShows(const QString &key);
    /** Forget what undoChoices() would undo: the start of a new choice
     *  (one click of the operator's, however many items it switches). */
    void clearUndo();
    /** useComputers() since clearUndo() can be undone. */
    bool canUndo() const { return !m_undo.isEmpty(); }
    /** Undo every useComputers() since clearUndo(), in one step: the show's
     *  copies in use again, each fixture back on its mode. */
    bool undoChoices();
    /** The channel modifier @p name was saved to this computer from its
     *  editor: the show uses that one now, and embeds it at its next save. */
    void modifierSaved(const QString &name);
    /** This computer's file @p path was rewritten (a definition update):
     *  what the show compares itself with is read again. */
    void computerFileChanged(const QString &path);
    /** Write the show's copy to this computer: over its file (that one to
     *  the Trash), or into the user folder when it has none or ships it. */
    bool installShows(const QString &key, QString *error = nullptr);

    /** Tests: delete replaced files rather than move them to the Trash. */
    static void setDeleteInsteadOfTrash(bool on);

    /*********************************************************************
     * Collect for Transfer
     *********************************************************************/
    /** Where each picture the show uses goes in a transfer folder: its
     *  absolute path -> a path relative to the folder. One under the show's
     *  folder keeps its place there (images/stones.jpg); one from anywhere
     *  else goes into images/, "-2", "-3"... when a different picture has
     *  its name. The plot's pictures (MonitorProperties::picturePaths()),
     *  RGB matrix images, and @p extra (the Virtual Console's, which the
     *  engine doesn't see); files that don't exist are left out. Give it to
     *  Doc::setComponentPathOverrides() while the show is written into the
     *  folder, and to writeTransferFolder(). */
    QMap<QString, QString> transferPictures(const QStringList &extra = QStringList()) const;

    /** Write the items (collect() first) as files in @p folder: Fixtures/,
     *  EffectScripts/, RGBScripts/, ChannelModifiers/, the show's LED maps as HeadLayouts/,
     *  and @p pictures (transferPictures()) at their places. @p written
     *  gets each file's path. False when one cannot be written. */
    bool writeTransferFolder(const QString &folder, QStringList *written = nullptr,
                             const QMap<QString, QString> &pictures = QMap<QString, QString>()) const;

    /*********************************************************************
     * Helpers
     *********************************************************************/
    /** Whether a show saved as @p fileName carries its definitions and
     *  scripts: a .qlcc does; a .qxw is left as QLC+ can read it. */
    static bool embedsIn(const QString &fileName);
    static QString sha256(const QByteArray &bytes);
    /** Whether @p path is one of the app's own (shipped) scripts. */
    static bool isShippedScript(const QString &path, bool rgb);
    /** Whether the file @p path is a picture, by its name or by what is in
     *  it. Only pictures are copied into a show's folder, and only .js files
     *  are put in a show as scripts. */
    static bool isPicture(const QString &path);
    /** The show's working folder, empty when it has none. */
    QString workingDirectory() const;

signals:
    void changed();

private:
    void ensureWorkingDirectory();
    QString materialize(Item &item);
    QString classify(const QString &path) const;
    bool isShowCopy(const QString &path) const;
    void applyFixture(Item &item);
    void applyScript(Item &item);
    void applyModifier(Item &item);
    void applyShowFolder(const QString &showFolder);
    void refreshScripts();
    void repointScripts(const QString &fromPath, const QString &toPath, const Item &item);
    /** Every channel on @p from, and what its universe sends, onto @p to. */
    void repointModifier(ChannelModifier *from, ChannelModifier *to);
    Item *find(const QString &key);
    bool discard(const QString &path) const;

private:
    Doc *m_doc;
    QList<Item> m_items;
    QStringList m_problems;
    std::unique_ptr<QTemporaryDir> m_work;
    QString m_showFolder;
    bool m_scriptDirsSet = false;                 ///< the script cache searches ours
    QHash<QString, QLCFixtureDef *> m_showDefs;   ///< key -> the show's, in the cache
    QHash<QString, QLCFixtureDef *> m_displaced;  ///< key -> this computer's, set aside
    QList<QLCFixtureDef *> m_retired;             ///< out of the cache, kept for stale pointers

    struct Switched
    {
        QString key;
        QLCFixtureDef *show = nullptr;          ///< a fixture definition's
        QLCFixtureDef *computer = nullptr;
        ChannelModifier *modifier = nullptr;    ///< a modifier's: the show's
        QHash<quint32, QString> modes;          ///< fixture -> its mode
    };
    QList<Switched> m_undo;                       ///< useComputers() since clearUndo()
};

/** @} */

#endif
