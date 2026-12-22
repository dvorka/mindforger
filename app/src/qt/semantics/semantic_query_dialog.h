/*
 semantic_query_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTIC_QUERY_DIALOG_H
#define M8RUI_SEMANTIC_QUERY_DIALOG_H

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantic_query.h"

#include "../model_meta_definitions.h"

namespace m8r {

/**
 * @brief Semantic query: CAVE-Q over attributes and relationships.
 *
 * Non-modal: results stay while the user opens the found Notebooks and Notes.
 * Results are a table - one column per ?variable, plus columns w/ attributes
 * of the found things (a "database" view of a class).
 *
 * See SemanticQuery and doc-sm/SM_DESIGN.md §15.
 */
class SemanticQueryDialog : public QDialog
{
    Q_OBJECT

public:
    // CAVE ID of O/N in the cell - resolved on use as O/N might be deleted meanwhile
    static constexpr int ROLE_ID = Qt::UserRole + 1;
    // query of the combo box item
    static constexpr int ROLE_QUERY = Qt::UserRole + 2;
    static constexpr int MAX_ATTRIBUTE_COLUMNS = 8;

private:
    Semantics* semantics;

    QComboBox* queryCombo;
    QPushButton* runButton;
    QLabel* helpLabel;
    QTableView* table;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QLabel* statusLabel;
    QCheckBox* includeSuggestedCheck;
    QPushButton* groupButton;
    QPushButton* copyButton;
    QPushButton* closeButton;

    QStringList history;
    SemanticQueryResult lastResult;

public:
    explicit SemanticQueryDialog(QWidget* parent);
    SemanticQueryDialog(const SemanticQueryDialog&) = delete;
    SemanticQueryDialog(const SemanticQueryDialog&&) = delete;
    SemanticQueryDialog& operator=(const SemanticQueryDialog&) = delete;
    SemanticQueryDialog& operator=(const SemanticQueryDialog&&) = delete;
    ~SemanticQueryDialog() override = default;

    /**
     * @brief Show the dialog, run the query if given.
     */
    void show(Semantics* semantics, const QString& query=QString{});

signals:
    void signalNavigate(Outline* outline, Note* note);

private slots:
    void slotRun();
    void slotSuggestionChosen(int index);
    void slotActivated(const QModelIndex& index);
    void slotCopy();
    void slotGroupBy();

private:
    void refreshSuggestions();
    /**
     * @brief Starter: suggested queries in the results table.
     */
    void showSuggestions();
    QStandardItem* createCell(const std::string& value) const;
    SemanticTarget targetOf(const QModelIndex& sourceIndex) const;
};

}
#endif // M8RUI_SEMANTIC_QUERY_DIALOG_H
