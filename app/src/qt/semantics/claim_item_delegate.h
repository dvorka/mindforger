/*
 claim_item_delegate.h     MindForger thinking notebook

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
#ifndef M8RUI_CLAIM_ITEM_DELEGATE_H
#define M8RUI_CLAIM_ITEM_DELEGATE_H

#include <QtWidgets>

namespace m8r {

class ClaimsPanel;

/**
 * @brief Inline editors of claims.
 *
 * - verb / key ... editable combo box w/ completion (open world - any text is accepted)
 * - value      ... editor driven by datatype from the Ontology (date, bool, enum, number, ...)
 * - object     ... line edit w/ completion of O/N CAVE IDs and names, free entities accepted
 * - confidence ... spin box 0-100% (or unspecified)
 */
class ClaimItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

private:
    ClaimsPanel* panel;

public:
    explicit ClaimItemDelegate(ClaimsPanel* panel, QObject* parent);
    ClaimItemDelegate(const ClaimItemDelegate&) = delete;
    ClaimItemDelegate(const ClaimItemDelegate&&) = delete;
    ClaimItemDelegate& operator=(const ClaimItemDelegate&) = delete;
    ClaimItemDelegate& operator=(const ClaimItemDelegate&&) = delete;
    ~ClaimItemDelegate() override = default;

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;

protected:
    /**
     * @brief Template rows show a hint (datatype, unit, values) instead of the empty value.
     */
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

private:
    QComboBox* createCombo(QWidget* parent, const QStringList& items, bool editableText) const;
    QLineEdit* createLineEdit(QWidget* parent, const QStringList& completions) const;
    bool isObject(const QModelIndex& index) const;
};

}
#endif // M8RUI_CLAIM_ITEM_DELEGATE_H
