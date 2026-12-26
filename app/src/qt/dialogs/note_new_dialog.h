/*
 note_new_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_NOTE_NEW_DIALOG_H
#define M8RUI_NOTE_NEW_DIALOG_H

#include <QtWidgets>

#include "../../lib/src/model/tag.h"
#include "../../lib/src/model/note_type.h"
#include "../../lib/src/mind/ontology/ontology_vocabulary.h"
#include "../../lib/src/mind/ontology/ontology.h"
#include "../../lib/src/model/stencil.h"
#include "../../lib/src/config/repository.h"
#include "../../lib/src/mind/semantics/semantics.h"

#include "../model_meta_definitions.h"
#include "../widgets/edit_tags_panel.h"

class QDialogButtonBox;

namespace m8r {

class NoteNewDialog : public QDialog
{
    Q_OBJECT

    class GeneralTab;

private:
    Ontology& ontology;

    GeneralTab* generalTab;

    QDialogButtonBox* buttonBox;

public:
    explicit NoteNewDialog(Ontology& ontology, QWidget* parent);
    NoteNewDialog(const NoteNewDialog&) = delete;
    NoteNewDialog(const NoteNewDialog&&) = delete;
    NoteNewDialog &operator=(const NoteNewDialog&) = delete;
    NoteNewDialog &operator=(const NoteNewDialog&&) = delete;
    ~NoteNewDialog();

    QString getNoteName() const;
    Stencil* getStencil() const;
    const NoteType* getNoteType() const;
    const std::vector<const Tag*>& getTags() const;
    int getProgress() const;
    QPushButton* getEmojisButton() const;
    bool isPositionBelow() const;
    bool isPositionAbove() const { return !isPositionBelow(); }
    bool isOpenInEditor() const;
    /**
     * @brief What the Shortcut Note stands for - invalid if it was not chosen.
     */
    SemanticTarget getShortcutTarget() const;
    void setShortcutTarget(const SemanticTarget& target);

    void show(
        const QString& path,
        std::vector<Stencil*>& stencils,
        Repository::RepositoryType repositoryType
    );

signals:
    void signalChooseShortcutTarget();
};

/**
 * @brief General tab of new Note dialog.
 */
class NoteNewDialog::GeneralTab : public QWidget
{
    Q_OBJECT

private:
    Ontology& ontology;

    QLabel* nameLabel;
    QLineEdit* nameEdit;
    QPushButton* emojisButton;
    QCheckBox* shortcutCheck;
    QWidget* targetPanel;
    QLineEdit* targetEdit;
    QPushButton* targetButton;
    SemanticTarget shortcutTarget;
    // name derived from the target - it is replaced when the target is changed
    QString suggestedName;
    QString outlinePath;
    QLabel* typeLabel;
    QComboBox* typeCombo;
    QLabel* progressLabel;
    QSpinBox* progressSpin;
    QLabel* stencilLabel;
    QComboBox* stencilCombo;
    QLabel* positionLabel;
    QComboBox* positionCombo;
    QLabel* viewEditLabel;
    QComboBox* viewEditCombo;

    EditTagsPanel* editTagsGroup;

public:
    explicit GeneralTab(Ontology& ontology, QWidget* parent);
    ~GeneralTab();

    QLineEdit* getNameEdit() const { return nameEdit; }
    QComboBox* getTypeCombo() const { return typeCombo; }
    const std::vector<const Tag*>& getTags() { return editTagsGroup->getTags(); }
    QSpinBox* getProgressSpin() const { return progressSpin; }
    QPushButton* getEmojisButton() const { return emojisButton; }
    QComboBox* getStencilCombo() const { return stencilCombo; }
    QComboBox* getPositionCombo() const { return positionCombo; }
    QComboBox* getViewEditCombo() const { return viewEditCombo; }

    bool isPositionBelow() const { return positionCombo->currentIndex()==1; }
    bool isOpenInEditor() const { return viewEditCombo->currentIndex()==0; }

    QPushButton* getTargetButton() const { return targetButton; }
    const SemanticTarget& getShortcutTarget() const { return shortcutTarget; }
    void setShortcutTarget(const SemanticTarget& target);

    void clean(const QString& path);

    void showFacet(Repository::RepositoryType repositoryType);

private slots:
    void slotNameChanged(const QString& name);
    void slotShortcutToggled(bool shortcut);
};

}

#endif // M8RUI_NOTE_NEW_DIALOG_H
