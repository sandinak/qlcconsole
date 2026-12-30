/*
  Q Light Controller Plus - qlcconsole
  aisettingspage.cpp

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

#include <QJsonDocument>
#include <QFormLayout>
#include <QJsonObject>
#include <QJsonArray>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QStyle>
#include <QLabel>

#include "aisettingspage.h"
#include "aiusage.h"
#include "mcpserver.h"
#include "aiassist.h"

AiSettingsPage::AiSettingsPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("aiSettingsPage");
    setProperty("helpTopic", QStringLiteral("ai-assist.md"));
    const AiSettings s = AiSettings::load();

    QVBoxLayout *v = new QVBoxLayout(this);
    // Two ways in, each on its own switch: what one needs isn't shown to who
    // uses the other.
    const auto text = [this, v](const QString &html) {
        QLabel *l = new QLabel(html, this);
        l->setWordWrap(true);
        v->addWidget(l);
        return l;
    };
    text(tr("There are two ways to use AI on the show. Use either, or both. Neither runs in Operate, and a change "
            "either one proposes waits for you to apply it."));
    text(QStringLiteral("<b>%1</b><br>%2")
             .arg(tr("Ask in qlcconsole"),
                  tr("Type a question on the Show Tree's or Build's command line. The model set here answers it there.")));

    m_enabled = new QCheckBox(tr("Turn on AI Assist"), this);
    m_enabled->setObjectName("aiEnabled");
    m_enabled->setChecked(s.enabled);
    v->addWidget(m_enabled);

    m_assistBox = new QWidget(this);
    m_assistBox->setObjectName("aiAssistBox");
    QVBoxLayout *a = new QVBoxLayout(m_assistBox);
    a->setContentsMargins(20, 0, 0, 0);
    v->addWidget(m_assistBox);
    QFormLayout *form = new QFormLayout();
    // A Mac's own form keeps each field at the width it was made with: too
    // narrow for a model's name.
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_provider = new QComboBox(this);
    m_provider->setObjectName("aiProvider");
    for (const QString &p : AiSettings::providers())
        m_provider->addItem(AiSettings::providerName(p), p);
    m_provider->setCurrentIndex(qMax(0, m_provider->findData(s.provider)));
    m_lastProvider = s.provider;
    form->addRow(tr("Provider"), m_provider);

    m_endpoint = new QLineEdit(s.endpoint, this);
    m_endpoint->setObjectName("aiEndpoint");
    form->addRow(tr("Endpoint"), m_endpoint);

    m_model = new QComboBox(this);
    m_model->setObjectName("aiModel");
    m_model->setEditable(true);
    m_model->setEditText(s.model);
    m_model->setToolTip(tr("Free text; Test connection lists the models the server has."));
    m_model->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_model->setMinimumContentsLength(28);
    form->addRow(tr("Model"), m_model);

    m_effort = new QComboBox(this);
    m_effort->setObjectName("aiEffort");
    m_effort->setToolTip(tr("How hard the model thinks before it answers. More is slower and uses more of what you "
                            "pay for."));
    m_effortLabel = new QLabel(tr("Effort"), this);
    form->addRow(m_effortLabel, m_effort);
    m_effortWanted = s.effort;

    m_key = new QLineEdit(this);
    m_key->setObjectName("aiKey");
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText(AiKeychain::canStore() ? tr("Kept in the keychain, never in the settings")
                                                     : tr("Set QLC_AI_API_KEY in the environment"));
    m_key->setEnabled(AiKeychain::canStore());
    connect(m_key, &QLineEdit::textEdited, this, [this]() { m_keyEdited = true; });
    m_keyLabel = new QLabel(tr("API key"), this);
    form->addRow(m_keyLabel, m_key);

    m_context = new QComboBox(this);
    m_context->setObjectName("aiContext");
    m_context->addItem(tr("A summary of the show (fixtures, groups, counts)"), QStringLiteral("summary"));
    m_context->addItem(tr("Nothing up front (only what a question asks for)"), QStringLiteral("none"));
    m_context->setCurrentIndex(qMax(0, m_context->findData(s.sendShowContext)));
    m_context->setToolTip(tr("Never the show file itself."));
    form->addRow(tr("Send with a question"), m_context);

    m_timeout = new QSpinBox(this);
    m_timeout->setObjectName("aiTimeout");
    m_timeout->setRange(5, 600);
    m_timeout->setSuffix(tr(" s"));
    m_timeout->setValue(s.timeoutSec);
    form->addRow(tr("Give up after"), m_timeout);

    m_limit = new QSpinBox(this);
    m_limit->setObjectName("aiMonthlyLimit");
    m_limit->setRange(0, 10000);
    m_limit->setPrefix(QStringLiteral("$"));
    m_limit->setSpecialValueText(tr("None"));
    m_limit->setValue(s.monthlyLimit);
    m_limit->setToolTip(tr("What this computer's questions may cost in a month, by the estimate below. It says when "
                           "that is nearly used up, then asks nothing more until you raise it."));
    m_limitLabel = new QLabel(tr("Monthly limit"), this);
    form->addRow(m_limitLabel, m_limit);
    a->addLayout(form);

    QHBoxLayout *testRow = new QHBoxLayout();
    m_test = new QPushButton(tr("Test connection"), this);
    m_test->setObjectName("aiTest");
    testRow->addWidget(m_test);
    m_testResult = new QLabel(this);
    m_testResult->setObjectName("aiTestResult");
    m_testResult->setWordWrap(true);
    testRow->addWidget(m_testResult, 1);
    a->addLayout(testRow);

    m_setupSteps = new QLabel(this);
    m_setupSteps->setObjectName("aiSetupSteps");
    m_setupSteps->setWordWrap(true);
    m_setupSteps->setTextInteractionFlags(Qt::TextBrowserInteraction | Qt::LinksAccessibleByKeyboard);
    m_setupSteps->hide();
    connect(m_setupSteps, &QLabel::linkActivated, this, [this](const QString &link) {
        if (AiSetup::followLink(link) && link.startsWith(QLatin1String("ai:copy:")))
            m_testResult->setText(tr("Copied: paste it in a terminal"));
    });
    a->addWidget(m_setupSteps);

    m_usage = new QLabel(this);
    m_usage->setObjectName("aiUsage");
    m_usage->setWordWrap(true);
    m_usage->setOpenExternalLinks(true);
    m_usage->setTextInteractionFlags(Qt::TextBrowserInteraction | Qt::LinksAccessibleByKeyboard);
    a->addWidget(m_usage);

    m_cloudNote = new QLabel(this);
    m_cloudNote->setObjectName("aiCloudNote");
    m_cloudNote->setWordWrap(true);
    m_cloudNote->setStyleSheet(QStringLiteral("QLabel { color: #b06000; }"));
    a->addWidget(m_cloudNote);

    // The MCP server (P3): AI tools outside qlcconsole, on this computer.
    v->addSpacing(16);
    text(QStringLiteral("<b>%1</b><br>%2")
             .arg(tr("Ask in Claude Code, Claude Desktop or another AI tool"),
                  tr("You type in that tool's own window, and its own model answers there. It needs no provider, "
                     "model or key here, and AI Assist can be off.")));
    m_mcp = new QCheckBox(tr("Let AI tools on this computer use the show (MCP server)"), this);
    m_mcp->setObjectName("aiMcp");
    m_mcp->setChecked(s.mcpEnabled);
    m_mcp->setToolTip(tr("Claude Code, Claude Desktop or a local agent can ask the console the same read-only "
                         "questions AI Assist asks. A local socket: no network port, this user only; closed in "
                         "Operate."));
    v->addWidget(m_mcp);
    m_mcpChanges = new QCheckBox(tr("…and propose changes (you apply them here, one undo step)"), this);
    m_mcpChanges->setObjectName("aiMcpChanges");
    m_mcpChanges->setChecked(s.mcpChanges);
    m_mcpChanges->setToolTip(tr("A change a tool asks for waits in the Show Tree's command line, like AI "
                                "Assist's own: nothing changes until you apply it."));
    m_mcpBox = new QWidget(this);
    m_mcpBox->setObjectName("aiMcpBox");
    QVBoxLayout *t = new QVBoxLayout(m_mcpBox);
    t->setContentsMargins(20, 0, 0, 0);
    v->addWidget(m_mcpBox);
    t->addWidget(m_mcpChanges);
    m_mcpNote = new QLabel(this);
    m_mcpNote->setObjectName("aiMcpNote");
    m_mcpNote->setWordWrap(true);
    m_mcpNote->setTextInteractionFlags(Qt::TextBrowserInteraction | Qt::LinksAccessibleByKeyboard);
    // Queued: it sets the text whose link was clicked.
    connect(m_mcpNote, &QLabel::linkActivated, this, [this](const QString &link) {
        if (AiSetup::followLink(link) && link.startsWith(QLatin1String("ai:copy:")))
            m_mcpCopied = link;
        updateMcpNote();
    }, Qt::QueuedConnection);
    t->addWidget(m_mcpNote);
    v->addStretch(1);
    connect(m_mcp, &QCheckBox::toggled, this, &AiSettingsPage::updateState);
    if (McpServer *mcp = McpServer::instance())
        connect(mcp, &McpServer::stateChanged, this, &AiSettingsPage::updateMcpNote);

    connect(m_enabled, &QCheckBox::toggled, this, &AiSettingsPage::updateState);
    // Queued: after Settings has saved the change.
    connect(m_enabled, &QCheckBox::toggled, this, &AiSettingsPage::testQuietly, Qt::QueuedConnection);
    connect(m_provider, &QComboBox::currentIndexChanged, this, &AiSettingsPage::slotProviderChanged);
    connect(m_endpoint, &QLineEdit::textChanged, this, &AiSettingsPage::updateState);
    connect(m_model, &QComboBox::currentTextChanged, this, &AiSettingsPage::updateEffort);
    connect(m_model, &QComboBox::currentTextChanged, this, &AiSettingsPage::followEffort);
    connect(m_effort, &QComboBox::currentIndexChanged, this, [this]() {
        m_effortWanted = m_effort->currentData().toString();
        followEffort();
    });
    connect(m_model, &QComboBox::activated, this, [this]() {
        // One the server has: the steps to pick one are done.
        if (m_setup == AiSetup::ModelMissing && m_models.contains(m_model->currentText()))
            setSetup(AiSetup::Ready, m_models);
    });
    connect(m_model, &QComboBox::activated, this, &AiSettingsPage::testQuietly, Qt::QueuedConnection);
    connect(m_test, &QPushButton::clicked, this, &AiSettingsPage::slotTest);
    connect(m_limit, &QSpinBox::valueChanged, this, &AiSettingsPage::updateState);
    if (AiAssist *ai = AiAssist::instance())
        connect(ai, &AiAssist::usageChanged, this, &AiSettingsPage::updateState);
    if (AiAssist *ai = AiAssist::instance())
        connect(ai, &AiAssist::connectionTested, this, [this](bool ok, const QStringList &models, const QString &msg,
                                                               AiSetup::State setup) {
            m_testResult->setText(msg);
            m_testResult->setStyleSheet(ok ? QString() : QStringLiteral("QLabel { color: red; }"));
            const QString keep = m_model->currentText();
            {
                // Filling the list picks nothing: the model stays the one
                // that was set (each pick is saved as it is made).
                const QSignalBlocker quiet(m_model);
                m_model->clear();
                m_model->addItems(models);
                // The list is as wide as its longest name, whatever the box is.
                QAbstractItemView *list = m_model->view();
                list->setMinimumWidth(list->sizeHintForColumn(0)
                                      + list->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, list) + 16);
                m_model->setCurrentIndex(m_model->findText(keep));
                m_model->setEditText(keep);
            }
            m_test->setEnabled(m_enabled->isChecked());
            updateEffort();                     // a new model's levels came with the list
            setSetup(setup, models);
        });
    updateEffort();
    updateState();
}

AiSettings AiSettingsPage::settings() const
{
    AiSettings s;
    s.enabled = m_enabled->isChecked();
    s.provider = m_provider->currentData().toString();
    s.endpoint = m_endpoint->text().trimmed();
    s.model = m_model->currentText().trimmed();
    s.effort = m_effortWanted;
    if (s.effortToSend().isEmpty())
        s.effort.clear();
    s.sendShowContext = m_context->currentData().toString();
    s.timeoutSec = m_timeout->value();
    s.monthlyLimit = m_limit->value();
    s.mcpEnabled = m_mcp->isChecked();
    s.mcpChanges = m_mcpChanges->isChecked();
    return s;
}

void AiSettingsPage::updateEffort()
{
    AiSettings s = settings();
    const QStringList levels = s.provider == QLatin1String("anthropic") ? AiSettings::effortLevels(s.model)
                                                                        : QStringList();
    const QString own = AiSettings::defaultEffort(s.model);
    const QSignalBlocker quiet(m_effort);
    m_effort->clear();
    if (!levels.isEmpty() && own.isEmpty())
        m_effort->addItem(tr("The model's own"), QString());
    for (const QString &l : levels)
        m_effort->addItem(l == own ? tr("%1 (the model's own)").arg(AiSettings::effortName(l))
                                   : AiSettings::effortName(l),
                          l == own ? QString() : l);
    m_effort->setCurrentIndex(qMax(0, m_effort->findData(s.effort == own ? QString() : s.effort)));
    m_effort->setVisible(!levels.isEmpty());
    m_effortLabel->setVisible(!levels.isEmpty());
    m_effortSeconds = m_effortSeconds == 0 ? AiSettings::effortTimeoutSec(s.effortInUse()) : m_effortSeconds;
}

void AiSettingsPage::followEffort()
{
    // More thinking takes longer: the time limit goes up with it, and back
    // down unless it was set by hand.
    const int now = AiSettings::effortTimeoutSec(settings().effortInUse());
    if (m_timeout->value() == m_effortSeconds || m_timeout->value() < now)
        m_timeout->setValue(now);
    m_effortSeconds = now;
}

void AiSettingsPage::slotProviderChanged()
{
    const QString p = m_provider->currentData().toString();
    // Each has its own endpoint and model: the old one's are kept for when
    // it is picked again, never carried to the new one.
    AiSettings::remember(m_lastProvider, m_endpoint->text().trimmed(), m_model->currentText().trimmed());
    m_endpoint->setText(AiSettings::endpointFor(p));
    {
        const QSignalBlocker quiet(m_model);
        m_model->clear();
        m_model->setEditText(AiSettings::modelFor(p));
    }
    m_lastProvider = p;
    updateEffort();
    followEffort();
    m_key->clear();
    m_keyEdited = false;
    m_testResult->clear();
    // Claude without a key: the steps to one, before anything is pressed.
    setSetup(p == QLatin1String("anthropic") && AiKeychain::read(p).isEmpty() ? AiSetup::NoKey : AiSetup::Unknown);
    updateState();
    testQuietly();
}

void AiSettingsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_enabled->isChecked() && m_provider->currentData().toString() == QLatin1String("anthropic")
        && m_key->text().isEmpty() && AiKeychain::read(QStringLiteral("anthropic")).isEmpty())
        setSetup(AiSetup::NoKey);
    testQuietly();
}

void AiSettingsPage::testQuietly()
{
    const AiSettings s = settings();
    if (isVisible() && s.enabled && m_test->isEnabled() && !s.sendsOffMachine())
        slotTest();
}

void AiSettingsPage::setSetup(AiSetup::State state, const QStringList &models)
{
    m_setup = state;
    m_models = models;
    const QString steps = m_enabled->isChecked() ? AiSetup::steps(state, settings(), models, true) : QString();
    m_setupSteps->setText(steps);
    m_setupSteps->setVisible(!steps.isEmpty());
}

void AiSettingsPage::updateState()
{
    const AiSettings s = settings();
    const bool cloudKey = s.provider != QLatin1String("ollama");
    m_key->setVisible(cloudKey);
    m_keyLabel->setVisible(cloudKey);
    const bool counted = AiUsage::isCounted(s);
    m_limit->setVisible(counted);
    m_limitLabel->setVisible(counted);
    m_usage->setVisible(counted);
    m_usage->setText(counted ? AiUsage::summary(s) : QString());
    for (QWidget *w : { static_cast<QWidget *>(m_provider), static_cast<QWidget *>(m_endpoint),
                        static_cast<QWidget *>(m_model), static_cast<QWidget *>(m_context),
                        static_cast<QWidget *>(m_timeout) })
        w->setEnabled(s.enabled);
    m_test->setEnabled(s.enabled);
    m_test->setToolTip(s.enabled ? tr("Ask the server which models it has.")
                                 : tr("Turn AI Assist on first: off, nothing is sent."));
    m_setupSteps->setVisible(s.enabled && !m_setupSteps->text().isEmpty());
    if (s.provider == QLatin1String("anthropic"))
        m_cloudNote->setText(tr("Claude runs at Anthropic (%1): your questions and what the console answers them "
                                "with (fixture names, addresses, cues) leave this computer. Use is billed to your "
                                "API account.").arg(QUrl(s.endpoint).host()));
    else if (s.sendsOffMachine())
        m_cloudNote->setText(tr("The model runs on another computer (%1): your questions and what the console "
                                "answers them with (fixture names, addresses, cues) leave this one.")
                                 .arg(QUrl(s.endpoint).host()));
    else
        m_cloudNote->setText(tr("The model runs on this computer: nothing leaves it."));
    m_mcpChanges->setEnabled(s.mcpEnabled);
    m_assistBox->setVisible(s.enabled);
    m_mcpBox->setVisible(s.mcpEnabled);
    updateMcpNote();
}

void AiSettingsPage::updateMcpNote()
{
    const AiSettings s = settings();
    if (!s.mcpEnabled)
    {
        m_mcpNote->setText(tr("Off: no AI tool outside qlcconsole can reach the show."));
        return;
    }
    // Each thing under its own head: is it on, how each tool is set up, where
    // the questions go.
    const auto copyable = [this](const QString &cmd) {
        const QString html = AiSetup::command(cmd);
        return !m_mcpCopied.isEmpty() && html.contains(m_mcpCopied.toHtmlEscaped()) ? AiSetup::command(cmd, true) : html;
    };
    const auto head = [](const QString &text) { return QStringLiteral("<p><b>%1</b></p>").arg(text); };
    const QString client = McpServer::clientCommand();
    const QJsonObject entry { { QStringLiteral("command"), McpServer::clientPath() },
                              { QStringLiteral("args"), QJsonArray { QStringLiteral("--mcp") } } };
    const QJsonObject config { { QStringLiteral("mcpServers"),
                                 QJsonObject { { QStringLiteral("qlcconsole"), entry } } } };

    QString text;
    if (const McpServer *mcp = McpServer::instance())
        text = head(mcp->statusText().toHtmlEscaped());
    text += QStringLiteral("<p>%1</p>").arg(tr("Set the tool up once. It works on the show that is open here."));
    text += head(tr("Claude Code"));
    text += QStringLiteral("<ol><li>%1</li><li>%2</li></ol>")
                .arg(tr("Type this in a terminal: %1")
                         .arg(copyable(QStringLiteral("claude mcp add --scope user qlcconsole -- ") + client)),
                     tr("Start Claude Code and ask, for example, <i>list the fixtures in qlcconsole</i>."));
    text += head(tr("Claude Desktop"));
    text += QStringLiteral("<ol><li>%1</li><li>%2</li><li>%3</li></ol>")
                .arg(tr("In the menu bar: <b>Claude ▸ Settings…</b>, then <b>Developer ▸ Edit Config</b>."),
                     tr("Put this in the file it shows, or only the <i>qlcconsole</i> part if other servers are "
                        "already listed there: %1")
                         .arg(copyable(QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Compact)))),
                     tr("Save it, quit Claude, open it again and ask."));
    text += head(tr("Another tool"));
    text += QStringLiteral("<p>%1</p>").arg(tr("Give it this command as a local (stdio) MCP server: %1").arg(copyable(client)));
    text += head(tr("What leaves this computer"));
    text += QStringLiteral("<p>%1</p>")
                .arg(tr("Your questions, and what the console answers them with (fixture names, addresses, cues), go to "
                        "the tool's own model. Claude Code and Claude Desktop send them to Anthropic and use your "
                        "Claude plan."));
    m_mcpNote->setText(text);
}

void AiSettingsPage::slotTest()
{
    AiAssist *ai = AiAssist::instance();
    const AiSettings s = settings();
    QString key = m_key->text();
    if (key.isEmpty() && s.provider != QLatin1String("ollama"))
        key = AiKeychain::read(s.provider);
    if (s.provider == QLatin1String("anthropic") && key.isEmpty())
    {
        setSetup(AiSetup::NoKey);
        m_testResult->setText(QString());
        return;
    }
    if (ai == nullptr || !ai->testConnection(s, key))
    {
        m_testResult->setText(tr("Can't test now (off, or in Operate)."));
        return;
    }
    m_test->setEnabled(false);
    m_testResult->setStyleSheet(QString());
    m_testResult->setText(tr("Asking %1…").arg(s.endpoint));
}

void AiSettingsPage::apply()
{
    const AiSettings s = settings();
    s.save();
    if (m_keyEdited && s.provider != QLatin1String("ollama"))
        AiKeychain::write(s.provider, m_key->text());
    m_keyEdited = false;
    if (AiAssist *ai = AiAssist::instance())
        ai->settingsChanged();
    updateMcpNote();
}

void AiSettingsPage::restoreDefaults()
{
    const AiSettings s;
    m_mcpChanges->setChecked(s.mcpChanges);
    m_mcp->setChecked(s.mcpEnabled);
    m_provider->setCurrentIndex(qMax(0, m_provider->findData(s.provider)));
    for (const QString &p : AiSettings::providers())
        AiSettings::remember(p, QString(), QString());
    m_endpoint->setText(s.endpoint);
    m_model->setEditText(s.model);
    m_context->setCurrentIndex(qMax(0, m_context->findData(s.sendShowContext)));
    m_effortWanted = s.effort;
    updateEffort();
    m_timeout->setValue(s.timeoutSec);
    m_limit->setValue(s.monthlyLimit);
    m_enabled->setChecked(s.enabled);
    apply();
}
