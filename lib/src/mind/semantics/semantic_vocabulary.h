/*
 semantic_vocabulary.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTIC_VOCABULARY_H
#define M8R_SEMANTIC_VOCABULARY_H

#include <map>
#include <string>
#include <vector>

#include "../../model/semantic_frame.h"

namespace m8r {

class Note;

/**
 * @brief Where does a term (verb, attribute key, class) come from.
 */
enum class TermOrigin {
    // CAVE standard vocabulary shipped w/ MindForger
    BUILTIN,
    // MindForger vocabulary used by generated claims - user cannot write it
    SYSTEM,
    // defined by a N in the Ontology (IS mf/verb, IS mf/attribute, IS mf/class)
    DEFINED,
    // used in a claim, but not defined (open world)
    USED
};

enum class TermKind { VERB, ATTRIBUTE, CLASS };

/**
 * @brief Verb, attribute and class may have the same name.
 */
struct TermId
{
    TermKind kind;
    std::string name;

    bool operator<(const TermId& o) const
    { return kind != o.kind ? kind < o.kind : name < o.name; }
};

/**
 * @brief Term of the vocabulary: what every verb, attribute key and class has.
 *
 * Definition N in the Ontology: claims (label, color, icon, example, ...) give the
 * look, the N text gives the description (first paragraph) - see
 * skunkworks/semantic-memory/SM_DESIGN.md §17.
 */
struct SemanticTerm {
    // verb, attribute key or class as written in claims
    std::string name;
    // optional: display name, color (#rrggbb), icon (emoji), example (CAVE claim)
    std::string label;
    std::string color;
    std::string icon;
    std::string example;
    // first paragraph of the definition N text, shipped for builtin terms
    std::string description;
    TermOrigin origin{TermOrigin::USED};
    const Note* definition{nullptr};

    /**
     * @brief Icon and label (or name) e.g. "📏 objective metric".
     */
    std::string getDisplayName() const;
};

struct VerbTerm : SemanticTerm {
    // reverse verb (USES > USED-BY), symmetric verb is its own reverse
    std::string reverse;
    // set for the reverse side (USED-BY is reverse of USES)
    std::string reverseOf;
    // optional classes of the subject and the object (domain and range)
    std::string subjectClass;
    std::string objectClass;
    // query ?x VERB ?y follows chains of the verb (VERB+)
    bool transitive{false};

    bool isSymmetric() const { return !reverse.empty() && reverse == name; }
};

struct AttributeTerm : SemanticTerm {
    std::string datatype;
    std::string unit;
    std::vector<std::string> values;
    // enum value > its description ("- value: description" lines of the definition N
    // text)
    std::map<std::string,std::string> valueDescriptions;
    bool multiple{true};
};

struct ClassTerm : SemanticTerm {
    std::string extends;
    // what NER should look for - complements the description
    std::string nerPrompt;
    // empty if the definition does not say it - see isPerNotebook()
    std::string nerScope;
    // root of a tree of classes
    bool taxonomy{false};
};

/**
 * @brief Vocabulary of the semantic memory: verbs, attribute keys and classes.
 *
 * Builtin and generated terms are complemented by terms defined in Ontology
 * Ns and by terms used in claims - see skunkworks/semantic-memory/SM_DESIGN.md §5.
 */
class SemanticVocabulary
{
public:
    // classes of definition frames
    static constexpr const char* CLASS_VERB = CAVE_CLASS_VERB;
    static constexpr const char* CLASS_ATTRIBUTE = CAVE_CLASS_ATTRIBUTE;
    static constexpr const char* CLASS_CLASS = CAVE_CLASS_CLASS;
    static constexpr const char* CLASS_TAXONOMY = CAVE_CLASS_TAXONOMY;
    // attributes of definition frames
    static constexpr const char* KEY_VERB = "verb";
    static constexpr const char* KEY_REVERSE = "reverse";
    static constexpr const char* KEY_COLOR = "color";
    static constexpr const char* KEY_KEY = "key";
    static constexpr const char* KEY_DATATYPE = "datatype";
    static constexpr const char* KEY_UNIT = "unit";
    static constexpr const char* KEY_VALUES = "values";
    static constexpr const char* KEY_MULTIPLE = "multiple";
    static constexpr const char* KEY_CLASS = "class";
    static constexpr const char* KEY_EXTENDS = "extends";
    static constexpr const char* KEY_NER_PROMPT = "ner-prompt";
    // are things of the same name the same thing in all Notebooks, or not?
    static constexpr const char* KEY_NER_SCOPE = "ner-scope";
    static constexpr const char* NER_SCOPE_WORKSPACE = "workspace";
    static constexpr const char* NER_SCOPE_NOTEBOOK = "notebook";
    static constexpr const char* KEY_LABEL = "label";
    static constexpr const char* KEY_ICON = "icon";
    static constexpr const char* KEY_EXAMPLE = "example";
    static constexpr const char* KEY_REVERSE_LABEL = "reverse-label";
    static constexpr const char* KEY_SUBJECT_CLASS = "subject-class";
    static constexpr const char* KEY_OBJECT_CLASS = "object-class";
    static constexpr const char* KEY_TRANSITIVE = "transitive";
    static constexpr const char* KEY_SYMMETRIC = "symmetric";
    // datatypes of attribute values
    static constexpr const char* DATATYPE_TEXT = "text";
    static constexpr const char* DATATYPE_NUMBER = "number";
    static constexpr const char* DATATYPE_QUANTITY = "quantity";
    static constexpr const char* DATATYPE_MONEY = "money";
    static constexpr const char* DATATYPE_DATE = "date";
    static constexpr const char* DATATYPE_DATETIME = "datetime";
    static constexpr const char* DATATYPE_BOOL = "bool";
    static constexpr const char* DATATYPE_ENUM = "enum";
    static constexpr const char* DATATYPE_REF = "ref";
    static constexpr const char* DATATYPE_URL = "url";
    static constexpr const char* DATATYPE_COLOR = "color";
    static constexpr const char* DATATYPE_EMOJI = "emoji";
    static constexpr const char* DATATYPE_CLASS = "class";
    // generated vocabulary
    static constexpr const char* SYSTEM_PREFIX = "mf/";
    static constexpr const char* SYSTEM_COLOR = "#757575";

    static const std::vector<std::string>& datatypes();
    /**
     * @brief Palette of term colors - readable on both light and dark themes.
     */
    static const std::vector<std::string>& palette();
    static std::string defaultColor(const std::string& name);
    static bool isSystemName(const std::string& name);
    /**
     * @brief Is a thing of the class, found by NER, valid in one Notebook only?
     *
     * Petr is the same person everywhere, but every project has its own Ingest data.
     * Classes action and task are per Notebook unless their definitions say otherwise.
     */
    bool isPerNotebook(const std::string& clazz) const;
    static bool isPerNotebookByDefault(const std::string& clazz);
    /**
     * @brief Generated class which is given by the user to define terms:
     * IS mf/class, mf/attribute, mf/verb, mf/taxonomy.
     */
    static bool isDefinitionClass(const std::string& name);
    void addSystemClass(const std::string& name, const std::string& description);
    /**
     * @brief Comma separated list (values: a, b, c), items trimmed.
     */
    static std::vector<std::string> splitList(const std::string& list);

private:
    std::map<std::string,VerbTerm> verbs;
    std::map<std::string,AttributeTerm> attributes;
    std::map<std::string,ClassTerm> classes;

public:
    explicit SemanticVocabulary();

    /**
     * @brief Forget defined and used terms - keep builtin and generated terms only.
     */
    void reset();

    /**
     * @brief Terms defined by the frame - the name is empty if the definition does not
     * say it.
     */
    static std::vector<TermId> definedTerms(const SemanticFrame& frame);
    /**
     * @brief Claims which define the term as it is known now (defaults for unknown
     * terms).
     */
    std::vector<CaveClaim> toDefinition(const TermId& id) const;
    /**
     * @brief Register terms defined by the frame - the first definition of the term
     * wins.
     */
    void define(const SemanticFrame& frame, const Note* definition);

    void useVerb(const std::string& verb);
    void useAttribute(const std::string& key);
    void useClass(const std::string& clazz);

    const VerbTerm* getVerb(const std::string& name) const;
    const AttributeTerm* getAttribute(const std::string& key) const;
    /**
     * @brief Class by its name (laptop) or ID (cls/laptop).
     */
    const ClassTerm* getClass(const std::string& name) const;
    /**
     * @brief Verb, attribute or class (looked up in this order) - nullptr if unknown.
     */
    const SemanticTerm* getTerm(const std::string& name) const;
    const SemanticTerm* getTerm(const TermId& id) const;

    /**
     * @brief Verb used to show the claim from the object's perspective (USES >
     * USED-BY), empty if unknown.
     */
    std::string getReverse(const std::string& verb) const;

    /**
     * @brief Known term = builtin, generated or defined (not only used).
     */
    bool isKnownVerb(const std::string& name) const;
    bool isKnownAttribute(const std::string& key) const;
    bool isKnownClass(const std::string& name) const;

    const std::map<std::string,VerbTerm>& getVerbs() const { return verbs; }
    const std::map<std::string, AttributeTerm>& getAttributes() const
    { return attributes; }
    const std::map<std::string,ClassTerm>& getClasses() const { return classes; }

private:
    VerbTerm& addVerb(
        const std::string& name,
        const std::string& reverse,
        TermOrigin origin,
        const std::string& description = "");
    AttributeTerm& addAttribute(
        const std::string& key,
        const std::string& datatype,
        TermOrigin origin,
        bool multiple = false,
        const std::string& description = "");
    void addEnumAttribute(
        const std::string& key,
        const std::vector<std::string>& values,
        bool multiple,
        const std::string& description);
    bool isDefined(const TermId& id) const;
    void defineVerb(
        const std::string& name, const SemanticFrame& frame, const SemanticTerm& look);
};

}
#endif // M8R_SEMANTIC_VOCABULARY_H
