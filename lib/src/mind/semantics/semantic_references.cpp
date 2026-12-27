/*
 semantic_references.cpp     MindForger thinking notebook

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
#include "../../gear/file_utils.h"
#include "../../representations/cave/cave_outline_representation.h"
#include "../../representations/cave/cave_writer.h"

namespace m8r {

using namespace std;

/*
 * Safe references: MindForger never guesses what a reference or claims belong to - the
 * user decides.
 */

namespace {

template<class F>
void eachFrameOf(Outline* o, F visit)
{
    visit(o->getSemantics());
    for(Note* n:o->getNotes()) visit(n->getSemantics());
    for(SemanticFrame& f:o->getForeignSemantics()) visit(f);
}

/**
 * @brief Ns of O: the ones w/ the name (its ID form) first.
 */
vector<SemanticTarget> notesOf(Outline* o, const string& name)
{
    vector<SemanticTarget> result{};
    const string slug = CaveId::slug(name);
    for(bool same:{true, false}) {
        for(Note* n:o->getNotes())
            if((CaveId::slug(n->getName()) == slug) == same)
                result.push_back(SemanticTarget::of(n));
    }
    return result;
}

void addUnique(vector<SemanticTarget>& targets, const SemanticTarget& t)
{
    if(find(targets.begin(), targets.end(), t) == targets.end()) targets.push_back(t);
}

/**
 * @brief Claims of the frame w/o the ones which identify it.
 */
vector<CaveClaim> contentOf(const SemanticFrame& frame)
{
    vector<CaveClaim> claims{};
    copy_if(
        frame.claims.begin(), frame.claims.end(), back_inserter(claims),
        [](const CaveClaim& c) {
            return !CaveOutlineRepresentation::isIdentityClaim(c);
        });
    return claims;
}

vector<string> toLines(const string& subject, const vector<CaveClaim>& claims)
{
    vector<string> lines{};
    for(const CaveClaim& c:claims) lines.push_back(CaveWriter::toLine(subject, c));
    return lines;
}

} // anonymous namespace

const vector<ReferenceFinding>& Semantics::checkReferences()
{
    refresh();
    if(!referenceFindingsReady) {
        referenceFindings.clear();
        findSharedIds();
        findDetached();
        findUnresolved();
        findLostFiles();
        referenceFindingsReady = true;
    }
    return referenceFindings;
}

vector<string> Semantics::claimsWith(const string& id)
{
    vector<string> lines{};
    auto used = references.find(id);
    if(used == references.end()) {
        return lines;
    }
    for(Outline* o:used->second) {
        auto add = [&](const SemanticFrame& f, const string& subject) {
            for(CaveClaim c:f.claims) {
                bool uses =
                    f.subject == id && !CaveOutlineRepresentation::isIdentityClaim(c);
                visitReferences(c, [&](string& r) { uses |= r == id; });
                if(uses) lines.push_back(CaveWriter::toLine(subject, c));
            }
        };
        add(o->getSemantics(), getId(SemanticTarget::of(o)));
        for(Note* n:o->getNotes()) add(n->getSemantics(), getId(SemanticTarget::of(n)));
        for(const SemanticFrame& f:o->getForeignSemantics()) add(f, f.subject);
    }
    return lines;
}

void Semantics::findSharedIds()
{
    // copied O shares IDs of all its Ns > one finding (and one decision) for the same
    // Os
    map<set<Outline*>,size_t> groups{};
    for(const auto& shared:sharedIds) {
        set<Outline*> os{};
        for(const SemanticTarget& t:shared.second) os.insert(t.outline);
        bool copied = os.size() == shared.second.size();
        auto group = groups.find(os);
        if(copied && group != groups.end()) {
            referenceFindings[group->second].claims.push_back(shared.first);
            continue;
        }
        if(copied) groups[os] = referenceFindings.size();
        referenceFindings.push_back(
            ReferenceFinding{
                ReferenceFinding::Problem::SHARED_ID,
                shared.first,
                "",
                "",
                {shared.first},
                shared.second,
                os});
    }
}

void Semantics::findDetached()
{
    for(Outline* o:outlines) {
        for(const SemanticFrame& f:o->getForeignSemantics()) {
            if(!f.isDetached()) {
                continue;
            }
            ReferenceFinding finding{
                ReferenceFinding::Problem::DETACHED, f.subject,
                f.getAttribute(CAVE_KEY_NAME), f.getAttribute(CAVE_KEY_ID),
                toLines(f.subject, contentOf(f)), {}, {o}};
            if(finding.claims.empty()) finding.claims = claimsWith(f.subject);
            if(finding.claims.empty() && f.opaque.empty()) {
                // nothing to lose
                continue;
            }
            if(f.isInstanceOf(CAVE_CLASS_NOTEBOOK)) {
                finding.candidates.push_back(SemanticTarget::of(o));
            } else {
                // N moved to another O by an external editor has the same id and name
                for(Outline* x:outlines) {
                    for(Note* n:x->getNotes()) {
                        if(!finding.noteId.empty() && n->getId() == finding.noteId
                           && n->getName() == finding.name)
                        {
                            addUnique(finding.candidates, SemanticTarget::of(n));
                        }
                    }
                }
                for(const SemanticTarget& t:notesOf(o, finding.name))
                    addUnique(finding.candidates, t);
            }
            referenceFindings.push_back(finding);
        }
    }
}

void Semantics::findUnresolved()
{
    set<string> detached{};
    for(const ReferenceFinding& f:referenceFindings) {
        if(f.problem == ReferenceFinding::Problem::DETACHED) detached.insert(f.id);
    }
    // ID which a new O/N would have if it was not used already > the O/N
    map<string,vector<SemanticTarget>> sameName{};
    for(Outline* o:outlines) {
        string file = CaveId::slug(basenameWithoutExtension(o->getKey()));
        if(o->getSemantics().subject.empty())
            sameName[file].push_back(SemanticTarget::of(o));
        for(Note* n:o->getNotes()) {
            if(n->getSemantics().subject.empty()) {
                for(const string& notebook:set<string>{file, ids[o]}) {
                    sameName[notebook + "/" + CaveId::slug(n->getName())].push_back(
                        SemanticTarget::of(n));
                }
            }
        }
    }
    for(const auto& r:references) {
        const string& id = r.first;
        if(targets.count(id) || sharedIds.count(id) || detached.count(id)) {
            continue;
        }
        ThingKind kind = getKind(id);
        auto same = sameName.find(id);
        bool isSame = same != sameName.end() && kind != ThingKind::LIST_ITEM;
        const vector<string> claims = claimsWith(id);
        if((!isSame && kind != ThingKind::MISSING) || claims.empty()) {
            continue;
        }
        ReferenceFinding finding{
            isSame ? ReferenceFinding::Problem::SAME_NAME
                   : ReferenceFinding::Problem::MISSING,
            id,
            "",
            "",
            claims,
            {},
            r.second};
        if(isSame) {
            finding.candidates = same->second;
        } else {
            finding.candidates = notesOf(
                resolve(id.substr(0, id.find('/'))).outline, id.substr(id.find('/')+1));
        }
        referenceFindings.push_back(finding);
    }
}

void Semantics::findLostFiles()
{
    for(const string& path:lostFiles) {
        const vector<SemanticFrame> frames =
            CaveOutlineRepresentation::loadFrames(path);
        // generated claims only > there is nothing to lose
        if(!frames.empty()
           && none_of(frames.begin(), frames.end(), [](const SemanticFrame& f) {
                  return f.hasContent();
              }))
        {
            continue;
        }
        ReferenceFinding finding{
            ReferenceFinding::Problem::LOST_FILE, path, "", "", {}, {}, {}};
        // ids and names of its Ns tell which O it is
        set<string> known{};
        for(const SemanticFrame& f:frames) {
            if(f.isInstanceOf(CAVE_CLASS_NOTEBOOK))
                finding.name = f.getAttribute(CAVE_KEY_NAME);
            if(f.isDetached()) {
                known.insert(f.getAttribute(CAVE_KEY_ID));
                known.insert(f.getAttribute(CAVE_KEY_NAME));
            }
            for(const string& line:toLines(f.subject, contentOf(f)))
                finding.claims.push_back(line);
        }
        known.erase("");
        vector<pair<size_t,SemanticTarget>> candidates{};
        for(Outline* o:outlines) {
            bool hasClaims{!o->getForeignSemantics().empty()};
            size_t matches = known.count(o->getName());
            for(Note* n:o->getNotes())
                matches += known.count(n->getId()) + known.count(n->getName());
            eachFrameOf(
                o, [&hasClaims](const SemanticFrame& f) { hasClaims |= !f.isEmpty(); });
            if(!hasClaims && matches)
                candidates.emplace_back(matches, SemanticTarget::of(o));
        }
        stable_sort(
            candidates.begin(), candidates.end(),
            [](const pair<size_t, SemanticTarget>& a,
               const pair<size_t, SemanticTarget>& b) { return a.first > b.first; });
        for(const auto& c:candidates) finding.candidates.push_back(c.second);
        referenceFindings.push_back(finding);
    }
}

void Semantics::renameId(
    const string& from,
    const string& to,
    const vector<Outline*>& where,
    set<Outline*>& changed)
{
    if(from == to) {
        return;
    }
    for(Outline* o:where) {
        eachFrameOf(o, [&](SemanticFrame& f) {
            for(CaveClaim& c:f.claims) {
                visitReferences(c, [&](string& id) {
                    if(id == from) {
                        id = to;
                        changed.insert(o);
                    }
                });
            }
        });
        for(SemanticFrame& f:o->getForeignSemantics()) {
            if(f.subject == from && !f.isDetached()) {
                f.subject = to;
                changed.insert(o);
            }
        }
    }
}

set<Outline*> Semantics::resolveReference(
    ReferenceFinding finding, ReferenceDecision decision, const SemanticTarget& target)
{
    using Problem = ReferenceFinding::Problem;
    refresh();
    set<Outline*> changed{};
    if(decision != ReferenceDecision::REMOVE && !target.isValid()) {
        return changed;
    }

    if(finding.problem == Problem::SHARED_ID) {
        if(decision != ReferenceDecision::ASSIGN) {
            return changed;
        }
        const bool copied = finding.outlines.size() == finding.candidates.size();
        // IDs change below
        const unordered_map<const void*,string> substitutes = ids;
        for(const string& id:finding.claims) {
            auto shared = sharedIds.find(id);
            if(shared == sharedIds.end()) {
                continue;
            }
            for(const SemanticTarget& t:shared->second) {
                const string& substitute = substitutes.at(t.identity());
                if(copied ? t.outline == target.outline : t == target) {
                    renameId(substitute, id, outlines, changed);
                } else {
                    t.getFrame().subject = substitute;
                    changed.insert(t.outline);
                    // claims of the copy about its own Ns
                    if(copied) renameId(id, substitute, {t.outline}, changed);
                }
            }
        }
    } else if(finding.problem == Problem::DETACHED) {
        vector<SemanticFrame>& frames =
            (*finding.outlines.begin())->getForeignSemantics();
        auto frame =
            find_if(frames.begin(), frames.end(), [&finding](const SemanticFrame& f) {
                return f.isDetached() && f.subject == finding.id
                    && f.getAttribute(CAVE_KEY_ID) == finding.noteId
                    && f.getAttribute(CAVE_KEY_NAME) == finding.name;
            });
        if(frame == frames.end() || decision == ReferenceDecision::SEPARATE) {
            return changed;
        }
        const SemanticFrame f = *frame;
        frames.erase(frame);
        changed.insert(*finding.outlines.begin());
        if(decision == ReferenceDecision::ASSIGN) {
            SemanticFrame& t = target.getFrame();
            const bool free = !targets.count(f.subject) && !sharedIds.count(f.subject);
            t.addClaims(contentOf(f));
            t.opaque.insert(t.opaque.end(), f.opaque.begin(), f.opaque.end());
            if(target.isNote() && target.note->getId().empty()
               && !target.outline->getNoteById(finding.noteId))
            {
                target.note->setId(finding.noteId);
            }
            if(t.subject.empty() && free) t.subject = f.subject;
            ensureIdentity(target);
            if(free) renameId(f.subject, t.subject, outlines, changed);
            changed.insert(target.outline);
        }
    } else if(
        finding.problem == Problem::SAME_NAME || finding.problem == Problem::MISSING)
    {
        if(targets.count(finding.id)) {
            // solved by a previous decision
            return changed;
        }
        if(decision == ReferenceDecision::REMOVE) {
            for(Outline* o:finding.outlines) {
                eachFrameOf(o, [&](SemanticFrame& f) {
                    f.claims.erase(
                        remove_if(
                            f.claims.begin(), f.claims.end(),
                            [&](CaveClaim& c) {
                                bool uses{false};
                                visitReferences(
                                    c, [&](string& id) { uses |= id == finding.id; });
                                return uses;
                            }),
                        f.claims.end());
                });
                vector<SemanticFrame>& foreign = o->getForeignSemantics();
                foreign.erase(
                    remove_if(
                        foreign.begin(), foreign.end(),
                        [&](const SemanticFrame& f) {
                            return f.subject == finding.id && !f.isDetached();
                        }),
                    foreign.end());
                changed.insert(o);
            }
        } else {
            SemanticFrame& t = target.getFrame();
            if(decision == ReferenceDecision::ASSIGN && t.subject.empty())
                t.subject = finding.id;
            ensureIdentity(target);
            if(decision == ReferenceDecision::ASSIGN)
                renameId(finding.id, t.subject, outlines, changed);
            changed.insert(target.outline);
        }
    }
    invalidate();
    return changed;
}

}
