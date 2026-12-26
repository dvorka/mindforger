/*
 ontology_terms_tab.h              MindForger thinking notebook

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
#ifndef M8RUI_ONTOLOGY_TERMS_TAB_H
#define M8RUI_ONTOLOGY_TERMS_TAB_H

#include "../../lib/src/mind/semantics/semantic_query.h"

#include "ontology_tab.h"

namespace m8r {

/**
 * @brief Relationships, attributes and classes w/ their look, description and uses.
 */
class OntologyTermsTab : public OntologyTab
{
    Q_OBJECT

private:
    enum Show {
        ALL,
        RELATIONSHIPS,
        ATTRIBUTES,
        CLASSES,
        UNDOCUMENTED,
        UNUSED,
        SHOW_COUNT
    };

    struct Row {
        TermKind kind;
        const SemanticTerm* term;
        QString tooltip;
        size_t uses;
    };

    // rows point to the vocabulary - valid while the (modal) dialog is shown
    std::vector<Row> rows;

    QButtonGroup* showButtons;
    QLineEdit* filterLine;
    QPushButton* usesButton;
    QPushButton* termButton;

public:
    explicit OntologyTermsTab(QWidget* parent);

signals:
    void signalDefine(const TermId& term);
    // find uses of the term
    void signalQuery(const QString& query);

protected:
    void fill() override;
    void onSelection() override;
    void onActivated(int row) override;

private:
    void findUses();
    void showContextMenu(const QPoint& position);
    static bool isShown(const Row& row, int show);
};

}
#endif // M8RUI_ONTOLOGY_TERMS_TAB_H
