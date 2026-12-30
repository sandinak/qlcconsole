/*
  qlcconsole
  settingswindow_test.cpp

  Copyright (c) qlcconsole contributors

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

#include <QtTest>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QProxyStyle>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QSettings>
#include <QSpinBox>
#include <QSysInfo>
#include <QTextDocument>
#include <QScrollArea>
#include <QToolButton>
#include <QPainter>
#include <QXmlStreamReader>

#include "settingswindow_test.h"

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "appsettings.h"
#include "commandkeys.h"
#include "fieldrow.h"
#include "footerbar.h"
#include "helpbrowser.h"
#undef protected
#undef private
#include "inputoutputmap.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "messagelog.h"
#include "monitorproperties.h"
#include "networkpicture.h"
#include "networkroute.h"
#include "networktopology.h"
#include "phonesheetdialog.h"
#include "qlcfile.h"
#include "phonewifi.h"
#include "settingspage.h"
#include "settingssidebar.h"
#include "showfeatures.h"
#include "showlevel.h"
#include "outputpatch.h"
#include "showwebaccess.h"
#include "webpageshere.h"
#include "doc.h"

typedef NetworkRoute::LocalAddress LA;

/** This computer's networks, for as long as it lives */
class Networks
{
public:
    explicit Networks(const QList<LA> &list) { set(list); }
    ~Networks() { NetworkRoute::setResolverForTest(nullptr, nullptr); }
    static LA one(const char *iface, const char *ip, int prefix)
    {
        LA a;
        a.iface = QLatin1String(iface);
        a.ip = QHostAddress(QLatin1String(ip));
        a.prefix = prefix;
        return a;
    }
    void set(const QList<LA> &list)
    {
        NetworkRoute::setResolverForTest([list]() { return list; }, [list](const QHostAddress &to) {
            for (const LA &a : list)
                if (to.isInSubnet(a.ip, a.prefix))
                    return a.ip;
            return QHostAddress();
        });
    }
};

/** The Art-Net plugin, played by the engine's stub: nothing is ever sent */
static IOPluginStub *artNetStub(App *app, const QStringList &lines)
{
    IOPluginCache *cache = app->doc()->ioPluginCache();
    if (cache->plugin(QStringLiteral("I/O Plugin Stub")) == nullptr && cache->plugin(QStringLiteral("ArtNet")) == nullptr)
    {
        QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
        dir.setFilter(QDir::Files);
        dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        cache->load(dir);
    }
    QLCIOPlugin *found = cache->plugin(QStringLiteral("I/O Plugin Stub"));
    IOPluginStub *stub = static_cast<IOPluginStub *>(found != nullptr ? found
                                                                      : cache->plugin(QStringLiteral("ArtNet")));
    if (stub == nullptr)
        return nullptr;
    stub->m_nameOverride = QStringLiteral("ArtNet");
    stub->m_lineNames = lines;
    return stub;
}

/** Universes patched as a show's file has them */
static bool patch(App *app, const QString &outputs)
{
    QXmlStreamReader xml(QStringLiteral("<InputOutputMap>\n%1\n</InputOutputMap>\n").arg(outputs));
    xml.readNextStartElement();
    return app->doc()->inputOutputMap()->loadXML(xml);
}

static QString universe(int id, const QString &uid, const QString &network)
{
    return QStringLiteral("<Universe Name=\"U%1\" ID=\"%2\"><Output Plugin=\"ArtNet\" UID=\"%3\" Line=\"0\" "
                          "Network=\"%4\"/></Universe>").arg(id + 1).arg(id).arg(uid, network);
}

/** Every page of Settings as a picture, for the eye (QLC_SHOT_DIR) */
static void shoot(QWidget *w, const QString &name)
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        return;
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    QCoreApplication::processEvents();
    if (w->width() < 1000)
        w->resize(1060, w->height());
    QCoreApplication::processEvents();
    QVERIFY(w->grab().save(out.absoluteFilePath(name + QStringLiteral(".png"))));
}

/** Answer the next message box, and keep what it asked */
static void answerBox(QMessageBox::StandardButton with, QString *asked = nullptr)
{
    QTimer::singleShot(50, qApp, [with, asked]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY2(box != nullptr, "nothing was asked");
        if (asked != nullptr)
            *asked = box->text();
        QAbstractButton *b = box->button(with);
        QVERIFY(b != nullptr);
        b->click();
    });
}

static QStringList titles(const AppSettings &dlg, const QStringList &ids)
{
    QStringList out;
    for (const QString &id : ids)
        out << dlg.pageTitle(id);
    return out;
}

void SettingsWindow_Test::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings().clear();
    m_app = new App();
    m_app->init();
    m_app->resize(1280, 800);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
}

void SettingsWindow_Test::cleanupTestCase()
{
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
}

void SettingsWindow_Test::init()
{
    m_app->clearDocument();
    ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    m_app->doc()->resetModified();
}

void SettingsWindow_Test::theSectionsAreUnderTheirPages()
{
    AppSettings dlg(m_app);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    SettingsSidebar *list = dlg.sidebar();
    const QString performance = QStringLiteral("performance"), updates = QStringLiteral("updates");
    QStringList parts({ "tuningCheck", "tuningOperate", "tuningOutput", "settingsEngine" });
    QStringList partNames({ "System Check", "During Operate", "DMX Output", "Engine" });
    // Windows has one way to run the universe threads, so no DMX Output to choose from: not on the page, nor here.
    const QComboBox *threads = dlg.page(performance)->findChild<QComboBox *>(QStringLiteral("tuningUniverseThreads"));
    QVERIFY(threads != nullptr);
    if (threads->count() <= 1)
    {
        parts.removeAt(2);
        partNames.removeAt(2);
    }
    QCOMPARE(list->sectionsOf(performance), parts);
    const QTreeWidgetItem *page = nullptr, *computer = nullptr;
    QCOMPARE(list->topLevelItemCount(), 3);
    for (int i = 0; i < list->topLevelItemCount(); ++i)
    {
        // A top is unfolded as the window opens, its own sections first.
        const QTreeWidgetItem *top = list->topLevelItem(i);
        QVERIFY(top->isExpanded());
        if (top->text(0) == QStringLiteral("This Computer"))
            computer = top;
        for (int j = 0; j < top->childCount(); ++j)
        {
            // One section alone is the page, and isn't said twice.
            QVERIFY2(top->child(j)->childCount() != 1, qPrintable(top->child(j)->text(0)));
            if (top->child(j)->text(0) == QStringLiteral("Performance"))
                page = top->child(j);
        }
    }
    QVERIFY(page != nullptr && computer != nullptr && page->parent() == computer);
    QCOMPARE(computer->child(0)->text(0), QStringLiteral("Timeline Click"));
    QStringList names;
    for (int i = 0; i < page->childCount(); ++i)
        names << page->child(i)->text(0);
    QCOMPARE(names, partNames);

    // The page in front is unfolded, and folds again as another is picked.
    auto click = [list](const QTreeWidgetItem *it) {
        list->scrollToItem(it);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(it).center());
    };
    QVERIFY(!page->isExpanded());
    click(page);
    QCOMPARE(dlg.currentPage(), performance);
    QVERIFY(page->isExpanded());
    QVERIFY(list->currentSection().isEmpty());
    // A section: its page, with that box in view and outlined.
    dlg.resize(1000, 460);
    SettingsSection *engine = dlg.page(performance)->findChild<SettingsSection *>(QStringLiteral("settingsEngine"));
    QVERIFY(engine != nullptr);
    QVERIFY(engine->visibleRegion().isEmpty());
    click(page->child(page->childCount() - 1));
    QCOMPARE(dlg.currentPage(), performance);
    QCOMPARE(list->currentSection(), QStringLiteral("settingsEngine"));
    QVERIFY(engine->isPicked());
    QVERIFY(!engine->visibleRegion().isEmpty());
    shoot(&dlg, QStringLiteral("section-picked"));
    click(page->child(0));
    QVERIFY(!engine->isPicked());
    dlg.showPage(updates);
    QVERIFY(!page->isExpanded());

    // A top is a page like the others: what belongs to the whole of it.
    click(computer);
    QCOMPARE(dlg.currentPage(), QStringLiteral("computer"));
    QVERIFY(dlg.page(QStringLiteral("computer"))->isVisible());
    QVERIFY(computer->isExpanded());
    shoot(&dlg, QStringLiteral("top-picked"));
    click(computer->child(0));
    QCOMPARE(dlg.currentPage(), QStringLiteral("computer"));
    QCOMPARE(list->currentSection(), QStringLiteral("settingsTimelineClick"));
    // One a page is folded away in opens again for it.
    list->topLevelItem(2)->setExpanded(false);
    dlg.showPage(QStringLiteral("hazards"));
    QVERIFY(list->topLevelItem(2)->isExpanded());

    // Unfolded or folded by hand, it is left so.
    list->unfoldAll();
    QVERIFY(page->isExpanded());
    click(page->child(1));
    dlg.showPage(updates);
    QVERIFY(page->isExpanded());
    dlg.showPage(performance, QStringLiteral("tuningOperate"));
    list->foldAll();
    QVERIFY(!page->isExpanded() && !computer->isExpanded());
    QCOMPARE(list->currentPage(), performance);
    QVERIFY(list->currentSection().isEmpty());
    QCOMPARE(dlg.currentPage(), performance);

    // Every section named there is a box on its page, in the page's order.
    for (const QString &id : dlg.pageIds())
    {
        dlg.showPage(id);
        int above = -1;
        for (const QString &name : list->sectionsOf(id))
        {
            const SettingsSection *box = dlg.page(id)->findChild<SettingsSection *>(name);
            QVERIFY2(box != nullptr && box->isVisible(), qPrintable(id + QLatin1Char('/') + name));
            const int y = box->mapTo(dlg.page(id), QPoint(0, 0)).y();
            QVERIFY2(y > above, qPrintable(id + QLatin1Char('/') + name));
            above = y;
        }
    }
}

void SettingsWindow_Test::thePagesAreInThreeGroupsByName()
{
    AppSettings dlg(m_app);
    QStringList ids = dlg.pageIds();
    const bool ai = ids.removeOne(QStringLiteral("ai"));
    QCOMPARE(ids, QStringList({ "app", "appearance", "editing",
                                "computer", "surfaces", "network", "performance", "updates",
                                "show", "crew", "hazards", "operate", "output", "shownetwork", "tabs", "teaching",
                                "webpages" }));
    // Alphabetical under each top, as they read.
    for (const QStringList &group : { ids.mid(1, 2), ids.mid(4, 4), ids.mid(9) })
    {
        QStringList sorted = titles(dlg, group);
        std::sort(sorted.begin(), sorted.end(),
                  [](const QString &a, const QString &b) { return QString::localeAwareCompare(a, b) < 0; });
        QCOMPARE(titles(dlg, group), sorted);
    }
    QCOMPARE(titles(dlg, ids.mid(3, 5)), QStringList({ "This Computer", "Control Surfaces", "Network", "Performance",
                                                       "Updates & Security" }));
    if (ai)
        QCOMPARE(dlg.pageIds().at(1), QStringLiteral("ai"));
    QCOMPARE(dlg.currentPage(), QStringLiteral("app"));         // the first, when none is asked for
    // Each opens from the sidebar, and only it shows.
    for (const QString &id : dlg.pageIds())
    {
        dlg.showPage(id);
        QCOMPARE(dlg.currentPage(), id);
        QCOMPARE(dlg.sidebar()->currentPage(), id);
        for (const QString &other : dlg.pageIds())
            QCOMPARE(dlg.page(other)->parentWidget()->isHidden(), other != id);
    }
}

/* On a Mac the frame of a box is all of it, its title too: the outline of the section picked ran through that. */
void SettingsWindow_Test::theOutlineLeavesTheTitleBe()
{
    class Style final : public QProxyStyle
    {
    public:
        bool wholeBox = false;
        mutable QRect words;
        QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl part, const QWidget *w) const override
        {
            const QRect r = QProxyStyle::subControlRect(control, option, part, w);
            if (control == CC_GroupBox && part == SC_GroupBoxLabel)
                words = r;
            return wholeBox && control == CC_GroupBox && part == SC_GroupBoxFrame ? option->rect : r;
        }
    };
    Style style;
    for (bool whole : { false, true })
    {
        style.wholeBox = whole;
        QWidget page;
        SettingsSection section(QStringLiteral("Command Line"), &page);
        section.setStyle(&style);
        section.resize(300, 120);
        page.resize(300, 120);
        const QImage was = page.grab().toImage();
        section.setPicked(true);
        const QImage is = page.grab().toImage();
        QVERIFY(style.words.width() > 20 && style.words.height() > 5);
        const QRect title(0, 0, was.width(), qRound((style.words.bottom() + 1) * was.devicePixelRatio()));
        QVERIFY2(was.copy(title) == is.copy(title), whole ? "the whole box is its frame" : "this computer's own style");
        QVERIFY(was != is);
    }
}

void SettingsWindow_Test::theHeadingsNameTheShowAndTheComputer()
{
    {
        AppSettings dlg(m_app);
        QCOMPARE(dlg.sidebar()->headingLine(QStringLiteral("show")), QStringLiteral("New show, not saved yet"));
        const QString host = QSysInfo::machineHostName().section(QLatin1Char('.'), 0, 0);
        if (!host.isEmpty())
            QCOMPARE(dlg.sidebar()->headingLine(QStringLiteral("computer")), host);
    }
    const QString file = m_dir.filePath(QStringLiteral("Spring Musical.qlcc"));
    QCOMPARE(m_app->saveXML(file), QFile::NoError);
    AppSettings dlg(m_app);
    QCOMPARE(dlg.sidebar()->headingLine(QStringLiteral("show")), QStringLiteral("Spring Musical.qlcc"));
    QCOMPARE(dlg.sidebar()->headingTip(QStringLiteral("show")), QDir::toNativeSeparators(file));
}

void SettingsWindow_Test::aChangeAppliesAtOnceAndIsMarked()
{
    App::setReopenLastShow(false);
    AppSettings dlg(m_app);
    dlg.show();
    SettingsPage *page = dlg.page(QStringLiteral("app"));
    dlg.showPage(QStringLiteral("app"));
    QCheckBox *box = page->findChild<QCheckBox *>(QStringLiteral("settingsReopenLastShow"));
    QVERIFY(box != nullptr);
    QToolButton *back = page->backButton(box);
    QVERIFY(back != nullptr);
    QVERIFY(back->isHidden());
    const int before = dlg.changedCount(), here = page->changedCount();
    box->click();
    QVERIFY(App::reopenLastShow());             // now, with no OK
    QVERIFY(!back->isHidden());
    QVERIFY2(back->toolTip().contains(QStringLiteral("The default is: off")), qPrintable(back->toolTip()));
    QCOMPARE(dlg.changedCount(), before + 1);
    QCOMPARE(dlg.sidebar()->changedOf(QStringLiteral("app")), here + 1);
    back->click();
    QVERIFY(!App::reopenLastShow());
    QVERIFY(!box->isChecked());
    QVERIFY(back->isHidden());
    QCOMPARE(dlg.changedCount(), before);
}

void SettingsWindow_Test::theSearchFindsARowOnAnyPage()
{
    AppSettings dlg(m_app);
    dlg.show();
    const struct { const char *words; const char *page; const char *control; } finds[] = {
        { "tips", "appearance", "settingsShowTips" },
        { "units", "appearance", "settingsUnitsCombo" },
        { "rig network", "shownetwork", "settingsRigNetworks" },
        { "web port", "webpages", "settingsWebPort" },
        { "ssid", "network", "settingsWifiName" },
        { "locate", "editing", "" },
        { "vim", "editing", "settingsViKeys" },
        { "PIN", "operate", "" },
    };
    for (const auto &f : finds)
    {
        dlg.search(QLatin1String(f.words));
        const SettingsPage *page = dlg.page(QLatin1String(f.page));
        QVERIFY2(!page->parentWidget()->isHidden(), f.words);
        if (*f.control != 0)
        {
            const QWidget *w = page->findChild<QWidget *>(QLatin1String(f.control));
            QVERIFY2(w != nullptr, f.control);
            QVERIFY2(w->isVisibleTo(&dlg), f.words);
        }
        QVERIFY(dlg.currentPage().isEmpty());
    }
    dlg.search(QStringLiteral("no such thing"));
    QLabel *nothing = dlg.findChild<QLabel *>(QStringLiteral("settingsNothingFound"));
    QVERIFY(nothing->isVisible());
    // Esc ends the search first, then closes.
    dlg.showPage(QStringLiteral("editing"));
    dlg.search(QStringLiteral("tips"));
    QTest::keyClick(&dlg, Qt::Key_Escape);
    QVERIFY(dlg.isVisible());
    QCOMPARE(dlg.currentPage(), QStringLiteral("editing"));
    QTest::keyClick(&dlg, Qt::Key_Escape);
    QVERIFY(!dlg.isVisible());
}

void SettingsWindow_Test::changedOnlyGathersWhatIsOffItsDefault()
{
    App::setReopenLastShow(true);
    auto off = qScopeGuard([]() { App::setReopenLastShow(false); });
    m_app->doc()->webAccess()->setLogin(true);
    AppSettings dlg(m_app);
    dlg.show();
    dlg.showChangedOnly(true);
    const QWidget *reopen = dlg.findChild<QWidget *>(QStringLiteral("settingsReopenLastShow"));
    const QWidget *classic = dlg.findChild<QWidget *>(QStringLiteral("settingsNewShowsClassic"));
    const QWidget *login = dlg.findChild<QWidget *>(QStringLiteral("settingsWebLogin"));
    QVERIFY(reopen->isVisibleTo(&dlg));
    QVERIFY(login->isVisibleTo(&dlg));
    QVERIFY(!classic->isVisibleTo(&dlg));
}

/** Whether @a box's name is drawn in @a ink; @a rows: any of it below the name */
static bool drawnIn(QGroupBox *box, const QColor &ink, bool rows)
{
    const QImage img = box->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const int split = qRound(box->fontMetrics().height() * 1.4 * img.devicePixelRatio());
    for (int y = rows ? split : 0; y < (rows ? img.height() : split); ++y)
        for (int x = 0; x < img.width(); ++x)
        {
            const QColor c = img.pixelColor(x, y);
            if (qAbs(c.red() - ink.red()) + qAbs(c.green() - ink.green()) + qAbs(c.blue() - ink.blue()) < 24)
                return true;
        }
    return false;
}

/* UX-91: a box that only the Advanced level opens has its name in teal, once
   for all it holds, and says what it is for; and only what is Advanced's is
   in one (Universe threads is Standard's, Q343). */
void SettingsWindow_Test::whatIsAdvancedSaysSo()
{
    const int was = m_app->theme();
    auto back = qScopeGuard([this, was]() {
        m_app->setTheme(was);
        m_app->setWorkspaceView(App::ConsoleView);
        ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    });
    AppSettings dlg(m_app);
    dlg.show();
    const struct { const char *box; const char *page; } boxes[] = {
        { "settingsEngine", "performance" }, { "settingsEffects", "editing" }, { "settingsScripts", "updates" } };
    QStringList advanced;
    for (const SettingsSection *s : dlg.findChildren<SettingsSection *>())
        if (s->isAdvanced())
            advanced << s->objectName();
    QCOMPARE(QSet<QString>(advanced.begin(), advanced.end()).size(), int(std::size(boxes)));

    SettingsSection *plain = dlg.findChild<SettingsSection *>(QStringLiteral("tuningOperate"));
    QVERIFY(plain != nullptr);
    for (int theme : { int(App::ThemeDefault), int(App::ThemeVSCodeDark), int(App::ThemeRedShift) })
    {
        m_app->setTheme(theme);
        const QColor teal = AdvancedMark::ink();
        for (const auto &b : boxes)
        {
            dlg.showPage(QLatin1String(b.page));
            SettingsSection *box = dlg.findChild<SettingsSection *>(QLatin1String(b.box));
            QVERIFY2(box != nullptr && box->isAdvanced(), b.box);
            QVERIFY2(box->toolTip().startsWith(QStringLiteral("Advanced: ")), qPrintable(box->toolTip()));
            QVERIFY2(box->accessibleName().endsWith(QStringLiteral(", Advanced")), b.box);
            QVERIFY2(drawnIn(box, teal, false), qPrintable(QString("%1, theme %2").arg(b.box).arg(theme)));
            QVERIFY2(!drawnIn(box, teal, true), qPrintable(QString("%1, theme %2").arg(b.box).arg(theme)));
        }
        dlg.showPage(QStringLiteral("performance"));
        QVERIFY(!drawnIn(plain, teal, false));
        shoot(&dlg, QStringLiteral("performance-advanced-%1").arg(theme));
    }

    // Standard: the three are greyed and name the level; nothing else on the page is.
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    for (const auto &b : boxes)
    {
        const SettingsSection *box = dlg.findChild<SettingsSection *>(QLatin1String(b.box));
        QVERIFY2(!box->isEnabled() && box->toolTip().contains(QStringLiteral("Advanced level")), b.box);
    }
    const QWidget *threads = dlg.findChild<QWidget *>(QStringLiteral("tuningUniverseThreads"));
    QVERIFY(threads != nullptr);
    QVERIFY(threads->parentWidget()->isEnabledTo(&dlg));
    QVERIFY(plain->isEnabledTo(&dlg));
    shoot(&dlg, QStringLiteral("performance-standard"));
    // Classic QLC+ has no levels: a plain name.
    ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    m_app->setTheme(was);
    m_app->setWorkspaceView(App::ClassicView);
    QVERIFY(!drawnIn(dlg.findChild<SettingsSection *>(QStringLiteral("settingsEngine")), AdvancedMark::ink(), false));
}

/* The one feature that starts off, unless the show uses it: ↺ goes by that. */
void SettingsWindow_Test::theCommandLinesKeys()
{
    CommandKeys::setStyles(CommandKeys::defaultStyles());
    const auto back = qScopeGuard([]() { CommandKeys::setStyles(CommandKeys::defaultStyles()); });
    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("editing"));
    SettingsPage *page = dlg.page(QStringLiteral("editing"));
    QCheckBox *emacs = page->findChild<QCheckBox *>(QStringLiteral("settingsEmacsKeys"));
    QCheckBox *vi = page->findChild<QCheckBox *>(QStringLiteral("settingsViKeys"));
    QVERIFY(emacs != nullptr && vi != nullptr);
    // What this computer starts with is no change.
    QCOMPARE(emacs->isChecked(), CommandKeys::control() == Qt::MetaModifier);
    QVERIFY(!vi->isChecked());
    QVERIFY(page->backButton(emacs)->isHidden());
    QVERIFY(page->backButton(vi)->isHidden());
    // Both at once: not one or the other.
    if (!emacs->isChecked())
        emacs->click();
    vi->click();
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Emacs | CommandKeys::Vi));
    QVERIFY(emacs->isChecked());
    // In the command lines that are open, now.
    const QList<QLabel *> modes = m_app->findChildren<QLabel *>(QStringLiteral("commandKeysMode"));
    QVERIFY(modes.count() >= 2);
    for (const QLabel *mode : modes)
        QVERIFY(!mode->isHidden());
    emacs->click();
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Vi));
    emacs->click();
    page->backButton(vi)->click();
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Emacs));
    for (const QLabel *mode : modes)
        QVERIFY(mode->isHidden());
}

void SettingsWindow_Test::blockingIsMarkedAgainstHowTheShowStarts()
{
    const struct { bool uses; const char *says; } shows[] = { { false, "The default is: off" },
                                                              { true, "The default is: on" } };
    for (const auto &s : shows)
    {
        m_app->clearDocument();
        if (s.uses)
        {
            ShowFeatures::instance()->setOn(ShowFeatures::Blocking, true);
            QVERIFY(m_app->doc()->monitorProperties()->addBlockingSet(QStringLiteral("Apron number")) != 0);
            const QString file = m_dir.filePath(QStringLiteral("blocking.qlcc"));
            QCOMPARE(m_app->saveXML(file), QFile::NoError);
            m_app->clearDocument();
            QCOMPARE(m_app->loadXML(file), QFile::NoError);
        }
        AppSettings dlg(m_app);
        dlg.show();
        dlg.showPage(QStringLiteral("tabs"));
        SettingsPage *page = dlg.page(QStringLiteral("tabs"));
        QCheckBox *box = page->findChild<QCheckBox *>(QStringLiteral("settingsFeatureBlocking"));
        QVERIFY(box != nullptr);
        QToolButton *back = page->backButton(box);
        QCOMPARE(box->isChecked(), s.uses);
        QVERIFY(back->isHidden());
        QCOMPARE(page->changedCount(), 0);
        box->click();
        QCOMPARE(ShowFeatures::isOn(ShowFeatures::Blocking), !s.uses);
        QVERIFY(!back->isHidden());
        QVERIFY2(back->toolTip().contains(QLatin1String(s.says)), qPrintable(back->toolTip()));
        QCOMPARE(page->changedCount(), 1);
        back->click();
        QCOMPARE(ShowFeatures::isOn(ShowFeatures::Blocking), s.uses);
        QCOMPARE(box->isChecked(), s.uses);
        QVERIFY(back->isHidden());
        m_app->doc()->resetModified();
    }
}

void SettingsWindow_Test::theShowsPagesAreReadOnlyInOperate()
{
    AppSettings dlg(m_app);
    dlg.show();
    QVERIFY(!dlg.page(QStringLiteral("output"))->isReadOnly());
    m_app->doc()->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_app->doc()->setMode(Doc::Design); });
    for (const QString &id : { QStringLiteral("operate"), QStringLiteral("output"), QStringLiteral("hazards"),
                               QStringLiteral("crew"), QStringLiteral("teaching"), QStringLiteral("tabs") })
        QVERIFY2(dlg.page(id)->isReadOnly(), qPrintable(id));
    // Its networks stay: adding the one it is on lets held output go.
    QVERIFY(!dlg.page(QStringLiteral("shownetwork"))->isReadOnly());
    QVERIFY(!dlg.page(QStringLiteral("appearance"))->isReadOnly());
    QCheckBox *open = dlg.findChild<QCheckBox *>(QStringLiteral("settingsAutoOpenShutters"));
    QVERIFY(!open->isEnabled());
    // What only opens a window to read stays.
    QVERIFY(dlg.findChild<QPushButton *>(QStringLiteral("settingsEditHazards"))->isEnabled());
}

void SettingsWindow_Test::settingsOpensOverARunningShow()
{
    m_app->doc()->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_app->doc()->setMode(Doc::Design); });
    AppSettings *dlg = m_app->openSettings(QStringLiteral("network"));
    QVERIFY(dlg != nullptr);
    QVERIFY(dlg->isVisible());
    QVERIFY(!dlg->isModal());                   // GO is never behind it
    QCOMPARE(m_app->openSettings(QStringLiteral("updates")), dlg);      // one window
    QCOMPARE(dlg->currentPage(), QStringLiteral("updates"));
    // The footer's rig network chip: the picture, or the show's networks when it has none.
    QLabel *chip = m_app->findChild<QLabel *>(QStringLiteral("footerRigNetwork"));
    QVERIFY(chip != nullptr);
    InputOutputMap *io = m_app->doc()->inputOutputMap();
    const QStringList had = io->rigNetworks();
    auto back = qScopeGuard([io, had]() { io->setRigNetworks(had); });
    io->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    QTest::mousePress(chip, Qt::LeftButton);
    QCOMPARE(dlg->currentPage(), QStringLiteral("network"));
    io->setRigNetworks({});
    QTest::mousePress(chip, Qt::LeftButton);
    QCOMPARE(dlg->currentPage(), QStringLiteral("shownetwork"));
    QPointer<AppSettings> gone(dlg);
    dlg->close();
    QTRY_VERIFY(gone.isNull());
}

void SettingsWindow_Test::everyPageHasItsHelp()
{
    AppSettings dlg(m_app);
    for (const QString &id : dlg.pageIds())
    {
        const QString topic = dlg.page(id)->property("helpTopic").toString();
        QVERIFY2(!topic.isEmpty(), qPrintable(id));
        dlg.showPage(id);
        QCOMPARE(dlg.property("helpTopic").toString(), topic);
    }

    // Each page's and each box's topic is a heading the help has.
    for (const QWidget *w : dlg.findChildren<QWidget *>())
    {
        const QString topic = w->property("helpTopic").toString();
        if (topic.isEmpty())
            continue;
        QFile help(QStringLiteral(":/help/") + topic.section(QLatin1Char('#'), 0, 0));
        QVERIFY2(help.open(QIODevice::ReadOnly), qPrintable(topic));
        const QString want = topic.section(QLatin1Char('#'), 1);
        bool found = want.isEmpty();
        for (const QString &line : QString::fromUtf8(help.readAll()).split(QLatin1Char('\n')))
            if (!found && line.startsWith(QLatin1Char('#')))
                found = HelpBrowser::headingSlug(line.section(QLatin1Char(' '), 1)
                                                     .replace(QLatin1String("&amp;"), QLatin1String("&"))) == want;
        QVERIFY2(found, qPrintable(w->objectName() + QStringLiteral(": ") + topic));
    }
}

/** The texts of a file, one paragraph, list item or table row (or one tr()
 *  text) each, and the line each starts on: bold marks away, wrapped lines
 *  joined */
static QList<QPair<int, QString>> texts(const QString &path)
{
    QList<QPair<int, QString>> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QString all = QString::fromUtf8(f.readAll());
    const bool code = path.endsWith(QLatin1String(".cpp"));
    static const QRegularExpression call(QStringLiteral("\\btrn?\\(\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)"));
    static const QRegularExpression piece(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    static const QRegularExpression paragraph(QStringLiteral(
        "[^\\n]*\\S[^\\n]*(?:\\n(?!\\s*(?:[-|>#]|\\d+\\.) )[^\\n]*\\S[^\\n]*)*"));
    QRegularExpressionMatchIterator it = (code ? call : paragraph).globalMatch(all);
    int line = 1, from = 0;
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        line += QStringView(all).mid(from, m.capturedStart() - from).count(QLatin1Char('\n'));
        from = m.capturedStart();
        QString text = m.captured(0);
        if (code)
        {
            text.clear();
            QRegularExpressionMatchIterator p = piece.globalMatch(m.captured(1));
            while (p.hasNext())
                text += p.next().captured(1);
        }
        out << qMakePair(line, text.remove(QLatin1Char('*')).replace(QLatin1String("&amp;"), QLatin1String("&"))
                                   .simplified());
    }
    return out;
}

void SettingsWindow_Test::everyPlaceNamedInSettingsIsThere()
{
    // Every page by its title, with what there is to read on it.
    AppSettings dlg(m_app);
    QHash<QString, QStringList> pages;
    auto plain = [](QString s) {
        s.replace(QLatin1String("&&"), QChar(1)).remove(QLatin1Char('&')).replace(QChar(1), QLatin1Char('&'));
        return s.trimmed();
    };
    for (const QString &id : dlg.pageIds())
    {
        QStringList &on = pages[dlg.pageTitle(id)];
        for (const QGroupBox *w : dlg.page(id)->findChildren<QGroupBox *>())
            on << plain(w->title());
        for (const QLabel *w : dlg.page(id)->findChildren<QLabel *>())
            on << plain(w->text());
        for (const QAbstractButton *w : dlg.page(id)->findChildren<QAbstractButton *>())
            on << plain(w->text());
        on.removeAll(QString());
    }
    if (!dlg.pageIds().contains(QStringLiteral("ai")))
        pages.insert(QStringLiteral("AI Assist"), QStringList());
    pages[QStringLiteral("qlcconsole")] << QStringLiteral("QLC+ 4");    // only where QLC+ 4 has left settings

    /* Not this window's: macOS's and Windows' own settings, the Virtual
       Console's, a look's Fade Settings ▸ button, Claude's and Companion's.
       Show Settings and Preferences are no windows any more (File ▸ Show
       Settings… opens this one at the show's pages). */
    static const QRegularExpression place(QStringLiteral(
        "(\\w+ |Console \\x{25B8} )?\\b(Settings|Preferences)\\x{2026}? \\x{25B8} "
        "(.*?)(?=$|(?:\\w+ |Console \\x{25B8} )?\\b(?:Settings|Preferences)\\x{2026}? \\x{25B8})"));
    static const QStringList others = { QStringLiteral("System "), QStringLiteral("Windows "), QStringLiteral("Fade "),
                                        QStringLiteral("Console \u25B8 ") };
    static const QStringList foreign = { QStringLiteral("System \u25B8 Power"), QStringLiteral("Windows Update"),
                                         QStringLiteral("Developer \u25B8 Edit Config"),
                                         QStringLiteral("Developer modules path") };
    auto starts = [](const QString &text, const QStringList &with) {
        for (const QString &w : with)
            if (text.startsWith(w))
                return w;
        return QString();
    };
    QStringList byLength = pages.keys();
    std::sort(byLength.begin(), byLength.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });

    QStringList bad;
    int named = 0;
    const QString repo = QStringLiteral(REPO_DIR);
    for (const char *root : { "/ui/src", "/engine/src", "/docs/features", "/docs/course" })
    {
        QDirIterator it(repo + QLatin1String(root), { QStringLiteral("*.cpp"), QStringLiteral("*.md") },
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QString path = it.next();
            for (const QPair<int, QString> &t : texts(path))
            {
                QRegularExpressionMatchIterator p = place.globalMatch(t.second);
                while (p.hasNext())
                {
                    const QRegularExpressionMatch m = p.next();
                    const QString rest = m.captured(3);
                    if (others.contains(m.captured(1)) || !starts(rest, foreign).isEmpty())
                        continue;
                    ++named;
                    const QString page = starts(rest, byLength);
                    bool there = m.captured(2) == QLatin1String("Settings") && m.captured(1) != QLatin1String("Show ")
                                 && !page.isEmpty();
                    const QString then = rest.mid(page.size());
                    if (there && then.startsWith(QStringLiteral(" \u25B8 ")) && !pages.value(page).isEmpty())
                        there = !starts(then.mid(3), pages.value(page)).isEmpty();
                    if (!there)
                        bad << QStringLiteral("%1:%2  %3").arg(path.mid(repo.size() + 1)).arg(t.first)
                                   .arg((m.captured(1) + m.captured(2) + QStringLiteral(" \u25B8 ") + rest).left(90));
                }
            }
        }
    }
    QVERIFY2(named > 200, qPrintable(QString::number(named)));
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\nnot a place in Settings:\n  ") + bad.join(QStringLiteral("\n  "))));
}

/*****************************************************************************
 * The network page
 *****************************************************************************/

void SettingsWindow_Test::thePictureSaysWhereEverythingGoes()
{
    Networks here({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    IOPluginStub *stub = artNetStub(m_app, { QStringLiteral("10.0.1.20") });
    QVERIFY(stub != nullptr);
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    QString xml;
    for (int u = 0; u < 5; ++u)
        xml += universe(u, QStringLiteral("10.0.1.20"), QStringLiteral("10.0.1.0/24"));
    QVERIFY(patch(m_app, xml));
    ioMap->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    NetworkTopology *nodes = m_app->doc()->networkTopology();
    NetworkNode node;
    node.name = QStringLiteral("Front truss node");
    node.ipHint = QStringLiteral("10.0.1.51");
    for (quint32 u = 0; u < 4; ++u)
    {
        NetworkPort port;
        port.universe = u;
        node.ports << port;
    }
    nodes->nodes() << node;
    ShowWebAccess *web = m_app->doc()->webAccess();
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY(web->setCrewNetwork(QStringLiteral("192.168.40.0/24")));

    const NetworkPicture::Model m = NetworkPicture::read(m_app->doc());
    const QString words = NetworkPicture::inWords(m).join(QLatin1Char('\n'));
    // The networks, and nothing of what is on them.
    QCOMPARE(m.networks.size(), 2);
    QCOMPARE(m.networks.at(0).network, QStringLiteral("10.0.1.0/24"));
    QVERIFY(m.networks.at(0).shows);
    QCOMPARE(m.networks.at(0).connections.first().address, QStringLiteral("10.0.1.20"));
    QCOMPARE(m.networks.at(0).sending, QList<int>({ 1, 2, 3, 4, 5 }));
    QCOMPARE(m.networks.at(0).dmx(), NetworkPicture::Sending);
    QVERIFY2(m.networks.at(0).web.contains(QStringLiteral("every page")), qPrintable(words));
    QVERIFY(!m.networks.at(0).join);
    QVERIFY(!m.networks.at(1).shows);
    QCOMPARE(m.networks.at(1).dmx(), NetworkPicture::Nothing);
    QVERIFY2(m.networks.at(1).web.contains(QStringLiteral("crew and spotters")), qPrintable(words));
    QVERIFY(m.networks.at(1).join);
    QVERIFY(m.note.isEmpty());
    QVERIFY2(words.contains(QStringLiteral("DMX: sending 5 universes. Sending: Universes 1 to 5")), qPrintable(words));
    QVERIFY2(!words.contains(QStringLiteral("Front truss node")), qPrintable(words));

    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("network"));
    const NetworkPicture *picture = dlg.findChild<NetworkPicture *>();
    QVERIFY(picture != nullptr && picture->isVisible());
    QVERIFY(picture->accessibleDescription().contains(QStringLiteral("Phones join here")));
    QVERIFY(dlg.findChild<QPushButton *>(QStringLiteral("settingsAllowDmxHere"))->isHidden()
            || !dlg.findChild<QPushButton *>(QStringLiteral("settingsAllowDmxHere"))->isVisible());
    shoot(&dlg, QStringLiteral("network-home"));

    // Each row opens what decides it: the show's networks, the phones'.
    QAbstractButton *lights = picture->findChild<QAbstractButton *>(QStringLiteral("networkDmx_10.0.1.0/24"));
    QVERIFY(lights != nullptr);
    QCOMPARE(lights->text(), QStringLiteral("DMX: sending 5 universes"));
    QVERIFY2(lights->toolTip().contains(QStringLiteral("Universes 1 to 5")), qPrintable(lights->toolTip()));
    QTest::mouseClick(lights, Qt::LeftButton);
    QCOMPARE(dlg.currentPage(), QStringLiteral("shownetwork"));
    dlg.showPage(QStringLiteral("network"));
    QAbstractButton *phones = picture->findChild<QAbstractButton *>(QStringLiteral("networkWeb_192.168.40.0/24"));
    QVERIFY(phones != nullptr);
    phones->setFocus();
    QTest::keyClick(phones, Qt::Key_Space);
    QCOMPARE(dlg.currentPage(), QStringLiteral("webpages"));

    /* A box patched by its name that has no address yet has nowhere to
       send, so it is on no network (it read as sending in 0.7's preview). */
    xml.replace(QStringLiteral("UID=\"10.0.1.20\" Line=\"0\" Network=\"10.0.1.0/24\""),
                QStringLiteral("UID=\"Porch strip\" Line=\"0\""));
    stub->m_lineNames = QStringList({ QStringLiteral("Porch strip") });
    QVERIFY(patch(m_app, xml));
    for (const NetworkPicture::Network &n : NetworkPicture::read(m_app->doc()).networks)
        QCOMPARE(n.dmx(), NetworkPicture::Nothing);

    QCOMPARE(NetworkPicture::universesText({ 5 }), QStringLiteral("Universe 5"));
    QCOMPARE(NetworkPicture::universesText({ 7, 6 }), QStringLiteral("Universes 6 and 7"));
    QCOMPARE(NetworkPicture::universesText({ 1, 2, 3, 4, 9, 11, 12 }), QStringLiteral("Universes 1 to 4, 9, 11 and 12"));
    nodes->reset();
}

void SettingsWindow_Test::thePictureSaysWhatIsHeldAndAllowsIt()
{
    // At school: the show is patched to its Wi-Fi, which is not the show's.
    Networks here({ Networks::one("en1", "10.4.12.7", 16) });
    QVERIFY(artNetStub(m_app, { QStringLiteral("10.4.12.7") }) != nullptr);
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    QVERIFY(patch(m_app, universe(0, QStringLiteral("10.4.12.7"), QStringLiteral("10.4.0.0/16"))));
    ioMap->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    QTRY_COMPARE(ioMap->transmitGateStatus().held, 1);
    const NetworkPicture::Model m = NetworkPicture::read(m_app->doc());
    QCOMPARE(m.networks.size(), 1);
    QCOMPARE(m.networks.at(0).held, QList<int>({ 1 }));
    QCOMPARE(m.networks.at(0).dmx(), NetworkPicture::Held);
    QVERIFY(!m.networks.at(0).why.isEmpty());
    QVERIFY(m.networks.at(0).here && !m.networks.at(0).shows);

    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("network"));
    QPushButton *allow = dlg.findChild<QPushButton *>(QStringLiteral("settingsAllowDmxHere"));
    QVERIFY(allow != nullptr && allow->isVisible());
    QCOMPARE(allow->text(), QStringLiteral("Allow DMX on 10.4.0.0/16…"));
    shoot(&dlg, QStringLiteral("network-held"));
    m_app->doc()->resetModified();
    answerBox(QMessageBox::No);
    allow->click();
    QCOMPARE(ioMap->rigNetworks(), QStringList({ QStringLiteral("10.0.1.0/24") }));
    QString asked;
    answerBox(QMessageBox::Yes, &asked);
    allow->click();
    QVERIFY2(asked.contains(QStringLiteral("10.4.0.0/16")), qPrintable(asked));
    QCOMPARE(ioMap->rigNetworks(), QStringList({ QStringLiteral("10.0.1.0/24"), QStringLiteral("10.4.0.0/16") }));
    QVERIFY(m_app->doc()->isModified());
    QTRY_VERIFY(!allow->isVisible());
    QTRY_COMPARE(dlg.findChild<NetworkPicture *>()->model().networks.at(0).dmx(), NetworkPicture::Sending);
    // Show Network's field has it too, and closing never writes back the list it had before.
    QCOMPARE(dlg.findChild<QLineEdit *>(QStringLiteral("settingsRigNetworks"))->text(),
             QStringLiteral("10.0.1.0/24, 10.4.0.0/16"));
    dlg.accept();
    QCOMPARE(ioMap->rigNetworks(), QStringList({ QStringLiteral("10.0.1.0/24"), QStringLiteral("10.4.0.0/16") }));
    QCOMPARE(ioMap->transmitGateStatus().held, 0);
}

void SettingsWindow_Test::eachConnectionSendsOrDoesNot()
{
    // The cable and the Wi-Fi, both on the show's networks, patched to the Wi-Fi.
    Networks here({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    QVERIFY(artNetStub(m_app, { QStringLiteral("10.0.1.20"), QStringLiteral("192.168.40.7") }) != nullptr);
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    ioMap->setRigNetworks({ QStringLiteral("10.0.1.0/24"), QStringLiteral("192.168.40.0/24") });
    QVERIFY(patch(m_app, universe(0, QStringLiteral("192.168.40.7"), QStringLiteral("192.168.40.0/24"))));
    ioMap->setRigNetworks({ QStringLiteral("10.0.1.0/24"), QStringLiteral("192.168.40.0/24") });
    auto back = qScopeGuard([this]() { m_app->setConnectionsOff(QStringList()); });
    QVERIFY(!ioMap->transmitGateStatus().held);
    m_app->doc()->resetModified();

    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("network"));
    auto box = [&dlg](const char *iface) {
        return dlg.findChild<QCheckBox *>(QStringLiteral("settingsSendOn_%1").arg(QLatin1String(iface)));
    };
    QVERIFY(box("en0") != nullptr && box("en1") != nullptr);
    QVERIFY(box("en0")->isChecked() && box("en1")->isChecked());        // on at first
    SettingsPage *page = dlg.page(QStringLiteral("network"));
    const int changed = page->changedCount();
    QTest::mouseClick(box("en1"), Qt::LeftButton, Qt::NoModifier, QPoint(8, box("en1")->height() / 2));
    QCOMPARE(ioMap->connectionsOff(), QStringList({ "en1" }));
    QCOMPARE(QSettings().value(App::connectionsOffSettingKey()).toStringList(), QStringList({ "en1" }));
    QVERIFY(!m_app->doc()->isModified());                               // this computer's, not the show's
    QVERIFY(ioMap->outputPatch(0, 0)->heldByConnection());
    QCOMPARE(page->changedCount(), changed + 1);
    // The picture says it, and pressing it there comes to the tick.
    NetworkPicture *picture = dlg.findChild<NetworkPicture *>();
    QAbstractButton *wifi = picture->findChild<QAbstractButton *>(QStringLiteral("networkDmx_192.168.40.0/24"));
    QVERIFY(wifi != nullptr);
    QCOMPARE(wifi->text(), QStringLiteral("DMX: 1 universe held"));
    QVERIFY2(wifi->toolTip().contains(QStringLiteral("Send DMX is off for en1")), qPrintable(wifi->toolTip()));
    shoot(&dlg, QStringLiteral("network-one-off"));
    // Held for the tick, not the network: the show's list has nothing to add.
    QVERIFY(!dlg.findChild<QPushButton *>(QStringLiteral("settingsAllowDmxHere"))->isVisible());
    dlg.activateWindow();
    QTest::mouseClick(wifi, Qt::LeftButton);
    QCOMPARE(dlg.currentPage(), QStringLiteral("network"));
    QCOMPARE(dlg.sidebar()->currentSection(), QStringLiteral("settingsSending"));
    QTRY_VERIFY(box("en1")->hasFocus());

    // Unplugged, it is still there to turn on again, and going then takes nothing with it.
    here.set({ Networks::one("en0", "10.0.1.20", 24) });
    dlg.refresh();
    QCOMPARE(box("en1")->text(), QStringLiteral("en1, not connected now"));
    QVERIFY(!box("en1")->isChecked());
    box("en1")->click();
    QVERIFY(ioMap->connectionsOff().isEmpty());
    QVERIFY(!QSettings().contains(App::connectionsOffSettingKey()));
    QVERIFY(box("en1") == nullptr);
    here.set({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    dlg.refresh();
    QVERIFY(box("en1")->isChecked());
    QVERIFY(QMetaObject::invokeMethod(ioMap, "slotRetryOfflinePatches"));       // its tick
    QVERIFY(ioMap->outputPatch(0, 0)->isPatched());

    // While the show runs, off is asked first: it would take the lights out.
    m_app->doc()->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_app->doc()->setMode(Doc::Design); });
    QString asked;
    answerBox(QMessageBox::No, &asked);
    box("en1")->click();
    QVERIFY2(asked.contains(QStringLiteral("Universe 1")) && asked.contains(QStringLiteral("en1")), qPrintable(asked));
    QVERIFY(box("en1")->isChecked() && ioMap->connectionsOff().isEmpty());
    box("en0")->click();                                                // nothing goes out there: not asked
    QCOMPARE(ioMap->connectionsOff(), QStringList({ "en0" }));
}

void SettingsWindow_Test::typingIsNeverPulledAway()
{
    // Half a port typed as a phone connects (the page reads itself again): the digits stay.
    AppSettings dlg(m_app);
    dlg.show();
    dlg.activateWindow();
    dlg.showPage(QStringLiteral("webpages"));
    ShowWebAccess *web = m_app->doc()->webAccess();
    QSpinBox *port = dlg.findChild<QSpinBox *>(QStringLiteral("settingsWebPort"));
    QVERIFY(port != nullptr);
    port->setFocus();
    QTRY_VERIFY(port->hasFocus());
    port->selectAll();
    QTest::keyClicks(port, QStringLiteral("80"));
    web->setRunClients(web->runClients() + 1);
    QCOMPARE(port->text(), QStringLiteral("80"));
    QCOMPARE(web->port(), int(ShowWebAccess::DefaultPort));
    QTest::keyClicks(port, QStringLiteral("90"));
    QTest::keyClick(port, Qt::Key_Return);
    QCOMPARE(web->port(), 8090);
    // Read again once it is taken: a port set elsewhere shows.
    web->setPort(8123);
    QCOMPARE(port->value(), 8123);
    // The show's networks: the same, and what was being typed is taken on closing.
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    dlg.showPage(QStringLiteral("shownetwork"));
    QLineEdit *nets = dlg.findChild<QLineEdit *>(QStringLiteral("settingsRigNetworks"));
    nets->setFocus();
    nets->selectAll();
    QTest::keyClicks(nets, QStringLiteral("10.9.0.0/16"));
    dlg.refresh();
    QCOMPARE(nets->text(), QStringLiteral("10.9.0.0/16"));
    dlg.accept();
    QCOMPARE(ioMap->rigNetworks(), QStringList({ QStringLiteral("10.9.0.0/16") }));
    web->setRunClients(0);
}

void SettingsWindow_Test::thePictureSaysWhatHasNoWayOut()
{
    // The cable is out: only the house Wi-Fi is here.
    Networks here({ Networks::one("en1", "192.168.40.7", 24) });
    QVERIFY(artNetStub(m_app, { QStringLiteral("192.168.40.7") }) != nullptr);
    QVERIFY(patch(m_app, universe(0, QStringLiteral("10.0.1.20"), QStringLiteral("10.0.1.0/24"))));
    m_app->doc()->inputOutputMap()->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    ShowWebAccess *web = m_app->doc()->webAccess();
    web->setEnabled(true);
    web->setNetwork(true);
    QVERIFY(web->setCrewNetwork(QStringLiteral("10.20.0.0/24")));       // nor is the phones'
    const NetworkPicture::Model m = NetworkPicture::read(m_app->doc());
    QCOMPARE(m.networks.size(), 2);
    QCOMPARE(m.networks.at(0).dmx(), NetworkPicture::Nothing);          // the house Wi-Fi
    const NetworkPicture::Network &missing = m.networks.at(1);
    QCOMPARE(missing.dmx(), NetworkPicture::NoWay);
    QVERIFY2(missing.why.contains(QStringLiteral("10.0.1.0/24")), qPrintable(missing.why));
    QVERIFY(!missing.here && missing.shows);
    QVERIFY2(m.note.contains(QStringLiteral("10.20.0.0/24")), qPrintable(m.note));
    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("network"));
    // Letting the house Wi-Fi in would send nothing: its universe is the missing network's.
    QVERIFY(!dlg.findChild<QPushButton *>(QStringLiteral("settingsAllowDmxHere"))->isVisible());
    shoot(&dlg, QStringLiteral("network-cable-out"));
}

void SettingsWindow_Test::phonesJoinOneNetwork()
{
    Networks here({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    m_app->doc()->inputOutputMap()->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    ShowWebAccess *web = m_app->doc()->webAccess();
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkWhenThere);
    AppSettings dlg(m_app);
    dlg.show();
    dlg.showPage(QStringLiteral("webpages"));
    SettingsPage *page = dlg.page(QStringLiteral("webpages"));
    QComboBox *join = page->findChild<QComboBox *>(QStringLiteral("settingsPhonesJoin"));
    QVERIFY(join != nullptr);
    QCOMPARE(join->currentText(), QStringLiteral("Automatic (the show's network)"));
    QCOMPARE(web->qrHost(), QStringLiteral("10.0.1.20"));
    // The show's own is Automatic's: picked by itself, phones there would lose the console's pages.
    const int show = join->findData(QStringLiteral("10.0.1.0/24"));
    QVERIFY(show > 0);
    QVERIFY(!(join->model()->flags(join->model()->index(show, 0)) & Qt::ItemIsEnabled));
    const int house = join->findData(QStringLiteral("192.168.40.0/24"));
    QVERIFY(house > 0);
    QVERIFY(join->model()->flags(join->model()->index(house, 0)) & Qt::ItemIsEnabled);
    m_app->doc()->resetModified();
    join->setCurrentIndex(house);
    emit join->activated(house);
    QCOMPARE(web->crewNetwork(), QStringLiteral("192.168.40.0/24"));
    QCOMPARE(web->qrHost(), QStringLiteral("192.168.40.7"));
    QVERIFY(m_app->doc()->isModified());
    QVERIFY(page->backButton(join) != nullptr && !page->backButton(join)->isHidden());
    // Gone from this computer: kept, and said.
    here.set({ Networks::one("en0", "10.0.1.20", 24) });
    page->refresh();
    QCOMPARE(join->currentText(), QStringLiteral("192.168.40.0/24, not on this computer"));
    page->backButton(join)->click();
    QVERIFY(web->crewNetwork().isEmpty());

    // Where every page opens: one choice for what were two.
    QComboBox *reach = page->findChild<QComboBox *>(QStringLiteral("settingsWebReach"));
    QCOMPARE(reach->currentText(), QStringLiteral("The show's network, else all"));
    reach->setCurrentIndex(0);
    QVERIFY(!web->network());
    reach->setCurrentIndex(1);
    QVERIFY(web->network());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkOnly);
    QSpinBox *port = page->findChild<QSpinBox *>(QStringLiteral("settingsWebPort"));
    port->setValue(8200);
    QCOMPARE(web->port(), 8200);
}

void SettingsWindow_Test::theWebPagesAreTheShows()
{
    // Everything about them that is saved with the show is on its page, and nothing of it on the computer's.
    AppSettings dlg(m_app);
    dlg.show();
    SettingsPage *page = dlg.page(QStringLiteral("webpages")), *computers = dlg.page(QStringLiteral("network"));
    QVERIFY(page != nullptr);
    for (const char *name : { "settingsWebOn", "settingsWebReach", "settingsWebLogin", "settingsWebPort",
                              "settingsWebNow", "settingsPhonesJoin" })
    {
        QVERIFY2(page->findChild<QWidget *>(QLatin1String(name)) != nullptr, name);
        QVERIFY2(computers->findChild<QWidget *>(QLatin1String(name)) == nullptr, name);
    }
    for (const char *name : { "settingsWifiName", "settingsWifiPassword" })
    {
        QVERIFY2(page->findChild<QWidget *>(QLatin1String(name)) == nullptr, name);
        QVERIFY2(computers->findChild<QWidget *>(QLatin1String(name)) != nullptr, name);
    }
    dlg.showPage(QStringLiteral("webpages"));
    QCOMPARE(dlg.sidebar()->sectionsOf(QStringLiteral("webpages")),
             QStringList({ "settingsWebPages", "settingsWebPhones" }));
    QCheckBox *on = page->findChild<QCheckBox *>(QStringLiteral("settingsWebOn"));
    m_app->doc()->resetModified();
    on->click();
    QVERIFY(m_app->doc()->webAccess()->isEnabled());
    QVERIFY(m_app->doc()->isModified());
    // A phone that can't reach its page is put right while the show runs; the rest of the show's is to read.
    m_app->doc()->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_app->doc()->setMode(Doc::Design); });
    QVERIFY(on->isEnabled());
    QVERIFY(!dlg.findChild<QCheckBox *>(QStringLiteral("showSettingsRemoteGo"))->isEnabled());
    on->click();
    QVERIFY(!m_app->doc()->webAccess()->isEnabled());
}

void SettingsWindow_Test::aShowThatBringsWebPagesSaysSoOnce()
{
    Networks here({ Networks::one("en0", "10.0.1.20", 24) });
    ShowWebAccess *web = m_app->doc()->webAccess();
    FooterBar *bar = qobject_cast<FooterBar *>(m_app->statusBar());
    QVERIFY(bar != nullptr);
    MessageLog::instance()->clear();
    QSettings().remove(WebPagesHere::settingKey());
    auto forget = qScopeGuard([this]() {
        QSettings().remove(WebPagesHere::settingKey());
        MessageLog::instance()->clear();
        m_app->doc()->webAccess()->setStatus(ShowWebAccess::Off, QString());
    });
    // The server is the web access library's: it answers a moment after a show with web pages opens.
    auto serve = [web]() {
        web->setStatus(ShowWebAccess::Off, QString());
        web->setStatus(ShowWebAccess::Running, QStringLiteral("http://127.0.0.1:9999/"));
    };
    auto open = [this](const QString &file) {
        m_app->clearDocument();
        return m_app->loadXML(file);
    };
    auto said = [bar]() { return !bar->problemLabel()->isHidden() && !bar->problemButton()->isHidden(); };

    // Turned on and saved here: whoever did it knows.
    const QString mine = m_dir.filePath(QStringLiteral("mine.qlcc")), theirs = m_dir.filePath(QStringLiteral("theirs.qlcc"));
    web->setEnabled(true);
    QCOMPARE(m_app->saveXML(mine), QFile::NoError);
    QVERIFY(WebPagesHere::servedFor(mine));
    QCOMPARE(open(mine), QFile::NoError);
    serve();
    QVERIFY(!said());

    // Somebody else's, copied here: said once the pages run, with who can open them.
    QVERIFY(QFile::copy(mine, theirs));
    web->setStatus(ShowWebAccess::Off, QString());
    QCOMPARE(open(theirs), QFile::NoError);
    QVERIFY(web->isEnabled());
    QVERIFY(!said());                           // not running yet (its port may be taken)
    serve();
    QVERIFY(said());
    QVERIFY2(bar->problemLabel()->toolTip().contains(QStringLiteral("This show turned on web pages "
                                                                   "(Settings ▸ Web Pages). Reachable from this "
                                                                   "computer only.")),
             qPrintable(bar->problemLabel()->toolTip()));
    QCOMPARE(bar->problemButton()->text(), QStringLiteral("Turn Off"));
    QCOMPARE(bar->problemButton()->focusPolicy(), Qt::NoFocus);         // Space is GO
    QVERIFY(bar->problemButton()->width() >= bar->problemButton()->sizeHint().width());
    QVERIFY(bar->problemButton()->geometry().right() < bar->findChild<QToolButton *>(
                QStringLiteral("footerProblemClose"))->geometry().left() + 1);
    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        shoot(m_app, QStringLiteral("footer-web-pages"));

    // Off: at once, in the show; not saved so, it says it again next time.
    m_app->doc()->resetModified();
    bar->problemButton()->click();
    QVERIFY(!web->isEnabled());
    QVERIFY(m_app->doc()->isModified());
    QVERIFY(!said());
    QCOMPARE(MessageLog::instance()->unseenProblems(), 0);
    QVERIFY(!WebPagesHere::servedFor(theirs));
    m_app->doc()->resetModified();
    // The last show's server may be running on as the next one opens.
    web->setStatus(ShowWebAccess::Running, QStringLiteral("http://127.0.0.1:9999/"));
    QCOMPARE(open(theirs), QFile::NoError);
    QVERIFY(said());

    // Left on: that is this computer's answer from now on. And the line goes with the show.
    QVERIFY(WebPagesHere::servedFor(theirs));
    QCOMPARE(open(theirs), QFile::NoError);
    serve();
    QVERIFY(!said());
    QCOMPARE(MessageLog::instance()->unseenProblems(), 0);

    // From the command line the show's setting waits: nothing it turned on. Nor with none in the show.
    QSettings().remove(WebPagesHere::settingKey());
    web->setStatus(ShowWebAccess::CommandLine, QStringLiteral("http://127.0.0.1:9999/"));
    QCOMPARE(open(theirs), QFile::NoError);
    QVERIFY(!said());
    web->setEnabled(false);
    const QString none = m_dir.filePath(QStringLiteral("none.qlcc"));
    QCOMPARE(m_app->saveXML(none), QFile::NoError);
    QVERIFY(!WebPagesHere::servedFor(none));
    QCOMPARE(open(none), QFile::NoError);
    web->setStatus(ShowWebAccess::Off, QString());
    web->setStatus(ShowWebAccess::Running, QStringLiteral("http://127.0.0.1:9999/"));
    QVERIFY(!said());

    // The last hundred shows, no more.
    for (int i = 0; i < WebPagesHere::kShows + 5; ++i)
        WebPagesHere::remember(m_dir.filePath(QStringLiteral("s%1.qlcc").arg(i)));
    QCOMPARE(QSettings().value(WebPagesHere::settingKey()).toStringList().size(), int(WebPagesHere::kShows));
    QVERIFY(WebPagesHere::servedFor(m_dir.filePath(QStringLiteral("s%1.qlcc").arg(WebPagesHere::kShows + 4))));
    QVERIFY(!WebPagesHere::servedFor(m_dir.filePath(QStringLiteral("s0.qlcc"))));
}

void SettingsWindow_Test::theWifiIsKeptOnThisComputer()
{
    Networks here({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    m_app->doc()->inputOutputMap()->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    ShowWebAccess *web = m_app->doc()->webAccess();
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY(web->setCrewNetwork(QStringLiteral("192.168.40.0/24")));
    auto forget = qScopeGuard([]() {
        PhoneWifi::keep(QStringLiteral("192.168.40.0/24"), PhoneWifi());
        PhoneWifi::keep(QStringLiteral("10.0.1.0/24"), PhoneWifi());
    });
    {
        AppSettings dlg(m_app);
        dlg.show();
        dlg.showPage(QStringLiteral("network"));
        SettingsPage *page = dlg.page(QStringLiteral("network"));
        QLineEdit *name = page->findChild<QLineEdit *>(QStringLiteral("settingsWifiName"));
        QLineEdit *password = page->findChild<QLineEdit *>(QStringLiteral("settingsWifiPassword"));
        QLabel *warning = page->findChild<QLabel *>(QStringLiteral("settingsWifiWarning"));
        QVERIFY(name && password && warning);
        QVERIFY(!password->isEnabled());        // of which Wi-Fi?
        // Of the network the show sends phones to: that is the show's page, one button away and back.
        QLabel *of = page->findChild<QLabel *>(QStringLiteral("settingsWifiNetwork"));
        QVERIFY(of != nullptr);
        QCOMPARE(of->text(), QStringLiteral("192.168.40.0/24"));
        dlg.showPage(QStringLiteral("webpages"));
        QPushButton *wifi = dlg.page(QStringLiteral("webpages"))->findChild<QPushButton *>(
            QStringLiteral("settingsPhonesWifiOpen"));
        QVERIFY(wifi != nullptr && wifi->isVisible());
        wifi->click();
        QCOMPARE(dlg.currentPage(), QStringLiteral("network"));
        QCOMPARE(dlg.sidebar()->currentSection(), QStringLiteral("settingsPhonesWifi"));
        name->setText(QStringLiteral("House Wi-Fi"));
        emit name->editingFinished();
        QVERIFY(password->isEnabled());
        password->setText(QStringLiteral("short"));
        emit password->editingFinished();
        QVERIFY2(warning->text().contains(QStringLiteral("8 to 63")), qPrintable(warning->text()));
        password->setText(QStringLiteral("light;show:1"));
        emit password->editingFinished();
        QVERIFY(!warning->isVisible());
        shoot(&dlg, QStringLiteral("network-wifi"));
    }
    const PhoneWifi w = PhoneWifi::on(QStringLiteral("192.168.40.0/24"));
    QCOMPARE(w.name, QStringLiteral("House Wi-Fi"));
    // The picture calls it by that name, on its card and where the phones join.
    {
        const NetworkPicture::Model m = NetworkPicture::read(m_app->doc());
        bool found = false;
        for (const NetworkPicture::Network &n : m.networks)
            found = found || (n.network == QStringLiteral("192.168.40.0/24") && n.wifi == QStringLiteral("House Wi-Fi"));
        QVERIFY(found);
        QVERIFY(NetworkPicture::inWords(m).join(QLatin1Char('\n')).contains(QStringLiteral("House Wi-Fi")));
    }
    QCOMPARE(w.password, QStringLiteral("light;show:1"));
    QCOMPARE(w.code(), QStringLiteral("WIFI:T:WPA;S:House Wi-Fi;P:light\\;show\\:1;;"));
    QCOMPARE(PhoneWifi::networkOf(web), QStringLiteral("192.168.40.0/24"));
    QVERIFY(!PhoneWifi::on(QStringLiteral("10.0.1.0/24")).isSet());     // another network's is its own

    // Never in the show: it is copied, and handed to students.
    const QString file = m_dir.filePath(QStringLiteral("wifi.qlcc"));
    QCOMPARE(m_app->saveXML(file), QFile::NoError);
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray xml = f.readAll();
    QVERIFY(!xml.contains("House Wi-Fi"));
    QVERIFY(!xml.contains("light;show"));

    // On the lights' own network it says so.
    QVERIFY(web->setCrewNetwork(QString()));
    PhoneWifi rig;
    rig.name = QStringLiteral("Rig");
    PhoneWifi::keep(QStringLiteral("10.0.1.0/24"), rig);
    QCOMPARE(rig.code(), QStringLiteral("WIFI:T:nopass;S:Rig;;"));
    AppSettings dlg(m_app);
    QVERIFY(dlg.findChild<QLabel *>(QStringLiteral("settingsWifiWarning"))->text()
                .contains(QStringLiteral("The lights are on this network too")));
}

void SettingsWindow_Test::theSheetsCarryTheWifisCode()
{
    PhoneSheetPage page;
    page.sheet.name = QStringLiteral("Alex");
    page.sheet.role = PhoneSheet::Spotter;
    page.address = QStringLiteral("http://192.168.40.7:9999/spotter");
    page.link = page.address + QStringLiteral("?k=secret");
    page.pin = QStringLiteral("2468");
    {
        const std::unique_ptr<QTextDocument> doc(PhoneSheetPrint::document(page));
        const QString text = doc->toPlainText();
        QVERIFY2(text.contains(QStringLiteral("Join the show's Wi-Fi: ____")), qPrintable(text));
        QVERIFY(!text.contains(QStringLiteral("code 2")));
    }
    page.wifi.name = QStringLiteral("House Wi-Fi");
    page.wifi.password = QStringLiteral("lightshow1");
    const std::unique_ptr<QTextDocument> doc(PhoneSheetPrint::document(page));
    const QString text = doc->toPlainText();
    QVERIFY2(text.contains(QStringLiteral("Scan code 1")) && text.contains(QStringLiteral("House Wi-Fi")),
             qPrintable(text));
    QVERIFY(text.contains(QStringLiteral("Scan code 2")));
    QVERIFY(!text.contains(QStringLiteral("lightshow1")));     // in the code only
    QVERIFY(!doc->resource(QTextDocument::ImageResource, QUrl(QStringLiteral("wifi"))).isNull());
    QCOMPARE(PhoneSheetPrint::pageCount(page), 1);
    QImage sheet(PhoneSheetPrint::kWidth * 2, (PhoneSheetPrint::kHeight + PhoneSheetPrint::kFooter) * 2,
                 QImage::Format_RGB32);
    sheet.fill(Qt::white);
    QPainter painter(&sheet);
    PhoneSheetPrint::paint(&painter, sheet.rect(), page, 0);
    painter.end();
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (!env.isEmpty())
        QVERIFY(sheet.save(QDir(QString::fromLocal8Bit(env)).absoluteFilePath(QStringLiteral("phone-sheet.png"))));
    // A password no Wi-Fi has: its name in words, and no dead code.
    page.wifi.password = QStringLiteral("short");
    const std::unique_ptr<QTextDocument> plain(PhoneSheetPrint::document(page));
    QVERIFY(plain->toPlainText().contains(QStringLiteral("Join the Wi-Fi: House Wi-Fi")));
    QVERIFY(plain->resource(QTextDocument::ImageResource, QUrl(QStringLiteral("wifi"))).isNull());
}

void SettingsWindow_Test::everyPageFits()
{
    AppSettings dlg(m_app);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QWidget *host = dlg.findChild<QWidget *>(QStringLiteral("settingsHost"));
    QScrollArea *scroll = dlg.findChild<QScrollArea *>(QStringLiteral("settingsScroll"));
    QVERIFY(host != nullptr && scroll != nullptr);
    // The smallest main window the app is checked at, and a roomy one.
    for (const QSize &size : { QSize(984, 580), QSize(1060, 760) })
    {
        dlg.resize(size);
        for (const QString &id : dlg.pageIds())
        {
            dlg.showPage(id);
            QCoreApplication::processEvents();
            QVERIFY2(host->width() <= scroll->viewport()->width(),
                     qPrintable(QStringLiteral("%1 at %2: %3 in %4").arg(id).arg(size.width()).arg(host->width())
                                    .arg(scroll->viewport()->width())));
            if (size.width() != 984)
            {
                dlg.resize(size.width(), qMax(size.height(), host->sizeHint().height() + 130));
                shoot(&dlg, QStringLiteral("page-%1").arg(id));
                dlg.resize(size);
            }
        }
    }
    // AI Assist's own settings show only when it is on: a model's name reads
    // in full in the smallest window. (An address elsewhere: nothing asked.)
    if (QComboBox *model = dlg.findChild<QComboBox *>(QStringLiteral("aiModel")))
    {
        QCheckBox *on = dlg.findChild<QCheckBox *>(QStringLiteral("aiEnabled"));
        QLineEdit *endpoint = dlg.findChild<QLineEdit *>(QStringLiteral("aiEndpoint"));
        QVERIFY(on != nullptr && endpoint != nullptr);
        const QString was = endpoint->text();
        endpoint->setText(QStringLiteral("http://192.0.2.1:11434"));
        dlg.showPage(QStringLiteral("ai"));
        dlg.resize(984, 580);
        on->setChecked(true);
        QCoreApplication::processEvents();
        QVERIFY(model->isVisible());
        QVERIFY(host->width() <= scroll->viewport()->width());
        const int need = model->fontMetrics().horizontalAdvance(QStringLiteral("claude-haiku-4-5-20251001-and-more"));
        QVERIFY2(model->lineEdit()->width() >= need,
                 qPrintable(QStringLiteral("%1 px for %2").arg(model->lineEdit()->width()).arg(need)));
        shoot(&dlg, QStringLiteral("ai-on"));
        on->setChecked(false);
        endpoint->setText(was);
        QCoreApplication::processEvents();
    }
    dlg.showChangedOnly(true);
    shoot(&dlg, QStringLiteral("changed-only"));

    // The Network page, light (the help's picture) and in the two darkest themes, for the eye.
    if (qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        return;
    const int was = m_app->theme();
    auto back = qScopeGuard([this, was]() { m_app->setTheme(was); });
    Networks here({ Networks::one("en0", "10.0.1.20", 24), Networks::one("en1", "192.168.40.7", 24) });
    QVERIFY(artNetStub(m_app, { QStringLiteral("10.0.1.20") }) != nullptr);
    QVERIFY(patch(m_app, universe(0, QStringLiteral("10.0.1.20"), QStringLiteral("10.0.1.0/24"))));
    m_app->doc()->inputOutputMap()->setRigNetworks({ QStringLiteral("10.0.1.0/24") });
    m_app->doc()->webAccess()->setEnabled(true);
    m_app->doc()->webAccess()->setNetwork(true);
    PhoneWifi crew;
    crew.name = QStringLiteral("Crew Wi-Fi");
    crew.password = QStringLiteral("not a real one");
    PhoneWifi::keep(QStringLiteral("192.168.40.0/24"), crew);
    auto forget = qScopeGuard([]() { PhoneWifi::keep(QStringLiteral("192.168.40.0/24"), PhoneWifi()); });
    m_app->doc()->webAccess()->setCrewNetwork(QStringLiteral("192.168.40.0/24"));
    // As it looks in the app, where a server answers.
    m_app->doc()->webAccess()->setStatus(ShowWebAccess::Running, QStringLiteral("http://10.0.1.20:9999/"));
    auto off = qScopeGuard([this]() { m_app->doc()->webAccess()->setStatus(ShowWebAccess::Off, QString()); });
    dlg.refresh();      // what the app does after setting the show's networks
    dlg.showChangedOnly(false);
    dlg.showPage(QStringLiteral("network"));
    for (const auto &theme : { qMakePair(was, "light"), qMakePair(int(App::ThemeVSCodeDark), "dark"),
                               qMakePair(int(App::ThemeRedShift), "red") })
    {
        m_app->setTheme(theme.first);
        QCoreApplication::processEvents();
        shoot(&dlg, QStringLiteral("network-%1").arg(QLatin1String(theme.second)));
        dlg.showPage(QStringLiteral("webpages"));
        QCoreApplication::processEvents();
        shoot(&dlg, QStringLiteral("webpages-%1").arg(QLatin1String(theme.second)));
        dlg.showPage(QStringLiteral("network"));
    }
}

QTEST_MAIN(SettingsWindow_Test)
