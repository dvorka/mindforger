/*
 knowledge_graph_test.cpp     MindForger thinking notebook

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
#include <cmath>
#include <memory>
#include <set>
#include <string>

#include <gtest/gtest.h>

#include "../../../src/gear/file_utils.h"
#include "../../../src/install/installer.h"
#include "../../../src/mind/knowledge_graph.h"
#include "../../../src/mind/knowledge_graph_layout.h"
#include "../../../src/mind/mind.h"
#include "../../../src/repository_indexer.h"

using namespace std;
using namespace m8r;

namespace {

using NodeType = KnowledgeGraphNodeType;
using EdgeKind = KnowledgeGraphEdgeKind;

const string REPOSITORY_DIR{"/tmp/mf-unit-repository-knowledge-graph"};
const string ML_MD{REPOSITORY_DIR + "/memory/ml.md"};
const string MANY_MD{REPOSITORY_DIR + "/memory/many.md"};
constexpr int MANY{30};

/**
 * @brief Notes of ML: Scorers > RMSE (links to MAE), MAE; Regression.
 */
unique_ptr<Mind> learnRepository()
{
    removeDirectoryRecursively(REPOSITORY_DIR.c_str());
    Installer installer{};
    installer.createEmptyMindForgerRepository(REPOSITORY_DIR);
    stringToFile(
        ML_MD,
        "# Machine Learning <!-- Metadata: tags: science; -->\nText.\n"
        "## Scorers\nText.\n"
        "### RMSE <!-- Metadata: tags: science; -->\nSee [MAE](#mae).\n"
        "### MAE\nText.\n"
        "## Regression\nText.\n"
        "## Gifts\n* [ ] Lego set\n");
    string many{"# Many\nText.\n"};
    for(int i=0; i<MANY; i++) many += "## N" + std::to_string(i) + "\nText.\n";
    stringToFile(MANY_MD, many);

    MarkdownRepositoryConfigurationRepresentation representation{};
    Configuration& config = Configuration::getInstance();
    config.clear();
    config.setConfigFilePath("/tmp/cfg-knowledge-graph-test.md");
    config.setActiveRepository(
        config.addRepository(RepositoryIndexer::getRepositoryForPath(REPOSITORY_DIR)),
        representation);
    unique_ptr<Mind> mind{new Mind{config}};
    mind->learn();
    mind->think().get();
    return mind;
}

SemanticTarget outline(Mind& mind, const string& key)
{
    return SemanticTarget::of(mind.remind().getOutline(key));
}

SemanticTarget note(Mind& mind, const string& name, const string& key = ML_MD)
{
    return SemanticTarget::of(mind.remind().getOutline(key)->getNoteByName(name));
}

void claim(
    Mind& mind, const SemanticTarget& target, const vector<CaveClaim>& claims)
{
    for(Outline* o:mind.remind().getSemantics().commit(target, claims)) {
        mind.remind().remember(o);
    }
    mind.remind().remember(target.outline);
}

CaveClaim relationship(Mind& mind, const string& verb, const SemanticTarget& object)
{
    return CaveClaim::relationship(verb, mind.remind().getSemantics().getId(object));
}

KnowledgeSubGraph graphOf(
    Mind& mind,
    const SemanticTarget& target,
    const KnowledgeGraphOptions& options = KnowledgeGraphOptions{})
{
    const KnowledgeGraph& graph = *mind.getKnowledgeGraph();
    return graph.getRelatedNodes(graph.getNode(target), options);
}

size_t indexOf(const KnowledgeSubGraph& graph, const string& name)
{
    for(size_t i=0; i<graph.nodes.size(); i++) {
        if(graph.nodes[i].name == name) return i;
    }
    return graph.nodes.size();
}

bool hasNode(const KnowledgeSubGraph& graph, const string& name)
{
    return indexOf(graph, name) < graph.nodes.size();
}

const KnowledgeGraphEdge* edgeOf(
    const KnowledgeSubGraph& graph, const string& a, const string& b)
{
    return graph.findEdge(indexOf(graph, a), indexOf(graph, b));
}

/**
 * @brief Does the edge go from the node to the other one?
 */
bool isFrom(
    const KnowledgeSubGraph& graph, const KnowledgeGraphEdge& edge, const string& name)
{
    return graph.nodes[edge.from].name == name
        ? edge.pointsToEnd() && !edge.pointsToStart()
        : edge.pointsToStart() && !edge.pointsToEnd();
}

const KnowledgeGraphNode* nodeOf(const KnowledgeSubGraph& graph, NodeType type)
{
    for(const KnowledgeGraphNode& n:graph.nodes) if(n.type == type) return &n;
    return nullptr;
}

/**
 * @brief Node w/ leaves connected by relationships in turn from and to it.
 */
KnowledgeSubGraph star(size_t leaves, EdgeKind kind = EdgeKind::RELATIONSHIP)
{
    KnowledgeSubGraph graph{};
    for(size_t i=0; i<=leaves; i++) {
        KnowledgeGraphNode node{};
        node.type = NodeType::ENTITY;
        node.id = node.name = "n" + std::to_string(i);
        graph.nodes.push_back(node);
        if(i) graph.edges.push_back(KnowledgeGraphEdge{0, i, {{kind, "", i%2 == 0}}});
    }
    return graph;
}

KnowledgeGraphLayout layoutOf(const KnowledgeSubGraph& graph)
{
    return KnowledgeGraphLayout{
        graph,
        vector<KnowledgeGraphLayout::Size>(graph.nodes.size(), {120, 24}),
        vector<double>(graph.edges.size(), 0)};
}

int settle(KnowledgeGraphLayout& layout)
{
    int steps{0};
    while(layout.step()) steps++;
    return steps;
}

bool hasOverlaps(const KnowledgeGraphLayout& layout, size_t nodes)
{
    for(size_t i=0; i<nodes; i++) {
        for(size_t j=i+1; j<nodes; j++) {
            const auto a = layout.getPosition(i), b = layout.getPosition(j);
            if(abs(a.x - b.x) < 120 && abs(a.y - b.y) < 24) return true;
        }
    }
    return false;
}

} // anonymous namespace

TEST(KnowledgeGraphTestCase, Structure)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();

    // WHEN
    KnowledgeSubGraph root = graph.getRelatedNodes(graph.getNode(NodeType::MIND), {});
    KnowledgeSubGraph ml = graphOf(*mind, outline(*mind, ML_MD));
    KnowledgeSubGraph rmse = graphOf(*mind, note(*mind, "RMSE"));

    // THEN
    EXPECT_EQ(6u, root.nodes.size());
    EXPECT_EQ(5u, root.edges.size());
    for(const char* name:{"notebooks", "Scorers", "Regression", "Gifts", "science"}) {
        EXPECT_TRUE(hasNode(ml, name)) << name;
    }
    EXPECT_FALSE(hasNode(ml, "RMSE"));
    EXPECT_EQ(2u, ml.nodes[indexOf(ml, "Scorers")].cardinality);
    EXPECT_EQ(0u, ml.nodes[indexOf(ml, "Regression")].cardinality);
    // nested N has both its parent N and O, and O is connected to the parent
    for(const char* name:{"Scorers", "Machine Learning", "notes", "science"}) {
        ASSERT_NE(nullptr, edgeOf(rmse, "RMSE", name)) << name;
    }
    EXPECT_TRUE(isFrom(rmse, *edgeOf(rmse, "RMSE", "Scorers"), "Scorers"));
    ASSERT_NE(nullptr, edgeOf(rmse, "Machine Learning", "Scorers"));
}

TEST(KnowledgeGraphTestCase, Shelves)
{
    // GIVEN a shelf w/ one of two Os, and a shelf whose file is missing
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    RepositoryConfiguration& config =
        Configuration::getInstance().getRepositoryConfiguration();
    const string mindDir{REPOSITORY_DIR + "/mind/"};
    NotebookTree* science = new NotebookTree{"Science", mindDir + "science.md"};
    NotebookTree* lost = new NotebookTree{"Lost", mindDir + "lost.md"};
    config.addNotebookTree(science);
    config.addNotebookTree(lost);
    Outline* tree = mind->notebookTreeNew(science->getKey(), science->getName());
    mind->notebookTreeAddOutline(tree, outline(*mind, ML_MD).outline);
    mind->notebookTreeRemember(tree);

    // WHEN
    KnowledgeSubGraph root = graph.getRelatedNodes(graph.getNode(NodeType::MIND), {});
    KnowledgeSubGraph shelves =
        graph.getRelatedNodes(graph.getNode(NodeType::SHELVES), {});
    KnowledgeSubGraph shelf = graph.getRelatedNodes(graph.getNode(science), {});
    KnowledgeSubGraph empty = graph.getRelatedNodes(graph.getNode(lost), {});
    KnowledgeSubGraph shelved = graphOf(*mind, outline(*mind, ML_MD));
    KnowledgeSubGraph other = graphOf(*mind, outline(*mind, MANY_MD));

    // THEN Mind > shelves > shelf > O and back
    ASSERT_TRUE(edgeOf(root, "KNOWLEDGE", "shelves"));
    EXPECT_EQ(2u, root.nodes[indexOf(root, "shelves")].cardinality);
    EXPECT_TRUE(edgeOf(shelves, "shelves", "KNOWLEDGE"));
    ASSERT_TRUE(edgeOf(shelves, "shelves", "Science"));
    EXPECT_EQ(1u, shelves.nodes[indexOf(shelves, "Science")].cardinality);
    EXPECT_TRUE(edgeOf(shelf, "Science", "shelves"));
    EXPECT_TRUE(edgeOf(shelf, "Science", "Machine Learning"));
    EXPECT_FALSE(hasNode(shelf, "Many"));
    ASSERT_TRUE(edgeOf(shelved, "Machine Learning", "Science"));
    EXPECT_TRUE(
        isFrom(shelved, *edgeOf(shelved, "Machine Learning", "Science"), "Science"));
    EXPECT_FALSE(hasNode(other, "Science"));
    // the graph does not write anything
    EXPECT_EQ(2u, empty.nodes.size());
    EXPECT_FALSE(isFile(lost->getKey().c_str()));

    // WHEN the shelf is deleted
    const KnowledgeGraphNode deleted = graph.getNode(science);
    EXPECT_TRUE(graph.canBeCentral(deleted));
    config.removeNotebookTree(science);

    // THEN it can't be visited
    EXPECT_FALSE(graph.canBeCentral(deleted));
    EXPECT_EQ(2u, graph.getRelatedNodes(deleted, {}).nodes.size());
}

TEST(KnowledgeGraphTestCase, RelationshipsAndLinks)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget rmse = note(*mind, "RMSE"), mae = note(*mind, "MAE");
    const SemanticTarget regression = note(*mind, "Regression");
    CaveClaim suggested = CaveClaim::relationship("LIKE", "metric/suggested");
    suggested.tags.push_back(CAVE_TAG_SUGGESTED);
    CaveClaim negated = CaveClaim::relationship("LIKE", "metric/negated");
    negated.negated = true;
    claim(*mind, rmse, {
        relationship(*mind, "USES", regression),
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("price", "10 CZK"),
        suggested,
        negated});
    claim(*mind, mae, {relationship(*mind, "NEEDS", regression)});

    // WHEN
    KnowledgeSubGraph graph = graphOf(*mind, rmse);

    // THEN type and direction are known
    const KnowledgeGraphEdge* uses = edgeOf(graph, "RMSE", "Regression");
    ASSERT_NE(nullptr, uses);
    EXPECT_EQ(EdgeKind::RELATIONSHIP, uses->getKind());
    EXPECT_EQ("USES", uses->getMainStatements()[0].verb);
    EXPECT_TRUE(isFrom(graph, *uses, "RMSE"));
    const KnowledgeGraphEdge* link = edgeOf(graph, "RMSE", "MAE");
    ASSERT_NE(nullptr, link);
    EXPECT_EQ(EdgeKind::LINK, link->getKind());
    EXPECT_TRUE(isFrom(graph, *link, "RMSE"));
    ASSERT_NE(nullptr, edgeOf(graph, "RMSE", "metric"));
    EXPECT_EQ(EdgeKind::TAXONOMY, edgeOf(graph, "RMSE", "metric")->getKind());
    // edge among neighbors
    const KnowledgeGraphEdge* needs = edgeOf(graph, "MAE", "Regression");
    ASSERT_NE(nullptr, needs);
    EXPECT_EQ("NEEDS", needs->getMainStatements()[0].verb);
    EXPECT_TRUE(isFrom(graph, *needs, "MAE"));
    // facts only
    EXPECT_FALSE(hasNode(graph, "metric/suggested"));
    EXPECT_FALSE(hasNode(graph, "metric/negated"));

    // WHEN it is seen from the other side THEN it is as it was claimed
    graph = graphOf(*mind, regression);
    uses = edgeOf(graph, "RMSE", "Regression");
    ASSERT_NE(nullptr, uses);
    EXPECT_EQ("USES", uses->getMainStatements()[0].verb);
    EXPECT_TRUE(isFrom(graph, *uses, "RMSE"));
}

TEST(KnowledgeGraphTestCase, OneEdgePerPair)
{
    // GIVEN a link and two relationships between the same Notes
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget rmse = note(*mind, "RMSE"), mae = note(*mind, "MAE");
    claim(*mind, rmse, {relationship(*mind, "USES", mae)});
    claim(*mind, mae, {relationship(*mind, "NEEDS", rmse)});

    // WHEN
    KnowledgeSubGraph graph = graphOf(*mind, rmse);

    // THEN relationships win, the link is known too
    size_t edges{0};
    const size_t a = indexOf(graph, "RMSE"), b = indexOf(graph, "MAE");
    for(const KnowledgeGraphEdge& e:graph.edges) {
        if(min(e.from, e.to) == min(a, b) && max(e.from, e.to) == max(a, b)) edges++;
    }
    EXPECT_EQ(1u, edges);
    const KnowledgeGraphEdge* edge = graph.findEdge(a, b);
    EXPECT_EQ(2u, edge->getMainStatements().size());
    EXPECT_EQ(3u, edge->statements.size());
    EXPECT_TRUE(edge->pointsToEnd());
    EXPECT_TRUE(edge->pointsToStart());
}

TEST(KnowledgeGraphTestCase, EntityAndClassAreCentral)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    claim(*mind, note(*mind, "RMSE"), {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("OWNED-BY", "person/alice")});
    claim(*mind, note(*mind, "MAE"), {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("OWNED-BY", "person/alice")});

    // WHEN
    KnowledgeSubGraph alice = graph.getRelatedNodes(graph.getNode("person/alice"), {});
    KnowledgeSubGraph metric = graph.getRelatedNodes(graph.getNode("cls/metric"), {});
    KnowledgeSubGraph classes =
        graph.getRelatedNodes(graph.getNode(NodeType::CLASSES), {});

    // THEN
    EXPECT_EQ(NodeType::ENTITY, alice.nodes[0].type);
    for(const char* name:{"RMSE", "MAE"}) {
        ASSERT_NE(nullptr, edgeOf(alice, "person/alice", name)) << name;
        EXPECT_TRUE(isFrom(alice, *edgeOf(alice, "person/alice", name), name));
        EXPECT_TRUE(metric.findEdge(0, indexOf(metric, name))) << name;
    }
    EXPECT_EQ(NodeType::CLASS, metric.nodes[0].type);
    EXPECT_TRUE(hasNode(metric, "classes"));
    EXPECT_TRUE(graph.getDefinition(metric.nodes[0]).isValid());
    EXPECT_TRUE(hasNode(classes, "metric"));
    EXPECT_TRUE(hasNode(classes, "KNOWLEDGE"));
}

TEST(KnowledgeGraphTestCase, RelationshipsOfEntitiesAreShownFromBothSides)
{
    // GIVEN the entity which claims something about the N
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const SemanticTarget rmse = note(*mind, "RMSE");
    claim(*mind, rmse, {CaveClaim::relationship("IS", "metric")});
    SemanticFrame frame{};
    frame.subject = "person/alice";
    frame.claims.push_back(relationship(*mind, "USES", rmse));
    rmse.outline->getForeignSemantics().push_back(frame);
    mind->remind().getSemantics().invalidate();

    // WHEN
    KnowledgeSubGraph alice = graph.getRelatedNodes(graph.getNode("person/alice"), {});
    KnowledgeSubGraph related = graphOf(*mind, rmse);

    // THEN
    for(const KnowledgeSubGraph& g:{alice, related}) {
        const KnowledgeGraphEdge* edge = edgeOf(g, "person/alice", "RMSE");
        ASSERT_NE(nullptr, edge);
        EXPECT_TRUE(isFrom(g, *edge, "person/alice"));
        EXPECT_EQ(1u, edge->getMainStatements().size());
    }
}

TEST(KnowledgeGraphTestCase, ListItems)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    claim(*mind, outline(*mind, ML_MD), {
        CaveClaim::attribute("extract", "list-items"),
        CaveClaim::attribute("item-class", "gift")});

    // WHEN
    KnowledgeSubGraph gifts = graphOf(*mind, note(*mind, "Gifts"));
    KnowledgeSubGraph lego = graph.getRelatedNodes(graph.getNode("gift/lego-set"), {});

    // THEN
    EXPECT_TRUE(hasNode(gifts, "Lego set"));
    ASSERT_NE(nullptr, edgeOf(lego, "Lego set", "Gifts"));
    EXPECT_TRUE(isFrom(lego, *edgeOf(lego, "Lego set", "Gifts"), "Gifts"));
    EXPECT_TRUE(hasNode(lego, "gift"));
}

TEST(KnowledgeGraphTestCase, Groups)
{
    // GIVEN more children and things related by the same type than can be shown
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget rmse = note(*mind, "RMSE");
    vector<CaveClaim> claims{relationship(*mind, "NEEDS", note(*mind, "MAE"))};
    const size_t USED = KnowledgeGraph::MAX_THINGS + 2;
    for(size_t i=0; i<USED; i++) {
        claims.push_back(
            relationship(*mind, "USES", note(*mind, "N" + std::to_string(i), MANY_MD)));
    }
    claim(*mind, rmse, claims);

    // WHEN
    KnowledgeSubGraph many = graphOf(*mind, outline(*mind, MANY_MD));
    KnowledgeSubGraph related = graphOf(*mind, rmse);

    // THEN they are one node, others are not affected
    const KnowledgeGraphNode* children = nodeOf(many, NodeType::GROUP);
    ASSERT_NE(nullptr, children);
    EXPECT_EQ(static_cast<size_t>(MANY), children->cardinality);
    EXPECT_EQ(NodeType::NOTE, children->memberType);
    const KnowledgeGraphNode* group = nodeOf(related, NodeType::GROUP);
    ASSERT_NE(nullptr, group);
    EXPECT_EQ(USED, group->cardinality);
    EXPECT_TRUE(hasNode(related, "MAE"));
    EXPECT_FALSE(hasNode(related, "N0"));

    // WHEN the group is expanded
    KnowledgeGraphOptions options{};
    options.expandedGroups.insert(group->id);
    related = graphOf(*mind, rmse, options);

    // THEN
    EXPECT_EQ(nullptr, nodeOf(related, NodeType::GROUP));
    EXPECT_TRUE(hasNode(related, "N0"));

    // WHEN one of them was the central node THEN it is not hidden in the group
    const KnowledgeGraphNode kept =
        mind->getKnowledgeGraph()->getNode(note(*mind, "N0", MANY_MD));
    options = KnowledgeGraphOptions{};
    options.kept = make_shared<KnowledgeGraphNode>(kept);
    related = graphOf(*mind, rmse, options);
    EXPECT_TRUE(edgeOf(related, "RMSE", "N0"));
    EXPECT_FALSE(hasNode(related, "N1"));
}

TEST(KnowledgeGraphTestCase, LimitKeepsWayBack)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    KnowledgeGraphOptions options{};
    options.maxNodes = 10;

    // WHEN
    const KnowledgeGraphNode notes = graph.getNode(NodeType::NOTES);
    KnowledgeSubGraph limited = graph.getRelatedNodes(notes, options);

    // THEN
    EXPECT_EQ(10u, limited.nodes.size());
    EXPECT_TRUE(edgeOf(limited, "notes", "KNOWLEDGE"));
    const KnowledgeGraphNode* more = nodeOf(limited, NodeType::MORE);
    ASSERT_NE(nullptr, more);
    EXPECT_EQ(notes.cardinality - 7, more->cardinality);
    EXPECT_FALSE(graph.canBeCentral(*more));
}

TEST(KnowledgeGraphTestCase, KeptNodeIsConnected)
{
    // GIVEN N0 > N1 > N2, the user comes from N2
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const u_int16_t depth = note(*mind, "N0", MANY_MD).note->getDepth();
    note(*mind, "N1", MANY_MD).note->setDepth(depth + 1);
    const SemanticTarget deep = note(*mind, "N2", MANY_MD);
    deep.note->setDepth(depth + 2);
    mind->remind().getSemantics().invalidate();
    const KnowledgeGraphNode kept = graph.getNode(deep);
    KnowledgeGraphOptions options{};
    options.kept = make_shared<KnowledgeGraphNode>(kept);

    // WHEN
    KnowledgeSubGraph notebook = graphOf(*mind, outline(*mind, MANY_MD), options);
    KnowledgeSubGraph root =
        graph.getRelatedNodes(graph.getNode(NodeType::MIND), options);
    KnowledgeSubGraph unrelated = graphOf(*mind, outline(*mind, ML_MD), options);

    // THEN it is connected to its O even if its parent N is not shown
    EXPECT_FALSE(hasNode(notebook, "N1"));
    ASSERT_NE(nullptr, edgeOf(notebook, "Many", "N2"));
    EXPECT_TRUE(isFrom(notebook, *edgeOf(notebook, "Many", "N2"), "Many"));
    EXPECT_NE(nullptr, edgeOf(root, "notes", "N2"));
    // and there are no nodes w/o a line
    EXPECT_FALSE(hasNode(unrelated, "N2"));
    options.structure = false;
    EXPECT_FALSE(hasNode(graphOf(*mind, outline(*mind, MANY_MD), options), "N2"));
}

TEST(KnowledgeGraphTestCase, KeptNodeFitsToTheLimit)
{
    // GIVEN N0 > N1 > N2, the user comes from N2 to its O w/ too many Ns
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const u_int16_t depth = note(*mind, "N0", MANY_MD).note->getDepth();
    note(*mind, "N1", MANY_MD).note->setDepth(depth + 1);
    const SemanticTarget deep = note(*mind, "N2", MANY_MD);
    deep.note->setDepth(depth + 2);
    mind->remind().getSemantics().invalidate();
    const SemanticTarget many = outline(*mind, MANY_MD);
    KnowledgeGraphOptions options{};
    options.kept = make_shared<KnowledgeGraphNode>(graph.getNode(deep));
    const KnowledgeSubGraph grouped = graphOf(*mind, many, options);
    ASSERT_NE(nullptr, nodeOf(grouped, NodeType::GROUP));
    options.expandedGroups.insert(nodeOf(grouped, NodeType::GROUP)->id);

    // WHEN
    options.maxNodes = 10;
    const KnowledgeSubGraph limited = graphOf(*mind, many, options);
    options.maxNodes = 2;
    const KnowledgeSubGraph smallest = graphOf(*mind, many, options);

    // THEN
    EXPECT_EQ(10u, limited.nodes.size());
    EXPECT_TRUE(edgeOf(limited, "Many", "N2"));
    EXPECT_TRUE(nodeOf(limited, NodeType::MORE));
    EXPECT_EQ(2u, smallest.nodes.size());
}

TEST(KnowledgeGraphTestCase, ListsStartWithTheMostRelevant)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const SemanticTarget recent = note(*mind, "N17", MANY_MD);
    for(Outline* o:mind->getOutlines()) {
        o->setRead(1);
        for(Note* n:o->getNotes()) n->setRead(1);
    }
    recent.note->setRead(2);
    mind->remind().getOutline(ML_MD)->setRead(2);
    KnowledgeGraphOptions options{};
    options.maxNodes = 4;

    // WHEN
    auto list = [&](NodeType type) {
        return graph.getRelatedNodes(graph.getNode(type), options);
    };
    KnowledgeSubGraph notes = list(NodeType::NOTES);
    KnowledgeSubGraph outlines = list(NodeType::OUTLINES);

    // THEN what was read recently is the first one
    EXPECT_EQ("KNOWLEDGE", notes.nodes[1].name);
    EXPECT_EQ("N17", notes.nodes[2].name);
    EXPECT_EQ("Machine Learning", outlines.nodes[2].name);
    // and there is nothing among items of the list
    options.maxNodes = KnowledgeGraphOptions::DEFAULT_MAX_NODES;
    notes = list(NodeType::NOTES);
    EXPECT_TRUE(hasNode(notes, "RMSE"));
    EXPECT_EQ(nullptr, edgeOf(notes, "RMSE", "MAE"));
    EXPECT_EQ(notes.nodes.size() - 1, notes.edges.size());
}

TEST(KnowledgeGraphTestCase, NotesWithTheSameNameHaveNotebook)
{
    // GIVEN Ns w/ the same name in two Os
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const SemanticTarget rmse = note(*mind, "RMSE");
    const SemanticTarget other = note(*mind, "N17", MANY_MD);
    other.note->setName("RMSE");
    const Tag* tag = mind->getOntology().findOrCreateTag("metric");
    rmse.note->addTag(tag);
    auto notebookOf = [&graph](const KnowledgeSubGraph& g, const SemanticTarget& t) {
        const KnowledgeGraphNode* n = g.find(graph.getNode(t).getKey());
        return n ? n->notebook : "NOT FOUND";
    };

    // WHEN
    KnowledgeSubGraph notes = graph.getRelatedNodes(graph.getNode(NodeType::NOTES), {});
    KnowledgeSubGraph tagged = graph.getRelatedNodes(graph.getNode(tag), {});

    // THEN only these Ns have the O, even if the other one is not shown
    EXPECT_EQ("Machine Learning", notebookOf(notes, rmse));
    EXPECT_EQ("Many", notebookOf(notes, other));
    EXPECT_EQ("", notebookOf(notes, note(*mind, "MAE")));
    EXPECT_EQ("Machine Learning", notebookOf(tagged, rmse));

    // WHEN the N from the list is central THEN its O is next to it
    KnowledgeSubGraph central =
        graph.getRelatedNodes(*notes.find(graph.getNode(rmse).getKey()), {});
    for(const KnowledgeGraphNode& n:central.nodes) EXPECT_EQ("", n.notebook);
}

TEST(KnowledgeGraphTestCase, Batches)
{
    // GIVEN N w/ more children than there is place for
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget many = outline(*mind, MANY_MD);
    const string group = nodeOf(graphOf(*mind, many), NodeType::GROUP)->id;
    KnowledgeGraphOptions options{};
    options.expandedGroups.insert(group);
    options.maxNodes = 12;

    // WHEN all batches are shown
    set<string> shown{};
    int batches{0};
    do {
        KnowledgeSubGraph graph = graphOf(*mind, many, options);

        // THEN every one has the way back and says how much is not shown
        EXPECT_LE(graph.nodes.size(), 12u);
        EXPECT_TRUE(hasNode(graph, "notebooks"));
        size_t notes{0};
        for(const KnowledgeGraphNode& n:graph.nodes) {
            if(n.type != NodeType::NOTE) continue;
            notes++;
            EXPECT_TRUE(shown.insert(n.name).second) << n.name;
        }
        ASSERT_NE(nullptr, nodeOf(graph, NodeType::MORE));
        EXPECT_EQ(MANY - notes, nodeOf(graph, NodeType::MORE)->cardinality);
        options.skipped = graph.next;
    } while(options.skipped && ++batches < MANY);

    // THEN nothing is missing and the first one follows
    EXPECT_EQ(static_cast<size_t>(MANY), shown.size());
    EXPECT_EQ(0u, options.skipped);
}

TEST(KnowledgeGraphTestCase, FiltersAndTwoSteps)
{
    // GIVEN RMSE > MAE > alice
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget rmse = note(*mind, "RMSE"), mae = note(*mind, "MAE");
    claim(*mind, rmse, {relationship(*mind, "USES", note(*mind, "Regression"))});
    claim(*mind, mae, {CaveClaim::relationship("OWNED-BY", "person/alice")});

    // WHEN / THEN
    KnowledgeGraphOptions options{};
    options.structure = options.tags = options.links = false;
    KnowledgeSubGraph graph = graphOf(*mind, rmse, options);
    EXPECT_EQ(2u, graph.nodes.size());
    EXPECT_TRUE(hasNode(graph, "Regression"));

    options = KnowledgeGraphOptions{};
    options.relationships = false;
    graph = graphOf(*mind, rmse, options);
    EXPECT_FALSE(hasNode(graph, "Regression"));
    EXPECT_TRUE(hasNode(graph, "MAE"));
    EXPECT_TRUE(hasNode(graph, "science"));

    options = KnowledgeGraphOptions{};
    EXPECT_FALSE(hasNode(graphOf(*mind, rmse, options), "person/alice"));
    options.twoSteps = true;
    EXPECT_TRUE(edgeOf(graphOf(*mind, rmse, options), "MAE", "person/alice"));
}

TEST(KnowledgeGraphTestCase, ThingsLeftOutAreCountedOnce)
{
    // GIVEN 3 neighbors of RMSE which are connected to the same 20 things
    unique_ptr<Mind> mind = learnRepository();
    const SemanticTarget rmse = note(*mind, "RMSE");
    const vector<string> names{"MAE", "Regression", "Gifts"};
    constexpr size_t THINGS{20};
    vector<CaveClaim> used{}, shared{};
    for(const string& n:names)
        used.push_back(relationship(*mind, "USES", note(*mind, n)));
    for(size_t i=0; i<THINGS; i++) {
        // various types of relationships are not collapsed to a group
        shared.push_back(
            CaveClaim::relationship(
                "VERB" + string(1, static_cast<char>('A' + i)),
                "thing/t" + std::to_string(i)));
    }
    claim(*mind, rmse, used);
    for(const string& n:names) claim(*mind, note(*mind, n), shared);
    KnowledgeGraphOptions options{};
    options.twoSteps = true;
    options.structure = options.tags = options.links = false;
    ASSERT_EQ(1 + names.size() + THINGS, graphOf(*mind, rmse, options).nodes.size());

    // WHEN there is no place for all of them
    options.maxNodes = 10;
    const KnowledgeSubGraph graph = graphOf(*mind, rmse, options);

    // THEN what is missing is counted once, and nothing promises the next batch:
    // batches are made of neighbors only
    const KnowledgeGraphNode* more = nodeOf(graph, NodeType::MORE);
    ASSERT_NE(nullptr, more);
    const size_t shown = graph.nodes.size() - 1;
    EXPECT_EQ(1 + names.size() + THINGS - shown, more->cardinality);
    EXPECT_EQ(options.skipped, graph.next);
    EXPECT_FALSE(more->isReachable);

    // WHEN neighbors themselves do not fit THEN there is the next batch
    options.maxNodes = 4;
    const KnowledgeSubGraph small = graphOf(*mind, rmse, options);
    ASSERT_NE(nullptr, nodeOf(small, NodeType::MORE));
    EXPECT_NE(options.skipped, small.next);
    EXPECT_TRUE(nodeOf(small, NodeType::MORE)->isReachable);
}

TEST(KnowledgeGraphTestCase, LookingDoesNotCreateTags)
{
    // GIVEN node of a tag which does not exist anymore
    unique_ptr<Mind> mind = learnRepository();
    KnowledgeGraphNode node{};
    node.type = NodeType::TAG;
    node.id = node.name = "forgotten";
    const size_t tags = mind->getTags().size();

    // WHEN
    const KnowledgeSubGraph graph =
        mind->getKnowledgeGraph()->getRelatedNodes(node, KnowledgeGraphOptions{});

    // THEN
    EXPECT_EQ(tags, mind->getTags().size());
    EXPECT_TRUE(hasNode(graph, "tags"));
}

TEST(KnowledgeGraphTestCase, ForgottenThingsAreNotCentral)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepository();
    const KnowledgeGraph& graph = *mind->getKnowledgeGraph();
    const KnowledgeGraphNode mae = graph.getNode(note(*mind, "MAE"));
    EXPECT_TRUE(graph.canBeCentral(mae));

    // WHEN
    mind->noteForget(mae.target.note);

    // THEN
    EXPECT_FALSE(graph.canBeCentral(mae));
}

TEST(KnowledgeGraphTestCase, LayoutSettlesWithoutOverlaps)
{
    for(size_t leaves:{0, 1, 8, 40, 149}) {
        // GIVEN
        const KnowledgeSubGraph graph = star(leaves);
        KnowledgeGraphLayout a = layoutOf(graph), b = layoutOf(graph);

        // WHEN
        const int steps = settle(a);
        settle(b);

        // THEN it is settled in time, readable and always the same
        EXPECT_LE(steps, 2*KnowledgeGraphLayout::COOLING_STEPS + 1) << leaves;
        EXPECT_TRUE(a.isSettled());
        EXPECT_FALSE(hasOverlaps(a, graph.nodes.size())) << leaves;
        for(size_t i=0; i<graph.nodes.size(); i++) {
            EXPECT_EQ(a.getPosition(i).x, b.getPosition(i).x);
            EXPECT_EQ(a.getPosition(i).y, b.getPosition(i).y);
        }
    }
}

TEST(KnowledgeGraphTestCase, LayoutUncrossesLines)
{
    // GIVEN things on the right: lines 1-7 and 3-5 cross others unless 1 is next to 7
    KnowledgeSubGraph graph = star(8);
    graph.edges.push_back(KnowledgeGraphEdge{1, 7, {{EdgeKind::LINK, "", false}}});
    graph.edges.push_back(KnowledgeGraphEdge{3, 5, {{EdgeKind::LINK, "", false}}});

    // WHEN
    KnowledgeGraphLayout layout = layoutOf(graph);
    settle(layout);

    // THEN neighbors on the right are next to each other
    vector<size_t> right{1, 3, 5, 7};
    sort(right.begin(), right.end(), [&layout](size_t a, size_t b) {
        const auto p = layout.getPosition(a), q = layout.getPosition(b);
        return atan2(p.y, p.x) < atan2(q.y, q.x);
    });
    EXPECT_EQ(8u, right[0] + right[1]);
    EXPECT_EQ(8u, right[2] + right[3]);
    for(size_t i:right) EXPECT_GT(layout.getPosition(i).x, 0);
}

TEST(KnowledgeGraphTestCase, StepsOfDenseLayoutAreShort)
{
    // GIVEN 60 nodes which are all connected to 12 others
    constexpr size_t NODES{60};
    KnowledgeSubGraph graph{};
    for(size_t i=0; i<NODES; i++) {
        KnowledgeGraphNode n{};
        n.type = NodeType::ENTITY;
        n.id = std::to_string(i);
        graph.nodes.push_back(n);
    }
    for(size_t i=0; i<NODES; i++) {
        for(size_t j=1; j<=6; j++) {
            const size_t other = (i*7 + j*11) % NODES;
            if(other != i) graph.edges.push_back(KnowledgeGraphEdge{i, other, {}});
        }
    }
    const vector<KnowledgeGraphLayout::Size> sizes(NODES, {60, 20});
    const vector<double> labels(graph.edges.size(), 0);
    KnowledgeGraphLayout whole{graph, sizes, labels};
    KnowledgeGraphLayout again{graph, sizes, labels};

    // WHEN
    size_t steps{0};
    while(whole.step()) steps++;
    while(again.step()) {}

    // THEN moves are divided to more steps, and the result is still the same
    EXPECT_GT(steps, 1u*KnowledgeGraphLayout::COOLING_STEPS);
    for(size_t i=0; i<NODES; i++) {
        EXPECT_EQ(whole.getPosition(i).x, again.getPosition(i).x);
        EXPECT_EQ(whole.getPosition(i).y, again.getPosition(i).y);
    }
}

TEST(KnowledgeGraphTestCase, LayoutHasMeaning)
{
    // GIVEN
    const KnowledgeSubGraph related = star(6);
    const KnowledgeSubGraph structure = star(6, EdgeKind::STRUCTURE);

    // WHEN
    KnowledgeGraphLayout near = layoutOf(related), far = layoutOf(structure);
    settle(near);
    settle(far);

    // THEN outgoing relationships are on the right, incoming ones on the left
    double nearDistance{0}, farDistance{0};
    for(size_t i=1; i<related.nodes.size(); i++) {
        const auto p = near.getPosition(i), q = far.getPosition(i);
        if(i%2) EXPECT_GT(p.x, 0) << i; else EXPECT_LT(p.x, 0) << i;
        nearDistance += sqrt(p.x*p.x + p.y*p.y);
        farDistance += sqrt(q.x*q.x + q.y*q.y);
    }
    // and related things are closer
    EXPECT_LT(nearDistance, farDistance);
}

TEST(KnowledgeGraphTestCase, LayoutKeepsPositions)
{
    // GIVEN
    const KnowledgeSubGraph graph = star(8);
    KnowledgeGraphLayout layout{
        graph,
        vector<KnowledgeGraphLayout::Size>(graph.nodes.size(), {120, 24}),
        vector<double>(graph.edges.size(), 0),
        {{graph.nodes[0].getKey(), {500, 300}}}};

    // WHEN a node is put somewhere
    layout.fix(3, {900, 900});
    settle(layout);

    // THEN it stays there and the central one too
    EXPECT_EQ(500, layout.getPosition(0).x);
    EXPECT_EQ(900, layout.getPosition(3).x);
    EXPECT_EQ(900, layout.getPosition(3).y);

    // WHEN it is shuffled THEN nodes are released and stay near
    layout.shuffle(7);
    settle(layout);
    EXPECT_NE(900, layout.getPosition(3).x);
    EXPECT_FALSE(hasOverlaps(layout, graph.nodes.size()));
    for(size_t i=0; i<graph.nodes.size(); i++) {
        EXPECT_LT(abs(layout.getPosition(i).x - 500), 1000);
        EXPECT_LT(abs(layout.getPosition(i).y - 300), 1000);
    }
}

TEST(KnowledgeGraphTestCase, LayoutSurvivesNodeDroppedOnCenter)
{
    // GIVEN
    const KnowledgeSubGraph graph = star(6);
    KnowledgeGraphLayout layout = layoutOf(graph);
    settle(layout);

    // WHEN
    layout.fix(1, layout.getPosition(0));
    layout.reheat(0.3);
    settle(layout);

    // THEN
    for(size_t i=0; i<graph.nodes.size(); i++) {
        EXPECT_TRUE(std::isfinite(layout.getPosition(i).x)) << i;
        EXPECT_TRUE(std::isfinite(layout.getPosition(i).y)) << i;
    }
}

TEST(KnowledgeGraphTestCase, LayoutFitsToTheArea)
{
    for(bool isList:{true, false}) {
        // GIVEN more nodes than can be read in the view
        const KnowledgeGraphLayout::Size area{1000, 700};
        KnowledgeSubGraph graph = star(149, EdgeKind::STRUCTURE);
        if(isList) graph.nodes[0].type = NodeType::NOTES;
        auto layoutIn = [&area](const KnowledgeSubGraph& g) {
            return KnowledgeGraphLayout{
                g,
                vector<KnowledgeGraphLayout::Size>(g.nodes.size(), {120, 24}),
                vector<double>(g.edges.size(), 0),
                {},
                area};
        };

        // WHEN only these which fit are shown
        const size_t fitting = layoutIn(graph).countFitting();
        ASSERT_GE(fitting, 20u);
        ASSERT_LT(fitting, graph.nodes.size());
        graph.nodes.resize(fitting);
        graph.edges.resize(fitting - 1);
        KnowledgeGraphLayout layout = layoutIn(graph);
        settle(layout);

        // THEN all of them are visible
        EXPECT_EQ(fitting, layout.countFitting());
        EXPECT_FALSE(hasOverlaps(layout, fitting)) << isList;
        for(size_t i=0; i<fitting; i++) {
            EXPECT_LE(abs(layout.getPosition(i).x) + 60, 501) << isList << " " << i;
            EXPECT_LE(abs(layout.getPosition(i).y) + 12, 351) << isList << " " << i;
        }
    }
}

TEST(KnowledgeGraphTestCase, LayoutOfViewWithoutSizeEnds)
{
    // GIVEN the view which was not laid out yet or which is almost closed
    using Area = KnowledgeGraphLayout::Size;
    for(const Area& area:{Area{0, 800}, Area{1200, 0}, Area{1, 800}, Area{1200, 1}}) {
        for(NodeType type:{NodeType::MIND, NodeType::NOTES, NodeType::NOTE}) {
            KnowledgeSubGraph graph = star(149, EdgeKind::STRUCTURE);
            graph.nodes[0].type = type;

            // WHEN
            KnowledgeGraphLayout layout{
                graph,
                vector<KnowledgeGraphLayout::Size>(graph.nodes.size(), {120, 24}),
                vector<double>(graph.edges.size(), 0),
                {},
                area};
            settle(layout);

            // THEN it ends and there is something to show
            EXPECT_TRUE(layout.isSettled()) << area.width << "x" << area.height;
            EXPECT_GE(layout.countFitting(), 8u);
        }
    }
}

TEST(KnowledgeGraphTestCase, ListIsPlacedAtOnce)
{
    // GIVEN
    KnowledgeSubGraph graph = star(40, EdgeKind::STRUCTURE);
    graph.nodes[0].type = NodeType::TAGS;
    graph.nodes[40].type = NodeType::MORE;

    // WHEN
    KnowledgeGraphLayout layout = layoutOf(graph);

    // THEN there are no magnets and the number of hidden things is near the center
    EXPECT_FALSE(layout.step());
    EXPECT_FALSE(hasOverlaps(layout, graph.nodes.size()));
    auto distance = [&layout](size_t i) {
        const auto p = layout.getPosition(i);
        return p.x*p.x + p.y*p.y;
    };
    EXPECT_LE(distance(40), distance(39));

    // WHEN a node is moved THEN others stay until it is shuffled
    const auto first = layout.getPosition(1);
    layout.fix(2, {900, 900});
    layout.reheat();
    EXPECT_FALSE(layout.step());
    EXPECT_EQ(first.x, layout.getPosition(1).x);
    EXPECT_EQ(900, layout.getPosition(2).x);
    layout.shuffle(7);
    EXPECT_NE(900, layout.getPosition(2).x);
    EXPECT_FALSE(hasOverlaps(layout, graph.nodes.size()));
}
