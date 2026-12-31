/*
  Q Light Controller Plus - qlcconsole
  aisettings.cpp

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

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#endif

#include "aisettings.h"

#define KEY(k) QStringLiteral("ai/" k)

namespace
{
QString providerKey(const QString &provider, const char *what)
{
    return QStringLiteral("ai/providers/%1/%2").arg(provider, QLatin1String(what));
}
}

AiSettings AiSettings::load()
{
    QSettings s;
    AiSettings a;
    a.enabled = s.value(KEY("enabled"), a.enabled).toBool();
    a.provider = s.value(KEY("provider"), a.provider).toString();
    if (!providers().contains(a.provider))
        a.provider = QStringLiteral("ollama");
    a.endpoint = s.value(KEY("endpoint"), a.endpoint).toString().trimmed();
    a.model = s.value(KEY("model"), a.model).toString().trimmed();
    a.effort = s.value(KEY("effort"), a.effort).toString();
    // Before each provider had its own endpoint, picking Claude could keep
    // the last one's (a server here, over plain http): Claude's own instead.
    if (a.provider == QLatin1String("anthropic") && !s.contains(providerKey(a.provider, "endpoint"))
        && QUrl(a.endpoint).scheme() != QLatin1String("https"))
        a.endpoint = defaultEndpoint(a.provider);
    a.sendShowContext = s.value(KEY("sendShowContext"), a.sendShowContext).toString();
    if (a.sendShowContext != QLatin1String("none"))
        a.sendShowContext = QStringLiteral("summary");
    a.timeoutSec = qBound(5, s.value(KEY("timeoutSec"), a.timeoutSec).toInt(), 600);
    a.monthlyLimit = qBound(0, s.value(KEY("monthlyLimit"), a.monthlyLimit).toInt(), 10000);
    // Outside tools have a switch of their own ("tools"). Before 0.7 they
    // needed AI Assist on too: a show Mac where they were off stays so.
    a.mcpEnabled = s.contains(KEY("tools")) ? s.value(KEY("tools")).toBool()
                                            : a.enabled && s.value(KEY("mcpEnabled"), a.mcpEnabled).toBool();
    a.mcpChanges = s.value(KEY("mcpChanges"), a.mcpChanges).toBool();
    return a;
}

void AiSettings::save() const
{
    QSettings s;
    s.setValue(KEY("enabled"), enabled);
    s.setValue(KEY("provider"), provider);
    s.setValue(KEY("endpoint"), endpoint);
    s.setValue(KEY("model"), model);
    s.setValue(KEY("effort"), effort);
    remember(provider, endpoint, model);
    s.setValue(KEY("sendShowContext"), sendShowContext);
    s.setValue(KEY("timeoutSec"), timeoutSec);
    s.setValue(KEY("monthlyLimit"), monthlyLimit);
    s.setValue(KEY("tools"), mcpEnabled);
    s.setValue(KEY("mcpEnabled"), mcpEnabled);      // an older build reads this
    s.setValue(KEY("mcpChanges"), mcpChanges);
}

QStringList AiSettings::providers()
{
    return { QStringLiteral("ollama"), QStringLiteral("openai-compatible"), QStringLiteral("anthropic") };
}

QString AiSettings::providerName(const QString &provider)
{
    if (provider == QLatin1String("openai-compatible"))
        return tr("OpenAI-compatible server");
    if (provider == QLatin1String("anthropic"))
        return tr("Claude (Anthropic, cloud)");
    return tr("Ollama");
}

QString AiSettings::defaultEndpoint(const QString &provider)
{
    if (provider == QLatin1String("anthropic"))
        return QStringLiteral("https://api.anthropic.com");
    if (provider == QLatin1String("openai-compatible"))
        return QStringLiteral("http://localhost:8080");
    return QStringLiteral("http://localhost:11434");
}

QString AiSettings::defaultModel(const QString &provider)
{
    if (provider == QLatin1String("anthropic"))
        return QStringLiteral("claude-opus-5-6");
    if (provider == QLatin1String("openai-compatible"))
        return QString();
    return AiSettings().model;
}

QString AiSettings::endpointFor(const QString &provider)
{
    const QString kept = QSettings().value(providerKey(provider, "endpoint")).toString().trimmed();
    return kept.isEmpty() ? defaultEndpoint(provider) : kept;
}

QString AiSettings::modelFor(const QString &provider)
{
    const QString kept = QSettings().value(providerKey(provider, "model")).toString().trimmed();
    return kept.isEmpty() ? defaultModel(provider) : kept;
}

void AiSettings::remember(const QString &provider, const QString &endpoint, const QString &model)
{
    QSettings s;
    s.setValue(providerKey(provider, "endpoint"), endpoint);
    s.setValue(providerKey(provider, "model"), model);
}

QStringList AiSettings::effortLevels(const QString &model)
{
    // platform.claude.com/docs/en/build-with-claude/effort (2026-12-30)
    const QStringList all { QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high"),
                            QStringLiteral("xhigh"), QStringLiteral("max") };
    static const char *const five[] = { "claude-fable-5", "claude-mythos-5", "claude-opus-5", "claude-sonnet-5",
                                        "claude-haiku-5-5", "claude-opus-4-8", "claude-opus-4-7" };
    for (const char *name : five)
        if (model.startsWith(QLatin1String(name)))
            return all;
    if (model.startsWith(QLatin1String("claude-opus-4-6")) || model.startsWith(QLatin1String("claude-sonnet-4-6")))
        return { all.at(0), all.at(1), all.at(2), all.at(4) };
    if (model.startsWith(QLatin1String("claude-opus-4-5")))
        return all.mid(0, 3);
    if (model.isEmpty())
        return QStringList();
    // Only levels this build can name.
    QStringList out;
    const QStringList learned = QSettings().value(KEY("effortLevels/") + model).toStringList();
    for (const QString &l : all)
        if (learned.contains(l))
            out << l;
    return out;
}

QString AiSettings::defaultEffort(const QString &model)
{
    static const char *const medium[] = { "claude-opus-5-6", "claude-opus-5-5", "claude-sonnet-5-6",
                                          "claude-haiku-5-5" };
    for (const char *name : medium)
        if (model.startsWith(QLatin1String(name)))
            return QStringLiteral("medium");
    // One this build hasn't heard of says its levels, not which is its own.
    if (effortLevels(model).isEmpty() || QSettings().contains(KEY("effortLevels/") + model))
        return QString();
    return QStringLiteral("high");
}

QString AiSettings::effortName(const QString &level)
{
    if (level == QLatin1String("low"))
        return tr("Low");
    if (level == QLatin1String("medium"))
        return tr("Medium");
    if (level == QLatin1String("high"))
        return tr("High");
    if (level == QLatin1String("xhigh"))
        return tr("Extra high");
    if (level == QLatin1String("max"))
        return tr("Max");
    return level;
}

void AiSettings::learnEffortLevels(const QByteArray &models)
{
    const QJsonArray data = QJsonDocument::fromJson(models).object().value(QStringLiteral("data")).toArray();
    for (const QJsonValue &v : data)
    {
        const QString id = v.toObject().value(QStringLiteral("id")).toString();
        const QJsonObject effort = v.toObject().value(QStringLiteral("capabilities")).toObject()
                                       .value(QStringLiteral("effort")).toObject();
        if (id.isEmpty() || !effortLevels(id).isEmpty())
            continue;                           // known already
        QStringList levels;
        for (auto it = effort.constBegin(); it != effort.constEnd(); ++it)
            if (it.value().toObject().value(QStringLiteral("supported")).toBool())
                levels << it.key();
        if (!levels.isEmpty())
            QSettings().setValue(KEY("effortLevels/") + id, levels);
    }
}

QString AiSettings::effortToSend() const
{
    return provider == QLatin1String("anthropic") && effortLevels(model).contains(effort) ? effort : QString();
}

QString AiSettings::effortInUse() const
{
    if (provider != QLatin1String("anthropic"))
        return QString();
    const QString sent = effortToSend();
    return sent.isEmpty() ? defaultEffort(model) : sent;
}

int AiSettings::effortMaxTokens(const QString &level)
{
    if (level == QLatin1String("xhigh") || level == QLatin1String("max"))
        return 64000;                           // where Anthropic says to start
    return level == QLatin1String("high") ? 32000 : 16000;
}

int AiSettings::effortTimeoutSec(const QString &level)
{
    if (level == QLatin1String("max"))
        return 600;
    if (level == QLatin1String("xhigh"))
        return 300;
    return level == QLatin1String("high") ? 180 : 60;
}

bool AiSettings::isLoopback(const QUrl &url)
{
    const QString host = url.host().toLower();
    if (host == QLatin1String("localhost"))
        return true;
    const QHostAddress addr(host);
    return !addr.isNull() && addr.isLoopback();
}

bool AiSettings::sendsOffMachine() const
{
    if (provider == QLatin1String("anthropic"))
        return true;
    return !isLoopback(QUrl(endpoint));
}

bool AiSettings::isLocalOllama() const
{
    return provider == QLatin1String("ollama") && isLoopback(QUrl(endpoint));
}

bool AiSettings::operator==(const AiSettings &o) const
{
    return enabled == o.enabled && provider == o.provider && endpoint == o.endpoint && model == o.model
           && effort == o.effort && monthlyLimit == o.monthlyLimit
           && sendShowContext == o.sendShowContext && timeoutSec == o.timeoutSec
           && mcpEnabled == o.mcpEnabled && mcpChanges == o.mcpChanges;
}

/****************************************************************************
 * AiKeychain
 ****************************************************************************/

namespace
{
AiKeychain::Reader s_read;
AiKeychain::Writer s_write;
const char *const kService = "qlcconsole AI Assist";

#ifdef Q_OS_MACOS
CFStringRef cfString(const QString &s)
{
    return s.toCFString();
}

CFMutableDictionaryRef keyQuery(const QString &provider)
{
    CFMutableDictionaryRef q = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                         &kCFTypeDictionaryValueCallBacks);
    CFStringRef service = cfString(QString::fromLatin1(kService));
    CFStringRef account = cfString(provider);
    CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(q, kSecAttrService, service);
    CFDictionarySetValue(q, kSecAttrAccount, account);
    CFRelease(service);
    CFRelease(account);
    return q;
}
#endif
}

void AiKeychain::setBackend(const Reader &read, const Writer &write)
{
    s_read = read;
    s_write = write;
}

bool AiKeychain::canStore()
{
    if (s_write)
        return true;
#ifdef Q_OS_MACOS
    return true;
#else
    return false;
#endif
}

QString AiKeychain::read(const QString &provider)
{
    if (s_read)
        return s_read(provider);
#ifdef Q_OS_MACOS
    CFMutableDictionaryRef q = keyQuery(provider);
    CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne);
    // Never a Keychain prompt on the GUI thread: one hidden behind a modal
    // dialog froze the app. Where it would ask, this finds nothing.
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    CFDictionarySetValue(q, kSecUseAuthenticationUI, kSecUseAuthenticationUIFail);
    QT_WARNING_POP
    CFTypeRef data = nullptr;
    const OSStatus st = SecItemCopyMatching(q, &data);
    CFRelease(q);
    if (st == errSecSuccess && data != nullptr)
    {
        const QByteArray bytes(reinterpret_cast<const char *>(CFDataGetBytePtr(static_cast<CFDataRef>(data))),
                               CFDataGetLength(static_cast<CFDataRef>(data)));
        CFRelease(data);
        return QString::fromUtf8(bytes);
    }
#endif
    QString env = qEnvironmentVariable("QLC_AI_API_KEY");
    if (env.isEmpty() && provider == QLatin1String("anthropic"))
        env = qEnvironmentVariable("ANTHROPIC_API_KEY");
    if (env.isEmpty() && provider == QLatin1String("openai-compatible"))
        env = qEnvironmentVariable("OPENAI_API_KEY");
    return env;
}

bool AiKeychain::write(const QString &provider, const QString &key)
{
    if (s_write)
        return s_write(provider, key);
#ifdef Q_OS_MACOS
    CFMutableDictionaryRef q = keyQuery(provider);
    SecItemDelete(q);
    if (key.isEmpty())
    {
        CFRelease(q);
        return true;
    }
    const QByteArray bytes = key.toUtf8();
    CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(bytes.constData()), bytes.size());
    CFDictionarySetValue(q, kSecValueData, data);
    const OSStatus st = SecItemAdd(q, nullptr);
    CFRelease(data);
    CFRelease(q);
    return st == errSecSuccess;
#else
    Q_UNUSED(provider)
    Q_UNUSED(key)
    return false;
#endif
}
