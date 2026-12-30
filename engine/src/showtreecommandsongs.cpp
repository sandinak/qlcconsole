/*
  Q Light Controller Plus
  showtreecommandsongs.cpp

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

/* A whole song (a section of a cue list) as one thing: ⌘V and ⌘D of its row,
   and Delete on it -- `delete song 3` and the tree's ⌫ ask the same. */

#include <QCoreApplication>

#include "showtreecommand.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

/** "1 cue", "4 cues" */
static QString counted(int n, const QString &one, const QString &many)
{
    return n == 1 ? one : many.arg(n);
}

/****************************************************************************
 * Songs on the clipboard: ⌘V, ⌘D
 ****************************************************************************/

QStringList ShowTreeCommand::pasteSongs(const QList<QPair<quint32, QString>> &songs, quint32 listId, QString *said)
{
    QStringList made, words;
    QString why;
    const bool several = songs.count() > 1;
    if (several)
        m_st->beginBatch(tr("Copy songs"));
    for (const QPair<quint32, QString> &from : songs)
    {
        Onto o;
        o.kind = Onto::Songs;
        o.list = from.first;
        o.onto = listId;
        o.over.first = -1;
        bool there = false;
        for (const Section &s : m_st->sections(o.list))
            if (sectionId(s) == from.second)
            {
                o.song = s;
                there = true;
            }
        if (!there)
        {
            why = tr("The song that was copied isn't in the show any more.");
            continue;
        }
        // Its name, unless a song there has it: two of a name are told apart.
        QStringList taken;
        for (const Section &s : m_st->sections(listId))
            taken << s.name;
        o.name = o.song.name;
        for (int k = 1; !o.name.isEmpty() && taken.contains(o.name); ++k)
            o.name = (k == 1 ? QCoreApplication::translate("ShowTreeController", "%1 (copy)").arg(o.song.name)
                             : QCoreApplication::translate("ShowTreeController", "%1 (copy %2)").arg(o.song.name).arg(k));
        Result r;
        Context at;
        const QString failed = ontoDo(o, &r, &at);
        Section now;
        if (!failed.isEmpty() || !m_st->sectionOfCue(at.cue, &now))
        {
            why = failed;
            continue;
        }
        made << sectionId(now);
        words << r.message;
    }
    if (several)
        m_st->endBatch(!made.isEmpty());
    if (made.count() < songs.count() && !why.isEmpty())
        words << why;
    if (said != nullptr)
    {
        *said = words.join(QStringLiteral("; "));
        if (!said->isEmpty())
            (*said)[0] = said->at(0).toUpper();
    }
    return made;
}

/****************************************************************************
 * Delete a song
 ****************************************************************************/

/** "song 3 “Everybody Scream”"; a song of free numbers has no number. */
static QString songWords(const Section &song)
{
    if (song.key.isEmpty())
        return song.name.isEmpty() ? tr("the song") : tr("the song “%1”").arg(song.name);
    return song.name.isEmpty() ? tr("song %1").arg(song.key) : tr("song %1 “%2”").arg(song.key, song.name);
}

QString ShowTreeCommand::songsQuestion(quint32 listId, const QList<Section> &songs, QString *details) const
{
    const CueList *l = m_st->cueList(listId);
    if (l == nullptr || songs.isEmpty())
        return QString();
    int cues = 0, subs = 0, hits = 0;
    QString running;
    for (const Section &s : songs)
    {
        hits += int(m_st->hitsAt(HitScope::Section, listId, sectionId(s)).count());
        for (int i = qMax(0, s.first); i <= s.last && i < l->cues.count(); ++i)
        {
            const quint32 id = l->cues.at(i).id;
            ++cues;
            hits += int(m_st->hitsAt(HitScope::Cue, id).count());
            if (const CueList *sl = m_st->cueList(m_st->subCueList(id)))
                for (const Cue &sub : sl->cues)
                {
                    ++subs;
                    hits += int(m_st->hitsAt(HitScope::Cue, sub.id).count());
                }
            if (m_st->runningCue(listId) == id)
                running = tr("%1 is on stage now.").arg(cueWords(id));
        }
    }
    QStringList more;
    if (!running.isEmpty())
        more << running;
    if (subs > 0)
        more << counted(subs, tr("1 sub-cue goes too."), tr("%1 sub-cues go too."));
    if (hits > 0)
        more << counted(hits, tr("Its hit stays in the show, under Hits."), tr("Its %1 hits stay in the show, under Hits."));
    if (details != nullptr)
        *details = more.join(QLatin1Char(' '));
    const QString many = counted(cues, tr("1 cue"), tr("%1 cues"));
    if (songs.count() == 1)
        return tr("Delete %1 and its %2?").arg(songWords(songs.first()), many);
    QStringList names;
    for (const Section &s : songs)
        names << sectionTitle(s);
    return tr("Delete %1 songs (%2) and their %3?").arg(songs.count()).arg(names.join(QStringLiteral(", ")), many);
}

/** What follows `delete` in @a line, without `song` and `anyway`. */
static QString songNamed(const QString &line, bool *says, bool *anyway)
{
    QStringList words = line.split(QLatin1Char(' '), Qt::SkipEmptyParts).mid(1);
    const QString first = words.value(0).toLower();
    *says = first == QLatin1String("song") || first == QLatin1String("section");
    if (*says)
        words.removeFirst();
    *anyway = !words.isEmpty() && words.last().compare(QLatin1String("anyway"), Qt::CaseInsensitive) == 0;
    if (*anyway)
        words.removeLast();
    return words.join(QLatin1Char(' '));
}

bool ShowTreeCommand::deletesSong(const QString &line, const Context &context) const
{
    bool says = false, anyway = false;
    const QString name = songNamed(line, &says, &anyway);
    return says || (name.isEmpty() && !context.section.isEmpty() && context.cue == invalidId()
                    && context.cues.isEmpty() && context.layers.isEmpty());
}

QString ShowTreeCommand::deleteSong(const QString &line, Context *ctx, Result *res, QString *error)
{
    bool says = false, anyway = false;
    QString name = songNamed(line, &says, &anyway);
    if (name.size() > 1 && name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"')))
        name = name.mid(1, name.size() - 2);
    const CueList *l = m_st->cueList(listOfNumbers(*ctx));
    if (l != nullptr && l->isSubCues())
        l = m_st->listOfCue(l->subOf);
    const QList<Section> songs = l == nullptr ? QList<Section>()
                                              : songsCalled(l->id, name.isEmpty() ? QString() : name, *ctx);
    if (songs.count() > 1)
        *error = tr("%1 songs are called “%2”: use the number, delete song %3.")
                     .arg(songs.count()).arg(name, songs.first().key);
    else if (songs.isEmpty())
        *error = name.isEmpty() ? tr("Select a song or a cue in it first (or: delete song <song>).")
                                : tr("There is no song %1 here.").arg(name);
    if (!error->isEmpty())
        return QString();

    const Section song = songs.first();
    const quint32 listId = l->id;
    QString more;
    QString question = songsQuestion(listId, songs, &more);
    if (!more.isEmpty())
        question += QLatin1Char(' ') + more;
    if (!anyway && question != m_answered)
        return question;
    m_st->allowOperateEdits();          // one question is enough

    // The selection goes to the next song, else the one before.
    const QList<Section> all = m_st->sections(listId);
    int at = 0;
    while (at < all.count() && all.at(at).first != song.first)
        ++at;
    const QString next = at + 1 < all.count() ? sectionId(all.at(at + 1)) : at > 0 ? sectionId(all.at(at - 1)) : QString();
    const QString cues = counted(song.last - song.first + 1, tr("1 cue"), tr("%1 cues"));
    if (!m_st->removeSong(listId, song))
    {
        *error = tr("Couldn't delete that.");
        return QString();
    }
    ctx->list = listId;
    ctx->section = next;
    ctx->cue = ctx->layer = invalidId();
    ctx->cues.clear();
    ctx->layers.clear();
    res->message = tr("deleted %1 and its %2").arg(songWords(song), cues);
    return QString();
}
