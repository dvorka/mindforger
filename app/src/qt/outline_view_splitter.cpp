/*
 outline_view_splitter.cpp     MindForger thinking notebook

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
#include "outline_view_splitter.h"

namespace m8r {

OutlineViewSplitter::OutlineViewSplitter(QWidget* parent)
    : QSplitter{Qt::Vertical,parent}
{
    outlineView = new OutlineView(this);
    addWidget(outlineView);

    bottomTabs = new QTabWidget(this);
    bottomTabs->setDocumentMode(true);
    assocLeaderboardView = new AssocLeaderboardView(bottomTabs);
    diagramView = new SemanticDiagramView{bottomTabs};
    attributesView = new ClaimsPanel{ClaimsPanel::Kind::ATTRIBUTES, false, bottomTabs};
    relationshipsView =
        new ClaimsPanel{ClaimsPanel::Kind::RELATIONSHIPS, false, bottomTabs};
    bottomTabs->addTab(assocLeaderboardView, tr("Associations"));
    refreshClaimsTabs();
    addWidget(bottomTabs);

    bottomTabs->setVisible(false);
    QObject::connect(bottomTabs, &QTabWidget::currentChanged, this, [this]() {
        if(isAssociationsTabSelected()) emit signalAssociationsTabSelected();
    });

    // the first parameter is index
    setStretchFactor(0, 2);
    setStretchFactor(1, 1);
}

OutlineViewSplitter::~OutlineViewSplitter()
{
}

void OutlineViewSplitter::refreshAssociationsTab()
{
    bool thinking = Configuration::getInstance().getMindState()
        == Configuration::MindState::THINKING;
    int index = bottomTabs->indexOf(assocLeaderboardView);
    // QTabWidget::setTabVisible() is not available in Qt < 5.15
    if(thinking && index < 0) {
        bottomTabs->insertTab(0, assocLeaderboardView, tr("Associations"));
    } else if(!thinking && index >= 0) {
        bottomTabs->removeTab(index);
    }
    if(thinking) {
        bottomTabs->setTabToolTip(
            bottomTabs->indexOf(assocLeaderboardView), ClaimsPanel::nextTabHint());
    }
}

void OutlineViewSplitter::showNextTab()
{
    if(bottomTabs->isHidden()) {
        setBottomPanelVisible(true);
    } else if(bottomTabs->count()) {
        bottomTabs->setCurrentIndex(
            (bottomTabs->currentIndex() + 1) % bottomTabs->count());
    }
}

void OutlineViewSplitter::onMindSleep()
{
    refreshAssociationsTab();
    if(!hasVisibleUserClaims()) {
        setBottomPanelVisible(false);
    }
}

void OutlineViewSplitter::refreshDiagramTab()
{
    int index = bottomTabs->indexOf(diagramView);
    // QTabWidget::setTabVisible() is not available in Qt < 5.15
    if(!Configuration::getInstance().isUiShowSemantics()) {
        if(index >= 0) bottomTabs->removeTab(index);
        // child widget which is not in a tab would be painted over the tabs
        diagramView->hide();
    } else if(index < 0) {
        index = bottomTabs->insertTab(
            bottomTabs->indexOf(assocLeaderboardView) + 1, diagramView, tr("Map"));
        bottomTabs->setTabToolTip(
            index,
            tr("Attributes, classes and relationships - click a box to go there")
            + "\n" + ClaimsPanel::nextTabHint());
    }
}

void OutlineViewSplitter::refreshClaimsTabs()
{
    refreshDiagramTab();
    bool show = Configuration::getInstance().isUiShowSemantics();
    for(ClaimsPanel* panel:{relationshipsView, attributesView}) {
        int index = bottomTabs->indexOf(panel);
        // QTabWidget::setTabVisible() is not available in Qt < 5.15
        if(!show) {
            if(index >= 0) bottomTabs->removeTab(index);
            // child widget which is not in a tab would be painted over the tabs
            panel->hide();
            continue;
        }
        if(index < 0) {
            index = bottomTabs->addTab(panel, QString{});
        }
        bottomTabs->setTabText(index, panel->getTabLabel());
        bottomTabs->setTabToolTip(index, panel->getTabToolTip());
    }
}

void OutlineViewSplitter::refreshSemanticsVisibility()
{
    refreshAssociationsTab();
    refreshClaimsTabs();

    // keep the panel if there is anything to show: associations or claims
    setBottomPanelVisible(
        hasVisibleUserClaims() || isAssociationsTabPresent());
}

void OutlineViewSplitter::refreshSemantics(
    Semantics& semantics, const SemanticTarget& target)
{
    diagramView->setTarget(&semantics, target);
    attributesView->setTarget(&semantics, target);
    relationshipsView->setTarget(&semantics, target);

    refreshAssociationsTab();
    refreshClaimsTabs();

    if(hasVisibleUserClaims()) {
        setBottomPanelVisible(true);
    }
}

} // m8r namespace
