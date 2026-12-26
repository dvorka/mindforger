/*
 wikidata.cpp     MindForger thinking notebook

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
#include "wikidata.h"

#include <algorithm>
#include <set>

#include "../../gear/http_utils.h"
#include "../../gear/string_utils.h"
#include "../../representations/json/nlohmann/json.hpp"
#include "cave_id.h"

namespace m8r {

using namespace std;
using json = nlohmann::json;

namespace {

constexpr const char* API = "https://www.wikidata.org/w/api.php?format=json&action=";
// limit of the API
constexpr size_t LABELS_PER_REQUEST = 50;
constexpr int PRECISION_YEAR = 9;
constexpr int PRECISION_MONTH = 10;
constexpr int PRECISION_DAY = 11;

const string INSTANCE_OF{"P31"};
const string SUBCLASS_OF{"P279"};
// about pages of Wikimedia projects, not about the thing
const set<string> HOUSEKEEPING{
    "P910",  // topic's main category
    "P1151", // topic's main Wikimedia portal
    "P1343", // described by source
    "P1424", // topic has template
    "P5008", // on focus list of Wikimedia project
    "P5125", // Wikimedia outline
    "P6104", // maintained by WikiProject
    "P7084"  // related category
};

string text(const json& j, const char* key)
{
    return j.is_object() && j.contains(key) && j[key].is_string()
        ? j[key].get<string>()
        : string{};
}

/**
 * @brief Response w/ the member, null and an error if it is not there.
 */
json parse(const string& response, const char* member, string& error)
{
    const json j = json::parse(response, nullptr, false);
    if(j.is_object() && j.contains(member)) {
        return j[member];
    }
    error = j.is_object() && j.contains("error") ? text(j["error"], "info") : string{};
    if(error.empty()) error = "unexpected response";
    return json{};
}

/**
 * @brief +1952-03-11T00:00:00Z > 1952-03-11, 1952-03 or 1952, empty if it is not known
 * that well, or it is BC.
 */
string dateOf(const json& value)
{
    const string time = text(value, "time");
    const int precision =
        value.contains("precision") && value["precision"].is_number_integer()
        ? value["precision"].get<int>()
        : 0;
    if(time.empty() || time[0] != '+' || precision < PRECISION_YEAR
       || precision > PRECISION_DAY || time.find('T') != 11)
    {
        return string{};
    }
    return time.substr(
        1, precision == PRECISION_DAY ? 10 : precision == PRECISION_MONTH ? 7 : 4);
}

/**
 * @brief Claim w/ the thing or value of the statement, neither of them if it can't be
 * used.
 */
Wikidata::Claim claimOf(const string& property, const json& statement)
{
    Wikidata::Claim claim{property, "", "", ""};
    const json snak = statement.value("mainsnak", json::object());
    const string type = text(snak, "datatype");
    // unknown value, or no value
    if(!snak.contains("datavalue") || !snak["datavalue"].contains("value")) {
        return claim;
    }
    const json& value = snak["datavalue"]["value"];
    if(type == "wikibase-item") {
        claim.item = text(value, "id");
    } else if(type == "url") {
        claim.value = value.is_string() ? value.get<string>() : string{};
    } else if(type == "time" && value.is_object()) {
        claim.value = dateOf(value);
    } else if(type == "quantity") {
        claim.value = text(value, "amount");
        if(!claim.value.empty() && claim.value[0] == '+') claim.value.erase(0, 1);
        // http://www.wikidata.org/entity/Q11573, or 1
        const string unit = text(value, "unit");
        const size_t id = unit.rfind("/Q");
        if(id != string::npos) claim.unit = unit.substr(id + 1);
    }
    return claim;
}

} // anonymous namespace

string Wikidata::searchText(const string& noteName)
{
    const size_t colon = noteName.find(": ");
    const string name =
        colon == string::npos ? noteName : stringStrip(noteName.substr(colon + 2));
    return name.empty() ? noteName : name;
}

string Wikidata::searchUrl(const string& text)
{
    return string{API} + "wbsearchentities&type=item&limit=20&language=en&uselang=en"
        + "&search=" + urlEncode(text);
}

vector<Wikidata::Item> Wikidata::parseItems(const string& response, string& error)
{
    vector<Item> items{};
    for(const json& i:parse(response, "search", error)) {
        const string id = text(i, "id");
        if(!id.empty())
            items.push_back(Item{id, text(i, "label"), text(i, "description")});
    }
    return items;
}

string Wikidata::claimsUrl(const string& item)
{
    return string{API} + "wbgetentities&props=claims&ids=" + urlEncode(item);
}

vector<Wikidata::Claim> Wikidata::parseClaims(const string& response, string& error)
{
    vector<Claim> claims{};
    const json entities = parse(response, "entities", error);
    // a merged item is returned under its new ID
    if(!entities.is_object() || entities.empty() || !entities.begin()->is_object()) {
        return claims;
    }
    const json properties = entities.begin()->value("claims", json::object());
    if(!properties.is_object()) {
        // [] if there is none
        return claims;
    }
    for(const auto& p:properties.items()) {
        if(HOUSEKEEPING.count(p.key()) || !p.value().is_array()) continue;
        // preferred statements replace the others
        bool preferred{false};
        for(const json& s:p.value()) preferred |= text(s, "rank") == "preferred";
        for(const json& s:p.value()) {
            if(!s.is_object()
               || text(s, "rank") != (preferred ? "preferred" : "normal"))
            {
                continue;
            }
            const Claim c = claimOf(p.key(), s);
            if(!c.item.empty() || !c.value.empty()) claims.push_back(c);
        }
    }
    // what the thing is goes first
    stable_partition(claims.begin(), claims.end(), [](const Claim& c) {
        return c.property == INSTANCE_OF || c.property == SUBCLASS_OF;
    });
    if(claims.size() > MAX_CLAIMS) claims.resize(MAX_CLAIMS);
    return claims;
}

vector<string> Wikidata::labelsUrls(const vector<Claim>& claims)
{
    set<string> ids{};
    for(const Claim& c:claims) {
        for(const string& id:{c.property, c.item, c.unit})
            if(!id.empty()) ids.insert(id);
    }
    vector<string> urls{};
    size_t count{0};
    for(const string& id:ids) {
        if(count++ % LABELS_PER_REQUEST) {
            urls.back() += "%7C" + urlEncode(id);
        } else {
            // mul: names which are the same in all languages
            urls.push_back(
                string{API} + "wbgetentities&props=labels&languages=en%7Cmul&ids="
                + urlEncode(id));
        }
    }
    return urls;
}

void Wikidata::parseLabels(
    const string& response, map<string,string>& labels, string& error)
{
    const json entities = parse(response, "entities", error);
    if(!entities.is_object()) {
        return;
    }
    for(const auto& e:entities.items()) {
        if(!e.value().is_object()) continue;
        const json names = e.value().value("labels", json::object());
        for(const char* language:{"en", "mul"}) {
            const string name =
                names.is_object() && names.contains(language)
                    ? text(names[language], "value") : string{};
            // the first one is kept
            if(!name.empty()) labels.emplace(e.key(), name);
        }
    }
}

Outline* Wikidata::suggest(
    Semantics& semantics,
    const SemanticTarget& target,
    const string& item,
    const vector<Claim>& claims,
    const map<string,string>& labels)
{
    const string subject = semantics.getId(target);
    const bool isClass =
        target.isNote() && !semantics.getDefinedClass(target.note).empty();
    auto label = [&labels](const string& id) {
        auto l = labels.find(id);
        return l == labels.end() ? string{} : l->second;
    };

    vector<CaveClaim> suggested{};
    for(const Claim& c:claims) {
        CaveClaim claim{};
        const string property = label(c.property);
        if(c.property == INSTANCE_OF || c.property == SUBCLASS_OF) {
            // N about a volcano says that it IS a mountain, class EXTENDS its parent
            if(isClass && c.property == INSTANCE_OF) continue;
            const string clazz = CaveId::slug(label(c.item));
            if(clazz.empty()) continue;
            claim = CaveClaim::relationship(
                isClass ? Semantics::VERB_EXTENDS : CAVE_VERB_IS,
                CaveId::classId(clazz));
        } else if(!c.item.empty()) {
            // Notebook or Note w/ the name, or a free entity
            const string name = label(c.item);
            const string known = semantics.canonical(name);
            const string object = known == name ? CaveId::slug(name) : known;
            const string verb = CaveId::normalizeVerb(property);
            if(object.empty() || object == subject || !CaveId::isVerb(verb)
               || verb == CAVE_VERB_HAS)
            {
                continue;
            }
            claim = CaveClaim::relationship(verb, object);
        } else {
            const string key = CaveId::normalizeKey(property);
            const string unit = label(c.unit);
            if(key.empty() || (!c.unit.empty() && unit.empty())) continue;
            claim = CaveClaim::attribute(
                key, unit.empty() ? c.value : c.value + " " + unit);
        }
        claim.contexts.push_back("src:wikidata-" + item);
        suggested.push_back(claim);
    }
    return semantics.suggest(subject, suggested, target.outline);
}

}
