/*
 pick_class_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_PICK_CLASS_DIALOG_H
#define M8RUI_PICK_CLASS_DIALOG_H

#include <string>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief Choose a class from the taxonomy, or name a new one and choose its parent.
 *
 * The dialog changes nothing - a new class is added to the Ontology when the claim is
 * saved.
 */
class PickClassDialog : public QDialog
{
    Q_OBJECT

private:
    static constexpr int ROLE_CLASS = Qt::UserRole + 1;

    Semantics& semantics;
    // the class is new
    bool isNew;

    QLineEdit* nameLine;
    QTreeView* tree;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QTextBrowser* details;
    QLabel* newLabel;
    QComboBox* parentCombo;
    QPushButton* newButton;
    QPushButton* chooseButton;

public:
    /**
     * @param clazz name of the class to start with, might be empty or new.
     */
    explicit PickClassDialog(
        Semantics& semantics, const std::string& clazz, QWidget* parent);
    PickClassDialog(const PickClassDialog&) = delete;
    PickClassDialog(const PickClassDialog&&) = delete;
    PickClassDialog& operator=(const PickClassDialog&) = delete;
    PickClassDialog& operator=(const PickClassDialog&&) = delete;
    ~PickClassDialog() override = default;

    /**
     * @brief Name of the chosen class.
     */
    std::string getClass() const;
    /**
     * @brief Parent of the new class - empty if there is none, or if an existing class
     * was chosen.
     */
    std::string getParentOfNew() const;

    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void fill();
    void refresh();
    std::string getSelected() const;
    std::string getTyped() const;
};

}
#endif // M8RUI_PICK_CLASS_DIALOG_H
