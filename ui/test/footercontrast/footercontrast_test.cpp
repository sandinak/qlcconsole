/*
  Q Light Controller Plus
  footercontrast_test.cpp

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
#include <QStyleFactory>
#include <QStyleHints>
#include <QSignalSpy>
#include <QApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QStyleOption>
#include <QScopeGuard>
#include <QProxyStyle>
#include <QPushButton>
#include <QToolButton>
#include <QStatusBar>
#include <QPainter>
#include <QPointer>
#include <QAction>
#include <QLabel>
#include <QImage>
#include <QHash>
#include <QMenu>
#include <QDir>
#include <QFile>
#include <QtMath>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "programmercontroller.h"
#include "showcontrol.h"
#include "speedmastersfooter.h"
#include "deskchip.h"
#include "simpledesk.h"
#undef protected
#undef private
#include "footercontrast_test.h"
#include "venuecorrections.h"
#include "teachingsettings.h"
#include "speedmasters.h"
#include "inputoutputmap.h"
#include "editlivechip.h"
#include "footericons.h"
#include "deskrecord.h"
#include "showlevel.h"
#include "venuemenu.h"
#include "grandmasterslider.h"
#include "fixtureconsole.h"
#include "consolechannel.h"
#include "fixture.h"
#include "doc.h"
#include "scene.h"
#include <QHBoxLayout>

namespace
{
/* What the native macOS style does that Fusion does not: it paints its own
   button face, in macOS's Light or Dark whatever the palette, under a tool or
   push button whose stylesheet has no border or background of its own. The
   colours are QMacStyle's, read from its pixels with Qt 6.9.3 (the style
   itself needs the cocoa platform, so it cannot run in the gate). */
bool s_macDark = false;

class MacFaceStyle final : public QProxyStyle
{
public:
    MacFaceStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) { }

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *p,
                            const QWidget *widget) const override
    {
        if (control != CC_ToolButton)
        {
            QProxyStyle::drawComplexControl(control, option, p, widget);
            return;
        }
        face(p, option->rect);
        if (const QStyleOptionToolButton *tb = qstyleoption_cast<const QStyleOptionToolButton *>(option))
            proxy()->drawControl(CE_ToolButtonLabel, tb, p, widget);
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *p,
                     const QWidget *widget) const override
    {
        if (element == CE_PushButtonBevel)
            face(p, option->rect);
        else
            QProxyStyle::drawControl(element, option, p, widget);
    }

private:
    static void face(QPainter *p, const QRect &r)
    {
        p->fillRect(r, s_macDark ? QColor(255, 255, 255, 36) : QColor("#f5f5f5"));
    }
};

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

/* The palettes macOS gives in Light and in Dark (Qt 6.9.3). */
QPalette macPalette(const QPalette &base, bool dark)
{
    QPalette p = base;
    const QColor page(dark ? "#1e1e1e" : "#ffffff");
    const QColor ink = dark ? QColor(255, 255, 255, 216) : QColor(0, 0, 0, 216);
    for (QPalette::ColorRole r : { QPalette::Window, QPalette::Base, QPalette::Button })
        p.setColor(r, page);
    for (QPalette::ColorRole r : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        p.setColor(r, ink);
    // Disabled: the same ink, a quarter as strong.
    QColor faint = ink;
    faint.setAlpha(63);
    for (QPalette::ColorRole r : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        p.setColor(QPalette::Disabled, r, faint);
    // Qt's own, in Light and in Dark: a window in the background gets black.
    p.setColor(QPalette::Inactive, QPalette::ButtonText, Qt::black);
    p.setColor(QPalette::AlternateBase, QColor(dark ? "#262626" : "#f4f5f5"));
    p.setColor(QPalette::Link, QColor(dark ? "#419cff" : "#0068da"));
    p.setColor(QPalette::Mid, QColor(dark ? "#4a4a4a" : "#b8b8b8"));
    return p;
}

void settle(int ms = 30)
{
    QElapsedTimer t;
    t.start();
    do
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    while (t.elapsed() < ms);
}

QString textOf(QWidget *w)
{
    if (QLabel *l = qobject_cast<QLabel *>(w))
        return l->text();
    if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
        return b->text();
    return QString();
}

void setTextOf(QWidget *w, const QString &text)
{
    if (QLabel *l = qobject_cast<QLabel *>(w))
        l->setText(text);
    else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
        b->setText(text);
}

/* The chip's words as solid blocks, its markup kept: the same ink, with no
   thin strokes for the font smoothing to fade. */
QString asBlocks(QString text)
{
    // Narrower than the words, or they are cut to "..." or leave no ground.
    const QString blocks(qBound(1, int(text.size()) / 2, 3), QChar(0x2588));
    if (!Qt::mightBeRichText(text))
        return blocks;
    static const QRegularExpression words(QStringLiteral(">[^<]+<"));
    return text.replace(words, QLatin1Char('>') + blocks + QLatin1Char('<'));
}
}

void FooterContrast_Test::initTestCase()
{
    m_native = QApplication::palette();
    m_app = new App();
    m_app->init();
    // After the App, which puts its own style on.
    QApplication::setStyle(new MacFaceStyle);
    m_app->resize(6000, 700);       // room for every chip at once
    m_app->show();
    // A speed master shows only with something on it.
    Scene *onSpeed1 = new Scene(m_app->doc());
    QVERIFY(m_app->doc()->addFunction(onSpeed1));
    onSpeed1->setSpeedMaster(SpeedMasters::Master1);
    m_app->m_statusSpeedMasters->applyCount();
    m_other = new QWidget;          // another window, to send the App's behind
    m_other->show();
    settle(200);
}

void FooterContrast_Test::cleanupTestCase()
{
    m_app->doc()->resetModified();
    delete m_other;
    m_other = nullptr;
    delete m_app;
    m_app = nullptr;
    QApplication::setPalette(m_native);
}

void FooterContrast_Test::setInFront(bool front)
{
    QWidget *w = front ? static_cast<QWidget *>(m_app) : m_other;
    w->activateWindow();
    QTRY_COMPARE(m_app->isActiveWindow(), front);
}

void FooterContrast_Test::useTheme(int theme, bool macDark)
{
    s_macDark = macDark;
    m_app->m_defaultPalette = macPalette(m_native, macDark);
    m_app->m_theme = theme;
    m_app->applyTheme();
}

void FooterContrast_Test::measure(const QString &state, QMap<QString, QPair<double, QString>> &worst)
{
    QStatusBar *sb = m_app->statusBar();
    QList<QPair<QWidget *, QString>> chips;
    for (QWidget *w : sb->findChildren<QWidget *>())
    {
        const bool words = qobject_cast<QLabel *>(w) != nullptr || qobject_cast<QToolButton *>(w) != nullptr
                           || qobject_cast<QPushButton *>(w) != nullptr;
        if (!words || qobject_cast<FooterBadge *>(w) != nullptr || !w->isVisible() || !w->isEnabled()
            || w->objectName() == QLatin1String("footerMessage") || textOf(w).isEmpty())
            continue;
        chips << qMakePair(w, textOf(w));
    }
    for (const auto &c : chips)
        setTextOf(c.first, asBlocks(c.second));
    // Laid out now, before any timer of the app's can change a chip.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    // The window's own drawing, of the footer's strip only: the whole 6000 px
    // window for each state took most of this test's time.
    const QImage img = m_app->grab(QRect(sb->mapTo(m_app, QPoint(0, 0)), sb->size()))
                           .toImage().convertToFormat(QImage::Format_RGB32);
    const qreal dpr = img.devicePixelRatio();
    for (const auto &c : chips)
    {
        QWidget *w = c.first;
        // Inside its frame, if it draws one.
        const QRect r = QRect(w->mapTo(sb, QPoint(0, 0)), w->size()).adjusted(3, 2, -3, -2);
        const QRect px = QRect(QPoint(qCeil(r.left() * dpr), qCeil(r.top() * dpr)),
                               QPoint(qFloor(r.right() * dpr), qFloor(r.bottom() * dpr))).intersected(img.rect());
        setTextOf(w, c.second);
        // Not laid out yet (a chip just shown): the next state has it.
        if (w->width() < 12 || w->height() < 8 || px.width() < 6 || px.height() < 6)
            continue;
        QHash<QRgb, int> count;
        for (int y = px.top(); y <= px.bottom(); ++y)
            for (int x = px.left(); x <= px.right(); ++x)
                count[img.pixel(x, y)]++;
        // The two solid colours: the commonest, and the one most unlike it.
        QRgb most = 0;
        int n = -1;
        for (auto it = count.cbegin(); it != count.cend(); ++it)
            if (it.value() > n)
            {
                n = it.value();
                most = it.key();
            }
        double best = 1.0;
        QRgb other = most;
        for (auto it = count.cbegin(); it != count.cend(); ++it)
            if (it.value() >= 12 && contrast(QColor(it.key()), QColor(most)) > best)
            {
                best = contrast(QColor(it.key()), QColor(most));
                other = it.key();
            }
        QString name = w->objectName();
        for (QWidget *p = w; p != sb && name.isEmpty(); p = p->parentWidget())
            name = !p->property("footerId").toString().isEmpty() ? p->property("footerId").toString() : p->objectName();
        if (name.isEmpty())
            name = QString::fromLatin1(w->metaObject()->className());
        const QString key = name;
        if (!worst.contains(key) || best < worst.value(key).first)
            worst.insert(key, qMakePair(best, QStringLiteral("%1 (%2 and %3)")
                                                  .arg(state, QColor(most).name(), QColor(other).name())));
    }
}

void FooterContrast_Test::sweep(QMap<QString, QPair<double, QString>> &worst)
{
    App *a = m_app;
    Doc *doc = a->doc();
    ProgrammerController *pc = doc->programmer();
    QStatusBar *sb = a->statusBar();

    // Every chip on show, whether or not it has something to say.
    for (QWidget *w : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
    {
        if (qobject_cast<FooterBadge *>(w) != nullptr || w->objectName() == QLatin1String("footerMessage"))
            continue;
        if (qobject_cast<QLabel *>(w) != nullptr || qobject_cast<QToolButton *>(w) != nullptr)
        {
            if (textOf(w).isEmpty())
                setTextOf(w, QStringLiteral("Chip"));
        }
        w->show();
    }
    for (QWidget *w : a->m_statusEditLive->findChildren<QWidget *>())
        w->show();

    // At rest: saved, no cue list, nothing held.
    doc->resetModified();
    a->updateStageIndicator();
    measure(m_app->isActiveWindow() ? QStringLiteral("at rest, in front")
                                    : QStringLiteral("at rest, behind another window"), worst);

    // Unsaved, with edits in the programmer; then saved, still revertable.
    pc->m_editedScenes.insert(1);
    doc->setModified();
    a->slotProgrammerDirtyChanged(true);
    measure(QStringLiteral("unsaved"), worst);
    doc->resetModified();
    a->slotProgrammerDirtyChanged(true);
    measure(QStringLiteral("saved, revertable"), worst);
    pc->m_editedScenes.clear();

    a->slotPadModeChanged(Doc::PadModeGoboSelect);
    typedef ProgrammerController::FollowSpotStatus Follow;
    for (Follow::State s : { Follow::NoStick, Follow::Holding, Follow::Moving })
    {
        pc->m_followStatus.state = s;
        a->updateFollowChip();
        measure(QStringLiteral("follow state %1").arg(int(s)), worst);
    }
    pc->m_followStatus = Follow();

    // What lights the stage.
    doc->teachingSettings()->setEnabled(true);
    doc->teachingSettings()->setAllowOutput(false);
    a->updateStageIndicator();
    a->m_statusTeachingLabel->show();
    measure(QStringLiteral("held"), worst);
    doc->teachingSettings()->setEnabled(false);
    doc->inputOutputMap()->setBlackout(true);
    a->updateStageIndicator();
    measure(QStringLiteral("blackout"), worst);
    doc->inputOutputMap()->setBlackout(false);

    // A GO held by the double-GO guard.
    ShowControl *sc = doc->showControl();
    sc->m_heldText = QStringLiteral("GO held");
    sc->m_heldAt = sc->guardNow();
    a->slotUpdateStandby();
    measure(QStringLiteral("GO held"), worst);
    sc->m_heldText.clear();
    sc->m_heldAt = -1;
    a->slotUpdateStandby();
    a->m_statusStandby->setText(QStringLiteral("Next: 5"));
    a->m_statusStandby->show();

    // Edit Live below its level.
    ShowLevel::instance()->setLevel(ShowLevel::Student);
    a->m_statusEditLive->show();
    measure(QStringLiteral("Student"), worst);
    ShowLevel::instance()->setLevel(ShowLevel::Standard);

    // The desk's one warning.
    DeskRecord *desk = doc->deskRecord();
    DeskRecord::Binding go;
    go.identity = QStringLiteral("test:board");
    go.device = QStringLiteral("Board");
    go.plugin = QStringLiteral("MIDI");
    go.channel = 1;
    desk->setBinding(DeskRecord::Go, go);
    a->m_statusDeskChip->refresh();
    a->m_statusDeskChip->show();
    measure(QStringLiteral("desk warning"), worst);
    desk->clear(DeskRecord::Go);

    // A speed master's level while it is moved, across the whole button.
    SpeedMasterButton *speed = a->m_statusSpeedMasters->button(0);
    speed->setState(SpeedMasterButton::NoBeat, 0.5, 1.0, 1.0);
    measure(QStringLiteral("level moved"), worst);
    speed->setState(SpeedMasterButton::NoBeat, 0.5, 0.0, 0.0);
}

QString FooterContrast_Test::judge(const QString &where, const QMap<QString, QPair<double, QString>> &worst) const
{
    QStringList bad, all;
    for (auto it = worst.cbegin(); it != worst.cend(); ++it)
    {
        all << QStringLiteral("%1 %2").arg(it.key()).arg(it.value().first, 0, 'f', 2);
        if (it.value().first < 4.5)
            bad << QStringLiteral("%1: %2 %3:1, %4").arg(where, it.key()).arg(it.value().first, 0, 'f', 2)
                       .arg(it.value().second);
    }
    // The whole table, beside the shots: a gate's log keeps only a failing test's end.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    QFile table(QDir(shots).filePath(QStringLiteral("contrast.txt")));
    if (!shots.isEmpty() && QDir().mkpath(shots) && table.open(QIODevice::Append | QIODevice::Text))
        for (auto it = worst.cbegin(); it != worst.cend(); ++it)
            table.write(QStringLiteral("%1 | %2 | %3 | %4\n").arg(where, it.key()).arg(it.value().first, 0, 'f', 2)
                            .arg(it.value().second).toUtf8());
    qInfo().noquote() << "CONTRAST" << where + QLatin1Char(':') << all.join(QStringLiteral(", "));
    // The chips this is about were really on show, and measured.
    for (const char *name : { "footerVenue", "footerStage", "footerStandby", "footerTeaching", "footerLevel",
                              "footerFollow", "footerOverrides", "footerDesk", "footerUpdate", "footerReadiness",
                              "editLiveChip", "programmer", "padmode", "saved", "speed" })
        if (!worst.contains(QLatin1String(name)))
            bad << QStringLiteral("%1: %2 was not measured").arg(where, QLatin1String(name));
    return bad.join(QLatin1Char('\n'));
}

void FooterContrast_Test::everyChipReadsOnEveryTheme()
{
    const QList<QPair<int, QString>> themes = {
        { App::ThemeDefault, "default" }, { App::ThemeTan, "tan" }, { App::ThemeBlue, "blue" },
        { App::ThemeQLCOriginal, "qlc-original" }, { App::ThemeRedShift, "redshift" },
        { App::ThemeVSCodeDark, "vscode-dark" } };
    QCOMPARE(themes.size(), App::themeChoices().size());    // a new theme: measured here too
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    QStringList bad;
    for (bool dark : { false, true })
        for (const auto &t : themes)
        {
            useTheme(t.first, dark);
            const QString where = t.second + (dark ? QStringLiteral(", macOS Dark") : QStringLiteral(", macOS Light"));
            QMap<QString, QPair<double, QString>> worst;
            // In front, then with another window in front: a palette has a
            // set of colours for each (the bench: black on dark grey, behind).
            for (bool front : { true, false })
            {
                setInFront(front);
                sweep(worst);
            }
            const QString said = judge(where, worst);
            if (!said.isEmpty())
                bad << said;
            if (!shots.isEmpty())
            {
                QDir().mkpath(shots);
                m_app->resize(1440, 700);
                settle(60);
                m_app->grab(QRect(QPoint(0, m_app->height() - 40), QSize(m_app->width(), 40)))
                    .save(QDir(shots).filePath(QStringLiteral("footer-%1-macos-%2.png")
                                                   .arg(t.second, dark ? "dark" : "light")));
                m_app->resize(6000, 700);
                settle(60);
            }
        }
    QVERIFY2(bad.isEmpty(), qPrintable(QLatin1Char('\n') + bad.join(QLatin1Char('\n'))));
}

/* Not only the footer: toolbars, the Show Tree, the Workbench. The palette
   each button draws its words with, which no style can hide. */
void FooterContrast_Test::aToolButtonReadsBehindAnotherWindow()
{
    QStringList bad;
    int seen = 0, outside = 0;
    for (bool dark : { false, true })
        for (int i = 0; i < App::themeChoices().size(); ++i)
        {
            useTheme(i, dark);
            const QColor page = QApplication::palette().color(QPalette::Window);
            auto on = [&page](const QPalette &p, QPalette::ColorGroup g) {
                const QColor c = p.color(g, QPalette::ButtonText);
                const qreal a = c.alphaF();
                return contrast(QColor::fromRgbF(c.redF() * a + page.redF() * (1 - a),
                                                 c.greenF() * a + page.greenF() * (1 - a),
                                                 c.blueF() * a + page.blueF() * (1 - a)), page);
            };
            for (QToolButton *b : m_app->findChildren<QToolButton *>())
            {
                // One with a stylesheet of its own has its own colours.
                if (!b->styleSheet().isEmpty())
                    continue;
                ++seen;
                if (!m_app->statusBar()->isAncestorOf(b))
                    ++outside;
                const QPalette p = b->palette();
                const double front = on(p, QPalette::Active), behind = on(p, QPalette::Inactive),
                             off = on(p, QPalette::Disabled);
                if (behind < qMin(4.5, front) || off >= front)
                    bad << QStringLiteral("theme %1, macOS %2, %3 \"%4\": in front %5, behind %6, disabled %7")
                               .arg(i).arg(dark ? "Dark" : "Light", b->objectName(), b->text())
                               .arg(front, 0, 'f', 2).arg(behind, 0, 'f', 2).arg(off, 0, 'f', 2);
            }
        }
    qInfo() << "tool buttons checked:" << seen << "outside the footer:" << outside;
    QVERIFY(outside >= 100);
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("%1 bad:\n").arg(bad.size()) + QStringList(bad.mid(0, 25)).join(QLatin1Char('\n'))));
}

/* macOS going from Light to Dark: one pass, the theme kept, and nothing at all
   on a theme of the app's own. */
void FooterContrast_Test::aMacOSSwitchAppliesTheThemeOnce()
{
#if !defined(Q_OS_MACOS)
    QSKIP("macOS only");
#else
    struct Changes : public QObject
    {
        int count = 0;
        int sheets = 0;         // applyTheme() sets the window's sheet once
        bool eventFilter(QObject *, QEvent *e) override
        {
            sheets += e->type() == QEvent::StyleChange ? 1 : 0;
            count += e->type() == QEvent::ApplicationPaletteChange ? 1 : 0;
            return false;
        }
    } changes;
    QStyleHints *hints = QGuiApplication::styleHints();
    QSignalSpy schemes(hints, &QStyleHints::colorSchemeChanged);
    m_app->installEventFilter(&changes);

    // Qt delivers a palette change some events later: wait until it is quiet.
    auto quiet = [&changes]() {
        int was = -1;
        while (was != changes.count)
        {
            was = changes.count;
            settle(150);
        }
    };

    useTheme(App::ThemeBlue, false);
    quiet();
    changes.count = changes.sheets = 0;
    emit hints->colorSchemeChanged(Qt::ColorScheme::Dark);
    settle(200);
    QCOMPARE(changes.count, 0);
    QCOMPARE(changes.sheets, 0);
    QCOMPARE(m_app->m_theme, int(App::ThemeBlue));
    QCOMPARE(QApplication::palette().color(QPalette::Window),
             App::themePalette(App::ThemeBlue, m_native).color(QPalette::Window));

    // Default picked later: read afresh then, not the palette from before.
    m_app->m_theme = App::ThemeDefault;
    m_app->m_defaultPalette.setColor(QPalette::Window, Qt::magenta);
    m_app->applyTheme();
    QVERIFY(QApplication::palette().color(QPalette::Window) != QColor(Qt::magenta));

    // On Default: worked out again, every widget has it (the stylesheet holds
    // a widget's colours until it is set again), the chips read on it, and
    // that is the end of it. Once: what one applyTheme() does, measured first.
    useTheme(App::ThemeDefault, true);
    quiet();
    s_macDark = false;
    changes.sheets = 0;
    m_app->m_defaultPaletteStale = true;
    m_app->applyTheme();
    quiet();
    const int once = changes.sheets;
    QVERIFY(once > 0);
    useTheme(App::ThemeDefault, true);
    quiet();
    changes.sheets = 0;
    QVERIFY(m_app->statusBar()->palette().color(QPalette::Window).lightness() < 80);
    s_macDark = false;
    emit hints->colorSchemeChanged(Qt::ColorScheme::Light);
    QTRY_VERIFY(m_app->statusBar()->palette().color(QPalette::Window).lightness() > 180);
    QCOMPARE(m_app->statusBar()->palette().color(QPalette::Window),
             QApplication::palette().color(QPalette::Window));
    quiet();
    QCOMPARE(changes.sheets, once);
    m_app->m_statusOverridesChip->setText(QStringLiteral("Overrides"));
    m_app->m_statusOverridesChip->show();
    QMap<QString, QPair<double, QString>> worst;
    measure(QStringLiteral("macOS gone Light"), worst);
    QVERIFY(worst.contains(QStringLiteral("footerVenue")) && worst.contains(QStringLiteral("footerStage"))
            && worst.contains(QStringLiteral("footerOverrides")));
    for (auto it = worst.cbegin(); it != worst.cend(); ++it)
        QVERIFY2(it.value().first >= 4.5, qPrintable(it.key() + QLatin1Char(' ') + it.value().second));
    changes.count = 0;
    settle(300);
    QCOMPARE(changes.count, 0);
    QCOMPARE(schemes.count(), 2);       // only the two sent here
    QCOMPARE(m_app->m_theme, int(App::ThemeDefault));

    // An ordinary palette change does not read it again.
    const QPalette native = m_app->m_defaultPalette;
    QPalette other = QApplication::palette();
    other.setColor(QPalette::Highlight, Qt::magenta);
    QApplication::setPalette(other);
    settle(100);
    QCOMPARE(QApplication::palette().color(QPalette::Highlight), QColor(Qt::magenta));
    QVERIFY(m_app->m_defaultPalette == native);
#endif
}

void FooterContrast_Test::everyChipReadsInBlind()
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    auto off = qScopeGuard([iom]() { iom->setOutputInhibited(false); });
    QStringList bad;
    for (int theme : { int(App::ThemeQLCOriginal), int(App::ThemeVSCodeDark) })
    {
        useTheme(theme, false);
        iom->setOutputInhibited(true);
        m_app->updateBlindLook();
        QMap<QString, QPair<double, QString>> worst;
        sweep(worst);
        const QString said = judge(QStringLiteral("Blind, theme %1").arg(theme), worst);
        if (!said.isEmpty())
            bad << said;
        iom->setOutputInhibited(false);
        m_app->updateBlindLook();
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QLatin1Char('\n') + bad.join(QLatin1Char('\n'))));
}

void FooterContrast_Test::theVenueChipFollowsSwitchVenue()
{
    useTheme(App::ThemeVSCodeDark, false);
    VenueCorrections *vc = m_app->doc()->programmer()->venueCorrections();
    QTemporaryDir dir;
    auto back = qScopeGuard([vc]() {
        vc->setActiveVenue(QString());
        vc->reset();
    });
    vc->setShowFile(dir.filePath(QStringLiteral("Tour.qlcc")), false);
    const QString lincoln = vc->addVenue(QStringLiteral("Lincoln HS"));
    const QString kennedy = vc->addVenue(QStringLiteral("Kennedy MS"));
    QVERIFY(!lincoln.isEmpty() && !kennedy.isEmpty());

    VenueChip *chip = m_app->m_venueChip;
    QVERIFY(chip != nullptr && chip->isVisible());
    auto pixels = [this, chip]() {
        return m_app->grab(QRect(chip->mapTo(m_app, QPoint(0, 0)), chip->size())).toImage();
    };
    // As the operator does it: the chip clicked, Switch Venue ▸ the name.
    auto pick = [chip](const QString &name) {
        chip->click();
        QMenu *menu = chip->menu();
        QAction *found = nullptr;
        if (menu != nullptr)
            if (QMenu *sw = menu->findChild<QMenu *>(QStringLiteral("venueSwitchMenu")))
                for (QAction *a : sw->actions())
                    if (a->text() == name || (name.isEmpty() && a->text().startsWith(QLatin1String("None"))))
                        found = a;
        if (found != nullptr)
            found->trigger();
        if (menu != nullptr)
            menu->close();
        return found != nullptr;
    };

    QCOMPARE(chip->text(), QStringLiteral("Set Venue…"));
    settle();
    const QImage none = pixels();
    QVERIFY(pick(lincoln));
    QCOMPARE(chip->text(), QStringLiteral("Venue: Lincoln HS"));        // at once, no event loop
    settle();
    const QImage a = pixels();
    QVERIFY(a != none);
    QVERIFY(pick(kennedy));
    QCOMPARE(chip->text(), QStringLiteral("Venue: Kennedy MS"));
    QVERIFY(chip->toolTip().contains(QStringLiteral("Kennedy MS")));
    settle();
    QVERIFY(pixels() != a);
    QVERIFY(pick(QString()));
    QCOMPARE(chip->text(), QStringLiteral("Set Venue…"));
    settle();
    QCOMPARE(pixels().size(), none.size());
}

/* The bench, build 6667: macOS in Dark, the Default theme, another window in
   front -- the venue chip and the next cue black on dark grey. Last, so that a
   gate's log always has it. */
void FooterContrast_Test::theBenchVenueAndCueReadBehindAnotherWindow()
{
    useTheme(App::ThemeDefault, true);
    m_app->m_statusStandby->setText(QStringLiteral("Next: 5 Chorus"));
    QStringList said;
    bool reads = true;
    for (bool front : { true, false })
    {
        setInFront(front);
        m_app->m_statusStandby->show();
        m_app->m_venueChip->show();
        QMap<QString, QPair<double, QString>> worst;
        measure(front ? QStringLiteral("in front") : QStringLiteral("behind another window"), worst);
        for (const char *name : { "footerVenue", "footerStandby" })
        {
            const QPair<double, QString> at = worst.value(QLatin1String(name));
            reads = reads && at.first >= 4.5;
            said << QStringLiteral("%1 %2:1, %3").arg(QLatin1String(name)).arg(at.first, 0, 'f', 2).arg(at.second);
        }
    }
    QVERIFY2(reads, qPrintable(said.join(QStringLiteral("; "))));
}

/* The worst of @p host's labels, their words as blocks: a block's pixel
   against its label's own corner. */
static double worstLabel(QWidget *host, QString *which, int *seen)
{
    host->ensurePolished();
    QList<QPair<QLabel *, QString>> labels;
    for (QLabel *l : host->findChildren<QLabel *>())
        if (!l->text().isEmpty() && !l->isHidden() && l->width() >= 12 && l->height() >= 8)
            labels << qMakePair(l, l->text());
    for (const auto &l : labels)
        l.first->setText(QString(QChar(0x2588)));
    const QImage img = host->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const qreal dpr = img.devicePixelRatio();
    double worst = 99.0;
    for (const auto &l : labels)
    {
        const QRect r(l.first->mapTo(host, QPoint(0, 0)), l.first->size());
        const QRect px = QRect(QPoint(qCeil(r.left() * dpr), qCeil(r.top() * dpr)),
                               QPoint(qFloor(r.right() * dpr), qFloor(r.bottom() * dpr))).intersected(img.rect());
        l.first->setText(l.second);
        if (px.width() < 12 || px.height() < 8)
            continue;
        const QColor back(img.pixel(px.left() + 1, px.center().y()));
        double best = 1.0;
        for (int y = px.top(); y <= px.bottom(); ++y)
            for (int x = px.left(); x <= px.right(); ++x)
                best = qMax(best, contrast(QColor(img.pixel(x, y)), back));
        ++*seen;
        if (best < worst)
        {
            worst = best;
            *which = QStringLiteral("\"%1\" on %2").arg(l.second, back.name());
        }
    }
    return worst;
}

void FooterContrast_Test::theFaderStripsNumbersRead()
{
    Doc *doc = m_app->doc();
    Fixture *fx = new Fixture(doc);
    fx->setName(QStringLiteral("Six"));
    fx->setChannels(6);
    QVERIFY(doc->addFixture(fx));
    auto back = qScopeGuard([doc, fx, this]() {
        doc->deleteFixture(fx->id());
        useTheme(App::ThemeDefault, false);
    });
    for (int theme : { int(App::ThemeDefault), int(App::ThemeVSCodeDark), int(App::ThemeRedShift) })
    {
        useTheme(theme, false);
        QWidget host;
        host.resize(900, 420);
        QHBoxLayout *row = new QHBoxLayout(&host);
        GrandMasterSlider *gm = new GrandMasterSlider(&host, doc->inputOutputMap());
        FixtureConsole *console = new FixtureConsole(&host, doc, FixtureConsole::GroupOdd, false);
        console->setFixture(fx->id());
        // A fader as Simple Desk makes one, in its own strip.
        SimpleDesk *desk = SimpleDesk::instance();
        QVERIFY(desk != nullptr);
        ConsoleChannel *fader = new ConsoleChannel(&host, doc, fx->id(), 0, false);
        fader->setChannelStyleSheet(desk->restStyle(fx->universeAddress()));
        row->addWidget(gm);
        row->addWidget(fader);
        row->addWidget(console, 1);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        for (QWidget *w : { static_cast<QWidget *>(gm), static_cast<QWidget *>(fader), static_cast<QWidget *>(console) })
        {
            QString which;
            int seen = 0;
            const double got = worstLabel(w, &which, &seen);
            QVERIFY2(seen > 0, w->metaObject()->className());
            QVERIFY2(got >= 4.5, qPrintable(QStringLiteral("theme %1, %2: %3 is %4:1").arg(theme)
                         .arg(QLatin1String(w->metaObject()->className()), which).arg(got, 0, 'f', 2)));
        }
    }
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    FooterContrast_Test test;
    return QTest::qExec(&test, argc, argv);
}
