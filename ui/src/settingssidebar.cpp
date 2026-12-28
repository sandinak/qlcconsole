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

#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>

#include "settingssidebar.h"
#include "apputil.h"

namespace
{
enum Role
{
    IdRole = Qt::UserRole,
    HeadingRole,        ///< bool
    LineRole,           ///< a heading's quieter line
    ChangedRole         ///< a page's settings off their defaults
};

constexpr int kPicture = 17;
constexpr int kSide = 8;

/* One line drawing a page, on a 24 x 24 grid: "M x y" moves, "L x y" draws
   a line, "O x y r" a circle, "Z" closes. */
const struct { const char *id; const char *path; } kPictures[] = {
    { "appearance",  "O 12 12 9 M 12 3 L 12 21 M 12 8 L 20 8 M 12 12 L 21 12 M 12 16 L 20 16" },
    { "starting",    "M 5 4 L 16 4 L 19 7 L 19 20 L 5 20 Z M 8 4 L 8 9 L 15 9 L 15 4 M 8 20 L 8 14 L 16 14 L 16 20" },
    { "editing",     "M 4 20 L 5 16 L 16 5 L 19 8 L 8 19 Z M 14 7 L 17 10" },
    { "running",     "M 7 4.5 L 7 19.5 L 19 12 Z" },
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

class Delegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const int line = QFontMetrics(option.font).height();
        if (!index.data(HeadingRole).toBool())
            return QSize(0, qMax(line, kPicture) + 13);
        return QSize(0, line + QFontMetrics(quietFont(option.font)).height() + (index.row() > 0 ? 22 : 10));
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        // A heading can't be picked, which isn't a reason to grey it.
        QPalette pal = option.palette;
        pal.setCurrentColorGroup(QPalette::Active);
        const QRect at = option.rect.adjusted(kSide, 0, -kSide, 0);
        if (index.data(HeadingRole).toBool())
        {
            const QFont title = headingFont(option.font), quiet = quietFont(option.font);
            const QFontMetrics tm(title), qm(quiet);
            const int bottom = at.bottom() - 4;
            p->setFont(quiet);
            p->setPen(AppUtil::quietTextColor(pal));
            const QRect under(at.left(), bottom - qm.height(), at.width(), qm.height());
            // The end of a long file name says which one it is.
            p->drawText(under, Qt::AlignLeft | Qt::AlignVCenter,
                        qm.elidedText(index.data(LineRole).toString(), Qt::ElideMiddle, under.width()));
            p->setFont(title);
            p->setPen(pal.color(QPalette::WindowText));
            p->drawText(QRect(at.left(), under.top() - tm.height(), at.width(), tm.height()),
                        Qt::AlignLeft | Qt::AlignVCenter, index.data(Qt::DisplayRole).toString());
            p->restore();
            return;
        }

        const bool on = option.state & QStyle::State_Selected;
        const QRect box = option.rect.adjusted(4, 1, -4, -1);
        if (on || (option.state & QStyle::State_MouseOver))
        {
            QColor fill = on ? pal.color(QPalette::Highlight) : pal.color(QPalette::WindowText);
            if (!on)
                fill.setAlpha(20);
            p->setPen(Qt::NoPen);
            p->setBrush(fill);
            p->drawRoundedRect(box, 6, 6);
        }
        const QColor ink = on ? pal.color(QPalette::HighlightedText) : pal.color(QPalette::WindowText);
        const qreal ratio = option.widget != nullptr ? option.widget->devicePixelRatioF() : 1.0;
        p->drawPixmap(QPoint(at.left() + 2, at.center().y() - kPicture / 2),
                      SettingsSidebar::picture(index.data(IdRole).toString(), kPicture, ratio, ink));
        int right = at.right() - 2;
        const int changed = index.data(ChangedRole).toInt();
        if (changed > 0)
        {
            const QFont quiet = quietFont(option.font);
            const QFontMetrics qm(quiet);
            const QString words = SettingsSidebar::tr("%n changed", "", changed);
            const int width = qm.horizontalAdvance(words);
            p->setFont(quiet);
            p->setPen(on ? ink : AppUtil::quietTextColor(pal));
            p->drawText(QRect(right - width, at.top(), width + 1, at.height()), Qt::AlignVCenter, words);
            right -= width + 8;
        }
        const int left = at.left() + kPicture + 11;
        p->setFont(option.font);
        p->setPen(ink);
        p->drawText(QRect(left, at.top(), right - left, at.height()), Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(option.font).elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight,
                                                         right - left));
        if (option.state & QStyle::State_HasFocus && option.state & QStyle::State_KeyboardFocusChange)
        {
            p->setPen(QPen(ink, 1));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(QRectF(box).adjusted(1.5, 1.5, -1.5, -1.5), 5, 5);
        }
        p->restore();
    }
};
}

SettingsSidebar::SettingsSidebar(QWidget *parent)
    : QListWidget(parent)
{
    setObjectName(QStringLiteral("settingsPages"));
    setAccessibleName(tr("Settings pages"));
    setItemDelegate(new Delegate(this));
    setMouseTracking(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    connect(this, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item != nullptr && !item->data(HeadingRole).toBool())
            emit pageChosen(item->data(IdRole).toString());
    });
}

QListWidgetItem *SettingsSidebar::itemOf(const QString &id) const
{
    for (int i = 0; i < count(); ++i)
        if (item(i)->data(IdRole).toString() == id)
            return item(i);
    return nullptr;
}

void SettingsSidebar::addHeading(const QString &id, const QString &title)
{
    QListWidgetItem *it = new QListWidgetItem(title, this);
    it->setData(IdRole, id);
    it->setData(HeadingRole, true);
    it->setFlags(Qt::NoItemFlags);          // read, never picked; the arrows pass over it
}

void SettingsSidebar::setHeadingLine(const QString &id, const QString &line, const QString &tip)
{
    if (QListWidgetItem *it = itemOf(id))
    {
        it->setData(LineRole, line);
        it->setToolTip(tip);
        it->setData(Qt::AccessibleTextRole, QStringLiteral("%1, %2").arg(it->text(), line));
    }
}

QString SettingsSidebar::headingLine(const QString &id) const
{
    const QListWidgetItem *it = itemOf(id);
    return it != nullptr ? it->data(LineRole).toString() : QString();
}

QString SettingsSidebar::headingTip(const QString &id) const
{
    const QListWidgetItem *it = itemOf(id);
    return it != nullptr ? it->toolTip() : QString();
}

void SettingsSidebar::addPage(const QString &id, const QString &title)
{
    QListWidgetItem *it = new QListWidgetItem(title, this);
    it->setData(IdRole, id);
}

void SettingsSidebar::setChanged(const QString &id, int count)
{
    QListWidgetItem *it = itemOf(id);
    if (it == nullptr || it->data(ChangedRole).toInt() == count)
        return;
    it->setData(ChangedRole, count);
    it->setData(Qt::AccessibleTextRole,
                count > 0 ? QStringLiteral("%1, %2").arg(it->text(), tr("%n changed", "", count)) : it->text());
}

int SettingsSidebar::changedOf(const QString &id) const
{
    const QListWidgetItem *it = itemOf(id);
    return it != nullptr ? it->data(ChangedRole).toInt() : 0;
}

QString SettingsSidebar::currentPage() const
{
    const QListWidgetItem *it = currentItem();
    return it != nullptr ? it->data(IdRole).toString() : QString();
}

void SettingsSidebar::setCurrentPage(const QString &id)
{
    QListWidgetItem *it = itemOf(id);
    if (it == nullptr || it->data(HeadingRole).toBool())
    {
        setCurrentItem(nullptr);
        clearSelection();
        return;
    }
    setCurrentItem(it);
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
    for (int i = 0; i < count(); ++i)
        if (!item(i)->data(HeadingRole).toBool())
            widest = qMax(widest, m.horizontalAdvance(item(i)->text()));
    return QSize(widest + kPicture + m.horizontalAdvance(tr("%n changed", "", 10)) + 4 * kSide + 24, 400);
}
