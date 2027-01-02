/*
 claims_panel.cpp     MindForger thinking notebook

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
#include "claims_panel.h"

#include "term_look.h"

#include "../../lib/src/mind/semantics/cave_id.h"
#include "../../lib/src/mind/semantics/semantic_query.h"
#include "../../lib/src/representations/cave/cave_parser.h"
#include "../../lib/src/representations/cave/cave_writer.h"
#include "../dialogs/find_thing_by_name_dialog.h"
#include "../dialogs/find_note_by_name_dialog.h"
#include "claim_item_delegate.h"
#include "pick_class_dialog.h"
#include "semantic_completer.h"

namespace m8r {

using namespace std;

namespace {

bool contains(const vector<string>& items, const string& item)
{
    return find(items.begin(), items.end(), item) != items.end();
}

QString join(const vector<string>& items, const char* prefix)
{
    QStringList l{};
    for(const string& i:items) l << prefix + QString::fromStdString(i);
    return l.join(" ");
}

vector<string> split(const QString& text, QChar prefix)
{
    vector<string> result{};
    for(QString token:text.split(' ')) {
        if(token.startsWith(prefix)) token.remove(0, 1);
        if(!token.isEmpty()) result.push_back(token.toStdString());
    }
    return result;
}

/**
 * @brief Claim as it is going to be saved.
 */
CaveClaim normalized(CaveClaim c)
{
    if(c.isAttribute()) {
        c.key = CaveId::normalizeKey(c.key);
    } else {
        c.verb = CaveId::normalizeVerb(c.verb);
        c.value = CaveId::objectId(c.verb, CaveId::normalizeEntity(c.value));
    }
    return c;
}

} // anonymous namespace

ClaimsPanel::ClaimsPanel(Kind kind, bool editable, QWidget* parent)
    : QWidget(parent),
      kind{kind},
      editable{editable},
      semantics{nullptr},
      target{},
      quickAddLine{nullptr},
      addButton{nullptr},
      customGroup{nullptr},
      incomingGroup{nullptr},
      systemGroup{nullptr},
      removeButton{nullptr},
      upButton{nullptr},
      downButton{nullptr},
      pickNotebookButton{nullptr},
      pickNoteButton{nullptr},
      pickClassButton{nullptr},
      problemLabel{nullptr},
      selfLabel{nullptr},
      copyIdButton{nullptr},
      advancedCheck{nullptr},
      findOutlineDialog{nullptr},
      findNoteDialog{nullptr},
      dirty{false},
      loading{false}
{
    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->setContentsMargins(editable ? QMargins(6,6,6,6) : QMargins(0,0,0,0));

    selfLabel = new QLabel{this};
    selfLabel->setTextFormat(Qt::PlainText);
    selfLabel->setWordWrap(true);
    copyIdButton = new QPushButton{tr("Copy ID"), this};
    // until there is a target
    selfLabel->hide();
    copyIdButton->hide();
    // the editor has the name above its tabs, ID is the last line there and the button
    // is among others
    if(!editable) {
        // keyboard keeps controlling the viewer of O/N
        copyIdButton->setFocusPolicy(Qt::NoFocus);
        QHBoxLayout* selfLayout = new QHBoxLayout{};
        selfLayout->addWidget(selfLabel, 1);
        selfLayout->addWidget(copyIdButton);
        layout->addLayout(selfLayout);
    }
    QObject::connect(copyIdButton, &QPushButton::clicked, this, [this]() {
        QApplication::clipboard()->setText(
            QString::fromStdString(this->semantics->getClaimId(this->target)));
    });

    if(editable) {
        quickAddLine = new QLineEdit{this};
        quickAddLine->setClearButtonEnabled(true);
        quickAddLine->setPlaceholderText(isAttributes()
            ? tr("birthday: 2000-05-02  [@context]  [#tag]  [@ 90%]  [; comment]")
            : tr("LIKES chocolate  [@context]  [#tag]  [@ 90%]  [; comment]"));
        quickAddLine->setToolTip(
            isAttributes()
                ? tr("Type an attribute in CAVE syntax and hit Enter, e.g. "
                     "'birthday: 2000-05-02'")
                : tr("Type a relationship in CAVE syntax and hit Enter, e.g. "
                     "'LIKES chocolate'.\n"
                     "Unknown relationship types are added to the Ontology on save."));
        quickAddLine->setToolTip(
            quickAddLine->toolTip() + "\n"
            + tr("Paste more lines of CAVE to add more claims at once."));
        quickAddLine->setToolTip(
            quickAddLine->toolTip() + "\n"
            + tr(
                "Proposals are shown as you type - choose one by arrows and Enter, or "
                "take the first one by Tab."));
        new SemanticCompleter{
            quickAddLine, [this]() { return this->semantics; },
            isAttributes() ? SemanticCompletion::Syntax::ATTRIBUTE
                           : SemanticCompletion::Syntax::RELATIONSHIP};
        addButton = new QPushButton{tr("&Add"), this};

        QHBoxLayout* quickAddLayout = new QHBoxLayout{};
        quickAddLayout->addWidget(quickAddLine);
        quickAddLayout->addWidget(addButton);
        layout->addLayout(quickAddLayout);

        quickAddLine->installEventFilter(this);
        QObject::connect(
            quickAddLine, SIGNAL(returnPressed()), this, SLOT(slotQuickAdd()));
        QObject::connect(
            quickAddLine, &QLineEdit::textChanged, this, [this]() { updatePickers(); });
        QObject::connect(addButton, SIGNAL(clicked()), this, SLOT(slotQuickAdd()));
    }

    model = new QStandardItemModel{this};
    model->setHorizontalHeaderLabels({
        isAttributes() ? tr("Attribute") : tr("Relationship Type"),
        isAttributes() ? tr("Value") : tr("To"),
        tr("Context"),
        tr("Tags"),
        tr("Confidence"),
        tr("Comment")});
    tree = new QTreeView{this};
    tree->setModel(model);
    tree->setItemDelegate(new ClaimItemDelegate{this, tree});
    tree->setAlternatingRowColors(true);
    tree->setUniformRowHeights(true);
    tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    tree->setSelectionMode(QAbstractItemView::SingleSelection);
    tree->setEditTriggers(
        editable ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                | QAbstractItemView::AnyKeyPressed
                 : QAbstractItemView::NoEditTriggers);
    // term fits its content, value/object takes the remaining width
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(QHeaderView::Interactive);
    tree->header()->setSectionResizeMode(COL_TERM, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(COL_VALUE, QHeaderView::Stretch);
    tree->header()->setMinimumSectionSize(60);
    tree->installEventFilter(this);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(
        tree, SIGNAL(customContextMenuRequested(QPoint)), this,
        SLOT(slotContextMenu(QPoint)));
    layout->addWidget(tree);
    // the editor explains icons in its Help tab
    if(!isAttributes() && !editable) layout->addWidget(TermLook::legend(this));
    problemLabel = new QLabel{this};
    problemLabel->setWordWrap(true);
    problemLabel->hide();
    layout->addWidget(problemLabel);

    if(editable) {
        removeButton = new QPushButton{tr("&Remove"), this};
        removeButton->setToolTip(tr("Remove selected claim (Delete)"));
        upButton = new QPushButton{tr("Up"), this};
        upButton->setToolTip(tr("Move selected claim up (Alt+Up)"));
        downButton = new QPushButton{tr("Down"), this};
        downButton->setToolTip(tr("Move selected claim down (Alt+Down)"));
        advancedCheck = new QCheckBox{tr("Advanced columns"), this};
        advancedCheck->setToolTip(tr("Show context, tags and confidence columns"));

        QHBoxLayout* buttons = new QHBoxLayout{};
        if(!isAttributes()) {
            pickNotebookButton = new QPushButton{tr("Pick Notebook..."), this};
            pickNoteButton = new QPushButton{tr("Pick Note..."), this};
            buttons->addWidget(pickNotebookButton);
            pickClassButton = new QPushButton{tr("Pick Class..."), this};
            pickClassButton->setToolTip(
                tr("Choose a class from the taxonomy to be the object of the selected "
                   "(or new) relationship,\n"
                   "or name a new class and its parent"));
            buttons->addWidget(pickNoteButton);
            buttons->addWidget(pickClassButton);
            QObject::connect(
                pickClassButton, SIGNAL(clicked()), this, SLOT(slotPickClass()));
            QObject::connect(
                pickNotebookButton, SIGNAL(clicked()), this, SLOT(slotPickNotebook()));
            QObject::connect(
                pickNoteButton, SIGNAL(clicked()), this, SLOT(slotPickNote()));
            QObject::connect(
                tree->selectionModel(), &QItemSelectionModel::currentChanged, this,
                [this]() { updatePickers(); });
        }
        buttons->addWidget(upButton);
        buttons->addWidget(downButton);
        buttons->addWidget(removeButton);
        buttons->addWidget(copyIdButton);
        buttons->addStretch();
        buttons->addWidget(advancedCheck);
        layout->addLayout(buttons);
        layout->addWidget(selfLabel);

        QObject::connect(removeButton, SIGNAL(clicked()), this, SLOT(slotRemove()));
        QObject::connect(upButton, SIGNAL(clicked()), this, SLOT(slotUp()));
        QObject::connect(downButton, SIGNAL(clicked()), this, SLOT(slotDown()));
        QObject::connect(
            advancedCheck, SIGNAL(toggled(bool)), this,
            SLOT(slotAdvancedColumns(bool)));
        QObject::connect(
            model, SIGNAL(itemChanged(QStandardItem*)), this,
            SLOT(slotItemChanged(QStandardItem*)));
    }
    // double click or Enter
    QObject::connect(
        tree, SIGNAL(activated(QModelIndex)), this, SLOT(slotActivated(QModelIndex)));

    setLayout(layout);
    slotAdvancedColumns(false);
}

/*
 * Loading
 */

QStandardItem* ClaimsPanel::addGroup(const QString& title)
{
    QStandardItem* group = new QStandardItem{title};
    group->setFlags(Qt::ItemIsEnabled);
    QFont font = group->font();
    font.setBold(true);
    group->setFont(font);
    QList<QStandardItem*> row{group};
    for(int c=1; c<COL_COUNT; c++) {
        QStandardItem* filler = new QStandardItem{};
        filler->setFlags(Qt::ItemIsEnabled);
        row << filler;
    }
    model->appendRow(row);
    tree->setFirstColumnSpanned(group->row(), QModelIndex{}, true);
    return group;
}

QString ClaimsPanel::getObjectDisplay(const QString& id) const
{
    if(!semantics) {
        return id;
    }
    return TermLook::thing(*semantics, id.toStdString());
}

QList<QStandardItem*> ClaimsPanel::createRow(
    const CaveClaim& claim,
    const SemanticTarget& t,
    bool editableRow,
    bool dimmed) const
{
    QString id = QString::fromStdString(claim.value);
    QList<QStandardItem*> row{
        new QStandardItem{
            QString::fromStdString(claim.isAttribute() ? claim.key : claim.verb)},
        new QStandardItem{claim.isAttribute() ? id : getObjectDisplay(id)},
        new QStandardItem{join(claim.contexts, "@")},
        new QStandardItem{join(claim.tags, "#")},
        new QStandardItem{
            claim.confidence == CAVE_CONFIDENCE_UNSPECIFIED
                ? QString{}
                : QString::number(claim.confidence)},
        new QStandardItem{QString::fromStdString(claim.comment)}};
    row[COL_TERM]->setData(QVariant::fromValue(claim), ROLE_CLAIM);
    row[COL_TERM]->setData(QVariant::fromValue(t.outline), ROLE_OUTLINE);
    row[COL_TERM]->setData(QVariant::fromValue(t.note), ROLE_NOTE);
    row[COL_VALUE]->setData(id, ROLE_ID);
    QString cave = QString::fromStdString(CaveWriter::toPayload(claim));
    for(QStandardItem* item:row) {
        item->setToolTip(cave);
    }
    // the look of the term (Ontology) - the claim in CAVE below it
    QString term = QString::fromStdString(claim.isAttribute() ? claim.key : claim.verb);
    row[COL_TERM]->setToolTip(
        getTermTooltip(term) + "<br/><code>" + cave.toHtmlEscaped() + "</code>");
    if(semantics && claim.isAttribute()) {
        QString valueTooltip = TermLook::valueTooltip(
            semantics->getVocabulary().getAttribute(claim.key), claim.value);
        if(!valueTooltip.isEmpty()) row[COL_VALUE]->setToolTip(valueTooltip);
    }
    for(QStandardItem* item:row) {
        if(!editableRow) {
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        }
        if(dimmed || claim.isSuggested()) {
            item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
        }
        if(claim.isSuggested() || claim.negated) {
            // suggestion = ghost row (not a fact until accepted), negation = rejected
            QFont font = item->font();
            font.setItalic(claim.isSuggested());
            font.setStrikeOut(claim.negated);
            item->setFont(font);
        }
    }
    if(claim.isSuggested()) {
        row[COL_TERM]->setToolTip(
            (editable
                 ? tr("Suggestion - not a fact until accepted (right click: Accept or "
                      "Reject)")
                 : tr("Suggestion - not a fact until accepted (in the editor or in "
                      "View/Ontology)"))
            + "\n" + cave);
    }
    if(!claim.isAttribute() && semantics) {
        row[COL_VALUE]->setToolTip(TermLook::thingTooltip(*semantics, claim.value));
    }
    return row;
}

void ClaimsPanel::addRows(
    QStandardItem* group,
    const vector<SemanticRow>& rows,
    bool editableRow,
    bool dimmed)
{
    for(const SemanticRow& r:rows) {
        group->appendRow(createRow(r.claim, r.target, editableRow, dimmed));
    }
}

QString ClaimsPanel::getUndefinedTermNotice(const TermId& term) const
{
    const QString similar = QString::fromStdString(semantics->findSimilar(term));
    // the question is first as the end of the text is elided in a narrow table
    const QString question =
        similar.isEmpty() ? QString{} : tr("did you mean %1?").arg(similar) + " ";
    if(semantics->getVocabulary().getTerm(term)) {
        return question
            + tr("%1 is used, but not defined").arg(TermLook::kindName(term.kind));
    }
    auto parent = newClassParents.find(term.name);
    return question + tr("new %1").arg(TermLook::kindName(term.kind))
        + (term.kind == TermKind::CLASS && parent != newClassParents.end()
            ? " " + tr("extending %1").arg(QString::fromStdString(parent->second))
            : QString{})
        + (semantics->canDefine()
        ? ", " + tr("it will be added to the Ontology on save")
        : QString{});
}

QString ClaimsPanel::getUndefinedTermTooltip(const TermId& term) const
{
    if(semantics->getVocabulary().getTerm(term)) {
        return tr(
            "Used, but not defined - its definition might be in a Notebook which is "
            "not here, so it is not created on save. Define it in the Ontology if it "
            "is really missing.");
    }
    const bool path =
        term.kind == TermKind::CLASS && term.name.find('/') != string::npos;
    return (term.kind == TermKind::CLASS           ? tr("New class")
                : term.kind == TermKind::ATTRIBUTE ? tr("New attribute")
                                                   : tr("New relationship type"))
        + " - "
        + (semantics->canDefine() ? tr("it will be added to the Ontology on save")
                                  : tr("it will stay undefined: %1")
                                        .arg(TermLook::ontologyProblem(*semantics)))
        + (path ? "<br/>"
                   + tr(
                       "/ in the name does not make a hierarchy - use the last name "
                       "only, its place is given by a taxonomy (menu View/Ontology, "
                       "tab Help)")
                : QString{});
}

void ClaimsPanel::decorateRow(int row)
{
    decorateRow(row, isMissing(row) ? -1 : findDuplicate(customClaim(row), row));
}

void ClaimsPanel::decorateRow(int row, int same)
{
    if(!semantics || !customGroup || row < 0 || row >= customGroup->rowCount()) {
        return;
    }
    const SemanticVocabulary& vocabulary = semantics->getVocabulary();
    QStandardItem* term = customGroup->child(row, COL_TERM);
    QStandardItem* value = customGroup->child(row, COL_VALUE);
    string name = term->text().toStdString();

    bool known;
    QStringList notices{};
    if(isAttributes()) {
        known = vocabulary.isKnownAttribute(CaveId::normalizeKey(name));
        if(!known)
            notices << getUndefinedTermNotice(
                TermId{TermKind::ATTRIBUTE, CaveId::normalizeKey(name)});
    } else {
        name = CaveId::normalizeVerb(name);
        known = vocabulary.isKnownVerb(name);
        if(!known) notices << getUndefinedTermNotice(TermId{TermKind::VERB, name});
        string object = value->data(ROLE_ID).toString().toStdString();
        // show the class ID which is going to be saved, not what was typed
        string id = CaveId::objectId(name, object);
        if(id != object) {
            object = id;
            value->setData(QString::fromStdString(id), ROLE_ID);
            value->setText(getObjectDisplay(QString::fromStdString(id)));
        }
        bool dangling = semantics->isDangling(object);
        // open world: a class which does not fit is a warning, not an error
        QString misfit =
            dangling ? QString{} : getClassMisfit(vocabulary.getVerb(name), object);
        value->setForeground(
            dangling ? QColor(TermLook::COLOR_MISSING)
                     : palette().color(QPalette::Text));
        value->setIcon(
            misfit.isEmpty() ? QIcon{}
                             : style()->standardIcon(QStyle::SP_MessageBoxWarning));
        QString toolTip = TermLook::thingTooltip(*semantics, object);
        if(CaveId::isClassId(object) && !vocabulary.isKnownClass(object)) {
            const TermId clazz{TermKind::CLASS, CaveId::className(object)};
            toolTip += "<br/>" + getUndefinedTermTooltip(clazz);
            notices << getUndefinedTermNotice(clazz);
        }
        if(!misfit.isEmpty()) toolTip += "<br/>" + misfit.toHtmlEscaped();
        value->setToolTip(toolTip);
    }
    if(same >= 0) {
        notices.prepend(
            customClaim(row) == customClaim(same)
                ? tr("it is there twice - only one will be saved")
                : tr("it is there twice w/ another source, tags, confidence or "
                     "comment - remove one"));
    }
    value->setData(
        editable && !isMissing(row) ? notices.join("; ") : QString{}, ROLE_NOTICE);
    QFont font = term->font();
    font.setItalic(!known);
    term->setFont(font);
    if(isMissing(row)) {
        QString clazz = term->data(ROLE_EXPECTED).toString();
        term->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
        term->setToolTip(
            clazz.isEmpty()
                ? tr("Missing - expected by the class of this Notebook/Note")
                : editable ? tr("Expected by class '%1' - fill in the value, empty "
                                "rows are not saved")
                                 .arg(clazz)
                           : tr("Missing - expected by class '%1'").arg(clazz));
        return;
    }
    term->setForeground(palette().color(QPalette::Text));
    term->setToolTip(known
        ? getTermTooltip(QString::fromStdString(name))
        : getUndefinedTermTooltip(isAttributes()
            ? TermId{TermKind::ATTRIBUTE, CaveId::normalizeKey(name)}
            : TermId{TermKind::VERB, name}));

    if(isAttributes()) {
        // attribute w/ single value (multiple: false in the Ontology) must not repeat
        const AttributeTerm* a = vocabulary.getAttribute(CaveId::normalizeKey(name));
        bool duplicate{false};
        for(int r=0; a && !a->multiple && r<customGroup->rowCount(); r++) {
            duplicate |=
                r != row && customGroup->child(r, COL_TERM)->text() == term->text();
        }
        term->setIcon(
            duplicate ? style()->standardIcon(QStyle::SP_MessageBoxWarning) : QIcon{});
        if(duplicate) {
            term->setToolTip(
                tr("Attribute '%1' should have a single value").arg(term->text()));
        }
    }
}

void ClaimsPanel::decorateRows()
{
    // it is done after every edit: claims must not be compared one with another
    map<string,int> first{};
    for(int r=0; customGroup && r<customGroup->rowCount(); r++) {
        int same{-1};
        if(!isMissing(r)) {
            const auto known = first.emplace(duplicateKey(customClaim(r)), r);
            if(!known.second) same = known.first->second;
        }
        decorateRow(r, same);
    }
}

void ClaimsPanel::updateGroupTitles()
{
    if(customGroup) {
        QString title = tr("Custom (%1)").arg(getCustomCount());
        if(getMissingCount()) title += " · " + tr("%1 missing").arg(getMissingCount());
        customGroup->setText(title);
    }
    if(incomingGroup)
        incomingGroup->setText(tr("Incoming (%1)").arg(incomingGroup->rowCount()));
    if(systemGroup)
        systemGroup->setText(tr("Generated (%1)").arg(systemGroup->rowCount()));
}

void ClaimsPanel::clear()
{
    loading = true;
    model->removeRows(0, model->rowCount());
    customGroup = incomingGroup = systemGroup = nullptr;
    target = SemanticTarget{};
    newClassParents.clear();
    dirty = false;
    loading = false;
}

void ClaimsPanel::setTarget(Semantics* semantics, const SemanticTarget& target)
{
    clear();
    this->semantics = semantics;
    this->target = target;
    const bool isKnown = semantics && target.isValid();
    selfLabel->setVisible(isKnown);
    copyIdButton->setVisible(isKnown);
    if(!isKnown) {
        return;
    }

    const string claimId = semantics->getClaimId(target);
    selfLabel->setText(
        editable ? tr("ID: %1").arg(QString::fromStdString(claimId))
                 : TermLook::self(*semantics, target));
    selfLabel->setToolTip(TermLook::thingTooltip(*semantics, claimId));
    copyIdButton->setToolTip(tr("Copy %1 to use it in claims and queries")
                                 .arg(QString::fromStdString(claimId)));

    loading = true;
    vector<SemanticRow> custom = semantics->getCustomRows(target, isAttributes());
    vector<SemanticRow> incoming =
        isAttributes() ? vector<SemanticRow>{} : semantics->getIncomingRows(target);
    vector<SemanticRow> system = semantics->getSystemRows(target, isAttributes());
    // view mode shows what is missing, the editor gets expectations of unsaved classes
    // from SemanticEditTabs
    vector<SemanticExpectation> missing{};
    if(!editable) {
        for(const SemanticExpectation& e:semantics->getMissing(target)) {
            if(e.isAttribute() == isAttributes()) missing.push_back(e);
        }
    }

    if(editable || !custom.empty() || !missing.empty()) {
        customGroup = addGroup(tr("Custom"));
        addRows(customGroup, custom, editable, false);
        tree->setExpanded(customGroup->index(), true);
    }
    if(!incoming.empty()) {
        incomingGroup = addGroup(tr("Incoming"));
        addRows(incomingGroup, incoming, false, true);
        tree->setExpanded(incomingGroup->index(), true);
    }
    if(!system.empty()) {
        systemGroup = addGroup(tr("Generated"));
        addRows(systemGroup, system, false, true);
        tree->setExpanded(systemGroup->index(), true);
    }
    decorateRows();
    updateGroupTitles();
    if(quickAddLine) {
        quickAddLine->clear();
        updatePickers();
    }
    // a single file never has the Ontology - nothing to warn about
    QString problem = semantics->getOntologyState() == OntologyState::UNAVAILABLE
        ? QString{}
        : TermLook::ontologyProblem(*semantics);
    QStringList problems{};
    if(editable && !problem.isEmpty()) {
        problems << tr("⚠ New terms will not be defined: %1 (menu View/Ontology, tab "
                       "Ontology)")
                        .arg(problem);
    }
    const vector<ReferenceFinding>& references = semantics->checkReferences();
    if(any_of(
           references.begin(), references.end(),
           [&target](const ReferenceFinding& f) {
               return f.outlines.count(target.outline) > 0;
           }))
    {
        problems << tr(
            "⚠ Some claims or IDs of this Notebook wait for your decision (menu "
            "View/Ontology, tab Claims/References)");
    }
    problemLabel->setText(problems.join("\n"));
    problemLabel->setVisible(!problems.isEmpty());
    loading = false;
    setExpectations(missing);
}

CaveClaim ClaimsPanel::customClaim(int row) const
{
    CaveClaim c =
        customGroup->child(row, COL_TERM)->data(ROLE_CLAIM).value<CaveClaim>();
    string term = customGroup->child(row, COL_TERM)->text().trimmed().toStdString();
    if(isAttributes()) {
        c.verb = CAVE_VERB_HAS;
        c.key = term;
        c.value = customGroup->child(row, COL_VALUE)->text().trimmed().toStdString();
    } else {
        c.verb = term;
        c.key.clear();
        c.value = customGroup->child(row, COL_VALUE)
                      ->data(ROLE_ID)
                      .toString()
                      .trimmed()
                      .toStdString();
    }
    c.contexts = split(customGroup->child(row, COL_CONTEXT)->text(), '@');
    c.tags = split(customGroup->child(row, COL_TAGS)->text(), '#');
    bool ok{false};
    int confidence = customGroup->child(row, COL_CONFIDENCE)->text().toInt(&ok);
    c.confidence = ok ? qBound(0, confidence, 100) : CAVE_CONFIDENCE_UNSPECIFIED;
    c.comment = customGroup->child(row, COL_COMMENT)->text().trimmed().toStdString();
    return c;
}

vector<CaveClaim> ClaimsPanel::getClaims() const
{
    vector<CaveClaim> claims{};
    for(int r=0; customGroup && r<customGroup->rowCount(); r++) {
        if(!isMissing(r)) claims.push_back(customClaim(r));
    }
    return claims;
}

int ClaimsPanel::findDuplicate(const CaveClaim& claim, int end) const
{
    const string key = duplicateKey(claim);
    for(int r=0; r<end; r++) {
        if(!isMissing(r) && duplicateKey(customClaim(r)) == key) return r;
    }
    return -1;
}

string ClaimsPanel::duplicateKey(const CaveClaim& claim) const
{
    const CaveClaim c = normalized(claim);
    string key{c.negated ? "-" : "+"};
    for(const string& part:{c.verb, c.key, c.value}) key += part + '\n';
    for(const string& s:c.getScope()) key += s + '\n';
    return key;
}

/*
 * Editing
 */

void ClaimsPanel::markDirty()
{
    dirty = true;
    updateGroupTitles();
    emit signalChanged();
}

bool ClaimsPanel::addClaim(const CaveClaim& added)
{
    if(!customGroup) {
        return false;
    }
    const int present = findDuplicate(added, customGroup->rowCount());
    if(present >= 0) {
        tree->setExpanded(customGroup->index(), true);
        tree->setCurrentIndex(customGroup->child(present, COL_VALUE)->index());
        return false;
    }
    CaveClaim claim = added;
    claim.value = CaveId::objectId(claim.verb, claim.value);
    SemanticTarget t = !claim.isAttribute() && semantics
        ? semantics->resolve(claim.value)
        : SemanticTarget{};
    QString term = QString::fromStdString(
        claim.isAttribute() ? CaveId::normalizeKey(claim.key) : claim.verb);
    loading = true;
    // the claim fills its template row, other claims go above template rows
    int row{-1};
    for(int r=0; r<customGroup->rowCount() && row<0; r++) {
        if(isMissing(r) && customGroup->child(r, COL_TERM)->text() == term) {
            customGroup->removeRow(r);
            row = r;
        }
    }
    for(int r=0; r<customGroup->rowCount() && row<0; r++) {
        if(isMissing(r)) row = r;
    }
    if(row < 0) {
        row = customGroup->rowCount();
    }
    QList<QStandardItem*> items = createRow(claim, t, true, false);
    customGroup->insertRow(row, items);
    decorateRow(row);
    loading = false;
    tree->setExpanded(customGroup->index(), true);
    tree->setCurrentIndex(items[COL_VALUE]->index());
    markDirty();
    return true;
}

void ClaimsPanel::focusQuickAdd()
{
    if(quickAddLine) {
        quickAddLine->setFocus();
        quickAddLine->selectAll();
    }
}

ClaimsPanel::AddResult ClaimsPanel::addCave(QString text)
{
    text = text.trimmed();
    // whole claim (Copy as CAVE, .cave file): subject VERB ... > VERB ..., HAS key:
    // value > key: value
    string first = text.section(' ', 0, 0).toStdString();
    string second = text.section(' ', 1, 1).toStdString();
    if(!CaveId::isVerb(first) && first.find(':') == string::npos
       && CaveId::isVerb(second))
    {
        text = text.section(' ', 1).trimmed();
        first = second;
    }
    if(first == CAVE_VERB_HAS) {
        text = text.section(' ', 1).trimmed();
        first = text.section(' ', 0, 0).toStdString();
    }

    // relationship in attributes (VERB object) or attribute in relationships (key:
    // value) goes to the other panel
    bool relationship = isAttributes()
        ? CaveId::isVerb(first) && first != CAVE_VERB_HAS
        : first.find(':') == string::npos;
    CaveClaim claim{};
    bool parsed = relationship
        ? CaveParser::parseRelationship(text.toStdString(), claim)
        : CaveParser::parseAttribute(text.toStdString(), claim);
    // identity claims (IS mf/note, mf/name: ...) are generated
    const string& name = relationship ? claim.value : claim.key;
    if(!parsed || (SemanticVocabulary::isSystemName(name)
        && !(relationship && SemanticVocabulary::isDefinitionClass(name))))
    {
        return AddResult::NOT_PARSED;
    }
    if(relationship != isAttributes()) {
        return addClaim(claim) ? AddResult::ADDED : AddResult::PRESENT;
    }
    bool added{false};
    emit signalOtherKindClaim(claim, added);
    return added ? AddResult::ADDED_TO_OTHER : AddResult::PRESENT_IN_OTHER;
}

void ClaimsPanel::slotQuickAdd()
{
    QString text = quickAddLine->text().trimmed();
    if(text.isEmpty()) {
        return;
    }
    QString message{};
    switch(addCave(text)) {
    case AddResult::ADDED:
        quickAddLine->clear();
        break;
    case AddResult::ADDED_TO_OTHER:
        quickAddLine->clear();
        message =
            isAttributes() ? tr("Added to Relationships") : tr("Added to Attributes");
        break;
    case AddResult::PRESENT:
        // the text is kept: it might have a comment or tags which the row does not have
        message = claimAt(tree->currentIndex()).isSuggested()
            ? tr("Not added - it is suggested already: right click the selected row to "
                 "accept or reject it")
            : tr("Not added - it is there already (the selected row)");
        break;
    case AddResult::PRESENT_IN_OTHER:
        message = isAttributes()
            ? tr("Not added - it is in Relationships already")
            : tr("Not added - it is in Attributes already");
        break;
    case AddResult::NOT_PARSED:
        message = isAttributes()
            ? tr("Unable to parse attribute - use e.g. birthday: 2000-05-02")
            : tr("Unable to parse relationship - use e.g. LIKES chocolate");
    }
    if(!message.isEmpty()) {
        QToolTip::showText(
            quickAddLine->mapToGlobal(QPoint(0, quickAddLine->height())), message,
            quickAddLine);
    }
}

void ClaimsPanel::pasteCave(const QString& text)
{
    int added{0}, present{0}, skipped{0};
    for(const QString& raw:text.split('\n')) {
        QString line = raw.trimmed();
        // comments and prefix block headers (subject HAS) - the indented lines below
        // are claims
        if(line.isEmpty() || line.startsWith(';')
           || (line.count(' ') == 1
               && CaveId::isVerb(line.section(' ', 1).toStdString())))
        {
            continue;
        }
        const AddResult result = addCave(line);
        if(result == AddResult::NOT_PARSED) skipped++;
        else if(result == AddResult::PRESENT || result == AddResult::PRESENT_IN_OTHER)
            present++;
        else added++;
    }
    QString message = tr("%1 claim(s) pasted").arg(added);
    if(present)
        message += " " + tr("(%1 not added, they are there already)").arg(present);
    if(skipped) message += " " + tr("(%1 line(s) skipped)").arg(skipped);
    QToolTip::showText(
        quickAddLine->mapToGlobal(QPoint(0, quickAddLine->height())), message,
        quickAddLine);
}

int ClaimsPanel::currentCustomRow() const
{
    QModelIndex index = tree->currentIndex();
    if(customGroup && index.isValid() && index.parent() == customGroup->index()) {
        return index.row();
    }
    return -1;
}

bool ClaimsPanel::isMissing(int row) const
{
    if(!customGroup || row < 0 || row >= customGroup->rowCount()
       || !customGroup->child(row, COL_TERM)->data(ROLE_EXPECTED).isValid())
    {
        return false;
    }
    QStandardItem* value = customGroup->child(row, COL_VALUE);
    return (isAttributes() ? value->text() : value->data(ROLE_ID).toString())
        .trimmed()
        .isEmpty();
}

QString ClaimsPanel::getTabLabel() const
{
    QString label = isAttributes() ? tr("Attributes") : tr("Relationships");
    int custom = getCustomCount();
    int system = getSystemCount();
    int incoming = getIncomingCount();
    // the view tells what is missing in the group title only - its tabs are narrow
    int missing = editable ? getMissingCount() : 0;
    if(custom + system + incoming + missing) {
        QString counts = QString("%1/%2").arg(custom).arg(system);
        if(!isAttributes()) counts += QString("/%1").arg(incoming);
        if(missing) counts += ", " + tr("%1 missing").arg(missing);
        label += " (" + counts + ")";
    }
    if(dirty) label += " ●";
    return label;
}

QString ClaimsPanel::getTabToolTip() const
{
    QString toolTip = isAttributes()
        ? tr("Attributes: %1 custom / %2 generated")
            .arg(getCustomCount()).arg(getSystemCount())
        : tr("Relationships: %1 custom / %2 generated / %3 incoming")
            .arg(getCustomCount()).arg(getSystemCount()).arg(getIncomingCount());
    if(dirty) toolTip += "\n" + tr("● = there are unsaved changes");
    return toolTip + "\n" + nextTabHint();
}

QString ClaimsPanel::nextTabHint()
{
    return tr("%1 shows the next tab")
        .arg(nextTabShortcut().toString(QKeySequence::NativeText));
}

int ClaimsPanel::getMissingCount() const
{
    int count{0};
    for(int r=0; customGroup && r<customGroup->rowCount(); r++) {
        if(isMissing(r)) count++;
    }
    return count;
}

void ClaimsPanel::setExpectations(const vector<SemanticExpectation>& expectations)
{
    if(!customGroup) {
        return;
    }
    loading = true;
    // drop template rows which were not filled in - they are recreated below
    for(int r=customGroup->rowCount()-1; r>=0; r--) {
        if(isMissing(r)) customGroup->removeRow(r);
    }
    for(const SemanticExpectation& e:expectations) {
        if(e.isAttribute() != isAttributes()) {
            continue;
        }
        QString term = QString::fromStdString(e.term);
        bool present{false};
        for(int r=0; r<customGroup->rowCount(); r++) {
            present |= customGroup->child(r, COL_TERM)->text() == term;
        }
        if(!present) {
            CaveClaim claim = isAttributes() ? CaveClaim::attribute(e.term, "")
                                             : CaveClaim::relationship(e.term, "");
            QList<QStandardItem*> row =
                createRow(claim, SemanticTarget{}, editable, false);
            row[COL_TERM]->setData(QString::fromStdString(e.clazz), ROLE_EXPECTED);
            for(QStandardItem* item:row) item->setToolTip(QString{});
            customGroup->appendRow(row);
            decorateRow(customGroup->rowCount()-1);
        }
    }
    updateGroupTitles();
    tree->setExpanded(customGroup->index(), true);
    loading = false;
}

CaveClaim ClaimsPanel::claimAt(const QModelIndex& index) const
{
    if(customGroup && index.parent() == customGroup->index()) {
        // edited values are in the cells
        int skipped{0};
        for(int r=0; r<index.row(); r++) if(isMissing(r)) skipped++;
        vector<CaveClaim> claims = getClaims();
        size_t i = static_cast<size_t>(index.row() - skipped);
        if(!isMissing(index.row()) && i < claims.size()) return claims[i];
    }
    return index.sibling(index.row(), COL_TERM).data(ROLE_CLAIM).value<CaveClaim>();
}

QString ClaimsPanel::getSimilarQuery(const QModelIndex& index) const
{
    if(!index.isValid() || !index.parent().isValid()) {
        return QString{};
    }
    return QString::fromStdString(SemanticQuery::similarTo(claimAt(index)));
}

void ClaimsPanel::slotRemove()
{
    int row = currentCustomRow();
    if(row >= 0) {
        customGroup->removeRow(row);
        loading = true;
        decorateRows();
        loading = false;
        markDirty();
    }
}

void ClaimsPanel::moveCustomRow(int delta)
{
    int row = currentCustomRow();
    int to = row + delta;
    if(row >= 0 && to >= 0 && to < customGroup->rowCount()) {
        QList<QStandardItem*> items = customGroup->takeRow(row);
        customGroup->insertRow(to, items);
        loading = true;
        decorateRows();
        loading = false;
        tree->setCurrentIndex(customGroup->child(to, COL_TERM)->index());
        markDirty();
    }
}

void ClaimsPanel::slotUp() { moveCustomRow(-1); }
void ClaimsPanel::slotDown() { moveCustomRow(1); }

void ClaimsPanel::slotAdvancedColumns(bool show)
{
    tree->setColumnHidden(COL_CONTEXT, !show);
    tree->setColumnHidden(COL_TAGS, !show);
    tree->setColumnHidden(COL_CONFIDENCE, !show);
    // view mode is compact: comment is in the tooltip
    tree->setColumnHidden(COL_COMMENT, !editable);
}

void ClaimsPanel::slotItemChanged(QStandardItem* item)
{
    if(loading || !customGroup || item->parent() != customGroup) {
        return;
    }
    loading = true;
    decorateRows();
    loading = false;
    updatePickers();
    markDirty();
}

void ClaimsPanel::slotActivated(const QModelIndex& index)
{
    if(!index.isValid() || !index.parent().isValid()) {
        return;
    }
    // navigation is offered in view mode only - edit mode would lose unsaved changes
    bool readOnly = !(model->itemFromIndex(index)->flags() & Qt::ItemIsEditable);
    if(editable && !readOnly) {
        return;
    }
    QModelIndex termIndex = index.sibling(index.row(), COL_TERM);
    QString value = index.sibling(index.row(), COL_VALUE).data().toString();
    if(isAttributes() && QUrl(value).scheme().startsWith("http")) {
        QDesktopServices::openUrl(QUrl{value});
        return;
    }
    // O/N > open it, anything else (value, class, free entity) > find things which
    // share it
    Outline* o = termIndex.data(ROLE_OUTLINE).value<Outline*>();
    Note* n = termIndex.data(ROLE_NOTE).value<Note*>();
    if(o) {
        if(!editable) emit signalNavigate(o, n);
    } else if(!(customGroup && index.parent() == customGroup->index()
                && isMissing(index.row())))
    {
        emit signalQuery(getSimilarQuery(index));
    }
}

bool ClaimsPanel::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == quickAddLine && event->type() == QEvent::KeyPress
       && static_cast<QKeyEvent*>(event)->matches(QKeySequence::Paste))
    {
        // more lines of CAVE (Copy as CAVE, .cave file, LLM chat) > more claims
        QString text = QApplication::clipboard()->text().trimmed();
        if(text.contains('\n')) {
            pasteCave(text);
            return true;
        }
    }
    if(editable && watched == tree && event->type() == QEvent::KeyPress) {
        // inline editors get their own key events - these are tree (navigation) keys
        // only
        QKeyEvent* key = static_cast<QKeyEvent*>(event);
        if(key->key() == Qt::Key_Delete) {
            slotRemove();
            return true;
        }
        if(key->modifiers() & Qt::AltModifier) {
            if(key->key() == Qt::Key_Up) { slotUp(); return true; }
            if(key->key() == Qt::Key_Down) { slotDown(); return true; }
        }
    }
    return QWidget::eventFilter(watched, event);
}

/*
 * Pickers
 */

void ClaimsPanel::updatePickers()
{
    if(!pickNoteButton) {
        return;
    }
    const int row = currentCustomRow();
    const QString verb = row >= 0
        ? customGroup->child(row, COL_TERM)->text()
        : quickAddLine->text().section(' ', 0, 0);
    const bool clazz = CaveId::isClassVerb(CaveId::normalizeVerb(verb.toStdString()));
    const QString needsClass =
        tr("%1 needs a class - use Pick Class...").arg(verb.toUpper());
    pickNotebookButton->setEnabled(!clazz);
    pickNotebookButton->setToolTip(
        clazz ? needsClass
              : tr("Choose a Notebook to be the object of the selected (or new) "
                   "relationship"));
    pickNoteButton->setEnabled(!clazz);
    pickNoteButton->setToolTip(clazz
        ? needsClass
        : tr("Choose a Note to be the object of the selected (or new) relationship"));
}

void ClaimsPanel::setObjectOfCurrentRow(const string& id)
{
    int row = currentCustomRow();
    if(row >= 0) {
        QStandardItem* value = customGroup->child(row, COL_VALUE);
        QString qid = QString::fromStdString(id);
        value->setData(qid, ROLE_ID);
        value->setText(getObjectDisplay(qid));
    } else {
        // new relationship: keep verb typed in quick-add line (if any)
        QString verb = quickAddLine->text().section(' ', 0, 0);
        quickAddLine->setText(
            (CaveId::isVerb(verb.toStdString()) ? verb + " " : QString{})
            + QString::fromStdString(id));
        if(verb.isEmpty() || !CaveId::isVerb(verb.toStdString())) {
            quickAddLine->setCursorPosition(0);
        }
        quickAddLine->setFocus();
    }
}

void ClaimsPanel::slotPickNotebook()
{
    if(!semantics) return;
    if(!findOutlineDialog) {
        findOutlineDialog = new FindThingByNameDialog{this};
        findOutlineDialog->setWindowTitle(tr("Pick Notebook"));
        QObject::connect(
            findOutlineDialog, SIGNAL(searchFinished()), this,
            SLOT(slotPickNotebookChosen()));
    }
    vector<Thing*> outlines{
        semantics->getOutlines().begin(), semantics->getOutlines().end()};
    findOutlineDialog->show(outlines);
}

void ClaimsPanel::slotPickNote()
{
    if(!semantics) return;
    if(!findNoteDialog) {
        findNoteDialog = new FindNoteByNameDialog{this};
        findNoteDialog->setWindowTitle(tr("Pick Note"));
        QObject::connect(
            findNoteDialog, SIGNAL(searchFinished()), this, SLOT(slotPickNoteChosen()));
    }
    vector<Note*> notes{};
    for(Outline* o:semantics->getOutlines()) {
        notes.insert(notes.end(), o->getNotes().begin(), o->getNotes().end());
    }
    findNoteDialog->clearScope();
    findNoteDialog->show(notes);
}

void ClaimsPanel::slotPickClass()
{
    if(!semantics) return;
    // start w/ the class which is there already
    const int row = currentCustomRow();
    const QString object = row >= 0
        ? customGroup->child(row, COL_VALUE)->data(ROLE_ID).toString()
        : quickAddLine->text().section(' ', 1).trimmed();
    const QString verb = row >= 0
        ? customGroup->child(row, COL_TERM)->text()
        : quickAddLine->text().section(' ', 0, 0);
    const bool clazz = CaveId::isClassId(object.toStdString())
        || CaveId::isClassVerb(CaveId::normalizeVerb(verb.toStdString()));
    PickClassDialog dialog{
        *semantics, clazz ? CaveId::className(object.toStdString()) : string{}, this};
    if(dialog.exec() != QDialog::Accepted || dialog.getClass().empty()) {
        return;
    }
    const string parent = dialog.getParentOfNew();
    newClassParents.erase(dialog.getClass());
    if(!parent.empty()) newClassParents[dialog.getClass()] = parent;
    // what a class is used for w/o a relationship
    if(row < 0 && verb.isEmpty()) quickAddLine->setText(QString{CAVE_VERB_IS} + " ");
    setObjectOfCurrentRow(CaveId::classId(dialog.getClass()));
    // the parent might be the only change
    if(row >= 0) {
        loading = true;
        decorateRows();
        loading = false;
        markDirty();
    }
}

void ClaimsPanel::slotPickNotebookChosen()
{
    Outline* o = dynamic_cast<Outline*>(findOutlineDialog->getChoice());
    if(o) {
        setObjectOfCurrentRow(semantics->getId(SemanticTarget::of(o)));
    }
}

void ClaimsPanel::slotPickNoteChosen()
{
    Note* n = dynamic_cast<Note*>(findNoteDialog->getChoice());
    if(n) {
        setObjectOfCurrentRow(semantics->getId(SemanticTarget::of(n)));
    }
}

/*
 * Delegate support
 */

QStringList ClaimsPanel::getTermCompletions() const
{
    QStringList terms{};
    if(semantics) {
        const SemanticVocabulary& vocabulary = semantics->getVocabulary();
        if(isAttributes()) {
            for(const auto& a:vocabulary.getAttributes()) {
                if(a.second.origin != TermOrigin::SYSTEM)
                    terms << QString::fromStdString(a.first);
            }
        } else {
            for(const auto& v:vocabulary.getVerbs()) {
                if(v.second.origin != TermOrigin::SYSTEM)
                    terms << QString::fromStdString(v.first);
            }
        }
    }
    return terms;
}

const SemanticTerm* ClaimsPanel::getTerm(const QString& name) const
{
    if(!semantics) {
        return nullptr;
    }
    const SemanticVocabulary& vocabulary = semantics->getVocabulary();
    return isAttributes()
        ? static_cast<const SemanticTerm*>(
              vocabulary.getAttribute(CaveId::normalizeKey(name.toStdString())))
        : vocabulary.getVerb(CaveId::normalizeVerb(name.toStdString()));
}

QIcon ClaimsPanel::getTermIcon(const QString& name) const
{
    const SemanticTerm* t = getTerm(name);
    // verbs are always colored (palette), attributes when the Ontology says so
    return TermLook::colorIcon(
        t ? t->color
            : isAttributes() ? string{}
                             : SemanticVocabulary::defaultColor(name.toStdString()));
}

QString ClaimsPanel::getTermTooltip(const QString& name) const
{
    if(!semantics) {
        return name.toHtmlEscaped();
    }
    const SemanticVocabulary& vocabulary = semantics->getVocabulary();
    return isAttributes()
        ? TermLook::tooltip(
              vocabulary.getAttribute(CaveId::normalizeKey(name.toStdString())),
              name.toStdString())
        : TermLook::tooltip(
              vocabulary.getVerb(CaveId::normalizeVerb(name.toStdString())),
              name.toStdString());
}

QString ClaimsPanel::getClassMisfit(const VerbTerm* verb, const string& object) const
{
    if(!verb || !semantics) {
        return QString{};
    }
    if(!verb->objectClass.empty()
       && !contains(
           semantics->getClassesOf(object), CaveId::classId(verb->objectClass)))
    {
        return tr("%1 expects the object to be %2")
            .arg(
                QString::fromStdString(verb->name),
                QString::fromStdString(verb->objectClass));
    }
    if(!verb->subjectClass.empty()) {
        // classes of the edited thing include its unsaved IS claims
        vector<string> classes = semantics->getClassesOf(semantics->getId(target));
        for(const CaveClaim& c:getClaims()) {
            if(c.verb == CAVE_VERB_IS) {
                for(const string& s:semantics->getClassClosure(c.value))
                    classes.push_back(s);
            }
        }
        if(!contains(classes, CaveId::classId(verb->subjectClass))) {
            return tr("%1 expects the subject to be %2")
                .arg(
                    QString::fromStdString(verb->name),
                    QString::fromStdString(verb->subjectClass));
        }
    }
    return QString{};
}

void ClaimsPanel::slotContextMenu(const QPoint& pos)
{
    QModelIndex index = tree->indexAt(pos);
    if(!index.isValid() || !index.parent().isValid()) {
        return;
    }
    QMenu menu{this};
    QString query = getSimilarQuery(index);
    QAction* find = menu.addAction(
        QIcon(":/menu-icons/find.svg"), tr("Find Similar: %1").arg(query));
    QAction* copy = menu.addAction(tr("Copy as CAVE"));
    QAction* copyValue{nullptr};
    const QString value = QString::fromStdString(claimAt(index).value);
    if(isAttributes() && !value.isEmpty()) {
        copyValue = menu.addAction(QIcon(":/menu-icons/copy.svg"), tr("Copy Value"));
    }
    QAction* accept{nullptr};
    QAction* reject{nullptr};
    if(editable && customGroup && index.parent() == customGroup->index()
       && claimAt(index).isSuggested())
    {
        menu.addSeparator();
        accept = menu.addAction(tr("&Accept Suggestion"));
        reject = menu.addAction(tr("&Reject Suggestion"));
    }
    QAction* chosen = menu.exec(tree->viewport()->mapToGlobal(pos));
    if(chosen && (chosen == accept || chosen == reject)) {
        reviewSuggestion(index.row(), chosen == accept);
    } else if(chosen == find) {
        emit signalQuery(query);
    } else if(chosen == copy) {
        string subject = semantics ? semantics->getId(target) : string{};
        QApplication::clipboard()->setText(
            QString::fromStdString(CaveWriter::toLine(subject, claimAt(index))));
    } else if(chosen && chosen == copyValue) {
        QApplication::clipboard()->setText(value);
    }
}

void ClaimsPanel::reviewSuggestion(int row, bool accepted)
{
    CaveClaim c =
        customGroup->child(row, COL_TERM)->data(ROLE_CLAIM).value<CaveClaim>();
    accepted ? c.accept() : c.reject();
    QList<QStandardItem*> cells{};
    for(int col=0; col<COL_COUNT; col++) cells << customGroup->child(row, col);
    loading = true;
    cells[COL_TERM]->setData(QVariant::fromValue(c), ROLE_CLAIM);
    cells[COL_TAGS]->setText(join(c.tags, "#"));
    cells[COL_CONFIDENCE]->setText(QString{});
    for(QStandardItem* item:cells) {
        QFont font = item->font();
        font.setItalic(false);
        font.setStrikeOut(c.negated);
        item->setFont(font);
        item->setForeground(palette().color(QPalette::Text));
    }
    loading = false;
    decorateRows();
    markDirty();
}

const AttributeTerm* ClaimsPanel::getAttributeTerm(const QModelIndex& index) const
{
    if(!semantics || !isAttributes()) {
        return nullptr;
    }
    string key = CaveId::normalizeKey(
        index.sibling(index.row(), COL_TERM).data().toString().toStdString());
    return semantics->getVocabulary().getAttribute(key);
}

}
