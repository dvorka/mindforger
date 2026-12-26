/*
 pick_class_dialog.cpp     MindForger thinking notebook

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
#include "pick_class_dialog.h"

#include "../../lib/src/mind/semantics/cave_id.h"
#include "term_look.h"

namespace m8r {

using namespace std;

PickClassDialog::PickClassDialog(
    Semantics& semantics, const string& clazz, QWidget* parent)
    : QDialog(parent),
      semantics(semantics),
      isNew{false}
{
    setWindowTitle(tr("Pick Class"));

    QLabel* help = new QLabel{
        tr("A class says what a thing is. A child class is a special case of its "
           "parent - queries for the parent find instances of its children too. Choose "
           "mf/class to define a class by this Note, or mf/taxonomy to make it the "
           "root of a tree of classes. Other mf classes are generated."),
        this};
    help->setWordWrap(true);
    help->setEnabled(false);
    nameLine = new QLineEdit{this};
    nameLine->setClearButtonEnabled(true);
    nameLine->setPlaceholderText(tr("Find a class, or type the name of a new one..."));
    nameLine->installEventFilter(this);

    model = new QStandardItemModel{this};
    model->setHorizontalHeaderLabels({tr("Class"), tr("Description"), tr("Uses")});
    proxy = new QSortFilterProxyModel{this};
    proxy->setSourceModel(model);
    // parents of the found classes stay visible
    proxy->setRecursiveFilteringEnabled(true);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    tree = new QTreeView{this};
    tree->setModel(proxy);
    tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree->setAlternatingRowColors(true);
    tree->setUniformRowHeights(true);
    tree->header()->setStretchLastSection(false);
    details = new QTextBrowser{this};
    details->setOpenLinks(false);
    details->setFixedHeight(
        fontMetrics().lineSpacing() * 4 + 2 * details->frameWidth() + 8);

    newLabel = new QLabel{this};
    newLabel->setWordWrap(true);
    parentCombo = new QComboBox{this};
    QHBoxLayout* newLayout = new QHBoxLayout{};
    newLayout->addWidget(newLabel, 1);
    newLayout->addWidget(new QLabel{tr("Extends:"), this});
    newLayout->addWidget(parentCombo);

    newButton = new QPushButton{tr("Use &New Class"), this};
    newButton->setAutoDefault(false);
    chooseButton = new QPushButton{tr("&Choose"), this};
    chooseButton->setDefault(true);
    QPushButton* cancelButton = new QPushButton{tr("Cancel"), this};
    cancelButton->setAutoDefault(false);
    QHBoxLayout* buttons = new QHBoxLayout{};
    buttons->addStretch();
    buttons->addWidget(newButton);
    buttons->addWidget(chooseButton);
    buttons->addWidget(cancelButton);

    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(help);
    layout->addWidget(nameLine);
    layout->addWidget(tree, 1);
    layout->addWidget(details);
    layout->addLayout(newLayout);
    layout->addLayout(buttons);
    setLayout(layout);

    fill();
    tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);

    QObject::connect(nameLine, &QLineEdit::textChanged, this, [this]() { refresh(); });
    QObject::connect(
        tree->selectionModel(), &QItemSelectionModel::currentChanged, this, [this]() {
            const string selected = getSelected();
            details->setHtml(
                selected.empty()
                    ? QString{}
                    : TermLook::tooltip(
                          this->semantics.getVocabulary().getClass(selected),
                          CaveId::classId(selected)));
            chooseButton->setEnabled(!selected.empty());
        });
    QObject::connect(tree, &QTreeView::doubleClicked, this, [this]() { accept(); });
    QObject::connect(chooseButton, &QPushButton::clicked, this, &QDialog::accept);
    QObject::connect(newButton, &QPushButton::clicked, this, [this]() {
        isNew = true;
        accept();
    });
    QObject::connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    nameLine->setText(QString::fromStdString(clazz));
    nameLine->selectAll();
    refresh();
    resize(fontMetrics().averageCharWidth()*100, fontMetrics().lineSpacing()*30);
}

void PickClassDialog::fill()
{
    const SemanticVocabulary& vocabulary = semantics.getVocabulary();
    const SemanticUses uses = semantics.getUses();
    parentCombo->addItem(tr("(no parent)"));
    // the last item of every depth
    vector<QStandardItem*> path{model->invisibleRootItem()};
    for(const ClassNode& node:semantics.getClassTree()) {
        const ClassTerm* c = vocabulary.getClass(node.name);
        const QString name = QString::fromStdString(node.name);
        const QString text
            = TermLook::classIcon(c) + " " + TermLook::term(TermKind::CLASS, c);
        QStandardItem* item = new QStandardItem{text};
        // spaces and hyphens are the same for the user
        item->setData(text + " " + QString{name}.replace('-', ' '), Qt::UserRole);
        item->setData(name, ROLE_CLASS);
        QStandardItem* usesItem = new QStandardItem{};
        auto u = uses.classes.find(node.name);
        usesItem->setData(
            static_cast<qulonglong>(u == uses.classes.end() ? 0 : u->second),
            Qt::DisplayRole);
        path.resize(node.depth+1);
        path.back()->appendRow(
            {item, new QStandardItem{QString::fromStdString(c->description)},
             usesItem});
        path.push_back(item);
        if(parentCombo->findData(name) < 0) {
            parentCombo->addItem(TermLook::classInTree(semantics, c), name);
        }
    }
    // generated classes which say that the Note is a definition of a term
    for(const auto& c:vocabulary.getClasses()) {
        if(!SemanticVocabulary::isDefinitionClass(c.first)) continue;
        const QString name = QString::fromStdString(c.first);
        const QString text = TermLook::kindIcon(TermKind::CLASS) + " " + name;
        QStandardItem* item = new QStandardItem{text};
        item->setData(text, Qt::UserRole);
        item->setData(name, ROLE_CLASS);
        QStandardItem* usesItem = new QStandardItem{};
        auto u = uses.classes.find(c.first);
        usesItem->setData(
            static_cast<qulonglong>(u == uses.classes.end() ? 0 : u->second),
            Qt::DisplayRole);
        model->appendRow(
            {item, new QStandardItem{QString::fromStdString(c.second.description)},
             usesItem});
    }
    proxy->setFilterRole(Qt::UserRole);
}

void PickClassDialog::refresh()
{
    proxy->setFilterFixedString(nameLine->text().trimmed());
    tree->expandAll();
    // the first class which has the text, not its parent
    QModelIndex found{};
    const QString text = nameLine->text().trimmed();
    for(QModelIndex i = proxy->index(0, 0);
        !text.isEmpty() && i.isValid() && !found.isValid(); i = tree->indexBelow(i))
    {
        if(i.data(Qt::UserRole).toString().contains(text, Qt::CaseInsensitive))
            found = i;
    }
    tree->setCurrentIndex(found);
    chooseButton->setEnabled(found.isValid());

    const string typed = getTyped();
    const bool canBeNew = !typed.empty()
        && !SemanticVocabulary::isSystemName(typed)
        && !semantics.getVocabulary().getClass(typed);
    newButton->setEnabled(canBeNew);
    // the parent is a claim of the definition, so there must be one
    parentCombo->setEnabled(canBeNew && semantics.canDefine());
    if(!canBeNew) {
        newLabel->setText(tr("To add a new class, type its name above."));
        return;
    }
    const QString similar =
        QString::fromStdString(semantics.findSimilar(TermId{TermKind::CLASS, typed}));
    newLabel->setText(
        (similar.isEmpty()
             ? QString{}
             : tr("Did you mean %1?").arg("<b>" + similar.toHtmlEscaped() + "</b>")
                 + " ")
        + tr("New class %1:")
              .arg(
                  "<b>" + QString::fromStdString(CaveId::classId(typed)).toHtmlEscaped()
                  + "</b>")
        + " "
        + (semantics.canDefine() ? tr("it will be added to the Ontology on save.")
                                 : tr("it will stay undefined: %1")
                                       .arg(TermLook::ontologyProblem(semantics))));
}

string PickClassDialog::getSelected() const
{
    return tree->currentIndex()
        .sibling(tree->currentIndex().row(), 0)
        .data(ROLE_CLASS)
        .toString()
        .toStdString();
}

string PickClassDialog::getTyped() const
{
    return CaveId::className(
        CaveId::normalizeEntity(nameLine->text().trimmed().toStdString()));
}

string PickClassDialog::getClass() const
{
    return isNew ? getTyped() : getSelected();
}

string PickClassDialog::getParentOfNew() const
{
    return isNew && parentCombo->isEnabled()
        ? parentCombo->currentData().toString().toStdString()
        : string{};
}

bool PickClassDialog::eventFilter(QObject* watched, QEvent* event)
{
    // arrows move in the tree while the name is being typed
    if(watched == nameLine && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if(key == Qt::Key_Up || key == Qt::Key_Down) {
            QApplication::sendEvent(tree, event);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

}
