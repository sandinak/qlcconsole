/*
  Q Light Controller Plus - qlcconsole
  aisettingspage.h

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

#ifndef AISETTINGSPAGE_H
#define AISETTINGSPAGE_H

#include <QWidget>

#include "aisettings.h"
#include "aisetup.h"

class QPushButton;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;
class QLabel;

/** @addtogroup ai AI Assist
 * @{
 */

/**
 * Settings ▸ AI Assist (docs/design/AI_ASSIST.md section 5): the toggle,
 * provider, endpoint, model, API key (cloud providers; kept in the
 * keychain), what is sent, the timeout and Test connection -- with the
 * steps to set up what a test finds missing (AiSetup), and a plain
 * note whenever the show's context would leave this computer. One page of
 * Settings, which calls apply() as each thing on it is changed.
 */
class AiSettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit AiSettingsPage(QWidget *parent = nullptr);

    /** The settings as typed (not saved yet). */
    AiSettings settings() const;
    /** Save them (and the key, to the keychain); AI Assist rereads them. */
    void apply();
    /** Everything as it is before anyone sets it (off), on the page; a key
     *  in the keychain stays. */
    void restoreDefaults();

private slots:
    void slotProviderChanged();
    void updateMcpNote();
    /** The levels the model in the box takes; hidden when it has none. */
    void updateEffort();
    void followEffort();
    void slotTest();
    void updateState();

protected:
    void showEvent(QShowEvent *event) override;

private:
    /** What the last test found (Unknown: none since the settings it was
     *  about changed): the steps under the button. */
    void setSetup(AiSetup::State state, const QStringList &models = QStringList());
    /** A provider with a server on this computer, on, and the page up: is
     *  it there? Asked without a press of the button. */
    void testQuietly();

    /** What each switch turns on: hidden while it is off. */
    QWidget *m_assistBox;
    QWidget *m_mcpBox;
    QCheckBox *m_enabled;
    QComboBox *m_provider;
    QLineEdit *m_endpoint;
    QComboBox *m_model;
    QComboBox *m_effort;
    QLabel *m_effortLabel;
    QSpinBox *m_limit;
    QLabel *m_limitLabel;
    QLabel *m_usage;
    QLineEdit *m_key;
    QLabel *m_keyLabel;
    QComboBox *m_context;
    QSpinBox *m_timeout;
    QPushButton *m_test;
    QLabel *m_testResult;
    /** What to set up and how (AiSetup::steps()); hidden when nothing. */
    QLabel *m_setupSteps;
    AiSetup::State m_setup = AiSetup::Unknown;
    QStringList m_models;
    QLabel *m_cloudNote;
    /** The MCP server (P3). */
    QCheckBox *m_mcp;
    QCheckBox *m_mcpChanges;
    QLabel *m_mcpNote;
    /** The link of its text last copied ("copied" there until another). */
    QString m_mcpCopied;
    QString m_lastProvider;
    /** The level asked for, kept while a model without it is in the box. */
    QString m_effortWanted;
    /** The time limit the level in use brought (0: not worked out yet). */
    int m_effortSeconds = 0;
    bool m_keyEdited = false;
};

/** @} */

#endif
