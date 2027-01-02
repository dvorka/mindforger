/*
 mind-navigator.cpp     MindForger thinking notebook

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

 ****************************************************************************
 **
 ** Copyright (C) 2016 The Qt Company Ltd.
 ** Contact: https://www.qt.io/licensing/
 **
 ** This file is part of the examples of the Qt Toolkit.
 **
 ** $QT_BEGIN_LICENSE:BSD$
 ** Commercial License Usage
 ** Licensees holding valid commercial Qt licenses may use this file in
 ** accordance with the commercial license agreement provided with the
 ** Software or, alternatively, in accordance with the terms contained in
 ** a written agreement between you and The Qt Company. For licensing terms
 ** and conditions see https://www.qt.io/terms-conditions. For further
 ** information use the contact form at https://www.qt.io/contact-us.
 **
 ** BSD License Usage
 ** Alternatively, you may use this file under the terms of the BSD license
 ** as follows:
 **
 ** "Redistribution and use in source and binary forms, with or without
 ** modification, are permitted provided that the following conditions are
 ** met:
 **   * Redistributions of source code must retain the above copyright
 **     notice, this list of conditions and the following disclaimer.
 **   * Redistributions in binary form must reproduce the above copyright
 **     notice, this list of conditions and the following disclaimer in
 **     the documentation and/or other materials provided with the
 **     distribution.
 **   * Neither the name of The Qt Company Ltd nor the names of its
 **     contributors may be used to endorse or promote products derived
 **     from this software without specific prior written permission.
 **
 **
 ** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 ** "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 ** LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 ** A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 ** OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 ** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 ** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 ** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 ** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 ** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 ** OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE."
 **
 ** $QT_END_LICENSE$
 **
 ****************************************************************************/

#include "navigator_view.h"

#include <algorithm>
#include <random>

#include "edge.h"
#include "node.h"

namespace m8r {

using namespace std;

namespace {

// part of the way done by one frame
constexpr qreal SMOOTHNESS = 0.25;
// rubber feeling: nodes go ~20 % too far and are at rest in a second
constexpr qreal SPRING_STRENGTH = 0.04;
constexpr qreal SPRING_INERTIA = 0.82;
constexpr qreal DIMMED = 0.2;
constexpr qreal MARGIN = 30;
constexpr qreal SCENE_SIZE = 100000;
constexpr int PIXMAP_CACHE_KB = 64*1024;

constexpr qreal MIN_SCALE = 0.07;
constexpr qreal MAX_SCALE = 10;
constexpr qreal MIN_STRETCH = 0.3;
constexpr qreal MAX_STRETCH = 5;

} // anonymous namespace

NavigatorView::NavigatorView(QWidget* parent)
    : QGraphicsView(parent),
      navigatorScene{new QGraphicsScene{this}},
      nodeFont{font()},
      labelFont{font()},
      dragged{nullptr},
      chosen{nullptr},
      stretch{1},
      isCentering{true}
{
    nodeFont.setPointSize(10);
    labelFont.setPointSize(9);

    // items are moved all the time: an index would be rebuilt in every frame
    navigatorScene->setItemIndexMethod(QGraphicsScene::NoIndex);
    // the central node is always in the middle
    navigatorScene->setSceneRect(
        -SCENE_SIZE/2, -SCENE_SIZE/2, SCENE_SIZE, SCENE_SIZE);
    setScene(navigatorScene);

    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setOptimizationFlag(QGraphicsView::DontSavePainterState);
    setRenderHint(QPainter::Antialiasing);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // default limit is too small for images of hundreds of nodes
    QPixmapCache::setCacheLimit(max(QPixmapCache::cacheLimit(), PIXMAP_CACHE_KB));
}

NavigatorView::~NavigatorView()
{
}

void NavigatorView::clear()
{
    timer.stop();
    resizeTimer.stop();
    nodes.clear();
    edges.clear();
    layout.reset();
    measured.clear();
    dragged = chosen = nullptr;
    navigatorScene->clear();
    origin = viewCenter = QPointF{};
    resetTransform();
    isCentering = true;
}

void NavigatorView::setGraph(const KnowledgeSubGraph& graph, Semantics& semantics)
{
    map<string,NavigatorNode*> former{};
    for(NavigatorNode* n:nodes) former[n->getKey()] = n;
    for(NavigatorEdge* e:edges) delete e;
    edges.clear();
    nodes.clear();
    dragged = chosen = nullptr;
    graphSize = viewport()->size();

    // the central node is moved to [0, 0] together w/ the view: it is not visible
    auto central = former.find(graph.nodes[0].getKey());
    const QPointF shift =
        central == former.end() ? origin : central->second->pos();
    for(auto& f:former) f.second->setPos(f.second->pos() - shift);
    origin -= shift;
    viewCenter -= shift;
    centerOn(viewCenter);

    map<string,KnowledgeGraphLayout::Point> known{};
    vector<KnowledgeGraphLayout::Size> sizes{};
    for(const KnowledgeGraphNode& n:graph.nodes) {
        const string key = n.getKey();
        auto f = former.find(key);
        NavigatorNode* node;
        if(f != former.end()) {
            node = f->second;
            known[key] = {node->pos().x(), node->pos().y()};
            former.erase(f);
        } else {
            node = new NavigatorNode{key, this};
            node->setPos(nodes.empty() ? QPointF{} : origin);
            navigatorScene->addItem(node);
        }
        node->setNode(n, nodes.empty(), semantics);
        nodes.push_back(node);
        sizes.push_back(node->getSize());
    }
    for(auto& f:former) delete f.second;

    vector<double> labelWidths{};
    for(const KnowledgeGraphEdge& e:graph.edges) {
        auto edge =
            new NavigatorEdge{e, nodes[e.from], nodes[e.to], this, semantics};
        navigatorScene->addItem(edge);
        edges.push_back(edge);
        labelWidths.push_back(edge->getLabelWidth());
    }
    layout.reset(
        new KnowledgeGraphLayout{graph, sizes, labelWidths, known, getArea()});
    layout->setStretch(stretch);
    highlight(nullptr);
    isCentering = true;
    velocities.assign(nodes.size(), QPointF{});
    timer.stop();
    animate();
}

/*
 * Animation
 */

void NavigatorView::animate()
{
    if(layout && !timer.isActive()) {
        setNodesCached(true);
        timer.start(FRAME_MS, Qt::PreciseTimer, this);
    }
}

void NavigatorView::setNodesCached(bool cached)
{
    for(NavigatorNode* n:nodes) {
        n->setCacheMode(
            cached ? QGraphicsItem::ItemCoordinateCache : QGraphicsItem::NoCache);
    }
}

void NavigatorView::timerEvent(QTimerEvent* event)
{
    if(event->timerId() == resizeTimer.timerId()) {
        resizeTimer.stop();
        // the graph might have been made after the resize
        if(viewport()->size() != graphSize) emit signalResized();
        return;
    }
    if(event->timerId() != timer.timerId()) {
        QGraphicsView::timerEvent(event);
        return;
    }

    QElapsedTimer elapsed{};
    elapsed.start();
    for(int i=0; i<MAX_STEPS_PER_FRAME && elapsed.elapsed() < LAYOUT_MS; i++) {
        if(!layout->step()) break;
    }
    const bool isMoving = followLayout();
    const bool isViewMoving = isCentering && center();
    if(isMoving || isViewMoving || !layout->isSettled()) {
        // labels of neighbors only, collisions are not checked until it is settled
        for(NavigatorEdge* e:edges) {
            e->showLabel(e->connects(nodes[0]) && e->fitsLabel());
        }
    } else {
        timer.stop();
        setNodesCached(false);
        placeLabels();
    }
}

bool NavigatorView::followLayout()
{
    bool moved{false};
    for(size_t i=0; i<nodes.size(); i++) {
        const auto position = layout->getPosition(i);
        const QPointF way = QPointF{position.x, position.y} - nodes[i]->pos();
        QPointF& velocity = velocities[i];
        if(way.isNull() && velocity.isNull()) continue;
        moved = true;
        velocity = velocity*SPRING_INERTIA + way*SPRING_STRENGTH;
        const bool isThere = nodes[i] == dragged
            || (way.manhattanLength() < 0.5 && velocity.manhattanLength() < 0.5);
        if(isThere) velocity = QPointF{};
        nodes[i]->setPos(nodes[i]->pos() + (isThere ? way : velocity));
    }
    if(moved) for(NavigatorEdge* e:edges) e->adjust();
    return moved;
}

bool NavigatorView::center()
{
    QRectF graph{};
    for(NavigatorNode* n:nodes) graph = graph.united(n->getSceneBox());
    // bigger graph can be moved by the user, start w/ what is around the central node
    const QPointF middle{
        graph.width() > viewport()->width() ? 0 : graph.center().x(),
        graph.height() > viewport()->height() ? 0 : graph.center().y()};

    const qreal scale = transform().m11();
    const QPointF way = middle - viewCenter;
    if(abs(scale - 1) < 0.002 && way.manhattanLength() < 1) {
        // text is sharp only if it is not scaled at all
        resetTransform();
        centerOn(viewCenter);
        return false;
    }
    const qreal newScale = scale + (1 - scale)*SMOOTHNESS;
    viewCenter += way*SMOOTHNESS;
    setTransform(QTransform::fromScale(newScale, newScale));
    centerOn(viewCenter);
    return true;
}

KnowledgeGraphLayout::Size NavigatorView::getArea() const
{
    return {
        static_cast<double>(viewport()->width()),
        static_cast<double>(viewport()->height())};
}

const KnowledgeGraphLayout::Size& NavigatorView::measure(
    const KnowledgeGraphNode& node, Semantics& semantics)
{
    // name of the Notebook and numbers are parts of the text
    const string key =
        node.getKey() + "|" + node.notebook + "|" + to_string(node.cardinality);
    auto known = measured.find(key);
    if(known == measured.end()) {
        NavigatorNode item{key, this};
        item.setNode(node, false, semantics);
        known = measured.emplace(key, item.getSize()).first;
    }
    return known->second;
}

size_t NavigatorView::countFitting(const KnowledgeSubGraph& graph, Semantics& semantics)
{
    vector<KnowledgeGraphLayout::Size> sizes{};
    for(const KnowledgeGraphNode& n:graph.nodes) {
        sizes.push_back(measure(n, semantics));
    }
    const vector<double> noLabels(graph.edges.size(), 0);
    return KnowledgeGraphLayout{graph, sizes, noLabels, {}, getArea()}.countFitting();
}

void NavigatorView::placeLabels()
{
    vector<QRectF> taken{};
    for(NavigatorNode* n:nodes) taken.push_back(n->getSceneBox());
    for(bool isCentral:{true, false}) {
        for(NavigatorEdge* e:edges) {
            if(!e->hasLabel() || e->connects(nodes[0]) != isCentral) continue;
            const QRectF& box = e->getLabelBox();
            const bool fits = e->fitsLabel() && none_of(
                taken.begin(), taken.end(),
                [&box](const QRectF& t) { return t.intersects(box); });
            e->showLabel(fits);
            if(fits) taken.push_back(box);
        }
    }
}

/*
 * Nodes
 */

void NavigatorView::selectNode(NavigatorNode* node)
{
    origin = node->pos();
    emit signalNodeSelected(QString::fromStdString(node->getKey()));
}

void NavigatorView::dragNode(NavigatorNode* node, const QPointF& position)
{
    dragged = node;
    // the view would run away from the mouse
    isCentering = false;
    const size_t index = std::find(nodes.begin(), nodes.end(), node) - nodes.begin();
    layout->fix(index, {position.x(), position.y()});
    layout->reheat(0.3);
    animate();
}

void NavigatorView::dropNode()
{
    dragged = nullptr;
}

void NavigatorView::highlight(const NavigatorNode* node)
{
    if(dragged) return;
    if(!node) node = chosen;
    for(NavigatorNode* n:nodes) n->setOpacity(node && n != node ? DIMMED : 1);
    for(NavigatorEdge* e:edges) {
        const bool isConnected = node && e->connects(node);
        e->setOpacity(node && !isConnected ? DIMMED : 1);
        e->forceLabel(isConnected && e->hasLabel());
        if(isConnected) e->getOther(node)->setOpacity(1);
    }
}

/*
 * User
 */

NavigatorNode* NavigatorView::findNext(Qt::Key direction) const
{
    const QPointF from = (chosen ? chosen : nodes[0])->pos();
    NavigatorNode* next{nullptr};
    qreal nearest{0};
    for(NavigatorNode* n:nodes) {
        const QPointF way = n->pos() - from;
        const bool isHorizontal =
            direction == Qt::Key_Left || direction == Qt::Key_Right;
        const bool isBack = direction == Qt::Key_Left || direction == Qt::Key_Up;
        const qreal ahead = (isHorizontal ? way.x() : way.y())*(isBack ? -1 : 1);
        const qreal aside = abs(isHorizontal ? way.y() : way.x());
        // every node is in one of 4 directions
        if(ahead < 1 || aside > ahead) continue;
        const qreal distance = ahead + 2*aside;
        if(!next || distance < nearest) {
            next = n;
            nearest = distance;
        }
    }
    return next;
}

void NavigatorView::choose(NavigatorNode* node)
{
    if(chosen) chosen->setChosen(false);
    chosen = node;
    if(chosen) {
        chosen->setChosen(true);
        const QRect box = mapFromScene(chosen->getSceneBox()).boundingRect();
        if(!viewport()->rect().contains(box)) {
            isCentering = false;
            viewCenter = chosen->pos();
            centerOn(viewCenter);
        }
    }
    highlight(nullptr);
}

void NavigatorView::slotShuffle()
{
    if(layout) {
        layout->shuffle(random_device{}());
        isCentering = true;
        animate();
    }
}

void NavigatorView::zoom(qreal factor)
{
    const qreal scale = transform().m11()*factor;
    if(scale < MIN_SCALE || scale > MAX_SCALE) return;
    isCentering = false;
    viewCenter = mapToScene(viewport()->rect().center());
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(viewCenter);
}

void NavigatorView::stretchEdges(qreal factor)
{
    stretch = qBound(MIN_STRETCH, stretch*factor, MAX_STRETCH);
    if(layout) {
        layout->setStretch(stretch);
        animate();
    }
}

void NavigatorView::keyPressEvent(QKeyEvent* event)
{
    if(event->modifiers()
       & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
    {
        // Ctrl+Z, Alt+1, ... are not shortcuts of the graph
        QGraphicsView::keyPressEvent(event);
        return;
    }
    const bool isShift = event->modifiers() & Qt::ShiftModifier;
    switch(event->key()) {
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        if(!nodes.empty()) {
            NavigatorNode* next = findNext(static_cast<Qt::Key>(event->key()));
            if(next) choose(next);
        }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if(chosen) selectNode(chosen);
        break;
    case Qt::Key_Escape:
        choose(nullptr);
        break;
    case Qt::Key_Z:
        zoom(isShift ? 1/1.2 : 1.2);
        break;
    case Qt::Key_E:
        isShift ? slotShrinkEdges() : slotStretchEdges();
        break;
    case Qt::Key_Space:
        slotShuffle();
        break;
    case Qt::Key_Backspace:
        emit signalBack();
        break;
    case Qt::Key_Home:
        emit signalMind();
        break;
    case Qt::Key_1:
        emit signalTwoSteps(false);
        break;
    case Qt::Key_2:
        emit signalTwoSteps(true);
        break;
    default:
        QGraphicsView::keyPressEvent(event);
    }
}

void NavigatorView::wheelEvent(QWheelEvent* event)
{
    if(event->angleDelta().y()) {
        stretchEdges(event->angleDelta().y() > 0 ? 1.15 : 1/1.15);
    }
    event->accept();
}

void NavigatorView::mouseMoveEvent(QMouseEvent* event)
{
    QGraphicsView::mouseMoveEvent(event);
    if(event->buttons() & Qt::LeftButton) {
        // the user moves the view (or a node)
        isCentering = false;
        viewCenter = mapToScene(viewport()->rect().center());
    }
}

void NavigatorView::resizeEvent(QResizeEvent* event)
{
    QGraphicsView::resizeEvent(event);
    centerOn(viewCenter);
    if(layout) resizeTimer.start(RESIZE_MS, this);
}

bool NavigatorView::viewportEvent(QEvent* event)
{
    if(event->type() != QEvent::ToolTip) {
        return QGraphicsView::viewportEvent(event);
    }
    const QHelpEvent* help = static_cast<QHelpEvent*>(event);
    QString text{};
    const QGraphicsItem* item = itemAt(help->pos());
    if(auto node = qgraphicsitem_cast<const NavigatorNode*>(item)) {
        // made on demand - it is not needed for most of nodes
        if(cards) text = cards(node->getKey());
    } else if(auto edge = qgraphicsitem_cast<const NavigatorEdge*>(item)) {
        text = edge->getToolTip();
    }
    QToolTip::showText(help->globalPos(), text, viewport());
    return true;
}

} // m8r namespace
