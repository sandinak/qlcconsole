/*
  Q Light Controller Plus - qlcconsole fork
  earliersaves.cpp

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

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTimeZone>
#include <QXmlStreamReader>

#include <algorithm>

#include "earliersaves.h"
#include "qlcfile.h"

/* "<show> 2027-01-09 21.14.05-0500[ (2)].qlcc": local time, to be read in a
   file window, with its offset, so a show saved in two time zones sorts. */
static const QString KStamp = QStringLiteral("yyyy-MM-dd HH.mm.ss");

namespace
{
struct Name
{
    QString stem, suffix;       // of the show
    QDateTime when;
    QDate day;
    int n = 1;
    bool isNull() const { return stem.isEmpty(); }
};

Name parsed(const QString &fileName)
{
    static const QRegularExpression re(QStringLiteral(
        "^(.+) (\\d{4}-\\d{2}-\\d{2} \\d{2}\\.\\d{2}\\.\\d{2})([+-])(\\d{2})(\\d{2})(?: \\((\\d+)\\))?\\.(qlcc|qxw)$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(fileName);
    Name name;
    if (!m.hasMatch())
        return name;
    const QDateTime clock = QDateTime::fromString(m.captured(2), KStamp);
    if (!clock.isValid())
        return name;
    const int offset = (m.captured(4).toInt() * 60 + m.captured(5).toInt()) * 60
                       * (m.captured(3) == QLatin1String("-") ? -1 : 1);
    name.stem = m.captured(1);
    name.when = QDateTime(clock.date(), clock.time(), QTimeZone::fromSecondsAheadOfUtc(offset)).toLocalTime();
    name.day = clock.date();
    name.n = m.captured(6).isEmpty() ? 1 : m.captured(6).toInt();
    name.suffix = m.captured(7);
    return name;
}

/* The name of the show a sync program made @a fileName the second version of;
   empty when it is none. Syncthing's, then Dropbox's and Nextcloud's. Others
   (Show 2.qlcc, Show (1).qlcc) may as well be a person's. */
QString savedApartFrom(const QString &fileName)
{
    static const QRegularExpression names[] = {
        QRegularExpression(QStringLiteral("^(.+)\\.sync-conflict-\\d{8}-\\d{6}(?:-[A-Z0-9]+)?(\\.(?:qlcc|qxw))$"),
                           QRegularExpression::CaseInsensitiveOption),
        QRegularExpression(QStringLiteral("^(.+) \\((?:[^()]* )?conflicted copy(?: [^()]*)?\\)(\\.(?:qlcc|qxw))$"),
                           QRegularExpression::CaseInsensitiveOption)
    };
    for (const QRegularExpression &re : names)
    {
        const QRegularExpressionMatch m = re.match(fileName);
        if (m.hasMatch())
            return m.captured(1) + m.captured(2);
    }
    return QString();
}

bool sameContents(const QString &a, const QString &b)
{
    return QFileInfo(a).size() == QFileInfo(b).size() && QLCFile::fingerprint(a) == QLCFile::fingerprint(b);
}

QString nameFor(const QFileInfo &show, const QDateTime &when, int n)
{
    const QDateTime local = when.toLocalTime();
    const int minutes = local.offsetFromUtc() / 60;
    return QStringLiteral("%1 %2%3%4%5%6.%7")
        .arg(show.completeBaseName(), local.toString(KStamp), minutes < 0 ? QStringLiteral("-") : QStringLiteral("+"))
        .arg(qAbs(minutes) / 60, 2, 10, QLatin1Char('0')).arg(qAbs(minutes) % 60, 2, 10, QLatin1Char('0'))
        .arg(n > 1 ? QStringLiteral(" (%1)").arg(n) : QString(), show.suffix());
}
}

QString EarlierSave::folderName()
{
    return QStringLiteral("Earlier Saves");
}

QString EarlierSave::folder(const QString &showFile)
{
    return QFileInfo(showFile).dir().absoluteFilePath(folderName());
}

QList<EarlierSave> EarlierSave::of(const QString &showFile)
{
    QList<EarlierSave> saves;
    if (showFile.isEmpty())
        return saves;
    const QFileInfo show(showFile);
    const QDir dir(folder(showFile));
    for (const QString &file : dir.entryList(QDir::Files | QDir::Hidden))
    {
        const Name name = parsed(file);
        // To the letter: "show" and "Show" can be two shows, and only its own are removed.
        if (name.isNull() || name.stem != show.completeBaseName() || name.suffix != show.suffix())
            continue;
        EarlierSave save;
        save.path = dir.absoluteFilePath(file);
        save.when = name.when;
        save.day = name.day;
        save.n = name.n;
        saves << save;
    }
    std::sort(saves.begin(), saves.end(), [](const EarlierSave &a, const EarlierSave &b) {
        return a.when != b.when ? a.when > b.when : a.n != b.n ? a.n > b.n : a.path < b.path;
    });
    return saves;
}

QList<EarlierSave> EarlierSave::savedApart(const QString &showFile)
{
    QList<EarlierSave> saves;
    if (showFile.isEmpty())
        return saves;
    const QFileInfo show(showFile);
    const QDir dir = show.dir();
    for (const QFileInfo &file : dir.entryInfoList(QDir::Files))
    {
        if (savedApartFrom(file.fileName()) != show.fileName())
            continue;
        EarlierSave save;
        save.path = dir.absoluteFilePath(file.fileName());
        // Its own date: a sync program keeps it, and the one in the name is when they met.
        save.when = QDateTime::fromSecsSinceEpoch(file.lastModified().toSecsSinceEpoch());
        save.day = save.when.date();
        save.apart = true;
        saves << save;
    }
    if (saves.isEmpty())
        return saves;
    // Made the show since, on any computer: nothing in it is missing any more.
    QStringList known(showFile);
    for (const EarlierSave &save : of(showFile))
        known << save.path;
    saves.removeIf([&known](const EarlierSave &save) {
        return std::any_of(known.cbegin(), known.cend(), [&save](const QString &path) {
            return sameContents(save.path, path); });
    });
    std::sort(saves.begin(), saves.end(), [](const EarlierSave &a, const EarlierSave &b) {
        return a.when != b.when ? a.when > b.when : a.path < b.path;
    });
    return saves;
}

QString EarlierSave::showOf(const QString &path)
{
    if (path.isEmpty())
        return QString();
    const QFileInfo file(path);
    const QString of = savedApartFrom(file.fileName());
    if (!of.isEmpty())
        return file.dir().exists(of) ? file.dir().absoluteFilePath(of) : QString();
    const Name name = parsed(file.fileName());
    const QFileInfo in(file.absolutePath());
    if (name.isNull() || in.fileName() != folderName())
        return QString();
    return in.dir().absoluteFilePath(name.stem + QLatin1Char('.') + name.suffix);
}

bool EarlierSave::keep(const QString &showFile, const QByteArray &contents, const QString &inUse, QString *why)
{
    const QFileInfo show(showFile);
    // A file of its own in that very folder has no folder in it.
    if (!show.exists() || QFileInfo(show.absolutePath()).fileName() == folderName())
        return true;
    QFile was(showFile);
    if (!was.open(QIODevice::ReadOnly))
    {
        if (why != nullptr)
            *why = was.errorString();
        return false;
    }
    const QByteArray old = was.readAll();
    was.close();
    if (old.isEmpty() || old == contents)
        return true;

    // To the second, as in the name: no file system rounds it otherwise.
    const QDateTime when = QDateTime::fromSecsSinceEpoch(show.lastModified().toSecsSinceEpoch());
    // Opened under a name that is no show's (Show.qlcc.autosave-…): it would never be found again.
    if (parsed(nameFor(show, when, 1)).isNull())
        return true;
    const QDir dir(folder(showFile));
    QString path;
    int n = 1;
    for (const EarlierSave &save : of(showFile))
    {
        if (save.when != when)
            continue;
        // There already: a synced folder brought it, or this save's last try did.
        if (QLCFile::fingerprint(save.path) == QLCFile::fingerprintOf(old))
            return true;
        n = qMax(n, save.n + 1);
    }
    do
        path = dir.absoluteFilePath(nameFor(show, when, n++));
    while (QFile::exists(path));

    if (!QDir().mkpath(dir.absolutePath()))
    {
        if (why != nullptr)
            *why = tr("The folder %1 can't be made.").arg(QDir::toNativeSeparators(dir.absolutePath()));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(old) != old.size() || !file.flush())
    {
        if (why != nullptr)
            *why = file.errorString();
        return false;
    }
    // The save's own date: the same file on every computer, and nothing for a sync to send twice.
    file.setFileTime(when, QFileDevice::FileModificationTime);
    if (!file.commit())
    {
        if (why != nullptr)
            *why = file.errorString();
        return false;
    }

    for (const EarlierSave &save : tooMany(of(showFile)))
    {
        // Not the one just put there, whatever its date, nor the one about to be opened.
        if (save.path == path || (!inUse.isEmpty() && QFileInfo(save.path) == QFileInfo(inUse)))
            continue;
        if (!QFile::remove(save.path))
            qWarning() << "[Earlier saves] Could not remove" << save.path;
    }
    return true;
}

QList<EarlierSave> EarlierSave::tooMany(const QList<EarlierSave> &saves)
{
    QList<EarlierSave> out;
    QSet<QDate> days;
    for (int i = 0; i < saves.count(); ++i)
    {
        const EarlierSave &save = saves.at(i);
        // Newest first: the first one of a day is that day's last.
        const bool lastOfDay = !days.contains(save.day) && days.count() < KeptDays;
        if (lastOfDay)
            days.insert(save.day);
        if (i >= Kept && !lastOfDay)
            out << save;
    }
    return out;
}

QString EarlierSave::label(const QDateTime &when, const QDateTime &now, bool seconds)
{
    const QLocale locale;
    const QDateTime at = when.toLocalTime();
    QString clock = locale.timeFormat(QLocale::ShortFormat);
    const QString minutes(2, QLatin1Char('m'));
    if (seconds && !clock.contains(QLatin1String("ss")))
        clock.replace(minutes, minutes + QLatin1String(":ss"));
    const QString time = locale.toString(at.time(), clock);
    const qint64 days = at.date().daysTo(now.toLocalTime().date());
    if (days == 0)
        return tr("Today %1").arg(time);
    if (days == 1)
        return tr("Yesterday %1").arg(time);
    const QString day = days > 1 && days < 7 ? locale.standaloneDayName(at.date().dayOfWeek())
                                             : locale.toString(at.date(), QLocale::ShortFormat);
    return QStringLiteral("%1 %2").arg(day, time);
}

int EarlierSave::cueCount(const QString &path)
{
    // Asked each time the menu opens, of files that never change.
    struct Known { QDateTime when; qint64 size; int cues; };
    static QHash<QString, Known> s_known;
    const QFileInfo info(path);
    const auto known = s_known.constFind(path);
    if (known != s_known.constEnd() && known->when == info.lastModified() && known->size == info.size())
        return known->cues;

    QFile file(path);
    if (QLCFile::isOnlineOnly(path) || !file.open(QIODevice::ReadOnly))
        return -1;
    const QByteArray all = file.readAll();
    int cues = -1;
    // Only that part of it is read as XML: a show is a megabyte or two.
    const qsizetype from = all.indexOf("<ShowTree");
    const qsizetype to = from < 0 ? -1 : all.indexOf("</ShowTree>", from);
    if (to > from)
    {
        QXmlStreamReader xml(all.mid(from, to - from + qsizetype(qstrlen("</ShowTree>"))));
        QStringList in;
        cues = 0;
        while (!xml.atEnd())
        {
            const QXmlStreamReader::TokenType token = xml.readNext();
            if (token == QXmlStreamReader::StartElement)
            {
                if (xml.name() == QLatin1String("Cue") && !in.isEmpty() && in.last() == QLatin1String("CueList"))
                    ++cues;
                in << xml.name().toString();
            }
            else if (token == QXmlStreamReader::EndElement)
                in.removeLast();
        }
        if (xml.hasError())
            cues = -1;
    }
    s_known.insert(path, { info.lastModified(), info.size(), cues });
    return cues;
}
