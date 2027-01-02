/*
 semantic_extraction.cpp     MindForger thinking notebook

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
#include "../../gear/string_utils.h"
#include "../../representations/cave/cave_outline_representation.h"
#include "../../representations/cave/cave_parser.h"

namespace m8r {

using namespace std;

/*
 * Rules: anchors, header grammar, Shortcut Ns and list items (L1 - deterministic,
 * derived on the fly, never saved), and suggestions which wait for the decision of the
 * user.
 */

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

const vector<SemanticItem>& Semantics::getItems(Outline* outline)
{
    static const vector<SemanticItem> NONE{};
    refresh();
    if(!outline || !isExtracting(outline, EXTRACT_LIST_ITEMS)) {
        return NONE;
    }
    auto cached = itemsCache.find(outline);
    if(cached != itemsCache.end()) {
        return cached->second;
    }
    vector<SemanticItem> items{};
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
    return itemsCache[outline] = items;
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

}
