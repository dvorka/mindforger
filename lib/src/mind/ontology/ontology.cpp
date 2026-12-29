/*
 ontology.cpp     MindForger thinking notebook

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
#include "ontology.h"

namespace m8r {

using namespace std;

string Ontology::KEY_THING = string("Thing");
string Ontology::KEY_TAXONOMY_RELATIONSHIP_TYPES = string("RelationshipTypes");
string Ontology::KEY_TAXONOMY_TAGS = string("Tags");

Ontology::Ontology()
    : thing(KEY_THING, Clazz::ROOT_CLASS),
      colorPalette{}
{
    // color palette
    colorPalette.findOrCreate(0xE2,0x7D,0x60);
    colorPalette.findOrCreate(0xE8,0xA8,0x7C);
    colorPalette.findOrCreate(0xC3,0x8D,0x9E);
    colorPalette.findOrCreate(0x41,0xB3,0xA3);
    colorPalette.findOrCreate(0x24,0x25,0x82);
    colorPalette.findOrCreate(0xF6,0x4C,0x72);
    colorPalette.findOrCreate(0x99,0x73,0x8E);
    colorPalette.findOrCreate(0x8D,0x87,0x41);
    colorPalette.findOrCreate(0x65,0x9D,0xBD);
    colorPalette.findOrCreate(0xDA,0xAD,0x86);
    colorPalette.findOrCreate(0xBC,0x98,0x6A);
    colorPalette.findOrCreate(0x5C,0xDB,0x95);
    colorPalette.findOrCreate(0x8E,0xE4,0xAF);
    colorPalette.findOrCreate(0xFC,0x44,0x45);
    colorPalette.findOrCreate(0x3F,0xEE,0xE6);
    colorPalette.findOrCreate(0x97,0xCA,0xEF);
    colorPalette.findOrCreate(0x64,0x48,0x5C);
    colorPalette.findOrCreate(0x50,0x1B,0x1D);
    colorPalette.findOrCreate(0x2E,0x11,0x14);
    colorPalette.findOrCreate(0x83,0x67,0x7B);
    colorPalette.findOrCreate(0xD7,0x99,0x22);
    //colorPalette.findOrCreate(0x,0x,0x);

    // taxonomy: tags
    tagTaxonomy.setName(KEY_TAXONOMY_TAGS);
    tagTaxonomy.setIsA(&thing);
    tagTaxonomy.add(Tag::KeyCool(), new Tag{Tag::KeyCool(), &tagTaxonomy, Color::MF_BLUE()});
    tagTaxonomy.add(Tag::KeyImportant(), new Tag{Tag::KeyImportant(), &tagTaxonomy, Color::MF_RED()});
    tagTaxonomy.add(Tag::KeyLater(), new Tag{Tag::KeyLater(), &tagTaxonomy, Color::MF_PURPLE()});
    tagTaxonomy.add(Tag::KeyObsolete(), new Tag{Tag::KeyObsolete(), &tagTaxonomy, Color::MF_GRAY()});
    tagTaxonomy.add(Tag::KeyPersonal(), new Tag{Tag::KeyPersonal(), &tagTaxonomy, Color::MF_GREEN()});
    tagTaxonomy.add(Tag::KeyProblem(), new Tag{Tag::KeyProblem(), &tagTaxonomy, Color::MF_BLACK()});
    tagTaxonomy.add(Tag::KeyTodo(), new Tag{Tag::KeyTodo(), &tagTaxonomy, Color::MF_YELLOW()});
    tagTaxonomy.add(Tag::KeyWip(), new Tag{Tag::KeyWip(), &tagTaxonomy, Color::MF_ORANGE()});
    tagTaxonomy.add(Tag::KeyDone(), new Tag{Tag::KeyDone(), &tagTaxonomy, Color::MF_GREEN()});
    tagTaxonomy.add(Tag::KeyP2(), new Tag{Tag::KeyP2(), &tagTaxonomy, Color::PINK()});
    tagTaxonomy.add(Tag::KeyP1(), new Tag{Tag::KeyP1(), &tagTaxonomy, Color::MF_RED()});
    tagTaxonomy.add(Tag::KeyP0(), new Tag{Tag::KeyP0(), &tagTaxonomy, Color::RED()});
    // knowledge type
    tagTaxonomy.add(Tag::KeyWhat(), new Tag{Tag::KeyWhat(), &tagTaxonomy, Color::MF_TURQUOISE()});
    tagTaxonomy.add(Tag::KeyHow(), new Tag{Tag::KeyHow(), &tagTaxonomy, Color::MF_TURQUOISE()});
    tagTaxonomy.add(Tag::KeyWhy(), new Tag{Tag::KeyWhy(), &tagTaxonomy, Color::MF_TURQUOISE()});
    tagTaxonomy.add(Tag::KeyWhere(), new Tag{Tag::KeyWhere(), &tagTaxonomy, Color::MF_TURQUOISE()});
    tagTaxonomy.add(Tag::KeyWho(), new Tag{Tag::KeyWho(), &tagTaxonomy, Color::MF_TURQUOISE()});
    // features
    tagTaxonomy.add(Tag::KeyMindForgerHome(), new Tag{Tag::KeyMindForgerHome(), &tagTaxonomy, Color::MF_BLUE()});
    tagTaxonomy.add(
        Tag::KeyMindForgerOntology(),
        new Tag{Tag::KeyMindForgerOntology(), &tagTaxonomy, Color::MF_BLUE()});
    taxonomies[tagTaxonomy.getName()] = &tagTaxonomy;

    // relationship types
    RELATIONSHIP_TYPE_IS_A = new RelationshipType(
        RelationshipType::KeyIsA(), &relationshipTypeTaxonomy, Color::MF_GREEN());
    RELATIONSHIP_TYPE_IS_A->setReflexive(true);
    RELATIONSHIP_TYPE_IS_A->setTransitive(true);
    RELATIONSHIP_TYPE_SAME_AS = new RelationshipType(
        RelationshipType::KeySameAs(), &relationshipTypeTaxonomy, Color::MF_GREEN());
    RELATIONSHIP_TYPE_SAME_AS->setReflexive(true);
    RELATIONSHIP_TYPE_SAME_AS->setTransitive(true);
    RELATIONSHIP_TYPE_SAME_AS->setSymetric(true);
    RELATIONSHIP_TYPE_OPPOSITE_OF = new RelationshipType(
        RelationshipType::KeyOppositeOf(),
        &relationshipTypeTaxonomy,
        Color::MF_GREEN());
    RELATIONSHIP_TYPE_OPPOSITE_OF->setTransitive(true);
    RELATIONSHIP_TYPE_DEPENDS_ON = new RelationshipType(
        RelationshipType::KeyDependsOn(), &relationshipTypeTaxonomy, Color::MF_GREEN());
    RELATIONSHIP_TYPE_DEPENDS_ON->setTransitive(true);

    relationshipTypeTaxonomy.setName(KEY_TAXONOMY_RELATIONSHIP_TYPES);
    relationshipTypeTaxonomy.setIsA(&thing);
    relationshipTypeTaxonomy.add(RelationshipType::KeyIsA(), RELATIONSHIP_TYPE_IS_A);
    relationshipTypeTaxonomy.add(RelationshipType::KeySameAs(), RELATIONSHIP_TYPE_SAME_AS);
    relationshipTypeTaxonomy.add(RelationshipType::KeyOppositeOf(), RELATIONSHIP_TYPE_OPPOSITE_OF);
    relationshipTypeTaxonomy.add(RelationshipType::KeyDependsOn(), RELATIONSHIP_TYPE_DEPENDS_ON);
}

Ontology::~Ontology()
{
    if(!tagTaxonomy.empty()) {
        for(auto& t:tagTaxonomy.getClasses()) {
            delete t.second;
        }
        tagTaxonomy.clear();
    }
    if(!relationshipTypeTaxonomy.empty()) {
        for(auto& t:relationshipTypeTaxonomy.getClasses()) {
            delete t.second;
        }
        relationshipTypeTaxonomy.clear();
    }
}

const Tag* Ontology::findOrCreateTag(const string& key) {
    // by convention tags are in LOWERCASE
    std::string k{};
    stringToLower(key, k);
    auto result = tagTaxonomy.get(k);
    if(!result) {
        result = new Tag(k, &tagTaxonomy, colorPalette.colorForName(key));
        tagTaxonomy.add(k, result);
    }
    return result;
}

void Ontology::load()
{
}

void Ontology::save() const
{
}

} // m8r namespace
