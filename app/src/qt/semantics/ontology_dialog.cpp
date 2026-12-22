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
        statusLabel->setText(getTab(index)->getStatus());
    });
    QObject::connect(termsTab, &OntologyTermsTab::signalDefine, this, &OntologyDialog::signalDefine);
    QObject::connect(termsTab, &OntologyTermsTab::signalQuery, this, [this](const QString& query) {
        hide();
        emit signalQuery(query);
    });
    QObject::connect(notebookTab, &OntologyNotebookTab::signalCreate, this, &OntologyDialog::signalCreate);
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
    return static_cast<OntologyTab*>(tabWidget->widget(index));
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
    for(int i=0; i<tabWidget->count(); i++) {
        OntologyTab* tab = getTab(i);
        tab->refresh(semantics);
        tabWidget->setTabText(i, tab->countToDo()
            ? QString{"%1 (%2)"}.arg(titles[i]).arg(tab->countToDo())
            : titles[i]);
    }
}

}
