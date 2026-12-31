/*
  qlcconsole
  settingssidebar.cpp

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

#include <QCursor>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>

#include "settingssidebar.h"
#include "fieldrow.h"
#include "showlevel.h"
#include "apputil.h"

namespace
{
enum Role
{
    IdRole = Qt::UserRole,
    KindRole,           ///< Kind
    LineRole,           ///< a top's quieter line
    ChangedRole,        ///< a page's settings off their defaults
    AdvancedRole        ///< a section only the Advanced level opens
};

enum Kind { TopRow, PageRow, SectionRow };

constexpr int kPicture = 17;
constexpr int kSide = 8;
constexpr int kIndent = 16;     ///< a step in, and the arrow's place
constexpr int kUnder = 4;       ///< under a top's line

/* One line drawing a page, on a 24 x 24 grid: "M x y" moves, "L x y" draws
   a line, "O x y r" a circle, "Z" closes. */
const struct { const char *id; const char *path; } kPictures[] = {
    { "appearance",  "O 12 12 9 M 12 3 L 12 21 M 12 8 L 20 8 M 12 12 L 21 12 M 12 16 L 20 16" },
    { "editing",     "M 4 20 L 5 16 L 16 5 L 19 8 L 8 19 Z M 14 7 L 17 10" },
    { "ai",          "M 4 5 L 20 5 L 20 16 L 10 16 L 6 20 L 6 16 L 4 16 Z M 8 10.5 L 16 10.5" },
    { "performance", "M 4 17 L 4.6 13.6 L 7 10.6 L 12 9 L 17 10.6 L 19.4 13.6 L 20 17 M 12 17 L 16 11.5" },
    { "network",     "M 9 3 L 15 3 L 15 8 L 9 8 Z M 3 16 L 9 16 L 9 21 L 3 21 Z M 15 16 L 21 16 L 21 21 L 15 21 Z "
                     "M 12 8 L 12 12 M 6 16 L 6 12 L 18 12 L 18 16" },
    { "surfaces",    "M 6 4 L 6 20 M 12 4 L 12 20 M 18 4 L 18 20 M 4 9 L 8 9 M 10 15 L 14 15 M 16 7 L 20 7" },
    { "updates",     "M 12 3 L 19 6 L 19 11 L 17.5 16 L 12 21 L 6.5 16 L 5 11 L 5 6 Z M 9 12 L 11 14 L 15 10" },
    { "operate",     "M 6 11 L 18 11 L 18 20 L 6 20 Z M 8.5 11 L 8.5 8 L 10 5.2 L 14 5.2 L 15.5 8 L 15.5 11" },
    { "output",      "M 9 3 L 15 3 L 16 9 L 8 9 Z M 8 9 L 4 20 M 16 9 L 20 20 M 12 12 L 12 20" },
    { "shownetwork", "M 12 21 L 7 14 L 6 10 L 8 5.5 L 12 4 L 16 5.5 L 18 10 L 17 14 Z O 12 10 2" },
    { "hazards",     "M 12 4 L 21 20 L 3 20 Z M 12 10 L 12 14 M 12 17 L 12 17.5" },
    { "crew",        "M 8 3 L 16 3 L 16 21 L 8 21 Z M 11 18 L 13 18" },
    { "teaching",    "M 2 9 L 12 5 L 22 9 L 12 13 Z M 6 11 L 6 16 L 12 18 L 18 16 L 18 11" },
    { "tabs",        "M 4 4 L 11 4 L 11 11 L 4 11 Z M 13 4 L 20 4 L 20 11 L 13 11 Z M 4 13 L 11 13 L 11 20 L 4 20 Z "
                     "M 13 13 L 20 13 L 20 20 L 13 20 Z" },
    { "webpages",    "M 3 5 L 21 5 L 21 19 L 3 19 Z M 3 9.5 L 21 9.5 M 6 7.2 L 7 7.2 M 9 7.2 L 10 7.2" },
};

QPainterPath pathOf(const QString &id)
{
    QPainterPath path;
    for (const auto &p : kPictures)
    {
        if (id != QLatin1String(p.id))
            continue;
        const QStringList words = QString::fromLatin1(p.path).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        auto number = [&words](int at) { return words.value(at).toDouble(); };
        for (int i = 0; i < words.size();)
        {
            const QString op = words.at(i);
            if (op == QLatin1String("Z"))
            {
                path.closeSubpath();
                i += 1;
            }
            else if (op == QLatin1String("O"))
            {
                path.addEllipse(QPointF(number(i + 1), number(i + 2)), number(i + 3), number(i + 3));
                i += 4;
            }
            else
            {
                const QPointF to(number(i + 1), number(i + 2));
                if (op == QLatin1String("M"))
                    path.moveTo(to);
                else
                    path.lineTo(to);
                i += 3;
            }
        }
    }
    return path;
}

QFont headingFont(QFont f)
{
    f.setBold(true);
    return f;
}

QFont quietFont(QFont f)
{
    if (f.pointSizeF() > 0)
        f.setPointSizeF(f.pointSizeF() * 0.92);
    return f;
}

/** Where a top's row has its name, and the quieter line under it */
QRect nameRect(const QRect &row, const QFont &font)
{
    const int quiet = QFontMetrics(quietFont(font)).height(), name = QFontMetrics(headingFont(font)).height();
    return QRect(row.left(), row.bottom() + 1 - kUnder - quiet - name, row.width(), name);
}

int kindOf(const QModelIndex &index)
{
    return index.data(KindRole).toInt();
}

class Delegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const int line = QFontMetrics(option.font).height();
        switch (kindOf(index))
        {
        case SectionRow: return QSize(0, line + 7);
        case PageRow: return QSize(0, qMax(line, kPicture) + 11);
        }
        // A little air between one top's pages and the next top.
        return QSize(0, QFontMetrics(headingFont(option.font)).height() + QFontMetrics(quietFont(option.font)).height()
                        + 2 * kUnder + (index.row() > 0 ? 8 : 0));
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QAbstractItemView *view = qobject_cast<const QAbstractItemView *>(option.widget);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QPalette pal = option.palette;
        pal.setCurrentColorGroup(QPalette::Active);
        const bool on = view != nullptr && view->currentIndex() == index;
        const QColor bright = on ? pal.color(QPalette::HighlightedText) : pal.color(QPalette::WindowText);
        const QColor soft = on ? bright : AppUtil::quietTextColor(pal);
        const QFont quiet = quietFont(option.font);
        const QFontMetrics qm(quiet);
        const int kind = kindOf(index);
        QRect at = option.rect.adjusted(4, 0, -kSide - 2, 0);
        QFont font = option.font;
        QColor ink = bright;
        if (kind == TopRow)
        {
            font = headingFont(font);
            at = nameRect(at, option.font);
            p->setFont(quiet);
            p->setPen(soft);
            // The end of a long file name says which one it is.
            p->drawText(QRect(at.left(), at.bottom() + 1, at.width(), qm.height()), Qt::AlignLeft | Qt::AlignVCenter,
                        qm.elidedText(index.data(LineRole).toString(), Qt::ElideMiddle, at.width()));
        }
        else if (kind == PageRow)
        {
            const qreal ratio = option.widget != nullptr ? option.widget->devicePixelRatioF() : 1.0;
            p->drawPixmap(QPoint(at.left(), at.center().y() - kPicture / 2),
                          SettingsSidebar::picture(index.data(IdRole).toString(), kPicture, ratio, ink));
            at.setLeft(at.left() + kPicture + 9);
        }
        else
        {
            // Under the pages' names, a top's sections too.
            at.setLeft(2 * kIndent + kPicture + 13);
            const bool advanced = index.data(AdvancedRole).toBool() && ShowLevel::instance()->applies();
            ink = advanced && !on ? AdvancedMark::ink(ShowLevel::instance()->level() == ShowLevel::Advanced) : soft;
        }
        const int changed = index.data(ChangedRole).toInt();
        if (changed > 0)
        {
            const QString words = SettingsSidebar::tr("%n changed", "", changed);
            const int width = qm.horizontalAdvance(words);
            p->setFont(quiet);
            p->setPen(soft);
            p->drawText(QRect(at.right() - width, at.top(), width + 1, at.height()), Qt::AlignVCenter, words);
            at.setRight(at.right() - width - 8);
        }
        p->setFont(font);
        p->setPen(ink);
        p->drawText(at, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(font).elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, at.width()));
        p->restore();
    }
};
}

SettingsSidebar::SettingsSidebar(QWidget *parent)
    : QTreeWidget(parent)
{
    setObjectName(QStringLiteral("settingsPages"));
    setAccessibleName(tr("Settings pages"));
    setColumnCount(1);
    setHeaderHidden(true);
    header()->setStretchLastSection(true);
    setIndentation(kIndent);
    setRootIsDecorated(true);
    setUniformRowHeights(false);
    setItemDelegate(new Delegate(this));
    setMouseTracking(true);
    /* The current row is the picked one, and drawn here: a style that paints
       a selection of its own would do it beside ours. */
    setSelectionMode(QAbstractItemView::NoSelection);
    setExpandsOnDoubleClick(false);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    connect(this, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (item == nullptr)
            return;
        unfold(currentSection().isEmpty() ? item : item->parent());
        emit pageChosen(currentPage(), currentSection());
    });
    connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) {
        if (item->data(0, IdRole).toString() == m_unfolded)
            m_unfolded.clear();
        pickPageOfHidden();
    });
    /* A section picked again scrolls its page back to it. */
    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        if (item == currentItem() && !currentSection().isEmpty())
            emit pageChosen(currentPage(), currentSection());
    });
    connect(ShowLevel::instance(), &ShowLevel::changed, viewport(), QOverload<>::of(&QWidget::update));
}

void SettingsSidebar::drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const bool on = currentIndex() == index;
    const bool over = viewport()->underMouse() && indexAt(viewport()->mapFromGlobal(QCursor::pos())) == index;
    if (on || over)
    {
        QPalette pal = palette();
        pal.setCurrentColorGroup(QPalette::Active);
        QRect box(0, option.rect.top(), viewport()->width(), option.rect.height());
        if (kindOf(index) == TopRow)
            box.setTop(nameRect(box, font()).top() - kUnder);
        box.adjust(4, 1, -4, -1);
        QColor fill = on ? pal.color(QPalette::Highlight) : pal.color(QPalette::WindowText);
        if (!on)
            fill.setAlpha(20);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(box, 6, 6);
        if (on && hasFocus())
        {
            painter->setPen(QPen(pal.color(QPalette::HighlightedText), 1));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(QRectF(box).adjusted(1.5, 1.5, -1.5, -1.5), 5, 5);
        }
        painter->restore();
    }
    QTreeWidget::drawRow(painter, option, index);
}

void SettingsSidebar::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const
{
    /* Drawn here: a style's own arrow is grey on the picked row, and level
       with a top's two lines instead of its name. */
    if (!model()->hasChildren(index))
        return;
    QRect slot(rect.right() + 1 - indentation(), rect.top(), indentation(), rect.height());
    if (kindOf(index) == TopRow)
        slot = nameRect(slot, font());
    QPalette pal = palette();
    pal.setCurrentColorGroup(QPalette::Active);
    const QPointF c = QRectF(slot).center() + QPointF(1, 0);
    QPolygonF arrow;
    if (isExpanded(index))
        arrow << c + QPointF(-3.5, -1.8) << c + QPointF(0, 1.8) << c + QPointF(3.5, -1.8);
    else
        arrow << c + QPointF(-1.8, -3.5) << c + QPointF(1.8, 0) << c + QPointF(-1.8, 3.5);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(pal.color(currentIndex() == index ? QPalette::HighlightedText : QPalette::WindowText), 1.6,
                         Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPolyline(arrow);
    painter->restore();
}

QTreeWidgetItem *SettingsSidebar::itemOf(const QString &id) const
{
    for (int i = 0; i < topLevelItemCount() && !id.isEmpty(); ++i)
    {
        QTreeWidgetItem *top = topLevelItem(i);
        if (top->data(0, IdRole).toString() == id)
            return top;
        for (int j = 0; j < top->childCount(); ++j)
            if (top->child(j)->data(0, KindRole).toInt() == PageRow && top->child(j)->data(0, IdRole).toString() == id)
                return top->child(j);
    }
    return nullptr;
}

QList<QTreeWidgetItem *> SettingsSidebar::sectionItems(const QTreeWidgetItem *page)
{
    QList<QTreeWidgetItem *> out;
    for (int i = 0; page != nullptr && i < page->childCount(); ++i)
        if (page->child(i)->data(0, KindRole).toInt() == SectionRow)
            out << page->child(i);
    return out;
}

void SettingsSidebar::addHeading(const QString &id, const QString &title)
{
    QTreeWidgetItem *it = new QTreeWidgetItem(this, { title });
    it->setData(0, IdRole, id);
    it->setData(0, KindRole, TopRow);
    it->setExpanded(true);
}

void SettingsSidebar::setHeadingLine(const QString &id, const QString &line, const QString &tip)
{
    if (QTreeWidgetItem *it = itemOf(id))
    {
        it->setData(0, LineRole, line);
        it->setToolTip(0, tip);
        it->setData(0, Qt::AccessibleTextRole, QStringLiteral("%1, %2").arg(it->text(0), line));
    }
}

QString SettingsSidebar::headingLine(const QString &id) const
{
    const QTreeWidgetItem *it = itemOf(id);
    return it != nullptr ? it->data(0, LineRole).toString() : QString();
}

QString SettingsSidebar::headingTip(const QString &id) const
{
    const QTreeWidgetItem *it = itemOf(id);
    return it != nullptr ? it->toolTip(0) : QString();
}

void SettingsSidebar::addPage(const QString &id, const QString &title)
{
    Q_ASSERT(topLevelItemCount() > 0);
    QTreeWidgetItem *top = topLevelItem(topLevelItemCount() - 1);
    QTreeWidgetItem *it = new QTreeWidgetItem(top, { title });
    it->setData(0, IdRole, id);
    it->setData(0, KindRole, PageRow);
    top->setExpanded(true);
}

void SettingsSidebar::setChanged(const QString &id, int count)
{
    QTreeWidgetItem *it = itemOf(id);
    if (it == nullptr || it->data(0, ChangedRole).toInt() == count)
        return;
    it->setData(0, ChangedRole, count);
    it->setData(0, Qt::AccessibleTextRole,
                count > 0 ? QStringLiteral("%1, %2").arg(it->text(0), tr("%n changed", "", count)) : it->text(0));
}

int SettingsSidebar::changedOf(const QString &id) const
{
    const QTreeWidgetItem *it = itemOf(id);
    return it != nullptr ? it->data(0, ChangedRole).toInt() : 0;
}

void SettingsSidebar::setSections(const QString &id, const QList<Section> &sections)
{
    QTreeWidgetItem *page = itemOf(id);
    if (page == nullptr)
        return;
    const bool top = page->parent() == nullptr;
    const QList<Section> want = top || sections.size() > 1 ? sections : QList<Section>();
    QList<Section> have;
    for (const QTreeWidgetItem *it : sectionItems(page))
        have << Section{ it->data(0, IdRole).toString(), it->text(0), it->data(0, AdvancedRole).toBool() };
    if (have == want)
        return;
    const QString picked = currentPage() == id ? currentSection() : QString();
    {
        const QSignalBlocker quiet(this);
        qDeleteAll(sectionItems(page));
        int at = 0;
        for (const Section &s : want)
        {
            QTreeWidgetItem *it = new QTreeWidgetItem(QStringList(s.title));
            page->insertChild(at++, it);
            it->setData(0, IdRole, s.name);
            it->setData(0, KindRole, SectionRow);
            it->setData(0, AdvancedRole, s.advanced);
            if (s.advanced)
                it->setData(0, Qt::AccessibleTextRole, tr("%1, Advanced").arg(s.title));
        }
    }
    if (!picked.isEmpty())
        setCurrentPage(id, picked);
}

QStringList SettingsSidebar::sectionsOf(const QString &id) const
{
    QStringList out;
    for (const QTreeWidgetItem *it : sectionItems(itemOf(id)))
        out << it->data(0, IdRole).toString();
    return out;
}

QString SettingsSidebar::currentPage() const
{
    const QTreeWidgetItem *it = currentItem();
    if (it != nullptr && it->data(0, KindRole).toInt() == SectionRow)
        it = it->parent();
    return it != nullptr ? it->data(0, IdRole).toString() : QString();
}

QString SettingsSidebar::currentSection() const
{
    const QTreeWidgetItem *it = currentItem();
    return it != nullptr && it->data(0, KindRole).toInt() == SectionRow ? it->data(0, IdRole).toString() : QString();
}

void SettingsSidebar::setCurrentPage(const QString &id, const QString &section)
{
    QTreeWidgetItem *it = itemOf(id);
    if (it == nullptr)
    {
        setCurrentItem(nullptr);
        return;
    }
    unfold(it);
    for (QTreeWidgetItem *s : sectionItems(it))
        if (s->data(0, IdRole).toString() == section)
            it = s;
    setCurrentItem(it);
}

void SettingsSidebar::unfold(QTreeWidgetItem *page)
{
    const QString id = page->data(0, IdRole).toString();
    // The tops stay as they are left, but for one the page is hidden in.
    if (page->parent() != nullptr)
        page->parent()->setExpanded(true);
    if (id == m_unfolded)
        return;
    if (QTreeWidgetItem *was = itemOf(m_unfolded))
        was->setExpanded(false);
    // One open already was opened by hand, and stays when another is picked.
    m_unfolded = page->parent() == nullptr || page->isExpanded() ? QString() : id;
    if (page->parent() != nullptr)
        page->setExpanded(true);
}

void SettingsSidebar::unfoldAll()
{
    m_unfolded.clear();
    expandAll();
}

void SettingsSidebar::foldAll()
{
    m_unfolded.clear();
    collapseAll();
    pickPageOfHidden();
}

void SettingsSidebar::pickPageOfHidden()
{
    if (currentSection().isEmpty() || currentItem()->parent()->isExpanded())
        return;
    QTreeWidgetItem *page = currentItem()->parent();
    // What is shown on the right stays as it is.
    const QSignalBlocker quiet(this);
    setCurrentItem(page);
    viewport()->update();
}

QPixmap SettingsSidebar::picture(const QString &id, int size, qreal ratio, const QColor &ink)
{
    const QPainterPath path = pathOf(id);
    if (path.isEmpty())
        return QPixmap();
    QPixmap pix(qRound(size * ratio), qRound(size * ratio));
    pix.setDevicePixelRatio(ratio);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24.0, size / 24.0);
    p.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    return pix;
}

QSize SettingsSidebar::sizeHint() const
{
    // Room for the longest page with "10 changed" beside it.
    const QFontMetrics m(font());
    int widest = 0;
    for (int i = 0; i < topLevelItemCount(); ++i)
        for (int j = 0; j < topLevelItem(i)->childCount(); ++j)
            if (topLevelItem(i)->child(j)->data(0, KindRole).toInt() == PageRow)
                widest = qMax(widest, m.horizontalAdvance(topLevelItem(i)->child(j)->text(0)));
    return QSize(widest + 2 * kIndent + kPicture + m.horizontalAdvance(tr("%n changed", "", 10)) + 4 * kSide + 24, 400);
}
