/*
 review_suggestions_dialog.cpp     MindForger thinking notebook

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
#include "review_suggestions_dialog.h"

#include "term_look.h"
#include "../../lib/src/representations/cave/cave_writer.h"

namespace m8r {

using namespace std;

namespace {

enum Column { COL_THING, COL_CLAIM, COL_SOURCE, COL_NOTEBOOK, COL_COUNT };

QString sourceOf(const CaveClaim& c)
{
    for(const string& context:c.contexts) {
        if(context.compare(0, 4, "src:") == 0) return QString::fromStdString(context.substr(4));
    }
    return QString{};
}

} // anonymous namespace

ReviewSuggestionsDialog::ReviewSuggestionsDialog(QWidget* parent)
    : QDialog(parent),
      semantics{nullptr}
{
    setWindowTitle(tr("Review Suggestions"));

    QLabel* help = new QLabel{
        tr("Suggestions by Wingman are not facts until you accept them. "
           "A rejected suggestion is never suggested again. "
           "Sort by the claim and select more rows to decide a whole group."), this};
    help->setWordWrap(true);

    model = new QStandardItemModel{this};
    proxy = new QSortFilterProxyModel{this};
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    table = new QTableView{this};
    table->setModel(proxy);
    table->setSortingEnabled(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setWordWrap(false);

    statusLabel = new QLabel{this};
    acceptButton = new QPushButton{tr("&Accept"), this};
    acceptButton->setToolTip(tr("Accept the selected suggestions - they become facts (A)"));
    acceptButton->setShortcut(QKeySequence(Qt::Key_A));
    rejectButton = new QPushButton{tr("&Reject"), this};
    rejectButton->setToolTip(tr("Reject the selected suggestions - they are false and never suggested again (R)"));
    rejectButton->setShortcut(QKeySequence(Qt::Key_R));
    acceptAllButton = new QPushButton{tr("Accept A&ll"), this};
    closeButton = new QPushButton{tr("Close"), this};

    QHBoxLayout* buttons = new QHBoxLayout{};
    buttons->addWidget(statusLabel, 1);
    buttons->addWidget(acceptButton);
    buttons->addWidget(rejectButton);
    buttons->addWidget(acceptAllButton);
    buttons->addWidget(closeButton);

    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(help);
    layout->addWidget(table);
    layout->addWidget(TermLook::legend(this));
    layout->addLayout(buttons);
    setLayout(layout);

    QObject::connect(acceptButton, SIGNAL(clicked()), this, SLOT(slotAccept()));
    QObject::connect(rejectButton, SIGNAL(clicked()), this, SLOT(slotReject()));
    QObject::connect(acceptAllButton, SIGNAL(clicked()), this, SLOT(slotAcceptAll()));
    QObject::connect(closeButton, SIGNAL(clicked()), this, SLOT(hide()));
    QObject::connect(table, SIGNAL(activated(QModelIndex)), this, SLOT(slotActivated(QModelIndex)));

    // modal: no Note can be edited (and saved over the decisions) while reviewing
    setModal(true);
    resize(900, 520);
}

void ReviewSuggestionsDialog::show(Semantics* semantics)
{
    this->semantics = semantics;
    refresh();
    QDialog::show();
    raise();
    activateWindow();
}

void ReviewSuggestionsDialog::refresh()
{
    suggestions = semantics ? semantics->getSuggestions() : vector<SemanticSuggestion>{};
    model->clear();
    model->setHorizontalHeaderLabels({tr("Thing"), tr("Claim"), tr("Source"), tr("Notebook")});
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
            claim = TermLook::displayName(a, c.key) + ": " + QString::fromStdString(c.value);
            tooltip = TermLook::tooltip(a, c.key) + "<br/>" + TermLook::valueTooltip(a, c.value);
        } else {
            const VerbTerm* v = vocabulary.getVerb(c.verb);
            const ClassTerm* clazz = c.verb == CAVE_VERB_IS ? vocabulary.getClass(c.value) : nullptr;
            claim = TermLook::displayName(v, c.verb) + " "
                + TermLook::thing(*semantics, c.value);
            tooltip = clazz
                ? TermLook::tooltip(clazz, c.value)
                : TermLook::tooltip(v, c.verb) + "<br/>" + TermLook::thingTooltip(*semantics, c.value);
        }
        QList<QStandardItem*> row{
            new QStandardItem{TermLook::thing(*semantics, s.subject)},
            new QStandardItem{claim},
            new QStandardItem{sourceOf(c)},
            new QStandardItem{QString::fromStdString(s.outline->getName())}};
        row[COL_THING]->setData(static_cast<int>(i), ROLE_SUGGESTION);
        row[COL_THING]->setToolTip(TermLook::thingTooltip(*semantics, s.subject));
        row[COL_CLAIM]->setToolTip(tooltip + "<br/><code>" + QString::fromStdString(CaveWriter::toPayload(shown)).toHtmlEscaped() + "</code>");
        model->appendRow(row);
    }
    table->sortByColumn(COL_CLAIM, Qt::AscendingOrder);
    table->resizeColumnsToContents();
    bool any = !suggestions.empty();
    acceptButton->setEnabled(any);
    rejectButton->setEnabled(any);
    acceptAllButton->setEnabled(any);
    statusLabel->setText(any
        ? tr("%1 suggestion(s) to review").arg(suggestions.size())
        : tr("Nothing to review - ask Wingman for suggestions: Note > Suggest Missing Values, Notebook > Classify List Items"));
}

vector<int> ReviewSuggestionsDialog::selectedRows() const
{
    vector<int> rows{};
    for(const QModelIndex& index:table->selectionModel()->selectedRows(COL_THING)) {
        rows.push_back(proxy->mapToSource(index).data(ROLE_SUGGESTION).toInt());
    }
    return rows;
}

void ReviewSuggestionsDialog::slotAcceptAll()
{
    vector<int> rows{};
    for(int i=0; i<static_cast<int>(suggestions.size()); i++) rows.push_back(i);
    review(rows, true);
}

void ReviewSuggestionsDialog::review(const vector<int>& rows, bool accepted)
{
    if(rows.empty() || !semantics) {
        return;
    }
    set<Outline*> outlines{};
    for(int i:rows) {
        const SemanticSuggestion& s = suggestions[static_cast<size_t>(i)];
        CaveClaim& c = s.frame->claims[s.claim];
        accepted ? c.accept() : c.reject();
        outlines.insert(s.outline);
    }
    semantics->invalidate();
    emit signalReviewed(outlines);
    refresh();
    statusLabel->setText(tr("%1 suggestion(s) %2, %3 left")
        .arg(rows.size()).arg(accepted ? tr("accepted") : tr("rejected")).arg(suggestions.size()));
}

void ReviewSuggestionsDialog::slotActivated(const QModelIndex& index)
{
    int i = proxy->mapToSource(index).sibling(proxy->mapToSource(index).row(), COL_THING).data(ROLE_SUGGESTION).toInt();
    if(!semantics || i < 0 || i >= static_cast<int>(suggestions.size())) {
        return;
    }
    SemanticTarget t = semantics->resolve(suggestions[static_cast<size_t>(i)].subject);
    // free entity (e.g. list item) > its Notebook
    emit signalNavigate(t.isValid() ? t.outline : suggestions[static_cast<size_t>(i)].outline, t.note);
}

}
