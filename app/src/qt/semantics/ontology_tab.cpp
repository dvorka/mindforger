/*
 ontology_tab.cpp              MindForger thinking notebook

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
#include "ontology_tab.h"

namespace m8r {

using namespace std;

namespace {

constexpr int ROLE_ROW = Qt::UserRole + 1;
constexpr int DETAILS_LINES = 6;
constexpr int MAX_COLUMN_CHARS = 36;

} // anonymous namespace

OntologyTab::OntologyTab(
    const QString& help, const QStringList& columns, int stretchColumn, QWidget* parent)
    : QWidget(parent),
      stretchColumn{stretchColumn},
      semantics{nullptr}
{
    QLabel* helpLabel = new QLabel{help, this};
    helpLabel->setWordWrap(true);
    helpLabel->setEnabled(false);

    model = new QStandardItemModel{this};
    model->setHorizontalHeaderLabels(columns);
    proxy = new QSortFilterProxyModel{this};
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1);
    table = new QTableView{this};
    table->setModel(proxy);
    table->setSortingEnabled(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->verticalHeader()->setDefaultSectionSize(fontMetrics().lineSpacing()*3/2);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setSectionResizeMode(
        stretchColumn, QHeaderView::Stretch);

    details = new QTextBrowser{this};
    details->setOpenLinks(false);
    details->setFixedHeight(
        fontMetrics().lineSpacing() * DETAILS_LINES + 2 * details->frameWidth() + 8);

    top = new QVBoxLayout{};
    bottom = new QVBoxLayout{};
    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(helpLabel);
    layout->addLayout(top);
    layout->addWidget(table, 1);
    layout->addWidget(details);
    layout->addLayout(bottom);
    setLayout(layout);

    QObject::connect(
        table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
        [this]() { onSelection(); });
    QObject::connect(table, &QTableView::activated, this, [this]() {
        int row = selectedRow();
        if(row >= 0) onActivated(row);
    });
}

void OntologyTab::refresh(Semantics* semantics)
{
    this->semantics = semantics;
    model->setRowCount(0);
    fill();
    for(int c=0; c<model->columnCount(); c++) {
        if(c != stretchColumn) {
            table->resizeColumnToContents(c);
            table->setColumnWidth(
                c,
                qMin(
                    table->columnWidth(c),
                    fontMetrics().averageCharWidth() * MAX_COLUMN_CHARS));
        }
    }
    if(proxy->rowCount()) {
        table->selectRow(0);
    }
    onSelection();
}

void OntologyTab::addRow(
    int row, const QList<QStandardItem*>& items, const QString& tooltip)
{
    items[0]->setData(row, ROLE_ROW);
    for(QStandardItem* i:items) if(i->toolTip().isEmpty()) i->setToolTip(tooltip);
    model->appendRow(items);
}

vector<int> OntologyTab::selectedRows() const
{
    vector<int> rows{};
    for(const QModelIndex& i:table->selectionModel()->selectedRows()) {
        rows.push_back(i.data(ROLE_ROW).toInt());
    }
    return rows;
}

int OntologyTab::selectedRow() const
{
    vector<int> rows = selectedRows();
    return rows.empty() ? -1 : rows[0];
}

QPushButton* OntologyTab::addButton(const QString& text, const QString& tooltip)
{
    QPushButton* button = new QPushButton{text, this};
    button->setToolTip(tooltip);
    button->setAutoDefault(false);
    buttons.push_back(button);
    return button;
}

void OntologyTab::setStatus(const QString& status)
{
    this->status = status;
    emit signalStatus(status);
}

}
