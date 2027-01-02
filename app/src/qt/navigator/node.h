/*
 node.h     MindForger thinking notebook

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

#ifndef M8RUI_NAVIGATOR_NODE_H
#define M8RUI_NAVIGATOR_NODE_H

#include <string>

#include <QtWidgets>

#include "../../../../lib/src/mind/knowledge_graph.h"
#include "../../../../lib/src/mind/knowledge_graph_layout.h"

namespace m8r {

class NavigatorView;

/**
 * @brief Knowledge graph navigator node: box w/ an icon, name and number of things.
 *
 * Everything needed to paint the node is prepared in advance to make painting fast.
 */
class NavigatorNode : public QGraphicsItem
{
    static constexpr int MAX_NAME_LENGTH = 40;
    static constexpr int MAX_NOTEBOOK_LENGTH = 20;
    static constexpr qreal PADDING_WIDTH = 7;
    static constexpr qreal PADDING_HEIGHT = 4;
    // smaller names can't be read
    static constexpr qreal MIN_NAME_SCALE = 0.35;

    NavigatorView* navigator;
    std::string key;
    KnowledgeGraphNodeType nodeType;

    QString name;
    QString cardinality;
    QColor color;
    QColor nameColor;
    Qt::PenStyle border;
    bool isList;
    bool isCentral;
    bool isChosen;
    qreal nameWidth;
    QRectF box;

    bool dragging;

public:
    /**
     * @brief Node w/o content, it is given by setNode().
     */
    explicit NavigatorNode(const std::string& key, NavigatorView* navigator);

    /**
     * @brief Show the thing as it is now.
     */
    void setNode(const KnowledgeGraphNode& node, bool isCentral, Semantics& semantics);

    /**
     * @brief Show that the node was chosen by the keyboard.
     */
    void setChosen(bool chosen);

    const std::string& getKey() const { return key; }
    const QString& getName() const { return name; }
    bool isListNode() const { return isList; }
    KnowledgeGraphNodeType getNodeType() const { return nodeType; }
    KnowledgeGraphLayout::Size getSize() const { return {box.width(), box.height()}; }
    QRectF getSceneBox() const { return box.translated(pos()); }

    enum { Type = UserType + 1 };
    int type() const override { return Type; }

    QRectF boundingRect() const override;
    void paint(
        QPainter* painter,
        const QStyleOptionGraphicsItem* option,
        QWidget* widget) override;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    static QString nameOf(const KnowledgeGraphNode& node, Semantics& semantics);
    static QColor colorOf(const KnowledgeGraphNode& node, Semantics& semantics);
};

}
#endif // M8RUI_NAVIGATOR_NODE_H
