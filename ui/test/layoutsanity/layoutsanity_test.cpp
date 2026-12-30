/*
  Q Light Controller Plus - Test Unit
  layoutsanity_test.cpp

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

#include <QtTest>
#include <QSignalSpy>
#include <QEnterEvent>
#include <QScopeGuard>
#include <QSettings>
#include "../common/fixtureeditor.h"
#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QWheelEvent>
#include <QScrollBar>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QMenu>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QDir>
#include <QFocusFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenuBar>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRubberBand>
#include <QScrollArea>
#include <QSizeGrip>
#include <QSplitter>
#include <QSplitterHandle>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>
#include <algorithm>
#include <QtMath>

#include "../../../engine/test/common/stdprelude.h"
#include "showlevel.h"
#define private public
#define protected public
#include "app.h"
#include "footericons.h"
#include "refinepanel.h"
#include "speedmastersfooter.h"
#include "shownotespane.h"
#include "attributesections.h"
#include "speedmasters.h"
#include "programmingoutline.h"
#include "monitor.h"
#include "showtreeview.h"
#include "showmanager.h"
#include "mainbar.h"
#undef protected
#undef private

#include "doc.h"
#include "showwebaccess.h"
#include "networkroute.h"
#include "showcontrolsyncpage.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfile.h"
#include "qlcpalette.h"
#include "function.h"
#include "scene.h"
#include "chaser.h"
#include "collection.h"
#include "efx.h"
#include "rgbmatrix.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "show.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "inputoutputmap.h"

#include "aboutbox.h"
#include "addfixture.h"
#include "addrgbpanel.h"
#include "appsettings.h"
#include "assignhotkey.h"
#include "channelsselection.h"
#include "chasereditor.h"
#include "collectioneditor.h"
#include "connectioneditor.h"
#include "controllertestpanel.h"
#include "surfacesetupdialog.h"
#include "controlmappanel.h"
#include "createfixturegroup.h"
#include "cuerunner.h"
#include "cuesheetdialog.h"
#include "callingscriptview.h"
#include "scriptcuesdialog.h"
#include "definitionupdatesdialog.h"
#include "dmxmonitorwindow.h"
#include "effectspage.h"
#include "efxeditor.h"
#include "fixturegroupeditor.h"
#include "fixtureremap.h"
#include "fixtureselection.h"
#include "focuscallsdialog.h"
#include "formationeditor.h"
#include "functionselection.h"
#include "functionwizard.h"
#include "helpbrowser.h"
#include "inputoutputpatcheditor.h"
#include "livecapturedialog.h"
#include "lookeditor.h"
#include "networkreportdialog.h"
#include "plotprintdialog.h"
#include "palettemanager.h"
#include "patchinventorydialog.h"
#include "patchlistdialog.h"
#include "powerdistributiondialog.h"
#include "programmingmanager.h"
#include "workbenchcommand.h"
#include "rgbmatrixeditor.h"
#include "sceneeditor.h"
#include "showdifferencesdialog.h"
#include "showreviewpanel.h"
#include "preshowcheck.h"
#include "showsettingsdialog.h"
#include "showstatusdialog.h"
#include "simpledesk.h"
#include "speedmasterspanel.h"
#include "structurestudioview.h"
#include "universeoutputview.h"
#include "venuemenu.h"
#include "venuerigdialog.h"
#include "venuefromshowdialog.h"
#include "whyonpanel.h"
#include "gobowheelsdialog.h"
#include "workbench.h"
#include "creategroupsdialog.h"
#include "headtypesdialog.h"
#include "stagegroupdialog.h"
#include "showconverter.h"
#include "networktopologydialog.h"
#include "studiogroupeditor.h"
#include "lineplanview.h"
#include "focusmodepanel.h"
#include "scenegrouplooks.h"
#include "outputrulesdialog.h"
#include "powerprofiledialog.h"
#include "monitorbackgroundselection.h"
#include "monitorproperties.h"
#include "structurestudioview.h"
#include "apputil.h"
#include "truss.h"
#include "tower.h"
#include "stageplatform.h"
#include "pipe.h"

#include "layoutsanity_test.h"

namespace
{

/****************************************************************************
 * The checker
 ****************************************************************************/

// Fonts differ by a pixel or two between macOS and Linux (and hinting):
// nothing smaller than this is called an overlap or a cut.
const int kTol = 3;

// The app window's "min": a small laptop's usable area.
const QSize kSmallestWindow(1024, 640);

/** A widget whose insides are its own business (a combo's line edit, a
 *  view's viewport, a spin box's arrows): checked as one box. */
bool isAtomic(const QWidget *w)
{
    if (qobject_cast<const QScrollArea *>(w) != nullptr)
        return false;                       // its content is laid out like any page
    return qobject_cast<const QAbstractButton *>(w) != nullptr
        || qobject_cast<const QLabel *>(w) != nullptr
        || qobject_cast<const QComboBox *>(w) != nullptr
        || qobject_cast<const QAbstractSpinBox *>(w) != nullptr
        || qobject_cast<const QLineEdit *>(w) != nullptr
        || qobject_cast<const QAbstractSlider *>(w) != nullptr
        || qobject_cast<const QProgressBar *>(w) != nullptr
        || qobject_cast<const QTabBar *>(w) != nullptr
        || qobject_cast<const QMenuBar *>(w) != nullptr
        || qobject_cast<const QAbstractScrollArea *>(w) != nullptr;
}

/** Never part of a layout: drawn over the rest on purpose. */
bool isFloating(const QWidget *w)
{
    return qobject_cast<const QSizeGrip *>(w) != nullptr
        || qobject_cast<const QFocusFrame *>(w) != nullptr
        || qobject_cast<const QRubberBand *>(w) != nullptr
        || qobject_cast<const QSplitterHandle *>(w) != nullptr
        || w->property("layoutSanityOverlay").toBool()
        || w->inherits("QToolBarExtension")
        || w->inherits("QTipLabel");
}

QString nameOf(const QWidget *w)
{
    QString s = QString::fromLatin1(w->metaObject()->className());
    if (!w->objectName().isEmpty() && !w->objectName().startsWith(QLatin1String("qt_")))
        s += QLatin1Char('#') + w->objectName();
    return s;
}

/** Where a widget is: its class#name and the nearest named ancestors, enough
 *  to find it in the source. */
QString pathOf(const QWidget *w, const QWidget *top)
{
    QStringList parts;
    parts << nameOf(w);
    int named = 0;
    for (const QWidget *p = w->parentWidget(); p != nullptr && p != top && named < 2;
         p = p->parentWidget())
        if (!p->objectName().isEmpty() && !p->objectName().startsWith(QLatin1String("qt_")))
        {
            parts.prepend(nameOf(p));
            ++named;
        }
    QString text;
    if (const QLabel *l = qobject_cast<const QLabel *>(w))
        text = l->text();
    else if (const QAbstractButton *b = qobject_cast<const QAbstractButton *>(w))
        text = b->text();
    if (!text.isEmpty())
    {
        QTextDocument doc;
        doc.setHtml(text);
        text = doc.toPlainText().simplified();
        if (text.size() > 32)
            text = text.left(30) + QStringLiteral("..");
        parts.last() += QStringLiteral(" \"%1\"").arg(text);
    }
    return parts.join(QLatin1Char('/'));
}

QString rectText(const QRect &r)
{
    return QStringLiteral("(%1,%2 %3x%4)").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
}

struct Item
{
    QWidget *w;
    QRect full;       // in the top-level's coordinates
    QRect seen;       // that, cut to every ancestor's rect: what is on screen
    bool scrolled;    // inside a scroll area's viewport: may run past it
    bool placed;      // put where the user dropped it (a Virtual Console widget)
    bool noSideways;  // ...but one that never scrolls sideways (its bar off): a
                      // width past it is cut, with no way to reach it (UX-34)
};

/** True when @a w can't be seen in @a top though it says it is visible: a
 *  hidden ancestor, a page of a stack not on show, a footer chip the
 *  footer squeezed for want of room (App::fitStatusBar(): 0 wide on
 *  purpose, its parts with it -- the Grand Master's "GM", slider, value). */
bool shown(const QWidget *w, const QWidget *top)
{
    if (!w->isVisibleTo(top) || w->isWindow())
        return false;
    for (const QWidget *p = w; p != nullptr && p != top; p = p->parentWidget())
        if (p->property("statusSqueezed").toBool())
            return false;
    return true;
}

/** One finding: its kind, the screen-independent text a known-issue row
 *  matches, and the rect to mark on the picture. */
struct Finding
{
    QString text;
    QRect mark;
};

/** The width a tool button needs for its text and, beside it, the arrow of
 *  a menu that opens on a click (the style draws it in the button's
 *  bottom-right corner): 0 for any other widget. */
int menuArrowNeeds(QWidget *w)
{
    QToolButton *tb = qobject_cast<QToolButton *>(w);
    if (tb == nullptr || tb->menu() == nullptr
        || (tb->popupMode() != QToolButton::InstantPopup
            && !(tb->popupMode() == QToolButton::DelayedPopup && tb->property("menuArrowRoom").toBool())))
        return 0;
    /* Drawn by a style sheet's rule (the main toolbar's, or one of its own):
       the sheet sizes and draws it, not the app style, so its room for the
       arrow is the sheet's padding -- not this check's. */
    if (!tb->styleSheet().isEmpty())
        return 0;
    for (QWidget *p = tb->parentWidget(); p != nullptr; p = p->parentWidget())
        if (p->objectName() == QLatin1String("MainToolBar"))
            return 0;
    QString t = tb->text();
    t.remove(QLatin1Char('&'));
    if (t.isEmpty() || t.contains(QLatin1Char('\n'))
        || (!tb->icon().isNull() && tb->toolButtonStyle() == Qt::ToolButtonIconOnly))
        return 0;
    int need = tb->fontMetrics().horizontalAdvance(t) + 8
               + tb->style()->pixelMetric(QStyle::PM_MenuButtonIndicator, nullptr, tb);
    if (!tb->icon().isNull() && tb->toolButtonStyle() == Qt::ToolButtonTextBesideIcon)
        need += tb->iconSize().width() + 2;
    return need;
}

/** A dialog's smallest size fits a 1024x640 laptop, less its title bar and
 *  the menu bar above it: else OK and Cancel are under the screen's edge. */
const QSize kLaptopRoom(1024, 640 - 50);

QList<Finding> inspect(QWidget *top)
{
    QList<Item> items;
    const QList<QWidget *> all = top->findChildren<QWidget *>();
    for (QWidget *w : all)
    {
        if (!shown(w, top) || isFloating(w))
            continue;
        bool skip = false, scrolled = false, placed = w->inherits("VCWidget"), noSideways = false;
        QRect seen(w->mapTo(top, QPoint(0, 0)), w->size());
        const QRect full = seen;
        for (QWidget *p = w->parentWidget(); p != nullptr && p != top; p = p->parentWidget())
        {
            if (isAtomic(p) || isFloating(p) || p->isWindow())
            {
                skip = true;
                break;
            }
            seen &= QRect(p->mapTo(top, QPoint(0, 0)), p->size());
            if (p->inherits("VCWidget"))
                placed = true;
            if (p->parentWidget() != nullptr
                && qobject_cast<QAbstractScrollArea *>(p->parentWidget()) != nullptr
                && static_cast<QAbstractScrollArea *>(p->parentWidget())->viewport() == p)
            {
                /* The nearest scroll area decides (an inner one may scroll).
                   At the sizes the app is used at (a window from the
                   smallest supported up): a standalone pane squeezed to its
                   own minimum is a sliver no row fits. */
                if (!scrolled)
                    noSideways = static_cast<QAbstractScrollArea *>(p->parentWidget())->horizontalScrollBarPolicy()
                                 == Qt::ScrollBarAlwaysOff
                                 && top->width() >= kSmallestWindow.width();
                scrolled = true;
            }
        }
        if (skip)
            continue;
        seen &= top->rect();
        items << Item{ w, full, seen, scrolled, placed, noSideways };
    }

    QList<Finding> out;
    QList<int> leaves;
    for (int i = 0; i < items.size(); ++i)
    {
        QWidget *w = items.at(i).w;
        bool leaf = isAtomic(w);
        if (!leaf)
        {
            leaf = true;
            for (QObject *c : w->children())
            {
                QWidget *cw = qobject_cast<QWidget *>(c);
                if (cw != nullptr && shown(cw, top) && !isFloating(cw))
                {
                    leaf = false;
                    break;
                }
            }
        }
        if (leaf)
            leaves << i;
    }

    for (int i : leaves)
    {
        const Item &it = items.at(i);
        QWidget *w = it.w;
        const QSize hint = w->sizeHint();

        // Squeezed to nothing (a collapsed splitter pane is the user's own).
        if ((w->width() <= 0 || w->height() <= 0) && hint.isValid() && !hint.isEmpty()
            && w->maximumWidth() > 0 && w->maximumHeight() > 0
            && qobject_cast<QSplitter *>(w->parentWidget()) == nullptr)
        {
            out << Finding{ QStringLiteral("zero-size %1 %2").arg(pathOf(w, top), rectText(it.full)), it.full };
            continue;
        }
        if (it.full.isEmpty())
            continue;
        if (it.seen.isEmpty() && !it.scrolled)
        {
            out << Finding{ QStringLiteral("off-window %1 %2").arg(pathOf(w, top), rectText(it.full)), it.full };
            continue;
        }

        // Cut off by its window or a parent, with no scroll bar to reach the rest.
        if (!it.scrolled && (it.full.width() - it.seen.width() > kTol
                             || it.full.height() - it.seen.height() > kTol))
            out << Finding{ QStringLiteral("clipped %1 %2 shows %3")
                                .arg(pathOf(w, top), rectText(it.full), rectText(it.seen)), it.full };
        // In a scroll area that only scrolls up and down, cut at its side.
        else if (it.scrolled && it.noSideways && !it.seen.isEmpty()
                 && it.full.width() - it.seen.width() > kTol)
            out << Finding{ QStringLiteral("clipped %1 %2 shows %3")
                                .arg(pathOf(w, top), rectText(it.full), rectText(it.seen)), it.full };

        // Text cut short: a label or button smaller than its words.
        const QFontMetrics fm = w->fontMetrics();
        int needW = -1, needH = -1;
        if (QLabel *l = qobject_cast<QLabel *>(w))
        {
            const bool plain = l->textFormat() == Qt::PlainText
                || (l->textFormat() == Qt::AutoText && !Qt::mightBeRichText(l->text()));
            if (!l->text().isEmpty() && !l->wordWrap() && plain
                && l->sizePolicy().horizontalPolicy() != QSizePolicy::Ignored
                && !l->property("layoutSanityElides").toBool()      // elides on purpose, the whole text in a tooltip
                && !l->text().contains(QLatin1Char('\n')))
            {
                const QMargins m = l->contentsMargins();
                QString t = l->text();
                if (l->buddy() != nullptr)
                    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
                needW = fm.horizontalAdvance(t) + m.left() + m.right() + 2 * l->margin();
                needH = fm.height() + m.top() + m.bottom();
            }
        }
        else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
        {
            QString t = b->text();
            t.remove(QLatin1Char('&'));
            const QToolButton *tb = qobject_cast<QToolButton *>(b);
            const bool textShown = !t.isEmpty()
                && (tb == nullptr || tb->toolButtonStyle() != Qt::ToolButtonIconOnly
                    || b->icon().isNull());
            if (textShown && !t.contains(QLatin1Char('\n')))
            {
                needW = fm.horizontalAdvance(t);
                if (!b->icon().isNull() && (tb == nullptr || tb->toolButtonStyle() == Qt::ToolButtonTextBesideIcon))
                    needW += b->iconSize().width() + 2;
                if (qobject_cast<QCheckBox *>(b) != nullptr || qobject_cast<QRadioButton *>(b) != nullptr)
                    needW += 12;               // the box / dot
                needH = fm.height() - 2;
            }
        }
        else if (qobject_cast<QComboBox *>(w) != nullptr || qobject_cast<QLineEdit *>(w) != nullptr
                 || qobject_cast<QAbstractSpinBox *>(w) != nullptr)
        {
            needH = fm.height() - 2;            // the text's own height, at least
        }
        // A menu's arrow drawn in the corner of a button with text: it sits
        // on the text unless the button has room for both (UX-34).
        if (const int arrow = menuArrowNeeds(w))
            if (w->width() + kTol < arrow)
                out << Finding{ QStringLiteral("menu-arrow-over-text %1 is %2 wide, needs %3")
                                    .arg(pathOf(w, top)).arg(w->width()).arg(arrow), it.full };
        if (needW > 0 && w->width() + kTol < needW)
            out << Finding{ QStringLiteral("text-cut %1 is %2 wide, needs %3")
                                .arg(pathOf(w, top)).arg(w->width()).arg(needW), it.full };
        else if (needH > 0 && w->height() + kTol < needH)
            out << Finding{ QStringLiteral("text-cut %1 is %2 high, needs %3")
                                .arg(pathOf(w, top)).arg(w->height()).arg(needH), it.full };
    }

    // Two things in the same place.
    for (int a = 0; a < leaves.size(); ++a)
    {
        const Item &ia = items.at(leaves.at(a));
        if (ia.seen.isEmpty())
            continue;
        for (int b = a + 1; b < leaves.size(); ++b)
        {
            const Item &ib = items.at(leaves.at(b));
            // The Virtual Console is the user's own drawing: where they put
            // two widgets is theirs to say.
            if (ia.placed && ib.placed)
                continue;
            const QRect x = ia.seen & ib.seen;
            if (x.width() <= kTol || x.height() <= kTol)
                continue;
            out << Finding{ QStringLiteral("overlap %1 %2 with %3 %4")
                                .arg(pathOf(ia.w, top), rectText(ia.seen),
                                     pathOf(ib.w, top), rectText(ib.seen)), x };
        }
    }
    return out;
}

void settle(int rounds = 3)
{
    for (int i = 0; i < rounds; ++i)
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents();
    }
}

/** Dismiss anything modal a screen opens on its own (a "no fixtures" note):
 *  never wait for a human. */
void dismissModals()
{
    const auto widgets = QApplication::topLevelWidgets();
    for (QWidget *w : widgets)
        if (QDialog *d = qobject_cast<QDialog *>(w))
            if (d->isVisible() && d->isModal())
                d->reject();
}

/****************************************************************************
 * The screens
 ****************************************************************************/

/** One screen: how to build it as the app does (a top-level widget; owned
 *  by the test unless it is the app window), and anything to do once it is
 *  shown (pick a node, open a look). */
struct Screen
{
    QString name;
    std::function<QWidget *(App *)> make;
    std::function<void(App *, QWidget *)> prepare;
    bool owned = true;
};

/** Known layout problems, each with its TODO line: reported, not failed.
 *  A row no screen hits any more is called out at the end, to be removed.
 *  match: screen name prefix, size ("" = any) and a substring of the finding. */
struct Known
{
    const char *screen;
    const char *size;
    const char *finding;
    const char *todo;
};

const QList<Known> &knownIssues()
{
    static const QList<Known> list = {
    };
    return list;
}

const Known *knownFor(const QString &screen, const QString &size, const QString &finding)
{
    for (const Known &k : knownIssues())
        if (screen.startsWith(QLatin1String(k.screen))
            && (k.size[0] == '\0' || size == QLatin1String(k.size))
            && finding.contains(QLatin1String(k.finding)))
            return &k;
    return nullptr;
}

Doc *docOf(App *app) { return app->doc(); }

Doc *g_ringDoc = nullptr;
/** Shows of their own for the screens below (an empty one, one with speed
 *  masters in use), deleted with the test. */
QList<Doc *> g_extraDocs;

Doc *extraDoc()
{
    Doc *d = new Doc(nullptr);
    g_extraDocs << d;
    return d;
}

/** A show numbered {S}.{P}.{II} with a calling script of SCENE / LIGHTING
 *  lines: the calling script and Cues from the Script (Q237). */
Doc *scriptShow()
{
    Doc *doc = extraDoc();
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Dance Hysteria"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Production Show"));
    st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration);
    st->addSection(list, QStringLiteral("Startup"));
    st->addSection(list, QStringLiteral("Everybody Scream"));
    st->setScriptText(prod, QStringLiteral("OPENING\n"
                                           "SCENE: CURTAIN closed, LIGHTS on Curtain and Announcer\n"
                                           "ANNOUNCER: A festival.\n"
                                           "SCENE: Lanterns light, Front stage lighting gets creepy\n"
                                           "EVERYBODY SCREAM\n"
                                           "LIGHTING: Primary Blue/Purple/Yellow Hi-lights\n"
                                           "SCENE: NIGHT-TIME in the square, LANTERNS lit, LIGHTS just backlit, "
                                           "CAST in position on RISERS wearing Formal Festival costume\n"
                                           "HEADS WILL ROLL\n"
                                           "LIGHTS: Orange, Green\n"),
                      QStringLiteral("script.txt"));
    st->anchorCue(prod, st->cueList(list)->cues.first().id, 8);
    return doc;
}

/** The status bar as the app has it, with the speed masters' footer in it
 *  and Main Speed (and two more) in use. */
QWidget *speedMastersInTheStatusBar(App *)
{
    Doc *doc = extraDoc();
    for (int i = 0; i < 3; ++i)
    {
        Scene *s = new Scene(doc);
        doc->addFunction(s);
        s->setSpeedMaster(SpeedMasters::Master1 + i);
        doc->speedMasters()->setBpm(i, 56 + 30 * i);
    }
    doc->speedMasters()->setName(0, QStringLiteral("Main Speed"));
    QMainWindow *win = new QMainWindow;
    win->setMinimumSize(900, 120);      // a window of the app's size, not a postage stamp
    win->setCentralWidget(new QLabel(QStringLiteral("The window above its status bar")));
    win->statusBar()->addWidget(new QLabel(QStringLiteral("GM 100%")), 0);
    win->statusBar()->addWidget(new SpeedMastersFooter(doc, win), 0);
    win->statusBar()->addWidget(new QLabel(QStringLiteral("Selected: StepTops (24)")), 1);
    return win;
}


template <typename T>
T *firstFunction(Doc *doc, Function::Type type)
{
    for (Function *f : doc->functions())
        if (f->type() == type)
            return qobject_cast<T *>(f);
    return nullptr;
}

quint32 paletteOf(Doc *doc, QLCPalette::PaletteType type)
{
    for (QLCPalette *p : doc->palettes())
        if (p->type() == type)
            return p->id();
    // None in the show: one made as Build's + would.
    QLCPalette *p = new QLCPalette(type, doc);
    p->setName(QStringLiteral("Layout %1").arg(QLCPalette::typeToString(type)));
    if (type == QLCPalette::Color)
        p->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor()));
    doc->addPalette(p);
    return p->id();
}

QList<quint32> someFixtures(Doc *doc, int n = 4)
{
    QList<quint32> ids;
    for (Fixture *f : doc->fixtures())
        if (ids.size() < n)
            ids << f->id();
    return ids;
}

/** A tab of the app window, brought forward as a click on it would. */
Screen tab(const QString &label, std::function<void(App *, QWidget *)> prepare = nullptr)
{
    Screen s;
    s.name = QStringLiteral("tab %1").arg(label);
    s.owned = false;
    s.make = [label](App *app) -> QWidget * {
        // Functions and Shows are only in View > Workspace > Everything.
        const App::WorkspaceView view = App::workspaceViewTabs(App::ConsoleView).contains(label)
            ? App::ConsoleView : App::EverythingView;
        if (app->workspaceView() != view)
            app->setWorkspaceView(view, false);
        for (int i = 0; i < app->m_tab->count(); ++i)
            if (app->m_tab->tabBar()->tabData(i).toString() == label)   // the label, not its elided text
            {
                app->m_tab->setCurrentIndex(i);
                return app;
            }
        return nullptr;
    };
    s.prepare = prepare;
    return s;
}

template <typename F>
Screen screen(const QString &name, F make, std::function<void(App *, QWidget *)> prepare = nullptr)
{
    Screen s;
    s.name = name;
    s.make = make;
    s.prepare = prepare;
    return s;
}

/** A look in the Workbench's Look Editor, as Build opens it. */
Screen lookScreen(const QString &name, QLCPalette::PaletteType type)
{
    return screen(QStringLiteral("Workbench look %1").arg(name), [type](App *app) -> QWidget * {
        Workbench *wb = new Workbench(docOf(app));
        wb->editPalette(paletteOf(docOf(app), type));
        return wb;
    });
}

/** The colour look the user found its ring row under (Q207): a fixture with
 *  a colour wheel and an LED ring, so "Wheel / ring" shows. A show of its
 *  own, as lookeditor_test builds it. */
QWidget *ringColourLook(App *app)
{
    Doc *doc = new Doc(nullptr);
    QDir dir(QStringLiteral(TEST_FIXTURE_DIR));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QStringLiteral("*%1").arg(KExtFixture));
    doc->fixtureDefCache()->load(dir);
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Branson"),
                                                            QStringLiteral("LED Movinghead+Circle (2 heads)"));
    if (def != nullptr)
    {
        Fixture *f = new Fixture(doc);
        f->setFixtureDefinition(def, def->mode(QStringLiteral("12 Channel")));
        doc->addFixture(f);
    }
    QLCPalette *look = new QLCPalette(QLCPalette::Color, doc);
    look->setName(QStringLiteral("New Color"));
    look->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor()));
    doc->addPalette(look);
    Q_UNUSED(app);

    // Outlives the screen (its editors hold it to the end): the test's.
    delete g_ringDoc;
    g_ringDoc = doc;
    Workbench *wb = new Workbench(doc);
    wb->editPalette(look->id());
    return wb;
}

QList<Screen> screens()
{
    QList<Screen> list;

    // The app window, tab by tab.
    list << tab(QStringLiteral("Connections"))
         << tab(QStringLiteral("Connections"), [](App *app, QWidget *) {
                // By universe with a universe picked: the list, its settings,
                // then the DMX grid (M997).
                if (QCheckBox *by = app->findChild<QCheckBox *>(QStringLiteral("connectionsByUniverse")))
                    by->setChecked(true);
                if (QTreeWidget *t = app->findChild<QTreeWidget *>(QStringLiteral("connectionsTree")))
                    if (t->topLevelItemCount() > 0)
                    {
                        t->setCurrentItem(t->topLevelItem(0));
                        t->topLevelItem(0)->setSelected(true);
                    }
            })
         << tab(QStringLiteral("Fixtures"))
         << tab(QStringLiteral("Lighting Studio"))
         << tab(QStringLiteral("Build"))
         << tab(QStringLiteral("Build"), [](App *app, QWidget *) {
                if (Scene *s = firstFunction<Scene>(docOf(app), Function::SceneType))
                    ProgrammingManager::openFunction(s->id());
            })
         << tab(QStringLiteral("Show Tree"))
         << tab(QStringLiteral("Show Tree"), [](App *app, QWidget *) {
                // A cue, as a click on it opens it (the Workbench docks in).
                ShowTreeController *st = docOf(app)->showTree();
                for (const ShowTree::Production &p : st->productions())
                    for (const ShowTree::CueList &l : p.lists)
                        for (const ShowTree::Cue &c : l.cues)
                            if (!c.layers.isEmpty())
                            {
                                ShowTreeView::instance()->selectNode(c.id);
                                return;
                            }
            })
         << tab(QStringLiteral("Show Tree"), [](App *app, QWidget *) {
                // A layer: the layer editor.
                ShowTreeController *st = docOf(app)->showTree();
                for (const ShowTree::Production &p : st->productions())
                    for (const ShowTree::CueList &l : p.lists)
                        for (const ShowTree::Cue &c : l.cues)
                            if (!c.layers.isEmpty())
                            {
                                ShowTreeView::instance()->selectNode(c.layers.first().id, c.id);
                                return;
                            }
            })
         << tab(QStringLiteral("Show Tree"), [](App *app, QWidget *) {
                // Notes: a note on one cue, then a cue with none (the walker's
                // UX-34: the note just taken down still drawn).
                ShowTreeController *st = docOf(app)->showTree();
                QList<quint32> cues;
                for (const ShowTree::Production &p : st->productions())
                    for (const ShowTree::CueList &l : p.lists)
                        for (const ShowTree::Cue &c : l.cues)
                            cues << c.id;
                if (cues.size() < 2)
                    return;
                ShowTreeView *view = ShowTreeView::instance();
                view->selectNode(cues.at(0));
                view->notesPane()->addNote(QStringLiteral("Half reads hot on the chorus"));
                view->selectNode(cues.at(1));
            })
         << tab(QStringLiteral("Functions"))
         << tab(QStringLiteral("Shows"))
         << tab(QStringLiteral("Virtual Console"))
         << tab(QStringLiteral("Simple Desk"))
         << tab(QStringLiteral("Run"));
    // The two Build and three Show Tree rows: told apart by their state.
    list[4].name += QStringLiteral(" scene open");
    list[6].name += QStringLiteral(" cue");
    list[7].name += QStringLiteral(" layer");
    list[8].name += QStringLiteral(" notes emptied");


    // The Look Editor, page by page (in the Workbench, as Build shows it).
    list << lookScreen(QStringLiteral("colour"), QLCPalette::Color)
         << screen(QStringLiteral("Workbench look colour, wheel+ring"), ringColourLook)
         << lookScreen(QStringLiteral("dimmer"), QLCPalette::Dimmer)
         << lookScreen(QStringLiteral("aim"), QLCPalette::Aim)
         << lookScreen(QStringLiteral("pan/tilt"), QLCPalette::PanTilt)
         << lookScreen(QStringLiteral("shutter"), QLCPalette::Shutter)
         << lookScreen(QStringLiteral("strobe"), QLCPalette::Strobe)
         << lookScreen(QStringLiteral("gobo"), QLCPalette::Gobo)
         << lookScreen(QStringLiteral("zoom"), QLCPalette::Zoom)
         << lookScreen(QStringLiteral("beam"), QLCPalette::Beam)
         << lookScreen(QStringLiteral("effect"), QLCPalette::Effect)
         << lookScreen(QStringLiteral("formation"), QLCPalette::Formation);

    /* The Followspot effect's editor in Build, in the app window: its rows
       fit the pane at 1024 and 1280 wide, none cut at the side (UX-34). */
    {
        Screen fs = tab(QStringLiteral("Build"), [](App *app, QWidget *) {
            Doc *doc = docOf(app);
            QLCPalette *follow = new QLCPalette(QLCPalette::Effect, doc);
            follow->setName(QStringLiteral("Layout Followspot"));
            follow->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath(QStringLiteral("followspot")));
            follow->setEffectParamValue(QStringLiteral("framing"), 2);
            doc->addPalette(follow);
            Scene *scene = new Scene(doc);
            scene->setName(QStringLiteral("Layout Follow"));
            doc->addFunction(scene);
            for (quint32 fid : someFixtures(doc, 2))
                scene->addFixture(fid);
            scene->addPalette(follow->id());
            ProgrammingManager::openFunction(scene->id());
            QCoreApplication::processEvents();
            if (ProgrammingManager *pm = ProgrammingManager::instance())
                pm->workbench()->editPalette(follow->id());
        });
        fs.name += QStringLiteral(" followspot editor");
        list << fs;
    }

    // The empty states (UX-34, UX-77: a sentence wraps, never cut), the
    // speed masters in the status bar (UX-34: none shown at no width).
    list << screen(QStringLiteral("Workbench nothing loaded"), [](App *app) -> QWidget * {
                return new Workbench(docOf(app));
            })
         << screen(QStringLiteral("Build scenes none yet"), [](App *) -> QWidget * {
                QWidget *w = new QWidget;
                QVBoxLayout *v = new QVBoxLayout(w);
                v->addWidget(new ProgrammingOutline(extraDoc()));
                w->setMinimumSize(220, 160);
                return w;
            })
         << screen(QStringLiteral("Speed masters in the status bar"), speedMastersInTheStatusBar,
                   [](App *, QWidget *) { QTest::qWait(80); });

    // Workbench with a scene, and the stock function editors.
    list << screen(QStringLiteral("Workbench scene"), [](App *app) -> QWidget * {
                Workbench *wb = new Workbench(docOf(app));
                if (Scene *s = firstFunction<Scene>(docOf(app), Function::SceneType))
                    wb->load(s->id());
                return wb;
            })
         << screen(QStringLiteral("Scene editor"), [](App *app) -> QWidget * {
                Scene *s = firstFunction<Scene>(docOf(app), Function::SceneType);
                return s == nullptr ? nullptr : new SceneEditor(nullptr, s, docOf(app), false);
            })
         << screen(QStringLiteral("Chaser editor"), [](App *app) -> QWidget * {
                Chaser *c = firstFunction<Chaser>(docOf(app), Function::ChaserType);
                return c == nullptr ? nullptr : new ChaserEditor(nullptr, c, docOf(app));
            })
         << screen(QStringLiteral("Collection editor"), [](App *app) -> QWidget * {
                Collection *c = firstFunction<Collection>(docOf(app), Function::CollectionType);
                return c == nullptr ? nullptr : new CollectionEditor(nullptr, c, docOf(app));
            })
         << screen(QStringLiteral("EFX editor"), [](App *app) -> QWidget * {
                EFX *e = new EFX(docOf(app));
                docOf(app)->addFunction(e);
                return new EFXEditor(nullptr, e, docOf(app));
            })
         << screen(QStringLiteral("RGB Matrix editor"), [](App *app) -> QWidget * {
                RGBMatrix *m = new RGBMatrix(docOf(app));
                docOf(app)->addFunction(m);
                return new RGBMatrixEditor(nullptr, m, docOf(app));
            });

    // Panels.
    list << screen(QStringLiteral("Formation editor"), [](App *app) -> QWidget * {
                return new FormationEditor(docOf(app));
            })
         << screen(QStringLiteral("Show Review panel"), [](App *app) -> QWidget * {
                return new ShowReviewPanel(docOf(app));
            })
         << screen(QStringLiteral("Before the House Opens"), [](App *app) -> QWidget * {
                return new PreshowCheck(docOf(app));
            })
         << screen(QStringLiteral("Why is this on panel"), [](App *app) -> QWidget * {
                // As a right-click on a fixture opens it.
                const QList<quint32> ids = someFixtures(docOf(app), 1);
                return ids.isEmpty() ? nullptr : WhyOnPanel::showFor(docOf(app), ids.first());
            })
         << screen(QStringLiteral("Effects page"), [](App *app) -> QWidget * {
                return new EffectsPage(docOf(app));
            })
         << screen(QStringLiteral("Speed masters panel"), [](App *app) -> QWidget * {
                return new SpeedMastersPanel(docOf(app));
            })
         << screen(QStringLiteral("Control map panel"), [](App *app) -> QWidget * {
                return new ControlMapPanel(docOf(app));
            })
         << screen(QStringLiteral("Palette manager"), [](App *app) -> QWidget * {
                return new PaletteManager(docOf(app));
            })
         << screen(QStringLiteral("Universe output view"), [](App *app) -> QWidget * {
                return new UniverseOutputView(docOf(app));
            })
         << screen(QStringLiteral("Cue runner compact"), [](App *app) -> QWidget * {
                return new CueRunner(docOf(app), CueRunner::Compact);
            })
         << screen(QStringLiteral("Cue runner list"), [](App *app) -> QWidget * {
                return new CueRunner(docOf(app), CueRunner::List);
            })
         << screen(QStringLiteral("Studio stage overview"), [](App *app) -> QWidget * {
                return new StructureStudioView(docOf(app), StructureStudioView::StageKind, 0);
            });

    // Dialogs.
    list << screen(QStringLiteral("Build command bar long reply"), [](App *app) -> QWidget * {
                /* The bar's answer to a line it cannot run, as long as the
                   longest the command line gives: it wraps under the line,
                   it does not widen the window or run off the edge. */
                BuildCommandBar::Host host;
                BuildCommandBar *bar = new BuildCommandBar(docOf(app), host);
                bar->findChild<QLabel *>(QStringLiteral("buildCommandMessage"))->setText(QStringLiteral("Don't know \u201cmake\u201d. Did you mean \u201cmain\u201d? (help main) "
                                               "Start with a group or a fixture, then what to set: Towers colour "
                                               "Blue dimmer 45. Type help for every word, with examples."));
                return bar;
            })
         << screen(QStringLiteral("Add Fixture"), [](App *app) -> QWidget * {
                return new AddFixture(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Add Fixture WLED pixels"), [](App *app) -> QWidget * {
                /* A WLED Lantern on Network (ArtNet/sACN) in its Pixels mode,
                   400 LEDs: the LEDs row, what the device said and the
                   universes it takes. */
                Doc *doc = docOf(app);
                if (doc->fixtureDefCache()->fixtureDef("WLED", "Lantern") == nullptr)
                {
                    QLCFixtureDef *def = new QLCFixtureDef();
                    if (def->loadXML(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/WLED/WLED-Lantern.qxf")
                            != QFile::NoError || !doc->fixtureDefCache()->addFixtureDef(def))
                        delete def;
                }
                AddFixture *af = new AddFixture(nullptr, doc);
                const QList<QTreeWidgetItem *> found =
                    af->m_tree->findItems("Lantern", Qt::MatchExactly | Qt::MatchRecursive);
                if (found.isEmpty())
                    return af;
                af->m_tree->setCurrentItem(found.first());
                if (QComboBox *conn = af->findChild<QComboBox *>("m_connectionCombo"))
                    conn->setCurrentIndex(conn->findData(
                        AddFixture::connectionKey(Fixture::Network, Fixture::ArtNetTransport)));
                // No IP: nothing is asked of a device from here.
                const int idx = af->m_modeCombo->findText(QStringLiteral("Pixels (Multi RGB)"));
                if (idx >= 0)
                {
                    if (QSpinBox *leds = af->findChild<QSpinBox *>("m_ledsSpin"))
                        leds->setValue(400);
                    af->m_modeCombo->setCurrentIndex(idx);
                    QMetaObject::invokeMethod(af, "slotModeActivated", Q_ARG(int, idx));
                }
                return af;
            })
         << screen(QStringLiteral("Patch inventory"), [](App *app) -> QWidget * {
                return new PatchInventoryDialog(docOf(app), someFixtures(docOf(app)));
            })
         << screen(QStringLiteral("Gobo Wheels"), [](App *app) -> QWidget * {
                // As a right-click on several lights of one kind opens it.
                Doc *doc = docOf(app);
                QList<quint32> ids;
                for (quint32 id : GoboWheelsDialog::withGoboWheels(doc, someFixtures(doc, 1000)))
                {
                    if (GoboWheelsDialog::whyNot(doc, QList<quint32>(ids) << id).isEmpty() && ids.size() < 3)
                        ids << id;
                }
                return ids.isEmpty() ? nullptr : new GoboWheelsDialog(doc, ids);
            })
         << screen(QStringLiteral("Patch list"), [](App *app) -> QWidget * {
                return new PatchListDialog(docOf(app));
            })
         << screen(QStringLiteral("Connection editor"), [](App *app) -> QWidget * {
                return new ConnectionEditor(docOf(app), 0);
            })
         << screen(QStringLiteral("Universe patch editor"), [](App *app) -> QWidget * {
                return new InputOutputPatchEditor(nullptr, 0, docOf(app)->inputOutputMap(), docOf(app));
            })
         << screen(QStringLiteral("Settings"), [](App *app) -> QWidget * {
                return new AppSettings(app);
            })
         << screen(QStringLiteral("Hazards & Crew"), [](App *app) -> QWidget * {
                return new ShowSettingsDialog(docOf(app));
            })
         << screen(QStringLiteral("Show Status"), [](App *) -> QWidget * {
                return new ShowStatusDialog();
            })
         << screen(QStringLiteral("Show differences"), [](App *app) -> QWidget * {
                return new ShowDifferencesDialog(docOf(app));
            })
         << screen(QStringLiteral("Fixture group editor"), [](App *app) -> QWidget * {
                const QList<FixtureGroup *> groups = docOf(app)->fixtureGroups();
                return groups.isEmpty() ? nullptr
                                        : new FixtureGroupEditor(groups.first(), docOf(app), nullptr);
            })
         << screen(QStringLiteral("Create fixture group"), [](App *) -> QWidget * {
                return new CreateFixtureGroup(nullptr);
            })
         << screen(QStringLiteral("Fixture selection"), [](App *app) -> QWidget * {
                return new FixtureSelection(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Function selection"), [](App *app) -> QWidget * {
                return new FunctionSelection(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Channels selection"), [](App *app) -> QWidget * {
                return new ChannelsSelection(docOf(app));
            })
         << screen(QStringLiteral("Function wizard"), [](App *app) -> QWidget * {
                return new FunctionWizard(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Fixture remap"), [](App *app) -> QWidget * {
                return new FixtureRemap(docOf(app));
            })
         << screen(QStringLiteral("Add RGB panel"), [](App *app) -> QWidget * {
                return new AddRGBPanel(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Focus calls"), [](App *app) -> QWidget * {
                return new FocusCallsDialog(docOf(app));
            })
         << screen(QStringLiteral("Venue rig"), [](App *app) -> QWidget * {
                return new VenueRigDialog(docOf(app), QStringLiteral("Layout Hall"));
            })
         << screen(QStringLiteral("New venue from a show"), [](App *app) -> QWidget * {
                return new VenueFromShowDialog(docOf(app), QStringLiteral("Layout Hall"));
            })
         << screen(QStringLiteral("Power distribution"), [](App *app) -> QWidget * {
                return new PowerDistributionDialog(docOf(app));
            })
         << screen(QStringLiteral("Network report"), [](App *app) -> QWidget * {
                return new NetworkReportDialog(docOf(app));
            })
         << screen(QStringLiteral("Print plot"), [](App *app) -> QWidget * {
                return new PlotPrintDialog(docOf(app), PlotSheet::Context());
            })
         << screen(QStringLiteral("DMX monitor"), [](App *app) -> QWidget * {
                return new DmxMonitorWindow(docOf(app));
            })
         << screen(QStringLiteral("Controller test"), [](App *app) -> QWidget * {
                return new ControllerTestPanel(docOf(app));
            })
         << screen(QStringLiteral("Controller setup"), [](App *app) -> QWidget * {
                return new SurfaceSetupDialog(docOf(app));
            })
         << screen(QStringLiteral("Definition updates"), [](App *app) -> QWidget * {
                return new DefinitionUpdatesDialog(docOf(app));
            })
         << screen(QStringLiteral("Live capture"), [](App *app) -> QWidget * {
                return new LiveCaptureDialog(docOf(app));
            })
         << screen(QStringLiteral("Cue sheet"), [](App *app) -> QWidget * {
                const QList<ShowTree::Production> &p = docOf(app)->showTree()->productions();
                return p.isEmpty() ? nullptr : new CueSheetDialog(docOf(app), p.first().id);
            })
         << screen(QStringLiteral("Calling script"), [](App *) -> QWidget * {
                Doc *doc = scriptShow();
                return new CallingScriptView(doc, doc->showTree()->productions().first().id);
            })
         << screen(QStringLiteral("Cues from the script"), [](App *) -> QWidget * {
                Doc *doc = scriptShow();
                const quint32 prod = doc->showTree()->productions().first().id;
                return new ScriptCuesDialog(doc, prod, doc->showTree()->mainList(prod));
            })
         << screen(QStringLiteral("Create groups"), [](App *app) -> QWidget * {
                return new CreateGroupsDialog(docOf(app), someFixtures(docOf(app), 8));
            })
         << screen(QStringLiteral("Head types"), [](App *app) -> QWidget * {
                return new HeadTypesDialog(docOf(app), someFixtures(docOf(app), 8), QStringLiteral("Layout"));
            })
         << screen(QStringLiteral("Stage group"), [](App *app) -> QWidget * {
                return new StageGroupDialog(docOf(app), someFixtures(docOf(app), 8), QStringLiteral("Layout"));
            })
         << screen(QStringLiteral("Output rules"), [](App *app) -> QWidget * {
                return new OutputRulesDialog(docOf(app), someFixtures(docOf(app)));
            })
         << screen(QStringLiteral("Power profile"), [](App *app) -> QWidget * {
                return new PowerProfileDialog(docOf(app), someFixtures(docOf(app)));
            })
         << screen(QStringLiteral("Show converter"), [](App *app) -> QWidget * {
                return new ShowConverter(docOf(app));
            })
         << screen(QStringLiteral("Network topology"), [](App *app) -> QWidget * {
                return new NetworkTopologyDialog(docOf(app));
            })
         << screen(QStringLiteral("Studio group editor"), [](App *app) -> QWidget * {
                const QList<FixtureGroup *> groups = docOf(app)->fixtureGroups();
                return groups.isEmpty() ? nullptr : new StudioGroupEditor(docOf(app), groups.first()->id());
            })
         << screen(QStringLiteral("Line plan"), [](App *app) -> QWidget * {
                return new LinePlanView(docOf(app));
            })
         << screen(QStringLiteral("Refine panel"), [](App *app) -> QWidget * {
                return RefinePanel::showPanel(docOf(app), nullptr);
            })
         << screen(QStringLiteral("Focus mode setup"), [](App *app) -> QWidget * {
                Scene *s = firstFunction<Scene>(docOf(app), Function::SceneType);
                return s == nullptr ? nullptr
                                    : new FocusModeSetupDialog(docOf(app), s->id(), someFixtures(docOf(app)));
            })
         << screen(QStringLiteral("Scene group looks"), [](App *app) -> QWidget * {
                Scene *s = firstFunction<Scene>(docOf(app), Function::SceneType);
                return s == nullptr ? nullptr : new SceneGroupLooks(s, docOf(app));
            })
         << screen(QStringLiteral("Studio background"), [](App *app) -> QWidget * {
                return new MonitorBackgroundSelection(nullptr, docOf(app));
            })
         << screen(QStringLiteral("Assign hot key"), [](App *) -> QWidget * {
                return new AssignHotKey(nullptr);
            })
         << screen(QStringLiteral("About"), [](App *) -> QWidget * {
                return new AboutBox(nullptr);
            })
         << screen(QStringLiteral("Help browser"), [](App *) -> QWidget * {
                return new HelpBrowser();
            });
    return list;
}

struct Size
{
    const char *name;
    QSize size;          // empty: the screen's minimum
};

const QList<Size> &sizes()
{
    static const QList<Size> list = {
        { "min", QSize() },
        { "laptop", QSize(1280, 800) },
        { "wide", QSize(1920, 1080) },
    };
    return list;
}

QString shotsDir()
{
    return qEnvironmentVariable("LAYOUT_SANITY_SHOTS");
}

void saveShot(QWidget *top, const QString &screen, const QString &size, const QList<Finding> &found)
{
    const QString dir = shotsDir();
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    QPixmap pm = top->grab();
    if (!found.isEmpty())
    {
        QPainter p(&pm);
        p.setPen(QPen(Qt::red, 2));
        for (const Finding &f : found)
            p.drawRect(f.mark.adjusted(1, 1, -1, -1));
    }
    QString file = screen + QLatin1Char('-') + size;
    file.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]+")), QStringLiteral("_"));
    pm.save(QDir(dir).filePath(file + QStringLiteral(".png")));
}

} // namespace

/****************************************************************************
 * Tests
 ****************************************************************************/

void LayoutSanity_Test::initTestCase()
{
    // A HOME of our own: never the real user's folders or settings.
    static QTemporaryDir home;
    QVERIFY(home.isValid());
    qputenv("HOME", home.path().toLocal8Bit());
    qputenv("USERPROFILE", home.path().toLocal8Bit());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    EffectScriptCache::setSystemDirectoriesOverride(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts",
                                                    QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts");

    m_app = new App();
    m_app->init();
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    // A finished course show: fixtures, groups, looks, scenes, a production.
    // A copy in a folder of our own: a venue is saved beside its show
    // (<show>.venues.xml), and the one in docs/course is shared with every
    // other test program running at the same time.
    static QTemporaryDir showDir;
    QVERIFY(showDir.isValid());
    const QString showCopy = showDir.filePath(QStringLiteral("lesson-3-9-finish.qlcc"));
    QVERIFY(QFile::copy(QStringLiteral(COURSE_DIR "/shows/lesson-3-9-finish.qlcc"), showCopy));
    QCOMPARE(m_app->loadXML(showCopy), QFile::NoError);
    // The course files are saved at their lesson's level (Student for this
    // one); these screens are the whole app's, so they are checked at Standard.
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    m_app->doc()->resetModified();
    m_app->showNormal();
    settle();
}

void LayoutSanity_Test::cleanupTestCase()
{
    for (const Known &k : knownIssues())
    {
        const QString key = QStringLiteral("%1|%2|%3").arg(k.screen, k.size, k.finding);
        if (!m_seenKnown.contains(key))
            qWarning().noquote() << "layoutsanity: known issue no longer seen, remove its row:"
                                 << k.screen << k.size << k.finding << k.todo;
    }
    delete g_ringDoc;
    g_ringDoc = nullptr;
    qDeleteAll(g_extraDocs);
    g_extraDocs.clear();
    if (m_app != nullptr)
    {
        m_app->doc()->resetModified();
        delete m_app;
        m_app = nullptr;
    }
}

void LayoutSanity_Test::theCheckerFindsWhatItShould()
{
    // Clean: a column of a label, a button and a stack with a hidden page.
    {
        QWidget top;
        QVBoxLayout *v = new QVBoxLayout(&top);
        v->addWidget(new QLabel(QStringLiteral("A label")));
        v->addWidget(new QPushButton(QStringLiteral("A button")));
        QStackedWidget *stack = new QStackedWidget;
        stack->addWidget(new QPushButton(QStringLiteral("On show")));
        stack->addWidget(new QPushButton(QStringLiteral("Hidden page, same place")));
        v->addWidget(stack);
        QScrollArea *scroll = new QScrollArea;
        QWidget *body = new QWidget;
        QVBoxLayout *bv = new QVBoxLayout(body);
        for (int i = 0; i < 20; ++i)
            bv->addWidget(new QPushButton(QStringLiteral("Row %1").arg(i)));
        scroll->setWidget(body);
        v->addWidget(scroll);
        // An overlay on purpose, marked.
        QLabel *badge = new QLabel(QStringLiteral("Overlay"), &top);
        badge->setProperty("layoutSanityOverlay", true);
        top.resize(300, 300);
        top.show();
        settle();
        badge->move(10, 10);
        badge->show();
        const QList<Finding> f = inspect(&top);
        QStringList t;
        for (const Finding &x : f)
            t << x.text;
        QVERIFY2(f.isEmpty(), qPrintable(t.join(QLatin1Char('\n'))));
    }

    // Broken: a button laid over a label, one hanging out of the window,
    // a label squeezed short of its words.
    {
        QWidget top;
        top.resize(200, 100);
        QLabel *under = new QLabel(QStringLiteral("Under"), &top);
        under->setGeometry(10, 10, 80, 24);
        QPushButton *over = new QPushButton(QStringLiteral("Over"), &top);
        over->setGeometry(20, 12, 80, 24);
        QPushButton *out = new QPushButton(QStringLiteral("Out"), &top);
        out->setGeometry(150, 60, 120, 24);
        QLabel *squeezed = new QLabel(QStringLiteral("A rather long label text"), &top);
        squeezed->setGeometry(10, 60, 40, 24);
        top.show();
        settle();
        const QList<Finding> f = inspect(&top);
        QStringList t;
        for (const Finding &x : f)
            t << x.text;
        const QString all = t.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QStringLiteral("overlap QLabel \"Under\"")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("clipped QPushButton \"Out\"")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("text-cut QLabel \"A rather long label text\"")), qPrintable(all));
    }
}

void LayoutSanity_Test::theShowTreeShowsCueNamesWithFreshSettings()
{
    /* initTestCase() runs on a HOME of its own and nothing here has moved a
       splitter: these are the default sizes. */
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    m_app->switchToTabContaining(view);
    QSplitter *split = view->findChild<QSplitter *>(QStringLiteral("stSplitter"));
    QTreeWidget *tree = nullptr;
    for (QTreeWidget *t : view->findChildren<QTreeWidget *>())
        if (tree == nullptr && t->headerItem() != nullptr && t->headerItem()->text(0) == QLatin1String("Show"))
            tree = t;
    QVERIFY(split != nullptr && tree != nullptr);
    for (const QSize &z : { QSize(1280, 800), QSize(1024, 640) })
    {
        m_app->resize(z);
        settle();
        QTest::qWait(100);
        settle();
        // Cue rows: "1.0.1 Verse" -- number, then a name. At 1280 every one of
        // a usual length is shown whole; at 1024 the first is.
        static const QRegularExpression cueText(QStringLiteral("^\\d+\\.\\d+\\.\\d+(\\.\\d+)? \\S"));
        QList<QTreeWidgetItem *> cues;
        for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it)
            if (cueText.match((*it)->text(0)).hasMatch() && (*it)->text(0).size() > 8
                && (*it)->text(0).size() <= 18)
                cues << *it;
        QVERIFY2(!cues.isEmpty(), "no cue row in the Show Tree");
        QString what;
        for (QTreeWidgetItem *cue : z.width() >= 1280 ? cues : cues.mid(0, 1))
        {
            // It is shown whole: its rect holds the text and the room it needs.
            const QRect r = tree->visualItemRect(cue);
            const int need = tree->fontMetrics().horizontalAdvance(cue->text(0)) + 24;
            what = QStringLiteral("%1x%2: \"%3\" needs %4 px, the row has %5 (panes %6)")
                       .arg(z.width()).arg(z.height()).arg(cue->text(0)).arg(need).arg(r.width())
                       .arg(QStringLiteral("%1").arg(split->sizes().at(1)));
            QVERIFY2(r.width() >= need, qPrintable(what));
        }
        // ...and the page is not starved to give it.
        QVERIFY2(split->sizes().at(2) >= 400, qPrintable(what));
        /* A cue's own layer, a level further in: its name whole too, when
           the info column beside it has nothing to say (UX-36). */
        /* What a layer row shows of its name: column 0's own rect (past the
           indent) against the room its icon and name need, as the view's
           own delegate measures them; short of that, the name is drawn
           elided, and this returns it as drawn. Equal to the name: whole. */
        auto shownName = [tree](QTreeWidgetItem *item) {
            QList<int> rows;
            for (QTreeWidgetItem *it = item; it != nullptr; it = it->parent())
                rows.prepend(it->parent() != nullptr ? it->parent()->indexOfChild(it)
                                                      : tree->indexOfTopLevelItem(it));
            QModelIndex index;
            for (int row : rows)
                index = tree->model()->index(row, ShowTreeView::NameCol, index);
            const QRect r = tree->visualRect(index);
            QStyleOptionViewItem opt;
            opt.initFrom(tree->viewport());
            opt.font = tree->font();
            opt.fontMetrics = tree->fontMetrics();
            const int iconPx = tree->iconSize().isValid()
                ? tree->iconSize().width() : tree->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, tree);
            opt.decorationSize = QSize(iconPx, iconPx);
            const int need = tree->itemDelegateForIndex(index)->sizeHint(opt, index).width();
            if (r.width() >= need)
                return item->text(0);
            const int textNeeds = tree->fontMetrics().horizontalAdvance(item->text(0));
            return tree->fontMetrics().elidedText(item->text(0), Qt::ElideRight, textNeeds - (need - r.width()));
        };
        int layersSeen = 0;
        QTreeWidgetItem *aLayer = nullptr;
        for (QTreeWidgetItem *cue : cues.mid(0, 1))
        {
            cue->setExpanded(true);
            settle();
            for (int i = 0; i < cue->childCount(); ++i)
            {
                QTreeWidgetItem *layer = cue->child(i);
                if (layer->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::LayerNode
                    || !layer->text(ShowTreeView::InfoCol).isEmpty() || layer->text(0).size() > 14)
                    continue;
                ++layersSeen;
                aLayer = layer;
                QVERIFY2(shownName(layer) == layer->text(0),
                         qPrintable(QStringLiteral("%1x%2: layer \"%3\" shows as \"%4\"")
                                        .arg(z.width()).arg(z.height()).arg(layer->text(0), shownName(layer))));
            }
        }
        QVERIFY2(layersSeen > 0, "no layer under the first cue to look at");
        // The check sees a cut: the names' column squeezed, the name is "…".
        {
            const int was = tree->header()->sectionSize(ShowTreeView::NameCol);
            view->m_fittingColumns = true;          // not a user's drag
            tree->header()->resizeSection(ShowTreeView::NameCol, tree->indentation() * 5 + 30);
            view->m_fittingColumns = false;
            settle();
            const QString squeezed = shownName(aLayer);
            view->fitTreeColumns();
            settle();
            QVERIFY2(squeezed != aLayer->text(0),
                     qPrintable(QStringLiteral("a squeezed column still shows \"%1\" whole (was %2 px)")
                                    .arg(squeezed).arg(was)));
        }

        /* A show whose rows have nothing in the info column (no "main",
           nothing carried): the column gives the names its room, as a pane
           that showed "Tow…" for a layer needed (UX-36). */
        if (z.width() == 1024)
        {
            QHash<QTreeWidgetItem *, QString> info;
            for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it)
                if (!(*it)->text(ShowTreeView::InfoCol).isEmpty())
                {
                    info.insert(*it, (*it)->text(ShowTreeView::InfoCol));
                    (*it)->setText(ShowTreeView::InfoCol, QString());
                }
            view->measureInfoColumn();
            view->fitTreeColumns();
            const int infoWidth = tree->header()->sectionSize(ShowTreeView::InfoCol);
            for (auto it = info.constBegin(); it != info.constEnd(); ++it)
                it.key()->setText(ShowTreeView::InfoCol, it.value());
            view->measureInfoColumn();
            view->fitTreeColumns();
            QVERIFY2(infoWidth <= tree->header()->minimumSectionSize(),
                     qPrintable(QStringLiteral("an empty info column keeps %1 px").arg(infoWidth)));
        }
    }
    m_app->resize(1280, 800);
    settle();
}

namespace
{
/* WCAG relative luminance and contrast. */
double luminance(QRgb c)
{
    auto lin = [](int v) {
        const double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : qPow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin(qRed(c)) + 0.7152 * lin(qGreen(c)) + 0.0722 * lin(qBlue(c));
}

double contrast(QRgb a, QRgb b)
{
    const double la = luminance(a), lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

bool closeTo(QRgb a, QRgb b, int tol = 3)
{
    return qAbs(qRed(a) - qRed(b)) <= tol && qAbs(qGreen(a) - qGreen(b)) <= tol
           && qAbs(qBlue(a) - qBlue(b)) <= tol;
}
} // namespace

void LayoutSanity_Test::theLayerPageShowsItsSections()
{
    using namespace AttributeSections;
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    const int oldTheme = m_app->theme();
    // Docking the layer selects its fixtures: put back what was selected (the footer test reads it).
    const QList<quint32> oldSelection = doc->programmerSelection();

    // A layer with a value in most sections and an effect.
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, doc);
    fx->setName(QStringLiteral("Sections Chase"));
    doc->addPalette(fx);
    const quint32 prod = st->addProduction(QStringLiteral("Sections"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Sections"));
    const quint32 cue = st->addCue(list, -1, QStringLiteral("Every section"));
    ShowTree::Target t;
    if (!doc->fixtureGroups().isEmpty())
        t.groups << doc->fixtureGroups().first()->id();
    else
        t.fixtures = someFixtures(doc);
    // A row is there only for what a light in the layer can do: one with a
    // gobo, a zoom and the rest is needed to see them all.
    for (const FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("AT-Spots") && !t.groups.contains(g->id()))
            t.groups << g->id();
    const quint32 layer = st->addLayer(cue, t);
    QVERIFY(layer != ShowTree::invalidId());
    for (const quint32 pid : { paletteOf(doc, QLCPalette::Color), paletteOf(doc, QLCPalette::Dimmer),
                               paletteOf(doc, QLCPalette::PanTilt), paletteOf(doc, QLCPalette::Shutter), fx->id() })
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(pid)));
    auto cleanup = qScopeGuard([&]() {
        if (view->isWorkbenchDocked())
            view->closeWorkbench();
        st->removeProduction(prod);
        doc->deletePalette(fx->id());
        m_app->setTheme(oldTheme);
        doc->setProgrammerSelection(oldSelection);
        m_app->resize(1280, 800);
        settle();
        doc->resetModified();
    });

    const QStringList want = { QStringLiteral("colour"), QStringLiteral("dimmer"), QStringLiteral("position"),
                               QStringLiteral("gobo"), QStringLiteral("beam"), QStringLiteral("shutter"),
                               QStringLiteral("effect") };
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    settle();
    // The page's sections, top to bottom, as they show.
    auto sections = [](QWidget *page) {
        QList<QWidget *> out;
        for (QWidget *w : page->findChildren<QWidget *>())
            if (w->objectName().startsWith(QLatin1String("stSection:")) && w->isVisibleTo(page))
                out << w;
        std::sort(out.begin(), out.end(), [](QWidget *a, QWidget *b) {
            return a->mapTo(a->window(), QPoint()).y() < b->mapTo(b->window(), QPoint()).y();
        });
        return out;
    };
    QList<QWidget *> cells;
    auto checkSections = [&](QWidget *page, const QString &where) {
        cells = sections(page);
        QVERIFY2(!cells.isEmpty(), qPrintable(where + ": no sections"));
        QStringList kinds;
        for (QWidget *c : cells)
            kinds << c->property("sectionKind").toString();
        for (const QString &k : want)
            QVERIFY2(kinds.contains(k), qPrintable(where + ": no " + k + " section in " + kinds.join(',')));
        QWidget *host = cells.first()->parentWidget();
        const QImage img = host->grab().toImage();
        const qreal dpr = img.devicePixelRatio();
        QRgb previous = 0;
        for (int i = 0; i < cells.size(); ++i)
        {
            QWidget *c = cells.at(i);
            const QString what = where + " " + c->objectName();
            // Its icon, left of its bold title.
            QWidget *icon = c->findChild<QWidget *>(QStringLiteral("stSectionIcon"));
            QLabel *title = c->findChild<QLabel *>();
            QVERIFY2(icon != nullptr && title != nullptr, qPrintable(what + ": no icon or title"));
            QVERIFY2(icon->property("hasIcon").toBool() && icon->isVisibleTo(page), qPrintable(what + ": no icon"));
            QVERIFY2(icon->geometry().right() < title->geometry().left(), qPrintable(what + ": icon not left of title"));
            QVERIFY2(title->font().bold(), qPrintable(what + ": title not bold"));
            QVERIFY2(!title->text().isEmpty() && !title->text().startsWith(QLatin1Char(' ')),
                     qPrintable(what + ": title \"" + title->text() + "\""));
            // The icon is drawn (not a blank square).
            const QImage ic = icon->grab().toImage();
            int inked = 0;
            for (int y = 0; y < ic.height(); ++y)
                for (int x = 0; x < ic.width(); ++x)
                    if (!closeTo(ic.pixel(x, y), host->palette().color(QPalette::Window).rgb(), 8))
                        ++inked;
            QVERIFY2(inked > ic.width() * ic.height() / 10, qPrintable(what + ": the icon is blank"));
            // Its band behind it: the colour its index says, a step off the page.
            const int band = c->property("sectionBand").toInt();
            const QColor expect = bandColour(host->palette(), band);
            const QPoint at = c->mapTo(host, QPoint(-2, c->height() / 2));
            const QRgb got = img.pixel(qRound(at.x() * dpr), qRound(at.y() * dpr));
            QVERIFY2(closeTo(got, expect.rgb()),
                     qPrintable(QStringLiteral("%1: band %2 is %3, not %4").arg(what).arg(band)
                                    .arg(QColor(got).name(), expect.name())));
            QVERIFY2(got != host->palette().color(QPalette::Window).rgb(), qPrintable(what + ": no band"));
            if (i > 0)
                QVERIFY2(got != previous, qPrintable(what + ": the same band as the section above"));
            previous = got;
            // The text reads on it (WCAG AA), the grey of carried-in values about as well as on the page.
            const QPalette pal = host->palette();
            const double text = contrast(pal.color(QPalette::WindowText).rgb(), got);
            QVERIFY2(text >= 4.5, qPrintable(QStringLiteral("%1: text contrast %2").arg(what).arg(text)));
            const QRgb grey = pal.color(QPalette::Disabled, QPalette::Text).rgb();
            const double onBand = contrast(grey, got), onPage = contrast(grey, pal.color(QPalette::Window).rgb());
            QVERIFY2(onBand >= onPage * 0.75 || onBand >= 3.0,
                     qPrintable(QStringLiteral("%1: grey contrast %2 (page %3)").arg(what).arg(onBand).arg(onPage)));
        }
        // A child row (Zoom under Beam) is inset past its section's title.
        QLabel *zoom = nullptr;
        for (QLabel *l : host->findChildren<QLabel *>())
            if (l->text() == QLatin1String("Zoom") && l->isVisibleTo(page))
                zoom = l;
        QVERIFY2(zoom != nullptr && zoom->property("sectionChild").toBool() && zoom->indent() >= childIndent(),
                 qPrintable(where + ": Zoom is not inset under Beam"));
    };

    for (const int theme : { int(App::ThemeDefault), int(App::ThemeVSCodeDark) })
    {
        m_app->setTheme(theme);
        const QString themeName = theme == App::ThemeDefault ? QStringLiteral("light") : QStringLiteral("dark");
        for (const QSize &z : { QSize(1280, 800), QSize(1470, 956), QSize(1920, 1080) })
        {
            const QString where = QStringLiteral("%1 %2x%3").arg(themeName).arg(z.width()).arg(z.height());
            m_app->resize(z);
            m_app->switchToTabContaining(view);
            QVERIFY(view->selectNode(layer, cue));
            settle();
            QTest::qWait(50);
            settle();
            // The shots first: a failure below still leaves them to look at.
            if (!shots.isEmpty())
            {
                QDir().mkpath(shots);
                m_app->grab().save(QStringLiteral("%1/layerpage-%2-%3x%4.png").arg(shots, themeName)
                                       .arg(z.width()).arg(z.height()));
            }
            QWidget *page = view->findChild<QWidget *>(QStringLiteral("stLayerPage"));
            QVERIFY(page != nullptr && page->isVisible());
            checkSections(page, where);
            if (QTest::currentTestFailed())
                return;

            // Release: "This cue", right under Play / Solo, above the layer's title.
            QWidget *rig = page->findChild<QWidget *>(QStringLiteral("stLayerRig"));
            QWidget *strip = page->findChild<QWidget *>(QStringLiteral("stLayerThisCue"));
            QCheckBox *release = page->findChild<QCheckBox *>(QStringLiteral("stLayerRelease"));
            QVERIFY(rig != nullptr && strip != nullptr && release != nullptr);
            QVERIFY2(strip->isVisible() && release->isVisible() && release->parentWidget() == strip,
                     qPrintable(where + ": Release is not in the This cue strip"));
            QCOMPARE(release->text(), QStringLiteral("Release"));
            QVERIFY(release->toolTip().contains(QStringLiteral("Release after this cue")));
            QVERIFY2(rig->isVisible() && strip->y() >= rig->geometry().bottom()
                         && strip->y() - rig->geometry().bottom() <= 12,
                     qPrintable(QStringLiteral("%1: the strip is at %2, Play / Solo end at %3")
                                    .arg(where).arg(strip->y()).arg(rig->geometry().bottom())));
            const QImage stripImg = strip->grab().toImage();
            const QRgb stripBg = stripImg.pixel(qRound(4 * stripImg.devicePixelRatio()), stripImg.height() / 2);
            QVERIFY2(closeTo(stripBg, bandColour(strip->palette(), 0).rgb()), qPrintable(where + ": the strip has no band"));

            /* Its links ("Steps (12)", "Make Reusable…") read on the page and
               in a field (WCAG AA) and are drawn in the theme's Link colour,
               after a theme change too -- the dark themes had kept a dark blue. */
            {
                const QPalette app = QApplication::palette();
                const QColor link = app.color(QPalette::Link);
                const double onWindow = contrast(link.rgb(), app.color(QPalette::Window).rgb());
                const double onBase = contrast(link.rgb(), app.color(QPalette::Base).rgb());
                QVERIFY2(onWindow >= 4.5 && onBase >= 4.5,
                         qPrintable(QStringLiteral("%1: link %2 contrast %3 on the page, %4 in a field")
                                        .arg(where, link.name()).arg(onWindow).arg(onBase)));
                QLabel *contents = page->findChild<QLabel *>(QStringLiteral("stLayerContents"));
                QVERIFY(contents != nullptr && contents->isVisible() && contents->text().contains(QLatin1String("<a ")));
                // Its underline is a line of the link's own colour.
                const QImage li = contents->grab().toImage();
                int linkPixels = 0;
                for (int y = 0; y < li.height(); ++y)
                    for (int x = 0; x < li.width(); ++x)
                        if (closeTo(li.pixel(x, y), link.rgb(), 6))
                            ++linkPixels;
                QVERIFY2(linkPixels >= 6, qPrintable(QStringLiteral("%1: the layer's links are not drawn in %2")
                                                         .arg(where, link.name())));
            }

            // Notes, none: the header, then the add box, and no hole between.
            ShowNotesPane *notes = view->notesPane();
            QLabel *nTitle = notes->findChild<QLabel *>(QStringLiteral("stNotesTitle"));
            QWidget *nInput = notes->findChild<QWidget *>(QStringLiteral("stNoteInput"));
            QVERIFY(nTitle != nullptr && nInput != nullptr);
            QVERIFY2(nInput->isVisible(), qPrintable(where + ": nowhere to add a note"));
            const int top = nTitle->mapTo(notes, QPoint(0, nTitle->height())).y();
            const int box = nInput->mapTo(notes, QPoint()).y();
            const int line = notes->fontMetrics().lineSpacing();
            const int gap = box - top;
            QVERIFY2(gap <= line, qPrintable(QStringLiteral("%1: %2 px between the notes' header and the add box "
                                                            "(a line is %3)")
                                                 .arg(where).arg(gap).arg(line)));

            // His screen and up: the rows through the effect without scrolling.
            QScrollArea *scroll = nullptr;
            for (QWidget *w = cells.first()->parentWidget(); w != nullptr && scroll == nullptr; w = w->parentWidget())
                scroll = qobject_cast<QScrollArea *>(w);
            QVERIFY(scroll != nullptr);
            QWidget *last = cells.last();
            const int lastBottom = last->mapTo(scroll->viewport(), QPoint(0, last->height())).y();
            qInfo().noquote() << "sections" << where << "viewport" << scroll->viewport()->height()
                              << "effect title ends at" << lastBottom << "notes" << notes->height();
            if (z.height() >= 956)
                QVERIFY2(lastBottom <= scroll->viewport()->height(),
                         qPrintable(QStringLiteral("%1: the effect's row ends at %2, the rows show %3")
                                        .arg(where).arg(lastBottom).arg(scroll->viewport()->height())));

            // Lent to the Workbench: the same sections there.
            QVERIFY(view->openInWorkbench(cue, layer));
            settle();
            QTest::qWait(50);
            settle();
            if (!shots.isEmpty())
                m_app->grab().save(QStringLiteral("%1/workbench-%2-%3x%4.png").arg(shots, themeName)
                                       .arg(z.width()).arg(z.height()));
            QVERIFY2(page->isVisible(), qPrintable(where + ": the layer page is not in the Workbench"));
            checkSections(page, where + " (Workbench)");
            if (QTest::currentTestFailed())
                return;
            view->closeWorkbench();
            settle();
        }
    }
}

/* UX-77: every cue, hit and layer of the course's show, on every tab, and its
   productions, cue lists, songs and hits: the page has names, values and what is wrong, and no line on how it works (owner,
   2026-12-29: "no one is gonna read all that"). */
void LayoutSanity_Test::theCommandLinesAnswerReads()
{
    QVERIFY(tab(QStringLiteral("Show Tree")).make(m_app) != nullptr);
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    const int oldTheme = m_app->theme();
    auto cleanup = qScopeGuard([&]() {
        m_app->setTheme(oldTheme);
        view->runCommand(QStringLiteral("clear"));
        settle();
    });
    QLabel *said = view->findChild<QLabel *>(QStringLiteral("stCommandMessage"));
    QVERIFY(said != nullptr);
    QStringList bad;
    auto reads = [&](int theme, const char *when) {
        const QColor ink = said->palette().color(QPalette::WindowText), paper = qApp->palette().color(QPalette::Window);
        if (StateColours::contrast(ink, paper) < 4.5)
            bad << QStringLiteral("theme %1, %2: %3 on %4").arg(theme).arg(QLatin1String(when), ink.name(), paper.name());
    };
    for (int theme : { App::ThemeTan, App::ThemeBlue, App::ThemeQLCOriginal, App::ThemeRedShift, App::ThemeVSCodeDark })
    {
        m_app->setTheme(theme);
        settle();
        reads(theme, "as picked");
        view->showTyped(QStringLiteral("cd /"), QStringLiteral("Also changed 1.0.2 Chorus"));
        reads(theme, "an edit's line");
        QVERIFY(view->runCommand(QStringLiteral("cd /")));
        reads(theme, "a line's answer");
        QVERIFY(!view->runCommand(QStringLiteral("cd nowhere at all")));
        view->showTyped(QStringLiteral("cd /"));
        reads(theme, "an edit's line after an error");
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));
}

void LayoutSanity_Test::theShowTreePagesDontExplain()
{
    QVERIFY(tab(QStringLiteral("Show Tree")).make(m_app) != nullptr);
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    ShowTreeController *st = m_app->doc()->showTree();
    m_app->resize(1440, 900);
    const ShowTreeView::CueTab oldTab = view->cueTab();
    // A row picked selects its fixtures and plays its cue: put back what was
    // selected, and nothing playing (the footer test reads both).
    const QList<quint32> oldSelection = m_app->doc()->programmerSelection();
    auto cleanup = qScopeGuard([&]() {
        view->setCueMoreOpen(false);
        view->showCueTab(oldTab);
        st->stopPreview();
        m_app->doc()->setProgrammerSelection(oldSelection);
        m_app->resize(1280, 800);
        settle();
    });
    view->setCueMoreOpen(true);

    // Lists of names, as long as what they list.
    const QStringList names = { QStringLiteral("stCueTracked"), QStringLiteral("stCueNext"), QStringLiteral("stCueLooks"),
                                QStringLiteral("stLayerContents"), QStringLiteral("stFixed"),
                                QStringLiteral("stListInfo") };
    const int most = 12;
    QSet<QString> wordy;
    int pages = 0;
    auto look = [&](const char *pageName, const QString &at) {
        QCoreApplication::processEvents();
        QWidget *page = view->findChild<QWidget *>(pageName);
        QVERIFY2(page != nullptr && page->isVisible(), qPrintable(at));
        ++pages;
        for (const QLabel *l : page->findChildren<QLabel *>())
        {
            if (!l->isVisible() || names.contains(l->objectName()))
                continue;
            QTextDocument d;
            d.setHtml(l->text());
            const QString said = (Qt::mightBeRichText(l->text()) ? d.toPlainText() : l->text()).simplified();
            if (said.split(QLatin1Char(' ')).count() > most)
                wordy << QStringLiteral("%1: %2").arg(at, said);
        }
        // What was taken off is there to ask for.
        int asks = 0;
        for (const QToolButton *b : page->findChildren<QToolButton *>())
            if (b->text() == QStringLiteral("ⓘ") && b->isVisible())
            {
                ++asks;
                QVERIFY2(!b->toolTip().isEmpty(), qPrintable(at));
            }
        QVERIFY2(asks == 1, qPrintable(at));
    };
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            const QList<ShowTree::ResolvedCue> on = st->resolved(l);
            for (int i = 0; i < l.cues.count(); ++i)
            {
                const quint32 cue = l.cues.at(i).id;
                const QString name = st->cueLabel(l, i);
                QVERIFY2(view->selectNode(cue), qPrintable(name));
                for (int t = 0; t < ShowTreeView::CueTabCount; ++t)
                {
                    view->showCueTab(ShowTreeView::CueTab(t));
                    look("stCuePage", QStringLiteral("cue %1, tab %2").arg(name).arg(t));
                    if (QTest::currentTestFailed())
                        return;
                }
                for (const ShowTree::ResolvedLayer &rl : on.at(i).layers)
                {
                    if (rl.own ? !view->selectNode(rl.layerId, cue) : !view->selectTracked(cue, rl.target.signature()))
                        continue;       // a hit's, folded away
                    look("stLayerPage", QStringLiteral("%1 in cue %2").arg(st->targetLabel(rl.target), name));
                    if (QTest::currentTestFailed())
                        return;
                }
            }
        }
    QVERIFY2(pages > 60, qPrintable(QString::number(pages)));

    // The rows above the cues: a page each, its own ⓘ beside the title.
    QTreeWidget *tree = view->findChild<QTreeWidget *>(QStringLiteral("stTree"));
    QVERIFY(tree != nullptr);
    const QList<QPair<int, QString>> about = { { ShowTreeView::ProductionNode, QStringLiteral("stProdAbout") },
                                               { ShowTreeView::ListNode, QStringLiteral("stListAbout") },
                                               { ShowTreeView::SectionNode, QStringLiteral("stSectionAbout") },
                                               { -1, QStringLiteral("stListAbout") } };      // the Hits: a list of looks
    for (const QPair<int, QString> &one : about)
    {
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it != nullptr && row == nullptr; ++it)
        {
            const int kind = (*it)->data(0, ShowTreeView::KindRole).toInt();
            const bool hits = kind == ShowTreeView::ListNode && st->isLooks((*it)->data(0, ShowTreeView::IdRole).toUInt());
            if ((hits ? -1 : kind) == one.first)
                row = *it;
        }
        QVERIFY2(row != nullptr, qPrintable(one.second));
        const QString name = row->text(0);
        tree->setCurrentItem(row);
        look("stInspector", name);
        if (QTest::currentTestFailed())
            return;
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
            QVERIFY(m_app->grab().save(QStringLiteral("%1/treepage-%2.png").arg(shots).arg(one.first)));
        const QToolButton *b = view->findChild<QToolButton *>(one.second);
        QVERIFY2(b != nullptr && b->isVisible() && b->toolTip().split(QLatin1Char(' ')).count() > most, qPrintable(name));
    }
    QVERIFY2(wordy.isEmpty(), qPrintable(QStringList(wordy.cbegin(), wordy.cend()).join(QLatin1Char('\n'))));
}

void LayoutSanity_Test::theCueReuseRowShots()
{
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(shots);
    QVERIFY(tab(QStringLiteral("Show Tree")).make(m_app) != nullptr);
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    // A cue that is not reusable: its Reuse row offers "Make Reusable…".
    ShowTreeController *st = m_app->doc()->showTree();
    quint32 cue = ShowTree::invalidId();
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            for (const ShowTree::Cue &c : l.cues)
                if (cue == ShowTree::invalidId() && c.reusable == ShowTree::invalidId())
                    cue = c.id;
    QVERIFY(cue != ShowTree::invalidId());
    QVERIFY(view->selectNode(cue));
    view->setCueMoreOpen(true);     // the Links row is under More Cue Settings
    const int oldTheme = m_app->theme();
    const QPalette light = QApplication::palette();
    auto cleanup = qScopeGuard([&]() {
        view->setCueMoreOpen(false);
        QApplication::setPalette(light);
        m_app->setTheme(oldTheme);
        m_app->resize(1280, 800);
        settle();
    });
    m_app->resize(1440, 900);
    settle();
    QLabel *reuse = view->findChild<QLabel *>(QStringLiteral("stCueReuse"));
    QVERIFY(reuse != nullptr && reuse->isVisible());
    QVERIFY2(reuse->text().contains(QLatin1String("<a ")), qPrintable(reuse->text()));
    auto shoot = [&](const QString &name) {
        settle();
        for (QScrollArea *sa : view->findChildren<QScrollArea *>())
            if (sa->isAncestorOf(reuse) && sa->isVisible())
                sa->ensureWidgetVisible(reuse, 0, 120);
        settle();
        QVERIFY(m_app->grab().save(QStringLiteral("%1/cue-reuse-%2-1440x900.png").arg(shots, name)));
    };
    shoot(QStringLiteral("light"));
    QApplication::setPalette(App::themePalette(App::ThemeVSCodeDark, light));
    shoot(QStringLiteral("dark"));
    QApplication::setPalette(light);
    shoot(QStringLiteral("light-again"));
    m_app->setTheme(App::ThemeVSCodeDark);
    shoot(QStringLiteral("dark-theme"));
}

namespace
{
/** The colours @p label's links are drawn in, as its text reads under the
 *  application palette now (an anchor takes the palette's Link colour, or
 *  its own style's). */
QList<QColor> linkColours(const QLabel *label)
{
    QTextDocument doc;
    doc.setHtml(label->text());
    QList<QColor> out;
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
        {
            const QTextCharFormat f = it.fragment().charFormat();
            if (!f.isAnchor() || f.anchorHref().isEmpty() || it.fragment().text().trimmed().isEmpty())
                continue;
            const QColor c = f.foreground().style() == Qt::NoBrush
                                 ? label->palette().color(label->foregroundRole()) : f.foreground().color();
            if (!out.contains(c))
                out << c;
        }
    return out;
}

/** Each visible label with a link in @p top: its links are drawn in the
 *  colour their text reads now (not one left from the palette before) and,
 *  with @p onBackground, at 4.5:1 or better on what is drawn behind them
 *  (the label's most common colour). @p checked gets each label's name. */
QStringList unreadableLinks(QWidget *top, const QString &where, bool onBackground, QStringList *checked)
{
    QStringList bad;
    const QImage shot = top->grab().toImage();
    const qreal dpr = shot.devicePixelRatio();
    for (QLabel *l : top->findChildren<QLabel *>())
    {
        if (!l->isVisible() || l->window() != top->window() || l->textFormat() == Qt::PlainText
            || !l->text().contains(QLatin1String("<a "), Qt::CaseInsensitive))
            continue;
        const QRect vis = l->visibleRegion().boundingRect();
        if (vis.width() < 8 || vis.height() < 6)
            continue;
        const QRect r(l->mapTo(top, vis.topLeft()), vis.size());
        const QRect px = QRect(qRound(r.x() * dpr), qRound(r.y() * dpr), qRound(r.width() * dpr),
                               qRound(r.height() * dpr)).intersected(shot.rect());
        QHash<QRgb, int> counts;
        for (int y = px.top(); y <= px.bottom(); ++y)
            for (int x = px.left(); x <= px.right(); ++x)
                ++counts[shot.pixel(x, y) | 0xff000000];
        QRgb bg = 0;
        int most = -1;
        for (auto it = counts.cbegin(); it != counts.cend(); ++it)
            if (it.value() > most)
            {
                most = it.value();
                bg = it.key();
            }
        QTextDocument plain;
        plain.setHtml(l->text());
        const QString name = (l->objectName().isEmpty() ? QStringLiteral("\"%1\"").arg(plain.toPlainText().left(40))
                                                        : l->objectName());
        if (checked != nullptr)
            *checked << name;
        for (const QColor &c : linkColours(l))
        {
            const double ratio = contrast(c.rgb(), bg);
            if (onBackground && ratio < 4.5)
                bad << QStringLiteral("%1: %2's link %3 is %4:1 on %5")
                           .arg(where, name, c.name()).arg(ratio, 0, 'f', 2).arg(QColor(bg).name());
            int drawn = 0;
            for (int y = px.top(); y <= px.bottom(); ++y)
                for (int x = px.left(); x <= px.right(); ++x)
                    if (closeTo(shot.pixel(x, y), c.rgb(), 8))
                        ++drawn;
            if (drawn < 4)
                bad << QStringLiteral("%1: %2's link is not drawn in %3 (its text reads it so now)")
                           .arg(where, name, c.name());
        }
    }
    return bad;
}
} // namespace

void LayoutSanity_Test::everyLinkReadsInBothThemes()
{
    // Every theme's Link: 4.5:1 on its page (Window) and in a field (Base).
    for (const QPair<int, QString> &t : App::themeChoices())
    {
        const QPalette pal = App::themePalette(t.first, m_app->m_defaultPalette);
        for (QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive })
            for (QPalette::ColorRole role : { QPalette::Link, QPalette::LinkVisited })
                for (QPalette::ColorRole on : { QPalette::Window, QPalette::Base })
                {
                    const double ratio = contrast(pal.color(g, role).rgb(), pal.color(g, on).rgb());
                    QVERIFY2(ratio >= 4.5, qPrintable(QStringLiteral("theme %1: %2 %3 is %4:1 on %5 %6")
                                                          .arg(t.second).arg(int(role))
                                                          .arg(pal.color(g, role).name()).arg(ratio, 0, 'f', 2)
                                                          .arg(int(on)).arg(pal.color(g, on).name())));
                }
    }

    const int oldTheme = m_app->theme();
    const QPalette light = QApplication::palette();
    /* The cue page's links include "Make Reusable…", behind More Cue
       Settings at Standard (the depth plan, D1): open, so it is read. */
    if (ShowTreeView::instance() != nullptr)
        ShowTreeView::instance()->setCueMoreOpen(true);
    auto cleanup = qScopeGuard([&]() {
        if (ShowTreeView::instance() != nullptr)
            ShowTreeView::instance()->setCueMoreOpen(false);
        QApplication::setPalette(light);
        m_app->setTheme(oldTheme);
        m_app->resize(1280, 800);
        settle();
    });
    QStringList failures, checked;
    for (const Screen &s : screens())
    {
        /* The app window's pages; not the two that add to the show (a
           followspot scene left open, a note), which later tests read. */
        if (s.owned || s.name.contains(QLatin1String("followspot")) || s.name.contains(QLatin1String("notes")))
            continue;
        QWidget *top = s.make(m_app);
        if (top == nullptr)
            continue;
        m_app->resize(1440, 900);
        settle();
        if (s.prepare)
        {
            s.prepare(m_app, top);
            settle();
        }
        // The light theme the page was built in.
        failures << unreadableLinks(top, s.name + QStringLiteral(" light"), true, &checked);
        /* A palette change alone (macOS's appearance switch, a test's
           setPalette): the links follow it, there and back. Behind them the
           chrome's palette(...) stylesheet may not have caught up, so only
           the colour they are drawn in is checked. */
        QApplication::setPalette(App::themePalette(App::ThemeVSCodeDark, m_app->m_defaultPalette));
        settle();
        failures << unreadableLinks(top, s.name + QStringLiteral(" dark (palette)"), false, nullptr);
        QApplication::setPalette(light);
        settle();
        failures << unreadableLinks(top, s.name + QStringLiteral(" light again (palette)"), false, nullptr);
        // Settings > Appearance: a dark theme, then back.
        m_app->setTheme(App::ThemeVSCodeDark);
        settle();
        failures << unreadableLinks(top, s.name + QStringLiteral(" dark"), true, nullptr);
        m_app->setTheme(oldTheme);
        settle();
    }
    qInfo().noquote() << "links checked:" << checked.join(QStringLiteral(", "));
    // The UX review's case is among them: the cue page's "Make Reusable…".
    QVERIFY2(checked.contains(QStringLiteral("stCueReuse")), qPrintable(checked.join(QStringLiteral(", "))));
    QVERIFY2(failures.isEmpty(), qPrintable(QLatin1Char('\n') + failures.join(QLatin1Char('\n'))));
}

void LayoutSanity_Test::theRecordPointerReadsAsAButton()
{
    QVERIFY(tab(QStringLiteral("Build")).make(m_app) != nullptr);
    // A scene of its own with a value in it: something to record.
    Doc *doc = m_app->doc();
    const QList<quint32> fixtures = someFixtures(doc, 1);
    QVERIFY(!fixtures.isEmpty());
    Scene *scene = new Scene(doc);
    scene->setName(QStringLiteral("Layout Record Pointer"));
    QVERIFY(doc->addFunction(scene));
    scene->setValue(fixtures.first(), 0, 200);
    const quint32 sceneId = scene->id();
    ProgrammingManager::openFunction(sceneId);
    const int oldTheme = m_app->theme();
    auto cleanup = qScopeGuard([&]() {
        if (ProgrammingManager *pm = ProgrammingManager::instance())
            pm->workbench()->clear();
        doc->deleteFunction(sceneId);
        doc->resetModified();
        m_app->setTheme(oldTheme);
        m_app->resize(1280, 800);
        settle();
    });
    settle();
    QToolButton *pointer = nullptr;
    for (QToolButton *l : m_app->findChildren<QToolButton *>(QStringLiteral("workbenchRecordPointer")))
        if (l->isVisible())
            pointer = l;
    QVERIFY2(pointer != nullptr, "no Record as a Cue button in Build with a scene open");
    // A button as the one above it (Play / Stop): the same style, the same
    // height, its words whole.
    QToolButton *play = pointer->parentWidget()->findChild<QToolButton *>(QStringLiteral("workbenchPlay"));
    QVERIFY(play != nullptr && play->isVisible());
    QCOMPARE(pointer->toolButtonStyle(), play->toolButtonStyle());
    QCOMPARE(pointer->autoRaise(), play->autoRaise());
    QCOMPARE(pointer->styleSheet(), play->styleSheet());
    QCOMPARE(pointer->font(), play->font());
    QCOMPARE(pointer->height(), play->height());
    QVERIFY(!pointer->text().contains(QLatin1Char('<')));
    QVERIFY(!pointer->toolTip().isEmpty());
    QVERIFY(pointer->width() >= pointer->sizeHint().width());
    QVERIFY(pointer->isEnabled());

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty())
        return;
    QDir().mkpath(shots);
    for (const QString &theme : { QStringLiteral("light"), QStringLiteral("dark") })
    {
        m_app->setTheme(theme == QLatin1String("dark") ? int(App::ThemeVSCodeDark) : oldTheme);
        for (const QSize &sz : { QSize(1440, 900), QSize(1024, 640) })
        {
            m_app->resize(sz);
            settle();
            QVERIFY(pointer->isVisible());
            const QString size = QStringLiteral("%1x%2").arg(sz.width()).arg(sz.height());
            QVERIFY(m_app->grab().save(QStringLiteral("%1/record-pointer-%2-%3.png").arg(shots, theme, size)));
        }
    }
}

/* Bench 12-15 M11 and D8: Record as a Cue was a link whose underline stayed
   on in some themes; it is a button now. What is drawn, in every theme, at
   rest, with the pointer on it and after it left: words that read on the
   button (4.5:1), and no row of pixels under them as an underline. */
namespace
{
// The best contrast of any pixel with the commonest colour (the button's own
// face), and whether a row inside the frame is nearly all in the text colour.
double drawnText(const QImage &img, bool *underlined)
{
    const QRect in = img.rect().adjusted(4, 4, -4, -4);
    QHash<QRgb, int> seen;
    for (int y = in.top(); y <= in.bottom(); ++y)
        for (int x = in.left(); x <= in.right(); ++x)
            ++seen[img.pixel(x, y)];
    QRgb face = 0;
    int most = 0;
    for (auto it = seen.constBegin(); it != seen.constEnd(); ++it)
        if (it.value() > most)
        {
            most = it.value();
            face = it.key();
        }
    double best = 1.0;
    for (auto it = seen.constBegin(); it != seen.constEnd(); ++it)
        best = qMax(best, contrast(it.key(), face));
    *underlined = false;
    for (int y = in.top(); y <= in.bottom(); ++y)
    {
        int run = 0, longest = 0;
        for (int x = in.left(); x <= in.right(); ++x)
        {
            run = contrast(img.pixel(x, y), face) > best * 0.6 ? run + 1 : 0;
            longest = qMax(longest, run);
        }
        *underlined = *underlined || longest > in.width() / 2;
    }
    return best;
}
}

void LayoutSanity_Test::theRecordPointerReadsInEveryTheme()
{
    QVERIFY(tab(QStringLiteral("Build")).make(m_app) != nullptr);
    Doc *doc = m_app->doc();
    const QList<quint32> fixtures = someFixtures(doc, 1);
    QVERIFY(!fixtures.isEmpty());
    Scene *scene = new Scene(doc);
    scene->setName(QStringLiteral("Layout Record Pointer Themes"));
    QVERIFY(doc->addFunction(scene));
    scene->setValue(fixtures.first(), 0, 200);
    const quint32 sceneId = scene->id();
    ProgrammingManager::openFunction(sceneId);
    const int oldTheme = m_app->theme();
    auto cleanup = qScopeGuard([&]() {
        if (ProgrammingManager *pm = ProgrammingManager::instance())
            pm->workbench()->clear();
        doc->deleteFunction(sceneId);
        doc->resetModified();
        m_app->setTheme(oldTheme);
        settle();
    });
    QStringList failures, seen;
    for (const auto &t : App::themeChoices())
    {
        m_app->setTheme(t.first);
        settle();
        QToolButton *pointer = nullptr;
        for (QToolButton *b : m_app->findChildren<QToolButton *>(QStringLiteral("workbenchRecordPointer")))
            if (b->isVisible())
                pointer = b;
        if (pointer == nullptr)
        {
            failures << t.second + QStringLiteral(": no button shown");
            continue;
        }
        QWidget *away = m_app->statusBar();
        auto look = [&](const QString &when) {
            settle();
            bool underlined = false;
            const double ratio = drawnText(pointer->grab().toImage(), &underlined);
            seen << QStringLiteral("%1 %2: %3:1").arg(t.second, when).arg(ratio, 0, 'f', 1);
            if (ratio < 4.5)
                failures << seen.last();
            if (underlined)
                failures << QStringLiteral("%1 %2: underlined").arg(t.second, when);
        };
        QTest::mouseMove(away, away->rect().center());
        look(QStringLiteral("at rest"));
        QTest::mouseMove(pointer, pointer->rect().center());
        look(QStringLiteral("under the pointer"));
        QTest::mouseMove(away, away->rect().center());
        look(QStringLiteral("after it left"));
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("; ")) + QStringLiteral(" || ") + seen.join(QStringLiteral(" || "))));
}

void LayoutSanity_Test::aLongBuildBarReplyWrapsAndLeavesTheLine()
{
    BuildCommandBar::Host host;
    BuildCommandBar bar(docOf(m_app), host);
    QLabel *msg = bar.findChild<QLabel *>(QStringLiteral("buildCommandMessage"));
    QLineEdit *line = bar.findChild<QLineEdit *>(QStringLiteral("buildCommand"));
    QVERIFY(msg != nullptr && line != nullptr);
    msg->setText(QString(QStringLiteral("Don't know this word, but here is a long answer. ")).repeated(6));
    bar.resize(700, 200);
    bar.show();
    settle();
    // The line keeps most of the bar, the reply sits over it whole, and the
    // bar's own minimum does not grow with the text.
    QVERIFY2(line->width() >= 300, qPrintable(QString::number(line->width())));
    QVERIFY(msg->geometry().bottom() <= line->mapTo(&bar, QPoint(0, 0)).y());
    QVERIFY(msg->height() >= 2 * msg->fontMetrics().height());
    QVERIFY2(bar.minimumSizeHint().width() < 700, qPrintable(QString::number(bar.minimumSizeHint().width())));
}

void LayoutSanity_Test::theWebAccessStatusIsReadable()
{
    Doc *doc = docOf(m_app);
    ShowWebAccess *web = doc->webAccess();
    using LA = NetworkRoute::LocalAddress;
    const QList<LA> list = {
        { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.17")), 24 },
        { QStringLiteral("vlan0"), QHostAddress(QStringLiteral("172.18.2.17")), 24 },
    };
    NetworkRoute::setResolverForTest([list]() { return list; }, [](const QHostAddress &) {
        return QHostAddress(QStringLiteral("192.168.1.17"));
    });
    auto restore = qScopeGuard([doc, web]() {
        NetworkRoute::setResolverForTest(nullptr, nullptr);
        doc->inputOutputMap()->setRigNetworks(QStringList());
        web->reset();
        web->setStatus(ShowWebAccess::Off, QString());
    });
    /* Each state as the server reports it for that setting (no server in
       this test): the status always says the reach that is chosen. */
    struct State { const char *name; bool on; bool network; ShowWebAccess::Reach reach; const char *rig; };
    const State states[] = {
        { "off", false, false, ShowWebAccess::AllNetworks, "" },
        { "all-networks", true, true, ShowWebAccess::AllNetworks, "172.18.2.0/24" },
        { "show-network", true, true, ShowWebAccess::ShowNetworkOnly, "172.18.2.0/24" },
        { "show-network-none", true, true, ShowWebAccess::ShowNetworkOnly, "10.40.0.0/16" },
        { "auto-show-network", true, true, ShowWebAccess::ShowNetworkWhenThere, "172.18.2.0/24" },
        { "auto-testing", true, true, ShowWebAccess::ShowNetworkWhenThere, "10.40.0.0/16" },
    };
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    for (const State &st : states)
    {
        doc->inputOutputMap()->setRigNetworks(QString::fromLatin1(st.rig).isEmpty() ? QStringList()
                                                                                    : QStringList{ QString::fromLatin1(st.rig) });
        web->setEnabled(st.on);
        web->setNetwork(st.network);
        web->setReach(st.reach);
        if (!st.on)
            web->setStatus(ShowWebAccess::Off, QString());
        else if (web->bindHost().isEmpty())
            web->setStatus(ShowWebAccess::Failed, QString(),
                           QStringLiteral("Show network only: this computer has no address on the show network "
                                          "(10.40.0.0/16). Join it, or reach it from all networks."));
        else
            web->setStatus(ShowWebAccess::Running, QStringLiteral("http://%1:9999/")
                               .arg(web->bindHost() == QLatin1String("0.0.0.0") ? QStringLiteral("<this computer's address>")
                                                                                 : web->bindHost()));
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            QScrollArea scroll;
            scroll.setWidgetResizable(true);
            ShowControlSyncPage *page = new ShowControlSyncPage(doc);
            scroll.setWidget(page);
            // The page's share of Connections at that window size.
            scroll.resize(sz.width() * 6 / 10, sz.height() - 140);
            scroll.show();
            page->showSection(QStringLiteral("web"));
            settle();
            QLabel *status = page->findChild<QLabel *>(QStringLiteral("scWebStatus"));
            QGroupBox *box = page->findChild<QGroupBox *>(QStringLiteral("scWebGroup"));
            QVERIFY(status != nullptr && box != nullptr);
            scroll.ensureWidgetVisible(status);
            settle();
            const QString at = QStringLiteral("%1 %2x%3").arg(QLatin1String(st.name)).arg(sz.width()).arg(sz.height());
            // The shots first: they are the before/after whatever the checks find.
            if (!env.isEmpty())
            {
                const QDir out(QString::fromLocal8Bit(env));
                QDir().mkpath(out.absolutePath());
                const QString file = QStringLiteral("%1-%2x%3.png").arg(QLatin1String(st.name)).arg(sz.width()).arg(sz.height());
                QVERIFY(box->grab().save(out.absoluteFilePath(QStringLiteral("web-access-box-") + file)));
                QVERIFY(scroll.grab().save(out.absoluteFilePath(QStringLiteral("web-access-page-") + file)));
            }
            // The status says the reach Settings ▸ Web Pages has.
            const bool saysShow = status->text().contains(QStringLiteral("show network only"), Qt::CaseInsensitive);
            const bool showOnly = st.on && (st.reach == ShowWebAccess::ShowNetworkOnly
                                            || (st.reach == ShowWebAccess::ShowNetworkWhenThere
                                                && QLatin1String(st.rig) == QLatin1String("172.18.2.0/24")));
            QVERIFY2(saysShow == showOnly, qPrintable(at + QStringLiteral(": ") + status->text()));
            // Auto away from the rig says it is open to every network, for testing (board Q437).
            QVERIFY2(status->text().contains(QStringLiteral("reachable from every network, for testing"))
                         == (st.on && st.reach == ShowWebAccess::ShowNetworkWhenThere && !showOnly),
                     qPrintable(at + QStringLiteral(": ") + status->text()));
            QVERIFY2(status->isVisible(), qPrintable(at));
            // Full width of its box, and as tall as its wrapped text.
            QVERIFY2(status->width() >= box->width() * 3 / 4,
                     qPrintable(at + QStringLiteral(": %1 of %2").arg(status->width()).arg(box->width())));
            QVERIFY2(status->height() >= status->heightForWidth(status->width()) - 1,
                     qPrintable(at + QStringLiteral(": %1 tall, needs %2").arg(status->height())
                                         .arg(status->heightForWidth(status->width()))));
            // On a row of its own: from the box's left edge, not squeezed beside "Status:".
            QVERIFY2(status->x() <= box->contentsRect().left() + 24,
                     qPrintable(at + QStringLiteral(": starts at %1").arg(status->x())));
        }
    }
}

void LayoutSanity_Test::theStudioEditorsFitALaptop()
{
    /* One of each, as units_test builds them, in the app's show (its plot
       is the one Monitor there is), taken out again at the end. */
    Doc *doc = docOf(m_app);
    MonitorProperties *props = doc->monitorProperties();
    Truss *truss = props->addTruss();
    truss->setName(QStringLiteral("FOH"));
    truss->setLength(6.0f);
    truss->setOrigin(QVector3D(2.0f, 3.0f, 5.5f));
    Tower *tower = props->addTower();
    tower->setName(QStringLiteral("Tower A"));
    tower->setOriginX(8.0f);
    tower->setOriginY(4.0f);
    tower->setHeight(3.5f);
    tower->setShelves({ 1.2f, 2.4f });
    StagePlatform *deck = props->addPlatform();
    deck->setName(QStringLiteral("Riser"));
    deck->setWidth(2.4f);
    deck->setDepth(1.2f);
    deck->setHeight(0.4f);
    Pipe *pipe = props->addPipe();
    pipe->setName(QStringLiteral("Boom"));
    pipe->setHeight(3.0f);

    QWidget window;
    window.resize(1280, 800);
    Monitor *mon = Monitor::s_instance != nullptr ? Monitor::s_instance : new Monitor(&window, doc);
    auto takeOut = qScopeGuard([props, truss, tower, deck, pipe, doc]() {
        props->removeTruss(truss->id());
        props->removeTower(tower->id());
        props->removePlatform(deck->id());
        props->removePipe(pipe->id());
        doc->resetModified();
    });
    const QList<QPair<QString, std::function<void()>>> editors = {
        { QStringLiteral("Tower"), [mon, tower]() { mon->slotEditTower(tower->id()); } },
        { QStringLiteral("Truss"), [mon, truss]() { mon->slotEditTruss(truss->id()); } },
        { QStringLiteral("Platform"), [mon, deck]() { mon->slotEditPlatform(deck->id()); } },
        { QStringLiteral("Pipe"), [mon, pipe]() { mon->slotEditPipe(pipe->id()); } },
    };

    QStringList problems;
    for (const auto &e : editors)
    {
        const QString name = e.first;
        bool seen = false;
        QTimer poll;
        poll.setInterval(5);
        int tries = 0;
        connect(&poll, &QTimer::timeout, this, [&]() {
            QDialog *dlg = qobject_cast<QDialog *>(modalOrFixtureEditor());
            if (dlg == nullptr)
            {
                if (++tries > 400)
                    poll.stop();
                return;
            }
            poll.stop();
            seen = true;
            // Its smallest fits the laptop, as a window manager would make it.
            const QSize least = dlg->minimumSizeHint().expandedTo(dlg->minimumSize());
            if (least.width() > kLaptopRoom.width() || least.height() > kLaptopRoom.height())
                problems << QStringLiteral("%1: off-screen dialog, at least %2x%3, a laptop has %4x%5")
                                .arg(name).arg(least.width()).arg(least.height())
                                .arg(kLaptopRoom.width()).arg(kLaptopRoom.height());
            for (const QSize &sz : { kLaptopRoom, QSize(1280, 800), QSize(1920, 1080) })
            {
                dlg->resize(sz.boundedTo(QSize(qMax(least.width(), 940), sz.height())));
                settle();
                QTest::qWait(30);
                settle();
                const QList<Finding> found = inspect(dlg);
                saveShot(dlg, QStringLiteral("Studio ") + name, QStringLiteral("%1x%2").arg(sz.width()).arg(sz.height()),
                         found);
                for (const Finding &f : found)
                    problems << QStringLiteral("%1 @ %2x%3: %4").arg(name).arg(dlg->width()).arg(dlg->height())
                                    .arg(f.text);
                // Nothing left lying on the dialog outside its layout (a
                // Pipe's unused Run angle box sat over the Geometry title).
                for (QWidget *c : dlg->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                    if (c->isVisibleTo(dlg) && !c->isWindow() && dlg->layout() != nullptr
                        && dlg->layout()->indexOf(c) < 0 && !isFloating(c))
                        problems << QStringLiteral("%1 @ %2x%3: %4 is shown outside the layout")
                                        .arg(name).arg(dlg->width()).arg(dlg->height()).arg(pathOf(c, dlg));
                // Every number box shows its whole value (a shelf height
                // read "3' 3 3/").
                for (QAbstractSpinBox *sp : dlg->findChildren<QAbstractSpinBox *>())
                {
                    QLineEdit *edit = sp->findChild<QLineEdit *>();
                    if (!sp->isVisibleTo(dlg) || edit == nullptr || sp->text().isEmpty())
                        continue;
                    const int need = edit->fontMetrics().horizontalAdvance(sp->text()) + 4;
                    if (edit->width() + kTol < need)
                        problems << QStringLiteral("%1 @ %2x%3: %4 shows \"%5\" in %6 px, needs %7")
                                        .arg(name).arg(dlg->width()).arg(dlg->height()).arg(pathOf(sp, dlg))
                                        .arg(sp->text()).arg(edit->width()).arg(need);
                }
                // OK and Cancel in the dialog, whole.
                QDialogButtonBox *bb = dlg->findChild<QDialogButtonBox *>();
                if (bb == nullptr || !bb->isVisible()
                    || !dlg->rect().contains(QRect(bb->mapTo(dlg, QPoint(0, 0)), bb->size())))
                    problems << QStringLiteral("%1 @ %2x%3: OK / Cancel out of view")
                                    .arg(name).arg(dlg->width()).arg(dlg->height());
                // The plot's edge labels clear of its measurements.
                for (StructureStudioView *view : dlg->findChildren<StructureStudioView *>())
                {
                    view->grab();
                    for (const QRectF &l : view->drawnEdgeLabels())
                        for (const QRectF &c : view->drawnCallouts())
                            if (l.intersects(c))
                                problems << QStringLiteral("%1 @ %2x%3: an edge label (%4,%5) is drawn over a "
                                                           "measurement (%6,%7)")
                                                .arg(name).arg(dlg->width()).arg(dlg->height())
                                                .arg(l.x()).arg(l.y()).arg(c.x()).arg(c.y());
                }
            }
            dlg->reject();
        });
        poll.start();
        e.second();
        poll.stop();
        if (!seen)
            problems << name + QStringLiteral(": did not open");
    }
    QVERIFY2(problems.isEmpty(), qPrintable(QLatin1Char('\n') + problems.join(QLatin1Char('\n'))));
}

void LayoutSanity_Test::menuButtonsKeepTheirArrowOffTheText()
{
    QVERIFY2(AppUtil::hasAppStyle(), "the app's style is not installed");
    QWidget top;
    QHBoxLayout *row = new QHBoxLayout(&top);
    QToolButton *plain = new QToolButton;
    plain->setText(QStringLiteral("+ Effect"));
    QToolButton *menu = new QToolButton;
    menu->setText(QStringLiteral("+ Effect"));
    menu->setMenu(new QMenu(menu));
    menu->setPopupMode(QToolButton::InstantPopup);
    QToolButton *split = new QToolButton;
    split->setText(QStringLiteral("+ Layer"));
    split->setMenu(new QMenu(split));
    split->setPopupMode(QToolButton::MenuButtonPopup);
    row->addWidget(plain);
    row->addWidget(menu);
    row->addWidget(split);
    row->addStretch(1);
    top.show();
    settle();

    // As wide as its text and its arrow; the arrow's room is the style's.
    // The room the app style makes: the arrow glyph's, at most 8 px.
    QStyleOptionToolButton roomOpt;
    roomOpt.initFrom(menu);
    roomOpt.features = QStyleOptionToolButton::HasMenu;
    roomOpt.text = menu->text();
    const int arrow = AppUtil::menuArrowRoom(&roomOpt, menu->style(), menu);
    QVERIFY(arrow > 0);
    QVERIFY2(menu->sizeHint().width() >= plain->sizeHint().width() + arrow,
             qPrintable(QStringLiteral("%1 wide, %2 without its menu, the arrow %3")
                            .arg(menu->sizeHint().width()).arg(plain->sizeHint().width()).arg(arrow)));
    QStyleOptionToolButton opt;
    opt.initFrom(split);
    opt.features = QStyleOptionToolButton::HasMenu | QStyleOptionToolButton::MenuButtonPopup;
    opt.text = split->text();
    QCOMPARE(AppUtil::menuArrowRoom(&opt, split->style(), split), 0);   // its arrow has a part of its own
    QVERIFY(inspect(&top).isEmpty());

    /* Drawn, with its menu: the text centred in the part of the button the
       arrow leaves free, its ink nowhere in the arrow's corner. Ink is read
       from the upper half of the text's rows (the arrow is drawn in the
       bottom-right corner) and inside the button's frame. Without the
       style's drawControl() the text is centred on the whole button: half
       an arrow further right, onto the arrow. */
    auto inkOf = [](QToolButton *b) {
        const QImage img = b->grab().toImage();
        const int w = img.width(), h = img.height();
        // The face: the commonest shade where the text is read.
        QHash<int, int> shades;
        for (int x = 3; x < w - 3; ++x)
            for (int y = h / 4; y <= h / 2; ++y)
                ++shades[img.pixelColor(x, y).lightness()];
        int face = 0, most = -1;
        for (auto it = shades.constBegin(); it != shades.constEnd(); ++it)
            if (it.value() > most)
            {
                most = it.value();
                face = it.key();
            }
        int left = -1, right = -1;
        for (int x = 3; x < w - 3; ++x)
            for (int y = h / 4; y <= h / 2; ++y)
                // 40: also a greyed button's text (Stop All with nothing running).
                if (qAbs(img.pixelColor(x, y).lightness() - face) > 40)
                {
                    if (left < 0)
                        left = x;
                    right = x;
                    break;
                }
        return qMakePair(left, right);
    };
    auto clearOfArrow = [&](QToolButton *b, bool centred) -> QString {
        const QPair<int, int> ink = inkOf(b);
        const int w = b->width();
        const QString where = QStringLiteral("\"%1\": text ink x=%2..%3 on a button %4 wide, arrow %5")
                                  .arg(b->text()).arg(ink.first).arg(ink.second).arg(w).arg(arrow);
        if (ink.first < 0)
            return where + QStringLiteral(": no text drawn");
        if (ink.second >= w - arrow)
            return where + QStringLiteral(": the text runs into the arrow's corner");
        const double centre = (ink.first + ink.second) / 2.0;
        if (centred && qAbs(centre - (w - arrow) / 2.0) > 3.0)
            return where + QStringLiteral(": the text is not centred left of the arrow (centre %1, want %2)")
                               .arg(centre).arg((w - arrow) / 2.0);
        return QString();
    };
    menu->resize(menu->sizeHint());
    settle();
    {
        const QString bad = clearOfArrow(menu, true);
        QVERIFY2(bad.isEmpty(), qPrintable(bad));
    }

    /* Press-and-hold (DelayedPopup) buttons keep their size, unless one
       asks (giveMenuArrowRoom()): Stop All, the most used of them. */
    QToolButton *held = new QToolButton;
    held->setText(QStringLiteral("Stop All"));
    held->setMenu(new QMenu(held));
    held->setPopupMode(QToolButton::DelayedPopup);
    QToolButton *heldPlain = new QToolButton;
    heldPlain->setText(QStringLiteral("Stop All"));
    row->addWidget(held);
    row->addWidget(heldPlain);
    settle();
    QVERIFY2(held->sizeHint().width() < heldPlain->sizeHint().width() + arrow,
             "a DelayedPopup button is widened without asking");
    AppUtil::giveMenuArrowRoom(held);
    held->resize(held->sizeHint());
    settle();
    QVERIFY(held->sizeHint().width() >= heldPlain->sizeHint().width() + arrow);
    {
        const QString bad = clearOfArrow(held, true);
        QVERIFY2(bad.isEmpty(), qPrintable(bad));
    }
    // The app's own, in the main bar (an icon at its left: not centred).
    QToolButton *stopAll = m_app->findChild<QToolButton *>(QStringLiteral("showStopAll"));
    QVERIFY(stopAll != nullptr);
    // A split button (UX review M4): the arrow is a part of its own.
    QCOMPARE(stopAll->popupMode(), QToolButton::MenuButtonPopup);
    m_app->resize(kSmallestWindow);
    settle();
    QVERIFY2(stopAll->isVisible() && stopAll->width() >= menuArrowNeeds(stopAll) - kTol,
             qPrintable(QStringLiteral("Stop All is %1 wide, needs %2").arg(stopAll->width()).arg(menuArrowNeeds(stopAll))));
    // Icon only (the word is in the tooltip): the arrow sits on the icon's
    // corner, as on any icon button, so there is no text to clear it.
    if (stopAll->toolButtonStyle() != Qt::ToolButtonIconOnly
        && stopAll->popupMode() != QToolButton::MenuButtonPopup)
    {
        const QString bad = clearOfArrow(stopAll, false);
        QVERIFY2(bad.isEmpty(), qPrintable(bad));
    }
    saveShot(m_app, QStringLiteral("Main bar"), QStringLiteral("1024x640"), {});
    m_app->resize(1280, 800);
    settle();

    // The checker: a menu button squeezed to its text alone is found.
    QWidget bad;
    QToolButton *squeezed = new QToolButton(&bad);
    squeezed->setText(QStringLiteral("+ Effect"));
    squeezed->setMenu(new QMenu(squeezed));
    squeezed->setPopupMode(QToolButton::InstantPopup);
    squeezed->setGeometry(0, 0, squeezed->fontMetrics().horizontalAdvance(squeezed->text()) + 8, 24);
    bad.resize(200, 40);
    bad.show();
    settle();
    QStringList t;
    for (const Finding &f : inspect(&bad))
        t << f.text;
    QVERIFY2(t.join(QLatin1Char('\n')).contains(QStringLiteral("menu-arrow-over-text")), qPrintable(t.join('\n')));
}

void LayoutSanity_Test::theSceneGroupLooksShowNamesAtTheSmallest()
{
    Doc *doc = docOf(m_app);
    Scene *scene = nullptr;
    for (Function *f : doc->functions())
        if (Scene *s = qobject_cast<Scene *>(f))
            if (scene == nullptr && !s->palettes().isEmpty())
                scene = s;
    if (scene == nullptr)
        QSKIP("no scene with looks in the show");
    SceneGroupLooks looks(scene, doc);
    looks.show();
    settle();
    looks.resize(looks.minimumSizeHint());
    settle();
    QTreeWidget *list = looks.findChild<QTreeWidget *>(QStringLiteral("sceneLooks"));
    QVERIFY(list != nullptr);
    QVERIFY(list->topLevelItemCount() > 0);
    const QFontMetrics fm = list->fontMetrics();
    for (int i = 0; i < list->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *it = list->topLevelItem(i);
        const QString text = it->text(0).left(14);
        const int icon = list->iconSize().isValid() ? list->iconSize().width()
                                                    : list->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, list);
        const int need = fm.horizontalAdvance(text) + list->indentation() + icon + 12;
        QVERIFY2(list->header()->sectionSize(0) >= need,
                 qPrintable(QStringLiteral("\"%1\" needs %2 px, its column has %3 at %4x%5")
                                .arg(it->text(0)).arg(need).arg(list->header()->sectionSize(0))
                                .arg(looks.width()).arg(looks.height())));
    }
    /* ...and asks for no more than that: the list's floor is the Workbench
       editor pane's, which must stay narrow (Windows CI 043j: 76 characters,
       from a floor that counted the branch line twice, two spare letters and
       24 px of slack on top). Fourteen characters, the fades, a
       scroll bar, the frame, and a pixel or two of rounding. */
    const int icon = list->iconSize().isValid() ? list->iconSize().width()
                                                : list->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, list);
    const int bar = list->style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, list)
                        ? 0 : list->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, list);
    // A fade column: its heading, or the widest of the times it shows.
    const int margins = 2 * (list->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, list) + 1);
    int cell = 0;
    for (const QString &t : { QStringLiteral("scene"), QStringLiteral("snap"), QStringLiteral("10.5 s"),
                              QStringLiteral("\u2014") })
        cell = qMax(cell, fm.horizontalAdvance(t) + margins);
    const int fades = qMax(cell, qMax(list->header()->sectionSize(1), list->header()->sectionSizeHint(1)))
                      + qMax(cell, qMax(list->header()->sectionSize(2), list->header()->sectionSizeHint(2)));
    const int fits = fm.horizontalAdvance(QStringLiteral("Full Colour Wash").left(14) + QChar(0x2026)) + list->indentation() + icon + 12
                     + fades + bar + 2 * list->frameWidth();
    QVERIFY2(list->minimumWidth() <= fits + 2,
             qPrintable(QStringLiteral("the looks list asks for %1 px, %2 hold fourteen characters and the fades")
                            .arg(list->minimumWidth()).arg(fits)));
}

void LayoutSanity_Test::scrollingBodiesTakeTheWheel()
{
    QWidget top;
    QVBoxLayout *outer = new QVBoxLayout(&top);
    QWidget *body = new QWidget;
    QVBoxLayout *rows = new QVBoxLayout(body);
    QList<QDoubleSpinBox *> spins;
    QList<QComboBox *> combos;
    for (int i = 0; i < 20; ++i)
    {
        QDoubleSpinBox *sp = new QDoubleSpinBox;
        sp->setRange(0.0, 100.0);
        sp->setValue(50.0);
        rows->addWidget(sp);
        spins << sp;
        QComboBox *cb = new QComboBox;
        cb->addItems({ QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three") });
        cb->setCurrentIndex(1);
        rows->addWidget(cb);
        combos << cb;
    }
    QScrollArea *area = AppUtil::verticalScroller(body, &top);
    outer->addWidget(area);
    QPushButton *ok = new QPushButton(QStringLiteral("OK"));
    outer->addWidget(ok);
    // A row added later is guarded too.
    QDoubleSpinBox *late = new QDoubleSpinBox;
    late->setRange(0.0, 100.0);
    late->setValue(50.0);
    rows->addWidget(late);
    top.resize(300, 240);
    top.show();
    top.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&top));
    settle();
    QVERIFY(area->verticalScrollBar()->maximum() > 0);
    QCOMPARE(area->focusPolicy(), Qt::NoFocus);

    auto wheel = [](QWidget *w) {
        const QPointF at(w->width() / 2.0, w->height() / 2.0);
        QWheelEvent ev(at, w->mapToGlobal(at), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(w, &ev);
    };
    ok->setFocus();
    const int scrolled = area->verticalScrollBar()->value();
    wheel(spins.at(1));
    wheel(combos.at(1));
    wheel(late);
    QCOMPARE(spins.at(1)->value(), 50.0);
    QCOMPARE(combos.at(1)->currentIndex(), 1);
    QCOMPARE(late->value(), 50.0);
    QVERIFY2(area->verticalScrollBar()->value() > scrolled, "the wheel didn't scroll the body");
    QVERIFY(!spins.at(1)->hasFocus());

    // The field being edited takes it.
    spins.at(1)->setFocus();
    QVERIFY(spins.at(1)->hasFocus());
    wheel(spins.at(1));
    QVERIFY(spins.at(1)->value() != 50.0);
}

void LayoutSanity_Test::primaryActionsStayOnTheBarAt1024()
{
    struct Primary { const char *tab; const char *text; };
    static const Primary primaries[] = {
        { "Build", "Save Positions" },
        { "Show Tree", "Save Positions" },     // the same programmer strip (Q228)
    };
    for (const Primary &pa : primaries)
    {
        const Screen s = tab(QString::fromLatin1(pa.tab));
        QWidget *top = s.make(m_app);
        QVERIFY2(top != nullptr, pa.tab);
        m_app->resize(kSmallestWindow);
        settle();
        QTest::qWait(50);
        settle();
        QAbstractButton *button = nullptr;
        for (QAbstractButton *b : m_app->findChildren<QAbstractButton *>())
            if (b->text() == QLatin1String(pa.text) && qobject_cast<QToolBar *>(b->parentWidget()) != nullptr
                && (button == nullptr || b->isVisibleTo(m_app)))
                button = b;          // the tab's own (Build and the Show Tree each have the strip)
        QVERIFY2(button != nullptr, qPrintable(QStringLiteral("no \"%1\" on a toolbar").arg(pa.text)));
        QToolBar *bar = qobject_cast<QToolBar *>(button->parentWidget());
        // On the bar: shown, and inside it (the » menu holds what isn't).
        const QRect onBar(button->mapTo(bar, QPoint(0, 0)), button->size());
        QVERIFY2(button->isVisible() && bar->rect().contains(onBar),
                 qPrintable(QStringLiteral("%1: \"%2\" is folded into the toolbar's » at %3x%4")
                                .arg(pa.tab, pa.text).arg(m_app->width()).arg(m_app->height())));
    }
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::theTimelineTransportStaysOnTheBar()
{
    const Screen s = tab(QStringLiteral("Shows"));
    QVERIFY(s.make(m_app) != nullptr);
    // A show of its own, so the timecode modes below have one to follow.
    ShowManager *sm = ShowManager::instance();
    QVERIFY(sm != nullptr);
    Doc *doc = docOf(m_app);
    Show *show = new Show(doc);
    show->setName(QStringLiteral("Transport"));
    QVERIFY(doc->addFunction(show));
    sm->updateShowsCombo();
    sm->m_showsCombo->setCurrentIndex(sm->m_showsCombo->findData(show->id()) >= 0
                                          ? sm->m_showsCombo->findData(show->id())
                                          : sm->m_showsCombo->count() - 1);
    settle();
    QCOMPARE(sm->m_show, show);
    static const char *const names[] = { "transportStart", "transportPlay", "transportCycle", "transportCycleA",
                                         "transportCycleB", "transportCountIn", "transportClick",
                                         "transportSnap" };
    // Bench 9.16: in every timecode mode, not only on its own clock.
    for (const bool following : { false, true })
    {
        sm->setFollowTimecode(following);
        QCOMPARE(show->timecodeFollow(), following);
        for (const QSize &z : { QSize(1024, 640), QSize(1280, 800), QSize(1440, 900), QSize(1470, 956), QSize(1920, 1080) })
        {
            m_app->resize(z);
            settle();
            QTest::qWait(50);
            settle();
            const QString at = QStringLiteral("%1x%2%3").arg(z.width()).arg(z.height())
                                   .arg(following ? QStringLiteral(" following MTC") : QString());
            QList<QWidget *> controls;
            for (const char *n : names)
            {
                QWidget *w = nullptr;
                bool folded = false;
                for (QWidget *c : m_app->findChildren<QWidget *>(QString::fromLatin1(n)))
                {
                    if (c->isVisible())
                        w = c;
                    else if (c->parentWidget() != nullptr
                             && c->parentWidget()->objectName() == QLatin1String("transportMorePanel"))
                        folded = true;      // in the row's ⋯ menu
                }
                if (w == nullptr && folded)
                {
                    // Only the lower-use ones fold, and the ⋯ is on the bar to say so.
                    QVERIFY2(QByteArray(n) == "transportCycleA" || QByteArray(n) == "transportCycleB"
                                 || QByteArray(n) == "transportClick" || QByteArray(n) == "transportSnap"
                                 || QByteArray(n) == "transportCycle" || QByteArray(n) == "transportCountIn"
                                 || QByteArray(n) == "transportStart",
                             qPrintable(QStringLiteral("%1: \"%2\" folded into the ⋯").arg(at, QLatin1String(n))));
                    QVERIFY2(sm->m_moreButton->isVisible(), qPrintable(at + ": folded with no ⋯ button"));
                    QVERIFY2(z.width() < 1280 || (QByteArray(n) != "transportCycle" && QByteArray(n) != "transportStart"),
                             qPrintable(QStringLiteral("%1: \"%2\" is folded away at 1280 or more").arg(at, QLatin1String(n))));
                    continue;
                }
                QVERIFY2(w != nullptr, qPrintable(QStringLiteral("%1: \"%2\" is not on the bar").arg(at, QLatin1String(n))));
                // Snap is editing, not the transport: it works while following.
                QVERIFY2(w->isEnabled() != following || qstrcmp(n, "transportSnap") == 0,
                         qPrintable(QStringLiteral("%1: \"%2\" %3").arg(at, QLatin1String(n),
                                    following ? QStringLiteral("is not greyed") : QStringLiteral("is greyed"))));
                controls << w;
            }
            // Whatever the width, the clock, To Start and Play are on the bar, never in the ».
            for (const char *n : { "transportPlay" })
            {
                QWidget *w = m_app->findChild<QWidget *>(QString::fromLatin1(n));
                QVERIFY2(w != nullptr && w->isVisible() && w->parentWidget() != sm->m_morePanel,
                         qPrintable(at + ": " + n + " is not on the bar"));
                QToolBar *tb = sm->m_toolbar;
                QVERIFY2(tb->rect().contains(QRect(w->mapTo(tb, QPoint(0, 0)), w->size())),
                         qPrintable(at + ": " + n + " is cut or folded into the »"));
            }
            // From 1280 wide up the transport is on the top bar's line, never a row of its own.
            if (z.width() >= 1280)
            {
                QVERIFY2(!sm->m_bottomToolbar->isVisible(), qPrintable(at + ": a second row"));
                QWidget *play = m_app->findChild<QWidget *>(QStringLiteral("transportPlay"));
                QVERIFY2(play != nullptr && play->isVisible(), qPrintable(at + ": Play is not visible"));
                QVERIFY2(m_app->m_mainBar->isAncestorOf(play), qPrintable(at + ": Play is not on the top bar"));
            }
            QToolBar *bar = nullptr;
            for (QWidget *p = controls.first()->parentWidget(); p != nullptr && bar == nullptr; p = p->parentWidget())
                bar = qobject_cast<QToolBar *>(p);
            QVERIFY2(bar != nullptr, "the transport is not on a toolbar");
            // The clock is in the transport's panel.
            QVERIFY2(sm->m_timeLabel->isVisible() && sm->m_timeLabel->parentWidget() == sm->m_transportManualWidget,
                     qPrintable(at + ": the clock is not with the transport"));
            // The offset setup says what it is set to (UX review): in full on a wide window.
            if (following && z.width() >= 1920)
                QVERIFY2(sm->m_tcOffsetButton->isVisible()
                             && sm->m_tcOffsetButton->text().startsWith(QStringLiteral("Timeline 0 = ")),
                         qPrintable(at + ": the timecode offset reads " + sm->m_tcOffsetButton->text()));
            qInfo("%s: the transport is on %s (compaction %d)", qPrintable(at),
                  bar == sm->m_toolbar ? "the clock's row" : "?", sm->m_transportFitLevel);
            for (QWidget *w : controls)
            {
                // 1280 is the floor for the transport staying whole on the bar; below it the
                // tab's own » takes what does not fit (it no longer makes a row of its own).
                if (z.width() < 1280)
                    continue;
                const QRect onBar(w->mapTo(bar, QPoint(0, 0)), w->size());
                QVERIFY2(bar->rect().contains(onBar),
                         qPrintable(QStringLiteral("%1: \"%2\" is cut or folded into the »").arg(at, w->objectName())));
            }
            for (int i = 0; i < controls.size(); ++i)
                for (int j = i + 1; j < controls.size(); ++j)
                    QVERIFY2(!controls.at(i)->geometry().intersects(controls.at(j)->geometry()),
                             qPrintable(QStringLiteral("%1: %2 overlaps %3").arg(at, controls.at(i)->objectName(),
                                                                                controls.at(j)->objectName())));
            saveShot(m_app, following ? QStringLiteral("Shows transport following MTC")
                                      : QStringLiteral("Shows transport"),
                     QStringLiteral("%1x%2").arg(z.width()).arg(z.height()), {});
            // The pool's --shots too (QLC_SHOT_DIR): the whole window, the main bar and all.
            const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
            if (!shots.isEmpty())
                m_app->grab().save(QDir(shots).filePath(QStringLiteral("app-shows-transport-%1-%2x%3.png")
                                       .arg(following ? QStringLiteral("following-mtc") : QStringLiteral("own-clock"))
                                       .arg(z.width()).arg(z.height())));
        }
    }
    sm->setFollowTimecode(false);
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::everyShowsToolbarControlIsReachable()
{
    /* The Shows toolbar at the classroom laptop's 1280x800 and the 1024x640
       floor, with a real show name and in both timecode modes: every action
       (and every control inside the transport) is whole on the bar or
       folded into the bar's own » or the transport's ⋯, never cut off. */
    const Screen s = tab(QStringLiteral("Shows"));
    QVERIFY(s.make(m_app) != nullptr);
    ShowManager *sm = ShowManager::instance();
    QVERIFY(sm != nullptr);
    Doc *doc = docOf(m_app);
    Show *show = new Show(doc);
    show->setName(QStringLiteral("04.02.01-Opening Number Reprise (long)"));
    QVERIFY(doc->addFunction(show));
    sm->updateShowsCombo();
    sm->m_showsCombo->setCurrentIndex(sm->m_showsCombo->findData(show->id()));
    settle();
    QToolBar *tb = sm->m_toolbar;
    QVERIFY(tb != nullptr);
    // A classroom laptop's fonts run wider than the dev Macs': 1.0 and 1.2 times.
    const QFont baseFont = QApplication::font();
    const QVariant baseLabelMode = QSettings().value(QStringLiteral("workspace/tabLabelMode"));
    for (const int labelMode : { 0, 2 })        // icons + text, text only (the widest)
    for (const double scale : { 1.0, 1.2 })
    for (const bool following : { false, true })
    for (const QSize &z : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
    {
        QFont f = baseFont;
        f.setPointSizeF(baseFont.pointSizeF() * scale);
        QApplication::setFont(f);
        QSettings().setValue(QStringLiteral("workspace/tabLabelMode"), labelMode);
        sm->applyToolbarLabelMode();
        sm->setFollowTimecode(following);
        m_app->resize(z.width() + 1, z.height());
        settle();
        m_app->resize(z);
        settle();
        QTest::qWait(50);
        settle();
        const QString at = QStringLiteral("%1x%2%3%4").arg(z.width()).arg(z.height())
                               .arg(following ? QStringLiteral(" following MTC") : QString())
                               .arg(QStringLiteral("%1%2").arg(scale > 1.0 ? QStringLiteral(" at 120% fonts") : QString(),
                                           labelMode == 2 ? QStringLiteral(" text-only buttons") : QString()));
        auto whole = [&](QWidget *w, const QString &what) {
            const QRect onBar(w->mapTo(tb, QPoint(0, 0)), w->size());
            QVERIFY2(tb->rect().contains(onBar),
                     qPrintable(QStringLiteral("%1: %2 is cut off the Shows toolbar (%3 vs bar %4)")
                                    .arg(at, what, QString::number(onBar.right()), QString::number(tb->width()))));
            const QPoint tl = w->mapTo(m_app, QPoint(0, 0));
            QVERIFY2(QRect(QPoint(0, 0), m_app->size()).contains(QRect(tl, w->size())),
                     qPrintable(QStringLiteral("%1: %2 is outside the window").arg(at, what)));
        };
        int folded = 0;
        for (QAction *a : tb->actions())
        {
            if (a->isSeparator() || !a->isVisible())
                continue;
            QWidget *w = tb->widgetForAction(a);
            QVERIFY2(w != nullptr, qPrintable(at + ": an action with no widget"));
            if (!w->isVisibleTo(tb))
            {
                ++folded;       // the toolbar put it in its » menu
                continue;
            }
            const QString name = a->text().isEmpty() ? w->objectName() : a->text();
            whole(w, QStringLiteral("\"%1\"").arg(name));
            for (QWidget *c : w->findChildren<QWidget *>())
                if ((qobject_cast<QAbstractButton *>(c) != nullptr || qobject_cast<QComboBox *>(c) != nullptr
                     || qobject_cast<QLabel *>(c) != nullptr)
                    && c->isVisibleTo(w))
                    whole(c, QStringLiteral("\"%1\" in \"%2\"").arg(c->objectName(), name));
        }
        if (folded > 0)
        {
            QToolButton *ext = tb->findChild<QToolButton *>(QStringLiteral("qt_toolbar_ext_button"));
            QVERIFY2(ext != nullptr && ext->isVisible(),
                     qPrintable(at + ": controls folded away with no » to reach them"));
        }
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
            m_app->grab().save(QDir(shots).filePath(QStringLiteral("app-shows-toolbar-%1-%2x%3.png")
                                   .arg(following ? QStringLiteral("following") : QStringLiteral("own"))
                                   .arg(z.width()).arg(z.height()))
                                   .replace(QStringLiteral(".png"), QStringLiteral("%1%2.png").arg(scale > 1.0 ? QStringLiteral("-big") : QString(),
                                                                                  labelMode == 2 ? QStringLiteral("-text") : QString())));
    }
    QApplication::setFont(baseFont);
    if (baseLabelMode.isValid())
        QSettings().setValue(QStringLiteral("workspace/tabLabelMode"), baseLabelMode);
    else
        QSettings().remove(QStringLiteral("workspace/tabLabelMode"));
    sm->applyToolbarLabelMode();
    sm->setFollowTimecode(false);
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::everyTabsToolsStayOnTheTopBarLineAt1470x956()
{
    /* A 13" MacBook Air's default (1470x956), and the 1280 floor: whatever a
       tab lends the main window's top bar sits on its one line, inside it.
       A tab short of room folds into its own » or ⋯, never a second row. */
    m_app->setWorkspaceView(App::EverythingView, false);
    settle();
    QStringList bad;
    for (const QSize &z : { QSize(1280, 800), QSize(1470, 956) })
    {
        m_app->resize(z);
        settle();
        for (int i = 0; i < m_app->m_tab->count(); ++i)
        {
            m_app->m_tab->setCurrentIndex(i);
            settle();
            QTest::qWait(50);
            settle();
            QWidget *page = m_app->m_tab->currentWidget();
            QWidget *tools = MainBar::tabTools(page);
            if (tools == nullptr || !tools->isVisible())
                continue;
            const QString what = QStringLiteral("%1x%2 %3").arg(z.width()).arg(z.height())
                                     .arg(m_app->m_tab->tabBar()->tabData(i).toString());
            if (!m_app->m_mainBar->isAncestorOf(tools))
            {
                bad << what + ": the tools are not on the top bar";
                continue;
            }
            const QRect r(tools->mapTo(m_app->m_mainBar, QPoint(0, 0)), tools->size());
            if (!m_app->m_mainBar->rect().contains(r))
                bad << what + QStringLiteral(": the tools stick out of the top bar (%1,%2 %3x%4 in %5x%6)")
                           .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())
                           .arg(m_app->m_mainBar->width()).arg(m_app->m_mainBar->height());
            if (tools->height() > 2 * QFontMetrics(tools->font()).height() + 30)
                bad << what + QStringLiteral(": the tools are %1 high: a second row?").arg(tools->height());
            if (ShowManager *sm = qobject_cast<ShowManager *>(page))
                if (sm->m_bottomToolbar->isVisible())
                    bad << what + ": the transport has a row of its own";
            const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
            if (!shots.isEmpty())
                m_app->m_mainBar->grab().save(QDir(shots).filePath(QStringLiteral("topbar-%1-%2x%3.png")
                    .arg(m_app->m_tab->tabBar()->tabData(i).toString().simplified().replace(QLatin1Char(' '), QLatin1Char('_')))
                    .arg(z.width()).arg(z.height())));
        }
    }
    m_app->resize(1280, 800);
    settle();
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QStringLiteral("\n"))));
}

void LayoutSanity_Test::smallThingsStayReadable()
{
    // The Effects navigator's filter at the page's smallest.
    {
        EffectsPage page(docOf(m_app));
        page.show();
        settle();
        page.resize(page.minimumSizeHint());
        settle();
        QLineEdit *filter = page.findChild<QLineEdit *>(QStringLiteral("effectsFilter"));
        QVERIFY(filter != nullptr);
        const int need = filter->fontMetrics().horizontalAdvance(filter->placeholderText()) + 16;
        QVERIFY2(filter->width() >= need,
                 qPrintable(QStringLiteral("the filter is %1 wide, \"%2\" needs %3")
                                .arg(filter->width()).arg(filter->placeholderText()).arg(need)));
    }
    // The beat lights, before any event has been processed.
    {
        SpeedMastersPanel panel(docOf(m_app));
        int lights = 0;
        for (QLabel *l : panel.findChildren<QLabel *>())
            if (l->size() == QSize(14, 14) && l->text().isEmpty() && !l->isHidden())
            {
                ++lights;
                QVERIFY2(!l->pixmap().isNull(), "a speed master's beat light is blank until the first tick");
            }
        QVERIFY(lights > 0);
    }
}

void LayoutSanity_Test::theFooterChipsNeverOverlap()
{
    QStatusBar *sb = m_app->statusBar();
    QVERIFY(sb != nullptr);
    // Several chips on at once: a Design show with an output warning, the
    // unsaved mark, the Load chip and an override.
    m_app->doc()->setModified();
    for (const int w : { 1280, 1024, m_app->minimumSizeHint().width() })
    {
        m_app->resize(w, 800);
        settle();
        QTest::qWait(100);
        settle();
        QList<QWidget *> chips;
        for (QWidget *c : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            if (c->isVisibleTo(sb) && c->width() > 0 && !qobject_cast<QSizeGrip *>(c))
                chips << c;
        QVERIFY2(!chips.isEmpty(), "no chips in the footer");
        QStringList bad;
        auto name = [](QWidget *c) {
            return QStringLiteral("%1 \"%2\"").arg(QLatin1String(c->metaObject()->className()), c->objectName());
        };
        for (int i = 0; i < chips.size(); ++i)
        {
            if (!QRect(QPoint(0, 0), sb->size()).contains(chips.at(i)->geometry()))
                bad << QStringLiteral("%1 is outside the footer (%2)").arg(name(chips.at(i)))
                           .arg(QStringLiteral("%1,%2 %3x%4").arg(chips.at(i)->x()).arg(chips.at(i)->y())
                                    .arg(chips.at(i)->width()).arg(chips.at(i)->height()));
            for (int j = i + 1; j < chips.size(); ++j)
                if (chips.at(i)->geometry().intersects(chips.at(j)->geometry()))
                    bad << QStringLiteral("%1 overlaps %2").arg(name(chips.at(i)), name(chips.at(j)));
        }
        QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("%1 wide:\n  ").arg(w) + bad.join(QStringLiteral("\n  "))));
        // What stays first.
        QVERIFY2(m_app->m_statusStage->isVisible() && m_app->m_statusStage->width() > 0,
                 qPrintable(QStringLiteral("the stage chip at %1 wide").arg(w)));
        QVERIFY2(m_app->m_statusDirtyLabel->isVisible() && m_app->m_statusDirtyLabel->width() > 0,
                 qPrintable(QStringLiteral("Unsaved at %1 wide").arg(w)));
    }
    m_app->doc()->resetModified();
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::theFooterIconsFitAt1024x640InDesignAndOperate()
{
    QStatusBar *sb = m_app->statusBar();
    const Doc::Mode oldMode = m_app->doc()->mode();
    m_app->doc()->setModified();
    const QSize old = m_app->size();
    for (const Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_app->doc()->setMode(mode);
        m_app->resize(1024, 640);
        settle();
        QTest::qWait(100);
        m_app->fitFooterNow();
        settle();
        const QString where = mode == Doc::Design ? QStringLiteral("Design") : QStringLiteral("Operate");
        QList<QWidget *> items;
        for (QWidget *c : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            if (c->isVisibleTo(sb) && c->width() > 0 && !qobject_cast<QSizeGrip *>(c))
                items << c;
        QVERIFY2(!items.isEmpty(), qPrintable(where));
        for (int i = 0; i < items.size(); ++i)
        {
            QVERIFY2(QRect(QPoint(0, 0), sb->size()).contains(items.at(i)->geometry()),
                     qPrintable(where + QStringLiteral(": %1 is clipped by the footer").arg(items.at(i)->objectName())));
            for (int j = i + 1; j < items.size(); ++j)
                QVERIFY2(!items.at(i)->geometry().intersects(items.at(j)->geometry()),
                         qPrintable(where + QStringLiteral(": %1 overlaps %2")
                                        .arg(items.at(i)->objectName(), items.at(j)->objectName())));
            // A chip with text has room for all of it.
            if (QLabel *l = qobject_cast<QLabel *>(items.at(i)))
                if (!l->text().isEmpty() && !l->wordWrap() && l->textFormat() != Qt::RichText)
                    QVERIFY2(l->width() >= l->fontMetrics().horizontalAdvance(l->text()),
                             qPrintable(where + QStringLiteral(": %1 \"%2\" is cut").arg(l->objectName(), l->text())));
        }
        // An icon is never left without its chip, nor its chip without it.
        for (FooterBadge *b : m_app->m_footerBadges)
        {
            if (b->chip()->isHidden())
                QVERIFY2(!b->isVisibleTo(sb), qPrintable(where + ": an icon alone: " + b->id()));
            else if (b->chip()->width() > 0)
                QVERIFY2(b->isVisibleTo(sb), qPrintable(where + ": a chip without its icon: " + b->id()));
        }
    }
    m_app->doc()->setMode(oldMode);
    m_app->doc()->resetModified();
    m_app->resize(old);
    settle();
}

void LayoutSanity_Test::eachLevelLaysOutCleanly()
{
    /* Workspace levels (WORKSPACE_LEVELS §6): each level, in the qlcconsole
       and Everything views, at 1024 wide and the window's minimum: the
       footer's chips never overlap (the STUDENT chip with them), and the
       tab strip never scrolls. */
    QStatusBar *sb = m_app->statusBar();
    QTabBar *bar = m_app->m_tab->tabBar();
    const int oldView = m_app->m_workspaceView;
    const ShowLevel::Level oldLevel = ShowLevel::instance()->level();
    m_app->doc()->setModified();
    for (const App::WorkspaceView view : { App::ConsoleView, App::EverythingView })
    {
        m_app->setWorkspaceView(view, false);
        for (int l = ShowLevel::Student; l <= ShowLevel::Advanced; ++l)
        {
            ShowLevel::instance()->setLevel(ShowLevel::Level(l));
            for (const int w : { 1280, 1024, m_app->minimumSizeHint().width() })
            {
                const QString where = QStringLiteral("%1 view, %2 level, %3 wide")
                                          .arg(App::workspaceViewName(view), ShowLevel::name(ShowLevel::Level(l)))
                                          .arg(w);
                m_app->resize(w, 800);
                settle();
                QTest::qWait(60);
                settle();
                QList<QWidget *> chips;
                for (QWidget *c : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                    if (c->isVisibleTo(sb) && c->width() > 0 && !qobject_cast<QSizeGrip *>(c))
                        chips << c;
                for (int i = 0; i < chips.size(); ++i)
                    for (int j = i + 1; j < chips.size(); ++j)
                        QVERIFY2(!chips.at(i)->geometry().intersects(chips.at(j)->geometry()),
                                 qPrintable(where + ": " + chips.at(i)->objectName() + " overlaps "
                                            + chips.at(j)->objectName()));
                for (QToolButton *b : bar->findChildren<QToolButton *>())
                    QVERIFY2(!b->isVisibleTo(bar), qPrintable(where + ": the tab strip scrolls"));
                QVERIFY2(bar->count() >= 6, qPrintable(where));
                QWidget *chip = m_app->m_statusLevelLabel;
                QVERIFY(chip != nullptr);
                // Only Student is said (the course needs it); Standard and Advanced show nothing.
                if (l != ShowLevel::Student)
                    QVERIFY2(chip->isHidden(), qPrintable(where + ": a level chip at " + ShowLevel::name(ShowLevel::Level(l))));
                else if (w >= 1280)
                    QVERIFY2(chip->isVisibleTo(sb) && chip->width() > 0,
                             qPrintable(where + ": the level chip was squeezed out"));
            }
        }
    }
    ShowLevel::instance()->setLevel(oldLevel);
    m_app->setWorkspaceView(App::WorkspaceView(oldView), false);
    m_app->doc()->resetModified();
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::theTabStripFitsTheWindow()
{
    QTabWidget *tabs = m_app->m_tab;
    QTabBar *bar = tabs->tabBar();
    const int oldMode = m_app->tabLabelMode();
    const int oldView = m_app->m_workspaceView;
    const int oldTheme = m_app->theme();
    m_app->setTheme(App::ThemeVSCodeDark);
    /* TABFIT_BEFORE=1: pictures of the old strip (Icons and text, the strip
       left as the style has it) for the before/after check; no assertions. */
    const bool before = qEnvironmentVariableIsSet("TABFIT_BEFORE");
    m_app->setTabLabelMode(before ? App::TabIconAndText : App::TabAuto);
    if (before)
    {
        bar->setUsesScrollButtons(bar->style()->styleHint(QStyle::SH_TabBar_PreferNoArrows) == 0);
        bar->setElideMode(Qt::ElideRight);
    }
    const QString shots = qEnvironmentVariable("TABFIT_SHOTS");
    const QString tag = qEnvironmentVariable("TABFIT_TAG", QStringLiteral("after"));
    const QStringList viewNames = { QStringLiteral("classic"), QStringLiteral("qlcconsole"),
                                    QStringLiteral("everything") };

    for (int v = 0; v < 3; ++v)
    {
        m_app->setWorkspaceView(App::WorkspaceView(v), false);
        int lastFit = -1;
        for (const int w : { 1920, 1280, 1100, 1024, 900, 0 })
        {
            const int width = w > 0 ? w : m_app->minimumSizeHint().width();
            const QString where = QStringLiteral("%1 view, %2 wide").arg(viewNames.at(v)).arg(width);
            m_app->resize(width, 800);
            settle();
            QTest::qWait(50);
            settle();
            if (!shots.isEmpty())
            {
                QDir().mkpath(shots);
                m_app->grab().save(
                    QStringLiteral("%1/%2-tabs-%3-%4.png").arg(shots, tag, viewNames.at(v)).arg(width));
            }

            if (before)
                continue;
            const int fit = m_app->tabFit();
            QVERIFY2(fit >= lastFit, qPrintable(where + ": wording came back as the window narrowed"));
            lastFit = fit;
            if (width >= 1920)
                QCOMPARE(fit, int(App::TabFitFull));

            // No scroll buttons showing.
            for (QToolButton *b : bar->findChildren<QToolButton *>())
                QVERIFY2(!b->isVisibleTo(bar), qPrintable(where + ": the tab strip scrolls"));

            bool sawRun = false;
            QVERIFY(bar->count() >= 6);
            for (int i = 0; i < bar->count(); ++i)
            {
                const QString label = bar->tabData(i).toString();
                const QString full = m_app->tabDisplayLabel(label);
                const QString expect = fit == App::TabFitFull ? full
                                     : fit == App::TabFitShort ? m_app->tabShortLabel(label) : QString();
                QCOMPARE(bar->tabText(i), expect);
                // The tab's name in full, plus what is in it where the name
                // doesn't say (board Q266: the Show Tree's cue lists).
                QCOMPARE(bar->tabToolTip(i), m_app->tabToolTipText(label));
                const QRect r = bar->tabRect(i);
                QVERIFY2(r.left() >= 0 && r.right() < bar->width() && r.width() > 0,
                         qPrintable(QStringLiteral("%1: tab \"%2\" is outside the strip (%3..%4 of %5)")
                                        .arg(where, label).arg(r.left()).arg(r.right()).arg(bar->width())));
                if (fit != App::TabFitIcons)
                {
                    // Whole: the text is not cut short.
                    const int need = bar->fontMetrics().horizontalAdvance(expect);
                    QVERIFY2(r.width() > need, qPrintable(where + ": " + label + " is cut"));
                }
                if (label == m_app->tr("Run"))
                    sawRun = true;
            }
            QVERIFY2(sawRun || v == 0, qPrintable(where + ": no Run tab"));
        }
    }

    if (before)
    {
        m_app->setTabLabelMode(oldMode);
        return;
    }
    // The explicit modes still mean what they said.
    m_app->resize(1920, 800);
    settle();
    m_app->setTabLabelMode(App::TabIconOnly);
    QVERIFY(bar->tabText(0).isEmpty());
    QVERIFY(!bar->tabToolTip(0).isEmpty());
    m_app->setTabLabelMode(App::TabTextOnly);
    QVERIFY(!bar->tabText(0).isEmpty());
    QVERIFY(bar->tabIcon(0).isNull());
    m_app->setTabLabelMode(App::TabIconAndText);
    QCOMPARE(bar->tabText(0), m_app->tabDisplayLabel(bar->tabData(0).toString()));

    // A tab put in its own window keeps its full name in the title.
    m_app->setTabLabelMode(App::TabAuto);
    m_app->resize(900, 800);
    settle();
    const QString label = bar->tabData(1).toString();
    m_app->slotDetachContext(1);
    settle();
    bool titled = false;
    for (DetachedContext *dw : m_app->findChildren<DetachedContext *>())
        if (dw->windowTitle().contains(m_app->tabDisplayLabel(label)))
            titled = true;
    QVERIFY2(titled, "the detached window's title keeps the full name");
    for (DetachedContext *dw : m_app->findChildren<DetachedContext *>())
        dw->close();
    settle();

    m_app->setTabLabelMode(oldMode);
    m_app->setTheme(oldTheme);
    m_app->setWorkspaceView(App::WorkspaceView(oldView), false);
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::theUxNitsAtThreeSizes()
{
    const bool before = qEnvironmentVariableIsSet("UXNIT_BEFORE");
    const QString shots = qEnvironmentVariable("UXNIT_SHOTS");
    const QString tag = qEnvironmentVariable("UXNIT_TAG", QStringLiteral("after"));
    const int oldView = m_app->m_workspaceView;
    const int oldTheme = m_app->theme();
    m_app->setTheme(App::ThemeVSCodeDark);
    m_app->setTabLabelMode(App::TabAuto);
    auto shot = [&](const QString &name, const QSize &z) {
        if (shots.isEmpty())
            return;
        QDir().mkpath(shots);
        m_app->grab().save(QStringLiteral("%1/%2-%3-%4x%5.png").arg(shots, tag, name).arg(z.width()).arg(z.height()));
    };
    auto fit = [&](const QSize &z) {
        m_app->resize(z);
        settle();
        QTest::qWait(50);
        settle();
    };
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);

    for (const QSize &z : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
    {
        const QString where = QStringLiteral("%1x%2").arg(z.width()).arg(z.height());

        // 1. Everything view: the tabs, all of them reachable, in every theme.
        for (const auto &th : App::themeChoices())
        {
            m_app->setTheme(th.first);
            /* Coming to Everything from a view with fewer tabs, in a window
               that does not change size: the tabs must be fitted again. */
            m_app->setWorkspaceView(App::ClassicView, false);
            fit(z);
            m_app->setWorkspaceView(App::EverythingView, false);
            settle();
            QTest::qWait(50);
            settle();
            m_app->switchToTabContaining(view);
            QTabBar *bar = m_app->m_tab->tabBar();
            bool arrows = false;
            for (QToolButton *b : bar->findChildren<QToolButton *>())
                arrows = arrows || b->isVisibleTo(bar);
            int last = 0;
            for (int i = 0; i < bar->count(); ++i)
                last = qMax(last, bar->tabRect(i).right());
            qInfo().noquote() << "uxnit tabs" << where << th.second << "fit" << m_app->tabFit() << "count" << bar->count()
                              << "bar" << bar->width() << "hint" << bar->sizeHint().width() << "lastRight" << last
                              << "tab" << m_app->m_tab->width() << "arrows" << arrows;
            if (th.first == App::ThemeVSCodeDark)
                shot(QStringLiteral("everything-tabs"), z);
            else
                shot(QStringLiteral("everything-tabs-%1").arg(th.first), z);
            if (!before)
            {
                QVERIFY2(!arrows, qPrintable(where + " " + th.second + ": the Everything tab strip scrolls"));
                for (int i = 0; i < bar->count(); ++i)
                    QVERIFY2(bar->tabRect(i).right() < bar->width() && bar->tabRect(i).left() >= 0,
                             qPrintable(where + " " + th.second + ": tab " + bar->tabData(i).toString()
                                        + " is outside the strip"));
            }
        }
        m_app->setTheme(App::ThemeVSCodeDark);

        // 2. The footer: no "Venue: none" status word: "Set Venue…" says what a click does.
        m_app->setWorkspaceView(App::ConsoleView, false);
        fit(z);
        qInfo().noquote() << "uxnit footer" << where << "venue chip" << m_app->venueFooterText();
        shot(QStringLiteral("footer"), z);
        if (!before)
        {
            QCOMPARE(m_app->venueFooterText(), QString::fromUtf8("Set Venue\u2026"));
            const QWidget *chip = m_app->m_venueChip;
            // What the footer holds, said when it fails: which chip took the room.
            QString held;
            for (QWidget *w : m_app->statusBar()->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                if (w->isVisible())
                    held += QString(" %1:%2@%3").arg(w->objectName().isEmpty() ? QString::fromLatin1(w->metaObject()->className())
                                                                         : w->objectName())
                                .arg(w->width()).arg(w->x());
            /* Cut is part of its words. Squeezed for room it is its icon
               alone (FooterBadge, as every footer chip: shown() above), which
               is not cut: where the fonts are wider (Linux) 1024 has no room
               for its words once the footer is fitted to the window. */
            const FooterBadge *icon = m_app->footerBadge(QStringLiteral("venue"));
            if (chip->property("statusSqueezed").toBool() && chip->width() == 0)
                QVERIFY2(icon != nullptr && icon->isVisible(),
                         qPrintable(where + ": the venue chip is squeezed and its icon is not shown"));
            else
            {
                QVERIFY2(chip->width() >= chip->fontMetrics().horizontalAdvance(m_app->venueFooterText()),
                         qPrintable(where + QString(": the venue chip is cut (%1 of %2 px; window %3, bar %4;%5)")
                                    .arg(chip->width()).arg(chip->fontMetrics().horizontalAdvance(m_app->venueFooterText()))
                                    .arg(m_app->width()).arg(m_app->statusBar()->width()).arg(held)));
            }
        }

        // 3. The Show Tree's hint line after the sub-cue words.
        m_app->setWorkspaceView(App::EverythingView, false);
        m_app->switchToTabContaining(view);
        fit(z);
        QTreeWidget *tree = view->m_tree;
        QTreeWidgetItem *cue = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it != nullptr && cue == nullptr; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
                cue = *it;
        QVERIFY(cue != nullptr);
        view->selectNode(cue->data(0, ShowTreeView::IdRole).toUInt());
        const QStringList said = [&]() {
            QStringList out;
            view->convertSelectedCues(1);               // "⌘[ makes sub-cues main cues..."
            out << view->m_hint->text();
            view->convertSelectedCues(0);               // first cue: nothing before it, or ⌘] ...
            out << view->m_hint->text();
            view->m_hint->setText(QString());
            return out;
        }();
        for (int h = 0; h < said.size(); ++h)
        {
            view->m_hint->setText(said.at(h));
            settle();
            QTest::qWait(30);
            settle();
            const QLabel *l = view->m_hint;
            const int need = l->fontMetrics().horizontalAdvance(said.at(h));
            const bool whole = l->wordWrap() ? l->heightForWidth(l->width()) <= l->height() + 1
                                             : l->width() >= need;
            qInfo().noquote() << "uxnit hint" << where << h << "width" << l->width() << "needs" << need
                              << "wrap" << l->wordWrap() << "h" << l->height() << "whole" << whole
                              << "text" << said.at(h);
            shot(QStringLiteral("hint%1").arg(h), z);
            if (!before)
                QVERIFY2(whole, qPrintable(where + ": hint cut: " + said.at(h)));
        }
        view->m_hint->setText(QString());
    }
    m_app->setTheme(oldTheme);
    m_app->setWorkspaceView(App::WorkspaceView(oldView), false);
    m_app->resize(1280, 800);
    settle();
}

void LayoutSanity_Test::everyScreenIsLaidOutCleanly_data()
{
    QTest::addColumn<int>("index");
    const QList<Screen> list = screens();
    for (int i = 0; i < list.size(); ++i)
        QTest::newRow(qPrintable(list.at(i).name)) << i;
}

void LayoutSanity_Test::everyScreenIsLaidOutCleanly()
{
    QFETCH(int, index);
    const Screen s = screens().at(index);

    QTimer modals;
    connect(&modals, &QTimer::timeout, [] { dismissModals(); });
    modals.start(20);

    QWidget *top = s.make(m_app);
    if (top == nullptr)
        QSKIP("not in this show");
    QScopedPointer<QWidget> owner(s.owned ? top : nullptr);
    if (s.owned)
        top->setAttribute(Qt::WA_DontShowOnScreen, false);
    top->show();
    settle();
    if (s.prepare)
    {
        s.prepare(m_app, top);
        settle();
    }

    QStringList failures;
    // A dialog no laptop can show whole: its buttons are off the screen.
    if (s.owned && qobject_cast<QDialog *>(top) != nullptr)
    {
        const QSize least = top->minimumSizeHint().expandedTo(top->minimumSize());
        if (least.width() > kLaptopRoom.width() || least.height() > kLaptopRoom.height())
        {
            const QString line = QStringLiteral("%1: off-screen dialog, at least %2x%3, a laptop has %4x%5")
                                     .arg(s.name).arg(least.width()).arg(least.height())
                                     .arg(kLaptopRoom.width()).arg(kLaptopRoom.height());
            if (const Known *k = knownFor(s.name, QString(), line))
                qInfo().noquote() << "known (" << k->todo << "):" << line;
            else
                failures << line;
        }
    }
    for (const Size &z : sizes())
    {
        QSize want = z.size;
        if (!want.isValid())
        {
            want = top->minimumSizeHint().expandedTo(top->minimumSize());
            if (!want.isValid() || want.isEmpty())
                want = top->sizeHint();
            // The app window would shrink to a postage stamp; its smallest
            // is the smallest screen it is used on.
            if (!s.owned)
                want = want.expandedTo(kSmallestWindow);
        }
        top->resize(want);
        settle();

        QList<Finding> found = inspect(top);
        // A text a timer changes as we look (the footer's Next, the page's top
        // line) is laid out a round later, on a busy machine after the last
        // one here: a fault is what stays.
        auto isNew = [&](const Finding &f) { return knownFor(s.name, QLatin1String(z.name), f.text) == nullptr; };
        for (int again = 0; again < 3 && std::any_of(found.cbegin(), found.cend(), isNew); ++again)
        {
            QTest::qWait(50);
            settle();
            found = inspect(top);
        }
        saveShot(top, s.name, QLatin1String(z.name), found);
        for (const Finding &f : found)
        {
            const QString line = QStringLiteral("%1 @ %2 %3x%4: %5")
                                     .arg(s.name, QLatin1String(z.name))
                                     .arg(top->width()).arg(top->height()).arg(f.text);
            if (const Known *k = knownFor(s.name, QLatin1String(z.name), f.text))
            {
                const QString key = QStringLiteral("%1|%2|%3").arg(k->screen, k->size, k->finding);
                if (!m_seenKnown.contains(key))
                    m_seenKnown << key;
                qInfo().noquote() << "known (" << k->todo << "):" << line;
            }
            else
                failures << line;
        }
    }
    if (!s.owned)
        m_app->resize(1280, 800);
    QVERIFY2(failures.isEmpty(), qPrintable(QLatin1Char('\n') + failures.join(QLatin1Char('\n'))));
}

QTEST_MAIN(LayoutSanity_Test)
