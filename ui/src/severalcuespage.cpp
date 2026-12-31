/*
  Q Light Controller Plus
  severalcuespage.cpp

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

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>

#include <algorithm>

#include "severalcuespage.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "fixturegroup.h"
#include "fadetimespin.h"
#include "qlcpalette.h"
#include "fadeshape.h"
#include "itemicons.h"
#include "function.h"
#include "fieldrow.h"
#include "doc.h"

using namespace ShowTree;

/** What the palette list has besides palettes: "None (off here)", "Clear". */
enum { NoneChoice = -1, ClearChoice = -2 };

/** A box whose cues don't agree shows this and nothing chosen. */
static void showChoice(QComboBox *box, bool same, int value)
{
    const QSignalBlocker block(box);
    box->setCurrentIndex(same ? box->findData(value) : -1);
}

static void showTick(QCheckBox *box, bool same, bool on)
{
    const QSignalBlocker block(box);
    // The third state is only ever shown: a click goes from it to ticked.
    box->setTristate(!same);
    box->setCheckState(!same ? Qt::PartiallyChecked : on ? Qt::Checked : Qt::Unchecked);
}

SeveralCuesPage::SeveralCuesPage(Doc *doc, const ShowTreeCommand *commander, QWidget *parent)
    : QScrollArea(parent)
    , m_doc(doc)
    , m_commander(commander)
{
    setObjectName(QStringLiteral("stSeveralCues"));
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    QWidget *inner = new QWidget(this);
    setWidget(inner);
    m_form = new QFormLayout(inner);
    m_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_form->setVerticalSpacing(qMax(9, m_form->verticalSpacing()));

    m_title = new QLabel(inner);
    m_title->setObjectName(QStringLiteral("stSeveralTitle"));
    m_title->setWordWrap(true);
    m_title->setTextFormat(Qt::PlainText);
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_form->addRow(m_title);
    QLabel *what = new QLabel(tr("What you set here goes to all of them, as one undo step."), inner);
    what->setObjectName(QStringLiteral("stSeveralWhat"));
    what->setWordWrap(true);
    m_form->addRow(what);

    auto area = [this, inner](const QString &name, const char *objectName) {
        FieldLabel *heading = FieldLabel::heading(name, inner);
        FieldRow *row = new FieldRow(inner);
        row->setObjectName(QLatin1String(objectName));
        row->setHeading(heading);
        m_form->addRow(heading, row);
        return row;
    };
    auto choice = [this, inner](const char *objectName, const QString &name, const QString &tip) {
        QComboBox *box = new QComboBox(inner);
        box->setObjectName(QLatin1String(objectName));
        box->setAccessibleName(name);
        box->setToolTip(tip);
        box->setPlaceholderText(tr("mixed"));
        return box;
    };

    m_fades = area(tr("Fades"), "stSeveralFades");
    m_fadeIn = timeField("stSeveralFadeIn", tr("How long these cues take to come in. Typed: fade in 2."));
    m_fadeOut = timeField("stSeveralFadeOut", tr("How long what ends in these cues takes to go. Typed: fade out 2."));
    m_fadeIn->setAccessibleName(tr("Fade in"));
    m_fadeOut->setAccessibleName(tr("Fade out"));
    m_fades->add(tr("In"), m_fadeIn);
    m_fades->add(tr("Out"), m_fadeOut);
    m_curve = choice("stSeveralCurve", tr("Fade curve"), tr("How their fades get there, in and out. Typed: curve smooth."));
    m_curve->setIconSize(QSize(20, 20));
    for (int shape = FadeShape::Linear; shape <= FadeShape::EaseOut; ++shape)
    {
        m_curve->addItem(ItemIcons::fadeCurveIcon(shape), FadeShape::label(shape), shape);
        m_curve->setItemData(shape, FadeShape::hint(shape), Qt::ToolTipRole);
    }
    FieldRow::sizeToItems(m_curve, 6, 200);
    m_fades->add(tr("Curve"), m_curve)->setAdvanced(tr("how the fades get there, such as a gentle start and end"));
    connect(m_curve, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        pick(QStringLiteral("curve ") + ShowTreeCommand::typedCurve(m_curve->currentData().toInt()));
    });

    m_next = area(tr("Cueing"), "stSeveralNext");
    m_nextMode = choice("stSeveralNextMode", tr("Next cue plays on"),
                        tr("What the cue after each of these waits for. GO: you. Auto-follow: nothing, it plays by "
                           "itself that long after this one has faded in. Typed: follow go, hold 4."));
    m_nextMode->addItem(tr("GO"), 0);
    m_nextMode->addItem(tr("Auto-follow after"), 1);
    m_hold = timeField("stSeveralHold", QString());
    m_next->add(tr("Next cue plays on"), m_nextMode);
    m_next->add(QString(), m_hold);
    connect(m_nextMode, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        const bool follows = m_nextMode->currentData().toInt() == 1;
        pick(follows ? QStringLiteral("hold ") + typed(qMax(0.0, m_hold->value())) : QStringLiteral("hold go"));
    });

    m_playing = area(tr("Playing"), "stSeveralPlaying");
    m_mode = choice("stSeveralMode", tr("Mode"), tr("Track: starts from the cue before. Block: starts from nothing. Cue-only: "
                                                    "its changes don't pass on to the next cue. Typed: track, block, "
                                                    "cueonly, default."));
    m_mode->addItem(tr("List default"), int(CueMode::ListDefault));
    m_mode->addItem(tr("Track"), int(CueMode::Track));
    m_mode->addItem(tr("Block"), int(CueMode::Block));
    m_mode->addItem(tr("Cue-only"), int(CueMode::CueOnly));
    m_playing->add(tr("Mode"), m_mode);
    connect(m_mode, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        const CueMode mode = CueMode(m_mode->currentData().toInt());
        pick(mode == CueMode::Track ? QStringLiteral("track") : mode == CueMode::Block ? QStringLiteral("block")
             : mode == CueMode::CueOnly ? QStringLiteral("cueonly") : QStringLiteral("default"));
    });
    m_skip = new QCheckBox(tr("Skip: GO passes over them"), inner);
    m_skip->setObjectName(QStringLiteral("stSeveralSkip"));
    m_skip->setToolTip(tr("GO, auto-follow and Back pass over these cues; a jump straight to one still plays it. "
                          "Typed: skip, unskip."));
    m_playing->add(QString(), m_skip);
    connect(m_skip, &QCheckBox::clicked, this, [this](bool on) {
        pick(on ? QStringLiteral("skip") : QStringLiteral("unskip"));
    });
    m_noMib = new QCheckBox(tr("Don't move in black into them"), inner);
    m_noMib->setObjectName(QStringLiteral("stSeveralNoMib"));
    m_noMib->setToolTip(tr("No head moves in black into these cues, whatever the list and show say. Typed: nomib, "
                           "allowmib."));
    m_playing->add(QString(), m_noMib);
    connect(m_noMib, &QCheckBox::clicked, this, [this](bool on) {
        pick(on ? QStringLiteral("nomib") : QStringLiteral("allowmib"));
    });

    FieldRow *look = area(tr("One look"), "stSeveralLook");
    m_group = choice("stSeveralGroup", tr("Group"), tr("The lights that get the look."));
    m_attribute = choice("stSeveralAttribute", tr("Attribute"), QString());
    m_palette = choice("stSeveralPalette", tr("Look"), tr("The look they get in every one of these cues. A cue with no "
                                                          "layer on the group gets one."));
    // Off a menu there is always one picked, but for the look itself.
    for (QComboBox *box : { m_group, m_attribute })
        box->setPlaceholderText(tr("none"));
    m_palette->setPlaceholderText(tr("pick one"));
    for (const QString &key : { KeyColour, KeyDimmer, KeyPosition, KeyGobo, KeyZoom, KeyBeam, KeyEffectPrefix })
        m_attribute->addItem(key == KeyEffectPrefix ? tr("Effect") : keyLabel(key), key);
    FieldRow::sizeToItems(m_group, 8, 260);
    FieldRow::sizeToItems(m_attribute, 6, 160);
    FieldRow::sizeToItems(m_palette, 10, 280);
    look->add(tr("Group"), m_group);
    look->add(tr("Attribute"), m_attribute);
    look->add(tr("Look"), m_palette);
    m_set = new QPushButton(inner);
    m_set->setObjectName(QStringLiteral("stSeveralSet"));
    look->add(QString(), m_set);
    connect(m_group, QOverload<int>::of(&QComboBox::activated), this, &SeveralCuesPage::updateSet);
    connect(m_attribute, QOverload<int>::of(&QComboBox::activated), this, &SeveralCuesPage::fillPalettes);
    connect(m_palette, QOverload<int>::of(&QComboBox::activated), this, &SeveralCuesPage::updateSet);
    connect(m_set, &QPushButton::clicked, this, [this]() {
        const QString line = lookLine();
        if (!line.isEmpty())
            emit commandPicked(line, m_cues);
    });

    m_problem = new QLabel(inner);
    m_problem->setObjectName(QStringLiteral("stSeveralProblem"));
    m_problem->setWordWrap(true);
    m_problem->setTextFormat(Qt::PlainText);
    m_problem->hide();
    m_form->addRow(m_problem);
}

QDoubleSpinBox *SeveralCuesPage::timeField(const char *name, const QString &tip)
{
    QDoubleSpinBox *s = new SecondsSpinBox(widget());
    s->setObjectName(QLatin1String(name));
    s->setDecimals(2);
    s->setRange(0, 3600);
    s->setSuffix(tr(" s"));
    s->setToolTip(tip);
    s->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    s->installEventFilter(this);
    connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, s]() { m_typing.insert(s); });
    connect(s, &QDoubleSpinBox::editingFinished, this, &SeveralCuesPage::commit);
    return s;
}

QString SeveralCuesPage::typed(double seconds)
{
    return QString::number(qRound(seconds * 1000) / 1000.0, 'g', 7);
}

void SeveralCuesPage::showTime(QDoubleSpinBox *field, bool same, double seconds)
{
    const QSignalBlocker block(field);
    // Below 0 is only ever shown: "mixed", until a time is typed or stepped to.
    field->setMinimum(same ? 0 : -1);
    field->setSpecialValueText(same ? QString() : tr("mixed"));
    field->setValue(same ? seconds : -1);
    m_typing.remove(field);
}

void SeveralCuesPage::setSimple(bool simple)
{
    if (m_simple == simple)
        return;
    m_simple = simple;
    refresh();
}

void SeveralCuesPage::setCues(const QList<quint32> &cues)
{
    const bool others = cues != m_cues;
    m_cues = cues;
    if (others)
        say(QString());
    refresh();
    if (others || m_group->currentIndex() < 0)
        fillGroups();
    fillPalettes();
}

void SeveralCuesPage::commit()
{
    // What is typed and not yet read as a value counts too.
    for (QDoubleSpinBox *field : { m_fadeIn, m_fadeOut, m_hold })
        if (field->hasFocus())
            field->interpretText();
    if (m_typing.isEmpty() || m_cues.isEmpty())
        return;
    const QSet<QObject *> typing = m_typing;
    m_typing.clear();
    // Read first: setting one shows the page again.
    const double in = m_fadeIn->value(), out = m_fadeOut->value(), hold = m_hold->value();
    const bool setIn = typing.contains(m_fadeIn) && in >= 0, setOut = typing.contains(m_fadeOut) && out >= 0;
    const bool setHold = typing.contains(m_hold) && hold >= 0;
    const QList<quint32> cues = m_cues;
    const QString where = m_where;
    auto set = [this, &cues, &where](const QString &words) {
        emit commandPicked(where.isEmpty() ? words : words + QLatin1Char(' ') + where, cues);
    };
    if (setIn && setOut)
        set(QStringLiteral("fade in %1 out %2").arg(typed(in), typed(out)));
    else if (setIn)
        set(QStringLiteral("fade in ") + typed(in));
    else if (setOut)
        set(QStringLiteral("fade out ") + typed(out));
    if (setHold)
        set(QStringLiteral("hold ") + typed(hold));
}

void SeveralCuesPage::say(const QString &problem)
{
    m_problem->setText(problem);
    m_problem->setVisible(!problem.isEmpty());
}

void SeveralCuesPage::pick(const QString &words)
{
    // Named where a line can name them, so the line says all it does.
    emit commandPicked(m_where.isEmpty() ? words : words + QLatin1Char(' ') + m_where, m_cues);
}

void SeveralCuesPage::refresh()
{
    ShowTreeController *st = m_doc->showTree();
    QList<Cue> cues;
    bool sub = false;
    for (quint32 id : std::as_const(m_cues))
        if (const Cue *c = st->cue(id))
        {
            cues << *c;
            const CueList *list = st->listOfCue(id);
            m_hits = list != nullptr && list->looks;
            sub = sub || (list != nullptr && list->isSubCues());
        }
    if (cues.isEmpty())
        return;
    m_where = m_commander->typedCues(m_cues);
    const QString count = m_hits ? tr("%1 hits").arg(cues.count()) : tr("%1 cues").arg(cues.count());
    m_title->setText(m_where.isEmpty() ? count : tr("%1: %2").arg(count, m_where));

    auto same = [&cues](const auto &of) {
        return std::all_of(cues.cbegin(), cues.cend(), [&](const Cue &c) { return of(c) == of(cues.first()); });
    };
    const Cue &first = cues.first();
    showTime(m_fadeIn, same([](const Cue &c) { return c.fadeIn; }), first.fadeIn / 1000.0);
    showTime(m_fadeOut, same([](const Cue &c) { return c.fadeOut; }), first.fadeOut / 1000.0);
    showChoice(m_curve, same([](const Cue &c) { return c.fadeShape; }), first.fadeShape);
    // Hits hold; cues wait for GO or go on by themselves. A sub-cue's
    // Advance is its own page's.
    auto follows = [](const Cue &c) { return c.hold != Function::infiniteSpeed(); };
    const bool allFollow = same(follows) && follows(first);
    showChoice(m_nextMode, same(follows), follows(first) ? 1 : 0);
    m_next->setFieldShown(m_nextMode, !m_hits);
    m_next->setFieldShown(m_hold, m_hits || allFollow);
    showTime(m_hold, (allFollow || m_hits) && same([](const Cue &c) { return c.hold; }), follows(first) ? first.hold / 1000.0 : 0);
    m_hold->setToolTip(m_hits ? tr("The least time each hit stays up once it is in, however short the press. Typed: hold 2.")
                              : tr("How long after each of these cues has faded in the next one plays. Typed: hold 4."));
    m_hold->setAccessibleName(m_hits ? tr("Hold") : tr("Auto-follow after"));
    m_form->setRowVisible(m_next, !sub);
    showChoice(m_mode, same([](const Cue &c) { return int(c.mode); }), int(first.mode));
    showTick(m_skip, same([](const Cue &c) { return c.skip; }), first.skip);
    showTick(m_noMib, same([](const Cue &c) { return c.noMoveInBlack; }), first.noMoveInBlack);
    m_fades->setFieldShown(m_curve, !m_simple);
    m_playing->setFieldShown(m_mode, !m_simple);
    m_playing->setFieldShown(m_noMib, !m_simple);
    m_form->setRowVisible(m_playing, !m_hits);
    updateSet();
}

void SeveralCuesPage::fillGroups()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 was = m_group->currentIndex() < 0 ? FixtureGroup::invalidId() : m_group->currentData().toUInt();
    QList<FixtureGroup *> groups = m_doc->fixtureGroups();
    std::sort(groups.begin(), groups.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        return a->name().localeAwareCompare(b->name()) < 0;
    });
    const QSignalBlocker block(m_group);
    m_group->clear();
    for (const FixtureGroup *g : std::as_const(groups))
    {
        Target t;
        t.groups << g->id();
        // Two of one name have no line of their own, as in the command line.
        if (!m_commander->typedTarget(t).isEmpty())
            m_group->addItem(g->name(), g->id());
    }
    int at = m_group->findData(was);
    // Else the first group these cues already light.
    for (int i = 0; at < 0 && i < m_cues.count(); ++i)
        if (const Cue *c = st->cue(m_cues.at(i)))
            for (const Layer &l : c->layers)
                if (at < 0 && l.target.groups.count() == 1)
                    at = m_group->findData(l.target.groups.first());
    m_group->setCurrentIndex(at < 0 && m_group->count() > 0 ? 0 : at);
}

void SeveralCuesPage::fillPalettes()
{
    ShowTreeController *st = m_doc->showTree();
    const QString key = m_attribute->currentData().toString();
    const QVariant was = m_palette->currentIndex() < 0 ? QVariant() : m_palette->currentData();
    QList<QLCPalette *> palettes;
    for (QLCPalette *p : m_doc->palettes())
    {
        const QString of = st->keyForPalette(p->id());
        if ((of == key || (key == KeyEffectPrefix && isEffectKey(of))) && !st->isInlinePalette(p->id())
            && !m_commander->typedPalette(p->id()).isEmpty())
            palettes << p;
    }
    std::sort(palettes.begin(), palettes.end(), [](const QLCPalette *a, const QLCPalette *b) {
        return a->name().localeAwareCompare(b->name()) < 0;
    });
    const QSignalBlocker block(m_palette);
    m_palette->clear();
    for (const QLCPalette *p : std::as_const(palettes))
        m_palette->addItem(p->name(), p->id());
    if (key != KeyEffectPrefix)
    {
        if (!palettes.isEmpty())
            m_palette->insertSeparator(m_palette->count());
        m_palette->addItem(tr("None (off here)"), int(NoneChoice));
        m_palette->addItem(tr("Clear (inherit)"), int(ClearChoice));
    }
    m_palette->setCurrentIndex(was.isValid() ? m_palette->findData(was) : -1);
    updateSet();
}

QString SeveralCuesPage::lookLine() const
{
    if (m_group->currentIndex() < 0 || m_palette->currentIndex() < 0)
        return QString();
    Target target;
    target.groups << m_group->currentData().toUInt();
    const QString key = m_attribute->currentData().toString();
    const int picked = m_palette->currentData().toInt();
    QString look;
    if (picked == NoneChoice || picked == ClearChoice)
    {
        Look l;
        l.key = key;
        l.none = picked == NoneChoice;
        look = m_commander->typedLook(l);
    }
    else
        look = m_commander->typedPalette(m_palette->currentData().toUInt());
    const QString where = m_commander->typedTarget(target);
    if (look.isEmpty() || where.isEmpty())
        return QString();
    const QString words = where + QLatin1Char(' ') + look;
    return m_where.isEmpty() ? words : QStringLiteral("cue %1 %2").arg(m_where, words);
}

void SeveralCuesPage::updateSet()
{
    m_set->setText(tr("Set in All %1").arg(m_cues.count()));
    const QString line = lookLine();
    m_set->setEnabled(!line.isEmpty());
    m_set->setToolTip(line.isEmpty() ? tr("Pick a group and a look first.") : tr("Typed: %1").arg(line));
}

bool SeveralCuesPage::eventFilter(QObject *watched, QEvent *event)
{
    // Esc in a time: the cues' own back, nothing set.
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape
        && m_typing.contains(watched))
    {
        refresh();
        static_cast<QDoubleSpinBox *>(watched)->selectAll();
        return true;
    }
    return QScrollArea::eventFilter(watched, event);
}
