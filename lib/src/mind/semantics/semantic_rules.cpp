/*
 semantic_rules.cpp     MindForger thinking notebook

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
#include "semantic_rules.h"

#include <cctype>

#include "../../gear/string_utils.h"

namespace m8r {

using namespace std;

namespace {

// UTF-8 continuation/lead bytes are word characters (non-ASCII letters)
bool isWordChar(char c)
{
    return isalnum(static_cast<unsigned char>(c))
        || static_cast<unsigned char>(c) >= 0x80;
}

vector<string> words(const string& text)
{
    vector<string> result{};
    string w{};
    for(char c:text + " ") {
        if(isWordChar(c)) {
            w += c;
        } else if(!w.empty()) {
            result.push_back(w);
            w.clear();
        }
    }
    return result;
}

bool startsWith(const string& s, size_t pos, const char* prefix)
{
    return s.compare(pos, char_traits<char>::length(prefix), prefix) == 0;
}

// position of the next web link in the text or npos
size_t findUrl(const string& text, size_t from)
{
    size_t a = text.find("http://", from);
    size_t b = text.find("https://", from);
    return a < b ? a : b;
}

size_t urlEnd(const string& text, size_t begin)
{
    size_t e = begin;
    while(e < text.size() && !isspace(static_cast<unsigned char>(text[e]))
          && text[e] != ')' && text[e] != '>' && text[e] != ']' && text[e] != '"') e++;
    return e;
}

/*
 * Label of a list item: Markdown links > their text, bare URLs removed, emphasis
 * removed.
 */
string cleanLabel(const string& text)
{
    string s{};
    for(size_t i=0; i<text.size();) {
        size_t u = findUrl(text, i);
        if(u == string::npos) {
            s += text.substr(i);
            break;
        }
        s += text.substr(i, u-i);
        i = urlEnd(text, u);
    }
    // [text]() > text
    string r{};
    for(size_t i=0; i<s.size(); i++) {
        if(s[i] == '*' || s[i] == '_' || s[i] == '`' || s[i] == '[' || s[i] == ']')
            continue;
        if(s[i] == '(' && i+1 < s.size() && s[i+1] == ')') { i++; continue; }
        r += s[i];
    }
    string collapsed{};
    for(char c:r) {
        if(isspace(static_cast<unsigned char>(c))) {
            if(!collapsed.empty() && collapsed.back() != ' ') collapsed += ' ';
        } else {
            collapsed += c;
        }
    }
    return stringStrip(collapsed, " :-~>|");
}

} // anonymous namespace

bool SemanticRules::isAcronymOf(const string& abbreviation, const string& expansion)
{
    string letters{};
    size_t alpha{0};
    for(char c:abbreviation.substr(0, abbreviation.find('/'))) {
        if(isalpha(static_cast<unsigned char>(c))) {
            alpha++;
            if(isupper(static_cast<unsigned char>(c)))
                letters += static_cast<char>(tolower(c));
        }
    }
    // mostly uppercase, at least 2 letters ("Analyst" is a word, not an abbreviation)
    if(letters.size() < 2 || letters.size()*2 < alpha) {
        return false;
    }
    string initials{};
    for(const string& w:words(expansion)) {
        // Encoder-Decoder > e, d
        initials += static_cast<char>(tolower(static_cast<unsigned char>(w[0])));
    }
    size_t i{0};
    for(char c:initials) {
        if(i < letters.size() && c == letters[i]) i++;
    }
    return !initials.empty() && i == letters.size() && initials[0] == letters[0];
}

vector<CaveClaim> SemanticRules::headerClaims(
    const string& name, bool& shortcut, string& base)
{
    vector<CaveClaim> claims{};
    string s = stringStrip(name);
    shortcut = false;
    for(const char* suffix:{">>>", "^^^"}) {
        size_t n = char_traits<char>::length(suffix);
        if(s.size() > n && s.compare(s.size()-n, n, suffix) == 0) {
            shortcut = true;
            s = stringStrip(s.substr(0, s.size()-n));
        }
    }
    // [category] name
    if(!s.empty() && s[0] == '[') {
        size_t e = s.find(']');
        if(e != string::npos) s = stringStrip(s.substr(e+1));
    }
    // name | alias | alias
    size_t bar = s.find('|');
    string main = stringStrip(s.substr(0, bar));
    while(bar != string::npos) {
        size_t next = s.find('|', bar+1);
        string alias = stringStrip(
            s.substr(bar + 1, next == string::npos ? string::npos : next - bar - 1));
        if(!alias.empty()) claims.push_back(CaveClaim::attribute("alias", alias));
        bar = next;
    }
    base = main;
    // ABBR: Expansion
    size_t colon = main.find(": ");
    if(colon != string::npos && colon <= 12) {
        string abbreviation = stringStrip(main.substr(0, colon));
        string expansion = stringStrip(main.substr(colon+2));
        bool token = !abbreviation.empty()
            && isalpha(static_cast<unsigned char>(abbreviation[0]))
            && abbreviation.find(' ') == string::npos;
        if(token && !expansion.empty() && isAcronymOf(abbreviation, expansion)) {
            claims.insert(claims.begin(), CaveClaim::attribute("expansion", expansion));
            claims.insert(
                claims.begin(), CaveClaim::attribute("abbreviation", abbreviation));
            base = abbreviation;
        }
    }
    return claims;
}

vector<string> SemanticRules::webDomains(const string& text)
{
    vector<string> domains{};
    // most lines have no link - one scan instead of two
    if(text.find("http") == string::npos) {
        return domains;
    }
    for(size_t u = findUrl(text, 0); u != string::npos; u = findUrl(text, u+1)) {
        size_t b = text.find("://", u) + 3;
        size_t e = b;
        while(e < text.size()
              && (isalnum(static_cast<unsigned char>(text[e])) || text[e] == '.'
                  || text[e] == '-'))
            e++;
        string domain = stringToLower(text.substr(b, e-b));
        if(startsWith(domain, 0, "www.")) domain = domain.substr(4);
        if(!domain.empty()) domains.push_back(domain);
    }
    return domains;
}

vector<SemanticListItem> SemanticRules::listItems(const vector<string*>& description)
{
    vector<SemanticListItem> items{};
    bool inCode{false};
    for(const string* line:description) {
        if(startsWith(stringStrip(*line), 0, "```")) inCode = !inCode;
        if(inCode) continue;
        size_t indent = line->find_first_not_of(" \t");
        if(indent == string::npos) continue;
        // - [x] label
        const string& l = *line;
        bool item = indent + 6 <= l.size()
            && (l[indent] == '-' || l[indent] == '*' || l[indent] == '+')
            && l[indent + 1] == ' ' && l[indent + 2] == '[' && l[indent + 4] == ']'
            && (l[indent + 5] == ' ' || indent + 6 == l.size())
            && (l[indent + 3] == ' ' || l[indent + 3] == 'x' || l[indent + 3] == 'X');
        if(item) {
            SemanticListItem i{};
            i.box = l[indent+3]==' ' ? ' ' : 'x';
            i.indent = indent;
            string text = l.substr(indent+5);
            i.label = cleanLabel(text);
            i.domains = webDomains(text);
            if(!i.label.empty() || !i.domains.empty()) {
                if(i.label.empty()) i.label = i.domains[0];
                items.push_back(i);
            }
        } else if(
            !items.empty() && indent > items.back().indent
            && items.back().domains.empty())
        {
            // continuation line of the item above e.g. its shop link
            items.back().domains = webDomains(l);
        }
    }
    return items;
}

string SemanticRules::categorize(
    const string& label, const map<string, string>& keywords)
{
    if(keywords.empty()) {
        return string{};
    }
    string l = stringToLower(label);
    // book: Title
    size_t colon = l.find(':');
    if(colon != string::npos) {
        auto i = keywords.find(stringStrip(l.substr(0, colon)));
        if(i != keywords.end()) return i->second;
    }
    for(const string& w:words(l)) {
        auto i = keywords.find(w);
        if(i != keywords.end()) return i->second;
    }
    // multi-word keywords
    for(const auto& k:keywords) {
        if(k.first.find(' ') != string::npos && l.find(k.first) != string::npos)
            return k.second;
    }
    return string{};
}

void SemanticRules::termDocumentation(
    const vector<string*>& text, string& description, map<string, string>& values)
{
    description.clear();
    values.clear();
    bool comment{false};
    bool paragraphDone{false};
    for(const string* line:text) {
        // hints for the author: <!-- ... --> (may span lines)
        string l{};
        for(size_t i=0; i<line->size();) {
            size_t mark = line->find(comment ? "-->" : "<!--", i);
            if(!comment)
                l += line->substr(i, mark == string::npos ? string::npos : mark - i);
            if(mark == string::npos) break;
            i = mark + (comment ? 3 : 4);
            comment = !comment;
        }
        size_t start = l.find_first_not_of(" \t");
        if(start == string::npos) {
            paragraphDone |= !description.empty();
            continue;
        }
        l = l.substr(start, l.find_last_not_of(" \t") - start + 1);
        if((l[0] == '-' || l[0] == '*') && l.size() > 2 && l[1] == ' ') {
            size_t colon = l.find(':');
            if(colon != string::npos && colon > 2) {
                string value = l.substr(2, colon-2);
                value.erase(value.find_last_not_of(" `") + 1);
                value.erase(0, value.find_first_not_of(" `"));
                size_t d = l.find_first_not_of(' ', colon+1);
                if(!value.empty() && d != string::npos) values[value] = l.substr(d);
            }
            paragraphDone |= !description.empty();
        } else if(
            !paragraphDone
            && l[0] != '#'
            // legacy text of generated definitions says nothing
            && l.rfind("Defined automatically by the MindForger semantic", 0) != 0)
        {
            description += (description.empty() ? "" : " ") + l;
        }
    }
}

}
