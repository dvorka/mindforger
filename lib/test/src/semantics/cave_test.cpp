/*
 cave_test.cpp     MindForger thinking notebook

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
#include <memory>
#include <string>

#include <gtest/gtest.h>

#include "../../../src/gear/file_utils.h"
#include "../../../src/install/installer.h"
#include "../../../src/mind/mind.h"
#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/semantics/cave_id.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/mind/semantics/semantic_rules.h"
#include "../../../src/mind/semantics/semantic_suggester.h"
#include "../../../src/representations/json/nlohmann/json.hpp"
#include "../../../src/representations/cave/cave_parser.h"
#include "../../../src/representations/cave/cave_writer.h"
#include "../../../src/representations/cave/cave_outline_representation.h"
#include "../../../src/representations/html/html_outline_representation.h"

using namespace std;
using namespace m8r;

namespace {

const string REPOSITORY_DIR{"/tmp/mf-unit-repository-cave"};
const string ML_MD{REPOSITORY_DIR + "/memory/ml.md"};
const string ML_CAVE{REPOSITORY_DIR + "/memory/ml.cave"};
const string AI_MD{REPOSITORY_DIR + "/memory/ai.md"};

void createRepository()
{
    removeDirectoryRecursively(REPOSITORY_DIR.c_str());
    Installer installer{};
    installer.createEmptyMindForgerRepository(REPOSITORY_DIR);
    stringToFile(ML_MD,
        "# Machine Learning <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nML notebook."
        "\n## Scorers <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nScorers."
        "\n### RMSE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nRoot mean squared error, see [MAE](#mae)."
        "\n### MAE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nMean absolute error."
        "\n");
    stringToFile(AI_MD,
        "# Artificial Intelligence <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nAI notebook."
        "\n## Agents <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nAgents."
        "\n");
}

unique_ptr<Mind> learnRepository(const string& configPath="/tmp/cfg-cave-test.md")
{
    MarkdownRepositoryConfigurationRepresentation repositoryConfigRepresentation{};
    Configuration& config = Configuration::getInstance();
    config.clear();
    config.setConfigFilePath(configPath);
    config.setActiveRepository(
        config.addRepository(RepositoryIndexer::getRepositoryForPath(REPOSITORY_DIR)),
        repositoryConfigRepresentation
    );
    unique_ptr<Mind> mind{new Mind{config}};
    mind->learn();
    mind->think().get();
    return mind;
}

Outline* outlineByKey(Mind& mind, const string& key)
{
    return mind.remind().getOutline(key);
}

string fileText(const string& path)
{
    unique_ptr<string> s{fileToString(path)};
    return s ? *s : string{};
}

} // anonymous namespace

/*
 * CAVE IDs
 */

TEST(CaveTestCase, Ids)
{
    EXPECT_EQ("machine-learning", CaveId::slug("Machine Learning"));
    EXPECT_EQ("strojove-uceni", CaveId::slug("Strojové učení"));
    EXPECT_EQ("rmse-root-mean-squared-error", CaveId::slug("RMSE: Root Mean Squared Error"));
    EXPECT_EQ("x", CaveId::slug("!!!"));
    EXPECT_LE(CaveId::slug(string(100, 'a')).size(), CaveId::MAX_SLUG_LENGTH);

    EXPECT_EQ("ygj0", CaveId::crockford(1000000));
    EXPECT_EQ("0ygj0", CaveId::crockford(1000000, 5));
    EXPECT_EQ("y", CaveId::crockford(30));
    EXPECT_EQ(CaveId::NOTE_ID_LENGTH, CaveId::crockfordRandom().size());
    EXPECT_EQ(CaveId::crockfordHash("a/b.md"), CaveId::crockfordHash("a/b.md"));
    EXPECT_NE(CaveId::crockfordHash("a/b.md"), CaveId::crockfordHash("a/c.md"));

    EXPECT_EQ("IS-CHEAPER-THAN", CaveId::normalizeVerb("is cheaper than"));
    EXPECT_EQ("PART-OF", CaveId::normalizeVerb("part_of"));
    EXPECT_TRUE(CaveId::isVerb("PART-OF"));
    EXPECT_FALSE(CaveId::isVerb("Part-of"));
    EXPECT_FALSE(CaveId::isVerb("price:"));

    EXPECT_EQ("owned-since", CaveId::normalizeKey("Owned Since"));
    EXPECT_EQ("id/uuid", CaveId::normalizeKey("id / UUID"));
    EXPECT_EQ("person/Alice-Smith", CaveId::normalizeEntity("person/Alice Smith"));
}

/*
 * CAVE parser
 */

TEST(CaveTestCase, ParseSingleLineClaims)
{
    vector<SemanticFrame> frames = CaveParser::parse(
        "ml HAS price: 10000 CZK @src:invoice #topic:bike @ 80% ! ; new bike\n"
        "ml DEPRECATES old-ml\n"
        "ml IS NOT production\n"
        "ml HAS motto: \"Learn @ scale; #1\"\n"
        "ml HAS code: `a < b`\n");

    ASSERT_EQ(2u, frames.size());
    EXPECT_TRUE(frames[0].subject.empty());
    const SemanticFrame& f = frames[1];
    EXPECT_EQ("ml", f.subject);
    ASSERT_EQ(5u, f.claims.size());

    const CaveClaim& price = f.claims[0];
    EXPECT_TRUE(price.isAttribute());
    EXPECT_EQ("price", price.key);
    EXPECT_EQ("10000 CZK", price.value);
    EXPECT_EQ(vector<string>{"src:invoice"}, price.contexts);
    EXPECT_EQ(vector<string>{"topic:bike"}, price.tags);
    EXPECT_EQ(80, price.confidence);
    EXPECT_TRUE(price.important);
    EXPECT_EQ("new bike", price.comment);

    EXPECT_EQ("DEPRECATES", f.claims[1].verb);
    EXPECT_EQ("old-ml", f.claims[1].value);
    EXPECT_FALSE(f.claims[1].isAttribute());

    EXPECT_TRUE(f.claims[2].negated);
    EXPECT_EQ("production", f.claims[2].value);

    EXPECT_EQ("Learn @ scale; #1", f.claims[3].value);
    EXPECT_EQ("`a < b`", f.claims[4].value);
}

TEST(CaveTestCase, ParseBlocksAndContinuations)
{
    vector<SemanticFrame> frames = CaveParser::parse(
        "; header comment\n"
        "\n"
        "core HAS\n"
        "  version: 2.7.0\n"
        "  ; maintainer comment\n"
        "  maintainer: Bob @src:standup @ 60%\n"
        "web USES\n"
        "  ui\n"
        "  api-client\n"
        "web USES docs\n"
        "  CONTAINS packages/web\n"
        "  WHEN deployed\n");

    ASSERT_EQ(3u, frames.size());
    EXPECT_EQ(vector<string>{"; header comment"}, frames[0].opaque);

    const SemanticFrame& core = frames[1];
    ASSERT_EQ(2u, core.claims.size());
    EXPECT_EQ("version", core.claims[0].key);
    EXPECT_EQ("2.7.0", core.claims[0].value);
    EXPECT_EQ("maintainer", core.claims[1].key);
    EXPECT_EQ("Bob", core.claims[1].value);
    EXPECT_EQ(60, core.claims[1].confidence);
    EXPECT_EQ(vector<string>{"; maintainer comment"}, core.claims[1].before);

    const SemanticFrame& web = frames[2];
    ASSERT_EQ(4u, web.claims.size());
    EXPECT_EQ("ui", web.claims[0].value);
    EXPECT_EQ("api-client", web.claims[1].value);
    EXPECT_EQ("docs", web.claims[2].value);
    EXPECT_EQ("CONTAINS", web.claims[3].verb);
    EXPECT_EQ("packages/web", web.claims[3].value);
    // unsupported qualifier stays w/ the claim it qualifies
    EXPECT_EQ(vector<string>{"  WHEN deployed"}, web.claims[3].after);
}

TEST(CaveTestCase, ParseKeepsUnsupportedContent)
{
    vector<SemanticFrame> frames = CaveParser::parse(
        "?p USES+ core\n"
        "a NEEDS b\n"
        "?x IS ?y, ?y IS ?z => ?x IS ?z\n");

    ASSERT_EQ(2u, frames.size());
    EXPECT_EQ(vector<string>{"?p USES+ core"}, frames[0].opaque);
    EXPECT_EQ(vector<string>{"?x IS ?y, ?y IS ?z => ?x IS ?z"}, frames[1].opaque);
    EXPECT_EQ(1u, frames[1].claims.size());
}

TEST(CaveTestCase, ParseQuickAdd)
{
    CaveClaim c{};
    EXPECT_TRUE(CaveParser::parseAttribute("price: 10000 CZK ; bike", c));
    EXPECT_EQ("price", c.key);
    EXPECT_EQ("10000 CZK", c.value);
    EXPECT_EQ("bike", c.comment);

    EXPECT_TRUE(CaveParser::parseRelationship("deprecates ml/mse @ 90%", c));
    EXPECT_EQ("DEPRECATES", c.verb);
    EXPECT_EQ("ml/mse", c.value);
    EXPECT_EQ(90, c.confidence);

    EXPECT_FALSE(CaveParser::parseAttribute("price:", c));
    EXPECT_FALSE(CaveParser::parseRelationship("DEPRECATES", c));
    EXPECT_FALSE(CaveParser::parseRelationship("HAS a: b", c));
}

/*
 * CAVE writer
 */

TEST(CaveTestCase, WriterFormatsValues)
{
    EXPECT_EQ("10000 CZK", CaveWriter::formatValue("10000 CZK"));
    EXPECT_EQ("\"#c62828\"", CaveWriter::formatValue("#c62828"));
    EXPECT_EQ("\"a; b\"", CaveWriter::formatValue("a; b"));
    EXPECT_EQ("`say \"hi\"`", CaveWriter::formatValue("say \"hi\""));
    EXPECT_EQ("`x`", CaveWriter::formatValue("`x`"));
    EXPECT_EQ("\"wow!\"", CaveWriter::formatValue("wow!"));

    CaveClaim c = CaveClaim::attribute("price", "10 CZK");
    c.contexts.push_back("src:x");
    c.confidence = 70;
    c.comment = "c";
    EXPECT_EQ("price: 10 CZK @src:x @ 70% ; c", CaveWriter::toPayload(c));
    EXPECT_EQ("ml HAS price: 10 CZK @src:x @ 70% ; c", CaveWriter::toLine("ml", c));
    EXPECT_EQ("USES ui", CaveWriter::toPayload(CaveClaim::relationship("USES", "ui")));
}

TEST(CaveTestCase, WriterRoundTrip)
{
    string text =
        "; header\n"
        "ml IS regression-metric\n"
        "ml HAS\n"
        "  ; the price\n"
        "  price: 10000 CZK @src:invoice ; bike\n"
        "  color: \"#ff0000\"\n"
        "ml DEPRECATES old-ml @ 80% !\n"
        "  WHEN deployed\n"
        "ml HAS single: value\n"
        "?query IS opaque\n"
        "person/alice HAS role: maintainer\n";

    vector<SemanticFrame> frames = CaveParser::parse(text);
    string written = CaveWriter::to(frames);
    vector<SemanticFrame> reparsed = CaveParser::parse(written);

    // writer is deterministic and lossless
    EXPECT_EQ(written, CaveWriter::to(reparsed));
    ASSERT_EQ(frames.size(), reparsed.size());
    for(size_t i=0; i<frames.size(); i++) {
        EXPECT_EQ(frames[i].subject, reparsed[i].subject);
        EXPECT_EQ(frames[i].claims.size(), reparsed[i].claims.size());
        EXPECT_EQ(frames[i].opaque, reparsed[i].opaque);
        for(const CaveClaim& c:frames[i].claims) {
            EXPECT_NE(reparsed[i].claims.end(), find(reparsed[i].claims.begin(), reparsed[i].claims.end(), c));
        }
    }
    EXPECT_NE(string::npos, written.find("ml HAS\n  ; the price\n  price: 10000 CZK"));
}

/*
 * Markdown N id
 */

TEST(CaveTestCase, MarkdownNoteId)
{
    createRepository();
    stringToFile(AI_MD,
        "# AI <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\n## Agents <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 3; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; id: y10; -->"
        "\nAgents."
        "\n");
    unique_ptr<Mind> mind = learnRepository();
    Outline* o = outlineByKey(*mind, AI_MD);
    ASSERT_NE(nullptr, o);
    ASSERT_EQ(1u, o->getNotesCount());
    EXPECT_EQ("y10", o->getNotes()[0]->getId());
    // properties before id are parsed as before
    EXPECT_EQ(3u, o->getNotes()[0]->getReads());

    mind->remind().remember(o);
    string md = fileText(AI_MD);
    EXPECT_NE(string::npos, md.find("id: y10; -->"));
}

/*
 * Semantics: persistence, identity, generated/incoming claims, open world
 */

TEST(CaveTestCase, CommitPersistsClaimsAndIdentity)
{
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    ASSERT_NE(nullptr, ml);
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");
    Note* agents = outlineByKey(*mind, AI_MD)->getNoteByName("Agents");
    ASSERT_TRUE(rmse && mae && agents);

    // provisional IDs
    EXPECT_EQ("ml", semantics.getId(SemanticTarget::of(ml)));
    EXPECT_EQ("ml/rmse", semantics.getId(SemanticTarget::of(rmse)));
    EXPECT_EQ("ai/agents", semantics.getId(SemanticTarget::of(agents)));
    EXPECT_FALSE(m8r::isFile(ML_CAVE.c_str()));

    // WHEN claims are committed and O is remembered
    set<Outline*> others = semantics.commit(SemanticTarget::of(rmse), {
        CaveClaim::attribute("Owned Since", "2026-12-20"),
        CaveClaim::relationship("is cheaper than", "ai/agents"),
        CaveClaim::relationship("LIKE", "ml/mae"),
        CaveClaim::attribute("mf/hacked", "x"),
    });
    for(Outline* o:others) mind->remind().remember(o);
    mind->remind().remember(ml);

    // THEN claims are normalized, generated keys rejected
    ASSERT_EQ(3u, rmse->getSemantics().claims.size());
    EXPECT_EQ("owned-since", rmse->getSemantics().claims[0].key);
    EXPECT_EQ("IS-CHEAPER-THAN", rmse->getSemantics().claims[1].verb);
    // AND identities are assigned (subject, object in another O)
    EXPECT_EQ("ml/rmse", rmse->getSemantics().subject);
    EXPECT_EQ(CaveId::NOTE_ID_LENGTH, rmse->getId().size());
    EXPECT_EQ("ai/agents", agents->getSemantics().subject);
    EXPECT_EQ("ml/mae", mae->getSemantics().subject);
    EXPECT_EQ(1u, others.count(agents->getOutline()));
    // AND sidecars + Markdown ids are written
    string cave = fileText(ML_CAVE);
    EXPECT_NE(string::npos, cave.find("ml IS mf/notebook"));
    EXPECT_NE(string::npos, cave.find("ml/rmse IS mf/note"));
    EXPECT_NE(string::npos, cave.find("mf/id: " + rmse->getId()));
    EXPECT_NE(string::npos, cave.find("ml/rmse IS-CHEAPER-THAN ai/agents"));
    EXPECT_NE(string::npos, fileText(ML_MD).find("id: " + rmse->getId() + ";"));
    EXPECT_TRUE(m8r::isFile((REPOSITORY_DIR + "/memory/ai.cave").c_str()));
    // AND unknown terms are defined in the Ontology
    Outline* ontologyOutline = outlineByKey(*mind, REPOSITORY_DIR + "/memory/ontology.md");
    ASSERT_NE(nullptr, ontologyOutline);
    EXPECT_NE(nullptr, ontologyOutline->getNoteByName("IS-CHEAPER-THAN"));
    EXPECT_NE(nullptr, ontologyOutline->getNoteByName("owned-since"));
    EXPECT_EQ(nullptr, ontologyOutline->getNoteByName("LIKE"));
    EXPECT_TRUE(semantics.getVocabulary().isKnownVerb("IS-CHEAPER-THAN"));
    EXPECT_TRUE(semantics.getVocabulary().isKnownAttribute("owned-since"));

    // WHEN the repository is learned again and N renamed
    string rmseId = rmse->getId();
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    rmse = ml->getNoteById(rmseId);
    ASSERT_NE(nullptr, rmse);

    // THEN semantics is restored
    EXPECT_EQ("ml/rmse", rmse->getSemantics().subject);
    ASSERT_EQ(3u, rmse->getSemantics().claims.size());
    EXPECT_EQ("2026-12-20", rmse->getSemantics().claims[0].value);
    EXPECT_TRUE(mind->remind().getSemantics().getVocabulary().isKnownVerb("IS-CHEAPER-THAN"));

    // WHEN N is renamed and saved, THEN its CAVE ID is stable
    rmse->setName("RMSE: Root Mean Squared Error");
    mind->remind().remember(ml);
    mind = learnRepository();
    rmse = outlineByKey(*mind, ML_MD)->getNoteById(rmseId);
    ASSERT_NE(nullptr, rmse);
    EXPECT_EQ("ml/rmse", rmse->getSemantics().subject);
    EXPECT_EQ(3u, rmse->getSemantics().claims.size());
}

TEST(CaveTestCase, FallbackMappingAndForeignFrames)
{
    createRepository();
    stringToFile(ML_CAVE,
        "ml IS mf/notebook\n"
        "ml HAS price: 10 CZK\n"
        "ml/mae IS mf/note\n"
        "ml/mae HAS\n"
        "  mf/name: MAE\n"
        "  mf/id: zz99\n"
        "  direction: lower-is-better\n"
        "ml/gone IS mf/note\n"
        "ml/gone HAS mf/name: Deleted Note\n"
        "person/alice HAS role: maintainer\n");
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* mae = ml->getNoteByName("MAE");

    // O and N (matched by name as Markdown has no id) are attached
    EXPECT_EQ("ml", ml->getSemantics().subject);
    ASSERT_EQ(1u, ml->getSemantics().claims.size());
    EXPECT_EQ("ml/mae", mae->getSemantics().subject);
    EXPECT_EQ("zz99", mae->getId());
    ASSERT_EQ(1u, mae->getSemantics().claims.size());
    EXPECT_EQ("direction", mae->getSemantics().claims[0].key);
    // orphan and free entity are kept
    ASSERT_EQ(2u, ml->getForeignSemantics().size());

    mind->remind().remember(ml);
    string cave = fileText(ML_CAVE);
    EXPECT_NE(string::npos, cave.find("ml/gone HAS mf/name: Deleted Note"));
    EXPECT_NE(string::npos, cave.find("person/alice HAS role: maintainer"));
    EXPECT_NE(string::npos, fileText(ML_MD).find("id: zz99;"));
}

TEST(CaveTestCase, SystemAndIncomingClaims)
{
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* scorers = ml->getNoteByName("Scorers");
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");

    semantics.commit(SemanticTarget::of(rmse), {CaveClaim::relationship("USES", "ml/mae")});
    mind->remind().remember(ml);

    // generated relationships of RMSE
    vector<SemanticRow> rels = semantics.getSystemRows(SemanticTarget::of(rmse), false);
    auto has = [&rels](const string& verb, const Note* n) {
        for(const SemanticRow& r:rels) if(r.claim.verb==verb && r.target.note==n) return true;
        return false;
    };
    EXPECT_TRUE(has("CHILD-OF", scorers));
    EXPECT_TRUE(has("NEXT", mae));
    EXPECT_TRUE(has("LINKS-TO", mae));
    EXPECT_FALSE(has("PREVIOUS", scorers));

    vector<SemanticRow> scorersRels = semantics.getSystemRows(SemanticTarget::of(scorers), false);
    int children{0};
    for(const SemanticRow& r:scorersRels) if(r.claim.verb=="PARENT-OF") children++;
    EXPECT_EQ(2, children);

    vector<SemanticRow> attrs = semantics.getSystemRows(SemanticTarget::of(ml), true);
    bool hasPath{false};
    for(const SemanticRow& r:attrs) hasPath |= r.claim.key=="mf/path" && r.claim.value==ML_MD;
    EXPECT_TRUE(hasPath);

    // incoming relationship shown through the reverse verb
    // (+ backlink LINKED-FROM as the RMSE description links MAE)
    vector<SemanticRow> incoming = semantics.getIncomingRows(SemanticTarget::of(mae));
    ASSERT_EQ(2u, incoming.size());
    EXPECT_EQ(string{Semantics::VERB_LINKED_FROM}, incoming[1].claim.verb);
    EXPECT_EQ("USED-BY", incoming[0].claim.verb);
    EXPECT_EQ("ml/rmse", incoming[0].claim.value);
    EXPECT_EQ(rmse, incoming[0].target.note);

    // dangling reference after the target N is forgotten
    mind->noteForget(mae);
    mind->remind().remember(ml);
    EXPECT_TRUE(semantics.isDangling("ml/mae"));
    EXPECT_FALSE(semantics.isDangling("person/alice"));
}

TEST(CaveTestCase, CloneRefactorAndForget)
{
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = ml->getNoteByName("RMSE");
    semantics.commit(SemanticTarget::of(rmse), {CaveClaim::attribute("price", "1 CZK")});
    semantics.commit(SemanticTarget::of(ml), {CaveClaim::attribute("price", "2 CZK")});
    mind->remind().remember(ml);

    // clone: claims copied, identity re-assigned
    Outline* clone = mind->outlineClone(ML_MD);
    ASSERT_NE(nullptr, clone);
    EXPECT_EQ(1u, clone->getSemantics().claims.size());
    EXPECT_FALSE(clone->getSemantics().subject.empty());
    EXPECT_NE("ml", clone->getSemantics().subject);
    Note* clonedRmse = clone->getNoteByName("RMSE");
    ASSERT_NE(nullptr, clonedRmse);
    EXPECT_EQ(1u, clonedRmse->getSemantics().claims.size());
    EXPECT_NE("ml/rmse", clonedRmse->getSemantics().subject);

    // refactor: frame moves w/ N to another O
    Outline* ai = outlineByKey(*mind, AI_MD);
    mind->noteRefactor(rmse, AI_MD);
    string aiCave = fileText(REPOSITORY_DIR + "/memory/ai.cave");
    EXPECT_NE(string::npos, aiCave.find("ml/rmse HAS\n  mf/name: RMSE"));
    EXPECT_NE(string::npos, aiCave.find("  price: 1 CZK"));
    EXPECT_EQ(string::npos, fileText(ML_CAVE).find("ml/rmse"));
    EXPECT_EQ(ai, semantics.resolve("ml/rmse").outline);

    // forget: sidecar follows Markdown to limbo
    ASSERT_TRUE(mind->outlineForget(ML_MD));
    EXPECT_FALSE(m8r::isFile(ML_CAVE.c_str()));
    EXPECT_TRUE(m8r::isFile(CaveOutlineRepresentation::sidecarPath(ml->getKey()).c_str()));
}

TEST(CaveTestCase, SidecarPath)
{
    EXPECT_EQ("/a/ml.cave", CaveOutlineRepresentation::sidecarPath("/a/ml.md"));
    EXPECT_EQ("/a.b/ml.cave", CaveOutlineRepresentation::sidecarPath("/a.b/ml"));
}

/*
 * Class IDs (cls/): a class is never mistaken for a Notebook, Note or free entity
 */

TEST(CaveTestCase, ClassIds)
{
    // GIVEN / WHEN / THEN names get the prefix once, generated classes keep their own one
    EXPECT_EQ("cls/laptop", CaveId::classId("laptop"));
    EXPECT_EQ("cls/laptop", CaveId::classId("cls/laptop"));
    EXPECT_EQ("mf/note", CaveId::classId("mf/note"));
    EXPECT_EQ("mf-type/action", CaveId::classId("mf-type/action"));
    EXPECT_EQ("", CaveId::classId(""));
    EXPECT_EQ("laptop", CaveId::className("cls/laptop"));
    EXPECT_EQ("laptop", CaveId::className("laptop"));

    // only relationships which relate to classes make the object a class
    EXPECT_EQ("cls/laptop", CaveId::objectId("IS", "laptop"));
    EXPECT_EQ("cls/laptop", CaveId::objectId("EXTENDS", "laptop"));
    EXPECT_EQ("laptop", CaveId::objectId("USES", "laptop"));
}

TEST(CaveTestCase, ClassIsNotNotebook)
{
    // GIVEN a class w/ the same name as a Notebook, file written before cls/
    createRepository();
    stringToFile(ML_CAVE,
        "ml IS mf/notebook\n"
        "ml IS ml\n"
        "ml IS NOT ai\n"
        "person/alice IS person\n"
        "ai EXPECTS symbol\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);
    Note* rmse = ml->getNoteByName("RMSE");

    // THEN references are explicit once loaded
    ASSERT_EQ(2u, ml->getSemantics().claims.size());
    EXPECT_EQ("cls/ml", ml->getSemantics().claims[0].value);
    EXPECT_EQ("cls/ai", ml->getSemantics().claims[1].value);
    EXPECT_TRUE(ml->getSemantics().claims[1].negated);
    EXPECT_FALSE(semantics.resolve("cls/ml").isValid());
    EXPECT_EQ(ml, semantics.resolve("ml").outline);

    // WHEN the Note is an instance of the class and uses the Notebook of the same name
    set<Outline*> changed = semantics.commit(SemanticTarget::of(rmse), {
        CaveClaim::relationship("IS", "ai"),
        CaveClaim::relationship("USES", "ai")});
    for(Outline* o:changed) mind->remind().remember(o);
    mind->remind().remember(ml);

    // THEN the class is defined, although there is such a Notebook
    ASSERT_NE(nullptr, semantics.getVocabulary().getClass("cls/ai"));
    EXPECT_TRUE(semantics.getVocabulary().isKnownClass("ai"));

    // THEN class, Notebook and their claims are not mixed
    using Rows = vector<vector<string>>;
    auto rows = [&](const string& q) { return SemanticQuery::run(semantics, q).rows; };
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x IS ai"));
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x IS cls/ai"));
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x USES ai"));
    EXPECT_TRUE(rows("?x USES cls/ai").empty());
    vector<SemanticRow> incoming = semantics.getIncomingRows(SemanticTarget::of(ai));
    ASSERT_EQ(1u, incoming.size());
    EXPECT_EQ("USED-BY", incoming[0].claim.verb);
    // the template belongs to the class - not to the Notebook
    EXPECT_EQ(1u, semantics.getMissing(SemanticTarget::of(rmse)).size());

    // THEN the file is explicit
    string cave = fileText(ML_CAVE);
    EXPECT_NE(string::npos, cave.find("ml IS cls/ml\n"));
    EXPECT_NE(string::npos, cave.find("ml/rmse IS cls/ai\n"));
    EXPECT_NE(string::npos, cave.find("ml/rmse USES ai\n"));
    EXPECT_NE(string::npos, cave.find("person/alice IS cls/person\n"));
    EXPECT_NE(string::npos, cave.find("cls/ai EXPECTS symbol\n"));
    EXPECT_NE(string::npos, cave.find("ml IS mf/notebook\n"));
}

TEST(CaveTestCase, KindsOfThings)
{
    // GIVEN every kind of thing and a Notebook whose name is a reserved prefix
    createRepository();
    string reserved = REPOSITORY_DIR + "/memory/cls.md";
    stringToFile(reserved, "# Classes\n\n## Laptop\n* [ ] thermos\n");
    stringToFile(REPOSITORY_DIR + "/memory/cls.cave",
        "classes IS mf/notebook\n"
        "classes HAS extract: list-items\n"
        "classes HAS item-class: cls/gift\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN / THEN
    EXPECT_EQ(ThingKind::NOTEBOOK, semantics.getKind("ml"));
    EXPECT_EQ(ThingKind::NOTE, semantics.getKind("ml/rmse"));
    EXPECT_EQ(ThingKind::CLASS, semantics.getKind("cls/laptop"));
    EXPECT_EQ(ThingKind::CLASS, semantics.getKind("mf/note"));
    EXPECT_EQ(ThingKind::CLASS, semantics.getKind("mf-type/action"));
    EXPECT_EQ(ThingKind::LIST_ITEM, semantics.getKind("gift/thermos"));
    EXPECT_EQ(ThingKind::FREE_ENTITY, semantics.getKind("person/alice"));
    EXPECT_EQ(ThingKind::MISSING, semantics.getKind("ml/gone"));
}

TEST(CaveTestCase, ReservedNotebookId)
{
    // GIVEN Notebooks named like the prefixes of classes and of the generated vocabulary
    createRepository();
    string clsMd = REPOSITORY_DIR + "/memory/cls.md";
    string mfMd = REPOSITORY_DIR + "/memory/mf.md";
    stringToFile(clsMd, "# Classes\n\n## Laptop\ntext\n");
    stringToFile(mfMd, "# MindForger\n\n## Note\ntext\n");

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // THEN their IDs can't be mistaken for classes
    EXPECT_EQ(0u, semantics.getId(SemanticTarget::of(outlineByKey(*mind, clsMd))).find("cls--"));
    EXPECT_EQ(0u, semantics.getId(SemanticTarget::of(outlineByKey(*mind, mfMd))).find("mf--"));
    EXPECT_FALSE(semantics.resolve("cls/laptop").isValid());
    EXPECT_FALSE(semantics.resolve("mf/note").isValid());
}

TEST(CaveTestCase, QueryVariablesAreThingsOrValues)
{
    // GIVEN
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN
    SemanticQueryResult r = SemanticQuery::run(semantics, "?x HAS mf/name: ?n, ?x IN ?o, ?x HAS owner: ?w");

    // THEN an attribute value is not a thing, but a reference is
    EXPECT_EQ((vector<string>{"x", "n", "o", "w"}), r.variables);
    EXPECT_EQ((vector<bool>{true, false, true, true}), r.things);
}

TEST(CaveTestCase, HtmlFactLine)
{
    SemanticFrame frame{};
    frame.claims.push_back(CaveClaim::attribute("price", "10 <b>CZK</b>"));
    frame.claims.push_back(CaveClaim::relationship("USES", "ui"));
    for(int i=0; i<10; i++) frame.claims.push_back(CaveClaim::attribute("k" + std::to_string(i), "v"));

    string html{};
    HtmlOutlineRepresentation::factsToHtml(frame, html);

    // attributes only, escaped, limited
    EXPECT_NE(string::npos, html.find("<b>price</b>: 10 &lt;b&gt;CZK&lt;/b&gt;"));
    EXPECT_EQ(string::npos, html.find("USES"));
    EXPECT_NE(string::npos, html.find("k3"));
    EXPECT_EQ(string::npos, html.find("k4"));

    string empty{};
    HtmlOutlineRepresentation::factsToHtml(SemanticFrame{}, empty);
    EXPECT_TRUE(empty.empty());
}

/*
 * Queries, class templates (EXPECTS) and backlinks
 */

TEST(CaveTestCase, QueryCompare)
{
    EXPECT_TRUE(SemanticQuery::compare("10000 CZK", "<", "20000"));
    EXPECT_TRUE(SemanticQuery::compare("10000 CZK", "<", "20000 czk"));
    EXPECT_FALSE(SemanticQuery::compare("10 EUR", "<", "20 CZK"));
    EXPECT_TRUE(SemanticQuery::compare("10 EUR", "!=", "10 CZK"));
    EXPECT_TRUE(SemanticQuery::compare("10.0", "=", "10"));
    EXPECT_TRUE(SemanticQuery::compare("12%", ">=", "12"));
    EXPECT_TRUE(SemanticQuery::compare("2026-12-20", ">", "2026-12-01"));
    EXPECT_TRUE(SemanticQuery::compare("2026-12-20 10:00", "=", "2026-12"));
    EXPECT_FALSE(SemanticQuery::compare("2026-12-20", "<", "2026-11"));
    EXPECT_TRUE(SemanticQuery::compare("Lower-Is-Better", "=", "lower-is-better"));
    EXPECT_TRUE(SemanticQuery::compare("Root Mean Squared Error", "~", "squared"));
    EXPECT_TRUE(SemanticQuery::compare("beta", ">", "alpha"));
}

TEST(CaveTestCase, QueryAndTemplates)
{
    createRepository();
    // hand-written class taxonomy and shape
    stringToFile(ML_CAVE,
        "regression-metric EXTENDS metric\n"
        "metric EXPECTS symbol\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");
    Note* agents = ai->getNoteByName("Agents");

    auto commit = [&](Note* n, const vector<CaveClaim>& claims) {
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims)) mind->remind().remember(o);
        mind->remind().remember(n->getOutline());
    };
    commit(rmse, {
        CaveClaim::relationship("IS", "regression-metric"),
        CaveClaim::attribute("direction", "lower-is-better"),
        CaveClaim::attribute("price", "10 CZK"),
        CaveClaim::attribute("symbol", "RMSE"),
        CaveClaim::relationship("USES", "ml/mae")});
    commit(mae, {
        CaveClaim::relationship("IS", "regression-metric"),
        CaveClaim::attribute("price", "30 CZK"),
        CaveClaim::relationship("USES", "ai/agents")});

    // template of the class = its expectations + inherited ones
    Outline* ontologyOutline = semantics.addExpectations("regression-metric", {"direction", "USES"});
    ASSERT_NE(nullptr, ontologyOutline);
    mind->remind().remember(ontologyOutline);
    EXPECT_EQ(nullptr, semantics.addExpectations("regression-metric", {"direction"}));
    vector<SemanticExpectation> expected = semantics.getExpectations({CaveClaim::relationship("IS", "regression-metric")});
    ASSERT_EQ(3u, expected.size());
    EXPECT_EQ("direction", expected[0].term);
    EXPECT_EQ("USES", expected[1].term);
    EXPECT_FALSE(expected[1].isAttribute());
    EXPECT_EQ("symbol", expected[2].term);
    EXPECT_EQ("metric", expected[2].clazz);

    // missing expectations (health)
    EXPECT_TRUE(semantics.getMissing(SemanticTarget::of(rmse)).empty());
    vector<SemanticExpectation> missing = semantics.getMissing(SemanticTarget::of(mae));
    ASSERT_EQ(2u, missing.size());
    EXPECT_EQ("direction", missing[0].term);
    EXPECT_EQ("symbol", missing[1].term);

    auto rows = [&](const string& query) {
        SemanticQueryResult r = SemanticQuery::run(semantics, query);
        EXPECT_EQ("", r.error) << query;
        return r.rows;
    };
    using Rows = vector<vector<string>>;

    // class membership incl. sub classes
    EXPECT_EQ((Rows{{"ml/rmse"}, {"ml/mae"}}), rows("?x IS regression-metric"));
    EXPECT_EQ((Rows{{"ml/rmse"}, {"ml/mae"}}), rows("?x IS metric"));
    // relationships, reverse verbs, transitivity
    EXPECT_EQ((Rows{{"ml/mae", "ml/rmse"}, {"ai/agents", "ml/mae"}}), rows("?x USED-BY ?y"));
    EXPECT_EQ((Rows{{"ml/mae"}, {"ai/agents"}}), rows("ml/rmse USES+ ?y"));
    EXPECT_EQ((Rows{{"ml/mae"}, {"ml/rmse"}}), rows("?x USES+ ai/agents"));
    EXPECT_EQ((Rows{{"ml/mae"}, {"ml/rmse"}, {"ai/agents"}}), rows("ai/agents USED-BY* ?x"));
    // attributes and comparisons
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x HAS price < 20"));
    EXPECT_EQ((Rows{{"ml/mae", "30 CZK"}}), rows("?x HAS price: ?p, ?p >= 20 CZK"));
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x HAS direction: Lower-Is-Better"));
    EXPECT_EQ((Rows{{"ml/mae"}}), rows("?x IS regression-metric, NOT ?x HAS direction"));
    // join across premises
    EXPECT_EQ((Rows{{"ml/rmse", "ml/mae", "30 CZK"}}), rows("?x USES ?y, ?y HAS price: ?p"));
    // generated facts: structure, links, health
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x LINKS-TO ml/mae"));
    EXPECT_EQ((Rows{{"ml/scorers"}}), rows("ml/rmse CHILD-OF ?parent"));
    EXPECT_EQ((Rows{{"ml/mae", "direction"}, {"ml/mae", "symbol"}}), rows("?x HAS mf/missing: ?what"));
    EXPECT_EQ(2u, rows("?n IN ml, ?n IS regression-metric").size());

    // errors
    EXPECT_NE("", SemanticQuery::run(semantics, "?x").error);
    EXPECT_NE("", SemanticQuery::run(semantics, "?p > 10, ?x HAS price: ?p").error);
    EXPECT_NE("", SemanticQuery::run(semantics, "?x ?verb ?y").error);
    // verbs are normalized
    EXPECT_EQ(rows("?x USED-BY ?y"), rows("?x used-by ?y"));

    // suggestions are derived from the repository
    vector<pair<string,string>> suggestions = SemanticQuery::suggestions(semantics);
    ASSERT_FALSE(suggestions.empty());
    EXPECT_EQ("?x HAS mf/missing: ?what", suggestions[0].second);
    bool hasClass{false};
    for(const auto& s:suggestions) hasClass |= s.second == "?x IS cls/regression-metric";
    EXPECT_TRUE(hasClass);

    // backlinks (RMSE description links MAE)
    bool backlink{false};
    for(const SemanticRow& r:semantics.getIncomingRows(SemanticTarget::of(mae))) {
        backlink |= r.claim.verb == Semantics::VERB_LINKED_FROM && r.target.note == rmse;
    }
    EXPECT_TRUE(backlink);

    // class definition lists its instances
    Note* definition = ontologyOutline->getNoteByName("regression-metric");
    ASSERT_NE(nullptr, definition);
    int instances{0};
    for(const SemanticRow& r:semantics.getIncomingRows(SemanticTarget::of(definition))) {
        if(r.claim.verb == Semantics::VERB_HAS_INSTANCE && (r.target.note == rmse || r.target.note == mae)) instances++;
    }
    EXPECT_EQ(2, instances);

    // template survives reload: EXPECTS is persisted in the Ontology
    mind = learnRepository();
    Semantics& reloaded = mind->remind().getSemantics();
    EXPECT_EQ(3u, reloaded.getExpectations({CaveClaim::relationship("IS", "regression-metric")}).size());
    EXPECT_EQ(2u, SemanticQuery::run(reloaded, "?x HAS mf/missing: ?what").rows.size());
    (void)agents;
}

/*
 * Extraction rules (L1), suggestions, anchors - doc-sm/SM_ONTO_MODELING.md
 */

TEST(CaveTestCase, RulesHeaderGrammar)
{
    EXPECT_TRUE(SemanticRules::isAcronymOf("RMSE", "Root Mean Squared Error"));
    EXPECT_TRUE(SemanticRules::isAcronymOf("MSE/MSD", "Mean square error"));
    EXPECT_TRUE(SemanticRules::isAcronymOf("LLM", "Large Language Model"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("Analyst", "domain expert"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("SW", "Torch, Keras"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("X", "Xylophone"));

    bool pointer;
    string base;
    vector<CaveClaim> c = SemanticRules::headerClaims("[Scorers] RMSE: Root Mean Squared Error | RMSD", pointer, base);
    ASSERT_EQ(3u, c.size());
    EXPECT_EQ("abbreviation", c[0].key);
    EXPECT_EQ("RMSE", c[0].value);
    EXPECT_EQ("expansion", c[1].key);
    EXPECT_EQ("Root Mean Squared Error", c[1].value);
    EXPECT_EQ("alias", c[2].key);
    EXPECT_EQ("RMSD", c[2].value);
    EXPECT_FALSE(pointer);
    EXPECT_EQ("RMSE", base);

    c = SemanticRules::headerClaims("RMSE >>>", pointer, base);
    EXPECT_TRUE(c.empty());
    EXPECT_TRUE(pointer);
    EXPECT_EQ("RMSE", base);
    // validator rejects false positives
    EXPECT_TRUE(SemanticRules::headerClaims("Analyst: domain expert", pointer, base).empty());
}

TEST(CaveTestCase, RulesListItems)
{
    vector<string> lines{
        "Ideas:",
        "* [x] book: The Hobbit https://www.amazon.com/hobbit",
        "    * [ ] **map** of Middle-earth",
        "- [ ] concert tickets",
        "    https://tickets.com/x",
        "- [w] not an item",
        "```",
        "- [ ] code, not an item",
        "```"};
    vector<string*> description{};
    for(string& l:lines) description.push_back(&l);
    vector<SemanticListItem> items = SemanticRules::listItems(description);
    ASSERT_EQ(3u, items.size());
    EXPECT_EQ("book: The Hobbit", items[0].label);
    EXPECT_EQ('x', items[0].box);
    EXPECT_EQ((vector<string>{"amazon.com"}), items[0].domains);
    EXPECT_EQ("map of Middle-earth", items[1].label);
    EXPECT_EQ(4u, items[1].indent);
    EXPECT_EQ((vector<string>{"tickets.com"}), items[2].domains);

    map<string,string> keywords{{"book", "book"}, {"tickets", "experience"}, {"board game", "game"}};
    EXPECT_EQ("book", SemanticRules::categorize("Book: Dune", keywords));
    EXPECT_EQ("experience", SemanticRules::categorize("concert tickets", keywords));
    EXPECT_EQ("game", SemanticRules::categorize("a board game for kids", keywords));
    EXPECT_EQ("", SemanticRules::categorize("bookmark", keywords));
    EXPECT_EQ((vector<string>{"Book", "e-book"}), SemanticVocabulary::splitList(" Book, e-book ,"));
}

TEST(CaveTestCase, SuggestionsAreNotFacts)
{
    createRepository();
    stringToFile(ML_CAVE, "metric EXPECTS direction\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* mae = ml->getNoteByName("MAE");
    for(Outline* o:semantics.commit(SemanticTarget::of(mae), {CaveClaim::relationship("IS", "metric")})) mind->remind().remember(o);
    mind->remind().remember(ml);

    CaveClaim direction = CaveClaim::attribute("direction", "lower-is-better");
    direction.contexts.push_back("src:qwen3.5-4b");
    direction.confidence = 91;
    ASSERT_EQ(ml, semantics.suggest("ml/mae", direction, ml));
    // the same statement is never suggested twice
    EXPECT_EQ(nullptr, semantics.suggest("ml/mae", direction, ml));
    mind->remind().remember(ml);

    // persisted w/ provenance and the tag
    EXPECT_NE(string::npos, fileText(ML_CAVE).find("direction: lower-is-better @src:qwen3.5-4b #suggested @ 91%"));

    // not a fact, does not satisfy the template
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x HAS direction: ?d").rows.empty());
    EXPECT_EQ(1u, semantics.getMissing(SemanticTarget::of(mae)).size());
    semantics.setIncludeSuggested(true);
    EXPECT_EQ(1u, SemanticQuery::run(semantics, "?x HAS direction: ?d").rows.size());
    semantics.setIncludeSuggested(false);

    // review: accept > fact
    vector<SemanticSuggestion> suggestions = semantics.getSuggestions();
    ASSERT_EQ(1u, suggestions.size());
    EXPECT_EQ("ml/mae", suggestions[0].subject);
    suggestions[0].frame->claims[suggestions[0].claim].accept();
    semantics.invalidate();
    mind->remind().remember(suggestions[0].outline);
    EXPECT_TRUE(semantics.getSuggestions().empty());
    EXPECT_EQ(1u, SemanticQuery::run(semantics, "?x HAS direction: lower-is-better").rows.size());
    EXPECT_TRUE(semantics.getMissing(SemanticTarget::of(mae)).empty());
    EXPECT_NE(string::npos, fileText(ML_CAVE).find("direction: lower-is-better @src:qwen3.5-4b\n"));

    // review: reject > negation, never suggested again (from any source)
    CaveClaim symbol = CaveClaim::attribute("symbol", "MAE");
    symbol.contexts.push_back("src:tev1");
    semantics.suggest("ml/mae", symbol, ml);
    suggestions = semantics.getSuggestions();
    ASSERT_EQ(1u, suggestions.size());
    suggestions[0].frame->claims[suggestions[0].claim].reject();
    semantics.invalidate();
    symbol.contexts = {"src:wingman"};
    EXPECT_EQ(nullptr, semantics.suggest("ml/mae", symbol, ml));
    EXPECT_TRUE(mae->getSemantics().rejects(symbol));
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x HAS symbol").rows.empty());

    // free entity: the suggestion goes to a foreign frame of the owner O
    ASSERT_EQ(ml, semantics.suggest("person/alice", CaveClaim::relationship("IS", "person"), ml));
    mind->remind().remember(ml);
    mind = learnRepository();
    vector<SemanticSuggestion> reloaded = mind->remind().getSemantics().getSuggestions();
    ASSERT_EQ(1u, reloaded.size());
    EXPECT_EQ("person/alice", reloaded[0].subject);
}

TEST(CaveTestCase, AnchorsClassifyChildren)
{
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* scorers = ml->getNoteByName("Scorers");
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");
    auto commit = [&](Note* n, const vector<CaveClaim>& claims) {
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims)) mind->remind().remember(o);
        mind->remind().remember(n->getOutline());
    };
    commit(scorers, {
        CaveClaim::attribute(Semantics::KEY_CHILDREN_ARE, "objective-metric"),
        CaveClaim::attribute(Semantics::KEY_CHILDREN_CLAIM, "USED-FOR ai/agents"),
        CaveClaim::relationship(Semantics::VERB_EXCLUDES, "ml/mae")});
    // anchor defines its class in the Ontology like IS does (open world)
    EXPECT_TRUE(semantics.getVocabulary().isKnownClass("objective-metric"));
    // class template applies to anchored children
    Outline* ontologyOutline = semantics.addExpectations("objective-metric", {"direction"});
    ASSERT_NE(nullptr, ontologyOutline);
    mind->remind().remember(ontologyOutline);

    vector<CaveClaim> anchored = semantics.getAnchorClaims(rmse);
    ASSERT_EQ(2u, anchored.size());
    EXPECT_EQ("IS", anchored[0].verb);
    EXPECT_EQ("cls/objective-metric", anchored[0].value);
    EXPECT_EQ("USED-FOR", anchored[1].verb);
    EXPECT_EQ("anchor: Scorers", anchored[1].comment);
    EXPECT_TRUE(semantics.getAnchorClaims(mae).empty());

    using Rows = vector<vector<string>>;
    EXPECT_EQ((Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x IS objective-metric").rows);
    EXPECT_EQ((Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x USED-FOR ai/agents").rows);
    EXPECT_EQ((Rows{{"ml/rmse", "direction"}}), SemanticQuery::run(semantics, "?x HAS mf/missing: ?what").rows);
    // navigation: the class lists anchored instances, the object lists anchored subjects
    Note* definition = ontologyOutline->getNoteByName("objective-metric");
    ASSERT_NE(nullptr, definition);
    auto incomingFrom = [&](const SemanticTarget& t, const string& verb) {
        vector<string> subjects{};
        for(const SemanticRow& r:semantics.getIncomingRows(t)) if(r.claim.verb == verb) subjects.push_back(r.claim.value);
        return subjects;
    };
    EXPECT_EQ((vector<string>{"ml/rmse"}), incomingFrom(SemanticTarget::of(definition), "HAS-INSTANCE"));
    SemanticTarget agents = semantics.resolve("ai/agents");
    ASSERT_TRUE(agents.isValid());
    EXPECT_EQ((vector<string>{"ml/rmse"}), incomingFrom(agents, string{Semantics::INCOMING_PREFIX} + "USED-FOR"));
    // derived, not persisted: the .cave holds only the human decision
    EXPECT_EQ(string::npos, fileText(ML_CAVE).find("ml/rmse IS objective-metric"));

    // a pointer N (header grammar) is an ALIAS, not another instance
    for(Outline* o:semantics.commit(SemanticTarget::of(ml), {CaveClaim::attribute(Semantics::KEY_EXTRACT, Semantics::EXTRACT_HEADERS)})) mind->remind().remember(o);
    mind->remind().remember(ml);
    rmse->setName("RMSE >>>");
    semantics.invalidate();
    EXPECT_TRUE(semantics.getAnchorClaims(rmse).empty());
    rmse->setName("RMSE");
    semantics.invalidate();
    ASSERT_EQ(2u, semantics.getAnchorClaims(rmse).size());

    // own negation beats the anchor
    commit(rmse, {CaveClaim::relationship("IS", "objective-metric")});
    rmse->getSemantics().claims[0].negated = true;
    semantics.invalidate();
    ASSERT_EQ(1u, semantics.getAnchorClaims(rmse).size());
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x IS objective-metric").rows.empty());
}

TEST(CaveTestCase, LinkFactsAndMemoryRootLinks)
{
    createRepository();
    stringToFile(REPOSITORY_DIR + "/memory/ml.roc.png", "png");
    stringToFile(REPOSITORY_DIR + "/memory/ml screenshot.png", "png");
    stringToFile(ML_MD, fileText(ML_MD) +
        "## Links <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nVideo https://www.youtube.com/watch?v=1 and [paper](https://arxiv.org/abs/1)."
        "\n![roc](ml.roc.png) ![gone](missing.png) [old](gone.md) [bad](#no-such-note) ![shot](ml%20screenshot.png)"
        "\n");
    // memory-root relative link from a sub directory: ai.md means memory/ai.md
    createDirectory(REPOSITORY_DIR + "/memory/x");
    string deepMd{REPOSITORY_DIR + "/memory/x/deep.md"};
    stringToFile(deepMd,
        "# Deep <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nSee [AI](ai.md)."
        "\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ASSERT_NE(nullptr, outlineByKey(*mind, ML_MD)->getNoteByName("Links"));
    using Rows = vector<vector<string>>;
    EXPECT_EQ((Rows{{"youtube.com"}, {"arxiv.org"}}), SemanticQuery::run(semantics, "ml/links HAS mf/domain: ?d").rows);
    // URL encoded path (Markdown) is decoded
    EXPECT_EQ((Rows{{"ml.roc.png"}, {"ml screenshot.png"}}), SemanticQuery::run(semantics, "ml/links HAS mf/attachment: ?a").rows);
    EXPECT_EQ((Rows{{"missing.png"}, {"gone.md"}, {"#no-such-note"}}), SemanticQuery::run(semantics, "ml/links HAS mf/broken-link: ?b").rows);
    EXPECT_EQ((Rows{{"ai"}}), SemanticQuery::run(semantics, "deep LINKS-TO ?x").rows);
}

TEST(CaveTestCase, ListItemsAliasesAndRejections)
{
    createRepository();
    string giftsMd{REPOSITORY_DIR + "/memory/gifts.md"};
    stringToFile(giftsMd,
        "# Gifts <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nGift ideas."
        "\n## Alice <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nChristmas 2026:"
        "\n* [x] book: Dune https://www.amazon.com/dune"
        "\n    * [x] bookmark"
        "\n* [ ] thermos"
        "\n* [ ] concert tickets"
        "\n");
    stringToFile(REPOSITORY_DIR + "/memory/gifts.cave",
        "gifts IS mf/notebook\n"
        "gifts HAS\n"
        "  extract: list-items\n"
        "  item-class: gift\n"
        "gifts/alice IS mf/note\n"
        "gifts/alice HAS mf/name: Alice\n"
        "gifts/alice HAS children-claim: \"GIFT-FOR person/alice\"\n"
        "person/alice IS person\n"
        "person/alice HAS alias: Ali\n"
        "gift/concert-tickets IS NOT book\n"
        "book HAS keywords: \"book, novel, tickets\"\n"
        "book IS mf/class\n"
        "book HAS class: book\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* gifts = outlineByKey(*mind, giftsMd);
    ASSERT_NE(nullptr, gifts);

    vector<SemanticItem> items = semantics.getItems(gifts);
    ASSERT_EQ(4u, items.size());
    EXPECT_EQ("gift/book-dune", items[0].id);
    EXPECT_EQ("gift/thermos", items[2].id);

    using Rows = vector<vector<string>>;
    auto rows = [&](const string& q) {
        SemanticQueryResult r = SemanticQuery::run(semantics, q);
        EXPECT_EQ("", r.error) << q;
        return r.rows;
    };
    // alias-aware constant, status from the checkbox, anchor claim from the N
    EXPECT_EQ((Rows{{"gift/book-dune"}, {"gift/bookmark"}}), rows("?g GIFT-FOR Ali, ?g HAS status: done"));
    // keyword dictionary + sub item inherits; the rejection beats the rule
    EXPECT_EQ((Rows{{"gift/book-dune"}, {"gift/bookmark"}}), rows("?g IS book"));
    EXPECT_EQ((Rows{{"amazon.com"}}), rows("gift/book-dune HAS mf/domain: ?d"));
    EXPECT_EQ((Rows{{"gift/book-dune"}, {"gift/bookmark"}, {"gift/thermos"}, {"gift/concert-tickets"}}), rows("gifts/alice MENTIONS ?g"));
    // derived entities are always current: no rule output in the .cave
    EXPECT_EQ(string::npos, fileText(REPOSITORY_DIR + "/memory/gifts.cave").find("gift/thermos"));

    // group counts - aggregation by MindForger
    vector<pair<string,size_t>> counts = SemanticQuery::groupCounts(SemanticQuery::run(semantics, "?g IS gift, ?g HAS status: ?s"), 1);
    ASSERT_EQ(2u, counts.size());
    EXPECT_EQ((pair<string,size_t>{"done", 2}), counts[0]);
    EXPECT_EQ((pair<string,size_t>{"todo", 2}), counts[1]);
}

TEST(CaveTestCase, SuggesterRequestsAndValidation)
{
    createRepository();
    stringToFile(ML_CAVE,
        "metric EXPECTS direction\n"
        "metric EXPECTS symbol\n"
        "direction IS mf/attribute\n"
        "direction HAS\n"
        "  key: direction\n"
        "  datatype: enum\n"
        "  values: \"lower-is-better, higher-is-better\"\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* mae = ml->getNoteByName("MAE");
    for(Outline* o:semantics.commit(SemanticTarget::of(mae), {CaveClaim::relationship("IS", "metric")})) mind->remind().remember(o);
    mind->remind().remember(ml);
    SemanticTarget target = SemanticTarget::of(mae);

    // only closed sets are suggested: direction (enum), not symbol (text)
    EXPECT_EQ((vector<string>{"direction"}), SemanticSuggester::suggestableKeys(semantics, target));
    CommandWingmanChat request = SemanticSuggester::missingValuesRequest(semantics, target);
    ASSERT_TRUE(request.isStructured());
    EXPECT_NE(string::npos, request.formatSchema.find("\"enum\":[\"lower-is-better\",\"higher-is-better\",\"unknown\"]"));
    EXPECT_NE(string::npos, request.prompt.find("Title: MAE"));
    EXPECT_NE(string::npos, request.prompt.find("Mean absolute error."));
    // a long multi-byte description is cut at a character boundary (JSON needs valid UTF-8)
    string czech{"x"};  // odd offset: the cut at 1500 bytes falls into a 2-byte character
    for(int i=0; i<1000; i++) czech += "č";
    mae->clearDescription();
    mae->addDescriptionLine(new string{czech});
    CommandWingmanChat cut = SemanticSuggester::missingValuesRequest(semantics, target);
    EXPECT_NO_THROW(nlohmann::json({{"prompt", cut.prompt}}).dump());
    mae->clearDescription();
    mae->addDescriptionLine(new string{"Mean absolute error."});
    EXPECT_NE(string::npos, request.system.find("unknown"));

    // the model's answer is validated against the vocabulary
    CommandWingmanChat answer = request;
    answer.answerMarkdown = "{\"direction\": \"sideways\"}";
    EXPECT_TRUE(SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b").empty());
    answer.answerMarkdown = "{\"direction\": \"unknown\"}";
    EXPECT_TRUE(SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b").empty());
    answer.answerMarkdown = "Sure! {\"direction\": \"lower-is-better\"}";
    EXPECT_EQ(1u, SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b").size());
    vector<SemanticSuggestion> suggestions = semantics.getSuggestions();
    ASSERT_EQ(1u, suggestions.size());
    const CaveClaim& c = suggestions[0].frame->claims[suggestions[0].claim];
    EXPECT_EQ("lower-is-better", c.value);
    EXPECT_EQ((vector<string>{"src:qwen3.5-4b"}), c.contexts);
    EXPECT_EQ(CAVE_CONFIDENCE_UNSPECIFIED, c.confidence);
    // suggested value does not fill the template - nothing more to ask, but still missing
    EXPECT_EQ(2u, semantics.getMissing(target).size());
    EXPECT_TRUE(SemanticSuggester::suggestableKeys(semantics, target).empty());
    EXPECT_TRUE(SemanticSuggester::missingValuesRequest(semantics, target).prompt.empty());

    // list items classification
    string listMd{REPOSITORY_DIR + "/memory/reading.md"};
    stringToFile(listMd,
        "# Reading <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nTo read and watch."
        "\n## Queue <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\n- [ ] book: Dune"
        "\n- [ ] The Matrix"
        "\n- [ ] Foundation"
        "\n");
    stringToFile(REPOSITORY_DIR + "/memory/reading.cave",
        "reading IS mf/notebook\n"
        "reading HAS extract: list-items\n"
        "book IS mf/class\n"
        "book HAS class: book\n"
        "book HAS keywords: \"book, novel\"\n"
        "film IS mf/class\n"
        "film HAS class: film\n"
        "film HAS keywords: \"movie, dvd\"\n");
    mind = learnRepository();
    Semantics& s2 = mind->remind().getSemantics();
    Outline* reading = outlineByKey(*mind, listMd);
    EXPECT_EQ((vector<string>{"book", "film"}), SemanticSuggester::categories(s2));
    vector<SemanticItem> items = SemanticSuggester::uncategorized(s2, reading);
    ASSERT_EQ(2u, items.size());
    EXPECT_EQ("item/the-matrix", items[0].id);
    CommandWingmanChat classify = SemanticSuggester::classifyRequest(s2, items, SemanticSuggester::categories(s2));
    EXPECT_NE(string::npos, classify.formatSchema.find("\"minItems\":2"));
    // examples come from the items categorized by the rules
    EXPECT_NE(string::npos, classify.system.find("\"book: Dune\" -> book"));
    classify.answerMarkdown = "{\"categories\": [\"film\", \"magazine\"]}";
    set<Outline*> changed = SemanticSuggester::applyClassification(s2, items, classify, "qwen3.5:4b");
    ASSERT_EQ(1u, changed.size());
    EXPECT_EQ(reading, *changed.begin());
    s2.setIncludeSuggested(true);
    EXPECT_EQ((vector<vector<string>>{{"item/the-matrix"}}), SemanticQuery::run(s2, "?x IS film").rows);
    s2.setIncludeSuggested(false);
    // suggested items are not offered again
    EXPECT_EQ(1u, SemanticSuggester::uncategorized(s2, reading).size());
}

/*
 * Ontology: look (label, color, icon, ...), documentation, verb semantics, uses
 */

TEST(CaveTestCase, OntologyLookAndDocumentation)
{
    // documentation of a term: first paragraph, enum values, hints for the author skipped
    vector<string> lines{
        "<!-- Describe what direction means:",
        "   the first paragraph is the tooltip -->",
        "Which value of a metric is better.",
        "It depends on the metric.",
        "",
        "- lower-is-better: errors, losses",
        "* `higher-is-better`: accuracy-like scores",
        "",
        "More text which is not the description."};
    vector<string*> text{};
    for(string& l:lines) text.push_back(&l);
    string description{};
    map<string,string> values{};
    SemanticRules::termDocumentation(text, description, values);
    EXPECT_EQ("Which value of a metric is better. It depends on the metric.", description);
    EXPECT_EQ((map<string,string>{{"higher-is-better", "accuracy-like scores"}, {"lower-is-better", "errors, losses"}}), values);
    string legacy{"Defined automatically by the MindForger semantic layer."};
    SemanticRules::termDocumentation({&legacy}, description, values);
    EXPECT_TRUE(description.empty());

    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");
    auto commit = [&](Note* n, const vector<CaveClaim>& claims) {
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims)) mind->remind().remember(o);
        mind->remind().remember(n->getOutline());
    };

    // GIVEN terms defined by their first use (open world)
    commit(rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("PART-OF-SET", "ml/scorers"),
        CaveClaim::attribute("direction", "lower-is-better")});
    Outline* ontologyOutline = outlineByKey(*mind, REPOSITORY_DIR + "/memory/ontology.md");
    ASSERT_NE(nullptr, ontologyOutline);
    Note* verbDefinition = ontologyOutline->getNoteByName("PART-OF-SET");
    ASSERT_NE(nullptr, verbDefinition);
    // THEN the definition has a hint for the author (not a description) and the first use as the example
    EXPECT_NE(string::npos, verbDefinition->getDescriptionAsString().find("<!-- Describe what PART-OF-SET means"));
    const SemanticVocabulary* vocabulary = &semantics.getVocabulary();
    EXPECT_TRUE(vocabulary->getVerb("PART-OF-SET")->description.empty());
    EXPECT_EQ("ml/rmse PART-OF-SET ml/scorers", vocabulary->getVerb("PART-OF-SET")->example);
    EXPECT_EQ("ml/rmse IS cls/metric", vocabulary->getClass("metric")->example);
    EXPECT_EQ("ml/rmse HAS direction: lower-is-better", vocabulary->getAttribute("direction")->example);
    // builtin terms are documented out of the box
    EXPECT_FALSE(vocabulary->getVerb("USES")->description.empty());
    EXPECT_EQ("USES", vocabulary->getVerb("USED-BY")->reverseOf);

    // WHEN the author describes the verb and gives it a look
    string d{"Member of a set of things."};
    verbDefinition->setDescription({new string{d}});
    vector<CaveClaim> claims = verbDefinition->getSemantics().claims;
    // generated definition has the default color - the author changes it
    for(CaveClaim& c:claims) if(c.key == "color") c.value = "#00695c";
    for(const CaveClaim& c:vector<CaveClaim>{
            CaveClaim::attribute("label", "part of set"),
            CaveClaim::attribute("icon", "🧩"),
            CaveClaim::attribute("reverse", "HAS-IN-SET"),
            CaveClaim::attribute("reverse-label", "has in set"),
            CaveClaim::attribute("subject-class", "metric"),
            CaveClaim::attribute("transitive", "true")})
    {
        claims.push_back(c);
    }
    commit(verbDefinition, claims);
    vocabulary = &semantics.getVocabulary();
    const VerbTerm* verb = vocabulary->getVerb("PART-OF-SET");
    ASSERT_NE(nullptr, verb);
    EXPECT_EQ("🧩 part of set", verb->getDisplayName());
    EXPECT_EQ("#00695c", verb->color);
    EXPECT_EQ(d, verb->description);
    EXPECT_EQ("metric", verb->subjectClass);
    EXPECT_TRUE(verb->transitive);
    EXPECT_FALSE(verb->isSymmetric());
    const VerbTerm* reverse = vocabulary->getVerb("HAS-IN-SET");
    ASSERT_NE(nullptr, reverse);
    EXPECT_EQ("has in set", reverse->label);
    EXPECT_EQ("PART-OF-SET", reverse->reverseOf);
    EXPECT_EQ("metric", reverse->objectClass);

    // transitive verb: a query follows its chains
    commit(mae, {CaveClaim::relationship("PART-OF-SET", "ml/rmse")});
    using Rows = vector<vector<string>>;
    Rows rows = SemanticQuery::run(semantics, "?x PART-OF-SET ml/scorers").rows;
    sort(rows.begin(), rows.end());
    EXPECT_EQ((Rows{{"ml/mae"}, {"ml/rmse"}}), rows);

    // classes of a thing: direct first, then super classes
    Note* classDefinition = ontologyOutline->getNoteByName("metric");
    ASSERT_NE(nullptr, classDefinition);
    claims = classDefinition->getSemantics().claims;
    claims.push_back(CaveClaim::attribute("extends", "measure"));
    claims.push_back(CaveClaim::attribute("icon", "📏"));
    commit(classDefinition, claims);
    EXPECT_EQ((vector<string>{"cls/metric", "cls/measure"}), semantics.getClassesOf("ml/rmse"));
    EXPECT_EQ("📏 metric", semantics.getVocabulary().getClass("metric")->getDisplayName());

    // uses of terms - health of the Ontology
    SemanticUses uses = semantics.getUses();
    EXPECT_EQ(2u, uses.verbs["PART-OF-SET"]);
    EXPECT_EQ(1u, uses.classes["metric"]);
    EXPECT_EQ(1u, uses.attributes["direction"]);

    // symmetric verb is its own reverse
    Note* agents = outlineByKey(*mind, AI_MD)->getNoteByName("Agents");
    commit(agents, {CaveClaim::relationship("SIBLING-OF", "ml/rmse")});
    Note* sibling = ontologyOutline->getNoteByName("SIBLING-OF");
    ASSERT_NE(nullptr, sibling);
    claims = sibling->getSemantics().claims;
    claims.push_back(CaveClaim::attribute("symmetric", "true"));
    commit(sibling, claims);
    EXPECT_TRUE(semantics.getVocabulary().getVerb("SIBLING-OF")->isSymmetric());
}

TEST(CaveTestCase, HtmlFactLineOfDefinition)
{
    // definition (Ontology N) shows all its attributes, colors as swatches
    SemanticFrame frame{};
    frame.claims.push_back(CaveClaim::relationship("IS", CAVE_CLASS_VERB));
    frame.claims.push_back(CaveClaim::attribute("color", "#00695c"));
    for(int i=0; i<10; i++) frame.claims.push_back(CaveClaim::attribute("k" + std::to_string(i), "v"));
    ASSERT_TRUE(frame.isDefinition());

    string html{};
    HtmlOutlineRepresentation::factsToHtml(frame, html);
    EXPECT_NE(string::npos, html.find("k9"));
    EXPECT_NE(string::npos, html.find("background-color: #00695c"));
}

TEST(CaveTestCase, OntologySectionsAndLegacyVerbs)
{
    // GIVEN a repository w/o Ontology
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    for(Outline* o:semantics.commit(SemanticTarget::of(rmse), {CaveClaim::relationship("PART-OF-SET", "ml/scorers")})) {
        mind->remind().remember(o);
    }
    // THEN relationships (CAVE verbs) are defined in the Relationships section
    Outline* ontologyOutline = outlineByKey(*mind, REPOSITORY_DIR + "/memory/ontology.md");
    ASSERT_NE(nullptr, ontologyOutline);
    EXPECT_NE(nullptr, ontologyOutline->getNoteByName(Semantics::SECTION_RELATIONSHIPS));
    EXPECT_EQ(nullptr, ontologyOutline->getNoteByName(Semantics::SECTION_RELATIONSHIPS_LEGACY));

    // GIVEN an Ontology w/ the legacy Verbs section
    createRepository();
    stringToFile(REPOSITORY_DIR + "/memory/ontology.md",
        "# Ontology <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\n\n# Verbs <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\n\n# Classes <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\n");
    mind = learnRepository();
    Semantics& legacy = mind->remind().getSemantics();
    rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    for(Outline* o:legacy.commit(SemanticTarget::of(rmse), {CaveClaim::relationship("PART-OF-SET", "ml/scorers")})) {
        mind->remind().remember(o);
    }
    // THEN a new relationship goes to the Verbs section - no second section
    ontologyOutline = outlineByKey(*mind, REPOSITORY_DIR + "/memory/ontology.md");
    ASSERT_NE(nullptr, ontologyOutline);
    EXPECT_EQ(nullptr, ontologyOutline->getNoteByName(Semantics::SECTION_RELATIONSHIPS));
    const vector<Note*>& notes = ontologyOutline->getNotes();
    auto verb = find_if(notes.begin(), notes.end(), [](Note* n) { return n->getName() == "PART-OF-SET"; });
    ASSERT_NE(notes.end(), verb);
    ASSERT_NE(notes.begin(), verb);
    EXPECT_EQ(string{Semantics::SECTION_RELATIONSHIPS_LEGACY}, (*(verb-1))->getName());
}

/*
 * Questions: natural language > queries (Recall by Semantics > Ask)
 */

TEST(CaveTestCase, QuestionsToQueries)
{
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    for(Outline* o:semantics.commit(SemanticTarget::of(rmse), {
            CaveClaim::relationship("IS", "objective-metric"),
            CaveClaim::relationship("USES", "ml/mae")}))
    {
        mind->remind().remember(o);
    }
    mind->remind().remember(rmse->getOutline());

    using Rows = vector<vector<string>>;
    // names are facts: things by (a part of) their name
    EXPECT_EQ((Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x HAS mf/name ~ rms").rows);

    // constants may be exact names of Notebooks and Notes
    EXPECT_EQ("ml/rmse", semantics.canonical("rmse"));
    EXPECT_EQ("unknown thing", semantics.canonical("unknown thing"));
    EXPECT_EQ((Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x USES \"MAE\"").rows);

    // the request: Ontology, targets (the IDs Wingman can't know), examples - no Note text
    CommandWingmanChat request = SemanticSuggester::questionRequest(semantics, "Which metrics do I know?");
    EXPECT_NE(string::npos, request.prompt.find("- objective-metric"));
    EXPECT_NE(string::npos, request.prompt.find("- ml/mae: MAE"));
    EXPECT_NE(string::npos, request.prompt.find("Question: Which metrics do I know?"));
    EXPECT_NO_THROW(nlohmann::json::parse(request.formatSchema));

    // the answer: queries run by MindForger, a broken one says why
    CommandWingmanChat answer = request;
    answer.answerMarkdown =
        "{\"queries\": [{\"query\": \"?x IS objective-metric\", \"why\": \"metrics\"}, {\"query\": \"?x FOO\", \"why\": \"bad\"}]}";
    vector<SemanticAnswer> answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(2u, answers.size());
    EXPECT_EQ("metrics", answers[0].why);
    EXPECT_EQ((Rows{{"ml/rmse"}}), answers[0].result.rows);
    EXPECT_FALSE(answers[1].result.error.empty());

    // cloud (OpenAI, OpenRouter): structured output w/o temperature - reasoning models reject anything but the default
    nlohmann::json cloud = nlohmann::json::parse(OpenAiWingman::chatRequest("gpt-6-luna", request));
    EXPECT_TRUE(cloud.contains("response_format"));
    EXPECT_FALSE(cloud.contains("temperature"));

    // retry: failed queries go back w/ their errors
    CommandWingmanChat retry = SemanticSuggester::questionRequest(semantics, "Which metrics do I know?", {answers[1]});
    EXPECT_NE(string::npos, retry.prompt.find("- ?x FOO  ERROR: "));

    // placeholder brackets are unwrapped, comparisons stay
    answer.answerMarkdown = "{\"queries\": [{\"query\": \"?x IS <objective-metric>, ?x HAS mf/reads < 1000\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(1u, answers.size());
    EXPECT_EQ("?x IS objective-metric, ?x HAS mf/reads < 1000", answers[0].query);
    EXPECT_EQ((Rows{{"ml/rmse"}}), answers[0].result.rows);

    // a made up term is an error too - the retry says which one
    answer.answerMarkdown =
        "{\"queries\": [{\"query\": \"?x HAS attribute: ?v\", \"why\": \"\"}, {\"query\": \"?x IS rmse WHERE ?x USES ml/mae\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(2u, answers.size());
    EXPECT_NE(string::npos, answers[0].result.error.find("unknown attribute 'attribute'"));
    EXPECT_FALSE(answers[1].result.error.empty());
    // an attribute used as a relationship says how to write it
    answer.answerMarkdown = "{\"queries\": [{\"query\": \"?x mf/reads 1\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(1u, answers.size());
    EXPECT_NE(string::npos, answers[0].result.error.find("is an attribute - use ?x HAS mf/reads: <value>"));
    // Notebooks w/ semantic memory and an example restricting a question to one of them
    EXPECT_NE(string::npos, request.prompt.find("- ml: Machine Learning"));
    EXPECT_NE(string::npos, request.prompt.find("A: ?x IN ml, ?x HAS mf/domain: arxiv.org"));
    // examples are questions > queries w/ the user's own terms
    EXPECT_NE(string::npos, request.prompt.find("A: ?x IS objective-metric"));

    answer.answerMarkdown = "I cannot answer.";
    EXPECT_TRUE(SemanticSuggester::questionAnswers(semantics, answer).empty());
}
