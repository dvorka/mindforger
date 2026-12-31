/*
 cave_id.h     MindForger thinking notebook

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
#ifndef M8R_CAVE_ID_H
#define M8R_CAVE_ID_H

#include <cstdint>
#include <string>

namespace m8r {

/**
 * @brief Human friendly identifiers, verbs and keys of the semantic memory.
 *
 * See skunkworks/semantic-memory/SM_DESIGN.md §4.
 */
class CaveId
{
public:
    static constexpr size_t MAX_SLUG_LENGTH = 32;
    static constexpr size_t NOTE_ID_LENGTH = 4;
    static constexpr const char* COLLISION_SEPARATOR = "--";
    static constexpr const char* CLASS_PREFIX = "cls/";

    CaveId() = delete;

    /**
     * @brief Lowercase ASCII-folded kebab-case slug (Strojové učení > strojove-uceni).
     */
    static std::string slug(const std::string& text, size_t maxLength=MAX_SLUG_LENGTH);

    /**
     * @brief Replace letters w/ diacritics by lowercase ASCII ones, nothing else is
     * changed (Říjen A > rijen A).
     */
    static std::string withoutDiacritics(const std::string& text);

    /**
     * @brief Crockford Base32 encoding of a number (1000000 > y40).
     */
    static std::string crockford(uint64_t value, size_t minLength=1);
    static std::string crockfordRandom(size_t length=NOTE_ID_LENGTH);
    static std::string crockfordHash(
        const std::string& text, size_t length = NOTE_ID_LENGTH);

    /**
     * @brief Normalize verb: uppercase, whitespace/_ to hyphens (is cheaper than >
     * IS-CHEAPER-THAN).
     */
    static std::string normalizeVerb(const std::string& verb);
    static bool isVerb(const std::string& token);

    /**
     * @brief Normalize attribute key: lowercase kebab-case, / . _ kept (Owned Since >
     * owned-since).
     */
    static std::string normalizeKey(const std::string& key);

    /**
     * @brief Normalize entity ID: whitespace to hyphens, case kept (person/Alice Smith
     * > person/Alice-Smith).
     */
    static std::string normalizeEntity(const std::string& entity);

    /**
     * @brief Explicit class ID (laptop > cls/laptop) - a class is never mistaken for
     * O/N or entity.
     *
     * Generated classes have their own prefix (mf/note) and are kept.
     */
    static std::string classId(const std::string& name);
    /**
     * @brief Class name used by the vocabulary and class attributes (cls/laptop >
     * laptop).
     */
    static std::string className(const std::string& id);
    static bool isClassId(const std::string& id);
    /**
     * @brief Is the object of the relationship always a class (IS, EXTENDS,
     * EXTENDED-BY)?
     */
    static bool isClassVerb(const std::string& verb);
    /**
     * @brief Is the object a class: always (IS laptop), or by its ID (ABOUT
     * cls/laptop)?
     */
    static bool isClassObject(const std::string& verb, const std::string& object);
    /**
     * @brief Object as stored in the claim: explicit class ID if the verb relates to a
     * class.
     */
    static std::string objectId(const std::string& verb, const std::string& object);
    /**
     * @brief Is it a prefix of classes or of the generated vocabulary (cls, mf)?
     */
    static bool isReserved(const std::string& id);
};

}
#endif // M8R_CAVE_ID_H
