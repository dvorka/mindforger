/*
 semantics_shared.h     MindForger thinking notebook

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
#ifndef M8R_SEMANTICS_SHARED_H
#define M8R_SEMANTICS_SHARED_H

#include "semantics.h"

namespace m8r {

/*
 * Helpers shared by .cpp files which implement Semantics - not for others.
 */

/**
 * @brief Frames of O: its own, of its Ns and foreign ones.
 */
template<class F>
void eachFrame(Outline* o, F visit)
{
    visit(o->getSemantics(), SemanticTarget::of(o));
    for(Note* n:o->getNotes()) visit(n->getSemantics(), SemanticTarget::of(n));
    for(SemanticFrame& f:o->getForeignSemantics()) visit(f, SemanticTarget::of(o));
}

}
#endif // M8R_SEMANTICS_SHARED_H
