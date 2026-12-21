/*
 semantic_frame.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_FRAME_H
#define M8R_SEMANTIC_FRAME_H

#include <string>
#include <vector>

namespace m8r {

constexpr const auto CAVE_VERB_HAS = "HAS";
constexpr const auto CAVE_VERB_IS = "IS";
constexpr int CAVE_CONFIDENCE_UNSPECIFIED = -1;

// identity claims of O/N frames - generated on write, consumed on read
constexpr const auto CAVE_CLASS_NOTEBOOK = "mf/notebook";
constexpr const auto CAVE_CLASS_NOTE = "mf/note";
constexpr const auto CAVE_KEY_ID = "mf/id";
constexpr const auto CAVE_KEY_NAME = "mf/name";

/**
 * @brief CAVE claim - a single statement about a subject.
 *
 * Either an attribute (subject HAS key: value) or a relationship
 * (subject VERB object). The subject is NOT part of the claim - it
 * is given by the semantic frame which owns the claim.
 *
 * See CAVE_DESIGN.md.
 */
struct CaveClaim
{
    std::string verb;
    bool negated{false};
    // attribute key (verb HAS), empty for relationships
    std::string key;
    // attribute value or relationship object (unquoted)
    std::string value;
    // @context qualifiers w/o leading @ (e.g. src:standup)
    std::vector<std::string> contexts;
    // #tag qualifiers w/o leading # (e.g. topic:auth)
    std::vector<std::string> tags;
    // confidence in % or CAVE_CONFIDENCE_UNSPECIFIED
    int confidence{CAVE_CONFIDENCE_UNSPECIFIED};
    bool important{false};
    std::string comment;
    // verbatim full-line comments directly above the claim
    std::vector<std::string> before;
    // verbatim unparsed indented lines that follow the claim (e.g. WHEN qualifiers)
    std::vector<std::string> after;

    static CaveClaim attribute(const std::string& key, const std::string& value) {
        CaveClaim c{};
        c.verb = CAVE_VERB_HAS;
        c.key = key;
        c.value = value;
        return c;
    }
    static CaveClaim relationship(const std::string& verb, const std::string& object) {
        CaveClaim c{};
        c.verb = verb;
        c.value = object;
        return c;
    }

    bool isAttribute() const { return verb == CAVE_VERB_HAS; }

    bool operator==(const CaveClaim& o) const {
        return verb==o.verb && negated==o.negated && key==o.key && value==o.value
            && contexts==o.contexts && tags==o.tags && confidence==o.confidence
            && important==o.important && comment==o.comment
            && before==o.before && after==o.after;
    }
    bool operator!=(const CaveClaim& o) const { return !(*this == o); }
};

/**
 * @brief Semantic frame - all custom claims of one subject.
 *
 * Each Outline and Note owns its frame. Frames are persisted
 * in the .cave sidecar of the Outline's Markdown file.
 */
struct SemanticFrame
{
    // CAVE ID of the subject; empty if the identity is not assigned yet
    std::string subject;
    std::vector<CaveClaim> claims;
    // verbatim top-level lines which were not parsed (kept and written back)
    std::vector<std::string> opaque;

    bool hasContent() const { return !claims.empty() || !opaque.empty(); }
    bool isEmpty() const { return subject.empty() && !hasContent(); }

    size_t countAttributes() const {
        size_t c{0};
        for(const CaveClaim& claim:claims) if(claim.isAttribute()) c++;
        return c;
    }
    size_t countRelationships() const { return claims.size() - countAttributes(); }

    /**
     * @brief Copy claims w/o identity (used on clone).
     */
    void copyContent(const SemanticFrame& other) {
        claims = other.claims;
        opaque = other.opaque;
    }

    bool operator==(const SemanticFrame& o) const {
        return subject==o.subject && claims==o.claims && opaque==o.opaque;
    }
};

}
#endif // M8R_SEMANTIC_FRAME_H
