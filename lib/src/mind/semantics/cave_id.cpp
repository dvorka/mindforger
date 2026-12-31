/*
 cave_id.cpp     MindForger thinking notebook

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
#include "cave_id.h"

#include <cctype>
#include <map>
#include <random>

namespace m8r {

using namespace std;

// C++14: definitions of ODR-used static constexpr members
constexpr size_t CaveId::MAX_SLUG_LENGTH;
constexpr size_t CaveId::NOTE_ID_LENGTH;
constexpr const char* CaveId::COLLISION_SEPARATOR;
constexpr const char* CaveId::CLASS_PREFIX;

namespace {

constexpr const char* CROCKFORD_ALPHABET = "0123456789abcdefghjkmnpqrstvwxyz";

/**
 * @brief Transliteration of common 2-byte UTF-8 Latin letters to ASCII.
 */
const map<string,char>& transliterations()
{
    static const map<string,char> table{
        {"á",'a'},{"à",'a'},{"â",'a'},{"ä",'a'},{"ã",'a'},{"å",'a'},{"ą",'a'},
        {"Á",'a'},{"À",'a'},{"Â",'a'},{"Ä",'a'},{"Ã",'a'},{"Å",'a'},{"Ą",'a'},
        {"č",'c'},{"ç",'c'},{"ć",'c'},{"Č",'c'},{"Ç",'c'},{"Ć",'c'},
        {"ď",'d'},{"Ď",'d'},
        {"é",'e'},{"è",'e'},{"ê",'e'},{"ë",'e'},{"ě",'e'},{"ę",'e'},
        {"É",'e'},{"È",'e'},{"Ê",'e'},{"Ë",'e'},{"Ě",'e'},{"Ę",'e'},
        {"í",'i'},{"ì",'i'},{"î",'i'},{"ï",'i'},{"Í",'i'},{"Ì",'i'},{"Î",'i'},{"Ï",'i'},
        {"ľ",'l'},{"ĺ",'l'},{"ł",'l'},{"Ľ",'l'},{"Ĺ",'l'},{"Ł",'l'},
        {"ň",'n'},{"ñ",'n'},{"ń",'n'},{"Ň",'n'},{"Ñ",'n'},{"Ń",'n'},
        {"ó",'o'},{"ò",'o'},{"ô",'o'},{"ö",'o'},{"õ",'o'},{"ő",'o'},{"ø",'o'},
        {"Ó",'o'},{"Ò",'o'},{"Ô",'o'},{"Ö",'o'},{"Õ",'o'},{"Ő",'o'},{"Ø",'o'},
        {"ř",'r'},{"ŕ",'r'},{"Ř",'r'},{"Ŕ",'r'},
        {"š",'s'},{"ś",'s'},{"ß",'s'},{"Š",'s'},{"Ś",'s'},
        {"ť",'t'},{"Ť",'t'},
        {"ú",'u'},{"ù",'u'},{"û",'u'},{"ü",'u'},{"ů",'u'},{"ű",'u'},
        {"Ú",'u'},{"Ù",'u'},{"Û",'u'},{"Ü",'u'},{"Ů",'u'},{"Ű",'u'},
        {"ý",'y'},{"ÿ",'y'},{"Ý",'y'},
        {"ž",'z'},{"ź",'z'},{"ż",'z'},{"Ž",'z'},{"Ź",'z'},{"Ż",'z'},
    };
    return table;
}

/**
 * @brief Length of the UTF-8 sequence which starts w/ the byte.
 */
size_t sequenceLength(unsigned char c)
{
    return (c & 0xE0) == 0xC0 ? 2
        : (c & 0xF0) == 0xE0  ? 3
        : (c & 0xF8) == 0xF0  ? 4
                              : 1;
}

/**
 * @brief Map characters by policy, collapse separators to single hyphen, trim hyphens.
 *
 * @param map returns the character to emit, or 0 for a separator.
 */
template<class MAP>
string kebab(const string& text, MAP map)
{
    string result{};
    bool pendingHyphen{false};
    for(size_t i=0; i<text.size(); i++) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        char out{0};
        if(c >= 0x80) {
            // UTF-8 multi-byte sequence: transliterate 2-byte letters, drop the rest
            size_t len = sequenceLength(c);
            auto t = transliterations().find(text.substr(i, len));
            if(t != transliterations().end()) {
                out = map(t->second);
            }
            i += len-1;
        } else {
            out = map(static_cast<char>(c));
        }

        if(out) {
            if(pendingHyphen && !result.empty() && result.back()!='/' && out!='/') {
                result += '-';
            }
            pendingHyphen = false;
            result += out;
        } else {
            pendingHyphen = true;
        }
    }
    return result;
}

} // anonymous namespace

string CaveId::slug(const string& text, size_t maxLength)
{
    string s = kebab(text, [](char c) -> char {
        return isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(tolower(c))
                                                      : 0;
    });
    if(s.size() > maxLength) {
        s.resize(maxLength);
        while(!s.empty() && s.back()=='-') s.pop_back();
    }
    return s.empty() ? string{"x"} : s;
}

string CaveId::withoutDiacritics(const string& text)
{
    string result{};
    result.reserve(text.size());
    for(size_t i=0; i<text.size();) {
        const size_t length = sequenceLength(static_cast<unsigned char>(text[i]));
        if(length > 1) {
            const string letter = text.substr(i, length);
            auto t = transliterations().find(letter);
            if(t == transliterations().end()) {
                result += letter;
            } else {
                result += t->second;
            }
        } else {
            result += text[i];
        }
        i += length;
    }
    return result;
}

string CaveId::crockford(uint64_t value, size_t minLength)
{
    string s{};
    do {
        s.insert(s.begin(), CROCKFORD_ALPHABET[value & 0x1F]);
        value >>= 5;
    } while(value);
    while(s.size() < minLength) s.insert(s.begin(), '0');
    return s;
}

string CaveId::crockfordRandom(size_t length)
{
    static mt19937_64 generator{random_device{}()};
    string s{};
    for(size_t i=0; i<length; i++) {
        s += CROCKFORD_ALPHABET[generator() & 0x1F];
    }
    return s;
}

string CaveId::crockfordHash(const string& text, size_t length)
{
    // FNV-1a 64
    uint64_t h = 14695981039346656037ULL;
    for(unsigned char c:text) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    string s = crockford(h, length);
    return s.substr(s.size()-length);
}

string CaveId::normalizeVerb(const string& verb)
{
    return kebab(verb, [](char c) -> char {
        return isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(toupper(c))
                                                      : 0;
    });
}

bool CaveId::isVerb(const string& token)
{
    if(token.empty() || !isupper(static_cast<unsigned char>(token[0]))) {
        return false;
    }
    for(char c:token) {
        if(!(isupper(static_cast<unsigned char>(c))
             || isdigit(static_cast<unsigned char>(c)) || c == '-'))
        {
            return false;
        }
    }
    return true;
}

string CaveId::normalizeKey(const string& key)
{
    return kebab(key, [](char c) -> char {
        if(isalnum(static_cast<unsigned char>(c))) return static_cast<char>(tolower(c));
        return c=='/' || c=='.' || c=='_' ? c : 0;
    });
}

string CaveId::normalizeEntity(const string& entity)
{
    string s{};
    bool pendingHyphen{false};
    for(char c:entity) {
        if(isspace(static_cast<unsigned char>(c))) {
            pendingHyphen = true;
        } else {
            if(pendingHyphen && !s.empty()) s += '-';
            pendingHyphen = false;
            s += c;
        }
    }
    return s;
}

bool CaveId::isClassId(const string& id)
{
    return id.compare(0, string{CLASS_PREFIX}.size(), CLASS_PREFIX) == 0;
}

string CaveId::classId(const string& name)
{
    bool prefixed = isClassId(name)
        || name.compare(0, 3, "mf/") == 0;
    return name.empty() || prefixed ? name : CLASS_PREFIX + name;
}

string CaveId::className(const string& id)
{
    return isClassId(id) ? id.substr(string{CLASS_PREFIX}.size()) : id;
}

bool CaveId::isClassVerb(const string& verb)
{
    return verb == "IS" || verb == "EXTENDS" || verb == "EXTENDED-BY";
}

bool CaveId::isClassObject(const string& verb, const string& object)
{
    return isClassVerb(verb) || isClassId(object);
}

string CaveId::objectId(const string& verb, const string& object)
{
    return isClassVerb(verb) ? classId(object) : object;
}

bool CaveId::isReserved(const string& id)
{
    return id == "cls" || id == "mf";
}

}
