/*
  Q Light Controller Plus
  safetext_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QHelpEvent>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QToolTip>
#include <QUrl>

#include "safetext_test.h"
#include "apputil.h"

namespace
{
QImage red()
{
    QImage img(40, 40, QImage::Format_RGB32);
    img.fill(Qt::red);
    return img;
}

/* Whether a label showing @p text has any red in it. */
bool drawsRed(const QString &text)
{
    QLabel label(text);
    label.setStyleSheet(QStringLiteral("background: white; color: black;"));
    label.resize(label.sizeHint());
    const QImage img = label.grab().toImage().convertToFormat(QImage::Format_RGB32);
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (img.pixelColor(x, y) == QColor(Qt::red))
                return true;
    return false;
}
}

void SafeText_Test::aNameOpensNoFile()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("red.png");
    QVERIFY(red().save(file));
    const QString url = QUrl::fromLocalFile(file).toString();
    const QStringList names {
        QStringLiteral("Act 1 <img src=\"%1\">").arg(file), QStringLiteral("<IMG width=9 SRC = '%1'>").arg(url),
        QStringLiteral("<b>x</b>\n<img\nsrc=%1>").arg(file), QStringLiteral("<body background=\"%1\">x").arg(file),
        QStringLiteral("<table background='%1'><tr><td>xxxxxxxx</td></tr></table>").arg(file),
        QStringLiteral("<p style=\"background-image: url(%1)\">x</p>").arg(file),
        QStringLiteral("<p style=\"background-image: &#117;rl(%1)\">x</p>").arg(file),
        QStringLiteral("<img alt=\">\" src=\"%1\">").arg(file),
        QStringLiteral("<link rel=stylesheet href=\"%1\">x").arg(file),
        QStringLiteral("<img src=\"//host/share/x.png\">")
    };
    QVERIFY(drawsRed(names.first()));       // what Qt does with one by itself
    for (const QString &name : names)
    {
        const QString safe = AppUtil::safeText(name);
        QVERIFY2(!drawsRed(safe), qPrintable(name));
        QVERIFY2(!safe.contains(QLatin1String("<img"), Qt::CaseInsensitive), qPrintable(safe));
        QCOMPARE(AppUtil::safeText(safe), safe);
        QTextDocument doc;
        doc.setHtml(safe);
        QCOMPARE(doc.toPlainText().simplified(), name.simplified());        // the words, whole
    }
}

void SafeText_Test::theAppsOwnTextIsLeftAlone()
{
    for (const char *text : { "", "Act 1", "Act <3", "a < b > c", "<b>Bold</b><br>two lines", "<p style='color: red'>A &amp; B</p>",
                              "<A HREF=\"https://www.example.org/\">page</A>", "<img src=\":/attach.png\">",
                              "<IMG SRC=':/attach.png'>", "<img src=\"qrc:/attach.png\">" })
        QCOMPARE(AppUtil::safeText(QString::fromUtf8(text)), QString::fromUtf8(text));
}

void SafeText_Test::aTooltipOpensNoFile()
{
    AppUtil::installToolTipKeeper();
    const QString bad = QStringLiteral("Wash <img src=\"/nowhere/x.png\">"), good = QStringLiteral("<b>Wash</b>");
    QWidget w;
    w.setToolTip(bad);
    QHelpEvent ask(QEvent::ToolTip, QPoint(1, 1), QPoint(1, 1));
    QApplication::sendEvent(&w, &ask);
    QVERIFY(!w.toolTip().contains(QLatin1String("<img")));
    QVERIFY(w.toolTip().contains(QLatin1String("Wash")));
    w.setToolTip(good);
    QApplication::sendEvent(&w, &ask);
    QCOMPARE(w.toolTip(), good);

    QListWidget list;
    list.addItem(QStringLiteral("row"));
    list.item(0)->setToolTip(bad);
    list.show();
    QVERIFY(QTest::qWaitForWindowExposed(&list));
    const QPoint at = list.visualItemRect(list.item(0)).center();
    QHelpEvent row(QEvent::ToolTip, at, list.viewport()->mapToGlobal(at));
    QApplication::sendEvent(list.viewport(), &row);
    QVERIFY(QToolTip::text().contains(QLatin1String("Wash")));
    QVERIFY(!QToolTip::text().contains(QLatin1String("<img")));
    QToolTip::hideText();
}

QTEST_MAIN(SafeText_Test)
