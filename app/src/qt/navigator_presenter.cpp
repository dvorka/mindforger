/*
 navigator_presenter.cpp     MindForger thinking notebook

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
#include "navigator_presenter.h"

#include "../../lib/src/mind/semantics/cave_id.h"
#include "semantics/term_look.h"

namespace m8r {

using namespace std;

NavigatorPresenter::NavigatorPresenter(NavigatorView* view, QObject* parent, Mind* mind)
    : QObject(parent),
      view{view},
      mind{mind},
      isGoing{false}
{
    view->setCards([this](const string& key) { return card(key); });
    // the clicked node might be deleted, but it still handles the click
    QObject::connect(
        view, SIGNAL(signalNodeSelected(QString)),
        this, SLOT(slotNodeSelected(QString)), Qt::QueuedConnection);
    QObject::connect(view, SIGNAL(signalBack()), this, SLOT(slotBack()));
    QObject::connect(view, SIGNAL(signalMind()), this, SLOT(slotMind()));
    QObject::connect(
        view, SIGNAL(signalTwoSteps(bool)), this, SLOT(slotSetTwoSteps(bool)));
    QObject::connect(view, SIGNAL(signalResized()), this, SLOT(slotResized()));
}

void NavigatorPresenter::showInitialView(KnowledgeGraphNodeType type)
{
    startVisit(knowledgeGraph().getNode(type), SemanticTarget{});
}

void NavigatorPresenter::showInitialView(const SemanticTarget& target)
{
    startVisit(knowledgeGraph().getNode(target), target);
}

void NavigatorPresenter::startVisit(
    const KnowledgeGraphNode& node, const SemanticTarget& target)
{
    view->clear();
    trail.clear();
    shown = target;
    setCentral(node);
    view->setFocus();
}

void NavigatorPresenter::follow(const SemanticTarget& target)
{
    shown = target;
    // what is already in the middle stays there, e.g. a class whose definition it is
    if(isGoing || textOf(central) == target) {
        return;
    }
    trail.push_back(central);
    setCentral(knowledgeGraph().getNode(target));
}

SemanticTarget NavigatorPresenter::getLastShown() const
{
    return knowledgeGraph().exists(shown) ? shown : SemanticTarget{};
}

void NavigatorPresenter::setCentral(const KnowledgeGraphNode& node)
{
    central = node;
    options.expandedGroups.clear();
    options.skipped = 0;
    refresh();
}

void NavigatorPresenter::refresh()
{
    options.maxNodes = static_cast<size_t>(
        max(Configuration::getInstance().getNavigatorMaxNodes(), 2));
    options.kept = trail.empty() || !knowledgeGraph().canBeCentral(trail.back())
        ? nullptr : make_shared<KnowledgeGraphNode>(trail.back());
    graph = knowledgeGraph().getRelatedNodes(central, options);
    // sizes of nodes are known only to the view
    size_t fitting = view->countFitting(graph, semantics());
    while(fitting < graph.nodes.size() && fitting < options.maxNodes) {
        options.maxNodes = fitting;
        graph = knowledgeGraph().getRelatedNodes(central, options);
        fitting = view->countFitting(graph, semantics());
    }
    view->setGraph(graph, semantics());
}

void NavigatorPresenter::slotResized()
{
    if(view->isVisible()) refresh();
}

void NavigatorPresenter::showMore()
{
    switch(central.type) {
    case KnowledgeGraphNodeType::OUTLINES:
        emit signalFindOutline();
        break;
    case KnowledgeGraphNodeType::NOTES:
        emit signalFindNote();
        break;
    case KnowledgeGraphNodeType::TAGS:
        emit signalFindTag();
        break;
    default:
        // the first batch is shown after the last one
        if(options.skipped != graph.next) {
            options.skipped = graph.next;
            refresh();
        }
    }
}

void NavigatorPresenter::showTag(const Tag* tag)
{
    trail.push_back(central);
    goTo(knowledgeGraph().getNode(tag));
}

SemanticTarget NavigatorPresenter::textOf(const KnowledgeGraphNode& node) const
{
    return node.target.isValid() ? node.target : knowledgeGraph().getDefinition(node);
}

void NavigatorPresenter::goTo(const KnowledgeGraphNode& node)
{
    // the text is shown or hidden first: it changes the size of the graph
    const SemanticTarget target = textOf(node);
    if(target.isValid()) shown = target;
    isGoing = true;
    if(target.isNote()) {
        emit signalNoteSelected(target.note);
    } else if(target.isValid()) {
        emit signalOutlineSelected(target.outline);
    } else if(NotebookTree* shelf = node.type == KnowledgeGraphNodeType::SHELF
                  ? knowledgeGraph().findShelf(node.id) : nullptr)
    {
        emit signalShelfSelected(shelf);
    } else {
        emit signalThingSelected();
    }
    isGoing = false;
    setCentral(node);
}

void NavigatorPresenter::slotNodeSelected(const QString& key)
{
    const KnowledgeGraphNode* found = graph.find(key.toStdString());
    if(!found || found == &graph.nodes[0]) {
        return;
    }
    if(found->type == KnowledgeGraphNodeType::GROUP) {
        options.expandedGroups.insert(found->id);
        refresh();
    } else if(found->type == KnowledgeGraphNodeType::MORE) {
        showMore();
    } else if(knowledgeGraph().canBeCentral(*found)) {
        // the graph is going to be replaced
        const KnowledgeGraphNode node = *found;
        trail.push_back(central);
        goTo(node);
    }
}

void NavigatorPresenter::slotBack()
{
    while(!trail.empty()) {
        const KnowledgeGraphNode node = trail.back();
        trail.pop_back();
        if(knowledgeGraph().canBeCentral(node)) {
            goTo(node);
            return;
        }
    }
}

void NavigatorPresenter::slotMind()
{
    if(central.type != KnowledgeGraphNodeType::MIND) {
        trail.push_back(central);
        goTo(knowledgeGraph().getNode(KnowledgeGraphNodeType::MIND));
    }
}

void NavigatorPresenter::setOption(bool& option, bool value)
{
    if(option != value) {
        option = value;
        options.skipped = 0;
        refresh();
    }
}

void NavigatorPresenter::slotSetTwoSteps(bool twoSteps)
{
    setOption(options.twoSteps, twoSteps);
    // it is changed by a key too
    emit signalTwoStepsChanged(twoSteps);
}

void NavigatorPresenter::slotSetRelationships(bool show)
{
    setOption(options.relationships, show);
}

void NavigatorPresenter::slotSetLinks(bool show)
{
    setOption(options.links, show);
}

void NavigatorPresenter::slotSetStructure(bool show)
{
    setOption(options.structure, show);
}

void NavigatorPresenter::slotSetTags(bool show)
{
    setOption(options.tags, show);
}

/*
 * Card
 */

QString NavigatorPresenter::card(const string& key) const
{
    const KnowledgeGraphNode* node = graph.find(key);
    if(!node) {
        return QString{};
    }
    switch(node->type) {
    case KnowledgeGraphNodeType::GROUP:
        return tr("Click to show them");
    case KnowledgeGraphNodeType::MORE:
        if(!node->isReachable) {
            return tr("There is no place for them - click a node to see what is "
                      "around it");
        }
        return KnowledgeGraph::isSearched(central)
            ? tr("There is no place for them - click to find the one you want")
            : tr("There is no place for them - click to show the next ones");
    case KnowledgeGraphNodeType::OUTLINE:
    case KnowledgeGraphNodeType::NOTE:
    case KnowledgeGraphNodeType::CLASS:
    case KnowledgeGraphNodeType::ENTITY:
        break;
    default:
        return TermLook::richText(QString::fromStdString(node->name).toHtmlEscaped());
    }

    const string id =
        node->target.isValid() ? semantics().getClaimId(node->target) : node->id;
    QString html = "<b>" + QString::fromStdString(node->name).toHtmlEscaped()
        + "</b><br/>" + TermLook::thingTooltip(semantics(), id);
    const QStringList attributes = attributesOf(*node);
    if(!attributes.isEmpty()) {
        html += "<hr/>" + attributes.join("<br/>");
    }
    return html;
}

QStringList NavigatorPresenter::attributesOf(const KnowledgeGraphNode& node) const
{
    const SemanticVocabulary& vocabulary = semantics().getVocabulary();
    QStringList classes{}, attributes{};
    auto addClass = [&](const string& id) {
        classes << TermLook::displayName(
            vocabulary.getClass(id), CaveId::className(id)).toHtmlEscaped();
    };
    auto addAttribute = [&](const string& key, const QString& value) {
        attributes
            << TermLook::displayName(vocabulary.getAttribute(key), key).toHtmlEscaped()
                + ": " + value;
    };

    size_t relationships{0};
    if(node.target.isValid()) {
        // the same content as the Map has
        const SemanticDiagram diagram =
            SemanticDiagram::of(semantics(), node.target, false, false);
        for(const SemanticRow& r:diagram.classes) addClass(r.claim.value);
        for(const SemanticRow& r:diagram.attributes) {
            addAttribute(
                r.claim.key, QString::fromStdString(r.claim.value).toHtmlEscaped());
        }
        for(const SemanticExpectation& e:diagram.missing) {
            addAttribute(e.term, "<i>?</i>");
        }
        for(const SemanticDiagram::Relationship& r:diagram.relationships) {
            relationships += r.things.size() + r.more;
        }
    } else {
        for(const SemanticFact& f:semantics().getFactsAbout(node.id)) {
            if(f.subject == node.id && !f.key.empty()) {
                addAttribute(
                    f.key, QString::fromStdString(f.value).toHtmlEscaped());
            } else if(f.subject == node.id && f.verb == CAVE_VERB_IS) {
                addClass(f.value);
            } else {
                relationships++;
            }
        }
    }

    if(static_cast<size_t>(attributes.size()) > MAX_CARD_ATTRIBUTES) {
        const int more = attributes.size() - static_cast<int>(MAX_CARD_ATTRIBUTES);
        attributes = attributes.mid(0, static_cast<int>(MAX_CARD_ATTRIBUTES));
        attributes << tr("+ %1 more").arg(more);
    }
    classes.removeDuplicates();
    if(!classes.isEmpty()) attributes.prepend("<b>" + classes.join(", ") + "</b>");
    if(relationships) attributes << tr("relationships: %1").arg(relationships);
    return attributes;
}

} // m8r namespace
