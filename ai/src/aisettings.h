/*
  Q Light Controller Plus - qlcconsole
  aisettings.h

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

#ifndef AISETTINGS_H
#define AISETTINGS_H

#include <QCoreApplication>
#include <QString>
#include <QUrl>
#include <functional>

/** @addtogroup ai AI Assist
 * @{
 */

/**
 * AI Assist's settings (docs/design/AI_ASSIST.md section 5): this
 * computer's, in QSettings group "ai/". Never an API key: those go in the
 * keychain (AiKeychain).
 */
struct AiSettings
{
    Q_DECLARE_TR_FUNCTIONS(AiSettings)

public:
    bool enabled = false;
    QString provider = QStringLiteral("ollama");     //!< ollama | openai-compatible | anthropic
    QString endpoint = QStringLiteral("http://localhost:11434");
    QString model = QStringLiteral("qwen3.6:35b-a3b-mtp-q4_K_M");
    /** How hard Claude thinks: one of effortLevels(model), or empty for
     *  the model's own. */
    QString effort;
    QString sendShowContext = QStringLiteral("summary");    //!< none | summary
    int timeoutSec = 60;
    /** US dollars a month for Claude, by AiUsage's estimate (0: no limit). */
    int monthlyLimit = 0;
    /** The MCP server (P3): AI tools on this computer (Claude Code, Claude
     *  Desktop, a local agent) use the show's operations. A switch of
     *  its own, AI Assist on or off; only in Design. */
    bool mcpEnabled = false;
    /** ...and may propose changes (shown here, applied by the operator). */
    bool mcpChanges = false;

    static AiSettings load();
    void save() const;

    static QStringList providers();
    /** "Ollama (this computer or the network)" */
    static QString providerName(const QString &provider);
    /** The endpoint a provider starts with. */
    static QString defaultEndpoint(const QString &provider);
    /** The model a provider starts with (empty: the server's own list
     *  says; Test connection). */
    static QString defaultModel(const QString &provider);

    /** The endpoint and model @a provider was last set to, or starts with:
     *  each provider has its own, so picking one never keeps another's. */
    static QString endpointFor(const QString &provider);
    static QString modelFor(const QString &provider);
    /** Keep them for @a provider (empty: back to what it starts with). */
    static void remember(const QString &provider, const QString &endpoint, const QString &model);

    /** The effort levels a Claude model takes, least first (empty: it has
     *  none, or isn't known). What Anthropic's effort page says, and for a
     *  model newer than this build what its list of models said. */
    static QStringList effortLevels(const QString &model);
    /** The level @a model uses when none is asked for; empty: not known. */
    static QString defaultEffort(const QString &model);
    static QString effortName(const QString &level);
    /** Keep the levels in a reply to Anthropic's /v1/models. */
    static void learnEffortLevels(const QByteArray &models);
    /** The level to send: effort, when the provider and model take it. */
    QString effortToSend() const;
    /** The level the model works at: the one sent, else its own. */
    QString effortInUse() const;
    /** Room for an answer at @a level: thinking counts as output, and takes
     *  its time. */
    static int effortMaxTokens(const QString &level);
    static int effortTimeoutSec(const QString &level);

    /** A provider whose model runs somewhere else (the show context leaves
     *  this computer): anthropic, or any endpoint not on this computer. */
    bool sendsOffMachine() const;
    /** Ollama on this computer (localhost, 127.x, ::1): what Operate can
     *  ask to unload its model (section 5a step 3). */
    bool isLocalOllama() const;
    /** Whether @a url's host is this computer. */
    static bool isLoopback(const QUrl &url);

    bool operator==(const AiSettings &o) const;
    bool operator!=(const AiSettings &o) const { return !(*this == o); }
};

/**
 * API keys for the cloud providers, in the OS keychain -- never QSettings
 * or a plist. macOS: the login keychain (service "qlcconsole AI Assist",
 * one account per provider). Elsewhere (no keychain wired up yet): the
 * environment (QLC_AI_API_KEY, else ANTHROPIC_API_KEY / OPENAI_API_KEY),
 * never saved. A key is never logged.
 */
class AiKeychain
{
public:
    static QString read(const QString &provider);
    /** Store @a key for @a provider (empty: remove it). False when this
     *  platform can't store one. */
    static bool write(const QString &provider, const QString &key);
    /** Whether keys can be stored here (macOS). */
    static bool canStore();

    /** For the tests: keys go to @a read / @a write instead of the real
     *  keychain. Unset both to go back. */
    typedef std::function<QString(const QString &)> Reader;
    typedef std::function<bool(const QString &, const QString &)> Writer;
    static void setBackend(const Reader &read, const Writer &write);
};

/** @} */

#endif
