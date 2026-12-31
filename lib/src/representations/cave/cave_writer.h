/*
 cave_writer.h     MindForger thinking notebook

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
#ifndef M8R_CAVE_WRITER_H
#define M8R_CAVE_WRITER_H

#include <string>
#include <vector>

#include "../../model/semantic_frame.h"

namespace m8r {

/**
 * @brief Deterministic writer of the CAVE subset used by MindForger.
 *
 * Frame layout: IS claims, HAS prefix block (2+ attributes), other
 * relationships, verbatim (opaque) lines - see
 * skunkworks/semantic-memory/SM_DESIGN.md §3.2.
 */
class CaveWriter
{
public:
    static constexpr const char* HEADER = "; MindForger semantic memory (CAVE)";
    static constexpr const char* INDENT = "  ";

    CaveWriter() = delete;

    static std::string to(const std::vector<SemanticFrame>& frames);

    /**
     * @brief Claim w/o subject: "key: value ..." for attributes, "VERB object ..." for
     * relationships.
     */
    static std::string toPayload(const CaveClaim& claim);

    /**
     * @brief Complete claim line: "subject VERB ...".
     */
    static std::string toLine(const std::string& subject, const CaveClaim& claim);

    /**
     * @brief Quote value if it would not be read back as it is, a quote in it is
     * doubled.
     */
    static std::string formatValue(const std::string& value);

private:
    static std::string toValueAndQualifiers(const CaveClaim& claim);
    static void appendClaim(
        const std::string& prefix,
        const CaveClaim& claim,
        const std::string& body,
        std::string& out);
};

}
#endif // M8R_CAVE_WRITER_H
