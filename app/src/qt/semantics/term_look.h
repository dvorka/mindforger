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
 * @brief How terms and things look in the UI - one place for the look defined in the
 * Ontology.
 *
 * Terms (verbs, attributes, classes) are shown by their label, icon and color w/ the
 * description as a tooltip; things by the icon of their kind (Notebook, Note, class,
 * ...), the icon of their class, name and ID - see
 * skunkworks/semantic-memory/SM_DESIGN.md §17 and §19.
 * Icons are never the only explanation: the legend and tooltips say in words what they
 * mean.
 */
class TermLook
{
public:
    // O/N which does not exist (anymore)
    static constexpr auto COLOR_MISSING = "#c62828";
    static constexpr auto ICON_TAXONOMY = "🌳";

    /**
     * @brief Make sure that Qt shows the (escaped) text as a rich one: it guesses by
     * tags, and text w/o any is shown w/ entities (Q&amp;A).
     */
    static QString richText(const QString& html) { return "<span>" + html + "</span>"; }
    /**
     * @brief Small square of the color (#rrggbb), null icon for no/invalid color.
     */
    static QIcon colorIcon(const std::string& color);
    /**
     * @brief Emojis offered as icons of terms.
     */
    static const QStringList& emojis();

    /**
     * @brief Display name of the term (icon + label), its name if the term is not
     * known.
     */
    static QString displayName(const SemanticTerm* term, const std::string& name);
    /**
     * @brief Rich text tooltip: display name, name, description, example and what the
     * kind of term adds.
     */
    static QString tooltip(const VerbTerm* verb, const std::string& name);
    static QString tooltip(const AttributeTerm* attribute, const std::string& name);
    static QString tooltip(const ClassTerm* clazz, const std::string& name);
    /**
     * @brief Tooltip of an attribute value: description of the enum value, empty if not
     * described.
     */
    static QString valueTooltip(
        const AttributeTerm* attribute, const std::string& value);

    static QString kindName(TermKind kind);
    /**
     * @brief Icon of the kind of term - explained by termLegendDetails(), filter
     * buttons and tooltips.
     */
    static QString kindIcon(TermKind kind);
    /**
     * @brief Icon of the class - the root of a taxonomy has its own.
     */
    static QString classIcon(const ClassTerm* clazz);
    /**
     * @brief Term in one column: its icon and label (if any) and the name used in
     * claims.
     */
    static QString term(TermKind kind, const SemanticTerm* term);
    /**
     * @brief Class and its place in the tree of classes: cls/metric (ml > scoring).
     */
    static QString classInTree(Semantics& semantics, const ClassTerm* clazz);
    /**
     * @brief Path to N from the top of its Notebook, e.g. Taxonomies > ml > metric.
     */
    static QString path(const Note* note);
    /**
     * @brief Where the O/N is, so that things w/ the same name can be told: position,
     * name, Notebook and file.
     */
    static QString place(const SemanticTarget& target);
    /**
     * @brief Why terms can't be defined - empty if they can.
     */
    static QString ontologyProblem(const Semantics& semantics);
    /**
     * @brief Warning that definitions of used terms are going to be deleted.
     */
    static QString usedDefinitions(const std::vector<SemanticTermUse>& used);
    /**
     * @brief Warning that Shortcut Notes are going to lose their target.
     */
    static QString lostShortcuts(const std::vector<Note*>& shortcuts);

    /**
     * @brief Icon of the kind of thing - explained by legend().
     */
    static QString kindIcon(ThingKind kind);
    /**
     * @brief Kind of thing in words.
     */
    static QString kindName(ThingKind kind);
    /**
     * @brief Thing: icon of its kind, icon of its class (if any), name and ID.
     */
    static QString thing(Semantics& semantics, const std::string& id);
    /**
     * @brief O/N itself: the thing its claims are about and, if it is a class, the N
     * which defines it.
     */
    static QString self(Semantics& semantics, const SemanticTarget& target);
    /**
     * @brief Rich text tooltip of the thing: name, ID, kind and meaning of its icons in
     * words.
     */
    static QString thingTooltip(Semantics& semantics, const std::string& id);
    /**
     * @brief Visible legend of the kind icons - to be placed next to every list of
     * things.
     */
    static QLabel* legend(QWidget* parent);
    /**
     * @brief Rich text which explains the kind icons in words.
     */
    static QString legendDetails();
    /**
     * @brief Rich text which explains icons of terms in words.
     */
    static QString termLegendDetails();
    /**
     * @brief What a claim is in one sentence (plain text) - the only definition used in
     * the UI.
     */
    static QString claimDefinition();
    /**
     * @brief Table: name > explanation (both rich text).
     */
    static QString glossaryHtml(
        const std::vector<std::pair<QString, QString>>& entries);
    /**
     * @brief Rich text: examples of claims and glossary.
     */
    static QString claimHelpHtml();
    /**
     * @brief Sections of a help: what to write > what it means.
     */
    using HelpSections =
        std::vector<std::pair<QString, std::vector<std::pair<QString, QString>>>>;
    static QString helpHtml(const HelpSections& sections, const QPalette& palette);

    /**
     * @brief The term which gives the thing its icon: the class itself or the class of
     * the thing.
     */
    static const ClassTerm* iconClass(Semantics& semantics, const std::string& id);

private:
    static QString tooltip(
        const SemanticTerm* term, const std::string& name, const QStringList& details);
    /**
     * @brief Kinds of things and their explanation in the order of the legend.
     */
    static std::vector<std::pair<ThingKind,QString>> explainedKinds();
};

}
#endif // M8RUI_TERM_LOOK_H
