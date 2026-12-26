/*
 ontology_suggestions_tab.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_SUGGESTIONS_TAB_H
#define M8RUI_ONTOLOGY_SUGGESTIONS_TAB_H

#include "ontology_tab.h"

namespace m8r {

/**
 * @brief Review of machine suggestions (#suggested claims) of the repository: accept or
 * reject.
 *
 * Sorted by the claim so one decision covers a group (IS book, direction:
 * lower-is-better, ...).
 */
class OntologySuggestionsTab : public OntologyTab
{
    Q_OBJECT

private:
    std::vector<SemanticSuggestion> suggestions;

    QPushButton* acceptButton;
    QPushButton* rejectButton;

public:
    explicit OntologySuggestionsTab(QWidget* parent);

    int countToDo() const override { return static_cast<int>(suggestions.size()); }

signals:
    void signalReview(
        const std::vector<SemanticSuggestion>& suggestions, bool accepted);

protected:
    void fill() override;
    void onSelection() override;
    void onActivated(int row) override;

private:
    std::vector<SemanticSuggestion> selectedSuggestions() const;
};

}
#endif // M8RUI_ONTOLOGY_SUGGESTIONS_TAB_H
