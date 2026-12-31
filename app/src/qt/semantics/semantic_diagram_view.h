/*
 semantic_diagram_view.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTIC_DIAGRAM_VIEW_H
#define M8RUI_SEMANTIC_DIAGRAM_VIEW_H

#include <functional>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantic_diagram.h"

namespace m8r {

/**
 * @brief UML like diagram of O/N - click a box to go there.
 *
 * The layout is fixed so that things are always at the same place:
 *
 *                      classes
 *                         |
 *     incoming things > O/N w/ attributes > outgoing things
 */
class SemanticDiagramView : public QGraphicsView
{
    Q_OBJECT

private:
    using Action = std::function<void()>;

    // text of a box, or a row of the box in the middle
    struct Label
    {
        QString text;
        QString toolTip;
        QColor color;
        Action action;
    };

    QGraphicsScene* diagramScene;
    Semantics* semantics;
    SemanticTarget target;

    // the choice is kept when the user goes to another O/N
    bool showGenerated;
    bool showAll;
    // scale chosen by the user is kept until another O/N is shown
    bool zoomed;

    // actions of clickable items: their index is in the item
    std::vector<Action> actions;
    QRectF center;
    QPoint pressedAt;

public:
    explicit SemanticDiagramView(QWidget* parent);
    SemanticDiagramView(const SemanticDiagramView&) = delete;
    SemanticDiagramView(const SemanticDiagramView&&) = delete;
    SemanticDiagramView& operator=(const SemanticDiagramView&) = delete;
    SemanticDiagramView& operator=(const SemanticDiagramView&&) = delete;
    ~SemanticDiagramView() override = default;

    void setTarget(Semantics* semantics, const SemanticTarget& target);

signals:
    void signalNavigate(Outline* outline, Note* note);
    void signalQuery(const QString& query);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void draw();
    void drawCenter(const SemanticDiagram& diagram);
    /**
     * @brief Draw incoming (left) or outgoing (right) relationships.
     */
    void drawRelationships(const SemanticDiagram& diagram, bool incoming);
    void drawClasses(const SemanticDiagram& diagram);
    /**
     * @brief Scale the diagram to fit, but keep it readable.
     */
    void fit();

    Label thingLabel(const SemanticRow& row);
    Label moreLabel(size_t more);
    QGraphicsSimpleTextItem* addText(
        const QString& text, const QColor& color, bool bold=false);
    /**
     * @brief Add box w/ the text, its top left corner is at [0, 0].
     */
    QGraphicsRectItem* addBox(const Label& label, bool border=true);
    void addLine(const QPointF& from, const QPointF& to, const QColor& color);
    /**
     * @brief Add UML association arrow head.
     */
    void addArrow(const QPointF& from, const QPointF& to, const QColor& color);
    void setAction(QGraphicsItem* item, const Label& label);
    QColor textColor() const { return palette().color(QPalette::Text); }
    QColor linkColor() const { return palette().color(QPalette::Link); }
};

}
#endif // M8RUI_SEMANTIC_DIAGRAM_VIEW_H
