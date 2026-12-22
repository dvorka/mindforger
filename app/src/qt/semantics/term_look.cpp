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

QString TermLook::tooltip(const SemanticTerm* term, const string& name, const QStringList& details)
{
    QString html = "<b>" + displayName(term, name).toHtmlEscaped() + "</b>";
    if(term && !term->label.empty()) html += " " + code(name);
    if(term && !term->description.empty()) html += "<br/>" + QString::fromStdString(term->description).toHtmlEscaped();
    for(const QString& d:details) html += "<br/>" + d;
    if(term && !term->example.empty()) html += "<br/><i>" + QObject::tr("Example:") + "</i> " + code(term->example);
    if(term && term->origin == TermOrigin::USED) html += "<br/><i>" + QObject::tr("Not defined in the Ontology") + "</i>";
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
            details << QObject::tr("from %1 to %2").arg(
                verb->subjectClass.empty() ? QObject::tr("anything") : code(verb->subjectClass),
                verb->objectClass.empty() ? QObject::tr("anything") : code(verb->objectClass));
        }
        if(verb->transitive) details << QObject::tr("transitive - queries follow its chains");
    }
    return tooltip(verb, name, details);
}

QString TermLook::tooltip(const AttributeTerm* attribute, const string& name)
{
    QStringList details{};
    if(attribute) {
        QString type = QString::fromStdString(attribute->datatype);
        if(!attribute->unit.empty()) type += " [" + QString::fromStdString(attribute->unit).toHtmlEscaped() + "]";
        if(!attribute->multiple) type += ", " + QObject::tr("single value");
        details << QObject::tr("value:") + " " + type;
        for(const string& v:attribute->values) {
            auto d = attribute->valueDescriptions.find(v);
            details << "&nbsp;&nbsp;" + code(v) + (d == attribute->valueDescriptions.end()
                ? QString{}
                : ": " + QString::fromStdString(d->second).toHtmlEscaped());
        }
    }
    return tooltip(attribute, name, details);
}

QString TermLook::tooltip(const ClassTerm* clazz, const string& name)
{
    QStringList details{};
    if(clazz && !clazz->extends.empty()) details << QObject::tr("extends") + " " + code(clazz->extends);
    return tooltip(clazz, name, details);
}

QString TermLook::valueTooltip(const AttributeTerm* attribute, const string& value)
{
    if(attribute) {
        auto d = attribute->valueDescriptions.find(value);
        if(d != attribute->valueDescriptions.end()) {
            return "<b>" + QString::fromStdString(value).toHtmlEscaped() + "</b>: " + QString::fromStdString(d->second).toHtmlEscaped();
        }
    }
    return QString{};
}

QString TermLook::kindIcon(ThingKind kind)
{
    switch(kind) {
    case ThingKind::NOTEBOOK: return "📓";
    case ThingKind::NOTE: return "📝";
    case ThingKind::CLASS: return "🏷";
    case ThingKind::LIST_ITEM: return "☑";
    case ThingKind::MISSING: return "⚠";
    default: return "◌";
    }
}

QString TermLook::kindName(ThingKind kind)
{
    switch(kind) {
    case ThingKind::NOTEBOOK: return QObject::tr("Notebook");
    case ThingKind::NOTE: return QObject::tr("Note");
    case ThingKind::CLASS: return QObject::tr("class");
    case ThingKind::LIST_ITEM: return QObject::tr("list item");
    case ThingKind::MISSING: return QObject::tr("missing Note");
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
    }
    const ClassTerm* clazz = iconClass(semantics, id);
    return kindIcon(kind) + " "
        + (clazz ? QString::fromStdString(clazz->icon) + " " : QString{})
        + (name.isEmpty() || name == qid ? qid : name + " · " + qid);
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
    default:
        html += "<br/>" + QObject::tr("exists in claims only - it is neither a Notebook nor a Note");
    }
    if(const ClassTerm* clazz = kind == ThingKind::CLASS ? nullptr : iconClass(semantics, id)) {
        html += "<br/>" + QObject::tr("%1 is the icon of its class %2").arg(
            QString::fromStdString(clazz->icon), code(CaveId::classId(clazz->name)));
    }
    return html;
}

QLabel* TermLook::legend(QWidget* parent)
{
    const vector<pair<ThingKind,QString>> kinds{
        {ThingKind::NOTEBOOK, QObject::tr("a Notebook, e.g. <code>ml</code>")},
        {ThingKind::NOTE, QObject::tr("a Note, e.g. <code>ml/rmse</code>")},
        {ThingKind::CLASS, QObject::tr("a kind of things, e.g. <code>cls/laptop</code>")},
        {ThingKind::LIST_ITEM, QObject::tr("a checkbox list item of a Note")},
        {ThingKind::FREE_ENTITY, QObject::tr(
            "exists in claims only, e.g. <code>person/alice</code> - neither a Notebook nor a Note")},
        {ThingKind::MISSING, QObject::tr("the Notebook exists, but it has no such Note")}};
    QStringList items{}, details{};
    for(const auto& k:kinds) {
        QString item = kindIcon(k.first) + " " + kindName(k.first);
        items << item;
        details << item + " - " + k.second;
    }
    details << QObject::tr(
        "The second icon (if any) is the icon of the class from the Ontology. "
        "The text after · is the ID which is written to the .cave file.");
    QLabel* label = new QLabel{items.join("    "), parent};
    label->setWordWrap(true);
    label->setToolTip(details.join("<br/>"));
    return label;
}

}
