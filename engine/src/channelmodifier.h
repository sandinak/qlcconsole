/*
  Q Light Controller Plus
  channelmodifier.h

  Copyright (c) Massimo Callegari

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

#ifndef CHANNELMODIFIER_H
#define CHANNELMODIFIER_H

#include <QByteArray>
#include <QPair>
#include <QFile>

class QXmlStreamReader;
class QIODevice;

/** @addtogroup engine Engine
 * @{
 */

// Channel modifier document type
#define KXMLQLCChannelModifierDocument QStringLiteral("ChannelModifier")

// Channel modifier tags and attributes
#define KXMLQLCChannelModName           QStringLiteral("Name")
#define KXMLQLCChannelModHandler        QStringLiteral("Handler")
#define KXMLQLCChannelModOriginalDMX    QStringLiteral("Original")
#define KXMLQLCChannelModModifiedDMX    QStringLiteral("Modified")

class ChannelModifier final
{
public:
    ChannelModifier();

    enum Type {
        SystemTemplate = 0,
        UserTemplate = 1
    };

    void setName(QString name);

    QString name() const;

    void setType(Type type);

    Type type() const;

    void setModifierMap(QList< QPair<uchar, uchar> > map);

    QList< QPair<uchar, uchar> > modifierMap() const;

    uchar getValue(uchar dmxValue) const;

    /** Whether @p other turns every value into the same one this does. */
    bool sameCurve(const ChannelModifier &other) const { return m_values == other.m_values; }

    /** Standing in for a template this computer has no file of and the show
     *  no copy of (QLCModifiersCache::modifierOrMissing()): only its name is
     *  known, and every value goes through unchanged. */
    bool isMissing() const { return m_missing; }
    void setMissing(bool missing) { m_missing = missing; }

    /** The file it came from; empty for one that has none (a show's copy). */
    QString sourceFile() const { return m_sourceFile; }
    void setSourceFile(const QString &path) { m_sourceFile = path; }

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /** Save the modifier into an XML file */
    QFile::FileError saveXML(const QString& fileName) const;

    /** Load this modifier's content from the given file */
    QFile::FileError loadXML(const QString& fileName, Type type);

    /** The same, to and from a file's bytes (a show carries them). False
     *  when they are not a modifier with a curve. */
    QByteArray toXML() const;
    bool fromXML(const QByteArray &bytes, Type type);

private:
    void write(QIODevice *device) const;
    /** Read the elements, the reader past the DTD. */
    QFile::FileError read(QXmlStreamReader *doc, Type type);

private:
    QString m_name;
    Type m_type;
    bool m_missing = false;
    QString m_sourceFile;
    QList< QPair<uchar, uchar> > m_map;
    QByteArray m_values;
};

/** @} */

#endif // CHANNELMODIFIER_H
