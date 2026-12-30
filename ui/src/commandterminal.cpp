/*
  Q Light Controller Plus - qlcconsole
  commandterminal.cpp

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


#include <QAbstractTextDocumentLayout>
#include <QScopedValueRollback>
#include <QActionGroup>
#include <QApplication>
#include <QVBoxLayout>
#include <QRegularExpression>
#include <QTextDocument>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextFrame>
#include <QTextBlock>
#include <QToolButton>
#include <QScrollBar>
#include <QSettings>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLabel>
#include <QTimer>
#include <QMenu>
#include <QUrl>

#include "commandterminal.h"
#include "commandmessage.h"
#include "commandprompt.h"
#include "keyboardframe.h"
#include "statecolours.h"

const int CommandTerminal::DefaultLines = 10;

namespace
{
const char *kLines = "commandLine/terminalLines";
const char *kPrompt = "commandLine/prompt";
const char *kLook = "commandLine/terminalColours";
const char *kPlace = "commandLine/terminalPlace";
/** Rows kept: an evening's worth, and as fast to add to as an empty one. */
const int kMostEntries = 600;
/** The margin round the text. */
const int kMargin = 6;

/** @a a, with @a part percent of @a b. */
QColor mixed(const QColor &a, const QColor &b, int part)
{
    return QColor((a.red() * (100 - part) + b.red() * part) / 100, (a.green() * (100 - part) + b.green() * part) / 100,
                  (a.blue() * (100 - part) + b.blue() * part) / 100);
}

/** @a c, brought towards @a ink until it reads on @a paper. */
QColor reading(const QColor &c, const QColor &ink, const QColor &paper)
{
    for (int part = 0; part < 100; part += 10)
        if (StateColours::contrast(mixed(c, ink, part), paper) >= 4.5)
            return mixed(c, ink, part);
    return ink;
}
}

/****************************************************************************
 * The record
 ****************************************************************************/

/**
 * As high as its text while there is room, so the last answer is right over
 * the line; then it scrolls, and stays at its end unless the person scrolled
 * up. It takes the keyboard for what is selected in it (to copy); anything
 * else typed there is the line's.
 */
class CommandRecord final : public QTextBrowser
{
public:
    explicit CommandRecord(QWidget *parent)
        : QTextBrowser(parent)
    {
        setObjectName(QStringLiteral("stCommandRecord"));
        setAccessibleName(CommandTerminal::tr("What was typed and answered"));
        setOpenLinks(false);
        setUndoRedoEnabled(false);
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::ClickFocus);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        document()->setDocumentMargin(kMargin);
        connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this]() {
            updateGeometry();
        });
        connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { follow(); });
        connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
            if (!m_following)
                m_from = value >= verticalScrollBar()->maximum() ? End : Held;
        });
    }

    QSize sizeHint() const override
    {
        return QSize(120, document()->isEmpty() ? 0 : qCeil(document()->size().height()));
    }
    QSize minimumSizeHint() const override { return QSize(0, 0); }

    /** Shows its end; or, a page having been added, @a position first. */
    void showFrom(int position = End)
    {
        m_from = position;
        follow();
        // Once it is laid out as high as it now is.
        QTimer::singleShot(0, this, [this]() { follow(); });
    }

private:
    static constexpr int End = -1, Held = -2;       //!< at its end; where the person scrolled
    void follow()
    {
        if (m_from == Held)
            return;
        m_following = true;
        QScrollBar *bar = verticalScrollBar();
        const QTextBlock block = document()->findBlock(m_from == End ? 0 : m_from);
        bar->setValue(m_from == End ? bar->maximum() : int(document()->documentLayout()->blockBoundingRect(block).top()) - 2);
        m_following = false;
    }

    int m_from = End;
    bool m_following = false;
};

/****************************************************************************
 * CommandTerminal
 ****************************************************************************/

CommandTerminal::CommandTerminal(QWidget *parent)
    : QWidget(parent)
{
    QFont mono(QStringLiteral("Menlo"));
    mono.setStyleHint(QFont::Monospace);

    QWidget *box = new QWidget(this);
    m_column = new QVBoxLayout(box);
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(2);

    m_title = new QWidget(box);
    m_title->setObjectName(QStringLiteral("stTerminalTitle"));
    m_title->setAutoFillBackground(true);
    m_titleRow = new QHBoxLayout(m_title);
    m_titleRow->setContentsMargins(kMargin, 1, 2, 1);
    m_titleRow->setSpacing(2);
    m_titlePath = new QLabel(m_title);
    m_titlePath->setObjectName(QStringLiteral("stTerminalPath"));
    m_titlePath->setTextFormat(Qt::RichText);
    m_titlePath->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_titlePath->setFocusPolicy(Qt::TabFocus);
    m_titlePath->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    connect(m_titlePath, &QLabel::linkActivated, this, [this](const QString &link) {
        if (link.startsWith(QLatin1String("up:")))
            emit upAsked(link.mid(3).toInt());
    });
    m_titleRow->addWidget(m_titlePath, 1);
    m_more = new QToolButton(m_title);
    m_more->setObjectName(QStringLiteral("stTerminalMenu"));
    m_more->setText(QString::fromUtf8("⋯"));
    m_more->setAutoRaise(true);
    m_more->setFocusPolicy(Qt::TabFocus);
    m_more->setPopupMode(QToolButton::InstantPopup);
    m_more->setAccessibleName(tr("Where the terminal is"));
    m_more->setToolTip(tr("Where the terminal is: under the tree, under the page, or in a window of its own."));
    m_more->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    QMenu *menu = new QMenu(m_more);
    QActionGroup *places = new QActionGroup(menu);
    const struct { Place place; QString text; } where[] = { { UnderTree, tr("Under the Tree") },
                                                            { UnderPage, tr("Under the Page") },
                                                            { OwnWindow, tr("In Its Own Window") } };
    for (const auto &w : where)
    {
        QAction *a = menu->addAction(w.text);
        a->setCheckable(true);
        a->setData(w.place);
        places->addAction(a);
        m_places << a;
    }
    connect(places, &QActionGroup::triggered, this, [](QAction *a) { setPlace(Place(a->data().toInt())); });
    m_more->setMenu(menu);
    m_titleRow->addWidget(m_more);
    m_fold = new QToolButton(m_title);
    m_fold->setObjectName(QStringLiteral("stTerminalFold"));
    m_fold->setText(QString::fromUtf8("▾"));
    m_fold->setAutoRaise(true);
    m_fold->setFocusPolicy(Qt::TabFocus);
    m_fold->setAccessibleName(tr("Fold the terminal"));
    m_fold->setToolTip(tr("Folds the terminal to the single line. What was typed and answered is kept."));
    connect(m_fold, &QToolButton::clicked, this, [this]() { emit openAsked(false); });
    m_titleRow->addWidget(m_fold);
    m_title->hide();
    m_column->addWidget(m_title);

    m_space = new QWidget(box);
    m_space->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_space->hide();
    m_column->addWidget(m_space, 1);

    m_record = new CommandRecord(box);
    m_record->setFont(mono);
    m_record->installEventFilter(this);
    m_record->hide();
    connect(m_record, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) { linkClicked(url.toString()); });
    m_column->addWidget(m_record);

    m_help = new QTextBrowser(box);
    m_help->setObjectName(QStringLiteral("stCommandHelp"));
    m_help->setOpenLinks(false);
    m_help->setMaximumHeight(170);
    m_help->hide();
    connect(m_help, &QTextBrowser::textChanged, this, [this]() { m_helpWords = m_answerKept = false; });
    // AI Assist's Close, before it empties the pane. In the open terminal the answer is gone with it.
    connect(m_help, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        if (url.toString() == QLatin1String("ai:close") && !m_open)
            keepAnswer();
    });
    m_column->addWidget(m_help);

    m_message = new CommandMessage(box);
    m_message->setObjectName(QStringLiteral("stCommandMessage"));
    m_column->addWidget(m_message);

    // The prompt and the line are one thing, outlined while they have the keyboard.
    QWidget *entry = new QWidget(box);
    QHBoxLayout *in = new QHBoxLayout(entry);
    in->setContentsMargins(0, 0, 0, 0);
    in->setSpacing(0);
    m_prompt = new CommandPrompt(entry);
    m_prompt->setFont(mono);
    in->addWidget(m_prompt);
    m_line = new QLineEdit(entry);
    connect(m_line, &QLineEdit::textEdited, this, [this]() { m_lent.clear(); });
    m_line->setObjectName(QStringLiteral("stCommand"));
    m_line->setFont(mono);
    m_line->installEventFilter(this);
    in->addWidget(m_line, 1);
    m_lineFrame = new KeyboardFrame(entry, box);
    m_lineRow = new QHBoxLayout();
    m_lineRow->addWidget(m_lineFrame, 1);
    m_openButton = new QToolButton(box);
    m_openButton->setObjectName(QStringLiteral("stTerminalOpen"));
    m_openButton->setText(QString::fromUtf8("▴"));
    m_openButton->setAutoRaise(true);
    m_openButton->setFocusPolicy(Qt::TabFocus);
    m_openButton->setAccessibleName(tr("Open the terminal"));
    connect(m_openButton, &QToolButton::clicked, this, [this]() { emit openAsked(true); });
    m_lineRow->addWidget(m_openButton);
    m_helpButton = new QToolButton(box);
    m_helpButton->setObjectName(QStringLiteral("stCommandHelpButton"));
    m_helpButton->setText(QStringLiteral("?"));
    m_helpButton->setAccessibleName(tr("Command help"));
    m_helpButton->setCheckable(true);
    m_helpButton->setAutoRaise(true);
    m_helpButton->setFocusPolicy(Qt::TabFocus);     // a click leaves the keys where they are
    m_lineRow->addWidget(m_helpButton);
    m_column->addLayout(m_lineRow);

    // Open, the whole of it is what has the keyboard, and is outlined.
    m_frame = new KeyboardFrame(box, this);
    m_frame->setOutlining(false);
    QVBoxLayout *all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(m_frame);

    connect(StateColours::instance(), &StateColours::changed, this, [this]() {
        colour();
        fitTitle();
    });
    readSettings();
}

QTextBrowser *CommandTerminal::record() const
{
    return m_record;
}

void CommandTerminal::addBesideLine(QWidget *widget)
{
    m_lineRow->insertWidget(1, widget);
}

void CommandTerminal::addOverLine(QWidget *strip)
{
    // Under the title; there is none over the single line.
    m_column->insertWidget(m_column->indexOf(m_title) + 1, strip);
    strip->setAutoFillBackground(true);
    m_strips << strip;
    colour();
}

void CommandTerminal::setOpen(bool open)
{
    if (open == m_open)
        return;
    m_open = open;
    m_title->setVisible(open);
    m_space->setVisible(open);
    m_record->setVisible(open);
    m_openButton->setVisible(!open);
    if (open)
        m_titleRow->insertWidget(1, m_helpButton);
    else
        m_lineRow->addWidget(m_helpButton);
    m_frame->setOutlining(open);
    m_lineFrame->setOutlining(!open);
    // No frame of its own there, and its row's ground is its own (ground()).
    // (setFrame(false) draws the theme's, whatever the palette says, in a
    // window with a style sheet.)
    m_line->setStyleSheet(open ? QStringLiteral("QLineEdit { background: transparent; border: none; }") : QString());
    m_line->parentWidget()->layout()->setContentsMargins(open ? kMargin : 0, 0, open ? kMargin : 0, open ? 4 : 0);
    m_column->setSpacing(open ? 0 : 2);
    m_help->setFrameShape(open ? QFrame::NoFrame : QFrame::StyledPanel);
    m_help->setMaximumHeight(open ? QWIDGETSIZE_MAX : 170);
    setAutoFillBackground(open);
    colour();
    fitTitle();
    updateGeometry();
    if (open)
        m_record->showFrom();
}

int CommandTerminal::heightFor(int lines) const
{
    const int frame = m_frame->layout()->contentsMargins().top() * 2;
    const QMargins margins = m_line->parentWidget()->layout()->contentsMargins();
    return frame + m_title->sizeHint().height() + lines * QFontMetrics(m_record->font()).lineSpacing() + 2 * kMargin
           + m_line->sizeHint().height() + margins.top() + margins.bottom();
}

QSize CommandTerminal::minimumSizeHint() const
{
    return m_open ? QSize(0, heightFor(2)) : QWidget::minimumSizeHint();
}

/****************************************************************************
 * The title
 ****************************************************************************/

void CommandTerminal::setPath(const QStringList &names, const QStringList &title)
{
    m_prompt->setPath(names);
    m_names = title.count() == names.count() ? title : names;
    fitTitle();
}

void CommandTerminal::fitTitle()
{
    if (!m_open)
        return;
    const QStringList &names = m_names;
    m_titlePath->setToolTip(m_prompt->path());
    if (names.isEmpty())
    {
        m_titlePath->setText(tr("The top of the tree"));
        return;
    }
    QFont bold = m_titlePath->font();
    bold.setBold(true);
    const QFontMetrics fm(m_titlePath->font()), last(bold);
    const QString gap = QString::fromUtf8(" ▸ ");
    // From the front, as many as don't fit are left out: the end says where you are.
    int from = int(names.count()) - 1;
    int wide = last.horizontalAdvance(names.last()) + fm.horizontalAdvance(QString::fromUtf8("… ▸ ")) + 4;
    while (from > 0 && wide + fm.horizontalAdvance(names.at(from - 1) + gap) <= m_titlePath->width())
        wide += fm.horizontalAdvance(names.at(--from) + gap);
    const QString between = QStringLiteral("<span style=\"color:%1\">%2</span>")
                                .arg(mixed(m_colours.said, m_colours.title, 30).name(), gap.toHtmlEscaped());
    QStringList parts;
    if (from > 0)
        parts << QString::fromUtf8("…");
    for (int i = from; i < names.count() - 1; ++i)
        parts << QStringLiteral("<a href=\"up:%1\" style=\"color:%2; text-decoration:none\">%3</a>")
                     .arg(names.count() - 1 - i).arg(m_colours.link.name(), names.at(i).toHtmlEscaped());
    parts << QStringLiteral("<b>%1</b>").arg(last.elidedText(names.last(), Qt::ElideRight, qMax(40, m_titlePath->width() - 20))
                                                 .toHtmlEscaped());
    m_titlePath->setText(parts.join(between));
}

void CommandTerminal::resizeEvent(QResizeEvent *ev)
{
    QWidget::resizeEvent(ev);
    // The title has its new width once its row is laid out.
    if (m_open)
    {
        m_titleRow->activate();
        fitTitle();
    }
}

/****************************************************************************
 * What is said
 ****************************************************************************/

void CommandTerminal::setHelp(const QString &html)
{
    keepAnswer();
    m_help->setHtml(html);
    m_helpWords = true;
}

void CommandTerminal::closeHelp()
{
    keepAnswer();
    m_help->hide();
}

/** What the last line in the record says, a question without its "?". */
QString CommandTerminal::lastTyped() const
{
    for (int i = int(m_entries.count()) - 1; i >= 0; --i)
        if (m_entries.at(i).kind == Entry::Typed)
        {
            const QString line = m_entries.at(i).text;
            return (line.startsWith(QLatin1Char('?')) ? line.mid(1) : line).trimmed();
        }
    return QString();
}

void CommandTerminal::keepAnswer()
{
    if (m_help->isHidden() || m_helpWords || (m_waiting && m_waiting()))
        return;
    QString html = m_help->toHtml();
    if (html.contains(QLatin1String("\"ai:apply")))
        return;
    if (!m_answerKept)
    {
        // The row with Close; the question in it is the line over the answer already, unless others have run since.
        const int row = int(html.indexOf(QLatin1String("<table"))), after = int(html.indexOf(QLatin1String("</table>"), row));
        if (row >= 0 && after > row && html.mid(row, after - row).contains(QLatin1String("\"ai:close")))
        {
            const QString all = m_help->toPlainText().trimmed(), question = all.section(QLatin1Char('\n'), 0, 0).mid(1).trimmed();
            html.replace(row, after + 8 - row,
                         question == lastTyped() ? QString() : QStringLiteral("<p>? %1</p>").arg(question.toHtmlEscaped()));
        }
        // In the record's letters and colours, not the pane's as they are now.
        static const QRegularExpression colour(QStringLiteral("\\bcolor:#[0-9a-fA-F]{6};")), body(QStringLiteral("<body[^>]*>"));
        html = html.remove(colour).replace(body, QStringLiteral("<body>"));
        // What was wrong with the line, before what AI Assist says of it.
        if (m_answering && m_message->isError() && !m_message->text().isEmpty())
            add({ Entry::Answer, m_message->text(), QString(), true });
        m_answering = false;
        add({ Entry::Page, html, QString() });
        m_answerKept = true;
    }
    if (m_open)
        m_help->hide();
}

void CommandTerminal::ran(const QString &typed)
{
    keepAnswer();
    settle();
    m_answering = true;
    if (!typed.trimmed().isEmpty())
        add({ Entry::Typed, typed.trimmed(), m_prompt->text() });
}

void CommandTerminal::settle()
{
    if (m_answering && !m_message->text().isEmpty())
    {
        // What it offers is for now: 1 for Cyc, or just the lights.
        static const QRegularExpression offer(QStringLiteral("(\\s*·)?\\s*<a href=\"lights:[^>]*>.*?</a>")),
            answer(QStringLiteral("<a href=\"choice:[^>]*>(.*?)</a>"));
        QString said = m_message->text();
        if (said.contains(offer) || said.contains(answer))
            said = QStringLiteral("<span>%1</span>").arg(said.remove(offer).replace(answer, QStringLiteral("\\1")));
        add({ Entry::Answer, said, QString(), m_message->isError() });
    }
    m_answering = false;
    m_message->clear();
}

void CommandTerminal::lend(const QString &line)
{
    // One click after another: what was there before the first.
    if (m_lent.isEmpty() || m_line->text() != m_lent)
        m_lentOver = m_line->text();
    m_line->setText(line);
    m_lent = line;
}

bool CommandTerminal::takeBack()
{
    const bool lent = !m_lent.isEmpty() && m_line->text() == m_lent;
    m_lent.clear();
    if (lent)
        m_line->setText(m_lentOver);
    return lent;
}

void CommandTerminal::addPage(const QString &html)
{
    if (html.isEmpty())
        return;
    add({ Entry::Page, html, QString() });
    // It is the answer. Folded, the message beside the page stays as it is.
    m_answering = false;
    if (m_open)
        m_message->clear();
}

void CommandTerminal::clearRecord()
{
    m_entries.clear();
    m_record->clear();
    m_answering = false;
}

QString CommandTerminal::recordText() const
{
    return m_record->toPlainText();
}

void CommandTerminal::add(const Entry &entry)
{
    m_entries << entry;
    if (m_entries.count() > kMostEntries)
    {
        m_entries.remove(0, kMostEntries / 6);
        rewrite();
    }
    else
        write(entry);
    int from = -1;
    if (entry.kind == Entry::Page)
    {
        // As much of a long page as there is room for, from the line that asked for it.
        for (QTextBlock b = m_record->document()->lastBlock(); b.isValid() && from < 0; b = b.previous())
            if (b.userState() == Entry::Typed)
                from = b.position();
    }
    m_record->showFrom(from);
}

void CommandTerminal::write(const Entry &entry)
{
    QTextCursor at(m_record->document());
    at.movePosition(QTextCursor::End);
    QTextBlockFormat block;
    if (entry.kind != Entry::Typed)
        block.setLeftMargin(CommandMessage::indent(m_record->font()) - kMargin);
    QTextCharFormat ink;
    ink.setFont(m_record->font());
    ink.setForeground(entry.kind == Entry::Typed ? m_colours.prompt : entry.error ? m_colours.error : m_colours.said);
    if (m_record->document()->isEmpty())
    {
        // The next answer is right under the last.
        QTextFrameFormat all = m_record->document()->rootFrame()->frameFormat();
        all.setBottomMargin(0);
        m_record->document()->rootFrame()->setFrameFormat(all);
        at.setBlockFormat(block);
        at.setBlockCharFormat(ink);
        at.setCharFormat(ink);
    }
    else
        at.insertBlock(block, ink);
    at.block().setUserState(entry.kind);
    switch (entry.kind)
    {
    case Entry::Typed:
    {
        at.insertText(entry.prompt + QLatin1Char(' '), ink);
        // A click has it in the line again.
        QTextCharFormat typed = ink;
        typed.setForeground(m_colours.ink);
        typed.setAnchor(true);
        typed.setAnchorHref(QStringLiteral("typed:")
                            + QString::fromLatin1(QUrl::toPercentEncoding(entry.text)));
        typed.setToolTip(tr("Click to have it in the line again"));
        at.insertText(entry.text, typed);
        break;
    }
    case Entry::Answer:
        if (entry.error)
            at.insertText(CommandMessage::errorMark() + QLatin1Char(' '), ink);
        if (Qt::mightBeRichText(entry.text))
            at.insertHtml(QStringLiteral("<span style=\"color:%1\">%2</span>").arg(ink.foreground().color().name(), entry.text));
        else
            at.insertText(entry.text, ink);
        break;
    case Entry::Page:
        at.insertHtml(QStringLiteral("<div style=\"color:%1\">%2</div>").arg(m_colours.said.name(), entry.text));
        break;
    }
}

void CommandTerminal::rewrite()
{
    m_record->clear();
    for (const Entry &e : std::as_const(m_entries))
        write(e);
}

void CommandTerminal::linkClicked(const QString &link)
{
    const int colon = int(link.indexOf(QLatin1Char(':')));
    const QString what = link.left(colon);
    if (what == QLatin1String("typed") || what == QLatin1String("ex"))
        emit typeAsked(QUrl::fromPercentEncoding(link.mid(colon + 1).toUtf8()));
}

void CommandTerminal::ground()
{
    QWidget *entry = m_line->parentWidget();
    entry->setAutoFillBackground(m_open);
    if (!m_open)
        return;
    // As the line's, which says by it that a click goes in it (CommandClicks).
    QPalette p = entry->palette();
    p.setColor(QPalette::Window, m_line->palette().color(QPalette::Base));
    entry->setPalette(p);
}

bool CommandTerminal::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_line && ev->type() == QEvent::PaletteChange && !m_colouring)
        ground();
    // What is typed in the record is the line's; there, only what is selected is copied.
    if (obj == m_record && ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        if (ke->matches(QKeySequence::Copy) || ke->matches(QKeySequence::SelectAll) || ke->key() == Qt::Key_PageUp
            || ke->key() == Qt::Key_PageDown || ke->key() == Qt::Key_Home || ke->key() == Qt::Key_End
            || ke->text().isEmpty())
            return false;
        m_line->setFocus(Qt::OtherFocusReason);
        QKeyEvent again(ke->type(), ke->key(), ke->modifiers(), ke->text(), ke->isAutoRepeat());
        QApplication::sendEvent(m_line, &again);
        return true;
    }
    return QWidget::eventFilter(obj, ev);
}

/****************************************************************************
 * Colours
 ****************************************************************************/

void CommandTerminal::colour()
{
    const QScopedValueRollback<bool> colouring(m_colouring, true);
    // Each its own: a window with a style sheet (the app's) hands no palette down.
    const QList<QWidget *> parts { m_frame, m_frame->findChild<QWidget *>(QString(), Qt::FindDirectChildrenOnly), m_record,
                                   m_record->viewport(), m_help, m_help->viewport(), m_prompt, m_line, m_line->parentWidget(), m_lineFrame };
    const QList<QWidget *> title { m_title, m_titlePath, m_more, m_fold, m_helpButton };
    for (QWidget *w : parts + title)
        w->setPalette(QPalette());
    const QPalette page = palette();
    for (QWidget *w : std::as_const(m_strips))
        w->setPalette(page);
    const QColor ink = page.color(QPalette::Text), base = page.color(QPalette::Base);
    const bool dark = base.lightness() < ink.lightness();
    // A step from the tree's own ground, so it is a place of its own beside it.
    m_colours.paper = dark ? base.darker(130) : base.darker(105);
    m_colours.ink = ink;
    m_colours.said = mixed(ink, m_colours.paper, 18);
    m_colours.error = reading(StateColours::text(StateColours::Risk, page), ink, m_colours.paper);
    m_colours.title = mixed(page.color(QPalette::Window), ink, 8);
    // The title's ground is nearer the ink than the paper is: what reads there reads on both.
    m_colours.link = reading(page.color(QPalette::Active, QPalette::Highlight), ink, m_colours.title);
    m_colours.prompt = m_colours.link;
    m_colours.mark = page.color(QPalette::Active, QPalette::Highlight);
    if (look() != Theme && !StateColours::isRedShift())
    {
        const bool green = look() == Green;
        m_colours.paper = QColor(Qt::black);
        m_colours.ink = green ? QColor(0x66, 0xff, 0x85) : QColor(0xff, 0xb8, 0x33);
        m_colours.said = green ? QColor(0x3f, 0xc9, 0x60) : QColor(0xd9, 0x9a, 0x26);
        m_colours.prompt = green ? QColor(0xc8, 0xff, 0xd2) : QColor(0xff, 0xe2, 0xa8);
        m_colours.link = m_colours.prompt;
        m_colours.error = QColor(0xff, 0x7a, 0x6e);
        m_colours.title = green ? QColor(0x0b, 0x26, 0x12) : QColor(0x2b, 0x1d, 0x05);
        m_colours.mark = green ? QColor(0x1c, 0x5e, 0x2f) : QColor(0x6b, 0x47, 0x0c);
    }
    if (m_open)
    {
        QPalette p = page;
        for (QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive })
        {
            p.setColor(g, QPalette::Window, m_colours.paper);
            p.setColor(g, QPalette::Base, m_colours.paper);
            p.setColor(g, QPalette::Text, m_colours.ink);
            p.setColor(g, QPalette::WindowText, m_colours.ink);
            p.setColor(g, QPalette::ButtonText, m_colours.ink);
            p.setColor(g, QPalette::Link, m_colours.link);
            p.setColor(g, QPalette::PlaceholderText, mixed(m_colours.said, m_colours.paper, 25));
        }
        // The outline is the same wherever the keyboard is.
        m_frame->setPalette(p);
        for (QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive })
            p.setColor(g, QPalette::Highlight, m_colours.mark);
        for (QWidget *w : parts)
            if (w != m_frame)
                w->setPalette(p);
        for (QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive })
            p.setColor(g, QPalette::Window, m_colours.title);
        for (QWidget *w : title)
            w->setPalette(p);
        m_message->setFont(m_line->font());
    }
    else
        m_message->setFont(font());
    m_frame->setAutoFillBackground(m_open);
    ground();
    m_message->setInTerminal(m_open, m_colours.said, m_colours.error);
    m_record->document()->setDefaultStyleSheet(QStringLiteral("a { color: %1; }").arg(m_colours.link.name()));
    rewrite();
}

void CommandTerminal::changeEvent(QEvent *ev)
{
    QWidget::changeEvent(ev);
    // A theme picked: its colours, in what is written already too. In another
    // window its style sheet is polished again, and the grounds with it.
    if ((ev->type() == QEvent::PaletteChange || ev->type() == QEvent::ParentChange) && !m_colouring)
    {
        colour();
        fitTitle();
    }
}

/****************************************************************************
 * Settings
 ****************************************************************************/

int CommandTerminal::lines()
{
    return qBound(3, QSettings().value(QLatin1String(kLines), DefaultLines).toInt(), 40);
}

void CommandTerminal::setLines(int lines)
{
    QSettings().setValue(QLatin1String(kLines), lines);
    settingsChanged(&CommandTerminal::linesChanged);
}

bool CommandTerminal::wholePrompt()
{
    return QSettings().value(QLatin1String(kPrompt)).toString() == QLatin1String("path");
}

void CommandTerminal::setWholePrompt(bool whole)
{
    QSettings().setValue(QLatin1String(kPrompt), whole ? QStringLiteral("path") : QStringLiteral("last"));
    settingsChanged();
}

CommandTerminal::Look CommandTerminal::look()
{
    const QString set = QSettings().value(QLatin1String(kLook)).toString();
    return set == QLatin1String("green") ? Green : set == QLatin1String("amber") ? Amber : Theme;
}

void CommandTerminal::setLook(Look look)
{
    QSettings().setValue(QLatin1String(kLook), look == Green ? QStringLiteral("green")
                                               : look == Amber ? QStringLiteral("amber") : QStringLiteral("theme"));
    settingsChanged();
}

CommandTerminal::Place CommandTerminal::place()
{
    const QString set = QSettings().value(QLatin1String(kPlace)).toString();
    return set == QLatin1String("page") ? UnderPage : set == QLatin1String("window") ? OwnWindow : UnderTree;
}

void CommandTerminal::setPlace(Place place)
{
    QSettings().setValue(QLatin1String(kPlace), place == UnderPage ? QStringLiteral("page")
                                                : place == OwnWindow ? QStringLiteral("window") : QStringLiteral("tree"));
    settingsChanged(&CommandTerminal::placeChanged);
}

void CommandTerminal::readSettings()
{
    m_prompt->setWhole(wholePrompt());
    const Place at = place();
    for (QAction *a : std::as_const(m_places))
        a->setChecked(a->data().toInt() == at);
    const QString opens = tr("The command line as a terminal %1: what was typed and answered, with the same line under it.");
    m_openButton->setToolTip(opens.arg(at == UnderPage ? tr("under the page")
                                       : at == OwnWindow ? tr("in a window of its own") : tr("under the tree")));
    colour();
    fitTitle();
}

void CommandTerminal::settingsChanged(void (CommandTerminal::*alsoSay)())
{
    for (QWidget *w : QApplication::allWidgets())
        if (CommandTerminal *t = qobject_cast<CommandTerminal *>(w))
        {
            t->readSettings();
            if (alsoSay != nullptr)
                (t->*alsoSay)();
        }
}
