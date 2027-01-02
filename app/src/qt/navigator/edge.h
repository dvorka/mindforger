/*
 edge.h     MindForger thinking notebook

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

#ifndef M8RUI_NAVIGATOR_EDGE_H
#define M8RUI_NAVIGATOR_EDGE_H

#include <QGraphicsItem>

#include "../../../../lib/src/mind/knowledge_graph.h"

namespace m8r {

class NavigatorNode;
class NavigatorView;

/**
 * @brief Knowledge graph navigator edge.
 *
 * MindRaider style: line w/ a triangle which points to the target. Relationships have
 * the type at 1/3 of the line from the neighbor of the central node, where the triangle
 * of outgoing ones starts - labels of incoming ones would meet at the central node.
 */
class NavigatorEdge : public QGraphicsItem
{
    // smaller labels can't be read
    static constexpr qreal MIN_LABEL_SCALE = 0.5;

    NavigatorView* navigator;
    NavigatorNode* from;
    NavigatorNode* to;

    KnowledgeGraphEdgeKind kind;
    bool pointsToEnd;
    bool pointsToStart;
    bool isLabelAtStart;
    QColor color;
    QString label;
    QSizeF labelSize;
    QString toolTipHtml;

    QLineF line;
    QRectF labelBox;
    bool labelShown;
    bool labelForced;

public:
    explicit NavigatorEdge(
        const KnowledgeGraphEdge& edge,
        NavigatorNode* from,
        NavigatorNode* to,
        NavigatorView* navigator,
        Semantics& semantics);

    bool connects(const NavigatorNode* node) const
    { return from == node || to == node; }
    NavigatorNode* getOther(const NavigatorNode* node) const
    { return from == node ? to : from; }
    const QString& getToolTip() const { return toolTipHtml; }

    bool hasLabel() const { return !label.isEmpty(); }
    qreal getLabelWidth() const { return labelSize.width(); }
    const QRectF& getLabelBox() const { return labelBox; }
    /**
     * @brief Is the line long enough to have a label?
     */
    bool fitsLabel() const;
    void showLabel(bool show);
    /**
     * @brief Show the label even if there is no place for it.
     */
    void forceLabel(bool force);

    /**
     * @brief Nodes were moved.
     */
    void adjust();

    enum { Type = UserType + 2 };
    int type() const override { return Type; }

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(
        QPainter* painter,
        const QStyleOptionGraphicsItem* option,
        QWidget* widget) override;

private:
    /**
     * @brief Say in words how are things connected by the structure.
     */
    QString structureToolTip(bool reversed) const;
    void paintTriangle(QPainter* painter, const QLineF& line) const;
};

}
#endif // M8RUI_NAVIGATOR_EDGE_H
