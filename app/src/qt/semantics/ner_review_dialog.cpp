/*
 ner_review_dialog.cpp     MindForger thinking notebook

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
#include "ner_review_dialog.h"

#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

constexpr int COL_NAME = 0;
constexpr int COL_CLASS = 1;
constexpr int COL_STATUS = 2;
constexpr int COL_FOUND = 3;
constexpr int DETAILS_LINES = 8;
constexpr size_t MAX_MENTIONS = 20;

QString toHtml(const string& s)
{
    return QString::fromStdString(s).toHtmlEscaped();
}

QString wordsOf(const NerMention& mention)
{
    QStringList words{};
    for(const string& w:mention.words)
        words << "\"" + QString::fromStdString(w) + "\"";
    return words.join(", ");
}

} // anonymous namespace

NerReviewDialog::NerReviewDialog(
    Semantics& semantics,
    const SemanticNer& ner,
    const QString& notice,
    QWidget* parent)
    : QDialog(parent),
      semantics(semantics),
      ner(ner)
{
    setWindowTitle(tr("NER: Review"));
    for(const NerEntity& e:ner.getEntities()) {
        rows.push_back(Row{e, e.isDecided(), false});
    }

    QLabel* help = new QLabel{
        tr("Checked names are saved: Notes and Notebooks will MENTION them. Unchecked "
           "ones can be proposed again, rejected ones never. Double click the name of "
           "a new thing to correct it."),
        this};
    help->setWordWrap(true);
    help->setEnabled(false);
    QLabel* noticeLabel = new QLabel{"⚠ " + notice, this};
    noticeLabel->setWordWrap(true);
    noticeLabel->setVisible(!notice.isEmpty());

    table = new QTableWidget{static_cast<int>(rows.size()), 4, this};
    table->setHorizontalHeaderLabels(
        {tr("Name"), tr("Class"), tr("Status"), tr("Found in")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(
        QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setSectionResizeMode(COL_FOUND, QHeaderView::Stretch);
    details = new QTextBrowser{this};
    details->setOpenLinks(false);
    details->setFixedHeight(
        fontMetrics().lineSpacing() * DETAILS_LINES + 2 * details->frameWidth() + 8);

    thingCombo = new QComboBox{this};
    // names are long - they must not widen the dialog
    thingCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    thingCombo->setMinimumContentsLength(30);
    QLabel* thingLabel = new QLabel{tr("&It is:"), this};
    thingLabel->setBuddy(thingCombo);
    QHBoxLayout* thing = new QHBoxLayout{};
    thing->addWidget(thingLabel);
    thing->addWidget(thingCombo, 1);

    QPushButton* allButton = new QPushButton{tr("Check &All"), this};
    QPushButton* noneButton = new QPushButton{tr("Check &None"), this};
    rejectButton = new QPushButton{tr("&Reject"), this};
    rejectButton->setToolTip(
        tr("The selected name is wrong - never propose it again (when saved)"));
    improveButton = new QPushButton{tr("Improve &Prompt..."), this};
    improveButton->setToolTip(
        tr("Change what NER looks for and find again - nothing is saved now"));
    saveButton = new QPushButton{tr("&Save"), this};
    QPushButton* cancelButton = new QPushButton{tr("Cancel"), this};
    for(QPushButton* b:
        {allButton, noneButton, rejectButton, improveButton, cancelButton})
        b->setAutoDefault(false);
    saveButton->setDefault(true);
    statusLabel = new QLabel{this};
    QHBoxLayout* buttons = new QHBoxLayout{};
    buttons->addWidget(allButton);
    buttons->addWidget(noneButton);
    buttons->addWidget(rejectButton);
    buttons->addWidget(improveButton);
    buttons->addStretch();
    buttons->addWidget(saveButton);
    buttons->addWidget(cancelButton);

    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(help);
    layout->addWidget(noticeLabel);
    layout->addWidget(table, 1);
    layout->addWidget(details);
    layout->addLayout(thing);
    layout->addWidget(statusLabel);
    layout->addLayout(buttons);
    setLayout(layout);

    for(int row=0; row<table->rowCount(); row++) {
        for(int c=0; c<table->columnCount(); c++)
            table->setItem(row, c, new QTableWidgetItem{});
        showRow(row);
    }
    table->resizeColumnsToContents();
    const int maxWidth = fontMetrics().averageCharWidth() * 40;
    for(int c:{COL_NAME, COL_CLASS, COL_STATUS})
        table->setColumnWidth(c, qMin(table->columnWidth(c), maxWidth));

    QObject::connect(
        table, &QTableWidget::currentCellChanged, this,
        [this](int row, int, int previousRow, int) {
            if(row != previousRow) showDetails();
        });
    QObject::connect(
        table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
            if(item->column() != COL_NAME) return;
            Row& r = rows[static_cast<size_t>(item->row())];
            const string name = item->text().simplified().toStdString();
            const bool checked = item->checkState() == Qt::Checked;
            if(name != r.entity.name && r.entity.isNew()) {
                this->ner.rename(r.entity, name);
                // a name w/o any letter is ignored: showRow() returns the former one
                if(r.entity.name == name) {
                    r.rejected = false;
                    r.accepted = r.entity.isDecided();
                }
            } else if(checked != r.accepted) {
                // undecided thing can't be saved: the user has to choose first
                r.accepted = checked && r.entity.isDecided();
                if(checked) r.rejected = false;
            }
            showRow(item->row());
            showDetails();
        });
    QObject::connect(
        thingCombo, QOverload<int>::of(&QComboBox::activated), this, [this]() {
            Row* r = current();
            if(!r) return;
            r->entity.id = thingCombo->currentData().toString().toStdString();
            r->accepted = r->entity.isDecided();
            r->rejected = false;
            showRow(table->currentRow());
            showDetails();
        });
    QObject::connect(
        allButton, &QPushButton::clicked, this, [this]() { checkAll(true); });
    QObject::connect(
        noneButton, &QPushButton::clicked, this, [this]() { checkAll(false); });
    QObject::connect(rejectButton, &QPushButton::clicked, this, [this]() {
        Row* r = current();
        if(!r) return;
        r->rejected = !r->rejected;
        if(r->rejected) r->accepted = false;
        showRow(table->currentRow());
        showDetails();
    });
    QObject::connect(improveButton, &QPushButton::clicked, this, [this]() {
        if(const Row* r = current()) classToImprove = r->entity.clazz;
        reject();
    });
    QObject::connect(saveButton, &QPushButton::clicked, this, &QDialog::accept);
    QObject::connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    if(table->rowCount()) table->setCurrentCell(0, COL_NAME);
    showDetails();
    resize(fontMetrics().averageCharWidth()*110, fontMetrics().lineSpacing()*34);
}

NerReviewDialog::Row* NerReviewDialog::current()
{
    const int row = table->currentRow();
    return row < 0 ? nullptr : &rows[static_cast<size_t>(row)];
}

void NerReviewDialog::showRow(int row)
{
    const Row& r = rows[static_cast<size_t>(row)];
    const NerEntity& e = r.entity;
    const bool isBlocked = table->blockSignals(true);

    QTableWidgetItem* name = table->item(row, COL_NAME);
    name->setText(QString::fromStdString(e.name));
    name->setCheckState(r.accepted ? Qt::Checked : Qt::Unchecked);
    // the name of an existing thing is not changed here
    name->setFlags(
        Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable
        | (e.isNew() ? Qt::ItemIsEditable : Qt::NoItemFlags));
    QFont font = table->font();
    font.setStrikeOut(r.rejected);
    name->setFont(font);

    table->item(row, COL_CLASS)->setText(QString::fromStdString(e.clazz));
    const QString status = r.rejected ? tr("rejected")
        : !e.isDecided()              ? "⚠ " + tr("choose which one")
        : e.isNew()
        ? semantics.getVocabulary().isPerNotebook(e.clazz) ? tr("new in this Notebook")
                                                           : tr("new")
            : tr("existing: %1").arg(TermLook::kindName(semantics.getKind(e.id)));
    table->item(row, COL_STATUS)->setText(status);

    QStringList found{};
    for(const NerMention& m:e.mentions) {
        found << QString::fromStdString(m.target.getName()) + ": " + wordsOf(m);
    }
    table->item(row, COL_FOUND)->setText(
        (e.mentions.size() > 1 ? tr("%1x").arg(e.mentions.size()) + " " : QString{})
        + found.join("; "));
    for(int c:{COL_CLASS, COL_STATUS, COL_FOUND}) {
        table->item(row, c)->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
    }
    table->blockSignals(isBlocked);
    updateButtons();
}

void NerReviewDialog::showDetails()
{
    thingCombo->clear();
    Row* r = current();
    thingCombo->setEnabled(r);
    rejectButton->setEnabled(r);
    improveButton->setEnabled(r);
    if(!r) {
        details->clear();
        return;
    }
    const NerEntity& e = r->entity;
    rejectButton->setText(r->rejected ? tr("Undo &Reject") : tr("&Reject"));

    if(!e.isDecided()) thingCombo->addItem(tr("Choose..."), QString{});
    for(const string& id:e.candidates) {
        const SemanticTarget t = semantics.resolve(id);
        thingCombo->addItem(
            t.isValid() ? TermLook::place(t) : TermLook::thing(semantics, id),
            QString::fromStdString(id));
    }
    if(!e.newId.empty()) {
        thingCombo->addItem(
            tr("New %1: %2").arg(
                QString::fromStdString(e.clazz), QString::fromStdString(e.newId)),
            QString::fromStdString(e.newId));
    }
    thingCombo->setCurrentIndex(
        qMax(0, thingCombo->findData(QString::fromStdString(e.id))));

    QString html{};
    for(size_t i=0; i<e.mentions.size() && i<MAX_MENTIONS; i++) {
        const NerMention& m = e.mentions[i];
        html += (i ? "<br/>" : "") + QString{"<b>"} + toHtml(m.target.getName())
            + "</b>: " + toHtml(m.context);
    }
    if(e.mentions.size() > MAX_MENTIONS)
        html += "<br/>" + tr("... and %1 more").arg(e.mentions.size() - MAX_MENTIONS);
    details->setHtml(html);
}

void NerReviewDialog::checkAll(bool checked)
{
    for(size_t i=0; i<rows.size(); i++) {
        Row& r = rows[i];
        // decisions which were made by the user stay
        r.accepted = checked && !r.rejected && r.entity.isDecided();
        showRow(static_cast<int>(i));
    }
}

void NerReviewDialog::updateButtons()
{
    const size_t accepted = getAccepted().size();
    const size_t rejected = getRejected().size();
    statusLabel->setText(
        tr("%1 to be saved, %2 rejected, %3 left for later")
            .arg(accepted)
            .arg(rejected)
            .arg(rows.size() - accepted - rejected));
    saveButton->setEnabled(accepted + rejected);
}

vector<NerEntity> NerReviewDialog::getAccepted() const
{
    vector<NerEntity> entities{};
    for(const Row& r:rows) if(r.accepted) entities.push_back(r.entity);
    return entities;
}

vector<NerEntity> NerReviewDialog::getRejected() const
{
    vector<NerEntity> entities{};
    for(const Row& r:rows) if(r.rejected) entities.push_back(r.entity);
    return entities;
}

}
