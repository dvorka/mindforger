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

#include <cstdio>
#include <map>
#include <memory>

#include "../../gear/file_utils.h"
#include "../../mind/semantics/cave_id.h"

namespace m8r {

using namespace std;

namespace {

const CaveClaim* findClaim(const SemanticFrame& frame, const string& verb, const string& keyOrValue)
{
    for(const CaveClaim& c:frame.claims) {
        if(c.verb==verb && !c.negated && (c.isAttribute() ? c.key==keyOrValue : c.value==keyOrValue)) {
            return &c;
        }
    }
    return nullptr;
}

string attributeValue(const SemanticFrame& frame, const string& key)
{
    const CaveClaim* c = findClaim(frame, CAVE_VERB_HAS, key);
    return c ? c->value : string{};
}

SemanticFrame identityFrame(const SemanticFrame& frame, const char* clazz, const string& name, const string& id)
{
    SemanticFrame f{};
    f.subject = frame.subject;
    f.claims.push_back(CaveClaim::relationship(CAVE_VERB_IS, clazz));
    f.claims.push_back(CaveClaim::attribute(CAVE_KEY_NAME, name));
    if(!id.empty()) {
        f.claims.push_back(CaveClaim::attribute(CAVE_KEY_ID, id));
    }
    f.claims.insert(f.claims.end(), frame.claims.begin(), frame.claims.end());
    f.opaque = frame.opaque;
    return f;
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
           && !findClaim(f, CAVE_VERB_IS, CAVE_CLASS_NOTE)
           && !findClaim(f, CAVE_VERB_IS, CAVE_CLASS_NOTEBOOK)
           && f.subject.find('/') == string::npos)
        {
            f.subject = CaveId::classId(f.subject);
        }
    }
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
    if(c.isAttribute()) return c.key==CAVE_KEY_ID || c.key==CAVE_KEY_NAME;
    return c.verb==CAVE_VERB_IS && (c.value==CAVE_CLASS_NOTE || c.value==CAVE_CLASS_NOTEBOOK);
}

void CaveOutlineRepresentation::attach(Outline* outline, vector<SemanticFrame>& frames)
{
    outline->getSemantics() = SemanticFrame{};
    outline->getForeignSemantics().clear();
    for(Note* n:outline->getNotes()) {
        n->getSemantics() = SemanticFrame{};
    }
    normalizeClasses(frames);

    // pass 1: identify frames of O and Ns
    map<string,SemanticFrame*> targets{};
    for(SemanticFrame& f:frames) {
        if(f.subject.empty()) {
            continue;
        }
        SemanticFrame* target{nullptr};
        if(findClaim(f, CAVE_VERB_IS, CAVE_CLASS_NOTEBOOK)) {
            if(outline->getSemantics().subject.empty()) {
                target = &outline->getSemantics();
            }
        } else if(findClaim(f, CAVE_VERB_IS, CAVE_CLASS_NOTE)) {
            string id = attributeValue(f, CAVE_KEY_ID);
            Note* note = outline->getNoteById(id);
            if(!note) {
                // fallback: N id lost (older MF version, external editor, Markdown repository)
                string name = attributeValue(f, CAVE_KEY_NAME);
                for(Note* n:outline->getNotes()) {
                    if(n->getName()==name && n->getSemantics().subject.empty() && (n->getId().empty() || n->getId()==id)) {
                        note = n;
                        break;
                    }
                }
            }
            if(note && note->getSemantics().subject.empty()) {
                target = &note->getSemantics();
                if(note->getId().empty()) {
                    note->setId(id);
                }
            }
        }
        if(target) {
            target->subject = f.subject;
            targets[f.subject] = target;
        }
    }

    // pass 2: move claims to O/Ns, keep the rest as foreign frames
    for(SemanticFrame& f:frames) {
        auto t = targets.find(f.subject);
        if(!f.subject.empty() && t != targets.end()) {
            for(CaveClaim& c:f.claims) {
                if(!isIdentityClaim(c)) t->second->claims.push_back(c);
            }
            t->second->opaque.insert(t->second->opaque.end(), f.opaque.begin(), f.opaque.end());
        } else if(!f.isEmpty() && (!f.subject.empty() || !f.opaque.empty())) {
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
        frames.push_back(identityFrame(os, CAVE_CLASS_NOTEBOOK, outline->getName(), ""));
    }
    for(const Note* n:outline->getNotes()) {
        const SemanticFrame& ns = n->getSemantics();
        if(!ns.subject.empty()) {
            frames.push_back(identityFrame(ns, CAVE_CLASS_NOTE, n->getName(), n->getId()));
        }
    }
    for(const SemanticFrame& f:outline->getForeignSemantics()) {
        if(!f.subject.empty()) frames.push_back(f);
    }
    return frames;
}

void CaveOutlineRepresentation::load(Outline* outline) const
{
    string path = sidecarPath(outline->getKey());
    if(isFile(path.c_str())) {
        unique_ptr<string> text{fileToString(path)};
        if(text) {
            vector<SemanticFrame> frames = CaveParser::parse(*text);
            attach(outline, frames);
        }
    }
}

bool CaveOutlineRepresentation::save(Outline* outline) const
{
    string path = sidecarPath(outline->getKey());
    vector<SemanticFrame> frames = detach(outline);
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
