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

#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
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

    static SemanticTarget of(Outline* o)
    {
        SemanticTarget t{};
        t.outline = o;
        return t;
    }
    static SemanticTarget of(Note* n)
    {
        SemanticTarget t{};
        t.outline = n ? n->getOutline() : nullptr;
        t.note = n;
        return t;
    }

    bool isValid() const { return outline != nullptr; }
    bool isNote() const { return note != nullptr; }
    const std::string& getName() const
    { return note ? note->getName() : outline->getName(); }
    SemanticFrame& getFrame() const
    { return note ? note->getSemantics() : outline->getSemantics(); }
    const void* identity() const
    {
        return note ? static_cast<const void*>(note)
                    : static_cast<const void*>(outline);
    }

    bool operator==(const SemanticTarget& o) const
    { return outline == o.outline && note == o.note; }
    bool operator!=(const SemanticTarget& o) const { return !(*this == o); }
};

/**
 * @brief What an ID stands for - shown w/ every ID so that a reference can't be
 * misread.
 */
enum class ThingKind {
    NOTEBOOK,
    NOTE,
    // cls/laptop, mf/note
    CLASS,
    // checkbox list item extracted from a N
    LIST_ITEM,
    // named in claims only e.g. person/alice
    FREE_ENTITY,
    // looks like a N of an existing O, but there is no such N
    MISSING,
    // more Os or Ns have the ID (copied files)
    AMBIGUOUS
};

/**
 * @brief Claim prepared for presentation: custom, generated or incoming.
 */
struct SemanticRow
{
    CaveClaim claim;
    // relationship: resolved object; incoming: the source; invalid if not O/N
    SemanticTarget target;
    // super class of a claimed class - what it says follows from the claim
    bool inherited{false};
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
 * @brief Class in the taxonomy - the parent is the closest previous class w/ a smaller
 * depth.
 */
struct ClassNode
{
    std::string name;
    size_t depth;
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
 * @brief How many facts use verbs, attribute keys and classes (IS) - health of the
 * Ontology.
 */
struct SemanticUses
{
    std::map<std::string,size_t> verbs;
    std::map<std::string,size_t> attributes;
    std::map<std::string,size_t> classes;
};

/**
 * @brief Term and the number of things (Notebooks, Notes, ...) which use it.
 */
struct SemanticTermUse
{
    TermId term;
    size_t uses;
};

/**
 * @brief Machine suggestion (#suggested claim) somewhere in the repository - for
 * review.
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
 * @brief Claim about a thing which might not exist yet.
 */
struct SemanticStatement
{
    std::string subject;
    CaveClaim claim;
    // O whose .cave holds the claim if the subject is not O/N
    Outline* owner{nullptr};
};

/**
 * @brief Checkbox list item extracted from a Notebook w/ "extract: list-items" (derived
 * entity).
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
    bool operator==(const SemanticExpectation& o) const
    { return clazz == o.clazz && term == o.term; }
};

/**
 * @brief There must be exactly one Ontology Notebook (mindforger-ontology tag).
 */
enum class OntologyState
{
    // single file mode - terms can't be defined
    UNAVAILABLE,
    // none yet - created when the first term is defined
    MISSING,
    // none, but there is one in limbo - to be restored (or replaced) by the user
    DELETED,
    READY,
    // more of them - the user has to choose one
    AMBIGUOUS
};

/**
 * @brief What the check of the Ontology Notebook found - see
 * skunkworks/semantic-memory/SM_DESIGN.md §20.
 */
struct OntologyFinding
{
    enum class Problem {
        // repaired by adding a N to the Ontology
        NO_SECTION, UNDEFINED,
        // reported only - it is up to the user what to do w/ existing Ns
        // (DUPLICATE is a macro in Windows headers)
        INCOMPLETE, DUPLICATE_TERM, ELSEWHERE, IGNORED_TAXONOMY
    };

    Problem problem;
    // section: the name is the name of the section
    TermId term;
    // undefined: claim which uses the term, known term w/ almost the same name (typo?)
    std::string example;
    std::string similar;
    // reported: O/N w/ the definition
    SemanticTarget definition;
    // duplicate: O/N w/ the definition which is used instead of it
    SemanticTarget used{};

    bool isRepairable() const
    { return problem == Problem::NO_SECTION || problem == Problem::UNDEFINED; }
};

/**
 * @brief Reference or claims which MindForger can't safely attach - see
 * skunkworks/semantic-memory/SM_DESIGN.md §21.
 */
struct ReferenceFinding
{
    enum class Problem {
        // more Os or Ns have the ID: which one keeps it?
        SHARED_ID,
        // claims of a N (or O) which was not found: which one is it?
        DETACHED,
        // the ID is used, nothing has it, but the name of a new O/N gives it: is it the
        // same thing?
        SAME_NAME,
        // the ID of a N which does not exist (anymore) is used
        MISSING,
        // .cave file w/o its Markdown file: which O does it belong to?
        LOST_FILE
    };

    Problem problem;
    // ID or path of the .cave file
    std::string id;
    // detached: name and id of the N when it was saved
    std::string name;
    std::string noteId;
    // claims it is about
    std::vector<std::string> claims;
    // what it can be, the most likely first
    std::vector<SemanticTarget> candidates;
    // Os which have the ID, the detached claims or claims which use the ID
    std::set<Outline*> outlines;
};

enum class ReferenceDecision {
    // it is the target: it keeps the ID or gets the claims
    ASSIGN,
    // the target is another thing: it gets its own ID
    SEPARATE,
    // remove the claims (.cave file is moved to limbo)
    REMOVE
};

/**
 * @brief Semantic memory facade used by the frontend.
 *
 * Provides CAVE IDs, vocabulary, generated and incoming claims, identity
 * assignment and open world definition of unknown terms. The index is
 * rebuilt lazily after invalidate() - see skunkworks/semantic-memory/SM_DESIGN.md §9.
 */
class Semantics
{
public:
    // defaults of a new Ontology O - it is identified by its tag, both can be changed
    static constexpr const char* ONTOLOGY_FILE_NAME = "mindforger-ontology";
    static constexpr const char* ONTOLOGY_NAME = "MindForger Ontology";
    // sections of the Ontology O - a relationship type is a CAVE verb
    static constexpr const char* SECTION_RELATIONSHIP_TYPES = "Relationship Types";
    static constexpr const char* SECTION_CLASSES = "Classes";
    // for order only - a taxonomy is marked by IS mf/taxonomy anywhere in the Ontology
    static constexpr const char* SECTION_TAXONOMIES = "Taxonomies";
    // root of the taxonomy which every new Ontology has: goal, idea, question, ...
    static constexpr const char* TAXONOMY_THOUGHT = "Thought";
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
    static constexpr const char* VERB_ABOUT = "ABOUT";
    // Shortcut Ns: "X >>>"
    static constexpr const char* VERB_SHORTCUT_TO = "SHORTCUT-TO";
    static constexpr const char* VERB_SHORTCUT_FROM = "SHORTCUT-FROM";
    static constexpr const char* KEY_BROKEN_SHORTCUT = "mf/broken-shortcut";
    static constexpr const char* SHORTCUT_WITHOUT_TARGET = "no target";
    // O opt-in of deterministic extraction rules: extract: headers | list-items
    static constexpr const char* KEY_EXTRACT = "extract";
    static constexpr const char* EXTRACT_HEADERS = "headers";
    static constexpr const char* EXTRACT_LIST_ITEMS = "list-items";
    // class of list items of the O (default item), keywords of class definitions
    static constexpr const char* KEY_ITEM_CLASS = "item-class";
    static constexpr const char* KEY_KEYWORDS = "keywords";
    static constexpr const char* DEFAULT_ITEM_CLASS = "item";
    // names of an entity - its ID has neither diacritics nor upper case letters
    static constexpr const char* KEY_NAME = "name";
    static constexpr const char* KEY_ALIAS = "alias";

private:
    Ontology& ontology;
    const std::vector<Outline*>& outlines;
    // directory w/ Os, empty in single file mode (unknown terms can't be defined there)
    std::string memoryPath;
    // key of the Ontology O in limbo, empty if there is none
    std::string deletedOntology;

    SemanticVocabulary vocabulary;
    bool dirty;
    // the index is made from scratch, otherwise results of Os which are not among the
    // changed ones are reused
    bool allChanged;
    std::set<const Outline*> changedOutlines;
    size_t revision;
    std::unordered_map<std::string,SemanticTarget> targets;
    std::unordered_map<const void*,std::string> ids;
    // ID used by claims or foreign frames > Os which use it
    std::map<std::string,std::set<Outline*>> references;
    // ID > O/Ns which have it - never resolved until the user chooses one
    std::map<std::string,std::vector<SemanticTarget>> sharedIds;
    std::vector<ReferenceFinding> referenceFindings;
    bool referenceFindingsReady;
    // .cave files w/o Markdown files
    std::vector<std::string> lostFiles;
    // Os w/ identities which are not saved yet
    std::set<Outline*> unsavedIdentities;
    std::map<std::string,Outline*> outlinesByKey;
    std::map<std::string,std::vector<SemanticRow>> incoming;
    std::vector<std::string> foreignSubjects;
    /**
     * @brief Links found in a text - kept until the text is changed, parsing of all
     * texts is slow.
     */
    // web domains (true) and paths of the other links in the order of the text
    typedef std::vector<std::pair<bool,std::string>> Links;
    struct TextLinks
    {
        // hash of an empty text, which has no links
        size_t textHash{0};
        Links links;
    };
    std::unordered_map<const void*,TextLinks> textLinks;
    std::unordered_map<const void*,TextLinks> previousTextLinks;
    // fingerprints of Os when they were indexed - save of an O which has the same one
    // keeps the index
    std::unordered_map<const Outline*,size_t> indexedOutlines;
    // Ns of Os when they were indexed - deleted Ns must not be found in reused results
    std::unordered_map<const Outline*,std::vector<Note*>> indexedNotes;
    // N > slug of its name
    std::unordered_map<const Note*,std::string> slugs;
    // O > anchor > N
    std::map<const Outline*,std::unordered_map<std::string,Note*>> anchors;
    // O/N > O/Ns linked from its description
    std::unordered_map<const void*,std::vector<SemanticTarget>> links;
    // O/N > generated attributes derived from its description (web domains,
    // attachments, broken links)
    std::unordered_map<const void*,std::vector<CaveClaim>> linkClaims;
    // Os w/ anchor claims - other Os skip the (linear) ancestor walk
    std::set<const Outline*> anchoredOutlines;
    // N in a taxonomy > its frame w/ the class definition derived from its position
    std::unordered_map<const Note*,SemanticFrame> taxonomyFrames;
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
    // thing > facts about list items which it is, or which refer to it
    std::unordered_map<std::string,std::vector<SemanticFact>> itemFacts;
    bool itemFactsReady;

    // repository wide fact base - built lazily: custom claims (cheap), then generated
    // claims (queries)
    enum class FactsLevel { NONE, CUSTOM, ALL };
    FactsLevel factsLevel;
    std::vector<SemanticFact> facts;
    // claims of the user are the first ones
    size_t customFacts;
    SemanticUses uses;
    bool usesCounted;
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
    void setMemoryPath(const std::string& path) { memoryPath = path; }
    void setDeletedOntology(const std::string& key) { deletedOntology = key; }
    const std::string& getDeletedOntology() const { return deletedOntology; }

    /**
     * @brief Mark index as stale - call after any change of Os/Ns or their claims.
     */
    void invalidate()
    {
        allChanged = true;
        markAsStale();
    }
    /**
     * @brief Mark index as stale, but only the given O was changed: what was found out
     * about the other ones is reused, which is several times faster.
     */
    void invalidate(const Outline* changed)
    {
        changedOutlines.insert(changed);
        markAsStale();
    }
    /**
     * @brief Number which is changed by invalidate(): caches of others depend on it.
     */
    size_t getRevision() const { return revision; }
    void setIncludeSuggested(bool include) {
        if(include != includeSuggested) {
            includeSuggested = include;
            factsLevel = FactsLevel::NONE;
        }
    }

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
    /**
     * @brief ID to be used in claims about O/N: class ID if it defines a class, its own
     * ID otherwise.
     */
    std::string getClaimId(const SemanticTarget& target);

    std::vector<SemanticRow> getCustomRows(
        const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getSystemRows(
        const SemanticTarget& target, bool attributes);
    std::vector<SemanticRow> getIncomingRows(const SemanticTarget& target);
    /**
     * @brief What the user might have meant: known term whose name differs by a typo
     * only, or the last segment of a class name w/ a path (bike/tire > tire); empty if
     * there is none.
     */
    std::string findSimilar(const TermId& term) const;
    std::vector<SemanticEntity> getEntities();
    /**
     * @brief Claims derived by anchors of the N's ancestors (children-are,
     * children-claim, EXCLUDES).
     */
    std::vector<CaveClaim> getAnchorClaims(const Note* note);
    /**
     * @brief Where is the subject of the Shortcut N ("X >>>") described?
     *
     * SHORTCUT-TO claim (survives renames), the first link to O/N, or N of the same
     * name (extract: headers).
     */
    SemanticTarget getShortcutTarget(const Note* note);
    /**
     * @brief Broken link of the Shortcut N which can be repaired as its target is
     * known, empty otherwise.
     */
    std::string getRepairableShortcutLink(const Note* note);
    /**
     * @brief Shortcut Ns which lose their target when O, or N w/ its children, is
     * deleted.
     */
    std::vector<Note*> getShortcutsTo(const SemanticTarget& target);
    /**
     * @brief List items of the Os which opted in (extract: list-items) w/ their derived
     * claims. They are valid until the index is changed.
     */
    const std::vector<SemanticItem>& getItems(Outline* outline);
    /**
     * @brief All #suggested claims of the repository.
     */
    std::vector<SemanticSuggestion> getSuggestions();
    /**
     * @brief Add suggestions (machine claims) to the frame of the subject - rejected
     * and present ones are skipped.
     *
     * @return the O to be saved or nullptr if nothing was added.
     */
    Outline* suggest(
        const std::string& subject,
        const std::vector<CaveClaim>& suggested,
        Outline* owner);
    Outline* suggest(
        const std::string& subject, const CaveClaim& suggested, Outline* owner)
    {
        return suggest(subject, std::vector<CaveClaim>{suggested}, owner);
    }
    /**
     * @brief Accept or reject the suggestions. Accepted claims become facts, new terms
     * which they use are added to the Ontology (which must exist) as if the user wrote
     * them.
     *
     * @return Os to be saved.
     */
    std::set<Outline*> review(
        const std::vector<SemanticSuggestion>& suggestions, bool accepted);
    /**
     * @brief Add claims decided by the user at once. The same statement which was
     * suggested or decided otherwise before is replaced.
     *
     * @return Os to be saved.
     */
    std::set<Outline*> addClaims(const std::vector<SemanticStatement>& statements);
    /**
     * @brief Did the user say that the claim about the thing is false?
     */
    bool isRejected(const std::string& subject, const CaveClaim& claim);
    /**
     * @brief Instances of the class and its sub classes: ID > names, the one to be
     * shown is the first.
     */
    std::map<std::string,std::vector<std::string>> getInstances(
        const std::string& clazz);
    /**
     * @brief Name of a thing which is not O/N (its attribute name), empty if it has
     * none.
     */
    std::string getEntityName(const std::string& id);
    /**
     * @brief Is the thing in the O, or do claims of the O speak about it?
     */
    bool isKnownIn(const std::string& id, const Outline* outline);
    /**
     * @brief Canonical entity for an alias (alias: attribute) or the exact name of an
     * O/N (if unambiguous), the name itself if none.
     */
    std::string canonical(const std::string& name);
    /**
     * @brief Keyword dictionary: keyword > class (keywords: of class definitions).
     */
    const std::map<std::string, std::string>& getKeywords()
    {
        refresh();
        return keywordClasses;
    }

    /**
     * @brief All custom and generated claims of the repository (subject is CAVE ID).
     */
    const std::vector<SemanticFact>& getFacts();
    /**
     * @brief Claims of the user and extracted list items whose subject or object is the
     * thing - fast, other generated facts are not needed.
     */
    std::vector<SemanticFact> getFactsAbout(const std::string& id);
    /**
     * @brief Frames of O, its Ns and list items w/ both custom and generated claims.
     *
     * Generated ones are tagged by CAVE_TAG_GENERATED. O and its Ns are not changed.
     */
    std::vector<SemanticFrame> getCompleteFrames(Outline* outline);
    /**
     * @brief Names of direct super classes (EXTENDS relationships and extends
     * attributes).
     */
    std::vector<std::string> getParentClasses(const std::string& clazz);
    /**
     * @brief Where the class is in the tree of classes: path from the root to every
     * parent, e.g. "ml > problem-types", empty if it has no parent.
     */
    std::vector<std::string> getClassPlaces(const std::string& clazz);
    /**
     * @brief Taxonomy of classes (w/o generated ones) from roots to leaves, siblings by
     * name.
     *
     * A class w/ more parents is below each of them, classes extending each other start
     * as a root. Children of repeated classes are left out if the tree is huge.
     */
    std::vector<ClassNode> getClassTree();
    /**
     * @brief IDs of the class (name or ID) and all its super classes (EXTENDS+), cycle
     * safe.
     */
    std::vector<std::string> getClassClosure(const std::string& clazz);
    /**
     * @brief IDs of the class (name or ID) and all its sub classes (EXTENDED-BY+),
     * cycle safe.
     */
    std::set<std::string> getSubClasses(const std::string& clazz);
    /**
     * @brief IDs of classes of the thing (own claims and anchors) followed by their
     * super classes.
     */
    std::vector<std::string> getClassesOf(const std::string& id);
    /**
     * @brief Uses of terms by all facts (custom, derived and generated).
     */
    const SemanticUses& getUses();
    /**
     * @brief Uses of terms by claims of the user - fast, generated facts are not
     * needed.
     */
    SemanticUses getCustomUses();
    /**
     * @brief Used terms whose definitions would be lost if the Ontology N was deleted
     * w/ its children.
     *
     * Uses by the deleted Ns themselves are not counted.
     */
    std::vector<SemanticTermUse> getUsedDefinitions(Note* note);
    /**
     * @brief Expectations of classes of the claims (IS class) - class templates.
     */
    std::vector<SemanticExpectation> getExpectations(
        const std::vector<CaveClaim>& claims);
    /**
     * @brief Expectations which are not satisfied by O/N.
     */
    std::vector<SemanticExpectation> getMissing(const SemanticTarget& target);
    /**
     * @brief All Os marked as the Ontology - there should be just one.
     */
    std::vector<Outline*> getOntologies() const;
    OntologyState getOntologyState() const;
    /**
     * @brief The Ontology O, nullptr unless READY.
     */
    Outline* getOntology() const;
    /**
     * @brief Os which can become the Ontology: marked ones and Os w/ definitions (O >
     * their number).
     */
    std::map<Outline*,size_t> getOntologyCandidates() const;
    /**
     * @brief Can unknown terms be defined? MindForger never guesses which
     * O to use.
     */
    bool canDefine() const {
        OntologyState s = getOntologyState();
        return s == OntologyState::MISSING
            || (s == OntologyState::READY && !getOntology()->isReadOnly());
    }
    /**
     * @brief New Ontology O w/ sections and taxonomy Thought -
     * to be remembered by the caller.
     */
    Outline* createOntology();
    /**
     * @brief Define a used or customize a builtin term: its new definition N has what
     * is known about the term.
     *
     * @return the N, its O must be remembered (nullptr if the term can't be defined).
     */
    Note* define(const TermId& term);
    /**
     * @brief Add the root N of a new taxonomy to the Ontology.
     *
     * @return the N, its O must be remembered (nullptr if the class is defined already,
     * the name has no Latin letter or digit, or terms can't be defined).
     */
    Note* defineTaxonomy(const std::string& name);
    /**
     * @brief Add taxonomy Thought (goal, idea, question, ...), or its missing classes,
     * to the existing Ontology. Classes defined by the user are left where they are.
     *
     * @return the root N, its O must be remembered (nullptr if nothing was added).
     */
    Note* defineThoughts();
    /**
     * @brief Can NER attributes of the class be changed? Its definition must be
     * writeable.
     */
    bool canSetNer(const std::string& clazz);
    /**
     * @brief Say what NER should look for (ner-prompt of the class definition), the
     * class is defined if it is not yet. Empty prompt is removed.
     *
     * @return O which must be remembered (nullptr if nothing changed).
     */
    Outline* setNerPrompt(const std::string& clazz, const std::string& prompt);
    /**
     * @brief Say whether things of the class are separate in every Notebook - see
     * SemanticVocabulary::isPerNotebook().
     *
     * @return O which must be remembered (nullptr if nothing changed).
     */
    Outline* setPerNotebook(const std::string& clazz, bool perNotebook);
    /**
     * @brief Classes w/ tuned prompts: person, organization, country and city.
     */
    static std::vector<std::string> commonNerClasses();
    /**
     * @brief Define common classes which are missing, and give a prompt to those which
     * have none. What the user wrote is never changed.
     *
     * @return Os which must be remembered.
     */
    std::set<Outline*> defineCommonNerClasses();
    std::vector<OntologyFinding> checkOntology();
    /**
     * @brief Add what is missing - existing Ns are never changed, moved or deleted.
     *
     * @return Ontology O which must be remembered (nullptr if nothing changed).
     */
    Outline* repairOntology(const std::vector<OntologyFinding>& findings);
    /**
     * @brief IDs, claims and files which need a decision of the user.
     */
    const std::vector<ReferenceFinding>& checkReferences();
    /**
     * @brief Apply the decision of the user (lost files are handled by Memory).
     *
     * @return changed Os which must be remembered.
     */
    std::set<Outline*> resolveReference(
        ReferenceFinding finding,
        ReferenceDecision decision,
        const SemanticTarget& target);
    const std::vector<std::string>& getLostFiles() const { return lostFiles; }
    void setLostFiles(const std::vector<std::string>& files)
    {
        lostFiles = files;
        invalidate();
    }
    /**
     * @brief Os whose identities were assigned since the last call - whatever refers to
     * them must find them.
     */
    std::set<Outline*> takeUnsavedIdentities();

    /**
     * @brief Assign identities (O CAVE ID, N id + CAVE ID) needed to persist O
     * semantics - call before O save.
     */
    void assignIdentities(Outline* outline);

    /**
     * @brief Class defined by the frame (IS mf/class + class: name), empty if it is not
     * a definition.
     */
    static std::string definedClass(const SemanticFrame& frame);
    /**
     * @brief Class defined by N: by its claims, or by its position in a taxonomy.
     *
     * Empty if N is a duplicate which is ignored, because the class is defined by
     * another N.
     */
    std::string getDefinedClass(Note* note);
    /**
     * @brief New name of the class whose definition N was changed, empty if it was not
     * renamed.
     *
     * The class is renamed by its attribute (class: name), or by the name of N if they
     * were the same.
     */
    std::string renamedClass(
        Note* definition, const std::string& oldNoteName, const std::string& oldClass);
    /**
     * @brief Number of claims which refer to the class by O.
     */
    std::map<Outline*,size_t> getClassClaims(const std::string& clazz);
    /**
     * @brief Rename the class in its definition and in all claims which refer to it.
     *
     * @return Os which must be remembered.
     */
    std::set<Outline*> renameClass(const std::string& from, const std::string& to);

    /**
     * @brief Set custom claims of O/N.
     *
     * Normalizes claims, gives identity to O/Ns which are objects of relationships
     * and defines new relationships (verbs), attribute keys and classes in the Ontology
     * O. Terms which are used already, but not defined, are left to the user (Ontology
     * check).
     *
     * @param newClassParents class > its parent, used only for classes which are
     * defined by this commit.
     * @return Os (other than the owner's O) which must be remembered.
     */
    std::set<Outline*> commit(
        const SemanticTarget& owner,
        const std::vector<CaveClaim>& claims,
        const std::map<std::string,std::string>& newClassParents = {});
    /**
     * @brief Descendants of N (and its list items) will be instances of the class
     * instead of the former ones.
     *
     * @return Os (other than O of N) which must be remembered - see commit().
     */
    std::set<Outline*> classifyChildren(Note* note, const std::string& classIdOrName);

private:
    void markAsStale()
    {
        dirty = true;
        factsLevel = FactsLevel::NONE;
        revision++;
    }
    void refresh();
    /**
     * @brief Drop what the index knows about changed Os.
     *
     * @return Os whose results are reused.
     */
    std::set<const Outline*> forgetChanged();
    void refreshFacts(FactsLevel level);
    void indexItemFacts();
    /**
     * @brief Uses of terms by the first count facts.
     */
    SemanticUses countUses(size_t count) const;
    /**
     * @brief Frame for claims about the subject: of O/N, or a foreign one (created if
     * needed) of the owner.
     *
     * @param o O of the frame.
     * @return nullptr if there is no O or it is read-only.
     */
    SemanticFrame* frameToChange(
        const std::string& subject, Outline* owner, Outline*& o);
    /**
     * @brief N which defines the class, nullptr if it is not defined.
     */
    Note* definitionOf(const std::string& clazz) const;
    /**
     * @brief N which defines the class - it is added to the Ontology if there is none.
     *
     * @return nullptr if the definition can't be changed.
     */
    Note* ensureClassDefinition(const std::string& clazz);
    /**
     * @brief Set attribute of the class definition, empty value removes it.
     *
     * @return O which must be remembered (nullptr if it can't be changed).
     */
    Outline* setDefinitionAttribute(
        const std::string& clazz, const std::string& key, const std::string& value);
    bool isClassAttribute(const std::string& key) const;
    /**
     * @brief Visit claims which refer to the class (its definition does not) - Os which
     * can be changed only.
     *
     * @param visit gets the claim and position of the class (w/ or w/o prefix) in its
     * value.
     */
    void eachClassUse(
        const std::string& clazz,
        const std::function<void(Outline*, SemanticFrame&, CaveClaim&, size_t)>& visit)
        const;
    /**
     * @brief Does the fact use the term, its reverse relationship or expect it
     * (template)?
     */
    bool isUse(const SemanticFact& fact, const TermId& term) const;
    /**
     * @brief Class defined by the frame of N (nullptr if it is not a frame of N), empty
     * if the definition is ignored: a class has just one.
     */
    std::string usedClass(const SemanticFrame& frame, const Note* note) const;
    void addFacts(
        const std::string& subject, const SemanticFrame& frame, const Note* note);
    /**
     * @brief Definitions of classes given by trees of Ns below IS mf/taxonomy.
     */
    void indexTaxonomies(Outline* ontologyOutline);
    /**
     * @brief Claims of O/N incl. the class definition derived from the taxonomy.
     */
    const SemanticFrame& frameOf(const SemanticTarget& target) const;
    /**
     * @brief Super classes up to the root for classes the thing IS or is ABOUT.
     *
     * Not facts: queries and templates follow the taxonomy themselves.
     */
    std::vector<SemanticRow> superClassRows(const SemanticTarget& target);
    void addFact(const std::string& subject, const CaveClaim& claim);
    std::vector<SemanticExpectation> expectationsOf(
        const std::vector<std::string>& classes);
    bool isSatisfied(
        const SemanticTarget& target, const SemanticExpectation& expectation);
    std::vector<SemanticRow> systemRows(
        const SemanticTarget& target, bool attributes, bool anchors = true);
    bool ensureIdentity(const SemanticTarget& target);
    /**
     * @brief Can't the ID be given to a new O/N? IDs which are used by claims are never
     * reused silently.
     */
    bool isTaken(const std::string& id, bool notebook) const;
    std::string provisionalId(const Outline* outline) const;
    /**
     * @brief Visit (and optionally change) IDs of things in the claim: object,
     * children-claim, ref attribute.
     */
    void visitReferences(
        CaveClaim& claim, const std::function<void(std::string&)>& visit) const;
    /**
     * @brief The thing is going to be referred to: it must have an ID which is not
     * given to anything else.
     */
    std::string secureReference(const std::string& id, std::set<Outline*>& changed);
    void renameId(
        const std::string& from,
        const std::string& to,
        const std::vector<Outline*>& where,
        std::set<Outline*>& changed);
    void findSharedIds();
    void findDetached();
    void findUnresolved();
    void findLostFiles();
    std::vector<std::string> claimsWith(const std::string& id);
    std::string uniqueNoteId(const Outline* outline) const;
    static Links findLinks(const std::vector<std::string*>& text);
    /**
     * @brief Hash of everything in O what the index depends on: structure, names, IDs,
     * claims, links.
     *
     * Metadata like timestamps, progress or tags are not indexed, generated claims read
     * them from O/N.
     */
    size_t fingerprint(
        Outline* outline,
        const std::function<const Links&(
            const void*, const std::vector<std::string*>&)>& linksOf) const;
    const TextLinks& getTextLinks(
        const void* owner, const std::vector<std::string*>& text);
    Note* getNoteByAnchor(const Outline* outline, const std::string& anchor);
    std::vector<SemanticTarget> scanLinks(
        const SemanticTarget& source,
        const std::vector<std::string*>& description,
        std::vector<CaveClaim>& claims);
    std::string resolveLinkPath(
        const std::string& path, const std::string& directory) const;
    std::vector<CaveClaim> anchorClaims(
        const std::vector<Note*>& ancestors,
        const std::string& subject,
        const SemanticFrame* own);
    std::vector<CaveClaim> headerRows(const SemanticTarget& target);
    static const CaveClaim* shortcutClaim(const Note* note);
    SemanticTarget linkedShortcutTarget(const Note* note) const;
    /**
     * @brief The first broken link to O/N in the text of N, empty if there is none.
     */
    std::string brokenNoteLink(const Note* note) const;
    bool isExtracting(const Outline* outline, const char* rule) const;
    void addDerivedFact(const std::string& subject, const CaveClaim& claim);
    /**
     * @brief All frames w/ their owners: the Ontology first - its definitions win.
     */
    void forEachFrame(
        const std::function<void(const SemanticFrame&, const SemanticTarget&)>& visit)
        const;
    Note* newNote(Outline* o, const std::string& name, u_int16_t depth) const;
    /**
     * @brief Offset of the section N in O - the section is added if it is missing.
     */
    size_t ensureSection(Outline* ontologyOutline, const std::string& section) const;
    /**
     * @brief Add the definition N to its section, or below the parent N in a taxonomy.
     */
    Note* defineTerm(
        Outline* ontologyOutline,
        const TermId& term,
        const std::vector<CaveClaim>& claims,
        const Note* parent=nullptr) const;
    Note* defineTaxonomyRoot(Outline* ontologyOutline, const std::string& name) const;
    /**
     * @brief Add classes of taxonomy Thought which are not defined yet.
     *
     * @return the root N (nullptr if class thought is defined by the user elsewhere).
     */
    Note* addThoughts(Outline* ontologyOutline) const;
    std::vector<CaveClaim> toDefinition(const TermId& term) const;
    /**
     * @brief The first custom claim which uses the term - facts must be refreshed.
     */
    std::string findExample(const TermId& term) const;
};

}
#endif // M8R_SEMANTICS_H
