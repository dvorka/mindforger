/*
 semantic_query_dialog.h     MindForger thinking notebook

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
#ifndef M8RUI_SEMANTIC_QUERY_DIALOG_H
#define M8RUI_SEMANTIC_QUERY_DIALOG_H

#include <QtWidgets>

#include <vector>

#include "../../lib/src/mind/semantics/semantic_query.h"
#include "../../lib/src/mind/semantics/semantic_suggester.h"

#include "../model_meta_definitions.h"

namespace m8r {

/**
 * @brief Recall by Semantics: Ask (a question in natural language), Query (CAVE-Q) and
 * Help tabs.
 *
 * Ask: Wingman chooses search words, MindForger finds Notes whose names match them,
 * Wingman turns the question into queries, MindForger runs them - an answer opens
 * in the Query tab. Non-modal: results stay while the user opens the found Notebooks
 * and Notes. Results are a table - one column per ?variable, plus columns w/ attributes
 * of the found things (a "database" view of a class).
 *
 * See SemanticQuery and skunkworks/semantic-memory/SM_DESIGN.md §15.
 */
class SemanticQueryDialog : public QDialog
{
    Q_OBJECT

public:
    // CAVE ID of O/N in the cell - resolved on use as O/N might be deleted meanwhile
    static constexpr int ROLE_ID = Qt::UserRole + 1;
    // query of the combo box item
    static constexpr int ROLE_QUERY = Qt::UserRole + 2;
    static constexpr int MAX_ATTRIBUTE_COLUMNS = 8;

    /**
     * @brief What is being done w/ the question.
     */
    enum class AskStep { CHOOSE_WORDS, FIND_NOTES, WRITE_QUERIES, RUN_QUERIES };

private:
    /**
     * @brief Question in the transcript - parts are HTML.
     */
    struct AskedQuestion {
        QString question;
        // prompts and raw answers - always kept, shown on demand
        QString communication;
        QString answer;
    };

    Semantics* semantics;

    QTabWidget* tabs;
    QWidget* askTab;
    QWidget* queryTab;
    QTextBrowser* helpTab;

    // LLM which writes queries
    QLabel* wingmanLabel;
    QCheckBox* communicationCheck;
    QTextBrowser* transcript;
    // the list has questions asked since MindForger was started, the latest first
    QComboBox* askCombo;
    QPushButton* askButton;
    // steps of the running question, time and Stop
    QWidget* progressWidget;
    QLabel* progressLabel;
    QLabel* progressDetailLabel;
    QPushButton* stopButton;
    QTimer* progressTimer;
    QElapsedTimer stepTime;
    QElapsedTimer questionTime;
    QString progressDetail;
    // queries of the answers in the transcript - its links point here
    std::vector<std::string> answeredQueries;
    // the last one is running if the progress is shown
    std::vector<AskedQuestion> asked;

    QComboBox* queryCombo;
    QPushButton* runButton;
    QTableView* table;
    QStandardItemModel* model;
    QSortFilterProxyModel* proxy;
    QLabel* statusLabel;
    QCheckBox* includeSuggestedCheck;
    QPushButton* groupButton;
    QPushButton* copyButton;
    QPushButton* closeButton;

    QStringList history;
    SemanticQueryResult lastResult;

public:
    explicit SemanticQueryDialog(QWidget* parent);
    SemanticQueryDialog(const SemanticQueryDialog&) = delete;
    SemanticQueryDialog(const SemanticQueryDialog&&) = delete;
    SemanticQueryDialog& operator=(const SemanticQueryDialog&) = delete;
    SemanticQueryDialog& operator=(const SemanticQueryDialog&&) = delete;
    ~SemanticQueryDialog() override = default;

    /**
     * @brief Show the dialog, run the query if given.
     */
    void show(Semantics* semantics, const QString& query=QString{});

    /**
     * @brief Show which LLM is asked.
     */
    void setWingman(const QString& wingman);
    void setCommunicationVisible(bool visible);

    /**
     * @brief Show the question and the step which is running - until showAnswers() is
     * called.
     */
    void showProgress(const QString& question, AskStep step, const QString& detail);
    /**
     * @brief Add the request which is being sent to Wingman to the communication.
     */
    void addRequest(const QString& model, const CommandWingmanChat& command);
    /**
     * @brief Add the raw answer (or the failure) of Wingman to the communication.
     */
    void addResponse(const CommandWingmanChat& command);
    /**
     * @brief Add queries which are sent back to Wingman to be fixed.
     */
    void addFailedQueries(const std::vector<SemanticAnswer>& failed);
    /**
     * @brief Answers of the question in the Ask tab: the queries (run by MindForger) or
     * why there are none. Model is empty if Wingman was not asked.
     */
    void showAnswers(
        const QString& question,
        const QString& model,
        const std::vector<SemanticAnswer>& answers,
        const QString& error);

signals:
    void signalNavigate(Outline* outline, Note* note);
    // Wingman is asked by the presenter (configuration, privacy confirmation, worker
    // thread)
    void signalAsk(const QString& question);
    void signalStop();
    void signalCommunicationVisible(bool visible);

private slots:
    void slotAsk();
    void slotOpenAnswer(const QUrl& link);
    void slotRun();
    void slotSuggestionChosen(int index);
    void slotActivated(const QModelIndex& index);
    void slotCopy();
    void slotGroupBy();

private:
    void refreshProgressDetail();
    void rememberQuestion(const QString& question);
    static QString questionHtml(const QString& question);
    /**
     * @brief Text as is (line breaks and spaces) under a title.
     */
    static QString verbatimHtml(const QString& title, const std::string& text);
    void addCommunication(const QString& html);
    void refreshTranscript();
    /**
     * @brief How to ask and query, examples and the meaning of icons.
     */
    QString helpHtml() const;
    /**
     * @brief Show buttons which work w/ results only if there are any.
     */
    void refreshResultButtons();
    void refreshSuggestions();
    /**
     * @brief Starter: suggested queries in the results table.
     */
    void showSuggestions();
    /**
     * @brief Cell of the query variable - a thing or an attribute value (shown as is).
     */
    QStandardItem* createCell(const std::string& value, size_t variable) const;
    SemanticTarget targetOf(const QModelIndex& sourceIndex) const;
};

}
#endif // M8RUI_SEMANTIC_QUERY_DIALOG_H
