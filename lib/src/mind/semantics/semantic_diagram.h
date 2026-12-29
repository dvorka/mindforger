/*
 semantic_diagram.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_DIAGRAM_H
#define M8R_SEMANTIC_DIAGRAM_H

#include <string>
#include <vector>

#include "semantics.h"

namespace m8r {

/**
 * @brief UML like diagram of O/N: its attributes, classes and related things.
 *
 * Only facts are in the diagram: neither suggestions nor negations. Claims which use
 * terms of MindForger (IN, LINKS-TO, mf/created, IS mf/note, ...) are collapsed unless
 * asked for, as every O/N has them.
 */
struct SemanticDiagram
{
    // things shown per relationship (and classes), unless all are asked for
    static constexpr size_t MAX_THINGS = 5;

    /**
     * @brief Things related by the same verb.
     */
    struct Relationship
    {
        // incoming: as claimed by the things (thing USES this), not its reverse
        std::string verb;
        bool incoming;
        // claims as seen from the O/N of the diagram
        std::vector<SemanticRow> things;
        // things which are not shown
        size_t more;
    };

    // IS
    std::vector<SemanticRow> classes;
    size_t moreClasses{0};
    std::vector<SemanticRow> attributes;
    // attributes expected by the classes, but not there
    std::vector<SemanticExpectation> missing;
    std::vector<Relationship> relationships;
    // number of claims which are collapsed (or would be)
    size_t generated{0};

    static SemanticDiagram of(
        Semantics& semantics,
        const SemanticTarget& target,
        bool showGenerated,
        bool showAll);
};

}
#endif // M8R_SEMANTIC_DIAGRAM_H
