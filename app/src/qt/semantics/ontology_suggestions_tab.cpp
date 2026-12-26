/*
 ontology_suggestions_tab.cpp              MindForger thinking notebook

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
#include "ontology_suggestions_tab.h"

#include "../../lib/src/representations/cave/cave_writer.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

enum Column { COL_THING, COL_CLAIM, COL_SOURCE, COL_NOTEBOOK };

QString sourceOf(const CaveClaim& c)
{
    for(const string& context:c.contexts) {
        if(context.compare(0, 4, "src:") == 0)
            return QString::fromStdString(context.substr(4));
    }
    return QString{};
}

} // anonymous namespace

OntologySuggestionsTab::OntologySuggestionsTab(QWidget* parent)
    : OntologyTab(
          TermLook::claimDefinition() + " "
              + tr("These were proposed by Wingman or Wikidata when you asked for it. "
                   "Accept the right ones - they become facts "
                   "which queries find. Rejected ones are never suggested again. "
                   "Select more rows to decide a whole group."),
          {tr("Thing"), tr("Claim"), tr("Suggested by"), tr("Notebook")},
          COL_CLAIM,
          parent)
{
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);

    acceptButton = addButton(
        tr("&Accept"), tr("Accept the selected suggestions - they become facts (A)"));
    acceptButton->setShortcut(QKeySequence(Qt::Key_A));
    rejectButton = addButton(
        tr("&Reject"),
        tr("Reject the selected suggestions - they are false and never suggested again "
           "(R)"));
    rejectButton->setShortcut(QKeySequence(Qt::Key_R));

    QObject::connect(acceptButton, &QPushButton::clicked, this, [this]() {
        emit signalReview(selectedSuggestions(), true);
    });
    QObject::connect(rejectButton, &QPushButton::clicked, this, [this]() {
        emit signalReview(selectedSuggestions(), false);
    });
}

vector<SemanticSuggestion> OntologySuggestionsTab::selectedSuggestions() const
{
    vector<SemanticSuggestion> selected{};
    for(int i:selectedRows()) selected.push_back(suggestions[static_cast<size_t>(i)]);
    return selected;
}

void OntologySuggestionsTab::fill()
{
    suggestions = semantics->getSuggestions();
    for(size_t i=0; i<suggestions.size(); i++) {
        const SemanticSuggestion& s = suggestions[i];
        const CaveClaim& c = s.frame->claims[s.claim];
        CaveClaim shown = c;
        shown.tags.clear();
        shown.contexts.clear();
        // the claim as the Ontology shows it, CAVE in the tooltip
        const SemanticVocabulary& vocabulary = semantics->getVocabulary();
        QString claim{}, tooltip{};
        if(c.isAttribute()) {
            const AttributeTerm* a = vocabulary.getAttribute(c.key);
            claim = TermLook::displayName(a, c.key) + ": "
                + QString::fromStdString(c.value);
            tooltip = TermLook::tooltip(a, c.key) + "<br/>"
                + TermLook::valueTooltip(a, c.value);
        } else {
            const VerbTerm* v = vocabulary.getVerb(c.verb);
            const ClassTerm* clazz =
                c.verb == CAVE_VERB_IS ? vocabulary.getClass(c.value) : nullptr;
            claim = TermLook::displayName(v, c.verb) + " "
                + TermLook::thing(*semantics, c.value);
            tooltip = clazz ? TermLook::tooltip(clazz, c.value)
                            : TermLook::tooltip(v, c.verb) + "<br/>"
                    + TermLook::thingTooltip(*semantics, c.value);
        }
        QStandardItem* thing =
            new QStandardItem{TermLook::thing(*semantics, s.subject)};
        thing->setToolTip(TermLook::thingTooltip(*semantics, s.subject));
        addRow(
            static_cast<int>(i),
            {thing, new QStandardItem{claim}, new QStandardItem{sourceOf(c)},
             new QStandardItem{QString::fromStdString(s.outline->getName())}},
            tooltip + "<br/><code>"
                + QString::fromStdString(CaveWriter::toPayload(shown)).toHtmlEscaped()
                + "</code>");
    }
    table->sortByColumn(COL_CLAIM, Qt::AscendingOrder);
}

void OntologySuggestionsTab::onSelection()
{
    const vector<int> rows = selectedRows();
    acceptButton->setEnabled(!rows.empty());
    rejectButton->setEnabled(!rows.empty());
    // the claim in words is its tooltip
    details->setHtml(
        rows.empty()
            ? tr("Claims are suggested only when you ask for it:<br/>"
                 "<b>Suggest Missing Values</b> (menu Notebook or Note, Wingman LLM) - "
                 "values of attributes which the class template of a Note expects<br/>"
                 "<b>Classify List Items</b> (menu Notebook, Wingman LLM) - classes of "
                 "checkbox list items<br/>"
                 "<b>Suggest from Wikidata</b> (menu Note, Semantics) - what a free "
                 "knowledge base on the Internet knows about the thing")
            : model->item(rows[0], COL_THING)->toolTip() + "<br/>"
                + model->item(rows[0], COL_CLAIM)->toolTip());
    setStatus(
        suggestions.empty()   ? tr("Nothing to review")
            : rows.size() > 1 ? tr("%1 selected").arg(rows.size())
                              : QString{});
}

void OntologySuggestionsTab::onActivated(int i)
{
    const SemanticSuggestion& s = suggestions[static_cast<size_t>(i)];
    SemanticTarget t = semantics->resolve(s.subject);
    // free entity (e.g. list item) > its Notebook
    emit signalNavigate(t.isValid() ? t.outline : s.outline, t.note);
}

}
