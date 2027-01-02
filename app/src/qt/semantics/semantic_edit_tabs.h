/*
 semantic_edit_tabs.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTIC_EDIT_TABS_H
#define M8RUI_SEMANTIC_EDIT_TABS_H

#include <QtWidgets>

#include "claims_panel.h"

namespace m8r {

class Mind;

/**
 * @brief Description | Relationships | Attributes | Help tabs of O/N editor.
 *
 * See skunkworks/semantic-memory/SM_DESIGN.md §7.1.
 */
class SemanticEditTabs : public QTabWidget
{
    Q_OBJECT

public:
    static constexpr int TAB_DESCRIPTION = 0;

private:
    ClaimsPanel* attributesPanel;
    ClaimsPanel* relationshipsPanel;
    QTextBrowser* helpPanel;
    Mind* mind;
    SemanticTarget target;

public:
    explicit SemanticEditTabs(QWidget* descriptionEditor, QWidget* parent);
    SemanticEditTabs(const SemanticEditTabs&) = delete;
    SemanticEditTabs(const SemanticEditTabs&&) = delete;
    SemanticEditTabs& operator=(const SemanticEditTabs&) = delete;
    SemanticEditTabs& operator=(const SemanticEditTabs&&) = delete;
    ~SemanticEditTabs() override = default;

    ClaimsPanel* getAttributesPanel() const { return attributesPanel; }
    ClaimsPanel* getRelationshipsPanel() const { return relationshipsPanel; }

    /**
     * @brief Load claims of O/N and show the description tab.
     */
    void setTarget(Mind* mind, const SemanticTarget& target);

    /**
     * @brief Show/hide relationships and attributes tabs as configured by the user.
     *
     * Edited claims are kept (and saved) even if the tabs are hidden.
     */
    void refreshSemanticsVisibility();

    /**
     * @brief Load claims of O/N again (they were changed elsewhere) and keep the tab.
     */
    void reload();

    /**
     * @brief Set edited claims to O/N, remember other changed Os (objects, Ontology).
     *
     * Owner's O is NOT remembered - it is remembered by the caller w/ the description.
     *
     * @return message for the user if other Os were changed, empty string otherwise.
     */
    QString commit();

signals:
    void signalQuery(const QString& query);

private:
    void rememberOutlines(const std::set<Outline*>& outlines);
    QStringList getClasses() const;
    void rotateTabs(int offset);
    QString helpHtml() const;
    QString advancedColumnsHelpHtml() const;

public slots:
    void slotPreviousTab();
    void slotNextTab();

private slots:
    /**
     * @brief Classes (IS class) might have changed > show what they expect (template).
     */
    void slotRefreshExpectations();
    void slotRefreshLabels();
};

}
#endif // M8RUI_SEMANTIC_EDIT_TABS_H
