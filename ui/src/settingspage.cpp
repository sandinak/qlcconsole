/*
  qlcconsole
  settingspage.cpp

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

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSet>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionGroupBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <memory>

#include "settingspage.h"
#include "statecolours.h"
#include "showlevel.h"
#include "fieldrow.h"
#include "apputil.h"

namespace
{
/** One row, with a thin line over it unless it is its section's first */
class RowBox final : public QWidget
{
public:
    explicit RowBox(QWidget *parent) : QWidget(parent) { }
    void setLine(bool on)
    {
        if (on != m_line)
        {
            m_line = on;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (!m_line)
            return;
        QColor c = palette().color(QPalette::WindowText);
        c.setAlpha(36);
        QPainter p(this);
        p.fillRect(QRect(0, 0, width(), 1), c);
    }

private:
    bool m_line = false;
};

/** Reads a number's setting again. Half typed (a phone connects, and the
 *  page is read again), it is never pulled from under the cursor: @a shown
 *  is its text as last read or taken. */
template <typename Spin, typename Get>
std::function<void()> loadNumber(Spin *spin, const Get &get, const std::shared_ptr<QString> &shown)
{
    return [spin, get, shown]() {
        if (spin->hasFocus() && spin->text() != *shown)
            return;
        spin->setValue(get());
        *shown = spin->text();
    };
}
}

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , m_layout(new QVBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(14);
}

/*****************************************************************************
 * Building it
 *****************************************************************************/

/****************************************************************************
 * A section
 ****************************************************************************/

SettingsSection::SettingsSection(const QString &title, QWidget *parent)
    : QGroupBox(title, parent)
{
}

void SettingsSection::setAdvanced(const QString &what)
{
    if (!m_advanced)
    {
        connect(StateColours::instance(), &StateColours::changed, this, QOverload<>::of(&QWidget::update));
        connect(ShowLevel::instance(), &ShowLevel::changed, this, QOverload<>::of(&QWidget::update));
    }
    m_advanced = true;
    setAccessibleName(tr("%1, Advanced").arg(title()));
    setToolTip(tr("Advanced: %1. Greyed at Standard (View ▸ Workspace).").arg(what));
    update();
}

void SettingsSection::setPicked(bool on)
{
    if (m_picked == on)
        return;
    m_picked = on;
    update();
}

void SettingsSection::paintEvent(QPaintEvent *event)
{
    QGroupBox::paintEvent(event);
    if (!m_picked)
        return;
    QStyleOptionGroupBox option;
    initStyleOption(&option);
    QRect frame = style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxFrame, this);
    // A Mac's frame is all of the box, its title too: the line goes under that.
    const QRect words = style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxLabel, this);
    if (!words.isEmpty())
        frame.setTop(qMax(frame.top(), words.bottom() + 1));
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(palette().color(QPalette::Active, QPalette::Highlight), 2));
    p.drawRoundedRect(QRectF(frame).adjusted(1, 1, -1, -1), 4, 4);
}

/* Its title only: a palette set on the box would colour every row in it. */
void SettingsSection::initStyleOption(QStyleOptionGroupBox *option) const
{
    QGroupBox::initStyleOption(option);
    if (!m_advanced || !ShowLevel::instance()->applies())
        return;
    const QColor on = AdvancedMark::ink(), off = AdvancedMark::ink(false);
    option->textColor = isEnabled() ? on : off;
    option->palette.setColor(QPalette::WindowText, on);
    option->palette.setColor(QPalette::Disabled, QPalette::WindowText, off);
}

/****************************************************************************
 * A page
 ****************************************************************************/

SettingsSection *SettingsPage::addSection(const QString &title, const QString &name, const QString &help)
{
    m_section = new SettingsSection(title, this);
    m_section->setObjectName(name);
    if (!help.isEmpty())
        m_section->setProperty("helpTopic", help);
    QVBoxLayout *rows = new QVBoxLayout(m_section);
    rows->setSpacing(0);
    rows->setContentsMargins(10, 4, 6, 4);
    m_layout->addWidget(m_section);
    return m_section;
}

QWidget *SettingsPage::addRow(const QString &label, const QString &tip, QWidget *control,
                              const std::function<void()> &load)
{
    Q_ASSERT(m_section != nullptr);
    RowBox *box = new RowBox(m_section);
    box->setToolTip(tip);
    QHBoxLayout *line = new QHBoxLayout(box);
    line->setContentsMargins(0, 5, 0, 5);
    line->setSpacing(10);
    if (!label.isEmpty())
    {
        QLabel *words = new QLabel(label, box);
        words->setWordWrap(true);
        words->setBuddy(control);
        // Under a tick's words, so every label of a section starts at one line.
        words->setIndent(style()->pixelMetric(QStyle::PM_IndicatorWidth)
                         + style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing));
        line->addWidget(words, 1);
        if (control->accessibleName().isEmpty())
            control->setAccessibleName(label);
    }
    control->setParent(box);
    line->addWidget(control, label.isEmpty() ? 1 : 0);
    QWidget *gap = nullptr;
    if (!label.isEmpty())
    {
        /* The place of a ↺ it hasn't got (track() puts one there), so every
           control ends at one line. */
        gap = new QWidget(box);
        gap->setFixedWidth(backWidth());
        line->addWidget(gap);
    }
    if (control->toolTip().isEmpty())
        control->setToolTip(tip);
    m_section->layout()->addWidget(box);

    Row row;
    row.box = box;
    row.control = control;
    row.section = m_section;
    row.label = label;
    row.tip = tip;
    row.load = load;
    row.gap = gap;
    m_rows << row;
    updateLines();
    return box;
}

int SettingsPage::backWidth() const
{
    return fontMetrics().horizontalAdvance(QStringLiteral("↺")) + 14;
}

void SettingsPage::track(QWidget *control, const std::function<bool()> &changed, const QString &byDefault,
                         const std::function<void()> &reset)
{
    track(control, changed, [byDefault]() { return byDefault; }, reset);
}

void SettingsPage::track(QWidget *control, const std::function<bool()> &changed,
                         const std::function<QString()> &byDefault, const std::function<void()> &reset)
{
    Row *row = rowOf(control);
    if (row == nullptr)
        return;
    row->changed = changed;
    row->byDefault = byDefault;
    row->reset = reset;
    QToolButton *back = new QToolButton(row->box);
    back->setObjectName(control->objectName() + QStringLiteral("Default"));
    back->setText(QStringLiteral("↺"));
    back->setAutoRaise(true);
    // Its place is kept, so nothing moves when it comes and goes.
    QSizePolicy keep = back->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    back->setSizePolicy(keep);
    back->setFixedWidth(backWidth());
    delete row->gap;
    row->gap = nullptr;
    row->box->layout()->addWidget(back);
    row->back = back;
    connect(back, &QToolButton::clicked, this, [this, control]() {
        Row *r = rowOf(control);
        if (r == nullptr || !r->reset || !r->control->isEnabled())
            return;
        r->reset();
        refresh();
        control->setFocus(Qt::OtherFocusReason);    // the ↺ is gone: not the next row
    });
    updateMark(*row);
}

void SettingsPage::onLoad(QWidget *control, const std::function<void()> &load)
{
    if (Row *row = rowOf(control))
    {
        row->load = load;
        load();
    }
}

void SettingsPage::addSearchWords(QWidget *control, const QString &words)
{
    if (Row *row = rowOf(control))
        row->words += QLatin1Char(' ') + words;
}

QCheckBox *SettingsPage::addCheck(const QString &name, const QString &label, const QString &tip,
                                  const std::function<bool()> &get, const std::function<void(bool)> &set,
                                  bool byDefault)
{
    return addCheck(name, label, tip, get, set, [byDefault]() { return byDefault; });
}

QCheckBox *SettingsPage::addCheck(const QString &name, const QString &label, const QString &tip,
                                  const std::function<bool()> &get, const std::function<void(bool)> &set,
                                  const std::function<bool()> &byDefault)
{
    QCheckBox *box = new QCheckBox(label);
    box->setObjectName(name);
    box->setChecked(get());
    addRow(QString(), tip, box, [box, get]() { box->setChecked(get()); });
    m_rows.last().label = label;
    track(box, [get, byDefault]() { return get() != byDefault(); },
          [byDefault]() { return byDefault() ? tr("on") : tr("off"); }, [set, byDefault]() { set(byDefault()); });
    connect(box, &QCheckBox::toggled, this, [this, box, set](bool on) {
        write(box, [set, on]() { set(on); });
    });
    return box;
}

QComboBox *SettingsPage::addChoice(const QString &name, const QString &label, const QString &tip,
                                   const Choices &choices, const std::function<QVariant()> &get,
                                   const std::function<void(const QVariant &)> &set, const QVariant &byDefault)
{
    QComboBox *box = new QComboBox();
    box->setObjectName(name);
    QString words, standard;
    for (const QPair<QString, QVariant> &c : choices)
    {
        box->addItem(c.first, c.second);
        words += QLatin1Char(' ') + c.first;
        if (c.second == byDefault)
            standard = c.first;
    }
    auto load = [box, get]() { box->setCurrentIndex(qMax(0, box->findData(get()))); };
    load();
    addRow(label, tip, box, load);
    addSearchWords(box, words);
    track(box, [get, byDefault]() { return get() != byDefault; }, standard,
          [set, byDefault]() { set(byDefault); });
    connect(box, &QComboBox::currentIndexChanged, this, [this, box, set](int) {
        write(box, [box, set]() { set(box->currentData()); });
    });
    return box;
}

QSpinBox *SettingsPage::addNumber(QSpinBox *spin, const QString &name, const QString &label, const QString &tip,
                                  const std::function<int()> &get, const std::function<void(int)> &set,
                                  int byDefault)
{
    spin->setObjectName(name);
    spin->setKeyboardTracking(false);       // 1 on the way to 15 is not a setting
    spin->setValue(get());
    auto shown = std::make_shared<QString>(spin->text());
    addRow(label, tip, spin, loadNumber(spin, get, shown));
    track(spin, [get, byDefault]() { return get() != byDefault; },
          spin->prefix() + QLocale().toString(byDefault) + spin->suffix(), [set, byDefault]() { set(byDefault); });
    connect(spin, &QSpinBox::valueChanged, this, [this, spin, set, shown](int v) {
        *shown = spin->text();
        write(spin, [set, v]() { set(v); });
    });
    return spin;
}

QDoubleSpinBox *SettingsPage::addNumber(QDoubleSpinBox *spin, const QString &name, const QString &label,
                                        const QString &tip, const std::function<double()> &get,
                                        const std::function<void(double)> &set, double byDefault)
{
    spin->setObjectName(name);
    spin->setKeyboardTracking(false);
    spin->setValue(get());
    auto shown = std::make_shared<QString>(spin->text());
    addRow(label, tip, spin, loadNumber(spin, get, shown));
    track(spin, [get, byDefault]() { return !qFuzzyCompare(1.0 + get(), 1.0 + byDefault); },
          spin->prefix() + spin->textFromValue(byDefault) + spin->suffix(), [set, byDefault]() { set(byDefault); });
    connect(spin, &QDoubleSpinBox::valueChanged, this, [this, spin, set, shown](double v) {
        *shown = spin->text();
        write(spin, [set, v]() { set(v); });
    });
    return spin;
}

QLineEdit *SettingsPage::addText(const QString &name, const QString &label, const QString &tip,
                                 const std::function<QString()> &get,
                                 const std::function<void(const QString &)> &set, const QString &placeholder)
{
    QLineEdit *edit = new QLineEdit(get());
    edit->setObjectName(name);
    edit->setPlaceholderText(placeholder);
    edit->setMinimumWidth(edit->fontMetrics().averageCharWidth() * 28);
    auto taken = std::make_shared<QString>(edit->text());
    addRow(label, tip, edit, [edit, get, taken]() {
        if (edit->text() != *taken)
            return;                     // still being typed: never pulled from under the cursor
        *taken = get();
        edit->setText(*taken);
    });
    addSearchWords(edit, placeholder);
    m_rows.last().commit = [this, edit, set, taken]() {
        if (edit->text() == *taken)
            return;
        const QString now = edit->text().trimmed();
        *taken = edit->text();
        write(edit, [set, now]() { set(now); });
    };
    connect(edit, &QLineEdit::editingFinished, this, m_rows.last().commit);
    return edit;
}

QPushButton *SettingsPage::addButton(const QString &name, const QString &label, const QString &words,
                                     const QString &tip, const std::function<void()> &pressed)
{
    QPushButton *button = new QPushButton(words);
    button->setObjectName(name);
    button->setAutoDefault(false);          // Return in a field presses nothing
    addRow(label, tip, button);
    addSearchWords(button, words);
    if (!label.isEmpty())
        button->setAccessibleName(QStringLiteral("%1: %2").arg(label, words));
    connect(button, &QPushButton::clicked, this, [pressed]() { pressed(); });
    return button;
}

QLabel *SettingsPage::addInfo(const QString &name, const QString &label, const QString &tip,
                              const std::function<QString()> &text)
{
    QLabel *value = new QLabel(text());
    value->setObjectName(name);
    value->setWordWrap(true);
    value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    addRow(label, tip, value, [value, text]() { value->setText(text()); });
    // Long ones (every network this computer is on) share the row evenly.
    if (QHBoxLayout *line = qobject_cast<QHBoxLayout *>(m_rows.last().box->layout()))
        line->setStretchFactor(value, 1);
    return value;
}

QLabel *SettingsPage::addNote(const QString &text, const QString &name)
{
    QLabel *note = new QLabel(text);
    note->setObjectName(name);
    note->setWordWrap(true);
    AppUtil::setThemedText(note);
    addRow(QString(), QString(), note);
    m_rows.last().note = true;
    updateLines();
    return note;
}

/*****************************************************************************
 * Using it
 *****************************************************************************/

SettingsPage::Row *SettingsPage::rowOf(const QWidget *control)
{
    for (Row &row : m_rows)
        if (row.control == control)
            return &row;
    return nullptr;
}

QToolButton *SettingsPage::backButton(const QWidget *control) const
{
    for (const Row &row : m_rows)
        if (row.control == control)
            return row.back;
    return nullptr;
}

void SettingsPage::write(QWidget *control, const std::function<void()> &set)
{
    if (m_loading)
        return;
    if (!control->isEnabled())
    {
        // Greyed: read, never written.
        if (Row *row = rowOf(control))
        {
            QScopedValueRollback<bool> loading(m_loading, true);
            if (row->load)
                row->load();
        }
        return;
    }
    set();
    refresh();
}

void SettingsPage::commit()
{
    const QList<Row> rows = m_rows;
    for (const Row &row : rows)
        if (row.commit)
            row.commit();
}

void SettingsPage::refresh()
{
    {
        QScopedValueRollback<bool> loading(m_loading, true);
        for (const Row &row : std::as_const(m_rows))
            if (row.load)
                row.load();
    }
    updateMarks();
}

void SettingsPage::updateMark(Row &row)
{
    if (!row.changed)
        return;
    const bool off = row.changed();
    const QString byDefault = row.byDefault();
    row.back->setAccessibleName(tr("Back to the default: %1").arg(byDefault));
    row.back->setToolTip(tr("Changed. The default is: %1. Click to go back to it.").arg(byDefault));
    row.back->setVisible(off);
    QString tip = row.now.isEmpty() ? row.tip : row.now;
    if (off)
        tip += QStringLiteral("\n\n") + tr("Changed. The default is: %1.").arg(byDefault);
    row.box->setToolTip(tip);
    row.control->setToolTip(tip);
}

void SettingsPage::setTip(QWidget *control, const QString &tip)
{
    Row *row = rowOf(control);
    if (row == nullptr)
        return;
    row->now = tip;
    const QString says = tip.isEmpty() ? row->tip : tip;
    row->box->setToolTip(says);
    control->setToolTip(says);
    updateMark(*row);
}

void SettingsPage::updateMarks()
{
    for (Row &row : m_rows)
        updateMark(row);
    emit changedCountChanged();
}

QList<SettingsSection *> SettingsPage::sections() const
{
    QList<SettingsSection *> out;
    for (const Row &row : m_rows)
        if (row.available && !row.note && !out.contains(row.section))
            out << row.section;
    return out;
}

int SettingsPage::changedCount() const
{
    int n = 0;
    for (const Row &row : m_rows)
        if (row.available && row.changed && row.changed())
            n++;
    return n;
}

int SettingsPage::filter(const QString &title, const QString &words, bool changedOnly)
{
    const QStringList wanted = words.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool all = wanted.isEmpty() && !changedOnly;
    int shown = 0;
    QSet<QGroupBox *> found;
    for (const Row &row : std::as_const(m_rows))
    {
        bool match = all || (!row.note && (!changedOnly || (row.changed && row.changed())));
        const QString in = row.label + QLatin1Char('\n') + row.tip + QLatin1Char('\n') + row.words
                           + QLatin1Char('\n') + row.section->title() + QLatin1Char('\n') + title;
        for (const QString &w : wanted)
            match = match && in.contains(w, Qt::CaseInsensitive);
        match = match && row.available;
        row.box->setVisible(match);
        if (match)
        {
            shown++;
            found << row.section;
        }
    }
    for (const Row &row : std::as_const(m_rows))
        row.section->setVisible(found.contains(row.section));
    updateLines();
    return shown;
}

void SettingsPage::setAvailable(QWidget *control, bool on)
{
    Row *row = rowOf(control);
    if (row == nullptr || row->available == on)
        return;
    const qsizetype before = sections().size();
    row->available = on;
    row->box->setVisible(on);
    bool any = false;
    for (const Row &r : std::as_const(m_rows))
        any = any || (r.section == row->section && r.available && !r.note);
    row->section->setVisible(any);
    updateLines();
    if (sections().size() != before)
        emit sectionsChanged();
}

void SettingsPage::updateLines()
{
    QSet<QGroupBox *> begun;
    for (const Row &row : std::as_const(m_rows))
    {
        if (row.box->isHidden())
            continue;
        static_cast<RowBox *>(row.box)->setLine(begun.contains(row.section) && !row.note);
        begun << row.section;
    }
}

void SettingsPage::setReadOnly(const QString &why)
{
    m_readOnly = !why.isEmpty();
    if (m_readOnlyNote == nullptr && m_readOnly)
    {
        m_readOnlyNote = new QLabel(this);
        m_readOnlyNote->setObjectName(QStringLiteral("settingsReadOnlyNote"));
        m_readOnlyNote->setWordWrap(true);
        m_layout->insertWidget(0, m_readOnlyNote);
    }
    if (m_readOnlyNote != nullptr)
    {
        m_readOnlyNote->setText(why);
        m_readOnlyNote->setVisible(m_readOnly);
    }
    for (const Row &row : std::as_const(m_rows))
        if (!row.note)
            row.box->setEnabled(!m_readOnly || row.usableReadOnly);
}

void SettingsPage::setUsableReadOnly(QWidget *control)
{
    if (Row *row = rowOf(control))
    {
        row->usableReadOnly = true;
        row->box->setEnabled(true);
    }
}
