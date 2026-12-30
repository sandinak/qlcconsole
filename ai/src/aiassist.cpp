/*
  Q Light Controller Plus - qlcconsole
  aiassist.cpp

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

#include <QNetworkAccessManager>
#include <QCoreApplication>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QThread>
#include <QHash>
#include <QTimer>
#include <QDebug>

#include "operationregistry.h"
#include "lightkind.h"
#include "showtreecontroller.h"
#include "qlcpalette.h"
#include "aiassist.h"
#include "aiusage.h"

namespace
{
AiAssist *s_instance = nullptr;
int s_violations = 0;
int s_testCapMs = 0;
#ifdef QT_DEBUG
bool s_assertOnViolation = true;
#else
bool s_assertOnViolation = false;
#endif

struct Tracked
{
    QPointer<QObject> obj;
    QString label;
};
QList<Tracked> &tracked()
{
    static QList<Tracked> list;
    return list;
}

/** The context sent with "summary": capped, never the show file. */
const int kMaxContext = 8000;
/** The colour palettes named in it. */
const int kMaxColours = 60;
/** The lights picked on the plot named in it, one by one. */
const int kMaxPicked = 60;
}

/****************************************************************************
 * AiResources
 ****************************************************************************/

void AiResources::track(QObject *obj, const QString &label)
{
    QList<Tracked> &list = tracked();
    for (int i = list.count() - 1; i >= 0; --i)
        if (list.at(i).obj.isNull())
            list.removeAt(i);
    list.append({ QPointer<QObject>(obj), label });
}

QStringList AiResources::live()
{
    QStringList out;
    for (const Tracked &t : tracked())
        if (!t.obj.isNull())
            out << t.label;
    return out;
}

void AiResources::destroyAll()
{
    const QList<Tracked> list = tracked();
    tracked().clear();
    for (const Tracked &t : list)
        if (!t.obj.isNull())
            delete t.obj.data();
}

/****************************************************************************
 * The unload on entering Operate (section 5a steps 3-4): teardown machinery,
 * not AI Assist -- it lives only until Ollama has answered.
 ****************************************************************************/

namespace
{
class AiUnloader : public QObject
{
public:
    typedef std::function<void(bool resident, const QString &problem)> Done;

    AiUnloader(const AiSettings &settings, const Done &done)
        : m_settings(settings)
        , m_done(done)
    {
        m_nam = new QNetworkAccessManager(this);
        AiOpenAiProvider p(settings, QString());
        QNetworkRequest req(p.url(QStringLiteral("/api/generate")));
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        req.setTransferTimeout(5000);
        const QByteArray body = QJsonDocument(QJsonObject { { QStringLiteral("model"), settings.model },
                                                            { QStringLiteral("keep_alive"), 0 } })
                                    .toJson(QJsonDocument::Compact);
        QNetworkReply *r = m_nam->post(req, body);
        connect(r, &QNetworkReply::finished, this, [this, r]() {
            r->deleteLater();
            QString problem;
            if (r->error() != QNetworkReply::NoError)
                problem = AiAssist::tr("Ollama didn't confirm the unload (%1)").arg(r->errorString());
            check(problem);
        });
    }

private:
    void check(const QString &problem)
    {
        AiOpenAiProvider p(m_settings, QString());
        QNetworkRequest req(p.url(QStringLiteral("/api/ps")));
        req.setTransferTimeout(5000);
        QNetworkReply *r = m_nam->get(req);
        connect(r, &QNetworkReply::finished, this, [this, r, problem]() {
            r->deleteLater();
            bool resident = false;
            QString why = problem;
            if (r->error() == QNetworkReply::ConnectionRefusedError)
            {
                why.clear();     // Ollama isn't running: nothing is loaded
            }
            else if (r->error() != QNetworkReply::NoError)
            {
                if (why.isEmpty())
                    why = AiAssist::tr("couldn't ask Ollama what is loaded (%1)").arg(r->errorString());
            }
            else
            {
                const QJsonArray models = QJsonDocument::fromJson(r->readAll()).object()
                                              .value(QStringLiteral("models")).toArray();
                for (const QJsonValue &v : models)
                {
                    const QJsonObject m = v.toObject();
                    if (m.value(QStringLiteral("name")).toString() == m_settings.model
                        || m.value(QStringLiteral("model")).toString() == m_settings.model)
                        resident = true;
                }
                why.clear();     // /api/ps is the word on what is loaded
            }
            const Done done = m_done;
            deleteLater();
            done(resident, why);
        });
    }

    AiSettings m_settings;
    Done m_done;
    QNetworkAccessManager *m_nam;
};
}

/****************************************************************************
 * AiAssist
 ****************************************************************************/

AiAssist::AiAssist(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    qRegisterMetaType<AiAssist::Answer>();
    qRegisterMetaType<AiAssist::Step>();
    qRegisterMetaType<AiSetup::State>();
    m_settings = AiSettings::load();
    m_operate = doc->mode() == Doc::Operate;
    connect(doc, &Doc::modeChanged, this, &AiAssist::slotModeChanged);
    s_instance = this;
}

AiAssist::~AiAssist()
{
    abortAll();
    if (s_instance == this)
        s_instance = nullptr;
}

AiAssist *AiAssist::instance()
{
    return s_instance;
}

bool AiAssist::isEnabled()
{
    return AiSettings::load().enabled;
}

bool AiAssist::isAvailable() const
{
    return m_settings.enabled && !m_operate;
}

bool AiAssist::canApply() const
{
    if (m_operate || m_doc->mode() == Doc::Operate)
        return false;
    return m_external ? m_settings.mcpEnabled && m_settings.mcpChanges : m_settings.enabled;
}

bool AiAssist::isAssistantLine(const QString &line)
{
    const QString t = line.trimmed();
    if (!t.startsWith(QLatin1Char('?')) || !isEnabled())
        return false;
    const QStringList words = t.mid(1).trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty())
        return false;                       // "?": the grammar's help
    if (words.count() == 1 && ShowTreeCommand::word(words.first()) != nullptr)
        return false;                       // "? spread": that word's help
    return true;
}

void AiAssist::settingsChanged()
{
    const AiSettings now = AiSettings::load();
    const bool wasEnabled = m_settings.enabled;
    m_settings = now;
    m_unreachable.clear();
    m_setup = AiSetup::Unknown;
    m_models.clear();
    m_checked.invalidate();
    if (wasEnabled && !now.enabled)
    {
        // Off: nothing kept, nothing sent.
        abortAll(true);
    }
    // An outside tool's changes go when it may no longer propose any.
    if (m_external && !canApply())
        discard();
    emit availabilityChanged();
}

void AiAssist::setSetup(AiSetup::State state)
{
    if (state == m_setup)
        return;
    m_setup = state;
    emit availabilityChanged();
}

void AiAssist::checkSetup()
{
    if (!isAvailable() || m_doc->mode() == Doc::Operate || m_reply != nullptr || m_checkReply != nullptr)
        return;
    if (m_checked.isValid() && m_checked.elapsed() < 1000)
        return;
    m_checked.start();
    if (m_settings.provider == QLatin1String("anthropic"))
    {
        if (AiKeychain::read(m_settings.provider).isEmpty())
            setSetup(AiSetup::NoKey);
        else if (m_setup == AiSetup::NoKey)
            setSetup(AiSetup::Unknown);
        return;
    }
    if (m_settings.sendsOffMachine())
    {
        // Never asked unbidden; a blank model name is known without asking.
        setSetup(m_settings.model.isEmpty() ? AiSetup::ModelMissing
                 : m_setup == AiSetup::ModelMissing && m_models.isEmpty() ? AiSetup::Unknown : m_setup);
        return;
    }
    if (!checkGuard("checkSetup"))
        return;
    std::shared_ptr<AiProvider> p(
        AiProvider::create(m_settings, m_settings.provider == QLatin1String("ollama")
                                           ? QString() : AiKeychain::read(m_settings.provider)).release());
    QNetworkRequest req = p->modelsRequest();
    req.setTransferTimeout(5000);
    QNetworkReply *r = network()->get(req);
    AiResources::track(r, QStringLiteral("setup check"));
    AiSetup::watchRefusal(r);
    m_checkReply = r;
    const AiSettings asked = m_settings;
    connect(r, &QNetworkReply::finished, this, [this, r, p, asked]() {
        r->deleteLater();
        if (r != m_checkReply)
            return;
        m_checkReply = nullptr;
        if (asked != m_settings)
            return;                         // about what it was set to before
        const QByteArray body = r->readAll();
        AiSetup::State state = AiSetup::fromReply(asked, AiSetup::replyError(r),
                                                  r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), body);
        if (state == AiSetup::Ready)
        {
            QString error;
            m_models = p->parseModels(body, &error);
            state = AiSetup::fromModels(asked, body, m_models);
        }
        setSetup(state);
    });
}

int AiAssist::guardViolations()
{
    return s_violations;
}

void AiAssist::setAssertOnViolation(bool on)
{
    s_assertOnViolation = on;
}

bool AiAssist::checkGuard(const char *where) const
{
    QString why;
    if (m_doc->mode() == Doc::Operate || m_operate)
        why = QStringLiteral("in Operate mode");
    else if (QCoreApplication::instance() != nullptr
             && QThread::currentThread() != QCoreApplication::instance()->thread())
        why = QStringLiteral("off the GUI thread");
    if (why.isEmpty())
        return true;
    ++s_violations;
    qCritical().noquote() << QStringLiteral("AI Assist: %1 ran %2").arg(QLatin1String(where), why);
    if (s_assertOnViolation)
        Q_ASSERT_X(false, where, "AI Assist code ran in Operate mode or off the GUI thread");
    return false;
}

QNetworkAccessManager *AiAssist::network()
{
    if (m_nam == nullptr)
    {
        m_nam = new QNetworkAccessManager(this);
        AiResources::track(m_nam, QStringLiteral("network manager"));
    }
    return m_nam;
}

QList<AiTool> AiAssist::tools()
{
    QList<AiTool> out;
    for (const OperationRegistry::Operation *op : OperationRegistry::readOnlyOperations())
        out << AiTool { op->name, op->description, op->schema };
    for (const OperationRegistry::Operation *op : OperationRegistry::changeOperations())
        out << AiTool { op->name, op->description, op->schema };
    return out;
}

QString AiAssist::systemPrompt(const ShowTreeCommand::Context &selection) const
{
    QString s = tr(
        "You are AI Assist inside qlcconsole, a lighting console. You answer the operator's questions "
        "about the show that is open by calling the read-only tools (list_*, find_*, describe_*, why_on, "
        "show_summary). To change the show, call the change tools (make_cue, set_look, set_intensity, "
        "record_cue...): they are NOT run; they are shown to the operator as a proposal, who applies "
        "them all as one undo step or discards them. Put every change of one request in ONE reply, in "
        "the order they should run: each acts on the Show Tree's selected cue, and make_cue, add_cue "
        "and make_cue_list change which cue or list later steps act on. Use only names the show has "
        "(ask the read-only tools first when unsure). Answer briefly, in plain lighting-crew language, "
        "from what the tools return; don't invent fixtures, groups, palettes or cues.");
    s += QStringLiteral("\n\n") + tr(
        "\"This cue\", \"here\", or no cue named at all: the selected cue. It is already selected, so the "
        "change tools act on it as it is: never ask which cue, never ask for it to be selected, and "
        "don't call make_cue for it. \"The washes\", \"the spots\", \"the beams\" and the like are kinds of "
        "light: describe_cue says which of the cue's layers are which. For a request about them, change "
        "every layer it lists for that kind and nothing else, with their names exactly as it gives them: "
        "names joined by + go together as the targets of one set_look (one layer); names separated by "
        "commas are separate layers, so one set_look with each: true does several single names. "
        "Don't ask the operator for something the console can tell you, and don't answer a request for a "
        "change with commands to type: propose it. When a request could mean two things, propose the "
        "likelier one and say in one sentence what you took it to mean; they can discard it.");
    if (m_settings.sendShowContext != QLatin1String("summary"))
        return s;
    OperationRegistry reg(m_doc);
    // What the question is most likely about first: a long show is cut at
    // the end, where the fixture list is.
    QString context;
    const OperationRegistry::Result cue = reg.run(QStringLiteral("describe_cue"), QJsonObject(), selection);
    if (cue.ok)
        context += QStringLiteral("\n\n[describe_cue: the selected cue, \"this cue\"]\n%1\n%2").arg(cue.message, cue.text);
    else
        context += QStringLiteral("\n\n%1").arg(tr("No cue is selected."));
    // Picked on the plot or in a rig view: "make these blue".
    if (!selection.lights.isEmpty())
    {
        const QStringList names = LightKind::targetNames(m_doc, selection.lights);
        context += QStringLiteral("\n\n[%1]\n%2\n").arg(
            tr("the lights the operator has picked: \"these\", \"them\", \"the selected lights\""),
            LightKind::text(LightKind::count(m_doc, selection.lights)));
        if (names.count() <= kMaxPicked)
            context += tr("As the targets of one set_look or set_intensity: %1")
                           .arg(QStringLiteral("\"%1\"").arg(names.join(QStringLiteral("\" + \""))));
        else
            context += tr("Too many to name one by one: use a group that has them.");
        context += QLatin1Char('\n') + tr("A change with no lights named is about these, not the whole cue.");
    }
    QStringList colours;
    for (const QLCPalette *p : m_doc->palettes())
        if (p->type() == QLCPalette::Color && !p->name().isEmpty() && !colours.contains(p->name())
            && colours.count() < kMaxColours)
            colours << p->name();
    if (!colours.isEmpty())
        context += QStringLiteral("\n\n[colour palettes]\n%1").arg(colours.join(QStringLiteral(", ")));
    for (const char *name : { "show_summary", "list_groups", "list_fixtures" })
    {
        const OperationRegistry::Result r = reg.run(QLatin1String(name), QJsonObject(), selection);
        if (r.ok)
            context += QStringLiteral("\n\n[%1]\n%2").arg(QLatin1String(name), r.text);
    }
    if (context.size() > kMaxContext)
    {
        context.truncate(kMaxContext);
        context += QStringLiteral("\n(cut; call the tools for the rest)");
    }
    return s + QStringLiteral("\n\nThe show now:") + context;
}

QString AiAssist::placeText(const ShowTreeCommand::Context &selection) const
{
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st != nullptr ? st->listOfCue(selection.cue) : nullptr;
    return list == nullptr ? QString() : tr("cue %1").arg(st->cueLabel(*list, list->indexOf(selection.cue)));
}

QString AiAssist::syntaxReference()
{
    QString s = ShowTreeCommand::grammar();
    s += QLatin1Char('\n');
    for (const ShowTreeCommand::Word &w : ShowTreeCommand::words())
        s += QStringLiteral("\n%1: %2").arg(w.word, w.syntax.isEmpty() ? w.word : w.syntax);
    return s;
}

bool AiAssist::ask(const QString &question, const ShowTreeCommand::Context &selection, QString *error,
                   const QString &parserError)
{
    auto refuse = [error](const QString &why) {
        if (error != nullptr)
            *error = why;
        return false;
    };
    m_settings = AiSettings::load();
    if (!m_settings.enabled)
        return refuse(tr("AI Assist is off (Settings ▸ AI Assist)"));
    if (m_operate || m_doc->mode() == Doc::Operate)
        return refuse(tr("AI Assist is unavailable in Operate mode"));
    if (m_reply != nullptr)
        return refuse(tr("Still answering the last question (Esc cancels it)"));
    if (question.trimmed().isEmpty())
        return refuse(tr("Ask a question after the ?"));
    if (!checkGuard("ask"))
        return refuse(tr("AI Assist is unavailable in Operate mode"));

    QString key;
    if (m_settings.provider == QLatin1String("anthropic") || m_settings.provider == QLatin1String("openai-compatible"))
        key = AiKeychain::read(m_settings.provider);
    if (m_settings.provider == QLatin1String("anthropic") && key.isEmpty())
    {
        setSetup(AiSetup::NoKey);
        return refuse(tr("No API key for Claude (Settings ▸ AI Assist)"));
    }
    if (m_setup == AiSetup::NoKey)
        setSetup(AiSetup::Unknown);
    if (m_settings.model.isEmpty())
    {
        // Never sent: "model is required" is all a server says to it.
        setSetup(AiSetup::ModelMissing);
        return refuse(tr("No model is chosen for AI Assist (Settings ▸ AI Assist)"));
    }
    if (AiUsage::isOver(m_settings))
        return refuse(AiUsage::warning(m_settings));
    if (AiUsage::isCounted(m_settings))
        AiUsage::addQuestion();
    m_provider = AiProvider::create(m_settings, key);
    m_selection = selection;
    m_system = systemPrompt(selection);
    if (!parserError.isEmpty())
    {
        // The one command line: the operator typed this where a command goes
        // and it didn't parse. A corrected command is a change tool call
        // (a proposal they see and apply); a question is answered in words.
        m_system += tr("\n\nThe operator typed the next message into the command line as a command, and "
                       "the command line refused it: \"%1\". If they meant a command, propose the "
                       "corrected command with the change tools (or call a read-only tool): the "
                       "operator sees the real syntax and applies it. If it is a plain question or a "
                       "request, answer it. Never run anything. The command line's syntax:\n%2")
                        .arg(parserError, syntaxReference());
    }
    m_messages.clear();
    AiMessage q;
    q.text = question.trimmed();
    m_messages << q;
    m_round = 0;
    m_toldToCall = false;
    m_answer = Answer();
    m_answer.question = q.text;
    m_answer.place = placeText(selection);
    discard();                          // a new question: the old proposal goes
    sendRound();
    emit busyChanged(true);
    return true;
}

void AiAssist::sendRound()
{
    if (!checkGuard("sendRound"))
        return;
    if (AiUsage::isOver(m_settings))
    {
        // Used up part way: what was proposed so far isn't lost.
        if (m_answer.proposal.isEmpty())
            finish(false, AiUsage::warning(m_settings));
        else
            finishWithProposal(AiUsage::warning(m_settings));
        return;
    }
    m_usedModel = true;
    QNetworkReply *r = network()->post(m_provider->chatRequest(),
                                       m_provider->chatBody(m_system, m_messages, tools()));
    AiResources::track(r, QStringLiteral("request"));
    AiSetup::watchRefusal(r);
    m_reply = r;
    connect(r, &QNetworkReply::finished, this, &AiAssist::handleReply);
}

void AiAssist::handleReply()
{
    QNetworkReply *r = qobject_cast<QNetworkReply *>(sender());
    if (r == nullptr || r != m_reply)
        return;
    m_reply = nullptr;
    r->deleteLater();
    if (r->error() != QNetworkReply::NoError)
    {
        const QByteArray body = r->readAll();
        const QNetworkReply::NetworkError failure = AiSetup::replyError(r);
        QString why = AiSetup::replyErrorText(r);
        const AiTurn t = m_provider->parseChat(body);
        if (!body.isEmpty() && !t.error.isEmpty())
            why = t.error;
        if (failure == QNetworkReply::OperationCanceledError)
            why = tr("No answer from %1 in %2 s").arg(m_settings.endpoint).arg(m_settings.timeoutSec);
        // No HTTP answer at all (refused, no such host, timed out, closed):
        // the provider is down, not merely unhappy with the question.
        if (!r->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid())
        {
            m_unreachable = tr("Can't reach %1: %2").arg(m_settings.endpoint, why);
            emit availabilityChanged();
        }
        const AiSetup::State setup = AiSetup::fromReply(m_settings, failure,
            r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), body);
        if (AiSetup::isMissing(setup))
        {
            // Not a riddle: what is missing, and the steps to put it right.
            setSetup(setup);
            why = AiSetup::summary(setup, m_settings);
            m_answer.setupSteps = setupSteps();
        }
        finish(false, why);
        return;
    }
    setSetup(AiSetup::Ready);
    if (!m_unreachable.isEmpty())
    {
        m_unreachable.clear();
        emit availabilityChanged();
    }
    const QByteArray reply = r->readAll();
    if (AiUsage::isCounted(m_settings))
    {
        AiUsage::add(m_settings.model, AiUsage::fromReply(reply));
        emit usageChanged();
    }
    const AiTurn turn = m_provider->parseChat(reply);
    if (!turn.ok)
    {
        finish(false, turn.error);
        return;
    }
    if (turn.calls.isEmpty())
    {
        // A change written out as text ("set_look> targets: ...") proposes
        // nothing: said once, so the operator needn't ask again.
        bool written = false;
        for (const OperationRegistry::Operation *op : OperationRegistry::changeOperations())
            written = written || turn.text.contains(op->name);
        if (written && m_answer.proposal.isEmpty() && !m_toldToCall)
        {
            m_toldToCall = true;
            // Its text left out: with that before it, a model repeats it.
            for (int i = m_messages.count() - 1; i >= 0; --i)
                if (m_messages.at(i).role == AiMessage::User)
                {
                    m_messages[i].text += QStringLiteral("\n\n") + tr(
                        "(To change anything, call the tool: a call written out as text proposes nothing.)");
                    break;
                }
            sendRound();
            return;
        }
        finishWithProposal(turn.text);
        return;
    }

    // Every call must be an operation of the registry the model is offered
    // (read-only or a change; never the raw `command`); one that isn't is
    // refused and the reply is shown as plain text.
    QList<AiToolCall> changes;
    for (const AiToolCall &c : turn.calls)
    {
        const OperationRegistry::Operation *op = OperationRegistry::operation(c.name);
        if (op == nullptr || op->name == QLatin1String("command"))
            m_answer.rejected << QStringLiteral("%1 %2").arg(c.name,
                                     QString::fromUtf8(QJsonDocument(c.args).toJson(QJsonDocument::Compact)));
        else if (!op->readOnly)
            changes << c;
    }
    if (!m_answer.rejected.isEmpty())
    {
        finish(false, turn.text.isEmpty() ? tr("The assistant asked for something AI Assist can't do here.")
                                          : turn.text);
        return;
    }
    if (++m_round > MaxRounds)
    {
        if (!m_answer.proposal.isEmpty())
            finishWithProposal(tr("Stopped after %1 rounds; this is what was proposed so far.").arg(MaxRounds));
        else
            finish(false, tr("Stopped after %1 rounds of questions to the console.").arg(MaxRounds));
        return;
    }

    AiMessage said;
    said.role = AiMessage::Assistant;
    said.text = turn.text;
    said.calls = turn.calls;
    said.raw = turn.raw;
    OperationRegistry reg(m_doc);

    if (!changes.isEmpty())
    {
        // Changes are proposals: checked against their schemas (and what
        // validate() can tell) now, run only when the operator applies
        // them. The model hears each was proposed, not run, and goes on
        // until it answers in text (a model that sends one step a reply
        // builds the plan over several). One that doesn't fit is refused
        // with why -- with the rest of its reply -- and runs nothing.
        QHash<QString, QString> errors;
        for (const AiToolCall &c : changes)
        {
            const QString why = reg.check(c.name, c.args);
            if (!why.isEmpty())
                errors.insert(c.id, why);
        }
        if (errors.isEmpty())
            for (const AiToolCall &c : changes)
                m_answer.proposal << onTheirLayers(c);
        m_messages << said;
        for (const AiToolCall &c : turn.calls)
        {
            const OperationRegistry::Operation *op = OperationRegistry::operation(c.name);
            AiMessage result;
            result.role = AiMessage::Tool;
            result.toolCallId = c.id;
            result.toolName = c.name;
            if (!errors.isEmpty())
                result.text = errors.contains(c.id)
                                  ? tr("error: %1. Nothing in this reply was taken; send it again, corrected.").arg(errors.value(c.id))
                                  : tr("not taken: another call in this reply was refused.");
            else if (op->readOnly)
                result.text = tr("not run: ask questions before proposing changes.");
            else
                result.text = tr("proposed as step %1 (not run yet: the operator applies every step together, as "
                                 "one undo step). Send any further steps, or answer in text when the change is "
                                 "complete.").arg(m_answer.proposal.count());
            m_messages << result;
        }
        sendRound();
        return;
    }

    m_messages << said;
    for (const AiToolCall &c : turn.calls)
    {
        const OperationRegistry::Operation *op = OperationRegistry::operation(c.name);
        const OperationRegistry::Result res = reg.run(c.name, c.args, m_selection);
        AiMessage result;
        result.role = AiMessage::Tool;
        result.toolCallId = c.id;
        result.toolName = c.name;
        if (res.ok)
        {
            result.text = res.message + QLatin1Char('\n') + res.text;
            const QString cmd = op->cliSyntax ? op->cliSyntax(c.args) : c.name;
            if (!m_answer.commands.contains(cmd))
                m_answer.commands << cmd;
        }
        else
            result.text = tr("error: %1").arg(res.message);
        m_messages << result;
    }
    sendRound();
}

QList<AiAssist::Step> AiAssist::onTheirLayers(const AiToolCall &call) const
{
    auto step = [](const QString &name, const QJsonObject &args) {
        const OperationRegistry::Operation *op = OperationRegistry::operation(name);
        return Step { name, args, op->cliSyntax(args), op->describe(args) };
    };
    const QList<Step> asIs { step(call.name, call.args) };
    const bool intensity = call.name == QLatin1String("set_intensity");
    if ((!intensity && call.name != QLatin1String("set_look")) || call.args.value(QLatin1String("each")).toBool())
        return asIs;
    // "As one layer" is the operator's to say: a model sends each: false
    // with nobody having asked for it.
    static const QRegularExpression oneLayer(QStringLiteral("\\b(one|same|single) layer|\\btogether\\b|\\b(join|merge|combine)"),
                                             QRegularExpression::CaseInsensitiveOption);
    if (m_answer.question.contains(oneLayer))
        return asIs;
    // After a step that may go to another cue, the selected one says nothing.
    for (const Step &s : m_answer.proposal)
        if (s.name != QLatin1String("set_look") && s.name != QLatin1String("set_intensity"))
            return asIs;
    QStringList left;
    for (const QJsonValue &v : call.args.value(QLatin1String("targets")).toArray())
        left << v.toString().trimmed();
    if (left.count() < 2)
        return asIs;

    QStringList singles;
    QList<QStringList> joined;
    for (const LightKind::Layer &layer : LightKind::cueLayers(m_doc, m_selection.cue))
    {
        QStringList rest = left;
        bool all = !layer.targets.isEmpty();
        for (const QString &t : layer.targets)
        {
            const int at = rest.indexOf(QRegularExpression(QRegularExpression::anchoredPattern(QRegularExpression::escape(t)),
                                                           QRegularExpression::CaseInsensitiveOption));
            all = all && at >= 0;
            if (at >= 0)
                rest.removeAt(at);
        }
        if (!all)
            continue;
        left = rest;
        if (layer.targets.count() == 1)
            singles << layer.targets.first();
        else
            joined << layer.targets;
    }
    // One with no layer of its own yet, or all of one layer: as asked.
    if (!left.isEmpty() || singles.count() + joined.count() < 2)
        return asIs;

    QJsonObject args = call.args;
    if (intensity)
    {
        args.insert(QStringLiteral("looks"), QJsonArray { QJsonObject {
            { QStringLiteral("attribute"), QStringLiteral("dimmer") }, { QStringLiteral("value"), args.take(QStringLiteral("level")) } } });
    }
    QList<Step> out;
    if (!singles.isEmpty())
    {
        args.insert(QStringLiteral("targets"), QJsonArray::fromStringList(singles));
        if (singles.count() > 1)
            args.insert(QStringLiteral("each"), true);
        out << step(QStringLiteral("set_look"), args);
        args.remove(QStringLiteral("each"));
    }
    for (const QStringList &layer : joined)
    {
        args.insert(QStringLiteral("targets"), QJsonArray::fromStringList(layer));
        out << step(QStringLiteral("set_look"), args);
    }
    return out;
}

void AiAssist::finishWithProposal(const QString &text)
{
    if (m_answer.proposal.isEmpty())
    {
        finish(true, text);
        return;
    }
    m_proposal = m_answer.proposal;
    m_proposalSelection = m_selection;
    m_proposalQuestion = m_answer.question;
    finish(true, text.trimmed().isEmpty() ? tr("Proposed %n change(s).", "", m_proposal.count()) : text.trimmed());
    emit proposalChanged();
}

void AiAssist::finish(bool ok, const QString &text)
{
    m_answer.ok = ok;
    m_answer.text = text;
    const Answer a = m_answer;
    m_provider.reset();
    m_messages.clear();
    emit busyChanged(false);
    emit answered(a);
}

void AiAssist::cancel()
{
    if (m_reply == nullptr)
        return;
    QNetworkReply *r = m_reply;
    m_reply = nullptr;
    r->disconnect(this);
    r->abort();
    r->deleteLater();
    finish(false, tr("Cancelled"));
}

bool AiAssist::apply(const QList<int> &included, OperationRegistry *registry, ShowTreeCommand::Result *result)
{
    ShowTreeCommand::Result out;
    out.context = m_proposalSelection;
    auto refuse = [&out, result](const QString &why) {
        out.ok = false;
        out.message = why;
        if (result != nullptr)
            *result = out;
        return false;
    };
    if (m_proposal.isEmpty())
        return refuse(tr("Nothing proposed"));
    // Never in Operate: refused before any AI path runs (and the guard
    // would say so if one did).
    if (m_operate || m_doc->mode() == Doc::Operate)
        return refuse(tr("AI Assist is unavailable in Operate mode"));
    if (!canApply())
        return refuse(m_external ? tr("Changes over MCP are off (Settings ▸ AI Assist)")
                                 : tr("AI Assist is off (Settings ▸ AI Assist)"));
    if (!checkGuard("apply"))
        return refuse(tr("AI Assist is unavailable in Operate mode"));

    QList<OperationRegistry::Call> calls;
    for (int i = 0; i < m_proposal.count(); ++i)
        if (included.isEmpty() || included.contains(i))
            calls << OperationRegistry::Call { m_proposal.at(i).name, m_proposal.at(i).args };
    if (calls.isEmpty())
        return refuse(tr("No step is included"));

    // A proposal waits while they work: its place may have been deleted
    // since, and the commands trust the place they are given.
    if (const ShowTreeController *st = m_doc->showTree())
    {
        constexpr quint32 none = 0xFFFFFFFF;
        QList<quint32> asked = m_proposalSelection.cues;
        asked << m_proposalSelection.cue;
        for (quint32 cue : std::as_const(asked))
            if (cue != none && st->cue(cue) == nullptr)
                return refuse(tr("The cue it was for isn't in the show any more. Nothing changed."));
        if (m_proposalSelection.list != none && st->cueList(m_proposalSelection.list) == nullptr)
            return refuse(tr("The cue list it was for isn't in the show any more. Nothing changed."));
    }

    std::unique_ptr<OperationRegistry> own;
    if (registry == nullptr)
    {
        if (!m_commander && m_doc->showTree() != nullptr)
            m_commander.reset(new ShowTreeCommand(m_doc, m_doc->showTree()));
        own.reset(new OperationRegistry(m_doc, m_commander.get()));
        registry = own.get();
    }
    QString label = m_proposalQuestion.simplified();
    if (label.size() > 40)
        label = label.left(39) + QChar(0x2026);
    const OperationRegistry::Result r = registry->runPlan(calls, m_proposalSelection, tr("AI Assist: %1").arg(label));
    if (!r.ok)
        return refuse(r.message);
    out = r.command;
    out.ok = true;
    out.message = r.message;
    if (result != nullptr)
        *result = out;
    m_proposal.clear();
    m_external = false;
    emit proposalChanged();
    return true;
}

void AiAssist::discard()
{
    m_external = false;
    if (m_proposal.isEmpty())
        return;
    m_proposal.clear();
    emit proposalChanged();
}

void AiAssist::setSelectionProvider(QObject *owner, const std::function<ShowTreeCommand::Context()> &provider)
{
    m_selectionOwner = owner;
    m_selectionProvider = provider;
}

ShowTreeCommand::Context AiAssist::currentSelection() const
{
    if (m_selectionOwner.isNull() || !m_selectionProvider)
        return ShowTreeCommand::Context();
    return m_selectionProvider();
}

int AiAssist::proposeExternal(const QString &name, const QJsonObject &args, const QString &client, QString *error)
{
    auto refuse = [error](const QString &why) {
        if (error != nullptr)
            *error = why;
        return 0;
    };
    m_settings = AiSettings::load();
    if (!m_settings.mcpEnabled || !m_settings.mcpChanges)
        return refuse(tr("Changes over MCP are off (Settings ▸ AI Assist)"));
    if (m_operate || m_doc->mode() == Doc::Operate)
        return refuse(tr("AI Assist is unavailable in Operate mode"));
    if (!checkGuard("proposeExternal"))
        return refuse(tr("AI Assist is unavailable in Operate mode"));
    if (m_reply != nullptr || (!m_proposal.isEmpty() && !m_external))
        return refuse(tr("The operator has a question to AI Assist open; try again once it is answered"));
    const OperationRegistry::Operation *op = OperationRegistry::operation(name);
    if (op == nullptr || op->readOnly || !OperationRegistry::changeOperations().contains(op))
        return refuse(tr("%1 isn't a change operation").arg(name));
    OperationRegistry reg(m_doc);
    const QString why = reg.check(name, args);
    if (!why.isEmpty())
        return refuse(why);

    const QString who = client.trimmed().isEmpty() ? tr("An MCP client") : client.trimmed();
    if (m_proposal.isEmpty())
    {
        // A new proposal, from where the operator is now.
        m_external = true;
        m_proposalSelection = currentSelection();
        m_proposalQuestion = tr("%1 (MCP)").arg(who);
        m_answer = Answer();
        m_answer.question = tr("%1 over MCP").arg(who);
        m_answer.place = placeText(m_proposalSelection);
    }
    m_answer.ok = true;
    m_answer.proposal << Step { op->name, args, op->cliSyntax(args), op->describe(args) };
    m_answer.text = tr("%1 proposes these changes from outside qlcconsole. Nothing has changed: apply them "
                       "here, or discard them.").arg(who);
    m_proposal = m_answer.proposal;
    emit answered(m_answer);
    emit proposalChanged();
    return m_proposal.count();
}

void AiAssist::setTestCapMs(int ms)
{
    s_testCapMs = ms;
}

bool AiAssist::testConnection(const AiSettings &settings, const QString &apiKey)
{
    if (!settings.enabled || m_operate || m_doc->mode() == Doc::Operate)
        return false;
    if (!checkGuard("testConnection"))
        return false;
    if (m_testReply != nullptr)
    {
        m_testReply->disconnect(this);
        m_testReply->abort();
        m_testReply->deleteLater();
        m_testReply = nullptr;
    }
    // A test is a quick question: its own cap, never the model's long timeout.
    const int capMs = qMin(settings.timeoutSec * 1000, s_testCapMs > 0 ? s_testCapMs : 10000);
    std::shared_ptr<AiProvider> p(AiProvider::create(settings, apiKey).release());
    QNetworkRequest req = p->modelsRequest();
    req.setTransferTimeout(capMs + 1000);          // the backstop; the timer below says why
    QNetworkReply *r = network()->get(req);
    AiResources::track(r, QStringLiteral("connection test"));
    AiSetup::watchRefusal(r);
    m_testReply = r;
    m_testTimedOut = false;
    if (m_testTimer == nullptr)
    {
        m_testTimer = new QTimer(this);
        m_testTimer->setSingleShot(true);
    }
    m_testTimer->disconnect(this);
    connect(m_testTimer, &QTimer::timeout, this, [this, r]() {
        if (r == m_testReply)
        {
            m_testTimedOut = true;
            r->abort();                             // finished() follows with the message below
        }
    });
    m_testTimer->start(capMs);
    connect(r, &QNetworkReply::finished, this, [this, r, p, settings, capMs]() {
        if (r != m_testReply)
            return;
        m_testReply = nullptr;
        m_testTimer->stop();
        r->deleteLater();
        QString error;
        QStringList models;
        const QByteArray body = r->readAll();
        const QNetworkReply::NetworkError failure = AiSetup::replyError(r);
        AiSetup::State setup = AiSetup::fromReply(settings, failure,
            r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), body);
        if (r->error() != QNetworkReply::NoError)
        {
            p->parseModels(body, &error);
            if (m_testTimedOut || failure == QNetworkReply::TimeoutError)
                error = tr("no answer within %1 s").arg(qMax(1, capMs / 1000));
            else if (failure == QNetworkReply::OperationCanceledError)
                error = tr("cancelled");
            else if (error.isEmpty() || error == AiSettings::tr("The server's answer isn't JSON"))
                error = AiSetup::replyErrorText(r);
        }
        else
        {
            models = p->parseModels(body, &error);
            setup = AiSetup::fromModels(settings, body, models);
            if (settings.provider == QLatin1String("anthropic"))
                AiSettings::learnEffortLevels(body);
        }
        const bool ok = error.isEmpty();
        if (settings.endpoint == m_settings.endpoint && settings.provider == m_settings.provider)
        {
            const QString was = m_unreachable;
            m_unreachable = ok ? QString() : tr("Can't reach %1: %2").arg(settings.endpoint, error);
            if (was != m_unreachable)
                emit availabilityChanged();
        }
        QString msg;
        if (!ok)
            msg = tr("Can't reach %1: %2").arg(settings.endpoint, error);
        else if (!settings.model.isEmpty() && !models.contains(settings.model))
            msg = tr("Connected (%n model(s)); \"%1\" isn't one of them", "", models.count()).arg(settings.model);
        else
            msg = tr("Connected: %n model(s)", "", models.count());
        // The saved settings: what the command lines say follows too.
        if (settings == m_settings)
        {
            if (ok)
                m_models = models;
            setSetup(setup);
        }
        emit connectionTested(ok, models, msg, setup);
    });
    return true;
}

/****************************************************************************
 * Design / Operate (section 5a)
 ****************************************************************************/

void AiAssist::abortAll(bool keepExternal)
{
    const bool wasBusy = m_reply != nullptr;
    if (m_reply != nullptr)
    {
        QNetworkReply *r = m_reply;
        m_reply = nullptr;
        r->disconnect(this);
        r->abort();
    }
    if (m_testReply != nullptr)
    {
        QNetworkReply *r = m_testReply;
        m_testReply = nullptr;
        r->disconnect(this);
        r->abort();
        if (m_testTimer != nullptr)
            m_testTimer->stop();
        // The page must hear back, or its Test button stays grey.
        emit connectionTested(false, QStringList(), tr("Test cancelled."), AiSetup::Unknown);
    }
    if (m_checkReply != nullptr)
    {
        QNetworkReply *r = m_checkReply;
        m_checkReply = nullptr;
        r->disconnect(this);
        r->abort();
    }
    // The replies are the manager's children: they go with it, now.
    delete m_nam;
    m_nam = nullptr;
    m_provider.reset();
    m_messages.clear();
    // A proposal never outlives Design, nor what proposed it being on.
    if (!keepExternal || !m_external)
        discard();
    m_commander.reset();
    if (wasBusy)
    {
        m_answer.ok = false;
        m_answer.text = tr("Cancelled: the console went to Operate");
        emit busyChanged(false);
        emit answered(m_answer);
    }
}

void AiAssist::slotModeChanged(Doc::Mode mode)
{
    if (mode == Doc::Operate)
    {
        if (m_operate)
            return;
        m_operate = true;
        // 1-2: the entry points go, everything in flight stops, the
        // network manager is destroyed -- synchronous and quick.
        emit availabilityChanged();
        abortAll();
        // 3-4 after the switch has returned: never delays it.
        QTimer::singleShot(0, this, &AiAssist::teardown);
        return;
    }
    if (!m_operate)
        return;
    m_operate = false;
    m_usedModel = false;
    m_settings = AiSettings::load();
    if (!m_resourceError.isEmpty())
    {
        m_resourceError.clear();
        emit resourceErrorCleared();
    }
    emit availabilityChanged();
}

void AiAssist::teardown()
{
    if (!m_operate)
        return;
    // 3: a local Ollama this session talked to unloads its model. On
    // another machine nothing here holds it: skip, audit what is ours.
    if (m_usedModel && m_settings.isLocalOllama())
    {
        // Ollama can answer after this AiAssist is gone: then no one is told.
        const QPointer<AiAssist> self(this);
        new AiUnloader(m_settings, [self](bool resident, const QString &problem) {
            if (self)
                self->audit(resident, problem);
        });
        return;
    }
    audit(false, QString());
}

void AiAssist::audit(bool modelResident, const QString &extra)
{
    m_usedModel = false;
    QStringList issues;
    const QStringList live = AiResources::live();
    if (!live.isEmpty())
    {
        issues << tr("still alive: %1").arg(live.join(QStringLiteral(", ")));
        AiResources::destroyAll();
        const QStringList after = AiResources::live();
        if (!after.isEmpty())
            issues << tr("couldn't stop: %1").arg(after.join(QStringLiteral(", ")));
    }
    if (modelResident)
        issues << tr("the model %1 is still loaded in Ollama").arg(m_settings.model);
    if (!extra.isEmpty())
        issues << extra;
    if (issues.isEmpty())
    {
        emit teardownFinished(true);
        return;
    }
    m_resourceError = tr("AI Assist resources still active in Operate mode: %1").arg(issues.join(QStringLiteral("; ")));
    qWarning().noquote() << m_resourceError;
    emit resourceError(m_resourceError);
    emit teardownFinished(false);
}
