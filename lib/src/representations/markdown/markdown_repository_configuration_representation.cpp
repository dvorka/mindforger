/*
 markdown_configuration_representation.cpp     MindForger thinking notebook

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "markdown_repository_configuration_representation.h"

using namespace std;
using namespace m8r::filesystem;

namespace m8r {

constexpr const auto CONFIG_SECTION_ORGANIZERS = "Organizers";

// organizers
constexpr const auto CONFIG_SETTING_ORG_NAME = "Organizer name: ";
constexpr const auto CONFIG_SETTING_ORG_KEY = "* Key: ";
constexpr const auto CONFIG_SETTING_ORG_TYPE = "* Type: ";
constexpr const auto CONFIG_SETTING_ORG_TAG_UR = "* Upper right tag: ";
constexpr const auto CONFIG_SETTING_ORG_TAG_LR = "* Lower right tag: ";
constexpr const auto CONFIG_SETTING_ORG_TAG_LL = "* Lower left tag: ";
constexpr const auto CONFIG_SETTING_ORG_TAG_UL = "* Upper left tag: ";
constexpr const auto CONFIG_SETTING_ORG_FILTER_BY = "* Filter by: ";
constexpr const auto CONFIG_SETTING_ORG_SORT_BY = "* Sort by: ";
constexpr const auto CONFIG_SETTING_ORG_SCOPE = "* Outline scope: ";

constexpr const auto CONFIG_SECTION_NOTEBOOK_TREES = "Notebook Shelves";

// notebook trees
constexpr const auto CONFIG_SETTING_NBT_NAME = "Notebook shelf name: ";
constexpr const auto CONFIG_SETTING_NBT_KEY = "* Key: ";
constexpr const auto CONFIG_SETTING_NBT_HOME = "* Home: ";
constexpr const auto CONFIG_SETTING_NBT_HOME_YES = "yes";

// default name given to the legacy, single Notebooks Map migrated
// to the first Notebook Tree for backward compatibility
constexpr const auto LEGACY_NOTEBOOKS_MAP_NAME = "Notebooks Map";

using namespace std;

MarkdownRepositoryConfigurationRepresentation
    ::MarkdownRepositoryConfigurationRepresentation()
{
}

MarkdownRepositoryConfigurationRepresentation
    ::~MarkdownRepositoryConfigurationRepresentation()
{
}

/*
 * Parse Configuration represented as AST and delete AST. Aim to be
 * as ROBUST as possible ~ handle eventual user typos and incorrect
 * formatting.
 */
void MarkdownRepositoryConfigurationRepresentation::repositoryConfiguration(
    vector<MarkdownAstNodeSection*>* ast, Configuration& c
) {
    c.getRepositoryConfiguration().clear();

    if(ast) {
        size_t off = 0;
        if(ast->size()) {
            MarkdownAstNodeSection* astNode = ast->at(off);

            // skip configuration's preamble (if present)
            if(astNode->isPreambleSection()) {
                if(ast->size()>1) {
                    astNode = ast->at(++off);
                } else {
                    astNode = nullptr;
                }
            }

            // 1st section contains just description (post declared/trailing hashes
            // are ignored as they are not needed on save)
        }

        // parse remaining sections as configuration
        if(ast->size() > off+1) {
            off++;
            for(size_t i = off; i < ast->size(); i++) {
                vector<string*>* sectionBody;
                sectionBody = ast->at(i)->moveBody();
                repositoryConfigurationSection(ast->at(i)->getText(), sectionBody, c);

                for(string* l:*sectionBody) {
                    delete l;
                }
                delete sectionBody;
            }
        }

        // delete AST
        for(MarkdownAstNodeSection* node:*ast) {
            if(node!=nullptr) {
                delete node;
            }
        }
        delete ast;
    }
}

/*
 * Parse a section of the configuration.
 */
void MarkdownRepositoryConfigurationRepresentation::repositoryConfigurationSection(
    string* title,
    vector<string*>* body,
    Configuration& c
) {
    if(title && body && title->size() && body->size()) {
        if(!title->compare(CONFIG_SECTION_ORGANIZERS)) {
            MF_DEBUG("PARSING configuration section: Organizers" << endl);
            repositoryConfigurationSectionOrganizers(body, c);
        } else if(!title->compare(CONFIG_SECTION_NOTEBOOK_TREES)) {
            MF_DEBUG("PARSING configuration section: Notebook Shelves" << endl);
            repositoryConfigurationSectionNotebookTrees(body, c);
        }
    }
}

/**
 * @brief Parse organizer(s) from MD section.
 *
 * MD section syntax is designed so that it can be included either
 * in .mindforger.md or in another configuration file.
 *
 * @example
 * # Organizers
 * Organizer name: MY GLOBAL ORGANIZER
 * * Upper right tag: UR TAG
 * * Lower right tag: LR TAG
 * * Lower left tag: LL TAG
 * * Upper left tag: UL TAG
 * * Sort by: importance
 * * Filter by: outlines and notes
 * * Outline scope:
 * ...
 * Organizer name: MY O ORGANIZER
 * * Upper right tag: UR TAG
 * * Lower right tag: LR TAG
 * * Lower left tag: LL TAG
 * * Upper left tag: UL TAG
 * * Sort by: urgency
 * * Filter by: notes
 * * Outline scope: /home/dvorka/mf/memory/target-outline.md
 *
 * MD section is split using organizer name row(s).
 */
void MarkdownRepositoryConfigurationRepresentation
    ::repositoryConfigurationSectionOrganizers(
        vector<string*>* body, Configuration& c
) {
    set<string> keys{};
    if(body) {
        Organizer* o = nullptr;
        string name{};
        string key{};
        string tags{};
        for(string* line:*body) {
            if(line) {
                if(line && line->find(CONFIG_SETTING_ORG_NAME) != std::string::npos) {
                    // add PREVIOUS Organizer (if available) so that it's not rewritten
                    repositoryConfigurationSectionOrganizerAdd(o, keys, c);

                    name = line->substr(strlen(CONFIG_SETTING_ORG_NAME));

                    o = new EisenhowerMatrix(name);

                    key.clear();
                } else if(o && line->find(CONFIG_SETTING_ORG_TYPE) != std::string::npos) {
                    if(Organizer::TYPE_STR_KANBAN
                       == line->substr(strlen(CONFIG_SETTING_ORG_TYPE))
                    ) {
                        delete o;
                        o = new Kanban(name);
                    }
                    if(key.length()) {
                        o->setKey(key);
                    }
                } else if(o && line->find(CONFIG_SETTING_ORG_KEY) != std::string::npos) {
                    key = line->substr(strlen(CONFIG_SETTING_ORG_KEY));
                } else if(o && line->find(CONFIG_SETTING_ORG_TAG_UR) != std::string::npos) {
                    tags = line->substr(strlen(CONFIG_SETTING_ORG_TAG_UR));
                    o->tagsUrQuadrant = Tags::tagsFromString(tags);
                } else if(o && line->find(CONFIG_SETTING_ORG_TAG_LR) != std::string::npos) {
                    tags = line->substr(strlen(CONFIG_SETTING_ORG_TAG_LR));
                    o->tagsLrQuadrant = Tags::tagsFromString(tags);
                } else if(o && line->find(CONFIG_SETTING_ORG_TAG_LL) != std::string::npos) {
                    tags = line->substr(strlen(CONFIG_SETTING_ORG_TAG_LL));
                    o->tagsLlQuadrant = Tags::tagsFromString(tags);
                } else if(o && line->find(CONFIG_SETTING_ORG_TAG_UL) != std::string::npos) {
                    tags = line->substr(strlen(CONFIG_SETTING_ORG_TAG_UL));
                    o->tagsUlQuadrant = Tags::tagsFromString(tags);
                } else if(o && line->find(CONFIG_SETTING_ORG_SORT_BY) != std::string::npos) {
                    string sortBy{line->substr(strlen(CONFIG_SETTING_ORG_SORT_BY))};
                    if(sortBy.length() && Organizer::OrganizerType::EISENHOWER_MATRIX == o->getOrganizerType()) {
                        EisenhowerMatrix* em = dynamic_cast<EisenhowerMatrix*>(o);
                        if(EisenhowerMatrix::CONFIG_VALUE_SORT_BY_I == sortBy) {
                            em->sortBy = EisenhowerMatrix::SortBy::IMPORTANCE;
                        } else if(EisenhowerMatrix::CONFIG_VALUE_SORT_BY_U == sortBy) {
                            em->sortBy = EisenhowerMatrix::SortBy::URGENCY;
                        } else {
                            em->sortBy = EisenhowerMatrix::SortBy::IMPORTANCE;
                        }
                    }
                } else if(o && line->find(CONFIG_SETTING_ORG_FILTER_BY) != std::string::npos) {
                    string filterBy{line->substr(strlen(CONFIG_SETTING_ORG_FILTER_BY))};
                    if(Organizer::CONFIG_VALUE_FILTER_BY_O == filterBy) {
                        o->filterBy = Organizer::FilterBy::OUTLINES;
                    } else if(Organizer::CONFIG_VALUE_FILTER_BY_N == filterBy) {
                        o->filterBy = Organizer::FilterBy::NOTES;
                    } else if(Organizer::CONFIG_VALUE_FILTER_BY_O_N == filterBy) {
                        o->filterBy = Organizer::FilterBy::OUTLINES_NOTES;
                    } else {
                        o->filterBy = Organizer::FilterBy::OUTLINES_NOTES;
                    }
                } else if(o && line->find(CONFIG_SETTING_ORG_SCOPE) != std::string::npos) {
                    // validity of O ID will be checked (and fixed) on organizer load
                    o->scopeOutlineId = line->substr(strlen(CONFIG_SETTING_ORG_SCOPE));
                }
            }
        }

        // add (valid) organizer
        o = repositoryConfigurationSectionOrganizerAdd(o, keys, c);
    }
}

Organizer* MarkdownRepositoryConfigurationRepresentation
    ::repositoryConfigurationSectionOrganizerAdd(
        Organizer* o,
        set<string>& keys,
        Configuration& c
) {
    if(o) {
        // validate organizer integrity
        if(o->getKey().empty()) {
            o->setKey(
                Organizer::createOrganizerKey(
                    keys,
                    c.getMemoryPath(),
                    Thing::getNextKey(),
                    FILE_PATH_SEPARATOR
                )
            );
        }
        set<string>::iterator it = keys.find(o->getKey());
        if(it != keys.end()) {
            cerr << "Error: skipping '" << o->getName()
                 << "' organizer as another organizer "
                 << "with key '" << o->getKey() << "' is already defined" << endl;
            delete o;
            return nullptr;
        } // else OK - key not defined yet

        // persist
        if(o && c.hasRepositoryConfiguration()) {
            c.getRepositoryConfiguration().addOrganizer(o);
            keys.insert(o->getKey());
        }
    }

    return o;
}

/**
 * @brief Parse notebook tree(s) from MD section.
 *
 * @example
 * # Notebook Shelves
 * Notebook shelf name: My Work Shelf
 * * Key: mind/notebook-tree-1700000000.md
 * * Home: yes
 * ...
 * Notebook shelf name: My Personal Shelf
 * * Key: mind/notebook-tree-1700000001.md
 *
 * MD section is split using notebook shelf name row(s).
 */
void MarkdownRepositoryConfigurationRepresentation
    ::repositoryConfigurationSectionNotebookTrees(
        vector<string*>* body, Configuration& c
) {
    set<string> keys{};
    if(body) {
        NotebookTree* t = nullptr;
        string name{};
        for(string* line:*body) {
            if(line) {
                if(line->find(CONFIG_SETTING_NBT_NAME) != std::string::npos) {
                    // add PREVIOUS NotebookTree (if available) so that it's not rewritten
                    repositoryConfigurationSectionNotebookTreeAdd(t, keys, c);

                    name = line->substr(strlen(CONFIG_SETTING_NBT_NAME));
                    t = new NotebookTree(name, "");
                } else if(t && line->find(CONFIG_SETTING_NBT_KEY) != std::string::npos) {
                    t->setKey(
                        NotebookTree::resolveNotebookTreeKey(
                            line->substr(strlen(CONFIG_SETTING_NBT_KEY)),
                            c.getActiveRepository()->getDir(),
                            FILE_PATH_SEPARATOR
                        )
                    );
                } else if(t && line->find(CONFIG_SETTING_NBT_HOME) != std::string::npos)
                {
                    t->setHome(
                        line->find(
                            CONFIG_SETTING_NBT_HOME_YES,
                            strlen(CONFIG_SETTING_NBT_HOME))
                        != std::string::npos);
                }
            }
        }

        // add (valid) notebook tree
        t = repositoryConfigurationSectionNotebookTreeAdd(t, keys, c);
    }
}

NotebookTree* MarkdownRepositoryConfigurationRepresentation
    ::repositoryConfigurationSectionNotebookTreeAdd(
        NotebookTree* t,
        set<string>& keys,
        Configuration& c
) {
    if(t) {
        // validate notebook tree integrity
        if(t->getKey().empty()) {
            t->setKey(
                NotebookTree::createNotebookTreeKey(
                    keys,
                    c.getMindPath(),
                    FILE_PATH_SEPARATOR
                )
            );
        }
        set<string>::iterator it = keys.find(t->getKey());
        if(it != keys.end()) {
            cerr << "Error: skipping '" << t->getName()
                 << "' notebook tree as another notebook tree "
                 << "with key '" << t->getKey() << "' is already defined" << endl;
            delete t;
            return nullptr;
        } // else OK - key not defined yet

        // persist
        if(t && c.hasRepositoryConfiguration()) {
            c.getRepositoryConfiguration().addNotebookTree(t);
            keys.insert(t->getKey());
            // home shelf is unique - the last one marked as home wins
            if(t->isHome()) {
                c.getRepositoryConfiguration().setHomeNotebookTree(t);
            }
        }
    }

    return t;
}

string* MarkdownRepositoryConfigurationRepresentation::to(Configuration& c)
{
    string* md = new string{};
    to(&c, *md);
    return md;
}

string& MarkdownRepositoryConfigurationRepresentation::to(Configuration* c, string& md)
{
    stringstream s{};
    string os{};
    string ts{};
    string timeScopeAsString{}, tagsScopeAsString{}, mindStateAsString{"sleep"};
    if(c) {
        // organizers
        stringstream oss{};
        if(c->hasRepositoryConfiguration() && c->getRepositoryConfiguration().getOrganizers().size()) {
            for(Organizer* o:c->getRepositoryConfiguration().getOrganizers()) {
                oss
                << CONFIG_SETTING_ORG_NAME << o->getName() << endl
                << CONFIG_SETTING_ORG_KEY << o->getKey() << endl
                << CONFIG_SETTING_ORG_TYPE << o->getOrganizerTypeAsStr() << endl
                << CONFIG_SETTING_ORG_TAG_UR << Tags::tagsToString(o->getUpperRightTags()) << endl
                << CONFIG_SETTING_ORG_TAG_LR << Tags::tagsToString(o->getLowerRightTags()) << endl
                << CONFIG_SETTING_ORG_TAG_LL << Tags::tagsToString(o->getLowerLeftTags()) << endl
                << CONFIG_SETTING_ORG_TAG_UL << Tags::tagsToString(o->getUpperLeftTags()) << endl;
                if(Organizer::OrganizerType::EISENHOWER_MATRIX == o->getOrganizerType()) {
                    oss
                    << CONFIG_SETTING_ORG_SORT_BY
                    << dynamic_cast<EisenhowerMatrix*>(o)->getSortByAsStr()
                    << endl;
                }
                oss
                << CONFIG_SETTING_ORG_FILTER_BY << o->getFilterByAsStr() << endl
                << CONFIG_SETTING_ORG_SCOPE << o->getOutlineScope() << endl
                << endl;
            }
        } else {
            oss << endl;
        }
        os=oss.str();

        // notebook trees
        stringstream tss{};
        if(c->hasRepositoryConfiguration() && c->getRepositoryConfiguration().getNotebookTrees().size()) {
            for(NotebookTree* t:c->getRepositoryConfiguration().getNotebookTrees()) {
                tss
                << CONFIG_SETTING_NBT_NAME << t->getName() << endl
                << CONFIG_SETTING_NBT_KEY
                << NotebookTree::notebookTreeKeyToRelativePath(
                       t->getKey(),
                       c->getActiveRepository()->getDir(),
                       FILE_PATH_SEPARATOR)
                << endl;
                if(t->isHome()) {
                    tss << CONFIG_SETTING_NBT_HOME << CONFIG_SETTING_NBT_HOME_YES
                        << endl;
                }
                tss << endl;
            }
        } else {
            tss << endl;
        }
        ts=tss.str();
    }

    // IMPROVE build more in compile time and less in runtime
    s <<
         "# MindForger Repository Configuration" << endl <<
         endl <<
         "This is MindForger **repository** configuration file (Markdown hosted DSL)." << endl <<
         "See documentation for configuration options details." << endl <<
         endl <<

         "# " << CONFIG_SECTION_ORGANIZERS << endl <<
         os <<

         "# " << CONFIG_SECTION_NOTEBOOK_TREES << endl <<
         ts

         ;

    s << endl;

    md.assign(s.str());

    return md;
}

bool MarkdownRepositoryConfigurationRepresentation::load(Configuration& c)
{
    MF_DEBUG(
        "Loading repository configuration from: '"
        << c.getRepositoryConfigFilePath() << "'"
        << endl);
    string file{c.getRepositoryConfigFilePath().c_str()};
    if(isFile(file.c_str())) {
        MarkdownDocument md{&file};
        md.from();
        vector<MarkdownAstNodeSection*>* ast = md.moveAst();
        repositoryConfiguration(ast, c);
        MF_DEBUG(
            "  Loaded " << c.getRepositoryConfiguration().getOrganizers().size()
            << " Organizer(s)"
            << endl);
        // validation: add built-in Eisenhower if it is missing
        bool isOotbEm = false;
        for(auto o:c.getRepositoryConfiguration().getOrganizers()) {
            MF_DEBUG(
                "    " << o->getName() <<
                " (" << o->getOrganizerTypeAsStr() << ")" << endl
            );
            if(EisenhowerMatrix::isEisenhowMatrixOrganizer(o)) {
                isOotbEm = true;
            }
        }
        if(!isOotbEm) {
            MF_DEBUG(
                "Organizers: ADDING missing "
                << Organizer::TYPE_STR_EISENHOWER_MATRIX << endl);
            c.getRepositoryConfiguration().addOrganizer(
                EisenhowerMatrix::createEisenhowerMatrixOrganizer());
            this->save(c);
        }

        // backward compatibility: migrate legacy, single Notebooks Map
        // (mind/outlines-map.md) to be the first registered Notebook Tree
        if(c.getRepositoryConfiguration().getNotebookTrees().empty()
           && isFile(c.getOutlinesMapPath().c_str())
        ) {
            MF_DEBUG(
                "Notebook Trees: MIGRATING legacy Notebooks Map from "
                << c.getOutlinesMapPath() << endl);
            c.getRepositoryConfiguration().addNotebookTree(
                new NotebookTree(LEGACY_NOTEBOOKS_MAP_NAME, c.getOutlinesMapPath()));
            this->save(c);
        }

        return true;
    } else {
        return false;
    }
}

void MarkdownRepositoryConfigurationRepresentation::save(
    const File* file, Configuration* c
) {
    string md{};
    to(c,md);

    if(c) {
        MF_DEBUG(
            "Saving repository configuration to file "
            << c->getRepositoryConfigFilePath() << endl);
        std::ofstream out(c->getRepositoryConfigFilePath());
        out << md;
        out.close();
    } else {
        MF_DEBUG(
            "Saving repository configuration to File " << file->getName() << endl);
        std::ofstream out(file->getName());
        out << md;
        out.close();
    }
}

} // m8r namespace
