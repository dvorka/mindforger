/*
 knowledge_graph.cpp     MindForger thinking notebook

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
#include "knowledge_graph.h"

#include <algorithm>

#include "../gear/file_utils.h"
#include "mind.h"
#include "semantics/cave_id.h"

namespace m8r {

using namespace std;

namespace {

using NodeType = KnowledgeGraphNodeType;
using EdgeKind = KnowledgeGraphEdgeKind;
using Statement = KnowledgeGraphStatement;

const Statement CHILD{EdgeKind::STRUCTURE, "", false};
const Statement PARENT{EdgeKind::STRUCTURE, "", true};

KnowledgeGraphNode newNode(
    NodeType type, const string& id, const string& name, unsigned long color,
    size_t cardinality = 0)
{
    KnowledgeGraphNode node{};
    node.type = type;
    node.id = id;
    node.name = name;
    node.color = color;
    node.cardinality = cardinality;
    return node;
}

bool isThing(const KnowledgeGraphNode& node)
{
    return node.type == NodeType::OUTLINE || node.type == NodeType::NOTE
        || node.type == NodeType::CLASS || node.type == NodeType::ENTITY;
}

/**
 * @brief Nothing is collapsed around the node: its purpose is to list things.
 */
bool isList(const KnowledgeGraphNode& node)
{
    return node.isCore() || node.type == NodeType::TAG
        || node.type == NodeType::SHELF;
}

EdgeKind kindOf(const string& verb)
{
    if(verb == CAVE_VERB_IS || verb == Semantics::VERB_EXTENDS) {
        return EdgeKind::TAXONOMY;
    }
    return verb == Semantics::VERB_LINKS_TO ? EdgeKind::LINK : EdgeKind::RELATIONSHIP;
}

/**
 * @brief Is the relationship w/o a thing at its end, or is it shown otherwise?
 */
bool isIgnored(const string& verb)
{
    static const set<string> IGNORED{
        "IN", "HAS-NOTE", "CHILD-OF", "PARENT-OF", "NEXT", "PREVIOUS",
        Semantics::VERB_HAS_INSTANCE, Semantics::VERB_EXPECTS};
    return IGNORED.count(verb);
}

/**
 * @brief The first ones are the most recently read: sorting of all of them is slow.
 */
template <typename THING>
void sortRecent(vector<THING*>& things, size_t count)
{
    partial_sort(
        things.begin(), things.begin() + static_cast<ptrdiff_t>(count), things.end(),
        [](const THING* a, const THING* b) { return a->getRead() > b->getRead(); });
}

} // anonymous namespace

/*
 * Node, edge and subgraph
 */

string KnowledgeGraphNode::getKey() const
{
    // O/Ns are identified by their address: more of them might have the same ID
    return to_string(static_cast<int>(type)) + ":"
        + (target.isValid()
               ? to_string(reinterpret_cast<uintptr_t>(target.identity())) : id);
}

bool KnowledgeGraphNode::isCore() const
{
    switch(type) {
    case NodeType::MIND:
    case NodeType::SHELVES:
    case NodeType::OUTLINES:
    case NodeType::NOTES:
    case NodeType::TAGS:
    case NodeType::CLASSES:
        return true;
    default:
        return false;
    }
}

KnowledgeGraphEdgeKind KnowledgeGraphEdge::getKind() const
{
    EdgeKind kind{EdgeKind::STRUCTURE};
    for(const Statement& s:statements) kind = max(kind, s.kind);
    return kind;
}

vector<KnowledgeGraphStatement> KnowledgeGraphEdge::getMainStatements() const
{
    const EdgeKind kind = getKind();
    vector<Statement> result{};
    copy_if(
        statements.begin(), statements.end(), back_inserter(result),
        [kind](const Statement& s) { return s.kind == kind; });
    return result;
}

bool KnowledgeGraphEdge::pointsToEnd() const
{
    const vector<Statement> main = getMainStatements();
    return any_of(
        main.begin(), main.end(), [](const Statement& s) { return !s.reversed; });
}

bool KnowledgeGraphEdge::pointsToStart() const
{
    const vector<Statement> main = getMainStatements();
    return any_of(
        main.begin(), main.end(), [](const Statement& s) { return s.reversed; });
}

const KnowledgeGraphNode* KnowledgeSubGraph::find(const string& key) const
{
    auto n = find_if(nodes.begin(), nodes.end(), [&key](const KnowledgeGraphNode& n) {
        return n.getKey() == key;
    });
    return n == nodes.end() ? nullptr : &*n;
}

const KnowledgeGraphEdge* KnowledgeSubGraph::findEdge(size_t a, size_t b) const
{
    auto e = find_if(edges.begin(), edges.end(), [a, b](const KnowledgeGraphEdge& e) {
        return (e.from == a && e.to == b) || (e.from == b && e.to == a);
    });
    return e == edges.end() ? nullptr : &*e;
}

/*
 * Builder of the subgraph
 */

class KnowledgeGraph::Builder
{
    const KnowledgeGraph& graph;
    const KnowledgeGraphOptions& options;

    KnowledgeSubGraph subgraph;
    // node key > its index
    map<string,size_t> indices;
    map<pair<size_t,size_t>,size_t> edgeIndices;
    // node index > its visible connections
    map<size_t,vector<Connection>> connections;
    // things which there is no place for (key > their number): more neighbors might be
    // connected to the same one
    map<string,size_t> left;
    // items of the list which were not even made
    size_t omitted;

public:
    Builder(const KnowledgeGraph& graph, const KnowledgeGraphOptions& options)
        : graph(graph), options(options), omitted{0} {}

    KnowledgeSubGraph build(const KnowledgeGraphNode& central)
    {
        add(central);
        vector<Connection> all = connectionsOf(0);
        const size_t limit = options.skipped + options.maxNodes;
        for(const Connection& c:graph.getMembers(central, limit, omitted)) {
            if(isList(central) || isVisible(c)) all.push_back(c);
        }
        attach(0, all);
        // what is among items of a long list is noise
        if(options.twoSteps && !central.isCore()) {
            for(size_t i=1, neighbors=subgraph.nodes.size(); i<neighbors; i++) {
                vector<Connection> claimed = connectionsOf(i);
                claimed.erase(
                    remove_if(
                        claimed.begin(), claimed.end(), [](const Connection& c) {
                            return c.statement.kind == EdgeKind::STRUCTURE;
                        }),
                    claimed.end());
                attach(i, claimed);
            }
        }
        const bool isKeptAdded =
            isKeptMissing() && subgraph.nodes.size() + 1 < options.maxNodes;
        if(isKeptAdded) add(*options.kept);
        if(!central.isCore()) connectNeighbors();
        if(isKeptAdded) connectKept();
        if(const size_t count = countLeft()) {
            KnowledgeGraphNode more =
                newNode(NodeType::MORE, "", "", COLOR_CORE, count);
            more.isReachable = isSearched(central) || subgraph.next != options.skipped;
            connect(0, add(more), CHILD);
        }
        if(isList(central)) addNotebooks();
        return move(subgraph);
    }

private:
    bool isVisible(const Connection& c) const
    {
        if(c.node.type == NodeType::TAG) return options.tags;
        switch(c.statement.kind) {
        case EdgeKind::RELATIONSHIP: return options.relationships;
        case EdgeKind::LINK: return options.links;
        default: return options.structure;
        }
    }

    const vector<Connection>& connectionsOf(size_t node)
    {
        auto known = connections.find(node);
        if(known == connections.end()) {
            vector<Connection> visible{};
            for(const Connection& c:graph.getConnections(subgraph.nodes[node])) {
                if(isVisible(c)) visible.push_back(c);
            }
            known = connections.emplace(node, visible).first;
        }
        return known->second;
    }

    size_t add(const KnowledgeGraphNode& node)
    {
        subgraph.nodes.push_back(node);
        // the node might come from another graph
        subgraph.nodes.back().notebook.clear();
        if(node.type == NodeType::NOTE) {
            // slow: it is known only for shown Ns, not for all Ns of the repository
            subgraph.nodes.back().cardinality =
                node.target.outline->getDirectNoteChildrenCount(node.target.note);
        }
        return indices[node.getKey()] = subgraph.nodes.size() - 1;
    }

    /**
     * @brief Ns of the list are from various Os: names used by more Ns (Resources, ...)
     * say nothing w/o the O.
     */
    void addNotebooks()
    {
        for(KnowledgeGraphNode& n:subgraph.nodes) {
            if(n.type == NodeType::NOTE && graph.countNotes(n.name) > 1) {
                n.notebook = n.target.outline->getName();
            }
        }
    }

    void connect(size_t from, size_t to, Statement statement)
    {
        if(from == to) return;
        const auto ends = minmax(from, to);
        const pair<size_t,size_t> key{ends.first, ends.second};
        auto known = edgeIndices.find(key);
        if(known == edgeIndices.end()) {
            known = edgeIndices.emplace(key, subgraph.edges.size()).first;
            subgraph.edges.push_back(KnowledgeGraphEdge{from, to, {}});
        }
        KnowledgeGraphEdge& edge = subgraph.edges[known->second];
        if(edge.from != from) statement.reversed = !statement.reversed;
        auto& ss = edge.statements;
        if(find(ss.begin(), ss.end(), statement) == ss.end()) ss.push_back(statement);
    }

    struct Related
    {
        KnowledgeGraphNode node;
        // the strongest one is the first one
        vector<Statement> statements;
    };

    bool isKept(const KnowledgeGraphNode& node) const
    {
        return options.kept && options.kept->getKey() == node.getKey();
    }

    bool isKeptMissing() const
    {
        return options.kept && !indices.count(options.kept->getKey());
    }

    /**
     * @brief Merge connections of the same thing, the most important things are first.
     */
    vector<Related> relate(const vector<Connection>& all) const
    {
        vector<Related> things{};
        map<string,size_t> thingIndices{};
        for(const Connection& c:all) {
            auto known = thingIndices.emplace(c.node.getKey(), things.size());
            if(known.second) things.push_back(Related{c.node, {}});
            auto& statements = things[known.first->second].statements;
            statements.push_back(c.statement);
            if(c.statement.kind > statements.front().kind) {
                swap(statements.front(), statements.back());
            }
        }
        // the limit must not hide the way back, then the strongest ones are preferred
        auto rank = [this](const Related& r) {
            return isWayBack(r) ? -1 - static_cast<int>(r.statements.front() == PARENT)
                                : static_cast<int>(EdgeKind::RELATIONSHIP)
                                    - static_cast<int>(r.statements.front().kind);
        };
        stable_sort(
            things.begin(), things.end(), [&rank](const Related& a, const Related& b) {
                return rank(a) < rank(b);
            });
        return things;
    }

    bool isWayBack(const Related& r) const
    {
        return r.statements.front() == PARENT || isKept(r.node);
    }

    /**
     * @brief Replace too many things connected in the same way by one node.
     */
    vector<Related> collapse(size_t node, const vector<Related>& things) const
    {
        const string nodeKey = subgraph.nodes[node].getKey();
        auto groupOf = [&nodeKey](const Related& r) {
            const Statement& s = r.statements.front();
            return nodeKey + "|" + to_string(static_cast<int>(s.kind)) + "|" + s.verb
                + (s.reversed ? "|<|" : "|>|")
                + to_string(static_cast<int>(r.node.type));
        };
        auto isShown = [this](const Related& r) {
            return indices.count(r.node.getKey()) || isKept(r.node);
        };
        map<string,size_t> groupSizes{};
        for(const Related& r:things) if(!isShown(r)) groupSizes[groupOf(r)]++;

        vector<Related> result{};
        set<string> collapsed{};
        for(const Related& r:things) {
            const Statement& main = r.statements.front();
            const size_t limit =
                main.kind == EdgeKind::STRUCTURE ? MAX_CHILDREN : MAX_THINGS;
            const string group = groupOf(r);
            if(isShown(r) || groupSizes[group] <= limit
               || options.expandedGroups.count(group))
            {
                result.push_back(r);
            } else if(collapsed.insert(group).second) {
                KnowledgeGraphNode g = newNode(
                    NodeType::GROUP, group, "", COLOR_CORE, groupSizes[group]);
                g.memberType = r.node.type;
                result.push_back(Related{g, {main}});
            }
        }
        return result;
    }

    /**
     * @brief Add things connected to the node, too many of the same kind are collapsed.
     */
    void attach(size_t node, const vector<Connection>& all)
    {
        vector<Related> things = relate(all);
        if(!isList(subgraph.nodes[node])) things = collapse(node, things);

        size_t position{0};
        for(const Related& r:things) {
            // batches are made of things around the central node, all have the way back
            const bool isInBatch = !node && !isWayBack(r);
            if(isInBatch && position++ < options.skipped) {
                leave(r.node);
            } else if(!attachNode(node, r) && isInBatch && !subgraph.next) {
                subgraph.next = position - 1;
            }
        }
    }

    void leave(const KnowledgeGraphNode& node)
    {
        left[node.getKey()] = node.type == NodeType::GROUP ? node.cardinality : 1;
    }

    size_t countLeft() const
    {
        size_t count{omitted};
        for(const auto& l:left) {
            // it might be connected also to a neighbor which there was a place for
            if(!indices.count(l.first)) count += l.second;
        }
        return count;
    }

    /**
     * @return false if there is no place for it.
     */
    bool attachNode(size_t to, const Related& thing)
    {
        auto known = indices.find(thing.node.getKey());
        // there must be place for the number of things which are left out and for the
        // kept node, which might be connected later
        const size_t reserved = isKeptMissing() && !isKept(thing.node) ? 2 : 1;
        if(known == indices.end()
           && subgraph.nodes.size() + reserved >= options.maxNodes)
        {
            leave(thing.node);
            return false;
        }
        const size_t index = known == indices.end() ? add(thing.node) : known->second;
        for(const Statement& s:thing.statements) connect(to, index, s);
        return true;
    }

    /**
     * @brief Connect the kept node (the last one) in the same way as in its own graph,
     * e.g. N deep in the O has only the O there. Node w/o any line is not shown.
     */
    void connectKept()
    {
        const size_t kept = subgraph.nodes.size() - 1;
        auto isConnected = [this, kept]() {
            return any_of(
                subgraph.edges.begin(), subgraph.edges.end(),
                [kept](const KnowledgeGraphEdge& e) {
                    return e.from == kept || e.to == kept;
                });
        };
        if(isConnected()) return;

        size_t ignored{0};
        for(const Connection& c:graph.getMembers(
            *options.kept, options.maxNodes, ignored))
        {
            auto other = indices.find(c.node.getKey());
            if(other != indices.end() && isVisible(c)) {
                connect(kept, other->second, c.statement);
            }
        }
        if(!isConnected()) {
            indices.erase(options.kept->getKey());
            subgraph.nodes.pop_back();
        }
    }

    void connectNeighbors()
    {
        for(size_t i=1; i<subgraph.nodes.size(); i++) {
            if(!isThing(subgraph.nodes[i])) continue;
            for(const Connection& c:connectionsOf(i)) {
                auto other = indices.find(c.node.getKey());
                if(other != indices.end()) connect(i, other->second, c.statement);
            }
        }
    }
};

/*
 * Knowledge graph
 */

Semantics& KnowledgeGraph::semantics() const
{
    return mind->remind().getSemantics();
}

size_t KnowledgeGraph::countNotes(const string& name) const
{
    const size_t revision = semantics().getRevision();
    if(nameCounts.empty() || nameCountsRevision != revision) {
        nameCounts.clear();
        for(const Outline* o:mind->getOutlines()) {
            for(const Note* n:o->getNotes()) nameCounts[n->getName()]++;
        }
        nameCountsRevision = revision;
    }
    auto count = nameCounts.find(name);
    return count == nameCounts.end() ? 0 : count->second;
}

bool KnowledgeGraph::isSearched(const KnowledgeGraphNode& node)
{
    return node.type == NodeType::OUTLINES || node.type == NodeType::NOTES
        || node.type == NodeType::TAGS;
}

KnowledgeGraphNode KnowledgeGraph::getNode(KnowledgeGraphNodeType type) const
{
    switch(type) {
    case NodeType::SHELVES:
        return newNode(
            type, "", "shelves", COLOR_CORE, mind->getNotebookTrees().size());
    case NodeType::OUTLINES:
        return newNode(
            type, "", "notebooks", COLOR_CORE, mind->remind().getOutlinesCount());
    case NodeType::NOTES:
        return newNode(type, "", "notes", COLOR_CORE, mind->remind().getNotesCount());
    case NodeType::TAGS:
        return newNode(type, "", "tags", COLOR_CORE, mind->getTags().size());
    case NodeType::CLASSES: {
        set<string> names{};
        for(const ClassNode& c:semantics().getClassTree()) names.insert(c.name);
        return newNode(type, "", "classes", COLOR_CORE, names.size());
    }
    default:
        return newNode(NodeType::MIND, "", "KNOWLEDGE", COLOR_MIND);
    }
}

KnowledgeGraphNode KnowledgeGraph::getNode(const SemanticTarget& target) const
{
    KnowledgeGraphNode node = target.isNote()
        ? newNode(NodeType::NOTE, "", target.getName(), COLOR_NOTE)
        : newNode(
            NodeType::OUTLINE, "", target.getName(), COLOR_OUTLINE,
            target.outline->getNotesCount());
    node.target = target;
    return node;
}

KnowledgeGraphNode KnowledgeGraph::getNode(const Tag* tag) const
{
    return newNode(
        NodeType::TAG, tag->getName(), tag->getName(), tag->getColor().asLong());
}

KnowledgeGraphNode KnowledgeGraph::getNode(NotebookTree* shelf) const
{
    return newNode(
        NodeType::SHELF, shelf->getKey(), shelf->getName(), COLOR_SHELF,
        getShelved(shelf).size());
}

NotebookTree* KnowledgeGraph::findShelf(const string& key) const
{
    for(NotebookTree* s:mind->getNotebookTrees()) {
        if(s->getKey() == key) return s;
    }
    return nullptr;
}

vector<Outline*> KnowledgeGraph::getShelved(NotebookTree* shelf) const
{
    vector<Outline*> shelved{};
    // Mind would create the missing file, but the graph only looks
    if(isFile(shelf->getKey().c_str())) {
        mind->notebookTreeGetOutlines(mind->notebookTreeGet(shelf->getKey()), shelved);
    }
    return shelved;
}

KnowledgeGraphNode KnowledgeGraph::getNode(const string& id) const
{
    const SemanticTarget target = semantics().resolve(id);
    if(target.isValid()) {
        return getNode(target);
    }
    if(CaveId::isClassId(id)) {
        const ClassTerm* clazz = semantics().getVocabulary().getClass(id);
        return newNode(
            NodeType::CLASS, id,
            clazz && !clazz->label.empty() ? clazz->label : CaveId::className(id),
            COLOR_ENTITY);
    }
    string name{id};
    for(const SemanticFact& f:semantics().getFactsAbout(id)) {
        if(f.subject == id && f.key == Semantics::KEY_NAME) {
            name = f.value;
            break;
        }
    }
    return newNode(NodeType::ENTITY, id, name, COLOR_ENTITY);
}

bool KnowledgeGraph::exists(const SemanticTarget& target) const
{
    const vector<Outline*>& os = mind->getOutlines();
    if(!target.isValid() || find(os.begin(), os.end(), target.outline) == os.end()) {
        return false;
    }
    const vector<Note*>& ns = target.outline->getNotes();
    return !target.isNote() || find(ns.begin(), ns.end(), target.note) != ns.end();
}

bool KnowledgeGraph::canBeCentral(const KnowledgeGraphNode& node) const
{
    switch(node.type) {
    case NodeType::GROUP:
    case NodeType::MORE:
        return false;
    case NodeType::OUTLINE:
    case NodeType::NOTE:
        return exists(node.target);
    case NodeType::ENTITY:
        return !semantics().isDangling(node.id);
    case NodeType::SHELF:
        return findShelf(node.id);
    default:
        return true;
    }
}

KnowledgeSubGraph KnowledgeGraph::getRelatedNodes(
    const KnowledgeGraphNode& central, const KnowledgeGraphOptions& options) const
{
    return Builder{*this, options}.build(central);
}

vector<KnowledgeGraph::Connection> KnowledgeGraph::getMembers(
    const KnowledgeGraphNode& central, size_t limit, size_t& omitted) const
{
    vector<Connection> members{};
    auto add = [&members](const KnowledgeGraphNode& node, const Statement& statement) {
        members.push_back(Connection{node, statement});
    };
    auto addAll = [&](const vector<Outline*>& os, const vector<Note*>& ns) {
        for(Outline* o:os) add(getNode(SemanticTarget::of(o)), CHILD);
        for(Note* n:ns) add(getNode(SemanticTarget::of(n)), CHILD);
    };
    auto addTags = [&](const vector<const Tag*>& tags) {
        for(const Tag* t:tags) add(getNode(t), CHILD);
    };
    // the user most likely looks for what was read recently
    auto addRecent = [&](vector<Outline*> os, vector<Note*> ns) {
        const size_t shownOs = min(os.size(), limit);
        const size_t shownNs = min(ns.size(), limit - shownOs);
        sortRecent(os, shownOs);
        sortRecent(ns, shownNs);
        omitted += os.size() - shownOs + ns.size() - shownNs;
        os.resize(shownOs);
        ns.resize(shownNs);
        addAll(os, ns);
    };

    switch(central.type) {
    case NodeType::MIND:
        for(NodeType t:{
            NodeType::SHELVES, NodeType::OUTLINES, NodeType::NOTES, NodeType::TAGS,
            NodeType::CLASSES})
        {
            add(getNode(t), CHILD);
        }
        break;
    case NodeType::SHELVES:
        add(getNode(NodeType::MIND), PARENT);
        for(NotebookTree* s:mind->getNotebookTrees()) add(getNode(s), CHILD);
        break;
    case NodeType::SHELF:
        add(getNode(NodeType::SHELVES), PARENT);
        if(NotebookTree* shelf = findShelf(central.id)) {
            addRecent(getShelved(shelf), {});
        }
        break;
    case NodeType::OUTLINES:
        add(getNode(NodeType::MIND), PARENT);
        addRecent(mind->getOutlines(), {});
        break;
    case NodeType::NOTES: {
        add(getNode(NodeType::MIND), PARENT);
        vector<Note*> notes{};
        addRecent({}, mind->getAllNotes(notes));
        break;
    }
    case NodeType::TAGS: {
        add(getNode(NodeType::MIND), PARENT);
        map<const Tag*,int> cardinality{};
        mind->getTagsCardinality(cardinality);
        vector<const Tag*> tags = mind->getTags().values();
        sort(tags.begin(), tags.end(), [&cardinality](const Tag* a, const Tag* b) {
            const int as = cardinality[a], bs = cardinality[b];
            return as != bs ? as > bs : a->getName() < b->getName();
        });
        for(const Tag* t:tags) {
            KnowledgeGraphNode node = getNode(t);
            node.cardinality = static_cast<size_t>(cardinality[t]);
            add(node, CHILD);
        }
        break;
    }
    case NodeType::CLASSES:
        add(getNode(NodeType::MIND), PARENT);
        for(const ClassNode& c:semantics().getClassTree()) {
            if(!c.depth) add(getNode(CaveId::classId(c.name)), CHILD);
        }
        break;
    case NodeType::TAG: {
        add(getNode(NodeType::TAGS), PARENT);
        const Tag* tag = mind->getTags().get(central.name);
        if(!tag) break;
        const vector<const Tag*> tags{tag};
        vector<Outline*> outlines{};
        mind->findOutlinesByTags(tags, outlines);
        vector<Note*> notes{};
        mind->findNotesByTags(tags, notes);
        addRecent(outlines, notes);
        break;
    }
    case NodeType::OUTLINE: {
        add(getNode(NodeType::OUTLINES), PARENT);
        for(NotebookTree* s:mind->getNotebookTrees()) {
            const vector<Outline*> shelved = getShelved(s);
            if(find(shelved.begin(), shelved.end(), central.target.outline)
               != shelved.end())
            {
                add(getNode(s), PARENT);
            }
        }
        vector<Note*> children{};
        central.target.outline->getDirectNoteChildren(children);
        addAll({}, children);
        addTags(*central.target.outline->getTags());
        break;
    }
    case NodeType::NOTE: {
        add(getNode(SemanticTarget::of(central.target.outline)), PARENT);
        add(getNode(NodeType::NOTES), PARENT);
        vector<Note*> children{};
        central.target.outline->getDirectNoteChildren(central.target.note, children);
        addAll({}, children);
        addTags(*central.target.note->getTags());
        break;
    }
    case NodeType::CLASS: {
        if(semantics().getParentClasses(central.id).empty()) {
            add(getNode(NodeType::CLASSES), PARENT);
        }
        const SemanticTarget definition = getDefinition(central);
        if(definition.isValid()) add(getNode(definition), PARENT);
        break;
    }
    default:
        break;
    }
    return members;
}

SemanticTarget KnowledgeGraph::getDefinition(const KnowledgeGraphNode& node) const
{
    const ClassTerm* clazz = node.type == NodeType::CLASS
        ? semantics().getVocabulary().getClass(node.id) : nullptr;
    return clazz ? SemanticTarget::of(const_cast<Note*>(clazz->definition))
                 : SemanticTarget{};
}

vector<KnowledgeGraph::Connection> KnowledgeGraph::getConnections(
    const KnowledgeGraphNode& node) const
{
    vector<Connection> connections{};
    if(node.target.isValid()) {
        addClaims(node.target, connections);
    } else if(isThing(node)) {
        addFacts(node.id, connections);
    }
    return connections;
}

void KnowledgeGraph::addClaims(
    const SemanticTarget& target, vector<Connection>& connections) const
{
    const string id = semantics().getClaimId(target);
    const bool definesClass = CaveId::isClassId(id);
    if(definesClass) connections.push_back(Connection{getNode(id), CHILD});

    const SemanticDiagram diagram =
        SemanticDiagram::of(semantics(), target, true, true);
    for(const SemanticRow& row:diagram.classes) {
        if(row.inherited || SemanticVocabulary::isSystemName(row.claim.value)) continue;
        connections.push_back(
            Connection{
                getNode(CaveId::classId(row.claim.value)),
                {EdgeKind::TAXONOMY, CAVE_VERB_IS, false}});
    }
    SemanticTarget parent{};
    for(const SemanticDiagram::Relationship& r:diagram.relationships) {
        // the parent N is closer than the O
        if(r.verb == "CHILD-OF" || (r.verb == "IN" && !parent.isValid())) {
            parent = r.things.front().target;
        }
        // super class is a relationship of the class, not of its definition
        if(isIgnored(r.verb) || (definesClass && r.verb == Semantics::VERB_EXTENDS)) {
            continue;
        }
        for(const SemanticRow& row:r.things) {
            if(row.inherited) continue;
            connections.push_back(
                Connection{
                    getNode(CaveId::objectId(r.verb, row.claim.value)),
                    {kindOf(r.verb), r.verb, r.incoming}});
        }
    }
    if(parent.isValid()) connections.push_back(Connection{getNode(parent), PARENT});
}

void KnowledgeGraph::addFacts(
    const string& id, vector<Connection>& connections) const
{
    for(const SemanticFact& f:semantics().getFactsAbout(id)) {
        if(!f.key.empty() || isIgnored(f.verb)) continue;
        const bool reversed = f.subject != id;
        string other = reversed ? f.subject : f.value;
        if(f.verb == Semantics::VERB_EXTENDS) {
            // claimed by the definition N and by the class itself
            const SemanticTarget definition = semantics().resolve(other);
            if(definition.isValid()) other = semantics().getClaimId(definition);
        }
        connections.push_back(
            Connection{getNode(other), {kindOf(f.verb), f.verb, reversed}});
    }
}

} // m8r namespace
