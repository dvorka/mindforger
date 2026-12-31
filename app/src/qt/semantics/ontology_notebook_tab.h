/*
 ontology_notebook_tab.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_NOTEBOOK_TAB_H
#define M8RUI_ONTOLOGY_NOTEBOOK_TAB_H

#include "ontology_tab.h"

namespace m8r {

/**
 * @brief The Ontology Notebook: which one it is, what is missing or wrong in it and its
 * repair.
 */
class OntologyNotebookTab : public OntologyTab
{
    Q_OBJECT

private:
    std::vector<OntologyFinding> findings;

    QLabel* notebookLabel;
    QPushButton* repairButton;
    QPushButton* openButton;
    QPushButton* createButton;
    QPushButton* taxonomyButton;
    QPushButton* thoughtsButton;
    QPushButton* restoreButton;
    QPushButton* chooseButton;
    QPushButton* writeButton;

public:
    explicit OntologyNotebookTab(QWidget* parent);

    int countToDo() const override;

signals:
    void signalCreate();
    void signalNewTaxonomy();
    void signalAddThoughts();
    void signalRestore();
    void signalChoose();
    void signalRepair(const std::vector<OntologyFinding>& findings);
    void signalWriteAllCave();

protected:
    void fill() override;
    void onSelection() override;
    void onActivated(int row) override;

private:
    void refreshNotebook();
    void refreshRepairButton();
    std::vector<OntologyFinding> tickedFindings() const;
};

}
#endif // M8RUI_ONTOLOGY_NOTEBOOK_TAB_H
