/*
 ner_review_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_NER_REVIEW_DIALOG_H
#define M8RUI_NER_REVIEW_DIALOG_H

#include <string>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantic_ner.h"

namespace m8r {

/**
 * @brief Review of entities found by NER: one row per entity, not per its mention.
 *
 * Checked entities are accepted, unchecked ones can be proposed again and rejected ones
 * never. Nothing is changed by the dialog.
 */
class NerReviewDialog : public QDialog
{
    Q_OBJECT

private:
    struct Row
    {
        NerEntity entity;
        bool accepted;
        bool rejected;
    };

    Semantics& semantics;
    const SemanticNer& ner;
    std::vector<Row> rows;
    // class whose prompt is to be improved
    std::string classToImprove;

    QTableWidget* table;
    QTextBrowser* details;
    QComboBox* thingCombo;
    QLabel* statusLabel;
    QPushButton* rejectButton;
    QPushButton* improveButton;
    QPushButton* saveButton;

public:
    /**
     * @param notice what the user should know, e.g. that the search was stopped.
     */
    explicit NerReviewDialog(
        Semantics& semantics,
        const SemanticNer& ner,
        const QString& notice,
        QWidget* parent);
    NerReviewDialog(const NerReviewDialog&) = delete;
    NerReviewDialog(const NerReviewDialog&&) = delete;
    NerReviewDialog& operator=(const NerReviewDialog&) = delete;
    NerReviewDialog& operator=(const NerReviewDialog&&) = delete;
    ~NerReviewDialog() override = default;

    std::vector<NerEntity> getAccepted() const;
    std::vector<NerEntity> getRejected() const;
    /**
     * @brief Class whose prompt the user wants to improve, empty if there is none.
     */
    const std::string& getClassToImprove() const { return classToImprove; }

private:
    void showRow(int row);
    /**
     * @brief Show details of the current row.
     */
    void showDetails();
    void checkAll(bool checked);
    void updateButtons();
    /**
     * @brief Current row, nullptr if there is none.
     */
    Row* current();
};

}
#endif // M8RUI_NER_REVIEW_DIALOG_H
