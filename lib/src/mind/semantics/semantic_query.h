/*
 semantic_query.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_QUERY_H
#define M8R_SEMANTIC_QUERY_H

#include <string>
#include <utility>
#include <vector>

#include "semantics.h"

namespace m8r {

struct SemanticQueryResult
{
    // ?variables in the order of their first occurrence (w/o ?)
    std::vector<std::string> variables;
    // distinct bindings - values in the order of variables
    std::vector<std::vector<std::string>> rows;
    // is the variable a thing (O/N, class, entity) - an attribute value otherwise
    std::vector<bool> things;
    // empty if the query was parsed and evaluated
    std::string error;
    // there were too many rows: some of the found ones might be missing
    bool truncated{false};
    // rows are ordered by MATCHES, the best first
    bool ranked{false};
};

/**
 * @brief CAVE-Q subset over custom and generated claims of the repository.
 *
 * Premises separated by comma are joined (AND):
 *
 * ```
 * ?x IS cls/regression-metric        class incl. sub classes, cls/ is optional
 * ?x USES core                       relationship, reverse verbs work too
 * ?x USES+ core                      one or more hops (* zero or more)
 * ?x HAS price                       attribute exists
 * ?x HAS price: ?p                   attribute value binding
 * ?x HAS direction: lower-is-better  attribute value
 * ?x HAS price < 1000                comparison: = != < <= > >= ~ (contains)
 * ?x HAS mf/name ~~ "^(how|why) "    regular expression
 * ?x MATCHES "boosting xgboost"      any of the words is in the name, ordered by BM25
 * ?p >= 100                          filter on a bound variable
 * NOT ?x HAS price                   negation as failure
 * _                                  wildcard
 * ```
 *
 * Numbers w/ units, ISO dates and text are compared - see CAVE book §5.2.
 */
class SemanticQuery
{
public:
    // ?x MATCHES "words" ranks things by their names - a keyword, not a relationship
    static constexpr const char* MATCHES = "MATCHES";
    // regular expression operator
    static constexpr const char* REGEX = "~~";
    // regular expressions search the beginning of longer values: the time grows w/ the
    // square of the length
    static constexpr size_t MAX_REGEX_CHARS = 1000;
    static constexpr size_t MAX_ROWS = 10000;
    // rows between premises - the next ones might leave just a few of them
    static constexpr size_t MAX_JOINED_ROWS = 200000;
    // queries run in the UI thread - a too general one must not freeze it
    static constexpr int MAX_MILLISECONDS = 5000;

    SemanticQuery() = delete;

    /**
     * @brief Run the query, a query over the time limit ends w/ an error and no rows.
     */
    static SemanticQueryResult run(
        Semantics& semantics,
        const std::string& query,
        int maxMilliseconds = MAX_MILLISECONDS);

    /**
     * @brief Queries derived from the vocabulary used in the repository: (description,
     * query).
     */
    static std::vector<std::pair<std::string, std::string>> suggestions(
        Semantics& semantics);

    /**
     * @brief Query which finds the uses of the term.
     */
    static std::string usesOf(TermKind kind, const std::string& name);
    /**
     * @brief Query which finds things w/ the same attribute value or relationship.
     */
    static std::string similarTo(const CaveClaim& claim);
    /**
     * @brief Why the (valid) query finds nothing: the first term which is not in the
     * Ontology, empty if all are.
     */
    static std::string unknownTerm(
        const SemanticVocabulary& vocabulary, const std::string& query);
    /**
     * @brief Compare attribute values: numbers (w/ units), ISO dates, text and regular
     * expressions (an invalid one does not match).
     */
    static bool compare(
        const std::string& value, const std::string& op, const std::string& operand);
    static bool isOperator(const std::string& token);
    /**
     * @brief Rows per value of the column, most frequent first - aggregation w/o COUNT
     * in CAVE-Q.
     */
    static std::vector<std::pair<std::string, size_t>> groupCounts(
        const SemanticQueryResult& result, size_t column);
};

}
#endif // M8R_SEMANTIC_QUERY_H
