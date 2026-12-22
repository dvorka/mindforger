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

QString TermLook::thing(Semantics& semantics, const string& id)
{
    SemanticTarget t = semantics.resolve(id);
    string icon{};
    for(const string& c:semantics.getClassesOf(id)) {
        const ClassTerm* clazz = semantics.getVocabulary().getClass(c);
        if(clazz && !clazz->icon.empty()) {
            icon = clazz->icon;
            break;
        }
    }
    if(icon.empty() && t.isValid()) icon = t.isNote() ? ICON_NOTE : ICON_NOTEBOOK;
    QString name = QString::fromStdString(t.isValid() ? t.getName() : id);
    return icon.empty() ? name : QString::fromStdString(icon) + " " + name;
}

}
