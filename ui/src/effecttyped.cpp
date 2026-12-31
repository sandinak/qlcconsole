/*
  Q Light Controller Plus
  effecttyped.cpp

  Copyright (C) Branson Matheson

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

#include <QRegularExpression>
#include <cmath>

#include "effectscriptrunner.h"
#include "measurementunits.h"
#include "effectrunsmenu.h"
#include "effectorigin.h"
#include "effecttyped.h"
#include "effectrows.h"
#include "effectruns.h"
#include "paletteops.h"
#include "qlcpalette.h"
#include "doc.h"

using namespace ShowTree;

/** What the rows show and a line can set: numbers, switches and lists (not a
 *  drawn path, a picture or words). */
static bool canType(const EffectScript::ParamDef &def)
{
    // Every row with a value; many scripts say of a number that it is a "float".
    return def.type != QLatin1String("path") && def.type != QLatin1String("text") && def.type != QLatin1String("image")
           && !def.name.startsWith(QLatin1String("__"));
}

/** The words a "(0=fwd, 1=rev)" switch spells out, by value. */
static QMap<int, QString> switchWords(const EffectScript::ParamDef &def)
{
    static const QRegularExpression pair(QStringLiteral("(-?\\d+)\\s*=\\s*([A-Za-z][\\w-]*)"));
    QMap<int, QString> out;
    QRegularExpressionMatchIterator it = pair.globalMatch(def.description);
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        out.insert(m.captured(1).toInt(), m.captured(2));
    }
    return out;
}

static QString runsWord()
{
    return QStringLiteral("runs");
}

static QString speedWord()
{
    return QStringLiteral("speed");
}

/** How fast effect @a p goes, whatever its row calls it ("Cycles per second",
 *  "Flicker rate"): what its script names speed, else the rate of its cycle.
 *  False: it has none, or a row of it reads Speed. */
static bool speedOf(const QLCPalette *p, EffectScript::ParamDef *def)
{
    const QString cycle = EffectOrigin::scriptCycleParam(p->scriptPath());
    int best = 0;
    for (const EffectScript::ParamDef &pd : EffectOrigin::scriptParams(p->scriptPath()))
    {
        if (!canType(pd))
            continue;
        if (EffectRows::paramLabel(pd).compare(speedWord(), Qt::CaseInsensitive) == 0)
            return false;
        const int good = pd.name == speedWord() ? 3 : pd.name == cycle ? 2 : pd.name == QLatin1String("rate") ? 1 : 0;
        if (good > best)
        {
            best = good;
            *def = pd;
        }
    }
    return best > 0;
}

bool EffectTyped::find(const QLCPalette *p, const QString &name, EffectScript::ParamDef *def)
{
    if (p == nullptr || p->type() != QLCPalette::Effect)
        return false;
    for (const EffectScript::ParamDef &pd : EffectOrigin::scriptParams(p->scriptPath()))
        if (canType(pd) && EffectRows::paramLabel(pd).compare(name, Qt::CaseInsensitive) == 0)
        {
            *def = pd;
            return true;
        }
    return name.compare(speedWord(), Qt::CaseInsensitive) == 0 && speedOf(p, def);
}

QString EffectTyped::read(const QLCPalette *p, const EffectScript::ParamDef &def, const QString &text,
                          double *value, bool *clear)
{
    const QString label = EffectRows::paramLabel(def);
    const QString t = text.trimmed();
    *clear = t.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0;
    if (*clear)
        return QString();
    if (t.isEmpty())
        return def.enumValues.isEmpty()
                   ? tr("%1 what? From %2 to %3.").arg(label, EffectRows::valueText(def, def.min),
                                                       EffectRows::valueText(def, def.max))
                   : tr("%1 what? One of: %2.").arg(label, def.enumValues.join(QStringLiteral(", ")));
    for (int i = 0; i < def.enumValues.count(); ++i)
        if (def.enumValues.at(i).compare(t, Qt::CaseInsensitive) == 0)
        {
            *value = i;
            return QString();
        }
    if (!def.enumValues.isEmpty())
        return tr("%1 is one of: %2 (not “%3”).").arg(label, def.enumValues.join(QStringLiteral(", ")), t);
    const QMap<int, QString> words = switchWords(def);
    for (auto it = words.constBegin(); it != words.constEnd(); ++it)
        if (it.value().compare(t, Qt::CaseInsensitive) == 0)
        {
            *value = it.key();
            return QString();
        }

    bool ok = false;
    static const QRegularExpression every(QStringLiteral("^(\\d+(?:\\.\\d+)?)\\s*s$"), QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch seconds = every.match(t);
    if (def.unit == QLatin1String("cm"))        // units-ok: the script parameter's unit key; read through MeasurementUnits
        *value = MeasurementUnits::parseLength(t, MeasurementUnits::preferredLength(), &ok) / 10.0;
    else if (def.unit == QLatin1String("cm/s")) // units-ok: the script parameter's unit key; read through MeasurementUnits
        *value = MeasurementUnits::parseSpeed(t, MeasurementUnits::preferredLength(), &ok) * 100.0;
    else if (seconds.hasMatch() && EffectOrigin::scriptCycleParam(p->scriptPath()) == def.name)
    {
        // One cycle in that many seconds: its rate, as the Length box sets it.
        const double s = seconds.captured(1).toDouble();
        const double own = p->effectParamValues().value(QStringLiteral("__ownRate"), 1.0);
        ok = s > 0.0;
        *value = ok ? 1.0 / (s * qMax(0.0001, own)) : 0.0;
    }
    else
    {
        QString bare = t;
        if (bare.endsWith(QLatin1Char('%')) || bare.endsWith(QChar(0x00B0)))
            bare.chop(1);
        else if (def.unit == QLatin1String("s") && seconds.hasMatch())      // "1.1 s", as it is shown
            bare = seconds.captured(1);
        *value = bare.toDouble(&ok);
    }
    if (!ok || std::isnan(*value) || (def.max > def.min && (*value < double(def.min) - 1e-6 || *value > double(def.max) + 1e-6)))
        return tr("%1 is from %2 to %3 (not “%4”).").arg(label, EffectRows::valueText(def, def.min),
                                                         EffectRows::valueText(def, def.max), t);
    return QString();
}

ShowTreeCommand::EffectSettings EffectTyped::settings(Doc *doc)
{
    ShowTreeCommand::EffectSettings s;
    s.names = [doc](quint32 palette) {
        QStringList out;
        const QLCPalette *p = doc->palette(palette);
        if (p == nullptr || p->type() != QLCPalette::Effect)
            return out;
        for (const EffectScript::ParamDef &pd : EffectOrigin::scriptParams(p->scriptPath()))
            if (canType(pd))
                out << EffectRows::paramLabel(pd);
        if (EffectScript::ParamDef speed; speedOf(p, &speed))
            out << speedWord();
        out << runsWord();
        return out;
    };
    s.values = [doc](quint32 palette, const QString &name) {
        if (name == runsWord())
            return QStringList({ "loop", "once" });
        EffectScript::ParamDef def;
        if (!find(doc->palette(palette), name, &def))
            return QStringList();
        return def.enumValues.isEmpty() ? QStringList(switchWords(def).values()) : def.enumValues;
    };
    s.typed = [doc](quint32 was, quint32 now) {
        const QLCPalette *a = doc->palette(was), *b = doc->palette(now);
        if (a == nullptr || b == nullptr || a->type() != QLCPalette::Effect || b->type() != QLCPalette::Effect
            || a->scriptPath() != b->scriptPath())
            return QString();
        const QMap<QString, double> have = a->effectParamValues(), set = b->effectParamValues();
        QStringList out;
        QSet<QString> known;
        for (const EffectScript::ParamDef &pd : EffectOrigin::scriptParams(b->scriptPath()))
        {
            known.insert(pd.name);
            if (have.contains(pd.name) == set.contains(pd.name) && qFuzzyCompare(1.0 + have.value(pd.name), 1.0 + set.value(pd.name)))
                continue;
            if (!canType(pd))
                return QString();
            const QString label = EffectRows::paramLabel(pd).toLower();
            if (!set.contains(pd.name))
            {
                out << label + QStringLiteral(" default");
                continue;
            }
            // As its row reads, where that is the whole of it.
            const double v = set.value(pd.name);
            QString said;
            QString shown = EffectRows::valueText(pd, v);
            if (pd.unit == QLatin1String("s"))
                shown.remove(QLatin1Char(' '));     // 1.1s: no quotes to type
            for (const QString &way : { shown, QString::number(v, 'g', 6) })
            {
                double back = 0.0;
                bool clear = false;
                if (said.isEmpty() && read(b, pd, way, &back, &clear).isEmpty() && !clear && qAbs(back - v) < 1e-4)
                    said = way.contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\"").arg(way) : way;
            }
            if (said.isEmpty())
                return QString();
            out << label + QLatin1Char(' ') + said;
        }
        // Something else of it too (a drawn path, a picture).
        for (const QMap<QString, double> &values : { have, set })
            for (auto it = values.constBegin(); it != values.constEnd(); ++it)
                if (!known.contains(it.key()) && have.value(it.key()) != set.value(it.key()))
                    return QString();
        return out.join(QLatin1Char(' '));
    };
    s.source = [doc](quint32 palette) {
        const quint32 from = EffectRows::forkSource(doc, doc->palette(palette));
        return from == QLCPalette::invalidId() ? palette : from;
    };
    s.set = [doc](quint32 cue, quint32 layer, const QString &key, const QString &name, const QString &value,
                  QSet<quint32> *made, QString *said) -> QString {
        const QLCPalette *before = EffectRows::playing(doc, cue, layer, Target(), key);
        EffectScript::ParamDef def;
        if (name == runsWord())
            return tr("How often it runs is the effect's, wherever it plays: palette <effect> runs %1.").arg(value);
        if (!find(before, name, &def))
            return tr("No effect with “%1” plays there.").arg(name);
        double v = 0.0;
        bool clear = false;
        const QString why = read(before, def, value, &v, &clear);
        if (!why.isEmpty())
            return why;
        const quint32 was = before->id();
        if (made->contains(was))
        {
            // The line's second setting: on the copy its first one made, in
            // the same undo step.
            QLCPalette *own = doc->palette(was);
            if (clear)
                own->removeEffectParamValue(def.name);
            else
                own->setEffectParamValue(def.name, v);
            if (doc->effectScriptRunner() != nullptr)
                doc->effectScriptRunner()->updateEffectParams(was);
        }
        else
        {
            // Unchanged is not a mistake: it is what was asked for.
            EffectRows::setParam(doc, cue, layer, Target(), key, def.name, v, clear, EffectRows::ThisCue,
                                 QStringLiteral("typed:%1").arg(was));
            const QLCPalette *now = EffectRows::playing(doc, cue, layer, Target(), key);
            if (now != nullptr && now->id() != was)
                made->insert(now->id());
        }
        *said = clear ? tr("%1 default").arg(name) : QStringLiteral("%1 %2").arg(name, EffectRows::valueText(def, v));
        return QString();
    };
    s.setEverywhere = [doc](quint32 palette, const QString &name, const QString &value, QString *said) -> QString {
        QLCPalette *p = doc->palette(palette);
        if (name == runsWord())
        {
            bool ok = false;
            const int n = value.compare(QLatin1String("loop"), Qt::CaseInsensitive) == 0 ? 0
                          : value.compare(QLatin1String("once"), Qt::CaseInsensitive) == 0 ? 1 : value.toInt(&ok);
            if ((ok && n < 1) || n > EffectRuns::kMaxRuns
                || (!ok && value.compare(QLatin1String("loop"), Qt::CaseInsensitive) != 0
                    && value.compare(QLatin1String("once"), Qt::CaseInsensitive) != 0))
                return tr("runs loop | once | 2 … %1").arg(EffectRuns::kMaxRuns);
            EffectRunsMenu::apply(doc, { palette }, n);
            *said = n == 0 ? tr("loops") : n == 1 ? tr("runs once") : tr("runs %1 times").arg(n);
            return QString();
        }
        EffectScript::ParamDef def;
        if (!find(p, name, &def))
            return tr("No setting “%1”.").arg(name);
        double v = 0.0;
        bool clear = false;
        const QString why = read(p, def, value, &v, &clear);
        if (!why.isEmpty())
            return why;
        const QString param = def.name;
        doc->paletteOps()->effectParamStep(tr("%1 of %2").arg(EffectRows::paramLabel(def), p->name()), { palette },
                                           [doc, palette, param, v, clear]() {
            QLCPalette *pp = doc->palette(palette);
            if (clear)
                pp->removeEffectParamValue(param);
            else
                pp->setEffectParamValue(param, v);
            if (doc->effectScriptRunner() != nullptr)
                doc->effectScriptRunner()->updateEffectParams(palette);
        }, QStringLiteral("typed:%1").arg(palette));
        *said = clear ? tr("%1 default").arg(name) : QStringLiteral("%1 %2").arg(name, EffectRows::valueText(def, v));
        return QString();
    };
    return s;
}
