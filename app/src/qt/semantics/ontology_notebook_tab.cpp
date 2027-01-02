/*
 ontology_notebook_tab.cpp              MindForger thinking notebook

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
#include "ontology_notebook_tab.h"

#include "../../lib/src/mind/semantics/cave_id.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

enum Column { COL_TERM, COL_PROBLEM, COL_REPAIR };

QString problemOf(const OntologyFinding& f)
{
    switch(f.problem) {
    case OntologyFinding::Problem::NO_SECTION:
        return QObject::tr("section is missing");
    case OntologyFinding::Problem::UNDEFINED:
        return f.similar.empty()
            ? QObject::tr("used, but not defined")
            : QObject::tr("used, but not defined - did you mean '%1'?")
                  .arg(QString::fromStdString(f.similar));
    case OntologyFinding::Problem::INCOMPLETE:
        return QObject::tr("the definition does not say which term it defines");
    case OntologyFinding::Problem::DUPLICATE_TERM:
        return f.used.isNote() && f.definition.isNote()
            ? QObject::tr("defined twice - %1 is used, %2 is ignored")
                  .arg(TermLook::path(f.used.note), TermLook::path(f.definition.note))
            : QObject::tr("defined more than once - this definition is ignored");
    case OntologyFinding::Problem::IGNORED_TAXONOMY:
        return QObject::tr("taxonomy outside of the Ontology Notebook - it is ignored");
    default:
        return QObject::tr(
            "defined outside of the Ontology Notebook - it works, no repair is needed");
    }
}

QString repairOf(const OntologyFinding& f)
{
    switch(f.problem) {
    case OntologyFinding::Problem::NO_SECTION:
        return QObject::tr("add the section Note");
    case OntologyFinding::Problem::UNDEFINED:
        return QObject::tr("add a definition Note");
    case OntologyFinding::Problem::DUPLICATE_TERM:
        return QObject::tr("delete or rename one of them");
    default: return QObject::tr("up to you");
    }
}

QString whereOf(const OntologyFinding& f)
{
    if(f.problem == OntologyFinding::Problem::DUPLICATE_TERM) {
        return QObject::tr(
                   "A term is known by its name only, so that both Notes define the "
                   "same one. If they mean the same, move what you need (description, "
                   "attributes, relationships) to the used Note and delete the other. "
                   "If not, rename the other one, and also its attribute "
                   "<code>class</code>, <code>key</code> or <code>verb</code> if it "
                   "has one.")
            + "<br/>" + TermLook::place(f.definition).toHtmlEscaped() + "<br/><i>"
            + QObject::tr("Double click opens the ignored one") + "</i>";
    }
    if(f.definition.isValid()) {
        return TermLook::place(f.definition).toHtmlEscaped() + "<br/><i>"
            + QObject::tr("Double click opens it") + "</i>";
    }
    return f.example.empty()
        ? QString{}
        : "<code>" + QString::fromStdString(f.example).toHtmlEscaped() + "</code>";
}

} // anonymous namespace

OntologyNotebookTab::OntologyNotebookTab(QWidget* parent)
    : OntologyTab(
          tr("Your terms are defined by Notes of the following Notebook:"),
          {tr("Term"), tr("Problem"), tr("Repair")},
          COL_PROBLEM,
          parent)
{
    notebookLabel = new QLabel{this};
    notebookLabel->setWordWrap(true);
    top->addWidget(notebookLabel);

    openButton = addButton(tr("&Open"), tr("Open the Ontology Notebook"));
    repairButton =
        addButton(tr("&Repair"), tr("Add the ticked Notes to the Ontology Notebook"));
    taxonomyButton = addButton(
        tr("New Ta&xonomy"),
        tr("Add the root of a tree of classes to the Ontology Notebook and open it"));
    thoughtsButton = addButton(
        tr("Add Thou&ghts"),
        tr("Add taxonomy Thought (goal, idea, question, fact, ...), or its missing "
           "classes, to the Ontology Notebook and open it"));
    createButton = addButton(
        tr("C&reate"),
        tr("Create a new Ontology Notebook with sections and taxonomy Thought (goal, "
           "idea, question, fact, ...)"));
    restoreButton = addButton(
        tr("Rest&ore"), tr("Copy the deleted Ontology Notebook from limbo back"));
    chooseButton = addButton(tr("C&hoose"),
        tr("Choose the Notebook which is the ontology - it gets tag '%1'")
            .arg(QString::fromStdString(Tag::KeyMindForgerOntology())));
    writeButton = addButton(
        tr("&Write CAVE"),
        tr("Write .cave files of all Notebooks for AI agents and other applications"));

    QObject::connect(openButton, &QPushButton::clicked, this, [this]() {
        emit signalNavigate(semantics->getOntology(), nullptr);
    });
    QObject::connect(
        createButton, &QPushButton::clicked, this, &OntologyNotebookTab::signalCreate);
    QObject::connect(
        chooseButton, &QPushButton::clicked, this, &OntologyNotebookTab::signalChoose);
    QObject::connect(
        taxonomyButton, &QPushButton::clicked,
        this, &OntologyNotebookTab::signalNewTaxonomy);
    QObject::connect(
        thoughtsButton, &QPushButton::clicked,
        this, &OntologyNotebookTab::signalAddThoughts);
    QObject::connect(
        restoreButton, &QPushButton::clicked, this,
        &OntologyNotebookTab::signalRestore);
    QObject::connect(
        writeButton, &QPushButton::clicked,
        this, &OntologyNotebookTab::signalWriteAllCave);
    QObject::connect(repairButton, &QPushButton::clicked, this, [this]() {
        emit signalRepair(tickedFindings());
    });
    QObject::connect(model, &QStandardItemModel::itemChanged, this, [this]() {
        refreshRepairButton();
    });
}

int OntologyNotebookTab::countToDo() const
{
    // w/o the Notebook there is one thing to do
    return semantics->getOntologyState() == OntologyState::AMBIGUOUS
            || semantics->getOntologyState() == OntologyState::DELETED
        ? 1
        : static_cast<int>(findings.size());
}

void OntologyNotebookTab::fill()
{
    findings = semantics->checkOntology();
    refreshNotebook();
    for(size_t i=0; i<findings.size(); i++) {
        const OntologyFinding& f = findings[i];
        const bool section = f.problem == OntologyFinding::Problem::NO_SECTION;
        QString name = f.term.name.empty()
            ? TermLook::kindName(f.term.kind)
            : QString::fromStdString(f.term.kind == TermKind::CLASS && !section
                ? CaveId::classId(f.term.name)
                : f.term.name);
        QStandardItem* term = new QStandardItem{section
            ? TermLook::kindIcon(ThingKind::NOTE) + " " + name
            : TermLook::kindIcon(f.term.kind) + " " + name};
        term->setToolTip(section ? tr("section") : TermLook::kindName(f.term.kind));
        if(f.isRepairable()) {
            term->setCheckable(true);
            // might be a typo > up to the user
            term->setCheckState(f.similar.empty() ? Qt::Checked : Qt::Unchecked);
        }
        addRow(
            static_cast<int>(i),
            {term, new QStandardItem{problemOf(f)}, new QStandardItem{repairOf(f)}},
            problemOf(f));
    }
    table->sortByColumn(COL_TERM, Qt::AscendingOrder);
}

void OntologyNotebookTab::refreshNotebook()
{
    OntologyState state = semantics->getOntologyState();
    Outline* o = semantics->getOntology();
    QString text{};
    if(o) {
        text = TermLook::kindIcon(ThingKind::NOTEBOOK) + " <b>"
            + QString::fromStdString(o->getName()).toHtmlEscaped() + "</b> · "
            + QFileInfo{QString::fromStdString(o->getKey())}.fileName().toHtmlEscaped();
    } else if(state == OntologyState::MISSING) {
        text =
            tr("There is no Ontology Notebook yet - it is created with the first new "
               "term, or right now by Create.");
    } else {
        text = "⚠ " + TermLook::ontologyProblem(*semantics) + ". "
            + tr("New terms are not defined until it is solved.");
    }
    notebookLabel->setText(text);
    notebookLabel->setToolTip(o ? QString::fromStdString(o->getKey()) : QString{});

    repairButton->setVisible(o);
    taxonomyButton->setVisible(semantics->canDefine());
    thoughtsButton->setVisible(o && semantics->canDefine());
    openButton->setVisible(o);
    createButton->setVisible(
        state == OntologyState::MISSING || state == OntologyState::DELETED);
    restoreButton->setVisible(state == OntologyState::DELETED);
    chooseButton->setVisible(state != OntologyState::UNAVAILABLE);
    chooseButton->setText(o ? tr("C&hange") : tr("C&hoose"));
}

vector<OntologyFinding> OntologyNotebookTab::tickedFindings() const
{
    vector<OntologyFinding> ticked{};
    // rows of the model have the same order as findings
    for(int i=0; i<model->rowCount(); i++) {
        if(model->item(i, COL_TERM)->checkState() == Qt::Checked)
            ticked.push_back(findings[static_cast<size_t>(i)]);
    }
    return ticked;
}

void OntologyNotebookTab::refreshRepairButton()
{
    const size_t ticked = tickedFindings().size();
    repairButton->setText(ticked ? tr("&Repair (%1)").arg(ticked) : tr("&Repair"));
    repairButton->setEnabled(ticked);
}

void OntologyNotebookTab::onSelection()
{
    const int i = selectedRow();
    if(i >= 0) {
        const OntologyFinding& f = findings[static_cast<size_t>(i)];
        details->setHtml(
            "<b>" + problemOf(f).toHtmlEscaped() + "</b><br/>" + tr("Repair:") + " "
            + repairOf(f) + "<br/>" + whereOf(f));
    } else {
        details->clear();
    }
    refreshRepairButton();
    setStatus(
        !semantics->getOntology() || !findings.empty()
            ? QString{}
            : tr("The Ontology is complete"));
}

void OntologyNotebookTab::onActivated(int i)
{
    const SemanticTarget& definition = findings[static_cast<size_t>(i)].definition;
    if(definition.isValid()) {
        emit signalNavigate(definition.outline, definition.note);
    }
}

}
