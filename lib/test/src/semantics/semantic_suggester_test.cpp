/*
 semantic_suggester_test.cpp     MindForger thinking notebook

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

#include "../../../src/mind/ai/llm/ollama_wingman.h"
#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/semantics/semantic_diagram.h"
#include "../../../src/mind/semantics/semantic_ner.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/mind/semantics/semantic_rules.h"
#include "../../../src/mind/semantics/semantic_suggester.h"
#include "../../../src/mind/semantics/wikidata.h"
#include "../../../src/representations/json/nlohmann/json.hpp"

/*
 * Extraction rules, suggestions, NER and Wikidata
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
    rememberExpectations(*mind, "objective-metric", {"direction"});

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
    Note* definition = semantics.getOntology()->getNoteByName("objective-metric");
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

TEST(CaveTestCase, OllamaContextFitsThePrompt)
{
    // GIVEN prompts of different sizes WHEN the context is requested THEN long prompts
    // are not cut
    EXPECT_EQ(0, OllamaWingman::contextSizeFor(0));
    EXPECT_EQ(0, OllamaWingman::contextSizeFor(9000));
    EXPECT_EQ(8192, OllamaWingman::contextSizeFor(12000));
    EXPECT_EQ(16384, OllamaWingman::contextSizeFor(30000));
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
