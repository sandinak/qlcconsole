/*
  Q Light Controller Plus
  helpshots.cpp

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
#include <QElapsedTimer>
#include <QApplication>
#include <QTreeWidgetItemIterator>
#include <QDialogButtonBox>
#include <QTreeWidget>
#include <QStatusBar>
#include <QMenu>
#include <QMenuBar>
#include <QToolButton>
#include <memory>
#include <QTabWidget>
#include <QListWidget>
#include <QCheckBox>
#include <QDockWidget>
#include <QKeyEvent>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QAction>
#include <QToolBar>
#include <QTabBar>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QAbstractTextDocumentLayout>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextBlock>
#include <QTextEdit>
#include <QLineF>
#include <QtMath>
#include <QSet>
#include <QComboBox>
#include <QDialog>
#include <QPainterPath>
#include <QPainter>
#include <QSettings>
#include <QTemporaryDir>
#include <QWidget>
#include <QTimer>
#include <QTextBrowser>
#include <QTableWidget>
#include <QDir>
#include <QLabel>
#include <QAbstractButton>
#include <QRadioButton>
#include <QAbstractSpinBox>
#include <QStyle>
#include <QToolTip>

#include "programmingmanager.h"
#include "fixturemanager.h"
#include "fixturetreewidget.h"
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "structurestudioview.h"
#include "stagepiecedialog.h"
#include "truss.h"
#include "stageplatform.h"
#include "performerfill.h"
#include "programmingoutline.h"
#include "workbench.h"
#include "showtreeview.h"
#include "effectdesigner.h"
#include "patchinventorydialog.h"
#include "patchlabelsdialog.h"
#include "patchlistdialog.h"
#include "functionstreewidget.h"
#include "scenegrouplooks.h"
#include "effectbrowser.h"
#include "lookeditor.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "connectionstree.h"
#include "liveinputspanel.h"
#include "liveinputs.h"
#include "stagebeams.h"
#include "righeads.h"
#include "stagetarget.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "monitorlayerspanel.h"
#include "hanger.h"
#include "tower.h"
#include "truss.h"
#include "focuscallsdialog.h"
#include "venuerigdialog.h"
#include "venuecorrections.h"
#include "focusreport.h"
#include "inputoutputmap.h"
#include "focuscontrolmap.h"
#include "focusmodepanel.h"
#include "refinesession.h"
#include "fixturegroup.h"
#include "refinepanel.h"
#include "focuscalls.h"
#include "gamepadrole.h"
#include "helpshots.h"
#include "powerdistribution.h"
#include "powerdistributiondialog.h"
#include "powerdistributionwidget.h"
#include "app.h"
#include "doc.h"

namespace
{
const QColor kCallout(255, 122, 0);     // reads on the dark theme and on white

void settle()
{
    // Two passes: the first lays out what the setup changed, the second
    // paints what that layout revealed (lazily built panels, scroll ranges).
    // Widgets replaced by deleteLater() go too -- an event loop would have
    // removed them, and a grab would show them next to their replacement.
    for (int i = 0; i < 2; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::sendPostedEvents(NULL, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

QWidget *named(const QObject *root, const char *name)
{
    QWidget *w = root ? root->findChild<QWidget *>(QLatin1String(name)) : NULL;
    if (w == NULL)
        fprintf(stderr, "[HELPSHOT] no control named %s\n", name);
    return w;
}

HelpShots::Callout mark(QWidget *w, int number)
{
    HelpShots::Callout c;
    c.widget = w;
    c.number = number;
    return c;
}

/** @a item's row, in @a frame's grab coordinates. */
HelpShots::Callout markRow(QTreeWidget *tree, QTreeWidgetItem *item,
                           QWidget *grab, int number)
{
    HelpShots::Callout c;
    c.number = number;
    if (tree != NULL && item != NULL && grab != NULL)
    {
        QRect r = tree->visualItemRect(item);
        r.setLeft(0);
        r.setRight(tree->viewport()->width() - 1);
        c.rect = QRect(tree->viewport()->mapTo(grab, r.topLeft()), r.size());
    }
    return c;
}

/** The part of @a w that's on show, in @a grab's coordinates: clipped by
    every parent on the way up, as a control in a scroll area or under a
    splitter can be bigger than what you see of it. Empty when hidden. */
QRect seenRect(QWidget *w, QWidget *grab)
{
    if (w == NULL || grab == NULL || !w->isVisible())
        return QRect();
    QRect r = w->rect();
    for (QWidget *c = w; c != grab; c = c->parentWidget())
    {
        if (c->parentWidget() == NULL)
            return QRect();             // not inside the grab
        r = r.translated(c->pos()).intersected(c->parentWidget()->rect());
    }
    return r;
}

/** @a w's place, taken now, in @a grab's coordinates: for a control a
    later reload may rebuild (the Plot layers row buttons), where a callout
    holding the widget would find it gone. */
HelpShots::Callout markPlace(QWidget *w, QWidget *grab, int number)
{
    HelpShots::Callout c;
    c.number = number;
    c.rect = seenRect(w, grab);
    return c;
}

const int kWidth = 1280;
const int kHeight = 780;
}

HelpShots::HelpShots(App *app, const QString &outDir, const QString &only)
    : QObject(app)
    , m_app(app)
    , m_outDir(outDir)
    , m_only(only)
    , m_failed(0)
{
}

void HelpShots::isolateSettings()
{
    if (qEnvironmentVariableIsEmpty("QLC_HELP_SHOTS"))
        return;
    // Kept for the whole run; removed with it.
    static QTemporaryDir dir;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
}

void HelpShots::runIfRequested(App *app)
{
    const QString outDir = QString::fromLocal8Bit(qgetenv("QLC_HELP_SHOTS"));
    if (outDir.isEmpty() || app == NULL)
        return;
    QDir().mkpath(outDir);

    HelpShots *hs = new HelpShots(app, outDir,
                                  QString::fromLocal8Bit(qgetenv("QLC_HELP_SHOTS_ONLY")));
    for (const Shot &s : hs->shots())
        if (hs->m_only.isEmpty() || s.name.contains(hs->m_only, Qt::CaseInsensitive))
            hs->m_queue << s;

    // The pictures are all in one theme, the one that reads best printed
    // small: Blue. (The settings are this run's own; see isolateSettings().)
    app->setTheme(App::ThemeBlue);

    // Past startup, so the window has its size and the show is in.
    QTimer::singleShot(700, hs, &HelpShots::next);
}

void HelpShots::next()
{
    if (m_queue.isEmpty())
    {
        fprintf(stderr, "[HELPSHOT] done, %d failed\n", m_failed);
        // The shots change the show (selections, opened looks); none of that
        // is the user's, so quit without the save prompt.
        m_app->doc()->resetModified();
        QCoreApplication::exit(m_failed == 0 ? 0 : 1);
        return;
    }
    const Shot shot = m_queue.takeFirst();
    take(shot);
    QTimer::singleShot(50, this, &HelpShots::next);
}

void HelpShots::take(const Shot &shot)
{
    Frame frame = shot.setup();
    settle();
    if (!frame.saved)
        save(shot.name, frame);
    if (shot.cleanup)
        shot.cleanup();
    settle();
}

bool HelpShots::save(const QString &name, const Frame &frame)
{
    if (frame.grab.isNull())
    {
        fprintf(stderr, "[HELPSHOT] %s: nothing to grab\n", qPrintable(name));
        ++m_failed;
        return false;
    }
    bool ok = true;
    for (const Callout &c : frame.callouts)
        if (c.widget.isNull() ? c.rect.isEmpty() : seenRect(c.widget, frame.grab).isEmpty())
        {
            fprintf(stderr, "[HELPSHOT] %s: callout %d has no control on show\n",
                    qPrintable(name), c.number);
            ++m_failed;
            ok = false;
        }

    QImage shot = frame.grab->grab().toImage();
    if (!frame.overlay.isNull())
    {
        const QImage over = frame.overlay->grab().toImage();
        QPainter p(&shot);
        p.drawImage(frame.overlayAt, over);
    }
    const QImage img = annotate(shot, frame);
    const QString path = m_outDir + QLatin1Char('/') + name + QStringLiteral(".png");
    if (img.save(path))
        fprintf(stderr, "[HELPSHOT] %s\n", qPrintable(path));
    else
    {
        fprintf(stderr, "[HELPSHOT] %s: can't write\n", qPrintable(path));
        ++m_failed;
        ok = false;
    }
    return ok;
}

namespace
{
/* Where @a w paints words of its own, in @a w's coordinates: a tab bar's
   tabs, an item view's filled cells (each as wide as its icon and words,
   on the side its alignment puts them), a header's sections, a text view's
   laid-out lines. Empty for anything else. */
QList<QRect> paintedText(QWidget *w)
{
    QList<QRect> out;
    if (QMenuBar *bar = qobject_cast<QMenuBar *>(w))
    {
        for (QAction *a : bar->actions())
            if (a->isVisible() && !a->text().isEmpty())
                out << bar->actionGeometry(a);
        return out;
    }
    if (QTabBar *bar = qobject_cast<QTabBar *>(w))
    {
        for (int i = 0; i < bar->count(); ++i)
            if (bar->isTabVisible(i) && !bar->tabText(i).isEmpty())
                out << bar->tabRect(i);
        return out;
    }
    if (QHeaderView *h = qobject_cast<QHeaderView *>(w))
    {
        if (h->model() == NULL)
            return out;
        const QFontMetrics fm(h->font());
        for (int s = 0; s < h->count(); ++s)
        {
            if (h->isSectionHidden(s))
                continue;
            const QString t = h->model()->headerData(s, h->orientation()).toString();
            if (t.isEmpty())
                continue;
            const int pos = h->sectionViewportPosition(s), size = h->sectionSize(s);
            QRect r = h->orientation() == Qt::Horizontal ? QRect(pos, 0, size, h->height())
                                                         : QRect(0, pos, h->width(), size);
            if (h->orientation() == Qt::Horizontal)
                r.setWidth(qMin(r.width(), fm.horizontalAdvance(t) + 10));
            out << r.translated(h->viewport()->pos());
        }
        return out;
    }
    if (QAbstractItemView *v = qobject_cast<QAbstractItemView *>(w))
    {
        QAbstractItemModel *m = v->model();
        QWidget *vp = v->viewport();
        if (m == NULL)
            return out;
        // The cells on show: whatever lies under a grid of points over the
        // viewport (rows are never under 3 px, columns never under 12).
        QSet<QModelIndex> seen;
        for (int y = 1; y < vp->height(); y += 3)
            for (int x = 1; x < vp->width(); x += 12)
            {
                const QModelIndex i = v->indexAt(QPoint(x, y));
                if (!i.isValid() || seen.contains(i))
                    continue;
                seen.insert(i);
                const QString t = m->data(i, Qt::DisplayRole).toString().section(QLatin1Char('\n'), 0, 0);
                if (t.trimmed().isEmpty())
                    continue;
                QRect r = v->visualRect(i).intersected(vp->rect());
                if (r.isEmpty())
                    continue;
                const QVariant fv = m->data(i, Qt::FontRole);
                const QFontMetrics fm(fv.isValid() ? fv.value<QFont>() : v->font());
                int width = fm.horizontalAdvance(t) + 10;
                if (m->data(i, Qt::DecorationRole).isValid())
                    width += v->iconSize().isValid() ? v->iconSize().width() + 6 : 22;
                width = qMin(width, r.width());
                const int align = m->data(i, Qt::TextAlignmentRole).toInt();
                if (align & Qt::AlignRight)
                    r.setLeft(r.right() - width + 1);
                else if (align & Qt::AlignHCenter)
                    r = QRect(r.center().x() - width / 2, r.top(), width, r.height());
                else
                    r.setWidth(width);
                out << r.translated(vp->pos());
            }
        return out;
    }
    QTextDocument *doc = NULL;
    QPoint scroll;
    QWidget *vp = NULL;
    if (QTextEdit *e = qobject_cast<QTextEdit *>(w))
    {
        doc = e->document();
        vp = e->viewport();
        scroll = QPoint(e->horizontalScrollBar()->value(), e->verticalScrollBar()->value());
    }
    if (doc == NULL || vp == NULL)
        return out;
    QAbstractTextDocumentLayout *layout = doc->documentLayout();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
    {
        if (b.text().trimmed().isEmpty() || b.layout() == NULL)
            continue;
        const QPointF origin = layout->blockBoundingRect(b).topLeft() - scroll;
        for (int l = 0; l < b.layout()->lineCount(); ++l)
        {
            const QRect r = b.layout()->lineAt(l).naturalTextRect().translated(origin).toAlignedRect();
            const QRect on = r.intersected(vp->rect());
            if (!on.isEmpty())
                out << on.translated(vp->pos());
        }
    }
    return out;
}

/* The text on show in @a grab, each with where it sits (grab coordinates),
   for keeping callout numbers off it: a label's own text (one line: just
   the words; wrapped or rich: the whole label), a button, a field. */
QList<QPair<QRect, QWidget *>> textOnShow(QWidget *grab)
{
    QList<QPair<QRect, QWidget *>> out;
    if (grab == NULL)
        return out;
    for (QWidget *w : grab->findChildren<QWidget *>())
    {
        QRect r;
        if (QLabel *l = qobject_cast<QLabel *>(w))
        {
            if (l->text().trimmed().isEmpty())
                continue;
            const bool plain = l->textFormat() == Qt::PlainText
                               || (l->textFormat() == Qt::AutoText && !Qt::mightBeRichText(l->text()));
            r = l->contentsRect();
            if (plain && !l->wordWrap())
                r = l->style()->itemTextRect(l->fontMetrics(), r, int(l->alignment()), l->isEnabled(), l->text());
            else
            {
                // Wrapped or rich: as wide and tall as its laid-out words.
                QTextDocument doc;
                doc.setDefaultFont(l->font());
                doc.setDocumentMargin(0);
                if (plain)
                    doc.setPlainText(l->text());
                else
                    doc.setHtml(l->text());
                if (l->wordWrap())
                    doc.setTextWidth(r.width());
                const QSize size(qMin(r.width(), qCeil(doc.idealWidth()) + 2),
                                 qMin(r.height(), qCeil(doc.size().height()) + 2));
                r = QStyle::alignedRect(l->layoutDirection(), l->alignment(), size, r);
            }
        }
        else if (QLineEdit *e = qobject_cast<QLineEdit *>(w))
        {
            // A field's words (or its grey hint) from its left; its empty end holds none.
            if (qobject_cast<QAbstractSpinBox *>(w->parentWidget()) != NULL
                || qobject_cast<QComboBox *>(w->parentWidget()) != NULL)
                continue;
            r = w->rect();
            const QString t = e->text().isEmpty() ? e->placeholderText() : e->displayText();
            if (t.isEmpty())
                continue;
            const int width = qMin(r.width(), e->fontMetrics().horizontalAdvance(t) + 16);
            if (e->alignment() & Qt::AlignRight)
                r.setLeft(r.right() - width + 1);
            else if (e->alignment() & Qt::AlignHCenter)
                r = QRect(r.center().x() - width / 2, r.top(), width, r.height());
            else
                r.setWidth(width);
        }
        else if (qobject_cast<QAbstractButton *>(w) != NULL || qobject_cast<QComboBox *>(w) != NULL
                 || qobject_cast<QAbstractSpinBox *>(w) != NULL)
        {
            // A spin box's own line edit is its text too: the box covers it.
            if (qobject_cast<QAbstractSpinBox *>(w->parentWidget()) != NULL
                || qobject_cast<QComboBox *>(w->parentWidget()) != NULL)
                continue;
            r = w->rect();
            // A tick box's words end where its text does, not at its column's edge.
            if (qobject_cast<QCheckBox *>(w) != NULL || qobject_cast<QRadioButton *>(w) != NULL)
                r.setWidth(qMin(r.width(), w->sizeHint().width()));
            /* A push or tool button's words (and icon) sit in its middle; its
               plain edges hold none, so a number may touch them (lesson 1.1's
               + Cue: the Flash button under it, its word well to the right). */
            else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
            {
                QToolButton *tb = qobject_cast<QToolButton *>(w);
                // Words alone (no icon, whatever the style: the Run tab's GO) or beside one.
                const bool beside = tb == NULL || b->icon().isNull()
                                    || tb->toolButtonStyle() == Qt::ToolButtonTextOnly
                                    || tb->toolButtonStyle() == Qt::ToolButtonTextBesideIcon;
                if (!b->text().isEmpty() && beside)
                {
                    const QFontMetrics fm(b->font());
                    int width = fm.horizontalAdvance(QString(b->text()).remove(QLatin1Char('&'))) + 8;
                    if (!b->icon().isNull() && (tb == NULL || tb->toolButtonStyle() != Qt::ToolButtonTextOnly))
                        width += b->iconSize().width() + 4;
                    // A menu button's arrow is on its right: keep it in.
                    if (tb != NULL && (tb->menu() != NULL || tb->popupMode() == QToolButton::MenuButtonPopup))
                        width += 14;
                    const int height = qMax(fm.height(), b->icon().isNull() ? 0 : b->iconSize().height()) + 2;
                    if (width < r.width() || height < r.height())
                    {
                        QRect t(0, 0, qMin(width, r.width()), qMin(height, r.height()));
                        t.moveCenter(r.center());
                        r = t;
                    }
                }
            }
        }
        else
        {
            // Words a widget paints itself: tabs, list and table rows, a
            // rich-text view's lines (lesson pictures 2026-12-12: numbers sat
            // on "Virtual Console", "FIX-18", a tracking sheet's last row).
            const QRect seen = seenRect(w, grab);
            if (seen.isEmpty())
                continue;
            for (const QRect &t : paintedText(w))
            {
                const QRect at = QRect(w->mapTo(grab, t.topLeft()), t.size()).intersected(seen);
                if (!at.isEmpty())
                    out << qMakePair(at, w);
            }
            continue;
        }
        const QRect seen = seenRect(w, grab);
        if (seen.isEmpty())
            continue;
        r = QRect(w->mapTo(grab, r.topLeft()), r.size()).intersected(seen);
        if (!r.isEmpty())
            out << qMakePair(r, w);
    }
    return out;
}

QString textOf(QWidget *w)
{
    if (QLabel *l = qobject_cast<QLabel *>(w))
        return l->text();
    if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
        return b->text();
    if (QComboBox *c = qobject_cast<QComboBox *>(w))
        return c->currentText();
    if (QLineEdit *e = qobject_cast<QLineEdit *>(w))
        return e->text();
    if (QAbstractSpinBox *b = qobject_cast<QAbstractSpinBox *>(w))
        return b->text();
    return QString();
}
}

QImage HelpShots::annotate(const QImage &image, const Frame &frame, QStringList *covers)
{
    const qreal dpr = image.devicePixelRatio();
    const QMargins pad = frame.pad;

    // The grab, on a page wide enough for the padding, in the window colour.
    QImage out(QSize(image.width() + (pad.left() + pad.right()) * dpr,
                     image.height() + (pad.top() + pad.bottom()) * dpr),
               QImage::Format_ARGB32_Premultiplied);
    out.setDevicePixelRatio(dpr);
    out.fill(QApplication::palette().color(QPalette::Window));

    QPainter p(&out);
    p.drawImage(QPoint(pad.left(), pad.top()), image);
    p.setRenderHint(QPainter::Antialiasing);

    // Bigger marks on a bigger picture: the help shrinks a whole window to
    // fit its page, and the numbers must still read there.
    const QRect page(QPoint(0, 0), out.size() / dpr);
    const qreal scale = qBound(1.0, page.width() / 900.0, 1.6);
    // The numbers stay in what is kept: a cropped picture's crop.
    const QRect bounds = frame.crop.isEmpty() ? page
                                              : frame.crop.translated(pad.left(), pad.top()).intersected(page);
    const int badge = qRound(22 * scale);
    QFont f = QApplication::font();
    f.setBold(true);
    f.setPixelSize(qRound(14 * scale));
    p.setFont(f);

    const QList<QPair<QRect, QWidget *>> text = textOnShow(frame.grab.data());

    /* Every callout's box first: a number keeps off the others' outlines
       and is never nearer another box than its own. */
    const int n = frame.callouts.size();
    QList<QRect> raw, boxes;
    for (const Callout &c : frame.callouts)
    {
        QRect r = c.rect;
        if (!c.widget.isNull() && !frame.grab.isNull())
            r = seenRect(c.widget, frame.grab);
        if (!r.isEmpty())
            r.translate(pad.left(), pad.top());
        raw << r;
        boxes << (r.isEmpty() ? QRect() : r.adjusted(-3, -3, 3, 3).intersected(bounds.adjusted(1, 1, -1, -1)));
    }
    /* Two boxes that meet only by their margins (two rows one under the
       other: lesson 2.6's hits) each draw back to their own control, so
       they read as two outlines, not one box with two numbers. */
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
        {
            if (i == j || boxes[i].isEmpty() || boxes[j].isEmpty() || raw[i].intersects(raw[j])
                || !boxes[i].intersects(boxes[j]))
                continue;
            if (raw[i].bottom() < raw[j].top())
            {
                const int gap = raw[j].top() - raw[i].bottom();
                boxes[i].setBottom(qMin(boxes[i].bottom(), raw[i].bottom() + gap / 2 - 2));
                boxes[j].setTop(qMax(boxes[j].top(), raw[j].top() - gap / 2 + 2));
            }
            else if (raw[i].right() < raw[j].left())
            {
                const int gap = raw[j].left() - raw[i].right();
                boxes[i].setRight(qMin(boxes[i].right(), raw[i].right() + gap / 2 - 2));
                boxes[j].setLeft(qMax(boxes[j].left(), raw[j].left() - gap / 2 + 2));
            }
        }

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(kCallout, 2.5 * scale));
    for (const QRect &r : boxes)
        if (!r.isEmpty())
            p.drawRoundedRect(QRectF(r), 5, 5);

    // A line from (a number) to (a box) crosses @a o.
    auto crosses = [](const QLineF &l, const QRectF &o) {
        if (o.contains(l.p1()) || o.contains(l.p2()))
            return true;
        const QLineF edges[] = { QLineF(o.topLeft(), o.topRight()), QLineF(o.topRight(), o.bottomRight()),
                                 QLineF(o.bottomRight(), o.bottomLeft()), QLineF(o.bottomLeft(), o.topLeft()) };
        for (const QLineF &e : edges)
            if (l.intersects(e, NULL) == QLineF::BoundedIntersection)
                return true;
        return false;
    };
    auto distance = [](const QPoint &pt, const QRect &o) {
        const int dx = qMax(0, qMax(o.left() - pt.x(), pt.x() - o.right()));
        const int dy = qMax(0, qMax(o.top() - pt.y(), pt.y() - o.bottom()));
        return qSqrt(qreal(dx) * dx + qreal(dy) * dy);
    };

    QList<QRect> taken;
    QList<QLineF> leaders;
    for (int ci = 0; ci < n; ++ci)
    {
        const Callout &c = frame.callouts.at(ci);
        const QRect r = boxes.at(ci);
        if (r.isEmpty())
            continue;

        /* Where the number goes: on a big control, its top-left corner; on a
           short one, outside it so it hides none of its text: to its left, or
           where the shot asks (above, right); at its corner when there's no
           room to its left. Wherever that is, it never sits on other text on
           show (a form's label beside the control: lesson 1.4's "Next cue
           plays on"; a tab's name, a list's row, a sheet's line), on another
           number or another callout's outline, nor nearer another box than
           its own; a line to it crosses no text, number or other box. The
           next free place round the control is taken, and with none free
           @a covers says so. */
        /* The places round the control, by number: 0 its top-left corner,
           1 above, 2 left, 3 right, then below, and above / below at its
           left and right ends. A number beside the box touches its outline. */
        enum { AtCorner, AtAbove, AtLeft, AtRight, AtBelow, AtAboveLeft, AtBelowLeft, AtAboveRight,
               AtBelowRight, InTopLeft, InTopRight, InBottomLeft, InBottomRight, InRightEnd, InLeftEnd };
        auto placed = [&](int at) {
            QRect b(0, 0, badge, badge);
            const int above = r.top() - badge / 2 + 1, below = r.bottom() + badge / 2 - 1;
            const int left = r.left() + badge / 2, right = r.right() - badge / 2;
            switch (at)
            {
                case AtAbove: b.moveCenter(QPoint(r.center().x(), above)); break;
                case AtLeft: b.moveCenter(QPoint(r.left() - badge / 2 + 1, r.center().y())); break;
                case AtRight: b.moveCenter(QPoint(r.right() + badge / 2 - 1, r.center().y())); break;
                case AtBelow: b.moveCenter(QPoint(r.center().x(), below)); break;
                case AtAboveLeft: b.moveCenter(QPoint(left, above)); break;
                case AtBelowLeft: b.moveCenter(QPoint(left, below)); break;
                case AtAboveRight: b.moveCenter(QPoint(right, above)); break;
                case AtBelowRight: b.moveCenter(QPoint(right, below)); break;
                // Inside the box: a big control's empty corner, a field's empty end.
                case InTopLeft: b.moveCenter(r.topLeft() + QPoint(badge / 2 + 4, badge / 2 + 4)); break;
                case InTopRight: b.moveCenter(r.topRight() + QPoint(-badge / 2 - 4, badge / 2 + 4)); break;
                case InBottomLeft: b.moveCenter(r.bottomLeft() + QPoint(badge / 2 + 4, -badge / 2 - 4)); break;
                case InBottomRight: b.moveCenter(r.bottomRight() + QPoint(-badge / 2 - 4, -badge / 2 - 4)); break;
                case InRightEnd: b.moveCenter(QPoint(r.right() - badge / 2 - 4, r.center().y())); break;
                case InLeftEnd: b.moveCenter(QPoint(r.left() + badge / 2 + 4, r.center().y())); break;
                default: b.moveCenter(r.topLeft()); break;
            }
            b.moveLeft(qBound(bounds.left() + 1, b.left(), bounds.right() - badge - 1));
            b.moveTop(qBound(bounds.top() + 1, b.top(), bounds.bottom() - badge - 1));
            return b;
        };
        int first;
        if (c.place == Above)
            first = AtAbove;
        else if (c.place == Left)
            first = AtLeft;
        else if (c.place == Below)
            first = AtBelow;
        else if (r.height() >= 3 * badge || c.place == Corner)
            first = AtCorner;
        else if (c.place == Right)
            first = AtRight;
        else if (r.left() - badge - 3 >= bounds.left())
            first = AtLeft;
        else
            first = AtCorner;
        QWidget *target = c.widget.data();
        const bool tall = r.height() >= 3 * badge;
        // A number set away from its control has a line to the box.
        const QRect closeBy = r.adjusted(-badge, -badge, badge, badge);
        auto leaderOf = [&](const QRect &b) {
            const QPointF from = b.center();
            const QPointF to(qBound(r.left(), b.center().x(), r.right()), qBound(r.top(), b.center().y(), r.bottom()));
            return QLineF(from, to);
        };
        // @a inside: a place in the box, where its own words are in the way too.
        auto clash = [&](const QRect &b, bool inside = false) -> QString {
            for (const QRect &o : taken)
                if (o.intersects(b))
                    return QStringLiteral("another callout's number");
            const bool away = !closeBy.contains(b.center());
            for (int j = 0; j < n; ++j)
            {
                const QRect &o = boxes.at(j);
                if (j == ci || o.isEmpty())
                    continue;
                /* The number is round: it is in another box's way when its
                   circle (less a 2 px graze) reaches that box, so two
                   numbers beside stacked fields both fit (lesson 1.4's
                   Fade in and Fade out). */
                const QPoint at = b.center();
                const qreal reach = badge / 2.0 - 2;
                if (o.contains(r))
                {
                    // Our control is inside that box: keep off its outline only.
                    const qreal toEdge = o.contains(at) ? qMin(qMin(at.x() - o.left(), o.right() - at.x()),
                                                              qMin(at.y() - o.top(), o.bottom() - at.y()))
                                                        : -distance(at, o);
                    if (qAbs(toEdge) < reach)
                        return QStringLiteral("callout %1's outline").arg(frame.callouts.at(j).number);
                    continue;
                }
                if (distance(at, o) < reach)
                    return QStringLiteral("callout %1's box").arg(frame.callouts.at(j).number);
                if (!away && distance(b.center(), o) <= distance(b.center(), r))
                    return QStringLiteral("nearer callout %1's box").arg(frame.callouts.at(j).number);
            }
            for (const QPair<QRect, QWidget *> &t : text)
            {
                // The control's own words (a callout round a row of
                // buttons holds them) are what it marks, not in the way.
                /* Only a big control's, whose number sits at its corner: a
                   short one's number goes beside it, never on its words. */
                const QRect at = t.first.translated(pad.left(), pad.top());
                if (!inside && tall && r.contains(at))
                    continue;
                if (!inside && tall && target != NULL && (t.second == target || target->isAncestorOf(t.second)
                                               || t.second->isAncestorOf(target)))
                    continue;
                if (at.intersects(b))
                    return QStringLiteral("\"%1\"").arg(textOf(t.second).left(40));
            }
            if (away)
            {
                // The line from the number's edge to the box.
                QLineF l = leaderOf(b);
                if (l.length() > badge / 2.0)
                    l.setP1(l.pointAt((badge / 2.0 + 1) / l.length()));
                const QLineF inner(l.p1(), l.pointAt(qMax(0.0, 1.0 - 3.0 / qMax(1.0, l.length()))));
                for (const QRect &o : taken)
                    if (crosses(inner, o))
                        return QStringLiteral("its line crosses another number");
                for (int j = 0; j < n; ++j)
                    if (j != ci && !boxes.at(j).isEmpty() && !boxes.at(j).contains(r)
                        && crosses(inner, boxes.at(j)))
                        return QStringLiteral("its line crosses callout %1").arg(frame.callouts.at(j).number);
                for (const QPair<QRect, QWidget *> &t : text)
                {
                    const QRect at = t.first.translated(pad.left(), pad.top());
                    if (r.contains(at))
                        continue;
                    if (crosses(inner, at))
                        return QStringLiteral("its line crosses \"%1\"").arg(textOf(t.second).left(40));
                }
            }
            return QString();
        };
        QRect b = placed(first);
        const QString firstClash = clash(b);
        if (!firstClash.isEmpty())
        {
            bool found = false;
            /* A big control: its own empty corners before places outside it
               (lesson 1.5's GO: the message line's box right above it). A
               short one: round it, then its own empty ends (a field). */
            QList<int> order;
            if (tall)
                order << InTopLeft << InTopRight << InBottomLeft << InBottomRight;
            order << AtRight << AtAbove << AtLeft << AtBelow << AtAboveLeft << AtBelowLeft << AtAboveRight
                  << AtBelowRight << AtCorner;
            if (!tall && r.width() > 4 * badge)
                order << InRightEnd << InLeftEnd;
            for (int at : order)
            {
                const QRect alt = placed(at);
                if (at != first && clash(alt, at >= InTopLeft).isEmpty())
                {
                    b = alt;
                    found = true;
                    break;
                }
            }
            /* None of those is free (a tight form: a label left, a button
               right, rows above and below): the nearest free place on rings
               further out round the control, then inside its own box along
               its edge (a field's empty end), nearest the first choice. */
            if (!found)
            {
                const QPoint want = placed(first).center();
                const int step = qMax(4, badge / 3);
                QRect best;
                qint64 bestD = -1;
                auto consider = [&](const QPoint &centre) {
                    QRect alt(0, 0, badge, badge);
                    alt.moveCenter(centre);
                    if (!bounds.adjusted(1, 1, -1, -1).contains(alt))
                        return;
                    const QPoint d = centre - want;
                    const qint64 dd = qint64(d.x()) * d.x() + qint64(d.y()) * d.y();
                    if (bestD >= 0 && dd >= bestD)
                        return;
                    if (!clash(alt, r.adjusted(4, 4, -4, -4).contains(centre)).isEmpty())
                        return;
                    best = alt;
                    bestD = dd;
                };
                auto ring = [&](const QRect &o) {
                    for (int x = o.left(); x <= o.right(); x += step)
                    {
                        consider(QPoint(x, o.top()));
                        consider(QPoint(x, o.bottom()));
                    }
                    for (int y = o.top(); y <= o.bottom(); y += step)
                    {
                        consider(QPoint(o.left(), y));
                        consider(QPoint(o.right(), y));
                    }
                };
                for (int k = 0; k < 12 && bestD < 0; ++k)
                {
                    const int out = badge / 2 + k * badge / 2;
                    ring(r.adjusted(-out, -out, out, out));
                }
                if (bestD < 0 && r.width() > badge + 6 && r.height() > badge + 6)
                    ring(r.adjusted(badge / 2 + 3, badge / 2 + 3, -badge / 2 - 3, -badge / 2 - 3));
                if (bestD >= 0)
                {
                    b = best;
                    found = true;
                }
            }
            if (!found && covers != NULL)
            {
                QStringList why;
                for (int at : { AtCorner, AtAbove, AtLeft, AtRight, AtBelow })
                    why << QString::number(at) + QLatin1Char(':') + clash(placed(at));
                *covers << QStringLiteral("callout %1's number covers %2 (places %3)")
                               .arg(c.number).arg(firstClash, why.join(QLatin1Char(' ')));
            }
        }
        taken << b;
        if (!closeBy.contains(b.center()))
            leaders << leaderOf(b);
    }

    // The lines under the numbers, the numbers on top of everything.
    p.setPen(QPen(kCallout, 2 * scale));
    for (const QLineF &l : leaders)
        p.drawLine(l);
    for (int k = 0, ci = 0; ci < n; ++ci)
    {
        if (boxes.at(ci).isEmpty())
            continue;
        const QRect b = taken.at(k++);
        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(kCallout);
        p.drawEllipse(b);
        p.setPen(Qt::white);
        p.drawText(b, Qt::AlignCenter, QString::number(frame.callouts.at(ci).number));
    }
    p.end();

    if (!frame.crop.isEmpty())
    {
        const QRect crop = frame.crop.translated(pad.left(), pad.top());
        QImage cropped = out.copy(QRect(crop.topLeft() * dpr, crop.size() * dpr)
                                  .intersected(out.rect()));
        cropped.setDevicePixelRatio(dpr);
        return cropped;
    }
    return out;
}

QList<HelpShots::Shot> HelpShots::shots()
{
    App *app = m_app;
    Doc *doc = app->doc();
    ProgrammingManager *pm = app->findChild<ProgrammingManager *>();

    auto function = [doc](const QString &name) -> Function * {
        for (Function *f : doc->functions())
            if (f != NULL && f->name().contains(name, Qt::CaseInsensitive))
                return f;
        fprintf(stderr, "[HELPSHOT] no function %s\n", qPrintable(name));
        return NULL;
    };
    auto palette = [doc](const QString &name) -> QLCPalette * {
        for (QLCPalette *p : doc->palettes())
            if (p != NULL && p->name() == name)
                return p;
        fprintf(stderr, "[HELPSHOT] no palette %s\n", qPrintable(name));
        return NULL;
    };
    // The main window at the size every picture of it is taken at.
    auto window = [app]() {
        app->showNormal();
        app->resize(kWidth, kHeight);
    };
    // Brings forward the tab that holds @a w.
    auto showTab = [app](QWidget *w) {
        while (w != NULL && app->m_tab->indexOf(w) < 0)
            w = w->parentWidget();
        if (w != NULL)
            app->m_tab->setCurrentWidget(w);
        settle();
    };
    // The look editor has the page's whole height now: nothing to size.
    auto editorHeight = [](int) { settle(); };
    // Loads a scene in the Build tab's Workbench (Scenes section, selected
    // in the navigator), and selects the look whose row contains @a look
    // (the scene's own row when empty).
    auto openScene = [pm, function, showTab](const QString &scene, const QString &look) {
        if (pm == NULL)
            return;
        showTab(pm);
        pm->setSection(ProgrammingManager::ScenesSection);
        // A narrow navigator: the Workbench wants the width.
        if (QSplitter *split = qobject_cast<QSplitter *>(named(pm, "programmingSplitter")))
            split->setSizes(QList<int>() << 330 << split->width() - 330);
        Function *f = function(scene);
        if (f == NULL)
            return;
        pm->m_outline->rebuild();
        pm->m_workbench->clear();       // build it afresh
        pm->showFunction(f->id());
        settle();
        if (look.isEmpty())
            return;
        ProgrammingOutline *rows = pm->m_workbench->rows();
        QTreeWidgetItem *sceneRow = rows->sceneItem(f->id());
        if (sceneRow == NULL)
            return;
        sceneRow->setExpanded(true);
        QTreeWidgetItem *hit = NULL;
        for (QTreeWidgetItemIterator it(sceneRow); *it != NULL && hit == NULL; ++it)
            if ((*it)->text(0).contains(look, Qt::CaseInsensitive)
                && (*it)->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::PaletteRow)
                hit = *it;
        if (hit != NULL)
            rows->selectRow(ProgrammingOutline::rowOf(hit));
        else
            fprintf(stderr, "[HELPSHOT] no look %s\n", qPrintable(look));
        settle();
    };

    QList<Shot> list;

    // Getting started: the whole window, what's where.
    list << Shot{ QStringLiteral("getting-started-main-window"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());
        Frame f;
        f.grab = app;
        // The top bar: the tab's tools, then the show controls.
        f.callouts << mark(app->m_toolbar, 1)
                   << mark(app->m_tab->currentWidget(), 2)
                   << mark(app->m_tab->tabBar(), 3)
                   << mark(app->statusBar(), 4);
        return f;
    }, nullptr };

    // The Classic QLC+ view: QLC+'s tabs and toolbars, the same show.
    list << Shot{ QStringLiteral("views-classic"), [=]() {
        window();
        app->setWorkspaceView(App::ClassicView, false);
        settle();
        Frame f;
        f.grab = app;
        // QLC+'s main toolbar, the tab's own row of buttons, QLC+'s tabs, the footer.
        f.callouts << mark(app->m_classicToolbar, 1)
                   << mark(app->m_toolbar, 2)
                   << mark(app->m_tab->tabBar(), 3)
                   << mark(app->statusBar(), 4);
        return f;
    }, [=]() {
        app->setWorkspaceView(App::ConsoleView, false);
        settle();
    } };

    // Build: the section switch, the navigator, the Workbench and its editor pane.
    list << Shot{ QStringLiteral("build-tab-layout"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QStringLiteral("White"));
        editorHeight(250);
        Frame f;
        f.grab = app;
        f.callouts << mark(named(pm, "buildSection2"), 1)
                   << mark(named(pm, "programmingOutline"), 2)
                   << mark(named(pm, "workbenchHeader"), 3)
                   << mark(named(pm, "workbenchRows"), 4)
                   << mark(named(pm, "workbenchAddBar"), 5)
                   << mark(named(pm, "lookEditor"), 6)
                   << mark(named(pm, "programmingFixturesGroups"), 7);
        return f;
    }, nullptr };

    // The look editor on an Effect look: what's picked, its Spread, its master.
    list << Shot{ QStringLiteral("programming-tab-look-editor-effect"), [=]() {
        window();
        // Wider than the other pictures: the effect's rows want the room, and
        // at 1280 its Spread row and labels were cut off at the pane's edges.
        app->resize(kWidth + 500, kHeight);
        openScene(QStringLiteral("05 Stage Shape"), QStringLiteral("Line"));
        editorHeight(600);
        // The Shape tab: Spread is there; Speed, Runs and the end are on Timing.
        if (QTabWidget *tabs = pm ? pm->findChild<QTabWidget *>(QStringLiteral("effectTabs")) : NULL)
            tabs->setCurrentIndex(0);
        QWidget *spread = named(pm, "effectSpread");
        for (QWidget *w = spread; w != NULL; w = w->parentWidget())
            if (QScrollArea *sa = qobject_cast<QScrollArea *>(w))
            {
                sa->ensureWidgetVisible(spread, 0, 8);
                sa->horizontalScrollBar()->setValue(0);   // its labels, on the left
                break;
            }
        Frame f;
        f.grab = named(pm, "lookEditor");
        f.callouts << mark(named(pm, "effectChange"), 1)
                   << mark(named(pm, "effectSpread"), 2);
        if (QTabWidget *tabs = pm ? pm->findChild<QTabWidget *>(QStringLiteral("effectTabs")) : NULL)
        {
            Callout timing = mark(tabs->tabBar(), 3);
            timing.place = Right;
            f.callouts << timing;
        }
        return f;
    }, nullptr };

    // The effect browser, opened from that look.
    list << Shot{ QStringLiteral("programming-tab-effect-browser"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QStringLiteral("Line"));
        LookEditor *le = pm ? pm->m_workbench->lookEditor() : NULL;
        Frame f;
        if (le == NULL)
            return f;
        le->openEffectPicker();
        settle();
        QWidget *dlg = named(le, "effectPicker");
        if (dlg == NULL)
            return f;
        dlg->resize(900, 600);
        f.grab = dlg;
        f.pad = QMargins(30, 0, 0, 0);      // numbers left of the search and tabs
        if (EffectBrowser *eb = dlg->findChild<EffectBrowser *>())
        {
            Callout list = mark(eb->list(), 3);
            list.place = Left;      // its corner is under the tabs' number
            f.callouts << mark(eb->search(), 1) << mark(eb->tabs(), 2) << list;
        }
        f.callouts << mark(named(dlg, "effectPickerInfo"), 4)
                   << mark(named(dlg, "effectPickerDone"), 5);
        return f;
    }, [=]() {
        if (pm != NULL && pm->m_workbench->lookEditor() != NULL)
            pm->m_workbench->lookEditor()->closeEffectPicker(false);
    } };

    // The footer, on its own.
    list << Shot{ QStringLiteral("footer"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());
        Frame f;
        f.grab = app->statusBar();
        f.pad = QMargins(4, 30, 4, 4);      // the numbers go above the chips
        int n = 0;
        for (const char *name : { "footerReadiness", "footerGrandMaster",
                                  "speedMastersFooter", "footerStandby", "footerMode" })
        {
            Callout c = mark(named(app, name), ++n);
            c.place = Above;
            f.callouts << c;
        }
        return f;
    }, nullptr };

    // Connections, by universe: the patch's columns, the first universe's
    // settings beside them and its output on the right.
    list << Shot{ QStringLiteral("connections-by-universe"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());   // something to send
        Frame f;
        QCheckBox *byUni = qobject_cast<QCheckBox *>(named(app, "connectionsByUniverse"));
        QTreeWidget *tree = qobject_cast<QTreeWidget *>(named(app, "connectionsTree"));
        if (byUni == NULL || tree == NULL)
            return f;
        showTab(tree);
        byUni->setChecked(true);
        settle();
        if (tree->topLevelItemCount() > 0)
        {
            tree->setCurrentItem(tree->topLevelItem(0));
            tree->topLevelItem(0)->setSelected(true);
        }
        f.grab = app;
        Callout by = mark(byUni, 1);
        by.place = Corner;          // to its right is the next tick box
        settle();
        f.callouts << by
                   << mark(tree, 2)
                   << mark(named(app, "connectionPane"), 3)
                   << mark(named(app, "connectionsOutput"), 4);
        Callout cols = mark(named(app, "connectionsColumns"), 5);
        cols.place = Corner;
        f.callouts << cols;
        return f;
    }, nullptr };

    // The Patch dialog, proposing addresses for every fixture in the show.
    list << Shot{ QStringLiteral("patch-dialog"), [=]() {
        window();
        QList<quint32> ids;
        for (Fixture *fx : doc->fixtures())
            ids << fx->id();
        PatchInventoryDialog *dlg = new PatchInventoryDialog(doc, ids, app);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->setObjectName(QStringLiteral("helpShotPatch"));
        dlg->resize(1100, 680);
        dlg->show();
        Frame f;
        f.grab = dlg;
        f.pad = QMargins(30, 0, 0, 0);
        for (const char *name : { "placeHow", "addressOrder" })
        {
            Callout c = mark(named(dlg, name), f.callouts.size() + 1);
            c.place = Above;        // their labels are on their left
            f.callouts << c;
        }
        f.callouts << mark(named(dlg, "patchTable"), 3)
                   << mark(named(dlg, "patchSummary"), 4)
                   << mark(named(dlg, "patchApply"), 5);
        return f;
    }, [=]() {
        if (QWidget *dlg = app->findChild<QWidget *>(QStringLiteral("helpShotPatch")))
            dlg->close();
    } };

    // The patch list, grouped by where the fixtures hang, a row selected.
    list << Shot{ QStringLiteral("patch-list"), [=]() {
        window();
        PatchListDialog *dlg = new PatchListDialog(doc, app);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->setObjectName(QStringLiteral("helpShotPatchList"));
        dlg->setGroupBy(PatchList::ByLocation);
        dlg->resize(1100, 620);
        dlg->show();
        QTreeWidget *tree = dlg->tree();
        QTreeWidgetItemIterator it(tree);
        while (*it)
        {
            if ((*it)->data(0, Qt::UserRole).toInt() >= 0)
            {
                (*it)->setSelected(true);
                break;
            }
            ++it;
        }
        Frame f;
        f.grab = dlg;
        f.pad = QMargins(30, 0, 0, 0);
        for (const char *name : { "patchListGroupBy", "patchListShow", "patchListOwner" })
        {
            Callout c = mark(named(dlg, name), f.callouts.size() + 1);
            c.place = Corner;       // their labels are on their left
            f.callouts << c;
        }
        f.callouts << mark(tree, 4);
        for (const char *name : { "patchListXlsx", "patchListLabels" })
        {
            Callout c = mark(named(dlg, name), f.callouts.size() + 1);
            c.place = Corner;       // the next button is close by
            f.callouts << c;
        }
        return f;
    }, [=]() {
        if (QWidget *dlg = app->findChild<QWidget *>(QStringLiteral("helpShotPatchList")))
            dlg->close();
    } };

    // Fixture labels: 24 mm tape, the default template, the preview.
    list << Shot{ QStringLiteral("patch-labels"), [=]() {
        window();
        const PatchList pl = PatchList::build(doc);
        QList<PatchList::Row> rows = pl.arranged(PatchList::ByLocation);
        PatchLabelsDialog *dlg = new PatchLabelsDialog(rows, QList<PatchList::Row>(),
                                                       QStringLiteral("Fixture labels"),
                                                       QStringLiteral("labels.pdf"), app);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->setObjectName(QStringLiteral("helpShotPatchLabels"));
        dlg->setMultiUniverse(pl.multiUniverse());
        dlg->setSheetKey(QStringLiteral("tape"));
        dlg->setTapeWidth(24);
        dlg->setLabelTemplate(PatchLabels::defaultTemplate());
        dlg->setCutGap(4);
        dlg->resize(560, dlg->sizeHint().height());
        dlg->show();
        Frame f;
        f.grab = dlg;
        f.pad = QMargins(30, 0, 0, 0);
        for (const char *name : { "labelSheet", "labelTape", "labelTemplate", "labelCutGap",
                                  "labelPreview", "printLabels" })
        {
            Callout c = mark(named(dlg, name), f.callouts.size() + 1);
            c.place = Corner;       // the rows are close together
            f.callouts << c;
        }
        return f;
    }, [=]() {
        if (QWidget *dlg = app->findChild<QWidget *>(QStringLiteral("helpShotPatchLabels")))
            dlg->close();
    } };

    // The Fixtures tab: its group folders open, @a group selected (its
    // head-layout grid on the right), or nothing selected when empty.
    auto fixturesTab = [=](const QString &group) -> FixtureManager * {
        FixtureManager *fm = app->findChild<FixtureManager *>();
        if (fm == NULL)
        {
            fprintf(stderr, "[HELPSHOT] no Fixtures tab\n");
            return NULL;
        }
        showTab(fm);
        QTreeWidget *tree = fm->m_fixtures_tree;
        tree->clearSelection();
        QTreeWidgetItem *hit = NULL;
        for (QTreeWidgetItemIterator it(tree); *it != NULL; ++it)
            if ((*it)->data(0, PROP_GROUP).isValid())
            {
                for (QTreeWidgetItem *up = (*it)->parent(); up != NULL; up = up->parent())
                    up->setExpanded(true);
                if (!group.isEmpty() && (*it)->text(0) == group)
                    hit = *it;
            }
        if (hit != NULL)
            tree->setCurrentItem(hit);
        else if (!group.isEmpty())
            fprintf(stderr, "[HELPSHOT] no group %s\n", qPrintable(group));
        fm->slotSelectionChanged();
        settle();
        return fm;
    };
    // The Lighting Studio tab in @a pov, its Plot layers panel open.
    auto studio = [=](MonitorGraphicsView::ViewPOV pov) -> Monitor * {
        Monitor *mon = Monitor::instance();
        if (mon == NULL || mon->m_povCombo == NULL)
        {
            fprintf(stderr, "[HELPSHOT] no Lighting Studio\n");
            return NULL;
        }
        showTab(mon);
        if (mon->m_layersAction != NULL)
            mon->m_layersAction->setChecked(true);
        const int idx = mon->m_povCombo->findData(int(pov));
        if (idx >= 0)
            mon->m_povCombo->setCurrentIndex(idx);
        mon->slotPOVChanged(mon->m_povCombo->currentIndex());
        settle();
        return mon;
    };

    // The Fixtures tab: the group folders.
    list << Shot{ QStringLiteral("fixture-manager-groups"), [=]() {
        window();
        Frame f;
        if (fixturesTab(QString()) != NULL)
            f.grab = app;
        return f;
    }, nullptr };

    // A group selected: its head-layout grid.
    list << Shot{ QStringLiteral("fixture-manager-grid-editor"), [=]() {
        window();
        Frame f;
        if (fixturesTab(QStringLiteral("Pars")) != NULL)
            f.grab = app;
        return f;
    }, [=]() { fixturesTab(QString()); } };

    // Connections: the Devices view, the signal followed outward.
    list << Shot{ QStringLiteral("connections-devices-tab"), [=]() {
        window();
        Frame f;
        QCheckBox *byUni = qobject_cast<QCheckBox *>(named(app, "connectionsByUniverse"));
        QTreeWidget *tree = qobject_cast<QTreeWidget *>(named(app, "connectionsTree"));
        if (byUni == NULL || tree == NULL)
            return f;
        showTab(tree);
        byUni->setChecked(false);
        settle();
        tree->expandAll();
        settle();
        f.grab = app;
        return f;
    }, nullptr };

    /* Connections ▸ Live inputs, as with a mixer's app sending: the rows and
       levels are made up here, and taken out again. */
    list << Shot{ QStringLiteral("connections-live-inputs"), [=]() {
        window();
        Frame f;
        ConnectionsTree *tree = app->findChild<ConnectionsTree *>();
        LiveInputsPanel *panel = app->findChild<LiveInputsPanel *>();
        if (tree == NULL || panel == NULL)
            return f;
        showTab(tree);
        const QStringList names{ tr("Elphaba"), tr("Glinda"), tr("Fiyero"), tr("Nessa"), tr("Hand-held 1"), tr("Piano") };
        const double level[] = { 0.82, 0.64, 0.12, 0.0, 0.55, 0.3 };
        auto say = [=]() {
            for (int i = 0; i < names.size(); ++i)
                doc->liveInputs()->hear(QStringLiteral("/studiolive/line/%1").arg(i + 1), level[i], names.at(i),
                                        QStringLiteral("127.0.0.1"));
        };
        for (int i = 0; i < 4; ++i)
        {
            StageTarget *who = doc->monitorProperties()->addStageTarget();
            who->setKind(StageTarget::Kind::Person);
            who->setName(names.at(i));
            LiveInputs::Input in;
            in.name = names.at(i);
            in.address = QStringLiteral("/studiolive/line/%1").arg(i + 1);
            doc->liveInputs()->add(in);
            doc->liveInputs()->setTargetsOf(in.name, { who->id() });
        }
        tree->selectShowControlRow(QStringLiteral("live"));
        QCheckBox *on = panel->findChild<QCheckBox *>(QStringLiteral("liveInputsOn"));
        if (on != NULL && !on->isChecked())
            on->click();
        QElapsedTimer heard;
        for (heard.start(); heard.elapsed() < 1500; )
        {
            say();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        panel->select(names.first());
        settle();
        f.grab = named(app, "scLiveGroup");
        f.callouts << mark(named(panel, "liveInputsOn"), 1) << mark(named(panel, "liveInputsAddAll"), 2)
                   << mark(named(panel, "liveInputsWhose"), 3);
        return f;
    }, [=]() {
        if (QCheckBox *on = qobject_cast<QCheckBox *>(named(app, "liveInputsOn")); on != NULL && on->isChecked())
            on->click();
        QList<quint32> cast;
        for (const LiveInputs::Input &in : doc->liveInputs()->inputs())
            cast << doc->liveInputs()->targetsOf(in.name);
        while (!doc->liveInputs()->isEmpty())
            doc->liveInputs()->remove(0);
        for (quint32 id : std::as_const(cast))
            doc->monitorProperties()->removeStageTarget(id);
        doc->resetModified();
    } };

    // The Lighting Studio from above, and from the front.
    list << Shot{ QStringLiteral("lighting-studio-top-view"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());   // the rig lit
        Frame f;
        if (studio(MonitorGraphicsView::PovTop) != NULL)
            f.grab = app;
        return f;
    }, nullptr };

    // The stage marks: centre mark and line, curtain line, number line.
    list << Shot{ QStringLiteral("lighting-studio-stage-marks"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL)
            return f;
        /* A stage with an apron built on in front of it, and the FOH
           electric out over the audience, for this picture only: the demo
           is a bare floor. */
        // In metres, whatever unit the plot's grid is in.
        const QVector3D floor = mon->m_props->gridSize() * mon->m_props->gridUnitMetres();
        StagePlatform *deck = mon->m_props->addPlatform();
        deck->setName(QStringLiteral("Deck"));
        deck->setOriginX(1.0f);
        deck->setOriginY(0.5f);
        deck->setWidth(floor.x() - 2.0f);
        deck->setDepth(floor.z() - 3.0f);
        deck->setHeight(0.9f);
        deck->setColor(QColor(40, 44, 52));
        mon->setProperty("helpShotDeck", deck->id());
        // The apron, its own deck: from the curtain line (found a typical
        // apron's depth up from the deck's front) out past the deck, rounded.
        mon->m_props->setStageMarks(MonitorProperties::CentreMarkFlag | MonitorProperties::CentreLineFlag
                                    | MonitorProperties::CurtainLineFlag
                                    | MonitorProperties::NumberLineFlag | MonitorProperties::ApronFlag);
        mon->m_props->setApronDepth(mon->m_props->autoApronDepth() + 1.5f);
        mon->m_props->setApronFrontCurve(0.5f);
        Truss *foh = mon->m_props->addTruss();
        foh->setName(QStringLiteral("FOH"));
        foh->setType(Truss::Horizontal);
        foh->setOrigin(QVector3D(3.0f, floor.z() - 0.4f, 6.0f));
        foh->setLength(floor.x() - 6.0f);
        mon->setProperty("helpShotFoh", foh->id());
        mon->m_graphicsView->updateTrusses();
        mon->m_graphicsView->updatePlatforms();
        // The curtain line selected: an object on the plot, to drag.
        mon->m_graphicsView->selectMapItem(QStringLiteral("stage"), MonitorProperties::CurtainPiece);
        settle();
        f.grab = mon->m_graphicsView;
        return f;
    }, [=]() {
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
            return;
        mon->m_props->setStageMarks(MonitorProperties::NoStageMarks);
        mon->m_props->setCurtainLineAuto();
        mon->m_props->setApronAuto(true);
        foreach (const char *name, QList<const char *>() << "helpShotDeck")
        {
            if (mon->property(name).isValid())
                mon->m_props->removePlatform(mon->property(name).toUInt());
            mon->setProperty(name, QVariant());
        }
        if (mon->property("helpShotFoh").isValid())
            mon->m_props->removeTruss(mon->property("helpShotFoh").toUInt());
        mon->setProperty("helpShotFoh", QVariant());
        mon->m_graphicsView->updateTrusses();
        mon->m_graphicsView->updatePlatforms();
    } };

    // A stage piece's properties: the apron's, in the show's unit.
    list << Shot{ QStringLiteral("lighting-studio-apron-properties"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL)
            return f;
        const float u = mon->m_props->gridUnitMetres();
        const QVector3D grid = mon->m_props->gridSize();
        StagePlatform *deck = mon->m_props->addPlatform();
        deck->setName(QStringLiteral("Deck"));
        deck->setOriginX(1.0f * u);
        deck->setOriginY(0.5f * u);
        deck->setWidth((grid.x() - 2.0f) * u);
        deck->setDepth((grid.z() - 3.0f) * u);
        deck->setHeight(0.9f);
        mon->setProperty("helpShotDeck", deck->id());
        mon->m_props->setStageMarks(MonitorProperties::CurtainLineFlag | MonitorProperties::ApronFlag);
        mon->m_props->setApronDepth(mon->m_props->autoApronDepth() + 1.5f * u);
        mon->m_props->setApronFrontCurve(0.5f * u);
        StagePieceDialog *d = new StagePieceDialog(mon->m_props, MonitorProperties::ApronPiece, app);
        d->setObjectName(QStringLiteral("helpShotApronProperties"));
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->show();
        settle();
        f.grab = d;
        // Numbers to the right, clear of the labels.
        f.pad = QMargins(0, 0, 36, 0);
        int n = 0;
        foreach (const char *name, QList<const char *>() << "stagePieceVisible" << "stagePieceLocked"
                                                        << "apronDepthAuto" << "apronDepth" << "apronFrontCurve"
                                                        << "apronHeight")
        {
            Callout c = mark(named(d, name), ++n);
            c.place = (n == 3) ? Left : Right;
            f.callouts << c;
        }
        return f;
    }, [=]() {
        foreach (QWidget *w, QApplication::topLevelWidgets())
            if (w->objectName() == QLatin1String("helpShotApronProperties"))
                w->close();
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
            return;
        mon->m_props->setStageMarks(MonitorProperties::NoStageMarks);
        mon->m_props->setApronAuto(true);
        mon->m_props->setApronHeightAuto();
        if (mon->property("helpShotDeck").isValid())
            mon->m_props->removePlatform(mon->property("helpShotDeck").toUInt());
        mon->setProperty("helpShotDeck", QVariant());
        mon->m_graphicsView->updatePlatforms();
    } };

    // Plot layers: what hangs on what, the plot's pick followed, Selected only.
    list << Shot{ QStringLiteral("lighting-studio-plot-layers"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL || mon->m_layersPanel == NULL)
            return f;
        MonitorProperties *p = mon->m_props;
        const float u = p->gridUnitMetres();
        /* For this picture only: a tower with a hanger, and a bar on the US
           truss -- the demo has neither. */
        Truss *us = NULL;
        foreach (Truss *t, p->trusses())
            if (t->name() == QLatin1String("US Truss"))
                us = t;
        if (us == NULL)
        {
            fprintf(stderr, "[HELPSHOT] no US Truss\n");
            return f;
        }
        Tower *tw = p->addTower();
        tw->setName(QStringLiteral("SL Tower"));
        tw->setOriginX(0.5f * u);
        tw->setOriginY(1.0f * u);
        Hanger *h = p->addHanger(Hanger::OnTower, tw->id());
        h->setName(QStringLiteral("Hook 1"));
        h->setAlong(1.5f);
        Truss *bar = p->addTruss();
        bar->setName(QStringLiteral("Ladder Bar"));
        bar->setParentTrussId(us->id());
        bar->setParentOffset(us->length() * 0.5f);
        bar->setBarFace(Truss::FaceDownstage);
        bar->setBarRun(Truss::RunAcross);
        bar->setLength(1.0f);
        p->recomputeChildTrusses();
        p->recomputeHangers();
        mon->setProperty("helpShotTower", tw->id());
        mon->setProperty("helpShotBar", bar->id());
        mon->m_graphicsView->updateTrusses();
        mon->m_graphicsView->updatePlatforms();
        mon->m_graphicsView->updateHangers();
        mon->m_layersPanel->reload();
        // A fixture on the US truss picked on the plot: picked in the list.
        quint32 pick = Fixture::invalidId();
        foreach (quint32 fid, p->fixtureItemsID())
            if (p->fixtureRigProps(fid).trussId == us->id() && pick == Fixture::invalidId())
                pick = fid;
        if (pick != Fixture::invalidId())
            mon->m_graphicsView->selectMapItem(QStringLiteral("fixture"), pick);
        settle();
        MonitorLayersPanel *panel = mon->m_layersPanel;
        f.grab = panel;
        QTreeWidget *tree = panel->findChild<QTreeWidget *>();
        f.callouts << mark(named(panel, "layersSelectedOnly"), 1);
        QTreeWidgetItem *picked = tree != NULL ? tree->selectedItems().value(0) : NULL;
        QTreeWidgetItem *hook = NULL;
        QTreeWidgetItem *barRow = NULL;
        if (tree != NULL)
            for (QTreeWidgetItemIterator it(tree); *it != NULL; ++it)
            {
                if ((*it)->text(0).startsWith(QLatin1String("Hook 1")))
                    hook = *it;
                if ((*it)->text(0).startsWith(QLatin1String("Ladder Bar")))
                    barRow = *it;
            }
        if (picked == NULL || hook == NULL || barRow == NULL)
            fprintf(stderr, "[HELPSHOT] plot layers rows missing\n");
        f.callouts << markRow(tree, picked, panel, 2);
        f.callouts << markRow(tree, barRow, panel, 3);
        f.callouts << markRow(tree, hook, panel, 4);
        // The first layer's own row (findChild can meet one a reload left).
        QWidget *layerRow = tree != NULL && tree->topLevelItemCount() > 0
                            ? tree->itemWidget(tree->topLevelItem(0), 1) : NULL;
        f.callouts << markPlace(layerRow != NULL
                                ? layerRow->findChild<QToolButton *>(QStringLiteral("layerLock"))
                                : NULL, panel, 5);
        return f;
    }, [=]() {
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
            return;
        if (mon->property("helpShotTower").isValid())
            mon->m_props->removeTower(mon->property("helpShotTower").toUInt());
        if (mon->property("helpShotBar").isValid())
            mon->m_props->removeTruss(mon->property("helpShotBar").toUInt());
        mon->setProperty("helpShotTower", QVariant());
        mon->setProperty("helpShotBar", QVariant());
        mon->m_graphicsView->scene()->clearSelection();
        mon->m_graphicsView->updateTrusses();
        mon->m_graphicsView->updatePlatforms();
        mon->m_graphicsView->updateHangers();
        if (mon->m_layersPanel != NULL)
            mon->m_layersPanel->reload();
    } };

    // Plot locked: each layer's lock held by the plot, its own kept under it.
    list << Shot{ QStringLiteral("lighting-studio-plot-locked-layers"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL || mon->m_layersPanel == NULL)
            return f;
        MonitorProperties *p = mon->m_props;
        // A layer locked on its own (for this picture only), the DS truss too; then the plot.
        const quint32 fly = p->addLayer(QStringLiteral("Fly"));
        mon->setProperty("helpShotLayer", fly);
        p->setLayerLocked(fly, true);
        quint32 ds = Truss::invalidId();
        foreach (Truss *t, p->trusses())
            if (t->name() == QLatin1String("DS Truss"))
                ds = t->id();
        if (ds != Truss::invalidId())
            mon->m_graphicsView->setItemLocked(QStringLiteral("truss"), ds, true);
        mon->m_graphicsView->refreshItemLayerState();
        mon->m_lockAction->setChecked(true);
        mon->m_graphicsView->scene()->clearSelection();
        mon->m_layersPanel->reload();
        settle();
        MonitorLayersPanel *panel = mon->m_layersPanel;
        f.grab = panel;
        QTreeWidget *tree = panel->findChild<QTreeWidget *>();
        if (tree == NULL)
            return f;
        QToolButton *freeLock = NULL, *stageLock = NULL, *pieceLock = NULL;
        QTreeWidgetItem *dsRow = NULL;
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *row = tree->topLevelItem(i);
            QWidget *w = tree->itemWidget(row, 1);
            QToolButton *b = w != NULL ? w->findChild<QToolButton *>(QStringLiteral("layerLock")) : NULL;
            if (row->data(0, Qt::UserRole + 1).toUInt() == fly)
                stageLock = b;
            else if (freeLock == NULL)
                freeLock = b;
        }
        for (QTreeWidgetItemIterator it(tree); *it != NULL; ++it)
        {
            if ((*it)->text(0).startsWith(QLatin1String("DS Truss")) && dsRow == NULL)
                dsRow = *it;
            if (pieceLock == NULL)
                if (QWidget *w = tree->itemWidget(*it, 1))
                    pieceLock = w->findChild<QToolButton *>(QStringLiteral("stagePieceLock"));
        }
        if (freeLock == NULL || stageLock == NULL || pieceLock == NULL || dsRow == NULL)
            fprintf(stderr, "[HELPSHOT] plot-locked layers rows missing\n");
        f.callouts << markPlace(freeLock, panel, 1);
        f.callouts << markPlace(stageLock, panel, 2);
        f.callouts << markRow(tree, dsRow, panel, 3);
        f.callouts << markPlace(pieceLock, panel, 4);
        return f;
    }, [=]() {
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
            return;
        MonitorProperties *p = mon->m_props;
        mon->m_lockAction->setChecked(false);
        if (mon->property("helpShotLayer").isValid())
            p->removeLayer(mon->property("helpShotLayer").toUInt());
        mon->setProperty("helpShotLayer", QVariant());
        foreach (Truss *t, p->trusses())
            if (t->name() == QLatin1String("DS Truss"))
                mon->m_graphicsView->setItemLocked(QStringLiteral("truss"), t->id(), false);
        mon->m_graphicsView->refreshItemLayerState();
        if (mon->m_layersPanel != NULL)
            mon->m_layersPanel->reload();
    } };

    list << Shot{ QStringLiteral("lighting-studio-front-view-badges"), [=]() {
        window();
        Frame f;
        if (studio(MonitorGraphicsView::PovFront) != NULL)
            f.grab = app;
        return f;
    }, [=]() { studio(MonitorGraphicsView::PovTop); } };

    // The Rig Overview, over the studio.
    list << Shot{ QStringLiteral("lighting-studio-rig-overview-3d"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL)
            return f;
        mon->showStageOverview();
        settle();
        if (mon->m_overviewDlg == NULL)
            return f;
        // The software renderer: offscreen there is no graphics card to ask.
        if (QCheckBox *gpu = mon->m_overviewDlg->findChild<QCheckBox *>(QStringLiteral("rigGpu")))
            gpu->setChecked(false);
        mon->m_overviewDlg->setFloating(true);   // a picture of the panel alone
        mon->m_overviewDlg->resize(1100, 760);
        settle();
        f.grab = mon->m_overviewDlg;
        return f;
    }, [=]() {
        Monitor *mon = Monitor::instance();
        if (mon != NULL && mon->m_overviewDlg != NULL)
            mon->m_overviewDlg->close();
    } };

    /* People on the stage: a three-row choir riser filled with students in
       navy (a performer line a row), and a fourth line downstage of it, in
       the rig view. Taken out again afterwards. */
    list << Shot{ QStringLiteral("lighting-studio-performers-3d"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL)
            return f;
        QList<quint32> risers;
        {
            StagePlatform *p = mon->m_props->addPlatform();
            p->setName(QStringLiteral("HelpShot Riser"));
            p->setOriginX(4.0f);
            p->setOriginY(2.9f);
            p->setSteps(3, 0.3f, 0.7f, 6.0f, StagePlatform::ClimbUpstage);
            p->setColor(QColor(70, 70, 76));
            risers << p->id();
        }
        mon->m_graphicsView->updatePlatforms();
        PerformerFill::Options o;
        o.setName = QStringLiteral("Choir");
        o.height = PerformerFill::presetHeight(PerformerFill::Students);
        o.spread = 0.08f;
        o.costume = QColor(40, 50, 110);
        mon->fillWithPeople(risers, o);
        o.setName = QStringLiteral("Soloists");
        o.costume = QColor(150, 30, 40);
        mon->addPerformerLine(QPointF(7.0, 5.9), 5, o);
        // A white wash on them, so the costume shows in the light.
        if (Function *wash = function(QStringLiteral("10.4 Chase step - White")))
            wash->start(doc->masterTimer(), FunctionParent::master());
        settle();
        mon->showStageOverview();
        settle();
        if (mon->m_overviewDlg == NULL)
            return f;
        if (QCheckBox *gpu = mon->m_overviewDlg->findChild<QCheckBox *>(QStringLiteral("rigGpu")))
            gpu->setChecked(false);
        mon->m_overviewDlg->setFloating(true);
        mon->m_overviewDlg->resize(1100, 760);
        settle();
        f.grab = mon->m_overviewDlg;
        return f;
    }, [=]() {
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
            return;
        if (mon->m_overviewDlg != NULL)
            mon->m_overviewDlg->close();
        if (Function *wash = function(QStringLiteral("10.4 Chase step - White")))
            wash->stop(FunctionParent::master());
        // Put the show back as it was.
        const quint32 layer = PerformerFill::ensureLayer(mon->m_props);
        foreach (StageTarget *t, mon->m_props->stageTargets())
            if (t->layerId() == layer)
            {
                if (t->groupId() != 0)
                    mon->m_props->removeGroup(t->groupId());
                mon->m_props->removeStageTarget(t->id());
            }
        mon->m_props->removeLayer(layer);
        foreach (StagePlatform *p, mon->m_props->platforms())
            if (p->name().startsWith(QStringLiteral("HelpShot Riser")))
                mon->m_props->removePlatform(p->id());
        mon->m_graphicsView->updatePlatforms();
        mon->m_graphicsView->updateTargets();
        doc->resetModified();
    } };

    /* Catch: the movers swept over to stage left in blue, and of the row of
       pars only the ones whose light the beams are in are up. Taken out
       again afterwards. */
    auto catchShow = std::make_shared<QPair<QList<quint32>, QList<quint32>>>();     // functions, palettes
    auto catchMark = std::make_shared<quint32>(0xFFFFFFFF);
    list << Shot{ QStringLiteral("effects-catch"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        QList<quint32> movers, pars;
        for (const Fixture *fx : doc->fixtures())
            (fx->name().startsWith(QLatin1String("Mover")) ? movers : pars) << fx->id();
        if (mon == NULL || pars.size() < 4)
            return f;
        // Where the first par's light meets the deck.
        const QVector3D from = RigHeads::fixtureCentre(doc, pars.at(0));
        QVector3D dir, at;
        bool onFloor = false;
        if (!RigHeads::fixedThrow(doc, pars.at(0), dir)
            || !StageBeams::landing(doc, BeamOcclusion::Model(), from, dir, QVector<BeamOcclusion::Exclude>(), at, onFloor))
            return f;
        StageTarget *mark = mon->m_props->addStageTarget();
        mark->setName(QStringLiteral("HelpShot Sweep"));
        mark->setPosition(at);
        *catchMark = mark->id();
        auto look = [&](QLCPalette::PaletteType type, const QVariant &value) {
            QLCPalette *p = new QLCPalette(type, doc);
            p->setName(QStringLiteral("HelpShot %1").arg(catchShow->second.size()));
            if (type == QLCPalette::Aim)
                p->setStageTargetId(mark->id());
            else if (type == QLCPalette::Effect)
                p->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath(value.toString()));
            else
                p->setValue(value);
            doc->addPalette(p);
            catchShow->second << p->id();
            return p->id();
        };
        auto scene = [&](const QString &name, const QList<quint32> &lights, const QList<quint32> &looks) {
            Scene *s = new Scene(doc);
            s->setName(name);
            for (quint32 id : lights)
                s->addFixture(id);
            for (quint32 id : looks)
                s->addPalette(id);
            doc->addFunction(s);
            catchShow->first << s->id();
            s->start(doc->masterTimer(), FunctionParent::master());
        };
        QLCPalette *sweep = doc->palette(look(QLCPalette::Effect, QStringLiteral("Sweep")));
        sweep->setEffectParamValue(QStringLiteral("panSweep"), 0.02);       // slowly, about the mark
        sweep->setEffectParamValue(QStringLiteral("speed"), 0.2);
        sweep->setEffectParamValue(QStringLiteral("cascade"), 0.0);
        scene(QStringLiteral("Sweep"), movers, { look(QLCPalette::Aim, QVariant()), look(QLCPalette::Dimmer, 255),
                                                 look(QLCPalette::Color, QStringLiteral("#2040ff")), sweep->id() });
        const quint32 effect = look(QLCPalette::Effect, QStringLiteral("Catch"));
        scene(QStringLiteral("Catch"), pars, { look(QLCPalette::Dimmer, 255),
                                               look(QLCPalette::Color, QStringLiteral("#ffa040")), effect });
        mon->showStageOverview();
        QElapsedTimer swung;                // the heads turn to it at their own speed
        for (swung.start(); swung.elapsed() < 4000; )
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        if (mon->m_overviewDlg == NULL)
            return f;
        if (QCheckBox *gpu = mon->m_overviewDlg->findChild<QCheckBox *>(QStringLiteral("rigGpu")))
            gpu->setChecked(false);
        mon->m_overviewDlg->setFloating(true);
        mon->m_overviewDlg->resize(1100, 760);
        settle();
        f.grab = mon->m_overviewDlg;
        return f;
    }, [=]() {
        for (quint32 id : std::as_const(catchShow->first))
            if (Function *fn = doc->function(id))
            {
                fn->stopAndWait();
                doc->deleteFunction(id);
            }
        for (quint32 id : std::as_const(catchShow->second))
            doc->deletePalette(id);
        Monitor *mon = Monitor::instance();
        if (mon != NULL && mon->m_overviewDlg != NULL)
            mon->m_overviewDlg->close();
        if (mon != NULL)
            mon->m_props->removeStageTarget(*catchMark);
        doc->resetModified();
    } };

    /* Voices: four people across the stage, two of them singing
       (the levels are made up here; nothing listens). Taken out again after. */
    auto voicesShow = std::make_shared<QPair<QList<quint32>, QList<quint32>>>();    // functions, palettes
    auto voicesCast = std::make_shared<QList<quint32>>();
    list << Shot{ QStringLiteral("effects-voices"), [=]() {
        window();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        QList<quint32> lights;
        for (const Fixture *fx : doc->fixtures())
            lights << fx->id();
        if (mon == NULL || lights.isEmpty())
            return f;
        const QStringList names{ tr("Elphaba"), tr("Glinda"), tr("Fiyero"), tr("Nessa") };
        for (int i = 0; i < names.size(); ++i)
        {
            StageTarget *who = mon->m_props->addStageTarget();
            who->setKind(StageTarget::Kind::Person);
            who->setName(names.at(i));
            who->setPosition(QVector3D(2.8f + 2.4f * i, 8, 0));    // under every other par
            *voicesCast << who->id();
            LiveInputs::Input in;
            in.name = names.at(i);
            in.address = QStringLiteral("/studiolive/line/%1").arg(i + 1);
            doc->liveInputs()->add(in);
            doc->liveInputs()->setTargetsOf(in.name, { who->id() });
        }
        auto look = [&](QLCPalette::PaletteType type, const QVariant &value) {
            QLCPalette *p = new QLCPalette(type, doc);
            p->setName(QStringLiteral("HelpShot %1").arg(voicesShow->second.size()));
            if (type == QLCPalette::Effect)
                p->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath(value.toString()));
            else
                p->setValue(value);
            doc->addPalette(p);
            voicesShow->second << p->id();
            return p->id();
        };
        Scene *s = new Scene(doc);
        s->setName(QStringLiteral("Voices"));
        for (quint32 id : lights)
            s->addFixture(id);
        s->addPalette(look(QLCPalette::Dimmer, 255));
        s->addPalette(look(QLCPalette::Color, QStringLiteral("#ffd9a0")));
        s->addPalette(look(QLCPalette::Effect, QStringLiteral("Voices")));
        doc->addFunction(s);
        voicesShow->first << s->id();
        s->start(doc->masterTimer(), FunctionParent::master());
        mon->showStageOverview();
        const double level[] = { 0.85, 0.05, 0.8, 0.0 };
        QElapsedTimer sung;                 // the heads turn to them at their own speed
        for (sung.start(); sung.elapsed() < 4000; )
        {
            for (int i = 0; i < names.size(); ++i)
                doc->liveInputs()->hear(QStringLiteral("/studiolive/line/%1").arg(i + 1), level[i], names.at(i),
                                        QStringLiteral("127.0.0.1"));
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        if (mon->m_overviewDlg == NULL)
            return f;
        if (QCheckBox *gpu = mon->m_overviewDlg->findChild<QCheckBox *>(QStringLiteral("rigGpu")))
            gpu->setChecked(false);
        mon->m_overviewDlg->setFloating(true);
        mon->m_overviewDlg->resize(1100, 760);
        settle();
        f.grab = mon->m_overviewDlg;
        return f;
    }, [=]() {
        for (quint32 id : std::as_const(voicesShow->first))
            if (Function *fn = doc->function(id))
            {
                fn->stopAndWait();
                doc->deleteFunction(id);
            }
        for (quint32 id : std::as_const(voicesShow->second))
            doc->deletePalette(id);
        while (!doc->liveInputs()->isEmpty())
            doc->liveInputs()->remove(0);
        Monitor *mon = Monitor::instance();
        if (mon != NULL && mon->m_overviewDlg != NULL)
            mon->m_overviewDlg->close();
        if (mon != NULL)
            for (quint32 id : std::as_const(*voicesCast))
                mon->m_props->removeStageTarget(id);
        doc->resetModified();
    } };

    /* A truss's own editor, then with one of its fixtures picked. The editor
       is modal: each picture is taken from inside its event loop. */
    auto trussEditor = [=](const QString &name, bool pickFixture, bool fromBehind = false) {
        Frame done;
        done.saved = true;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        const QList<Truss *> trusses = mon != NULL ? mon->m_props->trusses() : QList<Truss *>();
        if (trusses.isEmpty())
        {
            fprintf(stderr, "[HELPSHOT] %s: no truss\n", qPrintable(name));
            ++m_failed;
            return done;
        }
        QTimer::singleShot(0, this, [=]() {
            QWidget *dlg = QApplication::activeModalWidget();
            Frame f;
            if (dlg != NULL)
            {
                dlg->resize(1500, 780);
                settle();
                // The Back view, chosen in the View list as you would.
                if (fromBehind)
                    for (QComboBox *cb : dlg->findChildren<QComboBox *>())
                        if (cb->findData(int(StructureStudioView::Back)) >= 0)
                            cb->setCurrentIndex(cb->findData(int(StructureStudioView::Back)));
                if (pickFixture)
                    for (QTreeWidget *tree : dlg->findChildren<QTreeWidget *>())
                        for (QTreeWidgetItemIterator it(tree); *it != NULL; ++it)
                            if ((*it)->text(0).startsWith(QStringLiteral("Mover 1")))
                            {
                                tree->setCurrentItem(*it);
                                break;
                            }
                settle();
                f.grab = dlg;
            }
            save(name, f);
            if (QDialog *d = qobject_cast<QDialog *>(dlg))
                d->reject();
        });
        Truss *truss = trusses.first();
        for (Truss *t : trusses)
            if (t->name() == QLatin1String("US Truss"))
                truss = t;
        mon->slotEditTruss(truss->id());
        return done;
    };
    list << Shot{ QStringLiteral("lighting-studio-truss-editor"), [=]() {
        window();
        return trussEditor(QStringLiteral("lighting-studio-truss-editor"), false);
    }, nullptr };
    list << Shot{ QStringLiteral("lighting-studio-truss-editor-back"), [=]() {
        window();
        return trussEditor(QStringLiteral("lighting-studio-truss-editor-back"), false, true);
    }, nullptr };
    list << Shot{ QStringLiteral("lighting-studio-fixture-mount-properties"), [=]() {
        window();
        return trussEditor(QStringLiteral("lighting-studio-fixture-mount-properties"), true);
    }, nullptr };

    // The look editor on a Colour look.
    list << Shot{ QStringLiteral("programming-tab-look-editor-color"), [=]() {
        window();
        openScene(QStringLiteral("05 Stage Shape"), QStringLiteral("White"));
        Frame f;
        f.grab = app;
        return f;
    }, nullptr };

    // The stack checker: a second movement effect covers the first. Last,
    // as it changes the show (and puts it back).
    list << Shot{ QStringLiteral("effects-stack-checker"), [=]() {
        window();
        Frame f;
        Scene *scene = qobject_cast<Scene *>(function(QStringLiteral("06 Stage Shape")));
        QLCPalette *line = palette(QStringLiteral("Line"));
        if (scene == NULL || line == NULL)
            return f;
        if (!scene->palettes().contains(line->id()))
            scene->addPalette(line->id());
        openScene(scene->name(), QString());
        ProgrammingOutline *outline = pm ? pm->m_workbench->rows() : NULL;
        if (outline == NULL)
            return f;
        outline->rebuild();
        QTreeWidgetItem *sceneRow = outline->sceneItem(scene->id());
        outline->setSubtreeExpanded(sceneRow, true);
        QTreeWidgetItem *covered = NULL;
        for (QTreeWidgetItemIterator it(sceneRow); *it != NULL && covered == NULL; ++it)
            if ((*it)->text(0).contains(QStringLiteral("Circle")))
                covered = *it;
        if (covered != NULL)
            outline->scrollToItem(covered);
        settle();
        f.grab = outline;
        f.callouts << markRow(outline, covered, outline, 1)
                   << markRow(outline, sceneRow, outline, 2);
        return f;
    }, [=]() {
        // Put the show back as it was.
        Scene *scene = qobject_cast<Scene *>(function(QStringLiteral("06 Stage Shape")));
        QLCPalette *line = palette(QStringLiteral("Line"));
        if (scene != NULL && line != NULL)
            scene->removePalette(line->id());
        doc->resetModified();
    } };

    /* Focus calls and Refine (docs/design/FOCUS_REFINE_DESIGN.md): the demo's Movers and
       Pars, to the Centre target, and a cue of Movers to refine. */
    auto demoCalls = [doc]() {
        QList<FocusCall> calls;
        quint32 centre = 0xFFFFFFFF;
        if (MonitorProperties *props = doc->monitorProperties())
            for (const StageTarget *t : props->stageTargets())
                centre = t->id();
        for (const FixtureGroup *g : doc->fixtureGroups())
        {
            FocusCall c;
            c.groups << g->id();
            if (g->name() == QLatin1String("Movers"))
            {
                c.target.kind = FocusSession::Reference::Target;
                c.target.id = centre;
                c.note = QStringLiteral("Cut off the proscenium");
            }
            calls << c;
        }
        doc->programmer()->focusCalls()->setCalls(calls);
    };
    // An Xbox pad's every control, as a connected one's profile names them.
    auto xboxMap = [](FocusControlMap *map) {
        QMap<int, QString> all;
        for (int r = GamepadRole::A; r <= GamepadRole::RightTrigger; ++r)
            if (r != GamepadRole::Guide)
                all.insert(r, QString());
        map->setControls(all);
    };
    list << Shot{ QStringLiteral("focus-calls-dialog"), [=]() {
        demoCalls();
        Frame f;
        FocusCallsDialog *d = new FocusCallsDialog(doc, app);
        d->setObjectName(QStringLiteral("helpShotFocusCalls"));
        d->resize(980, 540);
        d->show();
        settle();
        f.grab = d;
        Callout target = mark(named(d, "fcTarget"), 3);
        target.place = Right;
        Callout venue = mark(named(d, "fcVenue"), 4);
        venue.place = Above;
        f.callouts << mark(named(d, "fcCalls"), 1) << mark(named(d, "fcGroups"), 2)
                   << target << venue << mark(named(d, "fcStart"), 5);
        return f;
    }, [=]() {
        if (QWidget *d = app->findChild<QWidget *>(QStringLiteral("helpShotFocusCalls")))
            d->deleteLater();
        settle();
    } };

    list << Shot{ QStringLiteral("focus-calls-panel"), [=]() {
        demoCalls();
        Frame f;
        FocusSession::Options o;
        o.calls = doc->programmer()->focusCalls()->sessionCalls();
        o.others = FocusSession::OthersDim;
        QString why;
        FocusModePanel *panel = FocusModePanel::startWith(doc, app, o, &why,
                                                          int(FocusSession::KeyboardInput));
        if (panel == NULL)
        {
            fprintf(stderr, "[HELPSHOT] focus calls did not start: %s\n", qPrintable(why));
            return f;
        }
        panel->controlMap()->setMode(FocusControlMap::ControllerMap);
        xboxMap(panel->controlMap());
        panel->resize(700, 720);
        settle();
        f.grab = panel;
        f.callouts << mark(named(panel, "focusCall"), 1) << mark(named(panel, "focusScope"), 2)
                   << mark(panel->controlMap(), 3);
        return f;
    }, [=]() {
        doc->programmer()->focusSession()->stop();
        settle();
    } };

    list << Shot{ QStringLiteral("refine-panel"), [=]() {
        Frame f;
        ShowTreeController *st = doc->showTree();
        quint32 movers = 0xFFFFFFFF;
        for (const FixtureGroup *g : doc->fixtureGroups())
            if (g->name() == QLatin1String("Movers"))
                movers = g->id();
        const quint32 prod = st->addProduction(QStringLiteral("Spring Show"));
        const quint32 cueList = st->addCueList(prod, QStringLiteral("Main"));
        const quint32 cue = st->addCue(cueList, -1, QStringLiteral("Ballad"));
        ShowTree::Target t;
        t.groups << movers;
        const quint32 layer = st->addLayer(cue, t);
        ShowTree::Look pos;
        pos.key = ShowTree::KeyPosition;
        pos.palettes << st->createInlinePalette(QLCPalette::PanTilt, { 270, 135 }, QStringLiteral("Centre"));
        st->setLayerLook(cue, layer, pos);
        RefinePanel *panel = RefinePanel::open(doc, app, cue, layer);
        if (panel == NULL)
            return f;
        RefineSession *r = doc->programmer()->refineSession();
        r->setFlashEnabled(false);
        r->pickFixture(r->layerFixtures().value(2));
        r->nudgePosition(3.0f, -2.0f);
        xboxMap(panel->controlMap());
        panel->resize(700, 720);
        settle();
        f.grab = panel;
        f.callouts << mark(named(panel, "refineLayer"), 1) << mark(named(panel, "refineScope"), 2)
                   << mark(named(panel, "refinePending"), 3) << mark(panel->controlMap(), 4);
        return f;
    }, [=]() {
        doc->programmer()->refineSession()->stop();
        settle();
    } };

    /* Venues (docs/design/VENUES.md): the demo's Pars as Lincoln HS's house rig, the
       fourth universe a House slot, a range of the first one not ours. */
    auto groupNamed = [doc](const QString &name) -> FixtureGroup * {
        for (FixtureGroup *g : doc->fixtureGroups())
            if (g->name() == name)
                return g;
        return nullptr;
    };
    auto endVenue = [doc, groupNamed]() {
        VenueCorrections *v = doc->programmer()->venueCorrections();
        if (FixtureGroup *pars = groupNamed(QStringLiteral("Pars")))
            pars->setOwner(RigOwner::Unset);
        if (doc->inputOutputMap()->universesCount() > 3)
            doc->inputOutputMap()->setUniverseSlotOwner(3, RigOwner::Unset);
        v->setCheckedBy(QString());
        v->setActiveVenue(QString());
        for (const QString &name : v->venueNames())
            v->removeVenue(name);
        doc->resetModified();
    };
    list << Shot{ QStringLiteral("venue-rig-page"), [=]() {
        Frame f;
        VenueCorrections *v = doc->programmer()->venueCorrections();
        const QString venue = v->addVenue(QStringLiteral("Lincoln HS"));
        v->setActiveVenue(venue);
        if (FixtureGroup *pars = groupNamed(QStringLiteral("Pars")))
            pars->setOwner(RigOwner::House);
        if (doc->inputOutputMap()->universesCount() > 3)
            doc->inputOutputMap()->setUniverseSlotOwner(3, RigOwner::House);
        VenueRigDialog *d = new VenueRigDialog(doc, venue, app);
        d->setObjectName(QStringLiteral("helpShotVenueRig"));
        if (QTableWidgetItem *it = d->universeTable()->item(0, VenueRigDialog::NotOursCol))
            it->setText(QStringLiteral("401-512"));
        d->resize(820, 640);
        d->show();
        settle();
        f.grab = d;
        QWidget *clashes = named(d, "vrClashes");
        if (clashes == nullptr || !clashes->isVisible())
            clashes = named(d, "vrNoClashes");
        f.callouts << mark(named(d, "vrHouse"), 1) << mark(named(d, "vrUniverses"), 2)
                   << mark(named(d, "vrKeepPatch"), 3) << mark(clashes, 4);
        for (Callout &c : f.callouts)
            c.place = Left;
        f.pad = QMargins(40, 0, 0, 0);
        return f;
    }, [=]() {
        if (QWidget *d = app->findChild<QWidget *>(QStringLiteral("helpShotVenueRig")))
            delete d;
        endVenue();
        settle();
    } };

    /* The venue chip (Q150): Lincoln HS applied, the room keeping U1's
       first channels, so it clashes and the chip is amber with the count;
       then its menu, open. */
    auto startVenueChip = [doc]() {
        VenueCorrections *v = doc->programmer()->venueCorrections();
        const QString venue = v->addVenue(QStringLiteral("Lincoln HS"));
        v->setActiveVenue(venue);
        VenueRig::NotOurs keep;
        keep.universe = 0;
        keep.from = 0;
        keep.to = 23;
        v->setNotOurs(venue, QList<VenueRig::NotOurs>() << keep);
    };
    list << Shot{ QStringLiteral("venue-chip"), [=]() {
        window();
        Frame f;
        startVenueChip();
        app->updateVenueFooter();
        settle();
        QWidget *chip = named(app, "footerVenue");
        if (chip == nullptr)
            return f;
        QStatusBar *bar = app->statusBar();
        f.grab = bar;
        const QRect at(chip->mapTo(bar, QPoint(0, 0)), chip->size());
        // The number above the chip, in the room padded on above the bar.
        f.pad = QMargins(0, 40, 0, 0);
        f.crop = QRect(0, -40, qMin(bar->width(), at.right() + 260), bar->height() + 40);
        f.callouts << mark(chip, 1);
        f.callouts.last().place = Above;
        return f;
    }, [=]() {
        endVenue();
        app->updateVenueFooter();
        settle();
    } };
    list << Shot{ QStringLiteral("venue-menu"), [=]() {
        window();
        Frame f;
        startVenueChip();
        app->updateVenueFooter();
        settle();
        QMenu *menu = app->openVenueMenu();
        settle();
        if (menu == nullptr)
            return f;
        f.grab = menu;
        int n = 0;
        foreach (const char *name, QList<const char *>() << "venueSwitch" << "venueNew" << "venueRename"
                                                        << "venueRig" << "venueFocus" << "venueReport"
                                                        << "venueClashes")
        {
            ++n;
            for (QAction *a : menu->actions())
            {
                if (a->objectName() == QLatin1String(name))
                {
                    Callout c;
                    c.rect = menu->actionGeometry(a).adjusted(2, 3, -2, -3);
                    c.number = n;
                    c.place = Right;
                    f.callouts << c;
                }
            }
        }
        f.pad = QMargins(0, 0, 40, 0);
        return f;
    }, [=]() {
        if (QMenu *menu = app->findChild<QMenu *>(QStringLiteral("venueMenu")))
            menu->close();
        endVenue();
        app->updateVenueFooter();
        settle();
    } };

    /* The focus report of a venue: two movers corrected and checked, one
       dead, as the web page (the PDF is the same page). */
    list << Shot{ QStringLiteral("focus-report"), [=]() {
        demoCalls();
        Frame f;
        VenueCorrections *v = doc->programmer()->venueCorrections();
        MonitorProperties *props = doc->monitorProperties();
        const QString venue = v->addVenue(QStringLiteral("Lincoln HS"));
        v->setActiveVenue(venue);
        v->setCheckedBy(QStringLiteral("Sam"));
        QList<quint32> movers;
        if (FixtureGroup *g = groupNamed(QStringLiteral("Movers")))
            movers = g->fixtureList();
        for (int i = 0; i < movers.size() && i < 3; ++i)
        {
            FixtureRigProps rp = props->fixtureRigProps(movers.at(i));
            rp.panOffsetDeg = (i == 0) ? 1.3f : -0.8f * i;
            rp.tiltOffsetDeg = (i == 0) ? -0.4f : 0.5f;
            props->setFixtureRigProps(movers.at(i), rp);
            v->record(movers.at(i));
        }
        v->markChecked(movers.mid(0, 6));
        if (movers.size() > 6)
            v->setDead(movers.at(6), true);
        QTextBrowser *page = new QTextBrowser(app);
        page->setObjectName(QStringLiteral("helpShotFocusReport"));
        page->setWindowFlags(Qt::Window);
        page->setHtml(FocusReport::html(doc, venue, QStringLiteral("Spring Show")));
        page->resize(960, 350);
        page->show();
        settle();
        f.grab = page;
        return f;
    }, [=]() {
        if (QWidget *d = app->findChild<QWidget *>(QStringLiteral("helpShotFocusReport")))
            delete d;
        endVenue();
        settle();
    } };

    /* Scramble practice, focused back: six of eight movers put back on
       their marks and saved, one close, one not touched. */
    list << Shot{ QStringLiteral("practice-score"), [=]() {
        demoCalls();
        Frame f;
        VenueCorrections *v = doc->programmer()->venueCorrections();
        FocusCallsDialog calls(doc, app);
        QString why;
        if (!calls.startPractice(2.0f, 6.0f, 7, &why))
        {
            fprintf(stderr, "[HELPSHOT] practice did not start: %s\n", qPrintable(why));
            return f;
        }
        FocusSession::Options o;
        o.calls = doc->programmer()->focusCalls()->sessionCalls();
        o.others = FocusSession::OthersDim;
        FocusModePanel *panel = FocusModePanel::startWith(doc, app, o, &why,
                                                          int(FocusSession::KeyboardInput));
        FocusSession *s = doc->programmer()->focusSession();
        if (panel != nullptr)
        {
            const VenueCorrections::Venue pv = v->venue(v->activeVenue());
            MonitorProperties *props = doc->monitorProperties();
            for (int i = 0; i < s->count(); ++i)
            {
                const quint32 fid = s->currentFixture();
                if (pv.practice.truth.contains(fid) && i < s->count() - 1)
                {
                    const RigCalibration truth = pv.practice.truth.value(fid);
                    const FixtureRigProps rp = props->fixtureRigProps(fid);
                    // The last but one lands a little off; the rest on the mark.
                    const float miss = (i == s->count() - 2) ? 1.6f : 0.3f;
                    s->nudge(truth.panOffsetDeg - rp.panOffsetDeg + miss,
                             truth.tiltOffsetDeg - rp.tiltOffsetDeg - 0.2f);
                    s->save();
                }
                s->next();
            }
            QPointer<FocusModePanel> left(panel);
            s->stop();
            settle();
            if (!left.isNull())
                delete left.data();
        }
        QDialog *d = FocusCallsDialog::showPracticeResult(doc, app);
        if (d == nullptr)
            return f;
        d->setObjectName(QStringLiteral("helpShotPractice"));
        d->show();
        settle();
        f.grab = d;
        d->resize(620, d->sizeHint().height());
        settle();
        f.callouts << mark(named(d, "practiceResultText"), 1) << mark(named(d, "practiceResultReport"), 2);
        for (Callout &c : f.callouts)
            c.place = Left;
        f.pad = QMargins(40, 0, 0, 0);
        return f;
    }, [=]() {
        if (QWidget *d = app->findChild<QWidget *>(QStringLiteral("helpShotPractice")))
            delete d;
        doc->programmer()->focusSession()->stop();
        endVenue();
        settle();
    } };

    /* Focus mode's save lamp: this light and another not saved. */
    list << Shot{ QStringLiteral("focus-mode-save-status"), [=]() {
        demoCalls();
        Frame f;
        FocusSession::Options o;
        o.calls = doc->programmer()->focusCalls()->sessionCalls();
        o.others = FocusSession::OthersDim;
        QString why;
        FocusModePanel *panel = FocusModePanel::startWith(doc, app, o, &why,
                                                          int(FocusSession::KeyboardInput));
        if (panel == nullptr)
            return f;
        FocusSession *s = doc->programmer()->focusSession();
        s->setFlashEnabled(false);
        s->nudge(1.5f, 0.0f);
        s->next();
        s->nudge(0.0f, -1.0f);
        panel->resize(700, 720);
        settle();
        QWidget *lamp = named(panel, "focusStatusLamp");
        QWidget *words = named(panel, "focusSaveStatus");
        f.grab = panel;
        if (lamp != nullptr && words != nullptr)
            f.crop = QRect(lamp->mapTo(panel, QPoint(0, 0)), lamp->size())
                     | QRect(words->mapTo(panel, QPoint(0, 0)), words->size());
        f.pad = QMargins(12, 12, 12, 12);
        return f;
    }, [=]() {
        doc->programmer()->focusSession()->stop();
        doc->resetModified();
        settle();
    } };

    /* Focus mode's own maps (lighting-studio.md, The controller map): the
       demo's movers aimed at Centre, RB held and the left stick pushed up
       and to the right; then the keyboard with Shift and Up held. */
    auto startFocusMode = [doc, app](FocusModePanel **out) {
        FocusSession::Options o;
        for (const FixtureGroup *g : doc->fixtureGroups())
            if (g->name() == QLatin1String("Movers"))
                o.fixtures = g->fixtureList();
        if (MonitorProperties *props = doc->monitorProperties())
            for (const StageTarget *t : props->stageTargets())
            {
                o.first.kind = FocusSession::Reference::Target;
                o.first.id = t->id();
            }
        o.others = FocusSession::OthersDim;
        QString why;
        *out = FocusModePanel::startWith(doc, app, o, &why, int(FocusSession::KeyboardInput));
        if (*out == nullptr)
            fprintf(stderr, "[HELPSHOT] Focus mode did not start: %s\n", qPrintable(why));
    };
    list << Shot{ QStringLiteral("focus-mode-controller-map"), [=]() {
        Frame f;
        FocusModePanel *panel = nullptr;
        startFocusMode(&panel);
        if (panel == nullptr)
            return f;
        panel->resize(700, 720);
        FocusControlMap *map = panel->controlMap();
        map->setMode(FocusControlMap::ControllerMap);
        xboxMap(map);
        map->setControlValue(GamepadRole::RB, 1.0f);
        map->setControlValue(GamepadRole::LeftX, 0.85f);
        map->setControlValue(GamepadRole::LeftY, 0.27f);
        settle();
        f.grab = map;
        return f;
    }, [=]() {
        doc->programmer()->focusSession()->stop();
        settle();
    } };
    // Q170: a DualShock 4 -- its own names and symbols, the touchpad (a
    // finger on it), the light bar in the lamp's colour.
    list << Shot{ QStringLiteral("focus-mode-playstation-map"), [=]() {
        Frame f;
        FocusModePanel *panel = nullptr;
        startFocusMode(&panel);
        if (panel == nullptr)
            return f;
        panel->resize(700, 720);
        FocusControlMap *map = panel->controlMap();
        map->setMode(FocusControlMap::ControllerMap);
        QMap<int, QString> all;
        for (int r = GamepadRole::A; r <= GamepadRole::TouchClick; ++r)
            all.insert(r, QString());
        map->setControls(all);
        map->setFamily(PadNames::DualShock4);
        map->setLightColour(ControllerScheme::savedColour());
        map->setControlValue(GamepadRole::TouchDown, 1.0f);
        map->setControlValue(GamepadRole::A, 1.0f);
        settle();
        f.grab = map;
        return f;
    }, [=]() {
        if (FocusModePanel *p = FocusModePanel::instance())
        {
            p->controlMap()->clearInput();
            p->controlMap()->setFamily(PadNames::Xbox);
        }
        doc->programmer()->focusSession()->stop();
        settle();
    } };
    list << Shot{ QStringLiteral("focus-mode-keyboard-map"), [=]() {
        Frame f;
        FocusModePanel *panel = nullptr;
        startFocusMode(&panel);
        if (panel == nullptr)
            return f;
        panel->resize(700, 720);
        FocusControlMap *map = panel->controlMap();
        map->setMode(FocusControlMap::KeyboardMap);
        map->setKeyDown(Qt::Key_Shift, true);
        map->setKeyDown(Qt::Key_Up, true);
        settle();
        f.grab = map;
        return f;
    }, [=]() {
        if (FocusModePanel *p = FocusModePanel::instance())
            p->controlMap()->clearInput();
        doc->programmer()->focusSession()->stop();
        settle();
    } };

    /* Pictures that were taken by hand (help audit, RC7): the Show Tree
       with a cue in its Workbench, Build ▸ Effects with its right-click
       menu over the designer, and the bench's Make a layer menu. */
    auto treeProduction = std::make_shared<quint32>(ShowTree::invalidId());
    /* Setup lights the Pars; Announcer adds the Movers, the Pars tracking.
       Selected: the Movers' layer in Announcer. False: not that demo show. */
    auto danceShow = [=](quint32 *cue, quint32 *layer) {
        ShowTreeController *st = doc->showTree();
        ShowTreeView *view = app->findChild<ShowTreeView *>();
        QLCPalette *cyan = palette(QStringLiteral("Cyan"));
        QLCPalette *white = palette(QStringLiteral("White"));
        QLCPalette *full = palette(QStringLiteral("Full"));
        QLCPalette *aim = palette(QStringLiteral("Aim: Centre"));
        FixtureGroup *pars = nullptr, *movers = nullptr;
        for (FixtureGroup *g : doc->fixtureGroups())
        {
            if (g->name() == QLatin1String("Pars"))
                pars = g;
            else if (g->name() == QLatin1String("Movers"))
                movers = g;
        }
        if (view == nullptr || cyan == nullptr || white == nullptr || full == nullptr
            || aim == nullptr || pars == nullptr || movers == nullptr)
            return false;
        auto look = [](const QString &key, quint32 paletteId) {
            ShowTree::Look l;
            l.key = key;
            l.palettes << paletteId;
            return l;
        };
        const quint32 prod = st->addProduction(QStringLiteral("Dance Show"));
        *treeProduction = prod;
        const quint32 cueList = st->addCueList(prod, QStringLiteral("Main"));
        const quint32 setup = st->addCueNumbered(cueList, QStringLiteral("1"), QStringLiteral("Setup"));
        const quint32 announcer = st->addCueNumbered(cueList, QStringLiteral("2"), QStringLiteral("Announcer"));
        ShowTree::Target washes;
        washes.groups << pars->id();
        const quint32 wl = st->addLayer(setup, washes);
        st->setLayerLook(setup, wl, look(ShowTree::KeyColour, cyan->id()));
        st->setLayerLook(setup, wl, look(ShowTree::KeyDimmer, full->id()));
        ShowTree::Target spots;
        spots.groups << movers->id();
        const quint32 ml = st->addLayer(announcer, spots);
        st->setLayerLook(announcer, ml, look(ShowTree::KeyColour, white->id()));
        st->setLayerLook(announcer, ml, look(ShowTree::KeyDimmer, full->id()));
        st->setLayerLook(announcer, ml, look(ShowTree::KeyPosition, aim->id()));
        showTab(view);
        view->selectNode(announcer);
        *cue = announcer;
        *layer = ml;
        return true;
    };
    list << Shot{ QStringLiteral("show-tree-workbench"), [=]() {
        Frame f;
        window();
        quint32 cue = 0, layer = 0;
        if (!danceShow(&cue, &layer))
            return f;
        app->findChild<ShowTreeView *>()->openInWorkbench(cue, layer);
        settle();
        doc->resetModified();       // the footer as for a saved show
        settle();
        f.grab = app;
        return f;
    }, [=]() {
        if (ShowTreeView *view = app->findChild<ShowTreeView *>())
            view->closeWorkbench();
        doc->showTree()->removeProduction(*treeProduction);
        doc->resetModified();
        settle();
    } };

    // Tab in the command line: the list over it, its second choice marked.
    list << Shot{ QStringLiteral("command-tab"), [=]() {
        Frame f;
        window();
        quint32 cue = 0, layer = 0;
        if (!danceShow(&cue, &layer))
            return f;
        settle();
        QLineEdit *line = app->findChild<ShowTreeView *>()->commandLine();
        line->setFocus();
        line->setText(QStringLiteral("Movers colour "));
        for (Qt::Key key : { Qt::Key_Tab, Qt::Key_Down, Qt::Key_Down })
        {
            QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
            QCoreApplication::sendEvent(line, &press);
        }
        settle();
        QWidget *popup = app->findChild<QWidget *>(QStringLiteral("commandList"));
        if (popup == nullptr || popup->isHidden())
            return f;
        f.grab = app;
        f.crop = QRect(popup->mapTo(app, QPoint(0, 0)), popup->size())
                     .united(QRect(line->mapTo(app, QPoint(0, 0)), line->size()))
                     .adjusted(-80, -40, 40, 10).intersected(app->rect());
        return f;
    }, [=]() {
        if (ShowTreeView *view = app->findChild<ShowTreeView *>())
            view->commandLine()->clear();
        doc->showTree()->removeProduction(*treeProduction);
        doc->resetModified();
        settle();
    } };

    list << Shot{ QStringLiteral("build-effects-menu"), [=]() {
        Frame f;
        window();
        if (pm == nullptr)
            return f;
        showTab(pm);
        QLCPalette *phaser = palette(QStringLiteral("Phaser per beat"));
        if (phaser == nullptr || !pm->designEffect(phaser->id()))
            return f;
        settle();
        QTreeWidgetItem *row = pm->m_effectsList->currentItem();
        if (row == nullptr)
            return f;
        QMenu *menu = pm->effectsContextMenu(row, pm);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        // Opened from the row, as a right-click there would.
        const QRect r = pm->m_effectsList->visualItemRect(row);
        const QPoint at = pm->m_effectsList->viewport()->mapTo(app, r.center());
        menu->popup(app->mapToGlobal(at));
        settle();
        menu->move(app->mapToGlobal(at));
        settle();
        f.grab = app;
        f.overlay = menu;
        f.overlayAt = at;
        return f;
    }, [=]() {
        if (QMenu *menu = app->findChild<QMenu *>(QStringLiteral("buildEffectsMenu")))
            menu->close();
        if (pm != nullptr)
        {
            pm->m_workbench->clear();
            pm->setSection(ProgrammingManager::ScenesSection);
        }
        doc->resetModified();
        settle();
    } };

    list << Shot{ QStringLiteral("make-a-layer"), [=]() {
        Frame f;
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());
        Function *scene = function(QStringLiteral("05 Stage Shape"));
        QLCPalette *phaser = palette(QStringLiteral("Phaser per beat"));
        if (pm == nullptr || scene == nullptr || phaser == nullptr)
            return f;
        // The bench, opened from the scene in the Workbench.
        Workbench::EffectRequest req;
        req.palette = phaser->id();
        req.fromScene = scene->id();
        pm->setSection(ProgrammingManager::EffectsSection);
        if (!pm->m_workbench->designEffect(req))
            return f;
        settle();
        QToolButton *make = qobject_cast<QToolButton *>(named(pm, "edMakeLayer"));
        if (make == nullptr || make->menu() == nullptr)
            return f;
        QMenu *menu = make->menu();
        // Above the button, its right edge on the button's, as it opens
        // at the foot of the window.
        menu->popup(make->mapToGlobal(QPoint(0, 0)));
        settle();
        const QSize size = menu->sizeHint();
        const QPoint at = make->mapTo(app, QPoint(make->width() - size.width(), -size.height()));
        menu->move(app->mapToGlobal(at));
        menu->resize(size);         // whole: the offscreen screen is narrower than the window
        settle();
        f.grab = app;
        f.overlay = menu;
        f.overlayAt = at;
        return f;
    }, [=]() {
        if (QMenu *menu = app->findChild<QMenu *>(QStringLiteral("edMakeLayerMenu")))
            menu->close();
        if (pm != nullptr)
        {
            pm->m_workbench->clear();
            pm->setSection(ProgrammingManager::ScenesSection);
        }
        doc->resetModified();
        settle();
    } };

    /* Power: the demo rig on two 20 A wall outlets, one each side of the
       stage, each fixture on the outlet of its own side (as it would be
       cabled), with a look up so the estimate has levels to read. */
    auto powerRig = [=]() {
        PowerDistribution *pd = doc->powerDistribution();
        pd->reset();
        const struct { const char *name; double x; } sides[] = {
            { "SR", 2.4 },
            { "SL", 11.6 } };
        for (const auto &side : sides)
        {
            PowerSource src;
            src.name = QString::fromLatin1(side.name);
            src.type = PowerSource::WallSocket;
            src.voltage = 120.0;
            src.placed = true;
            src.posX = side.x;
            src.posY = 6.6;
            PowerCircuit c;
            c.name = QStringLiteral("20 A");
            c.ratedAmps = 20.0;
            c.deratePercent = 80;
            src.circuits << c;
            pd->sources() << src;
        }
        MonitorProperties *props = doc->monitorProperties();
        for (Fixture *fx : doc->fixtures())
        {
            const QVector3D at = props->fixturePosition(fx->id(), 0, 0);
            pd->assignFixture(fx->id(), at.x() < 7000.0f ? 0 : 1, 0);
        }
        window();
        openScene(QStringLiteral("05 Stage Shape"), QString());   // the rig lit
        if (pm != NULL)
            pm->recomputePower();
        settle();
    };
    auto endPower = [=]() {
        doc->powerDistribution()->reset();
        if (pm != NULL)
            pm->recomputePower();
        doc->resetModified();
        settle();
    };

    // The circuits editor: each outlet's load against its breaker.
    list << Shot{ QStringLiteral("power-circuits"), [=]() {
        powerRig();
        Frame f;
        PowerDistributionDialog *d = new PowerDistributionDialog(doc, app);
        d->setObjectName(QStringLiteral("helpShotPower"));
        d->show();
        settle();
        d->resize(1240, 520);
        settle();
        // The outlets and their loads, the fixtures folded away; the first
        // outlet picked, so its properties show.
        if (QSplitter *split = d->findChild<QSplitter *>())
            split->setSizes(QList<int>() << 900 << 420);
        if (QTreeWidget *tree = d->findChild<PowerCircuitTree *>())
        {
            tree->collapseAll();
            if (tree->topLevelItemCount() > 0)
                tree->setCurrentItem(tree->topLevelItem(0));
        }
        settle();
        f.grab = d;
        return f;
    }, [=]() {
        if (QWidget *d = app->findChild<QWidget *>(QStringLiteral("helpShotPower")))
            d->deleteLater();
        endPower();
    } };

    // The footer's figure and the breakdown its tooltip gives.
    list << Shot{ QStringLiteral("power-footer"), [=]() {
        powerRig();
        Frame f;
        QLabel *chip = app->m_statusPowerLabel;
        if (chip == NULL || !chip->isVisible() || chip->toolTip().isEmpty())
        {
            fprintf(stderr, "[HELPSHOT] no power figure in the footer\n");
            return f;
        }
        QLabel *tip = new QLabel(chip->toolTip());
        tip->setObjectName(QStringLiteral("helpShotPowerTip"));
        tip->setWindowFlags(Qt::ToolTip);
        tip->setPalette(QToolTip::palette());
        tip->setFont(QToolTip::font());
        tip->setForegroundRole(QPalette::ToolTipText);
        tip->setBackgroundRole(QPalette::ToolTipBase);
        tip->setAutoFillBackground(true);
        tip->setMargin(6);
        tip->setFrameShape(QFrame::Box);
        tip->setWordWrap(true);
        tip->setFixedWidth(560);
        tip->adjustSize();
        tip->show();
        settle();
        const QPoint chipAt = chip->mapTo(app, QPoint(0, 0));
        const QSize ts = tip->size();
        const QPoint at(qMax(0, chipAt.x() + chip->width() - ts.width()), chipAt.y() - ts.height() - 4);
        f.grab = app;
        f.overlay = tip;
        f.overlayAt = at;
        const int left = qMax(0, qMin(at.x(), chipAt.x()) - 16);
        f.crop = QRect(left, at.y() - 12, app->width() - left, app->height() - (at.y() - 12));
        return f;
    }, [=]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->objectName() == QLatin1String("helpShotPowerTip"))
                w->deleteLater();
        endPower();
    } };

    // The plot's Power lens: every fixture in its outlet's colour.
    list << Shot{ QStringLiteral("power-lens"), [=]() {
        powerRig();
        Frame f;
        Monitor *mon = studio(MonitorGraphicsView::PovTop);
        if (mon == NULL || mon->m_overlayCombo == NULL)
            return f;
        mon->m_graphicsView->updatePowerSources();
        const int idx = mon->m_overlayCombo->findData(int(Monitor::ViewPower));
        mon->m_overlayCombo->setCurrentIndex(idx);
        mon->slotMapViewChanged(idx);
        settle();
        f.grab = app;
        return f;
    }, [=]() {
        if (Monitor *mon = Monitor::instance())
            if (mon->m_overlayCombo != NULL)
            {
                const int idx = mon->m_overlayCombo->findData(int(Monitor::ViewNormal));
                mon->m_overlayCombo->setCurrentIndex(idx);
                mon->slotMapViewChanged(idx);
            }
        endPower();
        if (Monitor *mon = Monitor::instance())
            mon->m_graphicsView->updatePowerSources();
        settle();
    } };

    return list;
}
