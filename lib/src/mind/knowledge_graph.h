/*
 knowledge_graph.h     MindForger thinking notebook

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
#ifndef M8R_KNOWLEDGE_GRAPH_H
#define M8R_KNOWLEDGE_GRAPH_H

#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../model/notebook_tree.h"
#include "semantics/semantic_diagram.h"

namespace m8r {

class Mind;

enum class KnowledgeGraphNodeType {
    MIND,
    SHELVES,
    SHELF,
    OUTLINES,
    OUTLINE,
    NOTES,
    NOTE,
    TAGS,
    TAG,
    CLASSES,
    CLASS,
    // thing which is known from claims only e.g. person/alice
    ENTITY,
    // things connected by the same type of relationship, collapsed to one node
    GROUP,
    // number of things which are not shown, because there is no place for them
    MORE
};

/**
 * @brief Node of the knowledge graph.
 */
struct KnowledgeGraphNode
{
    KnowledgeGraphNodeType type{KnowledgeGraphNodeType::MIND};
    // CAVE ID (class, entity), name of the tag, key of the shelf or of the group
    std::string id;
    std::string name;
    // name of the O if the name of the N is not enough to recognize it, otherwise empty
    std::string notebook;
    unsigned long color{0};
    // things below the node, things in the group or things left out
    size_t cardinality{0};
    // O or N, otherwise invalid
    SemanticTarget target;
    // type of things in the group
    KnowledgeGraphNodeType memberType{KnowledgeGraphNodeType::MIND};
    // is there a way to see what was left out? MORE only
    bool isReachable{true};

    /**
     * @brief Identity of the node among all nodes of the knowledge graph.
     */
    std::string getKey() const;
    /**
     * @brief Node which lists things of one type: MIND, notebooks, notes, ...
     */
    bool isCore() const;
};

/**
 * @brief Why are two things connected - from the weakest to the strongest.
 */
enum class KnowledgeGraphEdgeKind {
    // O > N > child N, tags
    STRUCTURE,
    // IS, EXTENDS
    TAXONOMY,
    LINK,
    RELATIONSHIP
};

/**
 * @brief Single statement shown by an edge.
 */
struct KnowledgeGraphStatement
{
    KnowledgeGraphEdgeKind kind;
    // empty for structure
    std::string verb;
    // the subject is at the end of the edge
    bool reversed;

    bool operator==(const KnowledgeGraphStatement& o) const
    { return kind == o.kind && verb == o.verb && reversed == o.reversed; }
};

/**
 * @brief The only line between two things - it has all what connects them.
 */
struct KnowledgeGraphEdge
{
    // indices of nodes of the subgraph
    size_t from;
    size_t to;
    std::vector<KnowledgeGraphStatement> statements;

    /**
     * @brief The strongest kind of statements - it gives the edge its look.
     */
    KnowledgeGraphEdgeKind getKind() const;
    /**
     * @brief Statements of the strongest kind.
     */
    std::vector<KnowledgeGraphStatement> getMainStatements() const;
    bool pointsToEnd() const;
    bool pointsToStart() const;
};

/**
 * @brief What to show around the central node.
 */
struct KnowledgeGraphOptions
{
    static constexpr size_t DEFAULT_MAX_NODES = 150;

    bool relationships{true};
    bool links{true};
    bool structure{true};
    bool tags{true};
    // show also things connected to neighbors
    bool twoSteps{false};
    size_t maxNodes{DEFAULT_MAX_NODES};
    // things connected to the central node which were shown by previous batches
    size_t skipped{0};
    // keys of groups to be shown as things
    std::set<std::string> expandedGroups;
    // node which is shown even if it is connected only indirectly (N deep in the O),
    // nullptr if there is none
    std::shared_ptr<const KnowledgeGraphNode> kept{};
};

/**
 * @brief Central node, its neighborhood and edges among all of them.
 */
struct KnowledgeSubGraph
{
    // the central node is the first one
    std::vector<KnowledgeGraphNode> nodes;
    std::vector<KnowledgeGraphEdge> edges;
    // KnowledgeGraphOptions::skipped of the next batch, 0 to start from the first one
    size_t next{0};

    /**
     * @brief Node w/ the key, nullptr if there is none.
     */
    const KnowledgeGraphNode* find(const std::string& key) const;
    const KnowledgeGraphEdge* findEdge(size_t a, size_t b) const;
};

/**
 * @brief Knowledge graph: structure of Notebooks, tags, links and semantic memory.
 *
 * Only facts are in the graph: neither suggestions nor negations.
 */
class KnowledgeGraph
{
public:
    // more things connected by the same type of relationship are collapsed to a group
    static constexpr size_t MAX_THINGS = SemanticDiagram::MAX_THINGS;
    // ... and more child Ns or tags
    static constexpr size_t MAX_CHILDREN = 20;

    static constexpr unsigned long COLOR_MIND = 0x008C00;
    static constexpr unsigned long COLOR_CORE = 0x000000;
    static constexpr unsigned long COLOR_SHELF = 0x004444;
    static constexpr unsigned long COLOR_OUTLINE = 0x440000;
    static constexpr unsigned long COLOR_NOTE = 0x000044;
    static constexpr unsigned long COLOR_ENTITY = 0x444444;

private:
    Mind* mind;
    // name > number of Ns which have it, valid for the revision of semantic memory
    mutable std::unordered_map<std::string,size_t> nameCounts;
    mutable size_t nameCountsRevision;

    struct Connection
    {
        KnowledgeGraphNode node;
        // as seen from the node whose connection it is
        KnowledgeGraphStatement statement;
    };
    class Builder;

public:
    explicit KnowledgeGraph(Mind* mind) : mind{mind}, nameCountsRevision{0} {}
    KnowledgeGraph(const KnowledgeGraph&) = delete;
    KnowledgeGraph(const KnowledgeGraph&&) = delete;
    KnowledgeGraph& operator=(const KnowledgeGraph&) = delete;
    KnowledgeGraph& operator=(const KnowledgeGraph&&) = delete;
    ~KnowledgeGraph() = default;

    /**
     * @brief Node which lists things of one type: MIND, notebooks, notes, ...
     */
    KnowledgeGraphNode getNode(KnowledgeGraphNodeType type) const;
    KnowledgeGraphNode getNode(const SemanticTarget& target) const;
    KnowledgeGraphNode getNode(const Tag* tag) const;
    KnowledgeGraphNode getNode(NotebookTree* shelf) const;
    /**
     * @brief Node of the thing w/ CAVE ID: O, N, class or entity.
     */
    KnowledgeGraphNode getNode(const std::string& id) const;
    /**
     * @brief Shelf w/ the key, nullptr if there is none (anymore).
     */
    NotebookTree* findShelf(const std::string& key) const;
    /**
     * @brief Is the O or N still in the memory?
     */
    bool exists(const SemanticTarget& target) const;
    /**
     * @brief Can the node become the central one?
     */
    bool canBeCentral(const KnowledgeGraphNode& node) const;

    /**
     * @brief Does the node list so many things that the user rather finds one than goes
     * through all of them?
     */
    static bool isSearched(const KnowledgeGraphNode& node);

    /**
     * @brief N which defines the class, invalid if there is none.
     */
    SemanticTarget getDefinition(const KnowledgeGraphNode& node) const;

    KnowledgeSubGraph getRelatedNodes(
        const KnowledgeGraphNode& central, const KnowledgeGraphOptions& options) const;

private:
    Semantics& semantics() const;
    /**
     * @brief Os on the shelf.
     */
    std::vector<Outline*> getShelved(NotebookTree* shelf) const;
    /**
     * @brief Number of Ns in the repository which have the name.
     */
    size_t countNotes(const std::string& name) const;
    /**
     * @brief Everything what the thing is connected to by claims, links and its parent.
     */
    std::vector<Connection> getConnections(const KnowledgeGraphNode& node) const;
    /**
     * @brief Everything what is shown only if the node is the central one: items of the
     * list, children, tags, ...
     *
     * @param limit maximum number of Os and Ns: making nodes of all is slow
     * @param omitted number of Os and Ns over the limit
     */
    std::vector<Connection> getMembers(
        const KnowledgeGraphNode& central, size_t limit, size_t& omitted) const;
    void addClaims(
        const SemanticTarget& target, std::vector<Connection>& connections) const;
    void addFacts(
        const std::string& id, std::vector<Connection>& connections) const;
};

}
#endif // M8R_KNOWLEDGE_GRAPH_H
