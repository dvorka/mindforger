/*
 main_window_presenter.h     MindForger thinking notebook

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
#ifndef M8RUI_MAIN_WINDOW_PRESENTER_H
#define M8RUI_MAIN_WINDOW_PRESENTER_H

#include <chrono>
#include <functional>

#include "../../lib/src/mind/mind.h"
#include "../../lib/src/mind/ai/autolinking_preprocessor.h"
#include "../../lib/src/mind/dikw/filesystem_information.h"
#include "../../lib/src/representations/html/html_outline_representation.h"
#include "../../lib/src/representations/markdown/markdown_configuration_representation.h"
#include "../../lib/src/representations/markdown/markdown_repository_configuration_representation.h"

#include "main_window_view.h"
#include "main_menu_presenter.h"

#include "gear/async_task_notifications_distributor.h"
#include "cli_n_breadcrumbs_presenter.h"
#include "orloj_presenter.h"
#include "status_bar_presenter.h"

#include "dialogs/add_library_dialog.h"
#include "dialogs/sync_library_dialog.h"
#include "dialogs/rm_library_dialog.h"
#include "dialogs/run_tool_dialog.h"
#include "dialogs/wingman_dialog.h"
#include "dialogs/organizer_new_dialog.h"
#include "dialogs/notebook_tree_new_dialog.h"
#include "dialogs/outline_new_dialog.h"
#include "dialogs/note_new_dialog.h"
#include "dialogs/fts_dialog_presenter.h"
#include "dialogs/find_outline_by_name_dialog.h"
#include "dialogs/find_outline_by_tag_dialog.h"
#include "dialogs/find_note_by_name_dialog.h"
#include "dialogs/find_note_by_metadata_dialog.h"
#include "dialogs/find_note_by_tag_dialog.h"
#include "semantics/semantic_query_dialog.h"
#include "semantics/ner_dialog.h"
#include "semantics/ner_review_dialog.h"
#include "semantics/ontology_dialog.h"
#include "dialogs/refactor_note_to_outline_dialog.h"
#include "dialogs/scope_dialog.h"
#include "dialogs/configuration_dialog.h"
#include "dialogs/insert_image_dialog.h"
#include "dialogs/insert_link_dialog.h"
#include "dialogs/rows_and_depth_dialog.h"
#include "dialogs/new_repository_dialog.h"
#include "dialogs/new_file_dialog.h"
#include "dialogs/terminal_dialog.h"
#include "dialogs/export_csv_file_dialog.h"
#include "dialogs/export_file_dialog.h"
#include "dialogs/emojis_dialog.h"

#include <QtWidgets>
#include <QtConcurrent/QtConcurrent>
#include <QPointer>

namespace m8r {

class MainWindowView;
class MainMenuPresenter;
class CliAndBreadcrumbsPresenter;
class OrlojPresenter;
class StatusBarPresenter;
class AsyncTaskNotificationsDistributor;
class NerMainWindowWorkerThread;
class FtsDialog;
class FtsDialogPresenter;

/**
 * @brief MindForger main window presenter.
 *
 * Main window presenter:
 *
 * * Provides index of all UI presenters.
 * * Hosts cross component signals definitions.
 * * Implements core UI application logic for other presenters and views.
 *
 * This class is used to demonstrate MindForger's MVP frontend architecture
 * and code conventions.
 *
 */
// TODO rename to AppWindowPresenter
class MainWindowPresenter : public QObject
{
    Q_OBJECT

    static QString NEW_MD_FILE_TITLE;
    static QString NEW_MD_FILE_EXTENSION;
    static QString EXPORT_O_TO_HTML_TITLE;
    static QString EXPORT_O_TO_HTML_EXTENSION;

private:
    MainWindowView& view;

    Configuration& config;
    Mind* mind;

    AsyncTaskNotificationsDistributor* distributor;

    MarkdownOutlineRepresentation* mdRepresentation;
    HtmlOutlineRepresentation* htmlRepresentation;
    MarkdownConfigurationRepresentation* mdConfigRepresentation;
    MarkdownRepositoryConfigurationRepresentation* mdRepositoryConfigRepresentation;
    MarkdownDocumentRepresentation* mdDocumentRepresentation;

    MainMenuPresenter* mainMenu;
    CliAndBreadcrumbsPresenter* cli;
    OrlojPresenter* orloj;
    StatusBarPresenter* statusBar;

    AddLibraryDialog* newLibraryDialog;
    SyncLibraryDialog* syncLibraryDialog;
    RemoveLibraryDialog* rmLibraryDialog;
    RunToolDialog* runToolDialog;
    WingmanDialog* wingmanDialog;
    ScopeDialog* scopeDialog;
    OrganizerNewDialog* newOrganizerDialog;
    NotebookTreeNewDialog* newNotebookTreeDialog;
    OutlineNewDialog* newOutlineDialog;
    NoteNewDialog* newNoteDialog;
    FtsDialog* ftsDialog;
    FtsDialogPresenter* ftsDialogPresenter;
    FindOutlineByNameDialog* findOutlineByNameDialog;
    FindOutlineByNameDialog* findThingByNameDialog;
    FindOutlineByNameDialog* findTagByNameDialog;
    FindOutlineByNameDialog* findOutlineForNotebookTreeDialog;
    FindNoteByNameDialog* findNoteByNameDialog;
    FindNoteByNameDialog* moveNoteUnderDialog;
    FindNoteByNameDialog* shortcutTargetDialog;
    FindNoteByMetadataDialog* findNoteByMetadataDialog;
    FindOutlineByTagDialog* findOutlineByTagDialog;
    FindNoteByTagDialog* findNoteByTagDialog;
    SemanticQueryDialog* semanticQueryDialog;

    // what is sent to Wingman: text of Notes, or just their names
    enum class SentToWingman { TEXT, NAMES };
    // did the user approve it - by provider
    std::map<std::pair<std::string, SentToWingman>, bool> remoteProviderAnswers;
    // the running Wingman request, set stop to true to abort it (null if nothing runs)
    QFuture<CommandWingmanChat> wingmanRequest;
    std::shared_ptr<std::atomic<bool>> stopWingman;
    // files which could not be saved and the user does not know about them yet
    QStringList unsavedFiles;
    OntologyDialog* ontologyDialog;
    RefactorNoteToOutlineDialog* refactorNoteToOutlineDialog;
    ConfigurationDialog* configDialog;
    TerminalDialog* terminalDialog;
    InsertImageDialog* insertImageDialog;
    InsertLinkDialog* insertLinkDialog;
    RowsAndDepthDialog* rowsAndDepthDialog;
    NewRepositoryDialog* newRepositoryDialog;
    NewFileDialog* newFileDialog;
    ExportFileDialog* exportOutlineToHtmlDialog;
    ExportFileDialog* exportOutlineToMarkdownDialog;
    ExportCsvFileDialog* exportMemoryToCsvDialog;
    EmojisDialog* emojisDialog;

    // last name/description input (QLineEdit/QTextEdit/QPlainTextEdit) which
    // had focus - used as the target for emojisDialog's emojiSelected()
    QPointer<QWidget> lastFocusedTextInput;

public:
    explicit MainWindowPresenter(MainWindowView& view);
    MainWindowPresenter(const MainWindowPresenter&) = delete;
    MainWindowPresenter(const MainWindowPresenter&&) = delete;
    MainWindowPresenter& operator =(const MainWindowPresenter&) = delete;
    MainWindowPresenter& operator =(const MainWindowPresenter&&) = delete;
    ~MainWindowPresenter();

    // this presenter view
    MainWindowView& getView() const { return view; }
    const Configuration& getConfiguration() const { return config; }
    MarkdownOutlineRepresentation* getMarkdownRepresentation() const { return mdRepresentation; }
    MarkdownConfigurationRepresentation* getConfigRepresentation() const { return mdConfigRepresentation; }
    HtmlOutlineRepresentation* getHtmlRepresentation() const { return htmlRepresentation; }
    AsyncTaskNotificationsDistributor* getDistributor() const { return distributor; }

    // presenters
    CliAndBreadcrumbsPresenter* getCli() { return cli; }
    OrlojPresenter* getOrloj() const { return orloj; }
    MainMenuPresenter* getMainMenu() const { return mainMenu; }
    StatusBarPresenter* getStatusBar() const { return statusBar; }

    // function
    Mind* getMind() const { return mind; }

    // hey hello!
    void showInitialView();

    // N view
    void handleNoteViewLinkClicked(const QUrl& url);

public slots:
    // mind
#ifdef DO_MF_DEBUG
    void doActionMindHack();
#endif
    // wingman: dialog
    void handleActionWingman(bool showDialog=true);
    void slotRunWingmanFromDialog(bool showDialog=false);
    void slotWingmanAppendFromDialog();
    void slotWingmanReplaceFromDialog();
    // workspace
    void doActionMindNewRepository();
    void handleMindNewRepository();
    void doActionMindNewFile();
    void handleMindNewFile();
    void doActionMindThink();
    void doActionMindSleep();
    void doActionMindToggleThink();
    void doActionMindToggleSemantics();
    void doActionShowNextTab();
    void doActionMindToggleAutolink();
    void doActionMindLearnRepository();
    void doActionMindLearnFile();
    void doActionMindRelearn(QString path);
    void doActionMindTimeTagScope();
    void handleMindScope();
    void doActionMindPreferences();
    void handleMindPreferences();
    void doActionMindRemember();
    void doActionMindSnapshot();
    void doActionMindCsvExport();
    void handleMindCsvExport();
    void handleMindCsvExportFinished(bool success, QString message);
    void doActionExit();
    // recall
    void doActionFts();
    void doFts(const QString& pattern, bool doSearch=false);
    void doActionFindOutlineByName(const std::string& phrase="");
    void handleFindOutlineByName();
    void doActionFindTagByName();
    void handleFindTagByName();
    void handleFindThingByName();
    void doActionFindNoteByName();
    void handleFindNoteByName();
    void doActionFindNoteByMetadata();
    void handleFindNoteByMetadata();
    void doActionSemanticQuery(const QString& query=QString{});
    void slotOntologyCreate();
    void slotOntologyNewTaxonomy();
    void slotOntologyAddThoughts();
    void slotOntologyRestore();
    void slotOntologyChoose();
    void slotOntologyDefine(const TermId& term);
    void slotOntologyWriteAllCave();
    void slotOntologyRepair(const std::vector<OntologyFinding>& findings);
    void slotOntologyResolve(
        const ReferenceFinding& finding,
        ReferenceDecision decision,
        const SemanticTarget& target);
    void slotOntologyReview(
        const std::vector<SemanticSuggestion>& suggestions, bool accepted);
    void doActionSuggestMissingValues();
    void doActionSuggestMissingValuesOfNotebook();
    void slotAskSemantics(const QString& question);
    /**
     * @brief Abort the running Wingman request (if any) - it ends within a second or
     * so.
     */
    void slotStopWingman();
    void slotShowUnsavedFiles();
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
    /**
     * @brief Open O/N found by semantics (query, relationship) - unless O/N is being
     * edited.
     */
    void showFoundThing(Outline* outline, Note* note);
    void doActionFindOutlineByTag(const std::string& tag="");
    void handleFindOutlineByTag();
    void doActionFindNoteByTag();
    void doTriggerFindNoteByTag(const m8r::Tag* tag);
    void doSwitchFindByTagDialog(bool toFindNotesByTag);
    void handleFindNoteByTag();
    // view
    void sortAndSaveOrganizersConfig();
    void doActionViewOrganizers();
    void doActionViewOrganizer();
    void doActionViewTagCloud();
    bool doActionViewHome();
    void doActionViewHomeShelf();
    void doActionViewOutlines();
    void doActionViewNotebookTrees();
    void doActionViewRecentNotes();
    void doActionViewKnowledgeGraphNavigator();
    void doActionViewOntology();
    void doActionCli();
    void doActionViewTerminal();
    void doActionViewLimbo();
    void doActionViewDistractionFree();
    void doActionViewFullscreen();
    // library
    void doActionLibraryNew();
    void handleNewLibrary();
    void doActionLibrarySync();
    void doActionLibraryOrphans();
    void doActionLibraryDeprecateOrphanOs();
    void handleSyncLibrary();
    void doActionLibraryRm();
    void handleRmLibrary();
    // organizer
    void doActionOrganizerNew();
    void handleCreateOrganizer();
    void doActionOrganizerEdit();
    void doActionOrganizerClone();
    void doActionOrganizerFocusToNextVisibleQuadrant();
    void doActionOrganizerFocusToPreviousVisibleQuadrant();
    void doActionOrganizerMoveNoteToNextVisibleQuadrant(Note* note);
    void doActionOrganizerMoveNoteToPreviousVisibleQuadrant(Note* note);
    void doActionOrganizerForget();
    // notebook tree
    void doActionNotebookTreeNew();
    void handleCreateOrRenameNotebookTree();
    void doActionNotebookTreeRename();
    void doActionNotebookTreeHome();
    void doActionNotebookTreeDelete();
    void doActionNotebookTreeAddOutline();
    void handleNotebookTreeAddOutlineChoice();
    void doActionNotebookTreeRemoveEntry();
    // format
    void doActionFormatBold();
    void doActionFormatItalic();
    void doActionFormatCode();
    void doActionFormatComment();
    void doActionFormatMath();
    void doActionFormatMathFrac();
    void doActionFormatMathSum();
    void doActionFormatMathInt();
    void doActionFormatMathIiint();
    void doActionFormatMathAlpha();
    void doActionFormatMathBeta();
    void doActionFormatMathDelta();
    void doActionFormatMathGama();
    void doActionFormatMathText();
    void doActionFormatMathBar();
    void doActionFormatMathHat();
    void doActionFormatMathDot();
    void doActionFormatMathOverrightarrow();
    void doActionFormatMathCup();
    void doActionFormatMathCap();
    void doActionFormatMathEmptyset();
    void doActionFormatMathIn();
    void doActionFormatMathNotin();
    void doActionFormatMathSqrt();
    void doActionFormatStrikethrough();
    void doActionFormatKeyboard();
    void handleRowsAndDepth();
    void doActionFormatListBullet();
    void doActionFormatListNumber();
    void doActionFormatListTask();
    void doActionFormatListTaskItem();
    void doActionFormatToc(bool withTags);
    void doActionFormatTocWithTags();
    void doActionFormatTocWithoutTags();
    void doActionFormatTimestamp();
    void doActionFormatCodeBlock();
    void doActionFormatMathBlock();
    void doActionFormatDiagramBlock();
    void doActionFormatDiagramPie();
    void doActionFormatDiagramFlow();
    void doActionFormatDiagramClass();
    void doActionFormatDiagramState();
    void doActionFormatDiagramGantt();
    void doActionFormatDiagramSequence();
    void doActionFormatBlockquote();
    void doActionFormatLinkOrImage(QString link);
    void doActionFormatLink();
    void handleFormatLink();
    void doActionFormatImage();
    void injectImageLinkToEditor(const QString& path, const QString& alternateText);
    void handleFormatImage();
    void doActionFormatTable();
    void doActionFormatHr();
    // Outline
    void doActionOutlineNew();
    void doActionOutlineOrNoteNew();
    void doActionOutlineEdit();
    void handleOutlineNew();
    void doActionOutlineClone();
    void doActionOutlineHome();
    void doActionOutlineOntology();
    void doActionOutlineForget();
    void doActionOutlineHtmlExport();
    void handleOutlineHtmlExport();
    void doActionOutlineMarkdownExport();
    void handleOutlineMarkdownExport();
    void doActionOutlineTWikiImport();
    bool checkWingmanAvailability();
    void handleWingmanMenuAction(const std::string& prompt);
    void doActionWingmanOSummarize() { handleWingmanMenuAction(PROMPT_SUMMARIZE); }
    void doActionWingmanOExplain() { handleWingmanMenuAction(PROMPT_EXPLAIN_LIKE_5); }
    void doActionWingmanOFind() { handleWingmanMenuAction(PROMPT_FIND_TASKS); }

    void doActionWingmanNSummarize() { handleWingmanMenuAction(PROMPT_SUMMARIZE); }
    void doActionWingmanNFixGrammar() { handleWingmanMenuAction(PROMPT_FIND_GRAMMAR); }
    void doActionWingmanNRewrite() { handleWingmanMenuAction(PROMPT_TRANSLATE_EN); }

    void doActionWingmanEFixGrammar() { handleWingmanMenuAction(PROMPT_FIX_GRAMMAR); }
    void doActionWingmanEExplain() { handleWingmanMenuAction(PROMPT_EXPLAIN_LIKE_5_TXT); }
    void doActionWingmanEFinishText() { handleWingmanMenuAction(PROMPT_COMPLETE_TEXT); }
    void doActionWingmanERewriteText() { handleWingmanMenuAction(PROMPT_REWRITE_FORMALLY); }

    // Note
    void doActionNoteNew();
    /**
     * @brief O/N editor would overwrite changes made elsewhere: show error and return
     * `false` if it is open.
     */
    bool withoutOpenEditor();
    /**
     * @brief Get the selected Note if it can be changed, tell the user why if it can't.
     */
    Note* selectedNoteToChange(const QString& title);
    bool withChangeableOntology();
    /**
     * @brief Show or hide semantic memory in the menu and toolbar.
     */
    void showFacetMindSemantics();
    void rememberOntology(Outline* o);
    void openDefinition(Note* definition);
    /**
     * @brief Make O the only Ontology Notebook, return `false` if a file can't be
     * written.
     */
    bool makeOntology(Outline* o);
    bool withWriteableOutline(const std::string& outlineKey);
    void handleNoteNew();
    void doActionChooseShortcutTarget();
    void handleShortcutTarget();
    void doActionNoteShortcutTarget();
    void doActionNoteHoist();
    void doActionOutlineOrNoteEdit();
    void doActionOutlineShow();
    void doActionNoteEdit();
    void doActionNoteExternalEdit();
    void selectNoteInOutlineTree(Note* note, Outline::Patch& patch, bool onUp);
    void doActionNoteFirst();
    void doActionNoteUp();
    void doActionNotePromote();
    void doActionNoteDemote();
    void doActionNoteDown();
    void doActionNoteLast();
    void doActionNoteMoveUnder();
    void handleNoteMoveUnder();
    void doActionNoteClone();
    void doActionNoteExtract();
    void doActionRefactorNoteToOutline();
    void handleRefactorNoteToOutline();
    void doActionNoteLeave();
    void doActionNoteForget();
    // edit
    void doActionEditFind();
    void doActionEditFindAgain();
    void doActionEditWordWrapToggle();
    void doActionEditRewrapParagraph();
    void doActionEditSortLines();
    void doActionEditPasteImageData(QImage image);
    void doActionRunToolDialogAnywhere();
    void doActionOpenRunToolDialog(QString& phrase, QString& toolId, bool showDialog=true);
    void handleRunTool();
    void doActionToggleLiveNotePreview();
    void doActionNameDescFocusSwap();
    void doActionSpellCheck();
    // help
    void doActionHelpDocumentation();
    void doActionHelpWeb();
    void doActionHelpMarkdown();
    void doActionHelpMathLivePreview();
    void doActionHelpMathQuickReference();
    void doActionHelpDiagrams();
    void doActionHelpReportBug();
    void doActionHelpCheckForUpdates();
    void doActionEmojisDialog();
    void doActionHelpAboutMindForger();
    void doActionHelpSponsor();

    void slotHandleFts();
    void slotMainToolbarVisibilityChanged(bool visibility);
    void slotApplicationFocusChanged(QWidget* old, QWidget* now);
    void slotInsertEmoji(const QString& c);

private:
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
     * @brief Find known names and, if asked, new ones by Wingman.
     *
     * @return why the search is not complete, empty if it is.
     */
    QString findNames(
        SemanticNer& ner, const std::vector<SemanticTarget>& targets, bool wingman);
    /**
     * @brief Save what the user changed in the dialog to definitions of classes.
     */
    void saveNerChanges(NerDialog& dialog);
    /**
     * @brief Privacy first: a provider which does not run on this machine must be
     * approved. The user is asked once, the answer (yes or no) is kept until MindForger
     * is closed.
     */
    bool confirmRemoteProvider(SentToWingman content);
    /**
     * @brief Run the Wingman request in a worker thread, the UI is responsive and the
     * request can be stopped.
     * @return false if Wingman failed or was stopped (it is in the status bar and in
     * the command).
     */
    bool runWingmanRequest(CommandWingmanChat& command);
    /**
     * @brief Read the URLs in a worker thread, the user can stop it.
     *
     * @param parse returns an error, empty if the response is fine.
     * @return false if it failed or was stopped (it is in the status bar).
     */
    bool readWikidata(
        const std::vector<std::string>& urls,
        const std::function<std::string(const std::string&)>& parse);
    /**
     * @brief Show the modal progress dialog whose button stops the running Wingman
     * request.
     */
    void showWingmanProgress(QProgressDialog& progress, const QString& title);
    void injectMarkdownText(const QString& text, bool newline=false, int offset=0);
    void injectDiagramBlock(const QString& diagramText);
    void copyLinkOrImageToRepository(const std::string& srcPath, QString& path);

    void statusInfoPreviewFlickering();

    /**
     * @brief Get Notes to be searched by Find Note by... dialogs.
     *
     * @return opened Notebook which scopes the search to its Notes, nullptr if all Notes are searched.
     */
    Outline* getFindNotesScope(std::vector<Note*>& notes);
    /**
     * @brief Show Note chosen in a Find Note by... dialog.
     */
    void showFoundNote(Note* note);
};

}

#endif // M8RUI_MAIN_WINDOW_PRESENTER_H
