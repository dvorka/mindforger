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
    enum Tab { TERMS, ONTOLOGY, REFERENCES, SUGGESTIONS };

private:
    Semantics* semantics;

    QTabWidget* tabWidget;
    // References and Suggestions
    QTabWidget* claimsTab;
    OntologyTermsTab* termsTab;
    OntologyNotebookTab* notebookTab;
    OntologyReferencesTab* referencesTab;
    OntologySuggestionsTab* suggestionsTab;
    QWidget* actionsTab;
    QTextBrowser* helpTab;
    // the only button row: buttons of the current tab (Tab, the last row is empty) and
    // Close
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
    /**
     * @brief Show the result of an action until the tab is changed.
     */
    void showStatus(const QString& status) { statusLabel->setText(status); }

signals:
    void signalWriteAllCave();
    void signalCreate();
    void signalNewTaxonomy();
    void signalAddThoughts();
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
    void addTab(QTabWidget* parent, OntologyTab* tab);
    QWidget* createActionsTab();
    /**
     * @brief Tabs w/ a table in the order of Tab.
     */
    std::vector<OntologyTab*> getTabs() const
    { return {termsTab, notebookTab, referencesTab, suggestionsTab}; }
    /**
     * @brief Show buttons and status of the current tab.
     */
    void onTabChanged();
    /**
     * @brief What claims are, who creates them and which tab takes care of them when.
     */
    QString lifecycleHtml() const;
    QString helpHtml() const;
};

}
#endif // M8RUI_ONTOLOGY_DIALOG_H
