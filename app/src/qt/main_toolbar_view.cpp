/*
 main_toolbar_view.cpp     MindForger thinking notebook

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
*/
#include "main_toolbar_view.h"

namespace m8r {

MainToolbarView::MainToolbarView(MainWindowView* mainWindowView)
    : QToolBar{tr("Main Toolbar"), mainWindowView}, mainWindow{mainWindowView}
{
    // TOOLBAR: L&F driven toolbar icons - dark vs. light

    // REMOVED: button preceding the CLI
    //actionFindFts = addAction(
    //    QIcon(":/icons/find-fts.svg"),
    //    "Full-text search");

    cli = new CliAndBreadcrumbsView{this};
    addWidget(cli);
    cli->show();

    addSeparator();

    actionNewOutlineOrNote = addAction(
        QIcon(":/icons/new.svg"),
        tr("New Notebook"));

    addSeparator();

    actionOpenRepository = addAction(
        QIcon(":/icons/open-repository.svg"),
        tr("Open directory with Markdowns or Workspace"));
    actionOpenFile = addAction(
        QIcon(":/icons/open-file.svg"),
        tr("Open Markdown file"));

    addSeparator();

    actionHomeOutline = addAction(
        QIcon(":/icons/home.svg"),
        "Open home Notebook");

    addSeparator();

    actionViewOutlines = addAction(
        QIcon(":/icons/view-outlines.svg"),
        tr("View Notebooks"));
    actionViewShelves = addAction(
        QIcon(":/icons/view-shelves.svg"),
        tr("View Notebook Shelves"));
    actionViewOrganizers = addAction(
        QIcon(":/icons/view-eisenhower.svg"),
        tr("View Eisenhower Matrices"));
    actionViewNavigator = addAction(
        QIcon(":/icons/view-navigator.svg"),
        tr("View Knowledge Graph Navigator"));
    actionViewOntology = addAction(
        QIcon(":/icons/view-ontology.svg"),
        tr("View Ontology"));
    actionViewTags = addAction(
        QIcon(":/icons/view-tags.svg"),
        tr("View Tags"));
    actionViewRecentNotes = addAction(
        QIcon(":/icons/view-recent-notes.svg"),
        tr("View Recent Notes"));

    addSeparator();

    actionThink = addAction(
        QIcon(":/icons/think.svg"),
        "Think / Sleep");

    addSeparator();

    // REMOVED: Scope Mind (scope.svg icon is kept in resources for later use)
    //actionScope = addAction(
    //    QIcon(":/icons/scope.svg"),
    //    "Scope Mind");
    actionPreferences = addAction(
        QIcon(":/icons/adapt.svg"),
        tr("Preferences"));

    addSeparator();

    actionHelp = addAction(
        QIcon(":/icons/help.svg"),
        "Open Documentation");

    LookAndFeels::getInstance().polishToolBarIcons(this);
}

MainToolbarView::~MainToolbarView()
{
}

} // m8r namespace
