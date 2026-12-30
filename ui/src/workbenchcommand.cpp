/*
  Q Light Controller Plus
  workbenchcommand.cpp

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

#include <QAbstractItemView>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QToolButton>
#include <QDataStream>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QSettings>
#include <QPalette>
#include <QLabel>
#include <QUrl>

#include "operationregistry.h"
#include "fixturegroupsource.h"
#include "functionstreewidget.h"
#include "showtreecontroller.h"
#include "showtreeview.h"
#include "workbenchcommand.h"
#include "commandcompleter.h"
#include "commandkeys.h"
#include "commandclicks.h"
#include "commandmessage.h"
#include "keyboardframe.h"
#include "showlevel.h"
#include "qlcpalette.h"
#include "function.h"
#include "doc.h"
#ifdef QLC_AI_ASSIST
#include "aicommandline.h"
#endif

BuildCommandBar::BuildCommandBar(Doc *doc, const Host &host, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_host(host)
{
    setObjectName(QStringLiteral("buildCommandBar"));
    m_commander = new ShowTreeCommand(m_doc, m_doc->showTree());
    // Every line goes through the Operation Registry, as the Show Tree's do.
    m_operations = new OperationRegistry(m_doc, m_commander);

    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    m_help = new QTextBrowser(this);
    m_help->setObjectName(QStringLiteral("buildCommandHelp"));
    m_help->setOpenLinks(false);
    m_help->setMaximumHeight(170);
    m_help->hide();
    m_help->installEventFilter(this);           // the ? button follows it
    connect(m_help, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        const QString s = url.toString();
        if (!s.startsWith(QLatin1String("ex:")))
            return;
        const QString cmd = QUrl::fromPercentEncoding(s.mid(3).toUtf8());
        if (cmd.startsWith(QLatin1String("help")))
        {
            runLine(cmd);
            return;
        }
        m_line->setText(cmd);
        m_line->setFocus(Qt::OtherFocusReason);
    });
    v->addWidget(m_help);
    // The answer over the line, as in the Show Tree's: a sentence or three
    // wraps there, never squeezing the line or widening the window.
    m_message = new CommandMessage(this);
    m_message->setObjectName(QStringLiteral("buildCommandMessage"));
    v->addWidget(m_message);

    QHBoxLayout *h = new QHBoxLayout();
    h->addWidget(new QLabel(tr("Command"), this));
    m_line = new QLineEdit(this);
    m_line->setObjectName(QStringLiteral("buildCommand"));
    m_line->setPlaceholderText(tr("Type a command, e.g. Towers colour Blue dimmer 45"));
    m_line->setToolTip(tr("Type what you'd say, for the scene loaded in the Workbench. Tab lists what can "
                          "come next and completes the word, Enter runs it, Esc closes the help. Every line is one undo step. "
                          "The Show Tree's cue words (cue, list, record…) answer there only.\n\n"
                          "↑ and ↓ move the selection in Build's list from here too, and a letter typed in the scenes "
                          "list comes here.") + QLatin1Char(' ') + CommandKeys::recallTip());
    m_line->setFocusPolicy(Qt::ClickFocus);
    QFont mono(QStringLiteral("Menlo"));
    mono.setStyleHint(QFont::Monospace);
    m_line->setFont(mono);
    m_line->installEventFilter(this);
    h->addWidget(new KeyboardFrame(m_line, this), 1);
    m_helpButton = new QToolButton(this);
    m_helpButton->setObjectName(QStringLiteral("buildCommandHelpButton"));
    m_helpButton->setText(QStringLiteral("?"));
    m_helpButton->setAccessibleName(tr("Command help"));
    m_helpButton->setCheckable(true);
    m_helpButton->setAutoRaise(true);
    m_helpButton->setFocusPolicy(Qt::TabFocus);
    m_helpButton->setToolTip(tr("Every word the command line knows, with examples (also ? typed first, F1 in the "
                                "line, or help). Tab in the line lists what can come next."));
    connect(m_helpButton, &QToolButton::clicked, this, &BuildCommandBar::setHelpShown);
    h->addWidget(m_helpButton);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
#ifdef QLC_AI_ASSIST
    // "? question", and a line in plain words: AI Assist's, as in the
    // tree. What it proposes runs as lines of this bar, onto the scene.
    m_ai = new AiCommandLine(m_line, m_help, m_message, this);
    m_ai->setOperations(m_operations);
    m_ai->setPlainWords(true);
    m_ai->setSelectionProvider([]() { return ShowTreeCommand::Context(); });
    m_ai->setLineRunner([this](const QString &command) { return runLine(command); });
#else
    m_ai = nullptr;                     // AI Assist not built in
#endif
    v->addLayout(h);
    m_completer = new CommandCompleter(m_doc, m_line, m_commander, [this]() { return context(&m_tabEdit); }, this);
    m_keys = new CommandKeys(m_line, m_completer, this);
    m_keys->keepHistory(QStringLiteral("commandLine/earlier/build"));
    h->insertWidget(2, m_keys->modeLabel());    // after the line
    if (m_host.list)
        m_keys->setList(m_host.list);
    connect(m_keys, &CommandKeys::said, this, [this](const QString &text) { setMessage(text, true); });
    connect(m_keys, &CommandKeys::clearAsked, this, &BuildCommandBar::clearOutput);
    m_clicks = new CommandClicks(m_doc, m_line, m_commander, [this]() { return context(&m_tabEdit); }, this);
    connect(m_clicks, &CommandClicks::typed, this, [this]() { setMessage(QString(), true); });
    connect(m_clicks, &CommandClicks::refused, this, [this](const QString &why) { setMessage(why, false); });
    connect(m_line, &QLineEdit::returnPressed, this, [this]() {
        // setText(), not clear(): what ran is no typing for ⌘Z to bring back.
        if (runLine(m_line->text()))
            m_line->setText(QString());
        else
            m_keys->refused();
    });
    m_clicks->setIdle([this]() { return m_keys->isRefused(); });
    connect(m_keys, &CommandKeys::refusedChanged, m_clicks, &CommandClicks::refresh);
    // Another show: the last answer was about the one before.
    connect(m_doc, &Doc::cleared, this, [this]() {
        m_suggestedFrom.clear();
#ifdef QLC_AI_ASSIST
        if (AiAssist *ai = AiAssist::instance())
        {
            ai->cancel();
            ai->discard();
        }
        if (m_ai != nullptr)
            m_ai->closeAnswer();
#endif
        m_help->hide();
        setMessage(QString(), true);
    });
}

BuildCommandBar::~BuildCommandBar()
{
    delete m_completer;                 // they ask the commander
    delete m_clicks;
    delete m_operations;
    delete m_commander;
}

QString BuildCommandBar::message() const
{
    return m_message->text();
}

QString BuildCommandBar::helpHtml() const
{
    return m_help->isVisible() ? m_help->toHtml() : QString();
}

bool BuildCommandBar::isHelpShown() const
{
    return m_help->isVisible();
}

void BuildCommandBar::setHelpShown(bool shown)
{
    if (shown)
        m_help->setHtml(ShowTreeCommand::helpText());
    m_help->setVisible(shown);
    m_helpButton->setChecked(shown);
}

void BuildCommandBar::takeLetters(QAbstractItemView *list)
{
    m_letters << list;
    m_keys->takeLettersOf(list);
    list->installEventFilter(this);
}

void BuildCommandBar::focusLine()
{
    m_line->setFocus(Qt::ShortcutFocusReason);
    m_line->selectAll();
}

void BuildCommandBar::setMessage(const QString &text, bool ok)
{
    m_message->setText(text);
    QPalette pal = m_message->palette();
    pal.setColor(QPalette::WindowText, ok ? palette().color(QPalette::WindowText) : QColor(Qt::red));
    m_message->setPalette(pal);
}

QMimeData *BuildCommandBar::mimeFor(const ShowTreeCommand::BuildEdit &edit)
{
    QByteArray groups, fixtures, sets, palettes;
    QDataStream gs(&groups, QIODevice::WriteOnly), fs(&fixtures, QIODevice::WriteOnly),
                ss(&sets, QIODevice::WriteOnly), ps(&palettes, QIODevice::WriteOnly);
    for (const ShowTree::Target &t : edit.targets)
    {
        for (quint32 id : t.groups)
            gs << id;
        for (quint32 id : t.fixtures)
            fs << id;
        for (quint32 id : t.sets)
            ss << id;
    }
    for (quint32 id : edit.palettes)
        ps << id;
    if (groups.isEmpty() && fixtures.isEmpty() && sets.isEmpty() && palettes.isEmpty())
        return nullptr;
    QMimeData *mime = new QMimeData;
    if (!groups.isEmpty())
        mime->setData(QLatin1String(FixtureGroupSource::fixtureGroupMimeType()), groups);
    if (!fixtures.isEmpty())
        mime->setData(QLatin1String(FixtureGroupSource::fixtureMimeType()), fixtures);
    if (!sets.isEmpty())
        mime->setData(QLatin1String(ShowTreeView::setMimeType()), sets);
    if (!palettes.isEmpty())
        mime->setData(QLatin1String(FunctionsTreeWidget::paletteDragMimeType()), palettes);
    return mime;
}

ShowTreeCommand::Context BuildCommandBar::context(ShowTreeCommand::BuildEdit *edit) const
{
    ShowTreeCommand::Context ctx;
    ctx.build = edit;
    if (m_host.recentPalettes)
        ctx.recentPalettes = m_host.recentPalettes();
    return ctx;
}

void BuildCommandBar::sayUndone(bool undo, const QString &what)
{
    if (what.isEmpty())
        setMessage(undo ? tr("Nothing to undo") : tr("Nothing to redo"), false);
    else
        setMessage((undo ? tr("Undid: %1") : tr("Redid: %1")).arg(what), true);
}

void BuildCommandBar::clearOutput()
{
#ifdef QLC_AI_ASSIST
    // AI Assist's changes to apply, or its answer on the way, stay.
    if (const AiAssist *ai = AiAssist::instance())
        if (m_ai != nullptr && (ai->hasProposal() || ai->isBusy()))
            return;
#endif
    m_help->hide();
    setMessage(QString(), true);
}

bool BuildCommandBar::runLine(const QString &line)
{
    if (ShowTreeCommand::isClear(line))
    {
        clearOutput();
        m_keys->ran(line);
        return true;
    }
    if (m_host.workbenchLent && m_host.workbenchLent())
    {
        setMessage(tr("The Workbench is in the Show Tree: ↩ there brings it back."), false);
        return false;
    }
    ShowTreeCommand::BuildEdit edit;
    const ShowTreeCommand::Context ctx = context(&edit);

#ifdef QLC_AI_ASSIST
    // What AI Assist is asked with: no cue, and not this line's edit (it
    // outlives the line; a proposal runs as lines of the bar).
    ShowTreeCommand::Context aiCtx = ctx;
    aiCtx.build = nullptr;
    // "? question": AI Assist's (it answers in the help pane, later).
    if (m_ai != nullptr && m_ai->handle(line, aiCtx))
    {
        m_keys->ran(line);
        return true;
    }
#endif
    ShowTreeCommand::Result r = m_operations->runLine(line, ctx);
    m_suggestedFrom.clear();
    if (!r.levelKey.isEmpty())
    {
        setMessage(r.message, false);
        ShowLevel::instance()->offer(r.levelKey, r.message);
        return false;
    }
    // One line, as in the tree: a line that isn't a command is a typo (the
    // fix in the line) or plain words (AI Assist, in Design).
    if (!r.ok && r.help.isEmpty() && !r.needsQuotes)
    {
        const ShowTreeCommand::Failure f = m_commander->classifyFailure(line, ctx, r.unparsed);
        auto offerFix = [this, &line, &f]() {
            m_suggestedFrom = line;
            m_suggestedLine = f.fix;
            m_line->setText(f.fix);
            m_line->end(false);
            setMessage(tr("Did you mean “%1”? Enter runs it, Esc puts back what you typed.").arg(f.fix), true);
            return false;                       // the fix stays in the line
        };
        if (f.kind == ShowTreeCommand::Failure::Typo)
        {
            if (!f.fix.isEmpty())
                return offerFix();
        }
#ifdef QLC_AI_ASSIST
        else if (m_ai != nullptr)
        {
            if (m_doc->mode() == Doc::Design)
            {
                QString note;
                if (m_ai->fallback(line, r.message, aiCtx, &note,
                                  f.kind == ShowTreeCommand::Failure::Unsure ? f.fix : QString()))
                {
                    m_keys->ran(line);
                    return true;
                }
                if (f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty())
                    return offerFix();
                if (!note.isEmpty())
                    r.message += QLatin1Char(' ') + note;
            }
            else if (f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty())
                return offerFix();
            else if (f.kind == ShowTreeCommand::Failure::Language)
                r.message += QLatin1Char(' ') + (AiAssist::isEnabled()
                                                     ? tr("AI Assist takes plain words in Design mode only.")
                                                     : tr("AI Assist takes plain words in Design mode; turn it on in Settings ▸ AI Assist."));
        }
#endif
        else if (f.kind == ShowTreeCommand::Failure::Unsure && !f.fix.isEmpty())
            return offerFix();
    }
#ifdef QLC_AI_ASSIST
    // A line ran: AI Assist's last answer has done its job.
    if (r.ok && m_ai != nullptr)
        m_ai->movedOn();
#endif
    QString message = r.message;
    bool ok = r.ok;
    if (!r.help.isEmpty())
    {
        m_help->setHtml(r.help);
        m_help->show();
    }
    // A looks line: what it meant goes onto the scene, as a drop would.
    if (ok && (!edit.targets.isEmpty() || !edit.palettes.isEmpty()))
    {
        const quint32 scene = m_host.sceneId ? m_host.sceneId() : Function::invalidId();
        QScopedPointer<QMimeData> mime(mimeFor(edit));
        if (scene == Function::invalidId() || mime.isNull() || !m_host.addToScene)
        {
            message = tr("Load a scene first (click one in the Scenes list): there is nothing here to put it on.");
            ok = false;
        }
        else if (!m_host.addToScene(mime.data(), scene))
        {
            message = tr("Nothing to change: the scene has those already.");
            ok = false;
        }
        else if (m_host.noteRecent)
            m_host.noteRecent(mime.data());
    }
    setMessage(message, ok);
    if (!ok)
        return false;
    if (r.editPalette != QLCPalette::invalidId() && m_host.showPalette && m_doc->palette(r.editPalette) != nullptr)
        m_host.showPalette(r.editPalette);
    m_keys->ran(line);
    return true;
}

bool BuildCommandBar::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_help && (ev->type() == QEvent::ShowToParent || ev->type() == QEvent::HideToParent))
        m_helpButton->setChecked(!m_help->isHidden());
    // Typed in the scenes list: the line's, as in the Show Tree.
    if (ev->type() == QEvent::KeyPress && obj != m_line && m_doc->mode() == Doc::Design
        && m_letters.contains(static_cast<QObject *>(obj)) && m_keys->listKey(static_cast<QKeyEvent *>(ev)))
        return true;
    if (obj == m_line && ev->type() == QEvent::ShortcutOverride
        && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_F1)
    {
        ev->accept();
        return true;
    }
    if (obj == m_line && ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_F1 && ke->modifiers() == Qt::NoModifier)
        {
            setHelpShown(!isHelpShown());
            return true;
        }
        // The lines run before, and a shell's editing keys.
        if (m_keys->keyPress(ke))
            return true;
        if (ke->text() == QLatin1String("?") && m_line->text().trimmed().isEmpty())
            setHelpShown(true);
        // Tab, and the list it opens over the line (↑ ↓ Esc while it is there).
        if (m_completer->keyPress(ke))
        {
            setMessage(QString(), true);
            return true;
        }
        if (ke->key() == Qt::Key_Escape)
        {
            // A suggestion in the line: what was typed comes back.
            if (!m_suggestedFrom.isNull() && m_line->text() == m_suggestedLine)
            {
                m_line->setText(m_suggestedFrom);
                m_suggestedFrom.clear();
                setMessage(QString(), true);
                return true;
            }
#ifdef QLC_AI_ASSIST
            if (m_ai != nullptr && m_ai->cancel())
                return true;
#endif
            // vi's: to its normal mode first.
            if (m_keys->escape())
                return true;
            if (m_help->isVisible())
            {
#ifdef QLC_AI_ASSIST
                if (m_ai != nullptr)
                    m_ai->closeAnswer();    // and what the message says of it
#endif
                m_help->hide();
            }
            else if (parentWidget() != nullptr)
                parentWidget()->setFocus(Qt::ShortcutFocusReason);
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}
