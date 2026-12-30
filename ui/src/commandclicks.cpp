/*
  Q Light Controller Plus
  commandclicks.cpp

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
#include <QTreeWidget>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QStyleHints>
#include <QLineEdit>
#include <QPainter>
#include <QTimer>
#include <algorithm>

#include "showtreecontroller.h"
#include "commandclicks.h"
#include "commandkeys.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

namespace
{
/** A layer's row: the cue it is in comes last, and only where no layer can
 *  be named -- `delete` and a click on another cue's layer is not that cue. */
bool isLayer(const CommandClicks::Ways &ways)
{
    return !ways.isEmpty() && !ways.first().isEmpty() && ways.first().first().kind == Cmd::LayerChoice;
}
}

/** The rows that can't go in the line, faded over the tree. On top of the
 *  viewport and not in it: a scroll moves what is in a viewport. */
class CommandClicks::Veil final : public QWidget
{
public:
    Veil(const CommandClicks *clicks, QTreeWidget *tree)
        : QWidget(tree)
        , m_clicks(clicks)
        , m_tree(tree)
    {
        setObjectName(QStringLiteral("commandClicksVeil"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        const ShowTreeController::ReadCache once(m_clicks->m_doc->showTree());
        QPainter p(this);
        QColor fade = m_tree->viewport()->palette().color(QPalette::Base);
        fade.setAlpha(170);
        for (QTreeWidgetItem *item = m_tree->itemAt(1, qMax(1, e->rect().top())); item != nullptr;
             item = m_tree->itemBelow(item))
        {
            const QRect row = m_tree->visualItemRect(item);
            if (row.top() > e->rect().bottom())
                break;
            if (m_clicks->isFaint(m_tree, item))
                p.fillRect(0, row.top(), width(), row.height(), fade);
        }
    }

private:
    const CommandClicks *m_clicks;
    QTreeWidget *m_tree;
};

CommandClicks::CommandClicks(Doc *doc, QLineEdit *line, const ShowTreeCommand *commander, const ContextReader &context,
                             QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_line(line)
    , m_commander(commander)
    , m_context(context)
{
    line->installEventFilter(this);
    connect(line, &QLineEdit::textChanged, this, &CommandClicks::refresh);
    connect(doc, &Doc::modeChanged, this, &CommandClicks::refresh);
    if (ShowTreeController *st = doc->showTree())
        connect(st, &ShowTreeController::changed, this, &CommandClicks::refresh);
}

void CommandClicks::watch(QTreeWidget *tree, const RowReader &reader, const RowButton &button)
{
    m_trees << Tree { tree, reader, button, new Veil(this, tree) };
    tree->viewport()->installEventFilter(this);
}

CommandClicks::Ways CommandClicks::way(Cmd::ChoiceKind kind, quint32 id, const QString &name)
{
    Choice c;
    c.kind = kind;
    c.id = id;
    c.name = name;
    return { { c } };
}

QList<CommandClicks::Choice> CommandClicks::lightsOf(const Target &target) const
{
    QList<Choice> out;
    auto add = [&out](Cmd::ChoiceKind kind, quint32 id, bool set = false) {
        Choice c;
        c.kind = kind;
        c.id = id;
        c.set = set;
        out << c;
    };
    for (quint32 id : target.groups)
        add(Cmd::GroupChoice, id);
    const ShowTreeController *st = m_doc->showTree();
    for (quint32 id : target.sets)
    {
        const GroupSet *gs = st == nullptr ? nullptr : st->groupSet(id);
        if (gs != nullptr && gs->stage != 0)
            add(Cmd::StageGroupChoice, gs->stage);
        else
            add(Cmd::GroupChoice, id, true);
    }
    for (quint32 id : target.fixtures)
        add(Cmd::FixtureChoice, id);
    return out;
}

CommandClicks::Ways CommandClicks::layerWays(quint32 cueId, quint32 layerId, const Target &target) const
{
    if (!m_known)
        read();
    // Words name a layer of the selected cue only: one of another cue is
    // named by nothing (an id no choice has).
    Ways ways = way(Cmd::LayerChoice, cueId == m_cue ? layerId : invalidId());
    const QList<Choice> lights = lightsOf(target);
    if (!lights.isEmpty())
        ways << lights;
    return ways << way(Cmd::CueChoice, cueId);
}

CommandClicks::Ways CommandClicks::functionWays(quint32 id) const
{
    const Function *f = m_doc->function(id);
    if (f == nullptr)
        return Ways();
    Ways ways = way(Cmd::FunctionChoice, id, f->name());
    if (const Scene *scene = qobject_cast<const Scene *>(f))
    {
        Target t;
        t.groups = scene->fixtureGroups();
        const QList<Choice> lights = lightsOf(t);
        if (!lights.isEmpty())
            ways << lights;
    }
    return ways;
}

CommandClicks::Ways CommandClicks::stripWays(const BoardTransport::StripItem &item) const
{
    if (item.group != invalidId())
        return way(Cmd::GroupChoice, item.group);
    if (item.light != invalidId())
        return way(Cmd::FixtureChoice, item.light);
    if (item.hit != invalidId())
        return way(Cmd::HitChoice, item.hit) << way(Cmd::CueChoice, item.hit);
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue cue;
    if (item.layer == invalidId() || st == nullptr || !st->resolvedCue(item.cue, &cue))
        return Ways();
    for (const ResolvedLayer &l : cue.layers)
        if (l.layerId == item.layer)
            return layerWays(item.cue, item.layer, l.target);
    return Ways();
}

/****************************************************************************
 * What the line can take
 ****************************************************************************/

bool CommandClicks::isActive() const
{
    if (m_line.isNull() || m_line->isReadOnly() || m_doc->mode() != Doc::Design || m_line->text().trimmed().isEmpty()
        || !(m_line->hasFocus() || m_leaving) || (m_idle && m_idle()))
        return false;
    read();
    return m_reads;
}

QString CommandClicks::keyOf(const Choice &c)
{
    return QStringLiteral("%1:%2:%3").arg(c.kind).arg(c.set ? QStringLiteral("set") : QString())
        .arg(c.id != invalidId() ? QString::number(c.id) : (c.shown.isEmpty() ? c.name : c.shown).toLower());
}

void CommandClicks::read() const
{
    if (m_known)
        return;
    m_known = true;
    m_fits.clear();
    m_attributes = m_layers = false;
    const Cmd::Context ctx = m_context();
    m_cue = ctx.cue;
    for (const Choice &c : m_commander->placeable(m_line->text(), ctx, &m_reads))
    {
        m_fits.insert(keyOf(c));
        m_attributes = m_attributes || c.kind == Cmd::AttributeChoice;
        m_layers = m_layers || c.kind == Cmd::LayerChoice;
    }
    // Straight after a click, one of its sort takes its place (put()).
    if (m_line->text() == m_after)
        for (const Choice &c : m_commander->placeable(m_from, ctx))
            if (sort(c.kind) == m_sort)
            {
                m_fits.insert(keyOf(c));
                m_layers = m_layers || c.kind == Cmd::LayerChoice;
            }
    // With ⌘ or ⇧, one more like it.
    m_adds.clear();
    const QString before = m_line->text().trimmed();
    if (!before.endsWith(QLatin1Char(',')))
        for (const Choice &c : m_commander->placeable(before + QStringLiteral(", "), ctx))
            m_adds.insert(keyOf(c));
}

bool CommandClicks::fits(const Ways &ways) const
{
    if (!isActive())
        return false;
    for (const QList<Choice> &way : ways)
    {
        if (way.isEmpty() || (way.first().kind == Cmd::CueChoice && m_layers && isLayer(ways)))
            continue;
        if (m_fits.contains(keyOf(way.first())) || (m_attributes && way.first().kind == Cmd::PaletteChoice))
            return true;
    }
    return false;
}

bool CommandClicks::isFaint(const QTreeWidget *tree, const QTreeWidgetItem *item) const
{
    if (!isActive())
        return false;
    for (const Tree &t : m_trees)
        if (t.tree == tree)
        {
            // A heading or a folder is no item: only what can't be said is.
            const Ways ways = t.reader(item);
            return !ways.isEmpty() && !fits(ways)
                   && std::none_of(ways.begin(), ways.end(), [this](const QList<Choice> &way) {
                          return !way.isEmpty() && m_adds.contains(keyOf(way.first()));
                      });
        }
    return false;
}

void CommandClicks::refresh()
{
    m_known = false;
    const bool active = isActive();
    if (!active && !m_wasActive)
        return;
    if (active != m_wasActive && !m_line.isNull())
    {
        // The line's own ground says that a click goes in it.
        QPalette page = m_line->parentWidget() != nullptr ? m_line->parentWidget()->palette() : QApplication::palette();
        if (active)
        {
            const QColor base = page.color(QPalette::Base), mark = page.color(QPalette::Highlight);
            auto mix = [](int a, int b) { return (a * 3 + b) / 4; };
            page.setColor(QPalette::Base, QColor(mix(base.red(), mark.red()), mix(base.green(), mark.green()),
                                                 mix(base.blue(), mark.blue())));
        }
        m_line->setPalette(page);           // or as what is round it again: the terminal has its own
    }
    m_wasActive = active;
    for (const Tree &t : std::as_const(m_trees))
    {
        if (t.tree.isNull() || t.veil.isNull())
            continue;
        t.veil->setGeometry(t.tree->viewport()->geometry());
        t.veil->setVisible(active);
        if (active)
        {
            t.veil->raise();
            t.veil->update();
        }
    }
    emit changed();
}

/****************************************************************************
 * Into the line
 ****************************************************************************/

int CommandClicks::sort(int kind)
{
    switch (kind)
    {
        case Cmd::HitChoice:
            return Cmd::CueChoice;
        case Cmd::LayerChoice:
        case Cmd::StageGroupChoice:
        case Cmd::FixtureChoice:
            return Cmd::GroupChoice;
        default:
            return kind;
    }
}

QString CommandClicks::withOne(const QString &line, const Choice &what) const
{
    const Cmd::Context ctx = m_context();
    const QString text = m_commander->placed(line, what, ctx);
    if (!text.isEmpty() || what.kind != Cmd::PaletteChoice)
        return text;
    // Towers, then a click on Blue: its attribute goes in first.
    const QString attribute = m_commander->typedPalette(what.id).section(QLatin1Char(' '), 0, 0);
    if (attribute.isEmpty())
        return QString();
    return m_commander->placed(line.trimmed() + QLatin1Char(' ') + attribute + QLatin1Char(' '), what, ctx);
}

QString CommandClicks::with(const QString &line, const Ways &ways, int *kind) const
{
    auto layers = [this, &line]() {
        const QList<Choice> all = m_commander->placeable(line, m_context());
        return std::any_of(all.constBegin(), all.constEnd(), [](const Choice &c) { return c.kind == Cmd::LayerChoice; });
    };
    for (const QList<Choice> &way : ways)
    {
        if (!way.isEmpty() && way.first().kind == Cmd::CueChoice && isLayer(ways) && layers())
            continue;
        QString text = line;
        for (const Choice &c : way)
        {
            text = withOne(text, c);
            if (text.isEmpty())
                break;
        }
        if (text.isEmpty() || way.isEmpty())
            continue;
        if (kind != nullptr)
            *kind = way.first().kind;
        return text;
    }
    return QString();
}

void CommandClicks::setLine(const QString &text, const QString &from, int kind)
{
    m_typed = m_line->text();
    m_from = from;
    m_sort = sort(kind);
    m_line->setText(text);
    m_line->end(false);
    m_after = m_line->text();
    m_said = m_after.trimmed();
    refresh();                  // what it says now goes by m_after
    emit typed();
}

void CommandClicks::refuse()
{
    m_said = wanted();
    emit refused(m_said);
}

quint32 CommandClicks::cueAt(const QString &number) const
{
    const ShowTreeController *st = m_doc->showTree();
    const CueList *list = st == nullptr || number.isEmpty() ? nullptr : st->cueList(m_context().list);
    for (int i = 0; list != nullptr && i < list->cues.count(); ++i)
        if (st->cueNumber(*list, i) == number)
            return list->cues.at(i).id;
    return invalidId();
}

bool CommandClicks::put(const Ways &ways, Qt::KeyboardModifiers mods)
{
    if (!isActive())
        return false;
    m_said.clear();
    const QString line = m_line->text();
    const QString base = line.trimmed() + QLatin1Char(' ');
    const bool again = line == m_after;
    int kind = -1;

    if (mods.testFlag(Qt::ShiftModifier))
    {
        // From the cue it ends with to this one; a second ⇧-click moves the end.
        const QString open = again && !m_open.isEmpty() ? m_open : base + QStringLiteral("thru ");
        QString text = with(open, ways, &kind);
        if (text.isEmpty())
        {
            // The one clicked is before it: from there to the one typed.
            const QString before = open.left(open.length() - 5).trimmed(), last = before.section(QLatin1Char(' '), -1);
            const quint32 cue = cueAt(last);
            if (cue != invalidId())
                text = with(before.left(before.length() - last.length()), ways, &kind);
            if (!text.isEmpty())
                text = with(text + QStringLiteral("thru "), way(Cmd::CueChoice, cue));
        }
        if (!text.isEmpty())
        {
            setLine(text, again ? m_from : line, kind);
            m_open = open;
            return true;
        }
    }
    else if (mods.testFlag(Qt::ControlModifier))
    {
        const QString before = base.trimmed();
        const QString text = with((before.endsWith(QLatin1Char(',')) ? before : before + QLatin1Char(',')) + QLatin1Char(' '),
                                  ways, &kind);
        if (!text.isEmpty())
        {
            setLine(text, again ? m_from : line, kind);
            m_open.clear();
            return true;
        }
    }

    // Straight after a click, one of its sort takes its place.
    if (again)
    {
        Ways same;
        for (const QList<Choice> &way : ways)
            if (!way.isEmpty() && sort(way.first().kind) == m_sort)
                same << way;
        const QString from = m_from, text = with(from, same, &kind);
        if (!text.isEmpty())
        {
            setLine(text, from, kind);
            m_open.clear();
            return true;
        }
    }
    const QString text = with(line, ways, &kind);
    if (text.isEmpty())
    {
        refuse();
        return true;
    }
    setLine(text, line, kind);
    m_open.clear();
    return true;
}

bool CommandClicks::step(int by)
{
    if (!isActive())
        return false;
    const ShowTreeController *st = m_doc->showTree();
    const Cmd::Context ctx = m_context();
    const CueList *list = st == nullptr ? nullptr : st->cueList(ctx.list);
    if (list == nullptr || by == 0)
        return true;
    // On from the cue it ends with, in its place; else from the selected one.
    const QString line = m_line->text(), typed = line.trimmed(), last = typed.section(QLatin1Char(' '), -1);
    QString from = line;
    quint32 at = cueAt(last);
    if (at != invalidId() && !with(typed.left(typed.length() - last.length()), way(Cmd::CueChoice, at)).isEmpty())
        from = typed.left(typed.length() - last.length());
    else
        at = ctx.cue;
    QSet<quint32> fits;
    for (const Choice &c : m_commander->placeable(from, ctx))
        if (c.kind == Cmd::CueChoice)
            fits.insert(c.id);
    quint32 to = invalidId();
    const int way = by > 0 ? 1 : -1;
    int left = qAbs(by);
    for (int i = list->indexOf(at) + way; left > 0 && i >= 0 && i < list->cues.count(); i += way)
        if (fits.contains(list->cues.at(i).id))
        {
            to = list->cues.at(i).id;
            --left;
        }
    const QString text = to == invalidId() ? QString() : with(from, CommandClicks::way(Cmd::CueChoice, to));
    if (!text.isEmpty())
    {
        setLine(text, from, Cmd::CueChoice);
        m_open.clear();
    }
    else if (fits.isEmpty())
        refuse();
    return true;
}

QString CommandClicks::wanted() const
{
    bool cue = false, layer = false, lights = false, palette = false, function = false, place = false, list = false,
         production = false, song = false;
    const Cmd::Offer o = m_commander->offer(m_line->text().trimmed() + QLatin1Char(' '), m_context());
    for (const Choice &c : o.choices)
    {
        cue = cue || c.kind == Cmd::CueChoice || c.kind == Cmd::HitChoice;
        layer = layer || c.kind == Cmd::LayerChoice;
        lights = lights || c.kind == Cmd::GroupChoice || c.kind == Cmd::StageGroupChoice || c.kind == Cmd::FixtureChoice;
        palette = palette || c.kind == Cmd::PaletteChoice || c.kind == Cmd::AttributeChoice;
        function = function || c.kind == Cmd::FunctionChoice;
        place = place || c.kind == Cmd::PlaceChoice;
        list = list || c.kind == Cmd::ListChoice;
        production = production || c.kind == Cmd::ProductionChoice;
        song = song || c.kind == Cmd::SongChoice;
    }
    QStringList what;
    if (cue)
        what << tr("a cue");
    if (layer)
        what << tr("a layer");
    if (lights)
        what << tr("a group");
    if (palette)
        what << tr("a palette");
    if (function)
        what << tr("a function");
    if (production)
        what << tr("a production");
    if (list)
        what << tr("a cue list");
    if (song)
        what << tr("a song");
    if (place)
        what << tr("a place on the stage");
    if (what.isEmpty() && !o.note.isEmpty())
        return tr("%1 Esc stops.").arg(o.note);
    if (what.isEmpty())
        return o.typeIn.isEmpty() ? tr("Nothing more to click for this one. Enter runs it, Esc stops.")
                                  : tr("This needs %1, typed. Esc stops.").arg(o.typeIn);
    const QString last = what.takeLast();
    return tr("This needs %1. Esc stops.").arg(what.isEmpty() ? last : tr("%1 or %2").arg(what.join(QStringLiteral(", ")), last));
}

/****************************************************************************
 * The mouse
 ****************************************************************************/

const CommandClicks::Tree *CommandClicks::treeOf(const QObject *viewport) const
{
    for (const Tree &t : m_trees)
        if (!t.tree.isNull() && t.tree->viewport() == viewport)
            return &t;
    return nullptr;
}

/** The arrow that opens a row, or a button of the row's own. */
bool CommandClicks::onButton(const Tree &t, const QPoint &pos) const
{
    QTreeWidgetItem *item = t.tree->itemAt(pos);
    if (item == nullptr)
        return false;
    const QRect name = t.tree->visualItemRect(item);
    const bool arrow = item->childCount() > 0 && t.tree->indexAt(pos).column() == 0
                       && pos.x() < name.left() && pos.x() >= name.left() - t.tree->indentation();
    return arrow || (t.button && t.button(item, pos));
}

bool CommandClicks::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_line)
    {
        const Qt::FocusReason why = event->type() == QEvent::FocusOut ? static_cast<QFocusEvent *>(event)->reason()
                                                                      : Qt::NoFocusReason;
        // Of the open terminal in its own window: the trees' window has the keyboard first.
        const bool window = why == Qt::ActiveWindowFocusReason && !m_trees.isEmpty()
                            && m_trees.first().tree->window() != m_line->window();
        if (why == Qt::MouseFocusReason || window)
        {
            // The press that takes the keyboard comes next: if it is on a row
            // it gives it back.
            m_leaving = true;
            QTimer::singleShot(window ? 300 : 0, this, [this]() {
                m_leaving = false;
                refresh();
            });
        }
        else if (event->type() == QEvent::FocusOut || event->type() == QEvent::FocusIn)
            QTimer::singleShot(0, this, &CommandClicks::refresh);
        return QObject::eventFilter(watched, event);
    }
    const Tree *t = m_replaying ? nullptr : treeOf(watched);
    if (t == nullptr)
        return QObject::eventFilter(watched, event);

    QWidget *viewport = t->tree->viewport();
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        {
            const QMouseEvent *e = static_cast<QMouseEvent *>(event);
            m_pressed.clear();
            if (e->button() != Qt::LeftButton || !isActive())
                break;
            // Either way the keyboard stays with the line.
            const bool button = onButton(*t, e->position().toPoint());
            CommandKeys::focusLine(m_line);
            if (button)
                break;
            m_pressed = viewport;
            m_row = t->tree->indexAt(e->position().toPoint()).siblingAtColumn(0);
            m_pos = e->position();
            m_global = e->globalPosition();
            m_mods = e->modifiers();
            return true;
        }
        case QEvent::MouseMove:
        {
            if (m_pressed != viewport)
                break;
            const QMouseEvent *e = static_cast<QMouseEvent *>(event);
            if ((e->position() - m_pos).manhattanLength() < QApplication::startDragDistance())
                return true;
            // A drag: the row has its press after all, then the move.
            m_pressed.clear();
            m_replaying = true;
            QMouseEvent press(QEvent::MouseButtonPress, m_pos, m_global, Qt::LeftButton, Qt::LeftButton, m_mods);
            QApplication::sendEvent(viewport, &press);
            m_replaying = false;
            break;
        }
        case QEvent::Resize:
            if (!t->veil.isNull())
                t->veil->setGeometry(viewport->geometry());
            break;
        case QEvent::MouseButtonRelease:
        {
            if (m_pressed != viewport || static_cast<QMouseEvent *>(event)->button() != Qt::LeftButton)
                break;
            m_pressed.clear();
            QTreeWidgetItem *item = t->tree->itemFromIndex(m_row);
            const Ways ways = item == nullptr ? Ways() : t->reader(item);
            if (!ways.isEmpty())
                put(ways, m_mods);
            else if (item != nullptr && item->childCount() > 0)
                item->setExpanded(!item->isExpanded());     // a heading: nothing to put in
            return true;
        }
        case QEvent::MouseButtonDblClick:
        {
            const QMouseEvent *e = static_cast<QMouseEvent *>(event);
            if (e->button() != Qt::LeftButton || !m_row.isValid()
                || t->tree->indexAt(e->position().toPoint()).siblingAtColumn(0) != m_row)
                break;
            // Its first click was one of ours: out of the line again, and the
            // row has the click a double-click begins with.
            if (m_line->text() == m_after && !m_after.isEmpty())
                m_line->setText(m_typed);
            m_after.clear();
            m_row = QPersistentModelIndex();
            m_replaying = true;
            for (QEvent::Type type : { QEvent::MouseButtonPress, QEvent::MouseButtonRelease })
            {
                QMouseEvent click(type, e->position(), e->globalPosition(), Qt::LeftButton,
                                  type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, e->modifiers());
                QApplication::sendEvent(viewport, &click);
            }
            m_replaying = false;
            break;
        }
        default:
            break;
    }
    return QObject::eventFilter(watched, event);
}
