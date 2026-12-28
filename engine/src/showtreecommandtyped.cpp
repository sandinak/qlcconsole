/*
  Q Light Controller Plus
  showtreecommandtyped.cpp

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

/* The line that would have done it: what the tree shows after a menu, a key
   or a drag (UX-92). Each of these is empty where the line would not do just
   the same -- two groups of one name, a value with no name -- so what is
   shown can always be typed. */

#include <QCoreApplication>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fadeshape.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

QString ShowTreeCommand::typedName(const QString &name, const QStringList &known)
{
    if (name.isEmpty() || name.contains(QLatin1Char('"')) || name != name.simplified())
        return QString();
    bool quote = name.contains(QLatin1Char(',')) || name.contains(QLatin1Char('+'));
    // Read as something else first: a command's word, an attribute, a value.
    auto isWord = [](const QString &w) {
        static const QStringList others { "none", "off", "clear", "in", "to", "stage", "fixture", "thru", "delay", "save" };
        return word(w) != nullptr || !attributeKey(w).isEmpty() || others.contains(w);
    };
    quote = quote || isWord(name.section(QLatin1Char(' '), 0, 0).toLower());
    // Another name goes on from it with what may come next in a line: "US"
    // and "US Truss" with a Truss, "Cyc" and "Cyc colour" (not "Towers 1").
    for (const QString &n : known)
    {
        if (quote || !n.startsWith(name + QLatin1Char(' '), Qt::CaseInsensitive))
            continue;
        const QString next = n.mid(name.length() + 1).section(QLatin1Char(' '), 0, 0);
        quote = isWord(next.toLower()) || std::any_of(known.begin(), known.end(), [&next](const QString &k) {
            return k.section(QLatin1Char(' '), 0, 0).compare(next, Qt::CaseInsensitive) == 0;
        });
    }
    return quote ? QStringLiteral("\"%1\"").arg(name) : name;
}

QString ShowTreeCommand::typedTarget(const Target &target) const
{
    if (target.isEmpty() || target.isOpaque())
        return QString();
    const QStringList known = targetNames();
    const QHash<QString, quint32> stages = stageGroups();
    auto sameName = [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) == 0; };
    auto groupNamed = [&](const QString &name) -> quint32 {
        for (const FixtureGroup *g : m_doc->fixtureGroups())
            if (sameName(g->name(), name))
                return g->id();
        return FixtureGroup::invalidId();
    };
    QStringList parts;
    for (quint32 id : target.groups)
    {
        const FixtureGroup *g = m_doc->fixtureGroup(id);
        if (g == nullptr)
            return QString();
        QString name = g->name();
        if (groupNamed(name) != id)
        {
            // Another group has the name: by its folder, where that tells them apart.
            const QString path = g->path().isEmpty() ? QString() : g->path() + QLatin1Char('/') + name;
            int same = 0;
            for (const FixtureGroup *other : m_doc->fixtureGroups())
                same += sameName(other->path() + QLatin1Char('/') + other->name(), path) ? 1 : 0;
            if (path.isEmpty() || same != 1 || !known.contains(path, Qt::CaseInsensitive))
                return QString();
            name = path;
        }
        QString text = typedName(name, known);
        if (text.isEmpty())
            return QString();
        if (stages.contains(name.trimmed().toLower()))
            text.prepend(QStringLiteral("fixture "));
        parts << text;
    }
    for (quint32 id : target.sets)
    {
        const GroupSet *gs = m_st->groupSet(id);
        if (gs == nullptr || groupNamed(gs->name) != FixtureGroup::invalidId()
            || (gs->stage != 0 && stages.value(gs->name.trimmed().toLower()) != gs->stage))
            return QString();
        for (const GroupSet &other : m_st->groupSets())
            if (other.id != id && sameName(other.name, gs->name))
                return QString();
        const QString text = typedName(gs->name, known);
        if (text.isEmpty())
            return QString();
        parts << (gs->stage != 0 ? QStringLiteral("stage ") + text : text);
    }
    for (quint32 id : target.fixtures)
    {
        const Fixture *f = m_doc->fixture(id);
        if (f == nullptr || groupNamed(f->name()) != FixtureGroup::invalidId()
            || setNames().contains(f->name(), Qt::CaseInsensitive) || stages.contains(f->name().trimmed().toLower()))
            return QString();
        for (const Fixture *other : m_doc->fixtures())
            if (other->id() != id && sameName(other->name(), f->name()))
                return QString();
        const QString text = typedName(f->name(), known);
        if (text.isEmpty())
            return QString();
        parts << text;
    }
    return parts.join(QLatin1Char(' '));
}

/** "colour Blue": the attribute's word and the palette's name. */
QString ShowTreeCommand::typedPalette(quint32 paletteId) const
{
    const QLCPalette *p = m_doc->palette(paletteId);
    if (p == nullptr)
        return QString();
    const QString key = m_st->keyForPalette(paletteId);
    // A value of the cue's own: the value itself, which plays the same.
    if (m_st->isInlinePalette(paletteId))
        return typedValue(p, key);
    const QString group = isEffectKey(key) ? KeyEffectPrefix : key;
    for (const QLCPalette *other : m_doc->palettes())
    {
        const QString k = m_st->keyForPalette(other->id());
        if (other->id() != paletteId && other->name().compare(p->name(), Qt::CaseInsensitive) == 0
            && (k == key || (isEffectKey(k) && isEffectKey(key))) && !m_st->isInlinePalette(other->id()))
            return typedValue(p, key);
    }
    const QString word = typedAttribute(key), name = typedName(p->name(), paletteNames(group));
    return word.isEmpty() || name.isEmpty() ? QString() : word + QLatin1Char(' ') + name;
}

QString ShowTreeCommand::typedValue(const QLCPalette *palette, const QString &key)
{
    if (palette->values().count() != 1)
        return QString();
    if (key == KeyDimmer)
    {
        const int level = palette->values().first().toInt(), percent = qRound(level * 100.0 / 255.0);
        return qRound(percent * 255.0 / 100.0) == level ? QStringLiteral("dimmer %1").arg(percent) : QString();
    }
    if (key == KeyColour)
    {
        QColor rgb, wauv;
        const QString value = palette->values().first().toString();
        QLCPalette::stringToColor(value, rgb, wauv);
        return rgb.isValid() && value == QLCPalette::colorToString(QColor(rgb.name()), QColor(Qt::black))
                   ? QStringLiteral("colour ") + rgb.name() : QString();
    }
    return QString();
}

QString ShowTreeCommand::typedAttribute(const QString &key)
{
    if (isEffectKey(key) || key == KeyEffectPrefix)
        return QStringLiteral("effect");
    for (const char *word : { "colour", "dimmer", "position", "spread", "group", "cross", "formation", "gobo", "zoom",
                              "beam", "shutter" })
        if (attributeKey(QString::fromLatin1(word)) == key)
            return QString::fromLatin1(word);
    return QString();
}

QString ShowTreeCommand::typedTiming(const Look &look)
{
    auto seconds = [](int ms) { return QString::number(ms / 1000.0, 'g', 6); };
    auto one = [&](int ms) {
        return ms == Look::FadeFollowCue ? QStringLiteral("cue") : ms == Look::FadeSnap ? QStringLiteral("atonce") : seconds(ms);
    };
    QStringList out;
    if (look.fadeIn == look.fadeOut)
        out << QStringLiteral("fade ") + one(look.fadeIn);
    else if (look.fadeIn >= 0 && look.fadeOut >= 0)
        out << QStringLiteral("fade in %1 out %2").arg(seconds(look.fadeIn), seconds(look.fadeOut));
    else
        return QString();
    if (look.delay != 0)
        out << QStringLiteral("delay ") + seconds(int(look.delay));
    if (look.fadeShape != FadeShape::Inherit)
        out << QStringLiteral("curve ") + typedCurve(look.fadeShape);
    return out.join(QLatin1Char(' '));
}

QString ShowTreeCommand::typedTiming(const Look &now, const Look &was)
{
    QStringList out;
    if (now.fadeIn != was.fadeIn || now.fadeOut != was.fadeOut)
    {
        Look fade;
        fade.fadeIn = now.fadeIn;
        fade.fadeOut = now.fadeOut;
        const QString text = typedTiming(fade);
        if (text.isEmpty())
            return QString();
        out << text;
    }
    if (now.delay != was.delay)
        out << QStringLiteral("delay ") + QString::number(now.delay / 1000.0, 'g', 6);
    if (now.fadeShape != was.fadeShape)
        out << QStringLiteral("curve ")
                   + (now.fadeShape == FadeShape::Inherit ? QStringLiteral("cue") : typedCurve(now.fadeShape));
    return out.join(QLatin1Char(' '));
}

QString ShowTreeCommand::typedCurve(int shape)
{
    for (const char *word : { "straight", "smooth", "easein", "easeout", "cue" })
        if (curveShape(QString::fromLatin1(word), true) == shape)
            return QString::fromLatin1(word);
    return QString();
}

QString ShowTreeCommand::typedLook(const Look &look) const
{
    const QString word = typedAttribute(look.key);
    if (word.isEmpty())
        return QString();
    const bool line = isLineParamKey(look.key);
    if (look.none || (look.palettes.isEmpty() && look.value.isEmpty()))
    {
        // `effect none` is every effect there, not one of them.
        if (isEffectKey(look.key))
            return QString();
        return word + (look.none ? QStringLiteral(" none") : QStringLiteral(" clear"));
    }
    if (line)
        return word + QLatin1Char(' ') + look.value;
    if (look.palettes.count() != 1)
        return QString();                   // colours 1, 2 and 3 together: no word for it
    QString out = typedPalette(look.palettes.first());
    for (quint32 own : look.own)
    {
        const QString more = typedPalette(own);
        if (out.isEmpty() || more.isEmpty())
            return QString();
        out += QLatin1Char(' ') + more;
    }
    if (!out.isEmpty() && look.hasOwnTiming())
    {
        const QString timing = typedTiming(look);
        if (timing.isEmpty())
            return QString();
        out += QLatin1Char(' ') + timing;
    }
    return out;
}

QString ShowTreeCommand::typedCues(const QList<quint32> &cues) const
{
    // Only cues a line can name together: of one list (its sub-cues too), or hits.
    if (cues.isEmpty())
        return QString();
    const CueList *first = m_st->listOfCue(cues.first());
    if (first == nullptr)
        return QString();
    Context ctx;
    ctx.list = first->id;
    ctx.cue = cues.first();
    const QString text = cueRunText(cues);
    QList<quint32> read;
    if (!cueRange(QString(), text, first, ctx, &read).isEmpty()
        || QSet<quint32>(read.begin(), read.end()) != QSet<quint32>(cues.begin(), cues.end()))
        return QString();
    return text;
}
