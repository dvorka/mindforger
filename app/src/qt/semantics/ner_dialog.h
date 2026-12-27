/*
 ner_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_NER_DIALOG_H
#define M8RUI_NER_DIALOG_H

#include <map>
#include <string>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief What to find by NER: classes and what NER should look for.
 *
 * It is the guide too: the user does not have to know that the prompt is attribute
 * ner-prompt of the Note which defines the class. The dialog only asks for changes, the
 * main window makes them.
 */
class NerDialog : public QDialog
{
    Q_OBJECT

private:
    Semantics& semantics;
    // prompts changed by the user, saved by the main window
    std::map<std::string,std::string> changedPrompts;
    // class > is every Notebook to have its own things
    std::map<std::string,bool> changedScopes;
    bool wingmanAvailable;

    QTableWidget* table;
    QLabel* emptyLabel;
    QLabel* promptLabel;
    QPlainTextEdit* promptEdit;
    QLabel* scopeLabel;
    QComboBox* scopeCombo;
    QLabel* savedToLabel;
    QPushButton* openButton;
    QCheckBox* wingmanCheck;
    QPushButton* addButton;
    QPushButton* findButton;

public:
    /**
     * @param where Notebook or Note to be searched.
     * @param wingman name of the LLM, empty if Wingman is not available.
     */
    explicit NerDialog(
        Semantics& semantics,
        const QString& where,
        const QString& wingman,
        QWidget* parent);
    NerDialog(const NerDialog&) = delete;
    NerDialog(const NerDialog&&) = delete;
    NerDialog& operator=(const NerDialog&) = delete;
    NerDialog& operator=(const NerDialog&&) = delete;
    ~NerDialog() override = default;

    /**
     * @brief Reload classes, prompts changed by the user are kept.
     */
    void refresh();
    /**
     * @brief Let the user change the prompt of the class.
     */
    void selectClass(const std::string& clazz);

    std::vector<std::string> getClasses() const;
    bool isWingman() const { return wingmanCheck->isChecked(); }
    const std::map<std::string, std::string>& getChangedPrompts() const
    { return changedPrompts; }
    const std::map<std::string, bool>& getChangedScopes() const
    { return changedScopes; }
    /**
     * @brief The changes were saved.
     */
    void clearChanges()
    {
        changedPrompts.clear();
        changedScopes.clear();
    }

signals:
    void signalAddCommonClasses();
    void signalOpenDefinition(const std::string& clazz);

private:
    std::string getCurrentClass() const;
    std::string getPrompt(const std::string& clazz) const;
    bool isPerNotebook(const std::string& clazz) const;
    /**
     * @brief Show what NER knows about the class.
     */
    void showHint(int row);
    void showPrompt();
    void updateButtons();
};

}
#endif // M8RUI_NER_DIALOG_H
