/*
 semantics.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTICS_H
#define M8R_SEMANTICS_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../../model/outline.h"
#include "../../model/note.h"
#include "../ontology/ontology.h"
#include "semantic_vocabulary.h"

namespace m8r {

/**
 * @brief O or N which is the subject or the object of a claim.
 */
struct SemanticTarget
{
    Outline* outline{nullptr};
    // nullptr if the target is the O
    Note* note{nullptr};

    static SemanticTarget of(Outline* o) { SemanticTarget t{}; t.outline = o; return t; }
    static SemanticTarget of(Note* n) { SemanticTarget t{}; t.outline = n ? n->getOutline() : nullptr; t.note = n; return t; }

    bool isValid() const { return outline != nullptr; }
    bool isNote() const { return note != nullptr; }
    const std::string& getName() const { return note ? note->getName() : outline->getName(); }
    SemanticFrame& getFrame() const { return note ? note->getSemantics() : outline->getSemantics(); }
    const void* identity() const { return note ? static_cast<const void*>(note) : static_cast<const void*>(outline); }

    bool operator==(const SemanticTarget& o) const { return outline==o.outline && note==o.note; }
    bool operator!=(const SemanticTarget& o) const { return !(*this == o); }
};

/**
 * @brief Claim prepared for presentation: custom, system (generated) or incoming.
 */
struct SemanticRow
{
    CaveClaim claim;
    // relationship: resolved object; incoming: the source; invalid if not O/N
    SemanticTarget target;
};

/**
 * @brief Entity which can be the object of a relationship (completion).
 */
struct SemanticEntity
{
    std::string id;
    std::string name;
    SemanticTarget target;
};

/**
 * @brief Claim of the whole repository (custom or system) used by queries.
 */
struct SemanticFact
{
    std::string subject;
    // HAS for attributes
    std::string verb;
    std::string key;
    // attribute value or relationship object
    std::string value;
};

/**
 * @brief What instances of a class should have: CAVE "class EXPECTS term".
 *
 * Term is an attribute key (lowercase) or a VERB (uppercase).
 */
struct SemanticExpectation
{
    std::string clazz;
    std::string term;

    bool isAttribute() const;
    bool operator==(const SemanticExpectation& o) const { return clazz==o.clazz && term==o.term; }
};

/**
 * @brief Semantic layer facade used by the frontend.
 *
 * Provides CAVE IDs, vocabulary, system and incoming claims, identity
 * assignment and open world definition of unknown terms. The index is
 * rebuilt lazily after invalidate() - see CAVE_DESIGN.md §9.
 */
class Semantics
{
public:
    static constexpr const char* ONTOLOGY_FILE_NAME = "ontology.md";
    static constexpr const char* ONTOLOGY_NAME = "Ontology";
    static constexpr const char* SECTION_VERBS = "Verbs";
    static constexpr const char* SECTION_CLASSES = "Classes";
    static constexpr const char* SECTION_ATTRIBUTES = "Attributes";
    static constexpr const char* INCOMING_PREFIX = "← ";
    static constexpr const char* VERB_EXPECTS = "EXPECTS";
    static constexpr const char* VERB_EXTENDS = "EXTENDS";
    static constexpr const char* VERB_LINKS_TO = "LINKS-TO";
    static constexpr const char* VERB_LINKED_FROM = "LINKED-FROM";
    static constexpr const char* VERB_HAS_INSTANCE = "HAS-INSTANCE";
    static constexpr const char* KEY_MISSING = "mf/missing";

private:
    Ontology& ontology;
    const std::vector<Outline*>& outlines;
    // empty > unknown terms are not defined automatically (e.g. single file mode)
    std::string ontologyKey;
    // created, but not yet remembered Ontology O
    Outline* pendingOntology;

    SemanticVocabulary vocabulary;
    bool dirty;
    std::map<std::string,SemanticTarget> targets;
    std::map<const void*,std::string> ids;
    std::map<std::string,Outline*> outlinesByKey;
    std::map<std::string,std::vector<SemanticRow>> incoming;
    std::vector<std::string> foreignSubjects;
    // O/N > O/Ns linked from its description
    std::map<const void*,std::vector<SemanticTarget>> links;

    // repository wide fact base - built lazily: custom claims (cheap), then system claims (queries)
    enum class FactsLevel { NONE, CUSTOM, ALL };
    FactsLevel factsLevel;
    std::vector<SemanticFact> facts;
    std::map<std::string,std::vector<size_t>> factsBySubject;
    // relationship facts by object
    std::map<std::string,std::vector<size_t>> factsByObject;

public:
    explicit Semantics(Ontology& ontology, const std::vector<Outline*>& outlines);
    Semantics(const Semantics&) = delete;
    Semantics(const Semantics&&) = delete;
    Semantics& operator=(const Semantics&) = delete;
    Semantics& operator=(const Semantics&&) = delete;
    ~Semantics() = default;

    const std::vector<Outline*>& getOutlines() const { return outlines; }
    void setOntologyKey(const std::string& key) { ontologyKey = key; }
    const std::string& getOntologyKey() const { return ontologyKey; }

    /**
     * @brief Mark index as stale - call after any change of Os/Ns or their claims.
     */
    void invalidate() { dirty = true; factsLevel = FactsLevel::NONE; }

    const SemanticVocabulary& getVocabulary();

    /**
     * @brief CAVE ID of O/N - assigned (persisted) or provisional.
     */
    std::string getId(const SemanticTarget& target);
    SemanticTarget resolve(const std::string& id);
    /**
     * @brief Object which looks like O/N CAVE ID, but O/N does not exist (anymore).
     */
    bool isDangling(const std::string& id);

    std::vector<SemanticRow> getCustomRows(const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getSystemRows(const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getIncomingRows(const SemanticTarget& target);
    std::vector<SemanticEntity> getEntities();

    /**
     * @brief All custom and system claims of the repository (subject is CAVE ID).
     */
    const std::vector<SemanticFact>& getFacts();
    /**
     * @brief The class w/ all its super classes (EXTENDS+), cycle safe.
     */
    std::vector<std::string> getClassClosure(const std::string& clazz);
    /**
     * @brief The class w/ all its sub classes (EXTENDED-BY+), cycle safe.
     */
    std::set<std::string> getSubClasses(const std::string& clazz);
    /**
     * @brief Expectations of classes of the claims (IS class) - class templates.
     */
    std::vector<SemanticExpectation> getExpectations(const std::vector<CaveClaim>& claims);
    /**
     * @brief Expectations which are not satisfied by O/N.
     */
    std::vector<SemanticExpectation> getMissing(const SemanticTarget& target);
    /**
     * @brief Can unknown terms and templates be defined in the Ontology O (repository mode only)?
     */
    bool canDefine() const { return !ontologyKey.empty(); }
    /**
     * @brief Make terms expected by the class (template): class EXPECTS term.
     *
     * @return Ontology O which must be remembered (nullptr if nothing changed).
     */
    Outline* addExpectations(const std::string& clazz, const std::vector<std::string>& terms);

    /**
     * @brief Assign identities (O CAVE ID, N id + CAVE ID) needed to persist O semantics - call before O save.
     */
    void assignIdentities(Outline* outline);

    /**
     * @brief Set custom claims of O/N.
     *
     * Normalizes claims, gives identity to O/Ns which are objects of relationships
     * and defines unknown verbs, attribute keys and classes in the Ontology O.
     *
     * @return Os (other than the owner's O) which must be remembered.
     */
    std::set<Outline*> commit(const SemanticTarget& owner, const std::vector<CaveClaim>& claims);

private:
    void refresh();
    void refreshFacts(FactsLevel level);
    /**
     * @brief Class defined by the frame (IS mf/class + class: name), empty if it is not a definition.
     */
    static std::string definedClass(const SemanticFrame& frame);
    void addFacts(const std::string& subject, const SemanticFrame& frame);
    void addFact(const std::string& subject, const CaveClaim& claim);
    std::vector<SemanticExpectation> expectationsOf(const std::vector<std::string>& classes);
    bool isSatisfied(const SemanticTarget& target, const SemanticExpectation& expectation);
    std::vector<SemanticRow> systemRows(const SemanticTarget& target, bool attributes);
    bool ensureIdentity(const SemanticTarget& target);
    std::string uniqueNoteId(const Outline* outline) const;
    std::vector<SemanticTarget> linkTargets(const std::vector<std::string*>& description, Outline* outline);
    Outline* findOrCreateOntology();
    Note* newNote(Outline* o, const std::string& name, u_int16_t depth) const;
    Note* defineTerm(Outline* ontologyOutline, const std::string& section, const std::string& name, const std::vector<CaveClaim>& claims);
};

}
#endif // M8R_SEMANTICS_H
