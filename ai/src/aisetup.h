/*
  Q Light Controller Plus - qlcconsole
  aisetup.h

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

#ifndef AISETUP_H
#define AISETUP_H

#include <QCoreApplication>
#include <QNetworkReply>
#include <QStringList>
#include <QMetaType>
#include <functional>

#include "aisettings.h"

/** @addtogroup ai AI Assist
 * @{
 */

/**
 * Whether the model AI Assist is set to use can answer, and when it can't,
 * what to do about it: the same steps in the command line's pane and on
 * Settings ▸ AI Assist. Pure: AiAssist asks the server, this reads what
 * came back. Nothing here installs or starts anything by itself.
 */
class AiSetup
{
    Q_DECLARE_TR_FUNCTIONS(AiSetup)

public:
    enum State
    {
        Unknown,            //!< not asked yet, or the server said nothing about it
        Ready,
        NotInstalled,       //!< Ollama, on this computer: not there
        NotRunning,         //!< Ollama, on this computer: there, not answering
        NoServer,           //!< nothing answers at the address
        ModelMissing,       //!< the server answers and doesn't have the model
        NoKey,              //!< Anthropic, and no API key
        KeyRefused          //!< the server refused the key (or wants one)
    };

    /** What @a error (with the HTTP status @a http, 0: none) and the
     *  server's answer @a body to a request for @a settings mean. Unknown
     *  for a failure that isn't about the setup (a slow answer). */
    static State fromReply(const AiSettings &settings, QNetworkReply::NetworkError error, int http,
                           const QByteArray &body);
    /** Beside @a reply, a plain connection to the same server when it is on
     *  this computer or this network: refused, the reply ends at once and
     *  replyError() says so. Qt 6.9.3 on a Mac doesn't: a GET waits for its
     *  timeout, a POST ends with UnknownNetworkError. */
    static void watchRefusal(QNetworkReply *reply);
    /** The reply's error, a refused connection told as one. */
    static QNetworkReply::NetworkError replyError(const QNetworkReply *reply);
    static QString replyErrorText(const QNetworkReply *reply);
    /** What the server's list of models means: Unknown when @a body
     *  holds no list. */
    static State fromModels(const AiSettings &settings, const QByteArray &body, const QStringList &models);
    /** Something is to be set up before a question can be answered. */
    static bool isMissing(State state) { return state != Unknown && state != Ready; }

    /** "Ollama isn't running" -- a sentence without its full stop; empty
     *  when nothing is missing. */
    static QString summary(State state, const AiSettings &settings);
    /** The steps, as HTML: numbered, with links followLink() takes.
     *  @a models: what the server has instead. @a inSettings: they show on
     *  the settings page (no link to it). */
    static QString steps(State state, const AiSettings &settings, const QStringList &models, bool inSettings);
    /** @a cmd as code, with a link followLink() takes that copies it;
     *  @a copied: it was, and the link says so. */
    static QString command(const QString &cmd, bool copied = false);
    /** A link of steps(): opens a web page or Ollama, copies a command.
     *  False: not one of these ("ai:settings" is the caller's). */
    static bool followLink(const QString &link);

    /** Ollama is on this computer (its app, or its command). */
    static bool ollamaInstalled();
    /** For the tests: whether Ollama is installed. Unset to go back. */
    static void setInstalledProbe(const std::function<bool()> &probe);

private:
    static QString ollamaApp();
};

Q_DECLARE_METATYPE(AiSetup::State)

/** @} */

#endif
