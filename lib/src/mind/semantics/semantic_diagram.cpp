/*
 semantic_diagram.cpp     MindForger thinking notebook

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
#include "semantic_diagram.h"

#include <algorithm>

#include "cave_id.h"

namespace m8r {

using namespace std;

namespace {

bool usesSystemTerm(const SemanticVocabulary& vocabulary, const CaveClaim& c)
{
    if(c.verb == CAVE_VERB_IS) {
        return SemanticVocabulary::isSystemName(c.value);
    }
    const SemanticTerm* term = c.isAttribute()
        ? static_cast<const SemanticTerm*>(vocabulary.getAttribute(c.key))
        : vocabulary.getVerb(c.verb);
    return term && term->origin == TermOrigin::SYSTEM;
}

/**
 * @brief Add the thing, or only count it if there are too many of them.
 */
void addThing(
    vector<SemanticRow>& things, size_t& more, const SemanticRow& row, bool showAll)
{
    if(showAll || things.size() < SemanticDiagram::MAX_THINGS) {
        things.push_back(row);
    } else {
        more++;
    }
}

} // anonymous namespace

SemanticDiagram SemanticDiagram::of(
    Semantics& semantics,
    const SemanticTarget& target,
    bool showGenerated,
    bool showAll)
{
    SemanticDiagram diagram{};
    if(!target.isValid()) {
        return diagram;
    }

    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    vector<CaveClaim> seen{};
    // user's claim might be derived as well e.g. by an anchor
    auto isNew = [&seen](const CaveClaim& c) {
        if(c.negated || c.isSuggested() || any_of(
            seen.begin(), seen.end(),
            [&c](const CaveClaim& s) { return s.isSameStatement(c); }))
        {
            return false;
        }
        seen.push_back(c);
        return true;
    };
    auto addRelationship = [&diagram, showAll](
        const SemanticRow& row, const string& verb, bool incoming)
    {
        auto& rs = diagram.relationships;
        auto r = find_if(rs.begin(), rs.end(), [&](const Relationship& i) {
            return i.verb == verb && i.incoming == incoming;
        });
        if(r == rs.end()) {
            r = rs.insert(rs.end(), Relationship{verb, incoming, {}, 0});
        }
        addThing(r->things, r->more, row, showAll);
    };
    auto add = [&](const vector<SemanticRow>& rows, bool custom) {
        for(const SemanticRow& row:rows) {
            const CaveClaim& c = row.claim;
            if(!isNew(c)) continue;
            if(!custom && (row.inherited || usesSystemTerm(vocabulary, c))) {
                diagram.generated++;
                if(!showGenerated) continue;
            }
            if(c.isAttribute()) {
                diagram.attributes.push_back(row);
            } else if(c.verb == CAVE_VERB_IS) {
                addThing(diagram.classes, diagram.moreClasses, row, showAll);
            } else {
                addRelationship(row, c.verb, false);
            }
        }
    };
    auto addIncoming = [&](const vector<SemanticRow>& rows) {
        const string prefix{Semantics::INCOMING_PREFIX};
        for(const SemanticRow& row:rows) {
            const string& verb = row.claim.verb;
            if(!isNew(row.claim)) continue;
            // instances of a class are claims of the user read from the other side
            if(verb != Semantics::VERB_HAS_INSTANCE
               && usesSystemTerm(vocabulary, row.claim))
            {
                diagram.generated++;
                if(!showGenerated) continue;
            }
            if(verb.compare(0, prefix.size(), prefix) == 0) {
                addRelationship(row, verb.substr(prefix.size()), true);
            } else {
                const string claimed = vocabulary.getReverse(verb);
                // HAS-INSTANCE has no reverse - it can be read from this thing only
                const bool readable = !claimed.empty();
                addRelationship(row, readable ? claimed : verb, readable);
            }
        }
    };

    add(semantics.getCustomRows(target, true), true);
    add(semantics.getCustomRows(target, false), true);
    addIncoming(semantics.getIncomingRows(target));
    for(const SemanticExpectation& e:semantics.getMissing(target)) {
        if(e.isAttribute()) diagram.missing.push_back(e);
    }
    add(semantics.getSystemRows(target, true), false);
    add(semantics.getSystemRows(target, false), false);
    return diagram;
}

} // m8r namespace
