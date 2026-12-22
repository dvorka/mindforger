/*
 term_look.h            MindForger thinking notebook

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
#ifndef M8RUI_TERM_LOOK_H
#define M8RUI_TERM_LOOK_H

#include <string>

#include <QtWidgets>

#include "../../lib/src/mind/semantics/semantics.h"

namespace m8r {

/**
 * @brief How terms and things look in the UI - one place for the look defined in the Ontology.
 *
 * Terms (verbs, attributes, classes) are shown by their label, icon and color w/ the description
 * as a tooltip; things by the icon of their class - see doc-sm/SM_DESIGN.md §17.
 */
class TermLook
{
public:
    static constexpr auto ICON_NOTEBOOK = "📓";
    static constexpr auto ICON_NOTE = "📝";

    /**
     * @brief Small square of the color (#rrggbb), null icon for no/invalid color.
     */
    static QIcon colorIcon(const std::string& color);
    /**
     * @brief Emojis offered as icons of terms.
     */
    static const QStringList& emojis();

    /**
     * @brief Display name of the term (icon + label), its name if the term is not known.
     */
    static QString displayName(const SemanticTerm* term, const std::string& name);
    /**
     * @brief Rich text tooltip: display name, name, description, example and what the kind of term adds.
     */
    static QString tooltip(const VerbTerm* verb, const std::string& name);
    static QString tooltip(const AttributeTerm* attribute, const std::string& name);
    static QString tooltip(const ClassTerm* clazz, const std::string& name);
    /**
     * @brief Tooltip of an attribute value: description of the enum value, empty if not described.
     */
    static QString valueTooltip(const AttributeTerm* attribute, const std::string& value);

    /**
     * @brief Thing (O/N or entity): icon of its class (or Notebook/Note icon) and its name (or ID).
     */
    static QString thing(Semantics& semantics, const std::string& id);

private:
    static QString tooltip(const SemanticTerm* term, const std::string& name, const QStringList& details);
};

}
#endif // M8RUI_TERM_LOOK_H
