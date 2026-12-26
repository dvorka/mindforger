/*
 ontology_references_tab.cpp              MindForger thinking notebook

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
#include "ontology_references_tab.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

using Problem = ReferenceFinding::Problem;

enum Column { COL_THING, COL_PROBLEM, COL_NOTEBOOK };

constexpr int MAX_CLAIMS = 20;
constexpr int MAX_PREVIEW = 200;

QString toHtml(const string& s)
{
    return QString::fromStdString(s).toHtmlEscaped();
}

QString problemOf(const ReferenceFinding& f)
{
    switch(f.problem) {
    case Problem::SHARED_ID: return QObject::tr("more things have this ID");
    case Problem::DETACHED: return QObject::tr("claims lost their Note");
    case Problem::SAME_NAME: return QObject::tr("is the new one the same thing?");
    case Problem::MISSING: return QObject::tr("there is no such Note");
    default: return QObject::tr("claims lost their Notebook");
    }
}

QString questionOf(const ReferenceFinding& f)
{
    switch(f.problem) {
    case Problem::SHARED_ID:
        return QObject::tr(
            "The files were probably copied outside of MindForger. Which one keeps the "
            "IDs and all references to them? The others get new IDs, no claim is "
            "lost.");
    case Problem::DETACHED:
        return QObject::tr(
            "MindForger can't tell which Note these claims belong to: its id was lost "
            "and the name is missing or it is not unique.");
    case Problem::SAME_NAME:
        return QObject::tr(
            "Claims use this ID, but nothing has it. There is a new Notebook or Note "
            "with the same name - do the claims mean it?");
    case Problem::MISSING:
        return QObject::tr(
            "Claims use the ID of a Note which does not exist. Which Note do they "
            "mean?");
    default:
        return QObject::tr(
            "Its Markdown file is gone - it was probably renamed outside of "
            "MindForger. Which Notebook do the claims belong to?");
    }
}

QString nameOf(const ReferenceFinding& f)
{
    if(f.problem == Problem::LOST_FILE) {
        return QFileInfo{QString::fromStdString(f.id)}.fileName();
    }
    return f.name.empty()
        ? QString::fromStdString(f.id)
        : QString::fromStdString(f.name) + " · " + QString::fromStdString(f.id);
}

} // anonymous namespace

OntologyReferencesTab::OntologyReferencesTab(QWidget* parent)
    : OntologyTab(
          TermLook::claimDefinition() + " "
              + tr("If a Notebook or Note was renamed, copied or deleted and it is not "
                   "certain which one a claim means, MindForger does not guess - the "
                   "claim waits here for your decision. Nothing is lost meanwhile."),
          {tr("What"), tr("Problem"), tr("Notebook")},
          COL_PROBLEM,
          parent)
{
    decisionCombo = new QComboBox{this};
    // names are long - they must not widen the dialog
    decisionCombo->setSizeAdjustPolicy(
        QComboBox::AdjustToMinimumContentsLengthWithIcon);
    decisionCombo->setMinimumContentsLength(30);
    QLabel* decisionLabel = new QLabel{tr("&Decision:"), this};
    decisionLabel->setBuddy(decisionCombo);
    QHBoxLayout* decision = new QHBoxLayout{};
    decision->addWidget(decisionLabel);
    decision->addWidget(decisionCombo, 1);
    bottom->addLayout(decision);

    applyButton = addButton(tr("&Apply"), tr("Apply the decision to the selected row"));
    openButton = addButton(
        tr("&Open"),
        tr("Open the chosen Note or Notebook, or the one with the claims"));

    QObject::connect(
        decisionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
        [this]() { showDetails(); });
    QObject::connect(applyButton, &QPushButton::clicked, this, [this]() {
        const Choice* c = chosen();
        if(c)
            emit signalResolve(
                findings[static_cast<size_t>(selectedRow())], c->decision, c->target);
    });
    QObject::connect(openButton, &QPushButton::clicked, this, [this]() {
        onActivated(selectedRow());
    });
}

void OntologyReferencesTab::fill()
{
    findings = semantics->checkReferences();
    for(size_t i=0; i<findings.size(); i++) {
        const ReferenceFinding& f = findings[i];
        QStringList notebooks{};
        for(Outline* o:f.outlines) notebooks << QString::fromStdString(o->getName());
        notebooks.removeDuplicates();
        addRow(static_cast<int>(i), {
            new QStandardItem{nameOf(f)},
            new QStandardItem{problemOf(f)},
            new QStandardItem{notebooks.join(", ")}}, questionOf(f));
    }
    table->sortByColumn(COL_THING, Qt::AscendingOrder);
}

vector<OntologyReferencesTab::Choice> OntologyReferencesTab::choicesOf(
    const ReferenceFinding& f)
{
    vector<Choice> choices{};
    QString assign = f.problem == Problem::SHARED_ID ? tr("The IDs belong to: %1")
        : f.problem == Problem::SAME_NAME            ? tr("Yes, the claims mean: %1")
        : f.problem == Problem::MISSING              ? tr("The claims mean: %1")
                                                     : tr("The claims belong to: %1");
    // copied Notebook has the same name, only its file tells which one it is
    const bool copiedNotebooks =
        f.problem == Problem::SHARED_ID && f.outlines.size() == f.candidates.size();
    for(const SemanticTarget& t:f.candidates) {
        choices.push_back(
            Choice{
                assign.arg(
                    TermLook::place(
                        copiedNotebooks ? SemanticTarget::of(t.outline) : t)),
                ReferenceDecision::ASSIGN, t});
    }
    if(f.problem == Problem::SAME_NAME) {
        for(const SemanticTarget& t:f.candidates) {
            choices.push_back(
                Choice{
                    tr("No, it is another thing: %1").arg(TermLook::place(t)),
                    ReferenceDecision::SEPARATE, t});
        }
    }
    if(f.problem == Problem::LOST_FILE) {
        choices.push_back(
            Choice{
                tr("Move the file to limbo"), ReferenceDecision::REMOVE,
                SemanticTarget{}});
    } else if(f.problem != Problem::SHARED_ID) {
        choices.push_back(
            Choice{
                tr("Remove the claims"), ReferenceDecision::REMOVE, SemanticTarget{}});
    }
    return choices;
}

const OntologyReferencesTab::Choice* OntologyReferencesTab::chosen() const
{
    const int i = decisionCombo->currentIndex() - 1;
    return i < 0 ? nullptr : &choices[static_cast<size_t>(i)];
}

void OntologyReferencesTab::onSelection()
{
    const int i = selectedRow();
    decisionCombo->blockSignals(true);
    decisionCombo->clear();
    choices = i < 0 ? vector<Choice>{} : choicesOf(findings[static_cast<size_t>(i)]);
    if(i >= 0) {
        decisionCombo->addItem(tr("Decide later"));
    }
    for(const Choice& c:choices) decisionCombo->addItem(c.title);
    decisionCombo->blockSignals(false);
    decisionCombo->setEnabled(i >= 0);
    showDetails();
    setStatus(
        findings.empty() ? tr("Every claim has its Note or Notebook") : QString{});
}

void OntologyReferencesTab::showDetails()
{
    const int i = selectedRow();
    const Choice* c = chosen();
    applyButton->setEnabled(c);
    openButton->setEnabled(
        i >= 0
        && ((c && c->target.isValid())
            || !findings[static_cast<size_t>(i)].outlines.empty()));
    if(i < 0) {
        details->setHtml(
            tr("Nothing waits for your decision. A row is added here when, for "
               "example, you delete a Note which other Notes refer to, or when you "
               "rename or copy files outside of MindForger."));
        return;
    }
    const ReferenceFinding& f = findings[static_cast<size_t>(i)];
    QString html = questionOf(f);
    // text of the Note tells Notes w/ the same name apart
    if(c && c->target.isNote()) {
        QString text = QString::fromStdString(c->target.note->getDescriptionAsString())
                           .simplified();
        if(!text.isEmpty()) {
            html += "<br/><b>" + tr("Text of the Note:") + "</b> "
                + (text.size() > MAX_PREVIEW ? text.left(MAX_PREVIEW) + "..." : text)
                      .toHtmlEscaped();
        }
    }
    html += "<br/><b>" + (f.problem == Problem::SHARED_ID ? tr("IDs:") : tr("Claims:"))
        + "</b>";
    for(size_t k = 0; k < f.claims.size() && k < MAX_CLAIMS; k++)
        html += "<br/><code>" + toHtml(f.claims[k]) + "</code>";
    if(f.claims.size() > MAX_CLAIMS)
        html += "<br/>" + tr("... and %1 more").arg(f.claims.size() - MAX_CLAIMS);
    details->setHtml(html);
}

void OntologyReferencesTab::onActivated(int i)
{
    if(i < 0) {
        return;
    }
    const Choice* c = chosen();
    const set<Outline*>& outlines = findings[static_cast<size_t>(i)].outlines;
    if(c && c->target.isValid()) {
        emit signalNavigate(c->target.outline, c->target.note);
    } else if(!outlines.empty()) {
        emit signalNavigate(*outlines.begin(), nullptr);
    }
}

}
