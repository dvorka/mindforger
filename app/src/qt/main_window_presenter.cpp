/*
 main_window_presenter.cpp     MindForger thinking notebook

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
#include "main_window_presenter.h"

#include "semantics/term_look.h"

#include "../../lib/src/mind/semantics/cave_id.h"
#include "../../lib/src/mind/semantics/semantic_suggester.h"
#include "../../lib/src/mind/semantics/wikidata.h"
#include "../../lib/src/gear/http_utils.h"

#include <set>

#include <QShortcut>

#include "kanban_column_presenter.h"

using namespace std;
using namespace m8r::filesystem;

namespace m8r {

namespace {

/**
 * @brief Model and provider of Wingman, and whether requests leave this machine.
 */
QString wingmanName(const LlmProviderConfig* provider)
{
    if(!provider) {
        return QObject::tr("not configured");
    }
    QString name = QString::fromStdString(provider->displayName);
    const QString model = QString::fromStdString(provider->llmModel);
    // the name usually has the model in it
    if(!name.contains(model)) name = QString{"%1 (%2)"}.arg(model, name);
    return provider->isLocal() ? QObject::tr("%1 - runs on this machine").arg(name)
                               : QObject::tr("%1 - remote").arg(name);
}

} // anonymous namespace

MainWindowPresenter::MainWindowPresenter(MainWindowView& view)
    : view(view),
      config(Configuration::getInstance())
{
    mind = new Mind{config};
    mind->remind().setSaveErrorHandler([this](const string& path) {
        // once for all files, and after the action which saves them is finished
        if(unsavedFiles.isEmpty()) {
            QMetaObject::invokeMethod(
                this, "slotShowUnsavedFiles", Qt::QueuedConnection);
        }
        const QString file = QString::fromStdString(path);
        if(!unsavedFiles.contains(file)) unsavedFiles << file;
    });

    // representations
    this->htmlRepresentation
        = mind->getHtmlRepresentation();
    this->mdRepresentation
        = &htmlRepresentation->getMarkdownRepresentation();
    this->mdConfigRepresentation
        = new MarkdownConfigurationRepresentation{};
    this->mdRepositoryConfigRepresentation
        = new MarkdownRepositoryConfigurationRepresentation{};
    this->mdDocumentRepresentation
        = new MarkdownDocumentRepresentation{mind->getOntology()};

    // assemble presenters w/ UI
    statusBar = new StatusBarPresenter{view.getStatusBar(), mind};
    mainMenu = new MainMenuPresenter{
        this}; view.getOrloj()->setMainMenu(mainMenu->getView());
    cli = new CliAndBreadcrumbsPresenter{this, view.getCli(), mind};
    orloj = new OrlojPresenter{this, view.getOrloj(), mind};
    mainMenu->connectNavigator(orloj->getNavigator());

    // initialize components
    newLibraryDialog = new AddLibraryDialog{&view};
    syncLibraryDialog = new SyncLibraryDialog{&view};
    rmLibraryDialog = new RemoveLibraryDialog(&view);
    runToolDialog = new RunToolDialog{&view};
    wingmanDialog = new WingmanDialog{&view};
    scopeDialog = new ScopeDialog{mind->getOntology(), &view};
    newOrganizerDialog = new OrganizerNewDialog{mind->getOntology(), &view};
    newNotebookTreeDialog = new NotebookTreeNewDialog{&view};
    findOutlineForNotebookTreeDialog = new FindOutlineByNameDialog{&view};
    newOutlineDialog = new OutlineNewDialog{mind->getOntology(), &view};
    newNoteDialog = new NoteNewDialog{mind->remind().getOntology(), &view};
    ftsDialog = new FtsDialog{&view};
    ftsDialogPresenter = new FtsDialogPresenter(ftsDialog, mind, orloj);
    findOutlineByNameDialog = new FindOutlineByNameDialog{&view};
    findThingByNameDialog = new FindOutlineByNameDialog{&view};
    findTagByNameDialog = new FindOutlineByNameDialog{&view};
    findTagByNameDialog->setWindowTitle(tr("Find Tag by Name"));
    findNoteByNameDialog = new FindNoteByNameDialog{&view};
    moveNoteUnderDialog = new FindNoteByNameDialog{&view};
    moveNoteUnderDialog->setWindowTitle(tr("Move Note Under Note"));
    moveNoteUnderDialog->getFindButton()->setText(tr("&Move"));
    shortcutTargetDialog = new FindNoteByNameDialog{newNoteDialog};
    shortcutTargetDialog->setWindowTitle(tr("Choose Shortcut Target"));
    shortcutTargetDialog->getFindButton()->setText(tr("C&hoose"));
    findNoteByMetadataDialog = new FindNoteByMetadataDialog{&view};
    findOutlineByTagDialog = new FindOutlineByTagDialog{
        mind->remind().getOntology(), &view};
    findNoteByTagDialog = new FindNoteByTagDialog{mind->remind().getOntology(), &view};
    semanticQueryDialog = new SemanticQueryDialog{&view};
    ontologyDialog = new OntologyDialog{&view};
    refactorNoteToOutlineDialog = new RefactorNoteToOutlineDialog{&view};
    configDialog = new ConfigurationDialog{&view};
    terminalDialog = new TerminalDialog{&view};
    insertImageDialog = new InsertImageDialog{&view};
    insertLinkDialog = new InsertLinkDialog{&view};
    rowsAndDepthDialog = new RowsAndDepthDialog(&view);
    newRepositoryDialog = new NewRepositoryDialog(&view);
    newFileDialog = new NewFileDialog(&view);
    exportOutlineToHtmlDialog
       = new ExportFileDialog(
             tr("Export Notebook to HTML"),
             tr("Export"),
             QString::fromStdString(File::EXTENSION_HTML),
             &view
    );
    exportOutlineToMarkdownDialog
       = new ExportFileDialog(
             tr("Export Notebook to Markdown"),
             tr("Export"),
             QString::fromStdString(File::EXTENSION_MD_MD),
             &view
    );
    exportMemoryToCsvDialog
       = new ExportCsvFileDialog(
             tr("Export Memory to CSV"),
             tr("Export"),
             QString::fromStdString(File::EXTENSION_CSV),
             &view
    );
    emojisDialog = new EmojisDialog{&view};

    // show/hide widgets based on configuration
    handleMindPreferences();

    // wire signals
    // not a menu action: View menu (and shortcuts of its actions) is disabled in the
    // editor; created once - 2 shortcuts w/ the same key are ambiguous and don't work
    QObject::connect(
        new QShortcut{ClaimsPanel::nextTabShortcut(), &view}, SIGNAL(activated()),
        this, SLOT(doActionShowNextTab()));
    QObject::connect(
        wingmanDialog, SIGNAL(signalRunWingman()),
        this, SLOT(slotRunWingmanFromDialog()));
    QObject::connect(
        wingmanDialog->getAppendButton(), SIGNAL(clicked()),
        this, SLOT(slotWingmanAppendFromDialog()));
    QObject::connect(
        wingmanDialog->getReplaceButton(), SIGNAL(clicked()),
        this, SLOT(slotWingmanReplaceFromDialog()));
    QObject::connect(
        // TODO remove / comment
        runToolDialog->getRunButton(), SIGNAL(clicked()),
        this, SLOT(handleRunTool()));
    QObject::connect(
        newLibraryDialog->getCreateButton(), SIGNAL(clicked()),
        this, SLOT(handleNewLibrary()));
    QObject::connect(
        syncLibraryDialog->getSyncButton(), SIGNAL(clicked()),
        this, SLOT(handleSyncLibrary()));
    QObject::connect(
        rmLibraryDialog->getRemoveButton(), SIGNAL(clicked()),
        this, SLOT(handleRmLibrary()));
    QObject::connect(
        scopeDialog->getSetButton(), SIGNAL(clicked()), this, SLOT(handleMindScope()));
    QObject::connect(
        newOutlineDialog, SIGNAL(accepted()), this, SLOT(handleOutlineNew()));
    QObject::connect(
        newNoteDialog, SIGNAL(accepted()),
        this, SLOT(handleNoteNew()));
    QObject::connect(
        newNoteDialog->getEmojisButton(), SIGNAL(clicked()),
        this, SLOT(doActionEmojisDialog()));
    QObject::connect(
        newOutlineDialog->getEmojisButton(), SIGNAL(clicked()),
        this, SLOT(doActionEmojisDialog()));
    QObject::connect(
        emojisDialog, SIGNAL(emojiSelected(QString)),
        this, SLOT(slotInsertEmoji(QString)));
    QObject::connect(
        qApp, SIGNAL(focusChanged(QWidget*,QWidget*)),
        this, SLOT(slotApplicationFocusChanged(QWidget*,QWidget*)));
    QObject::connect(
        findOutlineByNameDialog, SIGNAL(searchFinished()), this, SLOT(handleFindOutlineByName()));
    QObject::connect(
        findThingByNameDialog, SIGNAL(searchFinished()), this, SLOT(handleFindThingByName()));
    QObject::connect(
        findTagByNameDialog, SIGNAL(searchFinished()),
        this, SLOT(handleFindTagByName()));
    QObject::connect(
        orloj->getNavigator(), SIGNAL(signalFindOutline()),
        this, SLOT(doActionFindOutlineByName()));
    QObject::connect(
        orloj->getNavigator(), SIGNAL(signalFindNote()),
        this, SLOT(doActionFindNoteByName()));
    QObject::connect(
        orloj->getNavigator(), SIGNAL(signalFindTag()),
        this, SLOT(doActionFindTagByName()));
    QObject::connect(
        findNoteByNameDialog, SIGNAL(searchFinished()), this, SLOT(handleFindNoteByName()));
    QObject::connect(
        moveNoteUnderDialog, SIGNAL(searchFinished()), this,
        SLOT(handleNoteMoveUnder()));
    QObject::connect(
        shortcutTargetDialog, SIGNAL(searchFinished()), this,
        SLOT(handleShortcutTarget()));
    QObject::connect(
        newNoteDialog, SIGNAL(signalChooseShortcutTarget()),
        this, SLOT(doActionChooseShortcutTarget()));
    QObject::connect(
        findNoteByMetadataDialog, SIGNAL(searchFinished()), this, SLOT(handleFindNoteByMetadata()));
    QObject::connect(
        findOutlineByTagDialog, SIGNAL(searchFinished()), this, SLOT(handleFindOutlineByTag()));
    QObject::connect(
        findOutlineByTagDialog, SIGNAL(switchDialogs(bool)), this, SLOT(doSwitchFindByTagDialog(bool)));
    QObject::connect(
        findNoteByTagDialog, SIGNAL(searchFinished()), this, SLOT(handleFindNoteByTag()));
    QObject::connect(
        semanticQueryDialog, SIGNAL(signalNavigate(Outline*, Note*)), this,
        SLOT(showFoundThing(Outline*, Note*)));
    QObject::connect(
        ontologyDialog, SIGNAL(signalNavigate(Outline*, Note*)), this,
        SLOT(showFoundThing(Outline*, Note*)));
    QObject::connect(
        ontologyDialog, SIGNAL(signalCreate()), this, SLOT(slotOntologyCreate()));
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalNewTaxonomy,
        this, &MainWindowPresenter::slotOntologyNewTaxonomy);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalAddThoughts,
        this, &MainWindowPresenter::slotOntologyAddThoughts);
    QObject::connect(
        ontologyDialog, SIGNAL(signalRestore()), this, SLOT(slotOntologyRestore()));
    QObject::connect(
        ontologyDialog, SIGNAL(signalChoose()), this, SLOT(slotOntologyChoose()));
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalQuery, this,
        &MainWindowPresenter::doActionSemanticQuery);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalDefine, this,
        &MainWindowPresenter::slotOntologyDefine);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalRepair, this,
        &MainWindowPresenter::slotOntologyRepair);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalResolve, this,
        &MainWindowPresenter::slotOntologyResolve);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalWriteAllCave, this,
        &MainWindowPresenter::slotOntologyWriteAllCave);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalReview, this,
        &MainWindowPresenter::slotOntologyReview);
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalAsk, this,
        &MainWindowPresenter::slotAskSemantics);
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalStop, this,
        &MainWindowPresenter::slotStopWingman);
    semanticQueryDialog->setCommunicationVisible(config.isUiShowWingmanCommunication());
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalCommunicationVisible, this,
        [this](bool visible) {
            config.setUiShowWingmanCommunication(visible);
            mdConfigRepresentation->save(config);
        });
    QObject::connect(
        wingmanDialog, &WingmanDialog::signalStopWingman, this,
        &MainWindowPresenter::slotStopWingman);
    // MindForger can't exit before the request ends
    QObject::connect(
        qApp, &QGuiApplication::lastWindowClosed, this,
        &MainWindowPresenter::slotStopWingman);
    QObject::connect(
        findNoteByTagDialog, SIGNAL(switchDialogs(bool)), this, SLOT(doSwitchFindByTagDialog(bool)));
    QObject::connect(
        newOrganizerDialog, SIGNAL(createFinished()), this, SLOT(handleCreateOrganizer()));
    QObject::connect(
        newNotebookTreeDialog, SIGNAL(createFinished()), this, SLOT(handleCreateOrRenameNotebookTree()));
    QObject::connect(
        findOutlineForNotebookTreeDialog, SIGNAL(searchFinished()),
        this, SLOT(handleNotebookTreeAddOutlineChoice()));
    QObject::connect(
        refactorNoteToOutlineDialog, SIGNAL(searchFinished()), this, SLOT(handleRefactorNoteToOutline()));
    QObject::connect(
        insertImageDialog->getInsertButton(), SIGNAL(clicked()), this, SLOT(handleFormatImage()));
    QObject::connect(
        insertLinkDialog->getInsertButton(), SIGNAL(clicked()), this, SLOT(handleFormatLink()));
    QObject::connect(
        rowsAndDepthDialog->getGenerateButton(), SIGNAL(clicked()), this, SLOT(handleRowsAndDepth()));
    QObject::connect(
        newRepositoryDialog->getNewButton(), SIGNAL(clicked()), this, SLOT(handleMindNewRepository()));
    QObject::connect(
        newFileDialog->getNewButton(), SIGNAL(clicked()), this, SLOT(handleMindNewFile()));
    QObject::connect(
        exportOutlineToHtmlDialog->getNewButton(), SIGNAL(clicked()), this, SLOT(handleOutlineHtmlExport()));
    QObject::connect(
        exportOutlineToMarkdownDialog->getNewButton(), SIGNAL(clicked()), this, SLOT(handleOutlineMarkdownExport()));
    QObject::connect(
        exportMemoryToCsvDialog->getNewButton(), SIGNAL(clicked()), this, SLOT(handleMindCsvExport()));
    QObject::connect(
        exportMemoryToCsvDialog, SIGNAL(signalExportFinished(bool, QString)),
        this, SLOT(handleMindCsvExportFinished(bool, QString)));
    QObject::connect(
        orloj->getNoteEdit()->getView()->getNoteEditor(), SIGNAL(signalDnDropUrl(QString)),
        this, SLOT(doActionFormatLinkOrImage(QString))
    );
    QObject::connect(
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor(), SIGNAL(signalDnDropUrl(QString)),
        this, SLOT(doActionFormatLinkOrImage(QString))
    );
    QObject::connect(
        orloj->getNoteEdit()->getView()->getNoteEditor(), SIGNAL(signalPasteImageData(QImage)),
        this, SLOT(doActionEditPasteImageData(QImage))
    );
    QObject::connect(
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor(), SIGNAL(signalPasteImageData(QImage)),
        this, SLOT(doActionEditPasteImageData(QImage))
    );
    QObject::connect(
        view.getToolBar()->actionNewOutlineOrNote, SIGNAL(triggered()),
        this, SLOT(doActionOutlineOrNoteNew())
    );
    QObject::connect(
        view.getToolBar()->actionOpenRepository, SIGNAL(triggered()),
        this, SLOT(doActionMindLearnRepository())
    );
    QObject::connect(view.getToolBar()->actionOpenFile, SIGNAL(triggered()), this, SLOT(doActionMindLearnFile()));
    QObject::connect(view.getToolBar()->actionViewOrganizers, SIGNAL(triggered()), this, SLOT(doActionViewOrganizers()));
    QObject::connect(view.getToolBar()->actionViewOutlines, SIGNAL(triggered()), this, SLOT(doActionViewOutlines()));
    QObject::connect(
        view.getToolBar()->actionViewShelves, SIGNAL(triggered()), this,
        SLOT(doActionViewNotebookTrees()));
    QObject::connect(view.getToolBar()->actionViewNavigator, SIGNAL(triggered()), this, SLOT(doActionViewKnowledgeGraphNavigator()));
    QObject::connect(
        view.getToolBar()->actionViewOntology, SIGNAL(triggered()), this,
        SLOT(doActionViewOntology()));
    QObject::connect(view.getToolBar()->actionViewTags, SIGNAL(triggered()), this, SLOT(doActionViewTagCloud()));
    QObject::connect(view.getToolBar()->actionViewRecentNotes, SIGNAL(triggered()), this, SLOT(doActionViewRecentNotes()));
    QObject::connect(view.getToolBar()->actionHomeOutline, SIGNAL(triggered()), this, SLOT(doActionViewHome()));
    QObject::connect(view.getToolBar()->actionThink, SIGNAL(triggered()), this, SLOT(doActionMindToggleThink()));
    QObject::connect(
        view.getToolBar()->actionPreferences, SIGNAL(triggered()), this,
        SLOT(doActionMindPreferences()));
    QObject::connect(
        view.getToolBar()->actionHelp, SIGNAL(triggered()),
        this, SLOT(doActionHelpDocumentation())
    );
    QObject::connect(
        view.getToolBar(), SIGNAL(signalMainToolbarVisibilityChanged(bool)),
        this, SLOT(slotMainToolbarVisibilityChanged(bool))
    );

    // async task 2 GUI events distributor
    // lifetime is managed explicitly in ~MainWindowPresenter() (stopped & deleted
    // there) - it must NOT outlive mind/widgets it references
    distributor = new AsyncTaskNotificationsDistributor(this);
    distributor->start();

    // send signal to components to be updated on a config change (callback)
    QObject::connect(configDialog, SIGNAL(saveConfigSignal()), this, SLOT(handleMindPreferences()));
    QObject::connect(configDialog, SIGNAL(saveConfigSignal()), orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor(), SLOT(slotConfigurationUpdated()));
    QObject::connect(configDialog, SIGNAL(saveConfigSignal()), orloj->getNoteEdit()->getView()->getNoteEditor(), SLOT(slotConfigurationUpdated()));
    QObject::connect(configDialog, SIGNAL(saveConfigSignal()), orloj->getNoteView(), SLOT(slotConfigurationUpdated()));
    QObject::connect(configDialog, SIGNAL(saveConfigSignal()), distributor, SLOT(slotConfigurationUpdated()));

    // let Mind to learn active repository & preserve desired state
    mind->learn();
}

MainWindowPresenter::~MainWindowPresenter()
{
    // stop & join the background distributor thread BEFORE deleting mind/widgets
    // it references - it runs an unbounded loop and must not touch freed memory
    if(distributor) {
        distributor->stop();
        distributor->wait();
        delete distributor;
        distributor = nullptr;
    }

    if(mind) delete mind;
    if(mainMenu) delete mainMenu;
    if(statusBar) delete statusBar;
    if(newOutlineDialog) delete newOutlineDialog;
    if(ftsDialogPresenter) delete ftsDialogPresenter;
    if(ftsDialog) delete ftsDialog;
    if(findOutlineByNameDialog) delete findOutlineByNameDialog;
    if(findThingByNameDialog) delete findThingByNameDialog;
    if(findTagByNameDialog) delete findTagByNameDialog;
    if(findNoteByNameDialog) delete findNoteByNameDialog;
    if(moveNoteUnderDialog) delete moveNoteUnderDialog;
    if(shortcutTargetDialog) delete shortcutTargetDialog;
    if(findNoteByMetadataDialog) delete findNoteByMetadataDialog;
    if(findOutlineByTagDialog) delete findOutlineByTagDialog;
    if(configDialog) delete configDialog;
    //if(findNoteByNameDialog) delete findNoteByNameDialog;
    if(insertImageDialog) delete insertImageDialog;
    if(newLibraryDialog) delete newLibraryDialog;
    if(wingmanDialog) delete wingmanDialog;

    delete this->mdConfigRepresentation;
    delete this->mdRepositoryConfigRepresentation;
    delete this->mdDocumentRepresentation;
}

/**
 * @brief Initial view assembly.
 *
 * This method builds initial view on MindForger boot.
 */
void MainWindowPresenter::showInitialView()
{
    MF_DEBUG("Initial view to show " << mind->getOutlines().size() << " Os (scope is applied if active)" << endl);

    static vector<Note*> emptyVector{};

    // UI
    if(mind->getOutlines().size()) {
        if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
            if(config.getActiveRepository()->isGithubRepository()) {
                string key{config.getActiveRepository()->getDir()};
                key += FILE_PATH_SEPARATOR;
                key += "README.md";
                Outline* o = mind->remind().getOutline(key);
                if(o) {
                    orloj->showFacetOutline(o);
                } else {
                    orloj->showFacetOutlineList(mind->getOutlines());
                }
            } else if(config.getActiveRepository()->getType()==Repository::RepositoryType::MINDFORGER) {
                if(!string{START_TO_OUTLINES}.compare(config.getStartupView())) {
                    orloj->showFacetOutlineList(mind->getOutlines());
                } else if(!string{START_TO_OUTLINES_TREE}.compare(config.getStartupView())) {
                    // no single implicit tree anymore - open the Notebook Trees list
                    orloj->showFacetNotebookTreeList(
                        config.getRepositoryConfiguration().getNotebookTrees()
                    );
                } else if(!string{START_TO_TAGS}.compare(config.getStartupView())) {
                    orloj->showFacetTagCloud();
                } else if(!string{START_TO_RECENT}.compare(config.getStartupView())) {
                    doActionViewRecentNotes();
                } else if(!string{START_TO_EISENHOWER_MATRIX}.compare(config.getStartupView())) {
                    orloj->showFacetEisenhowerMatrix(
                         nullptr,
                         emptyVector,
                         mind->getOutlines(),
                         emptyVector
                    );
                } else if(!string{START_TO_HOME_OUTLINE}.compare(config.getStartupView())) {
                    if(!doActionViewHome()) {
                        // fallback
                        orloj->showFacetOutlineList(mind->getOutlines());
                    }
                } else {
                    orloj->showFacetOutlineList(mind->getOutlines());
                }
            } else {
                view.getCli()->setBreadcrumbPath("/outlines");
                orloj->showFacetOutlineList(mind->getOutlines());
            }
        } else { // file
            // IMPROVE move this method to breadcrumps
            QString m{"/outlines/"};
            m += QString::fromStdString((*mind->getOutlines().begin())->getName());
            view.getCli()->setBreadcrumbPath(m);

            orloj->showFacetOutline(*mind->getOutlines().begin());
        }
    } else {
        // NO Os > nothing to show
        // IMPROVE show homepage once it's implemented
        mind->amnesia();
        orloj->showFacetOutlineList(mind->getOutlines());
    }

    view.setFileOrDirectory(
        QString::fromStdString(config.getActiveRepository()->getPath())
    );

    // config > menu
    showFacetMindSemantics();
    mainMenu->showFacetMindAutolink(config.isAutolinking());
    statusBar->showIndicators();
    mainMenu->showFacetLiveNotePreview(config.isUiLiveNotePreview());
    orloj->setAspect(
        config.isUiLiveNotePreview()
        ?OrlojPresenterFacetAspect::ASPECT_LIVE_PREVIEW
        :OrlojPresenterFacetAspect::ASPECT_NONE
    );

    // move Mind to configured state
    if(config.getDesiredMindState()==Configuration::MindState::THINKING) {
        MF_DEBUG("InitialView: asking Mind to THINK..." << endl);
        shared_future<bool> f = mind->think(); // move
        if(f.wait_for(chrono::microseconds(0)) == future_status::ready) {
            if(!f.get()) {
                mainMenu->showFacetMindSleep();
                statusBar->showError(
                    tr(
                        "Cannot think - either Mind already dreaming or "
                        "workspace too big"
                    )
                );
            }
            statusBar->showMindStatistics();
        } else {
            statusBar->showMindStatistics();
            // ask notifications distributor to repaint status bar later
            AsyncTaskNotificationsDistributor::Task* task
                = new AsyncTaskNotificationsDistributor::Task{
                    f,
                    AsyncTaskNotificationsDistributor::TaskType::DREAM_TO_THINK};
            distributor->add(task);
        }
    }

    // what waits for a decision of the user
    Semantics& semantics = mind->remind().getSemantics();
    const set<string>& unreadable = mind->remind().getUnreadableSemantics();
    if(!unreadable.empty()) {
        statusBar->showError(tr("Attributes and relationships can't be read and will "
                                "not be saved: %1 (%2 file(s))")
                                 .arg(QString::fromStdString(*unreadable.begin()))
                                 .arg(unreadable.size()));
    } else if(!config.isUiShowSemantics()) {
        // Ontology dialog, where the user decides, is hidden
        return;
    } else if(semantics.getOntologyState() == OntologyState::AMBIGUOUS) {
        statusBar->showError(
            tr("Ontology: %1 (menu View/Ontology, tab Ontology)")
                .arg(TermLook::ontologyProblem(semantics)));
    } else if(!semantics.checkReferences().empty()) {
        statusBar->showError(tr("Claims which wait for your decision: %1 (menu "
                                "View/Ontology, tab Claims/References)")
                                 .arg(semantics.checkReferences().size()));
    }
}

/* Link handling hints.
 *
 * PROBLEM:
 *
 *   QWebView RESOLVES clicked link and then delegates it's handling to this
 *   method. The problem is that this handler does NOT get original link, but
 *   RESOLVED link - which might be resolved differently than I expected.
 *     For link resolution is IMPORTANT baseUrl specified within HTML source
 *   passed to QWebView for rendering.
 *
 * Input:
 *
 *   Qt URL    ... URL resolved by QWebView using a.href and html@baseUrl
 *   Current O ... link clicked in description of a N from O
 *   Current N ... link clicked in description of a N from O
 *
 * Outline link types:
 *
 *   ABSOLUTE link
 *     - a.href: /home/user/mf/memory/d/o.md
 *     - Qt URL: file:///home/user/mf/memory/d/o.md
 *   RELATIVE link SAME directory:
 *     - a.href: o.md
 *     - Qt URL: file:///home/user/mf/memory/d/o.md
 *               HTML.baseUrl + a.href
 *   RELATIVE link DIFFERENT directory:
 *     - a.href: ../d/o.md
 *     - Qt URL: file:///home/user/mf/memory/d/o.md
 *               HTML.baseUrl + a.href
 *
 * Note link types
 *
 *   RELATIVE LINKS:
 *     - a.href: #mangled-note-name
 *     - Qt URL:
 *   ... and all O links above w/ #mangled-note-name suffix
 *
 */
void MainWindowPresenter::handleNoteViewLinkClicked(const QUrl& url)
{
#ifdef DO_MF_DEBUG
    MF_DEBUG("HTML clickHandler: " << endl);
    MF_DEBUG("  Qt URL     : " << url.toString().toStdString() << endl);
    MF_DEBUG("  Memory path: " << config.getMemoryPath() << endl);
    MF_DEBUG("  Current O  : " << orloj->getOutlineView()->getCurrentOutline()->getKey() << endl);
#endif

    statusBar->showInfo(QString(tr("Hyperlink %1 clicked...")).arg(url.toString()));
    Outline* currentOutline = orloj->getOutlineView()->getCurrentOutline();
    if(url.toString().size()) {
        if(url.toString().startsWith(QString::fromStdString(AutolinkingPreprocessor::MF_URL_PREFIX))) {
            MF_DEBUG("  URL type   : MindForger" << endl);
            findThingByNameDialog->setWindowTitle(tr("Autolinked Notebooks and Notes"));
            findThingByNameDialog->getKeywordsCheckbox()->setChecked(false);
            findThingByNameDialog->setSearchedString(
                QString::fromStdString(url.toString().toStdString().substr(AutolinkingPreprocessor::MF_URL_PREFIX.size())));

            vector<Thing*> allThings{};
            vector<string>* thingsNames = new vector<string>{};
            mind->getAllThings(allThings, thingsNames);

            findThingByNameDialog->show(allThings, thingsNames, false, false);
            return;
        }

        if(url.toString().startsWith(QString::fromStdString(AutolinkingPreprocessor::FILE_URL_PROTOCOL))) {
            string key{url.toString().toStdString()};
#if defined(WIN32) || defined(WIN64)
            key.erase(0,8); // remove file prefix
            std::replace(key.begin(), key.end(), '/', '\\');
#else
            key.erase(0,7); // remove file prefix
#endif
            size_t offset;
            if((offset = key.find("#")) != string::npos) {
                // it CAN be Note

                // HANDLE relative N link: #mangled-section-name
                string currentDir{}, currentFile{};
                pathToDirectoryAndFile(currentOutline->getKey(), currentDir, currentFile);
                string relativeLinkPrefix{currentDir};
                relativeLinkPrefix.append(FILE_PATH_SEPARATOR);
                relativeLinkPrefix.append("#");
                MF_DEBUG("  Relative prefix: " << relativeLinkPrefix << endl);
                if(stringStartsWith(key, relativeLinkPrefix)) {
                    // it's a relative link within current O
                    string mangledNoteName = key.substr(offset+1);
                    MF_DEBUG("HTML clickHandler - N lookup using: " << mangledNoteName << endl);
                    Outline* o=orloj->getMind()->remind().getOutline(orloj->getOutlineView()->getCurrentOutline()->getKey());
                    if(o) {
                        Note* n = o->getNoteByMangledName(mangledNoteName);
                        if(n) {
                            if(orloj->avoidDataLossOnLinkClick()) {
                                return;
                            }
                            orloj->showFacetNoteView(n);
                            return;
                        }
                    }
                    // if N not found, then link is broken - do nothing
                    statusBar->showInfo(QString(tr("Link target not found for relative link %1")).arg(QString::fromStdString(mangledNoteName)));
                    return;
                } else {
                    // HANDLE O#N link - O can be in a memory SUBDIRECTORY
                    string mangledNoteName = key.substr(offset+1);
                    key.erase(offset);
                    MF_DEBUG("HTML clickHandler - O lookup using key: " << key << endl);

                    // IMPROVE find note within outline
                    Outline* o=orloj->getMind()->remind().getOutline(key);
                    if(o) {
                        Note* n = o->getNoteByMangledName(mangledNoteName);
                        if(n) {
                            if(orloj->avoidDataLossOnLinkClick()) {
                                return;
                            }
                            orloj->showFacetNoteView(n);
                            return;
                        } else {
                            if(orloj->avoidDataLossOnLinkClick()) {
                                return;
                            }
                            // fallback to Notebook for hyperlink found
                            orloj->showFacetOutline(o);
                            return;
                        }
                    } // else fallback to open using desktop services
                }
            } else {
                // it CAN be Outline

                // QWebView resolves URL (it is NEVER relative) - use resolved URL as is
                MF_DEBUG("  O lookup using path: " << key << std::endl);
                Outline* o=orloj->getMind()->remind().getOutline(key);
                if(o) {
                    if(orloj->avoidDataLossOnLinkClick()) {
                        return;
                    }
                    orloj->showFacetOutline(o);
                    return;
                } // else fallback to open using desktop services
            }

            // IMPROVE let Qt to open also directories and external files
            MF_DEBUG("Unable to find Notebook/Note for hyperlink: " << url.toString().toStdString() << " > delegating to OS" << std::endl);
            if(!QDesktopServices::openUrl(url)) {
                MF_DEBUG("FAILED to open hyperlink: " << url.toString().toStdString() << std::endl);
            }
        } else {
            if(orloj->avoidDataLossOnLinkClick()) {
                return;
            }
            // launch URL in browser
            QDesktopServices::openUrl(url);
        }
    }
}

#ifdef DO_MF_DEBUG
void MainWindowPresenter::doActionMindHack()
{
    MF_DEBUG("MindHack" << endl);
}
#endif

void MainWindowPresenter::doActionMindNewRepository()
{
    newRepositoryDialog->show();
}

void MainWindowPresenter::handleMindNewRepository()
{
    // if directory exists, then fail
    if(isDirectoryOrFileExists(
        newRepositoryDialog->getRepositoryPath().toStdString().c_str())
    ) {
        QMessageBox::critical(
            &view,
            tr("New Workspace Error"),
            tr("Specified workspace path already exists!")
        );
        return;
    }

    // create repository
    if(!config.getInstaller()->createEmptyMindForgerRepository(
        newRepositoryDialog->getRepositoryPath().toStdString())
    ) {
        QMessageBox::critical(
            &view,
            tr("New Workspace Error"),
            tr("Failed to create empty workspace!")
        );
        return;
    }

    // copy doc and stencils
    if(!config.getInstaller()->initMindForgerRepository(
        newRepositoryDialog->isCopyDoc(),
        newRepositoryDialog->isCopyStencils(),
        newRepositoryDialog->getRepositoryPath().toStdString().c_str()
    )) {
        statusBar->showError(
            tr(
                "ERROR: workspace created, but attempt to copy documentation "
                "and/or stencils failed"
            )
        );
    }

    // open new repository
    doActionMindRelearn(newRepositoryDialog->getRepositoryPath());
    mainMenu->addRecentDirectoryOrFile(newRepositoryDialog->getRepositoryPath());
}

void MainWindowPresenter::doActionMindNewFile()
{
    newFileDialog->show();
}

void MainWindowPresenter::handleMindNewFile()
{
    if(isDirectoryOrFileExists(newFileDialog->getFilePath().toStdString().c_str())) {
        QMessageBox::critical(&view, tr("New Markdown File Error"), tr("Specified file path already exists!"));
        return;
    }

    // create foo file ...
    stringToFile(
        newFileDialog->getFilePath().toStdString(),
        DEFAULT_NEW_OUTLINE);

    // ... and open it
    doActionMindRelearn(newFileDialog->getFilePath());
    mainMenu->addRecentDirectoryOrFile(newFileDialog->getFilePath());
}

void MainWindowPresenter::doActionMindThink()
{
    shared_future<bool> f = mind->think(); // move
    if(f.wait_for(chrono::microseconds(0)) == future_status::ready) {
        // sync
        if(f.get()) {
            mainMenu->showFacetMindThink();
            if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
                orloj->showFacetOutlineList(mind->getOutlines());
            } else {
                if(mind->getOutlines().size()>0) {
                    orloj->showFacetOutline(*mind->getOutlines().begin());
                }
            }
            statusBar->showMindStatistics();
        } else {
            mainMenu->showFacetMindSleep();
            statusBar->showError(
                tr(
                    "Cannot think - either Mind already dreaming or "
                    "workspace has too many notes: %1 > %2")
                    .arg(mind->remind().getNotesCount()).arg(config.getAsyncMindThreshold())
            );
        }
    } else {
        statusBar->showMindStatistics();
        // ask notifications distributor to repaint status bar later
        AsyncTaskNotificationsDistributor::Task* task
            = new AsyncTaskNotificationsDistributor::Task{
                f,
                AsyncTaskNotificationsDistributor::TaskType::DREAM_TO_THINK};
        distributor->add(task);
    }
}

void MainWindowPresenter::doActionMindSleep()
{
    if(mind->sleep()) {
        mainMenu->showFacetMindSleep();
        statusBar->showMindStatistics();
    } else {
        statusBar->showMindStatistics();
        statusBar->showError(tr("Cannot start sleeping - please wait until dreaming finishes and then try again"));
    }

    orloj->getView()->getOutlineView()->refreshBottomPanel();
}

void MainWindowPresenter::doActionMindToggleThink()
{
    if(config.getMindState()==Configuration::MindState::THINKING) {
        doActionMindSleep();
    } else {
        doActionMindThink();
    }
}

void MainWindowPresenter::showFacetMindSemantics()
{
    mainMenu->showFacetMindSemantics(config.isUiShowSemantics());
    view.getToolBar()->actionViewOntology->setVisible(config.isUiShowSemantics());
}

void MainWindowPresenter::doActionMindToggleSemantics()
{
    config.setUiShowSemantics(!config.isUiShowSemantics());
    showFacetMindSemantics();
    mdConfigRepresentation->save(config);

    // tabs only - edited description, attributes and relationships are kept
    orloj->getNoteEdit()->getView()->getSemanticTabs()->refreshSemanticsVisibility();
    orloj->getOutlineHeaderEdit()
        ->getView()
        ->getSemanticTabs()
        ->refreshSemanticsVisibility();
    orloj->getView()->getOutlineView()->refreshBottomPanel();
}

void MainWindowPresenter::doActionShowNextTab()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getSemanticTabs()->slotNextTab();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getSemanticTabs()->slotNextTab();
    } else if(orloj->isFacetActiveOutlineOrNoteView()) {
        orloj->getView()->getOutlineView()->showNextTab();
    }
}

void MainWindowPresenter::doActionMindToggleAutolink()
{
    if(config.isAutolinking()) {
        config.setAutolinking(false);
    } else {
        config.setAutolinking(true);
    }
    mainMenu->showFacetMindAutolink(config.isAutolinking());
    statusBar->showIndicators();
    mdConfigRepresentation->save(config);

    // refresh view
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE))
    {
        orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE))
    {
        orloj->showFacetNoteView(orloj->getOutlineView()->getOutlineTree()->getCurrentNote());
    }
}

void MainWindowPresenter::doActionNameDescFocusSwap()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        if(orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->hasFocus()) {
            orloj->getOutlineHeaderEdit()->getView()->focusName();
        } else {
            orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->setFocus();
        }
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        if(orloj->getNoteEdit()->getView()->getNoteEditor()->hasFocus()) {
            orloj->getNoteEdit()->getView()->focusName();
        } else {
            orloj->getNoteEdit()->getView()->getNoteEditor()->setFocus();
        }
    }
}

void MainWindowPresenter::doActionToggleLiveNotePreview()
{
    MF_DEBUG("Toggling live N preview" << endl);

    // toggle config
    if(config.isUiLiveNotePreview()) {
        config.setUiLiveNotePreview(false);
    } else {
        config.setUiLiveNotePreview(true);
    }
    mdConfigRepresentation->save(config);

    // menu
    mainMenu->showFacetLiveNotePreview(config.isUiLiveNotePreview());

    // aspect
    if(config.isUiLiveNotePreview()) {
        orloj->setAspect(OrlojPresenterFacetAspect::ASPECT_LIVE_PREVIEW);
    } else {
        orloj->setAspect(OrlojPresenterFacetAspect::ASPECT_NONE);
    }

    // view
    orloj->refreshLiveNotePreview();

    if(config.isUiLiveNotePreview()) {
        statusInfoPreviewFlickering();
    }
}

void MainWindowPresenter::doActionMindLearnRepository()
{
    QString homeDirectory
        = QStandardPaths::locate(
            QStandardPaths::HomeLocation, QString(), QStandardPaths::LocateDirectory
        );

    QFileDialog learnDialog{&view};
    learnDialog.setWindowTitle(tr("Learn Directory or MindForger Workspace"));
    // learnDialog.setFileMode(QFileDialog::Directory|QFileDialog::ExistingFiles);
    //   not supported, therefore
    // >
    // ASK user: directory/repository or file (choice)
    // >
    // open dialog configured as required
    learnDialog.setFileMode(QFileDialog::Directory);
    learnDialog.setDirectory(homeDirectory);
    learnDialog.setViewMode(QFileDialog::Detail);

    QStringList directoryNames{};
    if(learnDialog.exec()) {
        directoryNames = learnDialog.selectedFiles();
        if(directoryNames.size()==1) {
            mainMenu->addRecentDirectoryOrFile(directoryNames[0]);
            doActionMindRelearn(directoryNames[0]);
        } // else too many files
    } // else directory closed / nothing choosen
}

void MainWindowPresenter::doActionMindLearnFile()
{
    QString homeDirectory
        = QStandardPaths::locate(QStandardPaths::HomeLocation, QString(), QStandardPaths::LocateDirectory);

    QFileDialog learnDialog{&view};
    learnDialog.setWindowTitle(tr("Learn Markdown File"));
    learnDialog.setFileMode(QFileDialog::ExistingFile);
    learnDialog.setDirectory(homeDirectory);
    learnDialog.setViewMode(QFileDialog::Detail);

    QStringList directoryNames{};
    if(learnDialog.exec()) {
        directoryNames = learnDialog.selectedFiles();
        if(directoryNames.size()==1) {
            mainMenu->addRecentDirectoryOrFile(directoryNames[0]);
            doActionMindRelearn(directoryNames[0]);
        } // else too many files
    } // else directory closed / nothing choosen
}

void MainWindowPresenter::doActionMindRelearn(QString path)
{
    Repository* r = RepositoryIndexer::getRepositoryForPath(path.toStdString());
    if(r) {
        config.setActiveRepository(
            config.addRepository(r), *this->mdRepositoryConfigRepresentation
        );
        // remember new repository
        mdConfigRepresentation->save(config);
        // learn and show - views must forget Notebook trees of the previous
        // workspace BEFORE the Mind deletes them
        slotStopWingman();
        orloj->forgetNotebookTrees();
        mind->learn();
        showInitialView();
    } else {
        QMessageBox::critical(
            &view,
            tr("Learn"),
            tr("This is neither valid MindForger/Markdown workspace nor file."));
    }
}

void MainWindowPresenter::doActionExit()
{
    slotStopWingman();
    QApplication::quit();
}

void MainWindowPresenter::doActionFts()
{
    doFts(QString{}, false);
}

void MainWindowPresenter::doFts(const QString& pattern, bool doSearch)
{
    if(pattern.size()) {
        ftsDialog->setSearchPattern(pattern);
    }

    Outline* opened = orloj->getOpenedOutline();
    if(orloj->isFacetActiveOutlineOrNoteEdit()) {
        ftsDialog->setWindowTitle(tr("Note Full-text Search"));
        ftsDialog->setScope(ResourceType::NOTE, opened);
    } else if(opened) {
        ftsDialog->setWindowTitle(tr("Notebook Full-text Search"));
        ftsDialog->setScope(ResourceType::OUTLINE, opened);
    } else {
        ftsDialog->setWindowTitle(tr("Full-text Search"));
        ftsDialog->clearScope();
    }
    ftsDialog->show();

    if(doSearch) {
        ftsDialogPresenter->doSearch();
    }
}

void MainWindowPresenter::slotHandleFts()
{
    ftsDialog->hide();

    QString searchedString = ftsDialog->getSearchPattern();
    switch(ftsDialog->getScopeType()) {
    case ResourceType::NOTE:
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            orloj->getNoteEdit()->getView()->getNoteEditor()->findString(
                searchedString,
                ftsDialog->isEditorReverse(),
                ftsDialog->isEditorCaseInsensitive(),
                ftsDialog->isEditorWords());
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->findString(
                searchedString,
                ftsDialog->isEditorReverse(),
                ftsDialog->isEditorCaseInsensitive(),
                ftsDialog->isEditorWords());
        }
        break;
    default:
        // repository or O FTS
        if(ftsDialogPresenter->getSelectedNote()) {
            orloj->showFacetOutline(ftsDialogPresenter->getSelectedNote()->getOutline());
            orloj->showFacetNoteView(ftsDialogPresenter->getSelectedNote());
            orloj->getNoteView()->getView()->getViever()->findText(searchedString);
        }
    }
}

void MainWindowPresenter::slotMainToolbarVisibilityChanged(bool visibility)
{
    MF_DEBUG("Main toolbar visibility changed: " << boolalpha << visibility << endl);
    this->config.setUiShowToolbar(visibility);
    mdConfigRepresentation->save(config);
}

void MainWindowPresenter::doActionFindOutlineByName(const std::string& phrase)
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Outline*> os{};
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t && orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        // Notebook shelf is opened: find ONLY Notebooks which are on the shelf
        // and visible in the active scope (exactly as they are shown on the shelf)
        findOutlineByNameDialog->setWindowTitle(tr("Find Notebook by Name on Shelf"));
        mind->notebookTreeGetOutlines(mind->notebookTreeGet(t->getKey()), os, true);
    } else {
        findOutlineByNameDialog->setWindowTitle(tr("Find Notebook by Name"));
        os = mind->getOutlines();
    }
    Outline::sortByRead(os);
    vector<Thing*> es{os.begin(),os.end()};

    findOutlineByNameDialog->show(es);
    if(phrase.size()) {
        findOutlineByNameDialog->setSearchedString(QString::fromStdString(phrase));
    }
}

void MainWindowPresenter::doActionFindTagByName()
{
    vector<const Tag*> tags = mind->getTags().values();
    sort(tags.begin(), tags.end(), [](const Tag* a, const Tag* b) {
        return a->getName() < b->getName();
    });
    vector<Thing*> things{};
    for(const Tag* t:tags) things.push_back(const_cast<Tag*>(t));
    findTagByNameDialog->show(things);
}

void MainWindowPresenter::handleFindTagByName()
{
    if(findTagByNameDialog->getChoice()
       && orloj->isFacetActive(OrlojPresenterFacets::FACET_NAVIGATOR))
    {
        orloj->getNavigator()->showTag(
            static_cast<const Tag*>(findTagByNameDialog->getChoice()));
    }
}

void MainWindowPresenter::handleFindOutlineByName()
{
    if(findOutlineByNameDialog->getChoice()) {
        Outline* o = (Outline*)findOutlineByNameDialog->getChoice();
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
            orloj->getOutlinesMap()->selectRowByOutlineKey(o->getKey());
            return;
        } else {
            orloj->showFacetOutline(o);
        }

        // IMPROVE make this more efficient
        statusBar->showInfo(QString(tr("Notebook "))+QString::fromStdString(findOutlineByNameDialog->getChoice()->getName()));
    } else {
        statusBar->showInfo(QString(tr("Notebook not found")+": ") += findOutlineByNameDialog->getSearchedString());
    }
}

void MainWindowPresenter::handleFindThingByName()
{
    if(findThingByNameDialog->getChoice()) {
        if(mind->remind().getOutline(findThingByNameDialog->getChoice()->getKey())) {
            orloj->showFacetOutline((Outline*)findThingByNameDialog->getChoice());
            statusBar->showInfo(QString(tr("Notebook "))+QString::fromStdString(findThingByNameDialog->getChoice()->getKey()));
        } else {
            orloj->showFacetNoteView((Note*)findThingByNameDialog->getChoice());
            statusBar->showInfo(QString(tr("Note "))+QString::fromStdString(findThingByNameDialog->getChoice()->getKey()));
        }
    } else {
        statusBar->showInfo(QString(tr("Thing not found")+": ") += findThingByNameDialog->getSearchedString());
    }
}

void MainWindowPresenter::doActionFindOutlineByTag(const string& tag)
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Outline*> os{mind->getOutlines()};
    Outline::sortByName(os);
    vector<Thing*> outlines{os.begin(),os.end()};

    findOutlineByTagDialog->show(outlines, nullptr, nullptr, tag);
}

void MainWindowPresenter::handleFindOutlineByTag()
{
    if(findOutlineByTagDialog->getChoice()) {
        orloj->showFacetOutline((Outline*)findOutlineByTagDialog->getChoice());
        // IMPROVE make this more efficient
        statusBar->showInfo(QString(tr("Notebook "))+QString::fromStdString(findOutlineByTagDialog->getChoice()->getName()));
    } else {
        statusBar->showInfo(QString(tr("Notebook not found")));
    }
}

void MainWindowPresenter::doActionFindNoteByTag()
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Note*> notes{};
    Outline* scope = getFindNotesScope(notes);
    findNoteByTagDialog->setWindowTitle(
        scope ? tr("Find Note by Tags in Notebook") : tr("Find Note by Tags"));
    findNoteByTagDialog->setScope(scope);
    findNoteByTagDialog->show(notes);
}

void MainWindowPresenter::doTriggerFindNoteByTag(const Tag* tag)
{
    findNoteByTagDialog->setWindowTitle(tr("Find Note by Tags"));
    findNoteByTagDialog->clearScope();
    vector<Note*> allNotes{};
    mind->getAllNotes(allNotes);
    vector<const Tag*> tags{};
    tags.push_back(tag);
    findNoteByTagDialog->show(allNotes, &tags);
}

void MainWindowPresenter::doSwitchFindByTagDialog(bool toFindNotesByTag)
{
    // switch dialogs and transfer selected tags
    vector<const Tag*>* tags = new vector<const Tag*>{};
    if(toFindNotesByTag) {
        findOutlineByTagDialog->hide();
        findOutlineByTagDialog->getChosenTags(tags);

        vector<Note*> allNotes{};
        mind->getAllNotes(allNotes);
        findNoteByTagDialog->show(allNotes, tags);

    } else {
        findNoteByTagDialog->hide();
        findNoteByTagDialog->getChosenTags(tags);

        vector<Outline*> os{mind->getOutlines()};
        Outline::sortByName(os);
        vector<Thing*> outlines{os.begin(),os.end()};
        findOutlineByTagDialog->show(outlines, tags);
    }
    delete tags;
}

void MainWindowPresenter::handleFindNoteByTag()
{
    if(findNoteByTagDialog->getChoice()) {
        showFoundNote((Note*)findNoteByTagDialog->getChoice());
    } else {
        statusBar->showInfo(
            QString(tr("Note not found")+": ")
                += findNoteByNameDialog->getSearchedString());
    }
}

void MainWindowPresenter::doActionRefactorNoteToOutline()
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Outline*> os{mind->getOutlines()};
    Outline::sortByName(os);
    vector<Thing*> es{os.begin(),os.end()};

    refactorNoteToOutlineDialog->show(es);
}

void MainWindowPresenter::handleRefactorNoteToOutline()
{
    // IMPROVE check current view to be VIEW or EDIT NOTE
    Note* noteToRefactor = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(noteToRefactor) {
        if(refactorNoteToOutlineDialog->getChoice()) {
            Outline* dstOutline = (Outline*)refactorNoteToOutlineDialog->getChoice();
            mind->noteRefactor(noteToRefactor, dstOutline->getKey());

            orloj->showFacetOutline((Outline*)refactorNoteToOutlineDialog->getChoice());

            // IMPROVE make this more efficient .arg() + add Note's name
            statusBar->showInfo(
                QString(tr("Refactored Note to Notebook '"))
                + QString::fromStdString(
                    refactorNoteToOutlineDialog->getChoice()->getName())
                + "'...");
        } else {
            statusBar->showInfo(
                QString(tr("Target Notebook not found")+": ")
                    += refactorNoteToOutlineDialog->getSearchedString());
        }
    } else {
        QMessageBox::critical(
            &view, tr("Refactor Note"), tr("Note to be refactored not specified!"));
    }
}

Outline* MainWindowPresenter::getFindNotesScope(vector<Note*>& notes)
{
    // opened Notebook scopes the search to its Notes, otherwise all Notes are searched
    if(Outline* scope = orloj->getOpenedOutline()) {
        notes = scope->getNotes();
        return scope;
    }

    mind->getAllNotes(notes);
    return nullptr;
}

void MainWindowPresenter::doActionSemanticQuery(const QString& query)
{
    semanticQueryDialog->show(&mind->remind().getSemantics(), query);
}

void MainWindowPresenter::doActionViewOntology()
{
    ontologyDialog->show(&mind->remind().getSemantics());
}

bool MainWindowPresenter::withoutOpenEditor()
{
    if(orloj->isFacetActiveOutlineOrNoteEdit()) {
        QMessageBox::information(
            QApplication::activeWindow(),
            tr("Notebook or Note is Edited"),
            tr("Please save or cancel the edited Notebook or Note first"));
        return false;
    }
    return true;
}

Note* MainWindowPresenter::selectedNoteToChange(const QString& title)
{
    if(!withoutOpenEditor()) {
        return nullptr;
    }
    Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!note) {
        // e.g. Notebook was opened: its header is viewed and no Note is selected
        QMessageBox::critical(
            &view, title, tr("Please select a Note in the Notebook."));
        return nullptr;
    }
    return withWriteableOutline(note->getOutline()->getKey()) ? note : nullptr;
}

bool MainWindowPresenter::withChangeableOntology()
{
    Outline* o = mind->remind().getSemantics().getOntology();
    return withoutOpenEditor() && (!o || withWriteableOutline(o->getKey()));
}

void MainWindowPresenter::rememberOntology(Outline* o)
{
    // O might be new, or it has new Ns
    mind->outlineNew(o);
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_LIST_OUTLINES)) {
        orloj->getOutlinesTable()->refresh(mind->getOutlines());
    }
    ontologyDialog->refresh();
}

void MainWindowPresenter::slotOntologyCreate()
{
    if(withChangeableOntology()) {
        rememberOntology(mind->remind().getSemantics().createOntology());
    }
}

void MainWindowPresenter::slotOntologyRestore()
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Outline* o = mind->ontologyRestore()) {
        rememberOntology(o);
    } else {
        QMessageBox::critical(
            ontologyDialog, tr("Restore Ontology"),
            tr("The Ontology Notebook can't be restored from limbo."));
    }
}

void MainWindowPresenter::slotOntologyChoose()
{
    if(!withChangeableOntology()) {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<Outline*> candidates{};
    QStringList items{};
    int current{0};
    for(const auto& c:semantics.getOntologyCandidates()) {
        if(c.first == semantics.getOntology()) current = items.size();
        candidates.push_back(c.first);
        items << tr("%1 · %2 · definitions: %3").arg(
            QString::fromStdString(c.first->getName()),
            QString::fromStdString(c.first->getKey()),
            QString::number(c.second));
    }
    QString tag = QString::fromStdString(Tag::KeyMindForgerOntology());
    if(items.isEmpty()) {
        QMessageBox::information(
            ontologyDialog, tr("Choose Ontology Notebook"),
            tr("No Notebook has definitions of terms. Use Create, or add tag '%1' to "
               "your Notebook.")
                .arg(tag));
        return;
    }
    bool ok{false};
    QString chosen = QInputDialog::getItem(
        ontologyDialog, tr("Choose Ontology Notebook"),
        tr("New terms will be defined in the chosen Notebook. It gets tag '%1',\n"
           "other Notebooks lose the tag - nothing else is changed in them:").arg(tag),
        items, current, false, &ok);
    if(!ok) {
        return;
    }
    if(makeOntology(candidates[static_cast<size_t>(items.indexOf(chosen))])) {
        ontologyDialog->refresh();
    }
}

bool MainWindowPresenter::makeOntology(Outline* o)
{
    vector<Outline*> changed = mind->remind().getSemantics().getOntologies();
    changed.push_back(o);
    for(Outline* c:changed) {
        if(!withWriteableOutline(c->getKey())) return false;
    }
    return mind->setOutlineUniqueTag(
        mind->remind().getOntology().findOrCreateTag(Tag::KeyMindForgerOntology()),
        o->getKey());
}

void MainWindowPresenter::openDefinition(Note* definition)
{
    rememberOntology(definition->getOutline());
    ontologyDialog->hide();
    showFoundThing(definition->getOutline(), definition);
}

void MainWindowPresenter::slotOntologyDefine(const TermId& term)
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().define(term)) {
        openDefinition(n);
    }
}

void MainWindowPresenter::slotOntologyNewTaxonomy()
{
    if(!withChangeableOntology()) {
        return;
    }
    const QString title = tr("New Taxonomy");
    bool ok{false};
    const QString name = QInputDialog::getText(
        ontologyDialog, title,
        tr("Name of the area, e.g. Road cycling - its classes will be child Notes:"),
        QLineEdit::Normal, QString{}, &ok).trimmed();
    if(!ok || name.isEmpty()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().defineTaxonomy(name.toStdString())) {
        openDefinition(n);
    } else {
        QMessageBox::information(
            ontologyDialog, title,
            tr("'%1' can't be used: such class is defined already, or the name has no "
               "Latin "
               "letter or digit.\nTo make an existing class the root of a taxonomy, "
               "add relationship IS mf/taxonomy to its Note.")
                .arg(name));
    }
}

void MainWindowPresenter::slotOntologyAddThoughts()
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().defineThoughts()) {
        openDefinition(n);
    } else {
        QMessageBox::information(
            ontologyDialog, tr("Add Thoughts"),
            tr("Nothing to add: all classes of taxonomy Thought are defined already, "
               "or you use class 'thought' for something else."));
    }
}

void MainWindowPresenter::slotOntologyRepair(const vector<OntologyFinding>& findings)
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Outline* o = mind->remind().getSemantics().repairOntology(findings)) {
        rememberOntology(o);
    }
}

void MainWindowPresenter::slotOntologyWriteAllCave()
{
    if(!withoutOpenEditor()) {
        return;
    }
    if(QMessageBox::question(
           ontologyDialog, tr("Write all CAVE"),
           tr("Do you want to write .cave files of all Notebooks including generated "
              "relationships and attributes, so that AI agents and other applications "
              "can read them?\n\n"
              "Markdown files are not changed. See Help for details."),
           QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Yes)
       != QMessageBox::Yes)
    {
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const size_t written = mind->remind().rememberCompleteSemantics();
    QApplication::restoreOverrideCursor();
    ontologyDialog->showStatus(tr("%1 .cave file(s) written").arg(written));
}

void MainWindowPresenter::slotOntologyResolve(
    const ReferenceFinding& finding,
    ReferenceDecision decision,
    const SemanticTarget& target)
{
    if(!withoutOpenEditor()) {
        return;
    }
    set<Outline*> outlines = finding.outlines;
    if(target.isValid()) outlines.insert(target.outline);
    for(Outline* o:outlines) {
        if(!withWriteableOutline(o->getKey())) return;
    }
    // .cave w/o Markdown is moved to limbo, it can be taken back
    if(decision == ReferenceDecision::REMOVE
       && finding.problem != ReferenceFinding::Problem::LOST_FILE
       && QMessageBox::question(
              ontologyDialog, tr("Remove Claims"),
              tr("Do you really want to remove %1 claim(s)? It can't be undone.")
                  .arg(finding.claims.size()),
              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel)
           != QMessageBox::Yes)
    {
        return;
    }
    mind->remind().resolveReference(finding, decision, target);
    ontologyDialog->refresh();
}

void MainWindowPresenter::slotOntologyReview(
    const vector<SemanticSuggestion>& suggestions, bool accepted)
{
    if(!withoutOpenEditor()) {
        return;
    }
    set<Outline*> outlines{};
    for(const SemanticSuggestion& s:suggestions) outlines.insert(s.outline);
    for(Outline* o:outlines) {
        if(!withWriteableOutline(o->getKey())) return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    // new terms of more Notes must be added to the same Ontology
    if(accepted && semantics.getOntologyState() == OntologyState::MISSING)
        mind->outlineNew(semantics.createOntology());
    for(Outline* o:semantics.review(suggestions, accepted)) {
        mind->remind().remember(o);
    }
    ontologyDialog->refresh();
}

bool MainWindowPresenter::confirmRemoteProvider(SentToWingman content)
{
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    if(!provider || provider->isLocal()) {
        return true;
    }
    const string key = provider->id + " " + provider->url;
    // names are a part of the text which was approved
    auto text = remoteProviderAnswers.find({key, SentToWingman::TEXT});
    if(text != remoteProviderAnswers.end() && text->second) {
        return true;
    }
    auto answer = remoteProviderAnswers.find({key, content});
    if(answer == remoteProviderAnswers.end()) {
        const QString question = content == SentToWingman::TEXT
            ? tr("Wingman provider '%1' does not run on this machine: the titles and "
                 "text of the Notes (or list items) will be sent to it.")
            : tr("Wingman provider '%1' does not run on this machine: your questions, "
                 "the Ontology and names of Notebooks and Notes relevant to the "
                 "questions will be sent to it. The text of your Notes will not.");
        const bool approved =
            QMessageBox::question(
                &view,
                content == SentToWingman::TEXT
                    ? tr("Send Notes to a Remote Provider?")
                    : tr("Send Names to a Remote Provider?"),
                question.arg(QString::fromStdString(provider->displayName)) + "\n\n"
                    + tr("A local ollama provider keeps your knowledge on your "
                         "machine.\n\nYour answer is valid until MindForger is closed. "
                         "Continue?"))
            == QMessageBox::Yes;
        answer = remoteProviderAnswers.insert({{key, content}, approved}).first;
    }
    if(!answer->second) {
        statusBar->showInfo(
            tr("You did not allow to send it to '%1' - restart MindForger to be asked "
               "again")
                .arg(QString::fromStdString(provider->displayName)));
    }
    return answer->second;
}

bool MainWindowPresenter::runWingmanRequest(CommandWingmanChat& command)
{
    command.stop = stopWingman = make_shared<atomic<bool>>(false);
    wingmanRequest = QtConcurrent::run(mind, &Mind::wingmanChat, command);
    while(!wingmanRequest.isFinished()) {
        QApplication::processEvents();
        QThread::msleep(50);
    }
    command = wingmanRequest.result();
    stopWingman.reset();
    if(command.isStopped()) {
        command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        command.errorMessage = tr("stopped").toStdString();
        statusBar->showInfo(tr("Wingman was stopped"));
        return false;
    }
    if(command.status != WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
        statusBar->showError(
            tr("Wingman failed: %1").arg(QString::fromStdString(command.errorMessage)));
        return false;
    }
    return true;
}

void MainWindowPresenter::slotStopWingman()
{
    if(stopWingman) *stopWingman = true;
}

void MainWindowPresenter::showWingmanProgress(
    QProgressDialog& progress, const QString& title)
{
    progress.setWindowTitle(title);
    // modal: nothing can be edited or deleted while Wingman works w/ it
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(0);
    QObject::connect(
        &progress, &QProgressDialog::canceled, this,
        &MainWindowPresenter::slotStopWingman);
    progress.show();
}

bool MainWindowPresenter::suggestMissingValues(Note* note, set<Outline*>& changed)
{
    Semantics& semantics = mind->remind().getSemantics();
    SemanticTarget target = SemanticTarget::of(note);
    CommandWingmanChat command =
        SemanticSuggester::missingValuesRequest(semantics, target);
    if(command.prompt.empty()) {
        return true;
    }
    if(!runWingmanRequest(command)) {
        return false;
    }
    if(orloj->isFacetActiveOutlineOrNoteEdit()) {
        statusBar->showError(tr(
            "Suggestions discarded - an editor was opened while Wingman was running"));
        return false;
    }
    LlmProviderConfig* provider = config.getActiveLlmProvider();
    for(Outline* o:SemanticSuggester::applyMissingValues(
            semantics, target, command,
            provider ? provider->llmModel : command.answerLlmModel))
    {
        changed.insert(o);
    }
    return true;
}

void MainWindowPresenter::slotShowUnsavedFiles()
{
    const QString files = unsavedFiles.join("\n");
    unsavedFiles.clear();
    statusBar->showError(tr("Changes were NOT saved: %1").arg(files));
    QMessageBox::critical(
        &view,
        tr("Save Error"),
        tr("Changes were NOT saved, the file cannot be written:\n\n%1\n\n"
           "They are kept only until MindForger is closed. Check free disk space and "
           "permissions, then save the Notebook again.").arg(files));
}

void MainWindowPresenter::doActionSuggestMissingValues()
{
    Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!withoutOpenEditor()) {
        return;
    }
    if(!note || !withWriteableOutline(note->getOutline()->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    if(SemanticSuggester::suggestableKeys(
           mind->remind().getSemantics(), SemanticTarget::of(note))
           .empty())
    {
        statusBar->showInfo(
            tr("Nothing to suggest - the class template of the Note expects no missing "
               "values with a list of allowed values"));
        return;
    }
    set<Outline*> changed{};
    // it is not known how long one request takes: 0/0 is an animated bar
    QProgressDialog progress{
        tr("Wingman is suggesting missing values of '%1'...")
            .arg(QString::fromStdString(note->getName())),
        tr("Stop"), 0, 0, &view};
    showWingmanProgress(progress, tr("Suggest Missing Values"));
    bool ok = suggestMissingValues(note, changed);
    progress.hide();
    for(Outline* o:changed) mind->remind().remember(o);
    if(changed.empty()) {
        if(ok) statusBar->showInfo(tr("Wingman did not suggest any value"));
        return;
    }
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj->getNoteView()->refresh(note);
    }
    statusBar->showInfo(
        tr("Wingman suggested values - review them in the Attributes tab or in the "
           "Ontology dialog"));
}

void MainWindowPresenter::doActionSuggestMissingValuesOfNotebook()
{
    Outline* outline = orloj->getOutlineView()->getCurrentOutline();
    if(!withoutOpenEditor()) {
        return;
    }
    if(!outline || !withWriteableOutline(outline->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<Note*> incomplete{};
    for(Note* n:outline->getNotes()) {
        if(!SemanticSuggester::suggestableKeys(semantics, SemanticTarget::of(n))
                .empty())
            incomplete.push_back(n);
    }
    if(incomplete.empty()) {
        statusBar->showInfo(
            tr("Nothing to suggest - no Note of the Notebook misses a value with a "
               "list of allowed values"));
        return;
    }
    QProgressDialog progress{
        tr("Wingman is suggesting missing values..."), tr("Stop"), 0,
        static_cast<int>(incomplete.size()), &view};
    showWingmanProgress(progress, tr("Suggest Missing Values"));
    set<Outline*> changed{};
    bool ok{true};
    for(size_t i=0; ok && i<incomplete.size() && !progress.wasCanceled(); i++) {
        QString name = QString::fromStdString(incomplete[i]->getName());
        progress.setValue(static_cast<int>(i));
        progress.setLabelText(
            tr("Wingman is suggesting missing values of Note %1/%2:\n%3")
                .arg(i + 1)
                .arg(incomplete.size())
                .arg(name));
        ok = suggestMissingValues(incomplete[i], changed);
    }
    progress.setValue(static_cast<int>(incomplete.size()));
    // suggestions made before a stop or a failure are kept
    for(Outline* o:changed) mind->remind().remember(o);
    if(!changed.empty() && !orloj->isFacetActiveOutlineOrNoteEdit()) {
        ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
    } else if(changed.empty() && ok && !progress.wasCanceled()) {
        statusBar->showInfo(tr("Wingman did not suggest any value"));
    }
}

void MainWindowPresenter::slotAskSemantics(const QString& question)
{
    const bool available = checkWingmanAvailability();
    if(!available || !confirmRemoteProvider(SentToWingman::NAMES)) {
        semanticQueryDialog->showAnswers(
            question, QString{}, {},
            available
                ? tr("You did not allow to send names of Notebooks and Notes to "
                     "Wingman - restart MindForger to be asked again, or use a local "
                     "provider")
                : tr("Wingman is not available - configure it in the preferences"));
        return;
    }
    using Step = SemanticQueryDialog::AskStep;
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    const QString model = provider && !provider->llmModel.empty()
        ? QString::fromStdString(provider->llmModel)
        : tr("Wingman");
    auto showStep = [this, &question](Step step, const QString& detail) {
        semanticQueryDialog->showProgress(question, step, detail);
        // the next step might block the UI for a while
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    };

    // false if the request failed or was stopped
    QString error{};
    auto askWingman = [&](CommandWingmanChat& command) {
        semanticQueryDialog->addRequest(model, command);
        const bool ok = runWingmanRequest(command);
        semanticQueryDialog->addResponse(command);
        if(!ok) {
            error = command.isStopped()
                ? tr("Stopped - you can change the question and ask again")
                : tr("Wingman failed: %1")
                      .arg(QString::fromStdString(command.errorMessage));
        }
        return ok;
    };

    Semantics& semantics = mind->remind().getSemantics();
    const string q = question.toStdString();
    vector<SemanticAnswer> answers{};
    // names of a big repository do not fit into a request: only those which match words
    // chosen by Wingman are sent
    showStep(Step::CHOOSE_WORDS, tr("%1 is choosing search words...").arg(model));
    CommandWingmanChat command = SemanticSuggester::questionWordsRequest(q);
    if(askWingman(command)) {
        const string words = SemanticSuggester::questionWords(q, command);
        showStep(Step::FIND_NOTES, QString::fromStdString(words));
        command = SemanticSuggester::questionRequest(semantics, q, words);
        // one retry: queries which MindForger cannot run go back to Wingman w/ their
        // errors
        for(int attempt=0; attempt<2; attempt++) {
            showStep(Step::WRITE_QUERIES, attempt
                ? tr("%1 is fixing its queries...").arg(model)
                : tr("%1 is writing queries...").arg(model));
            if(!askWingman(command)) break;
            showStep(Step::RUN_QUERIES, QString{});
            answers = SemanticSuggester::questionAnswers(semantics, command);
            vector<SemanticAnswer> failed{};
            for(const SemanticAnswer& a:answers)
                if(!a.result.error.empty()) failed.push_back(a);
            if(failed.empty() || attempt) break;
            semanticQueryDialog->addFailedQueries(failed);
            command = SemanticSuggester::questionRequest(semantics, q, words, failed);
        }
    }
    if(error.isEmpty()) {
        if(answers.empty())
            error =
                tr("Wingman did not write any query - try to rephrase the question");
        statusBar->showInfo(
            semanticQueryDialog->isVisible()
                ? answers.size() == 1
                    ? tr("Wingman wrote 1 query")
                    : tr("Wingman wrote %1 queries").arg(answers.size())
                : tr("Wingman answered your question - open %1 to see it")
                      .arg(semanticQueryDialog->windowTitle()));
    }
    semanticQueryDialog->showAnswers(question, model, answers, error);
}

void MainWindowPresenter::doActionClassifyListItems()
{
    Outline* outline = orloj->getOutlineView()->getCurrentOutline();
    if(!withoutOpenEditor()) {
        return;
    }
    if(!outline || !withWriteableOutline(outline->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<string> categories = SemanticSuggester::categories(semantics);
    vector<SemanticItem> items = SemanticSuggester::uncategorized(semantics, outline);
    if(categories.empty() || items.empty()) {
        statusBar->showInfo(
            categories.empty() ? tr("No categories - give classes keywords in the "
                                    "Ontology e.g. book HAS keywords: \"book, novel\"")
                               : tr("No uncategorized list items - the Notebook needs "
                                    "'extract: list-items' and checkbox items"));
        return;
    }
    LlmProviderConfig* provider = config.getActiveLlmProvider();
    string model = provider ? provider->llmModel : string{};
    set<Outline*> changed{};
    size_t batches = (items.size() + SemanticSuggester::ITEMS_PER_REQUEST - 1)
        / SemanticSuggester::ITEMS_PER_REQUEST;
    QProgressDialog progress{
        tr("Wingman is classifying list items..."), tr("Stop"), 0,
        static_cast<int>(batches), &view};
    showWingmanProgress(progress, tr("Classify List Items"));
    bool ok{true};
    for(size_t b=0; b<batches && !progress.wasCanceled(); b++) {
        progress.setValue(static_cast<int>(b));
        progress.setLabelText(
            tr("Wingman is classifying list items %1/%2...").arg(b + 1).arg(batches));
        vector<SemanticItem> batch(
            items.begin() + static_cast<long>(b * SemanticSuggester::ITEMS_PER_REQUEST),
            items.begin()
                + static_cast<long>(
                    min(items.size(), (b + 1) * SemanticSuggester::ITEMS_PER_REQUEST)));
        CommandWingmanChat command =
            SemanticSuggester::classifyRequest(semantics, batch, categories);
        ok = runWingmanRequest(command);
        if(!ok || orloj->isFacetActiveOutlineOrNoteEdit()) {
            break;
        }
        for(Outline* o:
            SemanticSuggester::applyClassification(semantics, batch, command, model))
            changed.insert(o);
    }
    progress.setValue(static_cast<int>(batches));
    for(Outline* o:changed) mind->remind().remember(o);
    if(!changed.empty() && !orloj->isFacetActiveOutlineOrNoteEdit()) {
        ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
    } else if(changed.empty() && ok && !progress.wasCanceled()) {
        statusBar->showInfo(tr("Wingman did not suggest any category"));
    }
}

void MainWindowPresenter::doActionClassifyChildren()
{
    Note* note = selectedNoteToChange(tr("Classify Children As"));
    if(!note) {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    QStringList classes{};
    for(const auto& c:semantics.getVocabulary().getClasses()) {
        if(!SemanticVocabulary::isSystemName(c.first))
            classes << QString::fromStdString(c.first);
    }
    bool ok{false};
    QString clazz =
        QInputDialog::getItem(
            &view, tr("Classify Children As"),
            tr("Descendants of '%1' (and its list items) are instances of the class\n"
               "- derived, so new children are classified too; exclude a child by "
               "EXCLUDES:")
                .arg(QString::fromStdString(note->getName())),
            classes, 0, true, &ok)
            .trimmed();
    if(!ok || clazz.isEmpty()) {
        return;
    }
    for(Outline* o:semantics.classifyChildren(note, clazz.toStdString())) {
        mind->remind().remember(o);
    }
    mind->remind().remember(note->getOutline());
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj->getNoteView()->refresh(note);
    }
    statusBar->showInfo(tr("Children of '%1' are %2 now")
                            .arg(QString::fromStdString(note->getName()), clazz));
}

void MainWindowPresenter::doActionSuggestFromWikidata()
{
    Note* note = selectedNoteToChange(tr("Suggest from Wikidata"));
    if(!note) {
        return;
    }
    if(stopWingman) {
        statusBar->showError(
            tr("Wingman is busy - wait for the running request or stop it"));
        return;
    }

    // the user sees (and confirms) what is sent, nothing is sent before
    const QString title = tr("Suggest from Wikidata");
    const QString about =
        tr("Wikidata (www.wikidata.org) is a free knowledge base on the Internet.\n"
           "Only the text below will be sent to it to find what the Note is about.\n"
           "Names in Wikidata are searched in English.");
    QString text = QString::fromStdString(Wikidata::searchText(note->getName()));
    QString hint{};
    vector<Wikidata::Item> items{};
    while(items.empty()) {
        bool ok{false};
        text = QInputDialog::getText(
            &view, title, hint + about + "\n\n" + tr("Search for:"),
            QLineEdit::Normal, text, &ok).trimmed();
        if(!ok || text.isEmpty()) {
            return;
        }
        auto parseItems = [&items](const string& j) {
            string error{};
            items = Wikidata::parseItems(j, error);
            return error;
        };
        if(!readWikidata({Wikidata::searchUrl(text.toStdString())}, parseItems)) {
            return;
        }
        hint = tr("Nothing was found for '%1', try another name.").arg(text) + "\n\n";
    }

    QStringList found{};
    for(const Wikidata::Item& i:items) {
        found << QString::fromStdString(i.label)
            + (i.description.empty()
                   ? QString{} : " - " + QString::fromStdString(i.description))
            + " (" + QString::fromStdString(i.id) + ")";
    }
    bool ok{false};
    const QString chosen = QInputDialog::getItem(
        &view, title,
        tr("What is Note '%1' about?").arg(QString::fromStdString(note->getName())),
        found, 0, false, &ok);
    if(!ok) {
        return;
    }
    const string item = items[static_cast<size_t>(found.indexOf(chosen))].id;

    vector<Wikidata::Claim> claims{};
    map<string,string> labels{};
    auto parseClaims = [&](const string& j) {
        string error{};
        claims = Wikidata::parseClaims(j, error);
        return error;
    };
    auto parseLabels = [&](const string& j) {
        string error{};
        Wikidata::parseLabels(j, labels, error);
        return error;
    };
    if(!readWikidata({Wikidata::claimsUrl(item)}, parseClaims)
       || !readWikidata(Wikidata::labelsUrls(claims), parseLabels))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    Outline* changed = Wikidata::suggest(
        semantics, SemanticTarget::of(note), item, claims, labels);
    if(!changed) {
        statusBar->showInfo(tr("Wikidata knows nothing new about '%1'").arg(chosen));
        return;
    }
    mind->remind().remember(changed);
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj->getNoteView()->refresh(note);
    }
    if(claims.size() == Wikidata::MAX_CLAIMS) {
        statusBar->showInfo(
            tr("Wikidata knows a lot about it - only the first %1 claims were taken")
                .arg(claims.size()));
    }
    ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
}

void MainWindowPresenter::doActionNoteNer()
{
    if(Note* note = selectedNoteToChange(tr("Recognize Entities"))) {
        runNer(
            {SemanticTarget::of(note)},
            tr("Note '%1'").arg(QString::fromStdString(note->getName())));
    }
}

void MainWindowPresenter::doActionOutlineNer()
{
    if(Outline* outline = orloj->getOutlineView()->getCurrentOutline()) {
        vector<SemanticTarget> targets{SemanticTarget::of(outline)};
        for(Note* n:outline->getNotes()) targets.push_back(SemanticTarget::of(n));
        runNer(
            targets,
            tr("Notebook '%1' (%2 Notes)")
                .arg(QString::fromStdString(outline->getName()))
                .arg(outline->getNotes().size()));
    }
}

void MainWindowPresenter::runNer(
    const vector<SemanticTarget>& targets, const QString& where)
{
    if(!withoutOpenEditor()
       || !withWriteableOutline(targets.front().outline->getKey()))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    NerDialog dialog{
        semantics, where,
        config.isWingman() ? wingmanName(config.getActiveLlmProvider()) : QString{},
        &view};
    QObject::connect(&dialog, &NerDialog::signalAddCommonClasses, this, [&]() {
        if(!withChangeableOntology()) return;
        for(Outline* o:semantics.defineCommonNerClasses()) rememberOntology(o);
        dialog.refresh();
    });
    string classToOpen{};
    QObject::connect(
        &dialog, &NerDialog::signalOpenDefinition, this, [&](const string& clazz) {
            classToOpen = clazz;
            dialog.reject();
        });

    // the user might improve prompts and find again
    while(dialog.exec() == QDialog::Accepted) {
        saveNerChanges(dialog);
        dialog.refresh();
        if(dialog.isWingman()
           && (!checkWingmanAvailability()
               || !confirmRemoteProvider(SentToWingman::TEXT)))
        {
            // known names can be found w/o Wingman
            continue;
        }
        SemanticNer ner{semantics, dialog.getClasses()};
        const QString notice = findNames(ner, targets, dialog.isWingman());
        if(ner.getEntities().empty()) {
            if(notice.isEmpty()) {
                statusBar->showInfo(
                    tr("Named entity recognition (NER) did not find any new name"));
            }
            return;
        }
        NerReviewDialog review{semantics, ner, notice, &view};
        if(review.exec() == QDialog::Accepted) {
            const vector<NerEntity> accepted = review.getAccepted();
            for(Outline* o:ner.save(accepted, review.getRejected()))
                mind->remind().remember(o);
            Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
            if(note && orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
                orloj->getNoteView()->refresh(note);
            } else if(orloj->isFacetActive(
                          OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER))
            {
                orloj->getOutlineHeaderView()->refresh(targets.front().outline);
            }
            statusBar->showInfo(
                tr("%1 name(s) found by NER were saved").arg(accepted.size()));
            return;
        }
        if(review.getClassToImprove().empty()) {
            return;
        }
        dialog.selectClass(review.getClassToImprove());
    }

    if(!classToOpen.empty()) {
        saveNerChanges(dialog);
        const ClassTerm* c = semantics.getVocabulary().getClass(classToOpen);
        if(c && c->definition) openDefinition(const_cast<Note*>(c->definition));
    }
}

void MainWindowPresenter::saveNerChanges(NerDialog& dialog)
{
    Semantics& semantics = mind->remind().getSemantics();
    auto isChangeable = [&](const string& clazz) {
        const ClassTerm* c = semantics.getVocabulary().getClass(clazz);
        const Note* definition = c ? c->definition : nullptr;
        return definition
            ? withWriteableOutline(
                  const_cast<Note*>(definition)->getOutline()->getKey())
            : withChangeableOntology();
    };
    for(const auto& p:dialog.getChangedPrompts()) {
        if(!isChangeable(p.first)) continue;
        if(Outline* o = semantics.setNerPrompt(p.first, p.second)) rememberOntology(o);
    }
    for(const auto& s:dialog.getChangedScopes()) {
        if(!isChangeable(s.first)) continue;
        if(Outline* o = semantics.setPerNotebook(s.first, s.second))
            rememberOntology(o);
    }
    dialog.clearChanges();
}

QString MainWindowPresenter::findNames(
    SemanticNer& ner, const vector<SemanticTarget>& targets, bool wingman)
{
    const vector<NerPart> parts = SemanticNer::split(targets);
    for(const NerPart& p:parts) ner.findKnown(p);
    if(!wingman) {
        return QString{};
    }

    Semantics& semantics = mind->remind().getSemantics();
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    const string source =
        SemanticSuggester::source(provider ? provider->llmModel : string{});
    // it is not known how long one request takes: 0/0 is an animated bar
    const int steps = parts.size() > 1 ? static_cast<int>(parts.size()) : 0;
    QProgressDialog progress{
        tr("Wingman is finding names..."), tr("Stop"), 0, steps, &view};
    showWingmanProgress(progress, tr("NER"));
    for(size_t i=0; i<parts.size(); i++) {
        if(steps) progress.setValue(static_cast<int>(i));
        progress.setLabelText(
            tr("Wingman is finding names %1/%2:\n%3")
                .arg(i + 1)
                .arg(parts.size())
                .arg(QString::fromStdString(parts[i].target.getName())));
        CommandWingmanChat command = SemanticSuggester::nerRequest(
            semantics, parts[i].text, ner.getClasses());
        const bool isCanceled = progress.wasCanceled();
        if(isCanceled || !runWingmanRequest(command)) {
            progress.hide();
            // names found before a stop or a failure are kept
            return tr("Wingman searched only %1 of %2 texts: %3")
                .arg(i)
                .arg(parts.size())
                .arg(isCanceled ? tr("stopped")
                                : QString::fromStdString(command.errorMessage));
        }
        ner.add(parts[i], SemanticSuggester::nerAnswer(command), source);
    }
    progress.hide();
    return QString{};
}

bool MainWindowPresenter::readWikidata(
    const vector<string>& urls, const function<string(const string&)>& parse)
{
    QProgressDialog progress{tr("Reading Wikidata..."), tr("Stop"), 0, 0, &view};
    auto stop = stopWingman = make_shared<atomic<bool>>(false);
    showWingmanProgress(progress, tr("Suggest from Wikidata"));
    string error{};
    for(size_t i=0; i<urls.size() && error.empty() && !*stop; i++) {
        const string url = urls[i];
        QFuture<HttpResponse> request =
            QtConcurrent::run([url, stop]() { return httpGet(url, *stop); });
        while(!request.isFinished()) {
            QApplication::processEvents();
            QThread::msleep(50);
        }
        const HttpResponse response = request.result();
        error = response.error.empty() ? parse(response.body) : response.error;
    }
    stopWingman.reset();
    if(*stop) {
        statusBar->showInfo(tr("Reading of Wikidata was stopped"));
        return false;
    }
    if(!error.empty()) {
        statusBar->showError(
            tr("Unable to read Wikidata: %1").arg(QString::fromStdString(error)));
        return false;
    }
    return true;
}

void MainWindowPresenter::showFoundThing(Outline* outline, Note* note)
{
    if(!withoutOpenEditor()) {
        return;
    }
    if(note) {
        showFoundNote(note);
    } else if(outline) {
        orloj->showFacetOutline(outline);
        statusBar->showInfo(tr("Notebook ")+QString::fromStdString(outline->getName()));
    }
}

void MainWindowPresenter::showFoundNote(Note* note)
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_NAVIGATOR)) {
        // the found Note becomes the center of the graph, the read is counted by N view
        note->makeDirty();
        orloj->showFacetNoteView(note);
        return;
    }

    note->incReads();
    note->makeDirty();

    orloj->showFacetOutline(note->getOutline());
    orloj->getNoteView()->refresh(note);
    orloj->showFacetNoteView();
    orloj->getOutlineView()->selectRowByNote(note);
    // IMPROVE make this more efficient
    statusBar->showInfo(QString(tr("Note "))+QString::fromStdString(note->getName()));
}

void MainWindowPresenter::doActionFindNoteByName()
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Note*> allNotes{};
    Outline* scope = getFindNotesScope(allNotes);
    if(scope) {
        findNoteByNameDialog->setWindowTitle(tr("Find Note by Name in Notebook"));
        findNoteByNameDialog->setScope(scope);
    } else {
        findNoteByNameDialog->setWindowTitle(tr("Find Note by Name"));
        findNoteByNameDialog->clearScope();
    }
    Outline::sortByRead(allNotes);
    findNoteByNameDialog->show(allNotes);
}

void MainWindowPresenter::handleFindNoteByName()
{
    if(findNoteByNameDialog->getChoice()) {
        showFoundNote((Note*)findNoteByNameDialog->getChoice());
    } else {
        statusBar->showInfo(QString(tr("Note not found")+": ") += findNoteByNameDialog->getSearchedString());
    }
}

void MainWindowPresenter::doActionFindNoteByMetadata()
{
    vector<Note*> notes{};
    const bool scoped = getFindNotesScope(notes) != nullptr;
    if(scoped) {
        findNoteByMetadataDialog->setWindowTitle(tr("Find Note by Metadata in Notebook"));
    } else {
        findNoteByMetadataDialog->setWindowTitle(tr("Find Note by Metadata"));
    }
    // Notebook column is useless when all Notes are from the opened Notebook
    findNoteByMetadataDialog->show(notes, !scoped);
}

void MainWindowPresenter::handleFindNoteByMetadata()
{
    if(findNoteByMetadataDialog->getChoice()) {
        showFoundNote(findNoteByMetadataDialog->getChoice());
    }
}

void MainWindowPresenter::doActionViewRecentNotes()
{
    vector<Note*> notes{};
    // Ns are sorted (and grouped) by the Recent Notes view based on its mode
    mind->getAllNotes(notes, false, config.isRecentIncludeOs());
    orloj->showFacetRecentNotes(notes);
}

void MainWindowPresenter::sortAndSaveOrganizersConfig()
{
    if(config.hasRepositoryConfiguration()) {
        config.getRepositoryConfiguration().sortOrganizers();
        getConfigRepresentation()->save(config);
    }
}

void MainWindowPresenter::doActionViewOrganizers()
{
    if(config.getActiveRepository()->getMode()
       == Repository::RepositoryMode::REPOSITORY
    ) {
        orloj->showFacetOrganizerList(
            config.getRepositoryConfiguration().getOrganizers()
        );
    }
}

void MainWindowPresenter::doActionViewOrganizer()
{
    if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
        orloj->slotShowSelectedOrganizer();
    }
}

void MainWindowPresenter::doActionViewKnowledgeGraphNavigator()
{
    orloj->toggleFacetKnowledgeGraphNavigator();
}

bool MainWindowPresenter::doActionViewHome()
{
    vector<const Tag*> tagsFilter{};
    tagsFilter.push_back(mind->remind().getOntology().findOrCreateTag(Tag::KeyMindForgerHome()));
    vector<Outline*> homeOutline{};
    mind->findOutlinesByTags(tagsFilter, homeOutline);
    if(homeOutline.size()) {
        orloj->showFacetOutline(homeOutline.at(0));
        return true;
    } else {
        statusBar->showInfo(
            tr("Home Notebook not set - use menu 'Notebooks/Make Home'")
        );
        return false;
    }
}

void MainWindowPresenter::doActionViewHomeShelf()
{
    if(config.getActiveRepository()->getType()==Repository::RepositoryType::MINDFORGER
         &&
       config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY)
    {
        NotebookTree* t = config.getRepositoryConfiguration().getHomeNotebookTree();
        if(t) {
            orloj->showNotebookTree(t);
        } else {
            statusBar->showInfo(
                tr("Home Notebook shelf not set - use menu 'Shelf/Make Home'")
            );
        }
    }
}

void MainWindowPresenter::doActionViewOutlines()
{
    if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
        view.getCli()->setBreadcrumbPath("/notebooks");
        cli->executeListOutlines();
        view.getOrloj()->getOutlinesTable()->setFocus();
    }
}

void MainWindowPresenter::doActionViewNotebookTrees()
{
    if(config.getActiveRepository()->getType()==Repository::RepositoryType::MINDFORGER
         &&
       config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY)
    {
        orloj->showFacetNotebookTreeList(
            config.getRepositoryConfiguration().getNotebookTrees()
        );
    }
}

void MainWindowPresenter::doActionViewTagCloud()
{
    orloj->showFacetTagCloud();
}

void MainWindowPresenter::doActionCli()
{
    view.getCli()->setBreadcrumbPath("/");
    view.getCli()->showCli();
}

void MainWindowPresenter::doActionViewDistractionFree()
{
    if(view.statusBar()->isVisible()) {
        view.menuBar()->hide();
        view.getCli()->hide();
        view.statusBar()->hide();
    } else {
        view.menuBar()->show();
        view.getCli()->show();
        view.statusBar()->show();
    }
}

void MainWindowPresenter::doActionViewFullscreen()
{
    if(view.isFullScreen()) {
        view.showMaximized();
    } else {
        view.showFullScreen();
    }
}

void MainWindowPresenter::doActionFormatBold()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("**");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("**");
    }
}

void MainWindowPresenter::doActionFormatItalic()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("_");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("_");
    }
}

void MainWindowPresenter::doActionFormatCode()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("`");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("`");
    }
}

void MainWindowPresenter::doActionFormatComment()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        // note 3 x - which ensures that comment will work also in Pandoc, for comprehensive MD comments discussion check:
        //   https://stackoverflow.com/questions/4823468/comments-in-markdown
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("<!--- ", " -->");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("<!--- ", " -->");
    }
}

void MainWindowPresenter::doActionFormatMath()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("$");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("$");
    }
}

void MainWindowPresenter::doActionFormatMathFrac()
{
    injectMarkdownText("\\frac{}{}", false, 6);
}
void MainWindowPresenter::doActionFormatMathSum()
{
    injectMarkdownText("\\sum_{i=0}^n", false, 12);
}
void MainWindowPresenter::doActionFormatMathInt()
{
    injectMarkdownText("\\int_{x}^{y}", false, 12);
}
void MainWindowPresenter::doActionFormatMathIiint()
{
    injectMarkdownText("\\iiint", false, 3);
}
void MainWindowPresenter::doActionFormatMathAlpha()
{
    injectMarkdownText("\\alpha", false, 6);
}
void MainWindowPresenter::doActionFormatMathBeta()
{
    injectMarkdownText("\\beta", false, 5);
}
void MainWindowPresenter::doActionFormatMathDelta()
{
    injectMarkdownText("\\Delta", false, 6);
}
void MainWindowPresenter::doActionFormatMathGama()
{
    injectMarkdownText("\\Gama", false, 5);
}
void MainWindowPresenter::doActionFormatMathText()
{
    injectMarkdownText("\\text{}", false, 6);
}
void MainWindowPresenter::doActionFormatMathBar()
{
    injectMarkdownText("\\bar", false, 4);
}
void MainWindowPresenter::doActionFormatMathHat()
{
    injectMarkdownText("\\hat", false, 4);
}
void MainWindowPresenter::doActionFormatMathDot()
{
    injectMarkdownText("\\dot", false, 4);
}
void MainWindowPresenter::doActionFormatMathOverrightarrow()
{
    injectMarkdownText("\\overrightarrow", false, 15);
}
void MainWindowPresenter::doActionFormatMathCup()
{
    injectMarkdownText("\\cup", false, 4);
}
void MainWindowPresenter::doActionFormatMathCap()
{
    injectMarkdownText("\\cap", false, 4);
}
void MainWindowPresenter::doActionFormatMathEmptyset()
{
    injectMarkdownText("\\emptyset", false, 9);
}
void MainWindowPresenter::doActionFormatMathIn()
{
    injectMarkdownText("\\in", false, 3);
}
void MainWindowPresenter::doActionFormatMathNotin()
{
    injectMarkdownText("\\notin", false, 6);
}
void MainWindowPresenter::doActionFormatMathSqrt()
{
    injectMarkdownText("\\sqrt{}", false, 6);
}

void MainWindowPresenter::doActionFormatStrikethrough()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("~~");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("~~");
    }
}

void MainWindowPresenter::doActionFormatKeyboard()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->wrapSelectedText("<kbd>", "</kbd>");
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->wrapSelectedText("<kbd>", "</kbd>");
    }
}

void MainWindowPresenter::handleRowsAndDepth()
{
    QString text{};

    if(rowsAndDepthDialog->getPurpose()==RowsAndDepthDialog::Purpose::BULLETS) {
        text += "\n";
        for(int r=0; r<rowsAndDepthDialog->getRows(); r++) {
            for(int d=0; d<rowsAndDepthDialog->getDepth(); d++) {
                for(int t=0; t<d; t++) {
                    text += "    ";
                }
                text += "* ...\n";
            }
        }
    } else if(rowsAndDepthDialog->getPurpose()==RowsAndDepthDialog::Purpose::NUMBERS) {
        text += "\n";
        for(int r=0; r<rowsAndDepthDialog->getRows(); r++) {
            for(int d=0; d<rowsAndDepthDialog->getDepth(); d++) {
                for(int t=0; t<d; t++) {
                    text += "    ";
                }
                text += QString::number(r+1);
                text += ". ...\n";
            }
        }
    } else if(rowsAndDepthDialog->getPurpose()==RowsAndDepthDialog::Purpose::TASKS) {
        text += "\n";
        for(int r=0; r<rowsAndDepthDialog->getRows(); r++) {
            for(int d=0; d<rowsAndDepthDialog->getDepth(); d++) {
                for(int t=0; t<d; t++) {
                    text += "    ";
                }
                text += QString::number(r+1);
                text += ". [";
                if(d%2) text+="x"; else text+=" ";
                text += "] ...\n";
            }
        }
    } else if(rowsAndDepthDialog->getPurpose()==RowsAndDepthDialog::Purpose::BLOCKQUOTE) {
        for(int r=0; r<rowsAndDepthDialog->getRows(); r++) {
            text += "\n";
            for(int d=0; d<rowsAndDepthDialog->getDepth(); d++) {
                for(int t=0; t<d; t++) {
                    text += ">";
                }
                text += "> ...\n";
            }
        }
    }

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false);
    }
}

void MainWindowPresenter::doActionFormatListBullet()
{
    rowsAndDepthDialog->setPurpose(RowsAndDepthDialog::Purpose::BULLETS);
    rowsAndDepthDialog->show();
}

void MainWindowPresenter::doActionFormatListNumber()
{
    rowsAndDepthDialog->setPurpose(RowsAndDepthDialog::Purpose::NUMBERS);
    rowsAndDepthDialog->show();
}

void MainWindowPresenter::doActionFormatListTask()
{
    rowsAndDepthDialog->setPurpose(RowsAndDepthDialog::Purpose::TASKS);
    rowsAndDepthDialog->show();
}

void MainWindowPresenter::doActionFormatListTaskItem()
{
    QString text{"[ ] "};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false, text.length());
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false, text.length());
    }
}

void MainWindowPresenter::doActionFormatToc(bool withTags)
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
            || orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER))
    {
        string* text = mdRepresentation->toc(orloj->getOutlineView()->getCurrentOutline(), withTags);

        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(QString::fromStdString(*text));
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(QString::fromStdString(*text));
        }

        delete text;
    }
}

void MainWindowPresenter::doActionFormatTocWithTags()
{
    this->doActionFormatToc(true);
}

void MainWindowPresenter::doActionFormatTocWithoutTags()
{
    this->doActionFormatToc(false);
}

// IMPROVE: consolidate methods which just insert a (semi)static string
void MainWindowPresenter::doActionFormatTimestamp()
{
    QString text{QString::fromStdString(datetimeToString(datetimeNow()))};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false, text.size());
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false, text.size());
    }
}

void MainWindowPresenter::doActionFormatCodeBlock()
{
    // IMPROVE ask for dialect
    QString text{
        "\n"
        "```\n"
        "...\n"
        "```\n"
    };

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text);
    }
}

void MainWindowPresenter::doActionFormatMathBlock()
{
    QString text{"\n$$\n...\n$$\n"};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text);
    }
}


void MainWindowPresenter::injectDiagramBlock(const QString& diagramText)
{
    // QString text{"\n```mermaid\n...\n```\n"};
    QString text{"\n<div class=\"mermaid\">\n"};
    text += diagramText;
    text += QString{"\n</div>\n"};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false, 1);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false, 1);
    }
}


void MainWindowPresenter::doActionFormatDiagramBlock()
{
    injectDiagramBlock(QString{"..."});
}

void MainWindowPresenter::doActionFormatDiagramPie()
{
    injectDiagramBlock(
        QString{
            "pie title Pets\n"
            "    \"Dogs\" : 386\n"
            "    \"Cats\" : 85\n"
            "    \"Rats\" : 15"
        }
    );
}

void MainWindowPresenter::doActionFormatDiagramFlow()
{
    injectDiagramBlock(
        QString{
            "graph TD\n"
            "a --> b\n"
            "a --> c"
        }
    );
}

void MainWindowPresenter::doActionFormatDiagramClass()
{
    injectDiagramBlock(
        QString{
            "classDiagram\n"
            "     class Animal\n"
            "     Animal : +int age\n"
            "     Animal : -String gender\n"
            "     Animal: +isMammal()\n"
            "     Animal: *mate()"
        }
    );
}

void MainWindowPresenter::doActionFormatDiagramGantt()
{
    injectDiagramBlock(
        QString{
            "gantt\n"
            "        dateFormat  YYYY-MM-DD\n"
            "        title GANTT diagram\n"
            "        section A section\n"
            "        Completed task            :done,    des1, 2014-01-06,2014-01-08\n"
            "        Active task               :active,  des2, 2014-01-09, 3d\n"
            "        Future task               :         des3, after des2, 5d\n"
            "        section Critical tasks\n"
            "        Completed task in the critical line :crit, done, 2014-01-06,24h\n"
            "        Create tests for parser             :crit, active, 3d\n"
            "        Future task in critical line        :crit, 5d\n"
            "        Add to mermaid                      :1d"
        }
    );
}

void MainWindowPresenter::doActionFormatDiagramState()
{
    injectDiagramBlock(QString{"stateDiagram    \ns1"});
}

void MainWindowPresenter::doActionFormatDiagramSequence()
{
    injectDiagramBlock(
         QString{
            "sequenceDiagram\n"
            "    participant John\n"
            "    participant Alice\n"
            "    Alice->>John: Hello John, how are you?\n"
            "    John-->>Alice: Great!"
         }
    );
}

void MainWindowPresenter::doActionFormatBlockquote()
{
    rowsAndDepthDialog->setPurpose(RowsAndDepthDialog::Purpose::BLOCKQUOTE);
    rowsAndDepthDialog->show();
}

void MainWindowPresenter::doActionFormatTable()
{
    // IMPROVE ask for number of items using dialog
    // IMPROVE left/right alignment options
    int count=3;
    QString text{"\n . | . | .\n --- | --- | ---\n"};
    for(int i=1; i<=count; i++) {
        text += " . | . | .\n";
    }

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text);
    }
}

void MainWindowPresenter::doActionFormatLinkOrImage(QString link)
{
    // IMPROVE rebuild model ONLY if dirty i.e. an outline name was changed on save
    vector<Outline*> oss{mind->getOutlines()};
    Outline::sortByName(oss);
    vector<Thing*> os{oss.begin(), oss.end()};

    vector<Note*> ns{};
    mind->getAllNotes(ns);

    QString selectedText;
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        selectedText = orloj->getNoteEdit()->getView()->getNoteEditor()->getSelectedText();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        selectedText = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getSelectedText();
    }

    if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
        insertLinkDialog->getCopyCheckBox()->setEnabled(true);
    } else {
        insertLinkDialog->getCopyCheckBox()->setChecked(false);
        insertLinkDialog->getCopyCheckBox()->setEnabled(false);
    }

    if(link.size() && (
         link.endsWith(".png") ||
         link.endsWith(".gif") ||
         link.endsWith(".jpg") ||
         link.endsWith(".jpeg") ||
         link.endsWith(".PNG") ||
         link.endsWith(".GIF") ||
         link.endsWith(".JPG") ||
         link.endsWith(".JPEG")))
    {
        insertImageDialog->show(
            selectedText.size()?selectedText:QString{tr("image")},
            link
        );
    } else {
        insertLinkDialog->show(
            config.getActiveRepository(),
            orloj->getOutlineView()->getCurrentOutline(),
            os,
            ns,
            selectedText,
            link);
    }
}

void MainWindowPresenter::doActionFormatLink()
{
    doActionFormatLinkOrImage(QString{});
}

void MainWindowPresenter::injectMarkdownText(const QString& text, bool newline, int offset)
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, newline, offset);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, newline, offset);
    }
}

void MainWindowPresenter::copyLinkOrImageToRepository(const string& srcPath, QString& path)
{
    if(isDirectoryOrFileExists(srcPath.c_str())) {
        QString pathPrefix{};
        string oPath{};
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            oPath = orloj->getNoteEdit()->getCurrentNote()->getOutlineKey();
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            oPath = orloj->getOutlineHeaderEdit()->getCurrentOutline()->getKey();
        }
        if(stringEndsWith(oPath, File::EXTENSION_MD_MD)) {
            pathPrefix = QString::fromStdString(oPath.substr(0, oPath.length()-3));
        } else {
            pathPrefix = QString::fromStdString(oPath);
        }
        pathPrefix.append(".");

        string d{}, f{};
#if defined(_WIN32)
        QString src{srcPath.c_str()};
        pathToDirectoryAndFile(src.replace("/", "\\").toStdString(), d, f);
        QString pathSuffix{QString::fromStdString(f)};
        path = pathPrefix.replace("/", "\\") + pathSuffix;
#else
        pathToDirectoryAndFile(srcPath, d, f);
        QString pathSuffix{QString::fromStdString(f)};

        path = pathPrefix + pathSuffix;
#endif

        while(isDirectoryOrFileExists(path.toStdString().c_str())) {
            pathSuffix.prepend("_");
            path = pathPrefix + pathSuffix;
        }
#if defined(_WIN32)
        MF_DEBUG("Copying: " << src.toStdString() << " > " << path.toStdString() << endl);
        copyFile(src.toStdString(), path.toStdString());
#else
        copyFile(srcPath, path.toStdString());
#endif

        d.clear();
        f.clear();
        pathToDirectoryAndFile(path.toStdString(), d, f);
        path = QString::fromStdString(f);

        statusBar->showInfo(
            tr("File copied to workspace path '%1'").arg(path.toStdString().c_str())
        );
    } else {
        // fallback: create link, but don't copy
        path = insertLinkDialog->getPathText();
        statusBar->showInfo(tr("Given path '%1' doesn't exist - target will not be copied, but link will be created").arg(path.toStdString().c_str()));
    }
}

// IMPROVE optimize this function (QString, string, ...)
// IMPROVE deduplicate this method and copy image/attachment code
void MainWindowPresenter::doActionEditPasteImageData(QImage image)
{
    // save image object as file
    string oPath{};
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        oPath = orloj->getNoteEdit()->getCurrentNote()->getOutlineKey();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        oPath = orloj->getOutlineHeaderEdit()->getCurrentOutline()->getKey();
    }
    QString pathPrefix{};
    if(stringEndsWith(oPath, File::EXTENSION_MD_MD)) {
        pathPrefix = QString::fromStdString(oPath.substr(0, oPath.length()-3));
    } else {
        pathPrefix = QString::fromStdString(oPath);
    }
    pathPrefix.append(".");
    QString pathSuffix{"image.png"};
    QString path = pathPrefix + pathSuffix;
    while(isDirectoryOrFileExists(path.toStdString().c_str())) {
        pathSuffix.prepend("_");
        path = pathPrefix + pathSuffix;
    }

    statusBar->showInfo(tr("Saving pasted image data to file: '%1'").arg(path.toStdString().c_str()));
    image.save(path);

    // inject link to file to O
    injectImageLinkToEditor(path, QString{"image"});
}

void MainWindowPresenter::doActionRunToolDialogAnywhere()
{
    QString phrase{};
    QString toolId{KnowledgeTool::WIKIPEDIA};

    doActionOpenRunToolDialog(phrase, toolId, true);
}

void MainWindowPresenter::doActionOpenRunToolDialog(
    QString& phrase,
    QString& toolId,
    bool openDialog
) {
    MF_DEBUG("SIGNAL handled: open run tool dialog..." << endl);

    // if phrase is empty, then use active context
    if(phrase.isEmpty()) {
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            phrase = orloj->getNoteEdit()->getView()->getNoteEditor()->getToolPhrase();
        } else if(
            orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
            || orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
        ) {
            Outline* o = orloj->getOutlineView()->getCurrentOutline();
            if(o) {
                phrase = QString::fromStdString(o->getName());
            }
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
            Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
            if(note) {
                phrase = QString::fromStdString(note->getName());
            }
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            phrase = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getToolPhrase();
        }
        else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_LIST_OUTLINES)) {
            int row = orloj->getOutlinesTable()->getCurrentRow();
            if(row != OutlinesTablePresenter::NO_ROW) {
                QStandardItem* item
                    = orloj->getOutlinesTable()->getModel()->item(row);
                if(item) {
                    Outline* outline = item->data(Qt::UserRole + 1).value<Outline*>();
                    phrase = QString::fromStdString(outline->getName());
                }
            }
        }
    }
    this->runToolDialog->setPhraseText(phrase);

    if(!this->runToolDialog->selectToolById(toolId.toStdString())) {
        QMessageBox::critical(
            &view,
            tr("Run Knowledge Tool Error"),
            tr("Unknown tool to run '%1'.").arg(toolId));
        return;
    }
    QString templateText =
        QString::fromStdString(
            KnowledgeTool::getUrlTemplateForToolId(
                this->runToolDialog->getSelectedToolId()));
    if(templateText.length() == 0) {
        QMessageBox::critical(
            &view,
            tr("Open Knowledge Tool Dialog Error"),
            tr("Unable to construct URL to open for unknown tool '%1'.").arg(toolId));
        return;
    }
    this->runToolDialog->setTemplateText(templateText);

    if(openDialog) {
        this->runToolDialog->show();
    }
}

void MainWindowPresenter::handleRunTool()
{
    this->runToolDialog->hide();

    string selectedTool{
        this->runToolDialog->getSelectedTool().toStdString()
    };

    QString phrase=this->runToolDialog->getPhraseText();
    if(phrase.length() == 0) {
        QMessageBox msgBox{
            QMessageBox::Critical,
            QObject::tr("Empty Phrase"),
            QObject::tr("Phrase to search/explain/process is empty.")
        };
        msgBox.exec();
        return;
    }

    // get & check template text validity
    QString templateText = this->runToolDialog->getTemplateText();

    // phrase replace @ template > get command, if invalid, then fallback
    QString command = templateText.replace(
        QString::fromStdString(KnowledgeTool::TOOL_PHRASE), phrase
    );

    // RUN tool
    QDesktopServices::openUrl(QUrl{command});
}

void MainWindowPresenter::statusInfoPreviewFlickering()
{
    statusBar->showInfo(
        QString(
            tr(
                "HTML Note preview flickering can be eliminated by setting Math "
                "support and Diagram support to disable in Preferences menu")));
}

/*
 * See InsertLinkDialog for link creation hints
 */
void MainWindowPresenter::handleFormatLink()
{
    insertLinkDialog->hide();

    QString path{};
    if(insertLinkDialog->isCopyToRepo()) {
        copyLinkOrImageToRepository(insertLinkDialog->getPathText().toStdString(), path);
    } else {
        path = insertLinkDialog->getPathText();
    }

    // IMPROVE make this reusable method
    QString text{"["};
    text += insertLinkDialog->getLinkText();
    text += "](";
    text += QString{path}.replace(" ","%20");
    text += ")";

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        if(orloj->getNoteEdit()->getView()->getNoteEditor()->getSelectedText().size()) {
            orloj->getNoteEdit()->getView()->getNoteEditor()->removeSelectedText();
        }
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false, 1);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        if(orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getSelectedText().size()) {
            orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->removeSelectedText();
        }
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false, 1);
    }
}

void MainWindowPresenter::doActionFormatImage()
{
    if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
        insertImageDialog->getCopyCheckBox()->setEnabled(true);
    } else {
        insertImageDialog->getCopyCheckBox()->setChecked(false);
        insertImageDialog->getCopyCheckBox()->setEnabled(false);
    }

    insertImageDialog->show();
}

void MainWindowPresenter::injectImageLinkToEditor(
        const QString& path,
        const QString& alternateText)
{
    QString text{"!["};
    if(alternateText.size()) {
        text += alternateText;
    } else {
        text += insertImageDialog->getAlternateText();
    }
    text += "](";
#ifdef _WIN32
    // image links are processed by HTML browser > \s must be replaced with /s
    // (attachments use \s as the path is used by OS tools)
    text +=  QString{path}.replace("\\", "/").replace(" ","%20");
#else
    text += QString{path}.replace(" ","%20");
#endif
    text += ")";

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text, false, 2);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text, false);
    }
}

void MainWindowPresenter::handleFormatImage()
{
    insertImageDialog->hide();

    QString path{};
    if(insertImageDialog->isCopyToRepo()) {
        copyLinkOrImageToRepository(insertImageDialog->getPathText().toStdString(), path);
    } else {
        path = insertImageDialog->getPathText();
    }

    injectImageLinkToEditor(path, QString{});
}

void MainWindowPresenter::doActionFormatHr()
{
    QString text{"\n---"};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->insertMarkdownText(text);
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->insertMarkdownText(text);
    }
}

void MainWindowPresenter::doActionOutlineNew()
{
    newOutlineDialog->show(
        QString::fromStdString(config.getMemoryPath()),
        mind->remind().getStencils(ResourceType::OUTLINE),
        Configuration::getInstance().getActiveRepository()->getType()
    );
}

bool MainWindowPresenter::checkWingmanAvailability()
{
    if(stopWingman) {
        statusBar->showError(
            tr("Wingman is busy - wait for the running request or stop it"));
        return false;
    }
    if(!config.isWingman()) {
        QMessageBox msgBox{
            QMessageBox::Critical,
            QObject::tr("Wingman Not Available"),
            QObject::tr(
                "Wingman provider is either not configured or "
                "initialized - see MindForger Preferences (Wingman tab).")
        };
        msgBox.exec();
        return false;
    }

    return true;
}

void MainWindowPresenter::handleWingmanMenuAction(const std::string& prompt)
{
    if(!checkWingmanAvailability()) {
        return;
    }

    handleActionWingman(false);
    this->wingmanDialog->setPrompt(prompt);
    this->wingmanDialog->appendPromptToChat(prompt);
    slotRunWingmanFromDialog(true);
}

void MainWindowPresenter::handleActionWingman(bool showDialog)
{
    MF_DEBUG("SIGNAL handled: WINGMAN CHAT dialog requests PROMPT run..." << endl);

    if(!checkWingmanAvailability()) {
        return;
    }

    // get PHRASE from the active context:
    // - N editor: get word under cursor OR selected text
    // - N tree: get N name
    // - O tree: get O name
    // - ...
    QString contextTextName{};
    QString contextText{};
    WingmanDialogModes contextType{WingmanDialogModes::WINGMAN_DIALOG_MODE_TEXT};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        contextText = orloj->getNoteEdit()->getView()->getNoteEditor()->getToolPhrase();
        contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_TEXT;
    } else if(
        orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
        || orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
    ) {
        Outline* o = orloj->getOutlineView()->getCurrentOutline();
        if(o) {
            contextTextName = QString::fromStdString(o->getName());
            string contextTextStr{};
            auto oFormat = o->getFormat();
            o->setFormat(MarkdownDocument::Format::MARKDOWN);
            mdRepresentation->to(o, &contextTextStr);
            o->setFormat(oFormat);
            contextText = QString::fromStdString(contextTextStr);
            contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_OUTLINE;
        }
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        if(note) {
            contextTextName = QString::fromStdString(note->getName());
            string contextTextStr{};
            mdRepresentation->to(note, &contextTextStr);
            contextText = QString::fromStdString(contextTextStr);
            contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_NOTE;
        }
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        contextText = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getToolPhrase();
        contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_TEXT;
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_LIST_OUTLINES)) {
        int row = orloj->getOutlinesTable()->getCurrentRow();
        if(row != OutlinesTablePresenter::NO_ROW) {
            QStandardItem* item
                = orloj->getOutlinesTable()->getModel()->item(row);
            if(item) {
                Outline* o = item->data(Qt::UserRole + 1).value<Outline*>();
                if(o) {
                    contextTextName = QString::fromStdString(o->getName());
                    string contextTextStr{};
                    auto oFormat = o->getFormat();
                    o->setFormat(MarkdownDocument::Format::MARKDOWN);
                    mdRepresentation->to(o, &contextTextStr);
                    o->setFormat(oFormat);
                    contextText = QString::fromStdString(contextTextStr);
                    contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_OUTLINE;
                }
            }
        }
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        int row = orloj->getOutlinesMap()->getCurrentRow();
        if(row != OutlinesTablePresenter::NO_ROW) {
            QStandardItem* item
                = orloj->getOutlinesMap()->getModel()->item(row);
            if(item) {
                Note* note = item->data(Qt::UserRole + 1).value<Note*>();
                if(note) {
                    contextTextName = QString::fromStdString(note->getName());
                    string contextTextStr{};
                    mdRepresentation->to(note, &contextTextStr);
                    contextText = QString::fromStdString(contextTextStr);
                    contextType = WingmanDialogModes::WINGMAN_DIALOG_MODE_OUTLINE;
                }
            }
        }
    }

    if(showDialog) {
        this->wingmanDialog->show(
            contextType,
            contextTextName,
            contextText,
            mind->getWingman()->getPredefinedOPrompts(),
            mind->getWingman()->getPredefinedNPrompts(),
            mind->getWingman()->getPredefinedTPrompts()
        );
    } else {
        this->wingmanDialog->setup(
            contextType,
            contextTextName,
            contextText,
            mind->getWingman()->getPredefinedOPrompts(),
            mind->getWingman()->getPredefinedNPrompts(),
            mind->getWingman()->getPredefinedTPrompts()
        );
    }
}

void MainWindowPresenter::slotRunWingmanFromDialog(bool showDialog)
{
    // pull prompt from the dialog & prepare prompt from the dialog
    string prompt = this->wingmanDialog->getPrompt();

    replaceAll(
        CTX_INCLUDE_NAME,
        this->wingmanDialog->getContextNameText().toStdString(),
        prompt);
    replaceAll(
        CTX_INCLUDE_TEXT,
        this->wingmanDialog->getContextText().toStdString(),
        prompt);

    if(showDialog) {
        this->wingmanDialog->show();
    }

    // RUN Wingman
    QString promptLabel{QString(tr("Wingman is runnning inferences..."))};
    this->wingmanDialog->setPromptsLabel(promptLabel);
    statusBar->showInfo(promptLabel);

    // run
    CommandWingmanChat commandWingmanChat{
        prompt,
        "",
        WingmanStatusCode::WINGMAN_STATUS_CODE_OK,
        "",
        "",
        0,
        0,
        ""
    };
    // measure time
    auto start = std::chrono::high_resolution_clock::now();
    // it is not known how long it takes: maximum 0 is an animated bar
    this->wingmanDialog->resetProgress(0);
    this->wingmanDialog->setProgressVisible(true);
    if(runWingmanRequest(commandWingmanChat)) {
        statusBar->showInfo(
            QString(tr("Wingman received an answer from the LLM provider")));
    }
    this->wingmanDialog->setProgressVisible(false);
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end - start);
    // wingmanProgressDialog->hide();
    LlmProviderConfig* activeLlmProvider = config.getLlmProviderById(config.getActiveLlmProviderId());
    string answerDescriptor{
        "[provider: " + (activeLlmProvider ? activeLlmProvider->displayName : "N/A") +
        ", model: " + commandWingmanChat.answerLlmModel +
        ", tokens (prompt/answer): " +
        std::to_string(commandWingmanChat.promptTokens) + "/" + std::to_string(commandWingmanChat.answerTokens) +
        ", time: " +
        std::to_string(duration.count()) +
        "s, status: " +
        (commandWingmanChat.status==WingmanStatusCode::WINGMAN_STATUS_CODE_OK?"OK":"ERROR") +
        "]"
    };

    // PUSH answer to the chat dialog
    if(WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR == commandWingmanChat.status) {
        this->wingmanDialog->appendAnswerToChat(
            commandWingmanChat.errorMessage,
            answerDescriptor,
            this->wingmanDialog->getContextType(),
            true
        );
    } else {
        this->wingmanDialog->appendAnswerToChat(
            commandWingmanChat.answerMarkdown,
            answerDescriptor,
            this->wingmanDialog->getContextType()
        );
    }

    this->wingmanDialog->setLastPromptLabel();
    this->wingmanDialog->selectPrompt();
}

void MainWindowPresenter::slotWingmanAppendFromDialog()
{
    if(this->wingmanDialog->getLastAnswer().length()) {
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            if(orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getSelectedText().size()) {
                orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->appendAfterSelectedText(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer appended after selected text in the Notebook header.")));
            } else{
                orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->appendAfterCursor(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer appended after the cursor in the Notebook header.")));
            }
            this->wingmanDialog->hide();
            return;
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            if(orloj->getNoteEdit()->getView()->getNoteEditor()->getSelectedText().size()) {
                orloj->getNoteEdit()->getView()->getNoteEditor()->appendAfterSelectedText(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer appended after selected text in the Note editor.")));
            } else{
                orloj->getNoteEdit()->getView()->getNoteEditor()->appendAfterCursor(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer appended after the cursor in the Note editor.")));
            }
            this->wingmanDialog->hide();
            return;
        } else {
            statusBar->showInfo(
                QString(
                    tr("Unable to append after selected text with Wingman's answer in non-edit perspective.")));
            return;
        }
    }
    statusBar->showInfo(QString(tr("No answer from Wingman to append after selected text - run a prompt.")));
}

void MainWindowPresenter::slotWingmanReplaceFromDialog()
{
    if(this->wingmanDialog->getLastAnswer().length()) {
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            if(orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->getSelectedText().size()) {
                orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->replaceSelectedText(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer replaced selected text in Notebook header.")));
                this->wingmanDialog->hide();
            } else{
                QMessageBox::critical(
                    &view,
                    tr("Wingman Action Error"),
                    tr("Unable to replace Notebook header text - no text selected.")
                );
            }
            return;
        } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            if(orloj->getNoteEdit()->getView()->getNoteEditor()->getSelectedText().size()) {
                orloj->getNoteEdit()->getView()->getNoteEditor()->replaceSelectedText(
                    this->wingmanDialog->getLastAnswer());
                statusBar->showInfo(QString(tr("Wingman's answer replaced selected text in Note text.")));
                this->wingmanDialog->hide();
            } else{
                QMessageBox::critical(
                    &view,
                    tr("Wingman Action Error"),
                    tr("Unable to replace Note text - no text selected.")
                );
            }
            return;
        } else {
            statusBar->showInfo(
                QString(
                    tr("Unable to replace selected text with Wingman's answer in non-edit perspective.")));
            return;
        }
    }
    statusBar->showInfo(QString(tr("No answer from Wingman to replace selected text - run a prompt.")));
}

void MainWindowPresenter::doActionOutlineOrNoteNew()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE))
    {
        doActionNoteNew();
    } else {
        doActionOutlineNew();
    }
}

void MainWindowPresenter::handleOutlineNew()
{
    string name = newOutlineDialog->getOutlineName().toStdString();

    // preamble
    vector<string*>* preamble = nullptr;
    if(newOutlineDialog->getPreamble().size()) {
        string* preambleText = new string{newOutlineDialog->getPreamble().toStdString()};
        preamble = new vector<string*>{};
        stringToLines(preambleText, *preamble);
        delete preambleText;
    }

    string outlineKey = mind->outlineNew(
        &name,
        newOutlineDialog->getImportance(),
        newOutlineDialog->getUrgency(),
        newOutlineDialog->getProgress(),
        &newOutlineDialog->getTags(),
        preamble,
        newOutlineDialog->getStencil());

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_LIST_OUTLINES)) {
        // IMPROVE PERF add only 1 new outline + sort table (don't load all outlines)
        orloj->getOutlinesTable()->refresh(mind->getOutlines());
    }
    // else Outlines are refreshed on facet change

    // open newly create outline
    Outline* o = mind->remind().getOutline(outlineKey);
    if(o) {
        orloj->showFacetOutline(o);
        statusBar->showInfo(QString(tr("Notebook "))+QString::fromStdString(o->getName()));
    }
}

void MainWindowPresenter::doActionOutlineEdit()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        Outline* o = orloj->getOutlineView()->getCurrentOutline();
        if(o) {
            if(withWriteableOutline(o->getKey())) {
                orloj->showFacetOutlineHeaderEdit(o);
            }
            return;
        }
    }
    QMessageBox::critical(&view, tr("Edit Notebook"), tr("Please open an Notebook to edit."));
}

/**
 * @brief Show error dialog if Outline is not writeable.
 * @param outlineKey    key of the Outline whose writability should be checked
 * @return `true` if Outline is writeabl, else show dialog and return `false`
 */
bool MainWindowPresenter::withWriteableOutline(const std::string& outlineKey)
{
    if(!mind->remind().canRemember(outlineKey)) {
        QMessageBox::critical(
            &view,
            tr("🔒 Notebook Write Error"),
            QString{tr("Notebook file is read-only and cannot be written:\n'%1' ")}.arg(outlineKey.c_str())
        );
        return false;
    }
    return true;
}

void MainWindowPresenter::handleNoteNew()
{
    int offset
        = orloj->getOutlineView()->getOutlineTree()->getCurrentRow();
    if(offset == OutlineTreePresenter::NO_ROW) {
        offset = NO_PARENT;
    } else {
        if(newNoteDialog->isPositionBelow()) {
            offset++;
        }
        // else position is ABOVE
    }

    MF_DEBUG("New N: current N offset: " << offset << endl);

    u_int16_t depth;
    Note* n = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(n) {
        depth = n->getDepth();
    } else {
        depth = 0;
    }

    string name = newNoteDialog->getNoteName().toStdString();
    Note* note = mind->noteNew(
        orloj->getOutlineView()->getCurrentOutline()->getKey(),
        // IMPROVE get parent note number from selection (if selected)
        offset,
        &name,
        depth,
        &newNoteDialog->getTags(),
        newNoteDialog->getProgress(),
        newNoteDialog->getStencil());
    if(note) {
        auto oKey = orloj->getOutlineView()->getCurrentOutline()->getKey();
        if(withWriteableOutline(oKey)) {
            mind->remember(oKey);
            if(note->isShortcut()) {
                mind->noteShortcutTo(note, newNoteDialog->getShortcutTarget());
            }

            // insert new N and select it in the tree
            orloj->getOutlineView()->insertAndSelect(note);

            // IMPROVE smarter refresh of outline tree (do less than overall load)
            //orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());

            if(newNoteDialog->isOpenInEditor()) {
                orloj->showFacetNoteEdit(note);
            } else {
                orloj->showFacetNoteView(note);
            }
        }
    } else {
        QMessageBox::critical(&view, tr("New Note"), tr("Failed to create new Note!"));
    }
}

void MainWindowPresenter::doActionChooseShortcutTarget()
{
    vector<Note*> notes{};
    mind->getAllNotes(notes);
    Outline::sortByRead(notes);
    vector<Outline*> outlines{mind->getOutlines()};
    Outline::sortByName(outlines);
    shortcutTargetDialog->show(notes, outlines);
}

void MainWindowPresenter::handleShortcutTarget()
{
    Thing* choice = shortcutTargetDialog->getChoice();
    if(Note* note = dynamic_cast<Note*>(choice)) {
        newNoteDialog->setShortcutTarget(SemanticTarget::of(note));
    } else if(Outline* outline = dynamic_cast<Outline*>(choice)) {
        newNoteDialog->setShortcutTarget(SemanticTarget::of(outline));
    }
}

void MainWindowPresenter::doActionNoteShortcutTarget()
{
    if(!orloj->isFacetActiveOutlineOrNoteView()) {
        return;
    }
    Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!note || !note->isShortcut()) {
        statusBar->showInfo(tr("Select a Shortcut Note (X >>>) to go to its target"));
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    SemanticTarget target = semantics.getShortcutTarget(note);
    if(!target.isValid()) {
        statusBar->showInfo(
            tr("Shortcut Note has no target - add a link to the Notebook or Note it "
               "stands for"));
        return;
    }
    if(!semantics.getRepairableShortcutLink(note).empty()
       && !note->getOutline()->isReadOnly()
       && QMessageBox::question(
              &view, tr("Repair Link"),
              tr("The link of the Shortcut Note is broken, but its target is known: "
                 "'%1'. Do you want to repair the link?")
                  .arg(QString::fromStdString(target.getName())))
           == QMessageBox::Yes)
    {
        mind->noteShortcutRepair(note);
    }
    showFoundThing(target.outline, target.note);
}

void MainWindowPresenter::doActionOutlineClone()
{
    Outline* o = orloj->getOutlineView()->getCurrentOutline();
    if(o) {
        Outline* clonedOutline = mind->outlineClone(o->getKey());
        if(clonedOutline) {
            orloj->getOutlineView()->refresh(clonedOutline);
            orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());
        } else {
            QMessageBox::critical(&view, tr("Clone Notebook"), tr("Failed to clone Notebook!"));
        }
    } else {
        QMessageBox::critical(&view, tr("Clone Notebook"), tr("Please open and Notebook to be cloned."));
    }
}

void MainWindowPresenter::doActionOutlineOntology()
{
    if(!orloj->isFacetActiveOutlineOrNoteView()) {
        QMessageBox::critical(
            &view, tr("Make Notebook ontology"),
            tr("Notebook can be marked as ontology only when viewed."));
        return;
    }
    Outline* o = orloj->getOutlineView()->getCurrentOutline();
    const QString name = QString::fromStdString(o->getName());
    const vector<Outline*> ontologies = mind->remind().getSemantics().getOntologies();
    // not a toggle: w/o the tag a new empty Ontology Notebook would be created on the
    // next new term
    if(ontologies.size() == 1 && o->isOntology()) {
        statusBar->showInfo(tr("Notebook '%1' already is the ontology").arg(name));
        return;
    }
    QStringList others{};
    for(Outline* other:ontologies) {
        if(other != o) others << "'" + QString::fromStdString(other->getName()) + "'";
    }
    if(!others.isEmpty()
       && QMessageBox::question(
              &view, tr("Make Notebook ontology"),
              tr("The ontology is %1 now. Do you want to define new terms in '%2' "
                 "instead?\n\n"
                 "Terms which are already defined keep working, no Note is changed or "
                 "moved.")
                  .arg(others.join(", "), name),
              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel)
           != QMessageBox::Yes)
    {
        return;
    }
    if(makeOntology(o)) {
        statusBar->showInfo(
            tr("Notebook '%1' successfully marked as ontology").arg(name));
    }
}

void MainWindowPresenter::doActionOutlineHome()
{
    if(orloj->isFacetActiveOutlineOrNoteView()) {
        const Tag* t = mind->remind().getOntology().findOrCreateTag(Tag::KeyMindForgerHome());
        Outline* o = orloj->getOutlineView()->getCurrentOutline();
        if(withWriteableOutline(o->getKey())) {
            // if O has tag, then toggle (remove) it, else set the tag
            if(o->hasTag(t)) {
                o->removeTag(t);
                mind->remind().remember(o->getKey());
                statusBar->showInfo(tr("Home tag toggled/removed - Notebook '%1' is no longer home").arg(o->getName().c_str()));
            } else {
                if(mind->setOutlineUniqueTag(t, o->getKey())) {
                    statusBar->showInfo(tr("Notebook '%1' successfully marked as home").arg(o->getName().c_str()));
                }
            }
        }
    } else {
        QMessageBox::critical(&view, tr("Make Notebook home"), tr("Notebook can be marked as home only when viewed."));
    }
}

void MainWindowPresenter::doActionOutlineForget()
{
    if(orloj->isFacetActiveOutlineOrNoteView()
       && withWriteableOutline(orloj->getOutlineView()->getCurrentOutline()->getKey())
    ) {
        QMessageBox msgBox{
            QMessageBox::Question,
            tr("Forget Notebook"),
            tr("Do you really want to deprecate '") +
            QString::fromStdString(orloj->getOutlineView()->getCurrentOutline()->getName()) +
            tr("' Notebook?")
        };
        QStringList warnings{};
        if(orloj->getOutlineView()->getCurrentOutline()->isOntology()) {
            warnings << tr(
                "It is the Ontology Notebook: labels, icons, colors and templates of "
                "your terms are defined there. It can be restored in the Ontology "
                "dialog.");
        }
        const vector<Note*> shortcuts = mind->remind().getSemantics().getShortcutsTo(
            SemanticTarget::of(orloj->getOutlineView()->getCurrentOutline()));
        if(!shortcuts.empty()) {
            warnings << TermLook::lostShortcuts(shortcuts);
        }
        msgBox.setInformativeText(warnings.join("\n\n"));
        QPushButton* yes = msgBox.addButton("&Yes", QMessageBox::YesRole);
#ifdef __APPLE__
        yes->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_Y));
        yes->setToolTip("⌘Y");

        QPushButton* no =
#endif
        msgBox.addButton("&No", QMessageBox::NoRole);
#ifdef __APPLE__
        no->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_N));
        no->setToolTip("⌘N");
#endif
        msgBox.exec();

        QAbstractButton* choosen = msgBox.clickedButton();
        if(yes == choosen) {
            const string key = orloj->getOutlineView()->getCurrentOutline()->getKey();
            if(mind->outlineForget(key)) {
                orloj->slotShowOutlines();
            } else {
                QMessageBox::critical(
                    &view, tr("Forget Notebook"),
                    tr("Notebook was NOT forgotten, its file cannot be moved to "
                       "limbo:\n%1")
                        .arg(QString::fromStdString(key)));
            }
        } // else do nothing
    } else {
        QMessageBox::critical(&view, tr("Forget Notebook"), tr("Notebook can be forgotten only when viewed."));
    }
}

void MainWindowPresenter::doActionOutlineHtmlExport()
{
    exportOutlineToHtmlDialog->show();
}

void MainWindowPresenter::handleOutlineHtmlExport()
{
    QString filePath = exportOutlineToHtmlDialog->getFilePath();
    if(isDirectoryOrFileExists(filePath.toStdString().c_str())) {
        QMessageBox::critical(&view, tr("Export Error"), tr("Specified file path already exists!"));
    } else {
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
        ) {
            Outline* o = orloj->getOutlineView()->getCurrentOutline();
            if(o) {
                if(mind->remind().exportToHtml(o, filePath.toStdString())) {
                    statusBar->showInfo(
                        QString(tr("Notebook exported to HTML file '%1'")).arg(filePath));
                } else {
                    QMessageBox::critical(
                        &view,
                        tr("Export Error"),
                        QString(tr("Unable to write file '%1'!")).arg(filePath));
                }
                return;
            }
        }

        QMessageBox::critical(&view, tr("Export Error"), tr("Unable to find Notebook to export!"));
    }
}

void MainWindowPresenter::doActionOutlineMarkdownExport()
{
    exportOutlineToMarkdownDialog->show();
}

void MainWindowPresenter::handleOutlineMarkdownExport()
{
    QString filePath = exportOutlineToMarkdownDialog->getFilePath();
    if(isDirectoryOrFileExists(filePath.toStdString().c_str())) {
        QMessageBox::critical(&view, tr("Export Error"), tr("Specified file path already exists!"));
    } else {
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
             ||
           orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
        ) {
            Outline* o = orloj->getOutlineView()->getCurrentOutline();
            if(o) {
                if(mind->remind().exportToMarkdown(o, filePath.toStdString())) {
                    statusBar->showInfo(
                        QString(tr("Notebook exported to Markdown file '%1'")).arg(filePath));
                } else {
                    QMessageBox::critical(
                        &view,
                        tr("Export Error"),
                        QString(tr("Unable to write file '%1'!")).arg(filePath));
                }
                return;
            }
        }

        QMessageBox::critical(&view, tr("Export Error"), tr("Unable to find Notebook to export!"));
    }
}

void MainWindowPresenter::doActionMindCsvExport()
{
    exportMemoryToCsvDialog->show();
}

void MainWindowPresenter::handleMindCsvExport()
{
    if(exportMemoryToCsvDialog->isExportRunning()) {
        return;
    }

    string filePath = exportMemoryToCsvDialog->getFilePath().toStdString();
    if(isDirectoryOrFileExists(filePath.c_str())) {
        QMessageBox::critical(
            exportMemoryToCsvDialog,
            tr("Export Error"),
            tr("Specified file path already exists!")
        );
        return;
    }

    map<const Tag*,int> tagsCardinality{};
    mind->getTagsCardinality(tagsCardinality);
    // dialog takes ownership and runs the export w/o blocking UI event loop
    exportMemoryToCsvDialog->runExport(
        mind->remind().createCsvExport(
            filePath,
            tagsCardinality,
            exportMemoryToCsvDialog->isOheTags()
            ?exportMemoryToCsvDialog->getOheTagsCardinality()
            :-1
        )
    );
}

void MainWindowPresenter::handleMindCsvExportFinished(bool success, QString message)
{
    if(success) {
        statusBar->showInfo(message);
    } else {
        statusBar->showError(message);
    }
}

void MainWindowPresenter::doActionOutlineTWikiImport()
{
    QString homeDirectory
        = QStandardPaths::locate(QStandardPaths::HomeLocation, QString(), QStandardPaths::LocateDirectory);

    QFileDialog importDialog{&view};
    importDialog.setWindowTitle(tr("Import TWiki File"));
    importDialog.setFileMode(QFileDialog::ExistingFile);
    importDialog.setDirectory(homeDirectory);
    importDialog.setViewMode(QFileDialog::Detail);

    QStringList directoryNames{};
    if(importDialog.exec()) {
        directoryNames = importDialog.selectedFiles();
        if(directoryNames.size()==1) {
            mind->learnOutlineTWiki(directoryNames[0].toStdString());

            // refresh O view
            if(config.getActiveRepository()->getMode()==Repository::RepositoryMode::REPOSITORY) {
                orloj->showFacetOutlineList(mind->getOutlines());
            } else {
                if(mind->getOutlines().size()>0) {
                    orloj->showFacetOutline(*mind->getOutlines().begin());
                }
            }
            statusBar->showMindStatistics();
        } // else too many files
    } // else directory closed / nothing choosen
}

void MainWindowPresenter::doActionNoteNew()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE))
    {
        Outline* o = orloj->getOutlineView()->getCurrentOutline();
        if(withWriteableOutline(o->getKey())) {
            newNoteDialog->show(
                QString::fromStdString(o->getKey()),
                mind->remind().getStencils(ResourceType::NOTE),
                config.getActiveRepository()->getType()
            );
        }
    } else {
        QMessageBox::critical(&view, tr("New Note"), tr("Open and view a Notebook to create new Note."));
    }
}

void MainWindowPresenter::doActionOutlineOrNoteEdit()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        if(note) {
            if(withWriteableOutline(note->getOutline()->getKey())) {
                orloj->showFacetNoteEdit(note);
            }
            return;
        }
    }

    doActionOutlineEdit();
}

void MainWindowPresenter::doActionNoteEdit()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        if(note) {
            if(withWriteableOutline(note->getOutline()->getKey())) {
                orloj->showFacetNoteEdit(note);
            }
            return;
        }
    }

#ifdef __APPLE__
    doActionOutlineEdit();
#else
    QMessageBox::critical(&view, tr("Edit Note"), tr("Please select a Note to edit in the Notebook."));
#endif
}

void MainWindowPresenter::doActionNoteExternalEdit()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        if(note) {
            // check whether external editor is configured & open preferences if not
            if(!config.isExternalEditorCmd()) {
                QMessageBox::critical(
                    &view,
                    tr("Edit Note with External Editor Error"),
                    tr("External editor command is not configured in preferences (Editor tab).")
                );

                // let user to configure external editor
                configDialog->show();

                return;
            }

            // export Note to file in temp directory
            string tempFilePath{getNewTempFilePath(File::EXTENSION_MD_MD)};
            string noteStrMd{
                "# " + note->getName() + "\n"
                + note->getDescriptionAsString()
            };
            stringToFile(tempFilePath, noteStrMd);

            // prepare dialog message with command which will be run (file path)
            string cmd{config.getExternalEditorCmd() + " " + tempFilePath};

            // open modal dialog to block MindForger usage
#ifdef MF_MODAL_DIALOG_DOES_NOT_WORK
            // PROBLEM: blocking
            QMessageBox::information(
                &view,
                tr("Edit Note with External Editor"),
                tr("Running command: '%1'").arg(cmd.c_str()),
                QMessageBox::NoButton
            );

            // PROBLEM: black background ~ dialog not rendered
            QDialog* dialog = new AddLibraryDialog(&view);
            Qt::WindowFlags flags = dialog->windowFlags();
            dialog->setWindowFlags(flags | Qt::Tool);
            dialog->show();
            // force processing of all events and refresh
            QCoreApplication::processEvents();
#endif
            this->statusBar->showInfo(
                tr(
                    "Running command: '%1'. Close external editor to return "
                    "control back to MindForger."
                ).arg(cmd.c_str())
            );

            // run external editor
            if(!system(NULL)) {
                string errorMessage{
                    "Error: unable to run external editor as C++ command processor "
                    "is not available"
                };
                MF_DEBUG(errorMessage << endl);
                statusBar->showError(errorMessage);
                QMessageBox::critical(
                    &view,
                    tr("Edit Note with External Editor Error"),
                    tr(errorMessage.c_str())
                );
                return;
            }

            MF_DEBUG("Running external editor: '" << cmd << "'" << endl);
            int statusCode = system(cmd.c_str());
            MF_DEBUG("External editor finished with status: " << statusCode << endl);
            if(statusCode) {
                cerr << "External editor failed with status: " << statusCode << endl;
            }

            // paste text BACK to Note
            if(isFile(tempFilePath.c_str())) {
                vector<string*> description{};
                size_t fileSize{};
                fileToLines(&tempFilePath, description, fileSize);

                // kill the first line if title
                if(description.size()
                   && description[0]
                   && description[0]->size() > 2
                   && description[0]->at(0) == '#'
                   && description[0]->at(1) == ' '
                ) {
                    delete description[0];
                    description.erase(description.begin());
                }

                // update note
                if(description.size()) {
                    note->setDescription(description);
                } else {
                    note->clearDescription();
                }
            }

            // update view
            this->orloj->showFacetNoteView(note);

            // close modal dialog
            statusBar->clear();

            // save updated N
            mind->remember(orloj->getOutlineView()->getCurrentOutline()->getKey());

            return;
        }
    }

    QMessageBox::critical(
        &view,
        tr("Edit Note with External Editor"),
        tr("Please select a Note to edit in the Notebook.")
    );
}

void MainWindowPresenter::doActionNoteHoist()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE))
    {
        config.setUiHoistedMode(getMainMenu()->getView()->actionViewHoist->isChecked());
        orloj->applyFacetHoisting();
    }
}

void MainWindowPresenter::doActionNoteLeave()
{
    orloj->slotShowOutlines();
}

void MainWindowPresenter::doActionNoteForget()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        if(note) {
            QMessageBox msgBox{
                QMessageBox::Question,
                tr("Delete Note"),
                tr("Do you really want to delete note '") +
                QString::fromStdString(note->getName()) +
                tr("' along with its child notes?")
            };
            QPushButton* yes = msgBox.addButton("&Yes", QMessageBox::YesRole);
#ifdef __APPLE__
            yes->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_Y));
            yes->setToolTip("⌘Y");
#endif
            QPushButton* no = msgBox.addButton("&No", QMessageBox::NoRole);
#ifdef __APPLE__
            no->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_N));
            no->setToolTip("⌘N");
#endif
            // protect integrity of the Ontology and Shortcut Notes
            QStringList warnings{};
            const vector<SemanticTermUse> usedTerms
                = mind->remind().getSemantics().getUsedDefinitions(note);
            if(!usedTerms.empty()) {
                warnings << TermLook::usedDefinitions(usedTerms);
            }
            const vector<Note*> shortcuts
                = mind->remind().getSemantics().getShortcutsTo(
                    SemanticTarget::of(note));
            if(!shortcuts.empty()) {
                warnings << TermLook::lostShortcuts(shortcuts);
            }
            if(!warnings.isEmpty()) {
                msgBox.setIcon(QMessageBox::Warning);
                msgBox.setInformativeText(warnings.join("\n\n"));
                msgBox.setDefaultButton(no);
            }
            msgBox.exec();

            QAbstractButton* choosen = msgBox.clickedButton();
            if(yes == choosen) {
                // delete selected row & SELECT and adjacent row:
                //   - row is always deleted INCLUDING children
                //   - adjacent row must be identified BEFORE deleting the row
                // consider the following scenarios:
                //   - N is the first row in O
                //     > row 0 w/ chidlren will be deleted and new row 0
                //       will be selected AFTER the delete (if any N remains in O)
                //   - there are Ns above row to be deleted
                //     > simplest scenario - N above N to be deleted will be selected
                //   - N is the last N in O, it has children and it is deleted including children
                //     > no row is selected in this case

                Note* adjacentNote = nullptr;
                if(orloj->getOutlineView()->getOutlineTree()->getModel()->rowCount() > 1) {
                    adjacentNote = orloj->getOutlineView()->getOutlineTree()->getAdjacentNote();
                }

                Outline* outline = mind->noteForget(note);
                mind->remember(outline);
                orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());

                if(orloj->getOutlineView()->getOutlineTree()->getModel()->rowCount()) {
                    if(adjacentNote) {
                        orloj->getOutlineView()->selectRowByNote(adjacentNote);
                    } else {
                        orloj->getOutlineView()->getOutlineTree()->selectRow(0);
                    }
                }
            }
            return;
        }
    }
    QMessageBox::critical(&view, tr("Forget Note"), tr("Please select a Note to forget."));
}

void MainWindowPresenter::doActionNoteExtract()
{
    // TODO distinguish HEADER and NOTE - different places from where to get text
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        // try to get N (might be null if O's header is being edited)
        Note* n = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
        QString selectedText;
        if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            selectedText = orloj->getOutlineHeaderEdit()->getSelectedText();
        } else {
            selectedText = orloj->getNoteEdit()->getSelectedText();
        }

        if(selectedText.isEmpty()) {
            QMessageBox::critical(&view, tr("Extract Note"), tr("Please select a text to extract."));
        } else {
            int offset = orloj->getOutlineView()->getOutlineTree()->getCurrentRow();
            if(offset == OutlineTreePresenter::NO_ROW) {
                offset = NO_PARENT;
            } else {
                offset++; // extracted N to be sibling below w/ same depth
            }

            static string defaultExtractedNoteName{"Extracted Note"};
            Note* extractedNote = mind->noteNew(
                        orloj->getOutlineView()->getCurrentOutline()->getKey(),
                        offset,
                        &defaultExtractedNoteName,
                        n?n->getDepth():0);
            if(extractedNote) {
                // parse selected text to description
                std::vector<std::string*> description{};
                string t{selectedText.toStdString()};
                mdRepresentation->description(&t, description);
                extractedNote->setDescription(description);

                mind->remember(orloj->getOutlineView()->getCurrentOutline()->getKey());
                // IMPROVE smarter refresh of outline tree (do less then overall load)
                orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());
                orloj->showFacetNoteEdit(extractedNote);
            } else {
                QMessageBox::critical(&view, tr("Extract Note"), tr("Failed to extract new Note!"));
            }
        }
    } else {
        QMessageBox::critical(&view, tr("Extract Note"), tr("Please select a Note, edit it and select a text to extract."));
    }
}

void MainWindowPresenter::doActionSpellCheck()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)
         ||
       orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)
    ) {
        if(config.isUiEditorLiveSpellCheck()) {
            NoteEditorView* editor = orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)
                ? orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()
                : orloj->getNoteEdit()->getView()->getNoteEditor();
            editor->checkDocumentSpelling();
        }
    }
}

void MainWindowPresenter::doActionNoteClone()
{
    Note* n = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(n && withWriteableOutline(n->getOutline()->getKey())) {
        QMessageBox::StandardButton choice;
        choice = QMessageBox::question(
            &view,
            tr("Clone Note"),
            tr("Do you want to clone Note '") + QString::fromStdString(n->getName()) + tr("' including its child notes?'?"),
            QMessageBox::StandardButton::Yes | QMessageBox::StandardButton::No | QMessageBox::StandardButton::Cancel
        );

        if(QMessageBox::StandardButton::Cancel != choice) {
            bool deep = choice == QMessageBox::Yes;
            Note* clonedNote = mind->noteClone(orloj->getOutlineView()->getCurrentOutline()->getKey(), n, deep);
            if(clonedNote) {
                mind->remind().remember(orloj->getOutlineView()->getCurrentOutline()->getKey());
                // IMPROVE smarter refresh of outline tree (do less then overall load)
                orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());
                // select Note in the tree
                QModelIndex idx
                    = orloj->getOutlineView()->getOutlineTree()->getView()->model()->index(n->getOutline()->getNoteOffset(clonedNote), 0);
                orloj->getOutlineView()->getOutlineTree()->getView()->setCurrentIndex(idx);
            } else {
                QMessageBox::critical(&view, tr("Clone Note"), tr("Failed to clone Note!"));
            }
        }
    } else {
        QMessageBox::critical(&view, tr("Clone Note"), tr("Please select a Note to be cloned."));
    }
}

void MainWindowPresenter::doActionOutlineShow()
{
    orloj->showFacetOutline(orloj->getOutlineView()->getCurrentOutline());
}

void MainWindowPresenter::selectNoteInOutlineTree(Note* note, Outline::Patch& patch, bool onUp)
{
    QModelIndex idx;
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        if(onUp) {
            idx = orloj->getOutlinesMap()->getModel()->index(patch.start, 0);
        } else {
            idx = orloj->getOutlinesMap()->getModel()->index(note->getOutline()->getNoteOffset(note), 0);
        }

        orloj->getOutlinesMap()->getView()->setCurrentIndex(idx);
    } else {
        if(onUp) {
            idx = orloj->getOutlineView()->getOutlineTree()->getView()->model()->index(patch.start, 0);
        } else {
            idx = orloj->getOutlineView()->getOutlineTree()->getView()->model()->index(note->getOutline()->getNoteOffset(note), 0);
        }
        orloj->getOutlineView()->getOutlineTree()->getView()->setCurrentIndex(idx);
    }
}

void MainWindowPresenter::doActionNoteFirst()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->noteFirst(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            // select Note in the tree
            this->selectNoteInOutlineTree(note, patch, true);
            statusBar->showInfo(QString(tr("Moved Note '%1' to be the first child")).arg(note->getName().c_str()));
        }
    } else {
        QMessageBox::critical(&view, tr("Move Note"), tr("Please select a Note to be moved."));
    }
}

void MainWindowPresenter::doActionNoteUp()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->noteUp(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            // select Note in the tree
            this->selectNoteInOutlineTree(note, patch, true);
            statusBar->showInfo(QString(tr("Moved up Note '%1'")).arg(note->getName().c_str()));
        }
    } else {
        QMessageBox::critical(&view, tr("Move Note"), tr("Please select a Note to be moved."));
    }
}

void MainWindowPresenter::doActionNoteDown()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->noteDown(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            // select Note in the tree
            this->selectNoteInOutlineTree(note, patch, false);
            statusBar->showInfo(QString(tr("Moved down Note '%1'").arg(note->getName().c_str())));
        }
    } else {
        QMessageBox::critical(&view, tr("Move Note"), tr("Please select a Note to be moved."));
    }
}

void MainWindowPresenter::doActionNoteLast()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->noteLast(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            // select Note in the tree
            this->selectNoteInOutlineTree(note, patch, false);
            statusBar->showInfo(QString(tr("Moved Note '%1' to be the last child")).arg(note->getName().c_str()));
        }
    } else {
        QMessageBox::critical(&view, tr("Move Note"), tr("Please select a Note to be moved."));
    }
}

void MainWindowPresenter::doActionNoteMoveUnder()
{
    Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        Outline* outline = note->getOutline();

        // Note can be moved under any Note but itself and its children
        vector<Note*> subtree{};
        outline->getAllNoteChildren(note, &subtree);
        std::set<const Note*> excluded{subtree.begin(), subtree.end()};
        excluded.insert(note);

        // Notes are offered in the outline order w/ depth indentation so that
        // Notes w/ the same name can be told apart by their parents
        vector<Thing*> targets{};
        vector<string> targetNames{};
        for(Note* n:outline->getNotes()) {
            if(!excluded.count(n)) {
                targets.push_back(n);
                targetNames.push_back(string(4*n->getDepth(), ' ') + n->getName());
            }
        }

        if(targets.empty()) {
            QMessageBox::information(
                &view,
                tr("Move Note"),
                tr("There is no other Note in this Notebook to move the Note under."));
            return;
        }

        moveNoteUnderDialog->FindOutlineByNameDialog::show(targets, &targetNames);
    } else {
        QMessageBox::critical(
            &view, tr("Move Note"), tr("Please select a Note to be moved."));
    }
}

void MainWindowPresenter::handleNoteMoveUnder()
{
    Note* note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!note) {
        QMessageBox::critical(
            &view, tr("Move Note"), tr("Please select a Note to be moved."));
        return;
    }

    Note* parent = static_cast<Note*>(moveNoteUnderDialog->getChoice());
    if(!parent) {
        statusBar->showInfo(tr("Target Note not found: %1")
                                .arg(moveNoteUnderDialog->getSearchedString()));
        return;
    }

    Outline::Patch patch{
        Outline::Patch::Diff::NO, 0,
        0}; // explicit initialization required by older GCC versions
    mind->noteMoveUnder(note, parent, &patch);
    if(patch.diff != Outline::Patch::Diff::NO) {
        mind->remind().remember(note->getOutline());
        orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
        orloj->getOutlineView()->selectRowByNote(note);
        statusBar->showInfo(
            tr("Moved Note '%1' under Note '%2'").arg(
                QString::fromStdString(note->getName()),
                QString::fromStdString(parent->getName())));
    } else {
        statusBar->showInfo(
            tr("Note '%1' is already the last child of Note '%2'").arg(
                QString::fromStdString(note->getName()),
                QString::fromStdString(parent->getName())));
    }
}

void MainWindowPresenter::doActionNotePromote()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->notePromote(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            statusBar->showInfo(QString(tr("Promoted Note '%1'")).arg(note->getName().c_str()));
        }
    } else {
        QMessageBox::critical(&view, tr("Promote Note"), tr("Please select a Note to be promoted."));
    }
}

void MainWindowPresenter::doActionNoteDemote()
{
    Note* note{};

    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
        note = orloj->getOutlinesMap()->getCurrentNote();
    } else {
        note = orloj->getOutlineView()->getOutlineTree()->getCurrentNote();
    }

    if(note && withWriteableOutline(note->getOutline()->getKey())) {
        // IMPROVE consider patch once in class (cross functions)
        Outline::Patch patch{Outline::Patch::Diff::NO,0,0}; // explicit initialization required by older GCC versions
        mind->noteDemote(note, &patch);
        if(patch.diff != Outline::Patch::Diff::NO) {
            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                mind->notebookTreeRemember(note->getOutline());
            } else {
                mind->remind().remember(note->getOutline());
            }

            if(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES)) {
                orloj->getOutlinesMap()->refresh(note->getOutline(), &patch);
            } else {
                orloj->getOutlineView()->getOutlineTree()->refresh(note->getOutline(), &patch);
            }

            statusBar->showInfo(QString(tr("Demoted Note '%1'")).arg(note->getName().c_str()));
        }
    } else {
        QMessageBox::critical(&view, tr("Demote Note"), tr("Please select a Note to be demoted."));
    }
}

void MainWindowPresenter::doActionEditFind()
{
    doActionFts();
}

void MainWindowPresenter::doActionEditFindAgain()
{
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        orloj->getNoteEdit()->getView()->getNoteEditor()->findStringAgain();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor()->findStringAgain();
    }
}

void MainWindowPresenter::doActionEditWordWrapToggle()
{
    NoteEditorView* editor{};
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        editor = orloj->getNoteEdit()->getView()->getNoteEditor();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        editor = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor();
    } else {
        return;
    }

    if(editor->wordWrapMode() == QTextOption::NoWrap) {
        editor->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    } else {
        editor->setWordWrapMode(QTextOption::NoWrap);
    }
}

void MainWindowPresenter::doActionEditRewrapParagraph()
{
    NoteEditorView* editor{};
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        editor = orloj->getNoteEdit()->getView()->getNoteEditor();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        editor = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor();
    } else {
        return;
    }

    editor->rewrapParagraph();
}

void MainWindowPresenter::doActionEditSortLines()
{
    NoteEditorView* editor{};
    if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        editor = orloj->getNoteEdit()->getView()->getNoteEditor();
    } else if(orloj->isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        editor = orloj->getOutlineHeaderEdit()->getView()->getHeaderEditor();
    } else {
        return;
    }

    editor->sortLines();
}

void MainWindowPresenter::doActionMindRemember()
{
    mdConfigRepresentation->save(config);
}

void MainWindowPresenter::doActionMindSnapshot()
{
}

void MainWindowPresenter::doActionMindTimeTagScope()
{
    TimeScopeAspect& time = mind->getTimeScopeAspect();
    scopeDialog->show(
        mind->getTagsScopeAspect().getTags(),
        time.isEnabled(),
        time.getTimeScope().years,
        time.getTimeScope().months,
        time.getTimeScope().days,
        time.getTimeScope().hours,
        time.getTimeScope().minutes);
}

void MainWindowPresenter::handleMindScope()
{
    // time scope
    TimeScope& ts=mind->getTimeScopeAspect().getTimeScope();
    if(scopeDialog->isTimeScopeSet()) {
        ts.years=scopeDialog->getYears();
        ts.months=scopeDialog->getMonths();
        ts.days=scopeDialog->getDays();
        ts.hours=scopeDialog->getHours();
        ts.minutes=scopeDialog->getMinutes();

        ts.recalculateRelativeSecs();
    } else {
        ts.reset();
    }
    // update components
    mind->getTimeScopeAspect().setTimeScope(ts);
    config.setTimeScope(mind->getTimeScopeAspect().getTimeScope());

    // tags scope
    if(scopeDialog->isTagsScopeSet() && scopeDialog->getTags().size()) {
        mind->getTagsScopeAspect().setTags(scopeDialog->getTags());
    } else {
        mind->getTagsScopeAspect().reset();
    }
    config.setTagsScope(mind->getTagsScopeAspect().getTags());

    // save configuration
    mdConfigRepresentation->save(config);

    // IMPROVE don't change view to Os, but refresh current one
    doActionViewOutlines();
}

void MainWindowPresenter::doActionMindPreferences()
{
    configDialog->show();
}

void MainWindowPresenter::handleMindPreferences()
{
    mdConfigRepresentation->save(config);

    // re-initialize Wingman
    // Wingman is replaced - the running request must not use the deleted one
    slotStopWingman();
    wingmanRequest.waitForFinished();
    mind->initWingman();
    statusBar->showIndicators();
    semanticQueryDialog->setWingman(wingmanName(config.getActiveLlmProvider()));

    view.getToolBar()->setVisible(config.isUiShowToolbar());
    view.getOrloj()->getNoteView()->setZoomFactor(config.getUiHtmlZoomFactor());
    view.getOrloj()->getOutlineHeaderView()->setZoomFactor(config.getUiHtmlZoomFactor());

    view.getOrloj()->getNoteView()->getButtonsPanel()->setExpertMode(config.isUiExpertMode());
    view.getOrloj()->getNoteView()->getButtonsPanel()->setVisible(!config.isUiExpertMode());
    view.getOrloj()->getOutlineHeaderView()->getEditPanel()->setExpertMode(config.isUiExpertMode());
    view.getOrloj()->getOutlineHeaderView()->getEditPanel()->setVisible(!config.isUiExpertMode());

    view.getOrloj()->getNoteEdit()->getButtonsPanel()->setVisible(!config.isUiExpertMode());
    view.getOrloj()->getOutlineHeaderEdit()->getButtonsPanel()->setVisible(!config.isUiExpertMode());

    // IMPROVE: highlighter should NOT reference lib configuration to honor MVP,
    // spell check setting to be pushed to highlighter from here
}

void MainWindowPresenter::doActionViewTerminal()
{
    terminalDialog->show();
}

void MainWindowPresenter::doActionLibraryNew()
{
    newLibraryDialog->show();
}

void MainWindowPresenter::handleNewLibrary()
{
    // check that filesystem path exists
    string uri{newLibraryDialog->getLibraryUriText().toStdString()};
    if(!isDirectory(uri.c_str())) {
        QMessageBox::critical(
            &view,
            tr("Add Library Error"),
            tr("Library directory doesn't exist!")
        );
        return;
    }

    newLibraryDialog->hide();

    // index library documents
    FilesystemInformationSource informationSource{
        uri,
        *orloj->getMind(),
        *mdDocumentRepresentation,
    };

    FilesystemInformationSource::ErrorCode code = informationSource.indexToMemory(
        *config.getActiveRepository()
    );
    if(FilesystemInformationSource::ErrorCode::LIBRARY_ALREADY_EXISTS == code) {
        QMessageBox::critical(
            &view,
            tr("Add Library Error"),
            tr("Library already indexed - use 'Update library' action to synchronize documents.")
        );
        return;
    }
    if(FilesystemInformationSource::ErrorCode::SUCCESS != code) {
        QMessageBox::critical(
            &view,
            tr("Add Library Error"),
            tr("Unable to index documents on library path - either memory directory "
               "doesn't exist or not in MindForger workspace mode."
            )
        );
        return;
    }

    // TODO Library menu enabled in case of MF/repository only

    MF_DEBUG("New Library: " << uri << " has been added to MindForger" << endl);

    // show Os view
    orloj->showFacetOutlineList(mind->getOutlines());
}

void MainWindowPresenter::doActionLibrarySync()
{
    syncLibraryDialog->reset();

    // determine existing library dirs
    vector<FilesystemInformationSource*> srcs
        = FilesystemInformationSource::findInformationSources(
            config,
            *orloj->getMind(),
            *mdDocumentRepresentation);

    if(srcs.size()) {
        for(FilesystemInformationSource* src:srcs) {
            syncLibraryDialog->addLibraryToSync(src->getPath());

            delete src;
        }

        syncLibraryDialog->show();
    } else {
        QMessageBox::information(
            &view,
            tr("Library synchronization"),
            tr("There are no libraries - nothing to synchronize.")
        );
    }
}

void MainWindowPresenter::handleSyncLibrary()
{
    syncLibraryDialog->hide();

    string librarySrcDir
        = syncLibraryDialog->getLibraryPathsCombo()->currentText().toStdString();

    FilesystemInformationSource informationSource{
        librarySrcDir,
        *orloj->getMind(),
        *mdDocumentRepresentation,
    };

    informationSource.indexToMemory(*config.getActiveRepository(), true);

    rmLibraryDialog->reset();
}

void MainWindowPresenter::doActionLibraryOrphans()
{
    int orphans = mind->findLibraryOrphanOs();
    if(orphans) {
        doActionViewOutlines();

        QMessageBox::information(
            &view,
            tr("Library Orphans"),
            tr(
                "Found %1 library Notebooks with orphaned documents. "
                "Notebooks were tagged with 'library-orphan-document' tag. "
                "Use scopes to filter them out."
            ).arg(orphans)
        );
    } else {
        QMessageBox::information(
            &view,
            tr("Library Orphans"),
            tr("No Notebooks with orphaned documents found.")
        );
    }
}

void MainWindowPresenter::doActionLibraryDeprecateOrphanOs()
{
    vector<const Tag*> tags{};
    tags.push_back(
        mind->getOntology().findOrCreateTag(
            MarkdownDocumentRepresentation::TAG_LIB_DOC_ORPHAN));
    vector<Outline*> os{};
    mind->findOutlinesByTags(tags, os);

    if(os.size()) {
        int deprecated{0};
        for(Outline* o:os) {
            if(mind->outlineForget(o->getKey())) deprecated++;
        }

        QMessageBox::information(
            &view, tr("Library Orphans"),
            tr("%1 Notebooks tagged as library orphans were deprecated.")
                .arg(deprecated));

        doActionViewOutlines();
    } else {
        QMessageBox::information(
            &view,
            tr("Library Orphans"),
            tr("No Notebooks with library orphan tag found.")
        );
    }
}

void MainWindowPresenter::doActionLibraryRm()
{
    rmLibraryDialog->reset();

    // determine existing library dirs
    vector<FilesystemInformationSource*> srcs
        = FilesystemInformationSource::findInformationSources(
            config,
            *orloj->getMind(),
            *mdDocumentRepresentation);

    if(srcs.size()) {
        for(FilesystemInformationSource* src:srcs) {
            rmLibraryDialog->addLibraryToRemove(src);
        }

        rmLibraryDialog->show();
    } else {
        QMessageBox::information(
            &view,
            tr("Library deletion"),
            tr("There are no libraries - nothing to delete.")
        );
    }
}

void MainWindowPresenter::handleRmLibrary()
{
    rmLibraryDialog->hide();

    string librarySrcDir
        = rmLibraryDialog->getLibraryPathsCombo()->currentText().toStdString();

    // confirm removal of MF directory
    QMessageBox msgBox{
        QMessageBox::Question,
        tr("Delete Library"),
        tr("Do you really want to delete Notebooks which represent the library documents?")
    };
    QPushButton* yes = msgBox.addButton("&Yes", QMessageBox::YesRole);
#ifdef __APPLE__
    yes->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_Y));
    yes->setToolTip("⌘Y");

    QPushButton* no =
#endif
    msgBox.addButton("&No", QMessageBox::NoRole);
#ifdef __APPLE__
    no->setShortcut(QKeySequence(Qt::CTRL+Qt::Key_N));
    no->setToolTip("⌘N");
#endif
    msgBox.exec();

    QAbstractButton* choosen = msgBox.clickedButton();
    if(yes == choosen) {
        // purge library directory
        string mfLibraryPath{rmLibraryDialog->getLibraryMfPathForLocator(librarySrcDir)};
        removeDirectoryRecursively(mfLibraryPath.c_str());

        // reload the whole workspace
        doActionMindRelearn(
            QString::fromStdString(config.getActiveRepository()->getPath())
        );
    }

    rmLibraryDialog->reset();
}

void MainWindowPresenter::doActionOrganizerNew()
{
    newOrganizerDialog->show(mind->getOutlines());
}

void MainWindowPresenter::handleCreateOrganizer()
{
    static vector<Note*> organizerOutlinesAndNotes{};
    organizerOutlinesAndNotes.clear();
    static vector<Note*> organizerNotes{};
    organizerNotes.clear();

    Organizer* o{nullptr};
    if(newOrganizerDialog->getOrganizerToEdit()) {
        MF_DEBUG("Updating organizer..." << endl);
        o = newOrganizerDialog->getOrganizerToEdit();
        o->setName(newOrganizerDialog->getOrganizerName().toStdString());
    } else {
        MF_DEBUG("Creating organizer..." << endl);
        if(Organizer::OrganizerType::EISENHOWER_MATRIX == newOrganizerDialog->getOrganizerType()) {
            o = new EisenhowerMatrix(
                newOrganizerDialog->getOrganizerName().toStdString()
            );
            o->setKey(EisenhowerMatrix::createEisenhowerMatrixKey());
        } else {
            o = new Kanban(newOrganizerDialog->getOrganizerName().toStdString());
            o->setKey(Kanban::createKanbanKey());
        }
    }

    // tags
    o->tagsUlQuadrant.clear();
    o->tagsLlQuadrant.clear();
    o->tagsUrQuadrant.clear();
    o->tagsLrQuadrant.clear();

    o->setUpperLeftTags(
        newOrganizerDialog->getUpperLeftChosenTags(
            o->tagsUlQuadrant
        )
    );
    o->setUpperRightTags(
        newOrganizerDialog->getUpperRightChosenTags(
            o->tagsUrQuadrant
        )
    );
    o->setLowerLeftTags(
        newOrganizerDialog->getLowerLeftChosenTags(
            o->tagsLlQuadrant
        )
    );
    o->setLowerRightTags(
        newOrganizerDialog->getLowerRightChosenTags(
            o->tagsLrQuadrant
        )
    );
    // filter
    o->setFilterBy(newOrganizerDialog->getFilterBy());
    // sort
    if(Organizer::OrganizerType::EISENHOWER_MATRIX == newOrganizerDialog->getOrganizerType()) {
        dynamic_cast<EisenhowerMatrix*>(o)->setSortBy(newOrganizerDialog->getSortBy());
    }
    // scope
    o->setOutlineScope(newOrganizerDialog->getOutlineScope());

    // add organizer & save configuration
    if(!newOrganizerDialog->getOrganizerToEdit()) {
        config.getRepositoryConfiguration().addOrganizer(o);
    }
    sortAndSaveOrganizersConfig();

    newOrganizerDialog->hide();

    // refresh organizer table view
    if(!newOrganizerDialog->getOrganizerToEdit()) {
        orloj->showFacetOrganizerList(config.getRepositoryConfiguration().getOrganizers());
    } else {
        if(Organizer::OrganizerType::KANBAN == newOrganizerDialog->getOrganizerToEdit()->getOrganizerType()) {
            orloj->showFacetKanban(
                static_cast<Kanban*>(o),
                mind->getAllNotes(organizerOutlinesAndNotes, true, true),
                mind->getOutlines(),
                mind->getAllNotes(organizerNotes, true, false)
            );
        } else {
            orloj->showFacetEisenhowerMatrix(
                o,
                mind->getAllNotes(organizerOutlinesAndNotes, true, true),
                mind->getOutlines(),
                mind->getAllNotes(organizerNotes, true, false)
            );
        }
    }
}

void MainWindowPresenter::doActionOrganizerEdit()
{
    // no need to check view - this action is available only when organizer is opened
    Organizer* o{nullptr};
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        o = orloj->getKanban()->getKanban();
    } else {
        o = orloj->getOrganizer()->getOrganizer();
    }

    // Eisenhower matrix organizer cannot be edited
    if(o->getKey() == EisenhowerMatrix::KEY_EISENHOWER_MATRIX) {
        QMessageBox::critical(
            orloj->getOrganizer()->getView(),
            tr("Organizer Update Error"),
            tr("Eisenhower Matrix organizer is built-in and cannot be edited - please create or update a custom organizer.")
        );
        return;
    }

    // lazy lookup of O scope
    Outline* oScopeOutline{nullptr};
    if(o->getOutlineScope().size()) {
        oScopeOutline=mind->remind().getOutline(o->getOutlineScope());
        // ensures that if O is deleted, it will be detected
        if(!oScopeOutline) {
            o->clearOutlineScope();
            mdConfigRepresentation->save(config);
        }
    }
    newOrganizerDialog->show(mind->getOutlines(), nullptr, o, oScopeOutline);
}

void MainWindowPresenter::doActionOrganizerClone()
{
    // no need to check view - this action is available only when organizer is opened
    Organizer* o = orloj->getOrganizer()->getOrganizer();

    // Eisenhower matrix organizer cannot be cloned
    if(o->getKey() == EisenhowerMatrix::KEY_EISENHOWER_MATRIX) {
        QMessageBox::critical(
            orloj->getOrganizer()->getView(),
            tr("Organizer Clone Error"),
            tr("Eisenhower Matrix organizer is built-in and cannot be cloned - please create or update a custom organizer.")
        );
        return;
    }

    Organizer* oClone = new Organizer{*o};
    o->setName(o->getName()+" Clone");

    config.getRepositoryConfiguration().addOrganizer(oClone);
    getConfigRepresentation()->save(config);
}

void MainWindowPresenter::doActionOrganizerFocusToNextVisibleQuadrant()
{
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        orloj->getKanban()->focusToNextVisibleColumn();
    } else {
        orloj->getOrganizer()->focusToNextVisibleQuadrant();
    }
}

void MainWindowPresenter::doActionOrganizerFocusToPreviousVisibleQuadrant()
{
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        orloj->getKanban()->focusToPreviousVisibleColumn();
    } else {
        orloj->getOrganizer()->focusToPreviousVisibleQuadrant();
    }
}

void doActionOrganizerMoveNoteCommon(
    Note* note,
    OrganizerQuadrantPresenter* presenter,
    OrlojPresenter* orloj
) {
    static vector<Note*> organizerOutlinesAndNotes{};
    static vector<Note*> organizerNotes{};

    if(presenter) {
        // persist modified N
        orloj->getMind()->remember(note->getOutlineKey());

        // refresh view
        organizerOutlinesAndNotes.clear();
        organizerNotes.clear();
        orloj->getOrganizer()->refresh(
            orloj->getOrganizer()->getOrganizer(),
            orloj->getMind()->getAllNotes(organizerOutlinesAndNotes, true, true),
            orloj->getMind()->getOutlines(),
            orloj->getMind()->getAllNotes(organizerNotes, true, false),
            false
        );

        // give target N column focus
        presenter->getView()->setFocus();
        presenter->getView()->setCurrentIndex(
            presenter->getView()->model()->index(0, 0)
        );
    }
}

void doActionKanbanMoveNoteCommon(
    Note* note,
    KanbanColumnPresenter* presenter,
    OrlojPresenter* orloj
) {
    static vector<Note*> organizerOutlinesAndNotes{};
    static vector<Note*> organizerNotes{};

    if(presenter) {
        // persist modified N
        orloj->getMind()->remember(note->getOutlineKey());

        // refresh view
        organizerOutlinesAndNotes.clear();
        organizerNotes.clear();
        orloj->getKanban()->refresh(
            orloj->getKanban()->getKanban(),
            orloj->getMind()->getAllNotes(organizerOutlinesAndNotes, true, true),
            orloj->getMind()->getOutlines(),
            orloj->getMind()->getAllNotes(organizerNotes, true, false),
            false
        );

        // give target N column focus
        presenter->getView()->setFocus();
        presenter->getView()->setCurrentIndex(
            presenter->getView()->model()->index(0, 0)
        );
    }
}

void MainWindowPresenter::doActionOrganizerMoveNoteToNextVisibleQuadrant(Note* note)
{
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        doActionKanbanMoveNoteCommon(
            note,
            orloj->getKanban()->moveToNextVisibleColumn(note),
            orloj
        );
    } else {
        if(!EisenhowerMatrix::isEisenhowMatrixOrganizer(
                orloj->getOrganizer()->getOrganizer()
           )
         ) {
            doActionOrganizerMoveNoteCommon(
                note,
                orloj->getOrganizer()->moveToNextVisibleQuadrant(note),
                orloj
            );
        } else {
            statusBar->showError(
                "Notebooks/notes cannot be moved around quadrants of "
                "Eisenhower Matrix"
            );
        }
    }
}

void MainWindowPresenter::doActionOrganizerMoveNoteToPreviousVisibleQuadrant(Note* note)
{
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        doActionKanbanMoveNoteCommon(
            note,
            orloj->getKanban()->moveToPreviousVisibleColumn(note),
            orloj
        );
    } else {
        if(!EisenhowerMatrix::isEisenhowMatrixOrganizer(orloj->getOrganizer()->getOrganizer())) {
            doActionOrganizerMoveNoteCommon(
                note,
                orloj->getOrganizer()->moveToPreviousVisibleQuadrant(note),
                orloj
            );
        } else {
            statusBar->showError("Notebooks/notes cannot be moved around quadrants of Eisenhower Matrix");
        }
    }
}

void MainWindowPresenter::doActionOrganizerForget()
{
    Organizer* o{nullptr};

    // no need to check view - this action is available only when organizer is opened
    if(OrlojPresenterFacets::FACET_KANBAN == orloj->getFacet()) {
        o = orloj->getKanban()->getKanban();
    } else {
        o = orloj->getOrganizer()->getOrganizer();
    }

    if(o->getKey() != EisenhowerMatrix::KEY_EISENHOWER_MATRIX) {
        QMessageBox::StandardButton choice;
        choice = QMessageBox::question(
            &view,
            tr("Forget Organizer"),
            tr("Do you really want to forget '")
                + QString::fromStdString(o->getName()) + tr("' Organizer?")
        );
        if (choice == QMessageBox::Yes) {
            config.getRepositoryConfiguration().removeOrganizer(o);
            getConfigRepresentation()->save(config);
            orloj->showFacetOrganizerList(
                config.getRepositoryConfiguration().getOrganizers());
        } // else do nothing
    } else {
        QMessageBox::critical(
            &view,
            tr("Delete Organizer"),
            tr(
                "Eisenhower Matrix is built-in and cannot be deleted - only custom "
                "organizers can.")
        );
    }
}

void MainWindowPresenter::doActionNotebookTreeNew()
{
    newNotebookTreeDialog->show();
}

void MainWindowPresenter::handleCreateOrRenameNotebookTree()
{
    NotebookTree* editingTree = newNotebookTreeDialog->getNotebookTreeToEdit();
    NotebookTree* t = editingTree;

    if(t) {
        // rename
        t->setName(newNotebookTreeDialog->getNotebookTreeName().toStdString());

        // keep the underlying tree Outline's own name in sync too
        Outline* tree = mind->notebookTreeGet(t->getKey());
        tree->setName(t->getName());
        mind->notebookTreeRemember(tree);
    } else {
        // create
        set<string> keys{};
        for(NotebookTree* existing:config.getRepositoryConfiguration().getNotebookTrees()) {
            keys.insert(existing->getKey());
        }
        string key = NotebookTree::createNotebookTreeKey(
            keys, config.getMindPath(), FILE_PATH_SEPARATOR);

        t = new NotebookTree(
            newNotebookTreeDialog->getNotebookTreeName().toStdString(), key);
        config.getRepositoryConfiguration().addNotebookTree(t);

        Outline* tree = mind->notebookTreeNew(key, t->getName());
        mind->notebookTreeRemember(tree);
    }

    // move created/renamed tree to the top of the Notebook Trees
    config.getRepositoryConfiguration().touchNotebookTree(t);
    getConfigRepresentation()->save(config);

    newNotebookTreeDialog->hide();

    if(!editingTree) {
        // brand new tree: back to the list so the user can open it
        orloj->showFacetNotebookTreeList(
            config.getRepositoryConfiguration().getNotebookTrees());
    } else {
        // renamed tree: stay in its detail view
        orloj->setCurrentNotebookTree(t);
        orloj->showFacetOutlinesMap(mind->notebookTreeGet(t->getKey()));
    }
}

void MainWindowPresenter::doActionNotebookTreeRename()
{
    // available only when a Notebook tree is opened
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t) {
        newNotebookTreeDialog->show(t);
    }
}

void MainWindowPresenter::doActionNotebookTreeHome()
{
    // available only when a Notebook tree is opened
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t) {
        // toggle: home shelf is made non-home, otherwise it becomes the (only) home
        // shelf
        if(t->isHome()) {
            config.getRepositoryConfiguration().setHomeNotebookTree(nullptr);
            statusBar->showInfo(
                tr("Notebook shelf '%1' is no longer home").arg(t->getName().c_str()));
        } else {
            config.getRepositoryConfiguration().setHomeNotebookTree(t);
            statusBar->showInfo(tr("Notebook shelf '%1' successfully marked as home")
                                    .arg(t->getName().c_str()));
        }
        getConfigRepresentation()->save(config);
    } else {
        QMessageBox::critical(
            &view,
            tr("Make Notebook shelf home"),
            tr("Notebook shelf can be marked as home only when opened."));
    }
}

void MainWindowPresenter::doActionNotebookTreeDelete()
{
    // available only when a Notebook tree is opened
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t) {
        QMessageBox::StandardButton choice;
        choice = QMessageBox::question(
            &view,
            tr("Delete Notebook Tree"),
            tr("Do you really want to delete '")
                + QString::fromStdString(t->getName())
                + tr("' Notebook tree? Notebooks organized in it will NOT be deleted.")
        );
        if(choice == QMessageBox::Yes) {
            // move the tree's own backing file to Limbo (like outlineForget())
            // BEFORE the registry entry (which owns t) is deleted below -
            // otherwise its file would be left orphaned in mind/
            mind->notebookTreeForget(t->getKey());

            config.getRepositoryConfiguration().removeNotebookTree(t);
            getConfigRepresentation()->save(config);

            orloj->setCurrentNotebookTree(nullptr);
            orloj->showFacetNotebookTreeList(
                config.getRepositoryConfiguration().getNotebookTrees());
        } // else do nothing
    }
}

void MainWindowPresenter::doActionNotebookTreeAddOutline()
{
    // available only when a Notebook tree is opened
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t) {
        vector<Outline*> os{mind->getOutlines()};
        Outline::sortByRead(os);
        vector<Thing*> es{os.begin(), os.end()};

        findOutlineForNotebookTreeDialog->show(es);
    }
}

void MainWindowPresenter::handleNotebookTreeAddOutlineChoice()
{
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t && findOutlineForNotebookTreeDialog->getChoice()) {
        Outline* o = (Outline*)findOutlineForNotebookTreeDialog->getChoice();
        Outline* tree = mind->notebookTreeGet(t->getKey());

        mind->notebookTreeAddOutline(tree, o);
        mind->notebookTreeRemember(tree);

        orloj->getOutlinesMap()->refresh(tree);

        statusBar->showInfo(
            QString(tr("Notebook '%1' added to tree '%2'"))
                .arg(o->getName().c_str())
                .arg(t->getName().c_str())
        );
    }
}

void MainWindowPresenter::doActionNotebookTreeRemoveEntry()
{
    // available only when a Notebook tree is opened
    NotebookTree* t = orloj->getCurrentNotebookTree();
    if(t) {
        Note* note = orloj->getOutlinesMap()->getCurrentNote();
        if(note) {
            Outline* tree = mind->notebookTreeGet(t->getKey());
            tree->forgetNote(note);

            mind->notebookTreeRemember(tree);
            orloj->getOutlinesMap()->refresh(tree);

            statusBar->showInfo(tr("Entry removed from Notebook tree (Notebook itself was NOT deleted)"));
        }
    }
}

void MainWindowPresenter::doActionViewLimbo()
{
    if(config.getActiveRepository()->getMode()
           ==Repository::RepositoryMode::REPOSITORY
       && config.getActiveRepository()->getType()
           ==Repository::RepositoryType::MINDFORGER
    ) {
        QString path{"file://"};
        path.append(config.getLimboPath().c_str());
        QDesktopServices::openUrl(QUrl{path});
    } else {
        QMessageBox::information(
            &view,
            tr("View Limbo"),
            tr(
                "Limbo directory with deleted Notebooks is available in "
                "the MindForger workspace, not if a Markdown is edited or a directory "
                "with markdowns is opened.")
        );
    }
}

void MainWindowPresenter::doActionHelpDocumentation()
{
    QDesktopServices::openUrl(QUrl{"https://www.mindforger.com/docs/index.html"});
}

void MainWindowPresenter::doActionHelpSponsor()
{
    QDesktopServices::openUrl(QUrl{"https://opencollective.com/dvorka-floss-lab/projects/mindforger"});
}

void MainWindowPresenter::doActionHelpWeb()
{
    QDesktopServices::openUrl(
        QUrl{"http://www.mindforger.com"}
    );
}

void MainWindowPresenter::doActionHelpMarkdown()
{
    QDesktopServices::openUrl(
        QUrl{"https://guides.github.com/features/mastering-markdown/"}
    );
}

void MainWindowPresenter::doActionHelpDiagrams()
{
    QDesktopServices::openUrl(
        QUrl{"https://mermaid.ai/open-source/intro/"}
    );
}

void MainWindowPresenter::doActionHelpMathLivePreview()
{
    QDesktopServices::openUrl(
        QUrl{"https://www.mathjax.org/#demo"}
    );
}

void MainWindowPresenter::doActionHelpMathQuickReference()
{
    QDesktopServices::openUrl(
        QUrl{
            "https://math.meta.stackexchange.com/questions/5020"
            "/mathjax-basic-tutorial-and-quick-reference"}
    );
}

void MainWindowPresenter::doActionHelpReportBug()
{
    QDesktopServices::openUrl(
        QUrl{"https://github.com/dvorka/mindforger/issues"}
    );
}

void MainWindowPresenter::doActionHelpCheckForUpdates()
{
    QDesktopServices::openUrl(
        QUrl{"https://github.com/dvorka/mindforger/releases"}
    );
}

void MainWindowPresenter::doActionEmojisDialog()
{
    // don't cover the text the user is inserting emojis to
    emojisDialog->placeNear(lastFocusedTextInput.data());
    emojisDialog->exec();

    // exec() steals focus - give it back to the name/description field
    // characters were inserted to
    if(!lastFocusedTextInput.isNull()) {
        lastFocusedTextInput->setFocus();
    }
}

void MainWindowPresenter::slotApplicationFocusChanged(QWidget* old, QWidget* now)
{
    Q_UNUSED(old);

    // emojisDialog has an input of its own (the emojis filter) which must
    // never become the target of the characters it inserts
    if(now && emojisDialog->isAncestorOf(now)) {
        return;
    }

    // remember the last name/description input widget which had focus so
    // that emojisDialog's emojiSelected() knows where to insert a character
    if(qobject_cast<QLineEdit*>(now)
       || qobject_cast<QTextEdit*>(now)
       || qobject_cast<QPlainTextEdit*>(now))
    {
        lastFocusedTextInput = now;
    }
}

void MainWindowPresenter::slotInsertEmoji(const QString& c)
{
    if(lastFocusedTextInput.isNull()) {
        return;
    }

    if(QLineEdit* lineEdit = qobject_cast<QLineEdit*>(lastFocusedTextInput.data())) {
        lineEdit->insert(c);
    } else if(QTextEdit* textEdit = qobject_cast<QTextEdit*>(lastFocusedTextInput.data())) {
        textEdit->insertPlainText(c);
    } else if(QPlainTextEdit* plainTextEdit = qobject_cast<QPlainTextEdit*>(lastFocusedTextInput.data())) {
        plainTextEdit->insertPlainText(c);
    }
}


void MainWindowPresenter::doActionHelpAboutMindForger()
{
    // IMPROVE move this to view: remove this method and route signal to MainWindowView
    QMessageBox::about(
        &view,
        QString{tr("About MindForger")},
        QString{
            "<b>MindForger " MINDFORGER_VERSION "</b>"
#ifdef DO_MF_DEBUG
            "&nbsp;&nbsp;&nbsp;&nbsp; Qt " QT_VERSION_STR
#endif
            "<br>"
            "<br>Personal thinking notebook."
            "<br>"
            "<br>MindForger is licensed under the <a href='https://www.gnu.org/licenses/gpl-2.0.html'>GNU GPLv2</a> or later. "
            "See also <a href='https://github.com/dvorka/mindforger/licenses'>licenses</a> directory "
            "for 3rd party content licensing."
            "<br>"
            "<br>MindForger is developed as a free and open source project on <a href='https://github.com/dvorka/mindforger'>github.com/dvorka/mindforger</a>"
            "<br>"
            "<br>MindForger is built with passion for my personal pleasure."
            "<br>"
            "<br>Contact me at <a href='mailto:martin.dvorak@mindforger.com'>&lt;martin.dvorak@mindforger.com&gt;</a>"
            " or see <a href='https://www.mindforger.com'>www.mindforger.com</a> for more information."
            "<br>"
            "<br>Copyright (C) 2016-2026 <a href='http://me.mindforger.com'>Martin Dvorak</a> and <a href='https://github.com/dvorka/mindforger/blob/master/CREDITS.md'>contributors</a>."
        });
}

} // m8r namespace
