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

#ifndef _WIN32
  #include <sys/stat.h>
#endif

#include "semantic_test_utils.h"

#include "../../../src/mind/semantics/cave_id.h"
#include "../../../src/mind/semantics/semantic_query.h"
#include "../../../src/representations/cave/cave_parser.h"
#include "../../../src/representations/cave/cave_writer.h"
#include "../../../src/representations/cave/cave_outline_representation.h"
#include "../../../src/representations/html/html_outline_representation.h"

/*
 * CAVE: IDs, parser, writer and files - nothing the user wrote is lost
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
