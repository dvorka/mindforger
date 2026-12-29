/*
 semantic_query_dialog.cpp     MindForger thinking notebook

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
#include "semantic_query_dialog.h"

#include <map>

#include "semantic_completer.h"
#include "term_look.h"

namespace m8r {

using namespace std;

namespace {

constexpr int MAX_HISTORY = 20;
constexpr int MAX_COLUMN_WIDTH = 320;
constexpr int MAX_THING_COLUMN_WIDTH = 480;

/**
 * @brief Natural sort: 9 CZK < 10 CZK, case insensitive.
 */
class CollatingProxyModel : public QSortFilterProxyModel
{
    QCollator collator;

public:
    explicit CollatingProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {
        collator.setNumericMode(true);
        collator.setCaseSensitivity(Qt::CaseInsensitive);
    }

protected:
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override {
        return collator.compare(left.data().toString(), right.data().toString()) < 0;
    }
};

/**
 * @brief Editable combo box whose list is a history managed by the dialog.
 */
QComboBox* createHistoryCombo(QWidget* parent)
{
    QComboBox* combo = new QComboBox{parent};
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    // items are long - they must not widen the dialog
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(40);
    combo->setCompleter(nullptr);
    combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return combo;
}

} // anonymous namespace

SemanticQueryDialog::SemanticQueryDialog(QWidget* parent)
    : QDialog(parent),
      semantics{nullptr}
{
    setWindowTitle(tr("Recall by Semantics"));

    // Ask: a question in natural language > queries written by Wingman, run by
    // MindForger
    askTab = new QWidget{this};
    QLabel* askHelp = new QLabel{
        tr("Ask about your notes - Wingman turns the question into queries and runs "
           "them."),
        askTab};
    askHelp->setWordWrap(true);
    askHelp->setEnabled(false);
    transcript = new QTextBrowser{askTab};
    transcript->setOpenLinks(false);
    wingmanLabel = new QLabel{askTab};
    wingmanLabel->setTextFormat(Qt::PlainText);
    wingmanLabel->setToolTip(
        tr("LLM which turns questions into queries - choose it in the preferences"));
    communicationCheck = new QCheckBox{tr("Show communication with &Wingman"), askTab};
    communicationCheck->setToolTip(
        tr("Show prompts sent to Wingman and its raw answers for all the questions"));
    QHBoxLayout* wingmanRow = new QHBoxLayout{};
    wingmanRow->addWidget(wingmanLabel, 1);
    wingmanRow->addWidget(communicationCheck);
    askCombo = createHistoryCombo(askTab);
    askCombo->lineEdit()->setClearButtonEnabled(true);
    askCombo->lineEdit()->setPlaceholderText(tr("e.g. Who likes chocolate?"));
    askCombo->setToolTip(
        tr("Type a question and hit Enter, or open the list to reuse a question asked "
           "since MindForger was started."));
    askButton = new QPushButton{tr("&Ask"), askTab};
    QHBoxLayout* askRow = new QHBoxLayout{};
    askRow->addWidget(askCombo);
    askRow->addWidget(askButton);

    progressWidget = new QWidget{askTab};
    progressLabel = new QLabel{progressWidget};
    progressDetailLabel = new QLabel{progressWidget};
    // it is not known how long it takes > animated bar and elapsed time instead of
    // invented percents
    QProgressBar* progressBar = new QProgressBar{progressWidget};
    progressBar->setRange(0, 0);
    progressBar->setTextVisible(false);
    progressBar->setMaximumHeight(8);
    stopButton = new QPushButton{tr("&Stop"), progressWidget};
    stopButton->setToolTip(tr("Stop asking - the question stays in the input line"));
    stopButton->setAutoDefault(false);
    QGridLayout* progressLayout = new QGridLayout{progressWidget};
    progressLayout->setContentsMargins(0, 0, 0, 0);
    progressLayout->setColumnStretch(0, 1);
    progressLayout->addWidget(progressLabel, 0, 0);
    progressLayout->addWidget(progressDetailLabel, 0, 1);
    progressLayout->addWidget(progressBar, 1, 0, 1, 2);
    progressLayout->addWidget(stopButton, 0, 2, 2, 1);
    progressWidget->hide();
    progressTimer = new QTimer{this};
    progressTimer->setInterval(1000);

    QVBoxLayout* askLayout = new QVBoxLayout{askTab};
    askLayout->addWidget(askHelp);
    askLayout->addWidget(transcript);
    askLayout->addWidget(progressWidget);
    askLayout->addLayout(wingmanRow);
    askLayout->addLayout(askRow);

    // Query: CAVE-Q
    queryTab = new QWidget{this};
    queryCombo = createHistoryCombo(this);
    queryCombo->lineEdit()->setPlaceholderText(
        tr("?x IS cls/laptop, ?x HAS price < 1000    (open the list for suggestions)"));
    queryCombo->setToolTip(
        tr("Type a query and hit Enter, or open the list to choose a suggested query.\n"
           "Proposals are shown as you type - choose one by arrows and Enter, or take "
           "the first one by Tab."));
    new SemanticCompleter{
        queryCombo->lineEdit(), [this]() { return semantics; },
        SemanticCompletion::Syntax::QUERY};
    runButton = new QPushButton{tr("&Run"), this};
    runButton->setDefault(true);

    QHBoxLayout* queryLayout = new QHBoxLayout{};
    queryLayout->addWidget(new QLabel{tr("Query:"), this});
    queryLayout->addWidget(queryCombo);
    queryLayout->addWidget(runButton);

    model = new QStandardItemModel{this};
    proxy = new CollatingProxyModel{this};
    proxy->setSourceModel(model);
    table = new QTableView{this};
    table->setModel(proxy);
    table->setSortingEnabled(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setWordWrap(false);

    statusLabel = new QLabel{this};
    includeSuggestedCheck = new QCheckBox{tr("Include &suggested"), this};
    includeSuggestedCheck->setToolTip(
        tr("Include machine suggestions which were not reviewed yet (#suggested)"));
    groupButton = new QPushButton{tr("&Group by..."), this};
    groupButton->setToolTip(
        tr("Count results per value of a column e.g. gifts per category"));
    copyButton = new QPushButton{tr("&Copy as Markdown"), this};
    copyButton->setToolTip(tr("Copy results as a Markdown table - paste it to a Note"));
    closeButton = new QPushButton{tr("Close"), this};

    QHBoxLayout* buttonsLayout = new QHBoxLayout{};
    buttonsLayout->addWidget(statusLabel, 1);
    buttonsLayout->addWidget(includeSuggestedCheck);

    QVBoxLayout* queryTabLayout = new QVBoxLayout{queryTab};
    queryTabLayout->addLayout(queryLayout);
    queryTabLayout->addWidget(table);
    queryTabLayout->addLayout(buttonsLayout);

    helpTab = new QTextBrowser{this};
    helpTab->setHtml(helpHtml());

    tabs = new QTabWidget{this};
    tabs->addTab(askTab, tr("As&k"));
    tabs->addTab(queryTab, tr("&Query"));
    tabs->addTab(helpTab, tr("&Help"));
    QHBoxLayout* closeLayout = new QHBoxLayout{};
    closeLayout->addStretch();
    closeLayout->addWidget(groupButton);
    closeLayout->addWidget(copyButton);
    closeLayout->addWidget(closeButton);
    QVBoxLayout* layout = new QVBoxLayout{this};
    layout->addWidget(tabs);
    layout->addLayout(closeLayout);
    setLayout(layout);
    refreshResultButtons();

    QObject::connect(
        askCombo->lineEdit(), SIGNAL(returnPressed()), this, SLOT(slotAsk()));
    QObject::connect(askButton, SIGNAL(clicked()), this, SLOT(slotAsk()));
    QObject::connect(
        progressTimer, &QTimer::timeout, this, [this]() { refreshProgressDetail(); });
    QObject::connect(stopButton, &QPushButton::clicked, this, [this]() {
        stopButton->setEnabled(false);
        progressDetail = tr("stopping...");
        refreshProgressDetail();
        emit signalStop();
    });
    QObject::connect(
        communicationCheck, &QCheckBox::toggled, this, [this](bool checked) {
            refreshTranscript();
            emit signalCommunicationVisible(checked);
        });
    QObject::connect(tabs, &QTabWidget::currentChanged, this, [this]() {
        // the answer was seen
        if(tabs->currentWidget() == askTab && askButton->isEnabled())
            tabs->setTabText(0, tr("As&k"));
        refreshResultButtons();
    });
    QObject::connect(
        transcript, SIGNAL(anchorClicked(QUrl)), this, SLOT(slotOpenAnswer(QUrl)));

    QObject::connect(
        queryCombo->lineEdit(), SIGNAL(returnPressed()), this, SLOT(slotRun()));
    QObject::connect(
        queryCombo, SIGNAL(activated(int)), this, SLOT(slotSuggestionChosen(int)));
    QObject::connect(runButton, SIGNAL(clicked()), this, SLOT(slotRun()));
    QObject::connect(
        table, SIGNAL(activated(QModelIndex)), this, SLOT(slotActivated(QModelIndex)));
    QObject::connect(copyButton, SIGNAL(clicked()), this, SLOT(slotCopy()));
    QObject::connect(groupButton, SIGNAL(clicked()), this, SLOT(slotGroupBy()));
    QObject::connect(
        includeSuggestedCheck, SIGNAL(toggled(bool)), this, SLOT(slotRun()));
    QObject::connect(closeButton, SIGNAL(clicked()), this, SLOT(hide()));

    resize(980, 580);
}

void SemanticQueryDialog::show(Semantics* semantics, const QString& query)
{
    this->semantics = semantics;
    // suggestions need all facts - the first query after a save builds them
    QApplication::setOverrideCursor(Qt::WaitCursor);
    refreshSuggestions();
    QApplication::restoreOverrideCursor();
    if(!query.isEmpty()) {
        // click-to-query (Find Similar, double click on an attribute) is a query
        tabs->setCurrentWidget(queryTab);
        queryCombo->setEditText(query);
        slotRun();
    } else if(!model->rowCount() || model->item(0)->data(ROLE_QUERY).isValid()) {
        showSuggestions();
    }
    QDialog::show();
    raise();
    activateWindow();
    if(tabs->currentWidget() == askTab) {
        askCombo->setFocus();
    } else if(tabs->currentWidget() == queryTab) {
        queryCombo->setFocus();
        queryCombo->lineEdit()->selectAll();
    }
}

QString SemanticQueryDialog::helpHtml() const
{
    // query > what it finds
    const TermLook::HelpSections sections{
        {tr("Names"),
         {{"?x MATCHES \"boosting xgboost\"",
           tr("Notebooks and Notes whose name has any of the words, the best matches "
              "first (BM25)")},
          {"?x MATCHES \"boosting xgboost\", ?x HAS mf/modified >= 2026-01",
           tr("the matches can be filtered by other conditions, their order is kept")},
          {"?x HAS mf/name ~ boost", tr("the name contains the text")},
          {"?x HAS mf/name ~~ \"^(how|why) .*[?]$\"",
           tr("the name matches the regular expression - in quotes, case and "
              "diacritics are ignored")},
          {"?x HAS mf/name: ?n, ?n ~~ \"20[0-9]{2}\"",
           tr("the same for a variable, ~~ works for any attribute")}}},
        {tr("Relationships"),
         {{"?x IS cls/book",
           tr("instances of the class and its sub classes (cls/ is optional)")},
          {"?x ABOUT cls/book",
           tr("things about the class and its sub classes (cls/ is needed)")},
          {"?x IS mf/taxonomy", tr("taxonomies - trees of classes in the Ontology")},
          {"?x LIKES chocolate",
           tr("things with a relationship of this type, the reverse type is searched "
              "too")},
          {"?x KNOWS+ alice",
           tr("the same over one or more hops - friends of friends")},
          {"?x IS mf/shortcut-note",
           tr("Shortcut Notes (X >>>) - X is described elsewhere")},
          {"?x LINKS-TO alice",
           tr("generated relationship types: IN, CHILD-OF, LINKS-TO, ...")}}},
        {tr("Attributes"),
         {{"?x HAS price: ?p", tr("things with the attribute and its value")},
          {"?x HAS price < 1000",
           tr("compare the value: < <= > >= = != ~ (contains) and ~~ "
              "(regular expression)")},
          {"?x HAS mf/broken-link: ?link",
           tr("generated attributes: tag, mf/name, mf/modified, ...")},
          {"?x HAS mf/broken-shortcut: ?why",
           tr("Shortcut Notes (X >>>) without a target or with a broken link")}}},
        {tr("Combine conditions"),
         {{"?x IS cls/book, ?x HAS price < 1000",
           tr("comma means AND - each condition filters what the previous ones found")},
          {"?x HAS price: ?p, ?p >= 10 CZK, ?p < 20 CZK",
           tr("more conditions for the same value")},
          {"?x IS cls/book, NOT ?x HAS price", tr("NOT - books without a price")}}}};

    QString html = "<h3>" + tr("Ask") + "</h3><p>"
        + tr("Type a question in your own words and hit Enter. Wingman (LLM) chooses "
             "search words, MindForger finds Notebooks and Notes whose names match "
             "them, Wingman turns the question into queries, MindForger runs them and "
             "shows what was found. <i>Open in Query</i> shows all the results, there "
             "you can also refine the query. "
             "Open the list to change or repeat a question which you already asked, "
             "questions are remembered until MindForger is closed.")
        + "</p><p>"
        + tr("The question, the Ontology, names of frequently linked Notes and names "
             "of up to %1 Notebooks and Notes which match the search words are sent to "
             "the configured Wingman, the text of your Notes is not. If Wingman does "
             "not run on this machine, you are asked once whether they can be sent - "
             "the answer is valid until MindForger is closed. Check <i>Show "
             "communication with Wingman</i> to see exactly what was sent and "
             "answered.")
              .arg(SemanticSuggester::QUESTION_NAMES)
        + "</p><h3>" + tr("Query") + "</h3><p>"
        + TermLook::claimDefinition() + " "
        + tr("A query is a claim with a blank to be filled in, e.g. ?x LIKES "
             "chocolate, or ?x HAS birthday: ?date (attributes are written with HAS).")
        + "</p><p>"
        + tr("Type a query and hit Enter, or open the list to choose a suggested one. "
             "?x is what you look for - any name with the question mark can be used.")
        + "</p>";
    html += TermLook::helpHtml(sections, palette());
    html += "<p>"
        + tr("There is no OR - run a query for each alternative. Only MATCHES finds "
             "any of its words.")
        + "</p>";
    html += "<p>"
        + tr("Double click a result (or hit Enter) to open the Notebook or Note. "
             "<i>Group by...</i> counts results per value of a column, <i>Copy as "
             "Markdown</i> copies them as a table for your Note.")
        + "</p><h3>" + tr("Icons") + "</h3><p>" + TermLook::legendDetails() + "</p>";
    return html;
}

void SemanticQueryDialog::refreshResultButtons()
{
    bool show = tabs->currentWidget() == queryTab
        && lastResult.error.empty() && !lastResult.rows.empty();
    groupButton->setVisible(show);
    copyButton->setVisible(show);
}

void SemanticQueryDialog::slotAsk()
{
    QString question = askCombo->currentText().trimmed();
    if(question.isEmpty() || !askButton->isEnabled()) {
        return;
    }
    askButton->setEnabled(false);
    askCombo->setEnabled(false);
    rememberQuestion(question);
    emit signalAsk(question);
}

void SemanticQueryDialog::rememberQuestion(const QString& question)
{
    int known = askCombo->findText(question, Qt::MatchExactly | Qt::MatchCaseSensitive);
    if(known >= 0) askCombo->removeItem(known);
    askCombo->insertItem(0, question);
    while(askCombo->count() > MAX_HISTORY) askCombo->removeItem(askCombo->count() - 1);
    // no item is current: Down arrow starts w/ the latest question
    askCombo->setCurrentIndex(-1);
    askCombo->setEditText(question);
}

QString SemanticQueryDialog::questionHtml(const QString& question)
{
    return "<p style='margin-left: 0px;'><b>" + tr("You:") + "</b> "
        + question.toHtmlEscaped() + "</p>";
}

QString SemanticQueryDialog::verbatimHtml(const QString& title, const string& text)
{
    return "<p style='margin-left: 16px;'><small><b>" + title.toHtmlEscaped()
        + "</b></small></p><pre style='margin-left: 32px; white-space: pre-wrap;'>"
        + QString::fromStdString(text).toHtmlEscaped() + "</pre>";
}

void SemanticQueryDialog::refreshTranscript()
{
    // the whole transcript is set: append() would inherit the indentation of the
    // previous block
    QString html{};
    for(const AskedQuestion& a:asked) {
        html += a.question;
        if(communicationCheck->isChecked()) html += a.communication;
        html += a.answer;
    }
    transcript->setHtml(html);
    transcript->verticalScrollBar()->setValue(
        transcript->verticalScrollBar()->maximum());
}

void SemanticQueryDialog::setWingman(const QString& wingman)
{
    wingmanLabel->setText(tr("Wingman: %1").arg(wingman));
}

void SemanticQueryDialog::setCommunicationVisible(bool visible)
{
    communicationCheck->setChecked(visible);
}

void SemanticQueryDialog::addCommunication(const QString& html)
{
    asked.back().communication += html;
    if(communicationCheck->isChecked()) refreshTranscript();
}

void SemanticQueryDialog::addRequest(
    const QString& model, const CommandWingmanChat& command)
{
    addCommunication(
        verbatimHtml(tr("Sent to %1 - system prompt:").arg(model), command.system)
        + verbatimHtml(tr("Sent to %1 - prompt:").arg(model), command.prompt)
        + verbatimHtml(
            tr("Sent to %1 - JSON schema of the answer:").arg(model),
            command.formatSchema));
}

void SemanticQueryDialog::addResponse(const CommandWingmanChat& command)
{
    const qint64 seconds = stepTime.elapsed() / 1000;
    if(command.status != WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
        addCommunication(
            verbatimHtml(tr("Failed after %1 s:").arg(seconds), command.errorMessage));
        return;
    }
    // not every provider reports tokens
    const QString title = command.promptTokens > 0 && command.answerTokens > 0
        ? tr("Raw answer (%1 s, %2 tokens sent, %3 tokens received):")
              .arg(seconds)
              .arg(command.promptTokens)
              .arg(command.answerTokens)
        : tr("Raw answer (%1 s):").arg(seconds);
    addCommunication(verbatimHtml(title, command.answerMarkdown));
}

void SemanticQueryDialog::addFailedQueries(const vector<SemanticAnswer>& failed)
{
    string text{};
    for(const SemanticAnswer& a:failed) {
        text += (text.empty() ? "" : "\n") + a.query + "\n    " + a.result.error;
    }
    addCommunication(verbatimHtml(
        tr("MindForger could not run these queries - Wingman is asked to fix them:"),
        text));
}

void SemanticQueryDialog::showProgress(
    const QString& question, AskStep step, const QString& detail)
{
    if(!progressTimer->isActive()) {
        asked.push_back({questionHtml(question), QString{}, QString{}});
        questionTime.start();
        refreshTranscript();
        tabs->setTabText(0, tr("As&k (running)"));
        progressWidget->show();
        progressTimer->start();
    }
    const QStringList steps{
        tr("1. Choose words"), tr("2. Find Notes"), tr("3. Write queries"),
        tr("4. Run queries")};
    QStringList items{};
    for(int i=0; i<steps.size(); i++) {
        items << (i == static_cast<int>(step) ? "<b>" + steps[i] + "</b>" : steps[i]);
    }
    progressLabel->setText(items.join(" &nbsp;›&nbsp; "));
    progressDetail = detail;
    stopButton->setEnabled(
        step == AskStep::CHOOSE_WORDS || step == AskStep::WRITE_QUERIES);
    stepTime.start();
    refreshProgressDetail();
}

void SemanticQueryDialog::refreshProgressDetail()
{
    progressDetailLabel->setText(
        tr("%1 %2 s").arg(progressDetail).arg(stepTime.elapsed() / 1000));
}

void SemanticQueryDialog::showAnswers(
    const QString& question,
    const QString& model,
    const vector<SemanticAnswer>& answers,
    const QString& error)
{
    if(!progressTimer->isActive()) {
        // refused before the first step
        asked.push_back({questionHtml(question), QString{}, QString{}});
    }
    progressTimer->stop();
    progressWidget->hide();
    // tell that the answer is there if it can't be seen now
    tabs->setTabText(
        0, tabs->currentWidget() == askTab ? tr("As&k") : tr("As&k (answered)"));

    QString html = "<p style='margin-left: 0px;'><b>Wingman"
        + (model.isEmpty() ? QString{}
                           : tr(" (%1, %2 s)")
                                 .arg(model.toHtmlEscaped())
                                 .arg(questionTime.elapsed() / 1000))
        + ":</b> ";
    if(!error.isEmpty()) {
        html += "<font color='#c62828'>" + error.toHtmlEscaped() + "</font></p>";
    } else {
        html += (answers.size() == 1 ? tr("1 query")
                                     : tr("%1 queries").arg(answers.size()))
            + "</p>";
    }
    for(const SemanticAnswer& a:answers) {
        QString query = QString::fromStdString(a.query).toHtmlEscaped();
        html += "<p style='margin-left: 16px;'><code>" + query + "</code>";
        if(!a.why.empty())
            html += "<br/><small>" + QString::fromStdString(a.why).toHtmlEscaped()
                + "</small>";
        if(!a.result.error.empty()) {
            html += "<br/><font color='#c62828'>"
                + QString::fromStdString(a.result.error).toHtmlEscaped() + "</font>";
        } else {
            // MindForger computed the rows - a preview of the first column, the table
            // is in the Query tab
            QStringList preview{};
            for(size_t r=0; r<a.result.rows.size() && r<5; r++) {
                if(a.result.rows[r].empty()) continue;
                const string& value = a.result.rows[r][0];
                preview << (a.result.things[0]
                    ? TermLook::thing(*semantics, value)
                    : QString::fromStdString(value)).toHtmlEscaped();
            }
            html += "<br/><i>"
                + (a.result.rows.size() == 1 ? tr("1 row")
                                             : tr("%1 rows").arg(a.result.rows.size()))
                + "</i>"
                + (preview.isEmpty() ? QString{}
                                     : ": " + preview.join(", ")
                           + (a.result.rows.size() > 5 ? " …" : ""));
        }
        answeredQueries.push_back(a.query);
        html +=
            "&nbsp;&nbsp;<a href='query:" + QString::number(answeredQueries.size() - 1)
            + "'>" + tr("Open in Query") + " ▸</a></p>";
    }
    asked.back().answer = html;
    refreshTranscript();
    askButton->setEnabled(true);
    askCombo->setEnabled(true);
    // the question can be asked again after a failure or stop
    if(error.isEmpty()) askCombo->clearEditText();
    if(tabs->currentWidget() == askTab) askCombo->setFocus();
}

void SemanticQueryDialog::slotOpenAnswer(const QUrl& link)
{
    bool ok{false};
    size_t i = static_cast<size_t>(link.toString().section(':', 1).toInt(&ok));
    if(ok && i < answeredQueries.size()) {
        tabs->setCurrentWidget(queryTab);
        queryCombo->setEditText(QString::fromStdString(answeredQueries[i]));
        slotRun();
    }
}

void SemanticQueryDialog::refreshSuggestions()
{
    if(!semantics) {
        return;
    }
    QString text = queryCombo->currentText();
    queryCombo->blockSignals(true);
    queryCombo->clear();
    auto add = [this](const QString& label, const QString& query) {
        queryCombo->addItem(label);
        queryCombo->setItemData(queryCombo->count()-1, query, ROLE_QUERY);
        queryCombo->setItemData(queryCombo->count()-1, query, Qt::ToolTipRole);
    };
    for(const QString& h:history) {
        add(h, h);
    }
    if(!history.isEmpty()) {
        queryCombo->insertSeparator(queryCombo->count());
    }
    for(const auto& s:SemanticQuery::suggestions(*semantics)) {
        QString q = QString::fromStdString(s.second);
        add(QString("%1      — %2").arg(q, QString::fromStdString(s.first)), q);
    }
    queryCombo->setCurrentIndex(-1);
    queryCombo->setEditText(text);
    queryCombo->blockSignals(false);
}

void SemanticQueryDialog::showSuggestions()
{
    model->clear();
    model->setHorizontalHeaderLabels({tr("Suggested query"), tr("Finds")});
    for(const auto& s:SemanticQuery::suggestions(*semantics)) {
        QStandardItem* query = new QStandardItem{QString::fromStdString(s.second)};
        query->setData(query->text(), ROLE_QUERY);
        model->appendRow({query, new QStandardItem{QString::fromStdString(s.first)}});
    }
    table->sortByColumn(-1, Qt::AscendingOrder);
    proxy->sort(-1);
    table->resizeColumnsToContents();
    statusLabel->setText(
        tr("Double click a suggested query to run it, or type your own"));
}

void SemanticQueryDialog::slotSuggestionChosen(int index)
{
    QString query = queryCombo->itemData(index, ROLE_QUERY).toString();
    if(!query.isEmpty()) {
        queryCombo->setEditText(query);
        slotRun();
    }
}

QStandardItem* SemanticQueryDialog::createCell(
    const string& value, size_t variable) const
{
    if(!lastResult.things[variable]) {
        return new QStandardItem{QString::fromStdString(value)};
    }
    QStandardItem* item = new QStandardItem{TermLook::thing(*semantics, value)};
    item->setData(QString::fromStdString(value), ROLE_ID);
    item->setToolTip(TermLook::thingTooltip(*semantics, value));
    return item;
}

SemanticTarget SemanticQueryDialog::targetOf(const QModelIndex& sourceIndex) const
{
    QString id = sourceIndex.data(ROLE_ID).toString();
    return id.isEmpty() || !semantics ? SemanticTarget{}
                                      : semantics->resolve(id.toStdString());
}

void SemanticQueryDialog::slotRun()
{
    QString query = queryCombo->currentText().trimmed();
    if(!semantics || query.isEmpty()) {
        return;
    }
    // a pasted query looks the same as a typed one
    query = QString::fromStdString(
        SemanticCompletion::uppercaseKeywords(
            semantics->getVocabulary(), query.toStdString(),
            SemanticCompletion::Syntax::QUERY));
    if(query != queryCombo->currentText()) queryCombo->setEditText(query);

    QElapsedTimer timer{};
    timer.start();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    // suggestions are facts only for this query - views and templates must not see them
    semantics->setIncludeSuggested(includeSuggestedCheck->isChecked());
    SemanticQueryResult result = SemanticQuery::run(*semantics, query.toStdString());
    semantics->setIncludeSuggested(false);
    QApplication::restoreOverrideCursor();
    lastResult = result;
    refreshResultButtons();

    model->clear();
    if(!result.error.empty()) {
        statusLabel->setText(
            QString("<font color='#c62828'>%1</font>")
                .arg(QString::fromStdString(result.error).toHtmlEscaped()));
        return;
    }

    // attribute columns describe the things found by the first variable bound to O/Ns
    int thingColumn{-1};
    for(size_t c=0; c<result.variables.size() && thingColumn<0; c++) {
        if(!result.things[c]) continue;
        for(const auto& row:result.rows) {
            if(semantics->resolve(row[c]).isValid()) {
                thingColumn = static_cast<int>(c);
                break;
            }
        }
    }
    vector<string> keys{};
    if(thingColumn >= 0) {
        map<string,int> frequency{};
        set<string> seen{};
        for(const auto& row:result.rows) {
            const string& id = row[static_cast<size_t>(thingColumn)];
            SemanticTarget t = semantics->resolve(id);
            if(!t.isValid() || !seen.insert(id).second) continue;
            set<string> keysOfThing{};
            for(const SemanticRow& r:semantics->getCustomRows(t, true)) {
                if(keysOfThing.insert(r.claim.key).second) {
                    if(!frequency[r.claim.key]++) keys.push_back(r.claim.key);
                }
            }
        }
        stable_sort(
            keys.begin(), keys.end(), [&frequency](const string& a, const string& b) {
                return frequency[a] > frequency[b];
            });
        if(keys.size() > MAX_ATTRIBUTE_COLUMNS) keys.resize(MAX_ATTRIBUTE_COLUMNS);
    }

    QStringList headers{};
    for(const string& v:result.variables) headers << "?" + QString::fromStdString(v);
    // attribute columns are shown by their display names (Ontology)
    const SemanticVocabulary& vocabulary = semantics->getVocabulary();
    for(const string& k:keys)
        headers << TermLook::displayName(vocabulary.getAttribute(k), k);
    model->setHorizontalHeaderLabels(headers);
    for(size_t k=0; k<keys.size(); k++) {
        model->setHeaderData(
            static_cast<int>(result.variables.size() + k), Qt::Horizontal,
            TermLook::tooltip(vocabulary.getAttribute(keys[k]), keys[k]),
            Qt::ToolTipRole);
    }

    for(const auto& row:result.rows) {
        QList<QStandardItem*> items{};
        for(size_t v=0; v<row.size(); v++) items << createCell(row[v], v);
        if(thingColumn >= 0) {
            SemanticTarget t =
                semantics->resolve(row[static_cast<size_t>(thingColumn)]);
            vector<SemanticRow> attributes =
                t.isValid() ? semantics->getCustomRows(t, true) : vector<SemanticRow>{};
            for(const string& k:keys) {
                QStringList values{};
                for(const SemanticRow& r:attributes) {
                    if(r.claim.key == k)
                        values << QString::fromStdString(r.claim.value);
                }
                items << new QStandardItem{values.join(", ")};
            }
        }
        model->appendRow(items);
    }
    // the best matches stay first until the user sorts the table
    table->sortByColumn(result.ranked ? -1 : 0, Qt::AscendingOrder);
    if(result.ranked) proxy->sort(-1);
    table->resizeColumnsToContents();
    for(int c=0; c<model->columnCount(); c++) {
        int max = c < static_cast<int>(result.variables.size()) ? MAX_THING_COLUMN_WIDTH
                                                                : MAX_COLUMN_WIDTH;
        if(table->columnWidth(c) > max) table->setColumnWidth(c, max);
    }

    QString unknown = result.rows.empty()
        ? QString::fromStdString(
              SemanticQuery::unknownTerm(
                  semantics->getVocabulary(), query.toStdString()))
        : QString{};
    QString status = result.rows.empty()
        ? tr("Nothing found")
            + (unknown.isEmpty() ? QString{} : ": " + unknown.toHtmlEscaped())
        : tr("%1 result(s) in %2 ms").arg(result.rows.size()).arg(timer.elapsed());
    if(result.ranked && !result.rows.empty())
        status += " " + tr("- the best matches first");
    if(result.truncated) status += " " + tr("(truncated)");
    statusLabel->setText(status);

    history.removeAll(query);
    history.prepend(query);
    while(history.size() > MAX_HISTORY) history.removeLast();
    refreshSuggestions();
}

void SemanticQueryDialog::slotActivated(const QModelIndex& index)
{
    QModelIndex source = proxy->mapToSource(index);
    QString query = model->index(source.row(), 0).data(ROLE_QUERY).toString();
    if(!query.isEmpty()) {
        queryCombo->setEditText(query);
        slotRun();
        return;
    }
    // the clicked O/N, or the first O/N of the row
    SemanticTarget t = targetOf(source);
    for(int c=0; !t.isValid() && c<model->columnCount(); c++) {
        t = targetOf(model->index(source.row(), c));
    }
    if(t.isValid()) {
        emit signalNavigate(t.outline, t.note);
    }
}

void SemanticQueryDialog::slotGroupBy()
{
    if(lastResult.rows.empty()) {
        return;
    }
    QMenu menu{this};
    for(size_t c=0; c<lastResult.variables.size(); c++) {
        menu.addAction("?" + QString::fromStdString(lastResult.variables[c]))
            ->setData(static_cast<int>(c));
    }
    QAction* chosen =
        menu.exec(groupButton->mapToGlobal(QPoint{0, groupButton->height()}));
    if(!chosen) {
        return;
    }
    size_t column = static_cast<size_t>(chosen->data().toInt());
    vector<pair<string,size_t>> counts = SemanticQuery::groupCounts(lastResult, column);
    model->clear();
    model->setHorizontalHeaderLabels({chosen->text(), tr("Count")});
    for(const auto& c:counts) {
        QStandardItem* count = new QStandardItem{};
        count->setData(static_cast<qulonglong>(c.second), Qt::DisplayRole);
        model->appendRow({createCell(c.first, column), count});
    }
    table->sortByColumn(-1, Qt::AscendingOrder);
    proxy->sort(-1);
    table->resizeColumnsToContents();
    statusLabel->setText(
        tr("%1 result(s) grouped by %2 into %3 group(s) - Run shows the results again")
            .arg(lastResult.rows.size())
            .arg(chosen->text())
            .arg(counts.size()));
}

void SemanticQueryDialog::slotCopy()
{
    auto cell = [](QString s) { return s.replace('|', "\\|"); };
    QStringList lines{};
    QStringList header{}, rule{};
    for(int c=0; c<model->columnCount(); c++) {
        header << cell(model->horizontalHeaderItem(c)->text());
        rule << "---";
    }
    lines << "| " + header.join(" | ") + " |" << "| " + rule.join(" | ") + " |";
    for(int r=0; r<proxy->rowCount(); r++) {
        QStringList row{};
        for(int c=0; c<proxy->columnCount(); c++) {
            QModelIndex source = proxy->mapToSource(proxy->index(r, c));
            SemanticTarget t = targetOf(source);
            QString id = source.data(ROLE_ID).toString();
            row << cell(t.isValid()
                ? QString::fromStdString(t.getName())
                : id.isEmpty() ? source.data().toString() : id);
        }
        lines << "| " + row.join(" | ") + " |";
    }
    QApplication::clipboard()->setText(lines.join("\n") + "\n");
    statusLabel->setText(
        tr("%1 row(s) copied as Markdown table").arg(proxy->rowCount()));
}

}
