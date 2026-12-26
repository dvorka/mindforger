/*
 outline_view_splitter.h     MindForger thinking notebook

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
#ifndef M8RUI_OUTLINE_VIEW_SPLITTER_H
#define M8RUI_OUTLINE_VIEW_SPLITTER_H

#include <QtWidgets>

#include "outline_view.h"
#include "outline_tree_view.h"
#include "assoc_leaderboard_view.h"
#include "semantics/claims_panel.h"
#include "semantics/semantic_diagram_view.h"

namespace m8r {

/**
 * @brief Outline view splitter.
 *
 * - Splitter --------------------------------------
 * | OutlineView                                   |
 * |   OutlineLabel                                |
 * |   OutlineTreeView                             |
 * -------------------------------------------------
 * | Associations | Map | Relationships | Attributes |
 * |   AALeaderboardView, SemanticDiagramView      |
 * |   or (read-only) ClaimsPanel                  |
 * -------------------------------------------------
 *
 * Associations tab is present only if Mind is thinking.
 */
class OutlineViewSplitter : public QSplitter
{
    Q_OBJECT

private:
    OutlineView* outlineView;
    QTabWidget* bottomTabs;
    AssocLeaderboardView* assocLeaderboardView;
    SemanticDiagramView* diagramView;
    ClaimsPanel* attributesView;
    ClaimsPanel* relationshipsView;

public:
    explicit OutlineViewSplitter(QWidget* parent);
    OutlineViewSplitter(const OutlineViewSplitter&) = delete;
    OutlineViewSplitter(const OutlineViewSplitter&&) = delete;
    OutlineViewSplitter &operator=(const OutlineViewSplitter&) = delete;
    OutlineViewSplitter &operator=(const OutlineViewSplitter&&) = delete;
    ~OutlineViewSplitter();

    void refreshHeader(const std::string& name) { outlineView->refreshHeader(name); }
    const QPushButton* getNameLabel() const { return outlineView->getNameLabel(); }
    OutlineTreeView* getOutlineTree() const { return outlineView->getOutlineTree(); }
    AssocLeaderboardView* getAssocLeaderboard() const { return assocLeaderboardView; }
    SemanticDiagramView* getDiagramView() const { return diagramView; }
    ClaimsPanel* getAttributesView() const { return attributesView; }
    ClaimsPanel* getRelationshipsView() const { return relationshipsView; }

    /**
     * @brief Show/hide the bottom panel w/ associations, attributes and relationships.
     */
    void setBottomPanelVisible(bool visible) {
        bottomTabs->setVisible(visible && bottomTabs->count());
    }

    /**
     * @brief Show/hide associations tab - there are no associations unless Mind thinks.
     */
    void refreshAssociationsTab();

    bool isAssociationsTabPresent() const {
        return bottomTabs->indexOf(assocLeaderboardView) >= 0;
    }
    bool isAssociationsTabSelected() const {
        return bottomTabs->currentWidget() == assocLeaderboardView;
    }

    /**
     * @brief Drop associations on Mind sleep, hide the bottom panel if nothing is left.
     */
    void onMindSleep();

    /**
     * @brief Show map and (read-only) attributes and relationships of O/N.
     */
    void refreshSemantics(Semantics& semantics, const SemanticTarget& target);

    /**
     * @brief Show/hide map, attributes and relationships tabs as configured by the
     * user.
     */
    void refreshSemanticsVisibility();

    /**
     * @brief Show the next tab of the bottom panel, or the panel itself if it is
     * hidden.
     */
    void showNextTab();

signals:
    void signalAssociationsTabSelected();

private:
    bool hasVisibleUserClaims() const {
        return Configuration::getInstance().isUiShowSemantics()
            && (attributesView->hasUserRows() || relationshipsView->hasUserRows());
    }
    void refreshClaimsTabs();
    void refreshDiagramTab();
};

}
#endif // M8RUI_OUTLINE_VIEW_SPLITTER_H
