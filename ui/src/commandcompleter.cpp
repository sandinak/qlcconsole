/*
  Q Light Controller Plus - qlcconsole
  commandcompleter.cpp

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

#include <QScopedValueRollback>
#include <QHeaderView>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QPixmap>
#include <QLineEdit>
#include <QLabel>
#include <QFrame>

#include "commandcompleter.h"
#include "monitorproperties.h"
#include "fixturegroup.h"
#include "stagetarget.h"
#include "itemicons.h"
#include "qlcpalette.h"
#include "function.h"
#include "fixture.h"
#include "apputil.h"
#include "doc.h"

/** Rows seen at once; the list scrolls past them. */
static const int kRows = 10;
/** Rows it holds: past these, another letter finds a name sooner. */
static const int kMostRows = 200;

CommandCompleter::CommandCompleter(Doc *doc, QLineEdit *line, ShowTreeCommand *commander,
                                   const ContextReader &context, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_line(line)
    , m_commander(commander)
    , m_context(context)
{
    m_popup = new QFrame();
    m_popup->setObjectName(QStringLiteral("commandList"));
    m_popup->setAutoFillBackground(true);
    // An edge to be seen: it lies over lists of the same colour.
    AppUtil::setThemedSheet(m_popup, QStringLiteral("QFrame#commandList { border: 1px solid @quiet-text@; "
                                                    "background: palette(window); }"));
    m_popup->hide();
    QVBoxLayout *v = new QVBoxLayout(m_popup);
    v->setContentsMargins(1, 1, 1, 2);
    v->setSpacing(2);
    m_list = new QTreeWidget(m_popup);
    m_list->setObjectName(QStringLiteral("commandListRows"));
    m_list->setColumnCount(2);
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setFocusPolicy(Qt::NoFocus);        // the line keeps the keyboard
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setAccessibleName(tr("What can come next in the command"));
    m_list->header()->setStretchLastSection(true);
    v->addWidget(m_list, 1);
    m_note = new QLabel(m_popup);
    m_note->setObjectName(QStringLiteral("commandListNote"));
    m_note->setTextFormat(Qt::PlainText);
    m_note->setContentsMargins(6, 0, 6, 0);
    v->addWidget(m_note);
    m_syntax = new QLabel(m_popup);
    m_syntax->setObjectName(QStringLiteral("commandListSyntax"));
    m_syntax->setTextFormat(Qt::PlainText);
    m_syntax->setWordWrap(true);
    m_syntax->setContentsMargins(6, 0, 6, 0);
    AppUtil::setThemedText(m_syntax);
    v->addWidget(m_syntax);

    connect(m_list, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        take(m_list->indexOfTopLevelItem(item));
    });
    connect(m_line, &QLineEdit::textChanged, this, [this]() {
        if (!m_setting)
            follow();
    });
    connect(m_line, &QLineEdit::returnPressed, this, &CommandCompleter::close);
    m_line->installEventFilter(this);
}

CommandCompleter::~CommandCompleter()
{
    // It lives in the window, not here; the window may have taken it already.
    delete m_popup;
}

bool CommandCompleter::isOpen() const
{
    return m_popup != nullptr && !m_popup->isHidden();
}

void CommandCompleter::close()
{
    m_following = false;
    m_picked = false;
    m_current = -1;
    m_commander->endTab();
    if (m_popup != nullptr)
        m_popup->hide();
}

QString CommandCompleter::note() const
{
    return m_note == nullptr || m_note->isHidden() ? QString() : m_note->text();
}

QString CommandCompleter::syntax() const
{
    return m_syntax == nullptr || m_syntax->isHidden() ? QString() : m_syntax->text();
}

/****************************************************************************
 * The line
 ****************************************************************************/

QString CommandCompleter::typed() const
{
    const QString text = m_line->text();
    int at = m_line->cursorPosition();
    while (at < text.length() && at > 0 && text.at(at) != QLatin1Char(' ') && text.at(at - 1) != QLatin1Char(' '))
        ++at;
    return text.left(at);
}

void CommandCompleter::setLine(const QString &text)
{
    QString rest = m_line->text().mid(typed().length());
    if (!rest.isEmpty())
    {
        // One space between, whichever of them has it.
        const bool ends = text.endsWith(QLatin1Char(' ')), begins = rest.startsWith(QLatin1Char(' '));
        if (ends && begins)
            rest.remove(0, 1);
        else if (!ends && !begins && !rest.startsWith(QLatin1Char(',')))
            rest.prepend(QLatin1Char(' '));
    }
    if (text + rest != m_line->text())
    {
        // As typed over, so ⌘Z in the line takes it back.
        const QScopedValueRollback<bool> setting(m_setting, true);
        m_line->selectAll();
        m_line->insert(text + rest);
    }
    m_line->setCursorPosition(int(text.length()));
}

/****************************************************************************
 * Keys
 ****************************************************************************/

bool CommandCompleter::keyPress(QKeyEvent *ev)
{
    if (m_line == nullptr)
        return false;
    const bool plain = (ev->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier)) == Qt::NoModifier;
    switch (ev->key())
    {
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
            if (!plain)
                return false;
            if (ev->key() == Qt::Key_Tab && isOpen() && m_picked && m_current >= 0)
                take(m_current);
            else
                tab(ev->key() == Qt::Key_Tab ? 1 : -1);
            return true;
        case Qt::Key_Down:
        case Qt::Key_Up:
            if (!isOpen() || !plain || m_offer.choices.isEmpty())
                return false;
            step(ev->key() == Qt::Key_Down ? 1 : -1);
            return true;
        case Qt::Key_Escape:
            if (!isOpen())
                return false;
            if (m_current >= 0)
                setLine(m_before);
            close();
            return true;
        default:
            return false;
    }
}

void CommandCompleter::tab(int step)
{
    const QString was = typed();
    // "? question" is AI Assist's: nothing there to complete.
    if (was.trimmed().startsWith(QLatin1Char('?')))
        return;
    const bool open = isOpen();
    if (!open)
        m_commander->endTab();
    if (m_current < 0)
        m_before = was;
    const ShowTreeCommand::Context context = m_context();
    int current = -1;
    QString now = m_commander->tab(was, context, nullptr, &current, step);
    // Nothing to add, and the choices are on the screen already: the first
    // of them (⇧Tab: the last), and past one that is in the line as it is.
    const int count = int(m_commander->tabOffer().choices.count());
    for (int tries = 0; open && now == was && count > 1 && tries < 2; ++tries)
        now = m_commander->tab(now, context, nullptr, &current, step);
    m_following = true;
    m_picked = false;
    m_offer = m_commander->tabOffer();
    setLine(now);
    if (current < 0 && now != was && m_offer.one())
        follow();                       // whole: what comes after it
    else
        show(current);
}

void CommandCompleter::step(int by)
{
    // Past either end is what was typed, then round.
    const int count = qMin(int(m_offer.choices.count()), kMostRows);
    if (m_current < 0)
        m_before = typed();
    int to = m_current + by;
    if (to < -1)
        to = count - 1;
    else if (to >= count)
        to = -1;
    setLine(to < 0 ? m_before : m_offer.with(to));
    m_picked = to >= 0;
    show(to);
}

void CommandCompleter::take(int row)
{
    if (row < 0 || row >= m_offer.choices.count())
        return;
    if (m_current < 0)
        m_before = typed();
    setLine(m_offer.whole(row));
    m_line->setFocus(Qt::OtherFocusReason);
    follow();
}

void CommandCompleter::follow()
{
    m_current = -1;
    m_picked = false;
    if (!m_following)
        return;
    const QString text = typed();
    if (text.trimmed().isEmpty() || text.trimmed().startsWith(QLatin1Char('?')))
    {
        close();
        return;
    }
    m_offer = m_commander->offer(text, m_context());
    show(-1);
}

/****************************************************************************
 * The list
 ****************************************************************************/

QIcon CommandCompleter::icon(const ShowTreeCommand::Choice &c) const
{
    switch (c.kind)
    {
        case ShowTreeCommand::HitChoice:
            return ItemIcons::hitIcon();
        case ShowTreeCommand::LayerChoice:
            return ItemIcons::signatureIcon(m_doc, c.lights);
        case ShowTreeCommand::GroupChoice:
            if (const FixtureGroup *group = m_doc->fixtureGroup(c.id))
                return ItemIcons::groupIcon(m_doc, group);
            break;
        case ShowTreeCommand::StageGroupChoice:
            return ItemIcons::stageGroupIcon();
        case ShowTreeCommand::FixtureChoice:
            if (const Fixture *fixture = m_doc->fixture(c.id))
                return ItemIcons::fixtureIcon(fixture);
            break;
        case ShowTreeCommand::PaletteChoice:
            if (const QLCPalette *palette = m_doc->palette(c.id))
                return ItemIcons::paletteIcon(m_doc, palette);
            break;
        case ShowTreeCommand::FunctionChoice:
            if (const Function *function = m_doc->function(c.id))
                return function->getIcon();
            break;
        case ShowTreeCommand::PlaceChoice:
            for (const StageTarget *target : m_doc->monitorProperties()->stageTargets())
                if (target->name() == c.name)
                    return ItemIcons::targetIcon(target);
            break;
        default:
            break;
    }
    return QIcon();
}

void CommandCompleter::show(int current)
{
    if (m_popup == nullptr || m_list == nullptr || m_line == nullptr)
        return;
    const QString text = m_offer.head + m_offer.partial;
    m_current = current;
    m_list->clear();
    QFont bold = m_list->font();
    bold.setBold(true);
    const QColor quiet = AppUtil::quietTextColor(m_list->palette());
    const int count = int(m_offer.choices.count());
    QList<QTreeWidgetItem *> rows;
    bool icons = false;
    for (int i = 0; i < qMin(count, kMostRows); ++i)
    {
        const ShowTreeCommand::Choice &c = m_offer.choices.at(i);
        QTreeWidgetItem *item = new QTreeWidgetItem({ c.shown.isEmpty() ? c.name : c.shown, c.meaning });
        item->setFont(0, bold);
        item->setIcon(0, icon(c));
        icons |= !item->icon(0).isNull();
        item->setForeground(1, quiet);
        item->setSizeHint(0, QSize(0, m_line->fontMetrics().height() + 6));
        item->setToolTip(0, c.name);
        item->setToolTip(1, c.meaning);
        rows << item;
    }
    // The names in one column, a word among palettes too.
    if (icons)
    {
        QPixmap none(m_list->iconSize().isValid() ? m_list->iconSize() : QSize(16, 16));
        none.fill(Qt::transparent);
        for (QTreeWidgetItem *item : std::as_const(rows))
            if (item->icon(0).isNull())
                item->setIcon(0, none);
    }
    m_list->addTopLevelItems(rows);
    m_list->setVisible(count > 0);
    if (current >= 0 && current < rows.count())
        m_list->setCurrentItem(rows.at(current));
    else
        m_list->clearSelection();

    // What no list has; or that nothing goes with what is typed.
    QStringList say, after;
    if (count == 0 && !m_offer.reads)
        say << tr("Nothing goes on from “%1”.").arg(text.trimmed());
    else if (count == 0 && !m_offer.partial.isEmpty()
             && !m_commander->candidates(text + QLatin1Char(' '), m_context(), &after))
        say << tr("Nothing fits “%1” here.").arg(m_offer.partial);
    else if (!m_offer.note.isEmpty())
        say << m_offer.note;
    else if (count == 0 && m_offer.partial.isEmpty() && m_offer.typeIn.isEmpty())
        say << tr("That is the whole command: Enter runs it.");
    if (!m_offer.typeIn.isEmpty())
        say << (count == 0 ? tr("Type %1.") : tr("Or type %1.")).arg(m_offer.typeIn);
    if (count > kMostRows)
        say << tr("%1 more: type a letter or two.").arg(count - kMostRows);
    m_note->setText(say.join(QLatin1Char(' ')));
    m_note->setVisible(!say.isEmpty());
    m_syntax->setText(m_offer.syntax);
    m_syntax->setVisible(!m_offer.syntax.isEmpty());

    // In the line's window (it may have moved to another one).
    QWidget *win = m_line->window();
    if (m_popup->parentWidget() != win)
    {
        if (m_popup->parentWidget() != nullptr)
            m_popup->parentWidget()->removeEventFilter(this);
        m_popup->setParent(win);
        win->installEventFilter(this);
    }
    place();
    m_popup->show();
    m_popup->raise();
    if (current >= 0 && current < rows.count())
        m_list->scrollToItem(rows.at(current));
}

void CommandCompleter::place()
{
    QWidget *win = m_popup->parentWidget();
    if (win == nullptr || m_line == nullptr)
        return;
    const int width = qMin(qBound(420, m_line->width(), 760), win->width() - 8);
    int height = 8;                     // the edges, and between the parts
    if (!m_note->isHidden())
        height += m_note->sizeHint().height() + 2;
    if (!m_syntax->isHidden())
    {
        // Two lines of it are enough to go by; `help <word>` has the rest.
        const int line = m_syntax->fontMetrics().lineSpacing();
        m_syntax->setFixedHeight(qMin(m_syntax->heightForWidth(width - 4), line * 2 + 2));
        height += m_syntax->height() + 2;
    }
    // Over the line; under it where there is more room there.
    const QPoint at = m_line->mapTo(win, QPoint(0, 0));
    const int over = at.y() - 6;
    const int under = win->height() - at.y() - m_line->height() - 6;
    int rows = 0, row = 0;
    if (!m_list->isHidden())
    {
        m_list->resizeColumnToContents(0);
        m_list->header()->resizeSection(0, qBound(120, m_list->header()->sectionSize(0) + 12, (width - 24) / 2));
        row = qMax(1, m_list->sizeHintForRow(0));
        rows = qMin(kRows, m_list->topLevelItemCount());
    }
    const bool above = over >= height + rows * row || over >= under;
    // Whole rows, as many as there is room for.
    if (rows > 0)
    {
        rows = qBound(1, ((above ? over : under) - height) / row, rows);
        m_list->setFixedHeight(rows * row);
        height += rows * row;
    }
    m_popup->setGeometry(qBound(4, at.x(), qMax(4, win->width() - width - 4)),
                         above ? at.y() - 3 - height : at.y() + m_line->height() + 3, width, height);
}

bool CommandCompleter::eventFilter(QObject *obj, QEvent *ev)
{
    if (isOpen())
        switch (ev->type())
        {
            case QEvent::FocusOut:
                // The list is the line's: it goes with the keyboard, and
                // comes back with the next thing put in the line.
                if (obj == m_line)
                {
                    m_current = -1;
                    m_picked = false;
                    m_popup->hide();
                }
                break;
            case QEvent::Hide:
                if (obj == m_line)
                    close();
                break;
            case QEvent::Resize:
            case QEvent::Move:
                // Once the window has laid itself out.
                QMetaObject::invokeMethod(this, [this]() {
                    if (isOpen())
                        place();
                }, Qt::QueuedConnection);
                break;
            default:
                break;
        }
    return QObject::eventFilter(obj, ev);
}
