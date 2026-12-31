/*
 semantic_ner.cpp     MindForger thinking notebook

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
#include "semantic_ner.h"

#include <algorithm>

#include "cave_id.h"
#include "../../gear/string_utils.h"

namespace m8r {

using namespace std;

// C++14: definitions of ODR-used static constexpr members
constexpr size_t SemanticNer::PART_CHARS;
constexpr size_t SemanticNer::CONTEXT_CHARS;
constexpr const char* SemanticNer::SOURCE_KNOWN;

namespace {

constexpr size_t MIN_NAME_CHARS = 2;
constexpr size_t MAX_ID_NAME_CHARS = 64;

/**
 * @brief Word of a text: position and its form w/o case and diacritics.
 */
struct Word
{
    size_t begin;
    size_t end;
    string folded;
};

/**
 * @brief Length of a separator at the position, 0 if a word is there.
 */
size_t separatorLength(const string& s, size_t i)
{
    if(!isWordByte(s[i])) {
        return 1;
    }
    // UTF-8 spaces, dashes and quotes: U+00A0-U+00BF, U+2000-U+203F
    const auto byte = [&s](size_t k) {
        return k < s.size() ? static_cast<unsigned char>(s[k]) : 0;
    };
    if(byte(i) == 0xC2) return 2;
    return byte(i) == 0xE2 && byte(i+1) == 0x80 ? 3 : 0;
}

string fold(const string& s)
{
    return stringToLower(CaveId::withoutDiacritics(s));
}

vector<Word> wordsOf(const string& s)
{
    vector<Word> words{};
    for(size_t i=0; i<s.size();) {
        if(const size_t separator = separatorLength(s, i)) {
            i += separator;
            continue;
        }
        const size_t begin = i;
        while(i < s.size() && !separatorLength(s, i)) i++;
        words.push_back(Word{begin, i, fold(s.substr(begin, i-begin))});
    }
    return words;
}

vector<string> foldedWords(const string& s)
{
    vector<string> words{};
    for(const Word& w:wordsOf(s)) words.push_back(w.folded);
    return words;
}

/**
 * @brief The same names: case, diacritics and punctuation do not matter.
 */
string nameKey(const string& name)
{
    string key{};
    for(const string& w:foldedWords(name)) key += (key.empty() ? "" : " ") + w;
    return key;
}

bool isAscii(const string& s)
{
    return all_of(s.begin(), s.end(), [](char c) {
        return static_cast<unsigned char>(c) < 0x80;
    });
}

bool startsWith(
    const vector<Word>& text, size_t at, const vector<string>& words)
{
    if(words.empty() || at + words.size() > text.size()) {
        return false;
    }
    for(size_t i=0; i<words.size(); i++) {
        if(text[at + i].folded != words[i]) return false;
    }
    return true;
}

/**
 * @brief Name as it is written in the text, empty if the text does not have it.
 */
string findInText(const string& text, const string& name)
{
    const vector<string> words = foldedWords(name);
    const vector<Word> textWords = wordsOf(text);
    for(size_t i=0; i<textWords.size(); i++) {
        if(startsWith(textWords, i, words)) {
            const size_t begin = textWords[i].begin;
            return text.substr(begin, textWords[i + words.size() - 1].end - begin);
        }
    }
    // languages which do not separate words by spaces
    return !words.empty() && !isAscii(fold(name)) && text.find(name) != string::npos
        ? name : string{};
}

string contextOf(const string& text, const string& words)
{
    const size_t at = text.find(words);
    if(at == string::npos) {
        return string{};
    }
    const size_t newLine = at ? text.rfind('\n', at - 1) : string::npos;
    size_t begin = newLine == string::npos ? 0 : newLine + 1;
    // a paragraph might be one long line
    if(at - begin > SemanticNer::CONTEXT_CHARS / 2) {
        begin = at - SemanticNer::CONTEXT_CHARS / 2;
        // the first word is not complete
        while(begin < at && separatorLength(text, begin) == 0) begin++;
    }
    const size_t end = text.find('\n', at);
    return utf8Prefix(
        text.substr(begin, end == string::npos ? end : end - begin),
        max(SemanticNer::CONTEXT_CHARS, at - begin + words.size()));
}

template<class T>
void addUnique(vector<T>& v, const T& item)
{
    if(find(v.begin(), v.end(), item) == v.end()) v.push_back(item);
}

} // anonymous namespace

SemanticNer::SemanticNer(Semantics& semantics, const vector<string>& classes)
    : semantics(semantics),
      classes(classes)
{
    for(const string& c:classes) {
        instances[c] = semantics.getInstances(c);
        for(const auto& i:instances[c]) {
            for(const string& name:i.second) {
                const vector<string> words = foldedWords(name);
                if(words.empty() || nameKey(name).size() < MIN_NAME_CHARS) continue;
                const char first = name[wordsOf(name)[0].begin];
                knownNames[words[0]].push_back(
                    KnownName{words, first >= 'A' && first <= 'Z', i.first, c});
            }
        }
    }
    for(auto& k:knownNames) {
        stable_sort(
            k.second.begin(), k.second.end(),
            [](const KnownName& a, const KnownName& b) {
                return a.words.size() > b.words.size();
            });
    }
    for(const SemanticEntity& e:semantics.getEntities()) {
        if(CaveId::isClassId(e.id)) continue;
        if(!e.target.isValid()) {
            freeEntities.insert(e.id);
        } else if(!e.target.outline->isOntology()
                  && !(e.target.isNote() && e.target.note->isShortcut()))
        {
            namedTargets[nameKey(e.name)].push_back(e.id);
        }
    }
}

vector<NerPart> SemanticNer::split(const vector<SemanticTarget>& targets)
{
    vector<NerPart> parts{};
    for(const SemanticTarget& t:targets) {
        const string title = t.getName() + "\n";
        string text = title;
        auto flush = [&]() {
            if(text.size() > title.size()) parts.push_back(NerPart{t, text});
            text = title;
        };
        for(const string* line:t.isNote() ? t.note->getDescription()
                                          : t.outline->getDescription())
        {
            if(text.size() + line->size() > PART_CHARS) flush();
            string rest = *line;
            while(rest.size() > PART_CHARS) {
                // do not cut a name in two
                string part = utf8Prefix(rest, PART_CHARS);
                if(part.empty()) part = rest.substr(0, PART_CHARS);
                const size_t space = part.rfind(' ');
                if(space != string::npos && space > 0) part.resize(space);
                text += part;
                flush();
                rest.erase(0, part.size());
            }
            text += rest + "\n";
        }
        // the name itself might be about somebody
        if(parts.empty() || parts.back().target != t || text.size() > title.size()) {
            parts.push_back(NerPart{t, text});
        }
    }
    return parts;
}

void SemanticNer::findKnown(const NerPart& part)
{
    const vector<Word> text = wordsOf(part.text);
    for(size_t i=0; i<text.size();) {
        size_t length{0};
        // more things might have the name
        NerEntity entity{};
        auto names = knownNames.find(text[i].folded);
        if(names != knownNames.end()) {
            const char first = part.text[text[i].begin];
            for(const KnownName& n:names->second) {
                // the longest name wins: Petr Novak is not Petr
                if(length && n.words.size() < length) break;
                if(!isInScope(n.id, n.clazz, part.target.outline)
                   || (n.capitalized && first >= 'a' && first <= 'z')
                   || !startsWith(text, i, n.words))
                {
                    continue;
                }
                length = n.words.size();
                if(entity.clazz.empty()) entity.clazz = n.clazz;
                addUnique(entity.candidates, n.id);
            }
        }
        if(length) {
            const size_t begin = text[i].begin;
            const string words =
                part.text.substr(begin, text[i + length - 1].end - begin);
            const bool single = entity.candidates.size() == 1;
            if(single) entity.id = entity.candidates[0];
            entity.name =
                single ? instances[entity.clazz][entity.id].front() : words;
            entity.newId =
                newEntityId(entity.name, entity.clazz, part.target.outline);
            // a known entity has the ID already
            if(freeEntities.count(entity.newId)) entity.newId.clear();
            addMention(entity, part, words, SOURCE_KNOWN);
        }
        i += max<size_t>(length, 1);
    }
}

void SemanticNer::add(
    const NerPart& part, const vector<NerFound>& found, const string& source)
{
    for(const NerFound& f:found) {
        // never trust the model
        if(find(classes.begin(), classes.end(), f.clazz) == classes.end()) continue;
        const string words = findInText(part.text, f.words);
        if(words.empty()) continue;
        NerEntity entity{};
        entity.name = nameKey(f.name).empty() ? words : f.name;
        if(nameKey(entity.name).size() < MIN_NAME_CHARS) continue;
        entity.clazz = f.clazz;
        identify(entity, words, part.target.outline);
        addMention(entity, part, words, source);
    }
}

void SemanticNer::identify(
    NerEntity& entity, const string& otherName, const Outline* outline) const
{
    entity.candidates.clear();
    entity.id.clear();
    entity.newId = newEntityId(entity.name, entity.clazz, outline);
    for(const string& name:{entity.name, otherName}) {
        const string key = nameKey(name);
        if(key.empty() || !entity.candidates.empty()) continue;
        // instances are more likely than things which only have the same name
        auto known = instances.find(entity.clazz);
        if(known != instances.end()) {
            for(const auto& i:known->second) {
                if(!isInScope(i.first, entity.clazz, outline)) continue;
                for(const string& n:i.second)
                    if(nameKey(n) == key) addUnique(entity.candidates, i.first);
            }
        }
        auto named = namedTargets.find(key);
        if(entity.candidates.empty() && named != namedTargets.end()) {
            for(const string& id:named->second) {
                if(isInScope(id, entity.clazz, outline))
                    entity.candidates.push_back(id);
            }
        }
    }
    // a known entity, but not of the class
    if(freeEntities.count(entity.newId)) {
        addUnique(entity.candidates, entity.newId);
        entity.newId.clear();
    }
    if(entity.candidates.empty()) {
        entity.id = entity.newId;
    } else if(entity.candidates.size() == 1) {
        entity.id = entity.candidates[0];
    }
}

void SemanticNer::rename(NerEntity& entity, const string& name) const
{
    if(!nameKey(name).empty()) {
        entity.name = name;
        identify(
            entity, string{},
            entity.mentions.empty() ? nullptr : entity.mentions[0].target.outline);
    }
}

string SemanticNer::newEntityId(
    const string& name, const string& clazz, const Outline* outline) const
{
    string s = CaveId::slug(name, MAX_ID_NAME_CHARS);
    // slug has Latin letters only: names in other scripts would have the same ID
    if(!isAscii(nameKey(name))) {
        s = (s == CaveId::slug("") ? string{}
                                   : s + CaveId::COLLISION_SEPARATOR)
            + CaveId::crockfordHash(nameKey(name));
    }
    // every Notebook has its own Ingest data
    if(outline && semantics.getVocabulary().isPerNotebook(clazz)) {
        s = semantics.getId(SemanticTarget::of(const_cast<Outline*>(outline))) + "-"
            + s;
    }
    // person.md exists: person/alice would be its Note
    string prefix = clazz;
    replace(prefix.begin(), prefix.end(), '/', '-');
    while(semantics.resolve(prefix).isValid() || semantics.isDangling(prefix)) {
        prefix += "-entity";
    }
    return prefix + "/" + s;
}

bool SemanticNer::isInScope(
    const string& id, const string& clazz, const Outline* outline) const
{
    return !semantics.getVocabulary().isPerNotebook(clazz)
        || semantics.isKnownIn(id, outline);
}

bool SemanticNer::isInstance(const string& id, const string& clazz) const
{
    auto i = instances.find(clazz);
    return i != instances.end() && i->second.count(id);
}

void SemanticNer::addMention(
    NerEntity entity, const NerPart& part, const string& words, const string& source)
{
    const vector<CaveClaim>& own = part.target.getFrame().claims;
    const vector<string> ids =
        entity.isDecided() ? vector<string>{entity.id} : entity.candidates;
    size_t rejected{0};
    for(const string& id:ids) {
        const CaveClaim mention =
            CaveClaim::relationship(Semantics::VERB_MENTIONS, id);
        for(const CaveClaim& c:own) {
            if(!c.isSameStatement(mention) || c.isSuggested()) continue;
            // decided already
            if(!c.negated) return;
            rejected++;
            break;
        }
        // N about Alice does not mention her
        if(semantics.resolve(id) == part.target) return;
    }
    if(rejected == ids.size()
       || (entity.isDecided()
           && semantics.isRejected(
               entity.id,
               CaveClaim::relationship(CAVE_VERB_IS, CaveId::classId(entity.clazz)))))
    {
        return;
    }

    auto known = find_if(
        entities.begin(), entities.end(), [&entity](const NerEntity& e) {
            return entity.isDecided()
                ? e.id == entity.id
                : !e.isDecided() && e.candidates == entity.candidates;
        });
    if(known == entities.end()) {
        entities.push_back(entity);
        known = entities.end() - 1;
    }
    auto mention = find_if(
        known->mentions.begin(), known->mentions.end(),
        [&part](const NerMention& m) { return m.target == part.target; });
    if(mention == known->mentions.end()) {
        known->mentions.push_back(
            NerMention{part.target, {}, contextOf(part.text, words), source});
        mention = known->mentions.end() - 1;
    }
    mention->words.insert(words);
}

set<Outline*> SemanticNer::save(
    const vector<NerEntity>& accepted, const vector<NerEntity>& rejected) const
{
    vector<SemanticStatement> statements{};
    auto claim = [&statements](
                     const string& subject, CaveClaim c, const NerMention& mention,
                     bool negated = false) {
        c.negated = negated;
        c.contexts.push_back(mention.source);
        statements.push_back(SemanticStatement{subject, c, mention.target.outline});
    };
    for(const NerEntity& e:rejected) {
        if(e.mentions.empty()) continue;
        if(e.isNew()) {
            // not a thing of the class in any O/N
            claim(
                e.id, CaveClaim::relationship(CAVE_VERB_IS, e.clazz),
                e.mentions.front(), true);
            continue;
        }
        const vector<string> ids = e.isDecided() ? vector<string>{e.id} : e.candidates;
        for(const NerMention& m:e.mentions) {
            for(const string& id:ids) {
                claim(
                    semantics.getId(m.target),
                    CaveClaim::relationship(Semantics::VERB_MENTIONS, id), m, true);
            }
        }
    }
    for(const NerEntity& e:accepted) {
        if(!e.isDecided() || e.mentions.empty()) continue;
        const NerMention& first = e.mentions.front();
        if(!isInstance(e.id, e.clazz)) {
            claim(e.id, CaveClaim::relationship(CAVE_VERB_IS, e.clazz), first);
        }
        if(e.isNew()) {
            // the ID has no diacritics and upper case letters
            claim(e.id, CaveClaim::attribute(Semantics::KEY_NAME, e.name), first);
        }
        for(const NerMention& m:e.mentions) {
            if(semantics.resolve(e.id) == m.target) continue;
            claim(
                semantics.getId(m.target),
                CaveClaim::relationship(Semantics::VERB_MENTIONS, e.id), m);
        }
    }
    return semantics.addClaims(statements);
}

}
