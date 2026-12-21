/*
 semantics.cpp     MindForger thinking notebook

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
#include "semantics.h"

#include <algorithm>

#include "cave_id.h"
#include "../../gear/datetime_utils.h"

namespace m8r {

using namespace std;

namespace {

string basenameWithoutExtension(const string& path)
{
    size_t slash = path.find_last_of("/\\");
    string name = slash == string::npos ? path : path.substr(slash+1);
    size_t dot = name.find_last_of('.');
    return dot == string::npos || dot == 0 ? name : name.substr(0, dot);
}

string directoryOf(const string& path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == string::npos ? string{} : path.substr(0, slash);
}

/**
 * @brief Resolve . and .. segments of a / delimited path.
 */
string normalizePath(const string& path)
{
    vector<string> segments{};
    string segment{};
    for(char c:path + "/") {
        if(c == '/' || c == '\\') {
            if(segment == "..") {
                if(!segments.empty()) segments.pop_back();
            } else if(!segment.empty() && segment != ".") {
                segments.push_back(segment);
            }
            segment.clear();
        } else {
            segment += c;
        }
    }
    string result = !path.empty() && path[0]=='/' ? "/" : "";
    for(size_t i=0; i<segments.size(); i++) {
        if(i) result += "/";
        result += segments[i];
    }
    return result;
}

string percent(int value) { return to_string(value) + "%"; }

/**
 * @brief Structural neighbours of N in O w/ depth based tree.
 */
struct NoteNeighbours
{
    Note* parent{nullptr};
    Note* previous{nullptr};
    Note* next{nullptr};
    vector<Note*> children;

    NoteNeighbours(const vector<Note*>& notes, const Note* note) {
        auto it = find(notes.begin(), notes.end(), note);
        if(it == notes.end()) return;
        size_t i = it - notes.begin();
        u_int16_t depth = note->getDepth();
        for(size_t j=i; j-- > 0;) {
            if(notes[j]->getDepth() < depth) { parent = notes[j]; break; }
            if(notes[j]->getDepth() == depth && !previous) previous = notes[j];
        }
        for(size_t j=i+1; j<notes.size() && notes[j]->getDepth() >= depth; j++) {
            if(notes[j]->getDepth() == depth) { next = notes[j]; break; }
            if(notes[j]->getDepth() == depth+1) children.push_back(notes[j]);
        }
    }
};

} // anonymous namespace

Semantics::Semantics(Ontology& ontology, const vector<Outline*>& outlines)
    : ontology(ontology),
      outlines(outlines),
      ontologyKey{},
      pendingOntology{nullptr},
      vocabulary{},
      dirty{true},
      factsLevel{FactsLevel::NONE}
{
}

const SemanticVocabulary& Semantics::getVocabulary()
{
    refresh();
    return vocabulary;
}

void Semantics::refresh()
{
    if(!dirty) {
        return;
    }
    dirty = false;
    factsLevel = FactsLevel::NONE;

    targets.clear();
    ids.clear();
    outlinesByKey.clear();
    incoming.clear();
    foreignSubjects.clear();
    links.clear();
    vocabulary.reset();

    auto reg = [this](const string& id, const SemanticTarget& t) {
        targets[id] = t;
        ids[t.identity()] = id;
    };

    // assigned (persisted) identities first, provisional ones must not steal them
    for(Outline* o:outlines) {
        outlinesByKey[o->getKey()] = o;
        if(!o->getSemantics().subject.empty()) reg(o->getSemantics().subject, SemanticTarget::of(o));
        for(Note* n:o->getNotes()) {
            if(!n->getSemantics().subject.empty()) reg(n->getSemantics().subject, SemanticTarget::of(n));
        }
    }
    for(Outline* o:outlines) {
        if(o->getSemantics().subject.empty()) {
            SemanticTarget t = SemanticTarget::of(o);
            string id = CaveId::slug(basenameWithoutExtension(o->getKey()));
            if(targets.count(id)) id += CaveId::COLLISION_SEPARATOR + CaveId::crockfordHash(o->getKey());
            reg(id, t);
        }
    }
    for(Outline* o:outlines) {
        for(Note* n:o->getNotes()) {
            if(n->getSemantics().subject.empty()) {
                string id = ids[o] + "/" + CaveId::slug(n->getName());
                if(targets.count(id)) {
                    id += CaveId::COLLISION_SEPARATOR
                        + (n->getId().empty() ? CaveId::crockfordHash(n->getKey()) : n->getId());
                }
                for(int i=2; targets.count(id); i++) id += to_string(i);
                reg(id, SemanticTarget::of(n));
            }
        }
    }

    // vocabulary: definitions first, then terms used in claims
    for(Outline* o:outlines) {
        vocabulary.define(o->getSemantics(), nullptr);
        for(Note* n:o->getNotes()) vocabulary.define(n->getSemantics(), n);
        for(const SemanticFrame& f:o->getForeignSemantics()) {
            vocabulary.define(f, nullptr);
            if(!f.subject.empty() && !targets.count(f.subject)) foreignSubjects.push_back(f.subject);
        }
    }
    auto use = [this](const SemanticFrame& f) {
        for(const CaveClaim& c:f.claims) {
            if(c.isAttribute()) {
                vocabulary.useAttribute(c.key);
            } else {
                vocabulary.useVerb(c.verb);
                if(c.verb == CAVE_VERB_IS && !targets.count(c.value)) vocabulary.useClass(c.value);
            }
        }
    };
    for(Outline* o:outlines) {
        use(o->getSemantics());
        for(Note* n:o->getNotes()) use(n->getSemantics());
        for(const SemanticFrame& f:o->getForeignSemantics()) use(f);
    }

    // incoming relationships
    auto addIncoming = [this](const SemanticTarget& source) {
        for(const CaveClaim& c:source.getFrame().claims) {
            if(!c.isAttribute() && targets.count(c.value)) {
                SemanticRow row{};
                row.claim = c;
                string reverse = vocabulary.getReverse(c.verb);
                row.claim.verb = reverse.empty() ? INCOMING_PREFIX + c.verb : reverse;
                row.claim.value = ids[source.identity()];
                row.target = source;
                incoming[c.value].push_back(row);
            }
        }
    };
    // links (O/N descriptions) and backlinks
    auto addLinks = [this](const SemanticTarget& source, const vector<string*>& description) {
        vector<SemanticTarget>& targetsOfSource = links[source.identity()];
        targetsOfSource = linkTargets(description, source.outline);
        for(const SemanticTarget& t:targetsOfSource) {
            if(t != source) {
                SemanticRow row{CaveClaim::relationship(VERB_LINKED_FROM, ids[source.identity()]), source};
                incoming[ids[t.identity()]].push_back(row);
            }
        }
    };
    for(Outline* o:outlines) {
        addIncoming(SemanticTarget::of(o));
        addLinks(SemanticTarget::of(o), o->getDescription());
        for(Note* n:o->getNotes()) {
            addIncoming(SemanticTarget::of(n));
            addLinks(SemanticTarget::of(n), n->getDescription());
        }
    }
}

string Semantics::getId(const SemanticTarget& target)
{
    if(!target.isValid()) {
        return string{};
    }
    if(!target.getFrame().subject.empty()) {
        return target.getFrame().subject;
    }
    refresh();
    auto i = ids.find(target.identity());
    if(i != ids.end()) {
        return i->second;
    }

    // not (yet) in memory e.g. new O
    if(target.isNote()) {
        return getId(SemanticTarget::of(target.outline)) + "/" + CaveId::slug(target.note->getName());
    }
    string id = CaveId::slug(basenameWithoutExtension(target.outline->getKey()));
    return targets.count(id) ? id + CaveId::COLLISION_SEPARATOR + CaveId::crockfordHash(target.outline->getKey()) : id;
}

SemanticTarget Semantics::resolve(const string& id)
{
    refresh();
    auto i = targets.find(id);
    return i == targets.end() ? SemanticTarget{} : i->second;
}

bool Semantics::isDangling(const string& id)
{
    size_t slash = id.find('/');
    return slash != string::npos && !resolve(id).isValid() && resolve(id.substr(0, slash)).isValid();
}

vector<SemanticRow> Semantics::getCustomRows(const SemanticTarget& target, bool attributes)
{
    vector<SemanticRow> rows{};
    if(target.isValid()) {
        for(const CaveClaim& c:target.getFrame().claims) {
            if(c.isAttribute() == attributes) {
                SemanticRow row{};
                row.claim = c;
                if(!attributes) row.target = resolve(c.value);
                rows.push_back(row);
            }
        }
    }
    return rows;
}

vector<SemanticRow> Semantics::getSystemRows(const SemanticTarget& target, bool attributes)
{
    vector<SemanticRow> rows = systemRows(target, attributes);
    if(attributes) {
        for(const SemanticExpectation& e:getMissing(target)) {
            rows.push_back(SemanticRow{CaveClaim::attribute(KEY_MISSING, e.term), SemanticTarget{}});
        }
    }
    return rows;
}

vector<SemanticRow> Semantics::systemRows(const SemanticTarget& target, bool attributes)
{
    vector<SemanticRow> rows{};
    if(!target.isValid()) {
        return rows;
    }
    refresh();

    auto attr = [&rows](const string& key, const string& value) {
        rows.push_back(SemanticRow{CaveClaim::attribute(key, value), SemanticTarget{}});
    };
    auto rel = [this, &rows](const string& verb, const SemanticTarget& object) {
        rows.push_back(SemanticRow{CaveClaim::relationship(verb, getId(object)), object});
    };
    auto relTo = [&rows](const string& verb, const string& object) {
        rows.push_back(SemanticRow{CaveClaim::relationship(verb, object), SemanticTarget{}});
    };
    auto tags = [&attr](const vector<const Tag*>* ts) {
        if(ts) for(const Tag* t:*ts) attr("tag", t->getName());
    };

    if(target.isNote()) {
        Note* n = target.note;
        if(attributes) {
            attr("mf/created", datetimeToString(n->getCreated()));
            attr("mf/modified", datetimeToString(n->getModified()));
            attr("mf/read", datetimeToString(n->getRead()));
            attr("mf/reads", to_string(n->getReads()));
            attr("mf/revision", to_string(n->getRevision()));
            if(n->getProgress()) attr("mf/progress", percent(n->getProgress()));
            if(n->getDeadline()) attr("mf/deadline", datetimeToString(n->getDeadline()));
            attr("mf/description-length", to_string(n->getDescriptionSize()));
            tags(n->getTags());
        } else {
            relTo(CAVE_VERB_IS, CAVE_CLASS_NOTE);
            if(n->getType()) relTo(CAVE_VERB_IS, string{SemanticVocabulary::SYSTEM_TYPE_PREFIX} + CaveId::slug(n->getType()->getName()));
            rel("IN", SemanticTarget::of(target.outline));
            NoteNeighbours nn{target.outline->getNotes(), n};
            if(nn.parent) rel("CHILD-OF", SemanticTarget::of(nn.parent));
            for(Note* c:nn.children) rel("PARENT-OF", SemanticTarget::of(c));
            if(nn.previous) rel("PREVIOUS", SemanticTarget::of(nn.previous));
            if(nn.next) rel("NEXT", SemanticTarget::of(nn.next));
            for(const SemanticTarget& t:links[n]) rel(VERB_LINKS_TO, t);
        }
    } else {
        Outline* o = target.outline;
        if(attributes) {
            attr("mf/created", datetimeToString(o->getCreated()));
            attr("mf/modified", datetimeToString(o->getModified()));
            attr("mf/read", datetimeToString(o->getRead()));
            attr("mf/reads", to_string(o->getReads()));
            attr("mf/revision", to_string(o->getRevision()));
            attr("mf/importance", to_string(o->getImportance()));
            attr("mf/urgency", to_string(o->getUrgency()));
            if(o->getProgress()) attr("mf/progress", percent(o->getProgress()));
            attr("mf/path", o->getKey());
            attr("mf/description-length", to_string(o->getDescriptionAsString().size()));
            tags(o->getTags());
        } else {
            relTo(CAVE_VERB_IS, CAVE_CLASS_NOTEBOOK);
            if(o->getType()) relTo(CAVE_VERB_IS, string{SemanticVocabulary::SYSTEM_TYPE_PREFIX} + CaveId::slug(o->getType()->getName()));
            for(Note* n:o->getNotes()) {
                if(n->getDepth() == 0) rel("HAS-NOTE", SemanticTarget::of(n));
            }
            for(const SemanticTarget& t:links[o]) rel(VERB_LINKS_TO, t);
        }
    }
    return rows;
}

vector<SemanticRow> Semantics::getIncomingRows(const SemanticTarget& target)
{
    refresh();
    auto i = incoming.find(getId(target));
    vector<SemanticRow> rows = i == incoming.end() ? vector<SemanticRow>{} : i->second;
    // class definition: instances of the class and its sub classes (x IS class)
    string clazz = definedClass(target.getFrame());
    if(!clazz.empty()) {
        for(const string& c:getSubClasses(clazz)) {
            for(size_t f:factsByObject[c]) {
                SemanticTarget instance = resolve(facts[f].subject);
                if(facts[f].verb == CAVE_VERB_IS && instance.isValid()) {
                    rows.push_back(SemanticRow{CaveClaim::relationship(VERB_HAS_INSTANCE, facts[f].subject), instance});
                }
            }
        }
    }
    return rows;
}

vector<SemanticEntity> Semantics::getEntities()
{
    refresh();
    vector<SemanticEntity> entities{};
    for(const auto& t:targets) {
        entities.push_back(SemanticEntity{t.first, t.second.getName(), t.second});
    }
    for(const string& s:foreignSubjects) {
        entities.push_back(SemanticEntity{s, s, SemanticTarget{}});
    }
    for(const auto& c:vocabulary.getClasses()) {
        if(!SemanticVocabulary::isSystemName(c.first) && !targets.count(c.first)) {
            entities.push_back(SemanticEntity{c.first, c.first, SemanticTarget{}});
        }
    }
    return entities;
}

vector<SemanticTarget> Semantics::linkTargets(const vector<string*>& description, Outline* outline)
{
    vector<SemanticTarget> result{};
    string directory = directoryOf(outline->getKey());
    for(const string* line:description) {
        size_t pos{0}, p;
        while((p = line->find("](", pos)) != string::npos) {
            size_t e = line->find(')', p+2);
            if(e == string::npos) break;
            pos = e;
            string url = line->substr(p+2, e-p-2);
            url = url.substr(0, url.find(' '));
            if(url.empty() || url.find("://") != string::npos || url.compare(0, 7, "mailto:") == 0) {
                continue;
            }
            size_t hash = url.find('#');
            string path = url.substr(0, hash);
            string anchor = hash == string::npos ? string{} : url.substr(hash+1);

            Outline* o = outline;
            if(!path.empty()) {
                auto i = outlinesByKey.find(normalizePath(path[0]=='/' ? path : directory + "/" + path));
                if(i == outlinesByKey.end()) continue;
                o = i->second;
            }
            Note* n = anchor.empty() ? nullptr : o->getNoteByMangledName(anchor);
            SemanticTarget t = n ? SemanticTarget::of(n) : SemanticTarget::of(o);
            if(find(result.begin(), result.end(), t) == result.end()) {
                result.push_back(t);
            }
        }
    }
    return result;
}

string Semantics::uniqueNoteId(const Outline* outline) const
{
    string id;
    do {
        id = CaveId::crockfordRandom();
    } while(outline->getNoteById(id));
    return id;
}

bool Semantics::ensureIdentity(const SemanticTarget& target)
{
    if(!target.isValid()) {
        return false;
    }
    bool changed{false};
    if(target.isNote()) {
        changed = ensureIdentity(SemanticTarget::of(target.outline));
        if(target.note->getId().empty()) {
            target.note->setId(uniqueNoteId(target.outline));
            changed = true;
        }
    }
    SemanticFrame& frame = target.getFrame();
    if(frame.subject.empty()) {
        string id = getId(target);
        auto taken = targets.find(id);
        if(taken != targets.end() && taken->second != target) {
            id += CaveId::COLLISION_SEPARATOR + (target.isNote() ? target.note->getId() : CaveId::crockfordHash(target.outline->getKey()));
        }
        frame.subject = id;
        targets[id] = target;
        ids[target.identity()] = id;
        changed = true;
    }
    return changed;
}

void Semantics::assignIdentities(Outline* outline)
{
    invalidate();
    refresh();

    // N ids must be unique within O (Ns might come from another O on refactoring)
    set<string> noteIds{};
    for(Note* n:outline->getNotes()) {
        if(!n->getId().empty() && !noteIds.insert(n->getId()).second) {
            n->setId(uniqueNoteId(outline));
            noteIds.insert(n->getId());
        }
    }

    bool needed = outline->getSemantics().hasContent() || !outline->getSemantics().subject.empty();
    for(const SemanticFrame& f:outline->getForeignSemantics()) {
        needed |= !f.subject.empty();
    }
    for(Note* n:outline->getNotes()) {
        if(n->getSemantics().hasContent() || !n->getSemantics().subject.empty()) {
            ensureIdentity(SemanticTarget::of(n));
            needed = true;
        }
    }
    if(needed) {
        ensureIdentity(SemanticTarget::of(outline));
    }
    invalidate();
}

set<Outline*> Semantics::commit(const SemanticTarget& owner, const vector<CaveClaim>& claims)
{
    set<Outline*> changed{};
    if(!owner.isValid()) {
        return changed;
    }
    invalidate();
    refresh();

    vector<CaveClaim> normalized{};
    for(CaveClaim c:claims) {
        if(c.isAttribute()) {
            c.key = CaveId::normalizeKey(c.key);
            if(c.key.empty() || SemanticVocabulary::isSystemName(c.key)) continue;
        } else {
            c.verb = CaveId::normalizeVerb(c.verb);
            c.value = CaveId::normalizeEntity(c.value);
            if(c.verb.empty() || c.value.empty()) continue;
            SemanticTarget object = resolve(c.value);
            if(object.isValid()) {
                // object must be addressable by a stable ID
                if(ensureIdentity(object)) changed.insert(object.outline);
                c.value = object.getFrame().subject;
            }
        }
        normalized.push_back(c);
    }
    owner.getFrame().claims = normalized;
    if(!normalized.empty()) {
        ensureIdentity(owner);
    }

    // open world: define unknown terms in the Ontology
    if(!ontologyKey.empty()) {
        auto define = [&](const string& section, const string& name, const vector<CaveClaim>& definition) {
            Outline* o = findOrCreateOntology();
            Note* n = defineTerm(o, section, name, definition);
            vocabulary.define(n->getSemantics(), n);
            changed.insert(o);
        };
        for(const CaveClaim& c:normalized) {
            if(c.isAttribute()) {
                if(!vocabulary.isKnownAttribute(c.key)) {
                    define(SECTION_ATTRIBUTES, c.key, {
                        CaveClaim::relationship(CAVE_VERB_IS, SemanticVocabulary::CLASS_ATTRIBUTE),
                        CaveClaim::attribute(SemanticVocabulary::KEY_KEY, c.key),
                        CaveClaim::attribute(SemanticVocabulary::KEY_DATATYPE, SemanticVocabulary::DATATYPE_TEXT)});
                }
            } else {
                if(!vocabulary.isKnownVerb(c.verb)) {
                    define(SECTION_VERBS, c.verb, {
                        CaveClaim::relationship(CAVE_VERB_IS, SemanticVocabulary::CLASS_VERB),
                        CaveClaim::attribute(SemanticVocabulary::KEY_VERB, c.verb),
                        CaveClaim::attribute(SemanticVocabulary::KEY_COLOR, SemanticVocabulary::defaultColor(c.verb))});
                }
                if(c.verb == CAVE_VERB_IS
                   && !resolve(c.value).isValid()
                   && !SemanticVocabulary::isSystemName(c.value)
                   && !vocabulary.isKnownClass(c.value))
                {
                    define(SECTION_CLASSES, c.value, {
                        CaveClaim::relationship(CAVE_VERB_IS, SemanticVocabulary::CLASS_CLASS),
                        CaveClaim::attribute(SemanticVocabulary::KEY_CLASS, c.value)});
                }
            }
        }
    }

    changed.erase(owner.outline);
    invalidate();
    return changed;
}

Note* Semantics::newNote(Outline* o, const string& name, u_int16_t depth) const
{
    Note* n = new Note{ontology.getDefaultNoteType(), o};
    n->setName(name);
    n->setDepth(depth);
    n->completeProperties(datetimeNow());
    return n;
}

Outline* Semantics::findOrCreateOntology()
{
    for(Outline* o:outlines) {
        if(o->getKey() == ontologyKey) {
            pendingOntology = nullptr;
            return o;
        }
    }
    if(pendingOntology && pendingOntology->getKey() == ontologyKey) {
        return pendingOntology;
    }

    Outline* o = new Outline{ontology.getDefaultOutlineType()};
    o->setKey(ontologyKey);
    o->setName(ONTOLOGY_NAME);
    o->completeProperties(datetimeNow());
    o->addDescriptionLine(new string{
        "Definitions of verbs, classes and attributes used by the MindForger semantic layer."
        " Edit a definition to change its color, reverse verb, datatype, ..."});
    o->addTag(ontology.findOrCreateTag("system"));
    for(const char* section:{SECTION_VERBS, SECTION_CLASSES, SECTION_ATTRIBUTES}) {
        o->addNote(newNote(o, section, 0), static_cast<int>(o->getNotesCount()));
    }
    pendingOntology = o;
    return o;
}

Note* Semantics::defineTerm(Outline* o, const string& section, const string& name, const vector<CaveClaim>& claims)
{
    const vector<Note*>& notes = o->getNotes();
    size_t pos{0};
    while(pos < notes.size() && !(notes[pos]->getDepth() == 0 && notes[pos]->getName() == section)) pos++;
    if(pos == notes.size()) {
        o->addNote(newNote(o, section, 0), static_cast<int>(notes.size()));
    }
    // insert at the end of the section subtree
    pos++;
    while(pos < notes.size() && notes[pos]->getDepth() > 0) pos++;

    Note* n = newNote(o, name, 1);
    n->addDescriptionLine(new string{"Defined automatically by the MindForger semantic layer."});
    n->getSemantics().claims = claims;
    o->addNote(n, static_cast<int>(pos));
    return n;
}

/*
 * Fact base, class taxonomy and expectations (class templates)
 */

bool SemanticExpectation::isAttribute() const
{
    return !CaveId::isVerb(term);
}

void Semantics::addFact(const string& subject, const CaveClaim& c)
{
    // negated and retracted claims are not facts
    if(c.negated || c.confidence == 0 || subject.empty()) {
        return;
    }
    factsBySubject[subject].push_back(facts.size());
    if(!c.isAttribute()) factsByObject[c.value].push_back(facts.size());
    facts.push_back(SemanticFact{subject, c.verb, c.key, c.value});
}

string Semantics::definedClass(const SemanticFrame& frame)
{
    string clazz{};
    bool isClassDefinition{false};
    for(const CaveClaim& c:frame.claims) {
        if(c.isAttribute() && c.key == SemanticVocabulary::KEY_CLASS) clazz = c.value;
        isClassDefinition |= c.verb == CAVE_VERB_IS && c.value == SemanticVocabulary::CLASS_CLASS;
    }
    return isClassDefinition ? clazz : string{};
}

void Semantics::addFacts(const string& subject, const SemanticFrame& frame)
{
    for(const CaveClaim& c:frame.claims) {
        addFact(subject, c);
    }
    // class definition N (IS mf/class + class: name) speaks about the class
    string clazz = definedClass(frame);
    if(!clazz.empty()) {
        for(const CaveClaim& c:frame.claims) {
            if(c.verb == VERB_EXPECTS || c.verb == VERB_EXTENDS) {
                addFact(clazz, c);
            } else if(c.isAttribute() && c.key == SemanticVocabulary::KEY_EXTENDS) {
                addFact(clazz, CaveClaim::relationship(VERB_EXTENDS, c.value));
            }
        }
    }
}

void Semantics::refreshFacts(FactsLevel level)
{
    refresh();
    if(factsLevel >= level) {
        return;
    }

    vector<SemanticTarget> things{};
    for(Outline* o:outlines) {
        things.push_back(SemanticTarget::of(o));
        for(Note* n:o->getNotes()) things.push_back(SemanticTarget::of(n));
    }

    if(factsLevel < FactsLevel::CUSTOM) {
        // cheap: claims written by the user - enough for the taxonomy and templates
        facts.clear();
        factsBySubject.clear();
        factsByObject.clear();
        for(Outline* o:outlines) {
            for(const SemanticFrame& f:o->getForeignSemantics()) addFacts(f.subject, f);
        }
        for(const SemanticTarget& t:things) {
            if(t.getFrame().hasContent()) addFacts(getId(t), t.getFrame());
        }
        factsLevel = FactsLevel::CUSTOM;
    }

    if(level == FactsLevel::ALL) {
        // expensive: system claims of all O/Ns - needed by queries only
        for(const SemanticTarget& t:things) {
            string id = getId(t);
            for(bool attributes:{true, false}) {
                for(const SemanticRow& r:systemRows(t, attributes)) addFact(id, r.claim);
            }
            // missing expectations are facts too > health check is a query (?x HAS mf/missing: ?what)
            if(t.getFrame().hasContent()) {
                for(const SemanticExpectation& e:getMissing(t)) {
                    addFact(id, CaveClaim::attribute(KEY_MISSING, e.term));
                }
            }
        }
        factsLevel = FactsLevel::ALL;
    }
}

const vector<SemanticFact>& Semantics::getFacts()
{
    refreshFacts(FactsLevel::ALL);
    return facts;
}

vector<string> Semantics::getClassClosure(const string& clazz)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<string> closure{clazz};
    for(size_t i=0; i<closure.size(); i++) {
        auto subject = factsBySubject.find(closure[i]);
        if(subject == factsBySubject.end()) continue;
        for(size_t f:subject->second) {
            if(facts[f].verb == VERB_EXTENDS
               && find(closure.begin(), closure.end(), facts[f].value) == closure.end())
            {
                closure.push_back(facts[f].value);
            }
        }
    }
    return closure;
}

set<string> Semantics::getSubClasses(const string& clazz)
{
    refreshFacts(FactsLevel::CUSTOM);
    set<string> closure{clazz};
    bool grown{true};
    while(grown) {
        grown = false;
        for(const SemanticFact& f:facts) {
            if(f.verb == VERB_EXTENDS && closure.count(f.value) && closure.insert(f.subject).second) {
                grown = true;
            }
        }
    }
    return closure;
}

vector<SemanticExpectation> Semantics::expectationsOf(const vector<string>& classes)
{
    vector<SemanticExpectation> result{};
    set<string> terms{};
    for(const string& c:classes) {
        for(const string& clazz:getClassClosure(c)) {
            for(size_t f:factsBySubject[clazz]) {
                if(facts[f].verb == VERB_EXPECTS && terms.insert(facts[f].value).second) {
                    result.push_back(SemanticExpectation{clazz, facts[f].value});
                }
            }
        }
    }
    return result;
}

bool Semantics::isSatisfied(const SemanticTarget& target, const SemanticExpectation& e)
{
    auto matches = [&e](const CaveClaim& c) {
        return e.isAttribute() ? c.isAttribute() && c.key == e.term : c.verb == e.term;
    };
    for(const CaveClaim& c:target.getFrame().claims) {
        if(!c.negated && matches(c)) return true;
    }
    // e.g. EXPECTS tag is satisfied by MindForger tags
    for(const SemanticRow& r:systemRows(target, e.isAttribute())) {
        if(matches(r.claim)) return true;
    }
    // relationship expectation is satisfied by the reverse claim of the object too
    string reverse = e.isAttribute() ? string{} : vocabulary.getReverse(e.term);
    if(!reverse.empty()) {
        for(size_t f:factsByObject[getId(target)]) {
            if(facts[f].verb == reverse) return true;
        }
    }
    return false;
}

vector<SemanticExpectation> Semantics::getExpectations(const vector<CaveClaim>& claims)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<string> classes{};
    for(const CaveClaim& c:claims) {
        if(c.verb == CAVE_VERB_IS && !c.negated && !c.value.empty()) classes.push_back(c.value);
    }
    return expectationsOf(classes);
}

vector<SemanticExpectation> Semantics::getMissing(const SemanticTarget& target)
{
    vector<SemanticExpectation> missing{};
    if(target.isValid()) {
        for(const SemanticExpectation& e:getExpectations(target.getFrame().claims)) {
            if(!isSatisfied(target, e)) missing.push_back(e);
        }
    }
    return missing;
}

Outline* Semantics::addExpectations(const string& clazz, const vector<string>& terms)
{
    if(!canDefine() || clazz.empty() || terms.empty()) {
        return nullptr;
    }
    refresh();
    // existing definition of the class (anywhere) or a new one in the Ontology
    Note* definition{nullptr};
    const ClassTerm* c = vocabulary.getClass(clazz);
    for(Outline* x:outlines) {
        for(Note* n:x->getNotes()) {
            if(c && c->definition == n) definition = n;
        }
    }
    Outline* o = definition ? definition->getOutline() : findOrCreateOntology();
    if(!definition) {
        definition = defineTerm(o, SECTION_CLASSES, clazz, {
            CaveClaim::relationship(CAVE_VERB_IS, SemanticVocabulary::CLASS_CLASS),
            CaveClaim::attribute(SemanticVocabulary::KEY_CLASS, clazz)});
    }
    vector<CaveClaim>& claims = definition->getSemantics().claims;
    bool changed{false};
    for(const string& term:terms) {
        bool present{false};
        for(const CaveClaim& claim:claims) present |= claim.verb == VERB_EXPECTS && claim.value == term;
        if(!present) {
            claims.push_back(CaveClaim::relationship(VERB_EXPECTS, term));
            changed = true;
        }
    }
    invalidate();
    return changed ? o : nullptr;
}

}
