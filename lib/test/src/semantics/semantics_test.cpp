/*
 semantics_test.cpp     MindForger thinking notebook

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
#include "semantic_test_utils.h"

#include "../../../src/mind/semantics/cave_id.h"
#include "../../../src/mind/semantics/semantic_diagram.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/representations/cave/cave_outline_representation.h"

/*
 * Semantics: persistence, identity, generated and incoming claims, Shortcut Notes, Map
 */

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
    rememberExpectations(*mind, "metric", {"unit", "direction", "USES"});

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
