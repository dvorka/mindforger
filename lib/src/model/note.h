/*
 note.h     MindForger thinking notebook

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
#ifndef M8R_NOTE_H_
#define M8R_NOTE_H_

#include <vector>
#include <algorithm>
#include <string>

#include "../definitions.h"
#include "outline.h"
#include "tag.h"
#include "link.h"
#include "semantic_frame.h"
#include "../exceptions.h"

namespace m8r {

class Outline;

// Outline key - resolved O path which may change if the repository is moved
constexpr const auto LINK_NAME_OUTLINE_KEY = "Outline key";
// Outline path - relative O path which can be used to create valid absolute O path on map load
constexpr const auto LINK_NAME_OUTLINE_PATH = "Outline path";
// ^ const in constexpr ensures const value

/**
 * @brief Note - a thought.
 *
 * "COOL" (extensible tags)
 * "IDEA" (extensible type)
 * note "Example"
 *   w/
 * 10% progress
 * 12/24 deadline
 */
class Note : public ThingInTime
{
private:
    static constexpr int FLAG_MASK_POST_DECLARED_SECTION = 1;
    static constexpr int FLAG_MASK_TRAILING_HASHES_SECTION = 1<<1;
    static constexpr int FLAG_MASK_OUTLINE_DESCRIPTOR = 1<<2;

private:
    // parent outline - might be changed on refactoring
    Outline* outline;

    // various format, structure, semantic, ... flags (bit)
    int flags;

    // [0,inf)
    u_int16_t depth;

    // IMPROVE hashset
    std::vector<const Tag*> tags;
    std::vector<Link*> links;
    std::vector<std::string*> description;

    std::string modifiedPretty;
    u_int32_t revision;
    std::string readPretty;
    u_int32_t reads;

    u_int8_t progress;
    time_t deadline;

    // stable N identifier unique within O (Crockford Base32), empty if not assigned
    std::string id;
    // custom semantic claims (attributes and relationships) of this N
    SemanticFrame semantics;

    /*
     * Transient fields
     */

    int aiAaMatrixIndex;

public:
    // suffix of Shortcut Note name
    static constexpr const char* SHORTCUT_SUFFIX = ">>>";

    Note() = delete;
    explicit Note(Outline* outline);
    explicit Note(const Note&);
    Note(const Note&&) = delete;
    Note& operator=(const Note&) = delete;
    Note& operator=(const Note&&) = delete;
    void clear();
    virtual ~Note();

    void completeProperties(const time_t outlineModificationTime);
    void checkAndFixProperties();

    virtual std::string& getKey() override;

    /**
     * @brief Return GitHub compatible mangled name to ensure compatiblity between GitHub and MindForger # links.
     *
     * See also https://github.com/dvorka/trainer/blob/master/markdow/section-links-mangling.md
     */
    std::string getMangledName() const { return mangleName(name); }
    static std::string mangleName(const std::string& name);
    /**
     * @brief Is it a Shortcut Note ("X >>>") i.e. is X described elsewhere?
     */
    bool isShortcut() const { return isShortcutName(name); }
    static bool isShortcutName(const std::string& name);
    time_t getDeadline() const;
    void setDeadline(time_t deadline);
    u_int16_t getDepth() const;
    void setDepth(u_int16_t depth);
    virtual void setModified() override;
    virtual void setModified(time_t modified) override;
    void makeModified();
    const std::string& getModifiedPretty() const;
    void setModifiedPretty();
    void setModifiedPretty(const std::string& modifiedPretty);
    std::string& getOutlineKey() const;
    u_int8_t getProgress() const;
    void setProgress(u_int8_t progress);
    time_t getRead() const;
    void setRead(time_t read);
    void makeRead();
    const std::string& getReadPretty() const;
    void setReadPretty();
    void setReadPretty(const std::string& readPretty);
    u_int32_t getReads() const;
    void setReads(u_int32_t reads);
    u_int32_t getRevision() const;
    void setRevision(u_int32_t revision);
    void incRevision();
    void incReads() { reads++; }
    const Tag* getPrimaryTag() const;
    const std::vector<const Tag*>* getTags() const;
    void addTag(const Tag* tag);
    void setTag(const Tag* tag);
    void setTags(const std::vector<const Tag*>* tags);
    bool hasTag(const Tag* tag) const {
        if(std::find(tags.begin(), tags.end(), tag) == tags.end()) {
            return false;
        } else {
            return true;
        }
    }
    bool hasTagStrings(std::vector<std::string>& filterTags) {
        return Tag::hasTagStrings(this->tags, filterTags);
    }
    // IMPROVE: consolidate ^v methods (iterator parameter, vector version removal)
    bool hasTagStrings(std::set<std::string>& filterTags) {
        return Tag::hasTagStrings(this->tags, filterTags);
    }
    void addName(const std::string& s);
    const std::vector<std::string*>& getDescription() const;
    std::string getDescriptionAsString(const std::string& separator="\n") const;
    /**
     * @brief Get size of the description in bytes (UTF-8) w/ new lines i.e. size
     * of getDescriptionAsString() w/o building the string.
     */
    size_t getDescriptionSize() const;
    void setDescription(const std::vector<std::string*>& description);
    void moveDescription(std::vector<std::string*>& target);
    void clearDescription();
    void addDescription(const std::vector<std::string*>& d);
    void addDescriptionLine(std::string *line);
    Outline* getOutline() const;
    void setOutline(Outline* outline);

    void addLink(Link* link);
    const std::vector<Link*>& getLinks() const { return links; }
    Link* getLinkByName(const std::string& name) const;
    size_t getLinksCount() const { return links.size(); }
    void clearLinks() {
        for(auto l:links) { delete l; }
        links.clear();
    }

    const std::string& getId() const { return id; }
    void setId(const std::string& id) { this->id = id; }
    SemanticFrame& getSemantics() { return semantics; }
    const SemanticFrame& getSemantics() const { return semantics; }

    void promote();
    void demote();

    void setPostDeclaredSection() { flags |= FLAG_MASK_POST_DECLARED_SECTION; }
    bool isPostDeclaredSection() const { return flags & FLAG_MASK_POST_DECLARED_SECTION; }
    void setTrailingHashesSection() { flags |= FLAG_MASK_TRAILING_HASHES_SECTION; }
    bool isTrailingHashesSection() const { return flags & FLAG_MASK_TRAILING_HASHES_SECTION; }
    /**
     * @brief Auxiliary Note which represents name and description of its Outline,
     * e.g. in FTS or in organizers.
     */
    void setOutlineDescriptor() { flags |= FLAG_MASK_OUTLINE_DESCRIPTOR; }
    bool isOutlineDescriptor() const { return flags & FLAG_MASK_OUTLINE_DESCRIPTOR; }

    void makeDirty();

    bool isReadOnly() const;

    int getAiAaMatrixIndex() const { return aiAaMatrixIndex; }
    void setAiAaMatrixIndex(int i) { aiAaMatrixIndex = i; }
};

} // m8r namespace

#endif /* M8R_NOTE_H_ */
