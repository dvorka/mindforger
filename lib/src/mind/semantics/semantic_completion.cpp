/*
 semantic_completion.cpp     MindForger thinking notebook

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
#include "semantic_completion.h"

#include <algorithm>
#include <cctype>

#include "cave_id.h"
#include "semantic_query.h"

namespace m8r {

using namespace std;

namespace {

using Expected = SemanticCompletion::Expected;
using Syntax = SemanticCompletion::Syntax;
using Context = SemanticCompletion::Context;
using Proposal = SemanticCompletion::Proposal;

struct Word {
    size_t begin;
    string text;
};

string upper(string s)
{
    transform(
        s.begin(), s.end(), s.begin(), [](unsigned char c) { return toupper(c); });
    return s;
}

/**
 * @brief Words of premises w/ their positions, a separator at the end starts a new
 * (empty) word or premise.
 */
vector<vector<Word>> split(const string& text, bool premises)
{
    vector<vector<Word>> result{{}};
    size_t begin{0};
    char quote{0};
    for(size_t i=0; i<=text.size(); i++) {
        char c = i < text.size() ? text[i] : ' ';
        if(i < text.size() && quote) {
            if(c == quote) quote = 0;
        } else if(c == '"' || c == '`') {
            quote = c;
        } else if(c == ' ' || (premises && c == ',')) {
            if(i > begin || i == text.size())
                result.back().push_back(Word{begin, text.substr(begin, i - begin)});
            if(c == ',') result.push_back({});
            begin = i+1;
        }
    }
    return result;
}

bool isNot(const vector<Word>& words)
{
    return words.size() > 1 && upper(words[0].text) == "NOT";
}

string withoutHops(string verb)
{
    if(!verb.empty() && (verb.back() == '+' || verb.back() == '*')) verb.pop_back();
    return verb;
}

/**
 * @brief Case and hyphens do not matter: 'evaluation m' finds evaluation-metric.
 */
string fold(string s)
{
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return c == '-' || c == '_' ? ' ' : static_cast<char>(tolower(c));
    });
    return s;
}

// 0 begins w/ the word (the namespace is skipped), 1 its word does, 2 it is inside, 3
// no match
int rank(const string& text, const string& word)
{
    int best{3};
    string folded = fold(text);
    for(size_t p=folded.find(word); p!=string::npos && best; p=folded.find(word, p+1)) {
        best = min(best, !p || folded[p-1] == '/'
            ? 0
            : isalnum(static_cast<unsigned char>(folded[p-1])) ? 2 : 1);
    }
    return best;
}

Context objectAt(const string& text, size_t begin, const string& verb)
{
    Context c{};
    begin = min(text.find_first_not_of(' ', begin), text.size());
    string word = text.substr(begin);
    // variables and wildcards are up to the user
    if(!word.empty() && (word[0] == '?' || word[0] == '_')) return c;
    c.expected = CaveId::isClassVerb(verb) ? Expected::CLASS : Expected::THING;
    c.begin = begin;
    // the opening quote is replaced w/ the word
    c.word =
        !word.empty() && (word[0] == '"' || word[0] == '`') ? word.substr(1) : word;
    c.term = verb;
    return c;
}

Context attributeAt(const string& text, const vector<Word>& words, size_t key)
{
    Context c{};
    c.begin = words[key].begin;
    size_t colon = words[key].text.find(':');
    if(colon == string::npos) {
        if(words.size() == key+1) {
            c.expected = Expected::ATTRIBUTE;
            c.word = words[key].text;
            return c;
        }
        // key < value
        if(words.size() < key + 3 || !SemanticQuery::isOperator(words[key + 1].text))
            return c;
        c.term = words[key].text;
        c.begin = words[key+2].begin;
    } else {
        c.term = words[key].text.substr(0, colon);
        c.begin =
            min(text.find_first_not_of(' ', words[key].begin + colon + 1), text.size());
    }
    c.term = CaveId::normalizeKey(c.term);
    c.word = text.substr(c.begin);
    if(c.word.empty() || c.word[0] != '?') c.expected = Expected::VALUE;
    return c;
}

} // anonymous namespace

Context SemanticCompletion::at(const string& text, Syntax syntax, const string& verb)
{
    if(syntax == Syntax::OBJECT) {
        return objectAt(text, 0, verb);
    }
    if(syntax != Syntax::QUERY) {
        // @context, #tag, @ confidence and ; comment
        for(const char* metadata:{" @", " #", " ;"}) {
            if(text.find(metadata) != string::npos) return Context{};
        }
    }
    vector<Word> words = split(text, syntax == Syntax::QUERY).back();
    if(words.empty()) {
        words.push_back(Word{text.size(), string{}});
    }
    if(syntax == Syntax::ATTRIBUTE) {
        return attributeAt(text, words, 0);
    }

    size_t v{0};
    if(syntax == Syntax::QUERY) {
        const size_t subject = isNot(words) ? 1 : 0;
        if(words.size() == subject+1) {
            return objectAt(text, words[subject].begin, string{});
        }
        v = subject+1;
    }
    if(words.size() == v+1) {
        Context c{};
        c.begin = words[v].begin;
        c.word = words[v].text;
        // ?p > 10
        if(c.word.find_first_of("?<>=!~") == string::npos)
            c.expected = Expected::RELATIONSHIP;
        return c;
    }
    string relationship = upper(withoutHops(words[v].text));
    // words to match are up to the user
    if(SemanticQuery::isOperator(words[v].text)
       || (syntax == Syntax::QUERY && relationship == SemanticQuery::MATCHES))
    {
        return Context{};
    }
    return relationship == CAVE_VERB_HAS
        ? attributeAt(text, words, v+1)
        : objectAt(text, words[v+1].begin, relationship);
}

vector<Proposal> SemanticCompletion::candidates(
    Semantics& semantics, const Context& context, Syntax syntax)
{
    vector<Proposal> result{};
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    // generated terms can be queried, but not claimed
    const bool generated = syntax == Syntax::QUERY;
    auto addTerms = [&](const auto& terms, const map<string, size_t>& uses,
                        Expected kind, bool ids) {
        for(const auto& t:terms) {
            bool system = kind == Expected::CLASS
                ? SemanticVocabulary::isSystemName(t.first)
                : t.second.origin == TermOrigin::SYSTEM;
            if(system && !generated && !SemanticVocabulary::isDefinitionClass(t.first))
                continue;
            auto u = uses.find(t.first);
            result.push_back(
                Proposal{
                    kind, ids ? CaveId::classId(t.first) : t.first, t.second.label,
                    u == uses.end() ? 0 : u->second, !system});
        }
    };
    auto addThings = [&]() {
        const VerbTerm* v = vocabulary.getVerb(context.term);
        const string expected =
            v && !v->objectClass.empty() ? CaveId::classId(v->objectClass) : string{};
        for(const SemanticEntity& e:semantics.getEntities()) {
            bool fits{false};
            if(!expected.empty()) {
                vector<string> classes = semantics.getClassesOf(e.id);
                fits = find(classes.begin(), classes.end(), expected) != classes.end();
            }
            result.push_back(Proposal{Expected::THING, e.id, e.name, 0, fits});
        }
    };

    switch(context.expected) {
    case Expected::RELATIONSHIP:
        if(generated) {
            for(const char* keyword:{CAVE_VERB_HAS, SemanticQuery::MATCHES}) {
                result.push_back(
                    Proposal{Expected::RELATIONSHIP, keyword, string{}, 0, true});
            }
        }
        addTerms(
            vocabulary.getVerbs(), semantics.getCustomUses().verbs,
            Expected::RELATIONSHIP, false);
        break;
    case Expected::ATTRIBUTE:
        addTerms(
            vocabulary.getAttributes(), semantics.getCustomUses().attributes,
            Expected::ATTRIBUTE, false);
        break;
    case Expected::CLASS:
        addTerms(
            vocabulary.getClasses(), semantics.getCustomUses().classes, Expected::CLASS,
            true);
        break;
    case Expected::THING:
        addThings();
        break;
    case Expected::VALUE:
        if(const AttributeTerm* a = vocabulary.getAttribute(context.term)) {
            vector<string> values = a->values;
            if(a->datatype == SemanticVocabulary::DATATYPE_BOOL)
                values = {"true", "false"};
            for(const string& value:values)
                result.push_back(Proposal{Expected::VALUE, value, string{}, 0, false});
            if(a->datatype == SemanticVocabulary::DATATYPE_REF) addThings();
            if(a->datatype == SemanticVocabulary::DATATYPE_CLASS) {
                addTerms(
                    vocabulary.getClasses(), semantics.getCustomUses().classes,
                    Expected::CLASS, false);
            }
        }
        break;
    default:
        break;
    }
    return result;
}

vector<Proposal> SemanticCompletion::match(
    const vector<Proposal>& candidates, const Context& context)
{
    const string word = fold(context.word);
    vector<pair<int,const Proposal*>> ranked{};
    for(const Proposal& p:candidates) {
        // there are too many things to be listed before anything is typed
        if(word.empty() && p.kind == Expected::THING && !p.fits) continue;
        int r = word.empty() ? 0 : min(rank(p.text, word), rank(p.name, word));
        if(r < 3) ranked.emplace_back(r, &p);
    }
    size_t count = min(ranked.size(), size_t{MAX_PROPOSALS});
    partial_sort(
        ranked.begin(), ranked.begin() + static_cast<long>(count), ranked.end(),
        [](const auto& a, const auto& b) {
            if(a.first != b.first) return a.first < b.first;
            if(a.second->fits != b.second->fits) return a.second->fits;
            if(a.second->uses != b.second->uses) return a.second->uses > b.second->uses;
            return a.second->text < b.second->text;
        });
    vector<Proposal> result{};
    for(size_t i=0; i<count; i++) result.push_back(*ranked[i].second);
    return result;
}

string SemanticCompletion::uppercaseKeywords(
    const SemanticVocabulary& vocabulary, const string& text, Syntax syntax)
{
    string result = text;
    if(syntax != Syntax::QUERY && syntax != Syntax::RELATIONSHIP) {
        return result;
    }
    auto write = [&result](const Word& w) {
        result.replace(w.begin, w.text.size(), upper(w.text));
    };
    for(const vector<Word>& words:split(text, syntax == Syntax::QUERY)) {
        size_t v{0};
        if(syntax == Syntax::QUERY) {
            if(isNot(words)) write(words[0]);
            v = isNot(words) ? 2 : 1;
        }
        // the word is finished when another one follows
        if(words.size() <= v+1) continue;
        string verb = upper(withoutHops(words[v].text));
        if(verb == CAVE_VERB_HAS || vocabulary.getVerb(verb)
           || (syntax == Syntax::QUERY && verb == SemanticQuery::MATCHES))
        {
            write(words[v]);
        }
    }
    return result;
}

}
