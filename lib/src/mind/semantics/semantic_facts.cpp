/*
 semantic_facts.cpp     MindForger thinking notebook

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
#include "semantics_shared.h"
#include "../../representations/cave/cave_outline_representation.h"

namespace m8r {

using namespace std;

/*
 * Fact base: claims of the user and generated ones for queries and the Ontology check.
 */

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
    if(!itemFactsReady) indexItemFacts();
    auto ofItems = itemFacts.find(id);
    if(ofItems != itemFacts.end()) {
        result.insert(result.end(), ofItems->second.begin(), ofItems->second.end());
    }
    return result;
}

void Semantics::indexItemFacts()
{
    itemFactsReady = true;
    for(Outline* o:outlines) {
        for(const SemanticItem& i:getItems(o)) {
            vector<SemanticFact>& own = itemFacts[i.id];
            own.push_back(
                SemanticFact{
                    getId(SemanticTarget::of(i.note)), VERB_MENTIONS, "", i.id});
            for(const CaveClaim& c:i.claims) {
                if(c.negated) continue;
                const SemanticFact fact{i.id, c.verb, c.key, c.value};
                own.push_back(fact);
                if(!c.isAttribute() && c.value != i.id) {
                    itemFacts[c.value].push_back(fact);
                }
            }
        }
    }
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

}
