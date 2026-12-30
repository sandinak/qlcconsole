/*
  Q Light Controller Plus - qlcconsole
  lightkind.h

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

#ifndef LIGHTKIND_H
#define LIGHTKIND_H

#include <QCoreApplication>
#include <QStringList>
#include <QList>
#include <QMap>

#include "qlcengine_export.h"
#include "showtreemodel.h"

class Fixture;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * What kind of light a fixture is, in the words a crew uses: a wash, a spot,
 * a beam, an LED bar. What a person means by "the washes in this cue" when
 * no group is called that.
 *
 * A fixture's own Stage Look (Fixture::stageLook(): the LD's word for it)
 * wins; else its definition says: its type, then what its channels can do (a
 * moving head with a gobo, a prism or an iris is a spot; one that mixes
 * colour or zooms with none of them is a wash) and its name.
 */
class QLC_ENGINE_EXPORT LightKind final
{
    Q_DECLARE_TR_FUNCTIONS(LightKind)

public:
    enum Kind
    {
        Wash,           //!< lights an area: a PAR, a moving wash
        Spot,           //!< a hard, shaped beam: a moving spot, a profile
        Beam,           //!< a narrow beam seen in the air
        MovingHead,     //!< pan and tilt, and nothing that says which
        Bar,            //!< an LED bar, strip or batten
        Strobe,
        Laser,
        Dimmer,         //!< a dimmer channel: any conventional
        Practical,      //!< a lantern, a staff
        Other           //!< not a light, or nothing says
    };

    /** What the channels of a fixture can do, as far as its kind goes. */
    struct Traits
    {
        bool pan = false;       //!< pan or tilt
        bool gobo = false;      //!< a gobo, a prism or an iris
        bool zoom = false;
        bool rgb = false;       //!< mixes colour
        bool colour = false;    //!< any colour at all
    };
    static Traits traits(const Fixture *fixture);

    static Kind of(const Fixture *fixture);

    /** "wash" / "washes"... */
    static QString name(Kind kind, int count = 1);
    /** How many of each kind @a fixtures are. */
    static QMap<Kind, int> count(const Doc *doc, const QList<quint32> &fixtures);
    /** "8 washes", "4 washes, 2 spots". Empty: none. */
    static QString text(const QMap<Kind, int> &counts);

    /** The kind @a text says in so many words ("F-T Washes", "AT-Spots",
     *  "Beam SL"); Other when it says none, or more than one. Whole words
     *  only: a "Wall Washer" is no wash. */
    static Kind named(const QString &text);

    /** What names @a lights in the command line: the groups they are, and
     *  the fixtures left over (SelectionShape). */
    static QStringList targetNames(const Doc *doc, const QList<quint32> &lights);

    /** One layer a cue puts on stage, as a person would name it. */
    struct Layer
    {
        quint32 id = 0xFFFFFFFF;
        /** What names it in the command line, as ONE layer: its own name, or
         *  its groups and fixtures. Empty: a function layer. */
        QStringList targets;
        /** Its name, else its groups, for people. */
        QString label;
        /** Its groups and fixtures, for people. */
        QString contents;
        /** What it is for "the washes": what it or its groups are called,
         *  else what its lights are. Other when they are mixed. */
        Kind kind = Other;
        QMap<Kind, int> lights;
        QList<quint32> fixtures;
        /** Mixed: the groups, else the fixtures, of each kind in it. */
        QMap<Kind, QStringList> parts;
        bool own = false;               //!< set in this cue; else carried in
        quint32 fromCue = 0xFFFFFFFF;
        QStringList looks;              //!< "Colour Blue", "Dimmer Full"
    };
    /** What cue @a cueId plays, its tracked and included layers too, in
     *  order. Empty: no such cue, or a dark one. */
    static QList<Layer> cueLayers(const Doc *doc, quint32 cueId);
};

/** @} */

#endif
