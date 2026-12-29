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
#include <clocale>
#include <memory>
#include <string>

#ifndef _WIN32
  #include <sys/stat.h>
#endif

#include <gtest/gtest.h>

#include "../../../src/gear/file_utils.h"
#include "../../../src/install/installer.h"
#include "../../../src/mind/mind.h"
#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/semantics/cave_id.h"
#include "../../../src/mind/semantics/semantic_completion.h"
#include "../../../src/mind/semantics/semantic_diagram.h"
#include "../../../src/mind/semantics/semantic_ner.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/mind/semantics/semantic_rules.h"
#include "../../../src/mind/semantics/semantic_suggester.h"
#include "../../../src/mind/semantics/wikidata.h"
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
    stringToFile(
        ML_MD,
        "# Machine Learning <!-- Metadata: type: Outline; created: 2026-12-20 "
        "06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: "
        "2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nML notebook."
        "\n## Scorers <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: "
        "1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nScorers."
        "\n### RMSE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nRoot mean squared error, see [MAE](#mae)."
        "\n### MAE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nMean absolute error."
        "\n");
    stringToFile(
        AI_MD,
        "# Artificial Intelligence <!-- Metadata: type: Outline; created: 2026-12-20 "
        "06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: "
        "2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nAI notebook."
        "\n## Agents <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: "
        "1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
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
    EXPECT_EQ(
        "rmse-root-mean-squared-error", CaveId::slug("RMSE: Root Mean Squared Error"));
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

TEST(CaveTestCase, ParseColorWithoutQuotes)
{
    // GIVEN
    m8r::CaveClaim color{}, tagged{}, claim{};

    // WHEN
    bool colorParsed = m8r::CaveParser::parseAttribute("color: #ffff00", color);
    bool taggedParsed =
        m8r::CaveParser::parseAttribute("color: #2E7D32 #draft ; green", tagged);

    // THEN
    ASSERT_TRUE(colorParsed);
    EXPECT_EQ("#ffff00", color.value);
    EXPECT_TRUE(color.tags.empty());
    ASSERT_TRUE(taggedParsed);
    EXPECT_EQ("#2E7D32", tagged.value);
    EXPECT_EQ(std::vector<std::string>{"draft"}, tagged.tags);
    EXPECT_EQ("green", tagged.comment);
    // it is written in quotes, so that the file is a valid CAVE
    EXPECT_EQ("color: \"#ffff00\"", m8r::CaveWriter::toPayload(color));
    // tag after a value is still a tag, and tag is not a value
    ASSERT_TRUE(m8r::CaveParser::parseAttribute("price: 10 #ffff00", claim));
    EXPECT_EQ("10", claim.value);
    EXPECT_EQ(std::vector<std::string>{"ffff00"}, claim.tags);
    EXPECT_FALSE(m8r::CaveParser::parseAttribute("color: #draft", claim));
    EXPECT_FALSE(m8r::CaveParser::parseRelationship("USES #ffff00", claim));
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
    EXPECT_EQ("say \"hi\"", CaveWriter::formatValue("say \"hi\""));
    EXPECT_EQ("\"\"\"hi\"\"\"", CaveWriter::formatValue("\"hi\""));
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
            EXPECT_NE(
                reparsed[i].claims.end(),
                find(reparsed[i].claims.begin(), reparsed[i].claims.end(), c));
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
    stringToFile(
        AI_MD,
        "# AI <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; "
        "importance: 0/5; urgency: 0/5; -->"
        "\n## Agents <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: "
        "3; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; id: "
        "y10; -->"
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
    Outline* ontologyOutline =
        outlineByKey(*mind, REPOSITORY_DIR + "/memory/mindforger-ontology.md");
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
    EXPECT_TRUE(
        mind->remind().getSemantics().getVocabulary().isKnownVerb("IS-CHEAPER-THAN"));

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
    EXPECT_NE(
        string::npos,
        cave.find("ml/gone HAS\n  mf/name: Deleted Note\n  mf/detached: true"));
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

    semantics.commit(
        SemanticTarget::of(rmse), {CaveClaim::relationship("USES", "ml/mae")});
    mind->remind().remember(ml);

    // generated relationships of RMSE
    vector<SemanticRow> rels = semantics.getSystemRows(SemanticTarget::of(rmse), false);
    auto has = [&rels](const string& verb, const Note* n) {
        for(const SemanticRow& r:rels)
            if(r.claim.verb == verb && r.target.note == n) return true;
        return false;
    };
    EXPECT_TRUE(has("CHILD-OF", scorers));
    EXPECT_TRUE(has("NEXT", mae));
    EXPECT_TRUE(has("LINKS-TO", mae));
    EXPECT_FALSE(has("PREVIOUS", scorers));

    vector<SemanticRow> scorersRels =
        semantics.getSystemRows(SemanticTarget::of(scorers), false);
    int children{0};
    for(const SemanticRow& r:scorersRels) if(r.claim.verb=="PARENT-OF") children++;
    EXPECT_EQ(2, children);

    vector<SemanticRow> attrs = semantics.getSystemRows(SemanticTarget::of(ml), true);
    bool hasPath{false};
    for(const SemanticRow& r:attrs)
        hasPath |= r.claim.key == "mf/path" && r.claim.value == ML_MD;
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
    semantics.commit(
        SemanticTarget::of(rmse), {CaveClaim::attribute("price", "1 CZK")});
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
    EXPECT_TRUE(
        m8r::isFile(CaveOutlineRepresentation::sidecarPath(ml->getKey()).c_str()));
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
    // GIVEN / WHEN / THEN names get the prefix once, generated classes keep their own
    // one
    EXPECT_EQ("cls/laptop", CaveId::classId("laptop"));
    EXPECT_EQ("cls/laptop", CaveId::classId("cls/laptop"));
    EXPECT_EQ("mf/note", CaveId::classId("mf/note"));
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

    // THEN the class can be defined, although there is such a Notebook
    Note* definition = semantics.define(TermId{TermKind::CLASS, "ai"});
    ASSERT_NE(nullptr, definition);
    mind->remind().remember(definition->getOutline());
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
    EXPECT_EQ(ThingKind::LIST_ITEM, semantics.getKind("gift/thermos"));
    EXPECT_EQ(ThingKind::FREE_ENTITY, semantics.getKind("person/alice"));
    EXPECT_EQ(ThingKind::MISSING, semantics.getKind("ml/gone"));
}

TEST(CaveTestCase, ReservedNotebookId)
{
    // GIVEN Notebooks named like the prefixes of classes and of the generated
    // vocabulary
    createRepository();
    string clsMd = REPOSITORY_DIR + "/memory/cls.md";
    string mfMd = REPOSITORY_DIR + "/memory/mf.md";
    stringToFile(clsMd, "# Classes\n\n## Laptop\ntext\n");
    stringToFile(mfMd, "# MindForger\n\n## Note\ntext\n");

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // THEN their IDs can't be mistaken for classes
    EXPECT_EQ(
        0u,
        semantics.getId(SemanticTarget::of(outlineByKey(*mind, clsMd))).find("cls--"));
    EXPECT_EQ(
        0u,
        semantics.getId(SemanticTarget::of(outlineByKey(*mind, mfMd))).find("mf--"));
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
    SemanticQueryResult r =
        SemanticQuery::run(semantics, "?x HAS mf/name: ?n, ?x IN ?o, ?x HAS owner: ?w");

    // THEN an attribute value is not a thing, but a reference is
    EXPECT_EQ((vector<string>{"x", "n", "o", "w"}), r.variables);
    EXPECT_EQ((vector<bool>{true, false, true, true}), r.things);
}

TEST(CaveTestCase, HtmlFactLine)
{
    SemanticFrame frame{};
    frame.claims.push_back(CaveClaim::attribute("price", "10 <b>CZK</b>"));
    frame.claims.push_back(CaveClaim::relationship("USES", "ui"));
    frame.claims.push_back(CaveClaim::attribute("color", "#00695c"));
    for(int i = 0; i < 10; i++)
        frame.claims.push_back(CaveClaim::attribute("k" + std::to_string(i), "v"));

    string html{};
    HtmlOutlineRepresentation::factsToHtml(frame, html);

    // attributes only, escaped, limited, colors as swatches
    EXPECT_NE(string::npos, html.find("<b>price</b>: 10 &lt;b&gt;CZK&lt;/b&gt;"));
    EXPECT_EQ(string::npos, html.find("USES"));
    EXPECT_NE(string::npos, html.find("background-color: #00695c"));
    EXPECT_NE(string::npos, html.find("k2"));
    EXPECT_EQ(string::npos, html.find("k3"));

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
    // regular expressions: case and diacritics are ignored
    EXPECT_TRUE(SemanticQuery::compare("How to sleep?", "~~", "^(how|why) .*[?]$"));
    EXPECT_FALSE(SemanticQuery::compare("Somehow", "~~", "^how"));
    EXPECT_TRUE(SemanticQuery::compare("Říjen 2026", "~~", "říjen \\d{4}"));
    EXPECT_TRUE(SemanticQuery::compare("RIJEN", "~~", "^[ř]íj"));
    EXPECT_FALSE(SemanticQuery::compare("a(", "~~", "a("));
}

/**
 * @brief Repository w/ Notes of the given names in the ML Notebook.
 */
unique_ptr<Mind> learnRepositoryWithNotes(const vector<string>& names)
{
    createRepository();
    string md{"# Machine Learning\n\n"};
    for(const string& name:names) md += "## " + name + "\nText.\n\n";
    stringToFile(ML_MD, md);
    return learnRepository();
}

TEST(CaveTestCase, QueryMatchesNames)
{
    // GIVEN
    unique_ptr<Mind> mind = learnRepositoryWithNotes(
        {"Boosting in general and how it is related to bagging", "XGBoost",
         "Gradient Boosting", "Učení", "Sleep"});
    Semantics& semantics = mind->remind().getSemantics();
    auto names = [&](const string& query) {
        SemanticQueryResult r = SemanticQuery::run(semantics, query);
        EXPECT_EQ("", r.error) << query;
        vector<string> result{};
        for(const auto& row:r.rows)
            result.push_back(semantics.resolve(row[0]).getName());
        return result;
    };
    using Names = vector<string>;

    // WHEN / THEN names w/ more, rare words and short names are the first ones
    const Names ranked{
        "Gradient Boosting", "XGBoost",
        "Boosting in general and how it is related to bagging"};
    EXPECT_EQ(ranked, names("?x MATCHES \"gradient boosting xgboost\""));
    // AND quotes and case of the keyword do not matter, diacritics neither
    EXPECT_EQ(ranked, names("?x matches gradient boosting XGBOOST"));
    EXPECT_EQ((Names{"Učení"}), names("?x MATCHES uceni"));
    EXPECT_EQ((Names{"Učení"}), names("?x MATCHES UČENÍ"));
    EXPECT_TRUE(names("?x MATCHES kubernetes").empty());
    EXPECT_TRUE(names("?x MATCHES \"?!\"").empty());
    // AND the order is kept by joins, also when MATCHES is not the first premise
    EXPECT_EQ(
        ranked,
        names("?x IS mf/note, ?x IN ?o, ?x MATCHES \"gradient boosting xgboost\""));
    EXPECT_EQ(
        (Names{"XGBoost"}),
        names("?x MATCHES \"gradient boosting xgboost\", ?x HAS mf/name ~~ ^xg"));
    // AND it can be negated
    EXPECT_EQ(
        (Names{"Učení"}),
        names("?x HAS mf/name ~~ \"^(učení|sleep)$\", NOT ?x MATCHES sleep"));

    // WHEN / THEN only MATCHES orders rows
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x MATCHES sleep").ranked);
    EXPECT_FALSE(SemanticQuery::run(semantics, "?x IS mf/note").ranked);
    EXPECT_FALSE(
        SemanticQuery::run(semantics, "?x IS mf/note, NOT ?x MATCHES sleep").ranked);
    // AND missing words are explained, the keyword is not an unknown relationship
    EXPECT_NE(
        string::npos,
        SemanticQuery::run(semantics, "?x MATCHES \"\"").error.find("words expected"));
    EXPECT_EQ(
        "",
        SemanticQuery::unknownTerm(
            semantics.getVocabulary(), "?x MATCHES \"sleep well\""));
}

TEST(CaveTestCase, QueryRegularExpressions)
{
    // GIVEN names, one of them is the worst case of backtracking
    const string longName(5000, 'a');
    unique_ptr<Mind> mind =
        learnRepositoryWithNotes({"How to sleep?", "Why, 2026", "Sleep", longName});
    Semantics& semantics = mind->remind().getSemantics();
    using Rows = vector<vector<string>>;

    // WHEN / THEN inline, w/ a comma in quotes and on a bound variable
    EXPECT_EQ(
        (Rows{{"ml/how-to-sleep"}, {"ml/why-2026"}}),
        SemanticQuery::run(semantics, "?x HAS mf/name ~~ \"^(how|why)\"").rows);
    EXPECT_EQ(
        (Rows{{"ml/why-2026"}}),
        SemanticQuery::run(semantics, "?x HAS mf/name ~~ \"[0-9]{2,4}\"").rows);
    EXPECT_EQ(
        (Rows{{"ml/sleep", "Sleep"}}),
        SemanticQuery::run(semantics, "?x HAS mf/name: ?n, ?n ~~ ^sleep").rows);

    // WHEN / THEN an invalid one is an error
    SemanticQueryResult invalid =
        SemanticQuery::run(semantics, "?x HAS mf/name ~~ \"(how\"");
    EXPECT_NE(string::npos, invalid.error.find("invalid regular expression '(how'"));

    // WHEN / THEN an expression which would take forever ends, it finds nothing or it
    // is refused
    const auto begin = chrono::steady_clock::now();
    EXPECT_TRUE(
        SemanticQuery::run(semantics, "?x HAS mf/name ~~ \"(a+)+[!]$\"").rows.empty());
    EXPECT_LT(chrono::steady_clock::now() - begin, chrono::seconds{30});
}

TEST(CaveTestCase, QuestionSendsMatchingNames)
{
    // GIVEN more matching Notes than what can be sent, one w/ a long name
    vector<string> notes{"Unrelated"};
    for(size_t i=0; i<SemanticSuggester::QUESTION_NAMES + 10; i++)
        notes.push_back("Boosting " + std::to_string(1000 + i));
    notes.push_back("Kubernetes " + string(500, 'x'));
    unique_ptr<Mind> mind = learnRepositoryWithNotes(notes);
    Semantics& semantics = mind->remind().getSemantics();
    const string question{"What do I know about \"boosting\"?"};

    // WHEN Wingman is asked for words
    CommandWingmanChat words = SemanticSuggester::questionWordsRequest(question);

    // THEN only the question is sent
    EXPECT_NE(string::npos, words.prompt.find("Question: " + question));
    EXPECT_EQ(string::npos, words.prompt.find("Boosting 1000"));
    EXPECT_NO_THROW(nlohmann::json::parse(words.formatSchema));

    // WHEN / THEN its answer is safe to be a part of a query
    words.answerMarkdown = "{\"words\": [\"Boosting\", \"k8s, \\\"x\\\"\", 1]}";
    EXPECT_EQ("boosting k8s x", SemanticSuggester::questionWords(question, words));
    // AND words of the question are used if there are none
    for(const char* answer:{"{\"words\": []}", "I cannot answer."}) {
        words.answerMarkdown = answer;
        EXPECT_EQ(
            "what do i know about boosting",
            SemanticSuggester::questionWords(question, words));
    }

    // WHEN / THEN the best matching names are sent w/ their IDs, at most the limit
    string prompt =
        SemanticSuggester::questionRequest(semantics, question, "boosting").prompt;
    EXPECT_NE(string::npos, prompt.find("- ml/boosting-1000: Boosting 1000\n"));
    EXPECT_EQ(string::npos, prompt.find("Unrelated"));
    size_t sent{0};
    for(size_t p=prompt.find(": Boosting "); p!=string::npos;
        p=prompt.find(": Boosting ", p+1))
        sent++;
    EXPECT_EQ(size_t{SemanticSuggester::QUESTION_NAMES}, sent);
    // AND long names are cut
    prompt =
        SemanticSuggester::questionRequest(semantics, question, "kubernetes").prompt;
    EXPECT_NE(string::npos, prompt.find("Kubernetes xxx"));
    EXPECT_EQ(string::npos, prompt.find(string(101, 'x')));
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
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims))
            mind->remind().remember(o);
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
    Outline* ontologyOutline =
        semantics.addExpectations("regression-metric", {"direction", "USES"});
    ASSERT_NE(nullptr, ontologyOutline);
    mind->remind().remember(ontologyOutline);
    EXPECT_EQ(nullptr, semantics.addExpectations("regression-metric", {"direction"}));
    vector<SemanticExpectation> expected =
        semantics.getExpectations({CaveClaim::relationship("IS", "regression-metric")});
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
    EXPECT_EQ(
        (Rows{{"ml/mae", "ml/rmse"}, {"ai/agents", "ml/mae"}}), rows("?x USED-BY ?y"));
    EXPECT_EQ((Rows{{"ml/mae"}, {"ai/agents"}}), rows("ml/rmse USES+ ?y"));
    EXPECT_EQ((Rows{{"ml/mae"}, {"ml/rmse"}}), rows("?x USES+ ai/agents"));
    EXPECT_EQ(
        (Rows{{"ml/mae"}, {"ml/rmse"}, {"ai/agents"}}), rows("ai/agents USED-BY* ?x"));
    // attributes and comparisons
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x HAS price < 20"));
    EXPECT_EQ((Rows{{"ml/mae", "30 CZK"}}), rows("?x HAS price: ?p, ?p >= 20 CZK"));
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x HAS direction: Lower-Is-Better"));
    EXPECT_EQ(
        (Rows{{"ml/mae"}}), rows("?x IS regression-metric, NOT ?x HAS direction"));
    // join across premises
    EXPECT_EQ(
        (Rows{{"ml/rmse", "ml/mae", "30 CZK"}}), rows("?x USES ?y, ?y HAS price: ?p"));
    // generated facts: structure, links, health
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x LINKS-TO ml/mae"));
    EXPECT_EQ((Rows{{"ml/scorers"}}), rows("ml/rmse CHILD-OF ?parent"));
    EXPECT_EQ(
        (Rows{{"ml/mae", "direction"}, {"ml/mae", "symbol"}}),
        rows("?x HAS mf/missing: ?what"));
    EXPECT_EQ(2u, rows("?n IN ml, ?n IS regression-metric").size());

    // errors
    EXPECT_NE("", SemanticQuery::run(semantics, "?x").error);
    EXPECT_NE("", SemanticQuery::run(semantics, "?p > 10, ?x HAS price: ?p").error);
    EXPECT_NE("", SemanticQuery::run(semantics, "?x ?verb ?y").error);
    // a query over the time limit is stopped: an error, never incomplete rows
    for(const char* query:{"?x IS metric", "?x USES+ ?y"}) {
        SemanticQueryResult stopped = SemanticQuery::run(semantics, query, 0);
        EXPECT_NE(string::npos, stopped.error.find("takes too long")) << query;
        EXPECT_TRUE(stopped.rows.empty()) << query;
    }
    // verbs are normalized
    EXPECT_EQ(rows("?x USED-BY ?y"), rows("?x used-by ?y"));
    // keywords are case insensitive
    EXPECT_EQ((Rows{{"ml/rmse"}}), rows("?x has price < 20"));
    EXPECT_EQ(
        (Rows{{"ml/mae"}}), rows("?x is regression-metric, not ?x has direction"));

    // query which finds the uses of a term
    EXPECT_EQ(2u, rows(SemanticQuery::usesOf(TermKind::ATTRIBUTE, "price")).size());
    EXPECT_EQ(
        2u, rows(SemanticQuery::usesOf(TermKind::CLASS, "regression-metric")).size());
    EXPECT_EQ(rows("?x USES ?y"), rows(SemanticQuery::usesOf(TermKind::VERB, "USES")));

    // explanation of an empty result
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    EXPECT_EQ(
        "",
        SemanticQuery::unknownTerm(
            vocabulary, "?x has price: ?p, ?p > 10, \"R square\" IS ?c"));
    EXPECT_NE(
        string::npos,
        SemanticQuery::unknownTerm(vocabulary, "?x HAS prize")
            .find("attribute 'prize'"));
    EXPECT_NE(
        string::npos,
        SemanticQuery::unknownTerm(vocabulary, "?x IS metrik").find("class 'metrik'"));
    EXPECT_NE(
        string::npos,
        SemanticQuery::unknownTerm(vocabulary, "?x price 10").find("is an attribute"));
    EXPECT_NE(
        string::npos,
        SemanticQuery::unknownTerm(vocabulary, "?x EATS ?y")
            .find("relationship type 'EATS'"));

    // suggestions are derived from the repository
    vector<pair<string,string>> suggestions = SemanticQuery::suggestions(semantics);
    ASSERT_FALSE(suggestions.empty());
    EXPECT_EQ("?x HAS mf/missing: ?what", suggestions[0].second);
    bool hasClass{false};
    for(const auto& s:suggestions)
        hasClass |= s.second == "?x IS cls/regression-metric";
    EXPECT_TRUE(hasClass);

    // backlinks (RMSE description links MAE)
    bool backlink{false};
    for(const SemanticRow& r:semantics.getIncomingRows(SemanticTarget::of(mae))) {
        backlink |=
            r.claim.verb == Semantics::VERB_LINKED_FROM && r.target.note == rmse;
    }
    EXPECT_TRUE(backlink);

    // class definition lists its instances
    Note* definition = ontologyOutline->getNoteByName("regression-metric");
    ASSERT_NE(nullptr, definition);
    int instances{0};
    for(const SemanticRow& r:semantics.getIncomingRows(SemanticTarget::of(definition)))
    {
        if(r.claim.verb == Semantics::VERB_HAS_INSTANCE
           && (r.target.note == rmse || r.target.note == mae))
            instances++;
    }
    EXPECT_EQ(2, instances);

    // template survives reload: EXPECTS is persisted in the Ontology
    mind = learnRepository();
    Semantics& reloaded = mind->remind().getSemantics();
    EXPECT_EQ(
        3u,
        reloaded.getExpectations({CaveClaim::relationship("IS", "regression-metric")})
            .size());
    EXPECT_EQ(2u, SemanticQuery::run(reloaded, "?x HAS mf/missing: ?what").rows.size());
    (void)agents;
}

/*
 * Extraction rules (L1), suggestions, anchors -
 * skunkworks/semantic-memory/SM_ONTO_MODELING.md
 */

TEST(CaveTestCase, RulesHeaderGrammar)
{
    EXPECT_TRUE(SemanticRules::isAcronymOf("RMSE", "Root Mean Squared Error"));
    EXPECT_TRUE(SemanticRules::isAcronymOf("MSE/MSD", "Mean square error"));
    EXPECT_TRUE(SemanticRules::isAcronymOf("LLM", "Large Language Model"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("Analyst", "domain expert"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("SW", "Torch, Keras"));
    EXPECT_FALSE(SemanticRules::isAcronymOf("X", "Xylophone"));

    bool shortcut;
    string base;
    vector<CaveClaim> c = SemanticRules::headerClaims(
        "[Scorers] RMSE: Root Mean Squared Error | RMSD", shortcut, base);
    ASSERT_EQ(3u, c.size());
    EXPECT_EQ("abbreviation", c[0].key);
    EXPECT_EQ("RMSE", c[0].value);
    EXPECT_EQ("expansion", c[1].key);
    EXPECT_EQ("Root Mean Squared Error", c[1].value);
    EXPECT_EQ("alias", c[2].key);
    EXPECT_EQ("RMSD", c[2].value);
    EXPECT_FALSE(shortcut);
    EXPECT_EQ("RMSE", base);

    c = SemanticRules::headerClaims("RMSE >>>", shortcut, base);
    EXPECT_TRUE(c.empty());
    EXPECT_TRUE(shortcut);
    EXPECT_EQ("RMSE", base);
    // validator rejects false positives
    EXPECT_TRUE(
        SemanticRules::headerClaims("Analyst: domain expert", shortcut, base).empty());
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

    map<string, string> keywords{
        {"book", "book"}, {"tickets", "experience"}, {"board game", "game"}};
    EXPECT_EQ("book", SemanticRules::categorize("Book: Dune", keywords));
    EXPECT_EQ("experience", SemanticRules::categorize("concert tickets", keywords));
    EXPECT_EQ("game", SemanticRules::categorize("a board game for kids", keywords));
    EXPECT_EQ("", SemanticRules::categorize("bookmark", keywords));
    EXPECT_EQ(
        (vector<string>{"Book", "e-book"}),
        SemanticVocabulary::splitList(" Book, e-book ,"));
}

TEST(CaveTestCase, SuggestionsAreNotFacts)
{
    createRepository();
    stringToFile(ML_CAVE, "metric EXPECTS direction\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* mae = ml->getNoteByName("MAE");
    for(Outline* o:semantics.commit(
            SemanticTarget::of(mae), {CaveClaim::relationship("IS", "metric")}))
        mind->remind().remember(o);
    mind->remind().remember(ml);

    CaveClaim direction = CaveClaim::attribute("direction", "lower-is-better");
    direction.contexts.push_back("src:qwen3.5-4b");
    direction.confidence = 91;
    ASSERT_EQ(ml, semantics.suggest("ml/mae", direction, ml));
    // the same statement is never suggested twice
    EXPECT_EQ(nullptr, semantics.suggest("ml/mae", direction, ml));
    mind->remind().remember(ml);

    // persisted w/ provenance and the tag
    EXPECT_NE(
        string::npos,
        fileText(ML_CAVE).find(
            "direction: lower-is-better @src:qwen3.5-4b #suggested @ 91%"));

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
    EXPECT_EQ(
        1u,
        SemanticQuery::run(semantics, "?x HAS direction: lower-is-better").rows.size());
    EXPECT_TRUE(semantics.getMissing(SemanticTarget::of(mae)).empty());
    EXPECT_NE(
        string::npos,
        fileText(ML_CAVE).find("direction: lower-is-better @src:qwen3.5-4b\n"));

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
    ASSERT_EQ(
        ml,
        semantics.suggest("person/alice", CaveClaim::relationship("IS", "person"), ml));
    mind->remind().remember(ml);
    mind = learnRepository();
    vector<SemanticSuggestion> reloaded =
        mind->remind().getSemantics().getSuggestions();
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
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims))
            mind->remind().remember(o);
        mind->remind().remember(n->getOutline());
    };
    commit(scorers, {
        CaveClaim::attribute(Semantics::KEY_CHILDREN_ARE, "objective-metric"),
        CaveClaim::attribute(Semantics::KEY_CHILDREN_CLAIM, "USED-FOR ai/agents"),
        CaveClaim::relationship(Semantics::VERB_EXCLUDES, "ml/mae")});
    // anchor defines its class in the Ontology like IS does (open world)
    EXPECT_TRUE(semantics.getVocabulary().isKnownClass("objective-metric"));
    // class template applies to anchored children
    Outline* ontologyOutline =
        semantics.addExpectations("objective-metric", {"direction"});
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
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}),
        SemanticQuery::run(semantics, "?x IS objective-metric").rows);
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}),
        SemanticQuery::run(semantics, "?x USED-FOR ai/agents").rows);
    EXPECT_EQ(
        (Rows{{"ml/rmse", "direction"}}),
        SemanticQuery::run(semantics, "?x HAS mf/missing: ?what").rows);
    // navigation: the class lists anchored instances, the object lists anchored
    // subjects
    Note* definition = ontologyOutline->getNoteByName("objective-metric");
    ASSERT_NE(nullptr, definition);
    auto incomingFrom = [&](const SemanticTarget& t, const string& verb) {
        vector<string> subjects{};
        for(const SemanticRow& r:semantics.getIncomingRows(t))
            if(r.claim.verb == verb) subjects.push_back(r.claim.value);
        return subjects;
    };
    EXPECT_EQ(
        (vector<string>{"ml/rmse"}),
        incomingFrom(SemanticTarget::of(definition), "HAS-INSTANCE"));
    SemanticTarget agents = semantics.resolve("ai/agents");
    ASSERT_TRUE(agents.isValid());
    EXPECT_EQ(
        (vector<string>{"ml/rmse"}),
        incomingFrom(agents, string{Semantics::INCOMING_PREFIX} + "USED-FOR"));
    // derived, not persisted: the .cave holds only the human decision
    EXPECT_EQ(string::npos, fileText(ML_CAVE).find("ml/rmse IS objective-metric"));

    // a Shortcut N is described elsewhere, it is not another instance - w/ or w/o the
    // header grammar
    rmse->setName("RMSE >>>");
    semantics.invalidate();
    EXPECT_TRUE(semantics.getAnchorClaims(rmse).empty());
    rmse->setName("RMSE");
    semantics.invalidate();
    for(Outline* o:semantics.commit(
            SemanticTarget::of(ml),
            {CaveClaim::attribute(Semantics::KEY_EXTRACT, Semantics::EXTRACT_HEADERS)}))
        mind->remind().remember(o);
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
    stringToFile(
        ML_MD,
        fileText(ML_MD)
            + "## Links <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; "
              "reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 "
              "06:43:00; -->"
              "\nVideo https://www.youtube.com/watch?v=1 and "
              "[paper](https://arxiv.org/abs/1)."
              "\n![roc](ml.roc.png) ![gone](missing.png) [old](gone.md) "
              "[bad](#no-such-note) ![shot](ml%20screenshot.png)"
              "\n");
    // memory-root relative link from a sub directory: ai.md means memory/ai.md
    createDirectory(REPOSITORY_DIR + "/memory/x");
    string deepMd{REPOSITORY_DIR + "/memory/x/deep.md"};
    stringToFile(
        deepMd,
        "# Deep <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; "
        "importance: 0/5; urgency: 0/5; -->"
        "\nSee [AI](ai.md)."
        "\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ASSERT_NE(nullptr, outlineByKey(*mind, ML_MD)->getNoteByName("Links"));
    using Rows = vector<vector<string>>;
    EXPECT_EQ(
        (Rows{{"youtube.com"}, {"arxiv.org"}}),
        SemanticQuery::run(semantics, "ml/links HAS mf/domain: ?d").rows);
    // URL encoded path (Markdown) is decoded
    EXPECT_EQ(
        (Rows{{"ml.roc.png"}, {"ml screenshot.png"}}),
        SemanticQuery::run(semantics, "ml/links HAS mf/attachment: ?a").rows);
    EXPECT_EQ(
        (Rows{{"missing.png"}, {"gone.md"}, {"#no-such-note"}}),
        SemanticQuery::run(semantics, "ml/links HAS mf/broken-link: ?b").rows);
    EXPECT_EQ(
        (Rows{{"ml/links"}}),
        SemanticQuery::run(semantics, "?x has mf/broken-link").rows);
    bool suggested{false};
    for(const auto& s:SemanticQuery::suggestions(semantics))
        suggested |= s.second == "?x HAS mf/broken-link: ?link";
    EXPECT_TRUE(suggested);
    EXPECT_EQ((Rows{{"ai"}}), SemanticQuery::run(semantics, "deep LINKS-TO ?x").rows);
}

TEST(CaveTestCase, ListItemsAliasesAndRejections)
{
    createRepository();
    string giftsMd{REPOSITORY_DIR + "/memory/gifts.md"};
    stringToFile(
        giftsMd,
        "# Gifts <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; "
        "importance: 0/5; urgency: 0/5; -->"
        "\nGift ideas."
        "\n## Alice <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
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
    EXPECT_EQ(
        (Rows{{"gift/book-dune"}, {"gift/bookmark"}}),
        rows("?g GIFT-FOR Ali, ?g HAS status: done"));
    // keyword dictionary + sub item inherits; the rejection beats the rule
    EXPECT_EQ((Rows{{"gift/book-dune"}, {"gift/bookmark"}}), rows("?g IS book"));
    EXPECT_EQ((Rows{{"amazon.com"}}), rows("gift/book-dune HAS mf/domain: ?d"));
    EXPECT_EQ(
        (Rows{
            {"gift/book-dune"},
            {"gift/bookmark"},
            {"gift/thermos"},
            {"gift/concert-tickets"}}),
        rows("gifts/alice MENTIONS ?g"));
    // derived entities are always current: no rule output in the .cave
    EXPECT_EQ(
        string::npos,
        fileText(REPOSITORY_DIR + "/memory/gifts.cave").find("gift/thermos"));

    // group counts - aggregation by MindForger
    vector<pair<string, size_t>> counts = SemanticQuery::groupCounts(
        SemanticQuery::run(semantics, "?g IS gift, ?g HAS status: ?s"), 1);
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
    for(Outline* o:semantics.commit(
            SemanticTarget::of(mae), {CaveClaim::relationship("IS", "metric")}))
        mind->remind().remember(o);
    mind->remind().remember(ml);
    SemanticTarget target = SemanticTarget::of(mae);

    // only closed sets are suggested: direction (enum), not symbol (text)
    EXPECT_EQ(
        (vector<string>{"direction"}),
        SemanticSuggester::suggestableKeys(semantics, target));
    CommandWingmanChat request =
        SemanticSuggester::missingValuesRequest(semantics, target);
    ASSERT_TRUE(request.isStructured());
    EXPECT_NE(
        string::npos,
        request.formatSchema.find(
            "\"enum\":[\"lower-is-better\",\"higher-is-better\",\"unknown\"]"));
    EXPECT_NE(string::npos, request.prompt.find("Title: MAE"));
    EXPECT_NE(string::npos, request.prompt.find("Mean absolute error."));
    // a long multi-byte description is cut at a character boundary (JSON needs valid
    // UTF-8)
    string czech{
        "x"};  // odd offset: the cut at 1500 bytes falls into a 2-byte character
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
    EXPECT_TRUE(
        SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b")
            .empty());
    answer.answerMarkdown = "{\"direction\": \"unknown\"}";
    EXPECT_TRUE(
        SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b")
            .empty());
    answer.answerMarkdown = "Sure! {\"direction\": \"lower-is-better\"}";
    EXPECT_EQ(
        1u,
        SemanticSuggester::applyMissingValues(semantics, target, answer, "qwen3.5:4b")
            .size());
    vector<SemanticSuggestion> suggestions = semantics.getSuggestions();
    ASSERT_EQ(1u, suggestions.size());
    const CaveClaim& c = suggestions[0].frame->claims[suggestions[0].claim];
    EXPECT_EQ("lower-is-better", c.value);
    EXPECT_EQ((vector<string>{"src:qwen3.5-4b"}), c.contexts);
    EXPECT_EQ(CAVE_CONFIDENCE_UNSPECIFIED, c.confidence);
    // suggested value does not fill the template - nothing more to ask, but still
    // missing
    EXPECT_EQ(2u, semantics.getMissing(target).size());
    EXPECT_TRUE(SemanticSuggester::suggestableKeys(semantics, target).empty());
    EXPECT_TRUE(
        SemanticSuggester::missingValuesRequest(semantics, target).prompt.empty());

    // list items classification
    string listMd{REPOSITORY_DIR + "/memory/reading.md"};
    stringToFile(
        listMd,
        "# Reading <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: "
        "1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; "
        "importance: 0/5; urgency: 0/5; -->"
        "\nTo read and watch."
        "\n## Queue <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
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
    CommandWingmanChat classify = SemanticSuggester::classifyRequest(
        s2, items, SemanticSuggester::categories(s2));
    EXPECT_NE(string::npos, classify.formatSchema.find("\"minItems\":2"));
    // examples come from the items categorized by the rules
    EXPECT_NE(string::npos, classify.system.find("\"book: Dune\" -> book"));
    classify.answerMarkdown = "{\"categories\": [\"film\", \"magazine\"]}";
    set<Outline*> changed =
        SemanticSuggester::applyClassification(s2, items, classify, "qwen3.5:4b");
    ASSERT_EQ(1u, changed.size());
    EXPECT_EQ(reading, *changed.begin());
    s2.setIncludeSuggested(true);
    EXPECT_EQ(
        (vector<vector<string>>{{"item/the-matrix"}}),
        SemanticQuery::run(s2, "?x IS film").rows);
    s2.setIncludeSuggested(false);
    // suggested items are not offered again
    EXPECT_EQ(1u, SemanticSuggester::uncategorized(s2, reading).size());
}

/*
 * NER
 */

namespace {

const string DIARY_MD{REPOSITORY_DIR + "/memory/diary.md"};
const string DIARY_CAVE{REPOSITORY_DIR + "/memory/diary.cave"};
const string PEOPLE_MD{REPOSITORY_DIR + "/memory/people.md"};

// Notebook w/ Notes given as name > text
void createNotebook(
    const string& path, const string& name, const vector<pair<string, string>>& notes)
{
    const string metadata{
        "created: 2026-12-20 06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: "
        "1; modified: 2026-12-20 06:43:00;"};
    string md = "# " + name + " <!-- Metadata: type: Outline; " + metadata
        + " importance: 0/5; urgency: 0/5; -->\n";
    for(const auto& n:notes) {
        md += "## " + n.first + " <!-- Metadata: type: Note; " + metadata + " -->\n"
            + n.second + "\n";
    }
    stringToFile(path, md);
}

void createNerRepository()
{
    createRepository();
    createNotebook(
        DIARY_MD, "Diary",
        {{"Trip", "With Alice and Petr Novák.\nPetrovi se v Paříži líbilo."},
         {"Dinner", "ALICE cooked, a rose was on the table. Ali was late."}});
    createNotebook(
        PEOPLE_MD, "People",
        {{"Alice", "Alice is a friend."}, {"Rose", "A friend."}, {"Bob", "One."},
         {"Bob", "Another one."}});
    stringToFile(
        REPOSITORY_DIR + "/memory/people.cave",
        "people IS mf/notebook\n"
        "person IS mf/class\n"
        "person HAS class: person\n"
        "person HAS ner-prompt: \"Real people only.\"\n"
        "friend IS mf/class\n"
        "friend HAS class: friend\n"
        "friend EXTENDS person\n"
        "person/petr-novak IS person\n"
        "person/petr-novak HAS name: \"Petr Novák\"\n"
        "places/city IS mf/class\n"
        "places/city HAS class: city\n");
}

vector<NerPart> partsOf(const Outline* o)
{
    vector<SemanticTarget> targets{};
    for(Note* n:o->getNotes()) targets.push_back(SemanticTarget::of(n));
    return SemanticNer::split(targets);
}

const NerEntity* entityOf(const SemanticNer& ner, const string& name)
{
    for(const NerEntity& e:ner.getEntities()) if(e.name == name) return &e;
    return nullptr;
}

} // anonymous namespace

TEST(CaveTestCase, NerFindsKnownNames)
{
    // GIVEN people who are Notes (one has an alias) and an entity
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* people = outlineByKey(*mind, PEOPLE_MD);
    for(const char* name:{"Alice", "Rose"}) {
        semantics.commit(
            SemanticTarget::of(people->getNoteByName(name)),
            {CaveClaim::relationship("IS", "friend"),
             CaveClaim::attribute("alias", name == string{"Alice"} ? "Ali" : "Růža")});
    }
    Outline* diary = outlineByKey(*mind, DIARY_MD);

    // WHEN names are searched w/o any model
    SemanticNer ner{semantics, {"person"}};
    for(const NerPart& p:partsOf(diary)) ner.findKnown(p);
    for(const NerPart& p:partsOf(people)) ner.findKnown(p);

    // THEN instances of sub classes are found by names and aliases in any case, rose is
    // not Rose, the longest name wins and N does not mention itself
    ASSERT_EQ(2u, ner.getEntities().size());
    const NerEntity* alice = entityOf(ner, "Alice");
    ASSERT_NE(nullptr, alice);
    EXPECT_EQ("people/alice", alice->id);
    EXPECT_FALSE(alice->isNew());
    ASSERT_EQ(2u, alice->mentions.size());
    EXPECT_EQ("With Alice and Petr Novák.", alice->mentions[0].context);
    EXPECT_EQ((set<string>{"ALICE", "Ali"}), alice->mentions[1].words);
    const NerEntity* petr = entityOf(ner, "Petr Novák");
    ASSERT_NE(nullptr, petr);
    EXPECT_EQ("person/petr-novak", petr->id);
    EXPECT_FALSE(petr->isNew());

    // WHEN they are accepted
    const vector<NerEntity> accepted = ner.getEntities();
    EXPECT_EQ(1u, ner.save(accepted, {}).count(diary));

    // THEN they are facts and they are not proposed again
    EXPECT_EQ(
        (vector<vector<string>>{{"diary/trip"}, {"diary/dinner"}}),
        SemanticQuery::run(semantics, "?x MENTIONS people/alice").rows);
    SemanticNer again{semantics, {"person"}};
    for(const NerPart& p:partsOf(diary)) again.findKnown(p);
    EXPECT_TRUE(again.getEntities().empty());
}

TEST(CaveTestCase, NerRequestAndValidation)
{
    // GIVEN
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* diary = outlineByKey(*mind, DIARY_MD);
    const vector<string> classes{"person", "city"};
    const NerPart trip = partsOf(diary)[0];

    // WHEN
    CommandWingmanChat request =
        SemanticSuggester::nerRequest(semantics, trip.text, classes);

    // THEN the prompt of the user is a part of the request, classes are a closed set
    EXPECT_NE(string::npos, request.system.find("Look for: Real people only."));
    EXPECT_NE(
        string::npos,
        request.formatSchema.find("\"enum\":[\"person\",\"city\"]"));
    EXPECT_NE(string::npos, request.prompt.find("Trip\nWith Alice"));

    // WHEN the model finds names and makes some up
    request.answerMarkdown =
        "{\"entities\": ["
        "{\"words\": \"Petrovi\", \"name\": \"Petr\", \"class\": \"person\"},"
        "{\"words\": \"Alice\", \"name\": \"Alice\", \"class\": \"person\"},"
        "{\"words\": \"Paříži\", \"name\": \"Paříž\", \"class\": \"city\"},"
        "{\"words\": \"Paříži\", \"name\": \"Paříž\", \"class\": \"person\"},"
        "{\"words\": \"Karel\", \"name\": \"Karel\", \"class\": \"person\"},"
        "{\"words\": \"Trip\", \"name\": \"Trip\", \"class\": \"event\"},"
        "{\"words\": 1}, null]}";
    SemanticNer ner{semantics, classes};
    ner.add(trip, SemanticSuggester::nerAnswer(request), "src:model");

    // THEN words which are not in the text and unknown classes are dropped
    ASSERT_EQ(4u, ner.getEntities().size());
    EXPECT_EQ("person/petr", ner.getEntities()[0].id);
    EXPECT_TRUE(ner.getEntities()[0].isNew());
    // the only Note of the name, it can be changed to a new entity by the user
    EXPECT_EQ("people/alice", ner.getEntities()[1].id);
    EXPECT_EQ("person/alice", ner.getEntities()[1].newId);
    EXPECT_EQ("city/pariz", ner.getEntities()[2].id);
    EXPECT_EQ("person/pariz", ner.getEntities()[3].id);
    // nothing is changed until it is saved
    EXPECT_TRUE(diary->getForeignSemantics().empty());

    // WHEN the user corrects a name and decides
    const vector<NerEntity> found = ner.getEntities();
    NerEntity petr = found[0];
    ner.rename(petr, "petr novak");
    EXPECT_EQ("person/petr-novak", petr.id);
    EXPECT_FALSE(petr.isNew());
    set<Outline*> changed = ner.save({petr, found[1], found[2]}, {found[3]});
    for(Outline* o:changed) mind->remind().remember(o);

    // THEN accepted ones are facts, new ones have a class and a name - after reload too
    const string cave = fileText(DIARY_CAVE);
    EXPECT_NE(string::npos, cave.find("MENTIONS person/petr-novak @src:model")) << cave;
    EXPECT_NE(string::npos, cave.find("name: Paříž @src:model")) << cave;
    mind = learnRepository();
    Semantics& loaded = mind->remind().getSemantics();
    using Rows = vector<vector<string>>;
    EXPECT_EQ(
        (Rows{{"diary/trip", "city/pariz"}}),
        SemanticQuery::run(loaded, "?x MENTIONS ?c, ?c IS city").rows);
    EXPECT_EQ((Rows{{"people/alice"}, {"person/petr-novak"}}),
        [&]() {
            Rows rows = SemanticQuery::run(loaded, "?x IS person").rows;
            sort(rows.begin(), rows.end());
            return rows;
        }());
    // the diagram of N shows them, the one of a mentioned N shows who mentions it
    EXPECT_EQ("Paříž", loaded.getEntityName("city/pariz"));
    EXPECT_EQ("", loaded.getEntityName("people/alice"));
    const SemanticTarget reloadedTrip = loaded.resolve("diary/trip");
    SemanticDiagram map = SemanticDiagram::of(loaded, reloadedTrip, false, false);
    ASSERT_EQ(1u, map.relationships.size());
    EXPECT_EQ("MENTIONS", map.relationships[0].verb);
    EXPECT_FALSE(map.relationships[0].incoming);
    EXPECT_EQ(3u, map.relationships[0].things.size());
    map = SemanticDiagram::of(loaded, loaded.resolve("people/alice"), false, false);
    ASSERT_EQ(1u, map.relationships.size());
    EXPECT_TRUE(map.relationships[0].incoming);
    EXPECT_EQ(reloadedTrip, map.relationships[0].things[0].target);
    // the rejected one is not proposed again, not even in another N
    SemanticNer again{loaded, classes};
    NerPart dinner{
        SemanticTarget::of(outlineByKey(*mind, DIARY_MD)->getNoteByName("Dinner")),
        "In Paříži"};
    again.add(dinner, {{"Paříži", "Paříž", "person"}}, "src:model");
    EXPECT_TRUE(again.getEntities().empty());
    again.add(dinner, {{"Paříži", "Paříž", "city"}}, "src:model");
    ASSERT_EQ(1u, again.getEntities().size());
    EXPECT_EQ("city/pariz", again.getEntities()[0].id);
    EXPECT_FALSE(again.getEntities()[0].isNew());
}

TEST(CaveTestCase, NerNeverGuesses)
{
    // GIVEN two Notes of the same name and a Notebook which has the name of the class
    createNerRepository();
    createNotebook(REPOSITORY_DIR + "/memory/city.md", "Cities", {{"Notes", "..."}});
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* diary = outlineByKey(*mind, DIARY_MD);
    const SemanticTarget trip = SemanticTarget::of(diary->getNoteByName("Trip"));
    const NerPart part{trip, "Bob, Прага, 東京都 and Brno"};

    // WHEN
    SemanticNer ner{semantics, {"person", "city"}};
    ner.add(
        part,
        {{"Bob", "Bob", "person"}, {"Прага", "Прага", "city"},
         {"東京", "東京", "city"}, {"Brno", "Brno", "city"}},
        "src:model");

    // THEN the user has to choose, IDs of new entities are unique and do not look like
    // Notes of the Notebook
    ASSERT_EQ(4u, ner.getEntities().size());
    const NerEntity bob = ner.getEntities()[0];
    EXPECT_FALSE(bob.isDecided());
    EXPECT_EQ(2u, bob.candidates.size());
    EXPECT_NE(ner.getEntities()[1].id, ner.getEntities()[2].id);
    EXPECT_EQ("city-entity/brno", ner.getEntities()[3].id);
    // undecided entity is not saved
    EXPECT_TRUE(ner.save({bob}, {}).empty());

    // WHEN it is rejected
    EXPECT_FALSE(ner.save({}, {bob}).empty());

    // THEN none of the Notes is mentioned
    SemanticNer again{semantics, {"person"}};
    again.add(part, {{"Bob", "Bob", "person"}}, "src:model");
    EXPECT_TRUE(again.getEntities().empty());
}

TEST(CaveTestCase, NerEntitiesAreInstancesOfTheirClass)
{
    // GIVEN the Ontology w/ class person and an entity of the class
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    for(Outline* o:semantics.defineCommonNerClasses()) mind->outlineNew(o);
    Outline* ontology = semantics.getOntology();
    ASSERT_NE(nullptr, ontology);
    const SemanticTarget person =
        SemanticTarget::of(ontology->getNoteByName("person"));

    // WHEN the definition of the class is shown
    vector<string> instances{};
    for(const SemanticRow& r:semantics.getIncomingRows(person)) {
        if(r.claim.verb == Semantics::VERB_HAS_INSTANCE)
            instances.push_back(r.claim.value);
    }
    const SemanticDiagram map = SemanticDiagram::of(semantics, person, false, false);

    // THEN the entity is its instance, in the diagram too (w/o generated claims)
    EXPECT_EQ((vector<string>{"person/petr-novak"}), instances);
    ASSERT_EQ(1u, map.relationships.size());
    EXPECT_EQ(string{Semantics::VERB_HAS_INSTANCE}, map.relationships[0].verb);
    EXPECT_EQ("person/petr-novak", map.relationships[0].things[0].claim.value);
    // and its query finds who mentions it
    EXPECT_EQ(
        "?x MENTIONS person/petr-novak",
        SemanticQuery::similarTo(map.relationships[0].things[0].claim));
}

TEST(CaveTestCase, NerThingsPerNotebook)
{
    // GIVEN the same action in two Notebooks
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    for(Outline* o:semantics.defineCommonNerClasses()) mind->outlineNew(o);
    Outline* ontology = semantics.getOntology();
    const NerPart diary{
        SemanticTarget::of(outlineByKey(*mind, DIARY_MD)->getNoteByName("Trip")),
        "Ingest data"};
    const NerPart people{
        SemanticTarget::of(outlineByKey(*mind, PEOPLE_MD)->getNoteByName("Rose")),
        "Ingest data"};
    auto find = [&](const NerPart& part) {
        SemanticNer ner{semantics, {"action"}};
        ner.add(part, {{"Ingest data", "Ingest data", "action"}}, "src:model");
        return ner.getEntities().empty() ? NerEntity{} : ner.getEntities()[0];
    };
    auto save = [&](const NerEntity& e) {
        for(Outline* o:SemanticNer{semantics, {"action"}}.save({e}, {}))
            mind->remind().remember(o);
    };

    // WHEN / THEN they are different things, the new Ontology says so
    EXPECT_EQ(
        string{SemanticVocabulary::NER_SCOPE_NOTEBOOK},
        semantics.getVocabulary().getClass("action")->nerScope);
    EXPECT_FALSE(semantics.getVocabulary().isPerNotebook("person"));
    EXPECT_EQ("action/diary-ingest-data", find(diary).id);
    save(find(diary));
    const NerEntity other = find(people);
    EXPECT_EQ("action/people-ingest-data", other.id);
    EXPECT_TRUE(other.isNew());
    // known one is found in its Notebook only
    const NerPart dinner{
        SemanticTarget::of(outlineByKey(*mind, DIARY_MD)->getNoteByName("Dinner")),
        "We ingest data. Ingest data!"};
    SemanticNer known{semantics, {"action"}};
    known.findKnown(people);
    EXPECT_TRUE(known.getEntities().empty());
    known.findKnown(dinner);
    ASSERT_EQ(1u, known.getEntities().size());
    EXPECT_EQ("action/diary-ingest-data", known.getEntities()[0].id);

    // WHEN the user wants one action everywhere THEN the existing one is offered
    EXPECT_EQ(ontology, semantics.setPerNotebook("action", false));
    EXPECT_EQ(nullptr, semantics.setPerNotebook("action", false));
    EXPECT_EQ("action/diary-ingest-data", find(people).id);
    EXPECT_FALSE(find(people).isNew());

    // WHEN the definition says nothing THEN action and task are per Notebook
    ontology->getNoteByName("Action")->getSemantics().claims.clear();
    semantics.invalidate();
    EXPECT_TRUE(semantics.getVocabulary().isPerNotebook("cls/action"));
    EXPECT_NE(nullptr, semantics.setPerNotebook("person", true));
    EXPECT_TRUE(semantics.getVocabulary().isPerNotebook("person"));
}

TEST(CaveTestCase, NerSplitsLongTexts)
{
    // GIVEN a line longer than a part w/ multi-byte characters
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* trip = outlineByKey(*mind, DIARY_MD)->getNoteByName("Trip");
    string line{};
    while(line.size() < 2*SemanticNer::PART_CHARS) line += "Žofie Říhová ";
    trip->addDescriptionLine(new string{line});
    Note* empty = outlineByKey(*mind, DIARY_MD)->getNoteByName("Dinner");
    empty->clearDescription();

    // WHEN
    vector<NerPart> parts = SemanticNer::split(
        {SemanticTarget::of(trip), SemanticTarget::of(empty)});

    // THEN every part has the title and no name is cut
    ASSERT_LE(4u, parts.size());
    string joined{};
    for(size_t i=0; i+1<parts.size(); i++) {
        EXPECT_EQ(0u, parts[i].text.find("Trip\n"));
        EXPECT_NO_THROW(nlohmann::json({{"text", parts[i].text}}).dump());
        joined += parts[i].text.substr(5);
    }
    EXPECT_NE(string::npos, joined.find("With Alice"));
    joined.erase(remove(joined.begin(), joined.end(), '\n'), joined.end());
    EXPECT_NE(string::npos, joined.find(line));
    EXPECT_EQ("Dinner\n", parts.back().text);
}

TEST(CaveTestCase, NerPromptAndCommonClasses)
{
    // GIVEN no Ontology, class person is defined elsewhere and has a prompt
    createNerRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ASSERT_EQ(OntologyState::MISSING, semantics.getOntologyState());

    // WHEN common classes are added
    set<Outline*> changed = semantics.defineCommonNerClasses();
    for(Outline* o:changed) mind->outlineNew(o);

    // THEN all of them are in one new Ontology and have a description and a prompt
    Outline* ontology = semantics.getOntology();
    ASSERT_NE(nullptr, ontology);
    EXPECT_EQ(1u, changed.size());
    for(const string& c:Semantics::commonNerClasses()) {
        const ClassTerm* t = semantics.getVocabulary().getClass(c);
        ASSERT_NE(nullptr, t);
        EXPECT_FALSE(t->nerPrompt.empty()) << c;
        EXPECT_FALSE(t->description.empty()) << c;
        EXPECT_NE(nullptr, ontology->getNoteByName(c)) << c;
    }
    EXPECT_TRUE(semantics.defineCommonNerClasses().empty());

    // WHEN the user changes a prompt THEN it is an attribute of the definition
    EXPECT_TRUE(semantics.canSetNer("city"));
    EXPECT_EQ(ontology, semantics.setNerPrompt("city", "Say \"cities\"; not #towns"));
    mind->remind().remember(ontology);
    mind = learnRepository();
    Semantics& loaded = mind->remind().getSemantics();
    EXPECT_EQ(
        "Say \"cities\"; not #towns",
        loaded.getVocabulary().getClass("city")->nerPrompt);
    EXPECT_EQ(nullptr, loaded.setNerPrompt("city", "Say \"cities\"; not #towns"));
    EXPECT_NE(nullptr, loaded.setNerPrompt("city", ""));
    EXPECT_EQ("", loaded.getVocabulary().getClass("city")->nerPrompt);
    // a class which is not defined yet gets its definition
    EXPECT_NE(nullptr, loaded.setNerPrompt("supplier", "Companies we buy from."));
    EXPECT_EQ(
        TermOrigin::DEFINED, loaded.getVocabulary().getClass("supplier")->origin);
}

/*
 * Ontology: look (label, color, icon, ...), documentation, verb semantics, uses
 */

TEST(CaveTestCase, OntologyLookAndDocumentation)
{
    // documentation of a term: first paragraph, enum values, hints for the author
    // skipped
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
    EXPECT_EQ(
        "Which value of a metric is better. It depends on the metric.", description);
    EXPECT_EQ(
        (map<string, string>{
            {"higher-is-better", "accuracy-like scores"},
            {"lower-is-better", "errors, losses"}}),
        values);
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
        for(Outline* o:semantics.commit(SemanticTarget::of(n), claims))
            mind->remind().remember(o);
        mind->remind().remember(n->getOutline());
    };

    // GIVEN terms defined by their first use (open world)
    commit(rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("PART-OF-SET", "ml/scorers"),
        CaveClaim::attribute("direction", "lower-is-better")});
    Outline* ontologyOutline =
        outlineByKey(*mind, REPOSITORY_DIR + "/memory/mindforger-ontology.md");
    ASSERT_NE(nullptr, ontologyOutline);
    Note* verbDefinition = ontologyOutline->getNoteByName("PART-OF-SET");
    ASSERT_NE(nullptr, verbDefinition);
    // THEN the definition has a hint for the author (not a description) and the first
    // use as the example
    EXPECT_NE(
        string::npos,
        verbDefinition->getDescriptionAsString().find(
            "<!-- Describe what PART-OF-SET means"));
    const SemanticVocabulary* vocabulary = &semantics.getVocabulary();
    EXPECT_TRUE(vocabulary->getVerb("PART-OF-SET")->description.empty());
    EXPECT_EQ(
        "ml/rmse PART-OF-SET ml/scorers", vocabulary->getVerb("PART-OF-SET")->example);
    EXPECT_EQ("ml/rmse IS cls/metric", vocabulary->getClass("metric")->example);
    EXPECT_EQ(
        "ml/rmse HAS direction: lower-is-better",
        vocabulary->getAttribute("direction")->example);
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
    EXPECT_EQ(
        (vector<string>{"cls/metric", "cls/measure"}),
        semantics.getClassesOf("ml/rmse"));
    EXPECT_EQ(
        "📏 metric", semantics.getVocabulary().getClass("metric")->getDisplayName());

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

/*
 * Ontology Notebook: exactly one, checked and repaired
 */

const string ONTOLOGY_MD{REPOSITORY_DIR + "/memory/mindforger-ontology.md"};

Note* noteNamed(const Outline* o, const string& name)
{
    for(Note* n:o->getNotes()) if(n->getName() == name) return n;
    return nullptr;
}

void rememberClaims(Mind& mind, Note* note, const vector<CaveClaim>& claims)
{
    for(Outline* o:
        mind.remind().getSemantics().commit(SemanticTarget::of(note), claims))
    {
        mind.remind().remember(o);
    }
    mind.remind().remember(note->getOutline());
}

const Tag* ontologyTag(Mind& mind)
{
    return mind.getOntology().findOrCreateTag(Tag::KeyMindForgerOntology());
}

size_t countFindings(
    const vector<OntologyFinding>& findings, OntologyFinding::Problem problem)
{
    return static_cast<size_t>(
        count_if(findings.begin(), findings.end(), [problem](const OntologyFinding& f) {
            return f.problem == problem;
        }));
}

TEST(CaveTestCase, OntologyIsFoundByTag)
{
    // GIVEN user's own ontology.md and a file w/ the default name of the Ontology
    createRepository();
    const string USER_MD{REPOSITORY_DIR + "/memory/ontology.md"};
    const string USER_TEXT{"# My Ontology\nPhilosophy.\n"};
    stringToFile(USER_MD, USER_TEXT);
    stringToFile(ONTOLOGY_MD, USER_TEXT);
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    EXPECT_EQ(OntologyState::MISSING, semantics.getOntologyState());
    // WHEN a term is defined
    rememberClaims(*mind, outlineByKey(*mind, ML_MD)->getNoteByName("RMSE"), {
        CaveClaim::relationship("PART-OF-SET", "ml/scorers")});
    // THEN a new Notebook is created, user's files are not touched
    ASSERT_EQ(OntologyState::READY, semantics.getOntologyState());
    Outline* o = semantics.getOntology();
    EXPECT_EQ(REPOSITORY_DIR + "/memory/mindforger-ontology-1.md", o->getKey());
    EXPECT_EQ(USER_TEXT, fileText(USER_MD));
    EXPECT_EQ(USER_TEXT, fileText(ONTOLOGY_MD));
    // AND it is marked by the tag and CAVE claim
    EXPECT_NE(string::npos, fileText(o->getKey()).find("tags: mindforger-ontology;"));
    EXPECT_NE(
        string::npos,
        fileText(REPOSITORY_DIR + "/memory/mindforger-ontology-1.cave")
            .find(" IS mf/ontology"));

    // WHEN the files are renamed
    const string RENAMED{REPOSITORY_DIR + "/memory/my-terms"};
    moveFile(REPOSITORY_DIR + "/memory/mindforger-ontology-1.md", RENAMED + ".md");
    moveFile(REPOSITORY_DIR + "/memory/mindforger-ontology-1.cave", RENAMED + ".cave");
    mind = learnRepository();
    // THEN it is still the Ontology and the marker is not a custom claim
    ASSERT_NE(nullptr, mind->remind().getSemantics().getOntology());
    EXPECT_EQ(RENAMED + ".md", mind->remind().getSemantics().getOntology()->getKey());
    EXPECT_TRUE(
        mind->remind().getSemantics().getOntology()->getSemantics().claims.empty());
    EXPECT_TRUE(
        mind->remind().getSemantics().getVocabulary().isKnownVerb("PART-OF-SET"));
}

TEST(CaveTestCase, MoreOntologies)
{
    // GIVEN 2 Notebooks marked as the Ontology
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ai = outlineByKey(*mind, AI_MD);
    Outline* ml = outlineByKey(*mind, ML_MD);
    ai->addTag(ontologyTag(*mind));
    ml->addTag(ontologyTag(*mind));
    mind->remind().remember(ai);
    mind->remind().remember(ml);
    // THEN MindForger does not guess
    EXPECT_EQ(OntologyState::AMBIGUOUS, semantics.getOntologyState());
    EXPECT_EQ(nullptr, semantics.getOntology());
    EXPECT_EQ(nullptr, semantics.define({TermKind::ATTRIBUTE, "price"}));
    EXPECT_EQ(2u, semantics.getOntologyCandidates().size());

    // WHEN a claim w/ an unknown term is saved
    Note* rmse = ml->getNoteByName("RMSE");
    size_t notes = ai->getNotes().size() + ml->getNotes().size();
    rememberClaims(*mind, rmse, {CaveClaim::attribute("speed", "1")});
    // THEN the claim is kept, but no term is defined
    EXPECT_EQ(1u, rmse->getSemantics().claims.size());
    EXPECT_FALSE(semantics.getVocabulary().isKnownAttribute("speed"));
    EXPECT_EQ(notes, ai->getNotes().size() + ml->getNotes().size());

    // WHEN the user chooses one
    mind->setOutlineUniqueTag(ontologyTag(*mind), ML_MD);
    // THEN there is exactly one also in files
    EXPECT_EQ(ml, semantics.getOntology());
    mind = learnRepository();
    ASSERT_NE(nullptr, mind->remind().getSemantics().getOntology());
    EXPECT_EQ(ML_MD, mind->remind().getSemantics().getOntology()->getKey());
}

TEST(CaveTestCase, DeletedOntologyIsRestored)
{
    // GIVEN customized Ontology
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    rememberClaims(*mind, rmse, {CaveClaim::attribute("speed", "1")});
    Outline* o = mind->remind().getSemantics().getOntology();
    ASSERT_NE(nullptr, o);
    o->getNoteByName("speed")->getSemantics().claims.push_back(
        CaveClaim::attribute("label", "Top Speed"));
    mind->remind().remember(o);

    // WHEN it is deleted
    mind->outlineForget(o->getKey());
    // THEN MindForger knows it (also after restart) and does not replace it by an empty
    // one
    EXPECT_EQ(OntologyState::DELETED, mind->remind().getSemantics().getOntologyState());
    mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    EXPECT_EQ(OntologyState::DELETED, semantics.getOntologyState());
    rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    rememberClaims(*mind, rmse, {CaveClaim::attribute("speed", "2")});
    EXPECT_EQ(OntologyState::DELETED, semantics.getOntologyState());

    // WHEN it is restored
    string deleted = semantics.getDeletedOntology();
    o = mind->ontologyRestore();
    // THEN the customization is back and the file in limbo is kept
    ASSERT_NE(nullptr, o);
    EXPECT_EQ(o, semantics.getOntology());
    EXPECT_EQ(ONTOLOGY_MD, o->getKey());
    EXPECT_EQ("Top Speed", semantics.getVocabulary().getAttribute("speed")->label);
    EXPECT_TRUE(m8r::isFile(deleted.c_str()));
}

TEST(CaveTestCase, OntologyCheckAndRepair)
{
    using Problem = OntologyFinding::Problem;
    // GIVEN Ontology w/ a customized term
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = ml->getNoteByName("RMSE");
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("PART-OF-SET", "ml/scorers"),
        CaveClaim::attribute("speed", "1")});
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);
    EXPECT_TRUE(semantics.checkOntology().empty());
    Note* speed = o->getNoteByName("speed");
    speed->getSemantics().claims.push_back(CaveClaim::attribute("label", "Top Speed"));
    vector<CaveClaim> customized = speed->getSemantics().claims;

    // GIVEN it is damaged: section w/ its term and definition of the class are gone, a
    // typo and a duplicate
    o->forgetNote(o->getNoteByName(Semantics::SECTION_RELATIONSHIP_TYPES));
    o->forgetNote(o->getNoteByName("metric"));
    rmse->getSemantics().claims.push_back(CaveClaim::attribute("sped", "2"));
    Note* mae = ml->getNoteByName("MAE");
    mae->getSemantics().claims = {
        CaveClaim::relationship("IS", "mf/attribute"),
        CaveClaim::attribute("key", "speed"),
        CaveClaim::attribute("label", "Wrong")};
    Note* scorers = ml->getNoteByName("Scorers");
    scorers->getSemantics().claims = {CaveClaim::relationship("IS", "mf/class")};
    semantics.invalidate();

    // WHEN it is checked
    vector<OntologyFinding> findings = semantics.checkOntology();
    // THEN all problems are found
    EXPECT_EQ(1u, countFindings(findings, Problem::NO_SECTION));
    EXPECT_EQ(3u, countFindings(findings, Problem::UNDEFINED));
    EXPECT_EQ(1u, countFindings(findings, Problem::DUPLICATE_TERM));
    EXPECT_EQ(1u, countFindings(findings, Problem::INCOMPLETE));
    // AND the definition in the Ontology wins
    EXPECT_EQ("Top Speed", semantics.getVocabulary().getAttribute("speed")->label);
    // AND the typo is recognized
    auto typo = find_if(findings.begin(), findings.end(), [](const OntologyFinding& f) {
        return f.term.name == "sped";
    });
    ASSERT_NE(findings.end(), typo);
    EXPECT_EQ("speed", typo->similar);
    EXPECT_EQ("ml/rmse HAS sped: 2", typo->example);

    // WHEN everything but the typo is repaired
    findings.erase(typo);
    EXPECT_EQ(o, semantics.repairOntology(findings));
    mind->remind().remember(o);
    // THEN missing Ns are added
    EXPECT_NE(nullptr, o->getNoteByName(Semantics::SECTION_RELATIONSHIP_TYPES));
    EXPECT_TRUE(semantics.getVocabulary().isKnownVerb("PART-OF-SET"));
    EXPECT_TRUE(semantics.getVocabulary().isKnownClass("metric"));
    EXPECT_FALSE(semantics.getVocabulary().isKnownAttribute("sped"));
    // AND existing ones are not touched
    EXPECT_EQ(customized, speed->getSemantics().claims);
    EXPECT_EQ(3u, mae->getSemantics().claims.size());
    // AND the second repair has nothing to do
    findings = semantics.checkOntology();
    EXPECT_EQ(3u, findings.size());
    findings.erase(
        remove_if(
            findings.begin(), findings.end(),
            [](const OntologyFinding& f) { return f.problem == Problem::UNDEFINED; }),
        findings.end());
    EXPECT_EQ(nullptr, semantics.repairOntology(findings));
}

map<string,size_t> usedDefinitions(Semantics& semantics, Note* note)
{
    map<string,size_t> used{};
    for(const SemanticTermUse& u:semantics.getUsedDefinitions(note))
        used[u.term.name] = u.uses;
    return used;
}

TEST(CaveTestCase, UsedDefinitionsAreProtected)
{
    // GIVEN Ontology w/ used terms of all kinds
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = ml->getNoteByName("RMSE");
    Note* mae = ml->getNoteByName("MAE");
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("PART-OF-SET", "ml/scorers"),
        CaveClaim::attribute("speed", "1")});
    rememberClaims(*mind, mae, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("speed", "2")});
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);

    // WHEN Ns which define used terms are to be deleted THEN the terms and their users
    // are known
    EXPECT_EQ(
        (map<string, size_t>{{"metric", 2}}),
        usedDefinitions(semantics, o->getNoteByName("metric")));
    EXPECT_EQ(
        (map<string, size_t>{{"speed", 2}}),
        usedDefinitions(semantics, o->getNoteByName("speed")));
    EXPECT_EQ(
        (map<string, size_t>{{"PART-OF-SET", 1}}),
        usedDefinitions(semantics, o->getNoteByName("PART-OF-SET")));
    // AND a section is deleted w/ the definitions it has
    EXPECT_EQ(
        (map<string,size_t>{{"speed", 2}}),
        usedDefinitions(semantics, o->getNoteByName(Semantics::SECTION_ATTRIBUTES)));

    // WHEN N is not a definition or it is not in the Ontology THEN there is nothing to
    // protect
    EXPECT_TRUE(usedDefinitions(semantics, rmse).empty());
    EXPECT_TRUE(usedDefinitions(semantics, nullptr).empty());

    // WHEN the terms are not used anymore THEN they can be deleted
    rememberClaims(*mind, rmse, {CaveClaim::relationship("IS", "metric")});
    rememberClaims(*mind, mae, {});
    EXPECT_TRUE(usedDefinitions(semantics, o->getNoteByName("speed")).empty());
    EXPECT_TRUE(usedDefinitions(semantics, o->getNoteByName("PART-OF-SET")).empty());
    EXPECT_EQ(
        (map<string, size_t>{{"metric", 1}}),
        usedDefinitions(semantics, o->getNoteByName("metric")));
}

TEST(CaveTestCase, DefinitionsUsedByOntologyAreProtected)
{
    // GIVEN terms used by other definitions only: parent class, template and reverse
    // relationship
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::relationship("PART-OF-SET", "ml/scorers"),
        CaveClaim::attribute("speed", "1")});
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);
    Note* metric = o->getNoteByName("metric");
    vector<CaveClaim> claims = metric->getSemantics().claims;
    claims.push_back(CaveClaim::relationship("EXTENDS", "measure"));
    claims.push_back(CaveClaim::relationship("EXPECTS", "speed"));
    rememberClaims(*mind, metric, claims);
    ASSERT_NE(nullptr, o->getNoteByName("measure"));
    o->getNoteByName("PART-OF-SET")->getSemantics().claims.push_back(
        CaveClaim::attribute("reverse", "SET-OF"));
    rememberClaims(*mind, rmse, {CaveClaim::relationship("SET-OF", "ml/mae")});

    // WHEN their definitions are to be deleted THEN every user is counted just once
    EXPECT_EQ(
        (map<string, size_t>{{"measure", 1}}),
        usedDefinitions(semantics, o->getNoteByName("measure")));
    EXPECT_EQ(
        (map<string, size_t>{{"speed", 1}}),
        usedDefinitions(semantics, o->getNoteByName("speed")));
    EXPECT_EQ(
        (map<string, size_t>{{"PART-OF-SET", 1}}),
        usedDefinitions(semantics, o->getNoteByName("PART-OF-SET")));

    // WHEN the only user is deleted too THEN there is nothing to protect
    EXPECT_TRUE(usedDefinitions(semantics, o->getNoteByName(Semantics::SECTION_CLASSES))
                    .empty());
}

TEST(CaveTestCase, CustomizeStandardTerm)
{
    // GIVEN standard terms
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    AttributeTerm price = *semantics.getVocabulary().getAttribute("price");
    VerbTerm like = *semantics.getVocabulary().getVerb("LIKE");
    VerbTerm uses = *semantics.getVocabulary().getVerb("USES");
    AttributeTerm status = *semantics.getVocabulary().getAttribute("status");
    // WHEN they are customized
    for(const TermId& id:vector<TermId>{
            {TermKind::ATTRIBUTE, "price"}, {TermKind::VERB, "LIKE"},
            {TermKind::VERB, "USES"}, {TermKind::ATTRIBUTE, "status"}}) {
        Note* n = semantics.define(id);
        ASSERT_NE(nullptr, n);
        mind->remind().remember(n->getOutline());
    }
    // THEN they are defined and mean the same
    const SemanticVocabulary& v = semantics.getVocabulary();
    EXPECT_EQ(TermOrigin::DEFINED, v.getAttribute("price")->origin);
    EXPECT_EQ(price.datatype, v.getAttribute("price")->datatype);
    EXPECT_EQ(price.multiple, v.getAttribute("price")->multiple);
    EXPECT_EQ(price.description, v.getAttribute("price")->description);
    EXPECT_EQ(status.values, v.getAttribute("status")->values);
    EXPECT_TRUE(v.getVerb("LIKE")->isSymmetric());
    EXPECT_EQ(like.color, v.getVerb("LIKE")->color);
    EXPECT_EQ(uses.reverse, v.getVerb("USES")->reverse);
    // AND neither defined nor generated terms can be defined
    EXPECT_EQ(nullptr, semantics.define({TermKind::ATTRIBUTE, "price"}));
    EXPECT_EQ(nullptr, semantics.define({TermKind::ATTRIBUTE, "mf/created"}));
}

TEST(CaveTestCase, OntologyInMarkdownRepository)
{
    // GIVEN Markdown repository - no metadata, thus no tags
    removeDirectoryRecursively(REPOSITORY_DIR.c_str());
    createDirectory(REPOSITORY_DIR);
    const string A_MD{REPOSITORY_DIR + "/a.md"};
    stringToFile(A_MD, "# A\n\nText.\n\n## B\n\nText.\n");
    unique_ptr<Mind> mind = learnRepository();
    // WHEN a term is defined
    rememberClaims(
        *mind, outlineByKey(*mind, A_MD)->getNoteByName("B"),
        {CaveClaim::attribute("speed", "1")});
    // THEN the Ontology is found by its CAVE claim after restart
    mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ASSERT_NE(nullptr, semantics.getOntology());
    EXPECT_EQ(
        REPOSITORY_DIR + "/mindforger-ontology.md", semantics.getOntology()->getKey());
    EXPECT_TRUE(semantics.getVocabulary().isKnownAttribute("speed"));
}

TEST(CaveTestCase, EditDistance)
{
    EXPECT_EQ(0u, editDistance("USES", "USES"));
    EXPECT_EQ(1u, editDistance("USE", "USES"));
    EXPECT_EQ(3u, editDistance("kitten", "sitting"));
    EXPECT_EQ(4u, editDistance("", "USES"));
}

/*
 * Safe references: nothing is guessed, the user decides
 */

namespace {

using Problem = ReferenceFinding::Problem;

string noteMd(const string& name, const string& id="")
{
    return "## " + name
        + " <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; read: "
          "2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00;"
        + (id.empty() ? "" : " id: " + id + ";") + " -->\ntext\n";
}

string notebookMd(const string& name)
{
    return "# " + name
        + " <!-- Metadata: type: Outline; created: 2026-12-20 06:43:00; reads: 1; "
          "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; "
          "importance: 0/5; urgency: 0/5; "
          "-->\ntext\n";
}

string noteCave(
    const string& id, const string& name, const string& noteId, const string& claim)
{
    return id + " IS mf/note\n" + id + " HAS\n  mf/name: " + name + "\n"
        + (noteId.empty() ? "" : "  mf/id: " + noteId + "\n") + "  " + claim + "\n";
}

// copy: decisions invalidate the list
vector<ReferenceFinding> findingsOf(Mind& mind, Problem problem)
{
    vector<ReferenceFinding> result{};
    for(const ReferenceFinding& f:mind.remind().getSemantics().checkReferences()) {
        if(f.problem == problem) result.push_back(f);
    }
    return result;
}

size_t countFindings(Mind& mind)
{
    return mind.remind().getSemantics().checkReferences().size();
}

void commitAndRemember(
    Mind& mind, const SemanticTarget& t, const vector<CaveClaim>& claims)
{
    for(Outline* o:mind.remind().getSemantics().commit(t, claims))
        mind.remind().remember(o);
    mind.remind().remember(t.outline);
}

} // anonymous namespace

TEST(CaveTestCase, SafeHealthyRepository)
{
    // GIVEN relationships between Notebooks, w/ children-claim and a free entity
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);
    commitAndRemember(*mind, SemanticTarget::of(ai->getNoteByName("Agents")), {
        CaveClaim::relationship("USES", "ml/rmse"),
        CaveClaim::relationship("USES", "person/alice"),
        CaveClaim::attribute("children-claim", "USES ml/mae")});

    // WHEN
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);

    // THEN targets have persistent IDs and there is nothing to decide
    EXPECT_EQ("ml/rmse", ml->getNoteByName("RMSE")->getSemantics().subject);
    EXPECT_EQ("ml/mae", ml->getNoteByName("MAE")->getSemantics().subject);
    EXPECT_EQ(0u, countFindings(*mind));
}

TEST(CaveTestCase, SafeSameNameWithoutIds)
{
    // GIVEN Notes w/ the same name which lost their ids
    createRepository();
    stringToFile(
        ML_MD, notebookMd("ML") + noteMd("RMSE") + noteMd("RMSE") + noteMd("MAE"));
    stringToFile(ML_CAVE, "ml IS mf/notebook\n"
        + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1")
        + noteCave("ml/mae", "MAE", "cccc", "price: 3"));

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);

    // THEN no RMSE gets the claims, unique name does
    EXPECT_TRUE(ml->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_TRUE(ml->getNotes()[1]->getSemantics().claims.empty());
    EXPECT_EQ(1u, ml->getNotes()[2]->getSemantics().claims.size());
    vector<ReferenceFinding> findings = findingsOf(*mind, Problem::DETACHED);
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ("RMSE", findings[0].name);
    EXPECT_EQ(vector<string>{"ml/rmse HAS price: 1"}, findings[0].claims);
    ASSERT_LE(2u, findings[0].candidates.size());
    EXPECT_EQ(ml->getNotes()[0], findings[0].candidates[0].note);
    EXPECT_EQ(ml->getNotes()[1], findings[0].candidates[1].note);

    // WHEN one of them is deleted outside of MindForger: the other one is not silently
    // chosen
    mind->remind().remember(ml);
    stringToFile(ML_MD, notebookMd("ML") + noteMd("RMSE") + noteMd("MAE", "cccc"));
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    EXPECT_TRUE(ml->getNotes()[0]->getSemantics().claims.empty());
    findings = findingsOf(*mind, Problem::DETACHED);
    ASSERT_EQ(1u, findings.size());

    // WHEN the user decides THEN the Note has the claims, ID and id - also after the
    // next start
    mind->remind().resolveReference(
        findings[0], ReferenceDecision::ASSIGN, SemanticTarget::of(ml->getNotes()[0]));
    EXPECT_EQ(0u, countFindings(*mind));
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    EXPECT_EQ("ml/rmse", ml->getNotes()[0]->getSemantics().subject);
    EXPECT_EQ("aaaa", ml->getNotes()[0]->getId());
    ASSERT_EQ(1u, ml->getNotes()[0]->getSemantics().claims.size());
    EXPECT_EQ(0u, countFindings(*mind));
    EXPECT_EQ(string::npos, fileText(ML_CAVE).find("mf/detached"));
}

TEST(CaveTestCase, SafeDuplicatedNoteId)
{
    // GIVEN a Note copied by an external editor incl. its id and name
    createRepository();
    stringToFile(
        ML_MD, notebookMd("ML") + noteMd("RMSE", "aaaa") + noteMd("RMSE", "aaaa"));
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook\n" + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1"));

    // WHEN the Notebook is saved and loaded again
    unique_ptr<Mind> mind = learnRepository();
    EXPECT_EQ(1u, findingsOf(*mind, Problem::DETACHED).size());
    mind->remind().remember(outlineByKey(*mind, ML_MD));
    mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);

    // THEN no Note got the claims and Notes have different ids
    EXPECT_TRUE(ml->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_TRUE(ml->getNotes()[1]->getSemantics().claims.empty());
    EXPECT_NE(ml->getNotes()[0]->getId(), ml->getNotes()[1]->getId());
    EXPECT_EQ(1u, findingsOf(*mind, Problem::DETACHED).size());

    // GIVEN the copy was renamed WHEN loaded THEN the name tells which one has the
    // claims
    stringToFile(
        ML_MD, notebookMd("ML") + noteMd("Copy", "aaaa") + noteMd("RMSE", "aaaa"));
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook\n" + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1"));
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    EXPECT_EQ("ml/rmse", ml->getNotes()[1]->getSemantics().subject);
    mind->remind().remember(ml);
    EXPECT_EQ("aaaa", ml->getNotes()[1]->getId());
    EXPECT_NE("aaaa", ml->getNotes()[0]->getId());
}

TEST(CaveTestCase, SafeRenamedNote)
{
    // GIVEN Notes renamed and swapped outside of MindForger
    createRepository();
    stringToFile(
        ML_MD, notebookMd("ML") + noteMd("RMSE", "bbbb") + noteMd("Root", "aaaa"));
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook\n" + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1"));

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);

    // THEN id decides, not the name
    EXPECT_TRUE(ml->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_EQ("ml/rmse", ml->getNotes()[1]->getSemantics().subject);
    EXPECT_EQ(0u, countFindings(*mind));
}

TEST(CaveTestCase, SafeGitMergeOfSameName)
{
    // GIVEN 2 branches added different Notes w/ the same name, a third Notebook refers
    // to one of them
    createRepository();
    stringToFile(
        ML_MD, notebookMd("ML") + noteMd("RMSE", "aaaa") + noteMd("RMSE", "bbbb"));
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook\n" + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1")
            + noteCave("ml/rmse", "RMSE", "bbbb", "price: 2"));
    stringToFile(
        REPOSITORY_DIR + "/memory/ai.cave", "ai IS mf/notebook\nai USES ml/rmse\n");

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);

    // THEN every Note has its own claims and the reference is asked
    ASSERT_EQ(1u, ml->getNotes()[0]->getSemantics().claims.size());
    ASSERT_EQ(1u, ml->getNotes()[1]->getSemantics().claims.size());
    EXPECT_EQ("1", ml->getNotes()[0]->getSemantics().claims[0].value);
    EXPECT_EQ("2", ml->getNotes()[1]->getSemantics().claims[0].value);
    EXPECT_FALSE(mind->remind().getSemantics().resolve("ml/rmse").isValid());
    vector<ReferenceFinding> findings = findingsOf(*mind, Problem::MISSING);
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ(vector<string>{"ai USES ml/rmse"}, findings[0].claims);

    // WHEN decided THEN the reference has a new target
    mind->remind().resolveReference(
        findings[0], ReferenceDecision::ASSIGN, SemanticTarget::of(ml->getNotes()[1]));
    mind = learnRepository();
    EXPECT_EQ(
        "ml/rmse--bbbb", outlineByKey(*mind, AI_MD)->getSemantics().claims[0].value);
    EXPECT_EQ(
        "bbbb", mind->remind().getSemantics().resolve("ml/rmse--bbbb").note->getId());
    EXPECT_EQ(0u, countFindings(*mind));

    // GIVEN a merge conflict which mixed claims of both WHEN loaded THEN nobody gets
    // them
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook\n" + noteCave("ml/rmse", "RMSE", "aaaa", "price: 1")
            + "ml/rmse HAS\n  mf/name: RMSE\n  mf/id: bbbb\n  price: 2\n");
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    EXPECT_TRUE(ml->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_TRUE(ml->getNotes()[1]->getSemantics().claims.empty());
    ASSERT_EQ(1u, findingsOf(*mind, Problem::DETACHED).size());
    EXPECT_EQ(2u, findingsOf(*mind, Problem::DETACHED)[0].claims.size());
}

TEST(CaveTestCase, SafeCopiedNotebook)
{
    // GIVEN ml.md + ml.cave copied outside of MindForger, claims refer to them and
    // among their Notes
    const string copyMd{REPOSITORY_DIR + "/memory/a-copy.md"};
    for(bool keepOriginal:{true, false}) {
        createRepository();
        unique_ptr<Mind> mind = learnRepository();
        Outline* ml = outlineByKey(*mind, ML_MD);
        commitAndRemember(
            *mind, SemanticTarget::of(ml->getNoteByName("RMSE")),
            {CaveClaim::relationship("USES", "ml/mae")});
        commitAndRemember(
            *mind, SemanticTarget::of(outlineByKey(*mind, AI_MD)),
            {CaveClaim::relationship("USES", "ml/rmse")});
        copyFile(ML_MD, copyMd);
        copyFile(ML_CAVE, CaveOutlineRepresentation::sidecarPath(copyMd));
        const string before = fileText(ML_CAVE);

        // WHEN
        mind = learnRepository();
        Semantics& semantics = mind->remind().getSemantics();

        // THEN the reference does not lead to any of them, files are not changed
        EXPECT_FALSE(semantics.resolve("ml/rmse").isValid());
        EXPECT_EQ(ThingKind::AMBIGUOUS, semantics.getKind("ml/rmse"));
        EXPECT_EQ(before, fileText(ML_CAVE));
        vector<ReferenceFinding> findings = findingsOf(*mind, Problem::SHARED_ID);
        ASSERT_EQ(1u, findings.size());
        EXPECT_EQ(1u, countFindings(*mind));
        EXPECT_EQ(2u, findings[0].candidates.size());

        // WHEN a new claim refers to the original meanwhile and then the user decides
        Outline* chosen = outlineByKey(*mind, keepOriginal ? ML_MD : copyMd);
        string substitute =
            semantics.getId(SemanticTarget::of(chosen->getNoteByName("MAE")));
        EXPECT_NE("ml/mae", substitute);
        commitAndRemember(
            *mind,
            SemanticTarget::of(outlineByKey(*mind, AI_MD)->getNoteByName("Agents")),
            {CaveClaim::relationship("USES", substitute)});
        findings = findingsOf(*mind, Problem::SHARED_ID);
        mind->remind().resolveReference(
            findings[0], ReferenceDecision::ASSIGN, SemanticTarget::of(chosen));
        EXPECT_EQ(0u, countFindings(*mind));

        // THEN after the next start the chosen one has the IDs, the other one its own
        // ones
        mind = learnRepository();
        Semantics& reloaded = mind->remind().getSemantics();
        EXPECT_EQ(0u, countFindings(*mind));
        chosen = outlineByKey(*mind, keepOriginal ? ML_MD : copyMd);
        Outline* other = outlineByKey(*mind, keepOriginal ? copyMd : ML_MD);
        EXPECT_EQ(chosen, reloaded.resolve("ml").outline);
        EXPECT_EQ(chosen, reloaded.resolve("ml/rmse").outline);
        Outline* ai = outlineByKey(*mind, AI_MD);
        EXPECT_EQ("ml/rmse", ai->getSemantics().claims[0].value);
        EXPECT_EQ(
            "ml/mae", ai->getNoteByName("Agents")->getSemantics().claims[0].value);
        EXPECT_EQ(
            "ml/mae", chosen->getNoteByName("RMSE")->getSemantics().claims[0].value);
        EXPECT_EQ(
            other->getNoteByName("MAE"),
            reloaded
                .resolve(other->getNoteByName("RMSE")->getSemantics().claims[0].value)
                .note);
    }
}

TEST(CaveTestCase, SafeNewNoteOfDeletedOne)
{
    // GIVEN Note which is still referred to was deleted and another one w/ its name was
    // created
    for(bool same:{true, false}) {
        createRepository();
        stringToFile(ML_CAVE, "ml IS mf/notebook\n");
        stringToFile(
            REPOSITORY_DIR + "/memory/ai.cave", "ai IS mf/notebook\nai USES ml/rmse\n");

        // WHEN
        unique_ptr<Mind> mind = learnRepository();
        Semantics& semantics = mind->remind().getSemantics();
        Note* rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");

        // THEN
        EXPECT_FALSE(semantics.resolve("ml/rmse").isValid());
        EXPECT_EQ(0u, semantics.getId(SemanticTarget::of(rmse)).find("ml/rmse--"));
        vector<ReferenceFinding> findings = findingsOf(*mind, Problem::SAME_NAME);
        ASSERT_EQ(1u, findings.size());
        ASSERT_EQ(1u, findings[0].candidates.size());
        EXPECT_EQ(rmse, findings[0].candidates[0].note);

        // WHEN
        mind->remind().resolveReference(
            findings[0], same ? ReferenceDecision::ASSIGN : ReferenceDecision::SEPARATE,
            findings[0].candidates[0]);
        mind = learnRepository();

        // THEN
        rmse = outlineByKey(*mind, ML_MD)->getNoteByName("RMSE");
        EXPECT_EQ(
            same ? rmse : nullptr,
            mind->remind().getSemantics().resolve("ml/rmse").note);
        EXPECT_TRUE(findingsOf(*mind, Problem::SAME_NAME).empty());
        findings = findingsOf(*mind, Problem::MISSING);
        EXPECT_EQ(same ? 0u : 1u, findings.size());

        // WHEN the claim is removed THEN there is nothing to decide
        if(!same) {
            mind->remind().resolveReference(
                findings[0], ReferenceDecision::REMOVE, SemanticTarget{});
            mind = learnRepository();
            EXPECT_EQ(0u, countFindings(*mind));
            EXPECT_TRUE(outlineByKey(*mind, AI_MD)->getSemantics().claims.empty());
        }
    }
}

TEST(CaveTestCase, SafeNotebookNamedAsFreeEntity)
{
    // GIVEN free entity person/alice and a new Notebook person.md
    createRepository();
    const string personMd{REPOSITORY_DIR + "/memory/person.md"};
    stringToFile(ML_CAVE, "ml IS mf/notebook\nml USES person/alice\n");
    stringToFile(personMd, notebookMd("Person") + noteMd("Bob"));

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // THEN the entity is not a missing Note
    EXPECT_EQ(ThingKind::FREE_ENTITY, semantics.getKind("person/alice"));
    EXPECT_EQ(
        0u,
        semantics.getId(SemanticTarget::of(outlineByKey(*mind, personMd)))
            .find("person--"));
    EXPECT_EQ(0u, countFindings(*mind));

    // WHEN the Notebook has Alice THEN it is asked
    stringToFile(personMd, notebookMd("Person") + noteMd("Alice"));
    mind = learnRepository();
    vector<ReferenceFinding> findings = findingsOf(*mind, Problem::SAME_NAME);
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ("person/alice", findings[0].id);
}

TEST(CaveTestCase, SafeMarkdownRepository)
{
    // GIVEN plain Markdown repository w/ Notes of the same name - ids can't be saved
    const string dir{"/tmp/mf-unit-repository-cave-md"};
    removeDirectoryRecursively(dir.c_str());
    ASSERT_TRUE(m8r::createDirectory(dir));
    const string md{dir + "/doc.md"};
    stringToFile(md, "# Doc\ntext\n\n## A\none\n\n## A\ntwo\n");
    auto learn = [&dir]() {
        MarkdownRepositoryConfigurationRepresentation representation{};
        Configuration& config = Configuration::getInstance();
        config.clear();
        config.setConfigFilePath("/tmp/cfg-cave-test.md");
        config.setActiveRepository(
            config.addRepository(RepositoryIndexer::getRepositoryForPath(dir)),
            representation);
        unique_ptr<Mind> mind{new Mind{config}};
        mind->learn();
        return mind;
    };
    unique_ptr<Mind> mind = learn();
    commitAndRemember(
        *mind, SemanticTarget::of(outlineByKey(*mind, md)->getNotes()[1]),
        {CaveClaim::attribute("price", "2")});

    // WHEN / THEN the second one has the claim after the next start
    mind = learn();
    EXPECT_TRUE(outlineByKey(*mind, md)->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_EQ(1u, outlineByKey(*mind, md)->getNotes()[1]->getSemantics().claims.size());
    EXPECT_EQ(0u, countFindings(*mind));

    // WHEN one Note is removed THEN it is not known which one is left
    stringToFile(md, "# Doc\ntext\n\n## A\ntwo\n");
    mind = learn();
    EXPECT_TRUE(outlineByKey(*mind, md)->getNotes()[0]->getSemantics().claims.empty());
    EXPECT_EQ(1u, findingsOf(*mind, Problem::DETACHED).size());

    // WHEN .cave is lost THEN it is offered once
    rename((dir + "/doc.cave").c_str(), (dir + "/old.cave").c_str());
    mind = learn();
    vector<ReferenceFinding> findings = findingsOf(*mind, Problem::LOST_FILE);
    ASSERT_EQ(1u, findings.size());
    mind->remind().resolveReference(
        findings[0], ReferenceDecision::REMOVE, SemanticTarget{});
    mind = learn();
    EXPECT_EQ(0u, countFindings(*mind));
    removeDirectoryRecursively(dir.c_str());
}

TEST(CaveTestCase, SafeLostSidecar)
{
    // GIVEN Notebook renamed outside of MindForger, its .cave was left
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    commitAndRemember(
        *mind, SemanticTarget::of(outlineByKey(*mind, ML_MD)->getNoteByName("RMSE")),
        {CaveClaim::attribute("price", "1")});
    const string renamedMd{REPOSITORY_DIR + "/memory/learning.md"};
    ASSERT_EQ(0, rename(ML_MD.c_str(), renamedMd.c_str()));

    // WHEN
    mind = learnRepository();

    // THEN it is reported w/ the right Notebook first, a new Notebook does not take the
    // file
    vector<ReferenceFinding> findings = findingsOf(*mind, Problem::LOST_FILE);
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ(ML_CAVE, findings[0].id);
    ASSERT_FALSE(findings[0].candidates.empty());
    EXPECT_EQ(outlineByKey(*mind, renamedMd), findings[0].candidates[0].outline);
    string name{"ml"};
    EXPECT_NE(ML_MD, mind->remind().createOutlineKey(&name));

    // WHEN decided THEN claims are back and the file is in limbo
    mind->remind().resolveReference(
        findings[0], ReferenceDecision::ASSIGN, findings[0].candidates[0]);
    EXPECT_FALSE(m8r::isFile(ML_CAVE.c_str()));
    EXPECT_TRUE(m8r::isFile((REPOSITORY_DIR + "/limbo/ml.cave").c_str()));
    mind = learnRepository();
    EXPECT_EQ(
        1u,
        outlineByKey(*mind, renamedMd)
            ->getNoteByName("RMSE")
            ->getSemantics()
            .claims.size());
    EXPECT_EQ(0u, countFindings(*mind));
}

TEST(CaveTestCase, MoveFileKeepsOriginalOnFailure)
{
    // GIVEN
    const string from{"/tmp/mf-unit-move-from"};
    stringToFile(from, "text");

    // WHEN / THEN
    EXPECT_FALSE(moveFile(from, "/tmp/mf-unit-no-such-dir/to"));
    EXPECT_EQ("text", fileText(from));
    EXPECT_TRUE(moveFile(from, from + "-2"));
    EXPECT_FALSE(m8r::isFile(from.c_str()));
    remove((from + "-2").c_str());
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
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}),
        SemanticQuery::run(semantics, "?x HAS mf/name ~ rms").rows);

    // constants may be exact names of Notebooks and Notes
    EXPECT_EQ("ml/rmse", semantics.canonical("rmse"));
    EXPECT_EQ("unknown thing", semantics.canonical("unknown thing"));
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x USES \"MAE\"").rows);

    // the request: Ontology, targets (the IDs Wingman can't know), examples - no Note
    // text
    CommandWingmanChat request =
        SemanticSuggester::questionRequest(semantics, "Which metrics do I know?");
    EXPECT_NE(string::npos, request.prompt.find("- objective-metric"));
    // small models copy the syntax: real terms, no placeholders
    EXPECT_NE(
        string::npos,
        request.prompt.find("?x IS objective-metric - things of the class"));
    EXPECT_EQ(string::npos, request.prompt.find("<class>"));
    EXPECT_NE(string::npos, request.prompt.find("- ml/mae: MAE"));
    EXPECT_NE(string::npos, request.prompt.find("Question: Which metrics do I know?"));
    EXPECT_NO_THROW(nlohmann::json::parse(request.formatSchema));
    // generated terms are known too - otherwise a similar one is guessed
    for(const auto& t:semantics.getVocabulary().getAttributes()) {
        if(t.second.origin != TermOrigin::SYSTEM) continue;
        EXPECT_NE(string::npos, request.prompt.find("- " + t.first + ": ")) << t.first;
    }
    EXPECT_NE(string::npos, request.prompt.find("- LINKS-TO: "));
    EXPECT_NE(string::npos, request.prompt.find("- mf/shortcut-note: "));
    EXPECT_NE(string::npos, request.prompt.find("?x HAS mf/broken-link: ?link"));

    // the answer: queries run by MindForger, a broken one says why
    CommandWingmanChat answer = request;
    answer.answerMarkdown =
        "{\"queries\": [{\"query\": \"?x IS objective-metric\", \"why\": \"metrics\"}, "
        "{\"query\": \"?x FOO\", \"why\": \"bad\"}]}";
    vector<SemanticAnswer> answers =
        SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(2u, answers.size());
    EXPECT_EQ("metrics", answers[0].why);
    EXPECT_EQ((Rows{{"ml/rmse"}}), answers[0].result.rows);
    EXPECT_FALSE(answers[1].result.error.empty());

    // cloud (OpenAI, OpenRouter): structured output w/o temperature - reasoning models
    // reject anything but the default
    nlohmann::json cloud =
        nlohmann::json::parse(OpenAiWingman::chatRequest("gpt-6-luna", request));
    EXPECT_TRUE(cloud.contains("response_format"));
    EXPECT_FALSE(cloud.contains("temperature"));

    // retry: failed queries go back w/ their errors
    CommandWingmanChat retry = SemanticSuggester::questionRequest(
        semantics, "Which metrics do I know?", "", {answers[1]});
    EXPECT_NE(string::npos, retry.prompt.find("- ?x FOO  ERROR: "));

    // placeholder brackets are unwrapped, comparisons stay
    answer.answerMarkdown = "{\"queries\": [{\"query\": \"?x IS <objective-metric>, ?x "
                            "HAS mf/reads < 1000\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(1u, answers.size());
    EXPECT_EQ("?x IS objective-metric, ?x HAS mf/reads < 1000", answers[0].query);
    EXPECT_EQ((Rows{{"ml/rmse"}}), answers[0].result.rows);

    // a made up term is an error too - the retry says which one
    answer.answerMarkdown =
        "{\"queries\": [{\"query\": \"?x HAS attribute: ?v\", \"why\": \"\"}, "
        "{\"query\": \"?x IS rmse WHERE ?x USES ml/mae\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(2u, answers.size());
    EXPECT_NE(
        string::npos, answers[0].result.error.find("unknown attribute 'attribute'"));
    EXPECT_FALSE(answers[1].result.error.empty());
    // an attribute used as a relationship says how to write it
    answer.answerMarkdown =
        "{\"queries\": [{\"query\": \"?x mf/reads 1\", \"why\": \"\"}]}";
    answers = SemanticSuggester::questionAnswers(semantics, answer);
    ASSERT_EQ(1u, answers.size());
    EXPECT_NE(
        string::npos,
        answers[0].result.error.find("is an attribute - use ?x HAS mf/reads: <value>"));
    // Notebooks w/ semantic memory and an example restricting a question to one of them
    EXPECT_NE(string::npos, request.prompt.find("- ml: Machine Learning"));
    EXPECT_NE(
        string::npos, request.prompt.find("A: ?x IN ml, ?x HAS mf/domain: arxiv.org"));
    // examples are questions > queries w/ the user's own terms
    EXPECT_NE(string::npos, request.prompt.find("A: ?x IS objective-metric"));

    answer.answerMarkdown = "I cannot answer.";
    EXPECT_TRUE(SemanticSuggester::questionAnswers(semantics, answer).empty());
}

TEST(CaveTestCase, CompletionContext)
{
    // GIVEN texts before the cursor
    using Expected = SemanticCompletion::Expected;
    using Syntax = SemanticCompletion::Syntax;
    struct Case
    {
        const char* text;
        Syntax syntax;
        Expected expected;
        size_t begin;
        const char* word;
        const char* term;
    };
    const vector<Case> cases{
        // query
        {"", Syntax::QUERY, Expected::THING, 0, "", ""},
        {"?x", Syntax::QUERY, Expected::NOTHING, 0, "", ""},
        {"?x ", Syntax::QUERY, Expected::RELATIONSHIP, 3, "", ""},
        {"?x ha", Syntax::QUERY, Expected::RELATIONSHIP, 3, "ha", ""},
        {"?x is eval", Syntax::QUERY, Expected::CLASS, 6, "eval", "IS"},
        {"?x IS ", Syntax::QUERY, Expected::CLASS, 6, "", "IS"},
        {"?x IS ?c", Syntax::QUERY, Expected::NOTHING, 0, "", ""},
        {"?x MATCHES \"boo", Syntax::QUERY, Expected::NOTHING, 0, "", ""},
        {"NOT ?x HAS pr", Syntax::QUERY, Expected::ATTRIBUTE, 11, "pr", ""},
        {"?x HAS direction: lo", Syntax::QUERY, Expected::VALUE, 18, "lo", "direction"},
        {"?x HAS direction:", Syntax::QUERY, Expected::VALUE, 17, "", "direction"},
        {"?x HAS direction = lo", Syntax::QUERY, Expected::VALUE, 19, "lo",
         "direction"},
        {"?x HAS direction: ?d", Syntax::QUERY, Expected::NOTHING, 18, "?d",
         "direction"},
        {"?x IS metric, ?x USES+ rms", Syntax::QUERY, Expected::THING, 23, "rms",
         "USES"},
        {"?x USES \"R sq", Syntax::QUERY, Expected::THING, 8, "R sq", "USES"},
        {"?p > 1", Syntax::QUERY, Expected::NOTHING, 0, "", ""},
        // claims
        {"us", Syntax::RELATIONSHIP, Expected::RELATIONSHIP, 0, "us", ""},
        {"IS eval", Syntax::RELATIONSHIP, Expected::CLASS, 3, "eval", "IS"},
        {"USES machine le", Syntax::RELATIONSHIP, Expected::THING, 5, "machine le",
         "USES"},
        {"USES ml/mae #ta", Syntax::RELATIONSHIP, Expected::NOTHING, 0, "", ""},
        {"dir", Syntax::ATTRIBUTE, Expected::ATTRIBUTE, 0, "dir", ""},
        {"direction: lower", Syntax::ATTRIBUTE, Expected::VALUE, 11, "lower",
         "direction"}};
    for(const Case& c:cases) {
        // WHEN
        SemanticCompletion::Context context = SemanticCompletion::at(c.text, c.syntax);
        // THEN the position says what is expected
        EXPECT_EQ(c.expected, context.expected) << c.text;
        if(c.expected == Expected::NOTHING) continue;
        EXPECT_EQ(c.begin, context.begin) << c.text;
        EXPECT_EQ(c.word, context.word) << c.text;
        EXPECT_EQ(c.term, context.term) << c.text;
    }
    EXPECT_EQ(
        Expected::CLASS,
        SemanticCompletion::at("eval", Syntax::OBJECT, "EXTENDS").expected);
    EXPECT_EQ(
        Expected::THING,
        SemanticCompletion::at("eval", Syntax::OBJECT, "USES").expected);
}

TEST(CaveTestCase, CompletionProposals)
{
    // GIVEN a repository w/ a Note named as a class
    createRepository();
    stringToFile(ML_CAVE,
        "ml IS mf/notebook\n"
        "ml/rmse IS mf/note\nml/rmse HAS mf/name: RMSE\nml/rmse IS rmse-metric\n"
        "ml/mae IS mf/note\nml/mae HAS mf/name: MAE\nml/mae IS evaluation-metric\n"
        "evaluation-metric EXTENDS metric\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    using Syntax = SemanticCompletion::Syntax;
    auto propose = [&](const string& text, Syntax syntax) {
        SemanticCompletion::Context context = SemanticCompletion::at(text, syntax);
        vector<string> texts{};
        for(const auto& p:SemanticCompletion::match(
                SemanticCompletion::candidates(semantics, context, syntax), context))
        {
            texts.push_back(p.text);
        }
        return texts;
    };
    auto has = [](const vector<string>& v, const string& s) {
        return find(v.begin(), v.end(), s) != v.end();
    };

    // WHEN / THEN IS offers classes only, by any word of the name
    EXPECT_EQ(
        (vector<string>{"cls/evaluation-metric"}),
        propose("IS eval", Syntax::RELATIONSHIP));
    EXPECT_EQ(
        (vector<string>{"cls/evaluation-metric"}),
        propose("?x is Evaluation m", Syntax::QUERY));
    EXPECT_EQ(
        (vector<string>{"cls/rmse-metric"}), propose("IS rmse", Syntax::RELATIONSHIP));
    vector<string> metrics = propose("IS metric", Syntax::RELATIONSHIP);
    // the parent class is used by EXTENDS only
    EXPECT_EQ(
        (vector<string>{"cls/metric", "cls/evaluation-metric", "cls/rmse-metric"}),
        metrics);
    // other relationships offer Notes
    vector<string> things = propose("USES rmse", Syntax::RELATIONSHIP);
    ASSERT_FALSE(things.empty());
    EXPECT_TRUE(has(things, "ml/rmse"));
    // terms of the user are before the generated ones
    EXPECT_EQ("cls/evaluation-metric", propose("?x IS ", Syntax::QUERY)[0]);
    // too many things to be offered w/o a word
    EXPECT_TRUE(propose("USES ", Syntax::RELATIONSHIP).empty());
    // HAS and generated terms can be queried, but not claimed
    EXPECT_EQ("HAS", propose("?x ha", Syntax::QUERY)[0]);
    EXPECT_FALSE(has(propose("ha", Syntax::RELATIONSHIP), "HAS"));
    EXPECT_EQ(
        (vector<string>{"mf/broken-link", "mf/broken-shortcut"}),
        propose("?x HAS broken", Syntax::QUERY));
    EXPECT_TRUE(propose("broken", Syntax::ATTRIBUTE).empty());
    // values
    EXPECT_EQ(
        (vector<string>{"headers", "list-items"}),
        propose("extract: ", Syntax::ATTRIBUTE));
    EXPECT_EQ(
        (vector<string>{"list-items"}), propose("?x HAS extract: li", Syntax::QUERY));

    // a used, but undefined class might be a typo itself
    EXPECT_EQ("", semantics.findSimilar(TermId{TermKind::CLASS, "evaluaton-metric"}));
    // WHEN the class is defined by the user, and its new parent on save THEN both are
    // known
    mind->remind().remember(
        semantics.define(TermId{TermKind::CLASS, "evaluation-metric"})->getOutline());
    Note* mae = outlineByKey(*mind, ML_MD)->getNoteByName("MAE");
    for(Outline* o:semantics.commit(
            SemanticTarget::of(mae),
            {CaveClaim::relationship("IS", "evaluation-metric"),
             CaveClaim::relationship("EXTENDS", "quality-measure")}))
    {
        mind->remind().remember(o);
    }
    EXPECT_TRUE(semantics.getVocabulary().isKnownClass("quality-measure"));
    EXPECT_EQ(
        "evaluation-metric",
        semantics.findSimilar(TermId{TermKind::CLASS, "evaluaton-metric"}));
}

TEST(CaveTestCase, CompletionUppercase)
{
    // GIVEN
    SemanticVocabulary vocabulary{};
    vocabulary.reset();
    using Syntax = SemanticCompletion::Syntax;
    auto uppercase = [&](const string& text) {
        return SemanticCompletion::uppercaseKeywords(vocabulary, text, Syntax::QUERY);
    };

    // WHEN / THEN finished keywords and known relationships are uppercase
    EXPECT_EQ("?x HAS price", uppercase("?x has price"));
    EXPECT_EQ("?x IS a, NOT ?x USES+ ml", uppercase("?x is a, not ?x uses+ ml"));
    EXPECT_EQ("?x HAS ", uppercase("?x has "));
    EXPECT_EQ("?x MATCHES \"is a\"", uppercase("?x matches \"is a\""));
    // AND nothing else is changed: unfinished words, names, values, quotes and unknown
    // words
    for(const char* text:
        {"?x has", "not", "?x HAS has: is", "\"a, b has c\"", "?x eats ml",
         "?x price 10", "?x HAS uses"})
    {
        EXPECT_EQ(text, uppercase(text));
    }
    EXPECT_EQ(
        "USES ml/uses",
        SemanticCompletion::uppercaseKeywords(
            vocabulary, "uses ml/uses", Syntax::RELATIONSHIP));
    // a keyword of queries only
    EXPECT_EQ(
        "matches x",
        SemanticCompletion::uppercaseKeywords(
            vocabulary, "matches x", Syntax::RELATIONSHIP));
    EXPECT_EQ(
        "uses it: x",
        SemanticCompletion::uppercaseKeywords(
            vocabulary, "uses it: x", Syntax::ATTRIBUTE));
}

TEST(CaveTestCase, ClassIsDefinedByNote)
{
    // GIVEN Ontology w/ N which has no claims
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    rememberClaims(
        *mind, noteNamed(outlineByKey(*mind, ML_MD), "RMSE"),
        {CaveClaim::relationship("IS", "metric")});
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);
    const string name{"Binomial Problem"};
    Note* n = mind->noteNew(o->getKey(), 1, &name, 1);

    // WHEN the user says that it is a class
    rememberClaims(*mind, n, {CaveClaim::relationship("IS", "mf/class")});

    // THEN it is defined and named by N
    const ClassTerm* clazz = semantics.getVocabulary().getClass("binomial-problem");
    ASSERT_NE(nullptr, clazz);
    EXPECT_EQ(n, clazz->definition);
    EXPECT_TRUE(semantics.checkOntology().empty());
    // AND the same works for other terms, a given name is kept
    rememberClaims(
        *mind, n,
        {CaveClaim::relationship("IS", "mf/attribute"),
         CaveClaim::attribute("key", "odds")});
    EXPECT_NE(nullptr, semantics.getVocabulary().getAttribute("odds"));
    rememberClaims(*mind, n, {CaveClaim::relationship("IS", "mf/verb")});
    EXPECT_NE(nullptr, semantics.getVocabulary().getVerb("BINOMIAL-PROBLEM"));

    // AND only classes which define terms are proposed, types of Ns are known
    set<string> proposed{};
    const auto syntax = SemanticCompletion::Syntax::RELATIONSHIP;
    const SemanticCompletion::Context context =
        SemanticCompletion::at("IS mf/", syntax);
    for(const auto& p:SemanticCompletion::match(
            SemanticCompletion::candidates(semantics, context, syntax), context))
    {
        proposed.insert(p.text);
    }
    EXPECT_EQ(
        (set<string>{"mf/attribute", "mf/class", "mf/taxonomy", "mf/verb"}), proposed);
    ASSERT_NE(nullptr, semantics.getVocabulary().getClass("mf/note"));
    EXPECT_EQ(
        TermOrigin::SYSTEM, semantics.getVocabulary().getClass("mf/note")->origin);
}

TEST(CaveTestCase, RenamedClassIsRenamedInClaims)
{
    // GIVEN class used by instances, anchor, sub class and template
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = noteNamed(ml, "RMSE");
    Note* mae = noteNamed(ml, "MAE");
    rememberClaims(
        *mind, rmse,
        {CaveClaim::relationship("IS", "metrics"),
         CaveClaim::attribute("children-are", "metrics")});
    rememberClaims(*mind, mae, {
        CaveClaim::relationship("IS", "metrics"),
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("children-claim", "IS cls/metrics"),
        CaveClaim::attribute("brief", "metrics")});
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);
    o->forgetNote(noteNamed(o, "metric"));
    Note* definition = noteNamed(o, "metrics");
    rememberClaims(*mind, definition, definition->getSemantics().claims);
    EXPECT_EQ((map<Outline*,size_t>{{ml, 4u}}), semantics.getClassClaims("metrics"));

    // WHEN N is not renamed / its name was never the name of the class
    EXPECT_EQ("", semantics.renamedClass(definition, "metrics", "metrics"));
    EXPECT_EQ("", semantics.renamedClass(definition, "metrics", ""));
    definition->setName("metric");
    EXPECT_EQ("", semantics.renamedClass(definition, "Measures", "metrics"));
    // WHEN the definition is renamed
    ASSERT_EQ("metric", semantics.renamedClass(definition, "metrics", "metrics"));
    set<Outline*> changed = semantics.renameClass("metrics", "metric");

    // THEN everything uses the new name
    EXPECT_EQ((set<Outline*>{ml, o}), changed);
    EXPECT_EQ("metric", Semantics::definedClass(definition->getSemantics()));
    EXPECT_EQ("cls/metric", rmse->getSemantics().claims[0].value);
    EXPECT_EQ("metric", rmse->getSemantics().claims[1].value);
    // AND duplicates are not created, other values are not touched
    ASSERT_EQ(3u, mae->getSemantics().claims.size());
    EXPECT_EQ("cls/metric", mae->getSemantics().claims[0].value);
    EXPECT_EQ("IS cls/metric", mae->getSemantics().claims[1].value);
    EXPECT_EQ("metrics", mae->getSemantics().claims[2].value);
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("metrics"));
    ASSERT_NE(nullptr, semantics.getVocabulary().getClass("metric"));
    EXPECT_EQ(definition, semantics.getVocabulary().getClass("metric")->definition);
    // AND read only Os stay as they are
    ml->setReadOnly(true);
    EXPECT_TRUE(semantics.getClassClaims("metric").empty());
    ml->setReadOnly(false);
}

TEST(CaveTestCase, IndexIsValidAfterSave)
{
    // GIVEN N w/ a link
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = noteNamed(ml, "RMSE");
    Note* mae = noteNamed(ml, "MAE");
    auto broken = [&]() {
        for(const SemanticRow& r:
            semantics.getSystemRows(SemanticTarget::of(mae), true))
        {
            if(r.claim.key == "mf/broken-link") return r.claim.value;
        }
        return string{};
    };
    mae->setDescription({new string{"See [RMSE](#rmse)."}});
    mind->remember(ML_MD);
    EXPECT_EQ("", broken());

    // WHEN the target is renamed, the text w/ the link is not changed
    rmse->setName("Root");
    mind->remember(ML_MD);
    // THEN the link is broken
    EXPECT_EQ("#rmse", broken());

    // WHEN the line is changed in place
    *mae->getDescription()[0] = "See [Root](#root).";
    mind->remember(ML_MD);
    // THEN the change is found
    EXPECT_EQ("", broken());
    // AND backlink and the new ID are known w/o another refresh
    bool linked{false};
    for(const SemanticRow& r:semantics.getIncomingRows(SemanticTarget::of(rmse)))
        linked |= r.target.note == mae;
    EXPECT_TRUE(linked);

    // WHEN plain text and metadata are changed (the index is kept)
    mae->setDescription({new string{"See [Root](#root)!"}});
    mae->setProgress(42);
    mind->remember(ML_MD);
    // THEN queries know it
    EXPECT_EQ(1u, SemanticQuery::run(semantics, "?x HAS mf/progress: 42%").rows.size());
    // AND change of claims made w/o commit() is found too
    mae->getSemantics().claims.push_back(CaveClaim::attribute("speed", "1"));
    mind->remember(ML_MD);
    EXPECT_EQ(1u, SemanticQuery::run(semantics, "?x HAS speed: 1").rows.size());
    EXPECT_NE(nullptr, semantics.getVocabulary().getAttribute("speed"));
}

namespace {

string classTreeOf(Semantics& semantics)
{
    string s{};
    for(const ClassNode& n:semantics.getClassTree()) {
        s += string(n.depth, '-') + n.name + "\n";
    }
    return s;
}

} // anonymous namespace

TEST(CaveTestCase, ClassTree)
{
    // GIVEN a taxonomy w/ two parents of a class and a cycle
    createRepository();
    stringToFile(ML_CAVE,
        "ml IS mf/notebook\n"
        "ml/rmse IS mf/note\nml/rmse HAS mf/name: RMSE\nml/rmse IS evaluation-metric\n"
        "evaluation-metric EXTENDS measure\n"
        "loss-function EXTENDS measure\n"
        "loss-function EXTENDS function\n"
        "ying EXTENDS yang\n"
        "yang EXTENDS ying\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN / THEN
    EXPECT_EQ((vector<string>{"function", "measure"}), [&]() {
        vector<string> parents = semantics.getParentClasses("cls/loss-function");
        sort(parents.begin(), parents.end());
        return parents;
    }());
    EXPECT_EQ(
        "function\n-loss-function\nmeasure\n-evaluation-metric\n-loss-function\nyang\n-"
        "ying\n",
        classTreeOf(semantics));

    // WHEN a new class w/ a parent is saved, and a parent of a class which exists is
    // given too
    Note* mae = outlineByKey(*mind, ML_MD)->getNoteByName("MAE");
    for(Outline* o:semantics.commit(
            SemanticTarget::of(mae),
            {CaveClaim::relationship("IS", "business-metric")},
            {{"business-metric", "measure"}, {"evaluation-metric", "function"}}))
    {
        mind->remind().remember(o);
    }

    // THEN the parent is in the definition of the new class, other classes are not
    // changed
    EXPECT_EQ(
        (vector<string>{"measure"}), semantics.getParentClasses("business-metric"));
    EXPECT_EQ(
        (vector<string>{"measure"}), semantics.getParentClasses("evaluation-metric"));
    ASSERT_NE(
        nullptr, semantics.getVocabulary().getClass("business-metric")->definition);
    EXPECT_EQ(2u, SemanticQuery::run(semantics, "?x IS measure").rows.size());
}

TEST(CaveTestCase, DuplicateClaims)
{
    // GIVEN
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* mae = outlineByKey(*mind, ML_MD)->getNoteByName("MAE");
    CaveClaim uses = CaveClaim::relationship("USES", "ai/agents");
    CaveClaim commented = uses;
    commented.comment = "why";
    CaveClaim atWork = uses;
    atWork.contexts = {"work"};
    CaveClaim negated = uses;
    negated.negated = true;

    // WHEN / THEN tags, comments and the source do not make another fact, contexts and
    // negation do
    EXPECT_TRUE(uses.isDuplicateOf(commented));
    CaveClaim suggested = uses;
    suggested.contexts = {"src:qwen"};
    suggested.tags = {CAVE_TAG_SUGGESTED};
    EXPECT_TRUE(uses.isDuplicateOf(suggested));
    EXPECT_FALSE(uses.isDuplicateOf(atWork));
    EXPECT_FALSE(uses.isDuplicateOf(negated));

    // WHEN claims are saved
    semantics.commit(SemanticTarget::of(mae), {
        uses,
        CaveClaim::attribute("price", "10 CZK"),
        CaveClaim::relationship("uses", "ai/agents"),
        CaveClaim::attribute("Price", "10 CZK"),
        commented,
        atWork});

    // THEN identical ones are saved once, and nothing what differs is lost
    EXPECT_EQ(
        (vector<CaveClaim>{
            uses, CaveClaim::attribute("price", "10 CZK"), commented, atWork}),
        mae->getSemantics().claims);
}

TEST(CaveTestCase, MissingDefinitionIsNotReplaced)
{
    // GIVEN terms which are used, but whose definitions are not in the repository
    createRepository();
    stringToFile(ML_CAVE,
        "ml IS mf/notebook\n"
        "ml/rmse IS mf/note\n"
        "ml/rmse HAS\n  mf/name: RMSE\n  quality: good\n"
        "ml/rmse IS evaluation-metric\n"
        "ml/rmse MEASURES ml/mae\n");
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* mae = outlineByKey(*mind, ML_MD)->getNoteByName("MAE");

    // WHEN they are used again together w/ a new class
    set<Outline*> changed = semantics.commit(SemanticTarget::of(mae), {
        CaveClaim::relationship("IS", "evaluation-metric"),
        CaveClaim::relationship("IS", "brand-new"),
        CaveClaim::relationship("MEASURES", "ml/rmse"),
        CaveClaim::attribute("quality", "bad")});
    for(Outline* o:changed) mind->remind().remember(o);

    // THEN only the new class is defined, the others wait for the user
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    semantics.getFacts();
    EXPECT_EQ(TermOrigin::DEFINED, vocabulary.getClass("brand-new")->origin);
    EXPECT_EQ(TermOrigin::USED, vocabulary.getClass("evaluation-metric")->origin);
    EXPECT_EQ(TermOrigin::USED, vocabulary.getVerb("MEASURES")->origin);
    EXPECT_EQ(TermOrigin::USED, vocabulary.getAttribute("quality")->origin);

    // THEN the Ontology check offers their definitions
    set<string> undefined{};
    for(const OntologyFinding& f:semantics.checkOntology()) {
        if(f.problem == OntologyFinding::Problem::UNDEFINED)
            undefined.insert(f.term.name);
    }
    EXPECT_EQ((set<string>{"MEASURES", "evaluation-metric", "quality"}), undefined);
}

namespace {

string noteSection(const string& name, const string& text)
{
    return "## " + name
        + " <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
          "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->\n"
        + text + "\n";
}

Note* newShortcut(
    Mind& mind, u_int16_t depth, const string& name, const SemanticTarget& target)
{
    Note* n = mind.noteNew(ML_MD, 1, &name, depth);
    mind.noteShortcutTo(n, target);
    return n;
}

set<string> namesOf(const vector<Note*>& notes)
{
    set<string> names{};
    for(Note* n:notes) names.insert(n->getName());
    return names;
}

} // anonymous namespace

TEST(CaveTestCase, ShortcutNoteTargets)
{
    // GIVEN Shortcut Ns w/ all kinds of (missing) links - "RMSE >>>" has the same
    // anchor as "RMSE"
    createRepository();
    stringToFile(
        ML_MD,
        "# Machine Learning\nML notebook.\n" + noteSection("RMSE >>>", "[RMSE](#rmse)")
            + noteSection("RMSE", "Root mean squared error.")
            + noteSection(
                "Agent guide >>>",
                "See https://mindforger.com and [agents](ai.md#agents).")
            + noteSection("AI >>>", "[AI](ai.md)")
            + noteSection("Renamed >>>", "[old](ai.md#old-name)")
            + noteSection("Lost >>>", "Text only.")
            + noteSection("Up ^^^", "[AI](ai.md)")
            + noteSection(">>> not a suffix", "[AI](ai.md)"));
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);
    auto target = [&](const string& name) {
        Note* n = noteNamed(ml, name);
        EXPECT_NE(nullptr, n) << name;
        return semantics.getShortcutTarget(n);
    };

    // WHEN targets are resolved THEN the link of the N is used
    EXPECT_EQ(SemanticTarget::of(noteNamed(ml, "RMSE")), target("RMSE >>>"));
    EXPECT_EQ(SemanticTarget::of(noteNamed(ai, "Agents")), target("Agent guide >>>"));
    EXPECT_EQ(SemanticTarget::of(ai), target("Renamed >>>"));
    EXPECT_FALSE(target("Lost >>>").isValid());
    // AND other Ns are not shortcuts
    EXPECT_FALSE(target("RMSE").isValid());
    EXPECT_FALSE(target("Up ^^^").isValid());
    EXPECT_FALSE(target(">>> not a suffix").isValid());
    EXPECT_FALSE(semantics.getShortcutTarget(nullptr).isValid());

    // AND shortcuts can be queried from both sides
    using Rows = vector<vector<string>>;
    EXPECT_EQ(
        (Rows{{"ai/agents"}}),
        SemanticQuery::run(semantics, "ml/agent-guide SHORTCUT-TO ?x").rows);
    EXPECT_EQ(
        (Rows{{"ml/agent-guide"}}),
        SemanticQuery::run(semantics, "ai/agents SHORTCUT-FROM ?x").rows);
    size_t shortcutFrom{0};
    for(const SemanticRow& r:semantics.getIncomingRows(target("Agent guide >>>"))) {
        if(r.claim.verb == Semantics::VERB_SHORTCUT_FROM) shortcutFrom++;
    }
    EXPECT_EQ(1u, shortcutFrom);
    // AND they are a class - w/ or w/o a target
    EXPECT_EQ(
        (Rows{{"ml/rmse"}, {"ml/agent-guide"}, {"ml/ai"}, {"ml/renamed"}, {"ml/lost"}}),
        SemanticQuery::run(semantics, "?x IS mf/shortcut-note").rows);
    // AND the ones to be fixed are found and suggested
    EXPECT_EQ(
        (Rows{{"ml/renamed", "ai.md#old-name"}, {"ml/lost", "no target"}}),
        SemanticQuery::run(semantics, "?x HAS mf/broken-shortcut: ?why").rows);
    bool suggested{false};
    for(const auto& s:SemanticQuery::suggestions(semantics)) {
        suggested |= s.second == "?x HAS mf/broken-shortcut: ?why";
    }
    EXPECT_TRUE(suggested);
    // AND N has a locator
    EXPECT_EQ(
        (Rows{{ML_MD + "#agent-guide"}}),
        SemanticQuery::run(semantics, "ml/agent-guide HAS mf/path: ?p").rows);
}

TEST(CaveTestCase, ShortcutNoteIsAliasOnlyOfTheSameThing)
{
    // GIVEN header grammar and shortcuts to N w/ the same and w/ another name
    createRepository();
    stringToFile(ML_MD,
        "# Machine Learning\nML notebook.\n"
        + noteSection("RMSE: Root Mean Squared Error", "Metric.")
        + noteSection("RMSE >>>", "[RMSE](#rmse--root-mean-squared-error)")
        + noteSection("Agents >>>", "[metric](#rmse--root-mean-squared-error)")
        + noteSection("RMSE | error >>>", "No link."));
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    semantics.commit(
        SemanticTarget::of(ml),
        {CaveClaim::attribute(Semantics::KEY_EXTRACT, Semantics::EXTRACT_HEADERS)});
    auto aliases = [&](const string& name) {
        size_t count{0};
        for(const SemanticRow& r:
            semantics.getSystemRows(SemanticTarget::of(noteNamed(ml, name)), false))
        {
            if(r.claim.verb == Semantics::VERB_ALIAS) count++;
        }
        return count;
    };

    // WHEN relationships are derived THEN ALIAS means the same name, the link wins over
    // the name
    EXPECT_EQ(1u, aliases("RMSE >>>"));
    EXPECT_EQ(0u, aliases("Agents >>>"));
    // AND the name is used if there is no link
    EXPECT_EQ(1u, aliases("RMSE | error >>>"));
    EXPECT_EQ(
        SemanticTarget::of(noteNamed(ml, "RMSE: Root Mean Squared Error")),
        semantics.getShortcutTarget(noteNamed(ml, "RMSE | error >>>")));
}

TEST(CaveTestCase, ShortcutNoteSurvivesRenameOfItsTarget)
{
    // GIVEN Shortcut Ns to N and to O created by MindForger
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);
    Note* agents = noteNamed(ai, "Agents");
    Note* shortcut = newShortcut(*mind, 1, "Agents >>>", SemanticTarget::of(agents));
    Note* toNotebook = newShortcut(*mind, 1, "AI >>>", SemanticTarget::of(ai));
    // AND shortcut w/o target and shortcut w/ own text (stencil)
    Note* lost = newShortcut(*mind, 1, "Lost >>>", SemanticTarget{});
    EXPECT_EQ(string::npos, lost->getDescriptionAsString().find("]("));
    Note* mae = noteNamed(ml, "MAE");
    mind->noteShortcutTo(mae, SemanticTarget::of(ai));
    EXPECT_EQ(
        "[Artificial Intelligence](ai.md)\n\nMean absolute error.\n",
        mae->getDescriptionAsString());
    EXPECT_EQ("[Agents](ai.md#agents)\n\n", shortcut->getDescriptionAsString());
    EXPECT_EQ(
        "[Artificial Intelligence](ai.md)\n\n", toNotebook->getDescriptionAsString());
    EXPECT_NE(string::npos, fileText(ML_CAVE).find("SHORTCUT-TO ai/agents"));
    EXPECT_FALSE(mind->noteShortcutRepair(shortcut));

    // WHEN the target is renamed and everything is loaded from files again
    agents->setName("LLM (agents)");
    mind->remember(AI_MD);
    mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ml = outlineByKey(*mind, ML_MD);
    agents = noteNamed(outlineByKey(*mind, AI_MD), "LLM (agents)");
    ASSERT_NE(nullptr, agents);
    shortcut = noteNamed(ml, "Agents >>>");
    ASSERT_NE(nullptr, shortcut);

    // THEN the target is still known and the broken link can be repaired - once
    EXPECT_EQ(SemanticTarget::of(agents), semantics.getShortcutTarget(shortcut));
    EXPECT_EQ("ai.md#agents", semantics.getRepairableShortcutLink(shortcut));
    EXPECT_TRUE(mind->noteShortcutRepair(shortcut));
    EXPECT_NE(
        string::npos,
        fileText(ML_MD).find("[Agents](ai.md#" + agents->getMangledName() + ")"));
    EXPECT_EQ("", semantics.getRepairableShortcutLink(shortcut));
    EXPECT_FALSE(mind->noteShortcutRepair(shortcut));
}

TEST(CaveTestCase, ShortcutNotesOfDeletedTargets)
{
    // GIVEN shortcuts to a child N, to its O and between Ns of the same section
    createRepository();
    stringToFile(AI_MD,
        "# Artificial Intelligence\nAI notebook.\n"
        + noteSection("RMSE >>>", "[RMSE](ml.md#rmse)")
        + noteSection("ML >>>", "[ML](ml.md)"));
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    newShortcut(*mind, 2, "MAE >>>", SemanticTarget::of(noteNamed(ml, "MAE")));

    // WHEN N, its parent, or O is to be deleted THEN shortcuts which stay are known
    EXPECT_EQ(
        (set<string>{"RMSE >>>"}),
        namesOf(semantics.getShortcutsTo(SemanticTarget::of(noteNamed(ml, "RMSE")))));
    EXPECT_EQ(
        (set<string>{"MAE >>>"}),
        namesOf(semantics.getShortcutsTo(SemanticTarget::of(noteNamed(ml, "MAE")))));
    EXPECT_EQ(
        (set<string>{"RMSE >>>"}),
        namesOf(
            semantics.getShortcutsTo(SemanticTarget::of(noteNamed(ml, "Scorers")))));
    EXPECT_EQ(
        (set<string>{"RMSE >>>", "ML >>>"}),
        namesOf(semantics.getShortcutsTo(SemanticTarget::of(ml))));
    EXPECT_TRUE(semantics.getShortcutsTo(SemanticTarget{}).empty());
}

TEST(CaveTestCase, OllamaContextFitsThePrompt)
{
    // GIVEN prompts of different sizes WHEN the context is requested THEN long prompts
    // are not cut
    EXPECT_EQ(0, OllamaWingman::contextSizeFor(0));
    EXPECT_EQ(0, OllamaWingman::contextSizeFor(9000));
    EXPECT_EQ(8192, OllamaWingman::contextSizeFor(12000));
    EXPECT_EQ(16384, OllamaWingman::contextSizeFor(30000));
}

TEST(CaveTestCase, DiagramShowsClaimsOfUser)
{
    // GIVEN RMSE w/ a class, attribute and relationships, one of them claimed by MAE
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = noteNamed(ml, "RMSE");
    Note* mae = noteNamed(ml, "MAE");
    const string agents = semantics.getId(
        SemanticTarget::of(noteNamed(outlineByKey(*mind, AI_MD), "Agents")));
    CaveClaim negated = CaveClaim::relationship("USES", "ruled-out");
    negated.negated = true;
    CaveClaim suggested = CaveClaim::attribute("cost", "1 CZK");
    suggested.tags.push_back(CAVE_TAG_SUGGESTED);
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("price", "10 CZK"),
        CaveClaim::relationship("USES", agents),
        negated,
        suggested});
    rememberClaims(*mind, mae, {
        CaveClaim::relationship("USES", semantics.getId(SemanticTarget::of(rmse)))});

    // WHEN the diagram is made
    SemanticDiagram d = SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), false, false);

    // THEN it has facts of the user only and incoming relationship is as it was claimed
    ASSERT_EQ(1u, d.classes.size());
    EXPECT_EQ("cls/metric", d.classes[0].claim.value);
    ASSERT_EQ(1u, d.attributes.size());
    EXPECT_EQ("price", d.attributes[0].claim.key);
    ASSERT_EQ(2u, d.relationships.size());
    EXPECT_EQ("USES", d.relationships[0].verb);
    EXPECT_FALSE(d.relationships[0].incoming);
    ASSERT_EQ(1u, d.relationships[0].things.size());
    EXPECT_EQ("Agents", d.relationships[0].things[0].target.getName());
    EXPECT_EQ("USES", d.relationships[1].verb);
    EXPECT_TRUE(d.relationships[1].incoming);
    ASSERT_EQ(1u, d.relationships[1].things.size());
    EXPECT_EQ(mae, d.relationships[1].things[0].target.note);

    // WHEN generated claims are shown THEN nothing is collapsed
    SemanticDiagram g = SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), true, true);
    EXPECT_GT(d.generated, 0u);
    EXPECT_EQ(d.generated, g.generated);
    size_t shown = g.classes.size() + g.attributes.size();
    for(const auto& r:g.relationships) shown += r.things.size();
    EXPECT_EQ(4u + g.generated, shown);

    // WHEN there is no O/N THEN the diagram is empty
    SemanticDiagram e = SemanticDiagram::of(semantics, SemanticTarget{}, true, true);
    EXPECT_TRUE(e.classes.empty() && e.attributes.empty() && e.relationships.empty());
    EXPECT_EQ(0u, e.generated);
}

TEST(CaveTestCase, DiagramShowsMissingAttributes)
{
    // GIVEN a class which expects two attributes and a relationship
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("unit", "CZK")});
    Outline* ontology =
        semantics.addExpectations("metric", {"unit", "direction", "USES"});
    ASSERT_NE(nullptr, ontology);
    mind->remind().remember(ontology);

    // WHEN the diagram is made
    SemanticDiagram d = SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), false, false);

    // THEN only the attribute which is not there is missing
    ASSERT_EQ(1u, d.missing.size());
    EXPECT_EQ("direction", d.missing[0].term);
    EXPECT_EQ("metric", d.missing[0].clazz);

    // WHEN the attribute is filled in THEN nothing is missing
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "metric"),
        CaveClaim::attribute("unit", "CZK"),
        CaveClaim::attribute("direction", "lower")});
    EXPECT_TRUE(SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), false, false).missing.empty());
}

TEST(CaveTestCase, DiagramLimitsThings)
{
    // GIVEN a N w/ more classes and related things than it is readable
    const size_t max = SemanticDiagram::MAX_THINGS;
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    vector<CaveClaim> claims{};
    for(size_t i=0; i<max+2; i++) {
        claims.push_back(CaveClaim::relationship("USES", "thing-" + to_string(i)));
        claims.push_back(CaveClaim::relationship("IS", "class-" + to_string(i)));
    }
    rememberClaims(*mind, rmse, claims);
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN the diagram is made w/ and w/o the limit
    SemanticDiagram limited = SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), false, false);
    SemanticDiagram all = SemanticDiagram::of(
        semantics, SemanticTarget::of(rmse), false, true);

    // THEN things over the limit are counted
    ASSERT_EQ(1u, limited.relationships.size());
    EXPECT_EQ(max, limited.relationships[0].things.size());
    EXPECT_EQ(2u, limited.relationships[0].more);
    EXPECT_EQ(max, limited.classes.size());
    EXPECT_EQ(2u, limited.moreClasses);
    ASSERT_EQ(1u, all.relationships.size());
    EXPECT_EQ(max + 2, all.relationships[0].things.size());
    EXPECT_EQ(0u, all.relationships[0].more);
    EXPECT_EQ(0u, all.moreClasses);
}

TEST(CaveTestCase, QueryOfSimilarThings)
{
    // GIVEN claims WHEN the query is made THEN it finds things which share them
    EXPECT_EQ(
        "?x HAS price: 10 CZK",
        SemanticQuery::similarTo(CaveClaim::attribute("price", "10 CZK")));
    EXPECT_EQ(
        "?x HAS note: \"a, b\"",
        SemanticQuery::similarTo(CaveClaim::attribute("note", "a, b")));
    EXPECT_EQ(
        "?x HAS price", SemanticQuery::similarTo(CaveClaim::attribute("price", "")));
    EXPECT_EQ(
        "?x USES core",
        SemanticQuery::similarTo(CaveClaim::relationship("USES", "core")));
    EXPECT_EQ(
        "?x USES ?y", SemanticQuery::similarTo(CaveClaim::relationship("USES", "")));
    EXPECT_EQ(
        "ml LEARNS ?x",
        SemanticQuery::similarTo(CaveClaim::relationship("← LEARNS", "ml")));
}

/*
 * Taxonomies: trees of classes in the Ontology -
 * skunkworks/semantic-memory/SM_TAXONOMIES.md
 */

namespace {

using Rows = vector<vector<string>>;

/**
 * @brief Ontology w/ two taxonomies, only their roots have claims.
 */
unique_ptr<Mind> learnTaxonomies()
{
    createRepository();
    stringToFile(ONTOLOGY_MD,
        "# Ontology <!-- Metadata: type: Outline; tags: mindforger-ontology; -->\n\n"
        "# Relationship Types\n# Classes\n# Attributes\n# Taxonomies\n"
        "## Machine learning <!-- Metadata: type: Note; id: mlml; -->\n"
        "### Metric\nHow good it is.\n"
        "#### Evaluation metric\n"
        "##### Regression metric\n"
        "### Model\n"
        "## Road cycling <!-- Metadata: type: Note; id: rcrc; -->\n"
        "### Training\n"
        "#### Interval training\n");
    stringToFile(REPOSITORY_DIR + "/memory/mindforger-ontology.cave",
        "mindforger-ontology IS mf/notebook\nmindforger-ontology IS mf/ontology\n\n"
        "mindforger-ontology/machine-learning IS mf/note\n"
        "mindforger-ontology/machine-learning HAS mf/id: mlml\n"
        "mindforger-ontology/machine-learning HAS mf/name: \"Machine learning\"\n"
        "mindforger-ontology/machine-learning IS mf/taxonomy\n"
        "mindforger-ontology/machine-learning EXPECTS direction\n\n"
        "mindforger-ontology/road-cycling IS mf/note\n"
        "mindforger-ontology/road-cycling HAS mf/id: rcrc\n"
        "mindforger-ontology/road-cycling HAS mf/name: \"Road cycling\"\n"
        "mindforger-ontology/road-cycling IS mf/taxonomy\n"
        "mindforger-ontology/road-cycling EXPECTS distance\n");
    return learnRepository();
}

/**
 * @brief Generated super classes: "VERB class (path)".
 */
vector<string> superClassesOf(Semantics& semantics, Note* n)
{
    vector<string> result{};
    for(const SemanticRow& r:semantics.getSystemRows(SemanticTarget::of(n), false)) {
        if(!r.inherited) continue;
        const CaveClaim& c = r.claim;
        result.push_back(c.verb + " " + c.value + " (" + c.comment + ")");
    }
    return result;
}

} // anonymous namespace

TEST(CaveTestCase, TaxonomyIsGivenByNestedNotes)
{
    // GIVEN Ns below a root w/ the only claim
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    ASSERT_NE(nullptr, o);

    // WHEN / THEN they are classes, sections are not
    EXPECT_EQ(
        "machine-learning\n-metric\n--evaluation-metric\n---regression-metric\n-model\n"
        "road-cycling\n-training\n--interval-training\n",
        classTreeOf(semantics));
    const ClassTerm* metric = semantics.getVocabulary().getClass("metric");
    ASSERT_NE(nullptr, metric);
    EXPECT_EQ(noteNamed(o, "Metric"), metric->definition);
    EXPECT_EQ(TermOrigin::DEFINED, metric->origin);
    EXPECT_EQ("How good it is.", metric->description);
    EXPECT_FALSE(metric->taxonomy);
    EXPECT_TRUE(semantics.getVocabulary().getClass("road-cycling")->taxonomy);
    EXPECT_TRUE(semantics.checkOntology().empty());
    EXPECT_EQ(2u, SemanticQuery::run(semantics, "?x IS mf/taxonomy").rows.size());
    // AND the definition is shown, but it is not stored
    const SemanticTarget t = SemanticTarget::of(noteNamed(o, "Metric"));
    set<string> shown{};
    for(bool attributes:{true, false}) {
        for(const SemanticRow& r:semantics.getSystemRows(t, attributes)) {
            const CaveClaim& c = r.claim;
            if(c.comment != "taxonomy: Machine learning") continue;
            shown.insert(
                c.verb + " " + (c.isAttribute() ? c.key + ": " : "") + c.value);
        }
    }
    EXPECT_EQ(
        (set<string>{
            "IS mf/class", "HAS class: metric", "EXTENDS cls/machine-learning"}),
        shown);
    mind->remember(o->getKey());
    EXPECT_TRUE(noteNamed(o, "Metric")->getSemantics().claims.empty());
    const string cave = fileText(REPOSITORY_DIR + "/memory/mindforger-ontology.cave");
    EXPECT_EQ(string::npos, cave.find("EXTENDS"));
    // AND every fact is there just once
    size_t extends{0};
    for(const SemanticFact& f:semantics.getFacts()) {
        extends += f.verb == "EXTENDS" && f.subject == "cls/metric";
    }
    EXPECT_EQ(1u, extends);

    // WHEN the description of a class w/o claims is changed THEN it is known
    noteNamed(o, "Metric")->setDescription({new string{"A number."}});
    mind->remember(o->getKey());
    EXPECT_EQ("A number.", semantics.getVocabulary().getClass("metric")->description);
}

TEST(CaveTestCase, TaxonomyPathToTheRoot)
{
    // GIVEN N which is and which is about classes of different taxonomies
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "regression-metric"),
        CaveClaim::relationship("ABOUT", "cls/interval-training")});

    // WHEN / THEN super classes are generated from the nearest one to the root
    EXPECT_EQ(
        (vector<string>{
            "IS cls/evaluation-metric (evaluation-metric > regression-metric)",
            "IS cls/metric (metric > evaluation-metric > regression-metric)",
            "IS cls/machine-learning (machine-learning > metric > evaluation-metric > "
            "regression-metric)",
            "ABOUT cls/training (training > interval-training)",
            "ABOUT cls/road-cycling (road-cycling > training > interval-training)"}),
        superClassesOf(semantics, rmse));
    // AND they are neither stored nor facts
    EXPECT_EQ(2u, rmse->getSemantics().claims.size());
    EXPECT_EQ((Rows{{"cls/regression-metric"}, {"mf/note"}}),
        SemanticQuery::run(semantics, "ml/rmse IS ?c").rows);
    // AND both ways are found from any level, together too
    for(const char* query:{
        "?x IS machine-learning", "?x IS cls/metric",
        "?x ABOUT cls/road-cycling", "?x ABOUT cls/training",
        "?x IS machine-learning, ?x ABOUT cls/road-cycling"})
    {
        EXPECT_EQ((Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, query).rows)
            << query;
    }
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x IS road-cycling").rows.empty());
    // AND only what the thing is gives it a template
    EXPECT_EQ(
        (Rows{{"direction"}}),
        SemanticQuery::run(semantics, "ml/rmse HAS mf/missing: ?w").rows);

    // WHEN the map is shown THEN the path is collapsed
    SemanticTarget t = SemanticTarget::of(rmse);
    ASSERT_EQ(1u, SemanticDiagram::of(semantics, t, false, false).classes.size());
    EXPECT_LT(3u, SemanticDiagram::of(semantics, t, true, true).classes.size());

    // WHEN the user claims or rejects a super class THEN it is not generated
    CaveClaim no = CaveClaim::relationship("IS", "metric");
    no.negated = true;
    rememberClaims(*mind, rmse, {
        CaveClaim::relationship("IS", "regression-metric"),
        CaveClaim::relationship("IS", "evaluation-metric"), no});
    EXPECT_EQ(
        (vector<string>{"IS cls/machine-learning (machine-learning > metric > "
                        "evaluation-metric > regression-metric)"}),
        superClassesOf(semantics, rmse));

    // WHEN the class is given by an anchor THEN the path is the same
    Note* scorers = noteNamed(outlineByKey(*mind, ML_MD), "Scorers");
    rememberClaims(*mind, rmse, {});
    rememberClaims(*mind, scorers, {
        CaveClaim::attribute("children-are", "evaluation-metric")});
    EXPECT_EQ((vector<string>{
        "IS cls/metric (metric > evaluation-metric)",
        "IS cls/machine-learning (machine-learning > metric > evaluation-metric)"}),
        superClassesOf(semantics, rmse));
}

TEST(CaveTestCase, TaxonomyMoveSecondParentAndCycle)
{
    // GIVEN
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    rememberClaims(*mind, rmse, {CaveClaim::relationship("IS", "regression-metric")});

    // WHEN a branch is promoted THEN its instances are reclassified, they are not
    // touched
    mind->notePromote(noteNamed(o, "Evaluation metric"), nullptr);
    mind->remember(o->getKey());
    EXPECT_EQ(
        (vector<string>{"machine-learning"}),
        semantics.getParentClasses("evaluation-metric"));
    EXPECT_EQ(
        (vector<string>{
            "IS cls/evaluation-metric (evaluation-metric > regression-metric)",
            "IS cls/machine-learning (machine-learning > evaluation-metric > "
            "regression-metric)"}),
        superClassesOf(semantics, rmse));

    // WHEN a class has another parent THEN both ways are followed, the common root is
    // there once
    rememberClaims(*mind, noteNamed(o, "Regression metric"), {
        CaveClaim::relationship("EXTENDS", "model")});
    vector<string> parents = semantics.getParentClasses("regression-metric");
    EXPECT_EQ(
        (set<string>{"evaluation-metric", "model"}),
        (set<string>{parents.begin(), parents.end()}));
    EXPECT_EQ(3u, superClassesOf(semantics, rmse).size());

    // WHEN classes extend each other THEN it ends
    rememberClaims(*mind, noteNamed(o, "Machine learning"), {
        CaveClaim::relationship("IS", "mf/taxonomy"),
        CaveClaim::relationship("EXTENDS", "regression-metric")});
    EXPECT_EQ(3u, superClassesOf(semantics, rmse).size());
}

TEST(CaveTestCase, TaxonomyProblems)
{
    // GIVEN
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();

    // WHEN two Ns have the same name THEN it is reported
    noteNamed(o, "Model")->setName("Training");
    mind->remember(o->getKey());
    vector<OntologyFinding> findings = semantics.checkOntology();
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ(OntologyFinding::Problem::DUPLICATE_TERM, findings[0].problem);
    EXPECT_EQ("training", findings[0].term.name);
    noteNamed(o, "Training")->setName("Model");
    mind->remember(o->getKey());

    // WHEN a taxonomy is not in the Ontology THEN it is ignored and reported
    rememberClaims(*mind, noteNamed(outlineByKey(*mind, ML_MD), "Scorers"), {
        CaveClaim::relationship("IS", "mf/taxonomy")});
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("rmse"));
    EXPECT_EQ(1u, countFindings(
        semantics.checkOntology(), OntologyFinding::Problem::IGNORED_TAXONOMY));

    // WHEN N is not a class THEN its children belong to the class above it
    CaveClaim no = CaveClaim::relationship("IS", "mf/class");
    no.negated = true;
    rememberClaims(*mind, noteNamed(o, "Evaluation metric"), {no});
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("evaluation-metric"));
    EXPECT_EQ(
        (vector<string>{"metric"}), semantics.getParentClasses("regression-metric"));

    // WHEN N has a stored definition THEN its name is kept
    rememberClaims(*mind, noteNamed(o, "Regression metric"), {
        CaveClaim::relationship("IS", "mf/class"),
        CaveClaim::attribute("class", "regression-score")});
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("regression-metric"));
    EXPECT_EQ(
        (vector<string>{"metric"}), semantics.getParentClasses("regression-score"));
}

TEST(CaveTestCase, TaxonomyDefinitionWinsOverDuplicates)
{
    // GIVEN class defined in Classes w/ its own parent and template, and by two
    // taxonomies
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Note* used = noteNamed(o, "Metric");
    Note* second = noteNamed(o, "Training");
    second->setName("Metric");
    Note* orphan = new Note{o};
    orphan->setName("metric");
    orphan->setDepth(1);
    orphan->completeProperties(o->getModified());
    orphan->getSemantics().claims = {
        CaveClaim::relationship("IS", "mf/class"),
        CaveClaim::attribute("class", "metric"),
        CaveClaim::relationship("EXTENDS", "cls/model"),
        CaveClaim::relationship("EXPECTS", "unit")};
    // below the section Classes, which is above Taxonomies
    o->addNote(orphan, 2);
    mind->remember(o->getKey());
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");

    // WHEN a thing is classified
    rememberClaims(*mind, rmse, {CaveClaim::relationship("IS", "metric")});

    // THEN the definition in the first taxonomy is used, others add nothing
    EXPECT_EQ(used, semantics.getVocabulary().getClass("metric")->definition);
    EXPECT_EQ(
        (vector<string>{"machine-learning"}), semantics.getParentClasses("metric"));
    EXPECT_EQ(
        (vector<string>{"IS cls/machine-learning (machine-learning > metric)"}),
        superClassesOf(semantics, rmse));
    EXPECT_EQ(
        (Rows{{"direction"}}),
        SemanticQuery::run(semantics, "ml/rmse HAS mf/missing: ?w").rows);
    // AND both ignored ones are reported w/ the used one
    set<const Note*> ignored{};
    for(const OntologyFinding& f:semantics.checkOntology()) {
        EXPECT_EQ(OntologyFinding::Problem::DUPLICATE_TERM, f.problem);
        EXPECT_EQ(used, f.used.note);
        ignored.insert(f.definition.note);
    }
    EXPECT_EQ((set<const Note*>{orphan, second}), ignored);
    // AND rename of an ignored one does not rename the class
    EXPECT_EQ("metric", semantics.getDefinedClass(used));
    EXPECT_EQ("", semantics.getDefinedClass(second));
    EXPECT_EQ("", semantics.getDefinedClass(orphan));

    // WHEN the used one is deleted THEN the next one replaces it
    o->forgetNote(used);
    semantics.invalidate();
    EXPECT_EQ(second, semantics.getVocabulary().getClass("metric")->definition);
    EXPECT_EQ((vector<string>{"road-cycling"}), semantics.getParentClasses("metric"));
}

TEST(CaveTestCase, ClassPlaces)
{
    // GIVEN class w/ two parents
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    rememberClaims(*mind, noteNamed(o, "Regression metric"), {
        CaveClaim::relationship("EXTENDS", "model")});

    // WHEN / THEN every parent is a place, given by the path from the root
    vector<string> places = semantics.getClassPlaces("cls/regression-metric");
    EXPECT_EQ(
        (set<string>{
            "machine-learning > metric > evaluation-metric",
            "machine-learning > model"}),
        (set<string>{places.begin(), places.end()}));
    EXPECT_TRUE(semantics.getClassPlaces("machine-learning").empty());

    // WHEN classes extend each other THEN it ends
    rememberClaims(*mind, noteNamed(o, "Machine learning"), {
        CaveClaim::relationship("IS", "mf/taxonomy"),
        CaveClaim::relationship("EXTENDS", "regression-metric")});
    EXPECT_EQ(2u, semantics.getClassPlaces("regression-metric").size());
}

TEST(CaveTestCase, AcceptedSuggestionDefinesNewTerms)
{
    // GIVEN suggestions w/ terms which are not in the Ontology
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    mind->outlineNew(semantics.createOntology());
    CaveClaim use = CaveClaim::relationship("HAS-USE", "forecasting");
    use.contexts = {"src:test"};
    CaveClaim origin = CaveClaim::attribute("origin", "1950");
    origin.contexts = {"src:test"};
    ASSERT_EQ(ml, semantics.suggest(
        "ml/mae", {CaveClaim::relationship("IS", "error-metric"), use, origin}, ml));

    // WHEN / THEN they are not words of the user until they are accepted
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("error-metric"));
    EXPECT_EQ(nullptr, semantics.getVocabulary().getVerb("HAS-USE"));
    EXPECT_TRUE(semantics.checkOntology().empty());

    // WHEN some are accepted and one is rejected
    vector<SemanticSuggestion> all = semantics.getSuggestions();
    ASSERT_EQ(3u, all.size());
    set<Outline*> changed = semantics.review({all[0], all[1]}, true);
    EXPECT_EQ((set<Outline*>{ml, semantics.getOntology()}), changed);
    for(Outline* o:changed) mind->remind().remember(o);
    all = semantics.getSuggestions();
    ASSERT_EQ(1u, all.size());
    EXPECT_EQ((set<Outline*>{ml}), semantics.review(all, false));
    mind->remind().remember(ml);

    // THEN terms of the accepted ones are defined, the rejected one is remembered
    EXPECT_EQ(
        TermOrigin::DEFINED,
        semantics.getVocabulary().getClass("error-metric")->origin);
    EXPECT_EQ(
        TermOrigin::DEFINED, semantics.getVocabulary().getVerb("HAS-USE")->origin);
    EXPECT_EQ(nullptr, semantics.getVocabulary().getAttribute("origin"));
    EXPECT_TRUE(semantics.checkOntology().empty());
    EXPECT_EQ(
        (Rows{{"ml/mae"}}),
        SemanticQuery::run(semantics, "?x HAS-USE forecasting").rows);
    EXPECT_EQ(nullptr, semantics.suggest("ml/mae", origin, ml));
}

TEST(CaveTestCase, WikidataParse)
{
    // GIVEN / WHEN / THEN the text to be searched for
    EXPECT_EQ("Mean Error", Wikidata::searchText("ME: Mean Error"));
    EXPECT_EQ("K2", Wikidata::searchText("K2"));
    EXPECT_NE(
        string::npos,
        Wikidata::searchUrl("a&b \xC5\xBE").find("&search=a%26b%20%C5%BE"));

    // WHEN things are found
    string error{};
    vector<Wikidata::Item> items = Wikidata::parseItems(
        R"({"search": [{"id": "Q1", "label": "K2", "description": "mountain"},
                       {"id": "Q2", "label": "K2 film"}, {"label": "no id"}]})",
        error);
    // THEN
    EXPECT_EQ("", error);
    ASSERT_EQ(2u, items.size());
    EXPECT_EQ("mountain", items[0].description);
    EXPECT_EQ("Q2", items[1].id);

    // WHEN the response is wrong THEN there is an error
    for(const char* wrong:{"", "<html>", "[]", "{}", "{\"search\": \"\xff\"}"}) {
        error.clear();
        EXPECT_TRUE(Wikidata::parseItems(wrong, error).empty());
        EXPECT_NE("", error) << wrong;
    }
    EXPECT_TRUE(Wikidata::parseClaims(R"({"error": {"info": "gone"}})", error).empty());
    EXPECT_EQ("gone", error);
    // AND unexpected types do no harm
    error.clear();
    for(const char* odd:{
        R"({"entities": 1})", R"({"entities": {"Q1": 1}})",
        R"({"entities": {"Q1": {"claims": []}}})",
        R"({"entities": {"Q1": {"claims": {"P1": [1, {"rank": "normal"},
            {"rank": "normal", "mainsnak": 1},
            {"rank": "normal", "mainsnak": {"datatype": "time",
             "datavalue": {"value": {"time": 1, "precision": "x"}}}}]}}}})"})
    {
        EXPECT_TRUE(Wikidata::parseClaims(odd, error).empty()) << odd;
    }
}

TEST(CaveTestCase, WikidataSuggestions)
{
    // GIVEN response w/ all kinds of statements
    auto statement = [](const string& type, const string& value,
                        const string& rank = "normal") {
        return R"({"rank": ")" + rank + R"(", "mainsnak": {"datatype": ")" + type
            + R"(", "datavalue": {"value": )" + value + "}}}";
    };
    const string response = R"({"entities": {"Q9": {"claims": {)"
        R"("P100": [)" + statement("external-id", R"("x1")") + "],"
        R"("P6104": [)" + statement("wikibase-item", R"({"id": "Q100"})") + "],"
        R"("P1": [)" + statement("wikibase-item", R"({"id": "Q3"})") + ","
            + statement("wikibase-item", R"({"id": "Q4"})") + "],"
        R"("P2": [)" + statement("time",
            R"({"time": "+1974-00-00T00:00:00Z", "precision": 9})") + "],"
        R"("P3": [)" + statement("quantity",
            R"({"amount": "+8.5", "unit": "http://www.wikidata.org/entity/Q5"})")
            + "],"
        R"("P4": [)" + statement("quantity", R"({"amount": "+1", "unit": "1"})")
            + "," + statement("quantity", R"({"amount": "-2", "unit": "1"})",
                              "preferred")
            + "," + statement("quantity", R"({"amount": "+3", "unit": "1"})",
                              "deprecated") + "],"
        R"("P31": [)" + statement("wikibase-item", R"({"id": "Q6"})") + "]"
        "}}}}";
    string error{};
    vector<Wikidata::Claim> claims = Wikidata::parseClaims(response, error);
    ASSERT_EQ("", error);
    ASSERT_EQ(6u, claims.size());
    EXPECT_EQ("P31", claims[0].property);
    // AND names
    ASSERT_EQ(1u, Wikidata::labelsUrls(claims).size());
    map<string,string> labels{};
    Wikidata::parseLabels(
        R"({"entities": {
            "P31": {"labels": {"en": {"value": "instance of"}}},
            "P1": {"labels": {"en": {"value": "different from"}}},
            "P2": {"labels": {"en": {"value": "inception"}}},
            "P3": {"labels": {"en": {"value": "elevation above sea level"}}},
            "P4": {"labels": {"en": {"value": "score"}}},
            "Q3": {"labels": {"mul": {"value": "RMSE"}}},
            "Q4": {"labels": {"en": {"value": "Mean Scaled Error"},
                              "mul": {"value": "MSE"}}},
            "Q5": {"labels": {"en": {"value": "metre"}}},
            "Q6": {"labels": {"en": {"value": "error metric"}}}}})",
        labels, error);
    ASSERT_EQ("", error);
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* mae = noteNamed(ml, "MAE");

    // WHEN they are suggested
    ASSERT_EQ(ml, Wikidata::suggest(
        semantics, SemanticTarget::of(mae), "Q9", claims, labels));

    // THEN known names are Notes, others are free entities
    vector<string> suggested{};
    for(const CaveClaim& c:mae->getSemantics().claims) {
        EXPECT_TRUE(c.isSuggested());
        EXPECT_EQ((vector<string>{"src:wikidata-Q9"}), c.contexts);
        suggested.push_back(
            c.verb + " " + (c.isAttribute() ? c.key + ": " : "") + c.value);
    }
    EXPECT_EQ(
        (vector<string>{
            "IS cls/error-metric", "DIFFERENT-FROM ml/rmse",
            "DIFFERENT-FROM mean-scaled-error", "HAS inception: 1974",
            "HAS elevation-above-sea-level: 8.5 metre", "HAS score: -2"}),
        suggested);
    // AND they survive save and load
    mind->remind().remember(ml);
    mind = learnRepository();
    EXPECT_EQ(6u, mind->remind().getSemantics().getSuggestions().size());

    // WHEN it is asked again THEN there is nothing new
    ml = outlineByKey(*mind, ML_MD);
    EXPECT_EQ(nullptr, Wikidata::suggest(
        mind->remind().getSemantics(), SemanticTarget::of(noteNamed(ml, "MAE")), "Q9",
        claims, labels));
}

TEST(CaveTestCase, WikidataClassExtends)
{
    // GIVEN Note which defines a class
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Note* metric = noteNamed(semantics.getOntology(), "Metric");
    // WHEN
    ASSERT_NE(nullptr, Wikidata::suggest(
        semantics, SemanticTarget::of(metric), "Q9",
        {{"P31", "Q1", "", ""}, {"P279", "Q2", "", ""}},
        {{"Q1", "concept"}, {"Q2", "measure"}}));
    // THEN a sub class has a parent, it is not an instance
    ASSERT_EQ(1u, metric->getSemantics().claims.size());
    EXPECT_EQ("EXTENDS", metric->getSemantics().claims[0].verb);
    EXPECT_EQ("cls/measure", metric->getSemantics().claims[0].value);
}

TEST(CaveTestCase, TaxonomyClassIsRenamedAndProtected)
{
    // GIVEN class defined by its position, its instance and N about it
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Note* rmse = noteNamed(ml, "RMSE");
    Note* mae = noteNamed(ml, "MAE");
    Note* definition = noteNamed(o, "Evaluation metric");
    rememberClaims(*mind, rmse, {CaveClaim::relationship("IS", "evaluation-metric")});
    rememberClaims(*mind, mae, {
        CaveClaim::relationship("ABOUT", "cls/evaluation-metric"),
        CaveClaim::attribute("children-claim", "ABOUT cls/evaluation-metric")});

    // WHEN it is to be deleted w/ its sub class THEN things which use it are known
    EXPECT_EQ(
        (map<string, size_t>{{"evaluation-metric", 2}}),
        usedDefinitions(semantics, definition));

    // WHEN N is renamed
    const string oldName = definition->getName();
    const string oldClass = semantics.getDefinedClass(definition);
    EXPECT_EQ("evaluation-metric", oldClass);
    definition->setName("Score");
    semantics.invalidate();
    ASSERT_EQ("score", semantics.renamedClass(definition, oldName, oldClass));
    EXPECT_EQ((map<Outline*,size_t>{{ml, 3u}}), semantics.getClassClaims(oldClass));
    EXPECT_EQ((set<Outline*>{ml}), semantics.renameClass(oldClass, "score"));

    // THEN claims follow it
    EXPECT_EQ("cls/score", rmse->getSemantics().claims[0].value);
    EXPECT_EQ("cls/score", mae->getSemantics().claims[0].value);
    EXPECT_EQ("ABOUT cls/score", mae->getSemantics().claims[1].value);
    EXPECT_EQ(
        (vector<string>{"score"}), semantics.getParentClasses("regression-metric"));
    EXPECT_EQ(nullptr, semantics.getVocabulary().getClass("evaluation-metric"));
}

TEST(CaveTestCase, NewClassInTaxonomy)
{
    // GIVEN
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");

    // WHEN new classes are used, one of them w/ a parent in the taxonomy
    for(Outline* changed:semantics.commit(
            SemanticTarget::of(rmse),
            {CaveClaim::relationship("IS", "ranking-metric"),
             CaveClaim::relationship("ABOUT", "cls/book")},
            {{"ranking-metric", "metric"}}))
    {
        mind->remind().remember(changed);
    }

    // THEN it is the last child of its parent, the position says the rest
    Note* n = noteNamed(o, "ranking-metric");
    ASSERT_NE(nullptr, n);
    EXPECT_EQ(noteNamed(o, "Metric")->getDepth()+1, n->getDepth());
    const size_t offset = static_cast<size_t>(o->getNoteOffset(n));
    EXPECT_EQ("Model", o->getNotes()[offset+1]->getName());
    for(const CaveClaim& c:n->getSemantics().claims) {
        EXPECT_TRUE(c.isAttribute()) << c.verb;
        EXPECT_NE("class", c.key);
    }
    EXPECT_EQ((vector<string>{"metric"}), semantics.getParentClasses("ranking-metric"));
    // AND a class used by ABOUT is defined as well
    ASSERT_NE(nullptr, noteNamed(o, "book"));
    EXPECT_EQ(1u, noteNamed(o, "book")->getDepth());
    EXPECT_TRUE(semantics.checkOntology().empty());

    // AND classes are offered as targets of ABOUT
    const auto syntax = SemanticCompletion::Syntax::OBJECT;
    const auto context = SemanticCompletion::at("interval", syntax, "ABOUT");
    const auto offered = SemanticCompletion::match(
        SemanticCompletion::candidates(semantics, context, syntax), context);
    size_t count{0};
    for(const auto& p:offered) count += p.text == "cls/interval-training";
    EXPECT_EQ(1u, count);
}

TEST(CaveTestCase, PathInClassNameIsQuestioned)
{
    // GIVEN
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    auto similar = [&semantics](TermKind kind, const string& name) {
        return semantics.findSimilar(TermId{kind, name});
    };
    ASSERT_TRUE(semantics.getVocabulary().isKnownClass("interval-training"));

    // WHEN / THEN the last segment is offered, known class or not
    EXPECT_EQ("metric", similar(TermKind::CLASS, "machine-learning/metric"));
    EXPECT_EQ("tire", similar(TermKind::CLASS, "road-cycling/bike/tire"));
    // AND a typo in the name of a known class has precedence
    EXPECT_EQ("interval-training", similar(TermKind::CLASS, "interval/training"));
    // AND there is nothing to offer
    EXPECT_EQ("", similar(TermKind::CLASS, "tire"));
    EXPECT_EQ("", similar(TermKind::CLASS, "bike/"));
    // AND attributes can have a scope
    EXPECT_EQ("", similar(TermKind::ATTRIBUTE, "farm/id"));

    // WHEN such class is used, but not defined THEN the ontology check asks too
    noteNamed(outlineByKey(*mind, ML_MD), "RMSE")->getSemantics().claims.push_back(
        CaveClaim::relationship("IS", "cls/bike/tire"));
    mind->remember(ML_MD);
    const vector<OntologyFinding> findings = semantics.checkOntology();
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ(OntologyFinding::Problem::UNDEFINED, findings[0].problem);
    EXPECT_EQ("tire", findings[0].similar);
}

TEST(CaveTestCase, ClassOutsideOfTaxonomyCanBelongToIt)
{
    // GIVEN class in the section Classes
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    rememberClaims(*mind, rmse, {CaveClaim::relationship("IS", "loss")});
    Note* loss = noteNamed(o, "loss");
    ASSERT_NE(nullptr, loss);
    EXPECT_TRUE(superClassesOf(semantics, rmse).empty());

    // WHEN it extends a class of the taxonomy THEN it is a part of it, wherever its N
    // is
    vector<CaveClaim> claims = loss->getSemantics().claims;
    claims.push_back(CaveClaim::relationship("EXTENDS", "metric"));
    rememberClaims(*mind, loss, claims);
    EXPECT_EQ((vector<string>{
        "IS cls/metric (metric > loss)",
        "IS cls/machine-learning (machine-learning > metric > loss)"}),
        superClassesOf(semantics, rmse));

    // WHEN its N is moved below a class of the taxonomy THEN the position gives the
    // parent
    claims.pop_back();
    rememberClaims(*mind, loss, claims);
    Note* moved = new Note{*loss};
    o->forgetNote(loss);
    moved->setDepth(noteNamed(o, "Model")->getDepth() + 1);
    o->addNote(moved, o->getNoteOffset(noteNamed(o, "Model")) + 1);
    mind->remember(o->getKey());
    EXPECT_EQ((vector<string>{"model"}), semantics.getParentClasses("loss"));
    EXPECT_TRUE(semantics.checkOntology().empty());
}

TEST(CaveTestCase, IdOfThingInClaims)
{
    // GIVEN Notebook, Note, class given by its position and class w/ a stored
    // definition
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* o = semantics.getOntology();
    rememberClaims(
        *mind, noteNamed(ml, "RMSE"), {CaveClaim::relationship("IS", "loss")});
    auto claimId = [&](Outline* outline, const string& name) {
        return semantics.getClaimId(SemanticTarget::of(noteNamed(outline, name)));
    };

    // WHEN / THEN the ID is the one which is written to claims
    EXPECT_EQ("ml", semantics.getClaimId(SemanticTarget::of(ml)));
    EXPECT_EQ("ml/rmse", claimId(ml, "RMSE"));
    EXPECT_EQ("cls/interval-training", claimId(o, "Interval training"));
    EXPECT_EQ("cls/loss", claimId(o, "loss"));
    // AND other Ns of the Ontology are not classes
    EXPECT_EQ("mindforger-ontology/taxonomies", claimId(o, "Taxonomies"));
    EXPECT_EQ("", semantics.getClaimId(SemanticTarget{}));
}

TEST(CaveTestCase, NewTaxonomy)
{
    // GIVEN no Ontology yet
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    ASSERT_EQ(OntologyState::MISSING, semantics.getOntologyState());

    // WHEN
    Note* bikes = semantics.defineTaxonomy("Road cycling");
    ASSERT_NE(nullptr, bikes);
    Outline* o = bikes->getOutline();
    mind->outlineNew(o);
    Note* ml = semantics.defineTaxonomy("Machine learning");
    ASSERT_NE(nullptr, ml);
    mind->remember(o->getKey());

    // THEN roots are in the section in the order of creation, w/ the only claim
    EXPECT_EQ(o, semantics.getOntology());
    const int section = o->getNoteOffset(noteNamed(o, Semantics::SECTION_TAXONOMIES));
    EXPECT_EQ(
        section+1, o->getNoteOffset(noteNamed(o, Semantics::TAXONOMY_THOUGHT)));
    EXPECT_LT(section+1, o->getNoteOffset(bikes));
    EXPECT_EQ(o->getNoteOffset(bikes)+1, o->getNoteOffset(ml));
    EXPECT_EQ(1u, bikes->getDepth());
    EXPECT_EQ("Road cycling", bikes->getName());
    EXPECT_EQ(
        (vector<CaveClaim>{CaveClaim::relationship("IS", "mf/taxonomy")}),
        bikes->getSemantics().claims);
    EXPECT_TRUE(semantics.getVocabulary().getClass("road-cycling")->taxonomy);
    EXPECT_TRUE(semantics.checkOntology().empty());

    // WHEN the class is defined already, or the name is wrong THEN nothing is added
    const size_t notes = o->getNotes().size();
    EXPECT_EQ(nullptr, semantics.defineTaxonomy("road-cycling"));
    EXPECT_EQ(nullptr, semantics.defineTaxonomy("?!"));
    EXPECT_EQ(notes, o->getNotes().size());
}

/**
 * @brief Number of classes in taxonomy Thought incl. its root.
 */
long countThoughts(Semantics& semantics)
{
    const set<string> classes = semantics.getSubClasses("thought");
    return count_if(classes.begin(), classes.end(), [](const string& c) {
        return CaveId::isClassId(c);
    });
}

TEST(CaveTestCase, NewOntologyHasThoughts)
{
    // GIVEN no Ontology yet
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    EXPECT_EQ(nullptr, semantics.defineThoughts());

    // WHEN
    Outline* o = semantics.createOntology();
    mind->outlineNew(o);

    // THEN it has the taxonomy w/ described classes and there is nothing to repair
    const ClassTerm* thought = semantics.getVocabulary().getClass("thought");
    ASSERT_NE(nullptr, thought);
    EXPECT_TRUE(thought->taxonomy);
    const ClassTerm* goal = semantics.getVocabulary().getClass("goal");
    ASSERT_NE(nullptr, goal);
    EXPECT_EQ(TermOrigin::DEFINED, goal->origin);
    EXPECT_EQ("What you want to achieve.", goal->description);
    EXPECT_EQ(17, countThoughts(semantics));
    EXPECT_TRUE(semantics.checkOntology().empty());
    // AND it is complete
    EXPECT_EQ(nullptr, semantics.defineThoughts());

    // WHEN N is a goal THEN it is found as a thought, after reload too
    rememberClaims(
        *mind, noteNamed(outlineByKey(*mind, ML_MD), "RMSE"),
        {CaveClaim::relationship("IS", "goal")});
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}), SemanticQuery::run(semantics, "?x IS thought").rows);
    unique_ptr<Mind> again = learnRepository();
    EXPECT_EQ(
        (Rows{{"ml/rmse"}}),
        SemanticQuery::run(again->remind().getSemantics(), "?x IS thought").rows);
}

TEST(CaveTestCase, ThoughtsAreAddedToExistingOntology)
{
    // GIVEN Ontology w/ the user's own class goal
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    Note* goal = semantics.defineTaxonomy("Goal");
    ASSERT_NE(nullptr, goal);
    mind->remember(o->getKey());

    // WHEN
    Note* root = semantics.defineThoughts();
    ASSERT_NE(nullptr, root);
    mind->remember(o->getKey());

    // THEN the user's class is left as it was, the others are added
    EXPECT_EQ("Thought", root->getName());
    EXPECT_EQ(goal, semantics.getVocabulary().getClass("goal")->definition);
    EXPECT_EQ(16, countThoughts(semantics));
    EXPECT_TRUE(semantics.checkOntology().empty());

    // WHEN a class is deleted THEN it is not missing, but it can be added again
    o->forgetNote(noteNamed(o, "Idea"));
    mind->remember(o->getKey());
    EXPECT_TRUE(semantics.checkOntology().empty());
    EXPECT_EQ(root, semantics.defineThoughts());
    mind->remember(o->getKey());
    EXPECT_EQ(16, countThoughts(semantics));
}

TEST(CaveTestCase, FirstUsedClassIsNotDefinedTwice)
{
    // GIVEN no Ontology yet
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");

    // WHEN the first used class is one of thoughts THEN Ontology is created
    const set<Outline*> changed = semantics.commit(
        SemanticTarget::of(rmse), {CaveClaim::relationship("IS", "task")});
    ASSERT_EQ(1u, changed.size());
    Outline* o = *changed.begin();
    mind->outlineNew(o);

    // AND the class is defined once, in the taxonomy
    EXPECT_EQ(1, count_if(
        o->getNotes().begin(), o->getNotes().end(), [](const Note* n) {
            return CaveId::slug(n->getName()) == "task";
        }));
    EXPECT_EQ(
        noteNamed(o, "Task"), semantics.getVocabulary().getClass("task")->definition);
    EXPECT_TRUE(semantics.checkOntology().empty());
}

TEST(CaveTestCase, OntologyHasSectionForTaxonomies)
{
    // GIVEN Ontology made before taxonomies
    unique_ptr<Mind> mind = learnTaxonomies();
    Semantics& semantics = mind->remind().getSemantics();
    Outline* o = semantics.getOntology();
    o->forgetNote(noteNamed(o, Semantics::SECTION_TAXONOMIES));
    mind->remember(o->getKey());

    // WHEN it is checked THEN the section is missing
    const vector<OntologyFinding> findings = semantics.checkOntology();
    ASSERT_EQ(1u, findings.size());
    EXPECT_EQ(OntologyFinding::Problem::NO_SECTION, findings[0].problem);
    EXPECT_EQ(string{Semantics::SECTION_TAXONOMIES}, findings[0].term.name);

    // WHEN it is repaired THEN the section says what to do, it is not a taxonomy itself
    EXPECT_EQ(o, semantics.repairOntology(findings));
    mind->remember(o->getKey());
    EXPECT_FALSE(noteNamed(o, Semantics::SECTION_TAXONOMIES)->getDescription().empty());
    EXPECT_TRUE(semantics.checkOntology().empty());
    EXPECT_TRUE(SemanticQuery::run(semantics, "?x IS mf/taxonomy").rows.empty());
    // AND a new Ontology has it too
    unique_ptr<Outline> created{semantics.createOntology()};
    EXPECT_NE(nullptr, created->getNoteByName(Semantics::SECTION_TAXONOMIES));
}

/*
 * Robustness: nothing the user wrote is lost
 */

TEST(CaveTestCase, EveryValueSurvivesRoundTrip)
{
    // GIVEN values w/ characters which have a meaning in CAVE
    const vector<string> values{
        "a ! b",
        "!",
        "wow!",
        "a !",
        "say \"x\" `y`",
        "`tick",
        "`a` b`",
        "`code`",
        "`a \"b\" c`",
        "x => y",
        "x=>y",
        "`x => y`",
        "15.6\" display",
        "\"quoted\"",
        "\"",
        "\"\"",
        "\"a\" b",
        "a\"\"b",
        "\" => ;",
        "#tag",
        "a #b",
        "@ctx",
        "a @ 50%",
        "a; b",
        "; a",
        "",
        " ",
        " a ",
        "\ta\t",
        "a  b",
        "50%",
        "NOT a",
        "k: v",
        "https://a.b/c?d=e#f",
        "C:\\new;\\",
        "\xc4\x8d\xc3\xad\xc5\xa1",
        "HAS a: b",
        "?x"};

    for(const string& value:values) {
        // WHEN the only attribute (one line) and more attributes (block) are written
        // and read, twice
        for(size_t attributes:{1, 2}) {
            SemanticFrame frame{};
            frame.subject = "ml/rmse";
            for(size_t i=0; i<attributes; i++) {
                frame.claims.push_back(
                    CaveClaim::attribute("key" + std::to_string(i), value));
                frame.claims.back().comment = "why => \"because\"";
            }
            const string text = CaveWriter::to({frame});
            vector<SemanticFrame> frames = CaveParser::parse(text);

            // THEN
            ASSERT_EQ(2u, frames.size()) << text;
            EXPECT_EQ(frame.claims, frames[1].claims) << text;
            EXPECT_TRUE(frames[1].opaque.empty()) << text;
            EXPECT_EQ(text, CaveWriter::to(frames));
        }
    }
}

TEST(CaveTestCase, ValueOfMoreLinesIsWrittenToOneLine)
{
    // GIVEN
    CaveClaim c = CaveClaim::attribute("key", "first\nsecond\r\nthird");

    // WHEN
    const string line = CaveWriter::toPayload(c);

    // THEN
    EXPECT_EQ("key: first second third", line);
}

TEST(CaveTestCase, HandWrittenLinesOfIdentityClaimsAreKept)
{
    // GIVEN claims of the user and of MindForger, the latter have comments and unknown
    // constructs
    createRepository();
    stringToFile(ML_CAVE,
        "; about the Notebook\n"
        "ml IS mf/notebook ; my notebook\n"
        "  WHEN reviewed\n"
        "\n"
        "ml/rmse IS mf/note\n"
        "  UNLESS outdated\n"
        "ml/rmse HAS ; about RMSE\n"
        "  ; the name\n"
        "  mf/name: RMSE @src:me\n"
        "  VIA hand ! x\n"
        "  price: 1\n");

    for(int i=0; i<3; i++) {
        // WHEN it is loaded and saved again and again
        unique_ptr<Mind> mind = learnRepository();
        mind->remind().remember(outlineByKey(*mind, ML_MD));

        // THEN nothing is lost and nothing is written twice
        const string text = fileText(ML_CAVE);
        for(const char* line:
            {"; about the Notebook\n",
             "ml IS mf/notebook ; my notebook\n  WHEN reviewed\n",
             "ml/rmse IS mf/note\n  UNLESS outdated\n", "; about RMSE\n",
             "; the name\n", "mf/name: RMSE @src:me\n  VIA hand ! x\n", "price: 1\n"})
        {
            const size_t at = text.find(line);
            EXPECT_NE(string::npos, at) << line << text;
            EXPECT_EQ(string::npos, text.find(line, at+1)) << line << text;
        }
    }
}

#ifndef _WIN32
TEST(CaveTestCase, UnreadableClaimsAreNotOverwritten)
{
    // GIVEN .cave which can't be read
    createRepository();
    const string text{"ml IS mf/notebook\nml HAS price: 1\n"};
    stringToFile(ML_CAVE, text);
    chmod(ML_CAVE.c_str(), 0);
    if(ifstream{ML_CAVE}.is_open()) {
        // root reads everything
        chmod(ML_CAVE.c_str(), 0600);
        return;
    }

    // WHEN MindForger starts, the file is readable later and the Notebook is saved
    unique_ptr<Mind> mind = learnRepository();
    vector<string> failed{};
    mind->remind().setSaveErrorHandler(
        [&failed](const string& path) { failed.push_back(path); });
    chmod(ML_CAVE.c_str(), 0600);
    mind->remind().remember(outlineByKey(*mind, ML_MD));

    // THEN
    EXPECT_EQ(1u, mind->remind().getUnreadableSemantics().count(ML_CAVE));
    EXPECT_EQ(vector<string>{ML_CAVE}, failed);
    EXPECT_EQ(text, fileText(ML_CAVE));
}
#endif

TEST(CaveTestCase, GeneratedClaimsAreWrittenAndIgnoredOnLoad)
{
    // GIVEN one Notebook w/ claims of the user (and list items), the other w/o them
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);
    ml->getNotes()[2]->addDescriptionLine(new string{"* [ ] Read paper"});
    mind->remind().getSemantics().commit(
        SemanticTarget::of(ml),
        {CaveClaim::attribute("price", "1"),
         CaveClaim::attribute("extract", "list-items")});
    mind->remind().getSemantics().commit(
        SemanticTarget::of(ml->getNotes()[1]),
        {CaveClaim::relationship("USES", "ml/mae")});
    mind->remind().remember(ml);
    const string custom = fileText(ML_CAVE);
    const string mlMarkdown = fileText(ML_MD);
    const string aiMarkdown = fileText(AI_MD);
    const string aiCave = CaveOutlineRepresentation::sidecarPath(AI_MD);
    EXPECT_FALSE(isFile(aiCave.c_str()));

    // WHEN
    const size_t written = mind->remind().rememberCompleteSemantics();

    // THEN .cave files have generated claims, Markdown files are not changed
    EXPECT_EQ(mind->remind().getOutlines().size(), written);
    const string complete = fileText(ML_CAVE);
    EXPECT_NE(string::npos, complete.find("price: 1\n"));
    EXPECT_NE(string::npos, complete.find("ml/rmse USES ml/mae\n"));
    EXPECT_NE(string::npos, complete.find("ml/rmse LINKS-TO ml/mae #mf/generated\n"));
    EXPECT_NE(
        string::npos, complete.find("ml/rmse CHILD-OF ml/scorers #mf/generated\n"));
    EXPECT_NE(
        string::npos, complete.find("item/read-paper IS cls/item #mf/generated\n"));
    EXPECT_NE(
        string::npos,
        fileText(aiCave).find("ai/agents IS mf/note #mf/generated\n"));
    EXPECT_EQ(mlMarkdown, fileText(ML_MD));
    EXPECT_EQ(aiMarkdown, fileText(AI_MD));

    // WHEN MindForger is restarted
    mind = learnRepository();
    ml = outlineByKey(*mind, ML_MD);
    Outline* ai = outlineByKey(*mind, AI_MD);

    // THEN it has claims of the user only and nothing to solve
    EXPECT_EQ(2u, ml->getSemantics().claims.size());
    EXPECT_EQ(1u, ml->getNotes()[1]->getSemantics().claims.size());
    EXPECT_TRUE(ai->getSemantics().isEmpty());
    EXPECT_TRUE(ai->getNotes()[0]->getSemantics().isEmpty());
    EXPECT_TRUE(ai->getForeignSemantics().empty()
                || ai->getForeignSemantics()[0].isEmpty());
    EXPECT_TRUE(mind->remind().getSemantics().checkReferences().empty());

    // THEN the second write gives the same files
    mind->remind().rememberCompleteSemantics();
    EXPECT_EQ(complete, fileText(ML_CAVE));

    // WHEN Notebooks are saved
    mind->remind().remember(ml);
    mind->remind().remember(ai);

    // THEN generated claims are gone
    EXPECT_EQ(custom, fileText(ML_CAVE));
    EXPECT_FALSE(isFile(aiCave.c_str()));
}

TEST(CaveTestCase, ObsoleteGeneratedClaimsAreIgnored)
{
    // GIVEN .cave w/ obsolete generated claims and lines of the user next to them,
    // .cave w/ generated claims only whose Markdown is gone
    createRepository();
    stringToFile(
        ML_CAVE,
        "ml IS mf/notebook #mf/generated\n"
        "ml HAS mf/name: \"Old name\" #mf/generated\n"
        "\n"
        "; remark\n"
        "ml/gone IS mf/note #mf/generated ; note\n"
        "ml/gone IN ml #mf/generated\n");
    stringToFile(
        REPOSITORY_DIR + "/memory/gone.cave", "gone IS mf/notebook #mf/generated\n");

    // WHEN
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);

    // THEN there is nothing to decide
    EXPECT_FALSE(ml->getSemantics().hasContent());
    EXPECT_TRUE(mind->remind().getSemantics().checkReferences().empty());

    // WHEN
    mind->remind().remember(ml);

    // THEN only lines of the user are left
    EXPECT_EQ(
        string{CaveWriter::HEADER} + "\n\n; remark\n; note\n", fileText(ML_CAVE));
}

TEST(CaveTestCase, FailedSaveIsReported)
{
    // GIVEN Notebook whose file can't be written (there is a directory instead)
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    vector<string> failed{};
    mind->remind().setSaveErrorHandler(
        [&failed](const string& path) { failed.push_back(path); });
    Outline* ml = outlineByKey(*mind, ML_MD);
    remove(ML_MD.c_str());
    createDirectory(ML_MD);

    // WHEN
    mind->remind().getSemantics().commit(
        SemanticTarget::of(ml), {CaveClaim::attribute("price", "1")});
    mind->remind().remember(ml);

    // THEN claims are not saved w/o Markdown which has IDs
    EXPECT_EQ(vector<string>{ML_MD}, failed);
    EXPECT_FALSE(isFile(ML_CAVE.c_str()));
}

TEST(CaveTestCase, ReadOnlyNotebookIsNotChanged)
{
    // GIVEN read-only Notebook, the other one can be changed
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Outline* ai = outlineByKey(*mind, AI_MD);
    Outline* ml = outlineByKey(*mind, ML_MD);
    EXPECT_FALSE(ai->isReadOnly());
    ai->setReadOnly(true);
    Semantics& semantics = mind->remind().getSemantics();

    const string markdown = fileText(AI_MD);

    // WHEN its Note is an object of a relationship
    set<Outline*> changed = semantics.commit(
        SemanticTarget::of(ml), {CaveClaim::relationship("USES", "ai/agents")});
    mind->remind().remember(ml);

    // THEN its Markdown is not changed, and claims and suggestions are refused
    EXPECT_EQ(0u, changed.count(ai));
    EXPECT_EQ(markdown, fileText(AI_MD));
    EXPECT_TRUE(semantics.commit(
        SemanticTarget::of(ai), {CaveClaim::attribute("price", "1")}).empty());
    EXPECT_FALSE(ai->getSemantics().hasContent());
    EXPECT_EQ(
        nullptr, semantics.suggest("ai", CaveClaim::attribute("price", "1"), nullptr));

    // WHEN MindForger is restarted
    mind = learnRepository();

    // THEN the reference is valid
    SemanticTarget agents = mind->remind().getSemantics().resolve("ai/agents");
    ASSERT_TRUE(agents.isValid());
    EXPECT_EQ("Agents", agents.getName());
    EXPECT_TRUE(mind->remind().getSemantics().checkReferences().empty());
}

TEST(CaveTestCase, NumbersDoNotDependOnLocale)
{
    // GIVEN a locale w/ decimal comma - if there is any
    const string original{setlocale(LC_NUMERIC, nullptr)};
    for(const char* name:{"C", "cs_CZ.UTF-8", "de_DE.UTF-8"}) {
        if(!setlocale(LC_NUMERIC, name)) continue;

        // WHEN numbers are compared and parsed
        CaveClaim c{};
        const bool parsed = CaveParser::parseAttribute("price: 1 @ 87.5%", c);

        // THEN
        EXPECT_TRUE(parsed);
        EXPECT_EQ(88, c.confidence);
        EXPECT_TRUE(SemanticQuery::compare("15.6 kg", ">", "15.2 kg"));
        EXPECT_TRUE(SemanticQuery::compare("15,6 kg", ">", "15.2 kg"));
        EXPECT_TRUE(SemanticQuery::compare("15,6", "=", "15.6"));
        EXPECT_TRUE(SemanticQuery::compare("-1.5", "<", "-1"));
        EXPECT_TRUE(SemanticQuery::compare("1 000 CZK", ">", "500 CZK"));
        EXPECT_TRUE(SemanticQuery::compare("1\xC2\xA0""234,5 CZK", "=", "1234.5 CZK"));
        EXPECT_FALSE(SemanticQuery::compare("nan", "=", "1"));
    }
    setlocale(LC_NUMERIC, original.c_str());
}

TEST(CaveTestCase, QueryDoesNotDependOnOrderOfPremises)
{
    // GIVEN more things than a result can have
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Outline* ml = outlineByKey(*mind, ML_MD);
    const size_t count = SemanticQuery::MAX_ROWS + 1;
    for(size_t i=0; i<=count; i++) {
        ml->getForeignSemantics().push_back(SemanticFrame{});
        SemanticFrame& f = ml->getForeignSemantics().back();
        f.subject = "thing/" + std::to_string(i);
        f.claims.push_back(
            CaveClaim::attribute(
                "title", i == count ? "zzsolar" : "x" + std::to_string(i)));
        f.claims.push_back(CaveClaim::relationship("USES", "core"));
    }
    Semantics& semantics = mind->remind().getSemantics();
    semantics.invalidate();

    // WHEN the condition is the last one, in the middle, and there is none
    SemanticQueryResult last = SemanticQuery::run(
        semantics, "?x HAS title: ?t, ?x USES ?o, ?t ~ zzsolar");
    SemanticQueryResult middle = SemanticQuery::run(
        semantics, "?x HAS title: ?t, ?t ~ zzsolar, ?x USES ?o");
    SemanticQueryResult all = SemanticQuery::run(semantics, "?x HAS title");

    // THEN
    ASSERT_EQ(1u, last.rows.size());
    EXPECT_EQ(last.rows, middle.rows);
    EXPECT_FALSE(last.truncated);
    EXPECT_EQ(size_t{SemanticQuery::MAX_ROWS}, all.rows.size());
    EXPECT_TRUE(all.truncated);
}

TEST(CaveTestCase, WingmanRequestsWithInvalidUtf8)
{
    // GIVEN item and category in Latin-1
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    SemanticItem item{};
    item.label = "caf\xe9";
    item.note = outlineByKey(*mind, ML_MD)->getNotes()[0];

    // WHEN
    CommandWingmanChat command = SemanticSuggester::classifyRequest(
        mind->remind().getSemantics(), {item}, {"caf\xe9"});

    // THEN the character is replaced
    EXPECT_NE(string::npos, command.formatSchema.find("caf\xef\xbf\xbd"));
    EXPECT_FALSE(OpenAiWingman::chatRequest("model", command).empty());
}

TEST(CaveTestCase, ClassifyChildrenReplacesClass)
{
    // GIVEN
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* scorers = noteNamed(outlineByKey(*mind, ML_MD), "Scorers");
    Note* mae = noteNamed(outlineByKey(*mind, ML_MD), "MAE");
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN
    for(const char* clazz:{"book", "film"}) {
        for(Outline* o:semantics.classifyChildren(scorers, clazz))
            mind->remind().remember(o);
    }

    // THEN
    EXPECT_EQ(1u, scorers->getSemantics().claims.size());
    EXPECT_EQ(
        vector<string>{"cls/film"},
        semantics.getClassesOf(semantics.getId(SemanticTarget::of(mae))));
}

TEST(CaveTestCase, RenameClassInAnchorWithQualifiers)
{
    // GIVEN
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* scorers = noteNamed(outlineByKey(*mind, ML_MD), "Scorers");
    Semantics& semantics = mind->remind().getSemantics();
    semantics.commit(SemanticTarget::of(scorers), {
        CaveClaim::attribute("children-claim", "ABOUT cls/metrics @src:me")});

    // WHEN
    semantics.renameClass("metrics", "metric");

    // THEN
    EXPECT_EQ(
        "ABOUT cls/metric @src:me",
        scorers->getSemantics().getAttribute("children-claim"));
}

TEST(CaveTestCase, ForgetWhichFailsKeepsNotebook)
{
    // GIVEN limbo which can't be written
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    stringToFile(ML_CAVE, "ml IS mf/notebook\n");
    const string limbo = REPOSITORY_DIR + "/limbo";
    removeDirectoryRecursively(limbo.c_str());

    // WHEN
    const bool forgotten = mind->outlineForget(ML_MD);

    // THEN
    EXPECT_FALSE(forgotten);
    EXPECT_NE(nullptr, outlineByKey(*mind, ML_MD));
    EXPECT_TRUE(isFile(ML_MD.c_str()));
    EXPECT_TRUE(isFile(ML_CAVE.c_str()));
}

TEST(CaveTestCase, QueryOfNegationsOnlyIsExplained)
{
    // GIVEN
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Semantics& semantics = mind->remind().getSemantics();

    // WHEN
    SemanticQueryResult negation = SemanticQuery::run(semantics, "NOT ?x HAS price");
    SemanticQueryResult query =
        SemanticQuery::run(semantics, "?x IS mf/note, NOT ?x HAS price");

    // THEN
    EXPECT_NE(string::npos, negation.error.find("NOT"));
    EXPECT_TRUE(query.error.empty());
    EXPECT_FALSE(query.rows.empty());
}

TEST(CaveTestCase, RandomTextSurvivesLoadAndSave)
{
    // GIVEN pieces of CAVE and garbage, put together by a deterministic generator
    const vector<string> pieces{
        "ml",       "a/b",  "IS",    "HAS", "USES", "NOT", "WHEN", "price", ":",
        ": ",       " ",    " ",     " ",   "  ",   "\n",  "\n",   "\n  ",  "\n    ",
        "\t",       ";",    " ; ",   "!",   " ! x", "`",   "\"",   "\"\"",  "=>",
        "@ 50%",    "@ctx", "#tag",  "#",   "@",    "%",   "?x",   "\\",    "\r\n",
        "\xc4\x8d", "\xff", "[1 2]", "(a)", "{",    "}",   "-",    "15"};
    unsigned state{20261225};
    auto next = [&state](size_t limit) {
        state = state*1103515245u + 12345u;
        return static_cast<size_t>((state >> 16) % limit);
    };

    for(int i=0; i<20000; i++) {
        string text{};
        for(size_t n=1+next(24); n; n--) text += pieces[next(pieces.size())];

        // WHEN it is saved for the first time and then again and again
        const string first = CaveWriter::to(CaveParser::parse(text));
        const string second = CaveWriter::to(CaveParser::parse(first));

        // THEN what MindForger wrote is stable, and no word is lost
        ASSERT_EQ(first, second) << "text:\n" << text;
        auto letters = [](const string& s) {
            map<char,int> count{};
            // verbs of blocks are not repeated
            for(char c:s) {
                if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c & 0x80))
                    count[c]++;
            }
            return count;
        };
        map<char,int> written = letters(first);
        for(const auto& l:letters(text)) {
            ASSERT_GE(written[l.first], l.second) << "lost: " << l.first << "\ntext:\n"
                                                  << text << "\nwritten:\n"
                                                  << first;
        }
    }
}

TEST(CaveTestCase, NegationInBlock)
{
    // GIVEN
    const string text{
        "x USES\n  NOT y\n  z\nx HAS\n  NOT price: 5\n  EXTENDS NOT w\nq USES\n"};

    // WHEN
    vector<SemanticFrame> frames = CaveParser::parse(text);

    // THEN NOT is not a verb, header w/o claims is kept
    ASSERT_EQ(3u, frames.size());
    const vector<CaveClaim>& claims = frames[1].claims;
    ASSERT_EQ(4u, claims.size());
    EXPECT_EQ("USES NOT y", CaveWriter::toPayload(claims[0]));
    EXPECT_EQ("USES z", CaveWriter::toPayload(claims[1]));
    EXPECT_EQ("NOT price: 5", CaveWriter::toPayload(claims[2]));
    EXPECT_EQ("EXTENDS NOT w", CaveWriter::toPayload(claims[3]));
    EXPECT_EQ(vector<string>{"q USES"}, frames[2].opaque);
}
