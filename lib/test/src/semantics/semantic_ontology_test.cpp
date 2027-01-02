/*
 semantic_ontology_test.cpp     MindForger thinking notebook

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
#include "../../../src/mind/semantics/semantic_completion.h"
#include "../../../src/mind/semantics/semantic_diagram.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/mind/semantics/semantic_rules.h"

/*
 * Ontology Notebook, classes and taxonomies
 */

namespace {

const Tag* ontologyTag(Mind& mind)
{
    return mind.getOntology().findOrCreateTag(Tag::KeyMindForgerOntology());
}

map<string,size_t> usedDefinitions(Semantics& semantics, Note* note)
{
    map<string,size_t> used{};
    for(const SemanticTermUse& u:semantics.getUsedDefinitions(note))
        used[u.term.name] = u.uses;
    return used;
}

string classTreeOf(Semantics& semantics)
{
    string s{};
    for(const ClassNode& n:semantics.getClassTree()) {
        s += string(n.depth, '-') + n.name + "\n";
    }
    return s;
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

} // anonymous namespace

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

TEST(CaveTestCase, ClassTreeWithManySharedParentsIsFast)
{
    // GIVEN 30 levels of 2 classes which extend both classes above them: there are 2^30
    // ways from the root to the last ones
    constexpr int LEVELS{30};
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    vector<CaveClaim> claims{};
    for(int i=0; i<LEVELS; i++) {
        for(const char* side:{"a", "b"}) {
            claims.push_back(
                CaveClaim::relationship("IS", "cls/" + std::to_string(i) + side));
        }
    }
    rememberClaims(*mind, rmse, claims);
    for(int i=1; i<LEVELS; i++) {
        for(const char* side:{"a", "b"}) {
            SemanticFrame f{};
            f.subject = "cls/" + std::to_string(i) + side;
            for(const char* parent:{"a", "b"}) {
                f.claims.push_back(
                    CaveClaim::relationship(
                        Semantics::VERB_EXTENDS,
                        "cls/" + std::to_string(i-1) + parent));
            }
            rmse->getOutline()->getForeignSemantics().push_back(f);
        }
    }
    Semantics& semantics = mind->remind().getSemantics();
    semantics.invalidate();

    // WHEN
    const vector<ClassNode> tree = semantics.getClassTree();

    // THEN every class is there and the size is limited
    set<string> names{};
    for(const ClassNode& n:tree) names.insert(n.name);
    for(int i=0; i<LEVELS; i++) {
        EXPECT_TRUE(names.count(std::to_string(i) + "a"));
        EXPECT_TRUE(names.count(std::to_string(i) + "b"));
    }
    EXPECT_LT(tree.size(), 6000u);
}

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
