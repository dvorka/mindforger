/*
 openrouter_config_dialog.cpp     MindForger thinking notebook

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
*/
#include "openrouter_config_dialog.h"

namespace m8r {

using namespace std;

OpenRouterConfigDialog::OpenRouterConfigDialog(
    QWidget* parent, WingmanLlmProviders type)
    : QDialog(parent),
      config(Configuration::getInstance()),
      gatewayName{type == WINGMAN_PROVIDER_XINDU ? tr("Xindu") : tr("OpenRouter")},
      configValid(false),
      editMode(false)
{
    providerConfig.providerType = type;
    const bool xindu = type == WINGMAN_PROVIDER_XINDU;
    QLabel* apiKeyLabel = new QLabel(tr("API Key:"), this);
    apiKeyEdit = new QLineEdit(this);
    apiKeyEdit->setEchoMode(QLineEdit::Password);
    apiKeyEdit->setPlaceholderText(xindu ? tr("Xindu API key") : tr("sk-or-..."));

    resetButton = new QPushButton(tr("Reset"), this);

    QHBoxLayout* apiKeyLayout = new QHBoxLayout();
    apiKeyLayout->addWidget(apiKeyEdit);
    apiKeyLayout->addWidget(resetButton);
    if(xindu) {
        auto* getKey = new QLabel(
            tr("<a href='https://xindu.xyz'>Get API key</a>"), this);
        getKey->setOpenExternalLinks(true);
        getKey->setTextInteractionFlags(Qt::TextBrowserInteraction);
        apiKeyLayout->addWidget(getKey);
    }

    useEnvVarCheckbox = new QCheckBox(
        tr("Use environment variable %1").arg(providerConfig.apiKeyVariable()),
        this);
    envVarInfoLabel = new QLabel(
        tr("You can set env var: %1")
        .arg(providerConfig.apiKeyVariable()), this);
    envVarInfoLabel->setFont(
        QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    envVarInfoLabel->setWordWrap(true);

    QLabel* modelLabel = new QLabel(tr("LLM Model:"), this);
    llmModelCombo = new QComboBox(this);
    llmModelCombo->setEditable(true);

    resetModels();

    QLabel* modelHelpLabel = new QLabel(
        xindu
        ? tr("Use Probe to list models available to your API key.")
        : tr("Enter any model ID from "
             "<a href='https://openrouter.ai/models'>openrouter.ai/models</a>"),
        this);
    modelHelpLabel->setOpenExternalLinks(true);
    modelHelpLabel->setFont(
        QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    modelHelpLabel->setWordWrap(true);

    // buttons
    probeButton = new QPushButton(tr("Probe"), this);
    addButton = new QPushButton(tr("Add"), this);
    addButton->setDefault(true);
    cancelButton = new QPushButton(tr("Cancel"), this);

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->addWidget(probeButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(addButton);

    // main layout
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(apiKeyLabel);
    mainLayout->addLayout(apiKeyLayout);
    mainLayout->addWidget(useEnvVarCheckbox);
    mainLayout->addWidget(envVarInfoLabel);
    mainLayout->addSpacing(10);
    mainLayout->addWidget(modelLabel);
    mainLayout->addWidget(llmModelCombo);
    mainLayout->addWidget(modelHelpLabel);
    mainLayout->addSpacing(20);
    mainLayout->addLayout(buttonLayout);

    setLayout(mainLayout);

    // signals
    QObject::connect(useEnvVarCheckbox, &QCheckBox::stateChanged, this, &OpenRouterConfigDialog::handleEnvVarCheckbox);
    QObject::connect(resetButton, &QPushButton::clicked, this, &OpenRouterConfigDialog::handleReset);
    QObject::connect(probeButton, &QPushButton::clicked, this, &OpenRouterConfigDialog::handleProbe);
    QObject::connect(addButton, &QPushButton::clicked, this, &OpenRouterConfigDialog::handleAdd);
    QObject::connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    connect(apiKeyEdit, &QLineEdit::textEdited, this, [this]() {
        configValid = false;
        if(providerConfig.providerType == WINGMAN_PROVIDER_XINDU) {
            resetModels();
        }
    });
    connect(llmModelCombo, &QComboBox::currentTextChanged, this, [this]() {
        configValid = false;
    });

    setWindowTitle(tr("Configure %1 Provider").arg(gatewayName));
    resize(fontMetrics().averageCharWidth()*60, sizeHint().height());
    setModal(true);
}

OpenRouterConfigDialog::~OpenRouterConfigDialog()
{
}

void OpenRouterConfigDialog::setEditProvider(const LlmProviderConfig& provider)
{
    editMode = true;
    providerConfig = provider;
    configValid = provider.isValid;

    setWindowTitle(tr("Edit %1 Provider").arg(gatewayName));
    addButton->setText(tr("Save"));
}

void OpenRouterConfigDialog::showEvent(QShowEvent* event)
{
    bool envVarExists = (std::getenv(providerConfig.apiKeyVariable()) != nullptr);
    bool showEnvVarOption = envVarExists || (editMode && providerConfig.useEnvVar);
    useEnvVarCheckbox->setEnabled(showEnvVarOption);
    useEnvVarCheckbox->setVisible(showEnvVarOption);
    envVarInfoLabel->setVisible(!showEnvVarOption);
    if(!showEnvVarOption) {
        useEnvVarCheckbox->setChecked(false);
        useEnvVarCheckbox->setToolTip(
            tr("Set %1 environment variable to enable this option.")
            .arg(providerConfig.apiKeyVariable()));
    } else {
        useEnvVarCheckbox->setToolTip(QString{});
    }

    if(editMode) {
        useEnvVarCheckbox->setChecked(providerConfig.useEnvVar);
        apiKeyEdit->setText(
            providerConfig.useEnvVar
            ? QString{}
            : QString::fromStdString(providerConfig.apiKey));
        llmModelCombo->setCurrentText(QString::fromStdString(providerConfig.llmModel));
        configValid = providerConfig.isValid;
    } else {
        apiKeyEdit->clear();
        configValid = false;
    }
    apiKeyEdit->setEnabled(!useEnvVarCheckbox->isChecked());

    QDialog::showEvent(event);
}

void OpenRouterConfigDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    // The hints can wrap when the user narrows the dialog.
    setMinimumHeight(layout()->totalHeightForWidth(event->size().width()));
}

void OpenRouterConfigDialog::handleEnvVarCheckbox(int state)
{
    configValid = false;
    resetModels();
    bool useEnv = (state == Qt::Checked);
    apiKeyEdit->setEnabled(!useEnv);
    if(useEnv) {
        apiKeyEdit->clear();
    }
}

void OpenRouterConfigDialog::resetModels()
{
    const auto current = llmModelCombo->currentText();
    llmModelCombo->clear();
    if(providerConfig.providerType == WINGMAN_PROVIDER_XINDU) {
        for(const auto& model : OpenRouterWingman::xinduModels()) {
            llmModelCombo->addItem(QString::fromStdString(model));
        }
    } else {
        llmModelCombo->addItem("openrouter/free");
        llmModelCombo->addItem("meta-llama/llama-3.3-70b-instruct:free");
        llmModelCombo->addItem("openai/gpt-oss-120b:free");
        llmModelCombo->addItem("nvidia/nemotron-3-nano-omni-30b-a3b-reasoning:free");
        llmModelCombo->addItem("openai/gpt-4");
        llmModelCombo->addItem("anthropic/claude-3-haiku");
        llmModelCombo->addItem("anthropic/claude-3-sonnet");
        llmModelCombo->addItem("google/gemini-pro");
    }
    if(!current.isEmpty()) {
        llmModelCombo->setCurrentText(current);
    }
}

void OpenRouterConfigDialog::handleReset()
{
    configValid = false;
    resetModels();
    useEnvVarCheckbox->setChecked(false);
    apiKeyEdit->clear();
    apiKeyEdit->setEnabled(true);
    llmModelCombo->setCurrentIndex(0);
}

void OpenRouterConfigDialog::handleProbe()
{
    LlmProviderConfig candidate{providerConfig};
    candidate.useEnvVar = useEnvVarCheckbox->isChecked();
    candidate.apiKey = apiKeyEdit->text().trimmed().toStdString();
    const auto key = candidate.effectiveApiKey();
    const auto model = llmModelCombo->currentText().trimmed();
    string errorMessage;

    configValid = false;
    if(!config.validateGatewayProviderInput(key, model.toStdString(), errorMessage)) {
        QMessageBox::critical(
            this, tr("Configuration Invalid"), QString::fromStdString(errorMessage));
        return;
    }

    OpenRouterWingman wingman(key, candidate.providerType);
    const auto& models = wingman.listModels();
    if(!wingman.didLastListModelsSucceed()) {
        QMessageBox::critical(
            this, tr("Configuration Invalid"),
            tr("Could not retrieve models from %1. Check your API key.")
            .arg(gatewayName));
        return;
    }

    if(candidate.providerType == WINGMAN_PROVIDER_XINDU) {
        llmModelCombo->clear();
        for(const auto& id : models) {
            llmModelCombo->addItem(QString::fromStdString(id));
        }
        const int index = llmModelCombo->findText(model);
        if(index >= 0) {
            llmModelCombo->setCurrentIndex(index);
        }
    }
    configValid = true;
    QMessageBox::information(
        this, tr("Configuration Valid"),
        tr("Retrieved the model list from %1.").arg(gatewayName));
}

void OpenRouterConfigDialog::handleAdd()
{
    bool useEnv = useEnvVarCheckbox->isChecked();
    string apiKey = useEnv ? string{} : apiKeyEdit->text().trimmed().toStdString();
    string model = llmModelCombo->currentText().trimmed().toStdString();

    if(!useEnv && apiKey.empty()) {
        QMessageBox::warning(
            this,
            tr("API Key Required"),
            tr("Please enter an API key or check the environment variable option."));
        return;
    }

    if(model.empty()) {
        QMessageBox::warning(
            this,
            tr("Model Required"),
            tr("Please select or enter a model name."));
        return;
    }

    if(!editMode) {
        auto now = chrono::system_clock::now();
        auto timestamp = chrono::duration_cast<chrono::seconds>(
            now.time_since_epoch()).count();
        providerConfig.id = Configuration::getWingmanLlmProviderAsString(
            providerConfig.providerType) + "-" + to_string(timestamp);
    }
    providerConfig.displayName = gatewayName.toStdString() + " " + model;
    providerConfig.apiKey = apiKey;  // empty when useEnvVar is true
    providerConfig.llmModel = model;
    providerConfig.isValid = configValid;
    providerConfig.useEnvVar = useEnv;

    accept();
}

}
