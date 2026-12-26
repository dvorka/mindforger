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

#include <QtWidgets>

#include "ontology_notebook_tab.h"
#include "ontology_references_tab.h"
#include "ontology_suggestions_tab.h"
#include "ontology_terms_tab.h"

namespace m8r {

/**
 * @brief The place to manage the semantic memory: terms, the Ontology Notebook,
 * references and suggestions.
 *
 * Changes are made by the main window - the dialog only asks for them.
 */
class OntologyDialog : public QDialog
{
    Q_OBJECT

public:
    enum Tab { TERMS, NOTEBOOK, REFERENCES, SUGGESTIONS };

private:
    Semantics* semantics;

    QTabWidget* tabWidget;
    OntologyTermsTab* termsTab;
    OntologyNotebookTab* notebookTab;
    OntologyReferencesTab* referencesTab;
    OntologySuggestionsTab* suggestionsTab;
    QTextBrowser* helpTab;
    // the only button row: buttons of the current tab and Close
    QStackedWidget* tabButtons;
    QLabel* statusLabel;

public:
    explicit OntologyDialog(QWidget* parent);
    OntologyDialog(const OntologyDialog&) = delete;
    OntologyDialog(const OntologyDialog&&) = delete;
    OntologyDialog& operator=(const OntologyDialog&) = delete;
    OntologyDialog& operator=(const OntologyDialog&&) = delete;
    ~OntologyDialog() override = default;

    void show(Semantics* semantics, Tab tab=TERMS);
    /**
     * @brief Reload all tabs after a change.
     */
    void refresh();

signals:
    void signalCreate();
    void signalNewTaxonomy();
    void signalRestore();
    void signalChoose();
    void signalDefine(const TermId& term);
    void signalRepair(const std::vector<OntologyFinding>& findings);
    void signalResolve(
        const ReferenceFinding& finding,
        ReferenceDecision decision,
        const SemanticTarget& target);
    void signalReview(
        const std::vector<SemanticSuggestion>& suggestions, bool accepted);
    void signalNavigate(Outline* outline, Note* note);
    void signalQuery(const QString& query);

private:
    void addTab(OntologyTab* tab);
    /**
     * @brief Tab w/ a table, nullptr for the help.
     */
    OntologyTab* getTab(int index) const;
    /**
     * @brief What claims are, who creates them and which tab takes care of them when.
     */
    QString lifecycleHtml() const;
    QString helpHtml() const;
};

}
#endif // M8RUI_ONTOLOGY_DIALOG_H
