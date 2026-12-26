/*
 cave_parser.h     MindForger thinking notebook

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
#ifndef M8R_CAVE_PARSER_H
#define M8R_CAVE_PARSER_H

#include <string>
#include <vector>

#include "../../model/semantic_frame.h"

namespace m8r {

/**
 * @brief Parser of the CAVE subset used by MindForger (simplified backend).
 *
 * Supported:
 *
 * - single line claims w/ @context, #tag, @ N%, ! and ; comment
 * - prefix block: "subject HAS" followed by indented "key: value" lines
 * - prefix block: "subject VERB" followed by indented objects
 * - continuation: indented "VERB object" inherits the subject of the parent
 * - full-line comments directly above a claim are attached to it
 *
 * Anything else (queries, rules, qualifiers, ...) is kept verbatim
 * so that hand-written content is never lost - see
 * skunkworks/semantic-memory/SM_DESIGN.md §3.2.
 */
class CaveParser
{
public:
    CaveParser() = delete;

    /**
     * @brief Parse .cave text to frames.
     *
     * The first frame has an empty subject - it holds the lines which precede
     * the first claim (header).
     */
    static std::vector<SemanticFrame> parse(const std::string& text);

    /**
     * @brief Parse "key: value [@ctx] [#tag] [@ N%] [!] [; comment]" (quick-add of
     * attribute).
     */
    static bool parseAttribute(const std::string& text, CaveClaim& claim);

    /**
     * @brief Parse "VERB object [@ctx] [#tag] [@ N%] [!] [; comment]" (quick-add of
     * relationship).
     */
    static bool parseRelationship(const std::string& text, CaveClaim& claim);

    /**
     * @brief Parse "subject VERB payload" claim line.
     */
    static bool parseClaim(
        const std::string& line, std::string& subject, CaveClaim& claim);

private:
    static bool parsePayload(
        const std::string& verb, const std::string& text, CaveClaim& claim);
    static bool parseValueAndQualifiers(
        const std::string& text, size_t pos, CaveClaim& claim);
    static bool parseQualifiers(const std::string& text, size_t pos, CaveClaim& claim);
};

}
#endif // M8R_CAVE_PARSER_H
