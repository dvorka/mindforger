/*
 edge.cpp     MindForger thinking notebook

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

#include "edge.h"

#include <QPainter>
#include <QStyleOptionGraphicsItem>

#include "../gear/qutils.h"
#include "../semantics/term_look.h"
#include "navigator_view.h"
#include "node.h"

namespace m8r {

using namespace std;

namespace {

constexpr qreal TRIANGLE_PART = 1.0/3;
constexpr qreal TRIANGLE_WIDTH = 4;
// UML inheritance
constexpr qreal HOLLOW_LENGTH = 12;
constexpr qreal HOLLOW_WIDTH = 6;
constexpr qreal LABEL_PADDING = 3;

const QColor STRUCTURE_COLOR{0x99, 0x99, 0x99};
const QColor LINK_COLOR{0x80, 0x80, 0x80};

} // anonymous namespace

NavigatorEdge::NavigatorEdge(
    const KnowledgeGraphEdge& edge,
    NavigatorNode* from,
    NavigatorNode* to,
    NavigatorView* navigator,
    Semantics& semantics)
    : navigator(navigator),
      from(from),
      to(to),
      kind{edge.getKind()},
      pointsToEnd{edge.pointsToEnd()},
      pointsToStart{edge.pointsToStart()},
      color{kind == KnowledgeGraphEdgeKind::STRUCTURE ? STRUCTURE_COLOR : LINK_COLOR},
      labelShown{false},
      labelForced{false}
{
    // the central node is the first one: label belongs to its neighbor
    isLabelAtStart = !edge.to || (edge.from && !pointsToEnd);

    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    if(kind == KnowledgeGraphEdgeKind::RELATIONSHIP) {
        QStringList types{};
        for(const KnowledgeGraphStatement& s:edge.getMainStatements()) {
            const VerbTerm* verb = vocabulary.getVerb(s.verb);
            const QString type = TermLook::displayName(verb, s.verb);
            if(!types.contains(type)) types << type;
            const QColor c{verb ? QString::fromStdString(verb->color) : QString{}};
            if(types.size() == 1 && c.isValid()) color = c;
        }
        label = types.join(", ");
        const QFontMetricsF metrics{navigator->getLabelFont()};
        labelSize = QSizeF{
            stringWidth(metrics, label) + 2*LABEL_PADDING + 2,
            metrics.height()};
    }

    QStringList statements{};
    for(const KnowledgeGraphStatement& s:edge.statements) {
        if(s.verb.empty()) {
            statements << structureToolTip(s.reversed);
            continue;
        }
        const QString arrow = s.reversed ? "← " : "→ ";
        statements << arrow + TermLook::tooltip(vocabulary.getVerb(s.verb), s.verb);
    }
    toolTipHtml = TermLook::richText(statements.join("<br/>"));

    setAcceptedMouseButtons(Qt::NoButton);
    setZValue(1);
    adjust();
}

QString NavigatorEdge::structureToolTip(bool reversed) const
{
    const NavigatorNode* parent = reversed ? to : from;
    const NavigatorNode* child = reversed ? from : to;
    const QString text = child->getNodeType() == KnowledgeGraphNodeType::TAG
        && parent->getNodeType() != KnowledgeGraphNodeType::TAGS
            ? QObject::tr("%1 has tag %2") : QObject::tr("%1 contains %2");
    return text.arg(
        parent->getName().toHtmlEscaped(), child->getName().toHtmlEscaped());
}

void NavigatorEdge::adjust()
{
    prepareGeometryChange();
    const QLineF centers{from->pos(), to->pos()};
    const qreal length = centers.length();
    if(length < 1) {
        line = QLineF{};
        labelBox = QRectF{};
        return;
    }
    // the line is between borders of boxes, otherwise triangles are below them
    const qreal dx = centers.dx()/length, dy = centers.dy()/length;
    const qreal start = KnowledgeGraphLayout::getReach(from->getSize(), dx, dy);
    const qreal end = KnowledgeGraphLayout::getReach(to->getSize(), dx, dy);
    line = start + end < length
        ? QLineF{centers.pointAt(start/length), centers.pointAt(1 - end/length)}
        : QLineF{};

    const QPointF middle =
        line.pointAt(isLabelAtStart ? TRIANGLE_PART : 1 - TRIANGLE_PART);
    labelBox = QRectF{
        middle - QPointF{labelSize.width()/2, labelSize.height()/2}, labelSize};
}

bool NavigatorEdge::fitsLabel() const
{
    const qreal length = line.length();
    // part of the line which is covered by the label
    const qreal covered = length > 0
        ? min(
            labelSize.width()*length/max(abs(line.dx()), 1.0),
            labelSize.height()*length/max(abs(line.dy()), 1.0))
        : 0;
    return hasLabel() && length > covered + 2*HOLLOW_LENGTH;
}

void NavigatorEdge::showLabel(bool show)
{
    if(labelShown != show) {
        labelShown = show;
        update();
    }
}

void NavigatorEdge::forceLabel(bool force)
{
    if(labelForced != force) {
        labelForced = force;
        // above labels of other edges
        setZValue(force ? 3 : 1);
        update();
    }
}

QRectF NavigatorEdge::boundingRect() const
{
    QRectF rect =
        QRectF{line.p1(), line.p2()}.normalized().adjusted(
            -HOLLOW_WIDTH - 1, -HOLLOW_WIDTH - 1, HOLLOW_WIDTH + 1, HOLLOW_WIDTH + 1);
    return hasLabel() ? rect.united(labelBox) : rect;
}

QPainterPath NavigatorEdge::shape() const
{
    QPainterPath path{line.p1()};
    path.lineTo(line.p2());
    QPainterPathStroker stroker{};
    stroker.setWidth(2*HOLLOW_WIDTH);
    path = stroker.createStroke(path);
    if(labelShown || labelForced) path.addRect(labelBox);
    return path;
}

void NavigatorEdge::paint(
    QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    if(line.isNull()) {
        return;
    }
    const qreal width = kind == KnowledgeGraphEdgeKind::RELATIONSHIP ? 1.5 : 1;
    painter->setPen(
        QPen{color, width,
             kind == KnowledgeGraphEdgeKind::LINK ? Qt::DashLine : Qt::SolidLine});
    painter->drawLine(line);
    painter->setPen(QPen{color, 1});
    // items of the list have all the same direction
    if(!from->isListNode() && !to->isListNode()) {
        if(pointsToEnd) paintTriangle(painter, line);
        if(pointsToStart) paintTriangle(painter, QLineF{line.p2(), line.p1()});
    }

    if((labelShown || labelForced)
       && QStyleOptionGraphicsItem::levelOfDetailFromTransform(
              painter->worldTransform()) >= MIN_LABEL_SCALE)
    {
        painter->fillRect(labelBox, navigator->palette().brush(QPalette::Base));
        painter->setFont(navigator->getLabelFont());
        painter->setPen(navigator->palette().color(QPalette::Text));
        painter->drawText(labelBox, Qt::AlignCenter, label);
        painter->setPen(QPen{color, 1});
        painter->drawLine(labelBox.bottomLeft(), labelBox.bottomRight());
    }
}

void NavigatorEdge::paintTriangle(QPainter* painter, const QLineF& line) const
{
    const bool isHollow = kind == KnowledgeGraphEdgeKind::TAXONOMY;
    const qreal length = line.length();
    const qreal part = isHollow ? min(HOLLOW_LENGTH/length, 1.0) : TRIANGLE_PART;
    const qreal width = isHollow ? HOLLOW_WIDTH : TRIANGLE_WIDTH;
    const QPointF base = line.pointAt(1 - part);
    const QPointF side{-line.dy()/length*width, line.dx()/length*width};
    painter->setBrush(
        isHollow ? navigator->palette().brush(QPalette::Base) : QBrush{color});
    painter->drawPolygon(QPolygonF{} << line.p2() << base + side << base - side);
}

} // m8r namespace
