/*
 navigator_presenter.h     MindForger thinking notebook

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
#ifndef M8RUI_NAVIGATOR_PRESENTER_H
#define M8RUI_NAVIGATOR_PRESENTER_H

#include <string>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/mind.h"
#include "../../lib/src/mind/knowledge_graph.h"
#include "navigator/navigator_view.h"

namespace m8r {

/**
 * @brief Knowledge graph navigator: what is in the middle, where the user came from and
 * what is shown.
 */
class NavigatorPresenter : public QObject
{
    Q_OBJECT

    static constexpr size_t MAX_CARD_ATTRIBUTES = 8;

    NavigatorView* view;
    Mind* mind;

    KnowledgeSubGraph graph;
    KnowledgeGraphNode central;
    KnowledgeGraphOptions options;
    // former central nodes
    std::vector<KnowledgeGraphNode> trail;
    // the last O/N shown next to the graph
    SemanticTarget shown;
    // the presenter itself shows the text, the graph must not follow it
    bool isGoing;

public:
    explicit NavigatorPresenter(NavigatorView* view, QObject* parent, Mind* mind);
    NavigatorPresenter(const NavigatorPresenter&) = delete;
    NavigatorPresenter(const NavigatorPresenter&&) = delete;
    NavigatorPresenter& operator=(const NavigatorPresenter&) = delete;
    NavigatorPresenter& operator=(const NavigatorPresenter&&) = delete;
    ~NavigatorPresenter() override = default;

    NavigatorView* getView() const { return view; }

    /**
     * @brief Start a new visit of the graph.
     */
    void showInitialView(KnowledgeGraphNodeType type);
    void showInitialView(const SemanticTarget& target);
    /**
     * @brief O/N is shown next to the graph, e.g. its link was clicked: show it in the
     * graph too, unless it is there already.
     */
    void follow(const SemanticTarget& target);
    /**
     * @brief The last O/N shown next to the graph in this visit, invalid if there is
     * none or it was forgotten.
     */
    SemanticTarget getLastShown() const;
    /**
     * @brief Make the tag central.
     */
    void showTag(const Tag* tag);

    void cleanupBeforeHide() { view->clear(); }

public slots:
    void slotBack();
    void slotMind();
    void slotSetTwoSteps(bool twoSteps);
    void slotSetRelationships(bool show);
    void slotSetLinks(bool show);
    void slotSetStructure(bool show);
    void slotSetTags(bool show);

private slots:
    void slotNodeSelected(const QString& key);
    void slotResized();

signals:
    void signalThingSelected();
    void signalOutlineSelected(Outline* outline);
    void signalNoteSelected(Note* note);
    void signalShelfSelected(NotebookTree* shelf);
    void signalTwoStepsChanged(bool twoSteps);
    // there are too many of them to be shown, the user wants to find one
    void signalFindOutline();
    void signalFindNote();
    void signalFindTag();

private:
    const KnowledgeGraph& knowledgeGraph() const { return *mind->getKnowledgeGraph(); }
    Semantics& semantics() const { return mind->remind().getSemantics(); }

    void startVisit(const KnowledgeGraphNode& node, const SemanticTarget& target);
    void setCentral(const KnowledgeGraphNode& node);
    /**
     * @brief O/N whose text is shown next to the node, invalid if there is none.
     */
    SemanticTarget textOf(const KnowledgeGraphNode& node) const;
    /**
     * @brief Make the node central and show its text.
     */
    void goTo(const KnowledgeGraphNode& node);
    void setOption(bool& option, bool value);
    /**
     * @brief Show as many things as it is possible to read.
     */
    void refresh();
    /**
     * @brief Show what there is no place for: find it or show the next batch.
     */
    void showMore();

    /**
     * @brief Rich text shown on hover: what the thing is and its attributes.
     */
    QString card(const std::string& key) const;
    QStringList attributesOf(const KnowledgeGraphNode& node) const;
};

}
#endif // M8RUI_NAVIGATOR_PRESENTER_H
