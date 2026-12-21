/*
 cave_writer.cpp     MindForger thinking notebook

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
#include "cave_writer.h"

#include <algorithm>

namespace m8r {

using namespace std;

string CaveWriter::formatValue(const string& value)
{
    if(value.size() >= 2 && value.front()=='`' && value.back()=='`') {
        return value;
    }
    bool quote = value.empty()
        || value.find_first_of("@#;\"") != string::npos
        || value.back()=='!'
        || value.front()==' ' || value.back()==' ';
    if(!quote) {
        return value;
    }
    return value.find('"') == string::npos ? "\"" + value + "\"" : "`" + value + "`";
}

string CaveWriter::toValueAndQualifiers(const CaveClaim& claim)
{
    string s = formatValue(claim.value);
    for(const string& c:claim.contexts) s += " @" + c;
    for(const string& t:claim.tags) s += " #" + t;
    if(claim.confidence != CAVE_CONFIDENCE_UNSPECIFIED) s += " @ " + to_string(claim.confidence) + "%";
    if(claim.important) s += " !";
    if(!claim.comment.empty()) s += " ; " + claim.comment;
    return s;
}

string CaveWriter::toPayload(const CaveClaim& claim)
{
    string s = claim.isAttribute() ? string{} : claim.verb + " ";
    if(claim.negated) s += "NOT ";
    if(claim.isAttribute()) s += claim.key + ": ";
    return s + toValueAndQualifiers(claim);
}

string CaveWriter::toLine(const string& subject, const CaveClaim& claim)
{
    string s = subject + " " + claim.verb + " ";
    if(claim.negated) s += "NOT ";
    if(claim.isAttribute()) s += claim.key + ": ";
    return s + toValueAndQualifiers(claim);
}

void CaveWriter::appendClaim(const string& prefix, const CaveClaim& claim, const string& body, string& out)
{
    for(const string& c:claim.before) out += prefix + c + "\n";
    out += prefix + body + "\n";
    for(const string& a:claim.after) out += a + "\n";
}

string CaveWriter::to(const vector<SemanticFrame>& frames)
{
    string out{HEADER};
    out += "\n";

    for(const SemanticFrame& frame:frames) {
        if(frame.subject.empty()) {
            if(!frame.opaque.empty()) {
                out += "\n";
                for(const string& line:frame.opaque) out += line + "\n";
            }
            continue;
        }
        if(!frame.hasContent()) {
            continue;
        }

        out += "\n";
        // IS claims first
        for(const CaveClaim& c:frame.claims) {
            if(c.verb == CAVE_VERB_IS) appendClaim("", c, toLine(frame.subject, c), out);
        }
        // attributes - simple ones in the prefix block, the rest as lines
        vector<const CaveClaim*> block{};
        for(const CaveClaim& c:frame.claims) {
            if(c.isAttribute() && !c.negated && c.after.empty()) block.push_back(&c);
        }
        if(block.size() >= 2) {
            out += frame.subject + " " + CAVE_VERB_HAS + "\n";
            for(const CaveClaim* c:block) appendClaim(INDENT, *c, toPayload(*c), out);
        } else {
            block.clear();
        }
        for(const CaveClaim& c:frame.claims) {
            if(c.isAttribute() && find(block.begin(), block.end(), &c) == block.end()) {
                appendClaim("", c, toLine(frame.subject, c), out);
            }
        }
        // other relationships
        for(const CaveClaim& c:frame.claims) {
            if(!c.isAttribute() && c.verb != CAVE_VERB_IS) appendClaim("", c, toLine(frame.subject, c), out);
        }
        for(const string& line:frame.opaque) out += line + "\n";
    }
    return out;
}

}
