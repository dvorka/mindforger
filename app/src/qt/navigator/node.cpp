/*
 node.cpp     MindForger thinking notebook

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

#include "node.h"

#include "../gear/qutils.h"
#include "../semantics/term_look.h"
#include "navigator_view.h"

namespace m8r {

using namespace std;

NavigatorNode::NavigatorNode(const string& key, NavigatorView* navigator)
    : navigator(navigator),
      key(key),
      nodeType{KnowledgeGraphNodeType::MIND},
      border{Qt::SolidLine},
      isList{false},
      isCentral{false},
      isChosen{false},
      nameWidth{0},
      dragging{false}
{
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::PointingHandCursor);
    // nodes are above edges
    setZValue(2);
}

void NavigatorNode::setNode(
    const KnowledgeGraphNode& node, bool isCentral, Semantics& semantics)
{
    prepareGeometryChange();
    this->isCentral = isCentral;
    nodeType = node.type;
    isList = node.isCore();
    border = node.type == KnowledgeGraphNodeType::GROUP
        || node.type == KnowledgeGraphNodeType::MORE ? Qt::DashLine : Qt::SolidLine;
    name = nameOf(node, semantics);
    // number of things is a part of the name of the group
    cardinality = node.cardinality && border == Qt::SolidLine
        ? "  " + QString::number(node.cardinality) : QString{};
    color = colorOf(node, semantics);
    isChosen = false;
    setCursor(node.isReachable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    nameColor = color.lightness() > 150 ? Qt::black : Qt::white;

    const QFontMetricsF metrics{navigator->getNodeFont()};
    nameWidth = stringWidth(metrics, name) + 2;
    const qreal width =
        nameWidth + stringWidth(metrics, cardinality) + 2*PADDING_WIDTH;
    const qreal height = metrics.height() + 2*PADDING_HEIGHT;
    box = QRectF{-width/2, -height/2, width, height};
    update();
}

QString NavigatorNode::nameOf(const KnowledgeGraphNode& node, Semantics& semantics)
{
    if(node.type == KnowledgeGraphNodeType::MORE) {
        return (node.isReachable ? QObject::tr("+ %1 more")
                                 : QObject::tr("%1 not shown"))
            .arg(node.cardinality);
    }
    if(node.type == KnowledgeGraphNodeType::GROUP) {
        switch(node.memberType) {
        case KnowledgeGraphNodeType::NOTE:
            return QObject::tr("%1 Notes").arg(node.cardinality);
        case KnowledgeGraphNodeType::OUTLINE:
            return QObject::tr("%1 Notebooks").arg(node.cardinality);
        case KnowledgeGraphNodeType::SHELF:
            return QObject::tr("%1 shelves").arg(node.cardinality);
        case KnowledgeGraphNodeType::TAG:
            return QObject::tr("%1 tags").arg(node.cardinality);
        case KnowledgeGraphNodeType::CLASS:
            return QObject::tr("%1 classes").arg(node.cardinality);
        default:
            return QObject::tr("%1 things").arg(node.cardinality);
        }
    }

    auto shorten = [](const string& name, int length) {
        const QString text = QString::fromStdString(name).simplified();
        return text.size() > length ? text.left(length - 1) + "…" : text;
    };
    // both names have to fit: wide nodes would leave no place for the others
    const QString notebook = node.notebook.empty()
        ? QString{} : " · " + shorten(node.notebook, MAX_NOTEBOOK_LENGTH);
    const QString text =
        shorten(node.name, MAX_NAME_LENGTH - notebook.size()) + notebook;
    if(node.isCore()) {
        return text;
    }
    if(node.type == KnowledgeGraphNodeType::TAG) {
        return "# " + text;
    }
    if(node.type == KnowledgeGraphNodeType::SHELF) {
        return "📚 " + text;
    }
    const string id =
        node.target.isValid() ? semantics.getId(node.target) : node.id;
    // more O/Ns might have the same ID, but it is known which one is this
    const ThingKind kind = node.type == KnowledgeGraphNodeType::NOTE
        ? ThingKind::NOTE
        : node.type == KnowledgeGraphNodeType::OUTLINE ? ThingKind::NOTEBOOK
                                                       : semantics.getKind(id);
    const ClassTerm* clazz = TermLook::iconClass(semantics, id);
    return TermLook::kindIcon(kind) + " "
        + (clazz ? QString::fromStdString(clazz->icon) + " " : QString{}) + text;
}

QColor NavigatorNode::colorOf(const KnowledgeGraphNode& node, Semantics& semantics)
{
    if(node.type == KnowledgeGraphNodeType::ENTITY && semantics.isDangling(node.id)) {
        return QColor{TermLook::COLOR_MISSING};
    }
    if(node.type == KnowledgeGraphNodeType::CLASS) {
        const ClassTerm* clazz = semantics.getVocabulary().getClass(node.id);
        const QColor color{clazz ? QString::fromStdString(clazz->color) : QString{}};
        if(color.isValid()) return color;
    }
    return QColor{static_cast<QRgb>(node.color)};
}

QRectF NavigatorNode::boundingRect() const
{
    return box.adjusted(-2, -2, 2, 2);
}

void NavigatorNode::setChosen(bool chosen)
{
    isChosen = chosen;
    update();
}

void NavigatorNode::paint(
    QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QPen pen = isCentral || isChosen
        ? QPen{navigator->palette().color(QPalette::Highlight), 3}
        : QPen{Qt::gray, 1, border};
    painter->setPen(pen);
    painter->setBrush(color);
    const qreal radius = isList ? box.height()/2 : 3;
    painter->drawRoundedRect(box, radius, radius);

    if(QStyleOptionGraphicsItem::levelOfDetailFromTransform(painter->worldTransform())
       < MIN_NAME_SCALE)
    {
        return;
    }
    painter->setFont(navigator->getNodeFont());
    painter->setPen(nameColor);
    const QRectF text = box.adjusted(PADDING_WIDTH, 0, 0, 0);
    painter->drawText(text, Qt::AlignVCenter | Qt::AlignLeft, name);
    if(!cardinality.isEmpty()) {
        QColor dimmed = nameColor;
        dimmed.setAlphaF(0.65);
        painter->setPen(dimmed);
        painter->drawText(
            text.adjusted(nameWidth, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
            cardinality);
    }
}

void NavigatorNode::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    // accepted press makes the node to get move and release
    event->accept();
    dragging = false;
}

void NavigatorNode::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    const QPoint moved =
        event->screenPos() - event->buttonDownScreenPos(Qt::LeftButton);
    if(!dragging && moved.manhattanLength() >= QApplication::startDragDistance()) {
        dragging = true;
    }
    if(dragging) navigator->dragNode(this, event->scenePos());
}

void NavigatorNode::mouseReleaseEvent(QGraphicsSceneMouseEvent*)
{
    if(dragging) {
        dragging = false;
        navigator->dropNode();
    } else {
        navigator->selectNode(this);
    }
}

void NavigatorNode::hoverEnterEvent(QGraphicsSceneHoverEvent*)
{
    navigator->highlight(this);
}

void NavigatorNode::hoverLeaveEvent(QGraphicsSceneHoverEvent*)
{
    navigator->highlight(nullptr);
}

} // m8r namespace
