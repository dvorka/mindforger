/*
 semantic_index_test.cpp     MindForger thinking notebook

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
#include <random>

#include "semantic_test_utils.h"

#include "../../../src/representations/cave/cave_writer.h"

/*
 * Index of semantic memory: a refresh after a change of one Notebook gives the same
 * result as the index made from scratch
 */

namespace {

/**
 * @brief Everything what the index says about the repository.
 */
string dump(Mind& mind)
{
    Semantics& semantics = mind.remind().getSemantics();
    string s{};
    auto add = [&s](const vector<SemanticRow>& rows, const char* what) {
        for(const SemanticRow& r:rows) {
            s += string{"  "} + what + CaveWriter::toPayload(r.claim);
            if(r.target.isValid()) s += " > " + r.target.getName();
            s += "\n";
        }
    };
    for(Outline* o:mind.getOutlines()) {
        vector<SemanticTarget> things{SemanticTarget::of(o)};
        for(Note* n:o->getNotes()) things.push_back(SemanticTarget::of(n));
        for(const SemanticTarget& t:things) {
            s += semantics.getId(t) + " " + t.getName() + "\n";
            add(semantics.getSystemRows(t, true), "attribute ");
            add(semantics.getSystemRows(t, false), "relationship ");
            add(semantics.getIncomingRows(t), "incoming ");
        }
    }
    for(const SemanticEntity& e:semantics.getEntities())
        s += e.id + "=" + e.name + "\n";
    for(const auto& c:semantics.getVocabulary().getClasses()) s += c.first + "\n";
    for(const SemanticFact& f:semantics.getFacts())
        s += f.subject + " " + f.verb + " " + f.key + ": " + f.value + "\n";
    return s;
}

unique_ptr<Mind> learnNotebooks(size_t notebooks)
{
    createRepository();
    for(size_t i=0; i<notebooks; i++) {
        const string id = std::to_string(i);
        stringToFile(
            REPOSITORY_DIR + "/memory/n" + id + ".md",
            "# Notebook " + id + "\n\n## Alpha\nText.\n\n## Beta\n"
            "See [x](ml.md#rmse).\n"
            "\n### Gamma\nText.\n\n## Delta\nText.\n");
    }
    return learnRepository();
}

} // anonymous namespace

TEST(CaveTestCase, IndexOfChangedNotebookIsTheSameAsTheWholeOne)
{
    // GIVEN Notebooks whose Notes link each other and have the same names
    unique_ptr<Mind> mind = learnNotebooks(6);
    Semantics& semantics = mind->remind().getSemantics();
    dump(*mind);
    mt19937 random{1630};
    auto any = [&random](size_t size) { return random() % size; };
    const vector<string> names{"Alpha", "Beta", "RMSE", "Nový název", "Omega"};
    const vector<string> anchors{"", "#alpha", "#beta", "#rmse", "#omega", "#gone"};

    for(int step=0; step<150; step++) {
        // WHEN one Notebook is changed and saved
        vector<Outline*> outlines{};
        for(Outline* o:mind->getOutlines()) if(!o->isOntology()) outlines.push_back(o);
        Outline* o = outlines[any(outlines.size())];
        if(!o->getNotesCount()) continue;
        Note* n = o->getNotes()[any(o->getNotesCount())];
        Outline* other = outlines[any(outlines.size())];
        string what{};
        switch(any(6)) {
        case 0:
            what = "rename";
            n->setName(names[any(names.size())]);
            break;
        case 1: {
            what = "link";
            const string file = other->getKey().substr(other->getKey().rfind('/') + 1);
            vector<string*> text{new string{
                "[a](" + file + anchors[any(anchors.size())] + ") [b](https://www.a"
                + std::to_string(any(3)) + ".com)"}};
            n->setDescription(text);
            break;
        }
        case 2:
            what = "claims";
            for(Outline* c:semantics.commit(
                SemanticTarget::of(n),
                {CaveClaim::attribute("price", std::to_string(any(9))),
                 CaveClaim::relationship("IS", any(2) ? "metric" : "agent"),
                 CaveClaim::relationship(
                     "USES", semantics.getId(SemanticTarget::of(other)))}))
            {
                mind->remind().remember(c);
            }
            break;
        case 3:
            what = "delete";
            if(o->getNotesCount() > 2) o->forgetNote(n);
            break;
        case 4:
            what = "anchor";
            for(Outline* c:semantics.classifyChildren(n, "animal"))
                mind->remind().remember(c);
            break;
        default:
            what = "nothing";
        }
        mind->remind().remember(o);

        // THEN the index is the same as the one made from scratch
        const string changed = dump(*mind);
        semantics.invalidate();
        ASSERT_EQ(dump(*mind), changed) << "step " << step << ": " << what;
        // the next step starts w/ an index which was not made from scratch
        semantics.invalidate(o);
    }
}

TEST(CaveTestCase, IndexForgetsNotesDeletedElsewhere)
{
    // GIVEN Notes which link a Note of another Notebook
    unique_ptr<Mind> mind = learnNotebooks(2);
    Semantics& semantics = mind->remind().getSemantics();
    Outline* ml = outlineByKey(*mind, ML_MD);
    Outline* notebook = outlineByKey(*mind, REPOSITORY_DIR + "/memory/n0.md");
    Outline* another = outlineByKey(*mind, REPOSITORY_DIR + "/memory/n1.md");
    Note* beta = noteNamed(notebook, "Beta");
    dump(*mind);

    // WHEN the Note is deleted, but another Notebook is saved
    ml->forgetNote(noteNamed(ml, "RMSE"));
    another->getNotes()[0]->setName("Renamed");
    mind->remind().remember(another);

    // THEN its link is broken
    bool isBroken{false};
    for(const SemanticRow& r:semantics.getSystemRows(SemanticTarget::of(beta), true))
        isBroken |= r.claim.key == Semantics::KEY_BROKEN_LINK;
    EXPECT_TRUE(isBroken);
}
