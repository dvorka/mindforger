/*
 semantic_classes.cpp     MindForger thinking notebook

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
#include "../../gear/string_utils.h"
#include "../../representations/cave/cave_outline_representation.h"

namespace m8r {

using namespace std;

/*
 * Classes: taxonomies, super and sub classes, rename, and expectations of class
 * templates.
 */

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

bool SemanticExpectation::isAttribute() const
{
    return !CaveId::isVerb(term);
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
    // number of paths to a class grows exponentially w/ shared parents above it
    constexpr size_t MAX_REPEATED_CLASSES = 5000;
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
        const bool isFirst = added.insert(name).second;
        path.push_back(name);
        if(isFirst || tree.size() < MAX_REPEATED_CLASSES) {
            for(const string& c:children[name]) add(c);
        }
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

}
