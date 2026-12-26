/*
 ontology_terms_tab.cpp              MindForger thinking notebook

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
#include "ontology_terms_tab.h"

#include "../../lib/src/mind/semantics/cave_id.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

enum Column { COL_KIND, COL_TERM, COL_DESCRIPTION, COL_USES, COL_ORIGIN };

QString originOf(TermOrigin origin)
{
    switch(origin) {
    case TermOrigin::BUILTIN: return QObject::tr("standard");
    case TermOrigin::SYSTEM: return QObject::tr("generated");
    case TermOrigin::DEFINED: return QObject::tr("defined by you");
    default: return QObject::tr("undefined");
    }
}

QString originDescription(TermOrigin origin)
{
    switch(origin) {
    case TermOrigin::BUILTIN:
        return QObject::tr(
            "Shipped with MindForger for your claims - use Customize to change it");
    case TermOrigin::SYSTEM:
        return QObject::tr(
            "Shipped with MindForger for claims which it generates from your Notebooks "
            "and Notes");
    case TermOrigin::DEFINED:
        return QObject::tr(
            "Defined by a Note: its text is the description, its attributes the label, "
            "color, icon, ...");
    default:
        return QObject::tr(
            "Used in a claim, but no Note defines it - check it for typos, or use "
            "Define");
    }
}

} // anonymous namespace

OntologyTermsTab::OntologyTermsTab(QWidget* parent)
    : OntologyTab(
          TermLook::claimDefinition() + " "
              + tr("Terms are the words you build claims from. Every term can be "
                   "described and customized by a Note."),
          {"", tr("Term"), tr("Description"), tr("Uses"), tr("Origin")},
          COL_DESCRIPTION,
          parent)
{
    // buttons filter the table and explain icons of kinds
    showButtons = new QButtonGroup{this};
    QHBoxLayout* filters = new QHBoxLayout{};
    filters->setSpacing(2);
    for(int i=0; i<SHOW_COUNT; i++) {
        QToolButton* b = new QToolButton{this};
        b->setCheckable(true);
        b->setAutoRaise(true);
        showButtons->addButton(b, i);
        QObject::connect(
            b, &QToolButton::clicked, this, [this]() { refresh(semantics); });
        filters->addWidget(b);
    }
    showButtons->button(ALL)->setChecked(true);
    showButtons->button(UNUSED)->setToolTip(
        tr("Defined by you, but not used by any claim"));
    filters->addStretch(1);
    filterLine = new QLineEdit{this};
    filterLine->setClearButtonEnabled(true);
    filterLine->setPlaceholderText(tr("Filter terms..."));
    top->addWidget(filterLine);
    top->addLayout(filters);

    usesButton = addButton(
        tr("Find &Uses"),
        tr("Find Notebooks and Notes which use the selected term - opens the query and "
           "its results"));
    termButton = addButton(tr("&Define"));
    table->setContextMenuPolicy(Qt::CustomContextMenu);

    QObject::connect(
        filterLine, &QLineEdit::textChanged, this, [this](const QString& text) {
            proxy->setFilterFixedString(text);
            if(proxy->rowCount() && selectedRow() < 0) table->selectRow(0);
        });
    QObject::connect(
        table, &QTableView::customContextMenuRequested, this,
        &OntologyTermsTab::showContextMenu);
    QObject::connect(
        usesButton, &QPushButton::clicked, this, &OntologyTermsTab::findUses);
    QObject::connect(termButton, &QPushButton::clicked, this, [this]() {
        onActivated(selectedRow());
    });
}

void OntologyTermsTab::findUses()
{
    const int i = selectedRow();
    if(i >= 0) {
        const Row& row = rows[static_cast<size_t>(i)];
        emit signalQuery(
            QString::fromStdString(SemanticQuery::usesOf(row.kind, row.term->name)));
    }
}

void OntologyTermsTab::showContextMenu(const QPoint& position)
{
    if(!table->indexAt(position).isValid()) {
        return;
    }
    // the same actions as buttons
    QMenu menu{this};
    for(QPushButton* b:{usesButton, termButton}) {
        QAction* action = menu.addAction(b->text());
        action->setEnabled(b->isEnabled());
        QObject::connect(action, &QAction::triggered, b, &QPushButton::click);
    }
    menu.exec(table->viewport()->mapToGlobal(position));
}

bool OntologyTermsTab::isShown(const Row& row, int show)
{
    switch(show) {
    case RELATIONSHIPS: return row.kind == TermKind::VERB;
    case ATTRIBUTES: return row.kind == TermKind::ATTRIBUTE;
    case CLASSES: return row.kind == TermKind::CLASS;
    case UNDOCUMENTED:
        return row.term->description.empty() && row.term->origin != TermOrigin::SYSTEM;
    case UNUSED: return row.uses == 0 && row.term->origin == TermOrigin::DEFINED;
    default: return true;
    }
}

void OntologyTermsTab::fill()
{
    QApplication::setOverrideCursor(Qt::WaitCursor);
    SemanticUses uses = semantics->getUses();
    QApplication::restoreOverrideCursor();
    auto count = [](const map<string,size_t>& m, const string& name) {
        auto i = m.find(name);
        return i == m.end() ? size_t{0} : i->second;
    };

    rows.clear();
    const SemanticVocabulary& vocabulary = semantics->getVocabulary();
    for(const auto& v:vocabulary.getVerbs()) {
        // the reverse side is shown w/ its verb
        if(v.second.reverseOf.empty()) {
            size_t n = count(uses.verbs, v.first)
                + (v.second.isSymmetric() ? 0 : count(uses.verbs, v.second.reverse));
            rows.push_back(
                Row{TermKind::VERB, &v.second, TermLook::tooltip(&v.second, v.first),
                    n});
        }
    }
    for(const auto& a:vocabulary.getAttributes()) {
        rows.push_back(
            Row{TermKind::ATTRIBUTE, &a.second, TermLook::tooltip(&a.second, a.first),
                count(uses.attributes, a.first)});
    }
    for(const auto& c:vocabulary.getClasses()) {
        rows.push_back(
            Row{TermKind::CLASS, &c.second, TermLook::tooltip(&c.second, c.first),
                count(uses.classes, c.first)});
    }

    const QStringList titles{
        tr("All"),
        TermLook::kindIcon(TermKind::VERB) + " " + tr("Rel Types"),
        TermLook::kindIcon(TermKind::ATTRIBUTE) + " " + tr("Attributes"),
        TermLook::kindIcon(TermKind::CLASS) + " " + tr("Classes"),
        tr("No description"),
        tr("Unused")};
    for(int show=0; show<SHOW_COUNT; show++) {
        auto n = count_if(rows.begin(), rows.end(), [show](const Row& r) {
            return isShown(r, show);
        });
        showButtons->button(show)->setText(QString{"%1 (%2)"}.arg(titles[show]).arg(n));
    }

    for(size_t i=0; i<rows.size(); i++) {
        const Row& r = rows[i];
        if(!isShown(r, showButtons->checkedId())) {
            continue;
        }
        QStandardItem* kind = new QStandardItem{r.kind == TermKind::CLASS
            ? TermLook::classIcon(static_cast<const ClassTerm*>(r.term))
            : TermLook::kindIcon(r.kind)};
        kind->setToolTip(TermLook::kindName(r.kind));
        QStandardItem* usesItem = new QStandardItem{};
        usesItem->setData(static_cast<qulonglong>(r.uses), Qt::DisplayRole);
        QStandardItem* origin = new QStandardItem{originOf(r.term->origin)};
        origin->setToolTip(originDescription(r.term->origin));
        addRow(
            static_cast<int>(i),
            {kind,
             new QStandardItem{
                 TermLook::colorIcon(r.term->color),
                 r.kind == TermKind::CLASS
                     ? TermLook::classInTree(
                           *semantics, static_cast<const ClassTerm*>(r.term))
                     : TermLook::term(r.kind, r.term)},
             new QStandardItem{QString::fromStdString(r.term->description)}, usesItem,
             origin},
            r.tooltip);
    }
    table->sortByColumn(COL_TERM, Qt::AscendingOrder);
}

void OntologyTermsTab::onSelection()
{
    const int i = selectedRow();
    const Row* row = i < 0 ? nullptr : &rows[static_cast<size_t>(i)];
    TermOrigin origin = row ? row->term->origin : TermOrigin::SYSTEM;
    bool open = row && row->term->definition;
    usesButton->setEnabled(row && row->uses);
    termButton->setText(open
        ? tr("Open &Definition")
        : origin == TermOrigin::BUILTIN ? tr("Customi&ze") : tr("&Define"));
    termButton->setEnabled(
        open
        || (semantics->canDefine()
            && (origin == TermOrigin::USED || origin == TermOrigin::BUILTIN)));
    termButton->setToolTip(
        open ? tr("Open the Note which defines the term")
             : tr("Add a definition Note of the selected term to the Ontology Notebook "
                  "and open it - it starts with the current settings of the term"));
    details->setHtml(
        row ? TermLook::kindIcon(row->kind) + " " + TermLook::kindName(row->kind) + " "
                + row->tooltip + "<br/><i>" + originDescription(origin) + "</i>"
            : QString{});
    setStatus(
        semantics->canDefine()
                || semantics->getOntologyState() == OntologyState::UNAVAILABLE
            ? QString{}
            : tr("⚠ New terms are not defined, see tab Ontology Notebook"));
}

void OntologyTermsTab::onActivated(int i)
{
    if(i < 0 || !termButton->isEnabled()) {
        return;
    }
    const Row& row = rows[static_cast<size_t>(i)];
    if(row.term->definition) {
        Note* note = const_cast<Note*>(row.term->definition);
        emit signalNavigate(note->getOutline(), note);
    } else {
        emit signalDefine(TermId{row.kind, row.term->name});
    }
}

}
