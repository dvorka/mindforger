/*
 repository_configuration.cpp     M8r configuration management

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

#include "repository_configuration.h"

namespace m8r {

using namespace std;


RepositoryConfiguration::RepositoryConfiguration()
{
}

RepositoryConfiguration::~RepositoryConfiguration()
{
    clear();
}

void RepositoryConfiguration::clear()
{
    // organizers
    for(auto& o:organizers) {
        delete o;
    }
    organizers.clear();

    // notebook trees
    for(auto& t:notebookTrees) {
        delete t;
    }
    notebookTrees.clear();
}

void RepositoryConfiguration::addOrganizer(Organizer* organizer)
{
    this->organizers.push_back(organizer);
}

void RepositoryConfiguration::removeOrganizer(Organizer* organizer)
{
    this->organizers.erase(
        std::remove(
            this->organizers.begin(),
            this->organizers.end(),
            organizer
        ),
        this->organizers.end()
    );

    delete organizer;
}

void RepositoryConfiguration::sortOrganizers()
{
    std::sort(
        organizers.begin(),
        organizers.end(),
        [](Organizer* a, Organizer* b){ return a->modified > b->modified; }
    );
}

void RepositoryConfiguration::addNotebookTree(NotebookTree* notebookTree)
{
    this->notebookTrees.push_back(notebookTree);
}

void RepositoryConfiguration::removeNotebookTree(NotebookTree* notebookTree)
{
    this->notebookTrees.erase(
        std::remove(
            this->notebookTrees.begin(),
            this->notebookTrees.end(),
            notebookTree
        ),
        this->notebookTrees.end()
    );

    delete notebookTree;
}

void RepositoryConfiguration::touchNotebookTree(NotebookTree* notebookTree)
{
    this->notebookTrees.erase(
        std::remove(
            this->notebookTrees.begin(),
            this->notebookTrees.end(),
            notebookTree
        ),
        this->notebookTrees.end()
    );

    this->notebookTrees.insert(this->notebookTrees.begin(), notebookTree);
}

void RepositoryConfiguration::setHomeNotebookTree(NotebookTree* notebookTree)
{
    for(NotebookTree* t:this->notebookTrees) {
        t->setHome(t == notebookTree);
    }
}

NotebookTree* RepositoryConfiguration::getHomeNotebookTree() const
{
    for(NotebookTree* t:this->notebookTrees) {
        if(t->isHome()) {
            return t;
        }
    }
    return nullptr;
}

} // m8r namespace
