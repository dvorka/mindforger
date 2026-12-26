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

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace m8r {

constexpr const auto CAVE_VERB_HAS = "HAS";
constexpr const auto CAVE_VERB_IS = "IS";
constexpr int CAVE_CONFIDENCE_UNSPECIFIED = -1;
// CAVE convention for machine suggestions (cave suggest-alias)
constexpr const auto CAVE_TAG_SUGGESTED = "suggested";

// identity claims of O/N frames - generated on write, consumed on read
constexpr const auto CAVE_CLASS_NOTEBOOK = "mf/notebook";
constexpr const auto CAVE_CLASS_NOTE = "mf/note";
// "X >>>" - derived from the name, never persisted
constexpr const auto CAVE_CLASS_SHORTCUT_NOTE = "mf/shortcut-note";
// Notebook w/ the mindforger-ontology tag
constexpr const auto CAVE_CLASS_ONTOLOGY = "mf/ontology";
constexpr const auto CAVE_KEY_ID = "mf/id";
constexpr const auto CAVE_KEY_NAME = "mf/name";
// N w/ this frame was not found - the frame is never attached by the name only
constexpr const auto CAVE_KEY_DETACHED = "mf/detached";
// Markdown repository can't save N ids: 2/3 is the second of three Ns w/ the same name
constexpr const auto CAVE_KEY_OCCURRENCE = "mf/occurrence";
// classes of definition frames (Ontology Ns)
constexpr const auto CAVE_CLASS_VERB = "mf/verb";
constexpr const auto CAVE_CLASS_ATTRIBUTE = "mf/attribute";
constexpr const auto CAVE_CLASS_CLASS = "mf/class";
// root N of a tree of classes: its descendants are classes w/o definition frames
constexpr const auto CAVE_CLASS_TAXONOMY = "mf/taxonomy";

/**
 * @brief CAVE claim - a single statement about a subject.
 *
 * Either an attribute (subject HAS key: value) or a relationship
 * (subject VERB object). The subject is NOT part of the claim - it
 * is given by the semantic frame which owns the claim.
 *
 * See skunkworks/semantic-memory/SM_DESIGN.md.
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
    /**
     * @brief Has the claim anything but the statement itself: qualifiers, comments or
     * unparsed lines?
     */
    bool isAnnotated() const {
        return !contexts.empty() || !tags.empty()
            || confidence != CAVE_CONFIDENCE_UNSPECIFIED || important
            || !comment.empty() || !before.empty() || !after.empty();
    }

    bool hasTag(const std::string& tag) const {
        return std::find(tags.begin(), tags.end(), tag) != tags.end();
    }
    /**
     * @brief Machine suggestion waiting for review - not a fact until accepted.
     */
    bool isSuggested() const { return hasTag(CAVE_TAG_SUGGESTED); }
    /**
     * @brief The suggestion becomes a fact: #suggested and confidence are dropped,
     * @src: stays (provenance).
     */
    void accept() {
        tags.erase(
            std::remove(tags.begin(), tags.end(), std::string{CAVE_TAG_SUGGESTED}),
            tags.end());
        confidence = CAVE_CONFIDENCE_UNSPECIFIED;
    }
    /**
     * @brief The suggestion is false: CAVE negation, which blocks the same suggestion
     * from any source.
     */
    void reject() {
        accept();
        negated = true;
    }
    /**
     * @brief Same statement (subject aside) regardless of qualifiers - used to match
     * rejections.
     */
    bool isSameStatement(const CaveClaim& o) const {
        return verb==o.verb && key==o.key && value==o.value;
    }
    /**
     * @brief Contexts w/o the provenance (@src:) - who says it does not make another
     * fact.
     */
    std::set<std::string> getScope() const {
        std::set<std::string> scope{};
        for(const std::string& c:contexts)
            if(c.compare(0, 4, "src:") != 0) scope.insert(c);
        return scope;
    }
    /**
     * @brief The same fact in the same contexts - to have both of them makes no sense.
     */
    bool isDuplicateOf(const CaveClaim& o) const {
        return isSameStatement(o) && negated==o.negated && getScope()==o.getScope();
    }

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
    // identity claims (mf/id, mf/name, ...) of O/N w/ comments, qualifiers or unparsed
    // lines of the user
    std::vector<CaveClaim> identity;

    bool hasContent() const
    { return !claims.empty() || !opaque.empty() || !identity.empty(); }
    /**
     * @brief Definition of a verb, attribute or class (Ontology N).
     */
    bool isDefinition() const {
        return std::any_of(claims.begin(), claims.end(), [](const CaveClaim& c) {
            return c.verb == CAVE_VERB_IS && !c.negated
                && (c.value == CAVE_CLASS_VERB || c.value == CAVE_CLASS_ATTRIBUTE
                    || c.value == CAVE_CLASS_CLASS);
        });
    }
    bool isEmpty() const { return subject.empty() && !hasContent(); }
    bool isInstanceOf(const std::string& clazz) const {
        return std::any_of(claims.begin(), claims.end(), [&clazz](const CaveClaim& c) {
            return c.verb == CAVE_VERB_IS && !c.negated && c.value == clazz;
        });
    }
    /**
     * @brief Value of the attribute, empty if there is none.
     */
    std::string getAttribute(const std::string& key) const {
        for(const CaveClaim& c:claims)
            if(c.isAttribute() && !c.negated && c.key == key) return c.value;
        return std::string{};
    }
    /**
     * @brief Frame of O/N which is not attached to it (kept among foreign frames).
     */
    bool isDetached() const
    { return isInstanceOf(CAVE_CLASS_NOTE) || isInstanceOf(CAVE_CLASS_NOTEBOOK); }

    size_t countAttributes() const {
        size_t c{0};
        for(const CaveClaim& claim:claims) if(claim.isAttribute()) c++;
        return c;
    }
    size_t countRelationships() const { return claims.size() - countAttributes(); }

    /**
     * @brief True if the frame says the statement is false (rejected suggestion or
     * negated claim).
     */
    bool rejects(const CaveClaim& claim) const {
        for(const CaveClaim& c:claims)
            if(c.negated && c.isSameStatement(claim)) return true;
        return false;
    }

    /**
     * @brief Add claims which the frame does not have yet.
     */
    void addClaims(const std::vector<CaveClaim>& others) {
        for(const CaveClaim& c:others) {
            if(std::find(claims.begin(), claims.end(), c) == claims.end())
                claims.push_back(c);
        }
    }
    /**
     * @brief Copy claims w/o identity (used on clone).
     */
    void copyContent(const SemanticFrame& other) {
        claims = other.claims;
        opaque = other.opaque;
    }

    bool operator==(const SemanticFrame& o) const {
        return subject == o.subject && claims == o.claims && opaque == o.opaque
            && identity == o.identity;
    }
};

}
#endif // M8R_SEMANTIC_FRAME_H
