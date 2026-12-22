/*
 claim_item_delegate.cpp     MindForger thinking notebook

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
#include "claim_item_delegate.h"

#include "../../lib/src/mind/semantics/cave_id.h"
#include "claims_panel.h"
#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

constexpr auto DATE_FORMAT = "yyyy-MM-dd";
constexpr auto DATETIME_FORMAT = "yyyy-MM-dd hh:mm";
const QString NUMBER_REGEXP{"^-?[0-9]+([.,][0-9]+)?(\\s*\\S+)?$"};

} // anonymous namespace

ClaimItemDelegate::ClaimItemDelegate(ClaimsPanel* panel, QObject* parent)
    : QStyledItemDelegate(parent),
      panel{panel}
{
}

bool ClaimItemDelegate::isObject(const QModelIndex& index) const
{
    if(index.column() != ClaimsPanel::COL_VALUE) {
        return false;
    }
    if(!panel->isAttributes()) {
        return true;
    }
    const AttributeTerm* a = panel->getAttributeTerm(index);
    return a && a->datatype == SemanticVocabulary::DATATYPE_REF;
}

QComboBox* ClaimItemDelegate::createCombo(QWidget* parent, const QStringList& items, bool editableText) const
{
    QComboBox* combo = new QComboBox{parent};
    combo->setEditable(editableText);
    combo->setInsertPolicy(QComboBox::NoInsert);
    combo->addItems(items);
    if(editableText) {
        combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        combo->completer()->setFilterMode(Qt::MatchContains);
        combo->completer()->setCompletionMode(QCompleter::PopupCompletion);
    }
    return combo;
}

QLineEdit* ClaimItemDelegate::createLineEdit(QWidget* parent, const QStringList& completions) const
{
    QLineEdit* line = new QLineEdit{parent};
    if(!completions.isEmpty()) {
        QCompleter* completer = new QCompleter{completions, line};
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setFilterMode(Qt::MatchContains);
        line->setCompleter(completer);
    }
    return line;
}

void ClaimItemDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
    if(!index.parent().isValid()) {
        // group row (Custom, Incoming, Generated)
        return;
    }
    // the look of terms and values from the Ontology - the model keeps what is written in claims
    if(index.column() == ClaimsPanel::COL_TERM) {
        if(!panel->isEditable()) option->text = TermLook::displayName(panel->getTerm(option->text), option->text.toStdString());
        if(option->icon.isNull()) option->icon = panel->getTermIcon(index.data().toString());
    } else if(index.column() == ClaimsPanel::COL_VALUE && option->icon.isNull()) {
        const AttributeTerm* a = panel->getAttributeTerm(index);
        if(a && a->datatype == SemanticVocabulary::DATATYPE_COLOR) option->icon = TermLook::colorIcon(option->text.toStdString());
    }
    if(!option->icon.isNull()) option->features |= QStyleOptionViewItem::HasDecoration;

    if(index.column() != ClaimsPanel::COL_VALUE
       || !option->text.isEmpty()
       || !index.sibling(index.row(), ClaimsPanel::COL_TERM).data(ClaimsPanel::ROLE_EXPECTED).isValid())
    {
        return;
    }

    QString hint{};
    if(!panel->isAttributes()) {
        string verb = index.sibling(index.row(), ClaimsPanel::COL_TERM).data().toString().toStdString();
        hint = CaveId::isClassVerb(verb) ? tr("class") : tr("Notebook, Note or entity");
    } else if(const AttributeTerm* a = panel->getAttributeTerm(index)) {
        if(!a->values.empty()) {
            QStringList values{};
            for(const string& v:a->values) values << QString::fromStdString(v);
            hint = values.join(" | ");
        } else if(!a->unit.empty()) {
            hint = QString("1000 %1").arg(QString::fromStdString(a->unit));
        } else if(a->datatype == SemanticVocabulary::DATATYPE_DATE) {
            hint = QDate::currentDate().toString(DATE_FORMAT);
        } else if(a->datatype != SemanticVocabulary::DATATYPE_TEXT) {
            hint = QString::fromStdString(a->datatype);
        }
    }
    // the hint helps to fill the value in, the view just tells what is missing
    option->text = !panel->isEditable()
        ? tr("missing")
        : hint.isEmpty() ? tr("fill in…") : tr("fill in: %1").arg(hint);
    option->font.setItalic(true);
    option->palette.setColor(QPalette::Text, option->palette.color(QPalette::Disabled, QPalette::Text));
}

QWidget* ClaimItemDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    switch(index.column()) {
    case ClaimsPanel::COL_TERM: {
        QComboBox* combo = createCombo(parent, panel->getTermCompletions(), true);
        for(int i=0; i<combo->count(); i++) {
            combo->setItemIcon(i, panel->getTermIcon(combo->itemText(i)));
            combo->setItemData(i, panel->getTermTooltip(combo->itemText(i)), Qt::ToolTipRole);
        }
        if(!panel->isAttributes()) {
            // verbs are uppercase - normalize as user types
            QObject::connect(combo->lineEdit(), &QLineEdit::textEdited, combo->lineEdit(), [combo](const QString& text) {
                int cursor = combo->lineEdit()->cursorPosition();
                combo->lineEdit()->setText(text.toUpper().replace(' ', '-'));
                combo->lineEdit()->setCursorPosition(cursor);
            });
        }
        return combo;
    }
    case ClaimsPanel::COL_VALUE: {
        if(isObject(index)) {
            QString verb = panel->isAttributes() ? QString{} : index.sibling(index.row(), ClaimsPanel::COL_TERM).data().toString();
            return createLineEdit(parent, panel->getEntityCompletions(verb));
        }
        const AttributeTerm* a = panel->getAttributeTerm(index);
        const string datatype = a ? a->datatype : SemanticVocabulary::DATATYPE_TEXT;
        if(datatype == SemanticVocabulary::DATATYPE_DATE) {
            QDateEdit* e = new QDateEdit{parent};
            e->setCalendarPopup(true);
            e->setDisplayFormat(DATE_FORMAT);
            return e;
        }
        if(datatype == SemanticVocabulary::DATATYPE_DATETIME) {
            QDateTimeEdit* e = new QDateTimeEdit{parent};
            e->setCalendarPopup(true);
            e->setDisplayFormat(DATETIME_FORMAT);
            return e;
        }
        if(datatype == SemanticVocabulary::DATATYPE_BOOL) {
            return createCombo(parent, {"true", "false"}, false);
        }
        if(datatype == SemanticVocabulary::DATATYPE_ENUM && !a->values.empty()) {
            QStringList values{};
            for(const string& v:a->values) values << QString::fromStdString(v);
            QComboBox* combo = createCombo(parent, values, true);
            for(int i=0; i<combo->count(); i++) {
                combo->setItemData(i, TermLook::valueTooltip(a, a->values[static_cast<size_t>(i)]), Qt::ToolTipRole);
            }
            return combo;
        }
        if(datatype == SemanticVocabulary::DATATYPE_COLOR) {
            QStringList colors{};
            for(const string& c:SemanticVocabulary::palette()) colors << QString::fromStdString(c);
            QComboBox* combo = createCombo(parent, colors, true);
            for(int i=0; i<combo->count(); i++) combo->setItemIcon(i, TermLook::colorIcon(colors[i].toStdString()));
            return combo;
        }
        if(datatype == SemanticVocabulary::DATATYPE_EMOJI) {
            return createCombo(parent, TermLook::emojis(), true);
        }
        if(datatype == SemanticVocabulary::DATATYPE_CLASS) {
            QStringList classes{};
            const SemanticVocabulary& vocabulary = panel->getSemantics()->getVocabulary();
            for(const auto& c:vocabulary.getClasses()) {
                if(!SemanticVocabulary::isSystemName(c.first)) classes << QString::fromStdString(c.first);
            }
            QComboBox* combo = createCombo(parent, classes, true);
            for(int i=0; i<combo->count(); i++) {
                const ClassTerm* c = vocabulary.getClass(classes[i].toStdString());
                combo->setItemIcon(i, TermLook::colorIcon(c ? c->color : string{}));
                combo->setItemData(i, TermLook::tooltip(c, classes[i].toStdString()), Qt::ToolTipRole);
            }
            return combo;
        }
        QLineEdit* line = createLineEdit(parent, {});
        if(datatype == SemanticVocabulary::DATATYPE_NUMBER
           || datatype == SemanticVocabulary::DATATYPE_QUANTITY
           || datatype == SemanticVocabulary::DATATYPE_MONEY)
        {
            line->setValidator(new QRegularExpressionValidator{QRegularExpression{NUMBER_REGEXP}, line});
            line->setPlaceholderText(a && !a->unit.empty()
                ? QString("1000 %1").arg(QString::fromStdString(a->unit))
                : QString("1000 CZK"));
        }
        return line;
    }
    case ClaimsPanel::COL_CONFIDENCE: {
        QSpinBox* spin = new QSpinBox{parent};
        spin->setRange(CAVE_CONFIDENCE_UNSPECIFIED, 100);
        spin->setSuffix("%");
        spin->setSpecialValueText(tr("unspecified"));
        return spin;
    }
    default:
        return QStyledItemDelegate::createEditor(parent, option, index);
    }
}

void ClaimItemDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    QString text = index.data(Qt::EditRole).toString();
    if(isObject(index) && !panel->isAttributes()) {
        static_cast<QLineEdit*>(editor)->setText(index.data(ClaimsPanel::ROLE_ID).toString());
    } else if(QComboBox* combo = qobject_cast<QComboBox*>(editor)) {
        if(combo->isEditable()) {
            combo->setEditText(text);
        } else {
            combo->setCurrentText(text);
        }
    } else if(QDateEdit* date = qobject_cast<QDateEdit*>(editor)) {
        QDate d = QDate::fromString(text, DATE_FORMAT);
        date->setDate(d.isValid() ? d : QDate::currentDate());
    } else if(QDateTimeEdit* datetime = qobject_cast<QDateTimeEdit*>(editor)) {
        QDateTime d = QDateTime::fromString(text, DATETIME_FORMAT);
        datetime->setDateTime(d.isValid() ? d : QDateTime::currentDateTime());
    } else if(QSpinBox* spin = qobject_cast<QSpinBox*>(editor)) {
        bool ok{false};
        int v = text.toInt(&ok);
        spin->setValue(ok ? v : CAVE_CONFIDENCE_UNSPECIFIED);
    } else {
        QStyledItemDelegate::setEditorData(editor, index);
    }
}

void ClaimItemDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    if(isObject(index) && !panel->isAttributes()) {
        QString text = static_cast<QLineEdit*>(editor)->text().trimmed();
        int separator = text.indexOf(ClaimsPanel::ENTITY_SEPARATOR);
        if(separator > 0) text = text.left(separator);
        string id = CaveId::normalizeEntity(text.toStdString());
        QString qid = QString::fromStdString(id);
        model->setData(index, qid, ClaimsPanel::ROLE_ID);
        model->setData(index, panel->getObjectDisplay(qid), Qt::EditRole);
    } else if(isObject(index)) {
        // attribute w/ ref datatype - keep the ID only
        QString text = static_cast<QLineEdit*>(editor)->text().trimmed();
        int separator = text.indexOf(ClaimsPanel::ENTITY_SEPARATOR);
        model->setData(index, separator > 0 ? text.left(separator) : text, Qt::EditRole);
    } else if(QComboBox* combo = qobject_cast<QComboBox*>(editor)) {
        model->setData(index, combo->currentText().trimmed(), Qt::EditRole);
    } else if(QDateEdit* date = qobject_cast<QDateEdit*>(editor)) {
        model->setData(index, date->date().toString(DATE_FORMAT), Qt::EditRole);
    } else if(QDateTimeEdit* datetime = qobject_cast<QDateTimeEdit*>(editor)) {
        model->setData(index, datetime->dateTime().toString(DATETIME_FORMAT), Qt::EditRole);
    } else if(QSpinBox* spin = qobject_cast<QSpinBox*>(editor)) {
        model->setData(index, spin->value()==CAVE_CONFIDENCE_UNSPECIFIED ? QString{} : QString::number(spin->value()), Qt::EditRole);
    } else {
        QStyledItemDelegate::setModelData(editor, model, index);
    }
}

}
