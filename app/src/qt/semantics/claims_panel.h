/*
 claims_panel.h     MindForger thinking notebook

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
#ifndef M8RUI_CLAIMS_PANEL_H
#define M8RUI_CLAIMS_PANEL_H

#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

#include "../model_meta_definitions.h"

namespace m8r {

class FindOutlineByNameDialog;
class FindNoteByNameDialog;

/**
 * @brief Attributes or relationships of O/N - edit and (read-only) view.
 *
 * Tree w/ groups:
 *
 * - Custom    ... user's claims (editable in edit mode) + rows expected by the class
 *                 (EXPECTS template) which become claims once filled in
 * - Incoming  ... relationships of other O/Ns pointing here (read-only)
 * - Generated ... claims computed from O/N (read-only)
 *
 * See skunkworks/semantic-memory/SM_DESIGN.md §7 and §8.
 */
class ClaimsPanel : public QWidget
{
    Q_OBJECT

public:
    enum class Kind { ATTRIBUTES, RELATIONSHIPS };
    enum class AddResult {
        NOT_PARSED,
        ADDED,
        ADDED_TO_OTHER,
        PRESENT,
        PRESENT_IN_OTHER
    };
    enum Column {
        COL_TERM,
        COL_VALUE,
        COL_CONTEXT,
        COL_TAGS,
        COL_CONFIDENCE,
        COL_COMMENT,
        COL_COUNT
    };

    // CaveClaim (w/ the fields not shown in the table) @ COL_TERM
    static constexpr int ROLE_CLAIM = Qt::UserRole + 1;
    // Outline* / Note* of the row target @ COL_TERM
    static constexpr int ROLE_OUTLINE = Qt::UserRole + 2;
    static constexpr int ROLE_NOTE = Qt::UserRole + 3;
    // relationship object CAVE ID @ COL_VALUE
    static constexpr int ROLE_ID = Qt::UserRole + 4;
    // class which expects the row (template row) @ COL_TERM
    static constexpr int ROLE_EXPECTED = Qt::UserRole + 5;
    // what is new and will be added to the Ontology - shown next to the value @
    // COL_VALUE
    static constexpr int ROLE_NOTICE = Qt::UserRole + 6;

private:
    Kind kind;
    bool editable;
    Semantics* semantics;
    SemanticTarget target;

    QLineEdit* quickAddLine;
    QPushButton* addButton;
    QTreeView* tree;
    QStandardItemModel* model;
    QStandardItem* customGroup;
    QStandardItem* incomingGroup;
    QStandardItem* systemGroup;
    QPushButton* removeButton;
    QPushButton* upButton;
    QPushButton* downButton;
    QPushButton* pickNotebookButton;
    QPushButton* pickNoteButton;
    QPushButton* pickClassButton;
    QPushButton* templateButton;
    // warning: new terms can't be defined
    QLabel* problemLabel;
    // the subject of all claims in the panel
    QLabel* selfLabel;
    QPushButton* copyIdButton;
    QCheckBox* advancedCheck;

    FindOutlineByNameDialog* findOutlineDialog;
    FindNoteByNameDialog* findNoteDialog;

    // parents of new classes chosen by the user (class > parent) - they are defined on
    // save
    std::map<std::string,std::string> newClassParents;

    bool dirty;
    bool loading;

public:
    explicit ClaimsPanel(Kind kind, bool editable, QWidget* parent);
    ClaimsPanel(const ClaimsPanel&) = delete;
    ClaimsPanel(const ClaimsPanel&&) = delete;
    ClaimsPanel& operator=(const ClaimsPanel&) = delete;
    ClaimsPanel& operator=(const ClaimsPanel&&) = delete;
    ~ClaimsPanel() override = default;

    Kind getKind() const { return kind; }
    bool isAttributes() const { return kind == Kind::ATTRIBUTES; }
    bool isEditable() const { return editable; }
    Semantics* getSemantics() const { return semantics; }

    /**
     * @brief Show claims of O/N.
     */
    void setTarget(Semantics* semantics, const SemanticTarget& target);
    void clear();

    /**
     * @brief Custom claims as edited by the user.
     */
    std::vector<CaveClaim> getClaims() const;
    const std::map<std::string, std::string>& getNewClassParents() const
    { return newClassParents; }
    /**
     * @brief Custom claims w/o template rows which were not filled in.
     */
    int getCustomCount() const
    { return customGroup ? customGroup->rowCount() - getMissingCount() : 0; }
    int getMissingCount() const;
    int getIncomingCount() const
    { return incomingGroup ? incomingGroup->rowCount() : 0; }
    int getSystemCount() const { return systemGroup ? systemGroup->rowCount() : 0; }
    /**
     * @brief Is there anything but generated claims (which every O/N has)?
     */
    bool hasUserRows() const {
        return (customGroup && customGroup->rowCount()) || getIncomingCount();
    }
    bool isDirty() const { return dirty; }

    /**
     * @brief Tab label w/ counts by origin: Attributes (custom/generated),
     *        Relationships (custom/generated/incoming).
     */
    QString getTabLabel() const;
    /**
     * @brief Explanation of the counts in the tab label.
     */
    QString getTabToolTip() const;
    /**
     * @brief Shortcut which rotates tabs - for tooltips of all tabs in the view and
     * editor.
     */
    static QKeySequence nextTabShortcut() {
        return QKeySequence{Qt::CTRL + Qt::SHIFT + Qt::Key_J};
    }
    static QString nextTabHint();

    void focusQuickAdd();
    /**
     * @brief Add the claim, or select the row which says the same already.
     *
     * @return false if the claim is there already.
     */
    bool addClaim(const CaveClaim& added);
    /**
     * @brief Add claim written in CAVE: key: value, VERB object or a whole claim (its
     * subject is ignored).
     */
    AddResult addCave(QString text);
    /**
     * @brief Add claims from more lines of CAVE.
     */
    void pasteCave(const QString& text);

    /**
     * @brief Show what the classes of O/N expect (template) as rows to be filled in.
     */
    void setExpectations(const std::vector<SemanticExpectation>& expectations);
    /**
     * @brief Query which finds O/Ns w/ the same attribute value or relationship as the
     * row.
     */
    QString getSimilarQuery(const QModelIndex& index) const;
    /**
     * @brief Accept (fact) or reject (negation) a #suggested custom row.
     */
    void reviewSuggestion(int row, bool accepted);

    /*
     * Delegate support
     */
    QStringList getTermCompletions() const;
    /**
     * @brief Verb or attribute (by the kind of the panel) - look from the Ontology.
     */
    const SemanticTerm* getTerm(const QString& name) const;
    QIcon getTermIcon(const QString& name) const;
    QString getTermTooltip(const QString& name) const;
    const AttributeTerm* getAttributeTerm(const QModelIndex& index) const;
    QString getObjectDisplay(const QString& id) const;
    void decorateRow(int row);
    /**
     * @brief Warning if the subject or the object is not of the class the verb expects,
     * empty if it fits.
     */
    QString getClassMisfit(const VerbTerm* verb, const std::string& object) const;

signals:
    void signalChanged();
    void signalNavigate(Outline* outline, Note* note);
    void signalQuery(const QString& query);
    void signalMakeTemplate();
    /**
     * @brief Quick-add line got a claim for the other panel (relationship in attributes
     * or vice versa).
     */
    void signalOtherKindClaim(const CaveClaim& claim, bool& added);

private slots:
    void slotQuickAdd();
    void slotRemove();
    void slotUp();
    void slotDown();
    void slotPickNotebook();
    void slotPickNote();
    void slotPickClass();
    void slotPickNotebookChosen();
    void slotPickNoteChosen();
    void slotAdvancedColumns(bool show);
    void slotItemChanged(QStandardItem* item);
    void slotActivated(const QModelIndex& index);
    void slotContextMenu(const QPoint& pos);

private:
    QStandardItem* addGroup(const QString& title);
    QList<QStandardItem*> createRow(
        const CaveClaim& claim,
        const SemanticTarget& t,
        bool editableRow,
        bool dimmed) const;
    void addRows(
        QStandardItem* group,
        const std::vector<SemanticRow>& rows,
        bool editableRow,
        bool dimmed);
    int currentCustomRow() const;
    /**
     * @brief Custom claim as edited by the user.
     */
    CaveClaim customClaim(int row) const;
    /**
     * @brief The first custom row before the end which says the same, -1 if there is
     * none.
     */
    int findDuplicate(const CaveClaim& claim, int end) const;
    void decorateRows();
    /**
     * @brief Notebooks and Notes can't be picked for IS and EXTENDS - these relate to
     * classes.
     */
    void updatePickers();
    /**
     * @brief Notice that the term is new or used w/o a definition, and the known one
     * which might have been meant.
     */
    QString getUndefinedTermNotice(const TermId& term) const;
    QString getUndefinedTermTooltip(const TermId& term) const;
    bool isMissing(int row) const;
    CaveClaim claimAt(const QModelIndex& index) const;
    void moveCustomRow(int delta);
    void setObjectOfCurrentRow(const std::string& id);
    void updateGroupTitles();
    void markDirty();
    bool eventFilter(QObject* watched, QEvent* event) override;
};

}
#endif // M8RUI_CLAIMS_PANEL_H
