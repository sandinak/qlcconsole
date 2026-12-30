/*
  Q Light Controller Plus - qlcconsole
  aiassist.h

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

#ifndef AIASSIST_H
#define AIASSIST_H

#include <QObject>
#include <QPointer>
#include <QNetworkReply>
#include <QStringList>
#include <QList>
#include <QElapsedTimer>
#include <functional>
#include <memory>

#include "showtreecommand.h"
#include "aiprovider.h"
#include "aisettings.h"
#include "aisetup.h"
#include "doc.h"

class QNetworkAccessManager;
class OperationRegistry;
class QNetworkReply;

/** @addtogroup ai AI Assist
 * @{
 */

/**
 * Every object AI Assist makes that could hold a socket, a thread or a
 * timer is tracked here, so the teardown audit on entering Operate
 * (docs/design/AI_ASSIST.md section 5a step 4) can tell whether anything
 * is still alive.
 */
class AiResources
{
public:
    /** Track @a obj under @a label ("network", "reply") until it dies. */
    static void track(QObject *obj, const QString &label);
    /** What is still alive, "label" each. */
    static QStringList live();
    /** Delete everything still alive (the audit's force-terminate). */
    static void destroyAll();
};

/**
 * AI Assist (docs/design/AI_ASSIST.md): a Design-mode helper that answers
 * questions about the show by calling the Operation Registry's read-only
 * operations (P1), and proposes changes with its change operations (P2).
 * The model proposes, the console executes: a read runs when asked; a
 * change is only a proposal -- checked against its schema, shown, and run
 * by apply() once the operator confirms, the whole plan one undo step
 * (OperationRegistry::runPlan()). Never in Operate.
 *
 * - Off by default (AiSettings::enabled): off, nothing is made and nothing
 *   is sent.
 * - Lazy: the network manager is made on the first question, or when a
 *   command line is used and the model runs on this computer (checkSetup():
 *   is it there?).
 * - All I/O asynchronous on the GUI thread; never on MasterTimer or a
 *   universe thread (the guard checks both).
 * - Operate (section 5a): entering it aborts what is in flight, destroys
 *   the network manager, asks a local Ollama to unload the model, then
 *   audits; anything left is destroyed and reported (resourceError()),
 *   never holding the switch up. A question in Operate gets an error and
 *   sends nothing.
 *
 * Owned by App (one per Doc); instance() is it, for the command line and
 * the settings page.
 */
class AiAssist : public QObject
{
    Q_OBJECT

public:
    explicit AiAssist(Doc *doc, QObject *parent = nullptr);
    ~AiAssist();

    static AiAssist *instance();

    /** One change the model proposed: checked, not run. */
    struct Step
    {
        QString name;               //!< the operation ("set_look")
        QJsonObject args;
        QString command;            //!< its command-line text
        QString description;        //!< a sentence for the preview
    };

    /** What a question came to. */
    struct Answer
    {
        bool ok = false;
        QString question;
        /** Where it was asked from, and so where a proposal goes: "cue 0.0.1
         *  Setup" (empty: no cue selected). */
        QString place;
        QString text;               //!< the model's answer (or why it failed)
        /** The operations it ran, as command-line text ("conflicts"):
         *  each could be typed instead. */
        QStringList commands;
        /** A tool call that isn't a read-only operation of the registry:
         *  refused and shown as plain text. */
        QStringList rejected;
        /** The changes proposed (P2): shown, applied only on confirm. */
        QList<Step> proposal;
        /** It failed for something to set up: the steps to show. */
        QString setupSteps;
    };

    /** AiSettings::enabled, from QSettings (read each time). */
    static bool isEnabled();
    /** Whether a question can be asked now: enabled, in Design. */
    bool isAvailable() const;
    /** The provider didn't answer last time (greyed, with why()). */
    bool isUnreachable() const { return !m_unreachable.isEmpty(); }
    QString unreachableReason() const { return m_unreachable; }
    bool isBusy() const { return m_reply != nullptr; }

    /** Whether the model can answer, as last seen: by checkSetup(), a
     *  question or a connection test. */
    AiSetup::State setupState() const { return m_setup; }
    /** What is missing and the steps to put it right, for the command
     *  line's pane (HTML); empty when nothing is known to be missing. */
    QString setupSteps() const { return AiSetup::steps(m_setup, m_settings, m_models, false); }
    /** Ask a server on this computer whether it is there and has the model,
     *  quietly: availabilityChanged() follows if that changed. Nothing
     *  about the show is sent, nothing leaves this computer (a server
     *  elsewhere isn't asked; its answer to a question says). Does nothing
     *  off, in Operate, or within a second of the last time. */
    void checkSetup();
    /** "Settings ▸ AI Assist" clicked in the steps. */
    void openSettings() { emit settingsRequested(); }

    /** Is @a line ("? find address conflicts") a question for the
     *  assistant? Only with AI Assist on; "?" alone and "? <word>" of the
     *  grammar stay the command line's help. */
    static bool isAssistantLine(const QString &line);

    /** Ask @a question. Returns false (and @a error) when it can't be
     *  asked: off, Operate, already asking. Otherwise answered() follows. */
    bool ask(const QString &question, const ShowTreeCommand::Context &selection, QString *error = nullptr,
             const QString &parserError = QString());
    /** The syntax reference the model gets with a line that wasn't a command:
     *  the grammar and every word's syntax, from the table the parser uses. */
    static QString syntaxReference();
    /** Esc: drop the question in flight (answered() with "Cancelled"). */
    void cancel();

    /** The changes waiting for the operator (empty: none). */
    QList<Step> proposal() const { return m_proposal; }
    bool hasProposal() const { return !m_proposal.isEmpty(); }
    /** It may be applied: in Design, with what proposed it still allowed
     *  (AI Assist, or outside tools and their changes). */
    bool canApply() const;
    /** Apply the proposal's steps @a included (indexes; all when empty)
     *  as one undo step, through @a registry (the command line's; null: a
     *  grammar of AI Assist's own). Refused in Operate or off. The
     *  proposal is spent when it worked; kept, with @a result saying why,
     *  when a step was refused -- and then nothing changed. */
    bool apply(const QList<int> &included, OperationRegistry *registry, ShowTreeCommand::Result *result);
    /** Drop the proposal: nothing changes. */
    void discard();

    /** A change an MCP client asked for (P3, McpServer): checked like the
     *  model's and added to the proposal -- one the client started, which
     *  each further call extends -- and shown in the command line for the
     *  operator to apply (one undo step) or discard. Nothing runs here.
     *  Returns the step's number (from 1); 0 and @a error when refused:
     *  off, Operate, not a change operation, bad arguments, or the
     *  operator has a question or another proposal of AI Assist's open. */
    int proposeExternal(const QString &name, const QJsonObject &args, const QString &client,
                        QString *error = nullptr);
    /** The proposal waiting came from an MCP client. */
    bool isExternalProposal() const { return m_external && !m_proposal.isEmpty(); }

    /** Where the Show Tree's selection is now (what a typed line would run
     *  with): asked of @a owner's @a provider while @a owner lives -- the
     *  command line sets it. MCP calls run with it. */
    void setSelectionProvider(QObject *owner, const std::function<ShowTreeCommand::Context()> &provider);
    ShowTreeCommand::Context currentSelection() const;

    /** Settings ▸ AI Assist ▸ Test connection, with @a settings as typed:
     *  connectionTested() follows. False when it can't be tried now. */
    bool testConnection(const AiSettings &settings, const QString &apiKey);

    /** The cap on one connection test, ms (10 s; the setting's timeout when
     *  shorter). @a ms 0 restores the default; for tests. */
    static void setTestCapMs(int ms);

    /** The resource error raised by the last Operate audit (empty: none). */
    QString resourceErrorText() const { return m_resourceError; }

    /** The runtime guard (section 5a): false -- and a logged error, and in
     *  a debug build an assert -- when AI code runs in Operate or off the
     *  GUI thread. */
    bool checkGuard(const char *where) const;
    static int guardViolations();
    /** The tests turn the debug assert off to see the guard fire. */
    static void setAssertOnViolation(bool on);

    /** The system prompt (and, with "summary", the show context). */
    QString systemPrompt(const ShowTreeCommand::Context &selection) const;
    /** The tools offered: the registry's read-only operations, then its
     *  change operations (never `command`). */
    static QList<AiTool> tools();

    /** At most this many rounds of tool calls per question (a model that
     *  proposes one step a reply spends one per step). */
    static const int MaxRounds = 8;

signals:
    void answered(const AiAssist::Answer &answer);
    void busyChanged(bool busy);
    /** A proposal came, was applied or was dropped. */
    void proposalChanged();
    /** Enabled, Design/Operate, reachable: the entry points redraw. */
    void availabilityChanged();
    /** Claude answered: what the month has cost went up (AiUsage). */
    void usageChanged();
    /** @a setup: what the test found, for the page's steps. */
    void connectionTested(bool ok, const QStringList &models, const QString &message, AiSetup::State setup);
    /** Show Settings ▸ AI Assist (App does). */
    void settingsRequested();
    /** The Operate audit found something still alive (section 5a). */
    void resourceError(const QString &message);
    void resourceErrorCleared();
    /** The Operate teardown finished (audit done) -- for the tests. */
    void teardownFinished(bool clean);

public slots:
    /** The settings changed (the settings page's OK). */
    void settingsChanged();

private slots:
    void slotModeChanged(Doc::Mode mode);

private:
    /** @a call as the steps to propose: several targets that each have a
     *  layer of their own in the selected cue keep it, unless the question
     *  asks for one layer (a model doesn't say each, and one new layer over
     *  the washes is not "make the washes blue"). */
    QList<Step> onTheirLayers(const AiToolCall &call) const;

    QNetworkAccessManager *network();
    /** The cue @a selection has: "cue 0.0.1 Setup"; empty: none. */
    QString placeText(const ShowTreeCommand::Context &selection) const;
    void sendRound();
    void handleReply();
    void finish(bool ok, const QString &text);
    /** The model answered in text: done, with the proposal if it made one. */
    void finishWithProposal(const QString &text);
    /** What is known of the setup changes: the entry points redraw. */
    void setSetup(AiSetup::State state);
    /** @a keepExternal: an outside tool's changes stay. Never asks the show
     *  anything: it may be gone already as the app quits. */
    void abortAll(bool keepExternal = false);
    void teardown();
    void audit(bool modelResident, const QString &extra);

    Doc *m_doc;
    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    QPointer<QNetworkReply> m_testReply;
    /** checkSetup()'s request, and when it last asked. */
    QPointer<QNetworkReply> m_checkReply;
    QElapsedTimer m_checked;
    AiSetup::State m_setup = AiSetup::Unknown;
    /** The models the server listed last. */
    QStringList m_models;
    QTimer *m_testTimer = nullptr;
    bool m_testTimedOut = false;
    std::unique_ptr<AiProvider> m_provider;
    AiSettings m_settings;
    QList<AiMessage> m_messages;
    QString m_system;
    int m_round = 0;
    /** The model was told once that a call written out as text does nothing. */
    bool m_toldToCall = false;
    Answer m_answer;
    ShowTreeCommand::Context m_selection;
    QString m_unreachable;
    /** The changes proposed, where they were asked from, and a grammar to
     *  run them when no command line lends one. */
    QList<Step> m_proposal;
    ShowTreeCommand::Context m_proposalSelection;
    QString m_proposalQuestion;
    /** The proposal came from an MCP client (proposeExternal()). */
    bool m_external = false;
    QPointer<QObject> m_selectionOwner;
    std::function<ShowTreeCommand::Context()> m_selectionProvider;
    std::unique_ptr<ShowTreeCommand> m_commander;
    QString m_resourceError;
    /** A question went to the model this Design session: Operate asks a
     *  local Ollama to unload it. */
    bool m_usedModel = false;
    bool m_operate = false;
};

Q_DECLARE_METATYPE(AiAssist::Answer)
Q_DECLARE_METATYPE(AiAssist::Step)

/** @} */

#endif
