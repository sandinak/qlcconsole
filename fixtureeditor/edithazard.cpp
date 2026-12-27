/*
  Q Light Controller Plus - Fixture Editor
  edithazard.cpp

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
#include <QStandardItemModel>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QHeaderView>
#include <QMouseEvent>
#include <QPushButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHelpEvent>
#include <QResizeEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPainter>
#include <QToolTip>
#include <QLabel>
#include <QMenu>

#include "edithazard.h"
#include "qlccapability.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "fixture.h"

namespace
{
const QColor kOutput(196, 58, 50);
const QColor kSafe(38, 98, 58);
const QColor kSafeStripe(47, 128, 74);
const QColor kUnknown(92, 72, 16);
const QColor kUnknownEdge(240, 190, 70);

const qreal kZeroWidth = 38;
const qreal kGap = 4;
const qreal kGrab = 6;      ///< px either side of an end that take hold of it
const int kSnap = 4;        ///< values either side of a defined range's end

enum Column { ColNumber, ColChannel, ColOutput, ColValues, ColBar, ColDone, ColWhy, ColCount };

QBrush safeBrush()
{
    // Stripes, so red and green are told apart without their colours.
    QPixmap px(12, 12);
    px.fill(kSafe);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(kSafeStripe, 4));
    p.drawLine(-3, 9, 9, -3);
    p.drawLine(3, 15, 15, 3);
    return QBrush(px);
}
}

/****************************************************************************
 * HazardBar
 ****************************************************************************/

HazardBar::HazardBar(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void HazardBar::setChannel(const HazardMarks::Channel &channel)
{
    m_channel = channel;
    m_channel.normalize();
    update();
}

void HazardBar::change(const HazardMarks::Channel &to)
{
    HazardMarks::Channel c = to;
    c.reviewed = false;
    c.normalize();
    if (c == m_channel)
        return;
    m_channel = c;
    update();
    emit edited();
}

HazardBar::Zero HazardBar::zero() const
{
    return m_channel.inRange(0) ? ZeroOn : m_channel.zeroUnknown ? ZeroUnknown : ZeroOff;
}

void HazardBar::answerZero(Zero answer)
{
    HazardMarks::Channel c = m_channel;
    c.zeroUnknown = answer == ZeroUnknown;
    if (answer == ZeroOn)
    {
        // The whole of the range at 0, up to the first red one.
        const int end = c.output.isEmpty() ? 255 : qMax(0, c.output.first().min - 1);
        c.output << HazardMarks::Range { 0, end };
    }
    else if (c.inRange(0))
    {
        /* Off at 0 after all: up to where the definition's own range at 0
           ends, else 0 alone. */
        HazardMarks::Range &first = c.output.first();
        int from = 1;
        for (const QPair<int, int> &d : std::as_const(m_defined))
            if (d.first == 0 && d.second < 255)
                from = d.second + 1;
        if (from > first.max)
            c.output.removeFirst();
        else
            first.min = from;
    }
    change(c);
}

void HazardBar::addRangeAt(int value)
{
    int min = qMax(0, value - 16), max = qMin(255, value + 16);
    for (const QPair<int, int> &d : std::as_const(m_defined))
        if (value >= d.first && value <= d.second && d.second - d.first < 255)
        {
            min = d.first;
            max = d.second;
        }
    HazardMarks::Channel c = m_channel;
    c.output << HazardMarks::Range { min, max };
    if (min == 0)
        c.zeroUnknown = false;
    change(c);
}

void HazardBar::removeRangeAt(int value)
{
    HazardMarks::Channel c = m_channel;
    for (int i = 0; i < c.output.size(); ++i)
        if (value >= c.output.at(i).min && value <= c.output.at(i).max)
        {
            c.output.removeAt(i);
            break;
        }
    change(c);
}

QRectF HazardBar::rectOf(int min, int max) const
{
    const qreal left = kZeroWidth + kGap;
    const qreal step = (width() - left) / 255.0;
    return QRectF(left + (min - 1) * step, 0, (max - min + 1) * step, height());
}

int HazardBar::valueAt(qreal x) const
{
    if (x < kZeroWidth + kGap / 2)
        return 0;
    const qreal left = kZeroWidth + kGap;
    const qreal step = (width() - left) / 255.0;
    return qBound(1, 1 + int((x - left) / step), 255);
}

int HazardBar::snapped(int value, bool low) const
{
    int best = value, away = kSnap + 1;
    for (const QPair<int, int> &d : m_defined)
    {
        const int end = low ? d.first : d.second;
        if (qAbs(end - value) < away)
        {
            away = qAbs(end - value);
            best = end;
        }
    }
    return qBound(1, best, 255);
}

bool HazardBar::edgeAt(qreal x, int *anchor, int *range) const
{
    qreal best = kGrab + 0.01;
    for (int i = 0; i < m_channel.output.size(); ++i)
    {
        const HazardMarks::Range &r = m_channel.output.at(i);
        if (r.max < 1)
            continue;
        const QRectF rc = rectOf(qMax(1, r.min), r.max);
        // One from 0 up has only its top end here; 0 is the block's.
        if (r.min >= 1 && qAbs(x - rc.left()) < best)
        {
            best = qAbs(x - rc.left());
            *anchor = r.max;
            *range = i;
        }
        if (qAbs(x - rc.right()) < best)
        {
            best = qAbs(x - rc.right());
            *anchor = r.min;
            *range = i;
        }
    }
    return best <= kGrab;
}

void HazardBar::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const qreal x = e->position().x();
    if (valueAt(x) == 0)
    {
        QMenu *menu = menuFor(0);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(mapToGlobal(QPoint(0, height())));
        return;
    }
    int range = -1;
    m_pressX = x;
    m_others = m_channel.output;
    if (edgeAt(x, &m_anchor, &range))
    {
        m_others.removeAt(range);
        m_dragging = true;
    }
    else if (!m_channel.inRange(valueAt(x)))
        m_anchor = valueAt(x);      // a new one, once it is dragged
    else
        m_anchor = -1;
}

void HazardBar::mouseMoveEvent(QMouseEvent *e)
{
    const qreal x = e->position().x();
    if (!(e->buttons() & Qt::LeftButton) || m_anchor < 0)
    {
        int anchor, range;
        const int v = valueAt(x);
        setCursor(v == 0 ? Qt::PointingHandCursor
                  : edgeAt(x, &anchor, &range) ? Qt::SizeHorCursor
                  : m_channel.inRange(v) ? Qt::ArrowCursor : Qt::CrossCursor);
        return;
    }
    if (!m_dragging)
    {
        if (qAbs(x - m_pressX) < kGrab)
            return;
        m_dragging = true;
    }
    const int v = qMax(1, valueAt(x));
    HazardMarks::Range r;
    if (v <= m_anchor)
        r = { snapped(v, true), m_anchor };
    else
        r = { m_anchor, snapped(v, false) };
    if (r.min > r.max)
        std::swap(r.min, r.max);
    HazardMarks::Channel c = m_channel;
    c.output = m_others;
    c.output << r;
    change(c);
    QToolTip::showText(e->globalPosition().toPoint(), EditHazard::valuesText({ r }), this);
}

void HazardBar::mouseReleaseEvent(QMouseEvent *)
{
    m_anchor = -1;
    m_dragging = false;
}

QMenu *HazardBar::menuFor(int value)
{
    QMenu *menu = new QMenu(this);
    if (value == 0)
    {
        const struct { Zero z; QString text; } answers[] = {
            { ZeroOff,     tr("Off at 0: nothing comes out") },
            { ZeroOn,      tr("On at 0: it can cause output") },
            { ZeroUnknown, tr("Not known: keep it locked") },
        };
        for (const auto &a : answers)
        {
            QAction *act = menu->addAction(a.text);
            act->setCheckable(true);
            act->setChecked(zero() == a.z);
            const Zero z = a.z;
            connect(act, &QAction::triggered, this, [this, z]() { answerZero(z); });
        }
    }
    else if (m_channel.inRange(value))
        connect(menu->addAction(tr("Remove Hazard Range")), &QAction::triggered,
                this, [this, value]() { removeRangeAt(value); });
    else
        connect(menu->addAction(tr("Add Hazard Range")), &QAction::triggered,
                this, [this, value]() { addRangeAt(value); });
    return menu;
}

void HazardBar::contextMenuEvent(QContextMenuEvent *e)
{
    QMenu *menu = menuFor(valueAt(e->pos().x()));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(e->globalPos());
}

bool HazardBar::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip)
    {
        QHelpEvent *h = static_cast<QHelpEvent *>(e);
        const int v = valueAt(h->pos().x());
        QString text;
        if (v == 0)
            text = zero() == ZeroUnknown ? tr("Nobody has said whether it is off at 0. Click to answer.")
                                         : tr("What it does at 0. Click to change.");
        else
        {
            text = m_channel.inRange(v) ? tr("%1: can cause output").arg(v) : tr("%1: no output").arg(v);
            text += QLatin1Char('\n') + tr("Drag an end to move it. Drag across a green stretch, or "
                                           "right-click, to add a range.");
        }
        QToolTip::showText(h->globalPos(), text, this);
        return true;
    }
    return QWidget::event(e);
}

void HazardBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled())
        p.setOpacity(0.4);

    // 0, on its own
    const QRectF block(0.5, 0.5, kZeroWidth - 1, height() - 1);
    const Zero z = zero();
    p.setBrush(z == ZeroOn ? QBrush(kOutput) : z == ZeroOff ? QBrush(kSafe) : QBrush(kUnknown));
    p.setPen(z == ZeroUnknown ? QPen(kUnknownEdge, 1, Qt::DashLine) : QPen(Qt::NoPen));
    p.drawRoundedRect(block, 3, 3);
    p.setPen(z == ZeroUnknown ? QColor(255, 220, 130) : QColor(Qt::white));
    p.drawText(block, Qt::AlignCenter, z == ZeroOn ? tr("0 on") : z == ZeroOff ? tr("0 off") : tr("0 ?"));

    // 1 to 255
    const QRectF all = rectOf(1, 255);
    p.setPen(Qt::NoPen);
    p.setBrush(safeBrush());
    p.drawRoundedRect(all, 3, 3);
    /* The range at 0 nobody has answered for */
    if (z == ZeroUnknown)
    {
        const int end = m_channel.output.isEmpty() ? 255 : m_channel.output.first().min - 1;
        if (end >= 1)
        {
            p.setBrush(kUnknown);
            p.drawRoundedRect(rectOf(1, end), 3, 3);
        }
    }
    p.setBrush(kOutput);
    for (const HazardMarks::Range &r : std::as_const(m_channel.output))
        if (r.max >= 1)
        {
            QRectF rc = rectOf(qMax(1, r.min), r.max);
            if (rc.width() < 3)
                rc.setWidth(3);
            p.drawRoundedRect(rc, 3, 3);
        }
}

/****************************************************************************
 * EditHazard
 ****************************************************************************/

EditHazard::EditHazard(QLCFixtureDef *def, QWidget *parent)
    : QWidget(parent)
    , m_def(def)
{
    QVBoxLayout *lay = new QVBoxLayout(this);
    QGridLayout *top = new QGridLayout;
    top->setColumnStretch(2, 1);
    lay->addLayout(top);

    m_kindCombo = new QComboBox(this);
    m_kindCombo->setObjectName(QStringLiteral("hazardKind"));
    m_kindCombo->addItem(tr("Not a hazard"), int(HazardMarks::NoHazard));
    m_kindCombo->addItem(Fixture::behaviourName(Fixture::HazardRunningBehaviour), int(HazardMarks::Running));
    m_kindCombo->addItem(Fixture::behaviourName(Fixture::HazardBurstBehaviour), int(HazardMarks::Burst));
    m_kindCombo->setToolTip(tr("Running (a laser, fog, haze): on once armed, until the kill. Burst (flame, CO2, "
                               "confetti, sparks): only while the spotter holds Hazard hold."));
    m_kindNote = new QLabel(this);
    m_kindNote->setObjectName(QStringLiteral("hazardKindNote"));
    top->addWidget(new QLabel(tr("This fixture is")), 0, 0);
    top->addWidget(m_kindCombo, 0, 1);
    top->addWidget(m_kindNote, 0, 2);

    m_classCombo = new QComboBox(this);
    m_classCombo->setObjectName(QStringLiteral("hazardLaserClass"));
    for (QLCPhysical::LaserClass c : QLCPhysical::laserClasses())
        m_classCombo->addItem(c == QLCPhysical::NoLaserClass ? tr("None given")
                              : c == QLCPhysical::LaserClassUnknown ? tr("Unknown")
                              : tr("Class %1").arg(QLCPhysical::laserClassToString(c)), int(c));
    m_classNote = new QLabel(this);
    m_classNote->setObjectName(QStringLiteral("hazardClassNote"));
    m_classNote->setWordWrap(true);
    top->addWidget(new QLabel(tr("Laser class")), 1, 0);
    top->addWidget(m_classCombo, 1, 1);
    top->addWidget(m_classNote, 1, 2);

    m_sourceEdit = new QLineEdit(this);
    m_sourceEdit->setObjectName(QStringLiteral("hazardSource"));
    m_sourceEdit->setPlaceholderText(tr("User manual, page 12; or the label on the unit"));
    top->addWidget(new QLabel(tr("Taken from")), 2, 0);
    top->addWidget(m_sourceEdit, 2, 1, 1, 2);

    m_table = new QTableWidget(0, ColCount, this);
    m_table->setObjectName(QStringLiteral("hazardChannels"));
    m_table->setHorizontalHeaderLabels({ tr("#"), tr("Channel"), tr("Can cause\noutput"), tr("At values"),
                                         tr("0 to 255"), tr("Confirmed"), tr("Why") });
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(ColBar, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColValues, QHeaderView::Interactive);
    m_table->setColumnWidth(ColValues, 110);
    // Long where a definition's own words are: the bar keeps its room.
    m_table->horizontalHeader()->setSectionResizeMode(ColWhy, QHeaderView::Interactive);
    m_table->setColumnWidth(ColWhy, 220);
    m_table->viewport()->installEventFilter(this);
    lay->addWidget(m_table, 1);

    m_legend = new QLabel(this);
    m_legend->setTextFormat(Qt::RichText);
    m_legend->setWordWrap(true);
    m_legend->setText(tr("<span style='color:%1'>■</span> can cause output &nbsp;&nbsp; "
                         "<span style='color:%2'>■</span> no output &nbsp;&nbsp; "
                         "<span style='color:%3'>■</span> nobody has said")
                          .arg(kOutput.name(), kSafeStripe.name(), QColor(190, 145, 30).name()));
    lay->addWidget(m_legend);

    m_alert = new QLabel(this);
    m_alert->setObjectName(QStringLiteral("hazardAlert"));
    m_alert->setWordWrap(true);
    m_alert->setStyleSheet(QStringLiteral("QLabel { background: %1; color: white; padding: 6px; border-radius: 3px; }")
                               .arg(kOutput.name()));
    lay->addWidget(m_alert);

    QHBoxLayout *foot = new QHBoxLayout;
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hazardStatus"));
    m_status->setWordWrap(true);
    m_confirm = new QPushButton(tr("Confirm All"), this);
    m_confirm->setObjectName(QStringLiteral("hazardConfirm"));
    m_confirm->setToolTip(tr("You have checked every channel against the manual or the unit: with each of them "
                             "outside its red ranges, nothing comes out."));
    foot->addWidget(m_status, 1);
    foot->addWidget(m_confirm);
    lay->addLayout(foot);

    connect(m_kindCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_loading)
            return;
        store();
        reload();
        emit edited();
    });
    connect(m_classCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_loading)
            emit laserClassPicked(m_classCombo->currentData().toInt());
    });
    connect(m_sourceEdit, &QLineEdit::textEdited, this, [this]() {
        store();
        emit edited();
    });
    connect(m_confirm, &QPushButton::clicked, this, &EditHazard::confirmAll);

    reload();
}

HazardMarks::Kind EditHazard::kind() const
{
    return HazardMarks::Kind(m_kindCombo->currentData().toInt());
}

void EditHazard::reload()
{
    m_loading = true;
    const HazardMarks marks = m_def->hazardMarks();
    const QLCPhysical::LaserClass cls = m_def->physical().laserClass();
    /* A laser's class makes it a hazard by itself: "Not a hazard" is then
       not on offer. */
    const bool byClass = QLCPhysical::isHazardousLaserClass(cls);
    const bool unclassed = HazardMarks::isUnclassedLaser(m_def, nullptr);
    if (QStandardItemModel *items = qobject_cast<QStandardItemModel *>(m_kindCombo->model()))
        items->item(0)->setEnabled(!byClass && !unclassed);
    const HazardMarks::Kind k = marks.isHazard() ? marks.kind
                                : byClass || unclassed ? HazardMarks::Running : HazardMarks::NoHazard;
    m_kindCombo->setCurrentIndex(m_kindCombo->findData(int(k)));
    m_kindNote->setText(k == HazardMarks::NoHazard
                            ? tr("Its name can still make qlcconsole treat it as one.") : QString());
    m_classCombo->setCurrentIndex(qMax(0, m_classCombo->findData(int(cls))));
    const bool laser = m_def->type() == QLCFixtureDef::Laser;
    m_classNote->setText(byClass ? (cls == QLCPhysical::LaserClassUnknown ? tr("Always a hazard until its class is known")
                                                                         : tr("3R and up is always a hazard"))
                         : unclassed ? tr("A laser with no class counts as a hazard. Its class is on its label.")
                         : laser ? tr("1 to 2M is not a hazard by its class") : QString());
    if (m_sourceEdit->text() != marks.source)
        m_sourceEdit->setText(marks.source);

    m_rows.clear();
    for (const QLCChannel *ch : m_def->channels())
    {
        if (ch == nullptr)
            continue;
        Row r;
        r.name = ch->name();
        r.channel = HazardMarks::suggestion(m_def, ch, &r.why);
        if (marks.channels.contains(r.name))
            r.channel = marks.channels.value(r.name);
        m_rows << r;
    }
    buildTable();
    m_loading = false;
    showStatus();
}

void EditHazard::buildTable()
{
    m_table->setRowCount(0);
    m_table->setRowCount(m_rows.size());
    for (int i = 0; i < m_rows.size(); ++i)
    {
        Row &r = m_rows[i];
        QTableWidgetItem *num = new QTableWidgetItem(QString::number(i + 1));
        num->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, ColNumber, num);
        m_table->setItem(i, ColChannel, new QTableWidgetItem(r.name));
        m_table->setItem(i, ColWhy, new QTableWidgetItem);
        m_table->setItem(i, ColDone, new QTableWidgetItem);
        m_table->item(i, ColDone)->setTextAlignment(Qt::AlignCenter);

        QWidget *box = new QWidget;
        QHBoxLayout *bl = new QHBoxLayout(box);
        bl->setContentsMargins(0, 0, 0, 0);
        r.output = new QCheckBox;
        r.output->setAccessibleName(tr("%1 can cause output").arg(r.name));
        bl->addWidget(r.output, 0, Qt::AlignCenter);
        m_table->setCellWidget(i, ColOutput, box);

        r.values = new QLineEdit;
        r.values->setAccessibleName(tr("%1 can cause output at values").arg(r.name));
        r.values->setToolTip(tr("Exact values: 10-255, or several: 1-9, 20-255"));
        m_table->setCellWidget(i, ColValues, r.values);

        QWidget *hold = new QWidget;
        QHBoxLayout *hl = new QHBoxLayout(hold);
        hl->setContentsMargins(6, 4, 6, 4);
        r.bar = new HazardBar;
        r.bar->setAccessibleName(tr("%1, 0 to 255").arg(r.name));
        QList<QPair<int, int>> defined;
        if (const QLCChannel *ch = m_def->channel(r.name))
            for (const QLCCapability *cap : ch->capabilities())
                defined << qMakePair(int(cap->min()), int(cap->max()));
        r.bar->setDefined(defined);
        hl->addWidget(r.bar);
        m_table->setCellWidget(i, ColBar, hold);

        connect(r.output, &QCheckBox::toggled, this, [this, i](bool on) {
            if (m_loading)
                return;
            HazardMarks::Channel c;
            if (on)
            {
                c = HazardMarks::suggestion(m_def, m_def->channel(m_rows.at(i).name));
                if (c.output.isEmpty())
                {
                    c.output << HazardMarks::Range { 1, 255 };
                    c.zeroUnknown = true;
                }
            }
            rowEdited(i, c);
        });
        connect(r.values, &QLineEdit::editingFinished, this, [this, i]() {
            Row &row = m_rows[i];
            if (m_loading || row.values->text() == valuesText(row.channel.output))
                return;
            HazardMarks::Channel c = row.channel;
            if (!parseValues(row.values->text(), &c.output))
            {
                showRow(i);         // back to what it was
                return;
            }
            c.normalize();
            if (c.inRange(0) || c.output.isEmpty())
                c.zeroUnknown = false;
            rowEdited(i, c);
        });
        connect(r.bar, &HazardBar::edited, this, [this, i]() { rowEdited(i, m_rows.at(i).bar->channel()); });
        showRow(i);
    }
}

bool EditHazard::eventFilter(QObject *watched, QEvent *event)
{
    // A narrow window has no room for the words and a bar wide enough to
    // drag on: the words are then the tip on the channel's name.
    if (watched == m_table->viewport() && event->type() == QEvent::Resize)
        m_table->setColumnHidden(ColWhy, m_table->viewport()->width() < 800);
    return QWidget::eventFilter(watched, event);
}

void EditHazard::showRow(int row)
{
    const Row &r = m_rows.at(row);
    const bool was = m_loading;
    m_loading = true;
    const bool hazard = kind() != HazardMarks::NoHazard;
    r.output->setChecked(!r.channel.output.isEmpty());
    r.output->setEnabled(hazard);
    r.values->setText(valuesText(r.channel.output));
    r.values->setEnabled(hazard && !r.channel.output.isEmpty());
    r.bar->setChannel(r.channel);
    r.bar->setEnabled(hazard);
    QTableWidgetItem *why = m_table->item(row, ColWhy);
    const bool done = r.channel.reviewed && !r.channel.zeroUnknown;
    why->setText(r.why);
    why->setToolTip(r.why);
    m_table->item(row, ColChannel)->setToolTip(r.why);
    QTableWidgetItem *mark = m_table->item(row, ColDone);
    mark->setText(done ? QStringLiteral("✓") : tr("Not yet"));
    mark->setToolTip(done ? tr("A person confirmed it") : tr("Not confirmed: locked at every value"));
    m_loading = was;
}

void EditHazard::rowEdited(int row, const HazardMarks::Channel &c)
{
    m_rows[row].channel = c;
    m_rows[row].channel.reviewed = false;
    showRow(row);
    store();
    showStatus();
    emit edited();
}

void EditHazard::store()
{
    HazardMarks marks;
    marks.kind = kind();
    if (marks.isHazard())
    {
        marks.source = m_sourceEdit->text().trimmed();
        for (const Row &r : std::as_const(m_rows))
            marks.channels.insert(r.name, r.channel);
    }
    m_def->setHazardMarks(marks);
}

void EditHazard::confirmAll()
{
    for (int i = 0; i < m_rows.size(); ++i)
    {
        // One nobody can answer for at 0 stays as it is: locked.
        if (!m_rows.at(i).channel.zeroUnknown)
            m_rows[i].channel.reviewed = true;
        showRow(i);
    }
    store();
    showStatus();
    emit edited();
}

void EditHazard::showStatus()
{
    const bool hazard = kind() != HazardMarks::NoHazard;
    m_table->setVisible(hazard);
    m_legend->setVisible(hazard);
    m_confirm->setVisible(hazard);
    m_sourceEdit->setEnabled(hazard);

    QStringList ask, left, open, noOff;     // open: both, in the table's order
    for (int i = 0; i < m_rows.size(); ++i)
    {
        const Row &r = m_rows.at(i);
        const QString n = QString::number(i + 1);
        if (r.channel.zeroUnknown)
            ask << n;
        else if (!r.channel.reviewed)
            left << n;
        if (r.channel.zeroUnknown || !r.channel.reviewed)
            open << n;
        HazardMarks one;
        one.channels.insert(r.name, r.channel);
        one.channels[r.name].reviewed = true;
        bool known = false;
        one.offValue(r.name, &known);
        if (!known && !r.channel.zeroUnknown)
            noOff << r.name;
    }
    QString text;
    if (!hazard)
        text = tr("Not a hazard: nothing on it is locked.");
    else if (open.isEmpty())
        text = tr("Confirmed: every channel is marked.");
    else
    {
        text = open.size() == m_rows.size()
                   ? tr("Suggestions, not confirmed: every channel is locked.")
                   : open.size() == 1
                         ? tr("Not confirmed, so locked: channel %1.").arg(open.first())
                         : tr("Not confirmed, so locked: channels %1.").arg(open.join(QStringLiteral(", ")));
        if (ask.size() == 1)
            text += QLatin1Char(' ') + tr("Channel %1: is it off at 0? Click its 0 to answer.").arg(ask.first());
        else if (!ask.isEmpty())
            text += QLatin1Char(' ') + tr("Channels %1: are they off at 0? Click each 0 to answer.")
                                           .arg(ask.join(QStringLiteral(", ")));
    }
    m_status->setText(text);
    m_confirm->setEnabled(!left.isEmpty());

    m_alert->setVisible(hazard && !noOff.isEmpty());
    m_alert->setText(tr("No value turns off %1. A stop sends 0, which may not be dark: use the unit's key switch "
                        "or emergency stop.").arg(noOff.join(QStringLiteral(", "))));
}

void EditHazard::selectChannel(const QString &channel)
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).name == channel)
        {
            m_table->selectRow(i);
            m_table->scrollToItem(m_table->item(i, ColChannel));
            return;
        }
}

void EditHazard::channelChanged(QLCFixtureDef *def, const QString &oldName, const QString &newName)
{
    HazardMarks marks = def->hazardMarks();
    if (!marks.channels.contains(oldName))
        return;
    HazardMarks::Channel c = marks.channels.take(oldName);
    c.reviewed = false;
    marks.channels.insert(newName, c);
    def->setHazardMarks(marks);
}

void EditHazard::channelRemoved(QLCFixtureDef *def, const QString &name)
{
    HazardMarks marks = def->hazardMarks();
    if (marks.channels.remove(name) > 0)
        def->setHazardMarks(marks);
}

bool EditHazard::parseValues(const QString &text, QList<HazardMarks::Range> *out)
{
    static const QRegularExpression one(QStringLiteral("^\\s*(\\d{1,3})\\s*(?:[-\\x{2013}]\\s*(\\d{1,3})\\s*)?$"));
    QList<HazardMarks::Range> ranges;
    if (text.trimmed().isEmpty())
        return false;
    for (const QString &part : text.split(QRegularExpression(QStringLiteral("[,;]")), Qt::SkipEmptyParts))
    {
        const QRegularExpressionMatch m = one.match(part);
        if (!m.hasMatch())
            return false;
        HazardMarks::Range r;
        r.min = m.captured(1).toInt();
        r.max = m.captured(2).isEmpty() ? r.min : m.captured(2).toInt();
        if (r.max > 255 || r.min > r.max)
            return false;
        ranges << r;
    }
    if (ranges.isEmpty())
        return false;
    *out = ranges;
    return true;
}

QString EditHazard::valuesText(const QList<HazardMarks::Range> &ranges)
{
    if (ranges.isEmpty())
        return tr("never");
    QStringList parts;
    for (const HazardMarks::Range &r : ranges)
        parts << (r.min == r.max ? QString::number(r.min) : QStringLiteral("%1 \u2013 %2").arg(r.min).arg(r.max));
    return parts.join(QStringLiteral(", "));
}
