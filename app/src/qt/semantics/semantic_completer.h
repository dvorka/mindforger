/*
 semantic_completer.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTIC_COMPLETER_H
#define M8RUI_SEMANTIC_COMPLETER_H

#include <functional>
#include <string>
#include <vector>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantic_completion.h"

namespace m8r {

/**
 * @brief Popup w/ proposals for the word which is being written to the line - see
 * SemanticCompletion.
 *
 * Nothing is written until the user picks a proposal (Down + Enter, Tab, click). The
 * only change made on its own is upper case of HAS, NOT and known relationships when
 * the word is finished by a space.
 */
class SemanticCompleter : public QObject
{
    Q_OBJECT

private:
    QLineEdit* line;
    std::function<Semantics*()> getSemantics;
    SemanticCompletion::Syntax syntax;
    std::string verb;

    QCompleter* completer;
    QStandardItemModel* model;
    SemanticCompletion::Context context;
    // candidates of the word - they are filtered as the user types
    std::vector<SemanticCompletion::Proposal> candidates;
    std::vector<SemanticCompletion::Proposal> proposals;
    bool stale;

public:
    /**
     * @param verb relationship for Syntax::OBJECT.
     */
    explicit SemanticCompleter(
        QLineEdit* line,
        const std::function<Semantics*()>& getSemantics,
        SemanticCompletion::Syntax syntax,
        const std::string& verb = std::string{});
    SemanticCompleter(const SemanticCompleter&) = delete;
    SemanticCompleter(const SemanticCompleter&&) = delete;
    SemanticCompleter& operator=(const SemanticCompleter&) = delete;
    SemanticCompleter& operator=(const SemanticCompleter&&) = delete;
    ~SemanticCompleter() override = default;

    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void complete();
    void pick(int row);
    QStandardItem* createItem(const SemanticCompletion::Proposal& proposal) const;
};

}
#endif // M8RUI_SEMANTIC_COMPLETER_H
