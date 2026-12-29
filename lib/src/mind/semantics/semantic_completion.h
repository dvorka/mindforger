/*
 semantic_completion.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_COMPLETION_H
#define M8R_SEMANTIC_COMPLETION_H

#include <string>
#include <vector>

#include "semantics.h"

namespace m8r {

/**
 * @brief Completion of claims and queries while the user types.
 *
 * What is offered is given by the position only: subject RELATIONSHIP object, HAS
 * attribute: value. IS and EXTENDS relate to classes, other relationships to Notebooks,
 * Notes and entities.
 */
class SemanticCompletion
{
public:
    enum class Syntax {
        // premises separated by comma: ?x IS class, ?x HAS key: value
        QUERY,
        // RELATIONSHIP object
        RELATIONSHIP,
        // key: value
        ATTRIBUTE,
        // object of a relationship which is given
        OBJECT
    };
    enum class Expected { NOTHING, RELATIONSHIP, ATTRIBUTE, VALUE, CLASS, THING };

    struct Context {
        Expected expected{Expected::NOTHING};
        // [begin, cursor) is replaced by the proposal
        size_t begin{0};
        // what was typed there
        std::string word;
        // relationship of the object or attribute of the value
        std::string term;
    };

    struct Proposal {
        // what the text is, a value might be a class or a thing (datatype)
        Expected kind;
        // name, ID or value to be written
        std::string text;
        // label of the term or name of the Notebook / Note
        std::string name;
        size_t uses;
        // instance of the class which the relationship expects, or a term which is not
        // generated
        bool fits;
    };

    static constexpr size_t MAX_PROPOSALS = 50;

    SemanticCompletion() = delete;

    /**
     * @brief What is expected at the end of the text (which is the text before the
     * cursor).
     */
    static Context at(
        const std::string& text,
        Syntax syntax,
        const std::string& verb = std::string{});
    /**
     * @brief Everything what can be written at the position.
     */
    static std::vector<Proposal> candidates(
        Semantics& semantics, const Context& context, Syntax syntax);
    /**
     * @brief Candidates whose text or name has the typed word, the best first.
     */
    static std::vector<Proposal> match(
        const std::vector<Proposal>& candidates, const Context& context);
    /**
     * @brief Uppercase finished NOT, HAS, MATCHES and known relationships, nothing else
     * is changed (nor the length).
     */
    static std::string uppercaseKeywords(
        const SemanticVocabulary& vocabulary, const std::string& text, Syntax syntax);
};

}
#endif // M8R_SEMANTIC_COMPLETION_H
