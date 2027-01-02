/*
 semantics_presenter.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTICS_PRESENTER_H
#define M8RUI_SEMANTICS_PRESENTER_H

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <QtWidgets>
#include <QtConcurrent/QtConcurrent>

#include "../../../../lib/src/mind/mind.h"
#include "../../../../lib/src/mind/semantics/semantic_ner.h"

#include "ner_dialog.h"
#include "ontology_dialog.h"
#include "semantic_query_dialog.h"

namespace m8r {

class MainWindowPresenter;
class MainWindowView;
class OrlojPresenter;
class StatusBarPresenter;

/**
 * @brief Actions of semantic memory: queries, Ontology, suggestions and NER.
 *
 * It also runs every request to Wingman and Wikidata: just one can run at a time.
 */
class SemanticsPresenter : public QObject
{
    Q_OBJECT

private:
    MainWindowPresenter* mwp;
    MainWindowView& view;
    Mind* mind;
    Configuration& config;

    SemanticQueryDialog* semanticQueryDialog;
    OntologyDialog* ontologyDialog;

    // what is sent to Wingman: text of Notes, or just their names
    enum class SentToWingman { TEXT, NAMES };
    // did the user approve it - by provider
    std::map<std::pair<std::string, SentToWingman>, bool> remoteProviderAnswers;
    // the running Wingman request, set stop to true to abort it (null if nothing runs)
    QFuture<CommandWingmanChat> wingmanRequest;
    std::shared_ptr<std::atomic<bool>> stopWingman;

public:
    explicit SemanticsPresenter(MainWindowPresenter* mwp);
    SemanticsPresenter(const SemanticsPresenter&) = delete;
    SemanticsPresenter(const SemanticsPresenter&&) = delete;
    SemanticsPresenter& operator=(const SemanticsPresenter&) = delete;
    SemanticsPresenter& operator=(const SemanticsPresenter&&) = delete;

    /**
     * @brief Show which Wingman is configured.
     */
    void refreshWingman();
    /**
     * @brief Make O the only Ontology Notebook, return `false` if a file can't be
     * written.
     */
    bool makeOntology(Outline* o);
    bool checkWingmanAvailability();
    /**
     * @brief Run the Wingman request in a worker thread, the UI is responsive and the
     * request can be stopped.
     * @return false if Wingman failed or was stopped (it is in the status bar and in
     * the command).
     */
    bool runWingmanRequest(CommandWingmanChat& command);
    /**
     * @brief The running request uses Mind, it must end before Mind is changed.
     */
    void stopWingmanAndWait();

public slots:
    void doActionSemanticQuery(const QString& query=QString{});
    void doActionViewOntology();
    void slotOntologyCreate();
    void slotOntologyRestore();
    void slotOntologyChoose();
    void slotOntologyDefine(const TermId& term);
    void slotOntologyNewTaxonomy();
    void slotOntologyAddThoughts();
    void slotOntologyRepair(const std::vector<OntologyFinding>& findings);
    void slotOntologyWriteAllCave();
    void slotOntologyResolve(
        const ReferenceFinding& finding,
        ReferenceDecision decision,
        const SemanticTarget& target);
    void slotOntologyReview(
        const std::vector<SemanticSuggestion>& suggestions, bool accepted);
    /**
     * @brief Abort the running Wingman request (if any) - it ends within a second or
     * so.
     */
    void slotStopWingman();
    void doActionSuggestMissingValues();
    void doActionSuggestMissingValuesOfNotebook();
    void slotAskSemantics(const QString& question);
    void doActionClassifyListItems();
    void doActionClassifyChildren();
    /**
     * @brief Suggest claims of the Note from Wikidata - the only place which connects
     * to it.
     */
    void doActionSuggestFromWikidata();
    /**
     * @brief Find names of things in the Note, or in the Notebook and all its Notes.
     */
    void doActionNoteNer();
    void doActionOutlineNer();

private:
    // they are created after this presenter
    OrlojPresenter* orloj() const;
    StatusBarPresenter* statusBar() const;
    /**
     * @brief Get the selected Note if it can be changed, tell the user why if it can't.
     */
    Note* selectedNoteToChange(const QString& title);
    bool withChangeableOntology();
    void rememberOntology(Outline* o);
    void openDefinition(Note* definition);
    /**
     * @brief Privacy first: a provider which does not run on this machine must be
     * approved. The user is asked once, the answer (yes or no) is kept until MindForger
     * is closed.
     */
    bool confirmRemoteProvider(SentToWingman content);
    /**
     * @brief Show the modal progress dialog whose button stops the running Wingman
     * request.
     */
    void showWingmanProgress(QProgressDialog& progress, const QString& title);
    /**
     * @brief Ask Wingman for missing values of the N, suggestions are added to changed.
     *
     * @return false if Wingman failed or an editor was opened (stop), true otherwise.
     */
    bool suggestMissingValues(Note* note, std::set<Outline*>& changed);
    /**
     * @brief NER: choose classes, find names, review them and save what is approved.
     */
    void runNer(const std::vector<SemanticTarget>& targets, const QString& where);
    /**
     * @brief Save what the user changed in the dialog to definitions of classes.
     */
    void saveNerChanges(NerDialog& dialog);
    /**
     * @brief Find known names and, if asked, new ones by Wingman.
     *
     * @return why the search is not complete, empty if it is.
     */
    QString findNames(
        SemanticNer& ner, const std::vector<SemanticTarget>& targets, bool wingman);
    /**
     * @brief Read the URLs in a worker thread, the user can stop it.
     *
     * @param parse returns an error, empty if the response is fine.
     * @return false if it failed or was stopped (it is in the status bar).
     */
    bool readWikidata(
        const std::vector<std::string>& urls,
        const std::function<std::string(const std::string&)>& parse);
};

}
#endif // M8RUI_SEMANTICS_PRESENTER_H
