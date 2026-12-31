/*
  Q Light Controller Plus
  fixturecard.cpp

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

#include <QWidgetAction>
#include <QFontMetrics>
#include <QPainter>
#include <QEvent>
#include <QMenu>
#include <QMap>
#include <algorithm>

#include "measurementunits.h"
#include "monitorproperties.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "fixturecard.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "statecolours.h"
#include "itemicons.h"
#include "patchlist.h"
#include "rigmenus.h"
#include "rigowner.h"
#include "apputil.h"
#include "fixture.h"
#include "truss.h"
#include "doc.h"

/* The texts wrap here, so a long truss or group name can't make the menu as
   wide as the window. */
static const int kTextWidth = 330;
static const int kMargin = 12;
static const int kGap = 12;

/****************************************************************************
 * What it says
 ****************************************************************************/

QString FixtureCard::Facts::plainText() const
{
    QStringList out(title);
    if (!kind.isEmpty())
        out << kind;
    for (const Line &l : lines)
        out << QStringLiteral("%1: %2").arg(l.name, l.text);
    return out.join(QLatin1Char('\n'));
}

QString FixtureCard::Facts::text(const QString &name) const
{
    for (const Line &l : lines)
        if (l.name == name)
            return l.text;
    return QString();
}

/* "A, B, C and 4 more": @p most of @p names at the most, never "and 1 more". */
static QString namesOf(const QStringList &names, int most)
{
    if (names.size() <= most + 1)
        return names.join(QStringLiteral(", "));
    return FixtureCard::tr("%1 and %2 more").arg(QStringList(names.mid(0, most)).join(QStringLiteral(", ")))
                                            .arg(names.size() - most);
}

/* "4 Tour, 2 House": the most of first. */
static QString countsOf(const QMap<QString, int> &counts, int most)
{
    QStringList names = counts.keys();
    std::stable_sort(names.begin(), names.end(), [&counts](const QString &a, const QString &b) {
        return counts.value(a) > counts.value(b);
    });
    QStringList out;
    for (const QString &n : std::as_const(names))
        out << QStringLiteral("%1 %2").arg(counts.value(n)).arg(n);
    return namesOf(out, most);
}

static QString universeText(const PatchList::Row &r)
{
    return r.universeName.isEmpty() ? FixtureCard::tr("Universe %1").arg(r.universe + 1)
                                    : FixtureCard::tr("Universe %1 (%2)").arg(r.universe + 1).arg(r.universeName);
}

static QString channelsText(const QStringList &spans, bool one)
{
    return one ? FixtureCard::tr("channel %1").arg(spans.join(QString()))
               : FixtureCard::tr("channels %1").arg(namesOf(spans, 3));
}

static QString spanText(quint32 first, quint32 last)
{
    return first == last ? QString::number(first) : QStringLiteral("%1–%2").arg(first).arg(last);
}

/* What the light hangs on and how high it is, over the deck. */
static QString mountText(Doc *doc, const PatchList::Row &r)
{
    const MonitorProperties *props = doc->monitorProperties();
    const bool free = !props->fixtureRigProps(r.id).isMounted() && props->fixtureFrameGroup(r.id) == 0;
    const double z = double(r.position.z());
    const QString on = free ? FixtureCard::tr("Free-standing") : r.mountedOn;
    if (qAbs(z) < 0.05)
        return FixtureCard::tr("%1, on the deck").arg(on);
    return (z > 0 ? FixtureCard::tr("%1, %2 above the deck") : FixtureCard::tr("%1, %2 below the deck"))
        .arg(on, MeasurementUnits::formatMetres(qAbs(z)));
}

static QString ownerText(Doc *doc, quint32 fid)
{
    quint32 from = UINT_MAX;
    QString text = RigOwner::displayName(RigOwner::effective(doc, fid, &from));
    if (doc->isVenueFixture(fid))
        text = FixtureCard::tr("%1, %2").arg(text, doc->programmer()->venueCorrections()->activeVenue());
    if (const FixtureGroup *g = from != UINT_MAX ? doc->fixtureGroup(from) : nullptr)
        text = FixtureCard::tr("%1 (set on “%2”)").arg(text, g->name());
    return text;
}

static void oneFixture(Doc *doc, const PatchList::Row &r, FixtureCard::Facts *facts)
{
    Fixture *fx = doc->fixture(r.id);
    const MonitorProperties *props = doc->monitorProperties();
    facts->title = r.name;
    facts->icon = ItemIcons::fixtureIcon(fx);
    QStringList kind(r.type);
    if (!r.manufacturer.isEmpty() && r.manufacturer != KXMLFixtureGeneric)
        kind << r.makeModel();
    kind << r.modeText();
    kind.removeAll(QString());
    facts->kind = kind.join(QStringLiteral(" · "));

    const QString dmx = FixtureCard::tr("DMX");
    const QString where = QStringLiteral("%1, %2").arg(universeText(r),
        channelsText({ spanText(r.firstChannel(), r.lastChannel()) }, r.channels <= 1));
    if (r.clash)
        facts->lines << FixtureCard::Line { dmx, FixtureCard::tr("%1: taken by another fixture").arg(where), true };
    else if (!r.patched)
        facts->lines << FixtureCard::Line { dmx, FixtureCard::tr("Not patched"), true };
    else
        facts->lines << FixtureCard::Line { dmx, where, false };

    // Where that goes: a light that stays dark is often a universe going nowhere.
    if (r.network)
        facts->lines << FixtureCard::Line { FixtureCard::tr("Output"),
                                            r.ip.isEmpty() ? FixtureCard::tr("%1, no address set").arg(r.transport)
                                            : r.host.isEmpty() ? QStringLiteral("%1 → %2").arg(r.transport, r.ip)
                                            : QStringLiteral("%1 → %2 (%3)").arg(r.transport, r.host, r.ip),
                                            r.ip.isEmpty() };
    else if (r.patched)
        facts->lines << FixtureCard::Line { FixtureCard::tr("Output"),
                                            r.output.isEmpty() ? FixtureCard::tr("This universe goes nowhere yet")
                                                               : r.output, r.output.isEmpty() };

    facts->lines << FixtureCard::Line { FixtureCard::tr("Owner"), ownerText(doc, r.id), false };
    if (r.onPlot)
        facts->lines << FixtureCard::Line { FixtureCard::tr("Mounted on"), mountText(doc, r), false };

    QStringList groups;
    GroupMenu::Pick pick;
    pick.fixtures << r.id;
    const QList<GroupMenu::Held> held = GroupMenu::groupsHolding(doc, pick);
    for (const GroupMenu::Held &h : held)
        groups << (h.stage ? FixtureCard::tr("%1 (Stage Group)").arg(h.name) : h.name);
    if (!groups.isEmpty())
        facts->lines << FixtureCard::Line { FixtureCard::tr("Groups"), namesOf(groups, 4), false };

    // The plot's paperwork, on a light that has any.
    QStringList numbers;
    if (props->fixtureUnit(r.id) > 0)
        numbers << FixtureCard::tr("Unit # %1").arg(props->fixtureUnit(r.id));
    if (props->fixtureChannel(r.id) > 0)
        numbers << FixtureCard::tr("Channel %1").arg(props->fixtureChannel(r.id));
    if (!numbers.isEmpty())
        facts->lines << FixtureCard::Line { FixtureCard::tr("On the plot"), numbers.join(QStringLiteral(", ")), false };
    if (!props->fixturePurpose(r.id).isEmpty())
        facts->lines << FixtureCard::Line { FixtureCard::tr("Purpose"), props->fixturePurpose(r.id), false };
    const Fixture::Behaviour does = FixtureRest::behaviour(fx);
    if (does != Fixture::LightBehaviour)
        facts->lines << FixtureCard::Line { FixtureCard::tr("Behaves as"), Fixture::behaviourName(does), false };
}

static void severalFixtures(Doc *doc, const QList<quint32> &fixtures, const QList<PatchList::Row> &rows,
                            FixtureCard::Facts *facts)
{
    facts->title = FixtureCard::tr("%1 Fixtures").arg(rows.size());
    facts->kind = FixtureMenu::whatText(doc, fixtures);

    QStringList names;
    QMap<QString, int> owners, mounts;
    QMap<quint32, QList<QPair<quint32, quint32> > > spans;      // by universe
    QMap<quint32, QString> universes;
    int unpatched = 0;
    for (const PatchList::Row &r : rows)
    {
        names << r.name;
        ++owners[RigOwner::displayName(r.ownerKind)];
        if (!r.location.isEmpty() && r.location != r.group)
            ++mounts[r.location];
        if (!r.patched || r.clash)
        {
            ++unpatched;
            continue;
        }
        // The rows come in address order, so a span only ever grows at its end.
        QList<QPair<quint32, quint32> > &of = spans[r.universe];
        universes[r.universe] = universeText(r);
        if (!of.isEmpty() && r.firstChannel() <= of.last().second + 1)
            of.last().second = qMax(of.last().second, r.lastChannel());
        else
            of << qMakePair(r.firstChannel(), r.lastChannel());
    }
    facts->lines << FixtureCard::Line { FixtureCard::tr("Names"), namesOf(names, 6), false };

    QStringList dmx;
    for (auto it = spans.constBegin(); it != spans.constEnd(); ++it)
    {
        QStringList texts;
        for (const auto &s : it.value())
            texts << spanText(s.first, s.second);
        const bool one = it.value().size() == 1 && it.value().first().first == it.value().first().second;
        dmx << QStringLiteral("%1, %2").arg(universes.value(it.key()), channelsText(texts, one));
    }
    if (dmx.size() > 4)
        dmx = dmx.mid(0, 3) << FixtureCard::tr("and %1 more universes").arg(dmx.size() - 3);
    if (!dmx.isEmpty())
        facts->lines << FixtureCard::Line { FixtureCard::tr("DMX"), dmx.join(QLatin1Char('\n')), false };
    if (unpatched > 0)
        facts->lines << FixtureCard::Line { FixtureCard::tr("Not patched"),
                                            unpatched == rows.size() ? FixtureCard::tr("All of them")
                                                                     : FixtureCard::tr("%1 of them").arg(unpatched),
                                            true };
    facts->lines << FixtureCard::Line { FixtureCard::tr("Owner"), owners.size() == 1 ? owners.firstKey()
                                                                                     : countsOf(owners, 3), false };
    if (!mounts.isEmpty())
        facts->lines << FixtureCard::Line { FixtureCard::tr("Mounted on"),
                                            mounts.size() == 1 && mounts.first() == rows.size()
                                                ? mounts.firstKey() : countsOf(mounts, 3), false };
}

FixtureCard::Facts FixtureCard::facts(Doc *doc, const QList<quint32> &fixtures)
{
    Facts out;
    if (doc == nullptr || fixtures.isEmpty())
        return out;
    const QList<PatchList::Row> rows = PatchList::build(doc, fixtures).rows();
    if (rows.size() == 1)
        oneFixture(doc, rows.first(), &out);
    else if (rows.size() > 1)
        severalFixtures(doc, fixtures, rows, &out);
    return out;
}

/****************************************************************************
 * How it looks
 ****************************************************************************/

QAction *FixtureCard::action(Doc *doc, const QList<quint32> &fixtures, QMenu *menu)
{
    const Facts what = facts(doc, fixtures);
    QWidgetAction *item = new QWidgetAction(menu);
    item->setObjectName(objectNameOf());
    item->setText(what.plainText());
    item->setDefaultWidget(new FixtureCard(what));
    // Nothing to choose: the arrow keys and a click leave it be.
    item->setEnabled(false);
    return item;
}

FixtureCard::FixtureCard(const Facts &facts, QWidget *parent)
    : QWidget(parent)
    , m_facts(facts)
{
    setObjectName(QStringLiteral("fixtureCard"));
    setAccessibleName(facts.title);
    setAccessibleDescription(facts.plainText());
    layOut();
}

QFont FixtureCard::titleFont() const
{
    QFont f = font();
    f.setBold(true);
    if (f.pixelSize() > 0)
        f.setPixelSize(qRound(f.pixelSize() * 1.3));
    else
        f.setPointSizeF(f.pointSizeF() * 1.3);
    return f;
}

void FixtureCard::layOut()
{
    const QFontMetrics fm(font());
    const QFontMetrics big(titleFont());
    const int wrap = Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap;
    const int icon = m_facts.icon.isNull() ? 0 : big.height() + 2;

    int names = 0;
    for (const Line &l : std::as_const(m_facts.lines))
        names = qMax(names, fm.horizontalAdvance(l.name));
    const int textX = kMargin + names + kGap;
    const int full = textX + kTextWidth - kMargin;      // the title and the kind may take it all

    int y = 8;
    m_iconRect = QRect(kMargin, y, icon, icon);
    const int titleX = kMargin + (icon > 0 ? icon + 8 : 0);
    m_titleRect = big.boundingRect(QRect(0, 0, full - titleX + kMargin, 10000), wrap, m_facts.title)
                      .translated(titleX, y);
    m_titleRect.moveTop(y);
    if (icon > m_titleRect.height())
        m_titleRect.moveTop(y + (icon - m_titleRect.height()) / 2);
    int right = m_titleRect.right();
    y = qMax(m_iconRect.bottom(), m_titleRect.bottom()) + 3;

    m_kindRect = QRect();
    if (!m_facts.kind.isEmpty())
    {
        m_kindRect = fm.boundingRect(QRect(0, 0, full, 10000), wrap, m_facts.kind).translated(kMargin, y);
        right = qMax(right, m_kindRect.right());
        y = m_kindRect.bottom() + 1;
    }
    y += 5;

    m_lineRects.clear();
    for (const Line &l : std::as_const(m_facts.lines))
    {
        const QRect text = fm.boundingRect(QRect(0, 0, kTextWidth, 10000), wrap, l.text).translated(textX, y);
        m_lineRects << qMakePair(QRect(kMargin, y, names + 1, fm.height()), text);
        right = qMax(right, text.right());
        y = text.bottom() + 3;
    }
    m_size = QSize(right + 1 + kMargin, y + 5);
}

QSize FixtureCard::sizeHint() const         { return m_size; }
QSize FixtureCard::minimumSizeHint() const  { return m_size; }

void FixtureCard::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
    {
        layOut();
        updateGeometry();
    }
}

void FixtureCard::paintEvent(QPaintEvent *)
{
    /* The item is disabled, as there is nothing to choose, but this is what
       the menu was opened to read: the theme's full text colour, not the
       disabled grey. */
    const QPalette pal = palette();
    const QColor ink = pal.color(QPalette::Active, QPalette::WindowText);
    const QColor quiet = AppUtil::quietTextColor(pal);
    // It sits on the menu, never on a list's rows: a Mac's see-through
    // alternate row would push the amber to white.
    QPalette page = pal;
    page.setColor(QPalette::AlternateBase, pal.color(QPalette::Active, QPalette::Window));
    const int wrap = Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap;

    QPainter p(this);
    if (!m_facts.icon.isNull())
        m_facts.icon.paint(&p, m_iconRect);
    p.setPen(ink);
    p.setFont(titleFont());
    p.drawText(m_titleRect.adjusted(0, 0, 2, 2), wrap, m_facts.title);
    p.setFont(font());
    p.drawText(m_kindRect.adjusted(0, 0, 2, 2), wrap, m_facts.kind);
    for (int i = 0; i < m_facts.lines.size() && i < m_lineRects.size(); ++i)
    {
        const Line &l = m_facts.lines.at(i);
        p.setPen(quiet);
        p.drawText(m_lineRects.at(i).first.adjusted(0, 0, 2, 2), Qt::AlignLeft | Qt::AlignTop, l.name);
        p.setPen(l.warning ? StateColours::text(StateColours::Warn, page) : ink);
        p.drawText(m_lineRects.at(i).second.adjusted(0, 0, 2, 2), wrap, l.text);
    }
}
