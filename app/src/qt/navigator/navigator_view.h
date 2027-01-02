/*
 mind_navigator.h     MindForger thinking notebook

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

#ifndef M8R_NAVIGATOR_VIEW_H
#define M8R_NAVIGATOR_VIEW_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <QtWidgets>

#include "../../../../lib/src/mind/knowledge_graph.h"
#include "../../../../lib/src/mind/knowledge_graph_layout.h"

namespace m8r {

class NavigatorEdge;
class NavigatorNode;

/**
 * @brief Knowledge graph navigator view.
 *
 * Draws the graph whose layout (magnets and rubber bands) is calculated by the library.
 * Few steps of the layout are done per frame and nodes follow it as if they were on
 * rubber bands: they go a bit too far and return. When it is settled then nothing is
 * calculated nor painted.
 *
 * Nodes have always the same (readable) size: only as many of them as fit to the view
 * are shown and the graph is never scaled, unless the user zooms it.
 *
 * Nodes which are in both the former and the new graph stay where they are, new ones
 * grow from the node which was clicked.
 *
 * @see skunkworks/semantic-memory/SM_SPIDERS.md
 */
class NavigatorView : public QGraphicsView
{
    Q_OBJECT

public:
    using Cards = std::function<QString(const std::string& key)>;

private:
    static constexpr int FRAME_MS = 16;
    static constexpr int RESIZE_MS = 100;
    // the rest of the frame is for painting
    static constexpr int LAYOUT_MS = 8;
    static constexpr int MAX_STEPS_PER_FRAME = 14;

    QGraphicsScene* navigatorScene;
    QFont nodeFont;
    QFont labelFont;
    Cards cards;

    // in the order of nodes and edges of the graph
    std::vector<NavigatorNode*> nodes;
    std::vector<NavigatorEdge*> edges;
    // moves of nodes in the last frame
    std::vector<QPointF> velocities;
    std::unique_ptr<KnowledgeGraphLayout> layout;
    QBasicTimer timer;
    // resizing of the window or of the panel next to the graph is finished
    QBasicTimer resizeTimer;

    // where new nodes grow from
    QPointF origin;
    NavigatorNode* dragged;
    // node chosen by arrows, nullptr if there is none
    NavigatorNode* chosen;
    // size of the view which the graph was made for
    QSize graphSize;
    // sizes of nodes in this visit: the same ones are measured again and again
    std::map<std::string,KnowledgeGraphLayout::Size> measured;
    qreal stretch;
    // the graph is in the middle until the user zooms or moves it
    bool isCentering;
    QPointF viewCenter;

public:
    explicit NavigatorView(QWidget* parent);
    NavigatorView(const NavigatorView&) = delete;
    NavigatorView(const NavigatorView&&) = delete;
    NavigatorView& operator=(const NavigatorView&) = delete;
    NavigatorView& operator=(const NavigatorView&&) = delete;
    ~NavigatorView() override;

    const QFont& getNodeFont() const { return nodeFont; }
    const QFont& getLabelFont() const { return labelFont; }
    /**
     * @brief Set function which gives the (rich text) card of the node shown on hover.
     */
    void setCards(const Cards& cards) { this->cards = cards; }

    /**
     * @brief How many of the first nodes can be shown by the view?
     */
    size_t countFitting(const KnowledgeSubGraph& graph, Semantics& semantics);
    void setGraph(const KnowledgeSubGraph& graph, Semantics& semantics);
    void clear();
    bool isSettled() const { return !timer.isActive(); }

    // called by nodes
    void selectNode(NavigatorNode* node);
    void dragNode(NavigatorNode* node, const QPointF& position);
    void dropNode();
    /**
     * @brief Dim everything but the node and its neighbors, nullptr returns to the one
     * chosen by arrows, if there is any.
     */
    void highlight(const NavigatorNode* node);

signals:
    void signalNodeSelected(const QString& key);
    void signalBack();
    void signalMind();
    void signalTwoSteps(bool twoSteps);
    // different number of nodes fits to the view
    void signalResized();

public slots:
    void slotShuffle();
    void slotZoomIn() { zoom(1.2); }
    void slotZoomOut() { zoom(1/1.2); }
    void slotStretchEdges() { stretchEdges(1.15); }
    void slotShrinkEdges() { stretchEdges(1/1.15); }

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void timerEvent(QTimerEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    bool viewportEvent(QEvent* event) override;

private:
    void animate();
    /**
     * @brief Choose the nearest node in the direction, nullptr if there is none.
     */
    NavigatorNode* findNext(Qt::Key direction) const;
    void choose(NavigatorNode* node);
    const KnowledgeGraphLayout::Size& measure(
        const KnowledgeGraphNode& node, Semantics& semantics);
    /**
     * @brief Moving nodes are painted from cached images: icons (emojis) are slow to
     * paint. Settled ones are painted directly to be sharp.
     */
    void setNodesCached(bool cached);
    /**
     * @brief Move nodes to their places in the layout like on springs.
     *
     * @return false if they are there.
     */
    bool followLayout();
    /**
     * @brief Move the view to have the graph in the middle and return to 100% size.
     *
     * @return false if it is there.
     */
    bool center();
    KnowledgeGraphLayout::Size getArea() const;
    void zoom(qreal factor);
    void stretchEdges(qreal factor);
    /**
     * @brief Show labels which cover neither nodes nor other labels.
     */
    void placeLabels();
};

}
#endif // M8R_NAVIGATOR_VIEW_H
