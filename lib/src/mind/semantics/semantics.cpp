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
#include "semantics_shared.h"
#include "../../gear/datetime_utils.h"
#include "../../gear/file_utils.h"
#include "../../gear/string_utils.h"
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

} // anonymous namespace

Semantics::Semantics(Ontology& ontology, const vector<Outline*>& outlines)
    : ontology(ontology),
      outlines(outlines),
      memoryPath{},
      deletedOntology{},
      vocabulary{},
      dirty{true},
      allChanged{true},
      revision{0},
      referenceFindingsReady{false},
      itemIdsReady{false},
      itemFactsReady{false},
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

    const set<const Outline*> reused = forgetChanged();
    targets.clear();
    ids.clear();
    outlinesByKey.clear();
    incoming.clear();
    foreignSubjects.clear();
    anchoredOutlines.clear();
    taxonomyFrames.clear();
    keywordClasses.clear();
    foreignFrames.clear();
    itemsCache.clear();
    itemIds.clear();
    itemIdsReady = false;
    itemFacts.clear();
    itemFactsReady = false;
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
                string& slug = slugs[n];
                if(slug.empty()) slug = CaveId::slug(n->getName());
                string id = ids[o] + "/" + slug;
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
    auto isReused = [&reused](const SemanticTarget& t) {
        return reused.count(t.outline) > 0;
    };
    auto addLinks = [this, &isReused](
                        const SemanticTarget& source,
                        const vector<string*>& description,
                        bool isSourceReused) {
        const void* id = source.identity();
        auto known = links.find(id);
        // N might have been deleted or renamed in O which the text links to
        if(!isSourceReused
           || (known != links.end()
               && !all_of(known->second.begin(), known->second.end(), isReused)))
        {
            links.erase(id);
            linkClaims.erase(id);
            vector<CaveClaim> claims{};
            vector<SemanticTarget> found = scanLinks(source, description, claims);
            // most of O/Ns have no links
            if(!claims.empty()) linkClaims[id] = move(claims);
            if(!found.empty()) links[id] = move(found);
            known = links.find(id);
        }
        if(known == links.end()) return;
        for(const SemanticTarget& t:known->second) {
            if(t != source) {
                SemanticRow row{
                    CaveClaim::relationship(VERB_LINKED_FROM, ids[source.identity()]),
                    source};
                incoming[ids[t.identity()]].push_back(row);
            }
        }
    };
    for(Outline* o:outlines) {
        const bool isKnown = reused.count(o) > 0;
        addIncoming(SemanticTarget::of(o));
        addLinks(SemanticTarget::of(o), o->getDescription(), isKnown);
        for(Note* n:o->getNotes()) {
            addIncoming(SemanticTarget::of(n));
            addLinks(SemanticTarget::of(n), n->getDescription(), isKnown);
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

    for(Outline* o:outlines) {
        if(reused.count(o)) continue;
        indexedNotes[o] = o->getNotes();
        indexedOutlines[o] = fingerprint(
            o, [this](const void* owner, const vector<string*>&) -> const Links& {
                return textLinks[owner].links;
            });
    }
}

set<const Outline*> Semantics::forgetChanged()
{
    set<const Outline*> reused{};
    // links depend on existence of Os
    allChanged |= outlines.size() != outlinesByKey.size();
    for(Outline* o:outlines) {
        if(allChanged) break;
        auto known = outlinesByKey.find(o->getKey());
        allChanged = known == outlinesByKey.end() || known->second != o;
        // Ns are compared as O might have been changed, but not saved yet
        auto notes = indexedNotes.find(o);
        if(!changedOutlines.count(o) && notes != indexedNotes.end()
           && notes->second == o->getNotes())
        {
            reused.insert(o);
        } else {
            anchors.erase(o);
            if(notes != indexedNotes.end())
                for(const Note* n:notes->second) slugs.erase(n);
            for(const Note* n:o->getNotes()) slugs.erase(n);
        }
    }
    if(allChanged) {
        reused.clear();
        links.clear();
        linkClaims.clear();
        // texts of forgotten O/Ns are not kept
        previousTextLinks.swap(textLinks);
        textLinks.clear();
        anchors.clear();
        slugs.clear();
        indexedOutlines.clear();
        indexedNotes.clear();
    }
    allChanged = false;
    changedOutlines.clear();
    return reused;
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
    const string id = getId(target);
    auto i = incoming.find(id);
    vector<SemanticRow> rows = i == incoming.end() ? vector<SemanticRow>{} : i->second;
    // claims of things which are not O/Ns: entities and list items. Claims of a class
    // are the ones of its definition N, which is among rows already
    for(const SemanticFact& f:getFactsAbout(id)) {
        if(!f.key.empty() || f.value != id || f.subject == id
           || CaveId::isClassId(f.subject) || resolve(f.subject).isValid())
        {
            continue;
        }
        const string reverse = vocabulary.getReverse(f.verb);
        rows.push_back(
            SemanticRow{
                CaveClaim::relationship(
                    reverse.empty() ? INCOMING_PREFIX + f.verb : reverse, f.subject),
                SemanticTarget{}});
    }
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
    sort(
        entities.begin(), entities.end(),
        [](const SemanticEntity& a, const SemanticEntity& b) { return a.id < b.id; });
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
    if(result.textHash == hash) {
        return result;
    }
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
        invalidate(outline);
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
        invalidate(outline);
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
    invalidate(owner.outline);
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
    invalidate(owner.outline);
    for(const Outline* o:changed) invalidate(o);
    for(const Outline* o:unsavedIdentities) invalidate(o);
    return changed;
}

}
