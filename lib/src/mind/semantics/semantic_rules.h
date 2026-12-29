/*
 semantic_rules.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_RULES_H
#define M8R_SEMANTIC_RULES_H

#include <map>
#include <string>
#include <vector>

#include "../../model/semantic_frame.h"

namespace m8r {

/**
 * @brief Checkbox list item in a description: "- [x] label https://shop.com".
 */
struct SemanticListItem
{
    std::string label;
    // ' ' todo, 'x' done
    char box{' '};
    // indentation of the item (sub items inherit from the item above)
    size_t indent{0};
    // domains of the web links of the item (incl. continuation lines)
    std::vector<std::string> domains;
};

/**
 * @brief Deterministic extraction rules (L1): no AI, no dependencies.
 *
 * Pure functions - the Semantics facade decides where the extracted claims go.
 */
class SemanticRules
{
public:
    static constexpr const char* STATUS_DONE = "done";
    static constexpr const char* STATUS_TODO = "todo";

    SemanticRules() = delete;

    /**
     * @brief Abbreviation check: uppercase letters of the abbreviation are a
     * subsequence of word initials.
     *
     * "RMSE" / "Root Mean Squared Error" is valid, "Analyst" / "domain" is not.
     */
    static bool isAcronymOf(
        const std::string& abbreviation, const std::string& expansion);

    /**
     * @brief Header grammar of a Note name: "[category] ABBR: Expansion | alias | alias
     * >>>".
     *
     * Returns abbreviation, expansion and alias attributes. Shortcut suffix (>>> or
     * ^^^) is reported w/ base name - "described elsewhere".
     */
    static std::vector<CaveClaim> headerClaims(
        const std::string& name, bool& shortcut, std::string& base);

    /**
     * @brief Web link domains in the text (www. stripped, lowercase).
     */
    static std::vector<std::string> webDomains(const std::string& text);

    /**
     * @brief Checkbox list items of a description.
     */
    static std::vector<SemanticListItem> listItems(
        const std::vector<std::string*>& description);

    /**
     * @brief Class of the label by the keyword dictionary (keyword > class): "prefix:"
     * first, then whole words.
     */
    static std::string categorize(
        const std::string& label, const std::map<std::string, std::string>& keywords);

    /**
     * @brief Documentation of a term from the text of its definition N in the Ontology.
     *
     * The first paragraph is the description, "- value: description" lines describe
     * enum values, HTML comments (hints for the author) are skipped.
     */
    static void termDocumentation(
        const std::vector<std::string*>& text,
        std::string& description,
        std::map<std::string, std::string>& values);
};

}
#endif // M8R_SEMANTIC_RULES_H
