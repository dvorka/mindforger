/*
 knowledge_graph_layout.h     MindForger thinking notebook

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
#ifndef M8R_KNOWLEDGE_GRAPH_LAYOUT_H
#define M8R_KNOWLEDGE_GRAPH_LAYOUT_H

#include <map>
#include <string>
#include <vector>

#include "knowledge_graph.h"

namespace m8r {

/**
 * @brief Layout of the knowledge graph. Nodes have always the same size, therefore the
 * layout says how many of them fit to the view.
 *
 * Lists (notebooks, notes, tags, ...) are a star: items are in rings around the center.
 *
 * Other graphs are force-directed by magnets and rubber bands:
 *
 * - Magnets push nodes away from each other, boxes of nodes never overlap.
 * - Rubber bands are shorter and stronger for relationships than for links, and for
 *   links than for structure: near means related.
 * - Nodes around the central one are pulled to their side: classes up, incoming
 *   relationships left, outgoing ones right, children down.
 * - Nodes of the same side swap their places if fewer bands cross then: magnets and
 *   bands can't do it, nodes would have to go through each other.
 * - Forces fade out, so that the graph settles and stays.
 *
 * The layout is deterministic. It is calculated by steps, so that the caller can spread
 * them over frames - see skunkworks/semantic-memory/SM_SPIDERS.md.
 */
class KnowledgeGraphLayout
{
public:
    // steps until forces fade out
    static constexpr int COOLING_STEPS = 600;
    // space between boxes
    static constexpr double MARGIN = 14;
    // shown even if the view is too small for them
    static constexpr size_t MIN_NODES = 8;

    struct Point
    {
        double x;
        double y;
    };
    struct Size
    {
        double width;
        double height;
    };

    /**
     * @brief Distance from the center of the box to its border in the (unit) direction.
     */
    static double getReach(const Size& size, double dx, double dy);

private:
    struct Body
    {
        Point position;
        Point velocity;
        Size size;
        // where the node should be from the central one, zero if it does not matter
        Point side;
        bool fixed;
    };
    struct Band
    {
        size_t from;
        size_t to;
        double length;
        double strength;
        // part of the move done by the second node: hubs stay
        double bias;
    };

    std::vector<Body> bodies;
    std::vector<Band> bands;
    // indices of bodies from the left to the right
    std::vector<size_t> sweep;
    // temperature: 1 > 0
    double heat;
    double stretch;
    int untangling;
    // the node to be swapped and the next node to try, 0 if all of them were tried
    size_t swapped;
    size_t candidate;
    // pairs of bands compared so far
    size_t compared;
    // view to fit to, zero if it is not limited
    Size area;
    bool isList;
    // nodes of the list from the center to the border
    std::vector<size_t> order;
    size_t fitting;

public:
    /**
     * @brief Layout of the graph.
     *
     * @param sizes boxes of nodes.
     * @param labelWidths widths of texts on edges - bands are long enough for them.
     * @param known positions of nodes (by key) which are to be kept.
     * @param area size of the view, nodes should not leave it.
     */
    KnowledgeGraphLayout(
        const KnowledgeSubGraph& graph,
        const std::vector<Size>& sizes,
        const std::vector<double>& labelWidths,
        const std::map<std::string,Point>& known = {},
        const Size& area = Size{0, 0});

    /**
     * @brief How many of the first nodes fit to the area?
     */
    size_t countFitting() const { return fitting; }

    /**
     * @brief Move nodes a bit. A dense graph needs more calls for one move, so that the
     * caller can paint between them.
     *
     * @return false if the layout is finished.
     */
    bool step();
    bool isSettled() const;
    /**
     * @brief Make nodes move again.
     */
    void reheat(double heat = 1);

    const Point& getPosition(size_t node) const { return bodies[node].position; }
    /**
     * @brief Put the node somewhere, it stays there.
     */
    void fix(size_t node, const Point& position);
    /**
     * @brief Release all nodes but the central one and place them again.
     */
    void shuffle(unsigned seed);
    /**
     * @brief Change length of all bands, 1 is the default one.
     */
    void setStretch(double stretch);

private:
    void place(
        const KnowledgeSubGraph& graph, const std::map<std::string,Point>& known);
    /**
     * @brief Place nodes of the list to rings.
     *
     * @return number of nodes which fit to the area, others are behind it.
     */
    size_t placeRings();
    bool isFree(size_t node, const Point& position, const std::vector<size_t>& placed)
        const;
    bool isInArea(size_t node, const Point& position) const;
    void applyWalls();
    void applyBands();
    void applyMagnets();
    void applySides();
    /**
     * @brief Swap one node w/ others if it makes fewer bands cross. Every step takes
     * the next node, all of them at once would be slow.
     *
     * @return false if it was interrupted, the next call continues.
     */
    bool uncross();
    bool isSwappable(size_t a, size_t b) const;
    /**
     * @brief Finish the step: remove overlaps and cool down.
     */
    void cool();
    /**
     * @brief Number of crossings of bands which are connected to any of the nodes.
     */
    int countCrossings(size_t a, size_t b) const;
    void sortSweep();
    /**
     * @brief Push overlapping boxes from each other.
     *
     * @return false if there were none.
     */
    bool separate();
};

}
#endif // M8R_KNOWLEDGE_GRAPH_LAYOUT_H
