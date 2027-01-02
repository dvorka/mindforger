/*
 semantic_test_utils.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_TEST_UTILS_H
#define M8R_SEMANTIC_TEST_UTILS_H

#include <memory>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "../../../src/gear/file_utils.h"
#include "../../../src/install/installer.h"
#include "../../../src/mind/mind.h"

// header of tests of semantic memory only - they are written w/o prefixes
using namespace std;
using namespace m8r;

const string REPOSITORY_DIR{"/tmp/mf-unit-repository-cave"};
const string ML_MD{REPOSITORY_DIR + "/memory/ml.md"};
const string ML_CAVE{REPOSITORY_DIR + "/memory/ml.cave"};
const string AI_MD{REPOSITORY_DIR + "/memory/ai.md"};

inline void createRepository()
{
    removeDirectoryRecursively(REPOSITORY_DIR.c_str());
    Installer installer{};
    installer.createEmptyMindForgerRepository(REPOSITORY_DIR);
    stringToFile(
        ML_MD,
        "# Machine Learning <!-- Metadata: type: Outline; created: 2026-12-20 "
        "06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: "
        "2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nML notebook."
        "\n## Scorers <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: "
        "1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nScorers."
        "\n### RMSE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nRoot mean squared error, see [MAE](#mae)."
        "\n### MAE <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: 1; "
        "read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nMean absolute error."
        "\n");
    stringToFile(
        AI_MD,
        "# Artificial Intelligence <!-- Metadata: type: Outline; created: 2026-12-20 "
        "06:43:00; reads: 1; read: 2026-12-20 06:43:00; revision: 1; modified: "
        "2026-12-20 06:43:00; importance: 0/5; urgency: 0/5; -->"
        "\nAI notebook."
        "\n## Agents <!-- Metadata: type: Note; created: 2026-12-20 06:43:00; reads: "
        "1; read: 2026-12-20 06:43:00; revision: 1; modified: 2026-12-20 06:43:00; -->"
        "\nAgents."
        "\n");
}

inline unique_ptr<Mind> learnRepository(
    const string& configPath="/tmp/cfg-cave-test.md")
{
    MarkdownRepositoryConfigurationRepresentation repositoryConfigRepresentation{};
    Configuration& config = Configuration::getInstance();
    config.clear();
    config.setConfigFilePath(configPath);
    config.setActiveRepository(
        config.addRepository(RepositoryIndexer::getRepositoryForPath(REPOSITORY_DIR)),
        repositoryConfigRepresentation
    );
    unique_ptr<Mind> mind{new Mind{config}};
    mind->learn();
    mind->think().get();
    return mind;
}

inline Outline* outlineByKey(Mind& mind, const string& key)
{
    return mind.remind().getOutline(key);
}

inline string fileText(const string& path)
{
    unique_ptr<string> s{fileToString(path)};
    return s ? *s : string{};
}

const string ONTOLOGY_MD{REPOSITORY_DIR + "/memory/mindforger-ontology.md"};

inline Note* noteNamed(const Outline* o, const string& name)
{
    for(Note* n:o->getNotes()) if(n->getName() == name) return n;
    return nullptr;
}

inline void rememberClaims(Mind& mind, Note* note, const vector<CaveClaim>& claims)
{
    for(Outline* o:
        mind.remind().getSemantics().commit(SemanticTarget::of(note), claims))
    {
        mind.remind().remember(o);
    }
    mind.remind().remember(note->getOutline());
}

/**
 * @brief Write class EXPECTS term to the definition of the class as the user does.
 */
inline void rememberExpectations(
    Mind& mind, const string& clazz, const vector<string>& terms)
{
    Semantics& semantics = mind.remind().getSemantics();
    const ClassTerm* c = semantics.getVocabulary().getClass(clazz);
    Note* definition{nullptr};
    if(c && c->definition) {
        for(Note* n:c->definition->getOutline()->getNotes())
            if(n == c->definition) definition = n;
    } else {
        // used, but not defined: button in View/Ontology
        definition = semantics.define(TermId{TermKind::CLASS, clazz});
    }
    ASSERT_NE(nullptr, definition);
    vector<CaveClaim> claims = definition->getSemantics().claims;
    for(const string& term:terms)
        claims.push_back(CaveClaim::relationship(Semantics::VERB_EXPECTS, term));
    rememberClaims(mind, definition, claims);
}

inline size_t countFindings(
    const vector<OntologyFinding>& findings, OntologyFinding::Problem problem)
{
    return static_cast<size_t>(
        count_if(findings.begin(), findings.end(), [problem](const OntologyFinding& f) {
            return f.problem == problem;
        }));
}

using Problem = ReferenceFinding::Problem;

inline size_t countFindings(Mind& mind)
{
    return mind.remind().getSemantics().checkReferences().size();
}

using Rows = vector<vector<string>>;

/**
 * @brief Ontology w/ two taxonomies, only their roots have claims.
 */
inline unique_ptr<Mind> learnTaxonomies()
{
    createRepository();
    stringToFile(ONTOLOGY_MD,
        "# Ontology <!-- Metadata: type: Outline; tags: mindforger-ontology; -->\n\n"
        "# Relationship Types\n# Classes\n# Attributes\n# Taxonomies\n"
        "## Machine learning <!-- Metadata: type: Note; id: mlml; -->\n"
        "### Metric\nHow good it is.\n"
        "#### Evaluation metric\n"
        "##### Regression metric\n"
        "### Model\n"
        "## Road cycling <!-- Metadata: type: Note; id: rcrc; -->\n"
        "### Training\n"
        "#### Interval training\n");
    stringToFile(REPOSITORY_DIR + "/memory/mindforger-ontology.cave",
        "mindforger-ontology IS mf/notebook\nmindforger-ontology IS mf/ontology\n\n"
        "mindforger-ontology/machine-learning IS mf/note\n"
        "mindforger-ontology/machine-learning HAS mf/id: mlml\n"
        "mindforger-ontology/machine-learning HAS mf/name: \"Machine learning\"\n"
        "mindforger-ontology/machine-learning IS mf/taxonomy\n"
        "mindforger-ontology/machine-learning EXPECTS direction\n\n"
        "mindforger-ontology/road-cycling IS mf/note\n"
        "mindforger-ontology/road-cycling HAS mf/id: rcrc\n"
        "mindforger-ontology/road-cycling HAS mf/name: \"Road cycling\"\n"
        "mindforger-ontology/road-cycling IS mf/taxonomy\n"
        "mindforger-ontology/road-cycling EXPECTS distance\n");
    return learnRepository();
}

#endif // M8R_SEMANTIC_TEST_UTILS_H
