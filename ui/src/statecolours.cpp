/*
  Q Light Controller Plus
  statecolours.cpp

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

#include <QApplication>
#include <QtMath>

#include "statecolours.h"

/* App::Theme, written out so this file needs nothing from app.h (the
   fixture editor and the tests link it alone). */
namespace
{
const int kThemeRedShift = 4;

/* The seeds: the colour each role starts from before it is moved, hue kept,
   until it reads. Dark pages take the light seeds, light pages the dark
   ones; Red Shift has its own, every one with blue near zero. Fills are the
   proposal's (docs/dev/STATE_COLOURS.md), each with a text colour of its
   own at 4.5:1. */
struct Seed
{
    const char *onDark;
    const char *onLight;
    const char *redShift;
    const char *fill;
    const char *redShiftFill;
};

const Seed &seed(StateColours::Role role)
{
    static const Seed seeds[] = {
        /* Live    */ { "#7fd685", "#1b6e20", "#ffd27a", "#2e7d32", "#7a4c00" },
        /* Standby */ { "#e0a030", "#8a5600", "#ff9a40", "#e0a030", "#ff9a40" },
        /* Warn    */ { "#e0a030", "#8a5600", "#ffb060", "#e0a030", "#ffb060" },
        /* Risk    */ { "#ff6b5e", "#b3261e", "#ff5a3a", "#c62828", "#b02000" },
        /* Blind   */ { "#9cc2ef", "#1f4f8a", "#e09a58", "#3f6fa8", "#5a2a18" },
        /* Muted   */ { "#a9b4c2", "#4f5660", "#b88a58", "#4a515b", "#3a1f10" },
        /* Rehearse*/ { "#c6a4ff", "#5b2d9a", "#e8c870", "#6a3fa8", "#5a3a00" },
        /* Safe    */ { "#8fc49a", "#1b6e20", "#e8c060", "#8fc49a", "#5a4a00" },
        /* Advanced*/ { "#5cc8c4", "#00656b", "#cdd860", "#1f7f7c", "#4e5410" },
    };
    const int i = qBound(0, int(role), int(sizeof(seeds) / sizeof(seeds[0])) - 1);
    return seeds[i];
}

double luminance(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

bool isDark(const QPalette &page)
{
    return luminance(page.color(QPalette::Window)) < 0.18;
}

/* The worst contrast of @p c against the fills a state line sits on. */
double worstOnPage(const QColor &c, const QPalette &page)
{
    const QColor fills[] = { page.color(QPalette::Window), page.color(QPalette::Base),
                             page.color(QPalette::AlternateBase) };
    double w = 1000;
    for (const QColor &f : fills)
        w = qMin(w, StateColours::contrast(c, f));
    return w;
}

/* @p c, lightened on a dark page or darkened on a light one, its hue kept,
   until it reads at 4.6:1 (a margin over AA) on every fill of the page. */
QColor readable(QColor c, const QPalette &page)
{
    const bool dark = isDark(page);
    for (int i = 0; i < 60 && worstOnPage(c, page) < 4.6; ++i)
    {
        float h, s, l, a;
        c.getHslF(&h, &s, &l, &a);
        l = dark ? qMin(1.0f, l + 0.02f) : qMax(0.0f, l - 0.02f);
        c = QColor::fromHslF(h, s, l, a);
    }
    return c.toRgb();
}
} // namespace

int StateColours::s_theme = 0;

StateColours *StateColours::instance()
{
    static StateColours *s = new StateColours();
    return s;
}

QList<StateColours::Role> StateColours::roles()
{
    return { Live, Standby, Warn, Risk, Blind, Muted, Rehearse, Safe, Advanced };
}

QString StateColours::name(Role role)
{
    switch (role)
    {
    case Live: return QStringLiteral("live");
    case Standby: return QStringLiteral("standby");
    case Warn: return QStringLiteral("warn");
    case Risk: return QStringLiteral("risk");
    case Blind: return QStringLiteral("blind");
    case Muted: return QStringLiteral("muted");
    case Rehearse: return QStringLiteral("rehearse");
    case Safe: return QStringLiteral("safe");
    case Advanced: return QStringLiteral("advanced");
    }
    return QString();
}

void StateColours::setTheme(int theme)
{
    s_theme = theme;
    emit instance()->changed();
}

int StateColours::theme()
{
    return s_theme;
}

bool StateColours::isRedShift()
{
    return s_theme == kThemeRedShift;
}

double StateColours::contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a), lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

QColor StateColours::text(Role role, const QPalette &page)
{
    const Seed &s = seed(role);
    const char *hex = s_theme == kThemeRedShift ? s.redShift : (isDark(page) ? s.onDark : s.onLight);
    return readable(QColor(QLatin1String(hex)), page);
}

QColor StateColours::text(Role role)
{
    return text(role, QApplication::palette());
}

QColor StateColours::fill(Role role, const QPalette &page)
{
    Q_UNUSED(page)
    const Seed &s = seed(role);
    QColor f(QLatin1String(s_theme == kThemeRedShift ? s.redShiftFill : s.fill));
    /* Its own text must read on it: a fill neither black nor white clears
       4.5:1 on is darkened, hue kept, until white does. */
    for (int i = 0; i < 40 && qMax(contrast(f, Qt::white), contrast(f, Qt::black)) < 4.6; ++i)
    {
        float h, sat, l, a;
        f.getHslF(&h, &sat, &l, &a);
        f = QColor::fromHslF(h, sat, qMax(0.0f, l - 0.02f), a);
    }
    return f.toRgb();
}

QColor StateColours::fill(Role role)
{
    return fill(role, QApplication::palette());
}

QColor StateColours::onFill(Role role, const QPalette &page)
{
    const QColor f = fill(role, page);
    /* White unless only black reads: a white label on a coloured chip is
       the convention; amber chips take black. */
    if (contrast(f, Qt::white) >= 4.6)
        return QColor(Qt::white);
    return QColor(Qt::black);
}

QColor StateColours::onFill(Role role)
{
    return onFill(role, QApplication::palette());
}

QString StateColours::textStyle(Role role, bool bold)
{
    return QStringLiteral("color: %1;%2").arg(text(role).name(),
                                              bold ? QStringLiteral(" font-weight: bold;") : QString());
}

QString StateColours::chipStyle(Role role)
{
    return QStringLiteral("background: %1; color: %2; font-weight: bold;")
        .arg(fill(role).name(), onFill(role).name());
}

QString StateColours::outlineStyle(Role role, int width)
{
    return QStringLiteral("border: %1px solid %2;").arg(width).arg(text(role).name());
}
