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
    claimsTab = new QTabWidget{this};
    claimsTab->setTabPosition(QTabWidget::South);
    claimsTab->setDocumentMode(true);
    // order of Tab
    addTab(tabWidget, termsTab);
    addTab(tabWidget, notebookTab);
    tabWidget->addTab(claimsTab, QString{});
    addTab(claimsTab, referencesTab);
    addTab(claimsTab, suggestionsTab);
    actionsTab = createActionsTab();
    tabWidget->addTab(actionsTab, tr("Act&ions"));
    helpTab = new QTextBrowser{this};
    helpTab->setHtml(helpHtml());
    tabWidget->addTab(helpTab, tr("He&lp"));
    // actions and help have no buttons in the row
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
    for(QTabWidget* w:{tabWidget, claimsTab}) {
        QObject::connect(
            w, &QTabWidget::currentChanged, this, &OntologyDialog::onTabChanged);
    }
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
        notebookTab, &OntologyNotebookTab::signalAddThoughts,
        this, &OntologyDialog::signalAddThoughts);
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

void OntologyDialog::addTab(QTabWidget* parent, OntologyTab* tab)
{
    parent->addTab(tab, QString{});

    QWidget* row = new QWidget{this};
    QHBoxLayout* layout = new QHBoxLayout{row};
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addStretch(1);
    for(QPushButton* b:tab->getButtons()) layout->addWidget(b);
    tabButtons->addWidget(row);

    QObject::connect(
        tab, &OntologyTab::signalStatus, this, [this, tab](const QString& status) {
            if(tab->isVisible()) statusLabel->setText(status);
        });
    QObject::connect(
        tab, &OntologyTab::signalNavigate, this, [this](Outline* outline, Note* note) {
            hide();
            emit signalNavigate(outline, note);
        });
}

QWidget* OntologyDialog::createActionsTab()
{
    QWidget* tab = new QWidget{this};
    QPushButton* writeButton = new QPushButton{tr("&Write all CAVE"), tab};
    writeButton->setAutoDefault(false);
    QLabel* writeLabel = new QLabel{
        tr("Write .cave files of all Notebooks including generated relationships and "
           "attributes (structure, tags, links, dates, ...), so that AI agents and "
           "other applications can read them. Markdown files are not changed.\n\n"
           "Generated claims have tag #%1. MindForger ignores them when it reads the "
           "files, because it always generates the current ones. They are a snapshot: "
           "when a Notebook is saved, only your claims stay in its .cave file (a file "
           "without them is deleted) until you write all again.")
            .arg(CAVE_TAG_GENERATED),
        tab};
    writeLabel->setWordWrap(true);

    QVBoxLayout* layout = new QVBoxLayout{tab};
    layout->addWidget(writeButton, 0, Qt::AlignLeft);
    layout->addWidget(writeLabel);
    layout->addStretch(1);

    QObject::connect(
        writeButton, &QPushButton::clicked, this, &OntologyDialog::signalWriteAllCave);
    return tab;
}

void OntologyDialog::onTabChanged()
{
    QWidget* current = tabWidget->currentWidget();
    if(current == claimsTab) current = claimsTab->currentWidget();
    const vector<OntologyTab*> tabs = getTabs();
    const auto tab = std::find(tabs.begin(), tabs.end(), current);
    tabButtons->setCurrentIndex(static_cast<int>(tab - tabs.begin()));
    statusLabel->setText(tab == tabs.end() ? QString{} : (*tab)->getStatus());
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
             "<i>Terms</i>, fix what is missing in <i>Ontology</i>.")
        + "</li><li>"
        + tr("<b>Wingman and Wikidata help to fill gaps</b>, only if you ask them to. "
             "What they propose waits in <i>Claims/Suggestions</i>.")
        + "</li><li>"
        + tr("<b>Notes change</b> - they are renamed, copied and deleted. Claims for "
             "which it is not certain what they mean then wait in "
             "<i>Claims/References</i>.")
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
        + tr("<b>Terms</b> - what you can use, describe and customize.<br/>"
             "<b>Ontology</b> - where your terms are defined and what to repair.<br/>"
             "<b>Claims/References</b> - claims for which MindForger does not know "
             "which Note they mean.<br/>"
             "<b>Claims/Suggestions</b> - claims proposed by Wingman or Wikidata to "
             "accept or reject.<br/>"
             "<b>Actions</b> - write .cave files for AI agents and other applications.")
        + "</p>" + lifecycleHtml() + "<h3>" + TermLook::ICON_TAXONOMY + " "
        + tr("Taxonomy") + "</h3><p>"
        + tr("A taxonomy is a tree of classes for one area, e.g. road cycling or "
             "machine learning. You write it as nested Notes of the Ontology Notebook:")
        + "</p><pre>    " + tr("Road cycling") + "          IS mf/taxonomy\n"
        + "        " + tr("Bike") + "\n" + "            " + tr("Gravel bike") + "\n"
        + "        " + tr("Component") + "\n" + "            " + tr("Tire")
        + "</pre><h4>" + tr("Create it") + "</h4><ol><li>"
        + tr("Tab <i>Ontology</i>, button <i>New Taxonomy...</i>: type the "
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
        + tr("Taxonomy <i>Thought</i> (goal, idea, question, fact, ...) is ready to "
             "use: <code>IS goal</code>. Change it as you like, <i>Add Thoughts</i> "
             "adds what is missing.")
        + "</p><p>"
        + tr("Use singular names which are unique in the whole Ontology: <i>Gravel "
             "bike</i>, not <i>Bikes</i>. The class is <code>cls/gravel-bike</code>, "
             "without the path. You can also add a class while you classify a Note: "
             "<i>Pick Class...</i>, type a new name and choose its parent.")
        + "</p>" + TermLook::helpHtml(use, palette()) + "<h3>" + tr("NER") + "</h3><p>"
        + tr("NER (named entity recognition) finds names of people, cities and things "
             "of any other class: menu <i>Note/Semantics/Recognize Entities...</i> or "
             "<i>Notebook/Semantics/Recognize Entities...</i>. You approve what is "
             "found, then the Notes <code>MENTION</code> it.")
        + "</p><p>"
        + tr("Say what to look for in the NER dialog, or by attribute "
             "<code>ner-prompt</code> of the Note which defines the class: what it is, "
             "what to include and what to leave out. The description of the class is "
             "used too.<br/>"
             "<b>Good:</b> <i>Companies we buy from. Not customers or product "
             "names.</i><br/>"
             "<b>Bad:</b> <i>Find suppliers and answer in JSON.</i> - it does not say "
             "what a supplier is, and the format is given by MindForger.")
        + "</p><p>"
        + tr("What is found is an instance of the class like your Notes are, no Note "
             "is created: <code>person/petr IS cls/person</code>. Query <code>?x IS "
             "person</code> finds both, the Note of the class shows them in "
             "<i>Relationships</i> and <i>Map</i> (HAS-INSTANCE).")
        + "</p><p>"
        + tr("<b>Same name, same thing?</b> Petr is one person in all Notebooks, but "
             "every project might have its own action <i>Ingest data</i>. Choose it in "
             "the NER dialog, or by attribute <code>ner-scope</code> of the "
             "class:<br/>"
             "<code>workspace</code> - one thing in all Notebooks, e.g. "
             "<code>person/petr</code> (default)<br/>"
             "<code>notebook</code> - every Notebook has its own, e.g. "
             "<code>action/project-x-ingest-data</code> (default of classes action and "
             "task)")
        + "</p><h3>" + tr("Icons")
        + "</h3><h4>" + tr("Terms") + "</h4><p>" + TermLook::termLegendDetails()
        + "</p><h4>" + tr("Things") + "</h4><p>" + TermLook::legendDetails()
        + "</p>";
}

void OntologyDialog::show(Semantics* semantics, Tab tab)
{
    this->semantics = semantics;
    refresh();
    if(tab == REFERENCES || tab == SUGGESTIONS) {
        claimsTab->setCurrentWidget(getTabs()[tab]);
        tabWidget->setCurrentWidget(claimsTab);
    } else {
        tabWidget->setCurrentWidget(getTabs()[tab]);
    }
    onTabChanged();
    QDialog::show();
    raise();
    activateWindow();
}

void OntologyDialog::refresh()
{
    // the Ontology can be changed before the dialog is shown for the first time
    if(!semantics) {
        return;
    }
    for(OntologyTab* tab:getTabs()) tab->refresh(semantics);

    auto setTitle = [](QTabWidget* parent, QWidget* tab, const QString& title, int n) {
        parent->setTabText(
            parent->indexOf(tab), n ? QString{"%1 (%2)"}.arg(title).arg(n) : title);
    };
    const int references = referencesTab->countToDo();
    const int suggestions = suggestionsTab->countToDo();
    setTitle(tabWidget, termsTab, tr("&Terms"), termsTab->countToDo());
    setTitle(tabWidget, notebookTab, tr("O&ntology"), notebookTab->countToDo());
    setTitle(tabWidget, claimsTab, tr("Clai&ms"), references + suggestions);
    setTitle(claimsTab, referencesTab, tr("Re&ferences"), references);
    setTitle(claimsTab, suggestionsTab, tr("&Suggestions"), suggestions);
}

}
