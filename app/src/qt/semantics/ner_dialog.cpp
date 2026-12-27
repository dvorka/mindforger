/*
 ner_dialog.cpp     MindForger thinking notebook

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
#include "ner_dialog.h"

#include <set>

#include "../../lib/src/mind/semantics/cave_id.h"
#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

constexpr int COL_CLASS = 0;
constexpr int COL_SCOPE = 1;
constexpr int COL_HINT = 2;
constexpr int PROMPT_LINES = 3;

} // anonymous namespace

NerDialog::NerDialog(
    Semantics& semantics, const QString& where, const QString& wingman, QWidget* parent)
    : QDialog(parent),
      semantics(semantics),
      wingmanAvailable{!wingman.isEmpty()}
{
    setWindowTitle(tr("NER"));

    QLabel* help = new QLabel{
        tr("NER (named entity recognition) finds names of things in the text, e.g. "
           "people or cities. Choose classes of the things, you will approve what is "
           "found before anything is saved."),
        this};
    help->setWordWrap(true);
    help->setEnabled(false);
    // names are long and they are not HTML
    QLabel* whereLabel = new QLabel{tr("Find in %1:").arg(where), this};
    whereLabel->setTextFormat(Qt::PlainText);
    whereLabel->setWordWrap(true);

    table = new QTableWidget{0, 3, this};
    table->setHorizontalHeaderLabels(
        {tr("Class"), tr("Same name is"), tr("What NER looks for")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setSectionResizeMode(
        COL_CLASS, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(
        COL_SCOPE, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(COL_HINT, QHeaderView::Stretch);
    emptyLabel = new QLabel{
        tr("There are no classes yet - a class says what to look for. Add the common "
           "ones, or define your own by relationship IS in any Note."),
        this};
    emptyLabel->setWordWrap(true);

    promptLabel = new QLabel{this};
    promptEdit = new QPlainTextEdit{this};
    promptEdit->setTabChangesFocus(true);
    promptEdit->setPlaceholderText(
        tr("What it is, what to include and what to leave out, e.g.: Companies we buy "
           "from. Not customers or product names."));
    promptEdit->setFixedHeight(
        fontMetrics().lineSpacing() * PROMPT_LINES + 2 * promptEdit->frameWidth() + 12);
    promptLabel->setBuddy(promptEdit);
    scopeLabel = new QLabel{tr("Things of the &same name are:"), this};
    scopeCombo = new QComboBox{this};
    scopeCombo->addItem(
        tr("one thing in all Notebooks - e.g. a person or city"), false);
    scopeCombo->addItem(
        tr("different things in different Notebooks - e.g. an action of a project"),
        true);
    scopeCombo->setToolTip(
        tr("Petr is the same person everywhere, but every project might have its own "
           "action Ingest data. Things you already have are not changed."));
    scopeLabel->setBuddy(scopeCombo);
    QHBoxLayout* scope = new QHBoxLayout{};
    scope->addWidget(scopeLabel);
    scope->addWidget(scopeCombo, 1);
    savedToLabel = new QLabel{this};
    savedToLabel->setWordWrap(true);
    openButton = new QPushButton{tr("&Open Note"), this};
    openButton->setToolTip(
        tr("Save the changes and open the Note which defines the class"));
    openButton->setAutoDefault(false);
    QHBoxLayout* savedTo = new QHBoxLayout{};
    savedTo->addWidget(savedToLabel, 1);
    savedTo->addWidget(openButton);

    wingmanCheck = new QCheckBox{
        wingmanAvailable ? tr("Find &new names by Wingman: %1").arg(wingman)
                         : tr("Find &new names by Wingman (it is not configured)"),
        this};
    wingmanCheck->setToolTip(
        tr("Names and aliases of things you already have are found without it"));
    wingmanCheck->setChecked(wingmanAvailable);
    wingmanCheck->setEnabled(wingmanAvailable);

    addButton = new QPushButton{tr("&Add Common Classes"), this};
    QStringList common{};
    for(const string& c:Semantics::commonNerClasses())
        common << QString::fromStdString(c);
    addButton->setToolTip(
        tr("Add classes with ready-made prompts to the Ontology: %1. What you wrote is "
           "not changed.").arg(common.join(", ")));
    addButton->setAutoDefault(false);
    findButton = new QPushButton{tr("&Find"), this};
    findButton->setDefault(true);
    QPushButton* cancelButton = new QPushButton{tr("Cancel"), this};
    cancelButton->setAutoDefault(false);
    QHBoxLayout* buttons = new QHBoxLayout{};
    buttons->addWidget(addButton);
    buttons->addStretch();
    buttons->addWidget(findButton);
    buttons->addWidget(cancelButton);

    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(help);
    layout->addWidget(whereLabel);
    layout->addWidget(table, 1);
    layout->addWidget(emptyLabel);
    layout->addWidget(promptLabel);
    layout->addWidget(promptEdit);
    layout->addLayout(scope);
    layout->addLayout(savedTo);
    layout->addWidget(wingmanCheck);
    layout->addLayout(buttons);
    setLayout(layout);

    QObject::connect(
        table, &QTableWidget::currentCellChanged, this,
        [this](int row, int, int previousRow, int) {
            if(row != previousRow) showPrompt();
        });
    QObject::connect(
        table, &QTableWidget::itemChanged, this, [this]() { updateButtons(); });
    QObject::connect(promptEdit, &QPlainTextEdit::textChanged, this, [this]() {
        const string clazz = getCurrentClass();
        if(clazz.empty()) return;
        // the attribute has one line
        changedPrompts[clazz] = promptEdit->toPlainText().simplified().toStdString();
        showHint(table->currentRow());
    });
    QObject::connect(
        scopeCombo, QOverload<int>::of(&QComboBox::activated), this, [this]() {
            const string clazz = getCurrentClass();
            if(clazz.empty()) return;
            changedScopes[clazz] = scopeCombo->currentData().toBool();
            showHint(table->currentRow());
        });
    QObject::connect(openButton, &QPushButton::clicked, this, [this]() {
        emit signalOpenDefinition(getCurrentClass());
    });
    QObject::connect(
        addButton, &QPushButton::clicked, this, &NerDialog::signalAddCommonClasses);
    QObject::connect(findButton, &QPushButton::clicked, this, &QDialog::accept);
    QObject::connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    refresh();
    resize(fontMetrics().averageCharWidth()*100, fontMetrics().lineSpacing()*32);
}

void NerDialog::refresh()
{
    const string current = getCurrentClass();
    set<string> known{};
    set<string> checked{};
    for(int row=0; row<table->rowCount(); row++) {
        known.insert(
            table->item(row, COL_CLASS)->data(Qt::UserRole).toString().toStdString());
    }
    for(const string& c:getClasses()) checked.insert(c);

    table->blockSignals(true);
    table->setRowCount(0);
    vector<const ClassTerm*> classes{};
    for(const auto& c:semantics.getVocabulary().getClasses()) {
        if(!SemanticVocabulary::isSystemName(c.first)) classes.push_back(&c.second);
    }
    // classes made for NER first
    stable_partition(classes.begin(), classes.end(), [](const ClassTerm* c) {
        return !c->nerPrompt.empty();
    });
    for(const ClassTerm* c:classes) {
        const int row = table->rowCount();
        table->insertRow(row);
        QTableWidgetItem* item =
            new QTableWidgetItem{TermLook::term(TermKind::CLASS, c)};
        item->setData(Qt::UserRole, QString::fromStdString(c->name));
        item->setToolTip(TermLook::tooltip(c, CaveId::classId(c->name)));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const bool check =
            known.count(c->name) ? checked.count(c->name) : !c->nerPrompt.empty();
        item->setCheckState(check ? Qt::Checked : Qt::Unchecked);
        table->setItem(row, COL_CLASS, item);
        table->setItem(row, COL_SCOPE, new QTableWidgetItem{});
        table->setItem(row, COL_HINT, new QTableWidgetItem{});
        showHint(row);
    }
    table->blockSignals(false);
    table->setVisible(!classes.empty());
    emptyLabel->setVisible(classes.empty());

    bool isCommonMissing{false};
    for(const string& name:Semantics::commonNerClasses()) {
        const ClassTerm* c = semantics.getVocabulary().getClass(name);
        isCommonMissing |= (!c || c->nerPrompt.empty())
            && semantics.canSetNer(name);
    }
    addButton->setEnabled(isCommonMissing);
    selectClass(current);
    updateButtons();
}

void NerDialog::selectClass(const string& clazz)
{
    int row{0};
    for(int i=0; i<table->rowCount(); i++) {
        if(table->item(i, COL_CLASS)->data(Qt::UserRole).toString().toStdString()
           == clazz)
        {
            row = i;
        }
    }
    if(table->rowCount()) table->setCurrentCell(row, COL_CLASS);
    showPrompt();
}

string NerDialog::getCurrentClass() const
{
    const QTableWidgetItem* item = table->item(table->currentRow(), COL_CLASS);
    return item ? item->data(Qt::UserRole).toString().toStdString() : string{};
}

vector<string> NerDialog::getClasses() const
{
    vector<string> classes{};
    for(int row=0; row<table->rowCount(); row++) {
        const QTableWidgetItem* item = table->item(row, COL_CLASS);
        if(item->checkState() == Qt::Checked)
            classes.push_back(item->data(Qt::UserRole).toString().toStdString());
    }
    return classes;
}

string NerDialog::getPrompt(const string& clazz) const
{
    auto changed = changedPrompts.find(clazz);
    if(changed != changedPrompts.end()) {
        return changed->second;
    }
    const ClassTerm* c = semantics.getVocabulary().getClass(clazz);
    return c ? c->nerPrompt : string{};
}

bool NerDialog::isPerNotebook(const string& clazz) const
{
    auto changed = changedScopes.find(clazz);
    return changed == changedScopes.end()
        ? semantics.getVocabulary().isPerNotebook(clazz) : changed->second;
}

void NerDialog::showHint(int row)
{
    const string clazz =
        table->item(row, COL_CLASS)->data(Qt::UserRole).toString().toStdString();
    const QString prompt = QString::fromStdString(getPrompt(clazz));
    const QString description = QString::fromStdString(
        semantics.getVocabulary().getClass(clazz)->description);
    const QString hint = !prompt.isEmpty()
        ? prompt
        : !description.isEmpty()
        ? tr("%1 (from description)").arg(description)
        : "⚠ " + tr("NER does not know what to look for, only the name of the class");
    table->item(row, COL_SCOPE)->setText(
        isPerNotebook(clazz) ? tr("per Notebook") : tr("one thing"));
    table->item(row, COL_HINT)->setText(hint);
    table->item(row, COL_HINT)->setToolTip(hint.toHtmlEscaped());
}

void NerDialog::showPrompt()
{
    const string clazz = getCurrentClass();
    const bool isClass = !clazz.empty();
    for(QWidget* w:initializer_list<QWidget*>{
            promptLabel, promptEdit, scopeLabel, scopeCombo, savedToLabel, openButton})
    {
        w->setVisible(isClass);
    }
    if(!isClass) {
        return;
    }
    promptLabel->setText(
        tr("NER &prompt of %1:")
            .arg(QString::fromStdString(clazz).toHtmlEscaped().replace("&", "&&")));
    promptEdit->blockSignals(true);
    promptEdit->setPlainText(QString::fromStdString(getPrompt(clazz)));
    promptEdit->blockSignals(false);
    const bool canChange = semantics.canSetNer(clazz);
    promptEdit->setReadOnly(!canChange);
    promptEdit->setEnabled(canChange);
    scopeCombo->setCurrentIndex(scopeCombo->findData(isPerNotebook(clazz)));
    scopeCombo->setEnabled(canChange);

    const Note* definition = semantics.getVocabulary().getClass(clazz)->definition;
    const QString problem = TermLook::ontologyProblem(semantics);
    savedToLabel->setText(
        !canChange
            ? tr("It can't be changed: %1")
                  .arg(problem.isEmpty() || definition
                           ? tr("the file with the definition of the class is "
                                "read-only")
                           : problem)
        : definition
            ? tr("Saved as attributes %1 and %2 of Note '%3' in Notebook '%4'")
                  .arg(
                      SemanticVocabulary::KEY_NER_PROMPT,
                      SemanticVocabulary::KEY_NER_SCOPE,
                      QString::fromStdString(definition->getName()).toHtmlEscaped(),
                      QString::fromStdString(
                          const_cast<Note*>(definition)->getOutline()->getName())
                          .toHtmlEscaped())
            : tr("Saved as attributes %1 and %2 of a new Note in the Ontology")
                  .arg(
                      SemanticVocabulary::KEY_NER_PROMPT,
                      SemanticVocabulary::KEY_NER_SCOPE));
    openButton->setEnabled(definition);
}

void NerDialog::updateButtons()
{
    findButton->setEnabled(!getClasses().empty());
}

}
