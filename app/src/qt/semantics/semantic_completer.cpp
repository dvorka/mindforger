/*
 semantic_completer.cpp     MindForger thinking notebook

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
#include "semantic_completer.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

constexpr int MAX_DETAILS = 80;
constexpr int MAX_POPUP_WIDTH = 800;

} // anonymous namespace

SemanticCompleter::SemanticCompleter(
    QLineEdit* line,
    const function<Semantics*()>& getSemantics,
    SemanticCompletion::Syntax syntax,
    const string& verb)
    : QObject(line),
      line{line},
      getSemantics{getSemantics},
      syntax{syntax},
      verb{verb},
      context{},
      stale{true}
{
    model = new QStandardItemModel{this};
    // the model has only proposals which match, a word (not the whole line) is
    // completed
    completer = new QCompleter{model, this};
    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    completer->setMaxVisibleItems(12);
    completer->setWidget(line);
    // installed after the filter of the completer, so it is called first
    completer->popup()->installEventFilter(this);
    line->installEventFilter(this);

    QObject::connect(line, &QLineEdit::textEdited, this, [this]() { complete(); });
    QObject::connect(
        completer, QOverload<const QModelIndex&>::of(&QCompleter::activated), this,
        [this](const QModelIndex& i) { pick(i.row()); });
}

bool SemanticCompleter::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == line) {
        // terms and Notes might be changed meanwhile
        if(event->type() == QEvent::FocusIn) stale = true;
    } else if(event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        const int row = completer->popup()->currentIndex().row();
        if(key == Qt::Key_Tab
           || (row >= 0 && (key == Qt::Key_Return || key == Qt::Key_Enter)))
        {
            pick(max(row, 0));
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}

QStandardItem* SemanticCompleter::createItem(
    const SemanticCompletion::Proposal& proposal) const
{
    using Expected = SemanticCompletion::Expected;
    Semantics& semantics = *getSemantics();
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    const SemanticTerm* term{nullptr};
    QString text = QString::fromStdString(proposal.text);
    QString tooltip{};
    QStringList details{};
    switch(proposal.kind) {
    case Expected::RELATIONSHIP: {
        const VerbTerm* v = vocabulary.getVerb(proposal.text);
        if(!v) {
            details << tr("it has the attribute");
        }
        term = v;
        text = TermLook::kindIcon(TermKind::VERB) + " "
            + (v ? TermLook::term(TermKind::VERB, v) : text);
        tooltip = v ? TermLook::tooltip(v, proposal.text) : QString{};
        break;
    }
    case Expected::ATTRIBUTE: {
        const AttributeTerm* a = vocabulary.getAttribute(proposal.text);
        term = a;
        text = TermLook::kindIcon(TermKind::ATTRIBUTE) + " "
            + (a ? TermLook::term(TermKind::ATTRIBUTE, a) : text);
        tooltip = TermLook::tooltip(a, proposal.text);
        break;
    }
    case Expected::CLASS: {
        const ClassTerm* c = vocabulary.getClass(proposal.text);
        term = c;
        text = TermLook::classIcon(c) + " "
            + (c ? TermLook::classInTree(semantics, c) : text);
        tooltip = TermLook::tooltip(c, proposal.text);
        break;
    }
    case Expected::THING:
        text = TermLook::thing(semantics, proposal.text);
        tooltip = TermLook::thingTooltip(semantics, proposal.text);
        break;
    default:
        tooltip = TermLook::valueTooltip(
            vocabulary.getAttribute(context.term), proposal.text);
    }
    if(term) {
        QString description = QString::fromStdString(term->description);
        if(description.size() > MAX_DETAILS)
            description = description.left(MAX_DETAILS) + "…";
        if(!description.isEmpty()) details << description;
        if(proposal.uses) details << tr("uses: %1").arg(proposal.uses);
    }
    QStandardItem* item = new QStandardItem{
        details.isEmpty() ? text : text + "   –   " + details.join(", ")};
    item->setToolTip(tooltip);
    return item;
}

void SemanticCompleter::complete()
{
    Semantics* semantics = getSemantics();
    if(!semantics) {
        return;
    }
    const int cursor = line->cursorPosition();
    QString uppercased = QString::fromStdString(SemanticCompletion::uppercaseKeywords(
        semantics->getVocabulary(), line->text().toStdString(), syntax));
    if(uppercased != line->text()) {
        line->setText(uppercased);
        line->setCursorPosition(cursor);
    }

    auto c =
        SemanticCompletion::at(line->text().left(cursor).toStdString(), syntax, verb);
    if(stale || c.expected != context.expected || c.begin != context.begin
       || c.term != context.term)
    {
        candidates = SemanticCompletion::candidates(*semantics, c, syntax);
        stale = false;
    }
    context = c;
    proposals = SemanticCompletion::match(candidates, context);
    if(proposals.empty()
       || (proposals.size() == 1 && proposals[0].text == context.word))
    {
        completer->popup()->hide();
        return;
    }
    model->clear();
    for(const auto& p:proposals) model->appendRow(createItem(p));
    // table cells are narrow
    QAbstractItemView* popup = completer->popup();
    popup->setCurrentIndex(QModelIndex{});
    QRect area = line->rect();
    int width = popup->sizeHintForColumn(0)
        + popup->verticalScrollBar()->sizeHint().width() + 2 * popup->frameWidth();
    area.setWidth(max(area.width(), min(width, MAX_POPUP_WIDTH)));
    completer->complete(area);
}

void SemanticCompleter::pick(int row)
{
    completer->popup()->hide();
    if(row < 0 || row >= static_cast<int>(proposals.size())) {
        return;
    }
    const auto& p = proposals[static_cast<size_t>(row)];
    string before = line->text()
                        .left(line->cursorPosition())
                        .toStdString()
                        .substr(0, context.begin);
    // key:value > key: value
    if(!before.empty() && before.back() == ':') before += " ";
    before += p.text;
    const bool goesOn = p.kind == SemanticCompletion::Expected::RELATIONSHIP
        || (p.kind == SemanticCompletion::Expected::ATTRIBUTE
            && syntax == SemanticCompletion::Syntax::ATTRIBUTE);
    if(goesOn)
        before += p.kind == SemanticCompletion::Expected::RELATIONSHIP ? " " : ": ";
    QString text = QString::fromStdString(before);
    line->setText(text + line->text().mid(line->cursorPosition()));
    line->setCursorPosition(text.size());
    // the relationship is followed by its object, the attribute by its value
    if(goesOn) complete();
}

}
