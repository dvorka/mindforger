/*
 wikidata.h     MindForger thinking notebook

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
#ifndef M8R_WIKIDATA_H
#define M8R_WIKIDATA_H

#include <map>
#include <string>
#include <vector>

#include "semantics.h"

namespace m8r {

/**
 * @brief Suggestions from Wikidata (https://www.wikidata.org), a public knowledge base:
 * URLs to be read and their JSON in, #suggested claims out.
 *
 * It never connects anywhere: requests are made by the caller, only if the user asks
 * for it. Names of properties and things are English, so that terms are stable.
 */
class Wikidata
{
public:
    // a thing w/ hundreds of claims (a country) can't be reviewed
    static constexpr size_t MAX_CLAIMS = 50;

    struct Item
    {
        std::string id;
        std::string label;
        std::string description;
    };

    struct Claim
    {
        // property, e.g. P31
        std::string property;
        // thing, e.g. Q12, empty if it is a value
        std::string item;
        std::string value;
        // unit of the value, e.g. Q11573 (metre), empty if there is none
        std::string unit;
    };

    Wikidata() = delete;

    /**
     * @brief What to search for: the full name if N is called 'ABBR: Full name'.
     */
    static std::string searchText(const std::string& noteName);
    static std::string searchUrl(const std::string& text);
    static std::vector<Item> parseItems(const std::string& json, std::string& error);

    static std::string claimsUrl(const std::string& item);
    /**
     * @brief Claims which can be used in MindForger: w/o IDs of other databases, media,
     * formulas, housekeeping of Wikimedia projects and obsolete claims.
     */
    static std::vector<Claim> parseClaims(const std::string& json, std::string& error);

    /**
     * @brief Names of properties, things and units of the claims.
     */
    static std::vector<std::string> labelsUrls(const std::vector<Claim>& claims);
    static void parseLabels(
        const std::string& json,
        std::map<std::string,std::string>& labels,
        std::string& error);

    /**
     * @brief Add the claims as suggestions - the ones the thing has, or the user
     * rejected, are skipped.
     *
     * @return O to be saved, nullptr if there is nothing new.
     */
    static Outline* suggest(
        Semantics& semantics,
        const SemanticTarget& target,
        const std::string& item,
        const std::vector<Claim>& claims,
        const std::map<std::string,std::string>& labels);
};

}
#endif // M8R_WIKIDATA_H
