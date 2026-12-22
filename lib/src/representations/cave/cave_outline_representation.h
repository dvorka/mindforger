/*
 cave_outline_representation.h     MindForger thinking notebook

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
#ifndef M8R_CAVE_OUTLINE_REPRESENTATION_H
#define M8R_CAVE_OUTLINE_REPRESENTATION_H

#include <string>
#include <vector>

#include "../../model/outline.h"
#include "cave_parser.h"
#include "cave_writer.h"

namespace m8r {

/**
 * @brief Semantic data of an Outline stored in the .cave sidecar file (ml.md > ml.cave).
 *
 * This is the (simplified) semantic store of the semantic memory: the whole
 * file is read on O load and rewritten on O save. The production backend
 * replaces this class - see doc-sm/SM_DESIGN.md §3.3.
 *
 * Frames are mapped to Ns by mf/id (stable N id from Markdown metadata),
 * or by mf/name as a fallback. Frames which cannot be mapped are kept
 * as foreign frames of the O and written back unchanged.
 */
class CaveOutlineRepresentation
{
public:
    static constexpr const char* EXTENSION = ".cave";

    static std::string sidecarPath(const std::string& outlineKey);

    /**
     * @brief Load the sidecar of the O (if exists) and attach its frames to O/Ns.
     */
    void load(Outline* outline) const;

    /**
     * @brief Write the sidecar of the O, or delete it if there is nothing to write.
     */
    bool save(Outline* outline) const;

    /**
     * @brief Attach parsed frames to O and its Ns.
     */
    static void attach(Outline* outline, std::vector<SemanticFrame>& frames);

    /**
     * @brief Build frames (including identity claims) of O and its Ns to be written.
     */
    static std::vector<SemanticFrame> detach(Outline* outline);

private:
    static bool isIdentityClaim(const CaveClaim& claim);
};

}
#endif // M8R_CAVE_OUTLINE_REPRESENTATION_H
