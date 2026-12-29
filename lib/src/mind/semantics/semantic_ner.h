/*
 semantic_ner.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_NER_H
#define M8R_SEMANTIC_NER_H

#include <map>
#include <set>
#include <string>
#include <vector>

#include "semantics.h"
#include "semantic_suggester.h"

namespace m8r {

/**
 * @brief Text sent to NER at once: name and text of O/N, or a part of a long one.
 */
struct NerPart
{
    SemanticTarget target;
    std::string text;
};

/**
 * @brief O/N whose text has the name of the entity.
 */
struct NerMention
{
    SemanticTarget target;
    // forms of the name as they are written in the text
    std::set<std::string> words;
    // the first line w/ the name
    std::string context;
    // provenance (src:...)
    std::string source;
};

/**
 * @brief Entity proposed to the user: a thing which exists, or a new one.
 */
struct NerEntity
{
    std::string name;
    std::string clazz;
    // existing things of that name - nothing is guessed if there are more of them
    std::vector<std::string> candidates;
    // ID of the new entity
    std::string newId;
    // what it is: one of the candidates or the new entity, empty if not decided yet
    std::string id;
    std::vector<NerMention> mentions;

    bool isDecided() const { return !id.empty(); }
    bool isNew() const { return isDecided() && id == newId; }
};

/**
 * @brief Named entity recognition: instances of the chosen classes in texts of O/Ns.
 *
 * Names which are known are found w/o any model. Other names are found by a model
 * (Wingman now, see SemanticSuggester::nerRequest()) and checked here: words which are
 * not in the text are dropped. Nothing is changed until save(). See
 * skunkworks/semantic-memory/SM_DESIGN.md §24.
 */
class SemanticNer
{
public:
    // long texts are split, small local models have small contexts
    static constexpr size_t PART_CHARS = 6000;
    static constexpr size_t CONTEXT_CHARS = 200;
    static constexpr const char* SOURCE_KNOWN = "src:known-names";

private:
    struct KnownName
    {
        std::vector<std::string> words;
        // Rose is a name, rose is not
        bool capitalized;
        std::string id;
        std::string clazz;
    };

    Semantics& semantics;
    const std::vector<std::string> classes;
    // the first word > names, the longest ones first
    std::map<std::string,std::vector<KnownName>> knownNames;
    // class > its instances
    std::map<std::string,std::map<std::string,std::vector<std::string>>> instances;
    // name > O/Ns of any class
    std::map<std::string,std::vector<std::string>> namedTargets;
    std::set<std::string> freeEntities;
    std::vector<NerEntity> entities;

public:
    explicit SemanticNer(
        Semantics& semantics, const std::vector<std::string>& classes);
    SemanticNer(const SemanticNer&) = delete;
    SemanticNer(const SemanticNer&&) = delete;
    SemanticNer& operator=(const SemanticNer&) = delete;
    SemanticNer& operator=(const SemanticNer&&) = delete;
    ~SemanticNer() = default;

    static std::vector<NerPart> split(const std::vector<SemanticTarget>& targets);

    const std::vector<std::string>& getClasses() const { return classes; }
    const std::vector<NerEntity>& getEntities() const { return entities; }

    /**
     * @brief Find names and aliases of instances of the classes - no model is needed.
     */
    void findKnown(const NerPart& part);
    /**
     * @brief Check what the model found and add it to entities.
     */
    void add(
        const NerPart& part,
        const std::vector<NerFound>& found,
        const std::string& source);
    /**
     * @brief The user corrected the name: it might be a name of another thing.
     */
    void rename(NerEntity& entity, const std::string& name) const;

    /**
     * @brief Save decisions of the user: O/Ns MENTION accepted entities, new entities
     * get their class and name. Rejected ones are never proposed again.
     *
     * @return Os to be saved.
     */
    std::set<Outline*> save(
        const std::vector<NerEntity>& accepted,
        const std::vector<NerEntity>& rejected) const;

private:
    void addMention(
        NerEntity entity, const NerPart& part, const std::string& words,
        const std::string& source);
    /**
     * @brief Find what the entity can be by its name.
     *
     * @param outline O where the name was found.
     */
    void identify(
        NerEntity& entity, const std::string& otherName, const Outline* outline) const;
    std::string newEntityId(
        const std::string& name,
        const std::string& clazz,
        const Outline* outline) const;
    /**
     * @brief Can the thing be meant in the O? If the class is per Notebook, then things
     * of other Os are different ones.
     */
    bool isInScope(
        const std::string& id, const std::string& clazz, const Outline* outline) const;
    bool isInstance(const std::string& id, const std::string& clazz) const;
};

}
#endif // M8R_SEMANTIC_NER_H
