/*
  Q Light Controller Plus
  surfaceratings.cpp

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

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

#include "surfaceratings.h"
#include "surfacelayout.h"

namespace
{
const QString kGamepads = QStringLiteral(":/surfacelayouts/Sony-Gamepads.ratings.json");

QString tr(const char *s)
{
    return QCoreApplication::translate("SurfaceRatings", s);
}

SurfaceRatings::Board boardFrom(const QByteArray &json)
{
    SurfaceRatings::Board b;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject r = root.value(QStringLiteral("ratings")).toObject();
    if (r.isEmpty())
        return b;
    b.name = root.value(QStringLiteral("name")).toString();
    b.profile = root.value(QStringLiteral("profile")).toString();
    b.order = r.value(QStringLiteral("order")).toInt();
    const QJsonObject cells = r.value(QStringLiteral("cells")).toObject();
    for (auto it = cells.begin(); it != cells.end(); ++it)
    {
        const QJsonArray a = it.value().toArray();
        SurfaceRatings::Cell c;
        c.score = a.at(0).toInt(-1);
        c.why = a.at(1).toString();
        b.cells.insert(it.key(), c);
    }
    return b;
}

QString joined(const SurfaceRatings::Board &board, bool good)
{
    QStringList out;
    for (const SurfaceRatings::Feature &f : SurfaceRatings::features())
    {
        const int s = board.cells.value(f.key).score;
        if (s >= 0 && (good ? s >= 4 : s <= 1))
            out << f.label;
    }
    return out.join(QStringLiteral(", "));
}
}

QList<SurfaceRatings::Feature> SurfaceRatings::features()
{
    return { { QStringLiteral("go"), tr("GO / Back") },
             { QStringLiteral("stop"), tr("E-stop") },
             { QStringLiteral("gm"), tr("GM") },
             { QStringLiteral("groups"), tr("Group levels") },
             { QStringLiteral("cues"), tr("Cue list") },
             { QStringLiteral("timeline"), tr("Timeline") },
             { QStringLiteral("build"), tr("Programming") } };
}

QList<SurfaceRatings::Board> SurfaceRatings::all()
{
    static QList<Board> cache;
    if (cache.isEmpty())
    {
        // builtInFiles() registers the resource the pads' file is in.
        QStringList files = SurfaceLayout::builtInFiles();
        files << kGamepads;
        for (const QString &file : files)
        {
            QFile f(file);
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const Board b = boardFrom(f.readAll());
            if (b.isValid())
                cache << b;
        }
        std::sort(cache.begin(), cache.end(), [](const Board &a, const Board &b) { return a.order < b.order; });
    }
    return cache;
}

SurfaceRatings::Board SurfaceRatings::forProfile(const QString &profileName)
{
    if (!profileName.isEmpty())
        for (const Board &b : all())
            if (b.profile == profileName)
                return b;
    return Board();
}

QString SurfaceRatings::goodFor(const Board &board)
{
    return joined(board, true);
}

QString SurfaceRatings::notFor(const Board &board)
{
    return joined(board, false);
}

QString SurfaceRatings::tooltip(const Board &board)
{
    if (!board.isValid())
        return QString();
    QString out = QStringLiteral("<b>%1</b> (%2)<table>").arg(board.name.toHtmlEscaped(),
                                                             tr("5 is the best way to do it, 0 cannot").toHtmlEscaped());
    for (const Feature &f : features())
    {
        const Cell c = board.cells.value(f.key);
        out += QStringLiteral("<tr><td>%1&nbsp;&nbsp;</td><td><b>%2</b>&nbsp;&nbsp;</td><td>%3</td></tr>")
                   .arg(f.label.toHtmlEscaped()).arg(c.score).arg(c.why.toHtmlEscaped());
    }
    out += QStringLiteral("</table>");
    const QString good = goodFor(board);
    const QString bad = notFor(board);
    if (!good.isEmpty())
        out += QStringLiteral("%1: %2").arg(tr("Good for"), good.toHtmlEscaped());
    if (!good.isEmpty() && !bad.isEmpty())
        out += QStringLiteral(" · ");
    if (!bad.isEmpty())
        out += QStringLiteral("%1: %2").arg(tr("Not for"), bad.toHtmlEscaped());
    return out;
}

QString SurfaceRatings::markdownTable()
{
    const QList<Feature> fs = features();
    QString head = QStringLiteral("| Board |");
    QString rule = QStringLiteral("|---|");
    for (const Feature &f : fs)
    {
        head += QStringLiteral(" %1 |").arg(f.label);
        rule += QStringLiteral("---|");
    }
    QStringList lines;
    lines << head << rule;
    for (const Board &b : all())
    {
        QString row = QStringLiteral("| **%1** |").arg(b.name);
        for (const Feature &f : fs)
        {
            const Cell c = b.cells.value(f.key);
            row += QStringLiteral(" **%1**: %2 |").arg(c.score).arg(c.why);
        }
        lines << row;
    }
    return lines.join(QLatin1Char('\n'));
}
