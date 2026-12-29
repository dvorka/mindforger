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

#include "../../lib/src/config/configuration.h"
#include "../../lib/src/mind/mind.h"
#include "../../lib/src/mind/semantics/cave_id.h"
#include "term_look.h"

namespace m8r {

using namespace std;

SemanticEditTabs::SemanticEditTabs(QWidget* descriptionEditor, QWidget* parent)
    : QTabWidget(parent),
      mind{nullptr},
      target{}
{
    attributesPanel = new ClaimsPanel{ClaimsPanel::Kind::ATTRIBUTES, true, this};
    relationshipsPanel = new ClaimsPanel{ClaimsPanel::Kind::RELATIONSHIPS, true, this};

    helpPanel = new QTextBrowser{this};
    helpPanel->setOpenLinks(false);
    helpPanel->setFrameShape(QFrame::NoFrame);
    helpPanel->setHtml(helpHtml());

    setTabPosition(QTabWidget::South);
    setDocumentMode(true);
    addTab(descriptionEditor, tr("Description"));
    refreshSemanticsVisibility();
    setTabToolTip(
        TAB_DESCRIPTION,
        tr("Markdown description") + "\n" + ClaimsPanel::nextTabHint());

    QShortcut* previous = new QShortcut{QKeySequence(Qt::CTRL + Qt::Key_PageUp), this};
    previous->setContext(Qt::WidgetWithChildrenShortcut);
    QShortcut* next = new QShortcut{QKeySequence(Qt::CTRL + Qt::Key_PageDown), this};
    next->setContext(Qt::WidgetWithChildrenShortcut);

    // keyboard first: switching to attributes/relationships focuses the quick-add line
    // (deferred - the previous page takes the focus away when it is hidden)
    // unless the editor was closed in the meantime (save reloads the tabs): hidden line
    // would steal the focus from the view
    QObject::connect(this, &QTabWidget::currentChanged, this, [this](int index) {
        QTimer::singleShot(0, this, [this, index]() {
            for(ClaimsPanel* panel:{relationshipsPanel, attributesPanel}) {
                if(widget(index) == panel && panel->isVisible()) {
                    panel->focusQuickAdd();
                }
            }
        });
    });
    QObject::connect(previous, SIGNAL(activated()), this, SLOT(slotPreviousTab()));
    QObject::connect(next, SIGNAL(activated()), this, SLOT(slotNextTab()));
    QObject::connect(
        attributesPanel, SIGNAL(signalChanged()), this, SLOT(slotRefreshLabels()));
    QObject::connect(
        relationshipsPanel, SIGNAL(signalChanged()), this,
        SLOT(slotRefreshExpectations()));
    QObject::connect(
        attributesPanel, SIGNAL(signalMakeTemplate()), this, SLOT(slotMakeTemplate()));
    QObject::connect(
        attributesPanel, &ClaimsPanel::signalOtherKindClaim, this,
        [this](const CaveClaim& c, bool& added) {
            added = relationshipsPanel->addClaim(c);
        });
    QObject::connect(
        relationshipsPanel, &ClaimsPanel::signalOtherKindClaim, this,
        [this](const CaveClaim& c, bool& added) {
            added = attributesPanel->addClaim(c);
        });
    QObject::connect(
        attributesPanel, SIGNAL(signalQuery(QString)), this,
        SIGNAL(signalQuery(QString)));
    QObject::connect(
        relationshipsPanel, SIGNAL(signalQuery(QString)), this,
        SIGNAL(signalQuery(QString)));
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

QString SemanticEditTabs::helpHtml() const
{
    // what to write > what it says
    const TermLook::HelpSections sections{
        {tr("Relationships - what it is and how it relates to other things"),
         {{"IS friend", tr("its class - Pick Class... shows the ones you have")},
          {"ABOUT cls/friend", tr("deals with the class, but is not its instance")},
          {"LIKES chocolate",
           tr("the object is a Notebook or a Note - Pick Note... finds it")}}},
        {tr("Attributes - its properties"),
         {{"birthday: 2000-05-02", tr("name and value")},
          {"height: 170 cm", tr("dates and numbers can be compared by queries")}}},
        {tr("Ontology - your own terms"),
         {{tr("write a new term"),
           tr("a new class, relationship type or attribute is added to the Ontology on "
              "save, describe it there")},
          {"IS mf/taxonomy",
           tr("this Note of the Ontology is the root of a tree of classes - its child "
              "Notes, see menu View/Ontology, tab Help")},
          {"IS mf/class",
           tr("this Note of the Ontology defines a class - its name is the name of the "
              "Note")},
          {tr("rename the definition"),
           tr("you will be asked whether to use the new name everywhere")},
          {"Make Template...",
           tr("choose which attributes of this Note all things of its class should "
              "have - they are offered to be filled in, and what is not filled in can "
              "be found by ?x HAS mf/missing")}}}};

    return "<p>"
        + tr("Relationships and attributes make your Notes findable by their meaning: "
             "write them here, then use <i>Recall by Semantics</i>.")
        + "</p>" + TermLook::claimHelpHtml()
        + TermLook::helpHtml(sections, palette()) + "<h4>" + tr("Editing")
        + "</h4><p>"
        + tr("Write a claim to the line at the top and hit Enter, Tab takes the first "
             "proposal. Double click a value to change it, Delete removes the selected "
             "claim, Alt+Up and Alt+Down move it. Right click offers more. Generated "
             "and incoming claims are read only.")
        + "</p><h4>" + tr("Icons") + "</h4><p>" + TermLook::legendDetails() + "</p>";
}

void SemanticEditTabs::refreshSemanticsVisibility()
{
    bool show = Configuration::getInstance().isUiShowSemantics();
    for(QWidget* panel:
        vector<QWidget*>{relationshipsPanel, attributesPanel, helpPanel})
    {
        int index = indexOf(panel);
        // QTabWidget::setTabVisible() is not available in Qt < 5.15
        if(show && index < 0) {
            addTab(panel, tr("Help"));
        } else if(!show) {
            if(index >= 0) removeTab(index);
            // child widget which is not in a tab would be painted over the tabs
            panel->hide();
        }
    }
    slotRefreshLabels();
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

QString SemanticEditTabs::commit()
{
    if(!mind || !target.isValid()
       || !(attributesPanel->isDirty() || relationshipsPanel->isDirty()))
    {
        return QString{};
    }
    vector<CaveClaim> claims = attributesPanel->getClaims();
    vector<CaveClaim> relationships = relationshipsPanel->getClaims();
    claims.insert(claims.end(), relationships.begin(), relationships.end());

    const set<Outline*> changed = mind->remind().getSemantics().commit(
        target, claims, relationshipsPanel->getNewClassParents());
    rememberOutlines(changed);
    QStringList names{};
    for(const Outline* o:changed) {
        if(o != target.outline) names << QString::fromStdString(o->getName());
    }

    // normalized claims (IDs, uppercase verbs, ...)
    reload();
    return names.isEmpty()
        ? QString{}
        : " - " + tr("also changed: %1").arg(names.join(", "));
}

void SemanticEditTabs::reload()
{
    int current = currentIndex();
    setTarget(mind, target);
    setCurrentIndex(current);
}

QStringList SemanticEditTabs::getClasses() const
{
    QStringList classes{};
    for(const CaveClaim& c:relationshipsPanel->getClaims()) {
        if(CaveId::normalizeVerb(c.verb) == CAVE_VERB_IS
           && !SemanticVocabulary::isSystemName(c.value))
        {
            classes << QString::fromStdString(CaveId::className(c.value));
        }
    }
    // classes given by anchors of the ancestors > their templates apply too
    if(mind && target.isNote()) {
        for(const CaveClaim& c:
            mind->remind().getSemantics().getAnchorClaims(target.note))
        {
            QString clazz = QString::fromStdString(CaveId::className(c.value));
            if(c.verb == CAVE_VERB_IS && !classes.contains(clazz)) classes << clazz;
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
            expectations.erase(
                remove_if(
                    expectations.begin(), expectations.end(),
                    [&](const SemanticExpectation& e) {
                        return any_of(
                            anchored.begin(), anchored.end(), [&](const CaveClaim& c) {
                                return e.term == (c.isAttribute() ? c.key : c.verb);
                            });
                    }),
                expectations.end());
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
    if(!semantics.canDefine()) {
        QMessageBox::critical(
            this, tr("Make Template"), TermLook::ontologyProblem(semantics));
        return;
    }

    // class: the one of O/N, or chosen/named by the user (and given to O/N)
    QStringList classes = getClasses();
    QString clazz = classes.size() == 1 ? classes[0] : QString{};
    if(clazz.isEmpty()) {
        QStringList choices = classes;
        if(choices.isEmpty()) {
            for(const auto& c:semantics.getVocabulary().getClasses()) {
                if(!SemanticVocabulary::isSystemName(c.first))
                    choices << QString::fromStdString(c.first);
            }
        }
        bool ok{false};
        clazz =
            QInputDialog::getItem(
                this, tr("Make Template"),
                classes.isEmpty() ? tr("What is this? Name its class (e.g. bike, book, "
                                       "person) - it gets 'IS class' relationship:")
                                  : tr("Make template of class:"),
                choices, 0, classes.isEmpty(), &ok)
                .trimmed();
        if(!ok || clazz.isEmpty()) {
            return;
        }
        clazz = QString::fromStdString(
            CaveId::className(CaveId::normalizeEntity(clazz.toStdString())));
        if(!classes.contains(clazz)) {
            relationshipsPanel->addClaim(
                CaveClaim::relationship(CAVE_VERB_IS, clazz.toStdString()));
        }
    }

    // terms: attributes (checked) and relationship verbs of O/N
    QDialog dialog{this};
    dialog.setWindowTitle(tr("Make Template of '%1'").arg(clazz));
    QVBoxLayout* layout = new QVBoxLayout{&dialog};
    layout->addWidget(new QLabel{
        tr("Choose what every '%1' should have. The template will be stored in the "
           "Ontology\n"
           "and Notebooks and Notes which are '%1':\n"
           "  - will be offered the checked attributes and relationships to be filled "
           "in\n"
           "  - can be found by query ?x HAS mf/missing if something is not filled in\n"
           "Values of this Note are not copied.")
            .arg(clazz),
        &dialog});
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
    for(const CaveClaim& c:attributesPanel->getClaims())
        addTerm(CaveId::normalizeKey(c.key), true);
    for(const CaveClaim& c:relationshipsPanel->getClaims()) {
        string verb = CaveId::normalizeVerb(c.verb);
        if(verb != CAVE_VERB_IS) addTerm(verb, false);
    }
    if(terms.isEmpty()) {
        QMessageBox::information(
            this, tr("Make Template"),
            tr("Add attributes (like 'birthday: 2000-05-02') or relationships first - "
               "they become the template of '%1'.")
                .arg(clazz));
        return;
    }
    layout->addWidget(list);
    QDialogButtonBox* buttons =
        new QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog};
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Make Template"));
    QObject::connect(buttons, SIGNAL(accepted()), &dialog, SLOT(accept()));
    QObject::connect(buttons, SIGNAL(rejected()), &dialog, SLOT(reject()));
    layout->addWidget(buttons);
    if(dialog.exec() != QDialog::Accepted) {
        return;
    }

    vector<string> chosen{};
    for(int i=0; i<list->count(); i++) {
        if(list->item(i)->checkState() == Qt::Checked)
            chosen.push_back(list->item(i)->text().toStdString());
    }
    Outline* o = semantics.addExpectations(clazz.toStdString(), chosen);
    if(o) {
        rememberOutlines({o});
    } else if(!chosen.empty()) {
        QMessageBox::critical(
            this, tr("Make Template"),
            tr("The template was not stored, the Notebook which defines '%1' is "
               "read-only.")
                .arg(clazz));
    }
    slotRefreshExpectations();
}

void SemanticEditTabs::slotRefreshLabels()
{
    for(ClaimsPanel* panel:{relationshipsPanel, attributesPanel}) {
        int index = indexOf(panel);
        // tabs are hidden if the user turned semantics off
        if(index < 0) continue;
        setTabText(index, panel->getTabLabel());
        setTabToolTip(
            index,
            panel->getTabToolTip() + "\n" + (panel->isAttributes()
                ? tr("e.g. 'birthday: 2000-05-02'") : tr("e.g. 'LIKES chocolate'")));
    }
}

void SemanticEditTabs::rotateTabs(int offset)
{
    setCurrentIndex((currentIndex() + count() + offset) % count());
    // continue writing w/o mouse - attributes and relationships focus their quick-add
    // line
    if(currentIndex() == TAB_DESCRIPTION) {
        currentWidget()->setFocus();
    }
}

void SemanticEditTabs::slotPreviousTab() { rotateTabs(-1); }
void SemanticEditTabs::slotNextTab() { rotateTabs(1); }

}
