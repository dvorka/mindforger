/*
 semantic_query.cpp     MindForger thinking notebook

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
#include "semantic_query.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <map>
#include <memory>
#include <regex>
#include <set>

#include "cave_id.h"
#include "../ai/ai_aa_bm25.h"

namespace m8r {

using namespace std;

namespace {

using Binding = map<string,string>;
using Pairs = vector<pair<string,string>>;

bool isDate(const string& s)
{
    // 2026-12, 2026-12-20, 2026-12-20 10:00
    auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
    return s.size() >= 7 && isDigit(s[0]) && isDigit(s[3]) && s[4] == '-'
        && isDigit(s[5]) && isDigit(s[6]) && (s.size() == 7 || s[7] == '-');
}

bool parseNumber(const string& s, double& number, string& unit)
{
    const size_t end = stringToNumber(s, number);
    unit = stringStrip(s.substr(end));
    return end > 0;
}

/**
 * @brief Case and diacritics are ignored.
 *
 * @throws regex_error if the pattern is not valid.
 */
regex createRegex(const string& pattern)
{
    auto flags = regex::ECMAScript | regex::icase | regex::nosubs;
#ifdef __GLIBCXX__
    // backtracking of libstdc++ takes exponential time ((a+)+$) and it can't be
    // stopped - other libraries give up themselves and throw
    flags |= regex_constants::__polynomial;
#endif
    return regex{CaveId::withoutDiacritics(pattern), flags};
}

bool matchesRegex(const string& value, const regex& pattern)
{
    return regex_search(
        CaveId::withoutDiacritics(value.substr(0, SemanticQuery::MAX_REGEX_CHARS)),
        pattern);
}

/**
 * @brief Query term: ?variable, _ wildcard or constant.
 */
struct Term
{
    string text;

    bool isVariable() const { return text.size() > 1 && text[0] == '?'; }
    bool isWildcard() const { return text.empty() || text == "_"; }
    string name() const { return text.substr(1); }

    // value of the term in the binding, empty if unbound
    string valueIn(const Binding& b) const {
        if(isWildcard()) return string{};
        if(!isVariable()) return text;
        auto i = b.find(name());
        return i == b.end() ? string{} : i->second;
    }

    // bind (or check) the term to the value
    bool bind(Binding& b, const string& value) const {
        if(isWildcard()) return true;
        if(!isVariable()) return text == value;
        auto i = b.find(name());
        if(i != b.end()) return i->second == value;
        b[name()] = value;
        return true;
    }
};

struct Premise
{
    enum class Kind { RELATIONSHIP, ATTRIBUTE, FILTER, MATCH } kind{Kind::RELATIONSHIP};
    bool negated{false};
    Term subject;
    // relationship verb or attribute key
    string predicate;
    // "", "+" or "*"
    string hops;
    // relationship object, attribute value or filtered variable
    Term object;
    // comparison - attribute or filter
    string op;
    // compared value or words to match
    string operand;
    // compiled operand of ~~
    shared_ptr<const regex> pattern;

    bool accepts(const string& value) const {
        return pattern ? matchesRegex(value, *pattern)
                       : SemanticQuery::compare(value, op, operand);
    }
};

vector<string> splitTopLevel(const string& text, char separator)
{
    vector<string> parts{};
    string part{};
    char quote{0};
    for(char c:text) {
        if(quote) {
            if(c == quote) quote = 0;
        } else if(c == '"' || c == '`') {
            quote = c;
        } else if(c == separator) {
            parts.push_back(part);
            part.clear();
            continue;
        }
        part += c;
    }
    parts.push_back(part);
    return parts;
}

vector<string> tokenize(const string& text)
{
    vector<string> tokens{};
    for(const string& t:splitTopLevel(text, ' ')) {
        string token = stringStrip(t);
        if(token.size() >= 2 && (token[0] == '"' || token[0] == '`')
           && token.back() == token[0])
        {
            const string quote{token[0]};
            token = token.substr(1, token.size()-2);
            // doubled quote is the quote itself
            replaceAll(quote + quote, quote, token);
        }
        if(!token.empty()) tokens.push_back(token);
    }
    return tokens;
}

string join(const vector<string>& tokens, size_t from)
{
    string s{};
    for(size_t i=from; i<tokens.size(); i++) s += (s.empty() ? "" : " ") + tokens[i];
    return s;
}

/**
 * @brief Text as one token of the query - the opposite of tokenize().
 */
string quote(const string& text)
{
    string quoted{text};
    replaceAll("\"", "\"\"", quoted);
    return "\"" + quoted + "\"";
}

/**
 * @brief Would the text be split or changed if it is written to the query as it is?
 */
bool isQuoteNeeded(const string& text)
{
    return text.find_first_of(",\"`\n\t") != string::npos
        || text.find("  ") != string::npos || text.front() == ' ' || text.back() == ' '
        || SemanticQuery::isOperator(text.substr(0, text.find(' ')));
}

bool parsePremise(const string& text, Premise& p, string& error)
{
    vector<string> t = tokenize(text);
    // keywords are case insensitive as relationships are
    if(!t.empty() && stringToLower(t[0]) == "not") {
        p.negated = true;
        t.erase(t.begin());
    }
    if(t.size() < 2) {
        error = "incomplete premise '" + stringStrip(text) + "' - use e.g. ?x IS class";
        return false;
    }
    p.subject.text = t[0];

    if(t.size() >= 3 && p.subject.isVariable() && SemanticQuery::isOperator(t[1])) {
        p.kind = Premise::Kind::FILTER;
        p.op = t[1];
        p.operand = join(t, 2);
        return true;
    }

    if(CaveId::normalizeVerb(t[1]) == SemanticQuery::MATCHES) {
        p.kind = Premise::Kind::MATCH;
        p.operand = join(t, 2);
        if(p.operand.empty()) {
            error = "words expected in '" + stringStrip(text)
                + "' - use ?x MATCHES \"word another\"";
            return false;
        }
        return true;
    }

    if(stringToLower(t[1]) == "has") {
        p.kind = Premise::Kind::ATTRIBUTE;
        if(t.size() < 3) {
            error = "attribute key expected in '" + stringStrip(text)
                + "' - use ?x HAS key: ?value";
            return false;
        }
        string key = t[2];
        size_t colon = key.find(':');
        string inlineValue{};
        if(colon != string::npos) {
            inlineValue = key.substr(colon+1);
            key = key.substr(0, colon);
        }
        p.predicate = CaveId::normalizeKey(key);
        if(!inlineValue.empty()) {
            p.object.text = stringStrip(inlineValue + " " + join(t, 3));
        } else if(t.size() > 4 && SemanticQuery::isOperator(t[3])) {
            p.op = t[3];
            p.operand = join(t, 4);
        } else {
            p.object.text = join(t, 3);
        }
        return true;
    }

    if(t.size() != 3) {
        error = "use 'subject RELATIONSHIP object' e.g. '?x USES ml' in '"
            + stringStrip(text) + "'";
        return false;
    }
    string verb = t[1];
    if(verb.back() == '+' || verb.back() == '*') {
        p.hops = verb.back();
        verb.pop_back();
    }
    p.predicate = CaveId::normalizeVerb(verb);
    if(verb[0] == '?' || !CaveId::isVerb(p.predicate)) {
        error =
            "unknown relationship type '" + t[1] + "' - types are UPPERCASE e.g. USES";
        return false;
    }
    p.object.text = t[2];
    return true;
}

/**
 * @brief Relationship edges (subject, object) of the verb - reverse verb claims are
 * flipped.
 */
Pairs relationshipEdges(Semantics& semantics, const string& verb)
{
    string reverse = semantics.getVocabulary().getReverse(verb);
    Pairs edges{};
    for(const SemanticFact& f:semantics.getFacts()) {
        if(f.verb == CAVE_VERB_HAS) continue;
        if(f.verb == verb) edges.emplace_back(f.subject, f.value);
        if(!reverse.empty() && f.verb == reverse)
            edges.emplace_back(f.value, f.subject);
    }
    return edges;
}

/**
 * @brief Things whose name has any of the words, the best first.
 */
Pairs matchingThings(Semantics& semantics, const string& words)
{
    vector<string> ids{}, names{};
    for(const SemanticFact& f:semantics.getFacts()) {
        if(f.verb == CAVE_VERB_HAS && f.key == CAVE_KEY_NAME) {
            ids.push_back(f.subject);
            names.push_back(f.value);
        }
    }
    Pairs things{};
    for(size_t i:AiAaBm25::rankNames(names, words)) {
        things.emplace_back(ids[i], string{});
    }
    return things;
}

using Deadline = chrono::steady_clock::time_point;

bool isOver(const Deadline& deadline)
{
    return chrono::steady_clock::now() >= deadline;
}

/**
 * @brief Transitive closure (subject, object) pairs from the given start nodes (all
 * nodes if empty).
 */
Pairs transitiveEdges(
    const Pairs& edges,
    bool zeroHops,
    const string& from,
    const string& to,
    const Deadline& deadline)
{
    map<string,vector<string>> forward{}, backward{};
    for(const auto& e:edges) {
        forward[e.first].push_back(e.second);
        backward[e.second].push_back(e.first);
    }
    auto reach = [](const map<string, vector<string>>& graph, const string& start,
                    bool zero) {
        vector<string> reached{};
        set<string> seen{};
        vector<string> stack{start};
        while(!stack.empty()) {
            string node = stack.back();
            stack.pop_back();
            auto i = graph.find(node);
            if(i == graph.end()) continue;
            for(const string& n:i->second) {
                if(seen.insert(n).second) {
                    reached.push_back(n);
                    stack.push_back(n);
                }
            }
        }
        if(zero && !seen.count(start)) reached.push_back(start);
        return reached;
    };

    Pairs result{};
    if(!from.empty()) {
        for(const string& o:reach(forward, from, zeroHops))
            result.emplace_back(from, o);
    } else if(!to.empty()) {
        for(const string& s:reach(backward, to, zeroHops)) result.emplace_back(s, to);
    } else {
        for(const auto& node:forward) {
            if(isOver(deadline)) break;
            for(const string& o:reach(forward, node.first, zeroHops))
                result.emplace_back(node.first, o);
        }
    }
    return result;
}

/**
 * @brief Evaluate the first MATCHES at first: joins keep the order of its things.
 *
 * @return false if there is none.
 */
bool moveMatchForward(vector<Premise>& premises)
{
    auto match = find_if(premises.begin(), premises.end(), [](const Premise& p) {
        return p.kind == Premise::Kind::MATCH && !p.negated;
    });
    if(match == premises.end()) return false;
    rotate(premises.begin(), match, match+1);
    return true;
}

/**
 * @brief Evaluate filters as soon as their variables are bound: less rows are joined.
 */
void moveFiltersForward(vector<Premise>& premises)
{
    for(size_t i=0; i<premises.size(); i++) {
        if(premises[i].kind != Premise::Kind::FILTER) continue;
        const string name = premises[i].subject.name();
        size_t at{0};
        auto binds = [&name](const Premise& p) {
            return p.kind != Premise::Kind::FILTER && !p.negated
                && ((p.subject.isVariable() && p.subject.name() == name)
                    || (p.object.isVariable() && p.object.name() == name));
        };
        while(at < i && !binds(premises[at])) at++;
        // bound by a negated premise only: keep it where it is
        if(at < i) {
            rotate(
                premises.begin()+static_cast<long>(at)+1,
                premises.begin()+static_cast<long>(i),
                premises.begin()+static_cast<long>(i)+1);
        }
    }
}

/**
 * @brief Join the premise w/ bindings - the result is incomplete if the deadline is
 * over or there are too many rows.
 */
vector<Binding> evaluate(
    Semantics& semantics, const Premise& p, const vector<Binding>& bindings,
    size_t maxRows, const Deadline& deadline, bool& truncated)
{
    vector<Binding> result{};

    // candidates are computed once per premise, bindings are joined using
    // subject/object indices
    Pairs pairs{};
    set<string> acceptedObjects{};
    if(p.kind == Premise::Kind::ATTRIBUTE) {
        for(const SemanticFact& f:semantics.getFacts()) {
            if(f.verb == CAVE_VERB_HAS && f.key == p.predicate)
                pairs.emplace_back(f.subject, f.value);
        }
    } else if(p.kind == Premise::Kind::MATCH) {
        pairs = matchingThings(semantics, p.operand);
    } else if(p.kind == Premise::Kind::RELATIONSHIP) {
        pairs = relationshipEdges(semantics, p.predicate);
        // the class stands for its sub classes too - EXTENDS is about the class itself
        const bool widened = p.predicate == CAVE_VERB_IS
            || (!CaveId::isClassVerb(p.predicate) && CaveId::isClassId(p.object.text));
        if(widened && !p.object.isVariable() && !p.object.isWildcard()) {
            acceptedObjects = semantics.getSubClasses(p.object.text);
        }
    }
    map<string,vector<size_t>> bySubject{}, byObject{};
    for(size_t i=0; i<pairs.size(); i++) {
        bySubject[pairs[i].first].push_back(i);
        byObject[pairs[i].second].push_back(i);
    }

    for(const Binding& b:bindings) {
        if(isOver(deadline)) break;
        vector<Binding> matches{};
        if(p.kind == Premise::Kind::FILTER) {
            string value = p.subject.valueIn(b);
            if(p.accepts(value)) matches.push_back(b);
        } else {
            string s = p.subject.valueIn(b);
            string o =
                p.kind == Premise::Kind::RELATIONSHIP ? p.object.valueIn(b) : string{};
            Pairs transitive{};
            const Pairs* candidates = &pairs;
            vector<size_t> indices{};
            bool indexed{false};
            if(!p.hops.empty()) {
                transitive = transitiveEdges(
                    pairs, p.hops == "*", s, acceptedObjects.empty() ? o : string{},
                    deadline);
                candidates = &transitive;
            } else if(!s.empty() || (!o.empty() && acceptedObjects.empty())) {
                auto& index = !s.empty() ? bySubject : byObject;
                auto i = index.find(!s.empty() ? s : o);
                if(i != index.end()) indices = i->second;
                indexed = true;
            }
            size_t count = indexed ? indices.size() : candidates->size();
            // things w/ more values: ?x HAS tag gives ?x once
            set<pair<string,string>> matched{};
            // one match is enough to refute NOT
            const size_t enough = p.negated ? 1 : maxRows-min(maxRows, result.size())+1;
            for(size_t k=0; k<count && matches.size()<enough; k++) {
                // the only comparison which might be slow
                if(p.pattern && isOver(deadline)) break;
                const auto& pair = (*candidates)[indexed ? indices[k] : k];
                Binding n = b;
                if(!p.subject.bind(n, pair.first)) continue;
                if(p.kind == Premise::Kind::ATTRIBUTE) {
                    if(!p.op.empty()) {
                        if(!p.accepts(pair.second)) continue;
                    } else if(p.object.isVariable()) {
                        if(!p.object.bind(n, pair.second)) continue;
                    } else if(
                        !p.object.isWildcard()
                        && !SemanticQuery::compare(pair.second, "=", p.object.text))
                    {
                        continue;
                    }
                } else if(!acceptedObjects.empty()) {
                    if(!acceptedObjects.count(pair.second)) continue;
                } else if(!p.object.bind(n, pair.second)) {
                    continue;
                }
                if(matched.emplace(
                    p.subject.isVariable() ? pair.first : string{},
                    p.object.isVariable() ? pair.second : string{}).second)
                {
                    matches.push_back(n);
                }
            }
        }

        if(p.negated) {
            if(matches.empty()) result.push_back(b);
        } else {
            result.insert(result.end(), matches.begin(), matches.end());
        }
        if(result.size() > maxRows) {
            truncated = true;
            break;
        }
    }
    return result;
}

} // anonymous namespace

bool SemanticQuery::isOperator(const string& token)
{
    return token == "=" || token == "!=" || token == "<" || token == "<="
        || token == ">" || token == ">=" || token == "~" || token == REGEX;
}

bool SemanticQuery::compare(
    const string& rawValue, const string& op, const string& rawOperand)
{
    string value = stringStrip(rawValue);
    string operand = stringStrip(rawOperand);
    if(op == "~") {
        return stringToLower(value).find(stringToLower(operand)) != string::npos;
    }
    if(op == REGEX) {
        try {
            return matchesRegex(value, createRegex(operand));
        } catch(const regex_error&) {
            return false;
        }
    }

    int c;
    double a, b;
    string ua, ub;
    if(isDate(value) && isDate(operand)) {
        // ISO dates and datetimes compare as text, the operand precision wins (2026-12
        // vs. 2026-12-20 10:00)
        c = value.compare(0, operand.size(), operand);
    } else if(
        !isDate(value) && !isDate(operand) && parseNumber(value, a, ua)
        && parseNumber(operand, b, ub))
    {
        // no unit conversion: 10 EUR vs. 10 CZK are not comparable (CAVE book §5.2)
        if(!ua.empty() && !ub.empty() && stringToLower(ua) != stringToLower(ub)) {
            return op == "!=";
        }
        c = a < b ? -1 : (a > b ? 1 : 0);
    } else {
        c = stringToLower(value).compare(stringToLower(operand));
    }

    if(op == "=") return c == 0;
    if(op == "!=") return c != 0;
    if(op == "<") return c < 0;
    if(op == "<=") return c <= 0;
    if(op == ">") return c > 0;
    if(op == ">=") return c >= 0;
    return false;
}

SemanticQueryResult SemanticQuery::run(
    Semantics& semantics, const string& query, int maxMilliseconds)
{
    SemanticQueryResult result{};

    vector<Premise> premises{};
    for(const string& text:splitTopLevel(query, ',')) {
        if(stringStrip(text).empty()) continue;
        Premise p{};
        if(!parsePremise(text, p, result.error)) {
            return result;
        }
        if(p.op == REGEX) {
            try {
                p.pattern = make_shared<const regex>(createRegex(p.operand));
            } catch(const regex_error& e) {
                result.error = "invalid regular expression '" + p.operand
                    + "': " + e.what();
                return result;
            }
        }
        // constants may be names or aliases of entities (Marketka > person/marketa)
        if(p.kind != Premise::Kind::FILTER && !p.subject.isVariable()
           && !p.subject.isWildcard())
        {
            p.subject.text = semantics.canonical(p.subject.text);
        }
        if(p.kind == Premise::Kind::RELATIONSHIP && !CaveId::isClassVerb(p.predicate)
           && !p.object.isVariable() && !p.object.isWildcard())
        {
            p.object.text = semantics.canonical(p.object.text);
        }
        // the object of IS and EXTENDS is a class, w/ or w/o its prefix
        if(p.kind == Premise::Kind::RELATIONSHIP && CaveId::isClassVerb(p.predicate)
           && !p.object.isVariable() && !p.object.isWildcard())
        {
            p.object.text = CaveId::classId(p.object.text);
        }
        // transitive verb (Ontology) follows chains of itself: VERB is VERB+
        if(p.kind == Premise::Kind::RELATIONSHIP && p.hops.empty()) {
            const VerbTerm* v = semantics.getVocabulary().getVerb(p.predicate);
            if(v && v->transitive) p.hops = "+";
        }
        premises.push_back(p);
    }
    if(premises.empty()) {
        result.error = "empty query - try e.g. ?x IS class";
        return result;
    }

    // variables in the order of occurrence, filters need bound variables
    set<string> bound{};
    for(const Premise& p:premises) {
        if(p.kind == Premise::Kind::FILTER && !bound.count(p.subject.name())) {
            result.error = "variable " + p.subject.text
                + " must be bound by a premise before it is compared";
            return result;
        }
        for(const Term* t:{&p.subject, &p.object}) {
            if(t->isVariable() && bound.insert(t->name()).second && !p.negated) {
                result.variables.push_back(t->name());
            }
        }
    }

    if(result.variables.empty() && !bound.empty()) {
        result.error = "NOT excludes what the other premises find, add some of them"
            " - try e.g. ?x IS class, NOT ?x HAS price";
        return result;
    }

    // values must not be shown as things: 'laptop' in ?x HAS kind: ?k is a text, not a
    // Notebook
    for(const string& v:result.variables) {
        bool thing{false};
        for(const Premise& p:premises) {
            if(p.kind == Premise::Kind::FILTER) continue;
            thing |= p.subject.isVariable() && p.subject.name() == v;
            if(p.object.isVariable() && p.object.name() == v) {
                const AttributeTerm* a =
                    semantics.getVocabulary().getAttribute(p.predicate);
                thing |= p.kind == Premise::Kind::RELATIONSHIP
                    || (a && a->datatype == SemanticVocabulary::DATATYPE_REF);
            }
        }
        result.things.push_back(thing);
    }

    const Deadline deadline =
        chrono::steady_clock::now() + chrono::milliseconds{maxMilliseconds};
    result.ranked = moveMatchForward(premises);
    moveFiltersForward(premises);
    vector<Binding> bindings{Binding{}};
    for(size_t i=0; i<premises.size(); i++) {
        const bool last = i+1 == premises.size();
        try {
            bindings = evaluate(
                semantics, premises[i], bindings, last ? MAX_ROWS : MAX_JOINED_ROWS,
                deadline, result.truncated);
        } catch(const regex_error&) {
            result.error = "the regular expression is too complex";
            return result;
        }
        if(isOver(deadline)) {
            result.error = "the query takes too long - it was stopped, start it w/ a "
                           "more specific premise";
            return result;
        }
        if(bindings.empty()) break;
    }

    set<vector<string>> seen{};
    for(const Binding& b:bindings) {
        vector<string> row{};
        for(const string& v:result.variables) {
            auto i = b.find(v);
            row.push_back(i == b.end() ? string{} : i->second);
        }
        if(seen.insert(row).second) {
            if(result.rows.size() == MAX_ROWS) {
                result.truncated = true;
                break;
            }
            result.rows.push_back(row);
        }
    }
    return result;
}

string SemanticQuery::usesOf(TermKind kind, const string& name)
{
    switch(kind) {
    case TermKind::ATTRIBUTE: return "?x HAS " + name + ": ?value";
    case TermKind::CLASS: return "?x IS " + CaveId::classId(name);
    default: return "?x " + name + " ?y";
    }
}

string SemanticQuery::similarTo(const CaveClaim& claim)
{
    if(claim.isAttribute()) {
        if(claim.value.empty()) return "?x HAS " + claim.key;
        return "?x HAS " + claim.key + ": "
            + (isQuoteNeeded(claim.value) ? quote(claim.value) : claim.value);
    }
    if(claim.value.empty()) {
        return "?x " + claim.verb + " ?y";
    }
    if(claim.verb == Semantics::VERB_HAS_INSTANCE) {
        // where the instance (e.g. an entity found by NER) is mentioned
        return string{"?x "} + Semantics::VERB_MENTIONS + " " + claim.value;
    }
    const string prefix{Semantics::INCOMING_PREFIX};
    if(claim.verb.compare(0, prefix.size(), prefix) == 0) {
        // incoming claim w/o reverse verb: source VERB this
        return claim.value + " " + claim.verb.substr(prefix.size()) + " ?x";
    }
    return "?x " + claim.verb + " " + claim.value;
}

string SemanticQuery::unknownTerm(
    const SemanticVocabulary& vocabulary, const string& query)
{
    const string notInOntology{" - it is not in the Ontology"};
    for(const string& premise:splitTopLevel(query, ',')) {
        vector<string> t = tokenize(premise);
        if(!t.empty() && stringToLower(t[0]) == "not") t.erase(t.begin());
        // filters have no terms
        if(t.size() < 3 || t[1][0] == '?'
           || t[1].find_first_of("<>=!~") != string::npos)
            continue;
        string word = t[1];
        if(word.back() == '+' || word.back() == '*') word.pop_back();
        string verb = CaveId::normalizeVerb(word);
        if(verb == MATCHES) continue;
        if(verb == CAVE_VERB_HAS) {
            string key = t[2].substr(0, t[2].find_first_of(":<>=!~"));
            if(!key.empty() && !vocabulary.getAttribute(CaveId::normalizeKey(key))) {
                return "unknown attribute '" + key + "'" + notInOntology;
            }
        } else if(vocabulary.getAttribute(word)) {
            // an attribute in the place of a relationship is a typical mistake
            return "'" + word + "' is an attribute - use ?x HAS " + word + ": <value>";
        } else if(!vocabulary.getVerb(verb)) {
            return "unknown relationship type '" + word + "'" + notInOntology;
        } else if(
            verb == CAVE_VERB_IS && t[2][0] != '?' && t[2] != "_"
            && !vocabulary.getClass(t[2]))
        {
            return "unknown class '" + t[2] + "'" + notInOntology;
        }
    }
    return string{};
}

vector<pair<string, size_t>> SemanticQuery::groupCounts(
    const SemanticQueryResult& result, size_t column)
{
    map<string,size_t> counts{};
    for(const vector<string>& row:result.rows) {
        if(column < row.size()) counts[row[column]]++;
    }
    vector<pair<string,size_t>> sorted(counts.begin(), counts.end());
    stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
    });
    return sorted;
}

vector<pair<string,string>> SemanticQuery::suggestions(Semantics& semantics)
{
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    // Ontology definitions (IS mf/verb, ...) describe the vocabulary, they are not
    // knowledge
    set<string> definitions{};
    for(const SemanticFact& f:semantics.getFacts()) {
        if(f.verb == CAVE_VERB_IS
           && (f.value == SemanticVocabulary::CLASS_VERB
               || f.value == SemanticVocabulary::CLASS_ATTRIBUTE
               || f.value == SemanticVocabulary::CLASS_CLASS))
        {
            definitions.insert(f.subject);
        }
    }

    map<string,int> classes{}, verbs{}, keys{};
    int missing{0}, brokenLinks{0}, brokenShortcuts{0};
    for(const SemanticFact& f:semantics.getFacts()) {
        if(definitions.count(f.subject)) {
            continue;
        }
        if(f.verb == CAVE_VERB_HAS) {
            const AttributeTerm* a = vocabulary.getAttribute(f.key);
            if(f.key == Semantics::KEY_MISSING) {
                missing++;
            } else if(f.key == Semantics::KEY_BROKEN_LINK) {
                brokenLinks++;
            } else if(f.key == Semantics::KEY_BROKEN_SHORTCUT) {
                brokenShortcuts++;
            } else if(!a || a->origin != TermOrigin::SYSTEM) {
                keys[f.key]++;
            }
        } else if(f.verb == CAVE_VERB_IS) {
            if(!SemanticVocabulary::isSystemName(f.value)) classes[f.value]++;
        } else {
            const VerbTerm* v = vocabulary.getVerb(f.verb);
            if((!v || v->origin != TermOrigin::SYSTEM)
               && f.verb != Semantics::VERB_EXPECTS)
                verbs[f.verb]++;
        }
    }

    // the most used terms first, shown by their display names (Ontology)
    vector<tuple<int,string,string>> ranked{};
    for(const auto& c:classes) {
        const ClassTerm* t = vocabulary.getClass(c.first);
        ranked.emplace_back(
            c.second,
            "Things which are " + (t ? t->getDisplayName() : c.first) + " ("
                + to_string(c.second) + ")",
            "?x IS " + c.first);
    }
    for(const auto& v:verbs) {
        const VerbTerm* t = vocabulary.getVerb(v.first);
        ranked.emplace_back(
            v.second,
            "Relationships " + (t ? t->getDisplayName() : v.first) + " ("
                + to_string(v.second) + ")",
            "?x " + v.first + " ?y");
    }
    for(const auto& k:keys) {
        const AttributeTerm* t = vocabulary.getAttribute(k.first);
        ranked.emplace_back(
            k.second,
            "Things with " + (t ? t->getDisplayName() : k.first) + " ("
                + to_string(k.second) + ")",
            "?x HAS " + k.first + ": ?" + CaveId::slug(k.first, 12));
    }
    stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        return get<0>(a) > get<0>(b);
    });

    vector<pair<string,string>> result{};
    if(missing) {
        result.emplace_back(
            "Incomplete things - missing what their class expects ("
                + to_string(missing) + ")",
            "?x HAS mf/missing: ?what");
    }
    if(brokenLinks) {
        result.emplace_back(
            "Broken links to files, Notebooks and Notes (" + to_string(brokenLinks)
                + ")",
            "?x HAS mf/broken-link: ?link");
    }
    if(brokenShortcuts) {
        result.emplace_back(
            "Shortcut Notes (X >>>) without target or with a broken link ("
                + to_string(brokenShortcuts) + ")",
            "?x HAS mf/broken-shortcut: ?why");
    }
    for(const auto& r:ranked) {
        result.emplace_back(get<1>(r), get<2>(r));
    }

    // useful in any repository (generated facts)
    char weekAgo[11];
    time_t t = time(nullptr) - 7*24*60*60;
    strftime(weekAgo, sizeof(weekAgo), "%Y-%m-%d", localtime(&t));
    result.emplace_back(
        "Modified in the last 7 days", string{"?x HAS mf/modified >= "} + weekAgo);
    result.emplace_back(
        "Notes without description", "?n IS mf/note, ?n HAS mf/description-length < 2");
    return result;
}

}
