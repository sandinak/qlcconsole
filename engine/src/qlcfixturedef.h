/*
  Q Light Controller Plus
  qlcfixturedef.h

  Copyright (c) Heikki Junnila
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

#ifndef QLCFIXTUREDEF_H
#define QLCFIXTUREDEF_H

#include <QDateTime>
#include <QString>
#include <QList>
#include <QFile>

#include "qlcphysical.h"
#include "hazardmarks.h"

/** @addtogroup engine Engine
 * @{
 */

// Fixture document type
#define KXMLQLCFixtureDefDocument QStringLiteral("FixtureDefinition")

// Fixture definition XML tags
#define KXMLQLCFixtureDef               QStringLiteral("FixtureDefinition")
#define KXMLQLCFixtureDefManufacturer   QStringLiteral("Manufacturer")
#define KXMLQLCFixtureDefModel          QStringLiteral("Model")
#define KXMLQLCFixtureDefType           QStringLiteral("Type")
/* Which edit of the definition it is (qlcconsole). Not Creator's Version: that
   is the app that wrote the file. QLC+ and older builds skip the tag. */
#define KXMLQLCFixtureDefVersion        QStringLiteral("DefinitionVersion")
#define KXMLQLCFixtureDefVersionSaved   QStringLiteral("Saved")

// Fixture instance XML tags
#define KXMLQLCFixtureName      QStringLiteral("Name")
#define KXMLQLCFixtureID        QStringLiteral("ID")
#define KXMLQLCFixtureUniverse  QStringLiteral("Universe")
#define KXMLQLCFixtureAddress   QStringLiteral("Address")

class QXmlStreamReader;
class QLCFixtureMode;
class QLCFixtureDef;
class QLCChannel;

/**
 * QLCFixtureDef represents exactly one fixture, identified by its manufacturer
 * and model names. Each fixture definition has also a type that describes
 * roughly the fixture's purpose (moving head, scanner, flower etc).
 *
 * A QLCFixtureDef houses all of its QLCChannel entries in a non-ordered pool.
 * Each QLCFixtureMode picks their channels from this channel pool and arranges
 * them in such an order that represents each mode (channel and physical
 * configuration) of the fixture.
 *
 * The same channel instance cannot exist multiple times in a QLCFixtureDef,
 * but it is still possible to create two channel instances with the same name
 * and apparent content. The same rules apply to QLCFixtureModes within a
 * QLCFixtureDef.
 *
 * QLCFixtureDef owns the channel instances and deletes them when it is deleted
 * itself. QLCFixtureModes do not delete their channels because they might be
 * shared between multiple modes.
 */
class QLCFixtureDef final
{
public:
    /** Default constructor */
    QLCFixtureDef();

    /** Copy constructor */
    QLCFixtureDef(const QLCFixtureDef* fixtureDef);

    /** Destructor */
    ~QLCFixtureDef();

    /** Assignment operator */
    QLCFixtureDef& operator=(const QLCFixtureDef& fixtureDef);

    /*********************************************************************
     * Fixture information
     *********************************************************************/
public:
    /** Keep this ordered alphabetically */
    enum FixtureType
    {
        ColorChanger = 0,
        Dimmer,
        Effect,
        Fan,
        Flower,
        Hazer,
        Laser,
        LEDBarBeams,
        LEDBarPixels,
        MovingHead,
        Other,
        Scanner,
        Smoke,
        Strobe
    };

    /** Get the temporary definition file absolute path */
    QString definitionSourceFile() const;

    /** Set the temporary definition file absolute path */
    void setDefinitionSourceFile(const QString& absPath);

    /** Get the fixture's name string (=="manufacturer model") */
    QString name() const;

    /** Set the fixture's manufacturer string */
    void setManufacturer(const QString& mfg);

    /** Set the fixture's manufacturer string */
    QString manufacturer() const;

    /** Set the fixture's model string */
    void setModel(const QString& model);

    /** Get the fixture's model string */
    QString model() const;

    /** Set the fixture's type */
    void setType(const FixtureType type);

    /** Get the fixture's type */
    FixtureType type() const;

    /** Convert a fixture type to string */
    static QString typeToString(FixtureType type);

    /** Convert string into a fixture type */
    static FixtureType stringToType(const QString &type);

    /** Set the definition's author */
    void setAuthor(const QString& author);

    /** Get the definition's author */
    QString author() const;

    /** Which edit of this definition it is, to tell two copies apart: 1 the
     *  first time the Fixture Editor saves it, one more each time after,
     *  with when that was. 0: it has none (a stock definition, or one last
     *  saved by QLC+ or a build before 0.7). */
    struct Version
    {
        int number = 0;
        QDateTime saved;        ///< UTC, to the second
        bool isValid() const { return number > 0; }
        /** "version 3, 12/27/26 4:06 PM" (local time); empty for none. */
        QString text() const;
    };
    Version version() const { return m_version; }
    void setVersion(const Version &version);

    /** Check if the full definition has been loaded */
    void checkLoaded(QString mapPath);
    void setLoaded(bool loaded);

    /** Get/Set if the definition is user-made */
    bool isUser() const;
    void setIsUser(bool flag);

    /** Where a definition comes from. Included: ships with the app (the
     *  fixtures folder, read-only -- edits save as a local copy). Local: the
     *  user's own fixtures folder. Downloadable: known from an online
     *  library but not on this machine yet -- fetched when it is needed. */
    enum Source { Included, Local, Downloadable };
    Source source() const;
    void setSource(Source source);
    static QString sourceToString(Source source);

    /** A local definition of the same manufacturer and model as an
     *  included one: it is the one used, the included one is set aside. */
    bool overridesIncluded() const { return m_overridesIncluded; }
    void setOverridesIncluded(bool on) { m_overridesIncluded = on; }

    /** "Included", "Local", "Local — replaces the included one",
     *  "Downloadable" -- one phrase for anywhere a definition is shown. */
    QString sourceDescription() const;

protected:
    bool m_isLoaded;
    bool m_isUser;
    bool m_downloadable = false;
    bool m_overridesIncluded = false;
    QString m_fileAbsolutePath;
    QString m_manufacturer;
    QString m_model;
    FixtureType m_type;
    QString m_author;
    Version m_version;
    /** Whose version it is, "maker|model": saved under another name it is
     *  another fixture's definition, and starts at 1. */
    QString m_versionOf;

    /*********************************************************************
     * Channels
     *********************************************************************/
public:
    /** Add a new channel to this fixture */
    bool addChannel(QLCChannel* channel);

    /** Remove a certain channel from this fixture */
    bool removeChannel(QLCChannel* channel);

    /** Search for a channel by its name */
    QLCChannel* channel(const QString& name);

    /**
     * Get all channels in this fixture. Changes to the list won't end
     * up into the fixture definition. This list does not represent the actual
     * channel order for the fixture; use QLCFixtureMode for that.
     *
     * @return An arbitrarily-ordered list of possible channels in a fixture
     */
    QList <QLCChannel*> channels() const;

protected:
    /** Available channels */
    QList <QLCChannel*> m_channels;

    /*********************************************************************
     * Modes
     *********************************************************************/
public:
    /** Add a new mode to this fixture */
    bool addMode(QLCFixtureMode* mode);

    /** Remove a certain mode from this fixture */
    bool removeMode(QLCFixtureMode* mode);

    /** Get a certain mode by its name */
    QLCFixtureMode* mode(const QString& name);

    /** Get all modes in this fixture. Changes to the list won't end
        up into the fixture definition. */
    QList <QLCFixtureMode*> modes();

protected:
    /** Modes (i.e. ordered collections of channels) */
    QList <QLCFixtureMode*> m_modes;


    /*********************************************************************
     * Physical
     *********************************************************************/
public:
    /** Get/Set the global physical information */
    QLCPhysical physical() const;
    void setPhysical(const QLCPhysical& physical);

protected:
    QLCPhysical m_physical;

    /*********************************************************************
     * Hazard (qlcconsole)
     *********************************************************************/
public:
    /** What this definition marks as dangerous (docs/design/HAZARD_MARKS.md) */
    HazardMarks hazardMarks() const { return m_hazard; }
    void setHazardMarks(const HazardMarks &marks);

    /** What another copy of this same definition declares -- this computer's,
     *  while a show uses its own -- not saved: HazardMarks::declaredBy() gives
     *  the stricter of the two. */
    HazardMarks otherCopyHazard() const { return m_otherHazard; }
    void setOtherCopyHazard(const HazardMarks &marks);

protected:
    HazardMarks m_hazard;
    HazardMarks m_otherHazard;

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /** Clear all fixture definition data and reset to defaults */
    void clear();

    /** Save the fixture into an XML file */
    QFile::FileError saveXML(const QString& fileName);

    /** saveXML() as the next version: what the Fixture Editor's Save does.
     *  The version stays as it was when the file can't be written. */
    QFile::FileError saveNextVersion(const QString &fileName);

    /** Load this fixture's contents from the given file */
    QFile::FileError loadXML(const QString& fileName);

    /** Load this fixture's contents from @p xml in memory -- a file being
     *  repaired, before it is saved (FixtureDefCheck). False when it is not
     *  a readable definition. */
    bool loadXMLData(const QByteArray &xml);

    /** The version in @p doc, its reader on <DefinitionVersion>. */
    static Version readVersion(QXmlStreamReader &doc);

protected:
    /** Load fixture contents from an XML document */
    bool loadXML(QXmlStreamReader &doc);

    /** Load <Creator> information */
    bool loadCreator(QXmlStreamReader &doc);
};

/** @} */

#endif
