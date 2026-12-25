/*
 ontology_dialog.cpp              MindForger thinking notebook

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
#include "ontology_dialog.h"

#include "term_look.h"

namespace m8r {

using namespace std;

OntologyDialog::OntologyDialog(QWidget* parent)
    : QDialog(parent),
      semantics{nullptr}
{
    setWindowTitle(tr("Ontology"));

    tabWidget = new QTabWidget{this};
    tabButtons = new QStackedWidget{this};
    statusLabel = new QLabel{this};
    statusLabel->setWordWrap(true);

    termsTab = new OntologyTermsTab{this};
    notebookTab = new OntologyNotebookTab{this};
    referencesTab = new OntologyReferencesTab{this};
    suggestionsTab = new OntologySuggestionsTab{this};
    // order of Tab
    addTab(termsTab);
    addTab(notebookTab);
    addTab(referencesTab);
    addTab(suggestionsTab);
    helpTab = new QTextBrowser{this};
    helpTab->setHtml(helpHtml());
    tabWidget->addTab(helpTab, tr("He&lp"));
    // the help has no buttons
    tabButtons->addWidget(new QWidget{this});

    QPushButton* closeButton = new QPushButton{tr("&Close"), this};
    closeButton->setAutoDefault(false);
    tabButtons->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    QHBoxLayout* buttonLayout = new QHBoxLayout{};
    buttonLayout->addWidget(statusLabel, 1);
    buttonLayout->addWidget(tabButtons);
    buttonLayout->addWidget(closeButton);

    QVBoxLayout* mainLayout = new QVBoxLayout{this};
    mainLayout->addWidget(tabWidget);
    mainLayout->addLayout(buttonLayout);
    setLayout(mainLayout);

    // signals
    QObject::connect(closeButton, &QPushButton::clicked, this, &QDialog::hide);
    QObject::connect(tabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        tabButtons->setCurrentIndex(index);
        const OntologyTab* tab = getTab(index);
        statusLabel->setText(tab ? tab->getStatus() : QString{});
    });
    QObject::connect(termsTab, &OntologyTermsTab::signalDefine, this, &OntologyDialog::signalDefine);
    QObject::connect(termsTab, &OntologyTermsTab::signalQuery, this, [this](const QString& query) {
        hide();
        emit signalQuery(query);
    });
    QObject::connect(notebookTab, &OntologyNotebookTab::signalCreate, this, &OntologyDialog::signalCreate);
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalNewTaxonomy,
        this, &OntologyDialog::signalNewTaxonomy);
    QObject::connect(notebookTab, &OntologyNotebookTab::signalRestore, this, &OntologyDialog::signalRestore);
    QObject::connect(notebookTab, &OntologyNotebookTab::signalChoose, this, &OntologyDialog::signalChoose);
    QObject::connect(notebookTab, &OntologyNotebookTab::signalRepair, this, &OntologyDialog::signalRepair);
    QObject::connect(referencesTab, &OntologyReferencesTab::signalResolve, this, &OntologyDialog::signalResolve);
    QObject::connect(suggestionsTab, &OntologySuggestionsTab::signalReview, this, &OntologyDialog::signalReview);

    // dialog - modal: rows point to the memory which changes when a Notebook is saved
    setModal(true);
    resize(fontMetrics().averageCharWidth()*115, fontMetrics().lineSpacing()*36);
}

void OntologyDialog::addTab(OntologyTab* tab)
{
    tabWidget->addTab(tab, QString{});

    QWidget* row = new QWidget{this};
    QHBoxLayout* layout = new QHBoxLayout{row};
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addStretch(1);
    for(QPushButton* b:tab->getButtons()) layout->addWidget(b);
    tabButtons->addWidget(row);

    QObject::connect(tab, &OntologyTab::signalStatus, this, [this, tab](const QString& status) {
        if(tabWidget->currentWidget() == tab) statusLabel->setText(status);
    });
    QObject::connect(tab, &OntologyTab::signalNavigate, this, [this](Outline* outline, Note* note) {
        hide();
        emit signalNavigate(outline, note);
    });
}

OntologyTab* OntologyDialog::getTab(int index) const
{
    return qobject_cast<OntologyTab*>(tabWidget->widget(index));
}

QString OntologyDialog::helpHtml() const
{
    const TermLook::HelpSections use{
        {tr("Use it - edit a Notebook or Note, tab Relationships"), {
            {"IS gravel-bike", tr(
                "what the thing is - choose the most specific class, "
                "all classes above it up to the root are generated")},
            {"ABOUT cls/tire", tr(
                "what the thing deals with - an article about tires is not a tire "
                "(cls/ is needed); can be combined with IS")}}},
        {tr("Find it - menu Recall/Recall by Semantics"), {
            {"?x IS bike", tr("bikes of all kinds, gravel bikes too")},
            {"?x ABOUT cls/road-cycling", tr("everything about road cycling, tires too")},
            {"?x IS mf/taxonomy", tr("all your taxonomies")}}},
        {tr("Change it - in the Ontology Notebook"), {
            {tr("move, promote or demote a Note"), tr(
                "everything in the branch is reclassified, your other Notebooks are not changed")},
            {tr("rename a Note"), tr("you will be asked whether to use the new name everywhere")},
            {"EXTENDS vehicle", tr("one more parent of the class")},
            {"IS NOT mf/class", tr("the Note is not a class, e.g. a remark")}}}};

    return "<h3>" + tr("Ontology") + "</h3><p>"
        + tr("The Ontology is the vocabulary of your claims: relationship types, attributes and "
             "classes. Each of your terms is defined by a Note of the Ontology Notebook - its text "
             "is the description. A new term is added when you use it for the first time.")
        + "</p><p>"
        + tr("<b>Terms</b> - what you can use, describe and customize.<br/>"
             "<b>Ontology Notebook</b> - where your terms are defined and what to repair.<br/>"
             "<b>References</b> - claims which need your decision.<br/>"
             "<b>Suggestions</b> - values suggested by Wingman to accept or reject.")
        + "</p><h3>" + TermLook::ICON_TAXONOMY + " " + tr("Taxonomy") + "</h3><p>"
        + tr("A taxonomy is a tree of classes for one area, e.g. road cycling or machine learning. "
             "You write it as nested Notes of the Ontology Notebook:")
        + "</p><pre>    " + tr("Road cycling") + "          IS mf/taxonomy\n"
        + "        " + tr("Bike") + "\n"
        + "            " + tr("Gravel bike") + "\n"
        + "        " + tr("Component") + "\n"
        + "            " + tr("Tire") + "</pre><h4>" + tr("Create it") + "</h4><ol><li>"
        + tr("Tab <i>Ontology Notebook</i>, button <i>New Taxonomy...</i>: type the name of the "
             "area, e.g. <i>Road cycling</i>. Its Note is added to <i>Taxonomies</i> and opened.")
        + "</li><li>"
        + tr("Add a Note for each class: menu <i>Note/New</i> creates it on the same level as the "
             "selected one, <i>Note/Demote</i> makes it a child. The parent Note is the parent class.")
        + "</li></ol><p>"
        + tr("The button only adds a Note with relationship <b>IS mf/taxonomy</b>. You can write it "
             "to any Note of the Ontology Notebook yourself, it is the only claim you need.")
        + "</p><p>"
        + tr("Use singular names which are unique in the whole Ontology: <i>Gravel bike</i>, not "
             "<i>Bikes</i>. The class is <code>cls/gravel-bike</code>, without the path. "
             "You can also add a class while you classify a Note: <i>Pick Class...</i>, type a new "
             "name and choose its parent.")
        + "</p>" + TermLook::helpHtml(use, palette())
        + "<h3>" + tr("Icons") + "</h3><h4>" + tr("Terms") + "</h4><p>"
        + TermLook::termLegendDetails()
        + "</p><h4>" + tr("Suggestions") + "</h4><p>" + TermLook::legendDetails() + "</p>";
}

void OntologyDialog::show(Semantics* semantics, Tab tab)
{
    this->semantics = semantics;
    refresh();
    tabWidget->setCurrentIndex(tab);
    QDialog::show();
    raise();
    activateWindow();
}

void OntologyDialog::refresh()
{
    const QStringList titles{tr("&Terms"), tr("Ontology &Notebook"), tr("Re&ferences"), tr("&Suggestions")};
    for(int i=0; i<titles.size(); i++) {
        OntologyTab* tab = getTab(i);
        tab->refresh(semantics);
        tabWidget->setTabText(i, tab->countToDo()
            ? QString{"%1 (%2)"}.arg(titles[i]).arg(tab->countToDo())
            : titles[i]);
    }
}

}
