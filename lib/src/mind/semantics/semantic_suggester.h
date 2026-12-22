/*
 semantic_suggester.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_SUGGESTER_H
#define M8R_SEMANTIC_SUGGESTER_H

#include <set>
#include <string>
#include <vector>

#include "semantics.h"
#include "../ai/llm/wingman.h"

namespace m8r {

/**
 * @brief Machine suggestions (L2/L3) by a Wingman LLM: prompt + JSON schema in, validated #suggested claims out.
 *
 * The answer is constrained to closed sets (enum values, classes) - small local models on CPU are only
 * reliable when they pick, not when they write (doc-sm/SM_ONTO_MODELING.md §5, §6). Suggestions carry provenance
 * (@src:<model>) and no confidence: self-reported confidence is not a probability (MD16).
 * Wingman is called by the caller (asynchronously in the app).
 */
class SemanticSuggester
{
public:
    static constexpr const char* UNKNOWN = "unknown";
    // items per request: shared prefix (classes) + short output keeps CPU inference fast
    static constexpr size_t ITEMS_PER_REQUEST = 25;
    static constexpr size_t DESCRIPTION_CHARS = 1500;

    SemanticSuggester() = delete;

    /**
     * @brief Missing enum attributes (class template) of the O/N which can be suggested.
     */
    static std::vector<std::string> suggestableKeys(Semantics& semantics, const SemanticTarget& target);

    /**
     * @brief Request suggesting values of the missing enum attributes - empty prompt if nothing to suggest.
     */
    static CommandWingmanChat missingValuesRequest(Semantics& semantics, const SemanticTarget& target);

    /**
     * @brief Validate the answer and add the values as suggestions.
     *
     * @return Os to be saved.
     */
    static std::set<Outline*> applyMissingValues(
        Semantics& semantics, const SemanticTarget& target, const CommandWingmanChat& answered, const std::string& model);

    /**
     * @brief Categories to classify list items into: classes w/ keywords (the user's dictionary).
     */
    static std::vector<std::string> categories(Semantics& semantics);

    /**
     * @brief List items of the O w/o a category (and not rejected) - candidates for classification.
     */
    static std::vector<SemanticItem> uncategorized(Semantics& semantics, Outline* outline);

    /**
     * @brief Request classifying the items (at most ITEMS_PER_REQUEST) into the categories.
     */
    static CommandWingmanChat classifyRequest(
        Semantics& semantics, const std::vector<SemanticItem>& items, const std::vector<std::string>& categories);

    static std::set<Outline*> applyClassification(
        Semantics& semantics, const std::vector<SemanticItem>& items, const CommandWingmanChat& answered, const std::string& model);

private:
    static std::string source(const std::string& model);
    static std::string description(const std::vector<std::string*>& lines);
    static std::string termHint(const SemanticTerm* term);
};

}
#endif // M8R_SEMANTIC_SUGGESTER_H
