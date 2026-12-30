/*
  Q Light Controller Plus - qlcconsole
  aisetup.cpp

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

#include <QDesktopServices>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QNetworkProxy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QClipboard>
#include <QFileInfo>
#include <QDir>
#include <QHostAddress>
#include <QTcpSocket>
#include <QUrl>

#include "aisetup.h"

namespace
{
std::function<bool()> s_installed;

QString link(const QString &target, const QString &text)
{
    return QStringLiteral("<a href=\"%1\">%2</a>").arg(target.toHtmlEscaped(), text.toHtmlEscaped());
}

QString numbered(const QStringList &items)
{
    QString html = QStringLiteral("<ol>");
    for (const QString &i : items)
        html += QStringLiteral("<li>%1</li>").arg(i);
    return html + QStringLiteral("</ol>");
}

QString host(const AiSettings &s)
{
    const QString h = QUrl(s.endpoint).host();
    return h.isEmpty() ? s.endpoint : h;
}

/** On the reply: the socket error watchRefusal() met. */
const char *kRefused = "aiRefused";
}

QString AiSetup::command(const QString &cmd, bool copied)
{
    return QStringLiteral("<code>%1</code> (%2)")
        .arg(cmd.toHtmlEscaped(),
             link(QStringLiteral("ai:copy:") + QString::fromLatin1(QUrl::toPercentEncoding(cmd)),
                  copied ? tr("copied") : tr("copy")));
}

void AiSetup::watchRefusal(QNetworkReply *reply)
{
    const QUrl url = reply->url();
    const QHostAddress address(url.host());
    if (!address.isLoopback() && !address.isPrivateUse())
        return;                     // a name, or far away: a proxy may be between
    QTcpSocket *socket = new QTcpSocket(reply);     // goes with the reply
    socket->setProxy(QNetworkProxy::NoProxy);
    const auto refused = [reply]() {
        if (reply->isFinished())
            return;
        reply->setProperty(kRefused, true);
        // Queued: what finished() leads to may delete the reply, and the
        // socket whose signal this is with it.
        QMetaObject::invokeMethod(reply, &QNetworkReply::abort, Qt::QueuedConnection);
    };
    QObject::connect(socket, &QTcpSocket::connected, reply, [socket, refused]() {
        // Qt 6.9.3 on a Mac says connected() for a refused connection too:
        // then there is nobody at the other end.
        if (socket->peerAddress().isNull())
            refused();
        socket->abort();
    });
    QObject::connect(socket, &QTcpSocket::errorOccurred, reply, [refused](QAbstractSocket::SocketError error) {
        if (error == QAbstractSocket::ConnectionRefusedError)
            refused();
    });
    socket->connectToHost(address, quint16(url.port(url.scheme() == QLatin1String("https") ? 443 : 80)));
}

QNetworkReply::NetworkError AiSetup::replyError(const QNetworkReply *reply)
{
    const QNetworkReply::NetworkError error = reply->error();
    if (error == QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid())
        return error;
    if (reply->property(kRefused).toBool()
        || (error == QNetworkReply::UnknownNetworkError
            && reply->errorString().contains(QLatin1String("refused"), Qt::CaseInsensitive)))
        return QNetworkReply::ConnectionRefusedError;
    return error;
}

QString AiSetup::replyErrorText(const QNetworkReply *reply)
{
    return replyError(reply) == QNetworkReply::ConnectionRefusedError ? tr("Connection refused")
                                                                       : reply->errorString();
}

AiSetup::State AiSetup::fromReply(const AiSettings &settings, QNetworkReply::NetworkError error, int http,
                                  const QByteArray &body)
{
    if (error == QNetworkReply::NoError)
        return Ready;
    if (http == 401 || http == 403)
        return KeyRefused;
    if (http == 404)
    {
        // Ollama: "model \"x\" not found"; Anthropic: "model: x"; OpenAI:
        // "The model `x` does not exist". A 404 about the path isn't it.
        const QJsonValue e = QJsonDocument::fromJson(body).object().value(QStringLiteral("error"));
        const QString text = e.isString() ? e.toString() : e.toObject().value(QStringLiteral("message")).toString();
        return text.contains(QLatin1String("model"), Qt::CaseInsensitive) ? ModelMissing : Unknown;
    }
    if (http != 0)
        return Unknown;
    if (error != QNetworkReply::ConnectionRefusedError && error != QNetworkReply::HostNotFoundError)
        return Unknown;             // slow, closed, no network: not a matter of setup
    if (!settings.isLocalOllama())
        return NoServer;
    return ollamaInstalled() ? NotRunning : NotInstalled;
}

AiSetup::State AiSetup::fromModels(const AiSettings &settings, const QByteArray &body, const QStringList &models)
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (!root.value(QStringLiteral("models")).isArray() && !root.value(QStringLiteral("data")).isArray())
        return Unknown;
    if (settings.model.isEmpty())
        return ModelMissing;
    if (models.contains(settings.model))
        return Ready;
    // Ollama lists "llama3:latest" for what may be asked for as "llama3".
    if (settings.provider == QLatin1String("ollama"))
        return models.contains(settings.model + QLatin1String(":latest")) ? Ready : ModelMissing;
    // Others may take names their list hasn't (an alias, one page of many):
    // their answer to a question says.
    return models.isEmpty() ? ModelMissing : Unknown;
}

QString AiSetup::summary(State state, const AiSettings &settings)
{
    switch (state)
    {
        case NotInstalled:
            return tr("Ollama isn't installed on this computer");
        case NotRunning:
            return tr("Ollama isn't running");
        case NoServer:
            return tr("Nothing answers at %1").arg(settings.endpoint);
        case ModelMissing:
            return settings.model.isEmpty() ? tr("No model is chosen")
                                            : tr("%1 doesn't have the model %2")
                                                  .arg(settings.provider == QLatin1String("ollama") ? tr("Ollama") : host(settings),
                                                       settings.model);
        case NoKey:
            return tr("Claude needs an API key");
        case KeyRefused:
            return tr("%1 refused the API key").arg(host(settings));
        case Unknown:
        case Ready:
            break;
    }
    return QString();
}

QString AiSetup::steps(State state, const AiSettings &settings, const QStringList &models, bool inSettings)
{
    if (!isMissing(state))
        return QString();
    const QString page = inSettings ? QString() : link(QStringLiteral("ai:settings"), tr("Settings ▸ AI Assist"));
    const QString again = inSettings ? tr("Press <b>Test connection</b>.") : tr("Ask again.");
    const QString pull = command(QStringLiteral("ollama pull %1").arg(settings.model));
    const QString size = settings.model == AiSettings::defaultModel(QStringLiteral("ollama"))
                             ? QLatin1Char(' ') + tr("It is a 23 GB download, and wants about 32 GB of memory.")
                             : QString();
    const QString smaller = inSettings
        ? tr("For a smaller computer, pick a smaller model from %1 and put its name in <b>Model</b>.")
              .arg(link(QStringLiteral("https://ollama.com/search?c=tools"), tr("the ones that can call tools")))
        : tr("For a smaller computer, pick a smaller model from %1 and put its name in %2.")
              .arg(link(QStringLiteral("https://ollama.com/search?c=tools"), tr("the ones that can call tools")), page);
    const QString other = inSettings
        ? tr("No model on this computer? Pick another <b>Provider</b>, such as Claude.")
        : tr("No model on this computer? Pick another provider, such as Claude, in %1.").arg(page);

    QStringList items;
    QString after;
    switch (state)
    {
        case NotInstalled:
            items << tr("%1, install it and open it.").arg(link(QStringLiteral("https://ollama.com/download"), tr("Download Ollama")))
                  << tr("In a terminal, get the model: %1.").arg(pull) + size + QLatin1Char(' ') + smaller
                  << again;
            after = other;
        break;
        case NotRunning:
            items << (ollamaApp().isEmpty() ? tr("Open Ollama, or in a terminal: %1.").arg(command(QStringLiteral("ollama serve")))
                                            : link(QStringLiteral("ai:ollama"), tr("Open Ollama")) + QLatin1Char('.'))
                  << again;
        break;
        case NoServer:
            items << tr("Start the model's server on %1 (Ollama, LM Studio, llama.cpp…).").arg(host(settings).toHtmlEscaped())
                  << (inSettings ? tr("Check <b>Endpoint</b>: the address and the port the server gives.")
                                 : tr("Check the address in %1.").arg(page))
                  << again;
        break;
        case ModelMissing:
        {
            if (!models.isEmpty())
            {
                QStringList names = models.mid(0, 6);
                for (QString &n : names)
                    n = QStringLiteral("<code>%1</code>").arg(n.toHtmlEscaped());
                const QString has = names.join(QStringLiteral(", ")) + (models.count() > 6 ? QStringLiteral(", …") : QString());
                items << (inSettings ? tr("Pick one it has in <b>Model</b>: %1.").arg(has)
                                     : tr("Pick one it has in %1: %2.").arg(page, has));
            }
            else if (settings.provider != QLatin1String("ollama") || settings.model.isEmpty())
                items << (inSettings ? tr("Press <b>Test connection</b>, then pick one from <b>Model</b>.")
                                     : tr("Pick one in %1: Test connection lists what it has.").arg(page));
            if (settings.provider == QLatin1String("ollama") && !settings.model.isEmpty())
            {
                const QString where = settings.isLocalOllama()
                                          ? tr("in a terminal, get it: %1.").arg(pull)
                                          : tr("on %1, get it: %2.").arg(host(settings).toHtmlEscaped(), pull);
                items << (items.isEmpty() ? where.left(1).toUpper() + where.mid(1) : tr("Or %1").arg(where))
                             + size + (models.isEmpty() ? QLatin1Char(' ') + smaller : QString());
            }
            items << again;
        }
        break;
        case NoKey:
            items << tr("Sign in to the Claude Console and %1.")
                         .arg(link(QStringLiteral("https://platform.claude.com/keys/api-keys"), tr("create an API key")))
                  << tr("On a Max, Ultra or Team plan, link its %1: on claude.ai, <b>Settings ▸ Billing ▸ API credits</b>, and "
                            "make the key in the organization you link. Otherwise %2. The API is billed by use, apart "
                            "from the plan.")
                         .arg(link(QStringLiteral("https://support.claude.com/en/articles/17154008-monthly-api-credits-for-max-ultra-and-team-plans"),
                                   tr("monthly API credits")),
                              link(QStringLiteral("https://platform.claude.com/spending/billing"), tr("buy credits")))
                  << (!AiKeychain::canStore() ? tr("Set <code>QLC_AI_API_KEY</code> to the key in the environment, and start qlcconsole again.")
                      : inSettings ? tr("Paste the key in <b>API key</b>.")
                                   : tr("Paste the key in %1.").arg(page))
                  << again;
            after = inSettings
                ? tr("No key? Claude Code and Claude Desktop can work on the show with your Claude plan. You type "
                     "in their window then, not in qlcconsole: tick <b>Let AI tools on this computer use the show</b> "
                     "below.")
                : tr("No key? Claude Code and Claude Desktop can work on the show with your Claude plan. You type "
                     "in their window then, not on this line: set it up in %1.").arg(page);
        break;
        case KeyRefused:
            items << (settings.provider == QLatin1String("anthropic")
                          ? tr("Check the key in %1: it may have expired, or been turned off.")
                                .arg(link(QStringLiteral("https://platform.claude.com/keys/api-keys"), tr("the Claude Console")))
                          : tr("Check the key where %1 gave it to you.").arg(host(settings).toHtmlEscaped()))
                  << (!AiKeychain::canStore() ? tr("Set <code>QLC_AI_API_KEY</code> to the right key in the environment, and start qlcconsole again.")
                      : inSettings ? tr("Paste the right one in <b>API key</b>.")
                                   : tr("Paste the right one in %1.").arg(page))
                  << again;
        break;
        case Unknown:
        case Ready:
        break;
    }
    return QStringLiteral("<b>%1.</b>").arg(summary(state, settings).toHtmlEscaped()) + numbered(items)
           + (after.isEmpty() ? QString() : QStringLiteral("<p>%1</p>").arg(after));
}

bool AiSetup::followLink(const QString &link)
{
    if (link.startsWith(QLatin1String("ai:copy:")))
    {
        QGuiApplication::clipboard()->setText(QUrl::fromPercentEncoding(link.mid(8).toLatin1()));
        return true;
    }
    if (link == QLatin1String("ai:ollama"))
        return QDesktopServices::openUrl(QUrl::fromLocalFile(ollamaApp()));
    if (link.startsWith(QLatin1String("https://")))
        return QDesktopServices::openUrl(QUrl(link));
    return false;
}

QString AiSetup::ollamaApp()
{
    QStringList places;
#if defined(Q_OS_MACOS)
    places << QStringLiteral("/Applications/Ollama.app") << QDir::homePath() + QStringLiteral("/Applications/Ollama.app");
#elif defined(Q_OS_WIN)
    places << qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Programs/Ollama/ollama app.exe");
#endif
    for (const QString &p : places)
        if (QFileInfo::exists(p))
            return p;
    return QString();
}

bool AiSetup::ollamaInstalled()
{
    if (s_installed)
        return s_installed();
    if (!ollamaApp().isEmpty())
        return true;
    // An app opened from the Finder has a short PATH: look where it goes too.
    return !QStandardPaths::findExecutable(QStringLiteral("ollama")).isEmpty()
           || !QStandardPaths::findExecutable(QStringLiteral("ollama"),
                                              { QStringLiteral("/usr/local/bin"), QStringLiteral("/opt/homebrew/bin"),
                                                QStringLiteral("/usr/bin") }).isEmpty();
}

void AiSetup::setInstalledProbe(const std::function<bool()> &probe)
{
    s_installed = probe;
}
