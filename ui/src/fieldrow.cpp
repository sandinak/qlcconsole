/*
  Q Light Controller Plus
  fieldrow.cpp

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
#include <QComboBox>
#include <QEvent>
#include <QLayout>
#include <QStyle>
#include <QTextDocument>
#include <QtMath>

#include "fieldrow.h"
#include "showlevel.h"
#include "statecolours.h"

/****************************************************************************
 * The Advanced mark
 ****************************************************************************/

AdvancedMark::AdvancedMark(QWidget *name)
    : QObject(name)
    , m_name(name)
{
    name->installEventFilter(this);
    connect(StateColours::instance(), &StateColours::changed, this, &AdvancedMark::apply);
    connect(ShowLevel::instance(), &ShowLevel::changed, this, &AdvancedMark::apply);
    apply();
}

AdvancedMark *AdvancedMark::put(QWidget *name)
{
    if (name == nullptr)
        return nullptr;
    if (AdvancedMark *have = name->findChild<AdvancedMark *>(QString(), Qt::FindDirectChildrenOnly))
        return have;
    return new AdvancedMark(name);
}

bool AdvancedMark::isMarked(const QWidget *name)
{
    return name != nullptr && name->findChild<AdvancedMark *>(QString(), Qt::FindDirectChildrenOnly) != nullptr;
}

QString AdvancedMark::foldedTip(const QString &what)
{
    return tr("Advanced: %1. Folded at Standard (View ▸ Workspace).").arg(what);
}

QColor AdvancedMark::ink()
{
    /* Against the theme just set, not the name's own palette: on a tab not
       shown yet that is still the last theme's (dark teal on dark). */
    return StateColours::text(StateColours::Advanced);
}

void AdvancedMark::apply()
{
    if (m_applying)
        return;
    m_applying = true;
    // Unset first: the page's own colours, for this theme.
    m_name->setPalette(QPalette());
    if (ShowLevel::instance()->applies())
    {
        QPalette pal;
        // Greyed: the same teal, half way into the page, so a control that
        // can't be used doesn't look like one that can.
        const QColor on = ink(), page = QApplication::palette().color(QPalette::Window);
        const QColor off = QColor::fromRgbF((on.redF() + page.redF()) / 2, (on.greenF() + page.greenF()) / 2,
                                            (on.blueF() + page.blueF()) / 2);
        for (QPalette::ColorRole role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        {
            pal.setColor(role, on);
            pal.setColor(QPalette::Disabled, role, off);
        }
        m_name->setPalette(pal);
    }
    m_applying = false;
}

bool AdvancedMark::eventFilter(QObject *watched, QEvent *event)
{
    /* The page's colours changed under it (macOS going dark), or the window's
       stylesheet was set again: that puts back the palette the name had when
       it was first polished, the last theme's. */
    if (watched == m_name && !m_applying
        && (event->type() == QEvent::ApplicationPaletteChange
            || (event->type() == QEvent::PaletteChange && ShowLevel::instance()->applies()
                && m_name->palette().color(QPalette::Active, QPalette::WindowText) != ink())))
        apply();
    return QObject::eventFilter(watched, event);
}

/****************************************************************************
 * A field's name
 ****************************************************************************/

FieldLabel::FieldLabel(const QString &name, QWidget *parent)
    : QLabel(name, parent)
    , m_name(name)
{
    refresh();
}

FieldLabel *FieldLabel::heading(const QString &name, QWidget *parent)
{
    FieldLabel *l = new FieldLabel(name, parent);
    QFont f = l->font();
    f.setWeight(QFont::DemiBold);
    l->setFont(f);
    return l;
}

void FieldLabel::setName(const QString &name)
{
    m_name = name;
    refresh();
}

void FieldLabel::setAdvanced(const QString &what)
{
    m_advanced = what;
    AdvancedMark::put(this);
    refresh();
}

void FieldLabel::setChanged(bool changed, const QString &tip)
{
    m_changed = changed;
    m_changedTip = tip;
    refresh();
}

void FieldLabel::follow(QWidget *field)
{
    if (!m_field.isNull())
        m_field->removeEventFilter(this);
    m_field = field;
    if (field != nullptr)
        field->installEventFilter(this);
    refresh();
}

bool FieldLabel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_field && event->type() == QEvent::ToolTipChange)
        refresh();
    return QLabel::eventFilter(watched, event);
}

void FieldLabel::refresh()
{
    setText(m_changed ? tr("%1 ●").arg(m_name) : m_name);
    setAccessibleName(isAdvanced() ? tr("%1, Advanced").arg(m_name) : m_name);
    // What it is for, then that it is set. The control itself says the rest.
    QStringList tip;
    if (isAdvanced())
        tip << AdvancedMark::foldedTip(m_advanced);
    else if (!m_field.isNull() && !(m_changed && !m_changedTip.isEmpty()))
        tip << m_field->toolTip();
    if (m_changed)
        tip << m_changedTip;
    tip.removeAll(QString());
    setToolTip(tip.join(QStringLiteral("\n\n")));
}

/****************************************************************************
 * The flow
 ****************************************************************************/

namespace
{
const int kFieldGap = 16;       // between a field and the next one's name
const int kNameGap = 6;         // between a name and its field
const int kLineGap = 6;         // between two lines of a row

/* As wide as the words of a line that may wrap want to be: a wrapping
   QLabel's own hint is a block of a pleasing shape, never one line. */
int wordsWidth(const QLabel *l)
{
    const QMargins m = l->contentsMargins();
    int w = 0;
    if (l->textFormat() == Qt::RichText || (l->textFormat() == Qt::AutoText && Qt::mightBeRichText(l->text())))
    {
        QTextDocument doc;
        doc.setDefaultFont(l->font());
        doc.setDocumentMargin(0);
        doc.setHtml(l->text());
        w = qCeil(doc.idealWidth());
    }
    else
        for (const QString &line : l->text().split(QLatin1Char('\n')))
            w = qMax(w, l->fontMetrics().horizontalAdvance(line));
    return w + m.left() + m.right() + 2 * l->margin() + 2;
}

int naturalWidthOf(const QLayoutItem *item)
{
    QWidget *w = const_cast<QLayoutItem *>(item)->widget();
    if (const FieldRow *row = qobject_cast<const FieldRow *>(w))
        return row->naturalWidth();
    if (const QLabel *l = qobject_cast<const QLabel *>(w))
        if (l->wordWrap())
            return wordsWidth(l);
    return item->sizeHint().width();
}

/* How tall a field's first line is: what its name stands level with. */
int firstLineOf(const QLayoutItem *item)
{
    QWidget *w = const_cast<QLayoutItem *>(item)->widget();
    if (const FieldRow *row = qobject_cast<const FieldRow *>(w))
        return row->firstLineHeight();
    if (const QLabel *l = qobject_cast<const QLabel *>(w))
        return l->fontMetrics().height();
    // A few lines in a box of their own (a sentence over a list).
    if (item->hasHeightForWidth())
        return w->fontMetrics().height();
    return item->sizeHint().height();
}
} // namespace

/* A FieldRow's layout: names and fields in pairs, wrapped as words are. */
class FieldFlow final : public QLayout
{
public:
    struct Cell
    {
        QLayoutItem *name = nullptr;        // none: the field says it
        QLayoutItem *field = nullptr;
        FieldRow::Width width = FieldRow::Natural;
    };

    explicit FieldFlow(QWidget *parent)
        : QLayout(parent)
    {
        setContentsMargins(0, 0, 0, 0);
    }
    ~FieldFlow() override
    {
        for (const Cell &c : std::as_const(m_cells))
        {
            delete c.name;
            delete c.field;
        }
    }

    void addCell(QWidget *name, QWidget *field, FieldRow::Width width)
    {
        Cell c;
        if (name != nullptr)
        {
            addChildWidget(name);
            c.name = new QWidgetItem(name);
        }
        addChildWidget(field);
        c.field = new QWidgetItem(field);
        c.width = width;
        m_cells << c;
        invalidate();
    }
    const QList<Cell> &cells() const { return m_cells; }

    void addItem(QLayoutItem *item) override
    {
        Cell c;
        c.field = item;
        m_cells << c;
        invalidate();
    }
    int count() const override
    {
        int n = 0;
        for (const Cell &c : m_cells)
            n += c.name != nullptr ? 2 : 1;
        return n;
    }
    QLayoutItem *itemAt(int index) const override
    {
        for (const Cell &c : m_cells)
        {
            if (c.name != nullptr && index-- == 0)
                return c.name;
            if (index-- == 0)
                return c.field;
        }
        return nullptr;
    }
    QLayoutItem *takeAt(int index) override
    {
        for (int i = 0; i < m_cells.count(); ++i)
        {
            Cell &c = m_cells[i];
            if (c.name != nullptr && index-- == 0)
            {
                QLayoutItem *taken = c.name;
                c.name = nullptr;
                invalidate();
                return taken;
            }
            if (index-- == 0)
            {
                // Its name stays, for the caller to take next, as a cell of its own.
                QLayoutItem *taken = c.field;
                c.field = c.name;
                c.name = nullptr;
                if (c.field == nullptr)
                    m_cells.removeAt(i);
                invalidate();
                return taken;
            }
        }
        return nullptr;
    }

    Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    QSize sizeHint() const override
    {
        const int w = naturalWidth();
        return QSize(w, heightForWidth(w));
    }
    QSize minimumSize() const override
    {
        // A line holds at least one field, whole, with its name.
        int w = 0, h = 0;
        for (const Cell &c : m_cells)
        {
            if (c.field->isEmpty())
                continue;
            w = qMax(w, nameWidth(c) + c.field->minimumSize().width());
            h = qMax(h, firstLineOf(c.field));
        }
        return QSize(w, h);
    }
    void setGeometry(const QRect &rect) override
    {
        QLayout::setGeometry(rect);
        arrange(rect, true);
    }

    int naturalWidth() const
    {
        int w = 0;
        for (const Cell &c : m_cells)
            if (!c.field->isEmpty() && c.width != FieldRow::Line)
                w += (w > 0 ? kFieldGap : 0) + nameWidth(c) + naturalWidthOf(c.field);
        return w;
    }

    int firstLineHeight() const
    {
        int h = 0;
        for (const Cell &c : m_cells)
        {
            if (c.field->isEmpty())
                continue;
            if (h > 0 && c.width == FieldRow::Line)
                break;
            h = qMax(h, firstLineOf(c.field));
            if (c.width == FieldRow::Line)
                break;
        }
        return h;
    }

private:
    static int nameWidth(const Cell &c)
    {
        return c.name != nullptr ? c.name->sizeHint().width() + kNameGap : 0;
    }

    struct Placed
    {
        const Cell *cell;
        int width;          // name, gap and field
    };

    /* One line of cells at @a y; how tall it is. */
    int placeLine(QList<Placed> line, const QRect &rect, int y, bool apply) const
    {
        int used = -kFieldGap, growers = 0;
        for (const Placed &p : std::as_const(line))
        {
            used += kFieldGap + p.width;
            growers += p.cell->width == FieldRow::Grow ? 1 : 0;
        }
        int slack = rect.width() - used;
        for (Placed &p : line)
            if (p.cell->width == FieldRow::Grow && growers > 0 && slack > 0)
            {
                const int more = slack / growers--;
                p.width += more;
                slack -= more;
            }

        int first = 0;      // what the names and one-line fields centre on
        for (const Placed &p : std::as_const(line))
        {
            first = qMax(first, firstLineOf(p.cell->field));
            if (p.cell->name != nullptr)
                first = qMax(first, p.cell->name->sizeHint().height());
        }
        int height = first, x = 0;
        for (const Placed &p : std::as_const(line))
        {
            const int nw = nameWidth(*p.cell);
            const int fw = qMax(0, p.width - nw);
            const int fh = p.cell->field->hasHeightForWidth() ? p.cell->field->heightForWidth(fw)
                                                              : p.cell->field->sizeHint().height();
            const int ft = (first - firstLineOf(p.cell->field)) / 2;
            height = qMax(height, ft + fh);
            if (apply)
            {
                if (p.cell->name != nullptr)
                {
                    const int nh = p.cell->name->sizeHint().height();
                    p.cell->name->setGeometry(visual(QRect(x, y + (first - nh) / 2, nw - kNameGap, nh), rect));
                }
                p.cell->field->setGeometry(visual(QRect(x + nw, y + ft, fw, fh), rect));
            }
            x += p.width + kFieldGap;
        }
        return height;
    }

    QRect visual(const QRect &r, const QRect &in) const
    {
        const Qt::LayoutDirection dir = parentWidget() != nullptr ? parentWidget()->layoutDirection()
                                                                  : Qt::LeftToRight;
        return QStyle::visualRect(dir, in, r.translated(in.x(), 0));
    }

    int arrange(const QRect &rect, bool apply) const
    {
        int y = rect.y();
        QList<Placed> line;
        int x = 0;
        bool any = false;
        auto end = [&]() {
            if (line.isEmpty())
                return;
            y += (any ? kLineGap : 0);
            y += placeLine(line, rect, y, apply);
            any = true;
            line.clear();
            x = 0;
        };
        for (const Cell &c : m_cells)
        {
            if (c.field->isEmpty())
                continue;
            const int nw = nameWidth(c);
            // As wide as it likes, never wider than the row, never cut.
            const int least = nw + c.field->minimumSize().width();
            int w = c.width == FieldRow::Line ? rect.width() : qMin(nw + naturalWidthOf(c.field), rect.width());
            w = qMax(w, least);
            if (c.width == FieldRow::Line || (!line.isEmpty() && x + kFieldGap + w > rect.width()))
                end();
            x += (line.isEmpty() ? 0 : kFieldGap) + w;
            line << Placed{ &c, w };
            if (c.width == FieldRow::Line)
                end();
        }
        end();
        return y - rect.y();
    }

    QList<Cell> m_cells;
};

/****************************************************************************
 * A row of fields
 ****************************************************************************/

FieldRow::FieldRow(QWidget *parent)
    : QWidget(parent)
    , m_flow(new FieldFlow(this))
{
    // As wide as the page, as tall as its lines: a page's spare height never
    // spreads a row out.
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

void FieldRow::setHeading(FieldLabel *heading)
{
    m_heading = heading;
    heading->setAlignment(Qt::AlignLeading | Qt::AlignTop);
    levelHeading();
}

FieldLabel *FieldRow::add(const QString &name, QWidget *field, Width width)
{
    FieldLabel *label = nullptr;
    if (!name.isEmpty())
    {
        label = new FieldLabel(name, this);
        label->setBuddy(field);
        label->follow(field);
    }
    m_flow->addCell(label, field, width);
    return label;
}

QList<QWidget *> FieldRow::fields() const
{
    QList<QWidget *> out;
    for (const FieldFlow::Cell &c : m_flow->cells())
        if (c.field->widget() != nullptr)
            out << c.field->widget();
    return out;
}

FieldLabel *FieldRow::labelOf(const QWidget *field) const
{
    for (const FieldFlow::Cell &c : m_flow->cells())
        if (c.field->widget() == field)
            return c.name != nullptr ? qobject_cast<FieldLabel *>(c.name->widget()) : nullptr;
    return nullptr;
}

void FieldRow::setFieldShown(QWidget *field, bool shown)
{
    if (FieldLabel *label = labelOf(field))
        label->setVisible(shown);
    field->setVisible(shown);
}

bool FieldRow::anyShown() const
{
    for (const QWidget *f : fields())
        if (!f->isHidden())
            return true;
    return false;
}

int FieldRow::naturalWidth() const
{
    return m_flow->naturalWidth();
}

int FieldRow::firstLineHeight() const
{
    return m_flow->firstLineHeight();
}

void FieldRow::sizeToItems(QComboBox *combo, int least, int most)
{
    combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    combo->setMinimumContentsLength(least);
    combo->setMaximumWidth(most);
}

bool FieldRow::event(QEvent *event)
{
    const bool done = QWidget::event(event);
    /* A form on the Mac gives a row the height it needs at full width, so a
       row that wrapped lost its last line (as WrapFitter in showtreeview.cpp):
       it says the height it needs at the width it has. */
    if (event->type() == QEvent::Resize || event->type() == QEvent::Show || event->type() == QEvent::LayoutRequest)
        fitHeight();
    return done;
}

void FieldRow::fitHeight()
{
    if (width() <= 0)
        return;
    const int h = m_flow->heightForWidth(width());
    if (h != minimumHeight())
        setMinimumHeight(h);
    levelHeading();
}

/* A form centres a name on the first 30 px or so of its row: right beside one
   line of fields, 5 px low beside two. */
void FieldRow::levelHeading()
{
    if (m_heading.isNull())
        return;
    for (const FieldFlow::Cell &c : m_flow->cells())
    {
        if (c.field->isEmpty())
            continue;
        const int middle = c.name != nullptr ? c.name->geometry().center().y()
                                             : c.field->geometry().top() + firstLineOf(c.field) / 2;
        const int top = qMax(0, middle - m_heading->fontMetrics().height() / 2);
        if (top != m_heading->contentsMargins().top())
            m_heading->setContentsMargins(0, top, 0, 0);
        return;
    }
}
