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
    attributesView = new ClaimsPanel{ClaimsPanel::Kind::ATTRIBUTES, false, bottomTabs};
    relationshipsView = new ClaimsPanel{ClaimsPanel::Kind::RELATIONSHIPS, false, bottomTabs};
    bottomTabs->addTab(assocLeaderboardView, tr("Associations"));
    bottomTabs->addTab(attributesView, tr("Attributes"));
    bottomTabs->addTab(relationshipsView, tr("Relationships"));
    addWidget(bottomTabs);

    bottomTabs->setVisible(false);

    // the first parameter is index
    setStretchFactor(0, 2);
    setStretchFactor(1, 1);
}

OutlineViewSplitter::~OutlineViewSplitter()
{
}

void OutlineViewSplitter::refreshAssociationsTab()
{
    bool thinking
        = Configuration::getInstance().getMindState() == Configuration::MindState::THINKING;
    int index = bottomTabs->indexOf(assocLeaderboardView);
    // QTabWidget::setTabVisible() is not available in Qt < 5.15
    if(thinking && index < 0) {
        bottomTabs->insertTab(0, assocLeaderboardView, tr("Associations"));
    } else if(!thinking && index >= 0) {
        bottomTabs->removeTab(index);
    }
}

void OutlineViewSplitter::onMindSleep()
{
    refreshAssociationsTab();
    if(!hasUserClaims()) {
        setBottomPanelVisible(false);
    }
}

void OutlineViewSplitter::refreshClaimsTabs()
{
    for(ClaimsPanel* panel:{attributesView, relationshipsView}) {
        int index = bottomTabs->indexOf(panel);
        bottomTabs->setTabText(index, panel->getTabLabel());
        bottomTabs->setTabToolTip(index, panel->getTabToolTip());
    }
}

void OutlineViewSplitter::refreshSemantics(Semantics& semantics, const SemanticTarget& target)
{
    attributesView->setTarget(&semantics, target);
    relationshipsView->setTarget(&semantics, target);

    refreshAssociationsTab();
    refreshClaimsTabs();

    if(hasUserClaims()) {
        setBottomPanelVisible(true);
    }
}

} // m8r namespace
