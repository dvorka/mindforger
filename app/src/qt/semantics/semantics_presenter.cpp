/*
 semantics_presenter.cpp   MindForger thinking notebook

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
#include "semantics_presenter.h"

#include "../../../../lib/src/gear/http_utils.h"
#include "../../../../lib/src/mind/semantics/semantic_suggester.h"
#include "../../../../lib/src/mind/semantics/wikidata.h"

#include "../main_window_presenter.h"
#include "ner_review_dialog.h"

namespace m8r {

using namespace std;

namespace {

/**
 * @brief Model and provider of Wingman, and whether requests leave this machine.
 */
QString wingmanName(const LlmProviderConfig* provider)
{
    if(!provider) {
        return QObject::tr("not configured");
    }
    QString name = QString::fromStdString(provider->displayName);
    const QString model = QString::fromStdString(provider->llmModel);
    // the name usually has the model in it
    if(!name.contains(model)) name = QString{"%1 (%2)"}.arg(model, name);
    return provider->isLocal() ? QObject::tr("%1 - runs on this machine").arg(name)
                               : QObject::tr("%1 - remote").arg(name);
}

} // anonymous namespace

SemanticsPresenter::SemanticsPresenter(MainWindowPresenter* mwp)
    : QObject(mwp),
      mwp{mwp},
      view(mwp->getView()),
      mind{mwp->getMind()},
      config(Configuration::getInstance()),
      semanticQueryDialog{new SemanticQueryDialog{&view}},
      ontologyDialog{new OntologyDialog{&view}}
{
    QObject::connect(
        semanticQueryDialog, SIGNAL(signalNavigate(Outline*, Note*)), mwp,
        SLOT(showFoundThing(Outline*, Note*)));
    QObject::connect(
        ontologyDialog, SIGNAL(signalNavigate(Outline*, Note*)), mwp,
        SLOT(showFoundThing(Outline*, Note*)));
    QObject::connect(
        ontologyDialog, SIGNAL(signalCreate()), this, SLOT(slotOntologyCreate()));
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalNewTaxonomy,
        this, &SemanticsPresenter::slotOntologyNewTaxonomy);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalAddThoughts,
        this, &SemanticsPresenter::slotOntologyAddThoughts);
    QObject::connect(
        ontologyDialog, SIGNAL(signalRestore()), this, SLOT(slotOntologyRestore()));
    QObject::connect(
        ontologyDialog, SIGNAL(signalChoose()), this, SLOT(slotOntologyChoose()));
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalQuery, this,
        &SemanticsPresenter::doActionSemanticQuery);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalDefine, this,
        &SemanticsPresenter::slotOntologyDefine);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalRepair, this,
        &SemanticsPresenter::slotOntologyRepair);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalResolve, this,
        &SemanticsPresenter::slotOntologyResolve);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalWriteAllCave, this,
        &SemanticsPresenter::slotOntologyWriteAllCave);
    QObject::connect(
        ontologyDialog, &OntologyDialog::signalReview, this,
        &SemanticsPresenter::slotOntologyReview);
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalAsk, this,
        &SemanticsPresenter::slotAskSemantics);
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalStop, this,
        &SemanticsPresenter::slotStopWingman);
    semanticQueryDialog->setCommunicationVisible(config.isUiShowWingmanCommunication());
    QObject::connect(
        semanticQueryDialog, &SemanticQueryDialog::signalCommunicationVisible, this,
        [this, mwp](bool visible) {
            config.setUiShowWingmanCommunication(visible);
            mwp->getConfigRepresentation()->save(config);
        });
}

OrlojPresenter* SemanticsPresenter::orloj() const { return mwp->getOrloj(); }

StatusBarPresenter* SemanticsPresenter::statusBar() const
{
    return mwp->getStatusBar();
}

void SemanticsPresenter::refreshWingman()
{
    semanticQueryDialog->setWingman(wingmanName(config.getActiveLlmProvider()));
}

void SemanticsPresenter::doActionSemanticQuery(const QString& query)
{
    semanticQueryDialog->show(&mind->remind().getSemantics(), query);
}

void SemanticsPresenter::doActionViewOntology()
{
    ontologyDialog->show(&mind->remind().getSemantics());
}

Note* SemanticsPresenter::selectedNoteToChange(const QString& title)
{
    if(!mwp->withoutOpenEditor()) {
        return nullptr;
    }
    Note* note = orloj()->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!note) {
        // e.g. Notebook was opened: its header is viewed and no Note is selected
        QMessageBox::critical(
            &view, title, tr("Please select a Note in the Notebook."));
        return nullptr;
    }
    return mwp->withWriteableOutline(note->getOutline()->getKey()) ? note : nullptr;
}

bool SemanticsPresenter::withChangeableOntology()
{
    Outline* o = mind->remind().getSemantics().getOntology();
    return mwp->withoutOpenEditor() && (!o || mwp->withWriteableOutline(o->getKey()));
}

void SemanticsPresenter::rememberOntology(Outline* o)
{
    // O might be new, or it has new Ns
    mind->outlineNew(o);
    if(orloj()->isFacetActive(OrlojPresenterFacets::FACET_LIST_OUTLINES)) {
        orloj()->getOutlinesTable()->refresh(mind->getOutlines());
    }
    ontologyDialog->refresh();
}

void SemanticsPresenter::slotOntologyCreate()
{
    if(withChangeableOntology()) {
        rememberOntology(mind->remind().getSemantics().createOntology());
    }
}

void SemanticsPresenter::slotOntologyRestore()
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Outline* o = mind->ontologyRestore()) {
        rememberOntology(o);
    } else {
        QMessageBox::critical(
            ontologyDialog, tr("Restore Ontology"),
            tr("The Ontology Notebook can't be restored from limbo."));
    }
}

void SemanticsPresenter::slotOntologyChoose()
{
    if(!withChangeableOntology()) {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<Outline*> candidates{};
    QStringList items{};
    int current{0};
    for(const auto& c:semantics.getOntologyCandidates()) {
        if(c.first == semantics.getOntology()) current = items.size();
        candidates.push_back(c.first);
        items << tr("%1 · %2 · definitions: %3").arg(
            QString::fromStdString(c.first->getName()),
            QString::fromStdString(c.first->getKey()),
            QString::number(c.second));
    }
    QString tag = QString::fromStdString(Tag::KeyMindForgerOntology());
    if(items.isEmpty()) {
        QMessageBox::information(
            ontologyDialog, tr("Choose Ontology Notebook"),
            tr("No Notebook has definitions of terms. Use Create, or add tag '%1' to "
               "your Notebook.")
                .arg(tag));
        return;
    }
    bool ok{false};
    QString chosen = QInputDialog::getItem(
        ontologyDialog, tr("Choose Ontology Notebook"),
        tr("New terms will be defined in the chosen Notebook. It gets tag '%1',\n"
           "other Notebooks lose the tag - nothing else is changed in them:").arg(tag),
        items, current, false, &ok);
    if(!ok) {
        return;
    }
    if(makeOntology(candidates[static_cast<size_t>(items.indexOf(chosen))])) {
        ontologyDialog->refresh();
    }
}

bool SemanticsPresenter::makeOntology(Outline* o)
{
    vector<Outline*> changed = mind->remind().getSemantics().getOntologies();
    changed.push_back(o);
    for(Outline* c:changed) {
        if(!mwp->withWriteableOutline(c->getKey())) return false;
    }
    return mind->setOutlineUniqueTag(
        mind->remind().getOntology().findOrCreateTag(Tag::KeyMindForgerOntology()),
        o->getKey());
}

void SemanticsPresenter::openDefinition(Note* definition)
{
    rememberOntology(definition->getOutline());
    ontologyDialog->hide();
    mwp->showFoundThing(definition->getOutline(), definition);
}

void SemanticsPresenter::slotOntologyDefine(const TermId& term)
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().define(term)) {
        openDefinition(n);
    }
}

void SemanticsPresenter::slotOntologyNewTaxonomy()
{
    if(!withChangeableOntology()) {
        return;
    }
    const QString title = tr("New Taxonomy");
    bool ok{false};
    const QString name = QInputDialog::getText(
        ontologyDialog, title,
        tr("Name of the area, e.g. Road cycling - its classes will be child Notes:"),
        QLineEdit::Normal, QString{}, &ok).trimmed();
    if(!ok || name.isEmpty()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().defineTaxonomy(name.toStdString())) {
        openDefinition(n);
    } else {
        QMessageBox::information(
            ontologyDialog, title,
            tr("'%1' can't be used: such class is defined already, or the name has no "
               "Latin "
               "letter or digit.\nTo make an existing class the root of a taxonomy, "
               "add relationship IS mf/taxonomy to its Note.")
                .arg(name));
    }
}

void SemanticsPresenter::slotOntologyAddThoughts()
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Note* n = mind->remind().getSemantics().defineThoughts()) {
        openDefinition(n);
    } else {
        QMessageBox::information(
            ontologyDialog, tr("Add Thoughts"),
            tr("Nothing to add: all classes of taxonomy Thought are defined already, "
               "or you use class 'thought' for something else."));
    }
}

void SemanticsPresenter::slotOntologyRepair(const vector<OntologyFinding>& findings)
{
    if(!withChangeableOntology()) {
        return;
    }
    if(Outline* o = mind->remind().getSemantics().repairOntology(findings)) {
        rememberOntology(o);
    }
}

void SemanticsPresenter::slotOntologyWriteAllCave()
{
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    if(QMessageBox::question(
           ontologyDialog, tr("Write CAVE"),
           tr("Do you want to write .cave files of all Notebooks including generated "
              "relationships and attributes, so that AI agents and other applications "
              "can read them?\n\n"
              "Markdown files are not changed. See Help for details."),
           QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Yes)
       != QMessageBox::Yes)
    {
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const size_t written = mind->remind().rememberCompleteSemantics();
    QApplication::restoreOverrideCursor();
    ontologyDialog->showStatus(tr("%1 .cave file(s) written").arg(written));
}

void SemanticsPresenter::slotOntologyResolve(
    const ReferenceFinding& finding,
    ReferenceDecision decision,
    const SemanticTarget& target)
{
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    set<Outline*> outlines = finding.outlines;
    if(target.isValid()) outlines.insert(target.outline);
    for(Outline* o:outlines) {
        if(!mwp->withWriteableOutline(o->getKey())) return;
    }
    // .cave w/o Markdown is moved to limbo, it can be taken back
    if(decision == ReferenceDecision::REMOVE
       && finding.problem != ReferenceFinding::Problem::LOST_FILE
       && QMessageBox::question(
              ontologyDialog, tr("Remove Claims"),
              tr("Do you really want to remove %1 claim(s)? It can't be undone.")
                  .arg(finding.claims.size()),
              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel)
           != QMessageBox::Yes)
    {
        return;
    }
    mind->remind().resolveReference(finding, decision, target);
    ontologyDialog->refresh();
}

void SemanticsPresenter::slotOntologyReview(
    const vector<SemanticSuggestion>& suggestions, bool accepted)
{
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    set<Outline*> outlines{};
    for(const SemanticSuggestion& s:suggestions) outlines.insert(s.outline);
    for(Outline* o:outlines) {
        if(!mwp->withWriteableOutline(o->getKey())) return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    // new terms of more Notes must be added to the same Ontology
    if(accepted && semantics.getOntologyState() == OntologyState::MISSING)
        mind->outlineNew(semantics.createOntology());
    for(Outline* o:semantics.review(suggestions, accepted)) {
        mind->remind().remember(o);
    }
    ontologyDialog->refresh();
}

bool SemanticsPresenter::confirmRemoteProvider(SentToWingman content)
{
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    if(!provider || provider->isLocal()) {
        return true;
    }
    const string key = provider->id + " " + provider->url;
    // names are a part of the text which was approved
    auto text = remoteProviderAnswers.find({key, SentToWingman::TEXT});
    if(text != remoteProviderAnswers.end() && text->second) {
        return true;
    }
    auto answer = remoteProviderAnswers.find({key, content});
    if(answer == remoteProviderAnswers.end()) {
        const QString question = content == SentToWingman::TEXT
            ? tr("Wingman provider '%1' does not run on this machine: the titles and "
                 "text of the Notes (or list items) will be sent to it.")
            : tr("Wingman provider '%1' does not run on this machine: your questions, "
                 "the Ontology and names of Notebooks and Notes relevant to the "
                 "questions will be sent to it. The text of your Notes will not.");
        const bool approved =
            QMessageBox::question(
                &view,
                content == SentToWingman::TEXT
                    ? tr("Send Notes to a Remote Provider?")
                    : tr("Send Names to a Remote Provider?"),
                question.arg(QString::fromStdString(provider->displayName)) + "\n\n"
                    + tr("A local ollama provider keeps your knowledge on your "
                         "machine.\n\nYour answer is valid until MindForger is closed. "
                         "Continue?"))
            == QMessageBox::Yes;
        answer = remoteProviderAnswers.insert({{key, content}, approved}).first;
    }
    if(!answer->second) {
        statusBar()->showInfo(
            tr("You did not allow to send it to '%1' - restart MindForger to be asked "
               "again")
                .arg(QString::fromStdString(provider->displayName)));
    }
    return answer->second;
}

bool SemanticsPresenter::runWingmanRequest(CommandWingmanChat& command)
{
    command.stop = stopWingman = make_shared<atomic<bool>>(false);
    wingmanRequest = QtConcurrent::run(mind, &Mind::wingmanChat, command);
    while(!wingmanRequest.isFinished()) {
        QApplication::processEvents();
        QThread::msleep(50);
    }
    command = wingmanRequest.result();
    stopWingman.reset();
    if(command.isStopped()) {
        command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        command.errorMessage = tr("stopped").toStdString();
        statusBar()->showInfo(tr("Wingman was stopped"));
        return false;
    }
    if(command.status != WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
        statusBar()->showError(
            tr("Wingman failed: %1").arg(QString::fromStdString(command.errorMessage)));
        return false;
    }
    return true;
}

void SemanticsPresenter::slotStopWingman()
{
    if(stopWingman) *stopWingman = true;
}

void SemanticsPresenter::stopWingmanAndWait()
{
    slotStopWingman();
    wingmanRequest.waitForFinished();
}

void SemanticsPresenter::showWingmanProgress(
    QProgressDialog& progress, const QString& title)
{
    progress.setWindowTitle(title);
    // modal: nothing can be edited or deleted while Wingman works w/ it
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(0);
    QObject::connect(
        &progress, &QProgressDialog::canceled, this,
        &SemanticsPresenter::slotStopWingman);
    progress.show();
}

bool SemanticsPresenter::suggestMissingValues(Note* note, set<Outline*>& changed)
{
    Semantics& semantics = mind->remind().getSemantics();
    SemanticTarget target = SemanticTarget::of(note);
    CommandWingmanChat command =
        SemanticSuggester::missingValuesRequest(semantics, target);
    if(command.prompt.empty()) {
        return true;
    }
    if(!runWingmanRequest(command)) {
        return false;
    }
    if(orloj()->isFacetActiveOutlineOrNoteEdit()) {
        statusBar()->showError(tr(
            "Suggestions discarded - an editor was opened while Wingman was running"));
        return false;
    }
    LlmProviderConfig* provider = config.getActiveLlmProvider();
    for(Outline* o:SemanticSuggester::applyMissingValues(
            semantics, target, command,
            provider ? provider->llmModel : command.answerLlmModel))
    {
        changed.insert(o);
    }
    return true;
}

void SemanticsPresenter::doActionSuggestMissingValues()
{
    Note* note = orloj()->getOutlineView()->getOutlineTree()->getCurrentNote();
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    if(!note || !mwp->withWriteableOutline(note->getOutline()->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    if(SemanticSuggester::suggestableKeys(
           mind->remind().getSemantics(), SemanticTarget::of(note))
           .empty())
    {
        statusBar()->showInfo(
            tr("Nothing to suggest - the class template of the Note expects no missing "
               "values with a list of allowed values"));
        return;
    }
    set<Outline*> changed{};
    // it is not known how long one request takes: 0/0 is an animated bar
    QProgressDialog progress{
        tr("Wingman is suggesting missing values of '%1'...")
            .arg(QString::fromStdString(note->getName())),
        tr("Stop"), 0, 0, &view};
    showWingmanProgress(progress, tr("Suggest Missing Values"));
    bool ok = suggestMissingValues(note, changed);
    progress.hide();
    for(Outline* o:changed) mind->remind().remember(o);
    if(changed.empty()) {
        if(ok) statusBar()->showInfo(tr("Wingman did not suggest any value"));
        return;
    }
    if(orloj()->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj()->getNoteView()->refresh(note);
    }
    statusBar()->showInfo(
        tr("Wingman suggested values - review them in the Attributes tab or in the "
           "Ontology dialog"));
}

void SemanticsPresenter::doActionSuggestMissingValuesOfNotebook()
{
    Outline* outline = orloj()->getOutlineView()->getCurrentOutline();
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    if(!outline || !mwp->withWriteableOutline(outline->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<Note*> incomplete{};
    for(Note* n:outline->getNotes()) {
        if(!SemanticSuggester::suggestableKeys(semantics, SemanticTarget::of(n))
                .empty())
            incomplete.push_back(n);
    }
    if(incomplete.empty()) {
        statusBar()->showInfo(
            tr("Nothing to suggest - no Note of the Notebook misses a value with a "
               "list of allowed values"));
        return;
    }
    QProgressDialog progress{
        tr("Wingman is suggesting missing values..."), tr("Stop"), 0,
        static_cast<int>(incomplete.size()), &view};
    showWingmanProgress(progress, tr("Suggest Missing Values"));
    set<Outline*> changed{};
    bool ok{true};
    for(size_t i=0; ok && i<incomplete.size() && !progress.wasCanceled(); i++) {
        QString name = QString::fromStdString(incomplete[i]->getName());
        progress.setValue(static_cast<int>(i));
        progress.setLabelText(
            tr("Wingman is suggesting missing values of Note %1/%2:\n%3")
                .arg(i + 1)
                .arg(incomplete.size())
                .arg(name));
        ok = suggestMissingValues(incomplete[i], changed);
    }
    progress.setValue(static_cast<int>(incomplete.size()));
    // suggestions made before a stop or a failure are kept
    for(Outline* o:changed) mind->remind().remember(o);
    if(!changed.empty() && !orloj()->isFacetActiveOutlineOrNoteEdit()) {
        ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
    } else if(changed.empty() && ok && !progress.wasCanceled()) {
        statusBar()->showInfo(tr("Wingman did not suggest any value"));
    }
}

void SemanticsPresenter::slotAskSemantics(const QString& question)
{
    const bool available = checkWingmanAvailability();
    if(!available || !confirmRemoteProvider(SentToWingman::NAMES)) {
        semanticQueryDialog->showAnswers(
            question, QString{}, {},
            available
                ? tr("You did not allow to send names of Notebooks and Notes to "
                     "Wingman - restart MindForger to be asked again, or use a local "
                     "provider")
                : tr("Wingman is not available - configure it in the preferences"));
        return;
    }
    using Step = SemanticQueryDialog::AskStep;
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    const QString model = provider && !provider->llmModel.empty()
        ? QString::fromStdString(provider->llmModel)
        : tr("Wingman");
    auto showStep = [this, &question](Step step, const QString& detail) {
        semanticQueryDialog->showProgress(question, step, detail);
        // the next step might block the UI for a while
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    };

    // false if the request failed or was stopped
    QString error{};
    auto askWingman = [&](CommandWingmanChat& command) {
        semanticQueryDialog->addRequest(model, command);
        const bool ok = runWingmanRequest(command);
        semanticQueryDialog->addResponse(command);
        if(!ok) {
            error = command.isStopped()
                ? tr("Stopped - you can change the question and ask again")
                : tr("Wingman failed: %1")
                      .arg(QString::fromStdString(command.errorMessage));
        }
        return ok;
    };

    Semantics& semantics = mind->remind().getSemantics();
    const string q = question.toStdString();
    vector<SemanticAnswer> answers{};
    // names of a big repository do not fit into a request: only those which match words
    // chosen by Wingman are sent
    showStep(Step::CHOOSE_WORDS, tr("%1 is choosing search words...").arg(model));
    CommandWingmanChat command = SemanticSuggester::questionWordsRequest(q);
    if(askWingman(command)) {
        const string words = SemanticSuggester::questionWords(q, command);
        showStep(Step::FIND_NOTES, QString::fromStdString(words));
        command = SemanticSuggester::questionRequest(semantics, q, words);
        // one retry: queries which MindForger cannot run go back to Wingman w/ their
        // errors
        for(int attempt=0; attempt<2; attempt++) {
            showStep(Step::WRITE_QUERIES, attempt
                ? tr("%1 is fixing its queries...").arg(model)
                : tr("%1 is writing queries...").arg(model));
            if(!askWingman(command)) break;
            showStep(Step::RUN_QUERIES, QString{});
            answers = SemanticSuggester::questionAnswers(semantics, command);
            vector<SemanticAnswer> failed{};
            for(const SemanticAnswer& a:answers)
                if(!a.result.error.empty()) failed.push_back(a);
            if(failed.empty() || attempt) break;
            semanticQueryDialog->addFailedQueries(failed);
            command = SemanticSuggester::questionRequest(semantics, q, words, failed);
        }
    }
    if(error.isEmpty()) {
        if(answers.empty())
            error =
                tr("Wingman did not write any query - try to rephrase the question");
        statusBar()->showInfo(
            semanticQueryDialog->isVisible()
                ? answers.size() == 1
                    ? tr("Wingman wrote 1 query")
                    : tr("Wingman wrote %1 queries").arg(answers.size())
                : tr("Wingman answered your question - open %1 to see it")
                      .arg(semanticQueryDialog->windowTitle()));
    }
    semanticQueryDialog->showAnswers(question, model, answers, error);
}

void SemanticsPresenter::doActionClassifyListItems()
{
    Outline* outline = orloj()->getOutlineView()->getCurrentOutline();
    if(!mwp->withoutOpenEditor()) {
        return;
    }
    if(!outline || !mwp->withWriteableOutline(outline->getKey())
       || !checkWingmanAvailability()
       || !confirmRemoteProvider(SentToWingman::TEXT))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    vector<string> categories = SemanticSuggester::categories(semantics);
    vector<SemanticItem> items = SemanticSuggester::uncategorized(semantics, outline);
    if(categories.empty() || items.empty()) {
        statusBar()->showInfo(
            categories.empty() ? tr("No categories - give classes keywords in the "
                                    "Ontology e.g. book HAS keywords: \"book, novel\"")
                               : tr("No uncategorized list items - the Notebook needs "
                                    "'extract: list-items' and checkbox items"));
        return;
    }
    LlmProviderConfig* provider = config.getActiveLlmProvider();
    string model = provider ? provider->llmModel : string{};
    set<Outline*> changed{};
    size_t batches = (items.size() + SemanticSuggester::ITEMS_PER_REQUEST - 1)
        / SemanticSuggester::ITEMS_PER_REQUEST;
    QProgressDialog progress{
        tr("Wingman is classifying list items..."), tr("Stop"), 0,
        static_cast<int>(batches), &view};
    showWingmanProgress(progress, tr("Classify List Items"));
    bool ok{true};
    for(size_t b=0; b<batches && !progress.wasCanceled(); b++) {
        progress.setValue(static_cast<int>(b));
        progress.setLabelText(
            tr("Wingman is classifying list items %1/%2...").arg(b + 1).arg(batches));
        vector<SemanticItem> batch(
            items.begin() + static_cast<long>(b * SemanticSuggester::ITEMS_PER_REQUEST),
            items.begin()
                + static_cast<long>(
                    min(items.size(), (b + 1) * SemanticSuggester::ITEMS_PER_REQUEST)));
        CommandWingmanChat command =
            SemanticSuggester::classifyRequest(semantics, batch, categories);
        ok = runWingmanRequest(command);
        if(!ok || orloj()->isFacetActiveOutlineOrNoteEdit()) {
            break;
        }
        for(Outline* o:
            SemanticSuggester::applyClassification(semantics, batch, command, model))
            changed.insert(o);
    }
    progress.setValue(static_cast<int>(batches));
    for(Outline* o:changed) mind->remind().remember(o);
    if(!changed.empty() && !orloj()->isFacetActiveOutlineOrNoteEdit()) {
        ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
    } else if(changed.empty() && ok && !progress.wasCanceled()) {
        statusBar()->showInfo(tr("Wingman did not suggest any category"));
    }
}

void SemanticsPresenter::doActionClassifyChildren()
{
    Note* note = selectedNoteToChange(tr("Classify Children As"));
    if(!note) {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    QStringList classes{};
    for(const auto& c:semantics.getVocabulary().getClasses()) {
        if(!SemanticVocabulary::isSystemName(c.first))
            classes << QString::fromStdString(c.first);
    }
    bool ok{false};
    QString clazz =
        QInputDialog::getItem(
            &view, tr("Classify Children As"),
            tr("Descendants of '%1' (and its list items) are instances of the class\n"
               "- derived, so new children are classified too; exclude a child by "
               "EXCLUDES:")
                .arg(QString::fromStdString(note->getName())),
            classes, 0, true, &ok)
            .trimmed();
    if(!ok || clazz.isEmpty()) {
        return;
    }
    for(Outline* o:semantics.classifyChildren(note, clazz.toStdString())) {
        mind->remind().remember(o);
    }
    mind->remind().remember(note->getOutline());
    if(orloj()->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj()->getNoteView()->refresh(note);
    }
    statusBar()->showInfo(tr("Children of '%1' are %2 now")
                            .arg(QString::fromStdString(note->getName()), clazz));
}

void SemanticsPresenter::doActionSuggestFromWikidata()
{
    Note* note = selectedNoteToChange(tr("Suggest from Wikidata"));
    if(!note) {
        return;
    }
    if(stopWingman) {
        statusBar()->showError(
            tr("Wingman is busy - wait for the running request or stop it"));
        return;
    }

    // the user sees (and confirms) what is sent, nothing is sent before
    const QString title = tr("Suggest from Wikidata");
    const QString about =
        tr("Wikidata (www.wikidata.org) is a free knowledge base on the Internet.\n"
           "Only the text below will be sent to it to find what the Note is about.\n"
           "Names in Wikidata are searched in English.");
    QString text = QString::fromStdString(Wikidata::searchText(note->getName()));
    QString hint{};
    vector<Wikidata::Item> items{};
    while(items.empty()) {
        bool ok{false};
        text = QInputDialog::getText(
            &view, title, hint + about + "\n\n" + tr("Search for:"),
            QLineEdit::Normal, text, &ok).trimmed();
        if(!ok || text.isEmpty()) {
            return;
        }
        auto parseItems = [&items](const string& j) {
            string error{};
            items = Wikidata::parseItems(j, error);
            return error;
        };
        if(!readWikidata({Wikidata::searchUrl(text.toStdString())}, parseItems)) {
            return;
        }
        hint = tr("Nothing was found for '%1', try another name.").arg(text) + "\n\n";
    }

    QStringList found{};
    for(const Wikidata::Item& i:items) {
        found << QString::fromStdString(i.label)
            + (i.description.empty()
                   ? QString{} : " - " + QString::fromStdString(i.description))
            + " (" + QString::fromStdString(i.id) + ")";
    }
    bool ok{false};
    const QString chosen = QInputDialog::getItem(
        &view, title,
        tr("What is Note '%1' about?").arg(QString::fromStdString(note->getName())),
        found, 0, false, &ok);
    if(!ok) {
        return;
    }
    const string item = items[static_cast<size_t>(found.indexOf(chosen))].id;

    vector<Wikidata::Claim> claims{};
    map<string,string> labels{};
    auto parseClaims = [&](const string& j) {
        string error{};
        claims = Wikidata::parseClaims(j, error);
        return error;
    };
    auto parseLabels = [&](const string& j) {
        string error{};
        Wikidata::parseLabels(j, labels, error);
        return error;
    };
    if(!readWikidata({Wikidata::claimsUrl(item)}, parseClaims)
       || !readWikidata(Wikidata::labelsUrls(claims), parseLabels))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    Outline* changed = Wikidata::suggest(
        semantics, SemanticTarget::of(note), item, claims, labels);
    if(!changed) {
        statusBar()->showInfo(tr("Wikidata knows nothing new about '%1'").arg(chosen));
        return;
    }
    mind->remind().remember(changed);
    if(orloj()->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
        orloj()->getNoteView()->refresh(note);
    }
    if(claims.size() == Wikidata::MAX_CLAIMS) {
        statusBar()->showInfo(
            tr("Wikidata knows a lot about it - only the first %1 claims were taken")
                .arg(claims.size()));
    }
    ontologyDialog->show(&semantics, OntologyDialog::SUGGESTIONS);
}

void SemanticsPresenter::doActionNoteNer()
{
    if(Note* note = selectedNoteToChange(tr("Recognize Entities"))) {
        runNer(
            {SemanticTarget::of(note)},
            tr("Note '%1'").arg(QString::fromStdString(note->getName())));
    }
}

void SemanticsPresenter::doActionOutlineNer()
{
    if(Outline* outline = orloj()->getOutlineView()->getCurrentOutline()) {
        vector<SemanticTarget> targets{SemanticTarget::of(outline)};
        for(Note* n:outline->getNotes()) targets.push_back(SemanticTarget::of(n));
        runNer(
            targets,
            tr("Notebook '%1' (%2 Notes)")
                .arg(QString::fromStdString(outline->getName()))
                .arg(outline->getNotes().size()));
    }
}

void SemanticsPresenter::runNer(
    const vector<SemanticTarget>& targets, const QString& where)
{
    if(!mwp->withoutOpenEditor()
       || !mwp->withWriteableOutline(targets.front().outline->getKey()))
    {
        return;
    }
    Semantics& semantics = mind->remind().getSemantics();
    NerDialog dialog{
        semantics, where,
        config.isWingman() ? wingmanName(config.getActiveLlmProvider()) : QString{},
        &view};
    QObject::connect(&dialog, &NerDialog::signalAddCommonClasses, this, [&]() {
        if(!withChangeableOntology()) return;
        for(Outline* o:semantics.defineCommonNerClasses()) rememberOntology(o);
        dialog.refresh();
    });
    string classToOpen{};
    QObject::connect(
        &dialog, &NerDialog::signalOpenDefinition, this, [&](const string& clazz) {
            classToOpen = clazz;
            dialog.reject();
        });

    // the user might improve prompts and find again
    while(dialog.exec() == QDialog::Accepted) {
        saveNerChanges(dialog);
        dialog.refresh();
        if(dialog.isWingman()
           && (!checkWingmanAvailability()
               || !confirmRemoteProvider(SentToWingman::TEXT)))
        {
            // known names can be found w/o Wingman
            continue;
        }
        SemanticNer ner{semantics, dialog.getClasses()};
        const QString notice = findNames(ner, targets, dialog.isWingman());
        if(ner.getEntities().empty()) {
            if(notice.isEmpty()) {
                statusBar()->showInfo(
                    tr("Named entity recognition (NER) did not find any new name"));
            }
            return;
        }
        NerReviewDialog review{semantics, ner, notice, &view};
        if(review.exec() == QDialog::Accepted) {
            const vector<NerEntity> accepted = review.getAccepted();
            for(Outline* o:ner.save(accepted, review.getRejected()))
                mind->remind().remember(o);
            Note* note = orloj()->getOutlineView()->getOutlineTree()->getCurrentNote();
            if(note && orloj()->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE)) {
                orloj()->getNoteView()->refresh(note);
            } else if(orloj()->isFacetActive(
                          OrlojPresenterFacets::FACET_VIEW_OUTLINE_HEADER))
            {
                orloj()->getOutlineHeaderView()->refresh(targets.front().outline);
            }
            statusBar()->showInfo(
                tr("%1 name(s) found by NER were saved").arg(accepted.size()));
            return;
        }
        if(review.getClassToImprove().empty()) {
            return;
        }
        dialog.selectClass(review.getClassToImprove());
    }

    if(!classToOpen.empty()) {
        saveNerChanges(dialog);
        const ClassTerm* c = semantics.getVocabulary().getClass(classToOpen);
        if(c && c->definition) openDefinition(const_cast<Note*>(c->definition));
    }
}

void SemanticsPresenter::saveNerChanges(NerDialog& dialog)
{
    Semantics& semantics = mind->remind().getSemantics();
    auto isChangeable = [&](const string& clazz) {
        const ClassTerm* c = semantics.getVocabulary().getClass(clazz);
        const Note* definition = c ? c->definition : nullptr;
        return definition
            ? mwp->withWriteableOutline(
                  const_cast<Note*>(definition)->getOutline()->getKey())
            : withChangeableOntology();
    };
    for(const auto& p:dialog.getChangedPrompts()) {
        if(!isChangeable(p.first)) continue;
        if(Outline* o = semantics.setNerPrompt(p.first, p.second)) rememberOntology(o);
    }
    for(const auto& s:dialog.getChangedScopes()) {
        if(!isChangeable(s.first)) continue;
        if(Outline* o = semantics.setPerNotebook(s.first, s.second))
            rememberOntology(o);
    }
    dialog.clearChanges();
}

QString SemanticsPresenter::findNames(
    SemanticNer& ner, const vector<SemanticTarget>& targets, bool wingman)
{
    const vector<NerPart> parts = SemanticNer::split(targets);
    for(const NerPart& p:parts) ner.findKnown(p);
    if(!wingman) {
        return QString{};
    }

    Semantics& semantics = mind->remind().getSemantics();
    const LlmProviderConfig* provider = config.getActiveLlmProvider();
    const string source =
        SemanticSuggester::source(provider ? provider->llmModel : string{});
    // it is not known how long one request takes: 0/0 is an animated bar
    const int steps = parts.size() > 1 ? static_cast<int>(parts.size()) : 0;
    QProgressDialog progress{
        tr("Wingman is finding names..."), tr("Stop"), 0, steps, &view};
    showWingmanProgress(progress, tr("NER"));
    for(size_t i=0; i<parts.size(); i++) {
        if(steps) progress.setValue(static_cast<int>(i));
        progress.setLabelText(
            tr("Wingman is finding names %1/%2:\n%3")
                .arg(i + 1)
                .arg(parts.size())
                .arg(QString::fromStdString(parts[i].target.getName())));
        CommandWingmanChat command = SemanticSuggester::nerRequest(
            semantics, parts[i].text, ner.getClasses());
        const bool isCanceled = progress.wasCanceled();
        if(isCanceled || !runWingmanRequest(command)) {
            progress.hide();
            // names found before a stop or a failure are kept
            return tr("Wingman searched only %1 of %2 texts: %3")
                .arg(i)
                .arg(parts.size())
                .arg(isCanceled ? tr("stopped")
                                : QString::fromStdString(command.errorMessage));
        }
        ner.add(parts[i], SemanticSuggester::nerAnswer(command), source);
    }
    progress.hide();
    return QString{};
}

bool SemanticsPresenter::readWikidata(
    const vector<string>& urls, const function<string(const string&)>& parse)
{
    QProgressDialog progress{tr("Reading Wikidata..."), tr("Stop"), 0, 0, &view};
    auto stop = stopWingman = make_shared<atomic<bool>>(false);
    showWingmanProgress(progress, tr("Suggest from Wikidata"));
    string error{};
    for(size_t i=0; i<urls.size() && error.empty() && !*stop; i++) {
        const string url = urls[i];
        QFuture<HttpResponse> request =
            QtConcurrent::run([url, stop]() { return httpGet(url, *stop); });
        while(!request.isFinished()) {
            QApplication::processEvents();
            QThread::msleep(50);
        }
        const HttpResponse response = request.result();
        error = response.error.empty() ? parse(response.body) : response.error;
    }
    stopWingman.reset();
    if(*stop) {
        statusBar()->showInfo(tr("Reading of Wikidata was stopped"));
        return false;
    }
    if(!error.empty()) {
        statusBar()->showError(
            tr("Unable to read Wikidata: %1").arg(QString::fromStdString(error)));
        return false;
    }
    return true;
}

bool SemanticsPresenter::checkWingmanAvailability()
{
    if(stopWingman) {
        statusBar()->showError(
            tr("Wingman is busy - wait for the running request or stop it"));
        return false;
    }
    if(!config.isWingman()) {
        QMessageBox msgBox{
            QMessageBox::Critical,
            QObject::tr("Wingman Not Available"),
            QObject::tr(
                "Wingman provider is either not configured or "
                "initialized - see MindForger Preferences (Wingman tab).")
        };
        msgBox.exec();
        return false;
    }

    return true;
}

}
