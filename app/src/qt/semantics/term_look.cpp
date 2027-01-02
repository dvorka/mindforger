/*
 term_look.cpp          MindForger thinking notebook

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
#include "term_look.h"

#include <algorithm>

#include "../../lib/src/mind/semantics/cave_id.h"

namespace m8r {

using namespace std;

namespace {

QString code(const string& s)
{
    return "<code>" + QString::fromStdString(s).toHtmlEscaped() + "</code>";
}

} // anonymous namespace

QIcon TermLook::colorIcon(const string& color)
{
    QColor c{QString::fromStdString(color)};
    if(color.empty() || !c.isValid()) {
        return QIcon{};
    }
    QPixmap pixmap{12, 12};
    pixmap.fill(c);
    return QIcon{pixmap};
}

const QStringList& TermLook::emojis()
{
    static const QStringList e{
        "👤", "👥", "🏢", "🏠", "📚", "📖", "📄", "📝", "💻", "📱", "🖥️", "🎁", "🎂", "🛒", "💰",
        "📈", "📉", "📏", "🧮", "🧠", "🤖", "🔬", "🧪", "⚙️", "🛠️", "🔧", "🏷️", "📌", "⭐", "✅",
        "❌", "⚠️", "🔥", "🎯", "🗓️", "🌍", "🚗", "✈️", "🍽️", "🎵", "🎬", "🎮", "⚽", "🌱", "💡",
        "🔗", "📦", "🧩"};
    return e;
}

QString TermLook::displayName(const SemanticTerm* term, const string& name)
{
    return QString::fromStdString(term ? term->getDisplayName() : name);
}

QString TermLook::tooltip(
    const SemanticTerm* term, const string& name, const QStringList& details)
{
    QString html = "<b>" + displayName(term, name).toHtmlEscaped() + "</b>";
    if(term && !term->label.empty()) html += " " + code(name);
    if(term && !term->description.empty())
        html += "<br/>" + QString::fromStdString(term->description).toHtmlEscaped();
    for(const QString& d:details) html += "<br/>" + d;
    if(term && !term->example.empty())
        html += "<br/><i>" + QObject::tr("Example:") + "</i> " + code(term->example);
    if(term && term->origin == TermOrigin::USED)
        html += "<br/><i>" + QObject::tr("Not defined in the Ontology") + "</i>";
    return html;
}

QString TermLook::tooltip(const VerbTerm* verb, const string& name)
{
    QStringList details{};
    if(verb) {
        if(verb->isSymmetric()) {
            details << QObject::tr("symmetric - its own reverse");
        } else if(!verb->reverse.empty()) {
            details << QObject::tr("reverse:") + " " + code(verb->reverse);
        }
        if(!verb->subjectClass.empty() || !verb->objectClass.empty()) {
            details << QObject::tr("from %1 to %2")
                           .arg(
                               verb->subjectClass.empty() ? QObject::tr("anything")
                                                          : code(verb->subjectClass),
                               verb->objectClass.empty() ? QObject::tr("anything")
                                                         : code(verb->objectClass));
        }
        if(verb->transitive)
            details << QObject::tr("transitive - queries follow its chains");
    }
    return tooltip(verb, name, details);
}

QString TermLook::tooltip(const AttributeTerm* attribute, const string& name)
{
    QStringList details{};
    if(attribute) {
        QString type = QString::fromStdString(attribute->datatype);
        if(!attribute->unit.empty())
            type +=
                " [" + QString::fromStdString(attribute->unit).toHtmlEscaped() + "]";
        if(!attribute->multiple) type += ", " + QObject::tr("single value");
        details << QObject::tr("value:") + " " + type;
        for(const string& v:attribute->values) {
            auto d = attribute->valueDescriptions.find(v);
            details << "&nbsp;&nbsp;" + code(v)
                    + (d == attribute->valueDescriptions.end()
                           ? QString{}
                           : ": " + QString::fromStdString(d->second).toHtmlEscaped());
        }
    }
    return tooltip(attribute, name, details);
}

QString TermLook::tooltip(const ClassTerm* clazz, const string& name)
{
    QStringList details{};
    if(clazz && clazz->taxonomy) {
        details << QObject::tr(
            "taxonomy - child Notes of its definition are its classes");
    }
    if(clazz && !clazz->extends.empty())
        details << QObject::tr("extends") + " " + code(clazz->extends);
    return tooltip(clazz, name, details);
}

QString TermLook::valueTooltip(const AttributeTerm* attribute, const string& value)
{
    if(attribute) {
        auto d = attribute->valueDescriptions.find(value);
        if(d != attribute->valueDescriptions.end()) {
            return "<b>" + QString::fromStdString(value).toHtmlEscaped()
                + "</b>: " + QString::fromStdString(d->second).toHtmlEscaped();
        }
    }
    return QString{};
}

QString TermLook::kindName(TermKind kind)
{
    switch(kind) {
    case TermKind::VERB: return QObject::tr("relationship type");
    case TermKind::ATTRIBUTE: return QObject::tr("attribute");
    default: return QObject::tr("class");
    }
}

QString TermLook::kindIcon(TermKind kind)
{
    switch(kind) {
    case TermKind::VERB: return "🔗";
    case TermKind::ATTRIBUTE: return "🔶";
    default: return kindIcon(ThingKind::CLASS);
    }
}

QString TermLook::classIcon(const ClassTerm* clazz)
{
    return clazz && clazz->taxonomy ? ICON_TAXONOMY : kindIcon(TermKind::CLASS);
}

QString TermLook::term(TermKind kind, const SemanticTerm* term)
{
    const QString name = QString::fromStdString(
        kind == TermKind::CLASS ? CaveId::classId(term->name) : term->name);
    return (term->icon.empty() ? QString{} : QString::fromStdString(term->icon) + " ")
        + (term->label.empty() ? name
                               : QString::fromStdString(term->label) + " · " + name);
}

QString TermLook::classInTree(Semantics& semantics, const ClassTerm* clazz)
{
    QStringList places{};
    for(const string& p:semantics.getClassPlaces(clazz->name))
        places << QString::fromStdString(p);
    const QString text = term(TermKind::CLASS, clazz);
    return places.isEmpty() ? text : text + " (" + places.join("; ") + ")";
}

QString TermLook::path(const Note* note)
{
    QStringList names{QString::fromStdString(note->getName())};
    const vector<Note*>& notes = note->getOutline()->getNotes();
    auto n = find(notes.begin(), notes.end(), note);
    for(u_int16_t depth = note->getDepth(); depth && n != notes.begin();) {
        --n;
        if((*n)->getDepth() < depth) {
            depth = (*n)->getDepth();
            names.prepend(QString::fromStdString((*n)->getName()));
        }
    }
    return names.join(" > ");
}

QString TermLook::place(const SemanticTarget& target)
{
    QString notebook = QObject::tr("Notebook '%1' (%2)").arg(
        QString::fromStdString(target.outline->getName()),
        QFileInfo{QString::fromStdString(target.outline->getKey())}.fileName());
    if(!target.isNote()) {
        return notebook;
    }
    const vector<Note*>& notes = target.outline->getNotes();
    auto position = find(notes.begin(), notes.end(), target.note) - notes.begin() + 1;
    return QObject::tr("Note #%1 '%2' in the %3").arg(
        QString::number(position), QString::fromStdString(target.getName()), notebook);
}

QString TermLook::ontologyProblem(const Semantics& semantics)
{
    switch(semantics.getOntologyState()) {
    case OntologyState::UNAVAILABLE:
        return QObject::tr("a single file has no Ontology Notebook");
    case OntologyState::DELETED:
        return QObject::tr("the Ontology Notebook was deleted, but it can be restored");
    case OntologyState::AMBIGUOUS:
        return QObject::tr("%1 Notebooks are marked as the ontology, choose one")
            .arg(semantics.getOntologies().size());
    case OntologyState::READY:
        return semantics.canDefine()
            ? QString{} : QObject::tr("the file of the Ontology Notebook is read-only");
    default:
        return QString{};
    }
}

QString TermLook::kindIcon(ThingKind kind)
{
    switch(kind) {
    case ThingKind::NOTEBOOK: return "📓";
    case ThingKind::NOTE: return "📝";
    case ThingKind::CLASS: return "🏷";
    case ThingKind::LIST_ITEM: return "☑";
    case ThingKind::MISSING: return "⚠";
    case ThingKind::AMBIGUOUS: return "❓";
    default: return "◌";
    }
}

QString TermLook::usedDefinitions(const vector<SemanticTermUse>& used)
{
    // section of the Ontology might define many terms
    const size_t MAX_TERMS{10};
    QStringList lines{};
    for(size_t i=0; i<used.size() && i<MAX_TERMS; i++) {
        const TermId& term = used[i].term;
        lines << kindIcon(term.kind) + " " + QObject::tr("%1 %2 - used by %3").arg(
            kindName(term.kind), QString::fromStdString(term.name)).arg(used[i].uses);
    }
    if(used.size() > MAX_TERMS) {
        lines << QObject::tr("... and %1 more").arg(used.size() - MAX_TERMS);
    }
    return QObject::tr("You are about to delete Ontology terms which are used:")
        + "\n\n" + lines.join("\n") + "\n\n"
        + QObject::tr(
               "Attributes and relationships which use them are kept, but labels, "
               "icons, colors, templates and descriptions of these terms will be "
               "lost.");
}

QString TermLook::lostShortcuts(const vector<Note*>& shortcuts)
{
    const size_t MAX_SHORTCUTS{10};
    QStringList lines{};
    for(size_t i=0; i<shortcuts.size() && i<MAX_SHORTCUTS; i++) {
        lines << QString::fromStdString(
            shortcuts[i]->getName()
            + " (" + shortcuts[i]->getOutline()->getName() + ")");
    }
    if(shortcuts.size() > MAX_SHORTCUTS) {
        lines << QObject::tr("... and %1 more").arg(shortcuts.size() - MAX_SHORTCUTS);
    }
    return QObject::tr("Shortcut Notes which will lose their target:") + "\n\n"
        + lines.join("\n");
}

QString TermLook::kindName(ThingKind kind)
{
    switch(kind) {
    case ThingKind::NOTEBOOK: return QObject::tr("Notebook");
    case ThingKind::NOTE: return QObject::tr("Note");
    case ThingKind::CLASS: return QObject::tr("class");
    case ThingKind::LIST_ITEM: return QObject::tr("list item");
    case ThingKind::MISSING: return QObject::tr("missing Note");
    case ThingKind::AMBIGUOUS: return QObject::tr("shared ID");
    default: return QObject::tr("free entity");
    }
}

const ClassTerm* TermLook::iconClass(Semantics& semantics, const string& id)
{
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    vector<string> classes = semantics.getClassesOf(id);
    if(semantics.getKind(id) == ThingKind::CLASS) classes.insert(classes.begin(), id);
    for(const string& c:classes) {
        const ClassTerm* clazz = vocabulary.getClass(c);
        if(clazz && !clazz->icon.empty()) return clazz;
    }
    return nullptr;
}

QString TermLook::thing(Semantics& semantics, const string& id)
{
    if(id.empty()) {
        return QString{};
    }
    ThingKind kind = semantics.getKind(id);
    QString qid = QString::fromStdString(id);
    QString name{};
    if(kind == ThingKind::NOTEBOOK || kind == ThingKind::NOTE) {
        name = QString::fromStdString(semantics.resolve(id).getName());
    } else if(kind == ThingKind::CLASS) {
        const ClassTerm* clazz = semantics.getVocabulary().getClass(id);
        name = QString::fromStdString(
            clazz && !clazz->label.empty() ? clazz->label : CaveId::className(id));
    } else if(kind == ThingKind::FREE_ENTITY) {
        name = QString::fromStdString(semantics.getEntityName(id));
    }
    const ClassTerm* clazz = iconClass(semantics, id);
    return kindIcon(kind) + " "
        + (clazz ? QString::fromStdString(clazz->icon) + " " : QString{})
        + (name.isEmpty() || name == qid ? qid : name + " · " + qid);
}

QString TermLook::self(Semantics& semantics, const SemanticTarget& target)
{
    const string id = semantics.getId(target);
    const string claimId = semantics.getClaimId(target);
    const QString self = thing(semantics, claimId);
    return claimId == id
        ? self
        : self + "    " + QObject::tr("defined by %1").arg(
            kindIcon(semantics.getKind(id)) + " " + QString::fromStdString(id));
}

QString TermLook::thingTooltip(Semantics& semantics, const string& id)
{
    if(id.empty()) {
        return QString{};
    }
    ThingKind kind = semantics.getKind(id);
    SemanticTarget t = semantics.resolve(id);
    QString html = "<b>" + kindIcon(kind) + " " + kindName(kind) + "</b> " + code(id);
    switch(kind) {
    case ThingKind::NOTE:
        html += "<br/>" + QObject::tr("'%1' in the Notebook '%2'").arg(
            QString::fromStdString(t.getName()).toHtmlEscaped(),
            QString::fromStdString(t.outline->getName()).toHtmlEscaped());
        break;
    case ThingKind::NOTEBOOK:
        html += "<br/>'" + QString::fromStdString(t.getName()).toHtmlEscaped() + "'";
        break;
    case ThingKind::CLASS:
        html += "<br/>" + tooltip(semantics.getVocabulary().getClass(id), id);
        break;
    case ThingKind::LIST_ITEM:
        html += "<br/>" + QObject::tr("checkbox list item of a Note");
        break;
    case ThingKind::MISSING:
        html += "<br/>" + QObject::tr("the Notebook exists, but it has no such Note");
        break;
    case ThingKind::AMBIGUOUS:
        html += "<br/>"
            + QObject::tr(
                    "more Notebooks or Notes have this ID, choose one in "
                    "View/Ontology, tab Claims/References");
        break;
    default:
        html += "<br/>"
            + QObject::tr(
                    "exists in claims only - it is neither a Notebook nor a Note");
    }
    if(const ClassTerm* clazz =
           kind == ThingKind::CLASS ? nullptr : iconClass(semantics, id))
    {
        html += "<br/>" + QObject::tr("%1 is the icon of its class %2").arg(
            QString::fromStdString(clazz->icon), code(CaveId::classId(clazz->name)));
    }
    return html;
}

vector<pair<ThingKind,QString>> TermLook::explainedKinds()
{
    return {
        {ThingKind::NOTEBOOK, QObject::tr("a Notebook, e.g. <code>friends</code>")},
        {ThingKind::NOTE, QObject::tr("a Note, e.g. <code>friends/alice</code>")},
        {ThingKind::CLASS,
         QObject::tr("a kind of things, e.g. <code>cls/friend</code>")},
        {ThingKind::LIST_ITEM, QObject::tr("a checkbox list item of a Note")},
        {ThingKind::FREE_ENTITY,
         QObject::tr(
             "exists in claims only, e.g. <code>food/chocolate</code> - neither a "
             "Notebook nor a Note")},
        {ThingKind::MISSING,
         QObject::tr("the Notebook exists, but it has no such Note")},
        {ThingKind::AMBIGUOUS,
         QObject::tr("more Notebooks or Notes have the same ID, e.g. copied files")}};
}

QString TermLook::legendDetails()
{
    QStringList details{};
    for(const auto& k:explainedKinds()) {
        details << kindIcon(k.first) + " " + kindName(k.first) + " - " + k.second;
    }
    // blank line
    details << QString{};
    details << QObject::tr(
        "The second icon (if any) is the icon of the class from the Ontology. "
        "The text after · is the ID which is written to the .cave file.");
    return details.join("<br/>");
}

QString TermLook::termLegendDetails()
{
    const QStringList details{
        kindIcon(TermKind::VERB) + " " + kindName(TermKind::VERB) + " - "
            + QObject::tr("how things are connected, e.g. <code>LIKES</code>"),
        kindIcon(TermKind::ATTRIBUTE) + " " + kindName(TermKind::ATTRIBUTE) + " - "
            + QObject::tr("a property with a value, e.g. <code>birthday</code>"),
        kindIcon(TermKind::CLASS) + " " + kindName(TermKind::CLASS) + " - "
            + QObject::tr("a kind of things, e.g. <code>cls/friend</code>"),
        QString{ICON_TAXONOMY} + " " + QObject::tr("taxonomy") + " - "
            + QObject::tr("the class at the root of a tree of classes"),
        // blank line
        QString{},
        QObject::tr(
            "The color and icon next to the name of a term (if any) are attributes "
            "<code>color</code> and <code>icon</code> of the Note which defines it.")};
    return details.join("<br/>");
}

QString TermLook::claimDefinition()
{
    return QObject::tr(
        "A claim is a short sentence about a Notebook or Note. A relationship connects "
        "it with something else (Alice - LIKES - chocolate), an attribute gives it "
        "a value (Alice - birthday - 2000-05-02).");
}

QString TermLook::glossaryHtml(const vector<pair<QString, QString>>& entries)
{
    QString html{"<table cellpadding='4'>"};
    for(const auto& e:entries) {
        html += "<tr><td style='white-space: nowrap;'><b>" + e.first + "</b></td><td>"
            + e.second + "</td></tr>";
    }
    return html + "</table>";
}

QString TermLook::claimHelpHtml()
{
    auto row = [](const QStringList& cells, const QString& tag) {
        QString html{"<tr>"};
        for(const QString& c:cells)
            html += "<" + tag + " align='left'>" + c + "</" + tag + ">";
        return html + "</tr>";
    };
    const QString relationship = QObject::tr("Relationship");
    const QString attribute = QObject::tr("Attribute");

    return "<h4>" + QObject::tr("Claims") + "</h4><p>"
        + QObject::tr("You describe Notebooks and Notes by claims - short sentences "
                      "with three parts:")
        + "</p><table cellpadding='4'>"
        + row({QObject::tr("Claim"), QObject::tr("Subject"),
               relationship + " / " + attribute,
               QObject::tr("Target") + " / " + QObject::tr("Value")}, "th")
        + row({relationship, "Alice", "<code>LIKES</code>", "chocolate"}, "td")
        + row({relationship, "Alice", "<code>IS</code>", "friend"}, "td")
        + row({attribute, "Alice", "<code>birthday</code>", "2000-05-02"}, "td")
        + "</table><h4>" + QObject::tr("Glossary") + "</h4>"
        + glossaryHtml({
            {QObject::tr("Claim"),
             QObject::tr("A short sentence about a Notebook or Note: a relationship or "
                         "an attribute. RDF calls it a statement or triple.")},
            {relationship,
             QObject::tr("A claim which connects the subject with something else, or "
                         "says what it is.")},
            {attribute,
             QObject::tr("A claim which gives the subject a value: a text, number, "
                         "date, ...")},
            {QObject::tr("Target"),
             QObject::tr("What a relationship points to: a Notebook, a Note, a class, "
                         "or something without a Note, e.g. "
                         "<code>food/chocolate</code>.")},
            {QObject::tr("Class"),
             QObject::tr("A kind of things, e.g. <code>friend</code>. Alice is its "
                         "instance.")},
            {QObject::tr("Taxonomy"),
             QObject::tr("A tree of classes, from general to specific ones.")},
            {QObject::tr("Term"),
             QObject::tr("A word you build claims from: a relationship type "
                         "(<code>LIKES</code>), an attribute (<code>birthday</code>) "
                         "or a class (<code>friend</code>).")},
            {QObject::tr("Ontology"),
             QObject::tr("The dictionary of your terms. Each one is defined by a Note "
                         "of the Ontology Notebook, its text is the description. A new "
                         "term is added when you use it for the first time.")}})
        + "<h4>" + QObject::tr("IS, or EXTENDS?") + "</h4>"
        + glossaryHtml({
            {"<code>Alice IS friend</code>",
             QObject::tr("Alice is one of your friends.")},
            {"<code>friend EXTENDS person</code>",
             QObject::tr("Friend is a kind of person, so that every friend is a person "
                         "too. A child Note in a taxonomy says the same.")}});
}

QString TermLook::helpHtml(const HelpSections& sections, const QPalette& palette)
{
    const QString color = palette.color(QPalette::Link).name();
    QString html{};
    for(const auto& section:sections) {
        html += "<h4>" + section.first + "</h4>";
        for(const auto& e:section.second) {
            html += "<p style='margin: 4px 0px 4px 16px;'><b><font color='" + color
                + "'>" + e.first.toHtmlEscaped() + "</font></b><br/>"
                + e.second.toHtmlEscaped() + "</p>";
        }
    }
    return html;
}

QLabel* TermLook::legend(QWidget* parent)
{
    QStringList items{};
    for(const auto& k:explainedKinds()) {
        items << kindIcon(k.first) + " " + kindName(k.first);
    }
    QLabel* label = new QLabel{items.join("    "), parent};
    label->setWordWrap(true);
    label->setToolTip(legendDetails());
    return label;
}

}
