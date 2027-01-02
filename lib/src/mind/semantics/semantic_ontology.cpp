/*
 semantic_ontology.cpp     MindForger thinking notebook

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
#include "semantics.h"

#include <algorithm>

#include "cave_id.h"
#include "semantic_rules.h"
#include "semantics_shared.h"
#include "../../gear/datetime_utils.h"
#include "../../persistence/filesystem_persistence.h"
#include "../../representations/cave/cave_outline_representation.h"
#include "../../representations/cave/cave_writer.h"

namespace m8r {

using namespace std;

/*
 * Ontology Notebook: exactly one O w/ the mindforger-ontology tag - definitions of
 * terms are found, added, checked and repaired there.
 */

namespace {

// order of the sections in the Ontology O
const vector<const char*> SECTIONS{
    Semantics::SECTION_RELATIONSHIP_TYPES,
    Semantics::SECTION_CLASSES,
    Semantics::SECTION_ATTRIBUTES,
    Semantics::SECTION_TAXONOMIES};

// classes of taxonomy Thought and their descriptions (tooltips, Wingman)
const vector<pair<const char*,const char*>> THOUGHTS{
    {"Goal", "What you want to achieve."},
    {"Action", "A step which is, was or could be taken."},
    {"Task", "A piece of work to be done."},
    {"Question", "Something you want to find out."},
    {"Idea", "A thought worth exploring, it is not proven yet."},
    {"Option", "One of the choices of a decision."},
    {"Solution", "An answer to a problem or question."},
    {"Fact", "Something known to be true."},
    {"Experience", "Something you went through."},
    {"Lesson", "What you have learned from an experience."},
    {"Conclusion", "A judgment made from facts or arguments."},
    {"Result", "The outcome of an action or task."},
    {"Strength", "SWOT: an internal advantage."},
    {"Weakness", "SWOT: an internal disadvantage."},
    {"Opportunity", "SWOT: an external chance to be used."},
    {"Threat", "SWOT: an external risk."}};

struct NerClass
{
    const char* name;
    const char* description;
    const char* prompt;
};

const vector<NerClass> NER_CLASSES{
    {"person", "A human being.",
     "Names of real people: full names, first names, surnames and nicknames. Not "
     "characters of books and films, companies, teams or job titles."},
    {"organization", "A group of people with a name and a purpose.",
     "Names of companies, schools, authorities, clubs, teams and other institutions. "
     "Not their products, brands of things, places or people."},
    {"country", "A sovereign state.",
     "Names of countries, also abbreviations such as USA. Not cities, regions, "
     "continents, languages or nationalities."},
    {"city", "A city, town or village.",
     "Names of cities, towns and villages. Not countries, regions, streets, city "
     "districts or buildings."}};

const char* sectionOf(TermKind kind)
{
    switch(kind) {
    case TermKind::VERB: return Semantics::SECTION_RELATIONSHIP_TYPES;
    case TermKind::CLASS: return Semantics::SECTION_CLASSES;
    default: return Semantics::SECTION_ATTRIBUTES;
    }
}

/**
 * @brief Offset of the top level N, number of Ns if there is no such N.
 */
size_t findSection(const Outline* o, const string& section)
{
    const vector<Note*>& notes = o->getNotes();
    return static_cast<size_t>(
        find_if(
            notes.begin(), notes.end(),
            [&section](const Note* n) {
                return n->getDepth() == 0 && n->getName() == section;
            })
        - notes.begin());
}

} // anonymous namespace

Note* Semantics::newNote(Outline* o, const string& name, u_int16_t depth) const
{
    Note* n = new Note{o};
    n->setName(name);
    n->setDepth(depth);
    n->completeProperties(datetimeNow());
    return n;
}

vector<Outline*> Semantics::getOntologies() const
{
    vector<Outline*> result{};
    copy_if(
        outlines.begin(), outlines.end(), back_inserter(result),
        [](const Outline* o) { return o->isOntology(); });
    return result;
}

OntologyState Semantics::getOntologyState() const
{
    if(memoryPath.empty()) return OntologyState::UNAVAILABLE;
    size_t count = getOntologies().size();
    if(count) return count == 1 ? OntologyState::READY : OntologyState::AMBIGUOUS;
    return deletedOntology.empty() ? OntologyState::MISSING : OntologyState::DELETED;
}

Outline* Semantics::getOntology() const
{
    return getOntologyState() == OntologyState::READY ? getOntologies().front()
                                                      : nullptr;
}

map<Outline*,size_t> Semantics::getOntologyCandidates() const
{
    map<Outline*,size_t> candidates{};
    for(Outline* o:getOntologies()) candidates[o] = 0;
    forEachFrame([&candidates](const SemanticFrame& f, const SemanticTarget& owner) {
        if(f.isDefinition()) candidates[owner.outline]++;
    });
    return candidates;
}

Outline* Semantics::createOntology()
{
    refresh();
    string fileName{ONTOLOGY_FILE_NAME};
    Outline* o = new Outline{};
    o->setKey(
        FilesystemPersistence::getUniqueDirOrFileName(
            memoryPath, &fileName, filesystem::File::EXTENSION_MD_MD));
    o->setName(ONTOLOGY_NAME);
    o->completeProperties(datetimeNow());
    o->addDescriptionLine(
        new string{"Definitions of relationship types, classes and attributes used by "
                   "the MindForger semantic memory. Describe a term in the text of its "
                   "Note, set its label, color, icon, reverse relationship type, "
                   "datatype, ... in the Attributes tab."});
    o->addTag(ontology.findOrCreateTag(Tag::KeyMindForgerOntology()));
    for(const char* section:SECTIONS) ensureSection(o, section);
    addThoughts(o);
    return o;
}

void Semantics::forEachFrame(
    const function<void(const SemanticFrame&, const SemanticTarget&)>& visit) const
{
    vector<Outline*> ordered{outlines};
    stable_partition(ordered.begin(), ordered.end(), [](const Outline* o) {
        return o->isOntology();
    });
    for(Outline* o:ordered) {
        eachFrame(o, [&](const SemanticFrame& f, const SemanticTarget& owner) {
            visit(owner.isNote() ? frameOf(owner) : f, owner);
        });
    }
}

string Semantics::findExample(const TermId& term) const
{
    for(const SemanticFact& f:facts) {
        bool uses = term.kind == TermKind::ATTRIBUTE
            ? f.key == term.name
            : f.key.empty() && (term.kind == TermKind::VERB
                ? f.verb == term.name
                : f.verb == CAVE_VERB_IS && CaveId::className(f.value) == term.name);
        if(uses) {
            return CaveWriter::toLine(f.subject, f.key.empty()
                ? CaveClaim::relationship(f.verb, f.value)
                : CaveClaim::attribute(f.key, f.value));
        }
    }
    return string{};
}

string Semantics::findSimilar(const TermId& term) const
{
    // one typo in a short name, two in a longer one
    size_t best = term.name.size() < 6 ? 2 : 3;
    string similar{};
    auto search = [&](const auto& terms) {
        for(const auto& t:terms) {
            if(t.second.origin == TermOrigin::BUILTIN
               || t.second.origin == TermOrigin::DEFINED)
            {
                size_t distance = editDistance(term.name, t.first);
                if(distance < best) {
                    best = distance;
                    similar = t.first;
                }
            }
        }
    };
    if(term.kind == TermKind::VERB) search(vocabulary.getVerbs());
    else if(term.kind == TermKind::ATTRIBUTE) search(vocabulary.getAttributes());
    else search(vocabulary.getClasses());
    if(similar.empty() && term.kind == TermKind::CLASS) {
        // / makes no hierarchy: the place of a class is given by EXTENDS or by a
        // taxonomy
        const size_t slash = term.name.rfind('/');
        if(slash != string::npos) similar = term.name.substr(slash+1);
    }
    return similar;
}

vector<OntologyFinding> Semantics::checkOntology()
{
    using Problem = OntologyFinding::Problem;
    vector<OntologyFinding> findings{};
    const Outline* o = getOntology();
    if(!o) {
        return findings;
    }
    refreshFacts(FactsLevel::CUSTOM);

    for(const char* section:SECTIONS) {
        if(findSection(o, section) == o->getNotes().size()) {
            findings.push_back(
                {Problem::NO_SECTION, {TermKind::CLASS, section}, "", "", {}});
        }
    }
    auto addUndefined = [&](TermKind kind, const auto& terms) {
        for(const auto& t:terms) {
            if(t.second.origin == TermOrigin::USED
               && !SemanticVocabulary::isSystemName(t.first))
            {
                TermId id{kind, t.first};
                findings.push_back(
                    {Problem::UNDEFINED, id, findExample(id), findSimilar(id), {}});
            }
        }
    };
    addUndefined(TermKind::VERB, vocabulary.getVerbs());
    addUndefined(TermKind::CLASS, vocabulary.getClasses());
    addUndefined(TermKind::ATTRIBUTE, vocabulary.getAttributes());

    set<TermId> defined{};
    forEachFrame([&](const SemanticFrame& f, const SemanticTarget& owner) {
        for(const TermId& id:SemanticVocabulary::definedTerms(f)) {
            const SemanticTerm* term = vocabulary.getTerm(id);
            Note* used = term ? const_cast<Note*>(term->definition) : nullptr;
            // class: its definition in a taxonomy is used, it might not be the first
            const bool ignored =
                id.kind == TermKind::CLASS && used && used != owner.note;
            if(id.name.empty()) {
                findings.push_back({Problem::INCOMPLETE, id, "", "", owner});
            } else if(ignored || !defined.insert(id).second) {
                findings.push_back(
                    {Problem::DUPLICATE_TERM, id, "", "", owner,
                     SemanticTarget::of(used)});
            } else if(owner.outline != o) {
                findings.push_back({Problem::ELSEWHERE, id, "", "", owner});
            }
        }
        if(f.isInstanceOf(CAVE_CLASS_TAXONOMY)
           && !(owner.isNote() && owner.outline == o))
        {
            const TermId id{TermKind::CLASS, CaveId::slug(owner.getName())};
            findings.push_back({Problem::IGNORED_TAXONOMY, id, "", "", owner});
        }
    });
    return findings;
}

Outline* Semantics::repairOntology(const vector<OntologyFinding>& findings)
{
    Outline* o = getOntology();
    if(!o) {
        return nullptr;
    }
    refreshFacts(FactsLevel::CUSTOM);
    bool changed{false};
    for(const OntologyFinding& f:findings) {
        if(f.isRepairable()) {
            if(f.problem == OntologyFinding::Problem::NO_SECTION) {
                ensureSection(o, f.term.name);
            } else {
                defineTerm(o, f.term, toDefinition(f.term));
            }
            changed = true;
        }
    }
    invalidate();
    return changed ? o : nullptr;
}

vector<CaveClaim> Semantics::toDefinition(const TermId& term) const
{
    vector<CaveClaim> claims = vocabulary.toDefinition(term);
    string example = findExample(term);
    if(!example.empty()) {
        claims.push_back(
            CaveClaim::attribute(SemanticVocabulary::KEY_EXAMPLE, example));
    }
    return claims;
}

Note* Semantics::define(const TermId& term)
{
    refreshFacts(FactsLevel::CUSTOM);
    const SemanticTerm* known = vocabulary.getTerm(term);
    if(!canDefine() || !known || known->origin == TermOrigin::DEFINED
       || known->origin == TermOrigin::SYSTEM)
    {
        return nullptr;
    }
    Outline* o = getOntology();
    Note* n = defineTerm(o ? o : createOntology(), term, toDefinition(term));
    invalidate();
    return n;
}

Note* Semantics::defineTaxonomy(const string& name)
{
    refresh();
    const string clazz = CaveId::slug(name);
    const ClassTerm* known = vocabulary.getClass(clazz);
    // slug of a name w/o letters and digits is the same as the one of no name
    if(!canDefine() || clazz == CaveId::slug("") || (known && known->definition)) {
        return nullptr;
    }
    Outline* o = getOntology();
    if(!o) o = createOntology();
    Note* n = defineTaxonomyRoot(o, name);
    invalidate();
    return n;
}

Note* Semantics::defineTaxonomyRoot(Outline* o, const string& name) const
{
    const Note* section = o->getNotes()[ensureSection(o, SECTION_TAXONOMIES)];
    Note* n = defineTerm(o, TermId{TermKind::CLASS, name}, {}, section);
    if(!n->getSemantics().isInstanceOf(CAVE_CLASS_TAXONOMY)) {
        n->getSemantics().claims.push_back(
            CaveClaim::relationship(CAVE_VERB_IS, CAVE_CLASS_TAXONOMY));
    }
    return n;
}

Note* Semantics::defineThoughts()
{
    refresh();
    Outline* o = getOntology();
    if(!o || !canDefine()) {
        return nullptr;
    }
    const size_t notes = o->getNotes().size();
    Note* root = addThoughts(o);
    invalidate();
    return o->getNotes().size() > notes ? root : nullptr;
}

Note* Semantics::addThoughts(Outline* o) const
{
    const ClassTerm* thought = vocabulary.getClass(CaveId::slug(TAXONOMY_THOUGHT));
    Note* root{nullptr};
    if(thought && thought->definition) {
        root = const_cast<Note*>(thought->definition);
        if(!thought->taxonomy || root->getOutline() != o) {
            return nullptr;
        }
    } else {
        root = defineTaxonomyRoot(o, TAXONOMY_THOUGHT);
        root->addDescriptionLine(new string{
            "What kind of thought a Notebook or Note is: a goal, idea, question, ..."});
    }
    for(const auto& t:THOUGHTS) {
        const ClassTerm* known = vocabulary.getClass(CaveId::slug(t.first));
        if(!known || !known->definition) {
            Note* n = defineTerm(o, TermId{TermKind::CLASS, t.first}, {}, root);
            n->addDescriptionLine(new string{t.second});
            // the default is written, so that the user can see and change it
            if(SemanticVocabulary::isPerNotebookByDefault(CaveId::slug(t.first))) {
                n->getSemantics().claims.push_back(
                    CaveClaim::attribute(
                        SemanticVocabulary::KEY_NER_SCOPE,
                        SemanticVocabulary::NER_SCOPE_NOTEBOOK));
            }
        }
    }
    return root;
}

size_t Semantics::ensureSection(Outline* o, const string& section) const
{
    size_t offset = findSection(o, section);
    if(offset == o->getNotes().size()) {
        Note* n = newNote(o, section, 0);
        if(section == SECTION_TAXONOMIES) {
            n->addDescriptionLine(
                new string{"Trees of classes. The root (e.g. Road cycling) is a child "
                           "Note w/ relationship IS mf/taxonomy, its child Notes are "
                           "classes. Add it by menu View/Ontology, tab Ontology, "
                           "button New Taxonomy - see also tab Help there."});
        }
        o->addNote(n, static_cast<int>(offset));
    }
    return offset;
}

Note* Semantics::defineTerm(
    Outline* o,
    const TermId& term,
    const vector<CaveClaim>& claims,
    const Note* parent) const
{
    const vector<Note*>& notes = o->getNotes();
    // O which has just been created is not indexed yet: its taxonomy Thought might have
    // the class already
    if(term.kind == TermKind::CLASS && !getOntology()) {
        for(size_t i=findSection(o, SECTION_TAXONOMIES); i<notes.size(); i++) {
            if(notes[i]->getDepth() == 0
               || CaveId::slug(notes[i]->getName()) != CaveId::slug(term.name))
            {
                continue;
            }
            vector<CaveClaim>& known = notes[i]->getSemantics().claims;
            for(const CaveClaim& c:claims) {
                if((c.isAttribute() && c.key != SemanticVocabulary::KEY_CLASS)
                   || c.verb == VERB_EXTENDS)
                {
                    known.push_back(c);
                }
            }
            return notes[i];
        }
    }
    // insert at the end of the parent (section) subtree
    size_t pos = parent
        ? static_cast<size_t>(find(notes.begin(), notes.end(), parent) - notes.begin())
        : ensureSection(o, sectionOf(term.kind));
    const u_int16_t parentDepth = notes[pos]->getDepth();
    pos++;
    while(pos < notes.size() && notes[pos]->getDepth() > parentDepth) pos++;

    // the text documents the term: hint for the author (invisible in the view) - see
    // SemanticRules::termDocumentation()
    string look = term.kind == TermKind::VERB
        ? "label, color, icon, reverse, reverse-label, subject-class, object-class, "
          "transitive or symmetric"
        : term.kind == TermKind::ATTRIBUTE
        ? "label, color, icon, datatype, values, unit or multiple - describe enum "
          "values as '- value: description' lines"
        : "label, color, icon, extends, keywords, ner-prompt (what NER should look "
          "for) or ner-scope - and EXPECTS in Relationships (the template of its "
          "instances)";
    Note* n = newNote(o, term.name, parentDepth + 1);
    n->addDescriptionLine(new string{
        "<!-- Describe what " + term.name
        + " means in a sentence or two: the first paragraph is shown as the tooltip "
          "and helps Wingman. Set "
        + look + " in the Attributes tab. -->"});
    // the position in a taxonomy says that it is a class, its name and its parent
    for(const CaveClaim& c:claims) {
        if(!parent || (c.isAttribute() && c.key != SemanticVocabulary::KEY_CLASS)) {
            n->getSemantics().claims.push_back(c);
        }
    }
    o->addNote(n, static_cast<int>(pos));
    return n;
}

vector<SemanticTermUse> Semantics::getUsedDefinitions(Note* note)
{
    vector<SemanticTermUse> used{};
    if(!note || !note->getOutline() || !note->getOutline()->isOntology()) {
        return used;
    }
    refresh();

    vector<Note*> deleted{note};
    note->getOutline()->getAllNoteChildren(note, &deleted);
    set<string> deletedIds{};
    vector<TermId> terms{};
    for(Note* n:deleted) {
        deletedIds.insert(getId(SemanticTarget::of(n)));
        const SemanticFrame& frame = frameOf(SemanticTarget::of(n));
        for(const TermId& id:SemanticVocabulary::definedTerms(frame)) {
            // duplicate definition is not the one which is in effect
            const SemanticTerm* term = vocabulary.getTerm(id);
            if(term && term->definition == n) terms.push_back(id);
        }
    }
    if(terms.empty()) {
        return used;
    }

    getFacts();
    for(const TermId& term:terms) {
        set<string> users{};
        for(const SemanticFact& f:facts) {
            if(!isUse(f, term)) continue;
            // class and its definition N are the same user
            const ClassTerm* c =
                CaveId::isClassId(f.subject) ? vocabulary.getClass(f.subject) : nullptr;
            auto definition = c ? ids.find(c->definition) : ids.end();
            const string& user =
                definition == ids.end() ? f.subject : definition->second;
            if(!deletedIds.count(user)) users.insert(user);
        }
        if(!users.empty()) used.push_back({term, users.size()});
    }
    return used;
}

Note* Semantics::definitionOf(const string& clazz) const
{
    const ClassTerm* c = vocabulary.getClass(clazz);
    return c ? const_cast<Note*>(c->definition) : nullptr;
}

Note* Semantics::ensureClassDefinition(const string& clazz)
{
    refresh();
    // existing definition of the class (anywhere) or a new one in the Ontology
    if(Note* definition = definitionOf(clazz)) {
        return definition->getOutline()->isReadOnly() ? nullptr : definition;
    }
    if(!canDefine()) {
        return nullptr;
    }
    Outline* o = getOntology();
    const TermId term{TermKind::CLASS, clazz};
    return defineTerm(o ? o : createOntology(), term, vocabulary.toDefinition(term));
}

bool Semantics::canSetNer(const string& clazz)
{
    refresh();
    const Note* definition = definitionOf(clazz);
    return definition ? !definition->getOutline()->isReadOnly() : canDefine();
}

Outline* Semantics::setNerPrompt(const string& clazz, const string& prompt)
{
    refresh();
    const ClassTerm* c = vocabulary.getClass(clazz);
    return clazz.empty() || prompt == (c ? c->nerPrompt : string{})
        ? nullptr
        : setDefinitionAttribute(clazz, SemanticVocabulary::KEY_NER_PROMPT, prompt);
}

Outline* Semantics::setPerNotebook(const string& clazz, bool perNotebook)
{
    refresh();
    return clazz.empty() || perNotebook == vocabulary.isPerNotebook(clazz)
        ? nullptr
        : setDefinitionAttribute(
              clazz, SemanticVocabulary::KEY_NER_SCOPE,
              perNotebook ? SemanticVocabulary::NER_SCOPE_NOTEBOOK
                          : SemanticVocabulary::NER_SCOPE_WORKSPACE);
}

Outline* Semantics::setDefinitionAttribute(
    const string& clazz, const string& key, const string& value)
{
    Note* definition = ensureClassDefinition(clazz);
    if(!definition) {
        return nullptr;
    }
    vector<CaveClaim>& claims = definition->getSemantics().claims;
    // qualifiers and comments of the user stay
    auto claim = find_if(claims.begin(), claims.end(), [&key](const CaveClaim& c) {
        return c.key == key && !c.negated;
    });
    if(value.empty()) {
        if(claim != claims.end()) claims.erase(claim);
    } else if(claim != claims.end()) {
        claim->value = value;
    } else {
        claims.push_back(CaveClaim::attribute(key, value));
    }
    invalidate();
    return definition->getOutline();
}

vector<string> Semantics::commonNerClasses()
{
    vector<string> names{};
    for(const NerClass& c:NER_CLASSES) names.push_back(c.name);
    return names;
}

set<Outline*> Semantics::defineCommonNerClasses()
{
    refresh();
    set<Outline*> changed{};
    // index is not refreshed meanwhile: a new Ontology is not in the memory yet
    Outline* created{nullptr};
    for(const NerClass& c:NER_CLASSES) {
        const ClassTerm* known = vocabulary.getClass(c.name);
        Note* definition = definitionOf(c.name);
        if(definition
               ? !known->nerPrompt.empty() || definition->getOutline()->isReadOnly()
               : !canDefine())
        {
            continue;
        }
        if(!definition) {
            Outline* o = getOntology();
            if(!o) o = created = created ? created : createOntology();
            const TermId term{TermKind::CLASS, c.name};
            definition = defineTerm(o, term, vocabulary.toDefinition(term));
            definition->addDescriptionLine(new string{c.description});
        }
        definition->getSemantics().claims.push_back(
            CaveClaim::attribute(SemanticVocabulary::KEY_NER_PROMPT, c.prompt));
        changed.insert(definition->getOutline());
    }
    invalidate();
    return changed;
}

}
