/*
 semantic_suggester.cpp     MindForger thinking notebook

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
#include "semantic_suggester.h"

#include <algorithm>

#include "../../representations/json/nlohmann/json.hpp"

namespace m8r {

using namespace std;
using json = nlohmann::json;

namespace {

// the JSON object of the answer (models may wrap it in text despite the schema)
json parseAnswer(const string& answer)
{
    size_t b = answer.find('{');
    size_t e = answer.rfind('}');
    if(b == string::npos || e == string::npos || e < b) {
        return json{};
    }
    try {
        return json::parse(answer.substr(b, e-b+1));
    } catch(...) {
        return json{};
    }
}

// prefix of at most n bytes which doesn't split a UTF-8 character (JSON requires valid UTF-8)
string utf8Prefix(const string& s, size_t n)
{
    if(s.size() <= n) {
        return s;
    }
    while(n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) n--;
    return s.substr(0, n);
}

bool contains(const vector<string>& v, const string& s)
{
    return find(v.begin(), v.end(), s) != v.end();
}

} // anonymous namespace

string SemanticSuggester::source(const string& model)
{
    string m = model.empty() ? string{"wingman"} : model;
    replace(m.begin(), m.end(), ':', '-');
    replace(m.begin(), m.end(), ' ', '-');
    return "src:" + m;
}

string SemanticSuggester::description(const vector<string*>& lines)
{
    string text{};
    for(const string* l:lines) {
        if(text.size() >= DESCRIPTION_CHARS) break;
        text += *l + "\n";
    }
    return utf8Prefix(text, DESCRIPTION_CHARS);
}

string SemanticSuggester::termHint(const SemanticTerm* term)
{
    return term ? utf8Prefix(term->description, 160) : string{};
}

/*
 * Missing values (class templates > fill-in rows w/ suggested values)
 */

vector<string> SemanticSuggester::suggestableKeys(Semantics& semantics, const SemanticTarget& target)
{
    vector<string> keys{};
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    const vector<CaveClaim>& own = target.getFrame().claims;
    for(const SemanticExpectation& e:semantics.getMissing(target)) {
        const AttributeTerm* a = e.isAttribute() ? vocabulary.getAttribute(e.term) : nullptr;
        // a suggestion waiting for review is not asked again
        bool pending = any_of(own.begin(), own.end(), [&](const CaveClaim& c) {
            return c.isSuggested() && !c.negated && c.key == e.term;
        });
        if(a && a->datatype == SemanticVocabulary::DATATYPE_ENUM && !a->values.empty() && !pending && !contains(keys, e.term)) {
            keys.push_back(e.term);
        }
    }
    return keys;
}

CommandWingmanChat SemanticSuggester::missingValuesRequest(Semantics& semantics, const SemanticTarget& target)
{
    CommandWingmanChat command{};
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
    vector<string> keys = suggestableKeys(semantics, target);
    if(keys.empty()) {
        return command;
    }
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();

    string path = target.outline->getName();
    vector<string> classes{};
    if(target.isNote()) {
        for(const SemanticRow& r:semantics.getSystemRows(target, false)) {
            if(r.claim.verb == "CHILD-OF" && r.target.isNote()) path += " > " + r.target.getName();
        }
    }
    vector<CaveClaim> claims = target.getFrame().claims;
    if(target.isNote()) for(const CaveClaim& c:semantics.getAnchorClaims(target.note)) claims.push_back(c);
    for(const CaveClaim& c:claims) {
        if(c.verb == CAVE_VERB_IS && !c.negated && !c.isSuggested()) classes.push_back(c.value);
    }

    json properties = json::object();
    string missing{};
    for(const string& key:keys) {
        const AttributeTerm* a = vocabulary.getAttribute(key);
        vector<string> values = a->values;
        values.push_back(UNKNOWN);
        properties[key] = {{"type", "string"}, {"enum", values}};
        string hint = termHint(a);
        missing += "- " + key + (hint.empty() ? "" : " (" + hint + ")") + ": one of ";
        for(size_t i=0; i<a->values.size(); i++) {
            // described values are picked right more often
            auto d = a->valueDescriptions.find(a->values[i]);
            missing += (i ? ", " : "") + a->values[i] + (d == a->valueDescriptions.end() ? "" : " (" + utf8Prefix(d->second, 120) + ")");
        }
        missing += "\n";
    }
    json schema = {{"type", "object"}, {"properties", properties}, {"required", keys}, {"additionalProperties", false}};

    command.system =
        "You complete missing attributes of a Note in a personal knowledge base. "
        "Pick the value which is true for the Note. Answer \"unknown\" if the text does not tell and you are not sure.";
    command.prompt =
        "Title: " + target.getName() + "\n"
        "Path: " + path + "\n"
        + (classes.empty() ? string{} : "Classes: " + [&classes]() { string s; for(const string& c:classes) s += (s.empty() ? "" : ", ") + c; return s; }() + "\n")
        + "\n" + description(target.isNote() ? target.note->getDescription() : target.outline->getDescription())
        + "\nMissing attributes:\n" + missing;
    command.formatSchema = schema.dump();
    return command;
}

set<Outline*> SemanticSuggester::applyMissingValues(
    Semantics& semantics, const SemanticTarget& target, const CommandWingmanChat& answered, const string& model)
{
    set<Outline*> changed{};
    json answer = parseAnswer(answered.answerMarkdown);
    if(!answer.is_object() || !target.isValid()) {
        return changed;
    }
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    string subject = semantics.getId(target);
    for(const string& key:suggestableKeys(semantics, target)) {
        if(!answer.contains(key) || !answer[key].is_string()) continue;
        string value = answer[key].get<string>();
        // validated against the vocabulary - never trust the model
        const AttributeTerm* a = vocabulary.getAttribute(key);
        if(!a || !contains(a->values, value)) continue;
        CaveClaim claim = CaveClaim::attribute(key, value);
        claim.contexts.push_back(source(model));
        Outline* o = semantics.suggest(subject, claim, target.outline);
        if(o) changed.insert(o);
    }
    return changed;
}

/*
 * Classification of list items into the user's categories
 */

vector<string> SemanticSuggester::categories(Semantics& semantics)
{
    vector<string> result{};
    for(const auto& k:semantics.getKeywords()) {
        if(!contains(result, k.second)) result.push_back(k.second);
    }
    sort(result.begin(), result.end());
    return result;
}

vector<SemanticItem> SemanticSuggester::uncategorized(Semantics& semantics, Outline* outline)
{
    vector<SemanticItem> result{};
    vector<string> cs = categories(semantics);
    if(cs.empty() || !outline) {
        return result;
    }
    for(const SemanticItem& i:semantics.getItems(outline)) {
        bool categorized{false};
        for(const CaveClaim& c:i.claims) categorized |= c.verb == CAVE_VERB_IS && contains(cs, c.value);
        // already suggested or decided by the user (custom claims of the item)
        for(const SemanticFrame& f:outline->getForeignSemantics()) {
            if(f.subject != i.id) continue;
            for(const CaveClaim& c:f.claims) categorized |= c.verb == CAVE_VERB_IS && !c.negated && contains(cs, c.value);
        }
        if(!categorized) result.push_back(i);
    }
    return result;
}

CommandWingmanChat SemanticSuggester::classifyRequest(
    Semantics& semantics, const vector<SemanticItem>& items, const vector<string>& categories)
{
    CommandWingmanChat command{};
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
    if(items.empty() || categories.empty()) {
        return command;
    }
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    // categories w/ their descriptions, examples from the items the rules categorized (the user's own data)
    string list{}, examples{};
    for(const string& c:categories) {
        const ClassTerm* t = vocabulary.getClass(c);
        string hint = termHint(t);
        list += "- " + c + (hint.empty() ? "" : ": " + hint) + "\n";
    }
    set<string> exampled{};
    for(const SemanticItem& i:semantics.getItems(items[0].note->getOutline())) {
        for(const CaveClaim& c:i.claims) {
            if(c.verb == CAVE_VERB_IS && contains(categories, c.value) && exampled.insert(c.value).second && i.label.size() < 60) {
                examples += "\"" + i.label + "\" -> " + c.value + "\n";
            }
        }
    }
    vector<string> values = categories;
    values.push_back(UNKNOWN);
    json schema = {
        {"type", "object"},
        {"properties", {{"categories", {
            {"type", "array"},
            {"items", {{"type", "string"}, {"enum", values}}},
            {"minItems", items.size()},
            {"maxItems", items.size()}}}}},
        {"required", {"categories"}},
        {"additionalProperties", false}};

    command.system =
        "You classify items of a personal list into exactly one category. "
        "Answer \"unknown\" if the item is not a concrete thing (a shop name or a link only, a note) or you cannot tell.\n"
        "Categories:\n" + list + (examples.empty() ? string{} : "Examples:\n" + examples);
    command.prompt = "Classify these " + to_string(items.size()) + " items, answer the categories in the same order:\n";
    for(size_t i=0; i<items.size(); i++) command.prompt += to_string(i) + ". " + items[i].label + "\n";
    command.formatSchema = schema.dump();
    return command;
}

set<Outline*> SemanticSuggester::applyClassification(
    Semantics& semantics, const vector<SemanticItem>& items, const CommandWingmanChat& answered, const string& model)
{
    set<Outline*> changed{};
    json answer = parseAnswer(answered.answerMarkdown);
    if(!answer.is_object() || !answer.contains("categories") || !answer["categories"].is_array()) {
        return changed;
    }
    vector<string> cs = categories(semantics);
    const json& categories = answer["categories"];
    for(size_t i=0; i<items.size() && i<categories.size(); i++) {
        if(!categories[i].is_string()) continue;
        string category = categories[i].get<string>();
        if(!contains(cs, category)) continue;
        CaveClaim claim = CaveClaim::relationship(CAVE_VERB_IS, category);
        claim.contexts.push_back(source(model));
        Outline* o = semantics.suggest(items[i].id, claim, items[i].note->getOutline());
        if(o) changed.insert(o);
    }
    return changed;
}

}
