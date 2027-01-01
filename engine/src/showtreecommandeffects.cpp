/*
  qlcconsole
  showtreecommandeffects.cpp

  The Show Tree command line: the effects of the library by their names, so
  that one can be typed before the show has used it.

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

#include "showtreecommand.h"

#include "doc.h"
#include "effectpresetcache.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "qlcpalette.h"
#include "showtreecontroller.h"

using namespace ShowTree;

/* As the effect browser lists them: the effects and their presets, never a
   hidden one or a test pattern. */
QStringList ShowTreeCommand::libraryEffectNames() const
{
    QStringList out;
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (runner == nullptr)
        return out;
    const EffectScriptCache *scripts = runner->cache();
    for (const QString &name : scripts->scriptNames())
    {
        const EffectScriptCache::ScriptMeta meta = scripts->scriptMeta(name);
        if (!meta.hidden && !EffectScriptCache::isTestEffect(meta) && !out.contains(name, Qt::CaseInsensitive))
            out << name;
    }
    for (const EffectPresetCache::Preset &pr : runner->presetCache()->presets())
        if (pr.isValid() && !pr.hidden && !scripts->scriptPath(pr.script).isEmpty()
            && !out.contains(pr.name, Qt::CaseInsensitive))
            out << pr.name;
    return out;
}

QStringList ShowTreeCommand::effectNames() const
{
    // The show's own first: a name both have is the show's.
    QStringList out = paletteNames(KeyEffectPrefix);
    for (const QString &name : libraryEffectNames())
        if (!out.contains(name, Qt::CaseInsensitive))
            out << name;
    return out;
}

bool ShowTreeCommand::setLibraryEffect(QLCPalette *p, const QString &name) const
{
    if (p == nullptr || !libraryEffectNames().contains(name, Qt::CaseInsensitive))
        return false;
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    const EffectScriptCache *scripts = runner->cache();
    for (const QString &script : scripts->scriptNames())
        if (script.compare(name, Qt::CaseInsensitive) == 0)
        {
            p->setScriptPath(scripts->scriptPath(script));
            return true;
        }
    for (const EffectPresetCache::Preset &pr : runner->presetCache()->presets())
        if (pr.name.compare(name, Qt::CaseInsensitive) == 0)
        {
            p->setScriptPath(scripts->scriptPath(pr.script));
            p->setEffectPreset(pr.name);
            for (auto it = pr.params.constBegin(); it != pr.params.constEnd(); ++it)
                p->setEffectParamValue(it.key(), it.value());
            for (auto it = pr.strings.constBegin(); it != pr.strings.constEnd(); ++it)
                p->setEffectStringParam(it.key(), it.value());
            return true;
        }
    return false;
}

quint32 ShowTreeCommand::effectFromLibrary(const QString &name)
{
    const quint32 id = m_st->createNamedPalette(QLCPalette::Effect, QVariantList());
    QLCPalette *p = m_doc->palette(id);
    if (!setLibraryEffect(p, name))
        return QLCPalette::invalidId();
    // Its kind (what it changes) is known now, and with it the look's key.
    p->setName(name);
    return id;
}
