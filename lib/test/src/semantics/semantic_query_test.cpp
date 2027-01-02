/*
 semantic_query_test.cpp     MindForger thinking notebook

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

#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/semantics/semantic_completion.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/mind/semantics/semantic_suggester.h"
#include "../../../src/representations/json/nlohmann/json.hpp"

/*
 * Queries, questions in natural language and completion
 */

namespace {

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

} // anonymous namespace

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
    rememberExpectations(*mind, "regression-metric", {"direction", "USES"});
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
    Note* definition = semantics.getOntology()->getNoteByName("regression-metric");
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

TEST(CaveTestCase, QueryOfSimilarThingsFindsAnyValue)
{
    // GIVEN values w/ characters which have a meaning in queries
    createRepository();
    unique_ptr<Mind> mind = learnRepository();
    Note* rmse = noteNamed(outlineByKey(*mind, ML_MD), "RMSE");
    Semantics& semantics = mind->remind().getSemantics();
    const string id = semantics.getId(SemanticTarget::of(rmse));

    for(const string& value:vector<string>{
        "plain", "a, b", "say \"a, b\"", "27\" monitor", "`code`, \"text\"",
        "two  spaces", ">= 5 CZK", "= 5", "it's: fine", "\""})
    {
        rememberClaims(*mind, rmse, {CaveClaim::attribute("note", value)});

        // WHEN things w/ the same value are searched for
        const SemanticQueryResult result = SemanticQuery::run(
            semantics, SemanticQuery::similarTo(CaveClaim::attribute("note", value)));

        // THEN the thing itself is among them
        EXPECT_TRUE(result.error.empty()) << value << ": " << result.error;
        ASSERT_EQ(1u, result.rows.size()) << value;
        EXPECT_EQ(id, result.rows[0][0]) << value;
    }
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
