/*
 knowledge_graph_layout.cpp     MindForger thinking notebook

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
#include "knowledge_graph_layout.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace m8r {

using namespace std;

namespace {

using Point = KnowledgeGraphLayout::Point;
using Size = KnowledgeGraphLayout::Size;

constexpr double PI = 3.14159265358979323846;

constexpr double COLD = 0.001;
constexpr double FRICTION = 0.6;
constexpr double MAGNET_STRENGTH = 900;
// farther nodes do not feel the magnet: its cost does not grow w/ size of the graph
constexpr double MAGNET_REACH = 420;
constexpr double SIDE_STRENGTH = 0.04;
constexpr double SIDE_DISTANCE = 260;
// nodes of the same side are spread over the angle
constexpr double SIDE_ANGLE = PI/2;
constexpr double LABEL_SPACE = 50;
constexpr int MAX_UNTANGLING = 300;
// bands are uncrossed when nodes are almost in place, but still can adapt to the swap
constexpr double UNCROSS_FROM = 0.5;
constexpr double UNCROSS_TO = 0.02;
// compared pairs of bands in one step (~2 ms) and in total (~0.5 s): a dense graph has
// to settle soon too, its bands can't be untangled anyway
constexpr size_t MAX_COMPARED = 500000;
constexpr size_t MAX_COMPARED_TOTAL = 100000000;
// part of the area which can be covered by nodes, the rest is for lines and labels
constexpr double MAX_COVERED = 0.3;

constexpr double FIRST_RING = 90;
constexpr double NEXT_RING = 56;
// distance of places tried on the ring
constexpr double RING_STEP = 10;
constexpr double DEFAULT_ASPECT = 1.5;

double bandLength(KnowledgeGraphEdgeKind kind)
{
    switch(kind) {
    case KnowledgeGraphEdgeKind::RELATIONSHIP: return 70;
    case KnowledgeGraphEdgeKind::TAXONOMY: return 70;
    case KnowledgeGraphEdgeKind::LINK: return 110;
    default: return 150;
    }
}

double bandStrength(KnowledgeGraphEdgeKind kind)
{
    switch(kind) {
    case KnowledgeGraphEdgeKind::RELATIONSHIP: return 0.9;
    case KnowledgeGraphEdgeKind::TAXONOMY: return 0.7;
    case KnowledgeGraphEdgeKind::LINK: return 0.5;
    default: return 0.25;
    }
}

/**
 * @brief Side of the central node where the neighbor belongs - as in the Map.
 */
Point sideOf(const KnowledgeGraphEdge& edge)
{
    const bool outgoing = edge.from == 0 ? edge.pointsToEnd() : edge.pointsToStart();
    switch(edge.getKind()) {
    case KnowledgeGraphEdgeKind::TAXONOMY:
        return outgoing ? Point{0, -1} : Point{0, 1};
    case KnowledgeGraphEdgeKind::STRUCTURE:
        // parents are above, but classes have the top
        return outgoing ? Point{0, 1} : Point{-0.7, -0.7};
    default:
        return outgoing ? Point{1, 0} : Point{-1, 0};
    }
}

/**
 * @brief Is c on the left (> 0) or on the right (< 0) of the line from a to b?
 */
double sideOfLine(const Point& a, const Point& b, const Point& c)
{
    return (b.x - a.x)*(c.y - a.y) - (b.y - a.y)*(c.x - a.x);
}

bool isCrossing(const Point& a, const Point& b, const Point& c, const Point& d)
{
    return sideOfLine(a, b, c)*sideOfLine(a, b, d) < 0
        && sideOfLine(c, d, a)*sideOfLine(c, d, b) < 0;
}

} // anonymous namespace

double KnowledgeGraphLayout::getReach(const Size& size, double dx, double dy)
{
    const double x = abs(dx) > 1e-9 ? size.width/2/abs(dx) : HUGE_VAL;
    const double y = abs(dy) > 1e-9 ? size.height/2/abs(dy) : HUGE_VAL;
    return min(x, y);
}

KnowledgeGraphLayout::KnowledgeGraphLayout(
    const KnowledgeSubGraph& graph,
    const vector<Size>& sizes,
    const vector<double>& labelWidths,
    const map<string,Point>& known,
    const Size& area)
    : heat{1},
      stretch{1},
      untangling{0},
      swapped{0},
      candidate{0},
      compared{0},
      area(area),
      isList{!graph.nodes.empty() && graph.nodes[0].isCore()},
      fitting{sizes.size()}
{
    for(const Size& size:sizes) {
        bodies.push_back(Body{{0, 0}, {0, 0}, size, {0, 0}, false});
        sweep.push_back(sweep.size());
    }
    if(bodies.empty()) return;
    bodies[0].fixed = true;
    if(isList) {
        order = sweep;
        // what is not shown must be easy to find: it is next to the center
        stable_partition(order.begin() + 1, order.end(), [&graph](size_t i) {
            return graph.nodes[i].type == KnowledgeGraphNodeType::MORE;
        });
        fitting = placeRings();
        return;
    }

    double free = area.width*area.height*MAX_COVERED;
    for(size_t i=0; free > 0 && i<sizes.size(); i++) {
        free -= (sizes[i].width + MARGIN)*(sizes[i].height + MARGIN);
        if(free <= 0) fitting = min(max(i, size_t{MIN_NODES}), sizes.size());
    }

    vector<size_t> degrees(bodies.size(), 0);
    for(const KnowledgeGraphEdge& e:graph.edges) {
        degrees[e.from]++;
        degrees[e.to]++;
    }
    for(size_t i=0; i<graph.edges.size(); i++) {
        const KnowledgeGraphEdge& e = graph.edges[i];
        const double from = degrees[e.from], to = degrees[e.to];
        const double label = labelWidths[i] > 0 ? labelWidths[i] + LABEL_SPACE : 0;
        bands.push_back(
            Band{
                e.from, e.to, max(bandLength(e.getKind()), label),
                bandStrength(e.getKind())/min(from, to), from/(from + to)});
        if(!e.from || !e.to) bodies[max(e.from, e.to)].side = sideOf(e);
    }
    place(graph, known);
}

void KnowledgeGraphLayout::place(
    const KnowledgeSubGraph& graph, const map<string,Point>& known)
{
    auto central = known.find(graph.nodes[0].getKey());
    const Point center = central == known.end() ? Point{0, 0} : central->second;
    // side > number of its nodes
    map<pair<double,double>,int> counts{}, placed{};
    for(const Body& b:bodies) counts[{b.side.x, b.side.y}]++;
    for(size_t i=0; i<bodies.size(); i++) {
        Body& b = bodies[i];
        auto position = known.find(graph.nodes[i].getKey());
        if(position != known.end()) {
            b.position = position->second;
            continue;
        }
        if(!i) {
            b.position = center;
            continue;
        }
        const bool anywhere = !b.side.x && !b.side.y;
        const pair<double,double> side{b.side.x, b.side.y};
        const double part = (placed[side]++ + 0.5)/counts[side];
        const double angle = anywhere
            ? 2*PI*part
            : atan2(b.side.y, b.side.x) + (part - 0.5)*SIDE_ANGLE;
        b.position = Point{
            center.x + cos(angle)*SIDE_DISTANCE, center.y + sin(angle)*SIDE_DISTANCE};
    }
}

size_t KnowledgeGraphLayout::placeRings()
{
    const Point center = bodies[0].position;
    bool isLimited = area.width > 0 && area.height > 0;
    // rings w/o a width would have no places: nodes would be placed forever
    const double aspect = isLimited ? area.width/area.height : DEFAULT_ASPECT;
    // nodes put somewhere by the user stay there
    vector<size_t> placed{}, waiting{};
    for(size_t i:order) (bodies[i].fixed ? placed : waiting).push_back(i);

    size_t fits = bodies.size();
    size_t next{0};
    for(int ring=0; next<waiting.size(); ring++) {
        const double ry = (FIRST_RING + ring*NEXT_RING)*stretch, rx = ry*aspect;
        if(isLimited && ry > area.height*max(stretch, 1.0)) {
            // there is nothing but corners: the rest is placed behind the view
            fits = max(placed.size(), size_t{MIN_NODES});
            isLimited = false;
        }
        auto positionAt = [&](double part) {
            const double angle = 2*PI*part - PI/2;
            return Point{center.x + cos(angle)*rx, center.y + sin(angle)*ry};
        };
        auto isPlace = [&](size_t node, const Point& p) {
            return isFree(node, p, placed) && (!isLimited || isInArea(node, p));
        };

        const size_t first = next, placedBefore = placed.size();
        const int places = static_cast<int>(2*PI*rx/RING_STEP);
        for(int i=0; i<places && next<waiting.size(); i++) {
            const Point p = positionAt(static_cast<double>(i)/places);
            if(!isPlace(waiting[next], p)) continue;
            bodies[waiting[next]].position = p;
            placed.push_back(waiting[next++]);
        }
        if(next < waiting.size()) continue;

        // the last ring is not full: spread its nodes all around if it is possible
        const vector<size_t> packed{placed.begin() + placedBefore, placed.end()};
        vector<Point> packedPositions{};
        for(size_t node:packed) packedPositions.push_back(bodies[node].position);
        placed.resize(placedBefore);
        for(size_t i=0; i<packed.size(); i++) {
            const Point p = positionAt(static_cast<double>(i)/(next - first));
            if(!isPlace(packed[i], p)) {
                for(size_t j=0; j<packed.size(); j++) {
                    bodies[packed[j]].position = packedPositions[j];
                }
                break;
            }
            bodies[packed[i]].position = p;
            placed.push_back(packed[i]);
        }
    }
    return min(fits, bodies.size());
}

bool KnowledgeGraphLayout::isFree(
    size_t node, const Point& position, const vector<size_t>& placed) const
{
    const Size& size = bodies[node].size;
    return none_of(placed.begin(), placed.end(), [&](size_t i) {
        const Body& b = bodies[i];
        return abs(b.position.x - position.x) < (b.size.width + size.width)/2 + MARGIN
            && abs(b.position.y - position.y)
                < (b.size.height + size.height)/2 + MARGIN;
    });
}

bool KnowledgeGraphLayout::isInArea(size_t node, const Point& position) const
{
    const Body& b = bodies[node];
    const Point& center = bodies[0].position;
    const double scale = max(stretch, 1.0);
    return abs(position.x - center.x) + b.size.width/2 + MARGIN <= area.width/2*scale
        && abs(position.y - center.y) + b.size.height/2 + MARGIN
            <= area.height/2*scale;
}

bool KnowledgeGraphLayout::isSettled() const
{
    // the list is placed at once
    if(isList) return true;
    return heat < COLD && untangling >= MAX_UNTANGLING;
}

bool KnowledgeGraphLayout::step()
{
    if(isSettled() || bodies.empty()) {
        return false;
    }
    sortSweep();
    if(heat < COLD) {
        // forces are gone, remaining overlaps are removed
        untangling = separate() ? untangling + 1 : MAX_UNTANGLING;
        return !isSettled();
    }

    if(candidate) {
        if(uncross()) cool();
        return true;
    }

    applyBands();
    applyMagnets();
    applySides();
    for(Body& b:bodies) {
        if(b.fixed) {
            // bands use the velocity: the one of a node which does not move is 0
            b.velocity = Point{0, 0};
            continue;
        }
        b.velocity = Point{b.velocity.x*FRICTION, b.velocity.y*FRICTION};
        b.position.x += b.velocity.x;
        b.position.y += b.velocity.y;
    }
    applyWalls();
    if(heat >= UNCROSS_FROM || heat <= UNCROSS_TO || uncross()) cool();
    return true;
}

void KnowledgeGraphLayout::cool()
{
    sortSweep();
    separate();
    heat *= pow(COLD, 1.0/COOLING_STEPS);
}

void KnowledgeGraphLayout::reheat(double heat)
{
    this->heat = max(this->heat, heat);
    untangling = 0;
}

void KnowledgeGraphLayout::fix(size_t node, const Point& position)
{
    bodies[node].position = position;
    bodies[node].velocity = Point{0, 0};
    bodies[node].fixed = true;
}

void KnowledgeGraphLayout::shuffle(unsigned seed)
{
    // distributions of the standard library differ by platform
    mt19937 random{seed};
    auto next = [&random]() { return random()/4294967296.0; };
    const Point center = bodies.empty() ? Point{0, 0} : bodies[0].position;
    for(size_t i=1; i<bodies.size(); i++) {
        const double angle = 2*PI*next();
        const double distance = SIDE_DISTANCE*(0.5 + next());
        bodies[i].position = Point{
            center.x + cos(angle)*distance, center.y + sin(angle)*distance};
        bodies[i].velocity = Point{0, 0};
        bodies[i].fixed = false;
    }
    candidate = compared = 0;
    if(isList) {
        for(size_t i=1; i<order.size(); i++) {
            swap(order[i], order[1 + static_cast<size_t>(next()*i)]);
        }
        placeRings();
    }
    reheat();
}

void KnowledgeGraphLayout::setStretch(double stretch)
{
    this->stretch = stretch;
    if(isList) placeRings();
    reheat(0.5);
}

void KnowledgeGraphLayout::applyWalls()
{
    if(area.width <= 0 || area.height <= 0) return;
    const Point& center = bodies[0].position;
    // stretched graph is bigger on purpose
    const double scale = max(stretch, 1.0);
    for(Body& b:bodies) {
        if(b.fixed) continue;
        const double x =
            max(0.0, area.width/2*scale - b.size.width/2 - MARGIN);
        const double y =
            max(0.0, area.height/2*scale - b.size.height/2 - MARGIN);
        b.position.x = min(max(b.position.x, center.x - x), center.x + x);
        b.position.y = min(max(b.position.y, center.y - y), center.y + y);
    }
}

void KnowledgeGraphLayout::applyBands()
{
    for(const Band& band:bands) {
        Body& a = bodies[band.from];
        Body& b = bodies[band.to];
        double dx = b.position.x + b.velocity.x - a.position.x - a.velocity.x;
        double dy = b.position.y + b.velocity.y - a.position.y - a.velocity.y;
        double distance = sqrt(dx*dx + dy*dy);
        if(distance < 1e-9) {
            // nodes at the same place (one was dropped on the other) have no direction
            dx = distance = 1;
            dy = 0;
        }
        dx /= distance;
        dy /= distance;
        // the band is between borders of boxes, not between their centers
        const double length = band.length*stretch
            + getReach(a.size, dx, dy) + getReach(b.size, dx, dy);
        const double pull = (distance - length)*heat*band.strength;
        b.velocity.x -= dx*pull*band.bias;
        b.velocity.y -= dy*pull*band.bias;
        a.velocity.x += dx*pull*(1 - band.bias);
        a.velocity.y += dy*pull*(1 - band.bias);
    }
}

void KnowledgeGraphLayout::applyMagnets()
{
    for(size_t i=0; i<sweep.size(); i++) {
        Body& a = bodies[sweep[i]];
        for(size_t j=i+1; j<sweep.size(); j++) {
            Body& b = bodies[sweep[j]];
            const double dx = b.position.x - a.position.x;
            if(dx > MAGNET_REACH) break;
            const double dy = b.position.y - a.position.y;
            if(abs(dy) > MAGNET_REACH) continue;
            const double push =
                MAGNET_STRENGTH*stretch*heat/max(dx*dx + dy*dy, 100.0);
            a.velocity.x -= dx*push;
            a.velocity.y -= dy*push;
            b.velocity.x += dx*push;
            b.velocity.y += dy*push;
        }
    }
}

void KnowledgeGraphLayout::applySides()
{
    const Point center = bodies[0].position;
    for(Body& b:bodies) {
        // nodes w/o a side are kept near by their bands, but there might be none
        const double strength = b.side.x || b.side.y ? SIDE_STRENGTH : 0.01;
        const double distance = SIDE_DISTANCE*stretch;
        b.velocity.x +=
            (center.x + b.side.x*distance - b.position.x)*strength*heat;
        b.velocity.y +=
            (center.y + b.side.y*distance - b.position.y)*strength*heat;
    }
}

bool KnowledgeGraphLayout::isSwappable(size_t a, size_t b) const
{
    const Body& x = bodies[a];
    const Body& y = bodies[b];
    // side of the node has a meaning, it must not be changed
    return a != b && !x.fixed && !y.fixed && x.side.x == y.side.x
        && x.side.y == y.side.y;
}

bool KnowledgeGraphLayout::uncross()
{
    if(compared > MAX_COMPARED_TOTAL) {
        candidate = 0;
        return true;
    }
    if(!candidate) {
        if(++swapped >= bodies.size()) swapped = 1;
        if(swapped >= bodies.size() || !countCrossings(swapped, swapped)) return true;
        candidate = 1;
    }
    // crossings are counted twice, all bands are compared w/ bands of both nodes
    const size_t comparedByOne = 8*bands.size()*bands.size()/bodies.size() + 1;
    const size_t limit = compared + MAX_COMPARED;
    for(; candidate<bodies.size(); candidate++) {
        if(!isSwappable(swapped, candidate)) continue;
        if(compared > limit) return false;
        compared += comparedByOne;
        Body& a = bodies[swapped];
        Body& b = bodies[candidate];
        const int crossings = countCrossings(swapped, candidate);
        swap(a.position, b.position);
        if(countCrossings(swapped, candidate) >= crossings) {
            swap(a.position, b.position);
        }
    }
    candidate = 0;
    return true;
}

int KnowledgeGraphLayout::countCrossings(size_t a, size_t b) const
{
    int count{0};
    for(const Band& x:bands) {
        if(x.from != a && x.to != a && x.from != b && x.to != b) continue;
        for(const Band& y:bands) {
            if(x.from == y.from || x.from == y.to || x.to == y.from || x.to == y.to) {
                continue;
            }
            count += isCrossing(
                bodies[x.from].position, bodies[x.to].position,
                bodies[y.from].position, bodies[y.to].position);
        }
    }
    return count;
}

void KnowledgeGraphLayout::sortSweep()
{
    sort(sweep.begin(), sweep.end(), [this](size_t a, size_t b) {
        const double ax = bodies[a].position.x, bx = bodies[b].position.x;
        return ax != bx ? ax < bx : a < b;
    });
}

bool KnowledgeGraphLayout::separate()
{
    double widest{0};
    for(const Body& b:bodies) widest = max(widest, b.size.width);
    bool overlapped{false};
    for(size_t i=0; i<sweep.size(); i++) {
        Body& a = bodies[sweep[i]];
        for(size_t j=i+1; j<sweep.size(); j++) {
            Body& b = bodies[sweep[j]];
            const double dx = b.position.x - a.position.x;
            if(dx > widest + 2*MARGIN) break;
            const double dy = b.position.y - a.position.y;
            const double x = (a.size.width + b.size.width)/2 + MARGIN - abs(dx);
            const double y = (a.size.height + b.size.height)/2 + MARGIN - abs(dy);
            if(x <= 0.01 || y <= 0.01 || (a.fixed && b.fixed)) continue;

            overlapped = true;
            const double partOfA = a.fixed ? 0 : b.fixed ? 1 : 0.5;
            if(x < y) {
                const double move = dx < 0 ? -x : x;
                a.position.x -= move*partOfA;
                b.position.x += move*(1 - partOfA);
            } else {
                // nodes at the same place are told by their order
                const bool up = dy != 0 ? dy < 0 : sweep[j] < sweep[i];
                const double move = up ? -y : y;
                a.position.y -= move*partOfA;
                b.position.y += move*(1 - partOfA);
            }
        }
    }
    return overlapped;
}

} // m8r namespace
