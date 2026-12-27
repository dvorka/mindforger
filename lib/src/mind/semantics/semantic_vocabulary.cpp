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

#include "semantic_rules.h"

#include "../../model/note.h"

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


/**
 * @brief The definition gives the term its look, a builtin description stays if the
 * definition has none.
 */
void applyLook(SemanticTerm& term, const string& name, const SemanticTerm& look)
{
    string builtinDescription = term.description;
    term = look;
    term.name = name;
    if(term.description.empty()) term.description = builtinDescription;
}

} // anonymous namespace

const vector<string>& SemanticVocabulary::datatypes()
{
    static const vector<string> d{DATATYPE_TEXT,  DATATYPE_NUMBER, DATATYPE_QUANTITY,
                                  DATATYPE_MONEY, DATATYPE_DATE,   DATATYPE_DATETIME,
                                  DATATYPE_BOOL,  DATATYPE_ENUM,   DATATYPE_REF,
                                  DATATYPE_URL,   DATATYPE_COLOR,  DATATYPE_EMOJI,
                                  DATATYPE_CLASS};
    return d;
}

const vector<string>& SemanticVocabulary::palette()
{
    // Material palette (700)
    static const vector<string> p{
        "#c62828", "#ad1457", "#6a1b9a", "#4527a0", "#283593", "#1565c0",
        "#00838f", "#00695c", "#2e7d32", "#9e9d24", "#ef6c00", "#4e342e"
    };
    return p;
}

string SemanticVocabulary::defaultColor(const string& name)
{
    size_t h{0};
    for(char c:name) h = h*31 + static_cast<unsigned char>(c);
    return palette()[h % palette().size()];
}

bool SemanticVocabulary::isSystemName(const string& name)
{
    return name.compare(0, string{SYSTEM_PREFIX}.size(), SYSTEM_PREFIX) == 0;
}

bool SemanticVocabulary::isDefinitionClass(const string& name)
{
    return name == CLASS_CLASS || name == CLASS_ATTRIBUTE || name == CLASS_VERB
        || name == CLASS_TAXONOMY;
}

void SemanticVocabulary::addSystemClass(const string& name, const string& description)
{
    ClassTerm& t = classes[name];
    // Notebooks and Notes might have a type of the same name
    t.description =
        t.description.empty() ? description : t.description + ", " + description;
    t.name = name;
    t.origin = TermOrigin::SYSTEM;
}

string SemanticTerm::getDisplayName() const
{
    return (icon.empty() ? string{} : icon + " ") + (label.empty() ? name : label);
}

SemanticVocabulary::SemanticVocabulary()
{
    reset();
}

VerbTerm& SemanticVocabulary::addVerb(
    const string& name,
    const string& reverse,
    TermOrigin origin,
    const string& description)
{
    VerbTerm& v = verbs[name];
    v.name = name;
    v.reverse = reverse;
    v.color = origin==TermOrigin::SYSTEM ? SYSTEM_COLOR : defaultColor(name);
    v.description = description;
    v.origin = origin;
    if(!reverse.empty() && reverse != name) {
        VerbTerm& r = verbs[reverse];
        r.name = reverse;
        r.reverse = name;
        r.reverseOf = name;
        r.color = v.color;
        r.description =
            description.empty() ? string{} : "reverse of " + name + " - " + description;
        r.origin = origin;
    }
    return v;
}

AttributeTerm& SemanticVocabulary::addAttribute(
    const string& key,
    const string& datatype,
    TermOrigin origin,
    bool multiple,
    const string& description)
{
    AttributeTerm& a = attributes[key];
    a.name = key;
    a.datatype = datatype;
    a.origin = origin;
    a.multiple = multiple;
    a.description = description;
    return a;
}

vector<string> SemanticVocabulary::splitList(const string& s)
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

void SemanticVocabulary::addEnumAttribute(
    const string& key,
    const vector<string>& values,
    bool multiple,
    const string& description)
{
    addAttribute(key, DATATYPE_ENUM, TermOrigin::BUILTIN, multiple, description)
        .values = values;
}

void SemanticVocabulary::reset()
{
    verbs.clear();
    attributes.clear();
    classes.clear();

    // CAVE standard verbs (symmetric verbs are their own reverse)
    const TermOrigin B = TermOrigin::BUILTIN;
    addVerb(
        CAVE_VERB_IS, "", B,
        "is an instance of the class e.g. ml/rmse IS cls/objective-metric");
    addVerb(
        "EXTENDS", "EXTENDED-BY", B,
        "the class is a special case of another class e.g. cls/objective-metric "
        "EXTENDS cls/objective-function");
    addVerb("ALIAS", "ALIAS", B, "another name of the same thing");
    addVerb("LIKE", "LIKE", B, "is similar to");
    addVerb("NEEDS", "NEEDED-BY", B, "requires the object to work or to be done");
    addVerb("USES", "USED-BY", B, "makes use of the object");
    addVerb("YIELDS", "YIELDED-BY", B, "produces the object as a result");
    addVerb("ENABLES", "ENABLED-BY", B, "makes the object possible");
    addVerb("BLOCKS", "BLOCKED-BY", B, "prevents the object until resolved");
    addVerb("CONTAINS", "PART-OF", B, "has the object as its part");
    addVerb("PRECEDES", "FOLLOWS", B, "comes before the object in time or order");
    addVerb("CAUSE", "CAUSED-BY", B, "is a cause of the object");
    addVerb("FIX", "FIXED-BY", B, "fixes or resolves the object");
    addVerb("BECOMES", "", B, "turns into the object");
    addVerb("EXCEEDS", "EXCEEDED-BY", B, "is greater or better than the object");
    addVerb("VS", "VS", B, "is compared with, or is an alternative to the object");
    // common in personal knowledge bases
    addVerb(
        "REPLACES", "REPLACED-BY", B,
        "takes the place of the object e.g. a newer version");
    addVerb("DEPRECATES", "DEPRECATED-BY", B, "makes the object obsolete");
    addVerb("OWNS", "OWNED-BY", B, "the subject owns the object");
    addVerb("MENTIONS", "MENTIONED-BY", B, "the text mentions the object");
    addVerb("ABOUT", "SUBJECT-OF", B,
        "deals with the object, but is not an instance of it "
        "e.g. ml/power-paper ABOUT cls/interval-training");
    addVerb(
        "SHORTCUT-TO", "SHORTCUT-FROM", B,
        "Shortcut Note (X >>>): X is described in the object");
    addVerb(
        "EXCLUDES", "EXCLUDED-BY", B,
        "anchor: the named descendant is not classified by children-are and "
        "children-claim");
    addVerb(
        "EXPECTS", "", B,
        "class template: instances of the class should have the attribute or "
        "relationship type");
    // MindForger generated verbs
    const TermOrigin S = TermOrigin::SYSTEM;
    addVerb("IN", "HAS-NOTE", S, "the Note is in the Notebook");
    addVerb("CHILD-OF", "PARENT-OF", S, "the Note is a child of the Note");
    addVerb("NEXT", "PREVIOUS", S, "the Note is followed by the Note");
    addVerb("LINKS-TO", "LINKED-FROM", S, "the text links to the Notebook or Note");
    addVerb("HAS-INSTANCE", "", S, "the class has the instance");

    // MindForger generated attributes
    addAttribute(
        "mf/created", DATATYPE_DATETIME, S, false,
        "when the Notebook or Note was created");
    addAttribute(
        "mf/modified", DATATYPE_DATETIME, S, false,
        "when the Notebook or Note was written last time");
    addAttribute(
        "mf/read", DATATYPE_DATETIME, S, false,
        "when the Notebook or Note was read last time");
    addAttribute("mf/reads", DATATYPE_NUMBER, S, false, "how many times it was read");
    addAttribute(
        "mf/revision", DATATYPE_NUMBER, S, false, "how many times it was written");
    addAttribute("mf/importance", DATATYPE_NUMBER, S, false, "importance 0-5");
    addAttribute("mf/urgency", DATATYPE_NUMBER, S, false, "urgency 0-5");
    addAttribute(
        "mf/description-length", DATATYPE_NUMBER, S, false,
        "length of the text in bytes");
    addAttribute("mf/progress", DATATYPE_QUANTITY, S, false, "progress in %");
    addAttribute("mf/deadline", DATATYPE_DATETIME, S, false, "deadline");
    addAttribute(
        "mf/path", DATATYPE_TEXT, S, false,
        "path of the Notebook file, #section is added for a Note");
    addAttribute(CAVE_KEY_ID, DATATYPE_TEXT, S, false, "stable identifier of the Note");
    addAttribute(
        CAVE_KEY_NAME, DATATYPE_TEXT, S, false, "name of the Notebook or Note");
    addAttribute(
        CAVE_KEY_DETACHED, DATATYPE_BOOL, S, false,
        "the Note with these claims was not found");
    addAttribute(
        CAVE_KEY_OCCURRENCE, DATATYPE_TEXT, S, false,
        "position among Notes with the same name in a plain Markdown file");
    addAttribute("tag", DATATYPE_TEXT, S, true, "tag of the Notebook or Note");
    addAttribute(
        "mf/missing", DATATYPE_TEXT, S, true,
        "attribute or relationship type expected by the class template, but missing");
    // link classifier
    addAttribute(
        "mf/domain", DATATYPE_TEXT, S, true, "web domain linked from the text");
    addAttribute("mf/attachment", DATATYPE_TEXT, S, true, "file linked from the text");
    addAttribute(
        "mf/broken-link", DATATYPE_TEXT, S, true,
        "link to a file, Notebook or Note which does not exist");
    addAttribute(
        "mf/broken-shortcut", DATATYPE_TEXT, S, false,
        "Shortcut Note (X >>>) has no target, or its link is broken");
    // handy builtin attributes
    addAttribute(
        "price", DATATYPE_MONEY, B, false, "price with currency e.g. 1000 CZK");
    addAttribute("cost", DATATYPE_MONEY, B, false, "cost with currency e.g. 1000 CZK");
    addAttribute("url", DATATYPE_URL, B, true, "web address");
    addAttribute("version", DATATYPE_TEXT, B, false, "version");
    addAttribute("owner", DATATYPE_REF, B, false, "who owns it - a Note or an entity");
    addAttribute(
        "abbreviation", DATATYPE_TEXT, B, true,
        "abbreviation e.g. from the header 'RMSE: Root Mean Squared Error'");
    addAttribute(
        "expansion", DATATYPE_TEXT, B, false, "what the abbreviation stands for");
    addAttribute("alias", DATATYPE_TEXT, B, true, "another name of the thing");
    addAttribute("name", DATATYPE_TEXT, B, false, "name of the thing");
    addAttribute("synonym", DATATYPE_TEXT, B, true, "word with the same meaning");
    addAttribute("brief", DATATYPE_TEXT, B, false, "one line summary");
    addAttribute("since", DATATYPE_DATE, B, false, "date since when it is true");
    addAttribute("done", DATATYPE_BOOL, B, false, "is it done");
    // extraction rules: anchors (parent N), O opt-in, list items, dictionaries (class
    // definitions)
    addAttribute(
        "children-are", DATATYPE_CLASS, B, true,
        "anchor: descendants of this Note are instances of the class");
    addAttribute(
        "children-claim", DATATYPE_TEXT, B, true,
        "anchor: claim added to all descendants - a relationship like 'USES ml/x' or "
        "an attribute like 'key: value'");
    addAttribute(
        "item-class", DATATYPE_CLASS, B, false,
        "class of the checkbox list items of the Notebook");
    addAttribute(
        "keywords", DATATYPE_TEXT, B, false,
        "comma separated words which put list items into this class");
    addAttribute(
        KEY_NER_PROMPT, DATATYPE_TEXT, B, false,
        "what NER should look for: what it is, what to include, what to leave out");
    addEnumAttribute(
        KEY_NER_SCOPE, {NER_SCOPE_WORKSPACE, NER_SCOPE_NOTEBOOK}, false,
        "things of the same name found by NER: workspace - the same thing in all "
        "Notebooks (a person), notebook - every Notebook has its own (an action)");
    addEnumAttribute(
        "extract", {"headers", "list-items"}, true,
        "Notebook opt-in: headers ('ABBR: Expansion | alias', 'X >>>') and checkbox "
        "list-items become semantic memory");
    addEnumAttribute(
        "status", {SemanticRules::STATUS_TODO, SemanticRules::STATUS_DONE}, false,
        "state of a list item");
    // attributes of definition frames (Ontology)
    addAttribute(
        KEY_VERB, DATATYPE_TEXT, B, false,
        "the relationship type (CAVE verb) defined by this Note");
    addAttribute(
        KEY_REVERSE, DATATYPE_TEXT, B, false,
        "reverse relationship type used from the object's perspective e.g. USES > "
        "USED-BY");
    addAttribute(
        KEY_REVERSE_LABEL, DATATYPE_TEXT, B, false,
        "display name of the reverse relationship type e.g. used by");
    addAttribute(
        KEY_SUBJECT_CLASS, DATATYPE_CLASS, B, false,
        "class of things which can be the subject of relationships of this type");
    addAttribute(
        KEY_OBJECT_CLASS, DATATYPE_CLASS, B, false,
        "class of things which can be the object (target) of relationships of this "
        "type");
    addAttribute(
        KEY_TRANSITIVE, DATATYPE_BOOL, B, false,
        "true: a query follows chains of relationships of this type (A PART-OF B "
        "PART-OF C > A PART-OF C)");
    addAttribute(
        KEY_SYMMETRIC, DATATYPE_BOOL, B, false,
        "true: the relationship type is its own reverse (A LIKE B > B LIKE A)");
    addAttribute(
        KEY_KEY, DATATYPE_TEXT, B, false, "the attribute key defined by this Note");
    addAttribute(
        KEY_UNIT, DATATYPE_TEXT, B, false, "default unit of the value e.g. CZK");
    addAttribute(
        KEY_VALUES, DATATYPE_TEXT, B, false,
        "comma separated values of an enum - describe them as '- value: description' "
        "lines in the text");
    addAttribute(
        KEY_MULTIPLE, DATATYPE_BOOL, B, false,
        "can a thing have more values of the attribute?");
    addAttribute(KEY_CLASS, DATATYPE_TEXT, B, false, "the class defined by this Note");
    addAttribute(
        KEY_EXTENDS, DATATYPE_CLASS, B, false,
        "parent class - instances of this class are its instances too");
    addAttribute(
        KEY_LABEL, DATATYPE_TEXT, B, false, "display name of the term e.g. used for");
    addAttribute(KEY_COLOR, DATATYPE_COLOR, B, false, "color of the term e.g. #1565c0");
    addAttribute(
        KEY_ICON, DATATYPE_EMOJI, B, false,
        "icon (emoji) shown with the term and its instances");
    addAttribute(
        KEY_EXAMPLE, DATATYPE_TEXT, B, false,
        "example claim e.g. ml/rmse USED-FOR ml/regression-problems");
    addEnumAttribute(
        KEY_DATATYPE, datatypes(), false,
        "kind of the value - it decides the editor of the value");

    // MindForger generated classes
    const vector<pair<const char*,const char*>> systemClasses{
        {CAVE_CLASS_NOTEBOOK, "every Notebook"},
        {CAVE_CLASS_NOTE, "every Note"},
        {CAVE_CLASS_SHORTCUT_NOTE, "Shortcut Note (X >>>): X is described elsewhere"},
        {CAVE_CLASS_ONTOLOGY, "the Ontology Notebook"},
        {CLASS_VERB, "definition of a relationship type in the Ontology"},
        {CLASS_ATTRIBUTE, "definition of an attribute in the Ontology"},
        {CLASS_CLASS, "definition of a class in the Ontology"},
        {CLASS_TAXONOMY,
         "root of a tree of classes in the Ontology: child Notes are its classes"}};
    for(const auto& c:systemClasses) {
        addSystemClass(c.first, c.second);
    }
}

void SemanticVocabulary::define(const SemanticFrame& frame, const Note* definition)
{
    if(!frame.isDefinition()) {
        return;
    }
    // look and documentation are the same for every kind of term
    SemanticTerm look{};
    look.label = attributeValue(frame, KEY_LABEL);
    look.color = attributeValue(frame, KEY_COLOR);
    look.icon = attributeValue(frame, KEY_ICON);
    look.example = attributeValue(frame, KEY_EXAMPLE);
    look.origin = TermOrigin::DEFINED;
    look.definition = definition;
    map<string,string> valueDescriptions{};
    if(definition) {
        SemanticRules::termDocumentation(
            definition->getDescription(), look.description, valueDescriptions);
    }

    for(const TermId& id:definedTerms(frame)) {
        if(id.name.empty() || isDefined(id)) {
            continue;
        }
        if(id.kind == TermKind::VERB) {
            defineVerb(id.name, frame, look);
        } else if(id.kind == TermKind::ATTRIBUTE) {
            AttributeTerm& a = attributes[id.name];
            applyLook(a, id.name, look);
            a.datatype = attributeValue(frame, KEY_DATATYPE);
            if(a.datatype.empty()) a.datatype = DATATYPE_TEXT;
            a.unit = attributeValue(frame, KEY_UNIT);
            a.values = splitList(attributeValue(frame, KEY_VALUES));
            a.valueDescriptions = valueDescriptions;
            a.multiple = attributeValue(frame, KEY_MULTIPLE) != "false";
        } else {
            ClassTerm& c = classes[id.name];
            applyLook(c, id.name, look);
            c.extends = CaveId::className(attributeValue(frame, KEY_EXTENDS));
            c.nerPrompt = attributeValue(frame, KEY_NER_PROMPT);
            c.nerScope = attributeValue(frame, KEY_NER_SCOPE);
            c.taxonomy = isA(frame, CLASS_TAXONOMY);
        }
    }
}

vector<TermId> SemanticVocabulary::definedTerms(const SemanticFrame& frame)
{
    vector<TermId> terms{};
    if(isA(frame, CLASS_VERB)) {
        terms.push_back(
            {TermKind::VERB, CaveId::normalizeVerb(attributeValue(frame, KEY_VERB))});
    }
    if(isA(frame, CLASS_ATTRIBUTE)) {
        terms.push_back(
            {TermKind::ATTRIBUTE,
             CaveId::normalizeKey(attributeValue(frame, KEY_KEY))});
    }
    if(isA(frame, CLASS_CLASS)) {
        terms.push_back(
            {TermKind::CLASS, CaveId::className(attributeValue(frame, KEY_CLASS))});
    }
    return terms;
}

bool SemanticVocabulary::isDefined(const TermId& id) const
{
    const SemanticTerm* term = getTerm(id);
    // the reverse side is defined w/ its verb, but it may have its own definition
    return term && term->origin == TermOrigin::DEFINED
        && (id.kind != TermKind::VERB || getVerb(id.name)->reverseOf.empty());
}

vector<CaveClaim> SemanticVocabulary::toDefinition(const TermId& id) const
{
    vector<CaveClaim> claims{};
    auto is = [&claims](const char* clazz) {
        claims.push_back(CaveClaim::relationship(CAVE_VERB_IS, clazz));
    };
    auto has = [&claims](const char* key, const string& value) {
        if(!value.empty()) claims.push_back(CaveClaim::attribute(key, value));
    };
    if(id.kind == TermKind::VERB) {
        const VerbTerm* known = getVerb(id.name);
        VerbTerm v = known ? *known : VerbTerm{};
        const VerbTerm* reverse = getVerb(v.reverse);
        is(CLASS_VERB);
        has(KEY_VERB, id.name);
        has(KEY_COLOR, v.color.empty() ? defaultColor(id.name) : v.color);
        if(v.isSymmetric()) {
            has(KEY_SYMMETRIC, "true");
        } else {
            has(KEY_REVERSE, v.reverse);
            has(KEY_REVERSE_LABEL, reverse ? reverse->label : string{});
        }
        has(KEY_SUBJECT_CLASS, v.subjectClass);
        has(KEY_OBJECT_CLASS, v.objectClass);
        has(KEY_TRANSITIVE, v.transitive ? "true" : "");
    } else if(id.kind == TermKind::ATTRIBUTE) {
        const AttributeTerm* known = getAttribute(id.name);
        AttributeTerm a = known ? *known : AttributeTerm{};
        string values{};
        for(const string& v:a.values) values += (values.empty() ? "" : ", ") + v;
        is(CLASS_ATTRIBUTE);
        has(KEY_KEY, id.name);
        has(KEY_DATATYPE, a.datatype.empty() ? DATATYPE_TEXT : a.datatype);
        has(KEY_UNIT, a.unit);
        has(KEY_VALUES, values);
        has(KEY_MULTIPLE, a.multiple ? "" : "false");
    } else {
        is(CLASS_CLASS);
        has(KEY_CLASS, id.name);
    }
    return claims;
}

void SemanticVocabulary::defineVerb(
    const string& name, const SemanticFrame& frame, const SemanticTerm& look)
{
    VerbTerm& v = verbs[name];
    // (re)defined builtin verb keeps its reverse unless the definition says otherwise
    string reverse = attributeValue(frame, KEY_SYMMETRIC) == "true"
        ? name
        : CaveId::normalizeVerb(attributeValue(frame, KEY_REVERSE));
    if(reverse.empty()) reverse = v.reverse;
    applyLook(v, name, look);
    v.reverseOf.clear();
    if(v.color.empty()) v.color = defaultColor(name);
    v.reverse = reverse;
    v.subjectClass = CaveId::className(attributeValue(frame, KEY_SUBJECT_CLASS));
    v.objectClass = CaveId::className(attributeValue(frame, KEY_OBJECT_CLASS));
    v.transitive = attributeValue(frame, KEY_TRANSITIVE) == "true";
    if(!reverse.empty() && reverse != name) {
        VerbTerm& r = verbs[reverse];
        r.name = reverse;
        r.reverse = name;
        r.reverseOf = name;
        r.label = attributeValue(frame, KEY_REVERSE_LABEL);
        r.color = v.color;
        r.icon = v.icon;
        r.description = v.description.empty()
            ? string{}
            : "reverse of " + name + " - " + v.description;
        r.subjectClass = v.objectClass;
        r.objectClass = v.subjectClass;
        r.transitive = v.transitive;
        r.origin = TermOrigin::DEFINED;
        r.definition = look.definition;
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
        a.name = key;
        a.datatype = DATATYPE_TEXT;
    }
}

void SemanticVocabulary::useClass(const string& clazz)
{
    string name = CaveId::className(clazz);
    if(!name.empty() && classes.find(name) == classes.end()) {
        classes[name].name = name;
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
    auto i = classes.find(CaveId::className(name));
    return i == classes.end() ? nullptr : &i->second;
}

const SemanticTerm* SemanticVocabulary::getTerm(const string& name) const
{
    if(const VerbTerm* v = getVerb(name)) return v;
    if(const AttributeTerm* a = getAttribute(name)) return a;
    return getClass(name);
}

const SemanticTerm* SemanticVocabulary::getTerm(const TermId& id) const
{
    if(id.kind == TermKind::VERB) return getVerb(id.name);
    if(id.kind == TermKind::ATTRIBUTE) return getAttribute(id.name);
    return getClass(id.name);
}

string SemanticVocabulary::getReverse(const string& verb) const
{
    const VerbTerm* v = getVerb(verb);
    return v ? v->reverse : string{};
}

bool SemanticVocabulary::isPerNotebookByDefault(const string& clazz)
{
    return clazz == "action" || clazz == "task";
}

bool SemanticVocabulary::isPerNotebook(const string& clazz) const
{
    const ClassTerm* c = getClass(clazz);
    return c && !c->nerScope.empty() ? c->nerScope == NER_SCOPE_NOTEBOOK
                                     : isPerNotebookByDefault(CaveId::className(clazz));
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
