/*
  Q Light Controller Plus
  qlcmodifierscache.h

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

#ifndef QLCMODIFIERSCACHE_H
#define QLCMODIFIERSCACHE_H

#include <QHash>
#include <QList>
#include <QDir>

class ChannelModifier;

/** @addtogroup engine Engine
 * @{
 */

class QLCModifiersCache final
{
public:
    QLCModifiersCache();
    ~QLCModifiersCache();

    /**
     * Add a channel modifier to the modifiers map.
     *
     * @param fixtureDef The fixture definition to add
     * @return true, if $modifier was added, otherwise false
     */
    bool addModifier(ChannelModifier* modifier);

    /**
     * Return a list of strings containing the cached modifiers
     * template names.
     */
    QList<QString> templateNames() const;

    /**
     * Get a modifier instance by name
     * @param name The modifier name
     * @return a pointer to the requested modifier or NULL if not found
     */
    ChannelModifier* modifier(QString name) const;

    /**
     * The same, and never NULL: a name nothing here has gets a stand-in that
     * keeps the name and changes no value (ChannelModifier::isMissing()), so a
     * fixture that uses it is saved as it was. Gone with the show
     * (restoreComputer()).
     */
    ChannelModifier* modifierOrMissing(const QString &name);

    /*********************************************************************
     * A show's own copies (ShowEmbedding)
     *********************************************************************/
    /**
     * Put the open show's copy in use under its name, this computer's set
     * aside. The cache owns it.
     *
     * @return this computer's modifier of that name, or NULL
     */
    ChannelModifier* setShowModifier(ChannelModifier *modifier);

    /** This computer's modifier of that name while the show's copy is in
     *  use, or NULL. */
    ChannelModifier* computerModifier(const QString &name) const
    { return m_displaced.value(name, NULL); }

    /** Put this computer's modifier back in place of the show's copy.
     *  Returns it, or NULL (and nothing changed) when there is none. */
    ChannelModifier* useComputerModifier(const QString &name);

    /** The show's copy of @p name is this computer's from now on: it was
     *  saved to this computer's folder. */
    void keepShowModifier(const QString &name);

    /** The show is gone: this computer's modifiers, and only those. */
    void restoreComputer();

    /**
     * Get the default system channels modifiers directory that contains
     * installed modifiers templates. The location varies greatly between
     * platforms.
     *
     * @return System channels modifiers templates directory
     */
    static QDir systemTemplateDirectory();

    /**
     * Get the user's own default channels modifiers directory that is used to
     * save custom modifiers templates. The location varies greatly between
     * platforms.
     *
     * @return User channels modifiers templates directory
     */
    static QDir userTemplateDirectory();

    /**
     * Load channel modifiers templates from the given path. Ignores duplicates.
     * Returns true even if $dir doesn't contain any template,
     * if it is still accessible (and exists).
     *
     * @param dir The directory to load templates from.
     * @return true, if the path could be accessed, otherwise false.
     */
    bool load(const QDir& dir, bool systemTemplates = false);

private:
    QHash <QString, ChannelModifier*> m_modifiers;

    /** Names the show's copy is in use for -> this computer's (or NULL) */
    QHash <QString, ChannelModifier*> m_displaced;

    /** Out of use, kept for a pointer still held (an undo, a universe) */
    QList <ChannelModifier*> m_retired;
};

/** @} */

#endif // QLCMODIFIERSCACHE_H
