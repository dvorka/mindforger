/*
 ontology_references_tab.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_REFERENCES_TAB_H
#define M8RUI_ONTOLOGY_REFERENCES_TAB_H

#include "ontology_tab.h"

namespace m8r {

/**
 * @brief References and claims which MindForger can't safely attach - the user decides.
 */
class OntologyReferencesTab : public OntologyTab
{
    Q_OBJECT

private:
    struct Choice {
        QString title;
        ReferenceDecision decision;
        SemanticTarget target;
    };

    std::vector<ReferenceFinding> findings;
    // choices of the selected finding, the first item of the combo box is "decide
    // later"
    std::vector<Choice> choices;

    QComboBox* decisionCombo;
    QPushButton* applyButton;
    QPushButton* openButton;

public:
    explicit OntologyReferencesTab(QWidget* parent);

    int countToDo() const override { return static_cast<int>(findings.size()); }

signals:
    void signalResolve(
        const ReferenceFinding& finding,
        ReferenceDecision decision,
        const SemanticTarget& target);

protected:
    void fill() override;
    void onSelection() override;
    void onActivated(int row) override;

private:
    const Choice* chosen() const;
    void showDetails();
    static std::vector<Choice> choicesOf(const ReferenceFinding& finding);
};

}
#endif // M8RUI_ONTOLOGY_REFERENCES_TAB_H
