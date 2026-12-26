/*
 cave_parser.cpp     MindForger thinking notebook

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
#include "cave_parser.h"

#include <cctype>
#include <cmath>
#include <map>
#include <sstream>

#include "cave_writer.h"
#include "../../gear/string_utils.h"
#include "../../mind/semantics/cave_id.h"

namespace m8r {

using namespace std;

namespace {

bool isSpace(char c) { return c==' ' || c=='\t'; }

size_t skipSpaces(const string& s, size_t pos)
{
    while(pos < s.size() && isSpace(s[pos])) pos++;
    return pos;
}

size_t tokenEnd(const string& s, size_t pos)
{
    while(pos < s.size() && !isSpace(s[pos])) pos++;
    return pos;
}

string rtrim(const string& s)
{
    size_t e = s.size();
    while(e > 0 && (isSpace(s[e-1]) || s[e-1]=='\r')) e--;
    return s.substr(0, e);
}

/**
 * @brief CAVE qualifier verbs which create edges from the parent claim (not supported >
 * kept verbatim).
 */
bool isQualifierVerb(const string& token)
{
    return token=="WHEN" || token=="UNLESS" || token=="VIA" || token=="BECAUSE";
}

/**
 * @brief Verb of a claim - NOT is a negation of what follows.
 */
bool isClaimVerb(const string& token)
{
    return CaveId::isVerb(token) && !isQualifierVerb(token) && token!="NOT";
}

/**
 * @brief Is the token #rrggbb?
 */
bool isColor(const string& token)
{
    return token.size() == 7 && token[0] == '#'
        && token.find_first_not_of("0123456789abcdefABCDEF", 1) == string::npos;
}

bool isSubject(const string& token)
{
    return !token.empty() && token.find("=>") == string::npos && token[0] != ';'
        && token[0] != '@' && token[0] != '#' && token[0] != '?' && token[0] != '"'
        && token[0] != '`';
}

/**
 * @brief Position of the closing quote or npos - "" in a "quoted text" is a quote.
 */
size_t closingQuote(const string& s, size_t open)
{
    const char quote = s[open];
    size_t e = s.find(quote, open+1);
    while(quote == '"' && e != string::npos && e+1 < s.size() && s[e+1] == quote) {
        e = s.find(quote, e+2);
    }
    return e;
}

string unquote(const string& s)
{
    string value{};
    for(size_t i=0; i<s.size(); i++) {
        value += s[i];
        if(s[i] == '"') i++;
    }
    return value;
}

/**
 * @brief premises => conclusion - an arrow in a quoted value or in a comment is just a
 * text.
 */
bool isRule(const string& line)
{
    bool tokenStart{true};
    for(size_t i=0; i<line.size(); i++) {
        if(tokenStart && line[i] == ';') {
            return false;
        }
        if(tokenStart && (line[i] == '"' || line[i] == '`')) {
            size_t e = closingQuote(line, i);
            if(e != string::npos) i = e;
        } else if(line.compare(i, 2, "=>") == 0) {
            return true;
        }
        tokenStart = isSpace(line[i]);
    }
    return false;
}

string firstToken(const string& s)
{
    size_t b = skipSpaces(s, 0);
    return s.substr(b, tokenEnd(s, b) - b);
}

string afterFirstToken(const string& s)
{
    size_t b = skipSpaces(s, 0);
    return s.substr(skipSpaces(s, tokenEnd(s, b)));
}

} // anonymous namespace

bool CaveParser::parseQualifiers(const string& s, size_t pos, CaveClaim& claim)
{
    while((pos = skipSpaces(s, pos)) < s.size()) {
        if(s[pos] == ';') {
            size_t b = skipSpaces(s, pos+1);
            claim.comment = rtrim(s.substr(b));
            return true;
        }

        size_t e = tokenEnd(s, pos);
        string token = s.substr(pos, e-pos);
        if(token == "@") {
            // confidence: @ 90%
            size_t b = skipSpaces(s, e);
            size_t ee = tokenEnd(s, b);
            string number = s.substr(b, ee-b);
            if(number.empty() || number.back()!='%') {
                return false;
            }
            number.pop_back();
            double d{0};
            if(claim.confidence != CAVE_CONFIDENCE_UNSPECIFIED
               || number.empty() || stringToNumber(number, d) != number.size()
               || d < 0 || d > 100)
            {
                return false;
            }
            claim.confidence = static_cast<int>(lround(d));
            e = ee;
        } else if(token[0] == '@') {
            claim.contexts.push_back(token.substr(1));
        } else if(token[0] == '#') {
            claim.tags.push_back(token.substr(1));
        } else if(token == "!") {
            claim.important = true;
        } else {
            return false;
        }
        pos = e;
    }
    return true;
}

bool CaveParser::parseValueAndQualifiers(const string& s, size_t pos, CaveClaim& claim)
{
    pos = skipSpaces(s, pos);
    if(pos < s.size() && (s[pos]=='"' || s[pos]=='`')) {
        char quote = s[pos];
        size_t e = closingQuote(s, pos);
        if(e == string::npos) {
            return false;
        }
        // "natural language" is unquoted, `code` keeps backticks
        claim.value = quote == '"' ? unquote(s.substr(pos + 1, e - pos - 1))
                                   : s.substr(pos, e - pos + 1);
        return parseQualifiers(s, e+1, claim);
    }

    size_t start = pos, end = pos;
    // key: #rrggbb is a color - it cannot be a tag, because the value would be missing
    if(claim.isAttribute() && isColor(s.substr(pos, tokenEnd(s, pos)-pos))) {
        end = pos = tokenEnd(s, pos);
    }
    while((pos = skipSpaces(s, pos)) < s.size()) {
        size_t e = tokenEnd(s, pos);
        if(s[pos]=='@' || s[pos]=='#' || s[pos]==';' || (e-pos==1 && s[pos]=='!')) {
            break;
        }
        end = pos = e;
    }
    claim.value = s.substr(start, end-start);
    if(claim.value.empty()) {
        return false;
    }
    return parseQualifiers(s, end, claim);
}

bool CaveParser::parsePayload(const string& verb, const string& text, CaveClaim& claim)
{
    claim = CaveClaim{};
    claim.verb = verb;

    size_t pos = skipSpaces(text, 0);
    if(text.compare(pos, 4, "NOT ") == 0) {
        claim.negated = true;
        pos = skipSpaces(text, pos+4);
    }

    if(claim.isAttribute()) {
        size_t e = tokenEnd(text, pos);
        size_t colon = text.find(':', pos);
        if(colon != string::npos && colon < e) {
            // key: value (canonical) - key is a single token
            claim.key = text.substr(pos, colon-pos);
            pos = colon+1;
        } else {
            // legacy colonless form: key value
            claim.key = text.substr(pos, e-pos);
            pos = e;
        }
        if(claim.key.empty() || claim.key[0] == ';' || claim.key[0] == '@'
           || claim.key[0] == '#')
        {
            return false;
        }
    }

    return parseValueAndQualifiers(text, pos, claim);
}

bool CaveParser::parseClaim(const string& line, string& subject, CaveClaim& claim)
{
    if(isRule(line)) {
        return false;
    }
    subject = firstToken(line);
    string rest = afterFirstToken(line);
    string verb = firstToken(rest);
    if(!isSubject(subject) || !isClaimVerb(verb)) {
        return false;
    }
    return parsePayload(verb, afterFirstToken(rest), claim);
}

bool CaveParser::parseAttribute(const string& text, CaveClaim& claim)
{
    return parsePayload(CAVE_VERB_HAS, text, claim);
}

bool CaveParser::parseRelationship(const string& text, CaveClaim& claim)
{
    string verb = CaveId::normalizeVerb(firstToken(text));
    if(verb.empty() || verb == CAVE_VERB_HAS) {
        return false;
    }
    return parsePayload(verb, afterFirstToken(text), claim);
}

vector<SemanticFrame> CaveParser::parse(const string& text)
{
    // frame #0 is the header
    vector<SemanticFrame> frames(1);
    map<string,size_t> frameIndex{};
    size_t currentFrame{0};
    bool hasLastClaim{false};
    size_t lastFrame{0}, lastClaim{0};
    struct {
        bool active{false};
        // header w/o claims of its verb says nothing, but it must not be lost
        bool used{false};
        // the first pending comments are above the header, the others are below it
        size_t comments{0};
        string subject;
        string verb;
    } prefix;
    vector<string> pendingComments{};

    auto frameFor = [&](const string& subject) -> size_t {
        auto i = frameIndex.find(subject);
        if(i != frameIndex.end()) {
            return i->second;
        }
        frames.emplace_back();
        frames.back().subject = subject;
        frameIndex[subject] = frames.size()-1;
        return frames.size()-1;
    };
    auto flushComments = [&]() {
        for(const string& c:pendingComments) frames[currentFrame].opaque.push_back(c);
        pendingComments.clear();
        prefix.comments = 0;
    };
    auto addClaim = [&](const string& subject, CaveClaim& claim) {
        currentFrame = frameFor(subject);
        claim.before.swap(pendingComments);
        pendingComments.clear();
        prefix.comments = 0;
        frames[currentFrame].claims.push_back(claim);
        hasLastClaim = true;
        lastFrame = currentFrame;
        lastClaim = frames[currentFrame].claims.size()-1;
    };
    auto addOpaque = [&](const string& line) {
        flushComments();
        frames[currentFrame].opaque.push_back(line);
        // indented lines below belong to this line, not to the claim above it
        hasLastClaim = false;
    };

    auto keepUnusedPrefix = [&]() {
        if(prefix.active && !prefix.used) {
            currentFrame = frameFor(prefix.subject);
            const auto below =
                pendingComments.begin() + static_cast<long>(prefix.comments);
            vector<string> comments{below, pendingComments.end()};
            pendingComments.erase(below, pendingComments.end());
            addOpaque(prefix.subject + " " + prefix.verb);
            pendingComments.swap(comments);
            prefix.used = true;
        }
    };

    istringstream in{text};
    string raw;
    while(getline(in, raw)) {
        string line = rtrim(raw);
        if(line.empty()) {
            // blank line detaches the comment block - it becomes documentary
            flushComments();
            continue;
        }
        if(line.compare(0, string{CaveWriter::HEADER}.size(), CaveWriter::HEADER) == 0)
        {
            // header generated by MindForger is not content
            continue;
        }

        size_t indent = skipSpaces(line, 0);
        string content = line.substr(indent);
        if(content[0] == ';') {
            pendingComments.push_back(content);
            continue;
        }

        CaveClaim claim{};
        string token = firstToken(content);
        if(indent) {
            bool isContinuation = isClaimVerb(token);
            const bool rule = isRule(content);
            if(prefix.active) {
                if(!rule
                   && ((isContinuation
                        && parsePayload(token, afterFirstToken(content), claim))
                       || parsePayload(prefix.verb, content, claim)))
                {
                    addClaim(prefix.subject, claim);
                    prefix.used |= claim.verb == prefix.verb;
                    continue;
                }
                keepUnusedPrefix();
            }
            if(hasLastClaim) {
                string subject;
                if(!rule && isContinuation
                   && parsePayload(token, afterFirstToken(content), claim))
                {
                    addClaim(frames[lastFrame].subject, claim);
                } else if(
                    !isQualifierVerb(token) && parseClaim(content, subject, claim))
                {
                    addClaim(subject, claim);
                } else {
                    // e.g. WHEN qualifier > stays w/ the claim it qualifies
                    CaveClaim& parent = frames[lastFrame].claims[lastClaim];
                    for(const string& c:pendingComments)
                        parent.after.push_back(string(indent, ' ') + c);
                    pendingComments.clear();
                    parent.after.push_back(line);
                }
                continue;
            }
            addOpaque(line);
            continue;
        }

        // top level line
        keepUnusedPrefix();
        prefix.active = false;
        string rest = afterFirstToken(content);
        string verb = firstToken(rest);
        if(isSubject(token) && isClaimVerb(verb)
           && (afterFirstToken(rest).empty() || afterFirstToken(rest)[0] == ';'))
        {
            // prefix header: subject VERB
            if(!afterFirstToken(rest).empty())
                pendingComments.push_back(afterFirstToken(rest));
            prefix.active = true;
            prefix.used = false;
            prefix.comments = pendingComments.size();
            prefix.subject = token;
            prefix.verb = verb;
            currentFrame = frameFor(token);
            continue;
        }

        string subject;
        if(parseClaim(content, subject, claim)) {
            addClaim(subject, claim);
        } else {
            addOpaque(line);
        }
    }
    keepUnusedPrefix();
    flushComments();

    return frames;
}

}
