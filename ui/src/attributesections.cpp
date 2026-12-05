/*
  Q Light Controller Plus
  attributesections.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QPaintEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPalette>
#include <QLabel>
#include <QStyle>
#include <climits>

#include "attributesections.h"
#include "showtreemodel.h"
#include "itemicons.h"

using namespace ShowTree;

namespace AttributeSections
{

namespace
{

/** The section's icon, drawn at paint time: a theme change redraws a
 *  painted one (Beam's) in the new ink without a rebuild. */
class SectionIcon final : public QWidget
{
public:
    SectionIcon(const QIcon &icon, QWidget *parent) : QWidget(parent), m_icon(icon)
    {
        setFixedSize(iconSize(), iconSize());
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_icon.isNull())
            return;
        QPainter p(this);
        m_icon.paint(&p, rect());
    }

private:
    QIcon m_icon;
};

QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

} // namespace

Kind kindOf(const QString &key)
{
    if (isEffectKey(key))
        return Effect;
    if (key == KeyColour)
        return Colour;
    if (key == KeyDimmer)
        return Dimmer;
    if (key == KeyPosition || key.startsWith(KeyPosition + QLatin1Char('.')))
        return Position;
    if (key == KeyGobo)
        return Gobo;
    if (key.startsWith(QLatin1String("Beam.")))
        return Beam;
    if (key == KeyShutter)
        return Shutter;
    return Other;
}

QString name(Kind kind)
{
    switch (kind)
    {
        case Colour:   return QStringLiteral("colour");
        case Dimmer:   return QStringLiteral("dimmer");
        case Position: return QStringLiteral("position");
        case Gobo:     return QStringLiteral("gobo");
        case Beam:     return QStringLiteral("beam");
        case Shutter:  return QStringLiteral("shutter");
        case Effect:   return QStringLiteral("effect");
        case Other:    break;
    }
    return QStringLiteral("other");
}

QString title(Kind kind)
{
    switch (kind)
    {
        case Colour:   return QCoreApplication::translate("AttributeSections", "Colour");
        case Dimmer:   return QCoreApplication::translate("AttributeSections", "Dimmer");
        case Position: return QCoreApplication::translate("AttributeSections", "Position");
        case Gobo:     return QCoreApplication::translate("AttributeSections", "Gobo");
        case Beam:     return QCoreApplication::translate("AttributeSections", "Beam");
        case Shutter:  return QCoreApplication::translate("AttributeSections", "Shutter");
        case Effect:   return QCoreApplication::translate("AttributeSections", "Effect");
        case Other:    break;
    }
    return QString();
}

QIcon icon(Kind kind)
{
    // The stock channel-group icons the palettes of each type already use
    // (QLCPalette::iconResource()); Beam's is drawn, as its stock cone is
    // black and goes missing on a dark theme.
    switch (kind)
    {
        case Colour:   return QIcon(QStringLiteral(":/colorwheel.png"));
        case Dimmer:   return QIcon(QStringLiteral(":/intensity.png"));
        case Position: return QIcon(QStringLiteral(":/position.png"));
        case Gobo:     return QIcon(QStringLiteral(":/gobo.png"));
        case Beam:     return ItemIcons::beamIcon();
        case Shutter:  return QIcon(QStringLiteral(":/shutter.png"));
        case Effect:   return QIcon(QStringLiteral(":/script.png"));
        case Other:    break;
    }
    return QIcon();
}

bool needsHeaderRow(const QString &key)
{
    return kindOf(key) == Beam;
}

bool isChildKey(const QString &key)
{
    return isLineParamKey(key) || key == KeyFormation || kindOf(key) == Beam;
}

QColor bandColour(const QPalette &pal, int index)
{
    /* Window a step toward its text: on a light theme a little darker, on
       a dark one a little lighter. The two alternate, so neighbours differ
       even where there is no gap between them. */
    return mix(pal.color(QPalette::Window), pal.color(QPalette::WindowText), index % 2 == 0 ? 0.05 : 0.10);
}

int iconSize()
{
    return 16;
}

int childIndent()
{
    // Past the title's text (icon + gap), then the inset.
    return iconSize() + 6 + 8;
}

QWidget *titleCell(QWidget *parent, QLabel *label, Kind kind, int band)
{
    QWidget *cell = new QWidget(parent);
    cell->setObjectName(QStringLiteral("stSection:%1").arg(name(kind)));
    cell->setProperty("sectionKind", name(kind));
    cell->setProperty("sectionBand", band);
    QHBoxLayout *h = new QHBoxLayout(cell);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);
    SectionIcon *ic = new SectionIcon(icon(kind), cell);
    ic->setObjectName(QStringLiteral("stSectionIcon"));
    ic->setProperty("sectionKind", name(kind));
    ic->setProperty("hasIcon", !icon(kind).isNull());
    h->addWidget(ic, 0, Qt::AlignVCenter);
    label->setParent(cell);
    label->setText(label->text().trimmed());
    QFont bold = label->font();
    bold.setBold(true);
    label->setFont(bold);
    h->addWidget(label, 1);
    return cell;
}

void makeChild(QLabel *label)
{
    label->setText(label->text().trimmed());
    label->setIndent(childIndent());
    label->setProperty("sectionChild", true);
}

/****************************************************************************
 * Bands
 ****************************************************************************/

Bands::Bands(QWidget *host, QGridLayout *grid)
    : QObject(host)
    , m_host(host)
    , m_grid(grid)
{
    host->installEventFilter(this);
}

void Bands::clear()
{
    m_sections.clear();
    if (!m_host.isNull())
        m_host->update();
}

int Bands::start(int row, Kind kind)
{
    if (!m_sections.isEmpty() && m_sections.last().last < m_sections.last().first)
        m_sections.last().last = row - 1;
    m_sections << Section{ row, -1, kind };
    return m_sections.count() - 1;
}

void Bands::finish(int row)
{
    if (!m_sections.isEmpty() && m_sections.last().last < m_sections.last().first)
        m_sections.last().last = row - 1;
    if (!m_host.isNull())
        m_host->update();
}

QRect Bands::bandRect(int index) const
{
    if (m_host.isNull() || index < 0 || index >= m_sections.count())
        return QRect();
    const Section &s = m_sections.at(index);
    if (s.last < s.first)
        return QRect();
    /* Where its rows' widgets are -- not cellRect(): with word-wrapped rows
       the grid's height-for-width pass for another width leaves cellRect()'s
       row positions at 0. */
    int top = INT_MAX, bottom = INT_MIN;
    for (int r = s.first; r <= s.last && r < m_grid->rowCount(); ++r)
        for (int c = 0; c < m_grid->columnCount(); ++c)
        {
            QLayoutItem *item = m_grid->itemAtPosition(r, c);
            if (item == nullptr || item->isEmpty())
                continue;
            const QRect g = item->geometry();
            top = qMin(top, g.top());
            bottom = qMax(bottom, g.bottom());
        }
    if (top > bottom)
        return QRect();
    // Into the spacing around it, short of the next band's by a hair: the
    // page shows between them.
    const int vs = qMax(0, m_grid->verticalSpacing());
    const int pad = qMax(0, vs / 2 - 1);
    const QMargins m = m_grid->contentsMargins();
    const int left = qMax(0, m.left() - 4);
    const int right = m_host->width() - qMax(0, m.right() - 4);
    return QRect(QPoint(left, top - pad), QPoint(right - 1, bottom + pad));
}

bool Bands::eventFilter(QObject *watched, QEvent *event)
{
    // Rows that move or grow: the bands are drawn again, gaps and all.
    if (watched == m_host && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize))
        m_host->update();
    if (event->type() == QEvent::Paint && watched == m_host && !m_sections.isEmpty())
    {
        QPainter p(m_host);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < m_sections.count(); ++i)
        {
            const QRect r = bandRect(i);
            if (r.isEmpty())
                continue;
            p.setBrush(bandColour(m_host->palette(), i));
            p.drawRoundedRect(r, 4, 4);
        }
    }
    return QObject::eventFilter(watched, event);
}

/****************************************************************************
 * BandStrip
 ****************************************************************************/

BandStrip::BandStrip(QWidget *parent)
    : QWidget(parent)
{
}

void BandStrip::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(bandColour(palette(), 0));
    p.drawRoundedRect(rect(), 4, 4);
}

} // namespace AttributeSections
