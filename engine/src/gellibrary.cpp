/*
  Q Light Controller Plus
  gellibrary.cpp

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

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "colourmatch.h"
#include "gellibrary.h"

static void initGelResource()
{
    // A static library's resources are registered by hand; harmless twice.
    Q_INIT_RESOURCE(gels);
}

QColor GelLibrary::Gel::swatch() const
{
    ColourMatch::XY p;
    p.x = x;
    p.y = y;
    return ColourMatch::xyToRgb(p);
}

static int bookOrder(const QString &code)
{
    const char16_t c = code.isEmpty() ? u'\0' : code.at(0).toUpper().unicode();
    switch (c)
    {
        case u'L': return 0;
        case u'R': return 1;
        case u'G': return 2;
        case u'E': return 3;
        default: return 4;
    }
}

const QList<GelLibrary::Gel> &GelLibrary::all()
{
    static const QList<Gel> gels = []()
    {
        initGelResource();
        QList<Gel> out;
        QFile f(QStringLiteral(":/gels/gels.json"));
        if (!f.open(QIODevice::ReadOnly))
            return out;
        const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).object()
                                   .value(QStringLiteral("gels")).toArray();
        for (const QJsonValue &v : arr)
        {
            const QJsonObject o = v.toObject();
            Gel g;
            g.code = o.value(QStringLiteral("c")).toString();
            g.brand = o.value(QStringLiteral("b")).toString();
            g.name = o.value(QStringLiteral("n")).toString();
            g.x = o.value(QStringLiteral("x")).toDouble();
            g.y = o.value(QStringLiteral("y")).toDouble();
            g.transmission = o.value(QStringLiteral("t")).toDouble();
            if (g.isValid() && g.x > 0.0 && g.y > 0.0)
                out << g;
        }
        std::stable_sort(out.begin(), out.end(), [](const Gel &a, const Gel &b)
        {
            return bookOrder(a.code) < bookOrder(b.code);
        });
        return out;
    }();
    return gels;
}

QStringList GelLibrary::brands()
{
    return { QStringLiteral("Lee"), QStringLiteral("Rosco"), QStringLiteral("GAM"),
             QStringLiteral("Rosco E-Colour+") };
}

/* The book letter a typed prefix means: "lee" L, "rosco"/"roscolux" R,
   "gam"/"gamcolor" G, "e-colour"/"ecolour" E; a single letter itself. */
static QChar bookLetter(const QString &prefix)
{
    const QString p = prefix.toLower().remove(QRegularExpression(QStringLiteral("[^a-z+]")));
    if (p == QLatin1String("l") || p == QLatin1String("lee"))
        return QLatin1Char('L');
    if (p == QLatin1String("r") || p.startsWith(QLatin1String("rosco")) || p == QLatin1String("rx")
        || p == QLatin1String("cinegel"))
        return QLatin1Char('R');
    if (p == QLatin1String("g") || p.startsWith(QLatin1String("gam")))
        return QLatin1Char('G');
    if (p == QLatin1String("e") || p.startsWith(QLatin1String("ecolo")) || p.startsWith(QLatin1String("roscoecolo")))
        return QLatin1Char('E');
    return QChar();
}

GelLibrary::Gel GelLibrary::find(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^\\s*([A-Za-z][A-Za-z+\\- ]*?)\\s*[-#.]?\\s*(\\d{1,5})\\s*$"));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch())
        return Gel();
    const QChar letter = bookLetter(m.captured(1));
    if (letter.isNull())
        return Gel();
    const QString digits = m.captured(2);
    const QString exact = QString(letter) + digits;
    const int number = digits.toInt();
    Gel byNumber;
    for (const Gel &g : all())
    {
        if (g.code.compare(exact, Qt::CaseInsensitive) == 0)
            return g;
        if (!byNumber.isValid() && g.code.at(0) == letter && g.code.mid(1).toInt() == number
            && g.code.mid(1).at(0).isDigit())
            byNumber = g;
    }
    return byNumber;
}

QList<GelLibrary::Gel> GelLibrary::search(const QString &text, int limit)
{
    QList<Gel> out;
    const QString t = text.trimmed();
    if (t.isEmpty())
    {
        for (const Gel &g : all())
        {
            if (out.size() >= limit)
                break;
            out << g;
        }
        return out;
    }
    const Gel exact = find(t);
    if (exact.isValid())
        out << exact;
    QList<Gel> starts, has;
    const QString squashed = QString(t).remove(QLatin1Char(' '));
    for (const Gel &g : all())
    {
        if (exact.isValid() && g.code == exact.code)
            continue;
        if (g.code.startsWith(squashed, Qt::CaseInsensitive))
            starts << g;
        else if (g.name.contains(t, Qt::CaseInsensitive)
                 || g.code.mid(1).startsWith(squashed, Qt::CaseInsensitive))
            has << g;
    }
    out << starts << has;
    while (out.size() > limit)
        out.removeLast();
    return out;
}
