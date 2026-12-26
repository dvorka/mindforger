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
    QObject::connect(
        termsTab, &OntologyTermsTab::signalDefine, this, &OntologyDialog::signalDefine);
    QObject::connect(
        termsTab, &OntologyTermsTab::signalQuery, this, [this](const QString& query) {
            hide();
            emit signalQuery(query);
        });
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalCreate, this,
        &OntologyDialog::signalCreate);
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalNewTaxonomy,
        this, &OntologyDialog::signalNewTaxonomy);
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalRestore, this,
        &OntologyDialog::signalRestore);
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalChoose, this,
        &OntologyDialog::signalChoose);
    QObject::connect(
        notebookTab, &OntologyNotebookTab::signalRepair, this,
        &OntologyDialog::signalRepair);
    QObject::connect(
        referencesTab, &OntologyReferencesTab::signalResolve, this,
        &OntologyDialog::signalResolve);
    QObject::connect(
        suggestionsTab, &OntologySuggestionsTab::signalReview, this,
        &OntologyDialog::signalReview);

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

    QObject::connect(
        tab, &OntologyTab::signalStatus, this, [this, tab](const QString& status) {
            if(tabWidget->currentWidget() == tab) statusLabel->setText(status);
        });
    QObject::connect(
        tab, &OntologyTab::signalNavigate, this, [this](Outline* outline, Note* note) {
            hide();
            emit signalNavigate(outline, note);
        });
}

OntologyTab* OntologyDialog::getTab(int index) const
{
    return qobject_cast<OntologyTab*>(tabWidget->widget(index));
}

QString OntologyDialog::lifecycleHtml() const
{
    return "<h3>" + tr("How it works together") + "</h3><ol><li>"
        + tr("<b>You write claims</b> in tabs <i>Relationships</i> and "
             "<i>Attributes</i> of a Notebook or Note. They are saved to the .cave "
             "file next to its Markdown file.")
        + "</li><li>"
        + tr("<b>The Ontology grows</b> - a term used for the first time is added to "
             "the Ontology Notebook on save. Describe and customize it in "
             "<i>Terms</i>, fix what is missing in <i>Ontology Notebook</i>.")
        + "</li><li>"
        + tr("<b>Wingman and Wikidata help to fill gaps</b>, only if you ask them to. "
             "What they propose waits in <i>Suggestions</i>.")
        + "</li><li>"
        + tr("<b>Notes change</b> - they are renamed, copied and deleted. Claims for "
             "which it is not certain what they mean then wait in "
             "<i>References</i>.")
        + "</li><li>"
        + tr("<b>You use it</b> - <i>Recall by Semantics</i> finds Notes by their "
             "claims. The fewer claims wait for you, the more it finds.")
        + "</li></ol><p>"
        + tr("The number in the title of a tab says how many things wait for you. "
             "There is no hurry, nothing is lost when you decide later. References "
             "and Suggestions are about claims in all your Notebooks, not about the "
             "terms of the Ontology.")
        + "</p><h4>" + tr("References") + "</h4><p>"
        + tr("<b>Where they come from:</b> MindForger checks all claims itself. A row "
             "is added when a claim refers to a Note which was deleted, when a new "
             "Note has the name of a deleted one, when more files have the same IDs "
             "because they were copied, or when a Markdown file was renamed without "
             "its .cave file.<br/>"
             "<b>What to do:</b> select a row, choose which Note or Notebook is meant "
             "and click <i>Apply</i>. Claims which are not needed any more can be "
             "removed.")
        + "</p><h4>" + tr("Suggestions") + "</h4><p>"
        + tr("<b>Where they come from:</b> from Wingman, when you run it from menu "
             "<i>Notebook</i> or <i>Note</i>, <i>Wingman LLM</i>. <i>Suggest Missing "
             "Values</i> proposes attributes which the class of a Note expects "
             "(<i>Make Template...</i> in the editor says which ones), <i>Classify "
             "List Items</i> proposes classes of checkbox list items. Or from "
             "Wikidata (www.wikidata.org), a free knowledge base on the Internet: menu "
             "<i>Note/Semantics/Suggest from Wikidata...</i> sends the text you search "
             "for and what you choose, nothing else. MindForger never connects to it "
             "by itself.<br/>"
             "<b>What to do:</b> <i>Accept</i> makes the claim a fact, as if you wrote "
             "it. <i>Reject</i> saves that it is not true, so that it is never "
             "suggested again. Until then queries ignore it, unless <i>Include "
             "suggested</i> is checked.")
        + "</p>";
}

QString OntologyDialog::helpHtml() const
{
    const TermLook::HelpSections use{
        {tr("Use it - edit a Notebook or Note, tab Relationships"),
         {{"IS gravel-bike",
           tr("what the thing is - choose the most specific class, all classes above "
              "it up to the root are generated")},
          {"ABOUT cls/tire",
           tr("what the thing deals with - an article about tires is not a tire (cls/ "
              "is needed); can be combined with IS")}}},
        {tr("Find it - menu Recall/Recall by Semantics"),
         {{"?x IS bike", tr("bikes of all kinds, gravel bikes too")},
          {"?x ABOUT cls/road-cycling", tr("everything about road cycling, tires too")},
          {"?x IS mf/taxonomy", tr("all your taxonomies")}}},
        {tr("Change it - in the Ontology Notebook"),
         {{tr("move, promote or demote a Note"),
           tr("everything in the branch is reclassified, your other Notebooks are not "
              "changed")},
          {tr("rename a Note"),
           tr("you will be asked whether to use the new name everywhere")},
          {"EXTENDS vehicle", tr("one more parent of the class")},
          {"IS NOT mf/class", tr("the Note is not a class, e.g. a remark")}}}};

    return "<h3>" + tr("Ontology") + "</h3>" + TermLook::claimHelpHtml() + "<p>"
        + tr("Each of your terms is defined by a Note of the Ontology Notebook - its "
             "text is the description. A new term is added when you use it for the "
             "first time.")
        + "</p><p>"
        + tr("<b>Terms</b> - what you can use, describe and customize.<br/><b>Ontology "
             "Notebook</b> - where your terms are defined and what to "
             "repair.<br/><b>References</b> - claims for which MindForger does not "
             "know which Note they mean.<br/><b>Suggestions</b> - claims proposed by "
             "Wingman or Wikidata to accept or reject.")
        + "</p>" + lifecycleHtml() + "<h3>" + TermLook::ICON_TAXONOMY + " "
        + tr("Taxonomy") + "</h3><p>"
        + tr("A taxonomy is a tree of classes for one area, e.g. road cycling or "
             "machine learning. You write it as nested Notes of the Ontology Notebook:")
        + "</p><pre>    " + tr("Road cycling") + "          IS mf/taxonomy\n"
        + "        " + tr("Bike") + "\n" + "            " + tr("Gravel bike") + "\n"
        + "        " + tr("Component") + "\n" + "            " + tr("Tire")
        + "</pre><h4>" + tr("Create it") + "</h4><ol><li>"
        + tr("Tab <i>Ontology Notebook</i>, button <i>New Taxonomy...</i>: type the "
             "name of the area, e.g. <i>Road cycling</i>. Its Note is added to "
             "<i>Taxonomies</i> and opened.")
        + "</li><li>"
        + tr("Add a Note for each class: menu <i>Note/New</i> creates it on the same "
             "level as the selected one, <i>Note/Demote</i> makes it a child. The "
             "parent Note is the parent class.")
        + "</li></ol><p>"
        + tr("The button only adds a Note with relationship <b>IS mf/taxonomy</b>. You "
             "can write it to any Note of the Ontology Notebook yourself, it is the "
             "only claim you need.")
        + "</p><p>"
        + tr("Use singular names which are unique in the whole Ontology: <i>Gravel "
             "bike</i>, not <i>Bikes</i>. The class is <code>cls/gravel-bike</code>, "
             "without the path. You can also add a class while you classify a Note: "
             "<i>Pick Class...</i>, type a new name and choose its parent.")
        + "</p>" + TermLook::helpHtml(use, palette()) + "<h3>" + tr("Icons")
        + "</h3><h4>" + tr("Terms") + "</h4><p>" + TermLook::termLegendDetails()
        + "</p><h4>" + tr("Things") + "</h4><p>" + TermLook::legendDetails()
        + "</p>";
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
    const QStringList titles{
        tr("&Terms"), tr("Ontology &Notebook"), tr("Re&ferences"), tr("&Suggestions")};
    for(int i=0; i<titles.size(); i++) {
        OntologyTab* tab = getTab(i);
        tab->refresh(semantics);
        tabWidget->setTabText(i, tab->countToDo()
            ? QString{"%1 (%2)"}.arg(titles[i]).arg(tab->countToDo())
            : titles[i]);
    }
}

}
