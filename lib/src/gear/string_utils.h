/*
 string-utils.h     MindForger thinking notebook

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
#ifndef M8R_STRING_UTILS_H_
#define M8R_STRING_UTILS_H_

#include <cctype>
#include <cstring>

#include <algorithm>
#include <functional>
#include <iostream>
#include <locale>
#include <regex>
#include <stdexcept>
#include <vector>

#include "../definitions.h"
#include "lang_utils.h"

namespace m8r {

/*
 *  Helper functions for handling C character strings and std::strings.
 */

bool stringStartsWith(const char* s, const char* prefix);
bool stringStartsWith(const std::string& s, const char* prefix);
bool stringStartsWith(const std::string& s, const std::string& prefix);
bool stringEndsWith(const char* s, const char* suffix);
bool stringEndsWith(const std::string& s, const char* suffix);
bool stringEndsWith(const std::string& s, const std::string& suffix);
char** stringSplit(const char* s, const char delimiter);
char** stringSplit(const char* s, const char delimiter, u_int16_t resultBaseSize, u_int16_t resultIncSize);
std::vector<std::string> stringSplit(const std::string s, const std::string regexDelimiter);

/**
 * @brief Normalizes a string to NCName.
 *
 * @param name      the NCName
 * @param quoteChar the quote character
 * @return the normalized string
 */
std::string normalizeToNcName(std::string name, char quoteChar);

/**
 * @brief Check whether the strings are identical while ignoring case.
 */
static inline bool stringistring(const std::string& a, const std::string& b)
{
    unsigned long long asize = a.size();
    if(b.size()==asize) {
        for(unsigned int i = 0; i < asize; ++i) {
            if(tolower(a[i]) != tolower(b[i])) {
                return false;
            }
        }
        return true;
    }
    return false;
}

static inline void stringToLower(const std::string& s, std::string& lowerS)
{
    static const std::locale locale;
    for(std::string::size_type i=0; i<s.length(); ++i) {
        lowerS += std::tolower(s[i],locale);
    }
}

/**
 * @brief ASCII letters in lowercase, other (UTF-8) characters are kept.
 */
static inline std::string stringToLower(std::string s)
{
    for(char& c:s) {
        if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

/**
 * @brief Copy of the string w/o the characters at its beginning and end.
 */
static inline std::string stringStrip(const std::string& s, const char* chars=" \t")
{
    const size_t b = s.find_first_not_of(chars);
    return b == std::string::npos ? std::string{}
                                  : s.substr(b, s.find_last_not_of(chars) - b + 1);
}

/**
 * @brief Read the number at the beginning of the string - the result doesn't depend on
 * the locale.
 *
 * Both 15.6 and 15,6 are decimal numbers, thousands can be separated by spaces: 1 000
 * 000.
 *
 * @return number of read characters, 0 if there is no number.
 */
size_t stringToNumber(const std::string& s, double& number);

/**
 * @brief Trim leading and trailing whitespaces.
 *
 * New trimmed string is created and returned - caller is responsible for freeing it.
 */
static inline char* stringTrim(const char* s) {
    if(s) {
        while(isspace(static_cast<unsigned char>(*s))) {
            s++;
        }
        if(*s == 0) {
            char *result = new char[1];
            result[0] = 0;
            return result;
        }

        const char* end = s + strlen(s) - 1;
        while(end > s && isspace(static_cast<unsigned char>(*end))) {
            end--;
        }
        ++ end;

        size_t resultSize = static_cast<size_t>(end - s);
        char* result = new char[resultSize + 1];
        memcpy(result, s, resultSize);
        result[resultSize] = 0;

        return result;
    }
    return nullptr;
}

static inline std::string &stringLeftTrim(std::string& s) {
    s.erase(
        s.begin(),
        std::find_if(s.begin(),
        s.end(),
        [](int c) {return !std::isspace(c);})
    );
    return s;
}

static inline std::string &stringRightTrim(std::string& s) {
    s.erase(
        std::find_if(
            s.rbegin(),
            s.rend(),
            [](int c) {return !std::isspace(c);}
        ).base(),
        s.end()
    );
    return s;
}

static inline std::string &stringTrim(std::string& s) {
    return stringLeftTrim(stringRightTrim(s));
}

static inline std::string to_string(int x)
{
  size_t length = static_cast<size_t>(snprintf(nullptr, 0, "%d", x));
  char* buf = new char[length + 1];
  snprintf(buf, length + 1, "%d", x);
  std::string str(buf);
  delete[] buf;
  return str;
}

static inline std::string to_stringl(time_t x)
{
  size_t length = static_cast<size_t>(snprintf(nullptr, 0, "%d", static_cast<int>(x)));
  char* buf = new char[length + 1];
  snprintf(
      buf,
      length + 1,
#ifdef _WIN32
      "%lld",
#else
      "%ld",
#endif
      x
    );
  std::string str(buf);
  delete[] buf;
  return str;
}

void toString(const std::vector<std::string*>& ss, std::string& os);

static inline std::string stringIntFormat(std::string value, char thousandSep = ',')
{
    unsigned long long len = value.length();
    unsigned long long dlen = 3;

    while(len > dlen) {
        value.insert(len - dlen, 1, thousandSep);
        dlen += 4;
        len += 1;
    }

    return value;
}

void replaceAll(const std::string& old_s, const std::string& new_s, std::string& s);

/**
 * @brief Is line a blank line or a Markdown block-level construct (heading, list
 * item, blockquote, code fence, indented code, table row, horizontal rule)?
 */
bool isMarkdownParagraphBoundaryLine(const std::string& line);

/**
 * @brief Rewrap ("fill") a Markdown paragraph to the given column width - the Emacs
 * fill-paragraph / VS Code Rewrap equivalent.
 *
 * @param lines a single plain prose paragraph i.e. lines with none of them matching
 *              isMarkdownParagraphBoundaryLine()
 * @param width target column width, measured in Unicode codepoints rather than
 *              display columns (East-Asian wide glyphs and emoji are not measured
 *              exactly) - a single word longer than width is kept whole on its
 *              own line rather than being broken
 */
std::vector<std::string> rewrapParagraphLines(const std::vector<std::string>& lines, unsigned width = 80);

/**
 * @brief Sort lines alphabetically.
 *
 * Lines are ordered case insensitively w/ a case sensitive tie break. The case
 * is folded for A-Z only - deliberately not using the locale aware std::tolower()
 * - so that the ordering neither depends on the global locale, nor on the platform.
 * Non-ASCII letters are therefore compared by their UTF-8 bytes i.e. they are
 * ordered deterministically, but not by the collation rules of their language.
 *
 * Lines are compared as they are i.e. indentation and Markdown list bullets are
 * kept and they are a part of the comparison.
 *
 * @param lines lines to be sorted
 */
std::vector<std::string> sortLinesAlphabetically(const std::vector<std::string>& lines);

/**
 * @brief Check whether the byte is a part of a word.
 *
 * ASCII letters and digits are word bytes. Bytes of non-ASCII UTF-8 characters
 * are word bytes as well, so that words w/ national characters are not split.
 */
static inline bool isWordByte(const char c)
{
    const unsigned char u = static_cast<unsigned char>(c);
    return u>=0x80 || (u>='a' && u<='z') || (u>='A' && u<='Z') || (u>='0' && u<='9');
}

/**
 * @brief Prefix of at most n bytes which doesn't split a UTF-8 character (JSON requires
 * valid UTF-8).
 */
static inline std::string utf8Prefix(const std::string& s, size_t n)
{
    if(s.size() <= n) {
        return s;
    }
    while(n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) n--;
    return s.substr(0, n);
}

/**
 * @brief Split string to lower case words.
 *
 * Words are the longest sequences of word bytes (see isWordByte()). The case
 * is folded for A-Z only (the same way as asciiToLower() folds it).
 *
 * @param s     string to be split
 * @param words lower case words are APPENDED to this vector
 */
void stringToLowerWords(const std::string& s, std::vector<std::string>& words);

/**
 * @brief Number of characters to insert, delete or replace to get b from a
 * (Levenshtein).
 */
size_t editDistance(const std::string& a, const std::string& b);

/**
 * @brief Count whole word occurrences of the terms in the text ignoring case.
 *
 * The text is scanned just once for all the terms and no memory is allocated.
 * A term matches a word of the text if the word starts w/ the term (A-Z case
 * is ignored) and the rest of the word is at most maxSuffix bytes long - "note"
 * therefore matches "Notes", but "art" does NOT match "start". Terms shorter
 * than minStemLength must match whole words (e.g. "go" does NOT match "goal").
 *
 * @param text          text to be searched
 * @param lowerTerms    lower case terms
 * @param counts        term occurrences are ADDED to counts (resized if smaller than terms)
 * @param maxSuffix     the max number of bytes which may follow the term in the matching word
 * @param minStemLength terms shorter than this length must match the whole word
 * @return the number of all the matches found in the text
 */
size_t countWordsIgnoreCase(
    const std::string& text,
    const std::vector<std::string>& lowerTerms,
    std::vector<unsigned>& counts,
    size_t maxSuffix = 3,
    size_t minStemLength = 4);

} /* namespace*/

#endif /* M8R_STRING_UTILS_H_ */
