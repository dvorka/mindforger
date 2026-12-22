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
 * @brief What an ID stands for - shown w/ every ID so that a reference can't be misread.
 */
enum class ThingKind {
    NOTEBOOK,
    NOTE,
    // cls/laptop, mf/note, mf-type/action
    CLASS,
    // checkbox list item extracted from a N
    LIST_ITEM,
    // named in claims only e.g. person/alice
    FREE_ENTITY,
    // looks like a N of an existing O, but there is no such N
    MISSING
};

/**
 * @brief Claim prepared for presentation: custom, generated or incoming.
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
 * @brief Claim of the whole repository (custom or generated) used by queries.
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
 * @brief How many facts use verbs, attribute keys and classes (IS) - health of the Ontology.
 */
struct SemanticUses
{
    std::map<std::string,size_t> verbs;
    std::map<std::string,size_t> attributes;
    std::map<std::string,size_t> classes;
};

/**
 * @brief What instances of a class should have: CAVE "class EXPECTS term".
 *
 * Term is an attribute key (lowercase) or a VERB (uppercase).
 */
/**
 * @brief Machine suggestion (#suggested claim) somewhere in the repository - for review.
 */
struct SemanticSuggestion
{
    // O whose .cave holds the claim (save it after accept/reject)
    Outline* outline{nullptr};
    SemanticFrame* frame{nullptr};
    size_t claim{0};
    std::string subject;
};

/**
 * @brief Checkbox list item extracted from a Notebook w/ "extract: list-items" (derived entity).
 */
struct SemanticItem
{
    std::string id;
    std::string label;
    // Note whose description lists the item
    Note* note{nullptr};
    // derived claims (IS class, name, status, category, ...)
    std::vector<CaveClaim> claims;
};

struct SemanticExpectation
{
    std::string clazz;
    std::string term;

    bool isAttribute() const;
    bool operator==(const SemanticExpectation& o) const { return clazz==o.clazz && term==o.term; }
};

/**
 * @brief Semantic memory facade used by the frontend.
 *
 * Provides CAVE IDs, vocabulary, generated and incoming claims, identity
 * assignment and open world definition of unknown terms. The index is
 * rebuilt lazily after invalidate() - see doc-sm/SM_DESIGN.md §9.
 */
class Semantics
{
public:
    static constexpr const char* ONTOLOGY_FILE_NAME = "ontology.md";
    static constexpr const char* ONTOLOGY_NAME = "Ontology";
    // sections of the Ontology O - relationships are CAVE verbs ("Verbs" is the legacy name of the section)
    static constexpr const char* SECTION_RELATIONSHIPS = "Relationships";
    static constexpr const char* SECTION_RELATIONSHIPS_LEGACY = "Verbs";
    static constexpr const char* SECTION_CLASSES = "Classes";
    static constexpr const char* SECTION_ATTRIBUTES = "Attributes";
    static constexpr const char* INCOMING_PREFIX = "← ";
    static constexpr const char* VERB_EXPECTS = "EXPECTS";
    static constexpr const char* VERB_EXTENDS = "EXTENDS";
    static constexpr const char* VERB_LINKS_TO = "LINKS-TO";
    static constexpr const char* VERB_LINKED_FROM = "LINKED-FROM";
    static constexpr const char* VERB_HAS_INSTANCE = "HAS-INSTANCE";
    static constexpr const char* KEY_MISSING = "mf/missing";
    static constexpr const char* KEY_DOMAIN = "mf/domain";
    static constexpr const char* KEY_ATTACHMENT = "mf/attachment";
    static constexpr const char* KEY_BROKEN_LINK = "mf/broken-link";
    // anchors: claims of a parent N for all its descendants (and list items)
    static constexpr const char* KEY_CHILDREN_ARE = "children-are";
    static constexpr const char* KEY_CHILDREN_CLAIM = "children-claim";
    static constexpr const char* VERB_EXCLUDES = "EXCLUDES";
    static constexpr const char* VERB_MENTIONS = "MENTIONS";
    static constexpr const char* VERB_ALIAS = "ALIAS";
    // O opt-in of deterministic extraction rules: extract: headers | list-items
    static constexpr const char* KEY_EXTRACT = "extract";
    static constexpr const char* EXTRACT_HEADERS = "headers";
    static constexpr const char* EXTRACT_LIST_ITEMS = "list-items";
    // class of list items of the O (default item), keywords of class definitions
    static constexpr const char* KEY_ITEM_CLASS = "item-class";
    static constexpr const char* KEY_KEYWORDS = "keywords";
    static constexpr const char* DEFAULT_ITEM_CLASS = "item";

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
    // O/N > generated attributes derived from its description (web domains, attachments, broken links)
    std::map<const void*,std::vector<CaveClaim>> linkClaims;
    // Os w/ anchor claims - other Os skip the (linear) ancestor walk
    std::set<const Outline*> anchoredOutlines;
    // keyword > class (dictionaries of class definitions)
    std::map<std::string,std::string> keywordClasses;
    // custom claims of foreign frames by subject - negations beat derived claims
    std::map<std::string,const SemanticFrame*> foreignFrames;
    // derived by rules, computed lazily once per index refresh
    std::map<const Outline*,std::vector<SemanticItem>> itemsCache;
    // IDs of the list items of all Os - built lazily by getKind()
    std::set<std::string> itemIds;
    bool itemIdsReady;
    std::map<const Note*,std::vector<CaveClaim>> headerCache;

    // repository wide fact base - built lazily: custom claims (cheap), then generated claims (queries)
    enum class FactsLevel { NONE, CUSTOM, ALL };
    FactsLevel factsLevel;
    std::vector<SemanticFact> facts;
    std::map<std::string,std::vector<size_t>> factsBySubject;
    // relationship facts by object
    std::map<std::string,std::vector<size_t>> factsByObject;
    // suggestions are not facts unless asked (query option)
    bool includeSuggested;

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
    void setIncludeSuggested(bool include) {
        if(include != includeSuggested) { includeSuggested = include; factsLevel = FactsLevel::NONE; }
    }
    bool isIncludeSuggested() const { return includeSuggested; }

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
    ThingKind getKind(const std::string& id);

    std::vector<SemanticRow> getCustomRows(const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getSystemRows(const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getIncomingRows(const SemanticTarget& target);
    std::vector<SemanticEntity> getEntities();
    /**
     * @brief Claims derived by anchors of the N's ancestors (children-are, children-claim, EXCLUDES).
     */
    std::vector<CaveClaim> getAnchorClaims(const Note* note);
    /**
     * @brief List items of the Os which opted in (extract: list-items) w/ their derived claims.
     */
    std::vector<SemanticItem> getItems(Outline* outline);
    /**
     * @brief All #suggested claims of the repository.
     */
    std::vector<SemanticSuggestion> getSuggestions();
    /**
     * @brief Add a suggestion (machine claim) to the frame of the subject - skipped if rejected or present.
     *
     * @return the O to be saved or nullptr if nothing was added.
     */
    Outline* suggest(const std::string& subject, const CaveClaim& suggested, Outline* owner);
    /**
     * @brief Canonical entity for an alias (alias: attribute) or the exact name of an O/N (if unambiguous),
     * the name itself if none.
     */
    std::string canonical(const std::string& name);
    /**
     * @brief Keyword dictionary: keyword > class (keywords: of class definitions).
     */
    const std::map<std::string,std::string>& getKeywords() { refresh(); return keywordClasses; }

    /**
     * @brief All custom and generated claims of the repository (subject is CAVE ID).
     */
    const std::vector<SemanticFact>& getFacts();
    /**
     * @brief IDs of the class (name or ID) and all its super classes (EXTENDS+), cycle safe.
     */
    std::vector<std::string> getClassClosure(const std::string& clazz);
    /**
     * @brief IDs of the class (name or ID) and all its sub classes (EXTENDED-BY+), cycle safe.
     */
    std::set<std::string> getSubClasses(const std::string& clazz);
    /**
     * @brief IDs of classes of the thing (own claims and anchors) followed by their super classes.
     */
    std::vector<std::string> getClassesOf(const std::string& id);
    /**
     * @brief Uses of terms by all facts (custom, derived and generated).
     */
    SemanticUses getUses();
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
    Outline* addExpectations(const std::string& classIdOrName, const std::vector<std::string>& terms);

    /**
     * @brief Assign identities (O CAVE ID, N id + CAVE ID) needed to persist O semantics - call before O save.
     */
    void assignIdentities(Outline* outline);

    /**
     * @brief Set custom claims of O/N.
     *
     * Normalizes claims, gives identity to O/Ns which are objects of relationships
     * and defines unknown relationships (verbs), attribute keys and classes in the Ontology O.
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
    std::vector<SemanticRow> systemRows(const SemanticTarget& target, bool attributes, bool anchors=true);
    bool ensureIdentity(const SemanticTarget& target);
    std::string uniqueNoteId(const Outline* outline) const;
    std::vector<SemanticTarget> scanLinks(const std::vector<std::string*>& description, Outline* outline, std::vector<CaveClaim>& claims);
    std::string resolveLinkPath(const std::string& path, const std::string& directory) const;
    std::vector<CaveClaim> anchorClaims(const std::vector<Note*>& ancestors, const std::string& subject, const SemanticFrame* own);
    std::vector<CaveClaim> headerRows(const SemanticTarget& target);
    bool isExtracting(const Outline* outline, const char* rule) const;
    void addDerivedFact(const std::string& subject, const CaveClaim& claim);
    Outline* findOrCreateOntology();
    Note* newNote(Outline* o, const std::string& name, u_int16_t depth) const;
    Note* defineTerm(Outline* ontologyOutline, const std::string& section, const std::string& name, const std::vector<CaveClaim>& claims);
};

}
#endif // M8R_SEMANTICS_H
