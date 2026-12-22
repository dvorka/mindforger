/*
 ontology_dialog.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_DIALOG_H
#define M8RUI_ONTOLOGY_DIALOG_H

#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief Overview of the Ontology: all verbs, attributes and classes w/ their look, description and uses.
 *
 * Health check of the vocabulary: terms without description, defined but unused terms.
 * Double click opens the definition Note.
 */
class OntologyDialog : public QDialog
{
    Q_OBJECT

private:
    enum Show { ALL, RELATIONSHIPS, ATTRIBUTES, CLASSES, UNDOCUMENTED, UNUSED };

    struct Row {
        Show kind;
        const SemanticTerm* term;
        QString tooltip;
        size_t uses;
    };

    // rows point to the vocabulary - valid while the (modal) dialog is shown
    std::vector<Row> rows;

    QComboBox* showCombo;
    QTableView* table;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QLabel* statusLabel;
    QPushButton* closeButton;

public:
    explicit OntologyDialog(QWidget* parent);
    OntologyDialog(const OntologyDialog&) = delete;
    OntologyDialog(const OntologyDialog&&) = delete;
    OntologyDialog& operator=(const OntologyDialog&) = delete;
    OntologyDialog& operator=(const OntologyDialog&&) = delete;
    ~OntologyDialog() override = default;

    void show(Semantics* semantics);

signals:
    void signalNavigate(Outline* outline, Note* note);

private slots:
    void slotShow();
    void slotActivated(const QModelIndex& index);

private:
    static bool isUndocumented(const Row& row);
    static bool isUnused(const Row& row);
};

}
#endif // M8RUI_ONTOLOGY_DIALOG_H
