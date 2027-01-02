/*
  Q Light Controller Plus
  liveinputspanel.cpp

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

#include <QStyledItemDelegate>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QTreeWidget>
#include <QHeaderView>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QToolTip>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPainter>
#include <QSpinBox>
#include <QDialog>
#include <QLabel>
#include <QTimer>
#include <QMenu>

#include "liveinputspanel.h"
#include "liveinputlistener.h"
#include "monitorproperties.h"
#include "statecolours.h"
#include "stagetarget.h"
#include "rignetwork.h"
#include "liveinputs.h"
#include "oscvalues.h"
#include "apputil.h"
#include "doc.h"

namespace
{
enum { ColName, ColWhose, ColLevel, ColHeard };
enum { StrayName, StrayAddress, StrayFrom, StrayLevel };
constexpr int RoleName = Qt::UserRole;              ///< the row's name, or a stray's address
constexpr int RoleLevel = Qt::UserRole + 1;         ///< 0..1000
constexpr int RoleHeard = Qt::UserRole + 2;
constexpr int kTickMs = 100;

/** A level as a bar, across its cell. */
class MeterDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(p, option, index);
        const bool heard = index.data(RoleHeard).toBool();
        const double level = qBound(0, index.data(RoleLevel).toInt(), 1000) / 1000.0;
        const QRectF box = QRectF(option.rect).adjusted(4.5, 3.5, -4.5, -3.5);
        if (box.width() < 8 || box.height() < 3)
            return;
        const bool picked = option.state.testFlag(QStyle::State_Selected);
        QColor line = picked ? option.palette.color(QPalette::HighlightedText)
                             : option.palette.color(QPalette::Text);
        line.setAlphaF(0.35f);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(line);
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(box, 2, 2);
        if (heard && level > 0.0)
        {
            QRectF bar = box.adjusted(1, 1, -1, -1);
            bar.setWidth(bar.width() * level);
            p->setPen(Qt::NoPen);
            p->setBrush(picked ? option.palette.color(QPalette::HighlightedText)
                               : StateColours::fill(StateColours::Safe, option.palette));
            p->drawRoundedRect(bar, 1.5, 1.5);
        }
        p->restore();
    }
    /** High enough to read across the room: it sets its row's height. */
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QSize text = QStyledItemDelegate::sizeHint(option, index);
        return QSize(text.width(), qMax(text.height(), option.fontMetrics.height() + 6));
    }
};

/** A flat list that says why it is empty. */
class HintList final : public QTreeWidget
{
public:
    HintList(const QString &hint, QWidget *parent)
        : QTreeWidget(parent)
        , m_hint(hint)
    {
        setRootIsDecorated(false);
        setUniformRowHeights(true);
        setAlternatingRowColors(true);
        setAllColumnsShowFocus(true);
        setAccessibleDescription(hint);
    }
    void setHint(const QString &hint)
    {
        if (hint == m_hint)
            return;
        m_hint = hint;
        setAccessibleDescription(hint);
        viewport()->update();
    }

protected:
    void paintEvent(QPaintEvent *ev) override
    {
        QTreeWidget::paintEvent(ev);
        if (topLevelItemCount() > 0)
            return;
        QPainter p(viewport());
        p.setPen(AppUtil::quietTextColor(palette()));
        p.drawText(viewport()->rect().adjusted(12, 8, -12, -8), Qt::AlignCenter | Qt::TextWordWrap, m_hint);
    }

private:
    QString m_hint;
};

QLabel *quietLabel(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setTextFormat(Qt::PlainText);
    AppUtil::setThemedText(l, QColor());
    return l;
}

QString heardText(const LiveInputs::State &s)
{
    if (s.tried)
        return LiveInputsPanel::tr("trying");
    if (s.agoMs < 0)
        return LiveInputsPanel::tr("not yet");
    if (s.heard)
        return LiveInputsPanel::tr("now");
    const qint64 sec = s.agoMs / 1000;
    if (sec < 90)
        return LiveInputsPanel::tr("%1 s ago").arg(sec);
    return LiveInputsPanel::tr("%1 min ago").arg(sec / 60);
}

/** @a text as a tip: letters, whatever a name from the network is. */
QString plainTip(const QString &text)
{
    return text.contains(QLatin1Char('<')) ? Qt::convertFromPlainText(text, Qt::WhiteSpaceNormal) : text;
}

/** Set what changed only: a meter's cell alone is painted then. */
void put(QTreeWidgetItem *it, int column, int role, const QVariant &value)
{
    if (it->data(column, role) != value)
        it->setData(column, role, value);
}

/** One row's settings. */
class LiveInputDialog final : public QDialog
{
public:
    LiveInputDialog(Doc *doc, int row, const LiveInputs::Input &input, QWidget *parent)
        : QDialog(parent)
        , m_doc(doc)
        , m_row(row)
        , m_was(input)
    {
        setObjectName(QStringLiteral("liveInputDialog"));
        setProperty("helpTopic", QStringLiteral("show-control.md"));
        setWindowTitle(row < 0 ? LiveInputsPanel::tr("New Live Input") : LiveInputsPanel::tr("Edit Live Input"));
        QVBoxLayout *lay = new QVBoxLayout(this);
        QFormLayout *form = new QFormLayout;
        lay->addLayout(form);

        m_name = new QLineEdit(input.name, this);
        m_name->setObjectName(QStringLiteral("liveInputName"));
        m_name->setMaxLength(LiveInputs::longestName());
        m_name->setToolTip(LiveInputsPanel::tr("What it is called everywhere in the show. Whoever uses it follows "
                                               "a new name."));
        form->addRow(LiveInputsPanel::tr("Name:"), m_name);

        m_address = new QLineEdit(input.address, this);
        m_address->setObjectName(QStringLiteral("liveInputAddress"));
        m_address->setMaxLength(OscValues::kLongestAddress);
        m_address->setPlaceholderText(QStringLiteral("/studiolive/line/1"));
        m_address->setToolTip(LiveInputsPanel::tr("The OSC address the other app sends it on."));
        form->addRow(LiveInputsPanel::tr("OSC address:"), m_address);

        auto number = [this](const char *name, double value, const QString &tip) {
            QDoubleSpinBox *spin = new QDoubleSpinBox(this);
            spin->setObjectName(QLatin1String(name));
            spin->setRange(-1e6, 1e6);
            spin->setDecimals(3);
            spin->setValue(value);
            spin->setToolTip(tip);
            return spin;
        };
        m_low = number("liveInputLow", input.low,
                       LiveInputsPanel::tr("The number the other app sends for nothing at all: 0, or -60 from one "
                                           "that sends dB."));
        m_high = number("liveInputHigh", input.high,
                        LiveInputsPanel::tr("The number it sends for full: 1, 100, 127, or 0 from one that sends dB."));
        QHBoxLayout *range = new QHBoxLayout;
        range->addWidget(m_low);
        range->addWidget(new QLabel(LiveInputsPanel::tr("is nothing,"), this));
        range->addWidget(m_high);
        range->addWidget(new QLabel(LiveInputsPanel::tr("is full"), this));
        range->addStretch();
        form->addRow(LiveInputsPanel::tr("Its numbers:"), range);
        if (row >= 0)
        {
            m_now = quietLabel(QString(), this);
            m_now->setObjectName(QStringLiteral("liveInputNow"));
            form->addRow(QString(), m_now);
            QTimer *t = new QTimer(this);
            connect(t, &QTimer::timeout, this, [this]() { showNow(); });
            t->start(kTickMs);
        }

        m_quiet = new QComboBox(this);
        m_quiet->setObjectName(QStringLiteral("liveInputQuiet"));
        m_quiet->addItem(LiveInputsPanel::tr("Falls to Nothing"), int(LiveInputs::Falls));
        m_quiet->addItem(LiveInputsPanel::tr("Stays Where It Was"), int(LiveInputs::Holds));
        m_quiet->setCurrentIndex(m_quiet->findData(int(input.quiet)));
        m_quiet->setToolTip(LiveInputsPanel::tr("Its value once nothing has been heard for %1 seconds.")
                                .arg(LiveInputs::quietMs() / 1000));
        form->addRow(LiveInputsPanel::tr("When it goes quiet:"), m_quiet);

        m_why = new QLabel(this);
        m_why->setObjectName(QStringLiteral("liveInputWhy"));
        m_why->setWordWrap(true);
        m_why->setTextFormat(Qt::PlainText);
        lay->addWidget(m_why);

        QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        m_ok = buttons->button(QDialogButtonBox::Ok);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        lay->addWidget(buttons);

        connect(m_name, &QLineEdit::textChanged, this, [this]() { check(); });
        connect(m_address, &QLineEdit::textChanged, this, [this]() { check(); });
        connect(m_low, &QDoubleSpinBox::valueChanged, this, [this]() { check(); });
        connect(m_high, &QDoubleSpinBox::valueChanged, this, [this]() { check(); });
        check();
        if (row >= 0)
            showNow();
    }

    LiveInputs::Input input() const
    {
        LiveInputs::Input in = m_was;
        in.name = OscValues::plainLabel(m_name->text());
        in.address = m_address->text().trimmed();
        // A range the field shows rounded, and nobody touched, stays as it was.
        if (m_low->value() != m_lowShown)
            in.low = m_low->value();
        if (m_high->value() != m_highShown)
            in.high = m_high->value();
        in.quiet = LiveInputs::Quiet(m_quiet->currentData().toInt());
        return in;
    }

private:
    void check()
    {
        if (!m_shown)
        {
            m_lowShown = m_low->value();
            m_highShown = m_high->value();
            m_shown = true;
        }
        const QString why = m_doc->liveInputs()->problem(input(), m_row);
        m_why->setText(why);
        m_why->setStyleSheet(StateColours::textStyle(StateColours::Warn));
        m_ok->setEnabled(why.isEmpty());
        m_ok->setToolTip(why);
    }
    void showNow()
    {
        const LiveInputs::State s = m_doc->liveInputs()->state(m_row);
        const QString is = s.agoMs < 0 ? LiveInputsPanel::tr("Nothing has arrived for it yet.")
                                       : LiveInputsPanel::tr("It sent %1, %2.").arg(QString::number(s.raw, 'g', 4),
                                                                                  heardText(s));
        if (m_now->text() != is)
            m_now->setText(is);
    }

    Doc *m_doc;
    int m_row;
    LiveInputs::Input m_was;
    QLineEdit *m_name, *m_address;
    QDoubleSpinBox *m_low, *m_high;
    QComboBox *m_quiet;
    QLabel *m_why;
    QLabel *m_now = nullptr;
    QPushButton *m_ok = nullptr;
    double m_lowShown = 0.0, m_highShown = 1.0;
    bool m_shown = false;
};
}

/****************************************************************************
 * The page
 ****************************************************************************/

LiveInputsPanel::LiveInputsPanel(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_timer(new QTimer(this))
{
    setObjectName(QStringLiteral("liveInputsPanel"));
    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(quietLabel(tr("Numbers other apps send while the show runs, such as how loud each microphone is "
                                 "from the mixer's app. An effect uses them by name: Voices lights whoever is "
                                 "singing. They never fire a cue."), this));
    lay->addWidget(buildListen());
    lay->addWidget(buildList(), 1);
    lay->addWidget(buildStrays());

    m_timer->setInterval(kTickMs);
    connect(m_timer, &QTimer::timeout, this, &LiveInputsPanel::slotTick);
    connect(m_doc->liveInputs(), &LiveInputs::changed, this, &LiveInputsPanel::slotListChanged);
    connect(m_doc, &Doc::modeChanged, this, [this]() {
        letGoOfTry();
        slotSelectionChanged();
    });
    connect(m_doc, &Doc::clearing, this, &LiveInputsPanel::letGoOfTry);
    connect(StateColours::instance(), &StateColours::changed, this, &LiveInputsPanel::slotListenerChanged);

    setListener(nullptr);
    rebuildList();
    updateStrays();
}

QWidget *LiveInputsPanel::buildListen()
{
    QWidget *box = new QWidget(this);
    QFormLayout *form = new QFormLayout(box);
    form->setContentsMargins(0, 0, 0, 0);

    QHBoxLayout *row = new QHBoxLayout;
    m_on = new QCheckBox(tr("Listen on port"), box);
    m_on->setObjectName(QStringLiteral("liveInputsOn"));
    m_on->setToolTip(tr("This computer's own setting, off until you turn it on here."));
    m_port = new QSpinBox(box);
    m_port->setObjectName(QStringLiteral("liveInputsPort"));
    m_port->setRange(1, 65535);
    m_port->setKeyboardTracking(false);
    m_port->setToolTip(tr("The port the other app sends to. %1 unless something else has it.")
                           .arg(LiveInputListener::DefaultPort));
    m_from = new QComboBox(box);
    m_from->setObjectName(QStringLiteral("liveInputsFrom"));
    m_from->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_from->setToolTip(tr("Whose numbers to take: apps on this computer, or those on one of its networks too. "
                          "Anything from another network is not read."));
    QLabel *fromLabel = new QLabel(tr("From"), box);
    fromLabel->setBuddy(m_from);
    row->addWidget(m_on);
    row->addWidget(m_port);
    row->addSpacing(12);
    row->addWidget(fromLabel);
    row->addWidget(m_from);
    row->addStretch();
    form->addRow(row);

    m_where = quietLabel(QString(), box);
    m_where->setObjectName(QStringLiteral("liveInputsWhere"));
    m_where->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(m_where);

    m_status = new QLabel(box);
    m_status->setObjectName(QStringLiteral("liveInputsStatus"));
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::PlainText);
    form->addRow(tr("Status:"), m_status);

    m_refused = new QLabel(box);
    m_refused->setObjectName(QStringLiteral("liveInputsRefused"));
    m_refused->setWordWrap(true);
    m_refused->setTextFormat(Qt::PlainText);
    m_refused->hide();
    form->addRow(m_refused);

    connect(m_on, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_updating && m_listener)
            m_listener->setOn(on);
    });
    connect(m_port, &QSpinBox::valueChanged, this, [this](int port) {
        if (!m_updating && m_listener)
            m_listener->setPort(port);
    });
    connect(m_from, &QComboBox::activated, this, [this](int at) {
        if (!m_updating && m_listener)
            m_listener->setFrom(m_from->itemData(at).toString());
    });
    return box;
}

QWidget *LiveInputsPanel::buildList()
{
    QWidget *box = new QWidget(this);
    QVBoxLayout *lay = new QVBoxLayout(box);
    lay->setContentsMargins(0, 8, 0, 0);
    QLabel *title = new QLabel(tr("In this show"), box);
    title->setObjectName(QStringLiteral("liveInputsTitle"));
    lay->addWidget(title);

    m_list = new HintList(tr("Nothing in the list yet. Turn on listening and start the mixer's app: what it sends "
                             "shows up below, to be added here."), box);
    m_list->setObjectName(QStringLiteral("liveInputsList"));
    m_list->setHeaderLabels({ tr("Name"), tr("Whose Mic"), tr("Level"), tr("Heard") });
    m_list->headerItem()->setToolTip(ColWhose, tr("The people and things on the plot this microphone is for."));
    m_list->headerItem()->setToolTip(ColHeard, tr("When something last arrived for it."));
    m_list->setItemDelegateForColumn(ColLevel, new MeterDelegate(m_list));
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setMinimumHeight(180);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(ColName, QHeaderView::Interactive);
    m_list->header()->setSectionResizeMode(ColWhose, QHeaderView::Interactive);
    m_list->header()->setSectionResizeMode(ColLevel, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(ColHeard, QHeaderView::Fixed);
    m_list->setColumnWidth(ColName, 160);
    m_list->setColumnWidth(ColWhose, 170);
    m_list->setColumnWidth(ColHeard, m_list->fontMetrics().horizontalAdvance(tr("%1 min ago").arg(888)) + 24);
    title->setBuddy(m_list);
    lay->addWidget(m_list, 1);

    QHBoxLayout *row = new QHBoxLayout;
    m_new = new QPushButton(tr("New…"), box);
    m_new->setObjectName(QStringLiteral("liveInputsNew"));
    m_new->setToolTip(tr("A row by hand, for an app that isn't sending yet."));
    m_edit = new QPushButton(tr("Edit…"), box);
    m_edit->setObjectName(QStringLiteral("liveInputsEdit"));
    m_whose = new QPushButton(tr("Whose Mic"), box);
    m_whose->setObjectName(QStringLiteral("liveInputsWhose"));
    QMenu *targets = new QMenu(m_whose);
    m_whose->setMenu(targets);
    connect(targets, &QMenu::aboutToShow, this, [this, targets]() {
        targets->clear();
        const int at = current();
        if (at >= 0)
            fillTargetsMenu(targets, m_doc, m_doc->liveInputs()->inputs().at(at).name);
    });
    m_try = new QPushButton(tr("Hold to Try"), box);
    m_try->setObjectName(QStringLiteral("liveInputsTry"));
    m_try->setAutoDefault(false);
    m_remove = new QPushButton(tr("Remove"), box);
    m_remove->setObjectName(QStringLiteral("liveInputsRemove"));
    for (QPushButton *b : { m_new, m_edit, m_whose, m_try, m_remove })
        row->addWidget(b);
    row->addStretch();
    lay->addLayout(row);

    connect(m_list, &QTreeWidget::currentItemChanged, this, &LiveInputsPanel::slotSelectionChanged);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *, int column) {
        if (column == ColWhose && m_whose->isEnabled())
            m_whose->showMenu();
        else if (m_edit->isEnabled())
            slotEdit();
    });
    connect(m_list, &QTreeWidget::customContextMenuRequested, this, &LiveInputsPanel::slotListMenu);
    connect(m_new, &QPushButton::clicked, this, &LiveInputsPanel::slotNew);
    connect(m_edit, &QPushButton::clicked, this, &LiveInputsPanel::slotEdit);
    connect(m_remove, &QPushButton::clicked, this, &LiveInputsPanel::slotRemove);
    connect(m_try, &QPushButton::pressed, this, [this]() {
        const int at = current();
        if (at < 0)
            return;
        const QString name = m_doc->liveInputs()->inputs().at(at).name;
        if (m_doc->liveInputs()->setTried(name, true))
            m_trying = name;
    });
    connect(m_try, &QPushButton::released, this, &LiveInputsPanel::letGoOfTry);
    return box;
}

QWidget *LiveInputsPanel::buildStrays()
{
    QWidget *box = new QWidget(this);
    QVBoxLayout *lay = new QVBoxLayout(box);
    lay->setContentsMargins(0, 8, 0, 0);
    QLabel *title = new QLabel(tr("Heard now, not in the list"), box);
    lay->addWidget(title);

    m_strays = new HintList(QString(), box);
    m_strays->setObjectName(QStringLiteral("liveInputsStrays"));
    m_strays->setHeaderLabels({ tr("Its Name There"), tr("OSC Address"), tr("From"), tr("Level") });
    m_strays->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_strays->setItemDelegateForColumn(StrayLevel, new MeterDelegate(m_strays));
    m_strays->setMinimumHeight(120);
    m_strays->setColumnWidth(StrayName, 160);
    m_strays->setColumnWidth(StrayAddress, 170);
    m_strays->header()->setStretchLastSection(true);
    title->setBuddy(m_strays);
    lay->addWidget(m_strays);

    QHBoxLayout *row = new QHBoxLayout;
    m_add = new QPushButton(tr("Add"), box);
    m_add->setObjectName(QStringLiteral("liveInputsAdd"));
    m_addAll = new QPushButton(tr("Add All"), box);
    m_addAll->setObjectName(QStringLiteral("liveInputsAddAll"));
    m_addAll->setToolTip(tr("One row for each. A person on the plot with the same name gets the mic."));
    row->addWidget(m_add);
    row->addWidget(m_addAll);
    row->addStretch();
    lay->addLayout(row);

    connect(m_strays, &QTreeWidget::itemSelectionChanged, this, &LiveInputsPanel::slotSelectionChanged);
    connect(m_strays, &QTreeWidget::itemDoubleClicked, this, [this]() {
        if (m_add->isEnabled())
            slotAdd();
    });
    connect(m_add, &QPushButton::clicked, this, &LiveInputsPanel::slotAdd);
    connect(m_addAll, &QPushButton::clicked, this, &LiveInputsPanel::slotAddAll);
    return box;
}

/****************************************************************************
 * Listening
 ****************************************************************************/

void LiveInputsPanel::setListener(LiveInputListener *listener)
{
    if (m_listener)
        disconnect(m_listener, nullptr, this, nullptr);
    m_listener = listener;
    for (QWidget *w : { static_cast<QWidget *>(m_on), static_cast<QWidget *>(m_port),
                        static_cast<QWidget *>(m_from) })
        w->setEnabled(listener != nullptr);
    if (listener != nullptr)
    {
        connect(listener, &LiveInputListener::settingsChanged, this, &LiveInputsPanel::slotListenerChanged);
        connect(listener, &LiveInputListener::statusChanged, this, &LiveInputsPanel::slotListenerChanged);
        connect(listener, &LiveInputListener::heardChanged, this, &LiveInputsPanel::checkSummary);
    }
    slotListenerChanged();
}

void LiveInputsPanel::fillNetworks()
{
    const QList<LiveInputListener::Network> nets = LiveInputListener::networks();
    const QString picked = LiveInputListener::from();
    QStringList names{ tr("This Computer Only") }, data{ QString() };
    QString address;
    for (const LiveInputListener::Network &n : nets)
    {
        if (n.network == picked)
            address = n.address;
        if (data.contains(n.network))
            continue;
        names << tr("%1 (%2)").arg(n.network, n.line);
        data << n.network;
    }
    if (!data.contains(picked))
    {
        names << tr("%1 (not on this computer now)").arg(picked);
        data << picked;
    }
    // Set only what changed: an open list isn't pulled away.
    bool same = m_from->count() == names.size();
    for (int i = 0; same && i < names.size(); ++i)
        same = m_from->itemText(i) == names.at(i) && m_from->itemData(i).toString() == data.at(i);
    const bool was = m_updating;
    m_updating = true;
    if (!same)
    {
        m_from->clear();
        for (int i = 0; i < names.size(); ++i)
            m_from->addItem(names.at(i), data.at(i));
    }
    m_from->setCurrentIndex(int(data.indexOf(picked)));
    m_updating = was;
    m_where->setText(address.isEmpty()
        ? tr("The other app sends to 127.0.0.1, port %1.").arg(LiveInputListener::port())
        : tr("The other app sends to %1, port %2 (127.0.0.1 from this computer).")
              .arg(address).arg(LiveInputListener::port()));
}

void LiveInputsPanel::slotListenerChanged()
{
    m_updating = true;
    m_on->setChecked(LiveInputListener::isOn());
    m_port->setValue(LiveInputListener::port());
    m_updating = false;
    fillNetworks();
    const bool on = m_listener && m_listener->state() != LiveInputListener::Off;
    m_status->setText(m_listener ? m_listener->status() : tr("Not started"));
    StateColours::Role role = StateColours::Muted;
    if (on)
        role = m_listener->state() == LiveInputListener::Listening ? StateColours::Safe
               : m_listener->state() == LiveInputListener::Away    ? StateColours::Warn
                                                                   : StateColours::Risk;
    m_status->setStyleSheet(StateColours::textStyle(role));
    const QString refused = m_listener ? m_listener->refused() : QString();
    m_refused->setText(refused);
    m_refused->setStyleSheet(StateColours::textStyle(StateColours::Warn));
    m_refused->setVisible(!refused.isEmpty());
    updateStrays();
    checkSummary();
}

QString LiveInputsPanel::summary() const
{
    if (!LiveInputListener::isOn())
        return tr("Off");
    const int rows = m_doc->liveInputs()->count();
    const QString port = tr("Port %1").arg(LiveInputListener::port());
    if (!m_listener)
        return port;
    if (m_listener->state() == LiveInputListener::Failed || m_listener->state() == LiveInputListener::Away)
        return tr("%1 · %2").arg(port, m_listener->state() == LiveInputListener::Failed
                                           ? tr("can't listen") : tr("its network is away"));
    if (rows == 0)
        return tr("%1 · nothing in the list").arg(port);
    return tr("%1 · %2 of %3 heard").arg(port).arg(m_listener->heardCount()).arg(rows);
}

void LiveInputsPanel::checkSummary()
{
    const QString now = summary();
    if (now == m_lastSummary)
        return;
    m_lastSummary = now;
    emit summaryChanged();
}

/****************************************************************************
 * The list
 ****************************************************************************/

int LiveInputsPanel::current() const
{
    const QTreeWidgetItem *it = m_list->currentItem();
    return it == nullptr ? -1 : m_doc->liveInputs()->indexOf(it->data(ColName, RoleName).toString());
}

void LiveInputsPanel::select(const QString &name)
{
    for (int i = 0; i < m_list->topLevelItemCount(); ++i)
        if (m_list->topLevelItem(i)->data(ColName, RoleName).toString().compare(name, Qt::CaseInsensitive) == 0)
        {
            m_list->setCurrentItem(m_list->topLevelItem(i));
            m_list->scrollToItem(m_list->topLevelItem(i));
            return;
        }
}

void LiveInputsPanel::slotListChanged()
{
    rebuildList();
    updateStrays();
    checkSummary();
}

void LiveInputsPanel::rebuildList()
{
    const LiveInputs *inputs = m_doc->liveInputs();
    const MonitorProperties *props = m_doc->monitorProperties();
    const QList<LiveInputs::Input> rows = inputs->inputs();
    const int had = m_list->indexOfTopLevelItem(m_list->currentItem());
    const QString picked = m_list->currentItem() ? m_list->currentItem()->data(ColName, RoleName).toString()
                                                 : QString();
    QSignalBlocker quiet(m_list);
    while (m_list->topLevelItemCount() > rows.size())
        delete m_list->takeTopLevelItem(m_list->topLevelItemCount() - 1);
    while (m_list->topLevelItemCount() < rows.size())
        m_list->addTopLevelItem(new QTreeWidgetItem);
    int at = -1;
    for (int i = 0; i < rows.size(); ++i)
    {
        QTreeWidgetItem *it = m_list->topLevelItem(i);
        const LiveInputs::Input &in = rows.at(i);
        put(it, ColName, RoleName, in.name);
        put(it, ColName, Qt::DisplayRole, in.name);
        put(it, ColName, Qt::ToolTipRole, plainTip(tr("Heard on %1").arg(in.address)));
        QStringList whose;
        for (quint32 id : inputs->targetsOf(in.name))
            if (const StageTarget *t = props->stageTarget(id))
                whose << t->name();
        whose.sort(Qt::CaseInsensitive);
        put(it, ColWhose, Qt::DisplayRole, whose.isEmpty() ? tr("nobody's yet") : whose.join(QStringLiteral(", ")));
        put(it, ColWhose, Qt::ForegroundRole,
            whose.isEmpty() ? QVariant(QBrush(AppUtil::quietTextColor(palette()))) : QVariant());
        if (in.name == picked)
            at = i;
    }
    // Gone: the one in its place, so Remove can be pressed again.
    if (at < 0 && had >= 0 && !rows.isEmpty())
        at = qMin(had, int(rows.size()) - 1);
    m_list->setCurrentItem(at >= 0 ? m_list->topLevelItem(at) : nullptr);
    quiet.unblock();
    updateMeters();
    slotSelectionChanged();
}

void LiveInputsPanel::updateMeters()
{
    const LiveInputs *inputs = m_doc->liveInputs();
    for (int i = 0; i < m_list->topLevelItemCount() && i < inputs->count(); ++i)
    {
        QTreeWidgetItem *it = m_list->topLevelItem(i);
        const LiveInputs::State s = inputs->state(i);
        put(it, ColLevel, RoleHeard, s.heard);
        put(it, ColLevel, RoleLevel, qRound(s.level * 1000.0));
        put(it, ColHeard, Qt::DisplayRole, heardText(s));
        put(it, ColHeard, Qt::ToolTipRole,
            s.from.isEmpty() ? QString()
                             : plainTip(s.label.isEmpty() ? tr("From %1").arg(s.from)
                                                                   : tr("From %1, where it is called %2")
                                                                         .arg(s.from, s.label)));
    }
}

void LiveInputsPanel::slotSelectionChanged()
{
    if (!m_trying.isEmpty())
        letGoOfTry();
    const int at = current();
    const bool design = m_doc->mode() == Doc::Design;
    const QString pick = at < 0 ? tr("Pick a row first.") : QString();
    m_new->setEnabled(m_doc->liveInputs()->count() < LiveInputs::mostInputs());
    m_edit->setEnabled(at >= 0);
    m_edit->setToolTip(at < 0 ? pick : tr("Its name, its address and what its numbers mean."));
    m_whose->setEnabled(at >= 0);
    m_whose->setToolTip(at < 0 ? pick : tr("The people and things on the plot this microphone is for."));
    m_remove->setEnabled(at >= 0);
    m_remove->setToolTip(pick);
    m_try->setEnabled(at >= 0 && design);
    m_try->setToolTip(at < 0 ? pick
                      : design ? tr("While you hold it, everything that uses this input is as if it were at %1%: "
                                    "see it with no mixer in the room.").arg(qRound(LiveInputs::tryLevel() * 100))
                               : tr("Only in Design."));
    m_add->setEnabled(!m_strays->selectedItems().isEmpty());
    m_add->setToolTip(m_add->isEnabled() ? tr("A row for each one picked. A person on the plot with the same name "
                                              "gets the mic.")
                                         : tr("Pick what to add first."));
    m_addAll->setEnabled(m_strays->topLevelItemCount() > 0);
}

void LiveInputsPanel::letGoOfTry()
{
    if (m_trying.isEmpty())
        return;
    m_doc->liveInputs()->setTried(m_trying, false);
    m_trying.clear();
}

void LiveInputsPanel::slotNew()
{
    LiveInputs *inputs = m_doc->liveInputs();
    LiveInputs::Input in;
    in.name = inputs->freeName(tr("Input"));
    LiveInputDialog dlg(m_doc, -1, in, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const LiveInputs::Input made = dlg.input();
    if (inputs->add(made) >= 0)
        select(made.name);
}

void LiveInputsPanel::slotEdit()
{
    LiveInputs *inputs = m_doc->liveInputs();
    const int at = current();
    if (at < 0)
        return;
    // By its name after the window: the list may be another meanwhile.
    const LiveInputs::Input was = inputs->inputs().at(at);
    LiveInputDialog dlg(m_doc, at, was, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const int now = inputs->indexOf(was.name);
    const LiveInputs::Input to = dlg.input();
    if (now >= 0 && inputs->change(now, to))
        select(to.name);
}

void LiveInputsPanel::slotRemove()
{
    LiveInputs *inputs = m_doc->liveInputs();
    const int at = current();
    if (at < 0)
        return;
    const QString name = inputs->inputs().at(at).name;
    if (!inputs->targetsOf(name).isEmpty())
    {
        QMessageBox ask(QMessageBox::Question, tr("Remove Live Input"),
                        tr("%1 is somebody's mic. Take it out of the list?").arg(name),
                        QMessageBox::Yes | QMessageBox::Cancel, this);
        ask.setTextFormat(Qt::PlainText);
        ask.setInformativeText(tr("They keep it: a row with that name works for them again."));
        if (ask.exec() != QMessageBox::Yes)
            return;
    }
    inputs->remove(inputs->indexOf(name));
}

void LiveInputsPanel::slotListMenu(const QPoint &pos)
{
    QTreeWidgetItem *it = m_list->itemAt(pos);
    if (it == nullptr)
        return;
    m_list->setCurrentItem(it);
    QMenu menu;             // no parent: the row may go while it is open
    menu.setPalette(palette());
    QAction *edit = menu.addAction(tr("Edit…"), this, &LiveInputsPanel::slotEdit);
    edit->setEnabled(m_edit->isEnabled());
    QMenu *whose = menu.addMenu(tr("Whose Mic"));
    whose->setEnabled(m_whose->isEnabled());
    fillTargetsMenu(whose, m_doc, it->data(ColName, RoleName).toString());
    menu.addSeparator();
    QAction *remove = menu.addAction(tr("Remove"), this, &LiveInputsPanel::slotRemove);
    remove->setEnabled(m_remove->isEnabled());
    menu.exec(m_list->viewport()->mapToGlobal(pos));
}

/****************************************************************************
 * Whose mic
 ****************************************************************************/

void LiveInputsPanel::fillTargetsMenu(QMenu *menu, Doc *doc, const QString &mic)
{
    LiveInputs *inputs = doc->liveInputs();
    const QList<quint32> has = inputs->targetsOf(mic);
    QList<StageTarget *> targets = doc->monitorProperties()->stageTargets();
    std::sort(targets.begin(), targets.end(), [](const StageTarget *a, const StageTarget *b) {
        const int c = QString::localeAwareCompare(a->name(), b->name());
        return c == 0 ? a->id() < b->id() : c < 0;
    });
    auto put = [&](QMenu *in, const StageTarget *t) {
        // An & in a name is a letter, not a key.
        QAction *a = in->addAction(QString(t->name()).replace(QLatin1Char('&'), QStringLiteral("&&")));
        a->setCheckable(true);
        a->setChecked(has.contains(t->id()));
        const quint32 id = t->id();
        QObject::connect(a, &QAction::triggered, inputs, [inputs, mic, id](bool on) {
            QList<quint32> now = inputs->targetsOf(mic);
            now.removeAll(id);
            if (on)
                now << id;
            inputs->setTargetsOf(mic, now);
        });
    };
    bool people = false, others = false;
    for (const StageTarget *t : std::as_const(targets))
    {
        const bool person = t->kind() == StageTarget::Kind::Person;
        people = people || person;
        others = others || !person;
        if (person)
            put(menu, t);
    }
    if (targets.isEmpty())
        menu->addAction(tr("Nobody on the plot yet (Lighting Studio ▸ Add Target)"))->setEnabled(false);
    if (!others)
        return;
    QMenu *in = menu;
    if (people)
    {
        menu->addSeparator();
        in = menu->addMenu(tr("Other Targets"));
    }
    for (const StageTarget *t : std::as_const(targets))
        if (t->kind() != StageTarget::Kind::Person)
            put(in, t);
}

void LiveInputsPanel::fillMicsMenu(QMenu *menu, Doc *doc, const QStringList &mics,
                                   const std::function<void(const QStringList &)> &to)
{
    QStringList names = doc->liveInputs()->names();
    for (const QString &m : mics)
        if (!names.contains(m, Qt::CaseInsensitive))
            names << m;             // taken out of the list: can be unticked
    if (names.isEmpty())
        menu->addAction(tr("No live inputs yet (Connections ▸ Live inputs)"))->setEnabled(false);
    for (const QString &name : std::as_const(names))
    {
        QAction *a = menu->addAction(QString(name).replace(QLatin1Char('&'), QStringLiteral("&&")));
        a->setCheckable(true);
        a->setChecked(mics.contains(name, Qt::CaseInsensitive));
        QObject::connect(a, &QAction::triggered, menu, [mics, name, to](bool on) {
            QStringList now = mics;
            now.removeIf([&name](const QString &m) { return m.compare(name, Qt::CaseInsensitive) == 0; });
            if (on)
                now << name;
            to(now);
        });
    }
}

QString LiveInputsPanel::micsText(const QStringList &mics)
{
    return mics.isEmpty() ? tr("None") : mics.join(QStringLiteral(", "));
}

/****************************************************************************
 * Heard, and in no list
 ****************************************************************************/

void LiveInputsPanel::updateStrays()
{
    const QList<LiveInputs::Stray> strays = m_doc->liveInputs()->strays();
    bool same = strays.size() == m_strays->topLevelItemCount();
    for (int i = 0; same && i < strays.size(); ++i)
        same = m_strays->topLevelItem(i)->data(StrayName, RoleName).toString() == strays.at(i).address;
    if (!same)
    {
        QSet<QString> picked;
        for (const QTreeWidgetItem *it : m_strays->selectedItems())
            picked << it->data(StrayName, RoleName).toString();
        QSignalBlocker quiet(m_strays);
        m_strays->clear();
        for (const LiveInputs::Stray &s : strays)
        {
            QTreeWidgetItem *it = new QTreeWidgetItem(m_strays);
            it->setData(StrayName, RoleName, s.address);
            it->setText(StrayAddress, s.address);
            it->setSelected(picked.contains(s.address));
        }
        quiet.unblock();
    }
    for (int i = 0; i < strays.size(); ++i)
    {
        QTreeWidgetItem *it = m_strays->topLevelItem(i);
        const LiveInputs::Stray &s = strays.at(i);
        put(it, StrayName, Qt::DisplayRole, s.label.isEmpty() ? tr("(no name)") : s.label);
        put(it, StrayFrom, Qt::DisplayRole, s.from);
        put(it, StrayLevel, RoleHeard, s.agoMs < LiveInputs::quietMs());
        put(it, StrayLevel, RoleLevel, qRound(qBound(0.0, s.value, 1.0) * 1000.0));
        put(it, StrayLevel, Qt::ToolTipRole, tr("It sent %1").arg(QString::number(s.value, 'g', 4)));
    }
    const bool on = m_listener && m_listener->state() != LiveInputListener::Off;
    static_cast<HintList *>(m_strays)->setHint(
        !on ? tr("Listening is off.")
            : m_listener->heardCount() > 0
                  ? tr("Everything that arrives is in the list.")
                  : tr("Nothing arrives yet. In the mixer's app, turn on sending levels to this computer."));
    if (!same)
        slotSelectionChanged();
}

void LiveInputsPanel::addStrays(const QStringList &addresses)
{
    LiveInputs *inputs = m_doc->liveInputs();
    QString last;
    int left = 0;
    for (const LiveInputs::Stray &s : inputs->strays())
    {
        if (!addresses.contains(s.address))
            continue;
        LiveInputs::Input in;
        in.address = s.address;
        const QString tail = s.address.section(QLatin1Char('/'), -1);
        in.name = inputs->freeName(!s.label.isEmpty() ? s.label
                                                      : tail.isEmpty() ? s.address : tr("Input %1").arg(tail));
        if (inputs->add(in) < 0)
        {
            ++left;
            continue;
        }
        last = in.name;
        /* The mixer calls the channel by who sings into it, as a rule: a
           target of that name, with no mic yet, gets it. */
        QList<quint32> theirs;
        for (const StageTarget *t : m_doc->monitorProperties()->stageTargets())
            if (t->mics().isEmpty() && t->name().trimmed().compare(in.name, Qt::CaseInsensitive) == 0)
                theirs << t->id();
        if (!theirs.isEmpty())
            inputs->setTargetsOf(in.name, theirs);
    }
    if (!last.isEmpty())
        select(last);
    if (left > 0)
        QMessageBox::information(this, tr("Live Inputs"),
                                 tr("%n left out: a show has at most %1 live inputs.", "", left)
                                     .arg(LiveInputs::mostInputs()));
}

void LiveInputsPanel::slotAdd()
{
    QStringList picked;
    for (const QTreeWidgetItem *it : m_strays->selectedItems())
        picked << it->data(StrayName, RoleName).toString();
    addStrays(picked);
}

void LiveInputsPanel::slotAddAll()
{
    QStringList all;
    for (int i = 0; i < m_strays->topLevelItemCount(); ++i)
        all << m_strays->topLevelItem(i)->data(StrayName, RoleName).toString();
    addStrays(all);
}

/****************************************************************************
 * On screen
 ****************************************************************************/

void LiveInputsPanel::slotTick()
{
    updateMeters();
    if (++m_ticks % 5 == 0)
        updateStrays();
    if (m_ticks % 30 == 0 && !m_from->view()->isVisible())
        fillNetworks();
}

void LiveInputsPanel::showEvent(QShowEvent *ev)
{
    // Who is on the plot may have changed on another tab.
    rebuildList();
    slotListenerChanged();
    m_timer->start();
    QWidget::showEvent(ev);
}

void LiveInputsPanel::hideEvent(QHideEvent *ev)
{
    m_timer->stop();
    letGoOfTry();
    QWidget::hideEvent(ev);
}
