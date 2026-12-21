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
    // MindForger vocabulary used by generated (system) claims - user cannot write it
    SYSTEM,
    // defined by a N in the Ontology (IS mf/verb, IS mf/attribute, IS mf/class)
    DEFINED,
    // used in a claim, but not defined (open world)
    USED
};

struct VerbTerm {
    std::string name;
    std::string reverse;
    std::string color;
    TermOrigin origin{TermOrigin::USED};
    const Note* definition{nullptr};
};

struct AttributeTerm {
    std::string key;
    std::string datatype;
    std::string unit;
    std::vector<std::string> values;
    bool multiple{true};
    TermOrigin origin{TermOrigin::USED};
    const Note* definition{nullptr};
};

struct ClassTerm {
    std::string name;
    std::string extends;
    TermOrigin origin{TermOrigin::USED};
    const Note* definition{nullptr};
};

/**
 * @brief Vocabulary of the semantic layer: verbs, attribute keys and classes.
 *
 * Builtin and system terms are complemented by terms defined in Ontology
 * Ns and by terms used in claims - see CAVE_DESIGN.md §5.
 */
class SemanticVocabulary
{
public:
    // classes of definition frames
    static constexpr const char* CLASS_VERB = "mf/verb";
    static constexpr const char* CLASS_ATTRIBUTE = "mf/attribute";
    static constexpr const char* CLASS_CLASS = "mf/class";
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
    // system (generated) vocabulary
    static constexpr const char* SYSTEM_PREFIX = "mf/";
    static constexpr const char* SYSTEM_TYPE_PREFIX = "mf-type/";
    static constexpr const char* SYSTEM_COLOR = "#757575";

    static const std::vector<std::string>& datatypes();
    static std::string defaultColor(const std::string& name);
    static bool isSystemName(const std::string& name);

private:
    std::map<std::string,VerbTerm> verbs;
    std::map<std::string,AttributeTerm> attributes;
    std::map<std::string,ClassTerm> classes;

public:
    explicit SemanticVocabulary();

    /**
     * @brief Forget defined and used terms - keep builtin and system terms only.
     */
    void reset();

    /**
     * @brief Register term defined by the frame (if it is a definition frame).
     */
    void define(const SemanticFrame& frame, const Note* definition);

    void useVerb(const std::string& verb);
    void useAttribute(const std::string& key);
    void useClass(const std::string& clazz);

    const VerbTerm* getVerb(const std::string& name) const;
    const AttributeTerm* getAttribute(const std::string& key) const;
    const ClassTerm* getClass(const std::string& name) const;

    /**
     * @brief Verb used to show the claim from the object's perspective (USES > USED-BY), empty if unknown.
     */
    std::string getReverse(const std::string& verb) const;

    /**
     * @brief Known term = builtin, system or defined (not only used).
     */
    bool isKnownVerb(const std::string& name) const;
    bool isKnownAttribute(const std::string& key) const;
    bool isKnownClass(const std::string& name) const;

    const std::map<std::string,VerbTerm>& getVerbs() const { return verbs; }
    const std::map<std::string,AttributeTerm>& getAttributes() const { return attributes; }
    const std::map<std::string,ClassTerm>& getClasses() const { return classes; }

private:
    void addVerb(const std::string& name, const std::string& reverse, TermOrigin origin, const std::string& color="", const Note* definition=nullptr);
    void addAttribute(const std::string& key, const std::string& datatype, TermOrigin origin, bool multiple=false);
};

}
#endif // M8R_SEMANTIC_VOCABULARY_H
