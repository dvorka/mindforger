/*
 outline_view.h     MindForger thinking notebook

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
#include "orloj_presenter.h"

#include "../../lib/src/gear/lang_utils.h"

using namespace std;

namespace m8r {

OrlojPresenter::OrlojPresenter(
    MainWindowPresenter* mainPresenter,
    OrlojView* view,
    Mind* mind
) : activeFacet{OrlojPresenterFacets::FACET_NONE},
    config{Configuration::getInstance()},
    skipEditNoteCheck{false},
    isLeavingNavigator{false}
{
    this->currentNotebookTree = nullptr;
    this->mainPresenter = mainPresenter;
    this->view = view;
    this->mind = mind;

    this->organizersTablePresenter = new OrganizersTablePresenter(view->getOrganizersTable(), mainPresenter->getHtmlRepresentation());
    this->organizerPresenter = new OrganizerPresenter(view->getOrganizer(), this);
    this->kanbanPresenter = new KanbanPresenter(view->getKanban(), this);
    this->tagCloudPresenter = new TagsTablePresenter(view->getTagCloud(), mainPresenter->getHtmlRepresentation());
    this->outlinesTablePresenter = new OutlinesTablePresenter(view->getOutlinesTable(), mainPresenter->getHtmlRepresentation());
    this->outlinesMapPresenter = new OutlinesMapPresenter(view->getOutlinesMap(), mainPresenter, this);
    this->notebookTreesTablePresenter = new NotebookTreesTablePresenter(view->getNotebookTreesTable(), mainPresenter->getHtmlRepresentation());
    this->recentNotesPresenter = new RecentNotesPresenter(view->getRecentNotes(), mainPresenter->getHtmlRepresentation());
    this->outlineViewPresenter = new OutlineViewPresenter(view->getOutlineView(), this);
    this->outlineHeaderViewPresenter = new OutlineHeaderViewPresenter(view->getOutlineHeaderView(), this);
    this->outlineHeaderEditPresenter = new OutlineHeaderEditPresenter(view->getOutlineHeaderEdit(), mainPresenter, this);
    this->noteViewPresenter = new NoteViewPresenter(view->getNoteView(), this);
    this->noteEditPresenter = new NoteEditPresenter(view->getNoteEdit(), mainPresenter, this);
    this->navigatorPresenter = new NavigatorPresenter(view->getNavigator(), this, mind);

    /* Orloj presenter WIRES signals and slots between VIEWS and PRESENTERS.
     *
     * It's done by Orloj presenter as it has access to all its child windows
     * and widgets - it can show/hide what's needed and then pass control to children.
     */

    // hit enter in organizers to view organizer detail
    QObject::connect(
        view->getOrganizersTable(),
        SIGNAL(signalShowSelectedOrganizer()),
        this,
        SLOT(slotShowSelectedOrganizer()));
    // hit enter in Os to view O detail
    QObject::connect(
        view->getOutlinesTable(),
        SIGNAL(signalShowSelectedOutline()),
        this,
        SLOT(slotShowSelectedOutline()));
    QObject::connect(
        view->getOutlinesMapTable(),
        SIGNAL(signalMapShowSelectedOutline()),
        this,
        SLOT(slotMapShowSelectedOutline()));
    // hit enter in Notebook trees to open the selected tree
    QObject::connect(
        view->getNotebookTreesTable(),
        SIGNAL(signalShowSelectedNotebookTree()),
        this,
        SLOT(slotShowSelectedNotebookTree()));
    QObject::connect(
        view->getOutlinesTable(),
        SIGNAL(signalFindOutlineByName()),
        mainPresenter,
        SLOT(doActionFindOutlineByName()));
    // click O tree to view Note
    QObject::connect(
        view->getOutlineView()->getOutlineTree()->selectionModel(),
        SIGNAL(selectionChanged(QItemSelection, QItemSelection)),
        this,
        SLOT(slotShowNote(QItemSelection, QItemSelection)));
    // hit ENTER in recent Os/Ns to view O/N detail
    QObject::connect(
        view->getRecentNotes()->getTree(),
        SIGNAL(signalShowSelectedRecentNote()),
        this,
        SLOT(slotShowSelectedRecentNote()));
    // toggle recent Ns mode: edited only vs. viewed or edited
    QObject::connect(
        view->getRecentNotes(),
        SIGNAL(signalEditedOnlyChanged(bool)),
        this,
        SLOT(slotRecentNotesEditedOnlyChanged(bool)));
    // hit ENTER in Tags to view Recall by Tag detail
    QObject::connect(
        view->getTagCloud(),
        SIGNAL(signalShowDialogForTag()),
        this,
        SLOT(slotShowSelectedTagRecallDialog()));
    // navigator
    QObject::connect(
        navigatorPresenter, SIGNAL(signalOutlineSelected(Outline*)),
        this, SLOT(slotShowOutlineNavigator(Outline*)));
    QObject::connect(
        navigatorPresenter, SIGNAL(signalNoteSelected(Note*)),
        this, SLOT(slotShowNoteNavigator(Note*)));
    QObject::connect(
        navigatorPresenter, SIGNAL(signalShelfSelected(NotebookTree*)),
        this, SLOT(slotShowShelfNavigator(NotebookTree*)));
    QObject::connect(
        navigatorPresenter, SIGNAL(signalThingSelected()),
        this, SLOT(slotShowNavigator()));
    // N editor
#ifdef __APPLE__
    QObject::connect(
        mainPresenter->getMainMenu()->getView()->actionEditComplete, SIGNAL(triggered()),
        this, SLOT(slotEditStartLinkCompletion()));
#endif
    // editor getting data from the backend
    QObject::connect(
        view->getNoteEdit()->getNoteEditor(),
            SIGNAL(signalGetLinksForPattern(QString)),
        this,
            SLOT(slotGetLinksForPattern(QString)));
    QObject::connect(
        this,
            SIGNAL(signalLinksForPattern(QString, std::vector<std::string>*)),
        view->getNoteEdit()->getNoteEditor(),
            SLOT(slotPerformLinkCompletion(QString, std::vector<std::string>*)));
    QObject::connect(
        view->getOutlineHeaderEdit()->getHeaderEditor(),
            SIGNAL(signalGetLinksForPattern(QString)),
        this,
            SLOT(slotGetLinksForPattern(QString)));
    QObject::connect(
        this,
            SIGNAL(signalLinksForHeaderPattern(QString, std::vector<std::string>*)),
        view->getOutlineHeaderEdit()->getHeaderEditor(),
            SLOT(slotPerformLinkCompletion(QString, std::vector<std::string>*)));
    QObject::connect(
        outlineHeaderEditPresenter->getView()->getButtonsPanel(),
            SIGNAL(signalShowLivePreview()),
        mainPresenter,
            SLOT(doActionToggleLiveNotePreview()));
    QObject::connect(
        noteEditPresenter->getView()->getButtonsPanel(),
            SIGNAL(signalShowLivePreview()),
        mainPresenter,
            SLOT(doActionToggleLiveNotePreview()));
    // intercept Os table column sorting
    QObject::connect(
        view->getOutlinesTable()->horizontalHeader(),
            SIGNAL(sectionClicked(int)),
        this,
            SLOT(slotOutlinesTableSorted(int)));
    // toggle full O HTML preview
    QObject::connect(
        view->getOutlineHeaderView()->getEditPanel()->getFullOPreviewButton(),
            SIGNAL(clicked()),
        this,
            SLOT(slotToggleFullOutlinePreview()));
    // ^ and v @ O header/N view panel
    QObject::connect(
        view->getOutlineHeaderView()->getEditPanel()->getNextNoteButton(),
            SIGNAL(clicked()),
        outlineViewPresenter->getOutlineTree(),
            SLOT(slotSelectPreviousRow()));
    QObject::connect(
        view->getOutlineHeaderView()->getEditPanel()->getLastNoteButton(),
            SIGNAL(clicked()),
        outlineViewPresenter->getOutlineTree(),
            SLOT(slotSelectNextRow()));
    QObject::connect(
        view->getNoteView()->getButtonsPanel()->getNextNoteButton(),
            SIGNAL(clicked()),
        outlineViewPresenter->getOutlineTree(),
            SLOT(slotSelectPreviousRow()));
    QObject::connect(
        view->getNoteView()->getButtonsPanel()->getLastNoteButton(),
            SIGNAL(clicked()),
        outlineViewPresenter->getOutlineTree(),
            SLOT(slotSelectNextRow()));
    // show O header @ N
    QObject::connect(
        view->getNoteView()->getButtonsPanel()->getShowOutlineHeaderButton(),
            SIGNAL(clicked()),
        this,
            SLOT(slotShowOutlineHeader()));
}

int dialogSaveOrCancel(QWidget* view)
{
    // l10n by moving this dialog either to Qt class OR view class
    QMessageBox msgBox{
        QMessageBox::Question,
        QObject::tr("Save Note"),
        QObject::tr("Do you want to save changes?"),
        {},
        view
    };

    QPushButton* discard = msgBox.addButton(
#ifdef __APPLE__
        QObject::tr("Discard changes"),
#else
        QObject::tr("&Discard changes"),
#endif
        QMessageBox::DestructiveRole
    );
    QPushButton* autosave = msgBox.addButton(
#ifdef __APPLE__
        QObject::tr("Autosave"),
#else
        QObject::tr("Autosave"),
#endif
        QMessageBox::AcceptRole
    );
    autosave->setToolTip(QObject::tr("Do not ask & autosave"));
    QPushButton* edit = msgBox.addButton(
#ifdef __APPLE__
        QObject::tr("Continue editing"),
#else
        QObject::tr("Continue &editing"),
#endif
        QMessageBox::YesRole
    );
    QPushButton* save = msgBox.addButton(
#ifdef __APPLE__
        QObject::tr("Save"),
#else
        QObject::tr("&Save"),
#endif
        QMessageBox::ActionRole
    );
    msgBox.exec();

    QAbstractButton* choosen = msgBox.clickedButton();
    if(discard == choosen) {
        return OrlojButtonRoles::DISCARD_ROLE;
    } else if(autosave == choosen) {
        return OrlojButtonRoles::AUTOSAVE_ROLE;
    } else if(edit == choosen) {
        return OrlojButtonRoles::EDIT_ROLE;
    } else if(save == choosen) {
        return OrlojButtonRoles::SAVE_ROLE;
    }

    return OrlojButtonRoles::INVALID_ROLE;
}

void OrlojPresenter::onFacetChange(const OrlojPresenterFacets targetFacet) const
{
    MF_DEBUG("Facet CHANGE: " << activeFacet << " > " << targetFacet << endl);

    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        navigatorPresenter->cleanupBeforeHide();
    } else if(targetFacet == OrlojPresenterFacets::FACET_VIEW_OUTLINE) {
        outlineViewPresenter->getOutlineTree()->focus();
    }
}

void OrlojPresenter::showFacetRecentNotes(const vector<Note*>& notes)
{
    setFacet(OrlojPresenterFacets::FACET_RECENT_NOTES);
    recentNotesPresenter->refresh(notes, config.isUiRecentNotesEditedOnly());
    view->showFacetRecentNotes();
    mainPresenter->getStatusBar()->showMindStatistics();
}

void OrlojPresenter::showFacetOrganizerList(const vector<Organizer*>& organizers)
{
    setFacet(OrlojPresenterFacets::FACET_LIST_ORGANIZERS);
    // IMPROVE reload ONLY if dirty, otherwise just show
    organizersTablePresenter->refresh(organizers);
    view->showFacetOrganizers();
    mainPresenter->getMainMenu()->showFacetOrganizerList();
    mainPresenter->getStatusBar()->showMindStatistics();
}

void OrlojPresenter::showFacetEisenhowerMatrix(
    Organizer* organizer,
    const vector<Note*>& outlinesAndNotes,
    const vector<Outline*>& outlines,
    const vector<Note*>& notes
) {
    setFacet(OrlojPresenterFacets::FACET_ORGANIZER);
    organizerPresenter->refresh(
        organizer,
        outlinesAndNotes,
        outlines,
        notes
    );
    view->showFacetOrganizer();
    mainPresenter->getMainMenu()->showFacetOrganizer();
    mainPresenter->getStatusBar()->showInfo(tr("Eisenhower Matrix: ")+QString::fromStdString(
        organizer->getName())
    );
}

void OrlojPresenter::showFacetKanban(
    Kanban* kanban,
    const vector<Note*>& outlinesAndNotes,
    const vector<Outline*>& outlines,
    const vector<Note*>& notes
) {
    setFacet(OrlojPresenterFacets::FACET_KANBAN);
    kanbanPresenter->refresh(
        kanban,
        outlinesAndNotes,
        outlines,
        notes
    );
    view->showFacetKanban();
    // Kanban shares menu facet with Eisenhower Matrix as both are organizers
    mainPresenter->getMainMenu()->showFacetOrganizer();
    mainPresenter->getStatusBar()->showInfo(
        tr("Kanban: ")+QString::fromStdString(kanban->getName())
    );
}

void OrlojPresenter::toggleFacetKnowledgeGraphNavigator()
{
    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        leaveNavigator();
        return;
    }

    const OrlojPresenterFacets from = activeFacet;
    setFacet(OrlojPresenterFacets::FACET_NAVIGATOR);
    // the graph is calculated for the visible view
    switch(from) {
    case OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER:
    case OrlojPresenterFacets::FACET_VIEW_OUTLINE:
        // O or N which is shown already is not rendered again to keep its scroll
        view->showFacetNavigatorOutline();
        navigatorPresenter->showInitialView(
            SemanticTarget::of(outlineViewPresenter->getCurrentOutline()));
        break;
    case OrlojPresenterFacets::FACET_VIEW_NOTE:
        view->showFacetNavigatorNote();
        navigatorPresenter->showInitialView(
            SemanticTarget::of(noteViewPresenter->getCurrentNote()));
        break;
    case OrlojPresenterFacets::FACET_TAG_CLOUD:
        view->showFacetNavigator();
        navigatorPresenter->showInitialView(KnowledgeGraphNodeType::TAGS);
        break;
    default:
        view->showFacetNavigator();
        navigatorPresenter->showInitialView(KnowledgeGraphNodeType::MIND);
        break;
    }

    mainPresenter->getMainMenu()->showFacetNavigator();
    mainPresenter->getStatusBar()->showMindStatistics();
}

Outline* OrlojPresenter::getOpenedOutline() const
{
    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        // there is only the graph if its center is not O/N, e.g. a tag
        const bool isGraphOnly = view->getNoteView()->isHidden()
            && view->getOutlineHeaderView()->isHidden();
        return isGraphOnly ? nullptr : navigatorPresenter->getLastShown().outline;
    }
    return isFacetActiveOutlineOrNoteView() || isFacetActiveOutlineOrNoteEdit()
        ? outlineViewPresenter->getCurrentOutline() : nullptr;
}

void OrlojPresenter::leaveNavigator()
{
    if(currentNotebookTree && !view->getOutlinesMap()->isHidden()) {
        showNotebookTree(currentNotebookTree);
        return;
    }
    const SemanticTarget shown = navigatorPresenter->getLastShown();
    if(!shown.isValid()) {
        slotShowOutlines();
        return;
    }

    // only the graph is replaced by the Notebook: what is next to it is not rendered
    // again by the selection of its row, so that its scroll is kept and it is not
    // counted as another read
    isLeavingNavigator = true;
    if(outlineViewPresenter->getCurrentOutline() != shown.outline) {
        outlineViewPresenter->refresh(shown.outline);
    }
    if(shown.isNote()) {
        showFacetNoteView();
        outlineViewPresenter->selectRowByNote(shown.note);
    } else {
        setFacet(OrlojPresenterFacets::FACET_VIEW_OUTLINE);
        view->showFacetOutlineHeaderView();
        mainPresenter->getMainMenu()->showFacetOutlineView();
    }
    isLeavingNavigator = false;
}

void OrlojPresenter::showFacetOutlineList(const vector<Outline*>& outlines)
{
    setFacet(OrlojPresenterFacets::FACET_LIST_OUTLINES);
    // IMPROVE reload ONLY if dirty, otherwise just show
    outlinesTablePresenter->refresh(outlines);
    view->showFacetOutlines();
    mainPresenter->getMainMenu()->showFacetOutlineList();
    mainPresenter->getStatusBar()->showMindStatistics();
}

void OrlojPresenter::showFacetOutlinesMap(Outline* outlinesMap)
{
    setFacet(OrlojPresenterFacets::FACET_MAP_OUTLINES);
    outlinesMapPresenter->refresh(outlinesMap);
    view->getOutlinesMap()->setReadOnly(false);
    view->showFacetOutlinesMap();
    mainPresenter->getMainMenu()->showFacetOutlinesMap();
    mainPresenter->getStatusBar()->showMindStatistics();

    // give focus to the component
    auto componentView = view->getOutlinesMapTable();
    componentView->setFocus();
    // give focus to the first row in the view
    if(componentView->model()->rowCount() > 0) {
        componentView->setCurrentIndex(
            componentView->model()->index(0, 0)
        );
    }
}

void OrlojPresenter::showFacetNotebookTreeList(const vector<NotebookTree*>& notebookTrees)
{
    setFacet(OrlojPresenterFacets::FACET_LIST_NOTEBOOK_TREES);
    currentNotebookTree = nullptr;
    // IMPROVE reload ONLY if dirty, otherwise just show
    notebookTreesTablePresenter->refresh(notebookTrees);
    view->showFacetNotebookTrees();
    mainPresenter->getMainMenu()->showFacetNotebookTreeList();
    mainPresenter->getStatusBar()->showMindStatistics();
}

void OrlojPresenter::forgetNotebookTrees()
{
    currentNotebookTree = nullptr;
    // rows reference Notes of a cached tree Outline which is about to be deleted
    outlinesMapPresenter->getModel()->removeAllRows();
    notebookTreesTablePresenter->getModel()->removeAllRows();
}

void OrlojPresenter::showNotebookTree(NotebookTree* notebookTree)
{
    if(!notebookTree) {
        return;
    }

    currentNotebookTree = notebookTree;

    // move it to the top of the Notebook Trees list & save the order to config
    config.getRepositoryConfiguration().touchNotebookTree(notebookTree);
    mainPresenter->getConfigRepresentation()->save(config);

    Outline* tree = mind->notebookTreeGet(notebookTree->getKey());
    showFacetOutlinesMap(tree);

    mainPresenter->getStatusBar()->showInfo(
        QString(tr("Notebook Tree: '%1'")).arg(notebookTree->getName().c_str())
    );
}

void OrlojPresenter::slotShowSelectedNotebookTree()
{
    if(activeFacet == OrlojPresenterFacets::FACET_LIST_NOTEBOOK_TREES) {
        int row = notebookTreesTablePresenter->getCurrentRow();
        if(row != NotebookTreesTablePresenter::NO_ROW) {
            QStandardItem* item = notebookTreesTablePresenter->getModel()->item(row);
            if(item) {
                NotebookTree* notebookTree = item->data(Qt::UserRole + 1).value<NotebookTree*>();
                MF_DEBUG("Notebook tree selected by Orloj: data(user)=" << notebookTree << endl);

                showNotebookTree(notebookTree);
                return;
            } else {
                mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Notebook Tree not found!")));
            }
        }
        mainPresenter->getStatusBar()->showInfo(QString(tr("No Notebook Tree selected!")));
    }
}

void OrlojPresenter::slotShowOutlines()
{
    showFacetOutlineList(mind->getOutlines());
}

void OrlojPresenter::slotShowSelectedOrganizer()
{
    static vector<Note*> organizerOutlinesAndNotes{};
    static vector<Note*> organizerNotes{};

    if(activeFacet!=OrlojPresenterFacets::FACET_VIEW_OUTLINE
         &&
       activeFacet!=OrlojPresenterFacets::FACET_TAG_CLOUD
         &&
       activeFacet!=OrlojPresenterFacets::FACET_NAVIGATOR
         &&
       activeFacet!=OrlojPresenterFacets::FACET_RECENT_NOTES
      )
    {
        int row = organizersTablePresenter->getCurrentRow();
        if(row != OrganizersTablePresenter::NO_ROW) {
            QStandardItem* item{organizersTablePresenter->getModel()->item(row)};
            // TODO introduce name my user role - replace constant with my enum name > do it for whole file e.g. MfDataRole
            if(item) {
                Organizer* organizer = item->data(Qt::UserRole + 1).value<Organizer*>();
                MF_DEBUG("Organizer selected by Orloj: data(user)=" << organizer << endl);

                // ensure O scope validity
                if(organizer->getOutlineScope().size()) {
                    if(!mind->remind().getOutline(organizer->getOutlineScope())) {
                        organizer->clearOutlineScope();
                    }
                }

                organizerOutlinesAndNotes.clear();
                organizerNotes.clear();
                if(Organizer::OrganizerType::KANBAN == organizer->getOrganizerType()) {
                    showFacetKanban(
                        dynamic_cast<Kanban*>(organizer),
                        mind->getAllNotes(organizerOutlinesAndNotes, true, true),
                        mind->getOutlines(),
                        mind->getAllNotes(organizerNotes, true, false)
                    );
                } else {
                    // Eisnehower Matrix as fallback
                    showFacetEisenhowerMatrix(
                        dynamic_cast<EisenhowerMatrix*>(organizer),
                        mind->getAllNotes(organizerOutlinesAndNotes, true, true),
                        mind->getOutlines(),
                        mind->getAllNotes(organizerNotes, true, false)
                    );
                }
                string statusNotebookScope{
                    organizer->getOutlineScope().size()
                    ?" scope: '"+mind->remind().getOutline(organizer->getOutlineScope())->getName()+"'"
                    :""
                };
                mainPresenter->getStatusBar()->showInfo(
                    QString("%1%2%3%4")
                        .arg(tr("Organizer: '"))
                        .arg(organizer->getName().c_str())
                        .arg("'")
                        .arg(statusNotebookScope.c_str())
                );

                mainPresenter->sortAndSaveOrganizersConfig();

                return;
            } else {
                mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Organizer not found!")));
            }
        }
        mainPresenter->getStatusBar()->showInfo(QString(tr("No Organizer selected!")));
    }
}

void OrlojPresenter::showFacetOutline(Outline* outline)
{
    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        outlineHeaderViewPresenter->refresh(outline);
        view->showFacetNavigatorOutline();
        navigatorPresenter->follow(SemanticTarget::of(outline));
        mainPresenter->getMainMenu()->showFacetNavigator();
    } else {
        setFacet(OrlojPresenterFacets::FACET_VIEW_OUTLINE);

        outlineViewPresenter->refresh(outline);
        outlineHeaderViewPresenter->refresh(outline);
        view->showFacetOutlineHeaderView();
        mainPresenter->getMainMenu()->showFacetOutlineView();
    }

    outline->incReads();
    outline->makeDirty();

    mainPresenter->getStatusBar()->showInfo(QString("Notebook '%1'   %2").arg(outline->getName().c_str()).arg(outline->getKey().c_str()));
}

void OrlojPresenter::slotMapShowSelectedOutline()
{
    MF_DEBUG("  -> signal HANDLER @ OrlojPresenter: show O " << activeFacet << std::endl);
    if(activeFacet == OrlojPresenterFacets::FACET_MAP_OUTLINES
       || activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR)
    {
        int row = outlinesMapPresenter->getCurrentRow();
        MF_DEBUG("  current row: " << row << std::endl);
        if(row != OutlinesTablePresenter::NO_ROW) {
            QStandardItem* item = outlinesMapPresenter->getModel()->item(row);
            MF_DEBUG("    Item: " << item << std::endl);
            if(item) {
                Note* noteForOutline = item->data(Qt::UserRole + 1).value<Note*>();
                MF_DEBUG("    N for O: " << noteForOutline << endl);
                if(noteForOutline
                   && noteForOutline->getLinks().size() > 0
                   && noteForOutline->getLinks().at(0)->getUrl().size() > 0
                ) {
                    MF_DEBUG("    Getting O: " << noteForOutline->getLinks().at(0)->getUrl() << endl);
                    Outline* outline = mind->remind().getOutline(noteForOutline->getLinks().at(0)->getUrl());
                    if(outline) {
                        showFacetOutline(outline);
                        return;
                    } else {
                        mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Notebook not found!")));
                    }
                }
                return;
            } else {
                mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Notebook not found!")));
            }
        }
        mainPresenter->getStatusBar()->showInfo(QString(tr("No Notebook selected!")));
    }
}

void OrlojPresenter::slotShowSelectedOutline()
{
    if(activeFacet!=OrlojPresenterFacets::FACET_ORGANIZER
         &&
       activeFacet!=OrlojPresenterFacets::FACET_TAG_CLOUD
         &&
       activeFacet!=OrlojPresenterFacets::FACET_NAVIGATOR
         &&
       activeFacet!=OrlojPresenterFacets::FACET_RECENT_NOTES
      )
    {
        int row = outlinesTablePresenter->getCurrentRow();
        if(row != OutlinesTablePresenter::NO_ROW) {
            QStandardItem* item = outlinesTablePresenter->getModel()->item(row);
            // TODO introduce name my user role - replace constant with my enum name > do it for whole file e.g. MfDataRole
            if(item) {
                Outline* outline = item->data(Qt::UserRole + 1).value<Outline*>();
                showFacetOutline(outline);
                return;
            } else {
                mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Notebook not found!")));
            }
        }
        mainPresenter->getStatusBar()->showInfo(QString(tr("No Notebook selected!")));
    }
}

void OrlojPresenter::slotShowOutline(const QItemSelection& selected, const QItemSelection& deselected)
{
    Q_UNUSED(deselected);

    if(activeFacet!=OrlojPresenterFacets::FACET_ORGANIZER
         &&
       activeFacet!=OrlojPresenterFacets::FACET_TAG_CLOUD
         &&
       activeFacet!=OrlojPresenterFacets::FACET_NAVIGATOR
         &&
       activeFacet!=OrlojPresenterFacets::FACET_RECENT_NOTES
      )
    {
        QModelIndexList indices = selected.indexes();
        if(indices.size()) {
            const QModelIndex& index = indices.at(0);
            QStandardItem* item = outlinesTablePresenter->getModel()->itemFromIndex(index);
            // TODO introduce name my user role - replace constant with my enum name > do it for whole file e.g. MfDataRole
            Outline* outline = item->data(Qt::UserRole + 1).value<Outline*>();
            showFacetOutline(outline);
        } else {
            mainPresenter->getStatusBar()->showInfo(QString(tr("No Notebook selected!")));
        }
    }
}

void OrlojPresenter::showFacetTagCloud()
{
    setFacet(OrlojPresenterFacets::FACET_TAG_CLOUD);

    map<const Tag*,int> tags{};
    mind->getTagsCardinality(tags);
    tagCloudPresenter->refresh(tags);

    view->showFacetTagCloud();

    mainPresenter->getStatusBar()->showInfo(QString("%2 Tags").arg(tags.size()));
}

void OrlojPresenter::slotShowSelectedTagRecallDialog()
{
    if(activeFacet == OrlojPresenterFacets::FACET_TAG_CLOUD) {
        int row = tagCloudPresenter->getCurrentRow();
        if(row != OutlinesTablePresenter::NO_ROW) {
            QStandardItem* item;
            switch(activeFacet) {
            case OrlojPresenterFacets::FACET_TAG_CLOUD:
                item = tagCloudPresenter->getModel()->item(row);
                break;
            default:
                item = nullptr;
            }
            // TODO introduce name my user role - replace constant with my enum name > do it for whole file e.g. MfDataRole
            if(item) {
                const Tag* tag = item->data(Qt::UserRole + 1).value<const Tag*>();
                mainPresenter->doTriggerFindNoteByTag(tag);
            } else {
                mainPresenter->getStatusBar()->showInfo(QString(tr("Selected Tag not found!")));
            }
        } else {
            mainPresenter->getStatusBar()->showInfo(QString(tr("No Tag selected!")));
        }
    }
}

void OrlojPresenter::slotShowTagRecallDialog(const QItemSelection& selected, const QItemSelection& deselected)
{
    Q_UNUSED(deselected);

    if(activeFacet == OrlojPresenterFacets::FACET_TAG_CLOUD) {
        QModelIndexList indices = selected.indexes();
        if(indices.size()) {
            const QModelIndex& index = indices.at(0);
            QStandardItem* item = tagCloudPresenter->getModel()->itemFromIndex(index);
            // TODO introduce name my user role - replace constant with my enum name > do it for whole file e.g. MfDataRole
            const Tag* tag = item->data(Qt::UserRole + 1).value<const Tag*>();
            mainPresenter->doTriggerFindNoteByTag(tag);
        } else {
            mainPresenter->getStatusBar()->showInfo(QString(tr("No Tag selected!")));
        }
    }
}

void OrlojPresenter::showFacetNoteView()
{
    view->showFacetNoteView();
    mainPresenter->getMainMenu()->showFacetOutlineView();
    setFacet(OrlojPresenterFacets::FACET_VIEW_NOTE);
}

void OrlojPresenter::showFacetNoteView(Note* note)
{
    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        noteViewPresenter->refresh(note);
        view->showFacetNavigatorNote();
        navigatorPresenter->follow(SemanticTarget::of(note));
        mainPresenter->getMainMenu()->showFacetNavigator();
    } else {
        if(outlineViewPresenter->getCurrentOutline()!=note->getOutline()) {
            showFacetOutline(note->getOutline());
        }
        noteViewPresenter->refresh(note);
        view->showFacetNoteView();
        outlineViewPresenter->selectRowByNote(note);
        mainPresenter->getMainMenu()->showFacetOutlineView();

        setFacet(OrlojPresenterFacets::FACET_VIEW_NOTE);
    }

    QString p{note->getOutline()->getKey().c_str()};
    p += "#";
    p += note->getMangledName().c_str();
    mainPresenter->getStatusBar()->showInfo(QString(tr("Note '%1'   %2")).arg(note->getName().c_str()).arg(p));
}

void OrlojPresenter::showFacetNoteEdit(Note* note)
{
    if(activeFacet == OrlojPresenterFacets::FACET_EDIT_NOTE) {
        MF_DEBUG("Facet will NOT be changed to FACET_EDIT_NOTE as N is being already edited" << endl);
        return;
    }

    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        outlineViewPresenter->refresh(note->getOutline());
    }

    if(mainPresenter->withWriteableOutline(note->getOutline()->getKey())) {
        noteEditPresenter->setNote(note);
        view->showFacetNoteEdit();
        setFacet(OrlojPresenterFacets::FACET_EDIT_NOTE);
        mainPresenter->getMainMenu()->showFacetNoteEdit();

        // refresh live preview to ensure on/off autolinking, full O vs. header, ...
        if(config.isUiLiveNotePreview()) {
            noteViewPresenter->refreshLivePreview();
        }

        // ensure that editor gets focus (might be stole by live preview)
        view->getNoteEdit()->giveEditorFocus();
    }
}

void OrlojPresenter::showFacetOutlineHeaderEdit(Outline* outline)
{
    if(activeFacet == OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER) {
        MF_DEBUG(
            "Facet will NOT be changed to FACET_EDIT_OUTLINE_HEADER as "
            "header is being already edited" << endl
        );
        return;
    }

    if(activeFacet == OrlojPresenterFacets::FACET_NAVIGATOR) {
        outlineViewPresenter->refresh(outline);
    }

    if(mainPresenter->withWriteableOutline(outline->getKey())) {
        outlineHeaderEditPresenter->setOutline(outline);
        view->showFacetOutlineHeaderEdit();
        setFacet(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER);
        mainPresenter->getMainMenu()->showFacetNoteEdit();

        // refresh live preview to ensure on/off autolinking, full O vs. header, ...
        if(config.isUiLiveNotePreview()) {
            outlineHeaderViewPresenter->refreshLivePreview();
        }
    }
}

bool OrlojPresenter::applyFacetHoisting()
{
    if(Configuration::getInstance().isUiHoistedMode()) {
        if(isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
             ||
           isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER))
        {
            view->showFacetHoistedOutlineHeaderView();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
            view->showFacetHoistedNoteView();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            view->showFacetHoistedNoteEdit();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            view->showFacetHoistedOutlineHeaderEdit();
        }

        return false;
    } else {
        if(isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE)
             ||
           isFacetActive(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER))
        {
            view->showFacetOutlineHeaderView();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
            view->showFacetNoteView();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            view->showFacetNoteEdit();
        } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            view->showFacetOutlineHeaderEdit();
        }

        return true;
    }
}

void OrlojPresenter::fromOutlineHeaderEditBackToView(Outline* outline)
{
    // LEFT: update O name above Ns tree
    outlineViewPresenter->refresh(outline->getName());
    // RIGHT
    outlineHeaderViewPresenter->refresh(outline);
    view->showFacetOutlineHeaderView();
    setFacet(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER);
    mainPresenter->getMainMenu()->showFacetOutlineView();
}

void OrlojPresenter::fromNoteEditBackToView(Note* note)
{
    noteViewPresenter->clearSearchExpression();
    noteViewPresenter->refresh(note);
    // update N in the tree
    outlineViewPresenter->refresh(note);

    showFacetNoteView();
}

bool OrlojPresenter::avoidDataLossOnLinkClick()
{
    return this->avoidDataLossOnNoteEdit();
}

bool OrlojPresenter::avoidDataLossOnNoteEdit()
{
    // avoid lost of N editor changes
    if(skipEditNoteCheck) {
        skipEditNoteCheck=false;
        if(activeFacet == OrlojPresenterFacets::FACET_EDIT_NOTE) {
            noteEditPresenter->getView()->getNoteEditor()->setFocus();
        } else if(activeFacet == OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER) {
            outlineHeaderEditPresenter->getView()->getHeaderEditor()->setFocus();
        }
        return true;
    } else {
        if(activeFacet == OrlojPresenterFacets::FACET_EDIT_NOTE) {
            int decision{};
            if(Configuration::getInstance().isUiEditorAutosave()) {
                decision = OrlojButtonRoles::SAVE_ROLE;
            } else {
                decision = dialogSaveOrCancel(view);
            }

            switch(decision) {
            case OrlojButtonRoles::DISCARD_ROLE:
                // do nothing
                break;
            case OrlojButtonRoles::AUTOSAVE_ROLE:
                Configuration::getInstance().setUiEditorAutosave(true);
                mainPresenter->getConfigRepresentation()->save(Configuration::getInstance());
                MF_FALL_THROUGH;
            case OrlojButtonRoles::SAVE_ROLE:
                noteEditPresenter->slotSaveNote();
                break;
            case OrlojButtonRoles::EDIT_ROLE:
                MF_FALL_THROUGH;
            default:
                // rollback ~ select previous N and continue
                // ugly & stupid hack to disable signal emitted on N selection in O tree
                skipEditNoteCheck=true;
                outlineViewPresenter->selectRowByNote(noteEditPresenter->getCurrentNote());
                return true;
            }
        } else if(activeFacet == OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER) {
            int decision = dialogSaveOrCancel(view);
            switch(decision) {
            case OrlojButtonRoles::DISCARD_ROLE:
                // do nothing
                break;
            case OrlojButtonRoles::AUTOSAVE_ROLE:
                Configuration::getInstance().setUiEditorAutosave(true);
                mainPresenter->getConfigRepresentation()->save(Configuration::getInstance());
                MF_FALL_THROUGH;
            case OrlojButtonRoles::SAVE_ROLE:
                outlineHeaderEditPresenter->slotSaveOutlineHeader();
                break;
            case OrlojButtonRoles::EDIT_ROLE:
                MF_FALL_THROUGH;
            default:
                // rollback ~ select previous N and continue
                // ugly & stupid hack to disable signal emitted on N selection in O tree
                skipEditNoteCheck=true;
                outlineViewPresenter->getOutlineTree()->clearSelection();
                return true;
            }
        }
    }

    return false;
}

void OrlojPresenter::slotShowOutlineHeader()
{
    if(avoidDataLossOnNoteEdit()) return;

    // refresh header
    outlineHeaderViewPresenter->refresh(outlineViewPresenter->getCurrentOutline());
    setFacet(OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER);
    view->showFacetOutlineHeaderView();
}

void OrlojPresenter::slotShowNote(const QItemSelection& selected, const QItemSelection& deselected)
{
    Q_UNUSED(deselected);

    if(isLeavingNavigator || avoidDataLossOnNoteEdit()) return;

    QModelIndexList indices = selected.indexes();
    if(indices.size()) {
        const QModelIndex& index = indices.at(0);
        QStandardItem* item
            = outlineViewPresenter->getOutlineTree()->getModel()->itemFromIndex(index);
        // IMPROVE make my role constant
        Note* note = item->data(Qt::UserRole + 1).value<Note*>();

        note->incReads();
        note->makeDirty();

        showFacetNoteView(note);
    } else {
        Outline* outline = outlineViewPresenter->getCurrentOutline();
        mainPresenter->getStatusBar()->showInfo(QString("Notebook '%1'   %2").arg(outline->getName().c_str()).arg(outline->getKey().c_str()));
    }
}

void OrlojPresenter::slotShowNavigator()
{
    view->showFacetNavigator();
}

void OrlojPresenter::slotShowNoteNavigator(Note* note)
{
    if(note) {
        // the read is counted by N view
        note->makeDirty();

        showFacetNoteView(note);
    }
}

void OrlojPresenter::slotShowOutlineNavigator(Outline* outline)
{
    if(outline) {
        // timestamps are updated by O header view
        showFacetOutline(outline);
    }
}

void OrlojPresenter::slotShowShelfNavigator(NotebookTree* shelf)
{
    // Mind would create the missing file, but the navigator only looks
    if(!isFile(shelf->getKey().c_str())) {
        slotShowNavigator();
        return;
    }
    currentNotebookTree = shelf;
    outlinesMapPresenter->refresh(mind->notebookTreeGet(shelf->getKey()));
    // actions which change the shelf are for the opened one only
    view->getOutlinesMap()->setReadOnly(true);
    view->showFacetNavigatorShelf();
}

/**
 * @brief Return MD links for given O/N name prefix (pattern).
 *
 * For example 'Mi' > { '[MindForger](mf/projects.md#mind-forger)', '[Middle](mf/places.md#middle) }'
 */
void OrlojPresenter::slotGetLinksForPattern(const QString& pattern)
{
    vector<Thing*> allThings{};
    vector<string> thingsNames = vector<string>{};
    string prefix{pattern.toStdString()};

    Outline* currentOutline;
    if(activeFacet == OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER) {
        currentOutline = outlineHeaderEditPresenter->getCurrentOutline();
    } else {
        currentOutline = noteEditPresenter->getCurrentNote()->getOutline();
    }

    mind->getAllThings(
        allThings,
        &thingsNames,
        &prefix,
        ThingNameSerialization::LINK,
        currentOutline);

    vector<string>* links = new vector<string>{};
    *links = thingsNames;

    if(activeFacet == OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER) {
        emit signalLinksForHeaderPattern(pattern, links);
    } else {
        emit signalLinksForPattern(pattern, links);
    }
}

void OrlojPresenter::slotShowSelectedRecentNote()
{
    if(activeFacet == OrlojPresenterFacets::FACET_RECENT_NOTES) {
        const Note* note = recentNotesPresenter->getSelectedNote();
        Outline* outline = recentNotesPresenter->getSelectedOutline();
        if(note) {
            showFacetOutline(note->getOutline());
            // IMPROVE make this more efficient
            showFacetNoteView();
            getOutlineView()->selectRowByNote(note);
            mainPresenter->getStatusBar()->showInfo(QString(tr("Note "))+QString::fromStdString(note->getName()));
        } else if(outline) {
            showFacetOutline(outline);
            mainPresenter->getStatusBar()->showInfo(QString(tr("Notebook "))+QString::fromStdString(outline->getName()));
        } else {
            mainPresenter->getStatusBar()->showInfo(QString(tr("No Note selected!")));
        }
    }
}

void OrlojPresenter::slotRecentNotesEditedOnlyChanged(bool editedOnly)
{
    MF_DEBUG("OrlojPresenter: recent Notes edited only changed to " << editedOnly << endl);

    config.setUiRecentNotesEditedOnly(editedOnly);
    mainPresenter->getConfigRepresentation()->save(config);

    if(activeFacet == OrlojPresenterFacets::FACET_RECENT_NOTES) {
        mainPresenter->doActionViewRecentNotes();
    }
}

void OrlojPresenter::refreshLiveNotePreview()
{
    if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        view->showFacetNoteEdit();
    } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        view->showFacetOutlineHeaderEdit();
    }
}

void OrlojPresenter::slotEditStartLinkCompletion()
{
    if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
        view->getNoteEdit()->getNoteEditor()->slotStartLinkCompletion();
    } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
        view->getOutlineHeaderEdit()->getHeaderEditor()->slotStartLinkCompletion();
    }
}

void OrlojPresenter::slotRefreshCurrentNotePreview()
{
    MF_DEBUG("Slot to refresh live preview: " << getFacet() << " hoist: " << config.isUiHoistedMode() << endl);
    if(!config.isUiHoistedMode()) {
        if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_NOTE)) {
            noteViewPresenter->refreshLivePreview();
#if defined(MF_QT_WEB_ENGINE)
            // WebEngine steals focus on setHtml() reload - give it back to the editor
            getNoteEdit()->getView()->getNoteEditor()->setFocus();
#endif
        } else if(isFacetActive(OrlojPresenterFacets::FACET_EDIT_OUTLINE_HEADER)) {
            outlineHeaderViewPresenter->refreshLivePreview();
#if defined(MF_QT_WEB_ENGINE)
            getOutlineHeaderEdit()->getView()->getHeaderEditor()->setFocus();
#endif
        }
    }
}

void OrlojPresenter::slotOutlinesTableSorted(int column)
{
    Qt::SortOrder order
        = view->getOutlinesTable()->horizontalHeader()->sortIndicatorOrder();
    MF_DEBUG("Os table sorted: " << column << " descending: " << order << endl);

    config.setUiOsTableSortColumn(column);
    config.setUiOsTableSortOrder(order==Qt::SortOrder::AscendingOrder?true:false);
    mainPresenter->getConfigRepresentation()->save(config);
}

void OrlojPresenter::slotToggleFullOutlinePreview()
{
    config.setUiFullOPreview(!config.isUiFullOPreview());
    mainPresenter->getConfigRepresentation()->save(config);

    // refresh O header view
    getOutlineHeaderView()->refreshCurrent();
}

} // m8r namespace
