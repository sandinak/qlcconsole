/*
  Q Light Controller Plus
  qlcmodifierscache.cpp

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

#include <QDebug>

#include "qlcmodifierscache.h"
#include "channelmodifier.h"
#include "qlcconfig.h"
#include "qlcfile.h"

QLCModifiersCache::QLCModifiersCache()
{
}

QLCModifiersCache::~QLCModifiersCache()
{
    for (auto it = m_displaced.constBegin(); it != m_displaced.constEnd(); ++it)
        delete it.value();
    qDeleteAll(m_modifiers);
    qDeleteAll(m_retired);
}

bool QLCModifiersCache::addModifier(ChannelModifier *modifier)
{
    if (m_modifiers.contains(modifier->name()))
        return false;

    //qDebug() << "[QLCModifiersCache] added modifier" << modifier->name();
    m_modifiers[modifier->name()] = modifier;
    return true;
}

QList<QString> QLCModifiersCache::templateNames() const
{
    return m_modifiers.keys();
}

ChannelModifier *QLCModifiersCache::modifier(QString name) const
{
    return m_modifiers.value(name, NULL);
}

ChannelModifier *QLCModifiersCache::modifierOrMissing(const QString &name)
{
    ChannelModifier *mod = modifier(name);
    if (mod != NULL)
        return mod;

    mod = new ChannelModifier();
    mod->setName(name);
    mod->setModifierMap({ { uchar(0), uchar(0) }, { uchar(255), uchar(255) } });
    mod->setMissing(true);
    m_modifiers.insert(name, mod);
    return mod;
}

ChannelModifier *QLCModifiersCache::setShowModifier(ChannelModifier *modifier)
{
    const QString name = modifier->name();
    ChannelModifier *current = m_modifiers.value(name, NULL);
    m_retired.removeAll(modifier);
    m_modifiers.insert(name, modifier);
    if (current == modifier)
        return m_displaced.value(name, NULL);
    if (m_displaced.contains(name) || (current != NULL && current->isMissing()))
    {
        // not this computer's: another copy of the show's, or a stand-in
        m_retired << current;
        if (!m_displaced.contains(name))
            m_displaced.insert(name, NULL);
    }
    else
        m_displaced.insert(name, current);
    return m_displaced.value(name);
}

ChannelModifier *QLCModifiersCache::useComputerModifier(const QString &name)
{
    ChannelModifier *mine = m_displaced.value(name, NULL);
    if (mine == NULL)
        return NULL;
    m_displaced.remove(name);
    m_retired << m_modifiers.value(name);
    m_modifiers.insert(name, mine);
    return mine;
}

void QLCModifiersCache::keepShowModifier(const QString &name)
{
    ChannelModifier *mine = m_displaced.take(name);
    if (mine != NULL)
        m_retired << mine;
}

void QLCModifiersCache::restoreComputer()
{
    const QHash<QString, ChannelModifier *> displaced = m_displaced;
    m_displaced.clear();
    for (auto it = displaced.constBegin(); it != displaced.constEnd(); ++it)
    {
        m_retired << m_modifiers.take(it.key());
        if (it.value() != NULL)
            m_modifiers.insert(it.key(), it.value());
    }
    for (auto it = m_modifiers.begin(); it != m_modifiers.end(); )
    {
        if (!it.value()->isMissing())
        {
            ++it;
            continue;
        }
        m_retired << it.value();
        it = m_modifiers.erase(it);
    }
}

QDir QLCModifiersCache::systemTemplateDirectory()
{
    return QLCFile::systemDirectory(QString(MODIFIERSTEMPLATEDIR), QString(KExtModifierTemplate));
}

QDir QLCModifiersCache::userTemplateDirectory()
{
    return QLCFile::userDirectory(QString(USERMODIFIERSTEMPLATEDIR), QString(MODIFIERSTEMPLATEDIR),
                                  QStringList() << QString("*%1").arg(KExtModifierTemplate));
}

bool QLCModifiersCache::load(const QDir& dir, bool systemTemplates)
{
    qDebug() << Q_FUNC_INFO << dir.path();

    if (dir.exists() == false || dir.isReadable() == false)
        return false;

    ChannelModifier::Type type;
    if (systemTemplates ==true)
        type = ChannelModifier::SystemTemplate;
    else
        type = ChannelModifier::UserTemplate;

    /* Attempt to read all specified files from the given directory */
    QStringListIterator it(dir.entryList());
    while (it.hasNext() == true)
    {
        QString path(dir.absoluteFilePath(it.next()));
        if (QLCFile::isOnlineOnly(path))   // in cloud storage, not on this machine: do not wait for it
        {
            QLCFile::noteSkippedOnlineOnly(path);
            continue;
        }

        if (path.toLower().endsWith(KExtModifierTemplate) == true)
        {
            ChannelModifier* chMod = new ChannelModifier();
            Q_ASSERT(chMod != NULL);

            QFile::FileError error = chMod->loadXML(path, type);
            if (error == QFile::NoError)
            {
                /* Delete the modifier if it's a duplicate. */
                if (addModifier(chMod) == false)
                {
                    delete chMod;
                    chMod = NULL;
                }
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "Channel modifier template loading from"
                           << path << "failed:" << QLCFile::errorString(error);
                delete chMod;
                chMod = NULL;
            }
        }
        else
            qWarning() << Q_FUNC_INFO << "Unrecognized template extension:" << path;
    }

    return true;
}
