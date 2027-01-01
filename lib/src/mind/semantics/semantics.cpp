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
#include "semantic_rules.h"
#include "../../gear/datetime_utils.h"
#include "../../gear/file_utils.h"
#include "../../gear/string_utils.h"
#include "../../persistence/filesystem_persistence.h"
#include "../../representations/cave/cave_outline_representation.h"
#include "../../representations/cave/cave_parser.h"
#include "../../representations/cave/cave_writer.h"

namespace m8r {

using namespace std;

namespace {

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

// Markdown link path: Screenshot%20from.png > Screenshot from.png
string percentDecode(const string& s)
{
    string r{};
    for(size_t i=0; i<s.size(); i++) {
        if(s[i] == '%' && i + 2 < s.size()
           && isxdigit(static_cast<unsigned char>(s[i + 1]))
           && isxdigit(static_cast<unsigned char>(s[i + 2])))
        {
            r += static_cast<char>(stoi(s.substr(i+1, 2), nullptr, 16));
            i += 2;
        } else {
            r += s[i];
        }
    }
    return r;
}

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

/**
 * @brief Frames of O: its own, of its Ns and foreign ones.
 */
template<class F>
void eachFrame(Outline* o, F visit)
{
    visit(o->getSemantics(), SemanticTarget::of(o));
    for(Note* n:o->getNotes()) visit(n->getSemantics(), SemanticTarget::of(n));
    for(SemanticFrame& f:o->getForeignSemantics()) visit(f, SemanticTarget::of(o));
}

/**
 * @brief Suggestion which waits for the user or was rejected: its terms are not words
 * of the user, so they do not belong to the Ontology.
 */
bool isMachineProposal(const CaveClaim& c)
{
    return c.isSuggested()
        || (c.negated
            && any_of(c.contexts.begin(), c.contexts.end(), [](const string& context) {
                   return context.compare(0, 4, "src:") == 0;
               }));
}

/**
 * @brief Ids of Ns whose claims wait for the decision of the user.
 */
set<string> detachedNoteIds(const Outline* o)
{
    set<string> result{};
    for(const SemanticFrame& f:o->getForeignSemantics()) {
        for(const CaveClaim& c:f.claims)
            if(f.isDetached() && c.key == CAVE_KEY_ID) result.insert(c.value);
    }
    return result;
}

size_t hashOf(const string& s)
{
    return std::hash<string>{}(s);
}

size_t hashOf(const vector<string*>& text)
{
    size_t hash{text.size()};
    for(const string* line:text) hash = hash*31 + hashOf(*line);
    return hash;
}

// order of the sections in the Ontology O
const vector<const char*> SECTIONS{
    Semantics::SECTION_RELATIONSHIP_TYPES,
    Semantics::SECTION_CLASSES,
    Semantics::SECTION_ATTRIBUTES,
    Semantics::SECTION_TAXONOMIES};

// classes of taxonomy Thought and their descriptions (tooltips, Wingman)
const vector<pair<const char*,const char*>> THOUGHTS{
    {"Goal", "What you want to achieve."},
    {"Action", "A step which is, was or could be taken."},
    {"Task", "A piece of work to be done."},
    {"Question", "Something you want to find out."},
    {"Idea", "A thought worth exploring, it is not proven yet."},
    {"Option", "One of the choices of a decision."},
    {"Solution", "An answer to a problem or question."},
    {"Fact", "Something known to be true."},
    {"Experience", "Something you went through."},
    {"Lesson", "What you have learned from an experience."},
    {"Conclusion", "A judgment made from facts or arguments."},
    {"Result", "The outcome of an action or task."},
    {"Strength", "SWOT: an internal advantage."},
    {"Weakness", "SWOT: an internal disadvantage."},
    {"Opportunity", "SWOT: an external chance to be used."},
    {"Threat", "SWOT: an external risk."}};

struct NerClass
{
    const char* name;
    const char* description;
    const char* prompt;
};

const vector<NerClass> NER_CLASSES{
    {"person", "A human being.",
     "Names of real people: full names, first names, surnames and nicknames. Not "
     "characters of books and films, companies, teams or job titles."},
    {"organization", "A group of people with a name and a purpose.",
     "Names of companies, schools, authorities, clubs, teams and other institutions. "
     "Not their products, brands of things, places or people."},
    {"country", "A sovereign state.",
     "Names of countries, also abbreviations such as USA. Not cities, regions, "
     "continents, languages or nationalities."},
    {"city", "A city, town or village.",
     "Names of cities, towns and villages. Not countries, regions, streets, city "
     "districts or buildings."}};

const char* sectionOf(TermKind kind)
{
    switch(kind) {
    case TermKind::VERB: return Semantics::SECTION_RELATIONSHIP_TYPES;
    case TermKind::CLASS: return Semantics::SECTION_CLASSES;
    default: return Semantics::SECTION_ATTRIBUTES;
    }
}

/**
 * @brief Offset of the top level N, number of Ns if there is no such N.
 */
size_t findSection(const Outline* o, const string& section)
{
    const vector<Note*>& notes = o->getNotes();
    return static_cast<size_t>(
        find_if(
            notes.begin(), notes.end(),
            [&section](const Note* n) {
                return n->getDepth() == 0 && n->getName() == section;
            })
        - notes.begin());
}

} // anonymous namespace

Semantics::Semantics(Ontology& ontology, const vector<Outline*>& outlines)
    : ontology(ontology),
      outlines(outlines),
      memoryPath{},
      deletedOntology{},
      vocabulary{},
      dirty{true},
      referenceFindingsReady{false},
      itemIdsReady{false},
      factsLevel{FactsLevel::NONE},
      customFacts{0},
      usesCounted{false},
      includeSuggested{false}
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
    linkClaims.clear();
    // texts of forgotten O/Ns are not kept
    previousTextLinks.swap(textLinks);
    textLinks.clear();
    anchors.clear();
    anchoredOutlines.clear();
    taxonomyFrames.clear();
    keywordClasses.clear();
    foreignFrames.clear();
    itemsCache.clear();
    itemIds.clear();
    itemIdsReady = false;
    headerCache.clear();
    vocabulary.reset();

    for(Outline* o:outlines) if(o->isOntology()) indexTaxonomies(o);
    // vocabulary: definitions first, then terms used in claims (below). The first
    // definition is used: a class which has its place in a taxonomy is defined there,
    // not by N w/o a parent in the section Classes
    for(Outline* o:outlines) {
        if(!o->isOntology()) continue;
        for(const Note* n:o->getNotes()) {
            auto f = taxonomyFrames.find(n);
            if(f != taxonomyFrames.end()) vocabulary.define(f->second, n);
        }
    }
    forEachFrame([this](const SemanticFrame& f, const SemanticTarget& owner) {
        vocabulary.define(f, owner.note);
    });

    auto reg = [this](const string& id, const SemanticTarget& t) {
        targets[id] = t;
        ids[t.identity()] = id;
    };

    // assigned (persisted) identities first, provisional ones must not steal them
    references.clear();
    sharedIds.clear();
    referenceFindings.clear();
    referenceFindingsReady = false;
    map<string,vector<SemanticTarget>> owners{};
    for(Outline* o:outlines) {
        outlinesByKey[o->getKey()] = o;
        if(!o->getSemantics().subject.empty())
            owners[o->getSemantics().subject].push_back(SemanticTarget::of(o));
        for(Note* n:o->getNotes()) {
            if(!n->getSemantics().subject.empty())
                owners[n->getSemantics().subject].push_back(SemanticTarget::of(n));
        }
        for(const SemanticFrame& f:o->getForeignSemantics()) {
            if(!f.subject.empty()) references[f.subject].insert(o);
        }
        eachFrame(o, [this, o](SemanticFrame& f, const SemanticTarget&) {
            for(CaveClaim& c:f.claims)
                visitReferences(c, [this, o](string& id) { references[id].insert(o); });
        });
    }
    for(const auto& owner:owners) {
        if(owner.second.size() == 1) reg(owner.first, owner.second[0]);
        else sharedIds.insert(owner);
    }
    // shared ID: nobody gets it, every owner has a stable substitute until the user
    // decides
    for(const auto& shared:sharedIds) {
        for(const SemanticTarget& t:shared.second) {
            string path = t.outline->getKey();
            if(path.compare(0, memoryPath.size(), memoryPath) == 0)
                path.erase(0, memoryPath.size());
            string id = shared.first + CaveId::COLLISION_SEPARATOR
                + CaveId::crockfordHash(
                            path + "#" + (t.isNote() ? t.note->getId() : string{}));
            for(int i=2; targets.count(id) || owners.count(id); i++) id += to_string(i);
            reg(id, t);
        }
    }
    for(Outline* o:outlines) {
        if(o->getSemantics().subject.empty())
            reg(provisionalId(o), SemanticTarget::of(o));
    }
    for(Outline* o:outlines) {
        for(Note* n:o->getNotes()) {
            if(n->getSemantics().subject.empty()) {
                string id = ids[o] + "/" + CaveId::slug(n->getName());
                if(isTaken(id, false)) {
                    id += CaveId::COLLISION_SEPARATOR
                        + (n->getId().empty() ? CaveId::crockfordHash(n->getKey())
                                              : n->getId());
                }
                for(int i=2; isTaken(id, false); i++) id += to_string(i);
                reg(id, SemanticTarget::of(n));
            }
        }
    }

    for(Outline* o:outlines) {
        for(const SemanticFrame& f:o->getForeignSemantics()) {
            if(!f.subject.empty() && !targets.count(f.subject))
                foreignSubjects.push_back(f.subject);
        }
    }
    auto use = [this](const SemanticFrame& f) {
        // a class might have a parent or a template, but no instances yet
        if(CaveId::isClassId(f.subject)) vocabulary.useClass(f.subject);
        for(const CaveClaim& c:f.claims) {
            if(isMachineProposal(c)) continue;
            if(c.isAttribute()) {
                vocabulary.useAttribute(c.key);
                // anchor: children-are names a class
                if(c.key == KEY_CHILDREN_ARE
                   || c.key == SemanticVocabulary::KEY_EXTENDS)
                    vocabulary.useClass(c.value);
            } else {
                vocabulary.useVerb(c.verb);
                // the parent of a class (EXTENDS) is a class too
                if(CaveId::isClassObject(c.verb, c.value)) vocabulary.useClass(c.value);
            }
        }
    };
    for(Outline* o:outlines) {
        use(o->getSemantics());
        for(Note* n:o->getNotes()) use(n->getSemantics());
        for(const SemanticFrame& f:o->getForeignSemantics()) use(f);
    }

    // rules: anchors, dictionaries (keywords of class definitions), foreign frames by
    // subject
    auto rules = [this](const SemanticFrame& f, const Outline* o, const Note* n) {
        string clazz = usedClass(f, n);
        for(const CaveClaim& c:f.claims) {
            if(c.negated) continue;
            if(c.key == KEY_CHILDREN_ARE || c.key == KEY_CHILDREN_CLAIM
               || c.verb == VERB_EXCLUDES)
            {
                anchoredOutlines.insert(o);
            } else if(c.key == KEY_KEYWORDS && !clazz.empty()) {
                for(string k:SemanticVocabulary::splitList(c.value)) {
                    k = stringToLower(k);
                    keywordClasses[k] = clazz;
                }
            }
        }
    };
    for(Outline* o:outlines) {
        for(Note* n:o->getNotes()) rules(frameOf(SemanticTarget::of(n)), o, n);
        for(const SemanticFrame& f:o->getForeignSemantics()) {
            rules(f, o, nullptr);
            if(!f.subject.empty()) foreignFrames[f.subject] = &f;
        }
    }

    // incoming relationships
    auto addIncoming = [this](const SemanticTarget& source) {
        const bool anchored = source.isNote() && anchoredOutlines.count(source.outline);
        if(!anchored && source.getFrame().claims.empty()) return;
        vector<CaveClaim> claims = source.getFrame().claims;
        if(anchored)
            for(const CaveClaim& c:getAnchorClaims(source.note)) claims.push_back(c);
        for(const CaveClaim& c:claims) {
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
    auto addLinks = [this](
                        const SemanticTarget& source,
                        const vector<string*>& description) {
        vector<CaveClaim> claims{};
        const vector<SemanticTarget> targetsOfSource =
            scanLinks(source, description, claims);
        // most of O/Ns have no links
        if(!claims.empty()) linkClaims[source.identity()] = claims;
        if(!targetsOfSource.empty()) links[source.identity()] = targetsOfSource;
        for(const SemanticTarget& t:targetsOfSource) {
            if(t != source) {
                SemanticRow row{
                    CaveClaim::relationship(VERB_LINKED_FROM, ids[source.identity()]),
                    source};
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
            // SHORTCUT-TO claim is among incoming relationships already
            if(n->isShortcut() && !shortcutClaim(n)) {
                SemanticTarget t = linkedShortcutTarget(n);
                if(t.isValid()) {
                    incoming[ids[t.identity()]].push_back(
                        SemanticRow{
                            CaveClaim::relationship(VERB_SHORTCUT_FROM, ids[n]),
                            SemanticTarget::of(n)});
                }
            }
        }
    }

    indexedOutlines.clear();
    for(Outline* o:outlines) {
        indexedOutlines[o] = fingerprint(
            o, [this](const void* owner, const vector<string*>&) -> const Links& {
                return textLinks[owner].links;
            });
    }
}

bool Semantics::isTaken(const string& id, bool notebook) const
{
    if(targets.count(id) || sharedIds.count(id) || references.count(id)) {
        return true;
    }
    if(!notebook) {
        return false;
    }
    // person.md must not take person/alice - it would become its (missing) N
    auto child = references.lower_bound(id + "/");
    return CaveId::isReserved(id)
        || (child != references.end()
            && child->first.compare(0, id.size() + 1, id + "/") == 0);
}

string Semantics::provisionalId(const Outline* outline) const
{
    string key = const_cast<Outline*>(outline)->getKey();
    string id = CaveId::slug(basenameWithoutExtension(key));
    if(isTaken(id, true))
        id += CaveId::COLLISION_SEPARATOR + CaveId::crockfordHash(key);
    for(int i=2; isTaken(id, true); i++) id += to_string(i);
    return id;
}

string Semantics::getId(const SemanticTarget& target)
{
    if(!target.isValid()) {
        return string{};
    }
    refresh();
    auto i = ids.find(target.identity());
    if(i != ids.end()) {
        return i->second;
    }
    if(!target.getFrame().subject.empty()) {
        return target.getFrame().subject;
    }
    // not (yet) in memory e.g. new O
    return target.isNote() ? getId(SemanticTarget::of(target.outline)) + "/"
            + CaveId::slug(target.note->getName())
                           : provisionalId(target.outline);
}

SemanticTarget Semantics::resolve(const string& id)
{
    refresh();
    auto i = targets.find(id);
    return i == targets.end() ? SemanticTarget{} : i->second;
}

bool Semantics::isDangling(const string& id)
{
    refresh();
    size_t slash = id.find('/');
    return sharedIds.count(id)
        || (slash != string::npos && !resolve(id).isValid()
            && resolve(id.substr(0, slash)).isValid());
}

string Semantics::getClaimId(const SemanticTarget& target)
{
    const string id = getId(target);
    const string clazz = target.isValid() ? definedClass(frameOf(target)) : string{};
    return clazz.empty() ? id : CaveId::classId(clazz);
}

ThingKind Semantics::getKind(const string& id)
{
    if(CaveId::isClassId(id)) {
        return ThingKind::CLASS;
    }
    SemanticTarget t = resolve(id);
    if(t.isValid()) {
        return t.isNote() ? ThingKind::NOTE : ThingKind::NOTEBOOK;
    }
    if(SemanticVocabulary::isSystemName(id)) {
        return ThingKind::CLASS;
    }
    if(sharedIds.count(id)) {
        return ThingKind::AMBIGUOUS;
    }
    if(!itemIdsReady) {
        for(Outline* o:outlines) {
            for(const SemanticItem& i:getItems(o)) itemIds.insert(i.id);
        }
        itemIdsReady = true;
    }
    if(itemIds.count(id)) {
        return ThingKind::LIST_ITEM;
    }
    return isDangling(id) ? ThingKind::MISSING : ThingKind::FREE_ENTITY;
}

vector<SemanticRow> Semantics::getCustomRows(
    const SemanticTarget& target, bool attributes)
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

vector<SemanticRow> Semantics::getSystemRows(
    const SemanticTarget& target, bool attributes)
{
    vector<SemanticRow> rows = systemRows(target, attributes);
    if(!attributes && target.isNote()) {
        // list items of the N (derived entities) - not in systemRows(), the fact base
        // adds them per O
        for(const SemanticItem& i:getItems(target.outline)) {
            if(i.note == target.note)
                rows.push_back(
                    SemanticRow{
                        CaveClaim::relationship(VERB_MENTIONS, i.id),
                        SemanticTarget{}});
        }
    }
    if(!attributes) {
        for(const SemanticRow& r:superClassRows(target)) rows.push_back(r);
    }
    if(attributes) {
        for(const SemanticExpectation& e:getMissing(target)) {
            rows.push_back(
                SemanticRow{
                    CaveClaim::attribute(KEY_MISSING, e.term), SemanticTarget{}});
        }
    }
    return rows;
}

vector<SemanticRow> Semantics::systemRows(
    const SemanticTarget& target, bool attributes, bool anchors)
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
        rows.push_back(
            SemanticRow{CaveClaim::relationship(verb, getId(object)), object});
    };
    auto relTo = [&rows](const string& verb, const string& object) {
        rows.push_back(
            SemanticRow{CaveClaim::relationship(verb, object), SemanticTarget{}});
    };
    auto tags = [&attr](const vector<const Tag*>* ts) {
        if(ts) for(const Tag* t:*ts) attr("tag", t->getName());
    };

    if(target.isNote()) {
        Note* n = target.note;
        if(attributes) {
            // the name is a fact too: ?x HAS mf/name ~ solar finds things by name in
            // any repository
            attr(CAVE_KEY_NAME, n->getName());
            attr("mf/created", datetimeToString(n->getCreated()));
            attr("mf/modified", datetimeToString(n->getModified()));
            attr("mf/read", datetimeToString(n->getRead()));
            attr("mf/reads", to_string(n->getReads()));
            attr("mf/revision", to_string(n->getRevision()));
            if(n->getProgress()) attr("mf/progress", percent(n->getProgress()));
            if(n->getDeadline())
                attr("mf/deadline", datetimeToString(n->getDeadline()));
            attr("mf/path", n->getKey());
            attr("mf/description-length", to_string(n->getDescriptionSize()));
            tags(n->getTags());
            if(n->isShortcut()) {
                string broken = brokenNoteLink(n);
                if(broken.empty() && !getShortcutTarget(n).isValid())
                    broken = SHORTCUT_WITHOUT_TARGET;
                if(!broken.empty()) attr(KEY_BROKEN_SHORTCUT, broken);
            }
        } else {
            relTo(CAVE_VERB_IS, CAVE_CLASS_NOTE);
            if(n->isShortcut()) relTo(CAVE_VERB_IS, CAVE_CLASS_SHORTCUT_NOTE);
            rel("IN", SemanticTarget::of(target.outline));
            NoteNeighbours nn{target.outline->getNotes(), n};
            if(nn.parent) rel("CHILD-OF", SemanticTarget::of(nn.parent));
            for(Note* c:nn.children) rel("PARENT-OF", SemanticTarget::of(c));
            if(nn.previous) rel("PREVIOUS", SemanticTarget::of(nn.previous));
            if(nn.next) rel("NEXT", SemanticTarget::of(nn.next));
            for(const SemanticTarget& t:links[n]) rel(VERB_LINKS_TO, t);
            if(n->isShortcut() && !shortcutClaim(n)) {
                SemanticTarget t = linkedShortcutTarget(n);
                if(t.isValid()) rel(VERB_SHORTCUT_TO, t);
            }
        }
        // derived by rules: link classifier, header grammar, anchors
        auto l = linkClaims.find(n);
        vector<CaveClaim> derived =
            l == linkClaims.end() ? vector<CaveClaim>{} : l->second;
        for(const CaveClaim& c:headerRows(target)) derived.push_back(c);
        if(anchors) {
            for(const CaveClaim& c:getAnchorClaims(n)) derived.push_back(c);
            const vector<CaveClaim>& own = n->getSemantics().claims;
            for(const CaveClaim& c:frameOf(target).claims) {
                if(find(own.begin(), own.end(), c) == own.end()) derived.push_back(c);
            }
        }
        for(const CaveClaim& c:derived) {
            if(c.isAttribute() == attributes) {
                rows.push_back(
                    SemanticRow{
                        c, c.isAttribute() ? SemanticTarget{} : resolve(c.value)});
            }
        }
    } else {
        Outline* o = target.outline;
        if(attributes) {
            attr(CAVE_KEY_NAME, o->getName());
            attr("mf/created", datetimeToString(o->getCreated()));
            attr("mf/modified", datetimeToString(o->getModified()));
            attr("mf/read", datetimeToString(o->getRead()));
            attr("mf/reads", to_string(o->getReads()));
            attr("mf/revision", to_string(o->getRevision()));
            attr("mf/importance", to_string(o->getImportance()));
            attr("mf/urgency", to_string(o->getUrgency()));
            if(o->getProgress()) attr("mf/progress", percent(o->getProgress()));
            attr("mf/path", o->getKey());
            attr(
                "mf/description-length", to_string(o->getDescriptionAsString().size()));
            tags(o->getTags());
            auto l = linkClaims.find(o);
            if(l != linkClaims.end())
                for(const CaveClaim& c:l->second)
                    rows.push_back(SemanticRow{c, SemanticTarget{}});
        } else {
            relTo(CAVE_VERB_IS, CAVE_CLASS_NOTEBOOK);
            if(o->isOntology()) relTo(CAVE_VERB_IS, CAVE_CLASS_ONTOLOGY);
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
    refreshFacts(FactsLevel::CUSTOM);
    auto i = incoming.find(getId(target));
    vector<SemanticRow> rows = i == incoming.end() ? vector<SemanticRow>{} : i->second;
    // class definition: instances of the class and its sub classes (x IS class)
    string clazz = definedClass(frameOf(target));
    if(!clazz.empty()) {
        set<string> instances{};
        for(const string& c:getSubClasses(clazz)) {
            for(size_t f:factsByObject[c]) {
                if(facts[f].verb != CAVE_VERB_IS) continue;
                SemanticTarget instance = resolve(facts[f].subject);
                // entities (e.g. found by NER) are instances like O/Ns are
                if((instance.isValid()
                    || getKind(facts[f].subject) == ThingKind::FREE_ENTITY)
                   && instances.insert(facts[f].subject).second)
                {
                    rows.push_back(
                        SemanticRow{
                            CaveClaim::relationship(
                                VERB_HAS_INSTANCE, facts[f].subject),
                            instance});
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
        if(!SemanticVocabulary::isSystemName(c.first)) {
            entities.push_back(
                SemanticEntity{CaveId::classId(c.first), c.first, SemanticTarget{}});
        }
    }
    return entities;
}

string Semantics::resolveLinkPath(const string& path, const string& directory) const
{
    return normalizePath(path[0]=='/' ? path : directory + "/" + path);
}

Semantics::Links Semantics::findLinks(const vector<string*>& text)
{
    Links links{};
    for(const string* line:text) {
        for(const string& d:SemanticRules::webDomains(*line))
            links.push_back({true, d});

        size_t pos{0}, p;
        while((p = line->find("](", pos)) != string::npos) {
            size_t e = line->find(')', p+2);
            if(e == string::npos) break;
            pos = e;
            string url = line->substr(p+2, e-p-2);
            url = url.substr(0, url.find(' '));
            if(!url.empty() && url.find("://") == string::npos
               && url.compare(0, 7, "mailto:") != 0)
            {
                links.push_back({false, url});
            }
        }
    }
    return links;
}

const Semantics::TextLinks& Semantics::getTextLinks(
    const void* owner, const vector<string*>& text)
{
    const size_t hash = hashOf(text);
    TextLinks& result = textLinks[owner];
    auto previous = previousTextLinks.find(owner);
    if(previous != previousTextLinks.end() && previous->second.textHash == hash) {
        result = move(previous->second);
        return result;
    }
    result.textHash = hash;
    result.links = findLinks(text);
    return result;
}

size_t Semantics::fingerprint(
    Outline* outline,
    const function<const Links&(const void*, const vector<string*>&)>& linksOf) const
{
    size_t hash = hashOf(outline->getKey());
    auto add = [&hash](size_t h) { hash = hash*31 + h; };
    // things made of the text: items of lists, documentation of terms
    const bool items = isExtracting(outline, EXTRACT_LIST_ITEMS);
    auto addText = [&](const void* owner, const SemanticFrame& frame,
                       const vector<string*>& text) {
        for(const auto& link:linksOf(owner, text))
            add(hashOf(link.second) + link.first);
        if(items || frame.isDefinition()) add(hashOf(text));
    };
    add(outline->isOntology());
    addText(outline, outline->getSemantics(), outline->getDescription());
    for(Note* n:outline->getNotes()) {
        add(std::hash<const Note*>{}(n));
        add(n->getDepth());
        add(hashOf(n->getName()));
        add(hashOf(n->getId()));
        addText(n, frameOf(SemanticTarget::of(n)), n->getDescription());
    }
    eachFrame(outline, [&](const SemanticFrame& f, const SemanticTarget&) {
        add(hashOf(f.subject));
        for(const CaveClaim& c:f.claims) add(hashOf(CaveWriter::toPayload(c)));
    });
    return hash;
}

Note* Semantics::getNoteByAnchor(const Outline* outline, const string& anchor)
{
    auto i = anchors.find(outline);
    if(i == anchors.end()) {
        i = anchors.insert({outline, {}}).first;
        for(Note* n:outline->getNotes()) {
            // the same choice as Outline::getNoteByMangledName(): "X" is preferred to
            // "X >>>"
            Note*& known = i->second[n->getMangledName()];
            if(!known || (known->isShortcut() && !n->isShortcut())) known = n;
        }
    }
    auto n = i->second.find(anchor);
    return n == i->second.end() ? nullptr : n->second;
}

vector<SemanticTarget> Semantics::scanLinks(
    const SemanticTarget& source,
    const vector<string*>& description,
    vector<CaveClaim>& claims)
{
    vector<SemanticTarget> result{};
    const TextLinks& text = getTextLinks(source.identity(), description);
    if(text.links.empty()) {
        return result;
    }
    string directory = directoryOf(source.outline->getKey());
    auto attr = [&claims](const char* key, const string& value) {
        for(const CaveClaim& c:claims) if(c.key == key && c.value == value) return;
        claims.push_back(CaveClaim::attribute(key, value));
    };
    for(const auto& link:text.links) {
        const string& url = link.second;
        if(link.first) {
            attr(KEY_DOMAIN, url);
            continue;
        }
        size_t hash = url.find('#');
        string path = percentDecode(url.substr(0, hash));
        string anchor = hash == string::npos ? string{} : url.substr(hash+1);

        Outline* o = source.outline;
        if(!path.empty()) {
            if(path.size() < 3 || path.compare(path.size()-3, 3, ".md") != 0) {
                // attachment: image, PDF, ... next to the Markdown
                attr(
                    isFile(resolveLinkPath(path, directory).c_str()) ? KEY_ATTACHMENT
                                                                     : KEY_BROKEN_LINK,
                    path);
                continue;
            }
            auto i = outlinesByKey.find(resolveLinkPath(path, directory));
            // memory-root relative links (ai/ai.md from ai/ml.md) are resolved as a
            // fallback
            if(i == outlinesByKey.end() && !memoryPath.empty()) {
                i = outlinesByKey.find(resolveLinkPath(path, memoryPath));
            }
            if(i == outlinesByKey.end()) {
                attr(KEY_BROKEN_LINK, url);
                continue;
            }
            o = i->second;
        }
        Note* n = anchor.empty() ? nullptr : getNoteByAnchor(o, anchor);
        if(!anchor.empty() && !n) attr(KEY_BROKEN_LINK, url);
        SemanticTarget t = n ? SemanticTarget::of(n) : SemanticTarget::of(o);
        if(find(result.begin(), result.end(), t) == result.end()) {
            result.push_back(t);
        }
    }
    return result;
}

string Semantics::uniqueNoteId(const Outline* outline) const
{
    const set<string> detached = detachedNoteIds(outline);
    string id;
    do {
        id = CaveId::crockfordRandom();
    } while(outline->getNoteById(id) || detached.count(id));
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
        auto registered = targets.find(id);
        bool own = registered != targets.end() && registered->second == target;
        if(!own && isTaken(id, !target.isNote())) {
            id += CaveId::COLLISION_SEPARATOR
                + (target.isNote() ? target.note->getId()
                                   : CaveId::crockfordHash(target.outline->getKey()));
        }
        frame.subject = id;
        targets[id] = target;
        ids[target.identity()] = id;
        changed = true;
    }
    if(changed) unsavedIdentities.insert(target.outline);
    return changed;
}

set<Outline*> Semantics::takeUnsavedIdentities()
{
    set<Outline*> result{};
    // O might have been forgotten meanwhile
    for(Outline* o:outlines) if(unsavedIdentities.count(o)) result.insert(o);
    unsavedIdentities.clear();
    return result;
}

void Semantics::visitReferences(
    CaveClaim& claim, const function<void(string&)>& visit) const
{
    if(!claim.isAttribute()) {
        // EXPECTS relates to a term, classes and generated terms have their own
        // namespaces
        if(claim.verb != VERB_EXPECTS && !CaveId::isClassId(claim.value)
           && !SemanticVocabulary::isSystemName(claim.value))
        {
            visit(claim.value);
        }
        return;
    }
    if(claim.key == KEY_CHILDREN_CLAIM) {
        CaveClaim child{};
        if(CaveId::isVerb(claim.value.substr(0, claim.value.find(' ')))
           && CaveParser::parseRelationship(claim.value, child))
        {
            string before = child.value;
            visitReferences(child, visit);
            size_t at = claim.value.find(before, claim.value.find(' '));
            if(child.value != before && at != string::npos) {
                claim.value.replace(at, before.size(), child.value);
            }
        }
        return;
    }
    const AttributeTerm* a = vocabulary.getAttribute(claim.key);
    // ref can be also a plain text - an ID has no spaces
    if(a && a->datatype == SemanticVocabulary::DATATYPE_REF
       && !claim.value.empty() && claim.value.find(' ') == string::npos)
    {
        visit(claim.value);
    }
}

string Semantics::secureReference(const string& id, set<Outline*>& changed)
{
    SemanticTarget t = resolve(id);
    // N which does not exist: its O must keep the ID too
    bool missing = !t.isValid() && !sharedIds.count(id) && isDangling(id);
    if(missing) t = resolve(id.substr(0, id.find('/')));
    if(!t.isValid()) {
        return id;
    }
    // .cave of a read-only O is saved w/ the O which refers to it - see
    // takeUnsavedIdentities()
    if(ensureIdentity(t) && !t.outline->isReadOnly()) changed.insert(t.outline);
    return missing ? id : getId(t);
}

void Semantics::assignIdentities(Outline* outline)
{
    // most saves change the text only: rebuilding the index of all Os would be slow and
    // useless
    Links links{};
    auto indexed = indexedOutlines.find(outline);
    if(dirty || indexed == indexedOutlines.end()
       || indexed->second
           != fingerprint(
               outline,
               [&links](const void*, const vector<string*>& text) -> const Links& {
                   links = findLinks(text);
                   return links;
               }))
    {
        invalidate();
        refresh();
    }
    // facts have metadata of O/Ns (modified, progress, ...)
    factsLevel = FactsLevel::NONE;

    bool changed{false};
    // N ids must be unique within O (Ns might come from another O on refactoring)
    map<string,vector<Note*>> notesById{};
    for(Note* n:outline->getNotes()) {
        if(!n->getId().empty()) notesById[n->getId()].push_back(n);
    }
    const set<string> detached = detachedNoteIds(outline);
    for(const auto& same:notesById) {
        if(same.second.size() < 2) {
            continue;
        }
        // N w/ claims keeps the id; if the claims are detached, then any N w/ their id
        // would get them
        auto keeper =
            find_if(same.second.begin(), same.second.end(), [](const Note* n) {
                return !n->getSemantics().subject.empty();
            });
        if(keeper == same.second.end() && !detached.count(same.first))
            keeper = same.second.begin();
        for(auto n=same.second.begin(); n!=same.second.end(); ++n) {
            if(n != keeper) {
                (*n)->setId(uniqueNoteId(outline));
                changed = true;
            }
        }
    }

    bool needed = outline->isOntology() || outline->getSemantics().hasContent()
        || !outline->getSemantics().subject.empty();
    for(const SemanticFrame& f:outline->getForeignSemantics()) {
        needed |= !f.subject.empty();
    }
    for(Note* n:outline->getNotes()) {
        if(n->getSemantics().hasContent() || !n->getSemantics().subject.empty()) {
            changed |= ensureIdentity(SemanticTarget::of(n));
            needed = true;
        }
    }
    if(needed) {
        changed |= ensureIdentity(SemanticTarget::of(outline));
    }
    // the index is valid for the saved O - rebuilding it once more would double the
    // time of save
    if(changed) {
        invalidate();
    }
}

set<Outline*> Semantics::commit(
    const SemanticTarget& owner,
    const vector<CaveClaim>& claims,
    const map<string, string>& newClassParents)
{
    set<Outline*> changed{};
    if(!owner.isValid() || owner.outline->isReadOnly()) {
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
            c.value = CaveId::objectId(c.verb, c.value);
            if(c.verb.empty() || CaveId::className(c.value).empty()) continue;
            // given by MindForger
            if(CaveOutlineRepresentation::isIdentityClaim(c)) continue;
        }
        // objects must be addressable by a stable ID
        visitReferences(
            c, [this, &changed](string& id) { id = secureReference(id, changed); });
        // identical claims say nothing new, claims w/ other qualifiers or comments are
        // up to the user
        if(find(normalized.begin(), normalized.end(), c) == normalized.end())
            normalized.push_back(c);
    }
    if(owner.isNote()) {
        // IS mf/class says that N defines a term: its name is the name of N unless the
        // user gives another
        SemanticFrame frame{};
        frame.claims = normalized;
        for(const TermId& id:SemanticVocabulary::definedTerms(frame)) {
            const string name = CaveId::slug(owner.note->getName());
            if(id.name.empty()) {
                normalized.push_back(
                    id.kind == TermKind::CLASS
                        ? CaveClaim::attribute(SemanticVocabulary::KEY_CLASS, name)
                        : id.kind == TermKind::ATTRIBUTE
                        ? CaveClaim::attribute(
                              SemanticVocabulary::KEY_KEY, CaveId::normalizeKey(name))
                        : CaveClaim::attribute(
                              SemanticVocabulary::KEY_VERB,
                              CaveId::normalizeVerb(name)));
            }
        }
    }
    owner.getFrame().claims = normalized;
    if(!normalized.empty()) {
        ensureIdentity(owner);
    }

    // open world: define new terms in the Ontology. A term which is used already, but
    // not defined, is not new: its definition might be in an O which is not here now,
    // and it must not be replaced by an empty one
    if(canDefine()) {
        string subject = getId(owner);
        Outline* o = getOntology();
        // the first use of the term is its example
        auto define = [&](const TermId& term, const CaveClaim* use) {
            vector<CaveClaim> definition = vocabulary.toDefinition(term);
            if(use) {
                CaveClaim example = use->isAttribute()
                    ? CaveClaim::attribute(use->key, use->value)
                    : CaveClaim::relationship(use->verb, use->value);
                definition.push_back(
                    CaveClaim::attribute(
                        SemanticVocabulary::KEY_EXAMPLE,
                        CaveWriter::toLine(subject, example)));
            }
            auto parent = newClassParents.find(term.name);
            const Note* parentNote{nullptr};
            if(term.kind == TermKind::CLASS && parent != newClassParents.end()) {
                definition.push_back(
                    CaveClaim::relationship(
                        VERB_EXTENDS, CaveId::classId(parent->second)));
                const ClassTerm* c = vocabulary.getClass(parent->second);
                if(c && taxonomyFrames.count(c->definition)) parentNote = c->definition;
            }
            if(!o) o = createOntology();
            Note* n = defineTerm(o, term, definition, parentNote);
            SemanticFrame frame{};
            frame.claims = definition;
            vocabulary.define(frame, n);
            changed.insert(o);
        };
        auto defineClass = [&](const string& id, const CaveClaim* use) {
            string name = CaveId::className(id);
            if(!name.empty() && !SemanticVocabulary::isSystemName(name)
               && !vocabulary.getClass(name))
            {
                define({TermKind::CLASS, name}, use);
            }
        };
        for(const CaveClaim& c:normalized) {
            if(isMachineProposal(c)) continue;
            if(c.isAttribute()) {
                if(!vocabulary.getAttribute(c.key))
                    define({TermKind::ATTRIBUTE, c.key}, &c);
                // anchor names a class like IS does
                if((c.key == KEY_CHILDREN_ARE
                    || c.key == SemanticVocabulary::KEY_EXTENDS)
                   && !c.negated)
                    defineClass(c.value, nullptr);
            } else {
                if(!vocabulary.getVerb(c.verb)) define({TermKind::VERB, c.verb}, &c);
                if(CaveId::isClassObject(c.verb, c.value)) defineClass(c.value, &c);
            }
        }
    }

    changed.erase(owner.outline);
    invalidate();
    return changed;
}

set<Outline*> Semantics::classifyChildren(Note* note, const string& classIdOrName)
{
    // anchor = ordinary claim of the parent N
    vector<CaveClaim> claims = note->getSemantics().claims;
    claims.erase(remove_if(claims.begin(), claims.end(), [](const CaveClaim& c) {
        return c.key == KEY_CHILDREN_ARE && !c.negated;
    }), claims.end());
    claims.push_back(CaveClaim::attribute(
        KEY_CHILDREN_ARE, CaveId::className(CaveId::normalizeEntity(classIdOrName))));
    return commit(SemanticTarget::of(note), claims);
}

Note* Semantics::newNote(Outline* o, const string& name, u_int16_t depth) const
{
    Note* n = new Note{o};
    n->setName(name);
    n->setDepth(depth);
    n->completeProperties(datetimeNow());
    return n;
}

/*
 * Ontology Notebook: exactly one O w/ the mindforger-ontology tag
 */

vector<Outline*> Semantics::getOntologies() const
{
    vector<Outline*> result{};
    copy_if(
        outlines.begin(), outlines.end(), back_inserter(result),
        [](const Outline* o) { return o->isOntology(); });
    return result;
}

OntologyState Semantics::getOntologyState() const
{
    if(memoryPath.empty()) return OntologyState::UNAVAILABLE;
    size_t count = getOntologies().size();
    if(count) return count == 1 ? OntologyState::READY : OntologyState::AMBIGUOUS;
    return deletedOntology.empty() ? OntologyState::MISSING : OntologyState::DELETED;
}

Outline* Semantics::getOntology() const
{
    return getOntologyState() == OntologyState::READY ? getOntologies().front()
                                                      : nullptr;
}

map<Outline*,size_t> Semantics::getOntologyCandidates() const
{
    map<Outline*,size_t> candidates{};
    for(Outline* o:getOntologies()) candidates[o] = 0;
    forEachFrame([&candidates](const SemanticFrame& f, const SemanticTarget& owner) {
        if(f.isDefinition()) candidates[owner.outline]++;
    });
    return candidates;
}

Outline* Semantics::createOntology()
{
    refresh();
    string fileName{ONTOLOGY_FILE_NAME};
    Outline* o = new Outline{};
    o->setKey(
        FilesystemPersistence::getUniqueDirOrFileName(
            memoryPath, &fileName, filesystem::File::EXTENSION_MD_MD));
    o->setName(ONTOLOGY_NAME);
    o->completeProperties(datetimeNow());
    o->addDescriptionLine(
        new string{"Definitions of relationship types, classes and attributes used by "
                   "the MindForger semantic memory. Describe a term in the text of its "
                   "Note, set its label, color, icon, reverse relationship type, "
                   "datatype, ... in the Attributes tab."});
    o->addTag(ontology.findOrCreateTag(Tag::KeyMindForgerOntology()));
    for(const char* section:SECTIONS) ensureSection(o, section);
    addThoughts(o);
    return o;
}

void Semantics::forEachFrame(
    const function<void(const SemanticFrame&, const SemanticTarget&)>& visit) const
{
    vector<Outline*> ordered{outlines};
    stable_partition(ordered.begin(), ordered.end(), [](const Outline* o) {
        return o->isOntology();
    });
    for(Outline* o:ordered) {
        eachFrame(o, [&](const SemanticFrame& f, const SemanticTarget& owner) {
            visit(owner.isNote() ? frameOf(owner) : f, owner);
        });
    }
}

string Semantics::findExample(const TermId& term) const
{
    for(const SemanticFact& f:facts) {
        bool uses = term.kind == TermKind::ATTRIBUTE
            ? f.key == term.name
            : f.key.empty() && (term.kind == TermKind::VERB
                ? f.verb == term.name
                : f.verb == CAVE_VERB_IS && CaveId::className(f.value) == term.name);
        if(uses) {
            return CaveWriter::toLine(f.subject, f.key.empty()
                ? CaveClaim::relationship(f.verb, f.value)
                : CaveClaim::attribute(f.key, f.value));
        }
    }
    return string{};
}

string Semantics::findSimilar(const TermId& term) const
{
    // one typo in a short name, two in a longer one
    size_t best = term.name.size() < 6 ? 2 : 3;
    string similar{};
    auto search = [&](const auto& terms) {
        for(const auto& t:terms) {
            if(t.second.origin == TermOrigin::BUILTIN
               || t.second.origin == TermOrigin::DEFINED)
            {
                size_t distance = editDistance(term.name, t.first);
                if(distance < best) {
                    best = distance;
                    similar = t.first;
                }
            }
        }
    };
    if(term.kind == TermKind::VERB) search(vocabulary.getVerbs());
    else if(term.kind == TermKind::ATTRIBUTE) search(vocabulary.getAttributes());
    else search(vocabulary.getClasses());
    if(similar.empty() && term.kind == TermKind::CLASS) {
        // / makes no hierarchy: the place of a class is given by EXTENDS or by a
        // taxonomy
        const size_t slash = term.name.rfind('/');
        if(slash != string::npos) similar = term.name.substr(slash+1);
    }
    return similar;
}

vector<OntologyFinding> Semantics::checkOntology()
{
    using Problem = OntologyFinding::Problem;
    vector<OntologyFinding> findings{};
    const Outline* o = getOntology();
    if(!o) {
        return findings;
    }
    refreshFacts(FactsLevel::CUSTOM);

    for(const char* section:SECTIONS) {
        if(findSection(o, section) == o->getNotes().size()) {
            findings.push_back(
                {Problem::NO_SECTION, {TermKind::CLASS, section}, "", "", {}});
        }
    }
    auto addUndefined = [&](TermKind kind, const auto& terms) {
        for(const auto& t:terms) {
            if(t.second.origin == TermOrigin::USED
               && !SemanticVocabulary::isSystemName(t.first))
            {
                TermId id{kind, t.first};
                findings.push_back(
                    {Problem::UNDEFINED, id, findExample(id), findSimilar(id), {}});
            }
        }
    };
    addUndefined(TermKind::VERB, vocabulary.getVerbs());
    addUndefined(TermKind::CLASS, vocabulary.getClasses());
    addUndefined(TermKind::ATTRIBUTE, vocabulary.getAttributes());

    set<TermId> defined{};
    forEachFrame([&](const SemanticFrame& f, const SemanticTarget& owner) {
        for(const TermId& id:SemanticVocabulary::definedTerms(f)) {
            const SemanticTerm* term = vocabulary.getTerm(id);
            Note* used = term ? const_cast<Note*>(term->definition) : nullptr;
            // class: its definition in a taxonomy is used, it might not be the first
            const bool ignored =
                id.kind == TermKind::CLASS && used && used != owner.note;
            if(id.name.empty()) {
                findings.push_back({Problem::INCOMPLETE, id, "", "", owner});
            } else if(ignored || !defined.insert(id).second) {
                findings.push_back(
                    {Problem::DUPLICATE_TERM, id, "", "", owner,
                     SemanticTarget::of(used)});
            } else if(owner.outline != o) {
                findings.push_back({Problem::ELSEWHERE, id, "", "", owner});
            }
        }
        if(f.isInstanceOf(CAVE_CLASS_TAXONOMY)
           && !(owner.isNote() && owner.outline == o))
        {
            const TermId id{TermKind::CLASS, CaveId::slug(owner.getName())};
            findings.push_back({Problem::IGNORED_TAXONOMY, id, "", "", owner});
        }
    });
    return findings;
}

Outline* Semantics::repairOntology(const vector<OntologyFinding>& findings)
{
    Outline* o = getOntology();
    if(!o) {
        return nullptr;
    }
    refreshFacts(FactsLevel::CUSTOM);
    bool changed{false};
    for(const OntologyFinding& f:findings) {
        if(f.isRepairable()) {
            if(f.problem == OntologyFinding::Problem::NO_SECTION) {
                ensureSection(o, f.term.name);
            } else {
                defineTerm(o, f.term, toDefinition(f.term));
            }
            changed = true;
        }
    }
    invalidate();
    return changed ? o : nullptr;
}

vector<CaveClaim> Semantics::toDefinition(const TermId& term) const
{
    vector<CaveClaim> claims = vocabulary.toDefinition(term);
    string example = findExample(term);
    if(!example.empty()) {
        claims.push_back(
            CaveClaim::attribute(SemanticVocabulary::KEY_EXAMPLE, example));
    }
    return claims;
}

Note* Semantics::define(const TermId& term)
{
    refreshFacts(FactsLevel::CUSTOM);
    const SemanticTerm* known = vocabulary.getTerm(term);
    if(!canDefine() || !known || known->origin == TermOrigin::DEFINED
       || known->origin == TermOrigin::SYSTEM)
    {
        return nullptr;
    }
    Outline* o = getOntology();
    Note* n = defineTerm(o ? o : createOntology(), term, toDefinition(term));
    invalidate();
    return n;
}

Note* Semantics::defineTaxonomy(const string& name)
{
    refresh();
    const string clazz = CaveId::slug(name);
    const ClassTerm* known = vocabulary.getClass(clazz);
    // slug of a name w/o letters and digits is the same as the one of no name
    if(!canDefine() || clazz == CaveId::slug("") || (known && known->definition)) {
        return nullptr;
    }
    Outline* o = getOntology();
    if(!o) o = createOntology();
    Note* n = defineTaxonomyRoot(o, name);
    invalidate();
    return n;
}

Note* Semantics::defineTaxonomyRoot(Outline* o, const string& name) const
{
    const Note* section = o->getNotes()[ensureSection(o, SECTION_TAXONOMIES)];
    Note* n = defineTerm(o, TermId{TermKind::CLASS, name}, {}, section);
    if(!n->getSemantics().isInstanceOf(CAVE_CLASS_TAXONOMY)) {
        n->getSemantics().claims.push_back(
            CaveClaim::relationship(CAVE_VERB_IS, CAVE_CLASS_TAXONOMY));
    }
    return n;
}

Note* Semantics::defineThoughts()
{
    refresh();
    Outline* o = getOntology();
    if(!o || !canDefine()) {
        return nullptr;
    }
    const size_t notes = o->getNotes().size();
    Note* root = addThoughts(o);
    invalidate();
    return o->getNotes().size() > notes ? root : nullptr;
}

Note* Semantics::addThoughts(Outline* o) const
{
    const ClassTerm* thought = vocabulary.getClass(CaveId::slug(TAXONOMY_THOUGHT));
    Note* root{nullptr};
    if(thought && thought->definition) {
        root = const_cast<Note*>(thought->definition);
        if(!thought->taxonomy || root->getOutline() != o) {
            return nullptr;
        }
    } else {
        root = defineTaxonomyRoot(o, TAXONOMY_THOUGHT);
        root->addDescriptionLine(new string{
            "What kind of thought a Notebook or Note is: a goal, idea, question, ..."});
    }
    for(const auto& t:THOUGHTS) {
        const ClassTerm* known = vocabulary.getClass(CaveId::slug(t.first));
        if(!known || !known->definition) {
            Note* n = defineTerm(o, TermId{TermKind::CLASS, t.first}, {}, root);
            n->addDescriptionLine(new string{t.second});
            // the default is written, so that the user can see and change it
            if(SemanticVocabulary::isPerNotebookByDefault(CaveId::slug(t.first))) {
                n->getSemantics().claims.push_back(
                    CaveClaim::attribute(
                        SemanticVocabulary::KEY_NER_SCOPE,
                        SemanticVocabulary::NER_SCOPE_NOTEBOOK));
            }
        }
    }
    return root;
}

size_t Semantics::ensureSection(Outline* o, const string& section) const
{
    size_t offset = findSection(o, section);
    if(offset == o->getNotes().size()) {
        Note* n = newNote(o, section, 0);
        if(section == SECTION_TAXONOMIES) {
            n->addDescriptionLine(
                new string{"Trees of classes. The root (e.g. Road cycling) is a child "
                           "Note w/ relationship IS mf/taxonomy, its child Notes are "
                           "classes. Add it by menu View/Ontology, tab Ontology, "
                           "button New Taxonomy - see also tab Help there."});
        }
        o->addNote(n, static_cast<int>(offset));
    }
    return offset;
}

Note* Semantics::defineTerm(
    Outline* o,
    const TermId& term,
    const vector<CaveClaim>& claims,
    const Note* parent) const
{
    const vector<Note*>& notes = o->getNotes();
    // O which has just been created is not indexed yet: its taxonomy Thought might have
    // the class already
    if(term.kind == TermKind::CLASS && !getOntology()) {
        for(size_t i=findSection(o, SECTION_TAXONOMIES); i<notes.size(); i++) {
            if(notes[i]->getDepth() == 0
               || CaveId::slug(notes[i]->getName()) != CaveId::slug(term.name))
            {
                continue;
            }
            vector<CaveClaim>& known = notes[i]->getSemantics().claims;
            for(const CaveClaim& c:claims) {
                if((c.isAttribute() && c.key != SemanticVocabulary::KEY_CLASS)
                   || c.verb == VERB_EXTENDS)
                {
                    known.push_back(c);
                }
            }
            return notes[i];
        }
    }
    // insert at the end of the parent (section) subtree
    size_t pos = parent
        ? static_cast<size_t>(find(notes.begin(), notes.end(), parent) - notes.begin())
        : ensureSection(o, sectionOf(term.kind));
    const u_int16_t parentDepth = notes[pos]->getDepth();
    pos++;
    while(pos < notes.size() && notes[pos]->getDepth() > parentDepth) pos++;

    // the text documents the term: hint for the author (invisible in the view) - see
    // SemanticRules::termDocumentation()
    string look = term.kind == TermKind::VERB
        ? "label, color, icon, reverse, reverse-label, subject-class, object-class, "
          "transitive or symmetric"
        : term.kind == TermKind::ATTRIBUTE
        ? "label, color, icon, datatype, values, unit or multiple - describe enum "
          "values as '- value: description' lines"
        : "label, color, icon, extends, keywords, ner-prompt (what NER should look "
          "for) or ner-scope - and EXPECTS in Relationships (the template of its "
          "instances)";
    Note* n = newNote(o, term.name, parentDepth + 1);
    n->addDescriptionLine(new string{
        "<!-- Describe what " + term.name
        + " means in a sentence or two: the first paragraph is shown as the tooltip "
          "and helps Wingman. Set "
        + look + " in the Attributes tab. -->"});
    // the position in a taxonomy says that it is a class, its name and its parent
    for(const CaveClaim& c:claims) {
        if(!parent || (c.isAttribute() && c.key != SemanticVocabulary::KEY_CLASS)) {
            n->getSemantics().claims.push_back(c);
        }
    }
    o->addNote(n, static_cast<int>(pos));
    return n;
}

/*
 * Rules: anchors, header grammar, list items (L1 - deterministic, derived on the fly,
 * never persisted)
 */

bool Semantics::isExtracting(const Outline* outline, const char* rule) const
{
    for(const CaveClaim& c:outline->getSemantics().claims) {
        if(!c.negated && c.key == KEY_EXTRACT && c.value == rule) return true;
    }
    return false;
}

vector<CaveClaim> Semantics::anchorClaims(
    const vector<Note*>& ancestors, const string& subject, const SemanticFrame* own)
{
    vector<CaveClaim> result{};
    bool classified{false};
    for(Note* a:ancestors) {
        const SemanticFrame& f = a->getSemantics();
        vector<CaveClaim> classes{}, claims{};
        bool excluded{false};
        for(const CaveClaim& c:f.claims) {
            if(c.negated || c.isSuggested()) continue;
            if(c.verb == VERB_EXCLUDES) {
                // the excluded N only - e.g. a grouping N whose children are classified
                excluded |= c.value == subject;
            } else if(c.key == KEY_CHILDREN_ARE) {
                classes.push_back(
                    CaveClaim::relationship(CAVE_VERB_IS, CaveId::classId(c.value)));
            } else if(c.key == KEY_CHILDREN_CLAIM) {
                // quick-add syntax: VERB object | key: value
                CaveClaim claim{};
                string first = c.value.substr(0, c.value.find(' '));
                if(CaveId::isVerb(first) ? CaveParser::parseRelationship(c.value, claim)
                                         : CaveParser::parseAttribute(c.value, claim))
                {
                    claim.value = CaveId::objectId(claim.verb, claim.value);
                    claims.push_back(claim);
                }
            }
        }
        // an exclusion stops the anchors of this ancestor and of the outer ones
        if(excluded) break;
        // the nearest children-are wins, children-claims accumulate
        if(!classified && !classes.empty()) {
            claims.insert(claims.begin(), classes.begin(), classes.end());
            classified = true;
        }
        for(CaveClaim& c:claims) {
            bool present{false};
            for(const CaveClaim& r:result) present |= r.isSameStatement(c);
            // own negated claim beats the anchor
            if(!present && !(own && own->rejects(c))) {
                c.comment = "anchor: " + a->getName();
                result.push_back(c);
            }
        }
    }
    return result;
}

namespace {

// nearest ancestor first
vector<Note*> ancestorsOf(const vector<Note*>& notes, const Note* note)
{
    vector<Note*> result{};
    auto it = find(notes.begin(), notes.end(), note);
    u_int16_t depth = note->getDepth();
    for(size_t j=it-notes.begin(); j-- > 0 && depth > 0;) {
        if(notes[j]->getDepth() < depth) {
            result.push_back(notes[j]);
            depth = notes[j]->getDepth();
        }
    }
    return result;
}

} // anonymous namespace

vector<CaveClaim> Semantics::getAnchorClaims(const Note* note)
{
    refresh();
    if(!note || !anchoredOutlines.count(note->getOutline())) {
        return vector<CaveClaim>{};
    }
    // a Shortcut N ("X >>>") is described elsewhere - it is not another instance
    if(note->isShortcut()) {
        return vector<CaveClaim>{};
    }
    if(isExtracting(note->getOutline(), EXTRACT_HEADERS)) {
        bool shortcut;
        string base;
        SemanticRules::headerClaims(note->getName(), shortcut, base);
        if(shortcut) return vector<CaveClaim>{};
    }
    return anchorClaims(
        ancestorsOf(note->getOutline()->getNotes(), note),
        getId(SemanticTarget::of(const_cast<Note*>(note))),
        &note->getSemantics());
}

vector<CaveClaim> Semantics::headerRows(const SemanticTarget& target)
{
    vector<CaveClaim> claims{};
    if(!target.isNote() || !isExtracting(target.outline, EXTRACT_HEADERS)) {
        return claims;
    }
    auto cached = headerCache.find(target.note);
    if(cached != headerCache.end()) {
        return cached->second;
    }
    bool shortcut;
    string base;
    claims = SemanticRules::headerClaims(target.note->getName(), shortcut, base);
    if(shortcut) {
        // "X >>>" is the user's own "same as": canonical N by abbreviation, alias or
        // name - in the O first
        auto names = [](const string& name, string& b) {
            bool p;
            vector<CaveClaim> cs = SemanticRules::headerClaims(name, p, b);
            vector<string> result{p ? string{} : b};
            for(const CaveClaim& c:cs)
                if(c.key == "alias" && !p) result.push_back(c.value);
            return result;
        };
        auto lowerEq = [](const string& a, const string& b) {
            return stringToLower(a) == stringToLower(b);
        };
        auto isNamed = [&](const string& thing) {
            string b;
            for(const string& name:names(thing, b)) {
                if(!name.empty() && lowerEq(name, base)) return true;
            }
            return false;
        };
        // the link says more than the name: the target w/ another name is not the same
        // thing
        if(target.note->isShortcut() && brokenNoteLink(target.note).empty()) {
            SemanticTarget linked = linkedShortcutTarget(target.note);
            if(linked.isValid()) {
                if(isNamed(linked.getName()))
                    claims.push_back(
                        CaveClaim::relationship(VERB_ALIAS, getId(linked)));
                headerCache[target.note] = claims;
                return claims;
            }
        }
        Note* canonical{nullptr};
        for(Note* n:target.outline->getNotes()) {
            if(n != target.note && isNamed(n->getName())) {
                canonical = n;
                break;
            }
        }
        for(size_t i=0; !canonical && i<outlines.size(); i++) {
            for(Note* n:outlines[i]->getNotes()) {
                if(n != target.note && lowerEq(n->getName(), base)) {
                    canonical = n;
                    break;
                }
            }
        }
        if(canonical)
            claims.push_back(
                CaveClaim::relationship(
                    VERB_ALIAS, getId(SemanticTarget::of(canonical))));
    }
    headerCache[target.note] = claims;
    return claims;
}

const CaveClaim* Semantics::shortcutClaim(const Note* note)
{
    for(const CaveClaim& c:note->getSemantics().claims) {
        if(c.verb == VERB_SHORTCUT_TO && !c.negated && !c.isSuggested()) return &c;
    }
    return nullptr;
}

SemanticTarget Semantics::linkedShortcutTarget(const Note* note) const
{
    if(const CaveClaim* c = shortcutClaim(note)) {
        auto t = targets.find(c->value);
        if(t != targets.end()) return t->second;
    }
    auto l = links.find(note);
    if(l != links.end()) {
        for(const SemanticTarget& t:l->second) if(t.identity() != note) return t;
    }
    return SemanticTarget{};
}

string Semantics::brokenNoteLink(const Note* note) const
{
    auto l = linkClaims.find(note);
    if(l != linkClaims.end()) {
        for(const CaveClaim& c:l->second) {
            const string path = c.value.substr(0, c.value.find('#'));
            if(c.key == KEY_BROKEN_LINK
               && (path.empty() || stringEndsWith(path, ".md")))
                return c.value;
        }
    }
    return string{};
}

SemanticTarget Semantics::getShortcutTarget(const Note* note)
{
    if(!note || !note->isShortcut()) {
        return SemanticTarget{};
    }
    refresh();
    SemanticTarget linked = linkedShortcutTarget(note);
    // a link w/ broken anchor leads to O only - N of the same name is better
    if(!linked.isValid() || (!linked.isNote() && !brokenNoteLink(note).empty())) {
        for(const CaveClaim& c:headerRows(SemanticTarget::of(const_cast<Note*>(note))))
        {
            if(c.verb == VERB_ALIAS) return resolve(c.value);
        }
    }
    return linked;
}

string Semantics::getRepairableShortcutLink(const Note* note)
{
    if(!note || !note->isShortcut()) {
        return string{};
    }
    refresh();
    const CaveClaim* c = shortcutClaim(note);
    return c && resolve(c->value).isValid() ? brokenNoteLink(note) : string{};
}

vector<Note*> Semantics::getShortcutsTo(const SemanticTarget& target)
{
    vector<Note*> shortcuts{};
    if(!target.isValid()) {
        return shortcuts;
    }
    refresh();
    vector<Note*> notes{};
    if(target.isNote()) {
        notes.push_back(target.note);
        target.outline->getAllNoteChildren(target.note, &notes);
    } else {
        notes = target.outline->getNotes();
    }
    const set<const Note*> deleted{notes.begin(), notes.end()};
    vector<SemanticTarget> deletedTargets{target};
    for(Note* n:notes) deletedTargets.push_back(SemanticTarget::of(n));
    for(const SemanticTarget& t:deletedTargets) {
        auto rows = incoming.find(getId(t));
        if(rows == incoming.end()) continue;
        for(const SemanticRow& r:rows->second) {
            Note* n = r.target.note;
            if(r.claim.verb == VERB_SHORTCUT_FROM && n && n->isShortcut()
               && !deleted.count(n)
               && find(shortcuts.begin(), shortcuts.end(), n) == shortcuts.end())
            {
                shortcuts.push_back(n);
            }
        }
    }
    return shortcuts;
}

vector<SemanticItem> Semantics::getItems(Outline* outline)
{
    refresh();
    vector<SemanticItem> items{};
    if(!outline || !isExtracting(outline, EXTRACT_LIST_ITEMS)) {
        return items;
    }
    auto cached = itemsCache.find(outline);
    if(cached != itemsCache.end()) {
        return cached->second;
    }
    string itemClass{DEFAULT_ITEM_CLASS};
    for(const CaveClaim& c:outline->getSemantics().claims) {
        if(!c.negated && c.key == KEY_ITEM_CLASS && !c.value.empty())
            itemClass = CaveId::className(c.value);
    }
    set<string> used{};
    for(Note* n:outline->getNotes()) {
        vector<SemanticListItem> listItems =
            SemanticRules::listItems(n->getDescription());
        if(listItems.empty()) continue;
        vector<Note*> ancestors = ancestorsOf(outline->getNotes(), n);
        ancestors.insert(ancestors.begin(), n);
        // categories of the items above (sub items inherit), by indentation
        vector<pair<size_t,string>> parents{};
        for(const SemanticListItem& li:listItems) {
            SemanticItem item{};
            item.label = li.label;
            item.note = n;
            // ID: <class>/<slug of the label>, Crockford suffix on collision (stable: N
            // + label)
            string id = itemClass + "/" + CaveId::slug(li.label);
            if(used.count(id) || targets.count(id))
                id += CaveId::COLLISION_SEPARATOR
                    + CaveId::crockfordHash(n->getKey() + "/" + li.label);
            for(int k=2; used.count(id); k++) id += to_string(k);
            used.insert(id);
            item.id = id;

            while(!parents.empty() && parents.back().first >= li.indent)
                parents.pop_back();
            string category = SemanticRules::categorize(li.label, keywordClasses);
            if(category.empty() && !parents.empty()) category = parents.back().second;
            parents.emplace_back(li.indent, category);

            auto i = foreignFrames.find(id);
            const SemanticFrame* own = i == foreignFrames.end() ? nullptr : i->second;
            vector<CaveClaim> claims{
                CaveClaim::relationship(CAVE_VERB_IS, CaveId::classId(itemClass)),
                CaveClaim::attribute("name", li.label),
                CaveClaim::attribute(
                    "status",
                    li.box == ' ' ? SemanticRules::STATUS_TODO
                                  : SemanticRules::STATUS_DONE)};
            if(!category.empty() && category != itemClass) {
                claims.push_back(
                    CaveClaim::relationship(CAVE_VERB_IS, CaveId::classId(category)));
            }
            for(const string& d:li.domains)
                claims.push_back(CaveClaim::attribute(KEY_DOMAIN, d));
            for(const CaveClaim& c:anchorClaims(ancestors, id, own))
                claims.push_back(c);
            for(const CaveClaim& c:claims) {
                if(!(own && own->rejects(c))) item.claims.push_back(c);
            }
            items.push_back(item);
        }
    }
    itemsCache[outline] = items;
    return items;
}

vector<SemanticSuggestion> Semantics::getSuggestions()
{
    refresh();
    vector<SemanticSuggestion> result{};
    auto add = [this, &result](Outline* o, SemanticFrame& f, const string& subject) {
        for(size_t i=0; i<f.claims.size(); i++) {
            if(f.claims[i].isSuggested())
                result.push_back(SemanticSuggestion{o, &f, i, subject});
        }
    };
    for(Outline* o:outlines) {
        add(o, o->getSemantics(), getId(SemanticTarget::of(o)));
        for(Note* n:o->getNotes())
            add(o, n->getSemantics(), getId(SemanticTarget::of(n)));
        for(SemanticFrame& f:o->getForeignSemantics()) add(o, f, f.subject);
    }
    return result;
}

SemanticFrame* Semantics::frameToChange(
    const string& subject, Outline* owner, Outline*& o)
{
    const SemanticTarget t = resolve(subject);
    o = t.isValid() ? t.outline : owner;
    if(!o || o->isReadOnly()) {
        return nullptr;
    }
    if(t.isValid()) {
        return &t.getFrame();
    }
    for(SemanticFrame& f:o->getForeignSemantics()) {
        if(f.subject == subject) return &f;
    }
    o->getForeignSemantics().push_back(SemanticFrame{});
    o->getForeignSemantics().back().subject = subject;
    return &o->getForeignSemantics().back();
}

set<Outline*> Semantics::addClaims(const vector<SemanticStatement>& statements)
{
    refresh();
    set<Outline*> changed{};
    for(const SemanticStatement& s:statements) {
        Outline* o{nullptr};
        SemanticFrame* frame = frameToChange(s.subject, s.owner, o);
        if(!frame) continue;
        CaveClaim c = s.claim;
        c.value = CaveId::objectId(c.verb, c.value);
        // objects must be addressable by a stable ID
        visitReferences(
            c, [this, &changed](string& id) { id = secureReference(id, changed); });
        auto same = find_if(
            frame->claims.begin(), frame->claims.end(),
            [&c](const CaveClaim& own) { return own.isSameStatement(c); });
        if(same == frame->claims.end()) {
            frame->claims.push_back(c);
        } else if(same->isSuggested() || same->negated != c.negated) {
            *same = c;
        } else {
            continue;
        }
        ensureIdentity(resolve(s.subject));
        changed.insert(o);
    }
    invalidate();
    return changed;
}

bool Semantics::isRejected(const string& subject, const CaveClaim& claim)
{
    const SemanticTarget t = resolve(subject);
    if(t.isValid()) {
        return t.getFrame().rejects(claim);
    }
    // more Os might have claims about the entity
    return any_of(outlines.begin(), outlines.end(), [&](Outline* o) {
        const vector<SemanticFrame>& frames = o->getForeignSemantics();
        return any_of(frames.begin(), frames.end(), [&](const SemanticFrame& f) {
            return f.subject == subject && f.rejects(claim);
        });
    });
}

string Semantics::getEntityName(const string& id)
{
    refreshFacts(FactsLevel::CUSTOM);
    auto subject = factsBySubject.find(id);
    if(subject != factsBySubject.end()) {
        for(size_t f:subject->second)
            if(facts[f].key == KEY_NAME) return facts[f].value;
    }
    return string{};
}

bool Semantics::isKnownIn(const string& id, const Outline* outline)
{
    if(resolve(id).outline == outline) {
        return true;
    }
    auto users = references.find(id);
    return users != references.end()
        && users->second.count(const_cast<Outline*>(outline));
}

map<string,vector<string>> Semantics::getInstances(const string& clazz)
{
    const set<string> classes = getSubClasses(clazz);
    map<string,vector<string>> instances{};
    for(const SemanticFact& f:facts) {
        if(f.verb == CAVE_VERB_IS && classes.count(f.value)) instances[f.subject];
    }
    for(auto& i:instances) {
        const SemanticTarget t = resolve(i.first);
        if(t.isValid()) i.second.push_back(t.getName());
        for(const char* key:{KEY_NAME, KEY_ALIAS}) {
            for(size_t f:factsBySubject[i.first])
                if(facts[f].key == key) i.second.push_back(facts[f].value);
        }
        if(!t.isValid()) {
            // person/alice-smith > alice smith
            string name = i.first.substr(i.first.rfind('/') + 1);
            replace(name.begin(), name.end(), '-', ' ');
            i.second.push_back(name);
        }
    }
    return instances;
}

Outline* Semantics::suggest(
    const string& subject, const vector<CaveClaim>& suggested, Outline* owner)
{
    Outline* o{nullptr};
    SemanticFrame* frame = frameToChange(subject, owner, o);
    if(!frame) {
        return nullptr;
    }
    bool added{false};
    for(CaveClaim c:suggested) {
        c.value = CaveId::objectId(c.verb, c.value);
        // never re-suggest what was rejected, accepted or already suggested
        if(any_of(frame->claims.begin(), frame->claims.end(),
                  [&c](const CaveClaim& own) { return own.isSameStatement(c); }))
        {
            continue;
        }
        // changed Os are saved w/ this one - see takeUnsavedIdentities()
        set<Outline*> changed{};
        visitReferences(
            c, [this, &changed](string& id) { id = secureReference(id, changed); });
        if(!c.isSuggested()) c.tags.push_back(CAVE_TAG_SUGGESTED);
        frame->claims.push_back(c);
        added = true;
    }
    if(!added) {
        return nullptr;
    }
    invalidate();
    return o;
}

set<Outline*> Semantics::review(
    const vector<SemanticSuggestion>& suggestions, bool accepted)
{
    refresh();
    set<Outline*> changed{};
    // claims of one O/N are changed at once, indices of its other suggestions are valid
    map<SemanticFrame*,vector<const SemanticSuggestion*>> frames{};
    for(const SemanticSuggestion& s:suggestions) frames[s.frame].push_back(&s);
    for(const auto& f:frames) {
        const SemanticSuggestion& first = *f.second[0];
        vector<CaveClaim> claims = f.first->claims;
        for(const SemanticSuggestion* s:f.second) {
            accepted ? claims[s->claim].accept() : claims[s->claim].reject();
        }
        changed.insert(first.outline);
        const SemanticTarget t = resolve(first.subject);
        if(accepted && t.isValid() && &t.getFrame() == f.first) {
            // the frame has suggestions until now, so that their terms are new
            for(Outline* o:commit(t, claims)) changed.insert(o);
        } else {
            f.first->claims = claims;
            invalidate();
        }
    }
    return changed;
}

string Semantics::canonical(const string& name)
{
    refreshFacts(FactsLevel::CUSTOM);
    if(targets.count(name) || factsBySubject.count(name)) {
        return name;
    }
    const string l = stringToLower(name);
    for(const SemanticFact& f:facts) {
        if(f.verb == CAVE_VERB_HAS && f.key == KEY_ALIAS) {
            if(stringToLower(f.value) == l) return f.subject;
        }
    }
    // exact name of a Notebook or Note - only if it is unambiguous
    string id{};
    for(const auto& t:targets) {
        if(stringToLower(t.second.getName()) == l) {
            if(!id.empty()) return name;
            id = t.first;
        }
    }
    return id.empty() ? name : id;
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
    // negated and retracted claims are not facts, suggestions only on request
    if(c.negated || c.confidence == 0 || subject.empty()
       || (c.isSuggested() && !includeSuggested))
    {
        return;
    }
    factsBySubject[subject].push_back(facts.size());
    if(!c.isAttribute()) factsByObject[c.value].push_back(facts.size());
    facts.push_back(SemanticFact{subject, c.verb, c.key, c.value});
}

void Semantics::addDerivedFact(const string& subject, const CaveClaim& c)
{
    // a custom negation (rejection) of the subject beats the rule
    auto i = foreignFrames.find(subject);
    if(i == foreignFrames.end() || !i->second->rejects(c)) {
        addFact(subject, c);
    }
}

string Semantics::getDefinedClass(Note* note)
{
    refresh();
    return usedClass(frameOf(SemanticTarget::of(note)), note);
}

string Semantics::renamedClass(
    Note* definition, const string& oldNoteName, const string& oldClass)
{
    refresh();
    // the new name might be the name of another class
    const string clazz = definedClass(frameOf(SemanticTarget::of(definition)));
    if(oldClass.empty() || clazz.empty()) {
        return string{};
    }
    if(clazz != oldClass) {
        return clazz;
    }
    const string name = CaveId::slug(definition->getName());
    const bool sameNames = CaveId::slug(oldNoteName) == CaveId::slug(oldClass);
    return sameNames && name != CaveId::slug(oldClass) ? name : string{};
}

bool Semantics::isClassAttribute(const string& key) const
{
    const AttributeTerm* a = vocabulary.getAttribute(key);
    return a && a->datatype == SemanticVocabulary::DATATYPE_CLASS;
}

void Semantics::eachClassUse(
    const string& clazz,
    const function<void(Outline*, SemanticFrame&, CaveClaim&, size_t)>& visit) const
{
    auto isClass = [&clazz](const string& value) {
        return CaveId::className(value) == clazz;
    };
    for(Outline* o:outlines) {
        if(o->isReadOnly()) continue;
        eachFrame(o, [&](SemanticFrame& f, const SemanticTarget&) {
            for(CaveClaim& c:f.claims) {
                if(!c.isAttribute()) {
                    if(CaveId::isClassObject(c.verb, c.value) && isClass(c.value)) {
                        visit(o, f, c, 0);
                    }
                } else if(c.key == KEY_CHILDREN_CLAIM) {
                    // IS class, ABOUT cls/class - qualifiers might follow
                    const size_t object =
                        c.value.find_first_not_of(' ', c.value.find(' '));
                    if(object == string::npos) continue;
                    const string name =
                        c.value.substr(object, c.value.find(' ', object) - object);
                    if(CaveId::isClassObject(c.value.substr(0, c.value.find(' ')), name)
                       && isClass(name))
                    {
                        visit(o, f, c, object);
                    }
                } else if(isClassAttribute(c.key) && isClass(c.value)) {
                    visit(o, f, c, 0);
                }
            }
        });
    }
}

map<Outline*,size_t> Semantics::getClassClaims(const string& clazz)
{
    refresh();
    map<Outline*,size_t> result{};
    eachClassUse(clazz, [&result](Outline* o, SemanticFrame&, CaveClaim&, size_t) {
        result[o]++;
    });
    return result;
}

set<Outline*> Semantics::renameClass(const string& from, const string& to)
{
    set<Outline*> changed{};
    if(from.empty() || to.empty() || from == to) {
        return changed;
    }
    refresh();
    set<SemanticFrame*> frames{};
    eachClassUse(
        from, [&](Outline* o, SemanticFrame& f, CaveClaim& c, size_t position) {
            const bool prefixed = CaveId::isClassId(c.value.substr(position));
            const size_t end = c.value.find(' ', position);
            c.value.replace(
                position, end == string::npos ? string::npos : end - position,
                prefixed ? CaveId::classId(to) : to);
            changed.insert(o);
            frames.insert(&f);
        });
    // it might be an instance of the new class already
    for(SemanticFrame* f:frames) {
        vector<CaveClaim> unique{};
        for(const CaveClaim& c:f->claims) {
            if(find(unique.begin(), unique.end(), c) == unique.end())
                unique.push_back(c);
        }
        f->claims = unique;
    }
    // definition and claims about the class itself
    const string example = " " + CaveId::classId(from);
    for(Outline* o:outlines) {
        if(o->isReadOnly()) continue;
        eachFrame(o, [&](SemanticFrame& f, const SemanticTarget&) {
            if(f.subject == CaveId::classId(from)) {
                f.subject = CaveId::classId(to);
                changed.insert(o);
            }
            const bool definition = definedClass(f) == from;
            for(CaveClaim& c:f.claims) {
                if(definition && c.key == SemanticVocabulary::KEY_CLASS) {
                    c.value = to;
                    changed.insert(o);
                } else if(
                    c.key == SemanticVocabulary::KEY_EXAMPLE
                    && stringEndsWith(c.value, example))
                {
                    c.value.replace(
                        c.value.size() - example.size(), string::npos,
                        " " + CaveId::classId(to));
                    changed.insert(o);
                }
            }
        });
    }
    invalidate();
    return changed;
}

string Semantics::definedClass(const SemanticFrame& frame)
{
    for(const TermId& id:SemanticVocabulary::definedTerms(frame)) {
        if(id.kind == TermKind::CLASS) return id.name;
    }
    return string{};
}

string Semantics::usedClass(const SemanticFrame& frame, const Note* note) const
{
    const string clazz = definedClass(frame);
    const ClassTerm* c = clazz.empty() ? nullptr : vocabulary.getClass(clazz);
    return c && c->definition && c->definition != note ? string{} : clazz;
}

void Semantics::addFacts(
    const string& subject, const SemanticFrame& frame, const Note* note)
{
    for(const CaveClaim& c:frame.claims) {
        addFact(subject, c);
    }
    // class definition N (IS mf/class + class: name) speaks about the class
    string clazz = usedClass(frame, note);
    if(!clazz.empty()) {
        for(const CaveClaim& c:frame.claims) {
            if(c.verb == VERB_EXPECTS || c.verb == VERB_EXTENDS) {
                addFact(CaveId::classId(clazz), c);
            } else if(c.isAttribute() && c.key == SemanticVocabulary::KEY_EXTENDS) {
                addFact(
                    CaveId::classId(clazz),
                    CaveClaim::relationship(VERB_EXTENDS, CaveId::classId(c.value)));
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
        usesCounted = false;
        factsBySubject.clear();
        factsByObject.clear();
        for(Outline* o:outlines) {
            for(const SemanticFrame& f:o->getForeignSemantics())
                addFacts(f.subject, f, nullptr);
        }
        for(const SemanticTarget& t:things) {
            const SemanticFrame& frame = frameOf(t);
            if(frame.hasContent()) addFacts(getId(t), frame, t.note);
            // anchors classify Ns like the user's own claims do > instances, templates,
            // taxonomy
            if(t.isNote())
                for(const CaveClaim& a:getAnchorClaims(t.note)) addFact(getId(t), a);
        }
        factsLevel = FactsLevel::CUSTOM;
        customFacts = facts.size();
    }

    if(level == FactsLevel::ALL) {
        // expensive: generated claims of all O/Ns - needed by queries only
        for(const SemanticTarget& t:things) {
            string id = getId(t);
            for(bool attributes:{true, false}) {
                for(const SemanticRow& r:systemRows(t, attributes, false))
                    addFact(id, r.claim);
            }
            // missing expectations are facts too > health check is a query (?x HAS
            // mf/missing: ?what)
            if(t.getFrame().hasContent()
               || (t.isNote() && anchoredOutlines.count(t.outline)))
            {
                for(const SemanticExpectation& e:getMissing(t)) {
                    addFact(id, CaveClaim::attribute(KEY_MISSING, e.term));
                }
            }
        }
        // list items: derived entities, the N MENTIONS them
        for(Outline* o:outlines) {
            for(const SemanticItem& i:getItems(o)) {
                addFact(
                    getId(SemanticTarget::of(i.note)),
                    CaveClaim::relationship(VERB_MENTIONS, i.id));
                for(const CaveClaim& c:i.claims) addDerivedFact(i.id, c);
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

vector<SemanticFact> Semantics::getFactsAbout(const string& id)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<SemanticFact> result{};
    for(const auto* index:{&factsBySubject, &factsByObject}) {
        auto known = index->find(id);
        if(known == index->end()) continue;
        for(size_t f:known->second) if(f < customFacts) result.push_back(facts[f]);
    }
    for(Outline* o:outlines) {
        // cached: the items must not be copied for every thing
        if(!isExtracting(o, EXTRACT_LIST_ITEMS)) continue;
        if(!itemsCache.count(o)) getItems(o);
        for(const SemanticItem& i:itemsCache[o]) {
            if(i.id == id) {
                result.push_back(
                    SemanticFact{
                        getId(SemanticTarget::of(i.note)), VERB_MENTIONS, "", id});
            }
            for(const CaveClaim& c:i.claims) {
                if(c.negated || (i.id != id && (c.isAttribute() || c.value != id)))
                    continue;
                result.push_back(SemanticFact{i.id, c.verb, c.key, c.value});
            }
        }
    }
    return result;
}

vector<SemanticFrame> Semantics::getCompleteFrames(Outline* outline)
{
    const vector<SemanticFrame> custom = CaveOutlineRepresentation::detach(outline);
    vector<SemanticFrame> frames{};
    auto next = custom.begin();
    for(; next != custom.end() && next->subject.empty(); ++next)
        frames.push_back(*next);

    auto addGenerated = [](SemanticFrame& f, CaveClaim c) {
        if(none_of(f.claims.begin(), f.claims.end(), [&c](const CaveClaim& other) {
               return other.isSameStatement(c);
           }))
        {
            c.tags.push_back(CAVE_TAG_GENERATED);
            f.claims.push_back(c);
        }
    };
    auto addThing = [&](const SemanticTarget& t) {
        SemanticFrame f{};
        if(t.getFrame().subject.empty()) {
            // the ID is provisional and all claims are generated > it stays so
            f.subject = getId(t);
        } else {
            // custom frames are in the order of the document too
            f = *next++;
        }
        for(bool attributes:{true, false}) {
            for(const SemanticRow& r:getSystemRows(t, attributes))
                addGenerated(f, r.claim);
        }
        frames.push_back(f);
    };
    addThing(SemanticTarget::of(outline));
    for(Note* n:outline->getNotes()) addThing(SemanticTarget::of(n));

    for(const SemanticItem& i:getItems(outline)) {
        SemanticFrame f{};
        f.subject = i.id;
        for(const CaveClaim& c:i.claims) addGenerated(f, c);
        frames.push_back(f);
    }
    frames.insert(frames.end(), next, custom.end());
    return frames;
}

vector<string> Semantics::getClassesOf(const string& id)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<string> classes{};
    auto subject = factsBySubject.find(id);
    if(subject != factsBySubject.end()) {
        for(size_t f:subject->second) {
            if(facts[f].verb == CAVE_VERB_IS
               && find(classes.begin(), classes.end(), facts[f].value) == classes.end())
            {
                classes.push_back(facts[f].value);
            }
        }
    }
    // closures append super classes after the direct ones
    for(size_t i=0, direct=classes.size(); i<direct; i++) {
        for(const string& c:getClassClosure(classes[i])) {
            if(find(classes.begin(), classes.end(), c) == classes.end())
                classes.push_back(c);
        }
    }
    return classes;
}

const SemanticUses& Semantics::getUses()
{
    getFacts();
    if(!usesCounted) {
        uses = countUses(facts.size());
        usesCounted = true;
    }
    return uses;
}

SemanticUses Semantics::getCustomUses()
{
    refreshFacts(FactsLevel::CUSTOM);
    return countUses(customFacts);
}

SemanticUses Semantics::countUses(size_t count) const
{
    SemanticUses uses{};
    for(size_t i=0; i<count; i++) {
        const SemanticFact& f = facts[i];
        if(!f.key.empty()) {
            uses.attributes[f.key]++;
        } else {
            uses.verbs[f.verb]++;
            if(f.verb == CAVE_VERB_IS) uses.classes[CaveId::className(f.value)]++;
        }
    }
    return uses;
}

bool Semantics::isUse(const SemanticFact& f, const TermId& term) const
{
    if(term.kind == TermKind::CLASS) {
        bool refersToClass = f.key.empty()
            ? CaveId::isClassObject(f.verb, f.value)
            : isClassAttribute(f.key);
        return refersToClass && CaveId::className(f.value) == term.name;
    }
    if(f.key.empty() && f.verb == VERB_EXPECTS && f.value == term.name) {
        return true;
    }
    if(term.kind == TermKind::ATTRIBUTE) {
        return f.key == term.name;
    }
    // the reverse relationship is defined by the same N
    const VerbTerm* verb = vocabulary.getVerb(term.name);
    return f.key.empty()
        && (f.verb == term.name
            || (verb && !verb->reverse.empty() && f.verb == verb->reverse));
}

vector<SemanticTermUse> Semantics::getUsedDefinitions(Note* note)
{
    vector<SemanticTermUse> used{};
    if(!note || !note->getOutline() || !note->getOutline()->isOntology()) {
        return used;
    }
    refresh();

    vector<Note*> deleted{note};
    note->getOutline()->getAllNoteChildren(note, &deleted);
    set<string> deletedIds{};
    vector<TermId> terms{};
    for(Note* n:deleted) {
        deletedIds.insert(getId(SemanticTarget::of(n)));
        const SemanticFrame& frame = frameOf(SemanticTarget::of(n));
        for(const TermId& id:SemanticVocabulary::definedTerms(frame)) {
            // duplicate definition is not the one which is in effect
            const SemanticTerm* term = vocabulary.getTerm(id);
            if(term && term->definition == n) terms.push_back(id);
        }
    }
    if(terms.empty()) {
        return used;
    }

    getFacts();
    for(const TermId& term:terms) {
        set<string> users{};
        for(const SemanticFact& f:facts) {
            if(!isUse(f, term)) continue;
            // class and its definition N are the same user
            const ClassTerm* c =
                CaveId::isClassId(f.subject) ? vocabulary.getClass(f.subject) : nullptr;
            auto definition = c ? ids.find(c->definition) : ids.end();
            const string& user =
                definition == ids.end() ? f.subject : definition->second;
            if(!deletedIds.count(user)) users.insert(user);
        }
        if(!users.empty()) used.push_back({term, users.size()});
    }
    return used;
}

vector<string> Semantics::getParentClasses(const string& clazz)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<string> parents{};
    auto subject = factsBySubject.find(CaveId::classId(clazz));
    if(subject != factsBySubject.end()) {
        for(size_t f:subject->second) {
            string parent = CaveId::className(facts[f].value);
            if(facts[f].verb == VERB_EXTENDS
               && find(parents.begin(), parents.end(), parent) == parents.end())
            {
                parents.push_back(parent);
            }
        }
    }
    return parents;
}

vector<string> Semantics::getClassPlaces(const string& clazz)
{
    vector<string> places{};
    for(const string& parent:getParentClasses(clazz)) {
        vector<string> path{CaveId::className(clazz), parent};
        string place{parent};
        for(vector<string> above = getParentClasses(parent);
            !above.empty() && find(path.begin(), path.end(), above[0]) == path.end();
            above = getParentClasses(above[0]))
        {
            path.push_back(above[0]);
            place = above[0] + " > " + place;
        }
        places.push_back(place);
    }
    return places;
}

vector<ClassNode> Semantics::getClassTree()
{
    refresh();
    // parent > children, both are sorted by name
    map<string,vector<string>> children{};
    vector<string> names{}, roots{};
    for(const auto& c:vocabulary.getClasses()) {
        if(!SemanticVocabulary::isSystemName(c.first)) names.push_back(c.first);
    }
    for(const string& name:names) {
        vector<string> parents = getParentClasses(name);
        bool root{true};
        for(const string& p:parents) {
            if(binary_search(names.begin(), names.end(), p)) {
                children[p].push_back(name);
                root = false;
            }
        }
        if(root) roots.push_back(name);
    }

    vector<ClassNode> tree{};
    set<string> added{};
    vector<string> path{};
    function<void(const string&)> add = [&](const string& name) {
        // cycle
        if(find(path.begin(), path.end(), name) != path.end()) return;
        tree.push_back(ClassNode{name, path.size()});
        added.insert(name);
        path.push_back(name);
        for(const string& c:children[name]) add(c);
        path.pop_back();
    };
    for(const string& r:roots) add(r);
    for(const string& name:names) if(!added.count(name)) add(name);
    return tree;
}

vector<string> Semantics::getClassClosure(const string& clazz)
{
    refreshFacts(FactsLevel::CUSTOM);
    vector<string> closure{CaveId::classId(clazz)};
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

namespace {

/**
 * @brief Is the statement claimed, or negated?
 */
bool hasStatement(const vector<CaveClaim>& claims, const CaveClaim& statement)
{
    return any_of(claims.begin(), claims.end(), [&statement](const CaveClaim& c) {
        return c.isSameStatement(statement);
    });
}

} // anonymous namespace

void Semantics::indexTaxonomies(Outline* o)
{
    struct Parent
    {
        const Note* root;
        string clazz;
        u_int16_t depth;
    };
    // classes from the root of the taxonomy to the parent of N
    vector<Parent> parents{};
    for(Note* n:o->getNotes()) {
        while(!parents.empty() && parents.back().depth >= n->getDepth()) {
            parents.pop_back();
        }
        SemanticFrame frame = n->getSemantics();
        const bool root = frame.isInstanceOf(CAVE_CLASS_TAXONOMY);
        const CaveClaim isClass
            = CaveClaim::relationship(CAVE_VERB_IS, CAVE_CLASS_CLASS);
        // the user can leave N out e.g. if it only groups classes
        if((parents.empty() && !root) || frame.rejects(isClass) || n->isShortcut()) {
            continue;
        }

        const Note* taxonomy = root ? n : parents.back().root;
        auto derive = [&](CaveClaim c) {
            c.comment = "taxonomy: " + taxonomy->getName();
            frame.claims.push_back(c);
        };
        if(!frame.isInstanceOf(CAVE_CLASS_CLASS)) derive(isClass);
        if(definedClass(frame).empty()) {
            derive(CaveClaim::attribute(
                SemanticVocabulary::KEY_CLASS, CaveId::slug(n->getName())));
        }
        const string clazz = definedClass(frame);
        if(!parents.empty() && parents.back().clazz != clazz) {
            const CaveClaim extends = CaveClaim::relationship(
                VERB_EXTENDS, CaveId::classId(parents.back().clazz));
            // claimed or rejected by the user
            if(!hasStatement(frame.claims, extends)) derive(extends);
        }
        parents.push_back(Parent{taxonomy, clazz, n->getDepth()});
        taxonomyFrames[n] = frame;
    }
}

const SemanticFrame& Semantics::frameOf(const SemanticTarget& target) const
{
    auto i = taxonomyFrames.find(target.note);
    return i == taxonomyFrames.end() ? target.getFrame() : i->second;
}

vector<SemanticRow> Semantics::superClassRows(const SemanticTarget& target)
{
    vector<SemanticRow> rows{};
    if(!target.isValid()) {
        return rows;
    }
    vector<CaveClaim> claims = target.getFrame().claims;
    if(target.isNote()) {
        for(const CaveClaim& c:getAnchorClaims(target.note)) claims.push_back(c);
    }
    vector<CaveClaim> known = claims;
    for(const CaveClaim& c:claims) {
        if((c.verb != CAVE_VERB_IS && c.verb != VERB_ABOUT)
           || c.negated || c.isSuggested() || !CaveId::isClassId(c.value))
        {
            continue;
        }
        const vector<string> classes = getClassClosure(c.value);
        // class > path from it to the claimed class
        map<string,string> paths{{c.value, CaveId::className(c.value)}};
        for(const string& clazz:classes) {
            for(const string& p:getParentClasses(clazz)) {
                paths.emplace(CaveId::classId(p), p + " > " + paths[clazz]);
            }
            CaveClaim super = CaveClaim::relationship(c.verb, clazz);
            // claimed or negated by the user, or the other parent leads to it too
            if(hasStatement(known, super)) continue;
            super.comment = paths[clazz];
            known.push_back(super);
            rows.push_back(SemanticRow{super, SemanticTarget{}, true});
        }
    }
    return rows;
}

set<string> Semantics::getSubClasses(const string& clazz)
{
    refreshFacts(FactsLevel::CUSTOM);
    set<string> closure{CaveId::classId(clazz)};
    bool grown{true};
    while(grown) {
        grown = false;
        for(const SemanticFact& f:facts) {
            if(f.verb == VERB_EXTENDS && closure.count(f.value)
               && closure.insert(f.subject).second)
            {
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
                if(facts[f].verb == VERB_EXPECTS && terms.insert(facts[f].value).second)
                {
                    result.push_back(
                        SemanticExpectation{CaveId::className(clazz), facts[f].value});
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
        if(!c.negated && !c.isSuggested() && matches(c)) return true;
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
        if(c.verb == CAVE_VERB_IS && !c.negated && !c.isSuggested() && !c.value.empty())
            classes.push_back(c.value);
    }
    return expectationsOf(classes);
}

vector<SemanticExpectation> Semantics::getMissing(const SemanticTarget& target)
{
    vector<SemanticExpectation> missing{};
    if(target.isValid()) {
        // classes of the thing: own claims + anchors of its ancestors
        vector<CaveClaim> claims = target.getFrame().claims;
        if(target.isNote()) {
            for(const CaveClaim& c:getAnchorClaims(target.note)) claims.push_back(c);
        }
        for(const SemanticExpectation& e:getExpectations(claims)) {
            if(!isSatisfied(target, e)) missing.push_back(e);
        }
    }
    return missing;
}

Note* Semantics::definitionOf(const string& clazz) const
{
    const ClassTerm* c = vocabulary.getClass(clazz);
    return c ? const_cast<Note*>(c->definition) : nullptr;
}

Note* Semantics::ensureClassDefinition(const string& clazz)
{
    refresh();
    // existing definition of the class (anywhere) or a new one in the Ontology
    if(Note* definition = definitionOf(clazz)) {
        return definition->getOutline()->isReadOnly() ? nullptr : definition;
    }
    if(!canDefine()) {
        return nullptr;
    }
    Outline* o = getOntology();
    const TermId term{TermKind::CLASS, clazz};
    return defineTerm(o ? o : createOntology(), term, vocabulary.toDefinition(term));
}

bool Semantics::canSetNer(const string& clazz)
{
    refresh();
    const Note* definition = definitionOf(clazz);
    return definition ? !definition->getOutline()->isReadOnly() : canDefine();
}

Outline* Semantics::setNerPrompt(const string& clazz, const string& prompt)
{
    refresh();
    const ClassTerm* c = vocabulary.getClass(clazz);
    return clazz.empty() || prompt == (c ? c->nerPrompt : string{})
        ? nullptr
        : setDefinitionAttribute(clazz, SemanticVocabulary::KEY_NER_PROMPT, prompt);
}

Outline* Semantics::setPerNotebook(const string& clazz, bool perNotebook)
{
    refresh();
    return clazz.empty() || perNotebook == vocabulary.isPerNotebook(clazz)
        ? nullptr
        : setDefinitionAttribute(
              clazz, SemanticVocabulary::KEY_NER_SCOPE,
              perNotebook ? SemanticVocabulary::NER_SCOPE_NOTEBOOK
                          : SemanticVocabulary::NER_SCOPE_WORKSPACE);
}

Outline* Semantics::setDefinitionAttribute(
    const string& clazz, const string& key, const string& value)
{
    Note* definition = ensureClassDefinition(clazz);
    if(!definition) {
        return nullptr;
    }
    vector<CaveClaim>& claims = definition->getSemantics().claims;
    // qualifiers and comments of the user stay
    auto claim = find_if(claims.begin(), claims.end(), [&key](const CaveClaim& c) {
        return c.key == key && !c.negated;
    });
    if(value.empty()) {
        if(claim != claims.end()) claims.erase(claim);
    } else if(claim != claims.end()) {
        claim->value = value;
    } else {
        claims.push_back(CaveClaim::attribute(key, value));
    }
    invalidate();
    return definition->getOutline();
}

vector<string> Semantics::commonNerClasses()
{
    vector<string> names{};
    for(const NerClass& c:NER_CLASSES) names.push_back(c.name);
    return names;
}

set<Outline*> Semantics::defineCommonNerClasses()
{
    refresh();
    set<Outline*> changed{};
    // index is not refreshed meanwhile: a new Ontology is not in the memory yet
    Outline* created{nullptr};
    for(const NerClass& c:NER_CLASSES) {
        const ClassTerm* known = vocabulary.getClass(c.name);
        Note* definition = definitionOf(c.name);
        if(definition
               ? !known->nerPrompt.empty() || definition->getOutline()->isReadOnly()
               : !canDefine())
        {
            continue;
        }
        if(!definition) {
            Outline* o = getOntology();
            if(!o) o = created = created ? created : createOntology();
            const TermId term{TermKind::CLASS, c.name};
            definition = defineTerm(o, term, vocabulary.toDefinition(term));
            definition->addDescriptionLine(new string{c.description});
        }
        definition->getSemantics().claims.push_back(
            CaveClaim::attribute(SemanticVocabulary::KEY_NER_PROMPT, c.prompt));
        changed.insert(definition->getOutline());
    }
    invalidate();
    return changed;
}

Outline* Semantics::addExpectations(
    const string& classIdOrName, const vector<string>& terms)
{
    string clazz = CaveId::className(classIdOrName);
    if(!canDefine() || clazz.empty() || terms.empty()) {
        return nullptr;
    }
    Note* definition = ensureClassDefinition(clazz);
    if(!definition) {
        return nullptr;
    }
    vector<CaveClaim>& claims = definition->getSemantics().claims;
    bool changed{false};
    for(const string& term:terms) {
        bool present{false};
        for(const CaveClaim& claim:claims)
            present |= claim.verb == VERB_EXPECTS && claim.value == term;
        if(!present) {
            claims.push_back(CaveClaim::relationship(VERB_EXPECTS, term));
            changed = true;
        }
    }
    invalidate();
    return changed ? definition->getOutline() : nullptr;
}

}
