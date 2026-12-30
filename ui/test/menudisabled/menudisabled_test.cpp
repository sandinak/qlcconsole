/*
  Q Light Controller Plus
  menudisabled_test.cpp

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
#include <QCheckBox>
#include <QStyle>
#include <QStyleOption>
#include <QScopeGuard>
#include <QAction>
#include <QtTest>
#include <QImage>
#include <QMenu>
#include <QHash>
#include <QDir>
#include <QtMath>

#include "menudisabled_test.h"
#include "apputil.h"
#include "app.h"

namespace
{
double luminance(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a), lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

/* In @p r of @p img: the background (the commonest colour) and the ink (the
   pixel that stands out from it most: a glyph's solid core). */
void inkOn(const QImage &img, const QRect &r, QColor *back, QColor *ink)
{
    QHash<QRgb, int> count;
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
            count[img.pixel(x, y) | 0xff000000]++;
    QRgb bg = 0;
    int most = -1;
    for (auto it = count.cbegin(); it != count.cend(); ++it)
        if (it.value() > most)
        {
            most = it.value();
            bg = it.key();
        }
    *back = QColor(bg);
    double best = 0;
    *ink = *back;
    for (auto it = count.cbegin(); it != count.cend(); ++it)
    {
        const double c = contrast(QColor(it.key()), *back);
        if (c > best)
        {
            best = c;
            *ink = QColor(it.key());
        }
    }
}
} // namespace

void MenuDisabled_Test::disabledMenuItemsAreDrawnGreyOnEveryTheme()
{
    const QPalette before = QApplication::palette();
    auto reset = qScopeGuard([before]() { QApplication::setPalette(before); });

    /* The native palettes the Default theme runs on: macOS gives disabled
       text as a translucent black or white. */
    QPalette macLight = before;
    macLight.setColor(QPalette::Window, QColor("#ececec"));
    macLight.setColor(QPalette::WindowText, QColor("#000000"));
    macLight.setColor(QPalette::Base, QColor("#ffffff"));
    macLight.setColor(QPalette::Text, QColor("#000000"));
    macLight.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0, 0, 0, 63));
    macLight.setColor(QPalette::Disabled, QPalette::Text, QColor(0, 0, 0, 63));
    QPalette macDark = before;
    macDark.setColor(QPalette::Window, QColor("#1e1e1e"));
    macDark.setColor(QPalette::WindowText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Base, QColor("#171717"));
    macDark.setColor(QPalette::Text, QColor("#dfdfdf"));
    macDark.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
    macDark.setColor(QPalette::Button, QColor("#3a3a3a"));
    macDark.setColor(QPalette::ButtonText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Disabled, QPalette::WindowText, QColor(255, 255, 255, 63));
    macDark.setColor(QPalette::Disabled, QPalette::Text, QColor(255, 255, 255, 63));
    macDark.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(255, 255, 255, 63));

    struct Case { const char *name; int theme; QPalette base; };
    const QList<Case> cases = {
        { "default", int(App::ThemeDefault), before },
        { "default-on-macos-light", int(App::ThemeDefault), macLight },
        { "default-on-macos-dark", int(App::ThemeDefault), macDark },
        { "tan", int(App::ThemeTan), before },
        { "blue", int(App::ThemeBlue), before },
        { "qlc-original", int(App::ThemeQLCOriginal), before },
        { "redshift", int(App::ThemeRedShift), before },
        { "vscode-dark", int(App::ThemeVSCodeDark), before },
    };
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (const Case &c : cases)
    {
        QApplication::setPalette(App::themePalette(c.theme, c.base));
        // The App window's chrome stylesheet, as App::applyTheme() sets it.
        QWidget host;
        host.setStyleSheet(AppUtil::getStyleSheet("MAIN"));
        QMenu *menu = new QMenu(&host);
        QAction *on = menu->addAction(QStringLiteral("Rig and Universes…"));
        QAction *off = menu->addAction(QStringLiteral("Rig and Universes… (apply a venue first)"));
        off->setEnabled(false);
        menu->ensurePolished();
        menu->adjustSize();
        const QImage img = menu->grab().toImage();
        const qreal dpr = img.devicePixelRatio();
        auto pixels = [dpr, &img](const QRect &r) {
            return QRect(QPoint(qFloor(r.left() * dpr), qFloor(r.top() * dpr)),
                         QPoint(qCeil(r.right() * dpr), qCeil(r.bottom() * dpr)))
                .intersected(img.rect());
        };
        QColor onBack, onInk, offBack, offInk;
        inkOn(img, pixels(menu->actionGeometry(on)), &onBack, &onInk);
        inkOn(img, pixels(menu->actionGeometry(off)), &offBack, &offInk);
        if (!shots.isEmpty())
            img.save(QDir(shots).filePath(QStringLiteral("menudisabled-%1.png").arg(c.name)));

        const double enabled = contrast(onInk, onBack);
        const double disabled = contrast(offInk, offBack);
        qDebug("%s: background %s, enabled %s %.2f:1, disabled %s %.2f:1",
               c.name, qPrintable(offBack.name()), qPrintable(onInk.name()), enabled,
               qPrintable(offInk.name()), disabled);
        QVERIFY2(disabled >= 3.0,
                 qPrintable(QString("%1: the disabled item, %2 on %3, is %4:1 (under 3:1)")
                            .arg(c.name, offInk.name(), offBack.name()).arg(disabled, 0, 'f', 2)));
        QVERIFY2(enabled >= disabled * 1.5,
                 qPrintable(QString("%1: the disabled item (%2, %3:1) is not clearly dimmer than "
                                    "the enabled one (%4, %5:1) on %6")
                            .arg(c.name, offInk.name()).arg(disabled, 0, 'f', 2)
                            .arg(onInk.name()).arg(enabled, 0, 'f', 2).arg(offBack.name())));
    }
}

void MenuDisabled_Test::anEmptyTickBoxShowsOnEveryTheme()
{
    const QPalette before = QApplication::palette();
    const QString styleBefore = QApplication::style()->name();
    auto reset = qScopeGuard([before, styleBefore]() {
        QApplication::setPalette(before);
        QApplication::setStyle(styleBefore);
    });
    QApplication::setStyle(QStringLiteral("fusion"));
    AppUtil::installAppStyle();
    for (int theme : { int(App::ThemeDefault), int(App::ThemeTan), int(App::ThemeBlue), int(App::ThemeQLCOriginal),
                       int(App::ThemeRedShift), int(App::ThemeVSCodeDark) })
    {
        const QPalette pal = App::themePalette(theme, before);
        QApplication::setPalette(pal);
        const QColor page = pal.color(QPalette::Window);
        if (luminance(page) >= 0.18)
            continue;           // Fusion's own edge is dark enough there
        QImage off;
        for (bool on : { false, true })
        {
            QCheckBox box;
            box.setChecked(on);
            box.resize(box.sizeHint());
            const QImage img = box.grab().toImage().convertToFormat(QImage::Format_RGB32);
            const qreal dpr = img.devicePixelRatio();
            QStyleOptionButton opt;
            opt.initFrom(&box);
            const QRect r = box.style()->subElementRect(QStyle::SE_CheckBoxIndicator, &opt, &box);
            // Along the middle row, from the left edge in: the edge itself.
            double edge = 0;
            const int y = qRound(r.center().y() * dpr);
            for (int x = qFloor(r.left() * dpr); x <= qCeil((r.left() + 2) * dpr); ++x)
                edge = qMax(edge, contrast(QColor(img.pixel(x, y)), page));
            QVERIFY2(edge >= 2.9, qPrintable(QStringLiteral("theme %1, %2: the box's edge is %3:1 on %4")
                         .arg(theme).arg(on ? "ticked" : "empty").arg(edge, 0, 'f', 2).arg(page.name())));
            if (!on)
                off = img;
            else
                QVERIFY2(img != off, "ticked and empty look the same");
        }
    }
}

QTEST_MAIN(MenuDisabled_Test)
