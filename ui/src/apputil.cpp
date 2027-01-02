/*
  Q Light Controller
  apputil.cpp

  Copyright (c) Heikki Junnila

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

#include <QComboBox>
#include <QStyleFactory>
#include <QtMath>
#include <QApplication>
#include <QCoreApplication>
#include <QMessageBox>
#include <QTextDocument>
#include <QGraphicsView>
#include <QGraphicsItem>
#include <QTextStream>
#include <QSettings>
#include <QProcess>
#include <QLocale>
#include <QWidget>
#include <QScreen>
#include <QDebug>
#include <QStyle>
#include <QProxyStyle>
#include <QScrollArea>
#include <QTabBar>
#include <QLayout>
#include <QToolButton>
#include <QScrollBar>
#include <QAbstractSpinBox>
#include <QStyleOptionToolButton>
#include <QRect>
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QFont>
#include <QColor>
#include <QTreeWidgetItem>
#include <QFileInfo>
#include <QMap>
#include <QPainter>
#include <QPointer>
#include <QMenu>
#include <QTimer>
#include <QToolTip>
#include <QHelpEvent>
#include <QLabel>
#include <QAbstractItemView>
#include <algorithm>

#if defined(WIN32) || defined(Q_OS_WIN)
#include <windows.h>
#include <lmcons.h>
#endif

#include "placementcheck.h"
#include "apputil.h"
#include "placementcheck.h"
#include "showreview.h"
#include "showreviewcontext.h"
#include <QSet>
#include "qlcfile.h"
#include "qlcconfig.h"
#include "qlcpalette.h"
#include "scene.h"
#include "doc.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "showstatus.h"
#include "outputcauses.h"
#include "showembedding.h"
#include "channelmodifier.h"
#include "qlcmodifierscache.h"
#include "fixturedefupdates.h"
#include "qlcioplugin.h"
#include "ioplugincache.h"
#include "fixturedefcheck.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "patchplanner.h"
#include "wledfixture.h"
#include "universe.h"
#include "qlcfixturedefcache.h"

/****************************************************************************
 * Text from elsewhere
 ****************************************************************************/

QString AppUtil::safeText(const QString &text)
{
    if (!text.contains(QLatin1Char('<')) || !Qt::mightBeRichText(text))
        return text;
    /* What Qt would open: a picture, a background, a style sheet. The app's
       own (":/icon.png", qrc:) and one the text carries itself are fine. */
    static const QRegularExpression named(
        QStringLiteral("\\b(?:src|background)\\s*+=\\s*+[\"']?+\\s*+(?!:/|qrc:|data:)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression style(QStringLiteral(
        "<\\s*link\\b|@import|url\\s*\\("
        // the same, spelled with an entity or an escape
        "|style\\s*=\\s*(?:\"[^\"]*[&\\\\]|'[^']*[&\\\\]|[^\\s\"'>]*[&\\\\])|<\\s*style\\b[^<]*\\\\"),
        QRegularExpression::CaseInsensitiveOption);
    if (!text.contains(named) && !text.contains(style))
        return text;
    // Spelled out, so that asking again changes nothing.
    QString plain = Qt::convertFromPlainText(text, Qt::WhiteSpaceNormal);
    plain.replace(QLatin1Char('='), QLatin1String("&#61;"));
    plain.replace(QLatin1Char('('), QLatin1String("&#40;"));
    plain.replace(QLatin1Char('@'), QLatin1String("&#64;"));
    return plain;
}

/****************************************************************************
 * Application identity
 ****************************************************************************/

QIcon AppUtil::applicationIcon(const QString &name)
{
    // The sizes resources/icons/hicolor/render.sh produces (appicons.qrc).
    static const int sizes[] = { 16, 22, 24, 32, 48, 64, 128, 256 };

    QIcon icon;
    for (int size : sizes)
    {
        const QString path = QString(":/appicon/%1x%1/apps/%2.png").arg(size).arg(name);
        if (QFile::exists(path))
            icon.addFile(path, QSize(size, size));
    }
    return icon;
}

void AppUtil::setApplicationIdentity(const QString &name)
{
    QGuiApplication::setDesktopFileName(name);
#if defined(Q_OS_MACOS)
    /* The Dock takes the bundle's icon: right for qlcconsole, and the same
       one for the Fixture Editor, which runs from inside that bundle. A
       program with a Dock picture of its own puts it up here. */
    const QString dock = QStringLiteral(":/dockicon/%1.png").arg(name);
    if (QFile::exists(dock))
        QApplication::setWindowIcon(QIcon(dock));
#else
    QApplication::setWindowIcon(applicationIcon(name));
#endif
}

/****************************************************************************
 * Widget visibility helper
 ****************************************************************************/

void AppUtil::ensureWidgetIsVisible(QWidget *widget)
{
    if (widget == NULL)
        return;

    QWidget *parent = widget->parentWidget();
    if (widget->windowFlags() & Qt::Window)
    {
        // The widget is a top-level window (a dialog, for instance)
        // @todo Use the screen where the main application currently is?
        QScreen *screen = QGuiApplication::screens().first();
        if (screen != NULL)
        {
            // Move the widget to the center of the default screen
            const QRect screenRect(screen->availableGeometry());
            if (screenRect.contains(widget->pos()) == false)
            {
                QRect widgetRect(widget->rect());
                widgetRect.moveCenter(screenRect.center());
                widget->setGeometry(widgetRect);
            }
        }
        else
        {
            // Last resort: move to top left and hope the widget is visible
            widget->move(0, 0);
        }
    }
    else if (parent != NULL)
    {
        // The widget's placement is bounded by a parent
        const QRect parentRect(parent->rect());
        if (parentRect.contains(widget->pos()) == false)
        {
            // Move the widget to the center of the parent if wouldn't
            // otherwise be visible
            QRect widgetRect(widget->rect());
            widgetRect.moveCenter(parentRect.center());
            widget->setGeometry(widgetRect);
        }
    }
}

void AppUtil::ensureWindowOnScreen(QWidget *window, QSize minSize)
{
    if (window == NULL)
        return;

    QScreen *scr = QGuiApplication::screenAt(window->frameGeometry().center());
    if (scr == NULL)
        scr = QGuiApplication::primaryScreen();
    if (scr == NULL)
        return;

    const QRect avail = scr->availableGeometry();
    QRect g = window->geometry();

    // Floor first: a restoreGeometry() that silently failed (Qt version/
    // format mismatch, corruption) leaves whatever tiny default size the
    // widget had right after construction -- present and "on screen" by
    // coordinate, but unusable. Only widen up to what the screen can hold.
    QSize size = g.size().expandedTo(minSize).boundedTo(avail.size());
    g.setSize(size);

    if (g.right()  > avail.right())  g.moveRight(avail.right());
    if (g.bottom() > avail.bottom()) g.moveBottom(avail.bottom());
    if (g.left()   < avail.left())   g.moveLeft(avail.left());
    if (g.top()    < avail.top())    g.moveTop(avail.top());

    window->setGeometry(g);
}

/*****************************************************************************
 * Sane style
 *****************************************************************************/

#define SETTINGS_SLIDERSTYLE "workspace/sliderstyle"

static QStyle* s_saneStyle = NULL;

QStyle* AppUtil::saneStyle()
{
    if (s_saneStyle == NULL)
    {
        QSettings settings;
        QVariant var = settings.value(SETTINGS_SLIDERSTYLE, QString("Fusion"));
        QStringList keys(QStyleFactory::keys());

        if (keys.contains(var.toString()) == true)
            s_saneStyle = QStyleFactory::create(var.toString());
        else
            s_saneStyle = QStyleFactory::create(AppUtil::styleName());
        // The app's style can be replaced (setAlwaysShowScrollBars()), and
        // widgets keep the pointer this returns: never hand that one out.
        if (s_saneStyle == NULL)
            s_saneStyle = QStyleFactory::create(QStringLiteral("Fusion"));
    }

    return s_saneStyle;
}

/*****************************************************************************
 * Scroll bars
 *****************************************************************************/

/* The app's own style, with what every widget in the app needs from it:

   - a tool button whose menu opens on a click (InstantPopup, "+ Effect ▾")
     gets room for its arrow: styles draw that arrow in the button's
     bottom-right corner but leave it out of the button's size, so it sat on
     the text's last letter ("+ Effec▾", UX-34). The button is as much wider
     as the arrow, and its text is centred in what is left of it;
   - every QTabWidget's strip is centred (a bare QTabBar is centred by its
     layout: AppUtil::centreTabStrip());
   - with Settings ▸ Appearance ▸ "Always show scroll bars", scroll bars that
     never hide: macOS overlay ("transient") scroll bars are a style hint.

   A proxy over the style, not a style sheet: a rule would redraw every
   button or scroll bar the sheet's way, and only on what the sheet reaches. */
class AppStyle final : public QProxyStyle
{
public:
    AppStyle(QStyle *base, bool persistentScrollBars)
        : QProxyStyle(base), m_persistentScrollBars(persistentScrollBars) {}

    bool persistentScrollBars() const { return m_persistentScrollBars; }

    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *returnData) const override
    {
        if (hint == QStyle::SH_ScrollBar_Transient && m_persistentScrollBars)
            return 0;
        /* Every tab strip centred over its page, on every platform and
           theme (macOS centres some, Fusion none): one look for tabs, so
           none is taken for a row of buttons. */
        if (hint == QStyle::SH_TabBar_Alignment)
            return Qt::AlignCenter;
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }

    /* A tooltip: a solid panel in its palette's ToolTipBase with a 1 px
       edge a third of the way to its text, in every style (macOS's own was
       a translucent wash whose edge vanished on a dark window). */
    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override
    {
        if (element == PE_PanelTipLabel && option != nullptr && painter != nullptr)
        {
            const QColor base = option->palette.color(QPalette::ToolTipBase);
            const QColor text = option->palette.color(QPalette::ToolTipText);
            const qreal k = 0.35;
            const QColor edge = QColor::fromRgbF(base.redF() + (text.redF() - base.redF()) * k,
                                                 base.greenF() + (text.greenF() - base.greenF()) * k,
                                                 base.blueF() + (text.blueF() - base.blueF()) * k);
            painter->save();
            painter->fillRect(option->rect, base);
            painter->setPen(edge);
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
            painter->restore();
            return;
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        if (option != nullptr && painter != nullptr
            && (element == PE_IndicatorCheckBox || element == PE_IndicatorItemViewItemCheck))
            outlineTickBox(element, option, painter);
    }

    /* An empty tick box on a dark theme. Fusion's edge is a shade of the
       page's own colour (#1e222a on #262b33), so a setting that is off read
       as plain text; an edge at 3:1 on the page, as a control's has to be.
       macOS draws its own boxes. */
    void outlineTickBox(PrimitiveElement element, const QStyleOption *option, QPainter *painter) const
    {
        if (baseStyle() == nullptr || baseStyle()->name().compare(QLatin1String("fusion"), Qt::CaseInsensitive) != 0)
            return;
        // Fusion's own mark for the keyboard's box stays.
        if ((option->state & State_HasFocus) && (option->state & State_KeyboardFocusChange))
            return;
        QColor page = option->palette.color(QPalette::Active, element == PE_IndicatorItemViewItemCheck
                                                                  ? QPalette::Base : QPalette::Window);
        page.setAlpha(255);
        if (!isDark(page))
            return;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->translate(0.5, 0.5);
        painter->setPen(edgeOn(page, option->palette.color(QPalette::Active, QPalette::WindowText),
                               (option->state & State_Enabled) ? 3.0 : 2.0));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
        painter->restore();
    }

    static bool isDark(const QColor &page);
    /** @p ink moved toward @p page as far as @p ratio to 1 allows. */
    static QColor edgeOn(const QColor &page, QColor ink, double ratio);

    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size,
                           const QWidget *widget) const override
    {
        QSize sz = QProxyStyle::sizeFromContents(type, option, size, widget);
        if (type == CT_ToolButton)
            if (const int room = AppUtil::menuArrowRoom(qstyleoption_cast<const QStyleOptionToolButton *>(option),
                                                        this, widget))
                sz.rwidth() += room;
        return sz;
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override
    {
        if (element == CE_ToolButtonLabel)
        {
            const QStyleOptionToolButton *tb = qstyleoption_cast<const QStyleOptionToolButton *>(option);
            if (const int room = AppUtil::menuArrowRoom(tb, this, widget))
            {
                // The text in the part of the button the arrow leaves free.
                QStyleOptionToolButton label = *tb;
                label.rect.adjust(label.direction == Qt::RightToLeft ? room : 0, 0,
                                  label.direction == Qt::RightToLeft ? 0 : -room, 0);
                QProxyStyle::drawControl(element, &label, painter, widget);
                return;
            }
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

private:
    bool m_persistentScrollBars;
};

int AppUtil::menuArrowRoom(const QStyleOptionToolButton *option, const QStyle *style, const QWidget *widget)
{
    if (option == nullptr || style == nullptr)
        return 0;
    // A menu that opens on a click (InstantPopup): not a split button's
    // arrow, in a part of its own, nor a press-and-hold one (DelayedPopup)
    // unless that button asked (giveMenuArrowRoom(): Stop All).
    if (!(option->features & QStyleOptionToolButton::HasMenu)
        || (option->features & QStyleOptionToolButton::MenuButtonPopup))
        return 0;
    if ((option->features & QStyleOptionToolButton::PopupDelay)
        && (widget == nullptr || !widget->property("menuArrowRoom").toBool()))
        return 0;
    // Text drawn: a button with no icon, or one set to show its text.
    if (option->text.isEmpty()
        || (!option->icon.isNull() && option->toolButtonStyle == Qt::ToolButtonIconOnly))
        return 0;                   // an icon: the arrow sits on its corner, as it always has
    /* The arrow itself: Fusion's indicator metric (12) is a split button's
       whole arrow part, the glyph in the corner is 6 wide; 8 clears it and
       keeps a toolbar of menu buttons from spilling into its » at 1024. */
    return qMin(8, style->pixelMetric(QStyle::PM_MenuButtonIndicator, option, widget));
}

void AppUtil::giveMenuArrowRoom(QToolButton *button)
{
    if (button == nullptr)
        return;
    button->setProperty("menuArrowRoom", true);
    // The button keeps its size hint until its style changes: as good as.
    QEvent restyle(QEvent::StyleChange);
    QCoreApplication::sendEvent(button, &restyle);
    button->updateGeometry();
    button->update();
}

static AppStyle *appStyle()
{
    return dynamic_cast<AppStyle *>(QApplication::style());
}

bool AppUtil::alwaysShowScrollBars()
{
    return appStyle() != nullptr && appStyle()->persistentScrollBars();
}

bool AppUtil::hasAppStyle()
{
    return appStyle() != nullptr;
}

QString AppUtil::styleName()
{
    QStyle *style = QApplication::style();
    QProxyStyle *proxy = qobject_cast<QProxyStyle *>(style);
    if (proxy != nullptr && proxy->baseStyle() != nullptr)
        style = proxy->baseStyle();
    return style != nullptr ? style->name() : QString();
}

void AppUtil::setAlwaysShowScrollBars(bool on)
{
    if (appStyle() != nullptr && on == alwaysShowScrollBars())
        return;
    // A new style of the same kind each way: the old one goes with
    // QApplication::setStyle(). saneStyle() is its own instance, not this.
    QStyle *base = QStyleFactory::create(styleName());
    if (base == nullptr)
        return;
    QApplication::setStyle(new AppStyle(base, on));
}

void AppUtil::installAppStyle()
{
    if (appStyle() == nullptr)
        setAlwaysShowScrollBars(false);
}

namespace
{
/* See AppUtil::installToolTipKeeper(). A widget's own tooltip: its
   duration set before it shows it (QWidget::event() reads it). An item
   view's row tooltip (its delegate shows it with Qt's length-based time, for
   the view): shown again just after for the viewport, the same text, so Qt
   takes the new duration (the same widget and text would be left as is). */
class ToolTipKeeper final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() != QEvent::ToolTip || obj->isWidgetType() == false)
            return false;
        QWidget *w = static_cast<QWidget *>(obj);
        if (w->toolTipDuration() < 0)
            w->setToolTipDuration(AppUtil::toolTipKeepMs());
        // A name in it that opens a file is shown as it is typed instead.
        if (const QString safe = AppUtil::safeText(w->toolTip()); safe != w->toolTip())
            w->setToolTip(safe);
        const QHelpEvent *help = static_cast<QHelpEvent *>(event);
        if (QGraphicsView *scene = qobject_cast<QGraphicsView *>(w->parentWidget()))
        {
            for (QGraphicsItem *item : scene->items(help->pos()))
                if (const QString safe = AppUtil::safeText(item->toolTip()); safe != item->toolTip())
                    item->setToolTip(safe);
            return false;
        }
        QAbstractItemView *view = w->parentWidget() != nullptr
                ? qobject_cast<QAbstractItemView *>(w->parentWidget()) : nullptr;
        if (view == nullptr || view->viewport() != w)
            return false;
        const QPoint at = help->globalPos();
        const QString tip = view->indexAt(help->pos()).data(Qt::ToolTipRole).toString();
        if (const QString safe = AppUtil::safeText(tip); safe != tip)
        {
            QToolTip::showText(at, safe, w, QRect(), AppUtil::toolTipKeepMs());
            return true;
        }
        QPointer<QWidget> viewport(w);
        QTimer::singleShot(0, this, [viewport, at]() {
            if (viewport == nullptr || QToolTip::isVisible() == false)
                return;
            const QString text = QToolTip::text();
            if (text.isEmpty() == false)
                QToolTip::showText(at, text, viewport, QRect(), AppUtil::toolTipKeepMs());
        });
        return false;
    }
};
} // namespace

int AppUtil::toolTipKeepMs()
{
    return 10 * 60 * 1000;      // as long as the pointer stays: leaving hides it
}

void AppUtil::installToolTipKeeper()
{
    static QPointer<ToolTipKeeper> keeper;
    if (keeper != nullptr || qApp == nullptr)
        return;
    keeper = new ToolTipKeeper(qApp);
    qApp->installEventFilter(keeper);
}

namespace
{
/* See AppUtil::installLinkRefresher(). */
class LinkRefresher final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::ApplicationPaletteChange && obj == QCoreApplication::instance())
        {
            AppUtil::refreshLinkLabels();
            AppUtil::refreshThemedSheets();
        }
        return false;
    }
};

void installLinkRefresherAtStartup()
{
    AppUtil::installLinkRefresher();
}
} // namespace

/* Every QApplication made with this library loaded, the app's and each
   test's alike: a palette change anywhere re-colours the links. */
Q_COREAPP_STARTUP_FUNCTION(installLinkRefresherAtStartup)

void AppUtil::refreshLinkLabels()
{
    if (qobject_cast<QApplication *>(QCoreApplication::instance()) == nullptr)
        return;
    for (QWidget *w : QApplication::allWidgets())
    {
        QLabel *label = qobject_cast<QLabel *>(w);
        if (label == nullptr || label->textFormat() == Qt::PlainText
            || !label->text().contains(QLatin1String("<a "), Qt::CaseInsensitive))
            continue;
        // setText() with the text it has does nothing: clear it first.
        const QString text = label->text();
        label->clear();
        label->setText(text);
    }
}

void AppUtil::installLinkRefresher()
{
    static QPointer<LinkRefresher> refresher;
    if (refresher != nullptr || QCoreApplication::instance() == nullptr)
        return;
    refresher = new LinkRefresher(QCoreApplication::instance());
    QCoreApplication::instance()->installEventFilter(refresher);
}

/*****************************************************************************
 * A body that scrolls up and down
 *****************************************************************************/

namespace
{
/* Never narrower than its contents (nothing in it is cut at the side), and
   as short as a few rows: the rest scrolls.

   The wheel scrolls it, also over a spin box or a choice: one that does not
   have the keyboard focus passes the wheel to the area instead of changing
   its value. Without that, scrolling down the Studio inspector over a
   fixture's height moved the rig (an edit, an undo step), and Settings'
   numbers changed as they went by. A field that has the focus, clicked or
   tabbed into, takes the wheel as it always has. */
class VerticalScroller final : public QScrollArea
{
public:
    explicit VerticalScroller(QWidget *parent) : QScrollArea(parent) {}

    /** Every spin box and choice in it, now and as rows are added. */
    void guardWheels()
    {
        if (widget() == nullptr)
            return;
        const QList<QWidget *> fields = widget()->findChildren<QWidget *>();
        for (QWidget *w : fields)
        {
            if (qobject_cast<QAbstractSpinBox *>(w) == nullptr && qobject_cast<QComboBox *>(w) == nullptr)
                continue;
            if (w->focusPolicy() == Qt::WheelFocus)
                w->setFocusPolicy(Qt::StrongFocus);     // a wheel over it doesn't take the focus
            w->installEventFilter(this);                // once: a second install only reorders
        }
    }

    QSize minimumSizeHint() const override
    {
        const int h = qMin(200, widget() != nullptr ? widget()->minimumSizeHint().height() : 0);
        return QSize(contentWidth(true), h + 2 * frameWidth());
    }

    QSize sizeHint() const override
    {
        if (widget() == nullptr)
            return QScrollArea::sizeHint();
        return QSize(contentWidth(false), widget()->sizeHint().height() + 2 * frameWidth());
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        // Its contents changed: so may the width it needs, and its fields.
        if (o == widget() && e->type() == QEvent::LayoutRequest)
        {
            updateGeometry();
            guardWheels();
        }
        if (e->type() == QEvent::Wheel && o != widget())
        {
            QWidget *field = qobject_cast<QWidget *>(o);
            if (field != nullptr && !field->hasFocus()
                && (qobject_cast<QAbstractSpinBox *>(field) != nullptr || qobject_cast<QComboBox *>(field) != nullptr))
            {
                QCoreApplication::sendEvent(verticalScrollBar(), e);
                return true;
            }
        }
        return QScrollArea::eventFilter(o, e);
    }

private:
    int contentWidth(bool least) const
    {
        if (widget() == nullptr)
            return 0;
        const int w = least ? widget()->minimumSizeHint().width() : widget()->sizeHint().width();
        return w + style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this) + 2 * frameWidth();
    }
};
} // namespace

QScrollArea *AppUtil::verticalScroller(QWidget *content, QWidget *parent)
{
    VerticalScroller *area = new VerticalScroller(parent);
    area->setObjectName(content->objectName().isEmpty() ? QStringLiteral("verticalScroller")
                                                        : content->objectName() + QStringLiteral("Scroller"));
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(content);
    area->guardWheels();
    // Not a Tab stop of its own (a Tab into a field below the fold still
    // scrolls to it).
    area->setFocusPolicy(Qt::NoFocus);
    // The page's own colour, not the viewport's base.
    area->viewport()->setAutoFillBackground(false);
    content->setAutoFillBackground(false);
    return area;
}

void AppUtil::centreTabStrip(QLayout *layout, QTabBar *bar)
{
    if (layout != nullptr && bar != nullptr)
        layout->setAlignment(bar, Qt::AlignHCenter);
}

/*********************************************************************
 * Stylesheets
 *********************************************************************/

#define USER_STYLESHEET_FILE "qlcplusStyle.qss"

bool styleCached = false;
QMap<QString,QString> styleCache;

// Bundled default chrome QSS (resources/qss/default.qss) — read once, applied
// only to the "MAIN" component, ahead of the user's own override block below
// so ~/.qlcconsole/qlcplusStyle.qss still cascades on top and can override it.
static QString bundledMainStyleSheet()
{
    static QString bundled;
    static bool loaded = false;
    if (loaded == false)
    {
        QFile defFile(":/style/default.qss");
        if (defFile.open(QIODevice::ReadOnly))
            bundled = QTextStream(&defFile).readAll();
        loaded = true;
    }
    return bundled;
}

namespace
{
double styleLuminance(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

double styleContrast(const QColor &a, const QColor &b)
{
    const double la = styleLuminance(a), lb = styleLuminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}
} // namespace

QColor AppUtil::menuDisabledTextColor(const QPalette &pal)
{
    // default.qss: QMenu { background: palette(base); color: palette(window-text) }
    QColor back = pal.color(QPalette::Active, QPalette::Base);
    back.setAlpha(255);
    QColor text = pal.color(QPalette::Active, QPalette::WindowText);
    text.setAlpha(255);
    const double enabled = styleContrast(text, back);

    /* The theme's own disabled grey, when it reads and is visibly dimmer
       (macOS gives a translucent one; Fusion's #bebebe is 1.9:1 on white). */
    const QColor own = pal.color(QPalette::Disabled, QPalette::WindowText);
    if (own.alpha() == 255 && styleContrast(own, back) >= 3.0
        && styleContrast(own, back) * 1.5 <= enabled)
        return own;

    // Else the text, moved toward the background as far as 4.5:1 allows.
    QColor c = text;
    for (int step = 55; step >= 0; --step)
    {
        const qreal k = step / 100.0;
        c = QColor::fromRgbF(text.redF() + (back.redF() - text.redF()) * k,
                             text.greenF() + (back.greenF() - text.greenF()) * k,
                             text.blueF() + (back.blueF() - text.blueF()) * k);
        if (styleContrast(c, back) >= 4.5)
            break;
    }
    return c;
}

QColor AppUtil::readableColor(QColor colour, const QColor &window, const QColor &base)
{
    const bool dark = styleLuminance(window) < 0.18;
    for (int i = 0; i < 40; ++i)
    {
        if (styleContrast(colour, window) >= 4.5 && styleContrast(colour, base) >= 4.5)
            break;
        float h, sat, l, a;
        colour.getHslF(&h, &sat, &l, &a);
        l = dark ? qMin(1.0f, l + 0.03f) : qMax(0.0f, l - 0.03f);
        colour = QColor::fromHslF(h, sat, l, a);
    }
    return colour;
}

namespace
{
/* From @p text toward @p back, as far as @p ratio on every one of @p fills. */
QColor towardBack(const QColor &text, const QColor &back, const QList<QColor> &fills, double ratio)
{
    QColor c = text;
    for (int step = 60; step >= 0; --step)
    {
        const qreal k = step / 100.0;
        c = QColor::fromRgbF(text.redF() + (back.redF() - text.redF()) * k,
                             text.greenF() + (back.greenF() - text.greenF()) * k,
                             text.blueF() + (back.blueF() - text.blueF()) * k);
        bool reads = true;
        for (const QColor &f : fills)
            reads = reads && styleContrast(c, f) >= ratio;
        if (reads)
            break;
    }
    return c;
}

QColor solid(QColor c)
{
    c.setAlpha(255);
    return c;
}

const char *kThemedSheet = "themedSheet";

QString filledIn(QString sheet)
{
    const QPalette pal = QApplication::palette();
    sheet.replace(QLatin1String("@quiet-text@"), AppUtil::quietTextColor(pal).name());
    static const QRegularExpression ink(QStringLiteral("@ink:(#[0-9a-fA-F]{6})@"));
    for (QRegularExpressionMatch m = ink.match(sheet); m.hasMatch(); m = ink.match(sheet))
        sheet.replace(m.captured(0),
                      AppUtil::readableColor(QColor(m.captured(1)),
                                             solid(pal.color(QPalette::Active, QPalette::Window)),
                                             solid(pal.color(QPalette::Active, QPalette::Base))).name());
    return sheet;
}
} // namespace

bool AppStyle::isDark(const QColor &page)
{
    return styleLuminance(page) < 0.18;
}

QColor AppStyle::edgeOn(const QColor &page, QColor ink, double ratio)
{
    ink.setAlpha(255);
    return towardBack(ink, page, { page }, ratio);
}

QColor AppUtil::quietTextColor(const QPalette &pal)
{
    /* Asked for every row of a tree, and by its delegate as it paints: worked
       out once for a palette. */
    static qint64 key = 0;
    static QColor quiet;
    if (key == pal.cacheKey() && quiet.isValid())
        return quiet;
    const QColor window = solid(pal.color(QPalette::Active, QPalette::Window));
    quiet = towardBack(solid(pal.color(QPalette::Active, QPalette::WindowText)), window,
                       { window, solid(pal.color(QPalette::Active, QPalette::Base)),
                         solid(pal.color(QPalette::Active, QPalette::Button)) }, 4.6);
    key = pal.cacheKey();
    return quiet;
}

void AppUtil::setThemedSheet(QWidget *widget, const QString &sheet)
{
    if (widget == nullptr)
        return;
    widget->setProperty(kThemedSheet, sheet.contains(QLatin1Char('@')) ? QVariant(sheet) : QVariant());
    const QString filled = filledIn(sheet);
    if (widget->styleSheet() != filled)
        widget->setStyleSheet(filled);
}

void AppUtil::setThemedText(QWidget *widget, const QColor &ink, const QString &extra)
{
    setThemedSheet(widget, QStringLiteral("color: %1; %2")
                               .arg(ink.isValid() ? QStringLiteral("@ink:%1@").arg(ink.name())
                                                  : QStringLiteral("@quiet-text@"), extra));
}

void AppUtil::refreshThemedSheets()
{
    if (qobject_cast<QApplication *>(QCoreApplication::instance()) == nullptr)
        return;
    for (QWidget *w : QApplication::allWidgets())
    {
        const QVariant sheet = w->property(kThemedSheet);
        if (sheet.isValid())
            setThemedSheet(w, sheet.toString());
    }
}

static QString withBundledDefault(const QString &component, const QString &userBlock)
{
    if (component != "MAIN")
        return userBlock;
    QString bundled = bundledMainStyleSheet();
    bundled.replace(QLatin1String("@menu-disabled-text@"),
                    AppUtil::menuDisabledTextColor(QApplication::palette()).name());
    const QPalette pal = QApplication::palette();
    const QColor window = solid(pal.color(QPalette::Active, QPalette::Window));
    // An edge that shows on every theme: 2:1 on the page.
    bundled.replace(QLatin1String("@tab-edge@"),
                    towardBack(solid(pal.color(QPalette::Active, QPalette::WindowText)), window,
                               { window }, 2.0).name());
    return bundled + "\n" + userBlock;
}

QAction *AppUtil::execMenuFor(QMenu *menu, QObject *of, const QPoint &at)
{
    QPointer<QObject> here(of);
    QObject::connect(of, &QObject::destroyed, menu, &QWidget::close);
    QAction *picked = menu->exec(at);
    return here.isNull() ? nullptr : picked;
}

QString AppUtil::getStyleSheet(QString component)
{
    QString block;

    if (styleCached == false)
    {
#if defined(WIN32) || defined(Q_OS_WIN)
        /* User's input profile directory on Windows */
        LPTSTR home = (LPTSTR) malloc(256 * sizeof(TCHAR));
        GetEnvironmentVariable(TEXT("UserProfile"), home, 256);
        QString ssDir = QString("%1/%2").arg(QString::fromUtf16(reinterpret_cast<char16_t*> (home)))
                    .arg(USERQLCPLUSDIR);
        free(home);
#else
        /* User's input profile directory on *NIX systems */
        QString ssDir = QString("%1/%2").arg(getenv("HOME")).arg(USERQLCPLUSDIR);
#endif

        styleCached = true;

        QFile ssFile(ssDir + QDir::separator() + USER_STYLESHEET_FILE);
        if (ssFile.exists() == false)
            return withBundledDefault(component, block);

        if (ssFile.open(QIODevice::ReadOnly) == false)
            return withBundledDefault(component, block);

        bool found = false;
        QString compName;
        QTextStream in(&ssFile);

        while (!in.atEnd())
        {
            QString line = in.readLine();
            if (line.startsWith("====="))
            {
                if (found == true)
                {
                    styleCache.insert(compName, block);
                    block = "";
                    found = false;
                }

                compName = line.replace("=", "").simplified();
                qDebug() << "[AppUtil] found user style component:" << compName;
                found = true;
            }
            else if (found == true)
            {
                block.append(line);
            }
        }
        ssFile.close();
        if (found == true)
            styleCache.insert(compName, block);
    }

    return withBundledDefault(component, styleCache.value(component, QString()));
}

/*****************************************************************************
 * Digits
 *****************************************************************************/

unsigned int AppUtil::digits(unsigned int n)
{
    unsigned int res = 1;
    while (n /= 10)
        ++res;
    return res;
}

QColor AppUtil::sceneSwatchColor(Doc *doc, Scene *scene)
{
    if (doc == NULL || scene == NULL)
        return QColor();

    for (quint32 pid : scene->palettes())
    {
        QLCPalette *p = doc->palette(pid);
        if (p != NULL && p->type() == QLCPalette::Color)
            return p->rgbValue();
    }
    return QColor();
}

bool AppUtil::launchFixtureEditor(const QString &fixtureFilePath, QWidget *parentForError)
{
    const QString binName =
#if defined(WIN32) || defined(Q_OS_WIN)
        QStringLiteral("qlcconsole-fixtureeditor.exe");
#else
        QStringLiteral("qlcconsole-fixtureeditor");
#endif

    const QDir appDir(QCoreApplication::applicationDirPath());
    // Installed layout: a flat bindir holding every qlcconsole binary side by
    // side. Checked first since that's the real deployment target.
    QString editorPath = appDir.absoluteFilePath(binName);
    if (QFile::exists(editorPath) == false)
    {
        // Dev-build layout: build/main/qlcconsole -> build/fixtureeditor/...
        // (see CLAUDE.md's documented build/run layout).
        editorPath = appDir.absoluteFilePath(QStringLiteral("../fixtureeditor/") + binName);
    }

    if (QFile::exists(editorPath) == false)
    {
        QMessageBox::warning(parentForError, QObject::tr("Fixture Editor not found"),
            QObject::tr("Could not find the Fixture Editor (%1) next to this "
                        "application.").arg(binName));
        return false;
    }

    QStringList args;
    // Opened for one file: the editor goes away again when it is closed.
    if (fixtureFilePath.isEmpty() == false)
        args << QStringLiteral("--open") << fixtureFilePath << QStringLiteral("--close-when-done");

    return QProcess::startDetached(editorPath, args);
}

/*****************************************************************************
 * ComboBoxDelegate
 *****************************************************************************/

ComboBoxDelegate::ComboBoxDelegate(const QStringList &strings, QWidget *parent)
    : QStyledItemDelegate(parent)
    , m_strings(strings)
{
}

QWidget *ComboBoxDelegate::createEditor(QWidget *parent,
        const QStyleOptionViewItem &/*option*/,
        const QModelIndex &/*index*/) const
{
    QComboBox *comboBox = new QComboBox(parent);
    comboBox->addItems(m_strings);
    return comboBox;
}

void ComboBoxDelegate::setEditorData(QWidget *editor,
        const QModelIndex &index) const
{
    int value = index.model()->data(index, Qt::UserRole).toInt();
    QComboBox *comboBox = static_cast<QComboBox*>(editor);
    comboBox->setCurrentIndex(value);
}

void ComboBoxDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
        const QModelIndex &index) const
{
    QComboBox *comboBox = static_cast<QComboBox*>(editor);
    int value = comboBox->currentIndex();
    model->setData(index, value, Qt::UserRole);
    model->setData(index, comboBox->currentText(), Qt::DisplayRole);
}

void ComboBoxDelegate::updateEditorGeometry(QWidget *editor,
        const QStyleOptionViewItem &option, const QModelIndex &/*index*/) const
{
    editor->setGeometry(option.rect);
}

bool AppUtil::refuseTakenFixtureName(QWidget *parent, Doc *doc, quint32 fid, const QString &name)
{
    if (doc == nullptr || name.isEmpty() || !doc->fixtureNameTaken(name, fid))
        return false;
    QMessageBox::warning(parent, QObject::tr("Rename Fixture"),
        QObject::tr("Another fixture is already called “%1”. Fixture names are unique, so "
                    "every view, palette and cue can tell them apart -- pick another name "
                    "(for example “%2”).").arg(name, doc->uniqueFixtureName(name, fid)));
    return true;
}

static void updateRowStatus(Doc *doc)
{
    if (doc == NULL)
        return;
    ShowStatus *status = ShowStatus::instance();
    /* A light on the floor whose row-mates stand on a deck (FIX-16): a
       warning, since a floor light by a riser can be deliberate. */
    QStringList items;
    QVariantList ids;
    QString first;
    foreach (const PlacementCheck::OffRow &o, PlacementCheck::offRow(doc))
    {
        items << PlacementCheck::problemText(doc, o) + QStringLiteral(" — ") + PlacementCheck::fixText(doc, o);
        ids << o.fixtureId;
        if (first.isEmpty())
            first = PlacementCheck::problemText(doc, o);
    }
    if (items.isEmpty())
        status->clearStatus("fixtures.offrow");
    else
        status->setStatus("fixtures.offrow", ShowStatus::Warning,
            items.count() == 1 ? first
                : QCoreApplication::translate("AppUtil", "%n light(s) are on the floor, their row on a deck", "", items.count()),
            QCoreApplication::translate("AppUtil", "These lights sit on the floor while the lights "
                                        "they are in a row with stand on a deck. Sit them on the "
                                        "deck, or leave them if the floor is deliberate."),
            items, ids);
}

void AppUtil::updatePlacementStatus(Doc *doc)
{
    if (doc == NULL)
        return;
    ShowStatus *status = ShowStatus::instance();
    /* A light whose body is inside a deck, riser or step (FIX-15): an error,
       since it is hidden and its beam starts in the set. */
    QStringList items;
    QVariantList ids;
    QString first;
    foreach (const PlacementCheck::Buried &b, PlacementCheck::buried(doc))
    {
        items << PlacementCheck::problemText(doc, b) + QStringLiteral(" — ") + PlacementCheck::fixText(doc, b);
        ids << b.fixtureId;
        if (first.isEmpty())
            first = PlacementCheck::problemText(doc, b);
    }
    if (items.isEmpty())
        status->clearStatus("fixtures.buried");
    else
        status->setStatus("fixtures.buried", ShowStatus::Error,
            items.count() == 1 ? first
                : QCoreApplication::translate("AppUtil", "%n light(s) are inside the stage", "", items.count()),
            QCoreApplication::translate("AppUtil", "A light sunk into a deck, riser or step cannot "
                                        "be seen and its beam starts inside it. Sit it on the top, "
                                        "or move it clear."),
            items, ids);
    updateRowStatus(doc);
}

int AppUtil::sendOnNodePorts(Doc *doc, const QVariantList &universes, std::function<void()> *undo)
{
    if (doc == NULL)
        return 0;
    InputOutputMap *io = doc->inputOutputMap();
    QList<QPair<quint32, QVariant> > before;        // universe -> its "outputUni" (or none)
    QSet<quint32> want;
    foreach (const QVariant &v, universes)
        want.insert(v.toUInt());
    foreach (const PatchPlanner::PortMismatch &m, PatchPlanner::artNetPortMismatches(doc))
    {
        if (!want.contains(m.universe) || m.suggest < 0)
            continue;
        for (int i = 0; i < io->outputPatchesCount(m.universe); i++)
        {
            OutputPatch *op = io->outputPatch(m.universe, i);
            if (op == NULL || op->pluginName() != QLatin1String("ArtNet"))
                continue;
            const QMap<QString, QVariant> pp = op->getPluginParameters();
            if (pp.value(QStringLiteral("outputIP")).toString().trimmed() != m.nodeIp)
                continue;
            before << qMakePair(m.universe, pp.value(QStringLiteral("outputUni")));
            op->setPluginParameter(QStringLiteral("outputUni"), quint32(m.suggest));
            break;
        }
    }
    if (!before.isEmpty() && undo != NULL)
    {
        *undo = [io, before]() {
                for (const QPair<quint32, QVariant> &b : before)
                {
                    for (int i = 0; i < io->outputPatchesCount(b.first); i++)
                    {
                        OutputPatch *op = io->outputPatch(b.first, i);
                        if (op == NULL || op->pluginName() != QLatin1String("ArtNet"))
                            continue;
                        // None set was the universe's own number (Art-Net's default).
                        op->setPluginParameter(QStringLiteral("outputUni"),
                                               b.second.isValid() ? b.second : QVariant(b.first));
                        break;
                    }
                }
            };
    }
    return before.size();
}

QString AppUtil::rangesText(QList<int> numbers)
{
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    if (numbers.isEmpty())
        return QString();
    QStringList runs;
    for (int i = 0; i < numbers.size();)
    {
        int j = i;
        while (j + 1 < numbers.size() && numbers.at(j + 1) == numbers.at(j) + 1)
            ++j;
        if (j - i >= 2)
            runs << QCoreApplication::translate("AppUtil", "%1 to %2", "numbers").arg(numbers.at(i)).arg(numbers.at(j));
        else
            for (int k = i; k <= j; ++k)
                runs << QString::number(numbers.at(k));
        i = j + 1;
    }
    QString text = runs.takeLast();
    if (!runs.isEmpty())
        text = QCoreApplication::translate("AppUtil", "%1 and %2", "a list's last two").arg(runs.join(QStringLiteral(", ")), text);
    return text;
}

QString AppUtil::outputSummary(const QString &key, int count)
{
    if (key == QLatin1String("wled.targets"))
        return QCoreApplication::translate("AppUtil", "%n WLED device(s) not answering or on weak Wi-Fi", "", count);
    if (key == QLatin1String("universes.nooutput"))
        return QCoreApplication::translate("AppUtil", "%n universe(s) with fixtures but no output", "", count);
    if (key == QLatin1String("wled.route"))
        return QCoreApplication::translate("AppUtil", "%n WLED(s) on a universe that doesn't reach them", "", count);
    if (key == QLatin1String("network.route"))
        return QCoreApplication::translate("AppUtil", "%n network fixture(s) on a universe that doesn't reach them", "", count);
    return QCoreApplication::translate("AppUtil", "%n network output problem(s)", "", count);
}

QList<ShowStatus::Entry> AppUtil::outputEntries(Doc *doc)
{
    QList<ShowStatus::Entry> found;
    auto add = [&found](const char *key, const QString &detail, const QStringList &items,
                        const QVariantList &data) {
        if (items.isEmpty())
            return;
        ShowStatus::Entry e;
        e.key = QLatin1String(key);
        e.severity = ShowStatus::Warning;
        e.summary = outputSummary(e.key, items.count());
        e.detail = detail;
        e.items = items;
        e.itemData = data;
        found << e;
    };

    /* WLED lanterns that do not answer, or answer on a weak signal -- asked
       by the WLED output itself, every few seconds. */
    {
        QStringList items;
        QVariantList ips;
        QLCIOPlugin *wled = doc->ioPluginCache() != NULL
                          ? doc->ioPluginCache()->plugin(QStringLiteral("WLED")) : NULL;
        if (wled != NULL)
        {
            foreach (const QString &problem, wled->targetProblems())
            {
                const QString ip = problem.section(QStringLiteral(" — "), 0, 0);
                QStringList names;
                foreach (Fixture *fx, doc->fixtures())
                    if (fx != NULL && fx->connection() == Fixture::Network && fx->ipAddress() == ip)
                        names << fx->name();
                /* A backup lantern has no fixture of its own: it is named
                   after the universe it mirrors ("Lantern SL backup"). */
                if (names.isEmpty())
                {
                    InputOutputMap *io = doc->inputOutputMap();
                    foreach (Universe *u, io->universes())
                        for (int i = 0; u != NULL && i < u->outputPatchesCount(); i++)
                        {
                            OutputPatch *op = u->outputPatch(i);
                            if (op == NULL || op->pluginName() != QLatin1String("WLED"))
                                continue;
                            const QMap<QString, QVariant> pp = op->getPluginParameters();
                            bool backup = false;
                            for (auto it = pp.constBegin(); it != pp.constEnd(); ++it)
                                backup = backup || (it.key().startsWith(QLatin1String("outputIP"))
                                                    && it.key() != QLatin1String("outputIP")
                                                    && it.value().toString().trimmed() == ip);
                            if (!backup)
                                continue;
                            foreach (Fixture *fx, doc->fixtures())
                                if (fx != NULL && fx->isPatched() && fx->universe() == u->id())
                                    names << QCoreApplication::translate("AppUtil", "%1 backup")
                                                 .arg(fx->name());
                        }
                }
                items << (names.isEmpty() ? problem
                                          : QString("%1 (%2)").arg(names.join(", "), problem));
                ips << ip;
            }
        }
        add("wled.targets",
            QCoreApplication::translate("AppUtil", "Checked every few seconds. Weaker than -75 dBm "
                                        "drops on stage Wi-Fi."),
            items, ips);
    }

    /* A universe fixtures are patched on, with nowhere to send it. */
    {
        InputOutputMap *io = doc->inputOutputMap();
        QMap<quint32, int> used;
        foreach (Fixture *fx, doc->fixtures())
            if (fx != NULL && fx->isPatched() && fx->universe() < io->universesCount())
                used[fx->universe()]++;
        QStringList items;
        QVariantList universes;
        for (auto it = used.constBegin(); it != used.constEnd(); ++it)
        {
            if (io->outputPatchesCount(it.key()) > 0)
                continue;
            const QString name = io->getUniverseNameByIndex(it.key());
            items << QCoreApplication::translate("AppUtil", "Universe %1%2 — %n fixture(s)", "", it.value())
                         .arg(it.key() + 1)
                         .arg(name.isEmpty() ? QString() : QString(" (%1)").arg(name));
            universes << it.key();
        }
        add("universes.nooutput",
            QCoreApplication::translate("AppUtil", "What they send goes nowhere. Give each "
                                        "an output in Connections."),
            items, universes);
    }

    /* A WLED driven by its own API on a universe that doesn't reach it (an
       Art-Net one, say, from before Add Fixture gave it a universe of its
       own): its looks go somewhere else and the WLED never changes. */
    {
        InputOutputMap *io = doc->inputOutputMap();
        QStringList items;
        QVariantList ids;
        foreach (Fixture *fx, doc->fixtures())
        {
            QString detail;
            const PatchPlanner::WledRoute r = PatchPlanner::wledRoute(doc, fx, &detail);
            if (r == PatchPlanner::WledRouted || r == PatchPlanner::WledNotPatched)
                continue;
            QString uni = io->getUniverseNameByID(fx->universe());
            if (uni.isEmpty())
                uni = QCoreApplication::translate("AppUtil", "Universe %1").arg(fx->universe() + 1);
            QString line;
            switch (r)
            {
            case PatchPlanner::WledNoOutput:
                line = QCoreApplication::translate("AppUtil", "%1 is on %2, which has no output: "
                                                   "nothing reaches the WLED").arg(fx->name(), uni);
                break;
            case PatchPlanner::WledOtherOutput:
                line = QCoreApplication::translate("AppUtil", "%1 is on %2, which goes out as %3: "
                                                   "nothing reaches the WLED")
                           .arg(fx->name(), uni,
                                detail == QLatin1String("ArtNet") ? QStringLiteral("Art-Net")
                                : detail == QLatin1String("E1.31") ? QStringLiteral("sACN")
                                                                   : detail);
                break;
            case PatchPlanner::WledOtherIp:
                line = detail.isEmpty()
                    ? QCoreApplication::translate("AppUtil", "%1 is on %2, which is sent to another "
                                                  "WLED, not to %3").arg(fx->name(), uni, fx->ipAddress())
                    : QCoreApplication::translate("AppUtil", "%1 is on %2, which is sent to %3, not "
                                                  "to its IP %4")
                          .arg(fx->name(), uni, detail, fx->ipAddress());
                break;
            case PatchPlanner::WledOutOfOrder:
                line = QCoreApplication::translate("AppUtil", "%1 spans %2 universes, which go out as "
                                                   "universes %3: the WLED takes them one after another")
                           .arg(fx->name()).arg(WledFixture::universeCount(fx)).arg(detail);
                break;
            default:
                line = QCoreApplication::translate("AppUtil", "%1: its universe sends other channels "
                                                   "than its own (its mode or address changed)")
                           .arg(fx->name());
                break;
            }
            /* Patched as its LEDs, it is the other way round: it hears
               Art-Net or sACN (or DDP), never the WLED output. */
            if (WledFixture::sendsDdp(fx) && WledFixture::isPixelMode(fx)
                && r == PatchPlanner::WledOtherOutput)
                line = QCoreApplication::translate("AppUtil", "%1 is sent its LEDs by DDP, but %2 goes "
                                                   "out as %3: it needs the DDP output")
                           .arg(fx->name(), uni,
                                detail == QLatin1String("ArtNet") ? QStringLiteral("Art-Net")
                                : detail == QLatin1String("E1.31") ? QStringLiteral("sACN")
                                                                   : detail);
            else if (WledFixture::isPixelMode(fx) && r == PatchPlanner::WledOtherOutput
                && detail == QLatin1String("WLED"))
                line = QCoreApplication::translate("AppUtil", "%1 is patched as its LEDs, but %2 goes out "
                                                   "through WLED's API: it needs Art-Net or sACN")
                           .arg(fx->name(), uni);
            items << line;
            ids << fx->id();
        }
        add("wled.route",
            QCoreApplication::translate("AppUtil", "A WLED driven by its own API hears only a "
                                        "universe sent to its IP through the WLED output; one "
                                        "patched as its LEDs, only Art-Net or sACN universes sent "
                                        "to it, one after another (or, by DDP, its universes "
                                        "through the DDP output). Give It Its Own Universe moves "
                                        "each to its own (one undo)."),
            items, ids);
    }

    /* An Art-Net or sACN network fixture on a universe that doesn't reach
       its IP (UX-67): a universe unicast somewhere else, sent by DMX USB,
       OSC or WLED, or broadcast on another network -- moved there by hand,
       or left from before Add Fixture sent it where it is heard. */
    {
        InputOutputMap *io = doc->inputOutputMap();
        QStringList items;
        QVariantList ids;
        foreach (Fixture *fx, doc->fixtures())
        {
            QString detail;
            const PatchPlanner::NetRoute r = PatchPlanner::networkRoute(doc, fx, &detail);
            if (r == PatchPlanner::NetRouted || r == PatchPlanner::NetNotPatched)
                continue;
            QString uni = io->getUniverseNameByID(fx->universe());
            if (uni.isEmpty())
                uni = QCoreApplication::translate("AppUtil", "Universe %1").arg(fx->universe() + 1);
            const QString ip = fx->ipAddress().trimmed();
            QString line;
            switch (r)
            {
            case PatchPlanner::NetNoOutput:
                line = QCoreApplication::translate("AppUtil", "%1 is on %2, which has no output: "
                                                   "nothing reaches %3").arg(fx->name(), uni, ip);
                break;
            case PatchPlanner::NetOtherOutput:
                line = QCoreApplication::translate("AppUtil", "%1 is on %2, which goes out as %3: "
                                                   "nothing reaches %4")
                           .arg(fx->name(), uni, detail, ip);
                break;
            case PatchPlanner::NetOtherIp:
                line = detail.isEmpty()
                    ? QCoreApplication::translate("AppUtil", "%1 is on %2, which doesn't reach %3")
                          .arg(fx->name(), uni, ip)
                    : QCoreApplication::translate("AppUtil", "%1 is on %2, which is sent to %3, not "
                                                  "to its IP %4").arg(fx->name(), uni, detail, ip);
                break;
            default:
                line = QCoreApplication::translate("AppUtil", "%1 is on %2, which goes out on %3: "
                                                   "it doesn't reach %4").arg(fx->name(), uni, detail, ip);
                break;
            }
            items << line;
            ids << fx->id();
        }
        add("network.route",
            QCoreApplication::translate("AppUtil", "It hears only a universe sent to its IP or "
                                        "broadcast on its network. Send to Its IP fixes it "
                                        "(one undo)."),
            items, ids);
    }
    return found;
}

void AppUtil::updateFixtureReadiness(Doc *doc)
{
    if (doc == NULL)
        return;

    QList<Fixture *> unpatched;
    // Only a fixture a cue or function uses is a problem: a staged one in the
    // inventory is waiting, not broken (the Show Review notes those).
    ReviewContext usage(doc, ShowReview::Options());
    const QSet<quint32> &inUse = usage.usedFixtures();
    struct SilentType { QString file; int fixtures = 0; };
    QMap<QString, SilentType> silentTypes;      // "Maker Model (mode)" -> its file, fixtures
    foreach (Fixture *fx, doc->fixtures())
    {
        if (fx == NULL)
            continue;
        // A clash is listed as a clash (below), not as merely unpatched.
        if (fx->isPatched() == false && fx->addressClash() == false && inUse.contains(fx->id()))
            unpatched << fx;
        const QLCFixtureMode *mode = fx->fixtureMode();
        // A curtain or a hazer declares no light output because it has
        // none: only a light is asked for one.
        if (mode != NULL && mode->physical().declaresOutput() == false
            && FixtureDefCheck::expectsLight(mode))
        {
            const QLCFixtureDef *def = fx->fixtureDef();
            const QString type = (def != NULL)
                ? QString("%1 %2 (%3) · %4").arg(def->manufacturer(), def->model(), mode->name(),
                                                  def->sourceDescription())
                : mode->name();
            SilentType &st = silentTypes[type];
            st.file = (def != NULL) ? def->definitionSourceFile() : QString();
            st.fixtures++;
        }
    }

    ShowStatus *status = ShowStatus::instance();
    if (unpatched.isEmpty())
    {
        status->clearStatus("fixtures.unpatched");
    }
    else
    {
        std::sort(unpatched.begin(), unpatched.end(), [](Fixture *a, Fixture *b) {
            return QString::localeAwareCompare(a->name(), b->name()) < 0;
        });
        QStringList items;
        QVariantList ids;
        foreach (Fixture *fx, unpatched)
        {
            items << fx->name();
            ids << fx->id();
        }
        status->setStatus("fixtures.unpatched", ShowStatus::Warning,
            QCoreApplication::translate("AppUtil", "%n fixture(s) in cues have no address: they send no DMX",
                                        "", unpatched.count()),
            QCoreApplication::translate("AppUtil", "A cue or function uses them, but they have no "
                                        "universe and address. Select them and Patch."),
            items, ids);
    }

    if (silentTypes.isEmpty())
    {
        status->clearStatus("fixtures.output");
    }
    else
    {
        QStringList items;
        QVariantList files;
        int fixtures = 0;
        for (auto it = silentTypes.constBegin(); it != silentTypes.constEnd(); ++it)
        {
            items << QCoreApplication::translate("AppUtil", "%1 — %n fixture(s)", "", it.value().fixtures)
                         .arg(it.key());
            files << it.value().file;
            fixtures += it.value().fixtures;
        }
        status->setStatus("fixtures.output", ShowStatus::Warning,
            QCoreApplication::translate("AppUtil", "%n fixture type(s) declare no light output",
                                        "", silentTypes.count()),
            QCoreApplication::translate("AppUtil", "The Lighting Studio and the Rig Overview draw these %n fixture(s) at a "
                                        "guess. Edit the definition and set its lumens (or "
                                        "power) on the Physical tab.", "", fixtures),
            items, files);
    }

    /* Fixtures that loaded unpatched because their address was taken. */
    {
        QStringList items;
        QVariantList ids;
        foreach (quint32 fid, doc->addressClashes())
        {
            Fixture *fx = doc->fixture(fid);
            if (fx == NULL)
                continue;
            items << QCoreApplication::translate("AppUtil", "%1 — wanted universe %2, address %3")
                         .arg(fx->name()).arg(fx->universe() + 1).arg(fx->address() + 1);
            ids << fid;
        }
        if (items.isEmpty())
            status->clearStatus("fixtures.clash");
        else
            status->setStatus("fixtures.clash", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n fixture(s) clash with another's address",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "They loaded unpatched, so they send no "
                                            "DMX. Re-patch them somewhere free."),
                items, ids);
    }

    /* Two fixtures with one name cannot be told apart where a fixture is
       picked by name. */
    {
        const QMap<QString, QList<quint32> > dups = doc->duplicateFixtureNames();
        QStringList items;
        QVariantList names;
        for (auto it = dups.constBegin(); it != dups.constEnd(); ++it)
        {
            items << QCoreApplication::translate("AppUtil", "%1 — %n fixture(s)", "", it.value().count())
                         .arg(it.key());
            names << it.key();
        }
        if (items.isEmpty())
            status->clearStatus("fixtures.duplicates");
        else
            status->setStatus("fixtures.duplicates", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n fixture name(s) used more than once",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "Numbering keeps the name on the patched "
                                            "one and gives the others \"#2\", \"#3\"..."),
                items, names);
    }

    updatePlacementStatus(doc);

    /* Definition files that could not be read: missing from the library. */
    {
        const QMap<QString, QString> failed = doc->fixtureDefCache()->failedDefinitions();
        const QHash<QString, QLCFixtureDef *> defsByName = definitionsByName(doc->fixtureDefCache());
        QStringList items, groups;
        QVariantList files;
        QHash<QByteArray, QString> firstWithContent;     // a "X 2.qxf" that is X.qxf again
        // Originals before their numbered copies ("X.qxf" before "X 2.qxf"),
        // so it is the copy that says so.
        QStringList paths = failed.keys();
        static const QRegularExpression numbered(QStringLiteral(" \\d+\\.[^.]+$"));
        std::stable_sort(paths.begin(), paths.end(), [](const QString &a, const QString &b) {
            const bool ca = QFileInfo(a).fileName().contains(numbered);
            const bool cb = QFileInfo(b).fileName().contains(numbered);
            return ca != cb ? !ca : QFileInfo(a).fileName() < QFileInfo(b).fileName();
        });
        QHash<QString, QString> whyOf;
        foreach (const QString &path, paths)
        {
            QString why = QCoreApplication::translate("AppUtil", "read error");
            QFile f(path);
            if (f.open(QIODevice::ReadOnly))
            {
                const QByteArray content = f.readAll();
                FixtureDefCheck::ParseProblem p;
                if (FixtureDefCheck::diagnose(content, &p) && !p.brief().isEmpty())
                    why += QStringLiteral(", ") + p.brief();
                const QString twin = firstWithContent.value(content);
                if (twin.isEmpty())
                    firstWithContent.insert(content, QFileInfo(path).fileName());
                else
                    why += QCoreApplication::translate("AppUtil", " (copy of %1)").arg(twin);
            }
            whyOf.insert(path, why);
        }
        for (auto it = failed.constBegin(); it != failed.constEnd(); ++it)
        {
            const bool local = QFileInfo(it.key()).absolutePath()
                == QLCFixtureDefCache::userDefinitionDirectory().absolutePath();
            // "read error", and why when the file says.
            const QString why = whyOf.value(it.key());
            QString item = QString("%1 — %2").arg(QFileInfo(it.key()).fileName(), why);
            /* A definition of the same fixture that DID load is used in its
               place: say which, so a broken local copy of an included
               fixture is not mistaken for the fixture going missing. */
            QFile src(it.key());
            if (src.open(QIODevice::ReadOnly))
            {
                const QString text = QString::fromUtf8(src.readAll());
                static const QRegularExpression man(QStringLiteral("<Manufacturer>([^<]*)</Manufacturer>"));
                static const QRegularExpression mod(QStringLiteral("<Model>([^<]*)</Model>"));
                const QString key = man.match(text).captured(1).trimmed() + QLatin1Char('\n')
                                  + mod.match(text).captured(1).trimmed();
                if (QLCFixtureDef *used = defsByName.value(key))
                    item += (used->source() == QLCFixtureDef::Local)
                        ? QCoreApplication::translate("AppUtil", " · %1 is used").arg(QFileInfo(used->definitionSourceFile()).fileName())
                        : QCoreApplication::translate("AppUtil", " · the included one is used");
            }
            items << item;
            groups << QLCFixtureDef::sourceToString(local ? QLCFixtureDef::Local : QLCFixtureDef::Included);
            files << it.key();
        }
        if (items.isEmpty())
            status->clearStatus("definitions.failed");
        else
            status->setStatus("definitions.failed", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n fixture definition(s) could not be read",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "Missing from the fixture library "
                                            "until repaired."),
                items, files, groups);
    }

    /* Two LOCAL files for one fixture: only one is used (the newest), the
       other is clutter -- or a different version nobody knows is ignored.
       (A local one replacing an included one is by design: not listed.) */
    {
        QStringList items, groups;
        QVariantList files;
        foreach (const QLCFixtureDefCache::Duplicate &d, doc->fixtureDefCache()->duplicates())
        {
            if (!d.keptIsLocal || !d.ignoredIsLocal || !QFile::exists(d.ignored))
                continue;
            const QString kept = QFileInfo(d.kept).fileName();
            items << (d.identical
                ? QCoreApplication::translate("AppUtil", "%1 — same as %2").arg(QFileInfo(d.ignored).fileName(), kept)
                : QCoreApplication::translate("AppUtil", "%1 — older than %2, not used").arg(QFileInfo(d.ignored).fileName(), kept));
            files << d.ignored;
            QFile f(d.kept);
            QString name = kept;
            if (f.open(QIODevice::ReadOnly))
            {
                const QString text = QString::fromUtf8(f.readAll());
                static const QRegularExpression man(QStringLiteral("<Manufacturer>([^<]*)</Manufacturer>"));
                static const QRegularExpression mod(QStringLiteral("<Model>([^<]*)</Model>"));
                name = QString("%1 %2").arg(man.match(text).captured(1).trimmed(),
                                            mod.match(text).captured(1).trimmed());
            }
            groups << name;
        }
        if (items.isEmpty())
            status->clearStatus("definitions.duplicates");
        else
            status->setStatus("definitions.duplicates", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n local definition file(s) not used: another "
                                            "file defines the same fixture", "", items.count()),
                QCoreApplication::translate("AppUtil", "The most recently changed file is the one used."),
                items, files, groups);
    }

    /* Game controllers that stopped answering while the HID plugin opened
       them (a pad switching USB mode, held "busy" by the system): skipped;
       the show runs on meanwhile. The call that hangs may never return
       (dink, 0.4.10: it held the USB hub until a restart), so a replug is
       not promised to fix it: the restart is what frees the USB. */
    {
        QLCIOPlugin *hid = doc->ioPluginCache() != NULL
                         ? doc->ioPluginCache()->plugin(QStringLiteral("HID")) : NULL;
        const QStringList items = hid != NULL ? hid->targetProblems() : QStringList();
        if (items.isEmpty())
            status->clearStatus("controllers.notAnswering");
        else
            status->setStatus("controllers.notAnswering", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n controller(s) not answering",
                                            "", items.count()),
#if defined(Q_OS_MACOS)
                QCoreApplication::translate("AppUtil", "Skipped: the show keeps running, and the "
                                            "other controllers and the emergency stop still work. "
                                            "The system is holding the controller and may not let "
                                            "go: after the show, restart this Mac to free its USB. "
                                            "Until then qlcconsole may not finish quitting."),
#else
                QCoreApplication::translate("AppUtil", "Skipped: the show keeps running, and the "
                                            "other controllers and the emergency stop still work. "
                                            "The system is holding the controller and may not let "
                                            "go: after the show, restart this computer to free its "
                                            "USB. Until then qlcconsole may not finish quitting."),
#endif
                items);
    }

    /* The outputs: what goes nowhere, why, and what that explains */
    OutputCauses::update(doc);

    /* A universe unicast to an Art-Net node that answers, on a Port-Address
       none of its ports listens to (a new universe 17 goes out on 0:1:1;
       the node listens on 0:0:0): the node takes nothing. */
    {
        InputOutputMap *io = doc->inputOutputMap();
        QStringList items;
        QVariantList universes;
        foreach (const PatchPlanner::PortMismatch &m, PatchPlanner::artNetPortMismatches(doc))
        {
            QString uni = io->getUniverseNameByID(m.universe);
            if (uni.isEmpty())
                uni = QCoreApplication::translate("AppUtil", "Universe %1").arg(m.universe + 1);
            QStringList listens;
            foreach (quint32 pa, m.listens)
                listens << PatchPlanner::portAddressText(pa);
            const QString node = m.nodeName.isEmpty() ? m.nodeIp
                                                      : QString("%1 (%2)").arg(m.nodeName, m.nodeIp);
            QString line = QCoreApplication::translate("AppUtil", "%1 goes to %2 on %3, but its "
                                                       "ports listen on %4")
                               .arg(uni, node, PatchPlanner::portAddressText(m.sends),
                                    listens.join(QStringLiteral(", ")));
            if (m.suggest < 0)
                line += QCoreApplication::translate("AppUtil", " (each is taken by another universe)");
            items << line;
            universes << m.universe;
        }
        if (items.isEmpty())
            status->clearStatus("artnet.ports");
        else
            status->setStatus("artnet.ports", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n universe(s) sent to an Art-Net node on a "
                                            "port it doesn't listen to", "", items.count()),
                QCoreApplication::translate("AppUtil", "An Art-Net node takes only the "
                                            "Port-Addresses (Net:Sub:Universe) its ports are set "
                                            "to. Send on Its Port sends each on a free one."),
                items, universes);
    }

    /* Effect looks that cannot run: no effect chosen, a script that is not
       on this computer (checked here, before anything plays), or one that
       would not start when its scene ran (the runner's failures) -- an effect
       look like that otherwise just does nothing. */
    {
        QStringList items;
        QVariantList ids;
        QHash<quint32, QString> why = doc->effectFailures();
        // The design half is Show Review's FX-07: one source for both.
        const QHash<quint32, QString> design = ShowReview::designEffectProblems(doc);
        for (auto it = design.constBegin(); it != design.constEnd(); ++it)
        {
            QLCPalette *p = doc->palette(it.key());
            // A chosen script that is missing: what failed while running says more.
            if (p != nullptr && !p->scriptPath().isEmpty() && why.contains(it.key()))
                continue;
            why.insert(it.key(), it.value());
        }
        for (auto it = why.constBegin(); it != why.constEnd(); ++it)
        {
            QLCPalette *p = doc->palette(it.key());
            items << QStringLiteral("%1 — %2").arg(p != nullptr ? p->name() : QString::number(it.key()),
                                                  it.value());
            ids << it.key();
        }
        if (items.isEmpty())
            status->clearStatus("effects.failed");
        else
            status->setStatus("effects.failed", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n effect look(s) cannot run", "", items.count()),
                QCoreApplication::translate("AppUtil", "They do nothing until fixed: choose an effect "
                                            "in the look, or put its script back."),
                items, ids);
    }

    /* Fixtures standing in as dimmers for a definition that was not here
       when the show loaded: they keep their real make and model, but cannot
       be programmed as what they are until it is back. */
    {
        QStringList items, groups;
        QVariantList ids;
        foreach (Fixture *fx, doc->fixtures())
        {
            if (fx == nullptr || !fx->definitionUnavailable())
                continue;
            items << fx->name();
            groups << fx->unavailableManufacturer() + QLatin1Char(' ') + fx->unavailableModel();
            ids << fx->id();
        }
        if (items.isEmpty())
            status->clearStatus("fixtures.nodefinition");
        else
            status->setStatus("fixtures.nodefinition", ShowStatus::Error,
                QCoreApplication::translate("AppUtil", "%n fixture(s) have no definition on this computer",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "Standing in as dimmers (the Lighting Studio "
                                            "and the Rig Overview draw each as a small "
                                            "box). Saved as what they "
                                            "really are, but not programmable as that until "
                                            "their definitions are back: copy the .qxf files "
                                            "into %1 and Fetch Definitions.")
                    .arg(QDir::toNativeSeparators(
                        QLCFixtureDefCache::userDefinitionDirectory().absolutePath())),
                items, ids, groups);
    }

    /* Channel modifiers that are only a name here: no file on this computer
       and no copy in the show. The name is kept; the channel has no curve and
       no limit, which can matter (one keeps a dimmer out of its strobe range). */
    {
        QStringList items, groups;
        QVariantList ids;
        foreach (Fixture *fx, doc->fixtures())
        {
            if (fx == nullptr)
                continue;
            const QList<quint32> missing = fx->missingModifierChannels();
            for (quint32 c : missing)
            {
                const QLCChannel *ch = fx->channel(c);
                items << QCoreApplication::translate("AppUtil", "%1, channel %2 %3").arg(fx->name())
                             .arg(c + 1).arg(ch != nullptr ? ch->name() : QString()).trimmed();
                groups << fx->channelModifier(c)->name();
                ids << fx->id();
            }
        }
        if (items.isEmpty())
            status->clearStatus("fixtures.nomodifier");
        else
            status->setStatus("fixtures.nomodifier", ShowStatus::Error,
                QCoreApplication::translate("AppUtil", "%n channel(s) use a modifier this computer does not have",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "Their values go out unchanged, with no curve and no "
                                            "limit: a dimmer the modifier kept out of a strobe range can "
                                            "strobe. The show keeps the modifier's name. To have it back, "
                                            "open the show on the computer that has it and save it there "
                                            "(the show then carries it), or put its .qxmt file into %1 and "
                                            "open the show again.")
                    .arg(QDir::toNativeSeparators(
                        QLCModifiersCache::userTemplateDirectory().absolutePath())),
                items, ids, groups);
    }

    /* Files in cloud storage that are not on this machine -- an online-only
       placeholder (Synology Drive, iCloud, OneDrive...). Reading one waits on
       the cloud, and with it out of reach that wait was the whole startup, so
       they were skipped ("that's burned me before"): say so, and which. */
    {
        QStringList items, groups;
        QVariantList files;
        QString provider;
        foreach (const QString &path, QLCFile::skippedOnlineOnly())
        {
            items << QFileInfo(path).fileName();
            groups << QFileInfo(path).dir().dirName();      // Fixtures, RGBScripts, ...
            files << path;
            // Whose cloud: ~/Library/CloudStorage/<Provider>-<Account>/...
            QString real = QFileInfo(path).canonicalFilePath();   // through the links
            if (real.isEmpty())
                real = path;
            const int at = real.indexOf(QLatin1String("/CloudStorage/"));
            if (provider.isEmpty() && at >= 0)
                provider = real.mid(at + 14).section(QLatin1Char('/'), 0, 0).section(QLatin1Char('-'), 0, 0);
        }
        if (items.isEmpty())
            status->clearStatus("storage.onlineonly");
        else
            status->setStatus("storage.onlineonly", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n file(s) in cloud storage are not on this computer",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "Not loaded -- reading them waits on %1. Keep "
                                            "the folder on this computer (pin it), or download "
                                            "them now.")
                    .arg(provider.isEmpty() ? QCoreApplication::translate("AppUtil", "the cloud") : provider),
                items, files, groups);
    }
}

QHash<QString, QLCFixtureDef *> AppUtil::definitionsByName(QLCFixtureDefCache *cache)
{
    QHash<QString, QLCFixtureDef *> out;
    if (cache == NULL)
        return out;
    foreach (QLCFixtureDef *def, cache->definitions())
        if (def != NULL)
            out.insert(def->manufacturer() + QLatin1Char('\n') + def->model(), def);
    return out;
}

void AppUtil::showDefinitionSource(QTreeWidgetItem *item, int column, const QLCFixtureDef *def)
{
    if (item == NULL || def == NULL)
        return;
    item->setText(column, def->sourceDescription());
    QFont f = item->font(column);
    switch (def->source())
    {
    case QLCFixtureDef::Local:
        item->setForeground(column, QColor(70, 140, 230));
        item->setToolTip(column, QCoreApplication::translate("AppUtil",
            "Your own definition: %1").arg(def->definitionSourceFile()));
        break;
    case QLCFixtureDef::Downloadable:
        f.setItalic(true);
        item->setForeground(column, QColor(150, 150, 150));
        item->setToolTip(column, QCoreApplication::translate("AppUtil",
            "From the online library: fetched when it is used."));
        break;
    case QLCFixtureDef::Included:
    default:
        item->setForeground(column, QColor(140, 140, 140));
        item->setToolTip(column, QCoreApplication::translate("AppUtil",
            "Ships with the app. Edits are saved as a local copy."));
        break;
    }
    item->setFont(column, f);
}

QString AppUtil::nthAddress(const QString &ip, int n)
{
    const QStringList parts = ip.trimmed().split(QLatin1Char('.'));
    if (parts.size() != 4)
        return QString();
    int o[4];
    for (int i = 0; i < 4; ++i)
    {
        bool ok = false;
        o[i] = parts.at(i).toInt(&ok);
        if (!ok || o[i] < 0 || o[i] > 255)
            return QString();
    }
    const int low = o[2] * 256 + o[3] + n;
    if (n < 0 || low > 255 * 256 + 254)
        return QString();
    return QString("%1.%2.%3.%4").arg(o[0]).arg(o[1]).arg(low / 256).arg(low % 256);
}

void AppUtil::updateShowEmbeddingStatus(Doc *doc)
{
    ShowStatus *status = ShowStatus::instance();
    ShowEmbedding *e = doc != nullptr ? doc->showEmbedding() : nullptr;
    if (e == nullptr)
    {
        status->clearStatus("embedded.showonly");
        status->clearStatus("embedded.differ");
        status->clearStatus("embedded.problems");
        return;
    }

    /* Only the show has them: used from it, nothing wrong -- information,
       with a way to keep them on this computer. */
    {
        QStringList items, groups;
        QVariantList keys;
        bool allDefinitions = true, modifiers = false;
        foreach (const ShowEmbedding::Item &it, e->showOnly())
        {
            items << it.displayName();
            keys << it.key();
            groups << (it.fromShowFolder
                       ? QCoreApplication::translate("AppUtil", "In the show's folder")
                       : QCoreApplication::translate("AppUtil", "In the show file"));
            if (it.kind != ShowEmbedding::FixtureDefinition)
                allDefinitions = false;
            if (it.kind == ShowEmbedding::Modifier)
                modifiers = true;
        }
        if (items.isEmpty())
            status->clearStatus("embedded.showonly");
        else
            status->setStatus("embedded.showonly", ShowStatus::Ok,
                modifiers
                    ? QCoreApplication::translate("AppUtil", "%n item(s) came with this show", "", items.count())
                    : allDefinitions
                    ? QCoreApplication::translate("AppUtil", "%n definition(s) came with this show",
                                                  "", items.count())
                    : QCoreApplication::translate("AppUtil", "%n definition(s) and script(s) came with this show",
                                                  "", items.count()),
                QCoreApplication::translate("AppUtil", "This computer does not have them, so the "
                                            "show's own copies are used while it is open. Install "
                                            "on this computer to keep them in your library."),
                items, keys, groups);
    }

    /* Different from this computer's: the show's is in use until you choose. */
    {
        QStringList items;
        QVariantList keys;
        foreach (const ShowEmbedding::Item &it, e->differences())
        {
            items << QStringLiteral("%1 — %2").arg(it.displayName(),
                                                   e->newerText(it));
            keys << it.key();
        }
        if (items.isEmpty())
            status->clearStatus("embedded.differ");
        else
            status->setStatus("embedded.differ", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n item(s) in this show differ from this computer's",
                                            "", items.count()),
                QCoreApplication::translate("AppUtil", "The show's own copies are in use, so nothing "
                                            "changes under the rig by itself. Review… says which "
                                            "looks newer and whether this computer's would work "
                                            "in their place."),
                items, keys);
    }

    {
        const QStringList problems = e->problems();
        if (problems.isEmpty())
            status->clearStatus("embedded.problems");
        else
            status->setStatus("embedded.problems", ShowStatus::Warning,
                QCoreApplication::translate("AppUtil", "%n of the show's own copies cannot be used",
                                            "", problems.count()),
                QString(), problems);
    }
}

void AppUtil::updateDefinitionUpdatesStatus(Doc *doc)
{
    ShowStatus *status = ShowStatus::instance();
    if (doc == nullptr)
    {
        status->clearStatus("definitions.outofdate");
        return;
    }
    const FixtureDefUpdates::Scan scan = FixtureDefUpdates::scan(doc);
    QStringList items, groups;
    QVariantList files;
    bool used = false;
    foreach (const FixtureDefUpdates::Candidate &c, scan.candidates)
    {
        if (c.verdict != FixtureDefUpdates::OutOfDate)
            continue;
        used = used || c.usedByShow;
        items << QStringLiteral("%1 — %2 (%3 → %4)")
                     .arg(c.mine.manufacturer + QLatin1Char(' ') + c.mine.model,
                          QFileInfo(c.mine.path).fileName(),
                          c.mine.versionText(), c.current.versionText());
        groups << (c.usedByShow ? QCoreApplication::translate("AppUtil", "Used by this show")
                                : QCoreApplication::translate("AppUtil", "Not used by this show"));
        files << c.mine.path;
    }
    if (items.isEmpty())
        status->clearStatus("definitions.outofdate");
    else
        status->setStatus("definitions.outofdate", used ? ShowStatus::Warning : ShowStatus::Ok,
            QCoreApplication::translate("AppUtil", "%n of your fixture definition(s) are older than "
                                        "the current version", "", items.count()),
            QCoreApplication::translate("AppUtil", "A newer version of the same fixture comes with "
                                        "qlcconsole or is in your folder. Review… shows what an "
                                        "update changes; the old file is kept, and can be put back."),
            items, files, groups);
}

void AppUtil::updateLoadProblems(const QString &errorLog)
{
    ShowStatus *status = ShowStatus::instance();
    QStringList items;
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    foreach (QString line, errorLog.split(QStringLiteral("<br>"), Qt::SkipEmptyParts))
    {
        line.remove(tags);
        line = line.trimmed();
        if (!line.isEmpty() && !line.startsWith(QLatin1String("No fixture definition found")))
            items << line;
    }
    if (items.isEmpty())
        status->clearStatus("show.load");
    else
        status->setStatus("show.load", ShowStatus::Warning,
            QCoreApplication::translate("AppUtil", "%n problem(s) loading the show", "", items.count()),
            QCoreApplication::translate("AppUtil", "What the show file asked for that could not be done as it was."),
            items);
}

QString AppUtil::patchActionText(int count)
{
    return count > 1 ? QCoreApplication::translate("AppUtil", "Patch %1 Fixtures…").arg(count)
                     : QCoreApplication::translate("AppUtil", "Patch…");
}

bool AppUtil::patchAllowed(Doc *doc, const QList<quint32> &fixtureIds)
{
    if (doc == nullptr || fixtureIds.isEmpty())
        return false;
    if (doc->mode() == Doc::Design)
        return true;
    foreach (quint32 fid, fixtureIds)
    {
        Fixture *fx = doc->fixture(fid);
        if (fx != nullptr && fx->isPatched())
            return false;
    }
    return true;
}

/*********************************************************************
 * Cursors
 *********************************************************************/

Qt::CursorShape AppUtil::macSafeCursorShape(Qt::CursorShape shape, bool dragging)
{
    switch (shape)
    {
        case Qt::SizeAllCursor:
            return dragging ? Qt::ClosedHandCursor : Qt::OpenHandCursor;
        case Qt::WaitCursor:
        case Qt::BusyCursor:
            return Qt::ArrowCursor;
        default:
            return shape;
    }
}

Qt::CursorShape AppUtil::nativeCursorShape(Qt::CursorShape shape, bool dragging)
{
#if defined(Q_OS_MACOS)
    return macSafeCursorShape(shape, dragging);
#else
    Q_UNUSED(dragging)
    return shape;
#endif
}
