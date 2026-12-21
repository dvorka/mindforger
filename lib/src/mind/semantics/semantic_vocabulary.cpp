/*
 semantic_vocabulary.cpp     MindForger thinking notebook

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
#include "semantic_vocabulary.h"

#include "cave_id.h"

namespace m8r {

using namespace std;

namespace {

string attributeValue(const SemanticFrame& frame, const string& key)
{
    for(const CaveClaim& c:frame.claims) {
        if(c.isAttribute() && !c.negated && c.key==key) return c.value;
    }
    return string{};
}

bool isA(const SemanticFrame& frame, const string& clazz)
{
    for(const CaveClaim& c:frame.claims) {
        if(c.verb==CAVE_VERB_IS && !c.negated && c.value==clazz) return true;
    }
    return false;
}

vector<string> splitList(const string& s)
{
    vector<string> result{};
    string item{};
    for(char c:s + ",") {
        if(c == ',') {
            size_t b = item.find_first_not_of(' ');
            size_t e = item.find_last_not_of(' ');
            if(b != string::npos) result.push_back(item.substr(b, e-b+1));
            item.clear();
        } else {
            item += c;
        }
    }
    return result;
}

} // anonymous namespace

const vector<string>& SemanticVocabulary::datatypes()
{
    static const vector<string> d{
        DATATYPE_TEXT, DATATYPE_NUMBER, DATATYPE_QUANTITY, DATATYPE_MONEY, DATATYPE_DATE,
        DATATYPE_DATETIME, DATATYPE_BOOL, DATATYPE_ENUM, DATATYPE_REF, DATATYPE_URL
    };
    return d;
}

string SemanticVocabulary::defaultColor(const string& name)
{
    // Material palette (700) - readable on both light and dark themes
    static const vector<string> palette{
        "#c62828", "#ad1457", "#6a1b9a", "#4527a0", "#283593", "#1565c0",
        "#00838f", "#00695c", "#2e7d32", "#9e9d24", "#ef6c00", "#4e342e"
    };
    size_t h{0};
    for(char c:name) h = h*31 + static_cast<unsigned char>(c);
    return palette[h % palette.size()];
}

bool SemanticVocabulary::isSystemName(const string& name)
{
    return name.compare(0, string{SYSTEM_PREFIX}.size(), SYSTEM_PREFIX) == 0
        || name.compare(0, string{SYSTEM_TYPE_PREFIX}.size(), SYSTEM_TYPE_PREFIX) == 0;
}

SemanticVocabulary::SemanticVocabulary()
{
    reset();
}

void SemanticVocabulary::addVerb(const string& name, const string& reverse, TermOrigin origin, const string& color, const Note* definition)
{
    VerbTerm& v = verbs[name];
    v.name = name;
    if(!reverse.empty() || origin != TermOrigin::DEFINED) v.reverse = reverse;
    v.color = !color.empty() ? color : origin==TermOrigin::SYSTEM ? SYSTEM_COLOR : defaultColor(name);
    v.origin = origin;
    v.definition = definition;
    if(!v.reverse.empty() && v.reverse != name) {
        VerbTerm& r = verbs[v.reverse];
        r.name = v.reverse;
        r.reverse = name;
        r.color = v.color;
        r.origin = origin;
        r.definition = definition;
    }
}

void SemanticVocabulary::addAttribute(const string& key, const string& datatype, TermOrigin origin, bool multiple)
{
    AttributeTerm& a = attributes[key];
    a.key = key;
    a.datatype = datatype;
    a.origin = origin;
    a.multiple = multiple;
}

void SemanticVocabulary::reset()
{
    verbs.clear();
    attributes.clear();
    classes.clear();

    // CAVE standard verbs (symmetric verbs are their own reverse)
    addVerb(CAVE_VERB_IS, "", TermOrigin::BUILTIN);
    addVerb("EXTENDS", "EXTENDED-BY", TermOrigin::BUILTIN);
    addVerb("ALIAS", "ALIAS", TermOrigin::BUILTIN);
    addVerb("LIKE", "LIKE", TermOrigin::BUILTIN);
    addVerb("NEEDS", "NEEDED-BY", TermOrigin::BUILTIN);
    addVerb("USES", "USED-BY", TermOrigin::BUILTIN);
    addVerb("YIELDS", "YIELDED-BY", TermOrigin::BUILTIN);
    addVerb("ENABLES", "ENABLED-BY", TermOrigin::BUILTIN);
    addVerb("BLOCKS", "BLOCKED-BY", TermOrigin::BUILTIN);
    addVerb("CONTAINS", "PART-OF", TermOrigin::BUILTIN);
    addVerb("PRECEDES", "FOLLOWS", TermOrigin::BUILTIN);
    addVerb("CAUSE", "CAUSED-BY", TermOrigin::BUILTIN);
    addVerb("FIX", "FIXED-BY", TermOrigin::BUILTIN);
    addVerb("BECOMES", "", TermOrigin::BUILTIN);
    addVerb("EXCEEDS", "EXCEEDED-BY", TermOrigin::BUILTIN);
    addVerb("VS", "VS", TermOrigin::BUILTIN);
    // common in personal knowledge bases
    addVerb("REPLACES", "REPLACED-BY", TermOrigin::BUILTIN);
    addVerb("DEPRECATES", "DEPRECATED-BY", TermOrigin::BUILTIN);
    addVerb("OWNS", "OWNED-BY", TermOrigin::BUILTIN);
    addVerb("MENTIONS", "MENTIONED-BY", TermOrigin::BUILTIN);
    // shape: class EXPECTS attribute | VERB
    addVerb("EXPECTS", "", TermOrigin::BUILTIN);
    // MindForger system verbs
    addVerb("IN", "HAS-NOTE", TermOrigin::SYSTEM);
    addVerb("CHILD-OF", "PARENT-OF", TermOrigin::SYSTEM);
    addVerb("NEXT", "PREVIOUS", TermOrigin::SYSTEM);
    addVerb("LINKS-TO", "LINKED-FROM", TermOrigin::SYSTEM);
    addVerb("HAS-INSTANCE", "", TermOrigin::SYSTEM);

    // MindForger system attributes
    for(const char* k:{"mf/created", "mf/modified", "mf/read"}) addAttribute(k, DATATYPE_DATETIME, TermOrigin::SYSTEM);
    for(const char* k:{"mf/reads", "mf/revision", "mf/importance", "mf/urgency", "mf/description-length"}) {
        addAttribute(k, DATATYPE_NUMBER, TermOrigin::SYSTEM);
    }
    addAttribute("mf/progress", DATATYPE_QUANTITY, TermOrigin::SYSTEM);
    addAttribute("mf/deadline", DATATYPE_DATETIME, TermOrigin::SYSTEM);
    addAttribute("mf/path", DATATYPE_TEXT, TermOrigin::SYSTEM);
    addAttribute(CAVE_KEY_ID, DATATYPE_TEXT, TermOrigin::SYSTEM);
    addAttribute(CAVE_KEY_NAME, DATATYPE_TEXT, TermOrigin::SYSTEM);
    addAttribute("tag", DATATYPE_TEXT, TermOrigin::SYSTEM, true);
    addAttribute("mf/missing", DATATYPE_TEXT, TermOrigin::SYSTEM, true);
    // handy builtin attributes
    addAttribute("price", DATATYPE_MONEY, TermOrigin::BUILTIN);
    addAttribute("cost", DATATYPE_MONEY, TermOrigin::BUILTIN);
    addAttribute("url", DATATYPE_URL, TermOrigin::BUILTIN, true);
    addAttribute("version", DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute("owner", DATATYPE_REF, TermOrigin::BUILTIN);
    addAttribute("abbreviation", DATATYPE_TEXT, TermOrigin::BUILTIN, true);
    addAttribute("synonym", DATATYPE_TEXT, TermOrigin::BUILTIN, true);
    addAttribute("brief", DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute("since", DATATYPE_DATE, TermOrigin::BUILTIN);
    addAttribute("done", DATATYPE_BOOL, TermOrigin::BUILTIN);
    // attributes of definition frames
    addAttribute(KEY_VERB, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_REVERSE, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_COLOR, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_KEY, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_UNIT, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_VALUES, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_MULTIPLE, DATATYPE_BOOL, TermOrigin::BUILTIN);
    addAttribute(KEY_CLASS, DATATYPE_TEXT, TermOrigin::BUILTIN);
    addAttribute(KEY_EXTENDS, DATATYPE_TEXT, TermOrigin::BUILTIN);
    AttributeTerm& datatype = attributes[KEY_DATATYPE];
    datatype.key = KEY_DATATYPE;
    datatype.datatype = DATATYPE_ENUM;
    datatype.values = datatypes();
    datatype.origin = TermOrigin::BUILTIN;
    datatype.multiple = false;

    // MindForger system classes
    for(const char* c:{CAVE_CLASS_NOTEBOOK, CAVE_CLASS_NOTE, CLASS_VERB, CLASS_ATTRIBUTE, CLASS_CLASS}) {
        ClassTerm& t = classes[c];
        t.name = c;
        t.origin = TermOrigin::SYSTEM;
    }
}

void SemanticVocabulary::define(const SemanticFrame& frame, const Note* definition)
{
    if(isA(frame, CLASS_VERB)) {
        string name = CaveId::normalizeVerb(attributeValue(frame, KEY_VERB));
        if(!name.empty()) {
            addVerb(
                name,
                CaveId::normalizeVerb(attributeValue(frame, KEY_REVERSE)),
                TermOrigin::DEFINED,
                attributeValue(frame, KEY_COLOR),
                definition);
        }
    }
    if(isA(frame, CLASS_ATTRIBUTE)) {
        string key = CaveId::normalizeKey(attributeValue(frame, KEY_KEY));
        if(!key.empty()) {
            AttributeTerm& a = attributes[key];
            a.key = key;
            a.datatype = attributeValue(frame, KEY_DATATYPE);
            if(a.datatype.empty()) a.datatype = DATATYPE_TEXT;
            a.unit = attributeValue(frame, KEY_UNIT);
            a.values = splitList(attributeValue(frame, KEY_VALUES));
            a.multiple = attributeValue(frame, KEY_MULTIPLE) != "false";
            a.origin = TermOrigin::DEFINED;
            a.definition = definition;
        }
    }
    if(isA(frame, CLASS_CLASS)) {
        string name = attributeValue(frame, KEY_CLASS);
        if(!name.empty()) {
            ClassTerm& c = classes[name];
            c.name = name;
            c.extends = attributeValue(frame, KEY_EXTENDS);
            c.origin = TermOrigin::DEFINED;
            c.definition = definition;
        }
    }
}

void SemanticVocabulary::useVerb(const string& verb)
{
    if(!verb.empty() && verb != CAVE_VERB_HAS && verbs.find(verb) == verbs.end()) {
        VerbTerm& v = verbs[verb];
        v.name = verb;
        v.color = defaultColor(verb);
    }
}

void SemanticVocabulary::useAttribute(const string& key)
{
    if(!key.empty() && attributes.find(key) == attributes.end()) {
        AttributeTerm& a = attributes[key];
        a.key = key;
        a.datatype = DATATYPE_TEXT;
    }
}

void SemanticVocabulary::useClass(const string& clazz)
{
    if(!clazz.empty() && classes.find(clazz) == classes.end()) {
        classes[clazz].name = clazz;
    }
}

const VerbTerm* SemanticVocabulary::getVerb(const string& name) const
{
    auto i = verbs.find(name);
    return i == verbs.end() ? nullptr : &i->second;
}

const AttributeTerm* SemanticVocabulary::getAttribute(const string& key) const
{
    auto i = attributes.find(key);
    return i == attributes.end() ? nullptr : &i->second;
}

const ClassTerm* SemanticVocabulary::getClass(const string& name) const
{
    auto i = classes.find(name);
    return i == classes.end() ? nullptr : &i->second;
}

string SemanticVocabulary::getReverse(const string& verb) const
{
    const VerbTerm* v = getVerb(verb);
    return v ? v->reverse : string{};
}

bool SemanticVocabulary::isKnownVerb(const string& name) const
{
    const VerbTerm* v = getVerb(name);
    return v && v->origin != TermOrigin::USED;
}

bool SemanticVocabulary::isKnownAttribute(const string& key) const
{
    const AttributeTerm* a = getAttribute(key);
    return a && a->origin != TermOrigin::USED;
}

bool SemanticVocabulary::isKnownClass(const string& name) const
{
    const ClassTerm* c = getClass(name);
    return c && c->origin != TermOrigin::USED;
}

}
