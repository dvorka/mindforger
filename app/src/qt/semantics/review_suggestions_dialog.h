/*
 review_suggestions_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_REVIEW_SUGGESTIONS_DIALOG_H
#define M8RUI_REVIEW_SUGGESTIONS_DIALOG_H

#include <set>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief Review of machine suggestions (#suggested claims) of the repository: accept or reject.
 *
 * Sort by the claim column so one decision covers a group (IS book, direction: lower-is-better, ...).
 */
class ReviewSuggestionsDialog : public QDialog
{
    Q_OBJECT

public:
    // index into suggestions
    static constexpr int ROLE_SUGGESTION = Qt::UserRole + 1;

private:
    Semantics* semantics;
    std::vector<SemanticSuggestion> suggestions;

    QTableView* table;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QLabel* statusLabel;
    QPushButton* acceptButton;
    QPushButton* rejectButton;
    QPushButton* acceptAllButton;
    QPushButton* closeButton;

public:
    explicit ReviewSuggestionsDialog(QWidget* parent);
    ReviewSuggestionsDialog(const ReviewSuggestionsDialog&) = delete;
    ReviewSuggestionsDialog(const ReviewSuggestionsDialog&&) = delete;
    ReviewSuggestionsDialog& operator=(const ReviewSuggestionsDialog&) = delete;
    ReviewSuggestionsDialog& operator=(const ReviewSuggestionsDialog&&) = delete;
    ~ReviewSuggestionsDialog() override = default;

    void show(Semantics* semantics);

signals:
    // Notebooks whose .cave must be saved
    void signalReviewed(std::set<Outline*> outlines);
    void signalNavigate(Outline* outline, Note* note);

private slots:
    void slotAccept() { review(selectedRows(), true); }
    void slotReject() { review(selectedRows(), false); }
    void slotAcceptAll();
    void slotActivated(const QModelIndex& index);

private:
    void refresh();
    std::vector<int> selectedRows() const;
    void review(const std::vector<int>& rows, bool accepted);
};

}
#endif // M8RUI_REVIEW_SUGGESTIONS_DIALOG_H
