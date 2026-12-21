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
#include "../../../src/mind/semantics/cave_id.h"
#include "../../../src/mind/semantics/semantic_query.h"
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
 * Semantics: persistence, identity, system/incoming claims, open world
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

    // THEN claims are normalized, system keys rejected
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

    // system relationships of RMSE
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
    EXPECT_EQ(Semantics::VERB_LINKED_FROM, incoming[1].claim.verb);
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
    // system facts: structure, links, health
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
    for(const auto& s:suggestions) hasClass |= s.second == "?x IS regression-metric";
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
