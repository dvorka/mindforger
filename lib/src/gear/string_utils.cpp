/*
 string-utils.cpp     MindForger thinking notebook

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
#include "string_utils.h"

#include <cassert>
#include <regex>
#include <sstream>

using namespace std;

namespace m8r {

bool stringStartsWith(const char* s, const char* prefix)
{
    assert(s);
    assert(prefix);

    size_t prefixLng = strlen(prefix), sLng = strlen(s);
    return sLng < prefixLng ? false : strncmp(prefix, s, prefixLng) == 0;
}

bool stringStartsWith(const string& s, const string& prefix)
{
    return stringStartsWith(s.c_str(), prefix.c_str());
}

bool stringStartsWith(const string& s, const char* prefix)
{
    return stringStartsWith(s.c_str(), prefix);
}

bool stringEndsWith(const string& s, const string& suffix)
{
    if(suffix.size() > s.size()) {
        return false;
    }
    return equal(suffix.rbegin(), suffix.rend(), s.rbegin());
}

bool stringEndsWith(const char* s, const char* suffix)
{
    if (!s || !suffix) {
        return false;
    }
    size_t sLng = strlen(s);
    size_t suffixLng = strlen(suffix);
    if (suffixLng >  sLng) {
        return false;
    }
    return strncmp(s + sLng - suffixLng, suffix, suffixLng) == 0;
}

bool stringEndsWith(const string& s, const char* suffix)
{
    if (!s.c_str() || !suffix) {
        return false;
    }
    size_t sLng = strlen(s.c_str());
    size_t suffixLng = strlen(suffix);
    if (suffixLng >  sLng) {
        return false;
    }
    return strncmp(s.c_str() + sLng - suffixLng, suffix, suffixLng) == 0;
}

size_t stringToNumber(const string& s, double& number)
{
    auto isDigit = [&s](size_t i) {
        return i < s.size() && s[i] >= '0' && s[i] <= '9';
    };
    auto isDigits = [&isDigit](size_t i, size_t count) {
        while(count && isDigit(i)) { i++; count--; }
        return !count;
    };
    size_t i{0};
    while(i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    const bool negative = i < s.size() && s[i] == '-';
    if(i < s.size() && (s[i] == '-' || s[i] == '+')) i++;

    double value{0};
    const size_t begin = i;
    for(; isDigit(i); i++) value = value*10 + (s[i]-'0');
    const size_t digits = i - begin;
    // space or non-breaking space, 3 digits and no other digit or letter: 1 000 CZK,
    // but not 3 200W
    auto separator = [&s](size_t at) -> size_t {
        return s.compare(at, 1, " ") == 0       ? 1
            : s.compare(at, 2, "\xC2\xA0") == 0 ? 2
                                                : 0;
    };
    auto isThousands = [&](size_t at) {
        const size_t e = at + separator(at) + 3;
        return separator(at) && isDigits(e - 3, 3)
            && (e == s.size() || separator(e) || s[e] == '.' || s[e] == ','
                || s[e] == '%');
    };
    while(digits && digits <= 3 && i < s.size() && isThousands(i)) {
        i += separator(i);
        for(const size_t e=i+3; i<e; i++) value = value*10 + (s[i]-'0');
    }
    if(i < s.size() && (s[i] == '.' || s[i] == ',') && isDigit(i + 1)
       && (digits || s[i] == '.'))
    {
        double scale{1};
        for(i++; isDigit(i); i++, scale*=10) value = value*10 + (s[i]-'0');
        value /= scale;
    } else if(!digits) {
        return 0;
    }
    number = negative ? -value : value;
    return i;
}

/**
 * @brief Split spring using delimiter and return array of tokens.
 *
 * This function is outline metadata parser optimized - base size 15
 * and increment 5.
 */
char** stringSplit(const char* s, const char delimiter) {
    return stringSplit(s, delimiter, 15, 5);
}

/**
 * @brief Split spring using delimiter and return array of tokens.
 * @return Array of pointers to split items.
 */
char** stringSplit(
        const char* s,
        const char delimiter,
        u_int16_t resultBaseSize,
        u_int16_t resultIncSize)
{
    // IMPROVE remove if not needed
    UNUSED_ARG(resultIncSize);

    char **result;
    result = new char*[static_cast<unsigned int>(resultBaseSize)];
    const char delim[2] = { delimiter, 0};

    if(result) {
        size_t i  = 0;
        char* offset{};
#ifdef _WIN32
        char* copy = _strdup(s);
        char* token = strtok_s(copy, delim, &offset);
#else
        char* copy = strdup(s);
        char* token = strtok_r(copy, delim, &offset);
#endif
        while(token) {
            // strdup() on new operator
            size_t len = strlen(token);
            if(len) {
                result[i] = new char[len+1];
                for(size_t c=0; c<=len; c++) result[i][c]=token[c];
            } else {
                result[i] = nullptr;
            }
            i++;
#ifdef _WIN32
        token = strtok_s(nullptr, delim, &offset);
#else
        token = strtok_r(nullptr, delim, &offset);
#endif
            // TODO implement auto increase result
            assert(i <= static_cast<size_t>(resultBaseSize));
        }
        result[i] = nullptr;
        free(copy);
    }

    return result;
}

vector<string> stringSplit(const string s, const string regexDelimiter)
{
    regex regexz(regexDelimiter);
    vector<string> list(
        sregex_token_iterator(
            s.begin(), s.end(), regexz, -1
        ),
       sregex_token_iterator()
    );
    return list;
}

/**
 * @brief Normalize a string to NCName.
 *
 * @param name      the NCName
 * @param quoteChar the quote character
 * @return the normalized string
 */
string normalizeToNcName(string name, char quoteChar) {
    string result = name;
    if(!result.empty()) {
        // a non-ASCII (UTF-8, >=0x80) leading byte is part of a Unicode letter/digit,
        // which the XML NCName spec permits as NameStartChar - only an ASCII char
        // that is not alpha numerical needs the safe '_' prefix
        unsigned char first = static_cast<unsigned char>(result[0]);
        if(first < 0x80 && !isalnum(result[0], locale())) {
            result.insert(0, 1, '_');
        }
        for(size_t i=0; i<result.size(); i++) {
            unsigned char c = static_cast<unsigned char>(result[i]);
            if(c < 0x80 && !isalnum(result[i],locale())) {
                result[i] = quoteChar;
            }
        }
    }
    return result;
}

void toString(const std::vector<std::string*>& ss, std::string& os)
{
    if(!ss.empty()) {
        for(std::string* s:ss) {
            os += *s;
            os += "\n";
        }
    }
}

void replaceAll(const std::string& old_s, const std::string& new_s, std::string& s)
{
    size_t from = 0;
    while((from = s.find(old_s, from)) != std::string::npos) {
             s.replace(from, old_s.length(), new_s);
             from += new_s.length();
    }
}

bool isMarkdownParagraphBoundaryLine(const string& line)
{
    // indented code block: 4+ leading spaces or a leading TAB - checked on the RAW,
    // untrimmed line as trimming would hide the indentation which makes it code
    if(stringStartsWith(line, "\t")) {
        return true;
    }
    size_t leadingSpaces{0};
    while(leadingSpaces<line.size() && line[leadingSpaces]==' ') {
        leadingSpaces++;
    }
    if(leadingSpaces>=4) {
        return true;
    }

    string trimmed{line};
    stringTrim(trimmed);

    if(trimmed.empty()) {
        return true;
    }

    static const regex heading{R"(^#{1,6}(\s|$))"};
    static const regex blockquote{R"(^>)"};
    static const regex codeFence{R"(^(```|~~~))"};
    static const regex bulletList{R"(^[-*]\s+\S)"};
    static const regex numberedList{R"(^\d+\.\s+\S)"};
    static const regex horizontalRule{R"(^(-{3,}|\*{3,}|_{3,})\s*$)"};

    if(regex_search(trimmed, heading)
       || regex_search(trimmed, blockquote)
       || regex_search(trimmed, codeFence)
       || regex_search(trimmed, bulletList)
       || regex_search(trimmed, numberedList)
       || regex_search(trimmed, horizontalRule)
    ) {
        return true;
    }

    // table row - heuristic: any pipe character on the line
    if(trimmed.find('|')!=string::npos) {
        return true;
    }

    return false;
}

static size_t utf8Length(const string& s)
{
    // count Unicode codepoints in a UTF-8 encoded string by skipping continuation
    // bytes (10xxxxxx) - counts UTF-8 bytes, so accented Latin, Cyrillic or non-ASCII

    size_t length{0};
    for(unsigned char c: s) {
        if((c&0xC0)!=0x80) {
            length++;
        }
    }
    return length;
}

static inline char asciiToLower(const char c)
{
    return c>='A' && c<='Z' ? static_cast<char>(c + ('a'-'A')) : c;
}

static string asciiToLower(const string& s)
{
    // fold A-Z only - unlike std::tolower() this neither depends on the global
    // locale, nor it touches the bytes of non-ASCII UTF-8 characters

    string lower{s};
    for(char& c: lower) {
        c = asciiToLower(c);
    }
    return lower;
}

vector<string> rewrapParagraphLines(const vector<string>& lines, unsigned width)
{
    // hard break (two trailing spaces or backslash) aware word ensuring
    // it will not be lost during rewrapping
    struct Word {
        string text;
        bool hardBreak;
        string hardBreakSuffix;
    };

    vector<Word> words{};
    for(const string& line: lines) {
        size_t contentEnd{line.size()};
        while(contentEnd>0 && line[contentEnd-1]==' ') {
            contentEnd--;
        }
        bool hardBreak{false};
        string hardBreakSuffix{};
        if(line.size()-contentEnd>=2) {
            hardBreak = true;
            hardBreakSuffix = "  ";
        } else if(contentEnd>0 && line[contentEnd-1]=='\\') {
            hardBreak = true;
        }

        istringstream iss{line};
        string word{};
        size_t wordsBefore{words.size()};
        while(iss >> word) {
            words.push_back(Word{word, false, {}});
        }
        if(hardBreak && words.size()>wordsBefore) {
            words.back().hardBreak = true;
            words.back().hardBreakSuffix = hardBreakSuffix;
        }
    }

    vector<string> result{};
    string currentLine{};
    size_t currentLineLength{0};
    for(const Word& word: words) {
        size_t wordLength = utf8Length(word.text);
        if(currentLine.empty()) {
            currentLine = word.text;
            currentLineLength = wordLength;
        } else if(currentLineLength+1+wordLength<=width) {
            currentLine += ' ';
            currentLine += word.text;
            currentLineLength += 1+wordLength;
        } else {
            result.push_back(currentLine);
            currentLine = word.text;
            currentLineLength = wordLength;
        }
        if(word.hardBreak) {
            currentLine += word.hardBreakSuffix;
            result.push_back(currentLine);
            currentLine.clear();
            currentLineLength = 0;
        }
    }
    if(!currentLine.empty()) {
        result.push_back(currentLine);
    }

    return result;
}

vector<string> sortLinesAlphabetically(const vector<string>& lines)
{
    vector<string> result{lines};

    sort(
        result.begin(),
        result.end(),
        [](const string& l, const string& r) {
            const string lowerL{asciiToLower(l)}, lowerR{asciiToLower(r)};
            // case sensitive tie break makes the ordering of the lines which
            // differ in the case only deterministic
            if(lowerL == lowerR) {
                return l < r;
            }
            return lowerL < lowerR;
        }
    );

    return result;
}

void stringToLowerWords(const string& s, vector<string>& words)
{
    const size_t n = s.size();
    size_t b = 0;
    while(b<n) {
        if(!isWordByte(s[b])) {
            ++b;
            continue;
        }
        size_t e = b+1;
        while(e<n && isWordByte(s[e])) {
            ++e;
        }

        string word{};
        word.reserve(e-b);
        for(size_t i=b; i<e; ++i) {
            word += asciiToLower(s[i]);
        }
        words.push_back(word);

        b = e;
    }
}

size_t editDistance(const string& a, const string& b)
{
    // distances of the current prefix of a to all prefixes of b
    vector<size_t> row(b.size()+1);
    for(size_t j=0; j<=b.size(); j++) row[j] = j;
    for(size_t i=1; i<=a.size(); i++) {
        size_t diagonal = row[0];
        row[0] = i;
        for(size_t j=1; j<=b.size(); j++) {
            size_t replace = diagonal + (a[i-1] == b[j-1] ? 0 : 1);
            diagonal = row[j];
            row[j] = min(replace, min(row[j], row[j-1]) + 1);
        }
    }
    return row[b.size()];
}

size_t countWordsIgnoreCase(
    const string& text,
    const vector<string>& lowerTerms,
    vector<unsigned>& counts,
    size_t maxSuffix,
    size_t minStemLength)
{
    if(counts.size() < lowerTerms.size()) {
        counts.resize(lowerTerms.size(), 0);
    }

    size_t matches = 0;
    const size_t n = text.size();
    size_t b = 0;
    while(b<n) {
        // skip to the beginning of the next word
        if(!isWordByte(text[b])) {
            ++b;
            continue;
        }
        size_t e = b+1;
        while(e<n && isWordByte(text[e])) {
            ++e;
        }

        // match the word [b,e) against all the terms
        const size_t wordLength = e-b;
        for(size_t t=0; t<lowerTerms.size(); ++t) {
            const string& term = lowerTerms[t];
            if(term.empty() || wordLength<term.size()) {
                continue;
            }
            const size_t suffix = wordLength-term.size();
            if(suffix > (term.size()<minStemLength ? 0 : maxSuffix)) {
                continue;
            }
            size_t i = 0;
            while(i<term.size() && asciiToLower(text[b+i])==term[i]) {
                ++i;
            }
            if(i == term.size()) {
                ++counts[t];
                ++matches;
            }
        }

        b = e;
    }

    return matches;
}

} /* namespace */
