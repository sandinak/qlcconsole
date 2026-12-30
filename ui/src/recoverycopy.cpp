/*
  Q Light Controller Plus - qlcconsole fork
  recoverycopy.cpp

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

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSysInfo>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>

#include "qlcfile.h"
#include "recoverycopy.h"

// A recovery copy's root only (App::saveXML() doesn't write them).
#define KXMLAutosaveOf QStringLiteral("AutosaveOf")     // the show it was made from
#define KXMLAutosaveBy QStringLiteral("AutosaveBy")     // <computer id>-<run>
#define KXMLAutosaveOn QStringLiteral("AutosaveOn")     // the computer's name

static const QLatin1String KAutosave(".autosave");

/* A Mac's and a PC's disk take Show.qlcc and show.qlcc for one file. */
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
static const Qt::CaseSensitivity KFileCase = Qt::CaseInsensitive;
#else
static const Qt::CaseSensitivity KFileCase = Qt::CaseSensitive;
#endif

QString RecoveryCopy::thisComputer()
{
    const QString other = qEnvironmentVariable("QLC_COMPUTER_NAME");
    return other.isEmpty() ? QSysInfo::machineHostName().section(QLatin1Char('.'), 0, 0) : other;
}

QByteArray RecoveryCopy::thisComputerId()
{
    // Hashed: the serial number itself has no business in a show's folder.
    const auto idOf = [](const QByteArray &what) {
        return QCryptographicHash::hash("qlcconsole " + what, QCryptographicHash::Sha256).toHex().left(12);
    };
    if (qEnvironmentVariableIsSet("QLC_COMPUTER_NAME"))
        return idOf(qgetenv("QLC_COMPUTER_NAME"));
    static const QByteArray id = [&idOf]() {
        const QByteArray machine = QSysInfo::machineUniqueId();
        return idOf(machine.isEmpty() ? QSysInfo::machineHostName().toUtf8() : machine);
    }();
    return id;
}

QString RecoveryCopy::fileName(const QString &showFile, int n)
{
    QString computer;
    for (const QChar c : thisComputer().left(40))
    {
        const bool plain = (c >= QLatin1Char('a') && c <= QLatin1Char('z'))
                           || (c >= QLatin1Char('A') && c <= QLatin1Char('Z'))
                           || (c >= QLatin1Char('0') && c <= QLatin1Char('9')) || c == QLatin1Char('_');
        computer += plain ? c : QLatin1Char('-');
    }
    if (computer.count(QLatin1Char('-')) == computer.size())
        computer = QString::fromLatin1(thisComputerId());       // no name, or none a file can have
    if (n > 1)
        computer += QStringLiteral("-%1").arg(n);
    return showFile + QLatin1Char('.') + computer + KAutosave;
}

QString RecoveryCopy::keptName(const QString &showFile, const QDateTime &when)
{
    const QString base = showFile + KAutosave + QLatin1Char('-')
                         + when.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString name = base;
    for (int n = 2; QFile::exists(name); ++n)
        name = QStringLiteral("%1-%2").arg(base).arg(n);
    return name;
}

void RecoveryCopy::writeMarks(QXmlStreamWriter &xml, const QByteArray &base, const QByteArray &run)
{
    if (!base.isEmpty())
        xml.writeAttribute(KXMLAutosaveOf, QString::fromLatin1(base));
    xml.writeAttribute(KXMLAutosaveBy, QString::fromLatin1(thisComputerId() + '-' + run));
    xml.writeAttribute(KXMLAutosaveOn, thisComputer());
}

RecoveryCopy RecoveryCopy::read(const QString &path)
{
    RecoveryCopy copy;
    const QFileInfo info(path);
    if (!info.isFile())
        return copy;
    copy.path = path;
    copy.when = info.lastModified();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return copy;
    QXmlStreamReader xml(&file);
    if (!xml.readNextStartElement())
        return copy;
    const QXmlStreamAttributes attrs = xml.attributes();
    copy.base = attrs.value(KXMLAutosaveOf).toLatin1();
    const QByteArray by = attrs.value(KXMLAutosaveBy).toLatin1();
    const qsizetype dash = by.indexOf('-');
    if (dash > 0)
    {
        copy.computerId = by.left(dash);
        copy.run = by.mid(dash + 1);
        copy.computer = attrs.value(KXMLAutosaveOn).toString();
        if (copy.computer.isEmpty())
            copy.computer = QObject::tr("another computer");
    }
    return copy;
}

/* Whether @a file is a recovery copy of the show named @a show */
static bool isCopyOf(const QString &show, const QString &file)
{
    if (!file.startsWith(show, KFileCase) || !file.endsWith(KAutosave))
        return false;
    const QString between = file.mid(show.size()).chopped(KAutosave.size());
    if (between.isEmpty())
        return true;                                    // an older build's
    if (!between.startsWith(QLatin1Char('.')))
        return false;
    // "Show.qlcc.qxw.dink.autosave" is Show.qlcc.qxw's.
    const QStringList parts = between.mid(1).split(QLatin1Char('.'));
    return !parts.contains(QLatin1String("qlcc"), Qt::CaseInsensitive)
           && !parts.contains(QLatin1String("qxw"), Qt::CaseInsensitive);
}

QList<RecoveryCopy> RecoveryCopy::beside(const QString &showFile)
{
    QList<RecoveryCopy> copies;
    if (showFile.isEmpty())
        return copies;
    const QFileInfo show(showFile);
    const QString folder = showFile.chopped(show.fileName().size());    // spelled as the show's is
    for (const QString &name : show.dir().entryList(QDir::Files | QDir::Hidden, QDir::Name))
    {
        if (!isCopyOf(show.fileName(), name))
            continue;
        const RecoveryCopy copy = read(folder + name);
        if (!copy.isNull())
            copies << copy;
    }
    return copies;
}

QList<RecoveryCopy> RecoveryCopy::pending(const QString &showFile)
{
    QList<RecoveryCopy> worth;
    const QFileInfo show(showFile);
    if (showFile.isEmpty() || !show.isFile())
        return worth;
    const QList<RecoveryCopy> copies = beside(showFile);
    if (copies.isEmpty())
        return worth;

    const QByteArray now = QLCFile::fingerprint(showFile);
    for (const RecoveryCopy &copy : copies)
    {
        const bool ofThisVersion = !copy.base.isEmpty() && copy.base == now;
        const bool oursUnsaved = copy.fromHere() && !copy.base.isEmpty();
        if (!ofThisVersion && !oursUnsaved && copy.when <= show.lastModified())
            continue;
        if (copy.base.isEmpty() && QFileInfo(copy.path).size() == show.size()
            && QLCFile::fingerprint(copy.path) == now)
        {
            /* The same as the show: nothing to recover, and nothing to keep. */
            if (QFile::remove(copy.path))
                qDebug() << "[Autosave] Same as the saved show, removed:" << copy.path;
            continue;
        }
        worth << copy;
    }
    std::stable_sort(worth.begin(), worth.end(), [](const RecoveryCopy &a, const RecoveryCopy &b) {
        const int ra = a.fromHere() ? 0 : a.fromAnotherComputer() ? 2 : 1;
        const int rb = b.fromHere() ? 0 : b.fromAnotherComputer() ? 2 : 1;
        return ra != rb ? ra < rb : a.when > b.when;
    });
    return worth;
}
