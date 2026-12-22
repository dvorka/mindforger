/*
 semantic_edit_tabs.cpp     MindForger thinking notebook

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
#include "semantic_edit_tabs.h"

#include "../../lib/src/mind/mind.h"
#include "../../lib/src/mind/semantics/cave_id.h"

namespace m8r {

using namespace std;

SemanticEditTabs::SemanticEditTabs(QWidget* descriptionEditor, QWidget* parent)
    : QTabWidget(parent),
      mind{nullptr},
      target{}
{
    attributesPanel = new ClaimsPanel{ClaimsPanel::Kind::ATTRIBUTES, true, this};
    relationshipsPanel = new ClaimsPanel{ClaimsPanel::Kind::RELATIONSHIPS, true, this};

    setTabPosition(QTabWidget::South);
    setDocumentMode(true);
    addTab(descriptionEditor, tr("Description"));
    addTab(attributesPanel, tr("Attributes"));
    addTab(relationshipsPanel, tr("Relationships"));
    setTabToolTip(TAB_DESCRIPTION, tr("Markdown description (Ctrl+PgUp / Ctrl+PgDown to switch tabs)"));
    setTabToolTip(TAB_ATTRIBUTES, tr("Attributes like 'price: 10000 CZK'"));
    setTabToolTip(TAB_RELATIONSHIPS, tr("Relationships like 'DEPRECATES ml/mse'"));

    QShortcut* previous = new QShortcut{QKeySequence(Qt::CTRL + Qt::Key_PageUp), this};
    previous->setContext(Qt::WidgetWithChildrenShortcut);
    QShortcut* next = new QShortcut{QKeySequence(Qt::CTRL + Qt::Key_PageDown), this};
    next->setContext(Qt::WidgetWithChildrenShortcut);

    // keyboard first: switching to attributes/relationships focuses the quick-add line
    // (deferred - the previous page takes the focus away when it is hidden)
    QObject::connect(this, &QTabWidget::currentChanged, this, [this](int index) {
        QTimer::singleShot(0, this, [this, index]() {
            if(index == TAB_ATTRIBUTES) attributesPanel->focusQuickAdd();
            if(index == TAB_RELATIONSHIPS) relationshipsPanel->focusQuickAdd();
        });
    });
    QObject::connect(previous, SIGNAL(activated()), this, SLOT(slotPreviousTab()));
    QObject::connect(next, SIGNAL(activated()), this, SLOT(slotNextTab()));
    QObject::connect(attributesPanel, SIGNAL(signalChanged()), this, SLOT(slotRefreshLabels()));
    QObject::connect(relationshipsPanel, SIGNAL(signalChanged()), this, SLOT(slotRefreshExpectations()));
    QObject::connect(attributesPanel, SIGNAL(signalMakeTemplate()), this, SLOT(slotMakeTemplate()));
    QObject::connect(attributesPanel, &ClaimsPanel::signalOtherKindClaim, relationshipsPanel, &ClaimsPanel::addClaim);
    QObject::connect(relationshipsPanel, &ClaimsPanel::signalOtherKindClaim, attributesPanel, &ClaimsPanel::addClaim);
    QObject::connect(attributesPanel, SIGNAL(signalQuery(QString)), this, SIGNAL(signalQuery(QString)));
    QObject::connect(relationshipsPanel, SIGNAL(signalQuery(QString)), this, SIGNAL(signalQuery(QString)));
}

void SemanticEditTabs::setTarget(Mind* mind, const SemanticTarget& target)
{
    this->mind = mind;
    this->target = target;
    Semantics& semantics = mind->remind().getSemantics();
    attributesPanel->setTarget(&semantics, target);
    relationshipsPanel->setTarget(&semantics, target);
    setCurrentIndex(TAB_DESCRIPTION);
    slotRefreshExpectations();
}

void SemanticEditTabs::rememberOutlines(const set<Outline*>& outlines)
{
    for(Outline* o:outlines) {
        if(mind->remind().getOutline(o->getKey())) {
            mind->remember(o);
        } else {
            // new O e.g. Ontology created to define unknown terms
            mind->outlineNew(o);
        }
    }
}

void SemanticEditTabs::commit()
{
    if(!mind || !target.isValid() || !(attributesPanel->isDirty() || relationshipsPanel->isDirty())) {
        return;
    }
    vector<CaveClaim> claims = attributesPanel->getClaims();
    vector<CaveClaim> relationships = relationshipsPanel->getClaims();
    claims.insert(claims.end(), relationships.begin(), relationships.end());

    rememberOutlines(mind->remind().getSemantics().commit(target, claims));

    // reload normalized claims (IDs, uppercase verbs, ...)
    int current = currentIndex();
    setTarget(mind, target);
    setCurrentIndex(current);
}

QStringList SemanticEditTabs::getClasses() const
{
    QStringList classes{};
    for(const CaveClaim& c:relationshipsPanel->getClaims()) {
        if(CaveId::normalizeVerb(c.verb) == CAVE_VERB_IS && !SemanticVocabulary::isSystemName(c.value)) {
            classes << QString::fromStdString(c.value);
        }
    }
    // classes given by anchors of the ancestors > their templates apply too
    if(mind && target.isNote()) {
        for(const CaveClaim& c:mind->remind().getSemantics().getAnchorClaims(target.note)) {
            if(c.verb == CAVE_VERB_IS && !classes.contains(QString::fromStdString(c.value))) {
                classes << QString::fromStdString(c.value);
            }
        }
    }
    return classes;
}

void SemanticEditTabs::slotRefreshExpectations()
{
    if(mind) {
        vector<CaveClaim> claims{};
        for(const QString& c:getClasses()) {
            claims.push_back(CaveClaim::relationship(CAVE_VERB_IS, c.toStdString()));
        }
        Semantics& semantics = mind->remind().getSemantics();
        vector<SemanticExpectation> expectations = semantics.getExpectations(claims);
        // what the anchors of the ancestors give is not to be filled in
        if(target.isNote()) {
            vector<CaveClaim> anchored = semantics.getAnchorClaims(target.note);
            expectations.erase(remove_if(expectations.begin(), expectations.end(), [&](const SemanticExpectation& e) {
                return any_of(anchored.begin(), anchored.end(), [&](const CaveClaim& c) {
                    return e.term == (c.isAttribute() ? c.key : c.verb);
                });
            }), expectations.end());
        }
        attributesPanel->setExpectations(expectations);
        relationshipsPanel->setExpectations(expectations);
    }
    slotRefreshLabels();
}

void SemanticEditTabs::slotMakeTemplate()
{
    if(!mind) {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();

    // class: the one of O/N, or chosen/named by the user (and given to O/N)
    QStringList classes = getClasses();
    QString clazz = classes.size() == 1 ? classes[0] : QString{};
    if(clazz.isEmpty()) {
        QStringList choices = classes;
        if(choices.isEmpty()) {
            for(const auto& c:semantics.getVocabulary().getClasses()) {
                if(!SemanticVocabulary::isSystemName(c.first)) choices << QString::fromStdString(c.first);
            }
        }
        bool ok{false};
        clazz = QInputDialog::getItem(
            this,
            tr("Make Template"),
            classes.isEmpty()
                ? tr("What is this? Name its class (e.g. bike, book, person) - it gets 'IS class' relationship:")
                : tr("Make template of class:"),
            choices, 0, classes.isEmpty(), &ok).trimmed();
        if(!ok || clazz.isEmpty()) {
            return;
        }
        clazz = QString::fromStdString(CaveId::normalizeEntity(clazz.toStdString()));
        if(!classes.contains(clazz)) {
            relationshipsPanel->addClaim(CaveClaim::relationship(CAVE_VERB_IS, clazz.toStdString()));
        }
    }

    // terms: attributes (checked) and relationship verbs of O/N
    QDialog dialog{this};
    dialog.setWindowTitle(tr("Make Template of '%1'").arg(clazz));
    QVBoxLayout* layout = new QVBoxLayout{&dialog};
    layout->addWidget(new QLabel{
        tr("Notebooks and Notes which are '%1' will be offered these\n"
           "attributes and relationships to fill in (CAVE: %1 EXPECTS ...):").arg(clazz), &dialog});
    QListWidget* list = new QListWidget{&dialog};
    QStringList terms{};
    auto addTerm = [&](const string& term, bool checked) {
        QString t = QString::fromStdString(term);
        if(t.isEmpty() || terms.contains(t)) return;
        terms << t;
        QListWidgetItem* item = new QListWidgetItem{t, list};
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    };
    for(const CaveClaim& c:attributesPanel->getClaims()) addTerm(CaveId::normalizeKey(c.key), true);
    for(const CaveClaim& c:relationshipsPanel->getClaims()) {
        string verb = CaveId::normalizeVerb(c.verb);
        if(verb != CAVE_VERB_IS) addTerm(verb, false);
    }
    if(terms.isEmpty()) {
        QMessageBox::information(
            this, tr("Make Template"),
            tr("Add attributes (like 'price: 1000 CZK') or relationships first - they become the template of '%1'.").arg(clazz));
        return;
    }
    layout->addWidget(list);
    QDialogButtonBox* buttons = new QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog};
    QObject::connect(buttons, SIGNAL(accepted()), &dialog, SLOT(accept()));
    QObject::connect(buttons, SIGNAL(rejected()), &dialog, SLOT(reject()));
    layout->addWidget(buttons);
    if(dialog.exec() != QDialog::Accepted) {
        return;
    }

    vector<string> chosen{};
    for(int i=0; i<list->count(); i++) {
        if(list->item(i)->checkState() == Qt::Checked) chosen.push_back(list->item(i)->text().toStdString());
    }
    Outline* o = semantics.addExpectations(clazz.toStdString(), chosen);
    if(o) {
        rememberOutlines({o});
    }
    slotRefreshExpectations();
}

void SemanticEditTabs::slotRefreshLabels()
{
    auto label = [](const QString& name, const ClaimsPanel* panel) {
        QString s = name;
        if(panel->getMissingCount()) {
            s += " " + tr("(%1, %2 missing)").arg(panel->getCustomCount()).arg(panel->getMissingCount());
        } else if(panel->getCustomCount()) {
            s += QString(" (%1)").arg(panel->getCustomCount());
        }
        if(panel->isDirty()) s += " ●";
        return s;
    };
    setTabText(TAB_ATTRIBUTES, label(tr("Attributes"), attributesPanel));
    setTabText(TAB_RELATIONSHIPS, label(tr("Relationships"), relationshipsPanel));
}

void SemanticEditTabs::slotPreviousTab()
{
    setCurrentIndex((currentIndex() + count() - 1) % count());
}

void SemanticEditTabs::slotNextTab()
{
    setCurrentIndex((currentIndex() + 1) % count());
}

}
