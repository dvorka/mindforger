/*
 cave_outline_representation.cpp     MindForger thinking notebook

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
#include "cave_outline_representation.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <set>

#include "../../gear/file_utils.h"
#include "../../mind/semantics/cave_id.h"

namespace m8r {

using namespace std;

namespace {

SemanticFrame identityFrame(
    const SemanticFrame& frame,
    const vector<const char*>& classes,
    const string& name,
    const string& id = "",
    const string& occurrence = "")
{
    SemanticFrame f{};
    f.subject = frame.subject;
    for(const char* c:classes)
        f.claims.push_back(CaveClaim::relationship(CAVE_VERB_IS, c));
    f.claims.push_back(CaveClaim::attribute(CAVE_KEY_NAME, name));
    if(!id.empty()) {
        f.claims.push_back(CaveClaim::attribute(CAVE_KEY_ID, id));
    }
    if(!occurrence.empty()) {
        f.claims.push_back(CaveClaim::attribute(CAVE_KEY_OCCURRENCE, occurrence));
    }
    // values are given by O/N, everything else the user wrote to these claims is kept
    for(const CaveClaim& written:frame.identity) {
        auto same =
            find_if(f.claims.begin(), f.claims.end(), [&written](const CaveClaim& c) {
                return c.verb == written.verb && c.key == written.key
                    && (c.isAttribute() || c.value == written.value);
            });
        if(same != f.claims.end()) {
            const string value = same->value;
            *same = written;
            same->value = value;
        } else {
            CaveClaim& first = f.claims.front();
            first.before.insert(
                first.before.end(), written.before.begin(), written.before.end());
            first.after.insert(
                first.after.end(), written.after.begin(), written.after.end());
        }
    }
    f.claims.insert(f.claims.end(), frame.claims.begin(), frame.claims.end());
    f.opaque = frame.opaque;
    return f;
}

/**
 * @brief Parse .cave w/o generated claims: they might be obsolete, MindForger generates
 * them again.
 *
 * What the user wrote to them (comments, unparsed lines) is kept.
 */
vector<SemanticFrame> parseFrames(const string& text)
{
    vector<SemanticFrame> frames = CaveParser::parse(text);
    vector<SemanticFrame> result{};
    for(SemanticFrame& f:frames) {
        vector<CaveClaim> claims{};
        vector<string> lines{};
        for(CaveClaim& c:f.claims) {
            if(!c.isGenerated()) {
                claims.push_back(c);
                continue;
            }
            lines.insert(lines.end(), c.before.begin(), c.before.end());
            if(!c.comment.empty()) lines.push_back("; " + c.comment);
            lines.insert(lines.end(), c.after.begin(), c.after.end());
        }
        const bool onlyGenerated = claims.empty() && !f.claims.empty();
        f.claims.swap(claims);
        f.opaque.insert(f.opaque.end(), lines.begin(), lines.end());
        if(onlyGenerated) {
            // nobody claims anything about the thing > lines go to the header
            result.front().opaque.insert(
                result.front().opaque.end(), f.opaque.begin(), f.opaque.end());
        } else {
            result.push_back(f);
        }
    }
    return result;
}

/**
 * @brief Make class references explicit: files written before cls/ have IS laptop.
 */
void normalizeClasses(vector<SemanticFrame>& frames)
{
    for(SemanticFrame& f:frames) {
        bool aboutClass{false};
        for(CaveClaim& c:f.claims) {
            if(c.isAttribute()) continue;
            c.value = CaveId::objectId(c.verb, c.value);
            aboutClass |= c.verb == "EXTENDS" || c.verb == "EXPECTS";
        }
        // laptop EXPECTS ram - unlike frames of Os and Ns the subject itself is a class
        if(aboutClass
           && !f.isDetached()
           && f.subject.find('/') == string::npos)
        {
            f.subject = CaveId::classId(f.subject);
        }
    }
}

/**
 * @brief Git merge of 2 branches w/ a new N of the same name gives one subject w/
 * claims of both Ns.
 *
 * Claims of every N start by IS mf/note > split them, claims of one N (the same id)
 * stay together.
 */
void splitMergedNotes(vector<SemanticFrame>& frames)
{
    vector<SemanticFrame> result{};
    for(const SemanticFrame& f:frames) {
        vector<SemanticFrame> parts(1);
        for(const CaveClaim& c:f.claims) {
            bool start =
                c.verb == CAVE_VERB_IS && !c.negated && c.value == CAVE_CLASS_NOTE;
            if(start && parts.back().isInstanceOf(CAVE_CLASS_NOTE))
                parts.emplace_back();
            parts.back().claims.push_back(c);
        }
        if(parts.size() == 1) {
            result.push_back(f);
            continue;
        }
        const size_t first = result.size();
        for(SemanticFrame& p:parts) {
            const string id = p.getAttribute(CAVE_KEY_ID);
            auto same = find_if(
                result.begin() + static_cast<long>(first), result.end(),
                [&id](const SemanticFrame& r) {
                    return !id.empty() && r.getAttribute(CAVE_KEY_ID) == id;
                });
            if(same == result.end()) {
                p.subject = f.subject;
                result.push_back(p);
            } else {
                same->addClaims(p.claims);
            }
        }
        // 2 things can't have one ID: references to it are reported and the user
        // decides
        for(size_t i=first; result.size()-first > 1 && i<result.size(); i++) {
            const string id = result[i].getAttribute(CAVE_KEY_ID);
            result[i].subject += CaveId::COLLISION_SEPARATOR
                + (id.empty() ? std::to_string(i - first + 1) : id);
        }
        result[first].opaque = f.opaque;
    }
    frames.swap(result);
}

/**
 * @brief Conflict of a Git merge might mix claims of 2 Ns - it is not known which claim
 * is whose.
 */
bool isMixed(const SemanticFrame& frame)
{
    const string id = frame.getAttribute(CAVE_KEY_ID);
    return any_of(frame.claims.begin(), frame.claims.end(), [&id](const CaveClaim& c) {
        return c.isAttribute() && !c.negated && c.key == CAVE_KEY_ID && c.value != id;
    });
}

vector<Note*> notesByName(const Outline* outline, const string& name)
{
    vector<Note*> notes{};
    for(Note* n:outline->getNotes()) if(n->getName() == name) notes.push_back(n);
    return notes;
}

/**
 * @brief Position among Ns w/ the same name (2/3), empty if the name is unique.
 */
string occurrenceOf(const Outline* outline, const Note* note)
{
    vector<Note*> notes = notesByName(outline, note->getName());
    size_t position =
        static_cast<size_t>(find(notes.begin(), notes.end(), note) - notes.begin());
    return notes.size() < 2
        ? string{}
        : std::to_string(position + 1) + "/" + std::to_string(notes.size());
}

/**
 * @brief N w/ the id of the frame - if external editor copied the N (and its id), then
 * the name decides.
 */
Note* findNoteById(const Outline* outline, const SemanticFrame& frame)
{
    const string id = frame.getAttribute(CAVE_KEY_ID);
    vector<Note*> notes{};
    if(!id.empty() && !isMixed(frame)) {
        for(Note* n:outline->getNotes()) if(n->getId() == id) notes.push_back(n);
    }
    if(notes.size() > 1) {
        const string name = frame.getAttribute(CAVE_KEY_NAME);
        notes.erase(remove_if(notes.begin(), notes.end(), [&name](const Note* n) {
            return n->getName() != name;
        }), notes.end());
    }
    return notes.size() == 1 ? notes[0] : nullptr;
}

/**
 * @brief Fallback: N w/o id (older MindForger, external editor, Markdown repository).
 *
 * The name identifies the N only if there is one such N and one such frame, nothing is
 * guessed.
 */
Note* findNoteByName(
    const Outline* outline,
    const SemanticFrame& frame,
    const vector<const SemanticFrame*>& unmapped)
{
    if(!frame.getAttribute(CAVE_KEY_DETACHED).empty() || isMixed(frame)) {
        return nullptr;
    }
    const string name = frame.getAttribute(CAVE_KEY_NAME);
    const string occurrence = frame.getAttribute(CAVE_KEY_OCCURRENCE);
    auto frames =
        count_if(unmapped.begin(), unmapped.end(), [&](const SemanticFrame* f) {
            return f->getAttribute(CAVE_KEY_NAME) == name
                && f->getAttribute(CAVE_KEY_OCCURRENCE) == occurrence;
        });
    if(frames != 1) {
        return nullptr;
    }
    if(!occurrence.empty()
       && outline->getFormat() == MarkdownDocument::Format::MARKDOWN)
    {
        for(Note* n:outline->getNotes()) {
            if(n->getName() == name && occurrenceOf(outline, n) == occurrence) return n;
        }
        return nullptr;
    }
    vector<Note*> notes = notesByName(outline, name);
    return notes.size() == 1 && notes[0]->getId().empty() ? notes[0] : nullptr;
}

} // anonymous namespace

string CaveOutlineRepresentation::sidecarPath(const string& outlineKey)
{
    size_t slash = outlineKey.find_last_of("/\\");
    size_t dot = outlineKey.find_last_of('.');
    if(dot != string::npos && (slash == string::npos || dot > slash)) {
        return outlineKey.substr(0, dot) + EXTENSION;
    }
    return outlineKey + EXTENSION;
}

bool CaveOutlineRepresentation::isIdentityClaim(const CaveClaim& c)
{
    if(c.negated) return false;
    if(c.isAttribute()) {
        return c.key==CAVE_KEY_ID || c.key==CAVE_KEY_NAME
            || c.key==CAVE_KEY_DETACHED || c.key==CAVE_KEY_OCCURRENCE;
    }
    return c.verb == CAVE_VERB_IS
        && (c.value == CAVE_CLASS_NOTE || c.value == CAVE_CLASS_NOTEBOOK
            || c.value == CAVE_CLASS_ONTOLOGY);
}

void CaveOutlineRepresentation::attach(Outline* outline, vector<SemanticFrame>& frames)
{
    outline->getSemantics() = SemanticFrame{};
    outline->getForeignSemantics().clear();
    for(Note* n:outline->getNotes()) {
        n->getSemantics() = SemanticFrame{};
    }
    normalizeClasses(frames);

    splitMergedNotes(frames);

    // identify frames of O and Ns - ids first, names must not take what belongs to an
    // id
    map<const SemanticFrame*,SemanticFrame*> targets{};
    set<const Note*> attached{};
    vector<const SemanticFrame*> unmapped{};
    auto attachNote = [&](const SemanticFrame* f, Note* note) {
        if(!note || !attached.insert(note).second) {
            return false;
        }
        const string id = f->getAttribute(CAVE_KEY_ID);
        if(note->getId().empty() && !outline->getNoteById(id)) note->setId(id);
        targets[f] = &note->getSemantics();
        return true;
    };
    bool hasNotebook{false};
    for(const SemanticFrame& f:frames) {
        if(f.subject.empty()) {
            continue;
        }
        if(f.isInstanceOf(CAVE_CLASS_NOTEBOOK)) {
            if(!hasNotebook) targets[&f] = &outline->getSemantics();
            hasNotebook = true;
        } else if(
            f.isInstanceOf(CAVE_CLASS_NOTE)
            && !attachNote(&f, findNoteById(outline, f)))
        {
            unmapped.push_back(&f);
        }
    }
    for(const SemanticFrame* f:unmapped) {
        attachNote(f, findNoteByName(outline, *f, unmapped));
    }

    // move claims to O/Ns, keep the rest as foreign frames
    for(SemanticFrame& f:frames) {
        auto t = targets.find(&f);
        if(t != targets.end()) {
            t->second->subject = f.subject;
            for(const CaveClaim& c:f.claims) {
                if(!isIdentityClaim(c)) {
                    t->second->claims.push_back(c);
                } else if(c.isAnnotated()) {
                    t->second->identity.push_back(c);
                }
            }
            t->second->opaque = f.opaque;
        } else if(!f.isEmpty()) {
            // from now on only the id or the user can attach it: N created later is
            // another N
            if(f.isInstanceOf(CAVE_CLASS_NOTE)
               && f.getAttribute(CAVE_KEY_DETACHED).empty())
            {
                f.claims.push_back(CaveClaim::attribute(CAVE_KEY_DETACHED, "true"));
            }
            outline->getForeignSemantics().push_back(f);
        }
    }
}

vector<SemanticFrame> CaveOutlineRepresentation::detach(Outline* outline)
{
    vector<SemanticFrame> frames{};
    for(const SemanticFrame& f:outline->getForeignSemantics()) {
        if(f.subject.empty()) frames.push_back(f);
    }
    const SemanticFrame& os = outline->getSemantics();
    if(!os.subject.empty()) {
        vector<const char*> classes{CAVE_CLASS_NOTEBOOK};
        if(outline->isOntology()) classes.push_back(CAVE_CLASS_ONTOLOGY);
        frames.push_back(identityFrame(os, classes, outline->getName()));
    }
    for(const Note* n:outline->getNotes()) {
        const SemanticFrame& ns = n->getSemantics();
        if(!ns.subject.empty()) {
            frames.push_back(identityFrame(
                ns, {CAVE_CLASS_NOTE}, n->getName(), n->getId(),
                outline->getFormat() == MarkdownDocument::Format::MARKDOWN
                    ? occurrenceOf(outline, n)
                    : ""));
        }
    }
    for(const SemanticFrame& f:outline->getForeignSemantics()) {
        if(!f.subject.empty()) frames.push_back(f);
    }
    return frames;
}

vector<SemanticFrame> CaveOutlineRepresentation::loadFrames(const string& path)
{
    unique_ptr<string> text{isFile(path.c_str()) ? fileToString(path) : nullptr};
    return text ? parseFrames(*text) : vector<SemanticFrame>{};
}

bool CaveOutlineRepresentation::load(Outline* outline)
{
    const string path = sidecarPath(outline->getKey());
    unique_ptr<string> text{isFile(path.c_str()) ? fileToString(path) : nullptr};
    if(!text && isFile(path.c_str())) {
        unreadable.insert(path);
    } else {
        unreadable.erase(path);
    }
    vector<SemanticFrame> frames =
        text ? parseFrames(*text) : vector<SemanticFrame>{};
    attach(outline, frames);
    return any_of(frames.begin(), frames.end(), [](const SemanticFrame& f) {
        return f.isInstanceOf(CAVE_CLASS_ONTOLOGY);
    });
}

bool CaveOutlineRepresentation::save(Outline* outline) const
{
    return save(outline, detach(outline));
}

bool CaveOutlineRepresentation::save(
    Outline* outline, const vector<SemanticFrame>& frames) const
{
    string path = sidecarPath(outline->getKey());
    if(unreadable.count(path)) {
        return false;
    }
    bool hasContent{false};
    for(const SemanticFrame& f:frames) hasContent |= f.hasContent();

    if(!hasContent) {
        if(isFile(path.c_str())) {
            return remove(path.c_str()) == 0;
        }
        return true;
    }
    return stringToFile(path, CaveWriter::to(frames));
}

}
