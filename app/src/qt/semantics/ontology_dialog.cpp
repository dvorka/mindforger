/*
 ontology_dialog.cpp            MindForger thinking notebook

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
#include "ontology_dialog.h"

#include "../../lib/src/mind/semantics/cave_id.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

enum Column { COL_TERM, COL_NAME, COL_KIND, COL_DESCRIPTION, COL_USES, COL_ORIGIN };

constexpr int ROLE_ROW = Qt::UserRole + 1;

QString originOf(TermOrigin origin)
{
    switch(origin) {
    case TermOrigin::BUILTIN: return QObject::tr("standard");
    case TermOrigin::SYSTEM: return QObject::tr("generated");
    case TermOrigin::DEFINED: return QObject::tr("defined by you");
    default: return QObject::tr("undefined");
    }
}

QString originToolTip(TermOrigin origin)
{
    switch(origin) {
    case TermOrigin::BUILTIN:
        return QObject::tr(
            "Shipped with MindForger for your claims - "
            "define it in the Ontology to change it");
    case TermOrigin::SYSTEM:
        return QObject::tr(
            "Shipped with MindForger for claims which it generates "
            "from your Notebooks and Notes");
    case TermOrigin::DEFINED:
        return QObject::tr("Defined by a Note - double click opens it");
    default:
        return QObject::tr(
            "Used in a claim, but no Note defines it - "
            "it has no description, check it for typos");
    }
}

} // anonymous namespace

OntologyDialog::OntologyDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Ontology"));

    showCombo = new QComboBox{this};
    showCombo->addItems({
        tr("All terms"), tr("Relationships"), tr("Attributes"), tr("Classes"), tr("Without description"), tr("Unused")});
    QLabel* help = new QLabel{
        tr("Relationships, attributes and classes of the semantic memory. Double click opens the definition Note - "
           "its text is the description, its attributes the label, color, icon, ..."), this};
    help->setWordWrap(true);
    QHBoxLayout* top = new QHBoxLayout{};
    top->addWidget(new QLabel{tr("Show:"), this});
    top->addWidget(showCombo);
    top->addWidget(help, 1);

    model = new QStandardItemModel{this};
    proxy = new QSortFilterProxyModel{this};
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    table = new QTableView{this};
    table->setModel(proxy);
    table->setSortingEnabled(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setWordWrap(false);

    statusLabel = new QLabel{this};
    closeButton = new QPushButton{tr("Close"), this};
    QHBoxLayout* buttons = new QHBoxLayout{};
    buttons->addWidget(statusLabel, 1);
    buttons->addWidget(closeButton);

    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addLayout(top);
    layout->addWidget(table);
    layout->addLayout(buttons);
    setLayout(layout);

    QObject::connect(showCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(slotShow()));
    QObject::connect(closeButton, SIGNAL(clicked()), this, SLOT(hide()));
    QObject::connect(table, SIGNAL(activated(QModelIndex)), this, SLOT(slotActivated(QModelIndex)));

    // modal: rows point to the vocabulary which changes when a Notebook is saved
    setModal(true);
    resize(1000, 600);
}

bool OntologyDialog::isUndocumented(const Row& row)
{
    return row.term->description.empty() && row.term->origin != TermOrigin::SYSTEM;
}

bool OntologyDialog::isUnused(const Row& row)
{
    return row.uses == 0 && row.term->origin == TermOrigin::DEFINED;
}

void OntologyDialog::show(Semantics* semantics)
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
            size_t n = count(uses.verbs, v.first) + (v.second.isSymmetric() ? 0 : count(uses.verbs, v.second.reverse));
            rows.push_back(Row{RELATIONSHIPS, &v.second, TermLook::tooltip(&v.second, v.first), n});
        }
    }
    for(const auto& a:vocabulary.getAttributes()) {
        rows.push_back(Row{ATTRIBUTES, &a.second, TermLook::tooltip(&a.second, a.first), count(uses.attributes, a.first)});
    }
    for(const auto& c:vocabulary.getClasses()) {
        rows.push_back(Row{CLASSES, &c.second, TermLook::tooltip(&c.second, c.first), count(uses.classes, c.first)});
    }
    slotShow();
    QDialog::show();
    raise();
    activateWindow();
}

void OntologyDialog::slotShow()
{
    Show show = static_cast<Show>(showCombo->currentIndex());
    model->clear();
    model->setHorizontalHeaderLabels({tr("Term"), tr("Name"), tr("Kind"), tr("Description"), tr("Uses"), tr("Origin")});
    size_t undocumented{0}, unused{0};
    for(size_t i=0; i<rows.size(); i++) {
        const Row& r = rows[i];
        undocumented += isUndocumented(r);
        unused += isUnused(r);
        if((show <= CLASSES && show != ALL && r.kind != show)
           || (show == UNDOCUMENTED && !isUndocumented(r))
           || (show == UNUSED && !isUnused(r)))
        {
            continue;
        }
        QStandardItem* uses = new QStandardItem{};
        uses->setData(static_cast<qulonglong>(r.uses), Qt::DisplayRole);
        QList<QStandardItem*> row{
            new QStandardItem{TermLook::colorIcon(r.term->color), TermLook::displayName(r.term, r.term->name)},
            new QStandardItem{QString::fromStdString(
                r.kind == CLASSES ? CaveId::classId(r.term->name) : r.term->name)},
            new QStandardItem{r.kind == RELATIONSHIPS ? tr("relationship") : r.kind == ATTRIBUTES ? tr("attribute") : tr("class")},
            new QStandardItem{QString::fromStdString(r.term->description)},
            uses,
            new QStandardItem{originOf(r.term->origin)}};
        row[COL_TERM]->setData(static_cast<int>(i), ROLE_ROW);
        for(QStandardItem* item:row) item->setToolTip(r.tooltip);
        row.last()->setToolTip(originToolTip(r.term->origin));
        model->appendRow(row);
    }
    table->sortByColumn(COL_TERM, Qt::AscendingOrder);
    table->resizeColumnsToContents();
    table->setColumnWidth(COL_DESCRIPTION, qMin(table->columnWidth(COL_DESCRIPTION), 420));
    statusLabel->setText(tr("%1 terms · %2 without description · %3 defined, but unused")
        .arg(rows.size()).arg(undocumented).arg(unused));
}

void OntologyDialog::slotActivated(const QModelIndex& index)
{
    QModelIndex source = proxy->mapToSource(index);
    int i = source.sibling(source.row(), COL_TERM).data(ROLE_ROW).toInt();
    if(i < 0 || i >= static_cast<int>(rows.size())) {
        return;
    }
    const SemanticTerm* term = rows[static_cast<size_t>(i)].term;
    if(term->definition) {
        Note* note = const_cast<Note*>(term->definition);
        hide();
        emit signalNavigate(note->getOutline(), note);
    } else {
        QString message = term->origin == TermOrigin::USED
            ? tr("'%1' has no definition Note yet - it is only used in claims")
            : tr("'%1' has no definition Note - it is shipped with MindForger");
        statusLabel->setText(message.arg(QString::fromStdString(term->name)));
    }
}

}
