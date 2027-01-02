/*
 semantic_references_test.cpp     MindForger thinking notebook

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

#include "../../../src/representations/cave/cave_outline_representation.h"

/*
 * Safe references: nothing is guessed, the user decides
 */

namespace {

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
