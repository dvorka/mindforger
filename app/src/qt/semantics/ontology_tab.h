/*
 ontology_tab.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_TAB_H
#define M8RUI_ONTOLOGY_TAB_H

#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief Tab of the Ontology dialog: short help, table and details of the selected row.
 *
 * Tabs look and behave the same: long texts are elided in the table and readable in the
 * details, buttons are in the only button row of the dialog. Tabs only ask for changes
 * (signals), the main window makes them.
 */
class OntologyTab : public QWidget
{
    Q_OBJECT

private:
    // the column which takes the space left by other columns
    const int stretchColumn;
    std::vector<QPushButton*> buttons;
    QString status;

protected:
    Semantics* semantics;
    QVBoxLayout* top;
    QVBoxLayout* bottom;
    QTableView* table;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QTextBrowser* details;

public:
    explicit OntologyTab(
        const QString& help,
        const QStringList& columns,
        int stretchColumn,
        QWidget* parent);
    OntologyTab(const OntologyTab&) = delete;
    OntologyTab(const OntologyTab&&) = delete;
    OntologyTab& operator=(const OntologyTab&) = delete;
    OntologyTab& operator=(const OntologyTab&&) = delete;
    ~OntologyTab() override = default;

    /**
     * @brief Reload rows after a change.
     */
    void refresh(Semantics* semantics);
    /**
     * @brief Number of things which wait for the user - shown in the title of the tab.
     */
    virtual int countToDo() const { return 0; }
    const std::vector<QPushButton*>& getButtons() const { return buttons; }
    const QString& getStatus() const { return status; }

signals:
    void signalNavigate(Outline* outline, Note* note);
    void signalStatus(const QString& status);

protected:
    /**
     * @brief Fill the table using addRow().
     */
    virtual void fill() = 0;
    /**
     * @brief Selection was changed: show details, enable buttons.
     */
    virtual void onSelection() = 0;
    virtual void onActivated(int row) = 0;

    /**
     * @param row index of the data shown by the row.
     */
    void addRow(
        int row,
        const QList<QStandardItem*>& items,
        const QString& tooltip = QString{});
    /**
     * @brief Selected rows (indices of the data).
     */
    std::vector<int> selectedRows() const;
    /**
     * @brief The first selected row, -1 if nothing is selected.
     */
    int selectedRow() const;
    QPushButton* addButton(const QString& text, const QString& tooltip=QString{});
    void setStatus(const QString& status);
};

}
#endif // M8RUI_ONTOLOGY_TAB_H
