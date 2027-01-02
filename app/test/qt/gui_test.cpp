/*
 gui_test.cpp           MindForger thinking notebook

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
#include <QtTest/QtTest>

#include "../../../lib/src/install/installer.h"

#include "../../src/qt/main_window_presenter.h"
#include "../../src/qt/navigator/node.h"
#include "../../src/qt/semantics/semantic_edit_tabs.h"
#include "../../src/qt/semantics/term_look.h"

using namespace std;
using namespace m8r;
using namespace m8r::filesystem;

/**
 * @brief Tests of the user interface which can't be done in the library: focus,
 * keyboard, and what happens when views are switched.
 *
 * Widgets are driven offscreen in a temporary repository.
 */
class GuiTest : public QObject
{
    Q_OBJECT

    const string repository{"/tmp/mf-unit-gui/repository"};

    MainWindowView* window{nullptr};
    MainWindowPresenter* mwp{nullptr};

    Outline* outline() const
    {
        return mwp->getMind()->remind().getOutline(repository + "/memory/ml.md");
    }
    Note* note(const string& name) const
    {
        for(Note* n:outline()->getNotes()) if(n->getName() == name) return n;
        return nullptr;
    }
    /**
     * @brief Press Tab until the focus returns, what had it is described in the order.
     */
    QStringList tabOrder(QWidget* dialog, int count) const
    {
        QStringList order{};
        for(int i=0; i<count; i++) {
            QWidget* w = dialog->focusWidget();
            QString name = w ? w->metaObject()->className() : "none";
            if(auto button = qobject_cast<QAbstractButton*>(w)) {
                name = button->text().remove('&');
            } else if(w && qobject_cast<EditTagsPanel*>(w->parentWidget()->parent())) {
                name = "tag";
            } else if(qobject_cast<QLineEdit*>(w)) {
                name = "name";
            }
            order << name;
            QTest::keyClick(w ? w : dialog, Qt::Key_Tab);
        }
        return order;
    }

private slots:
    void initTestCase();
    void cleanupTestCase();

    void tabOrderOfNewNote();
    void tabOrderOfNewNotebook();
    void nodeIsChosenByArrows();
    void nodeWhichCannotBeFoundIsNotOffered();
    void linkMovesTheGraph();
    void leavingTheGraphDoesNotCountRead();
    void shelfIsShownNextToTheGraph();
    void richTextOfTermWithAmpersand();
    void editorShowsIdBelowClaims();
    void exampleOfAdvancedColumnsIsAccepted();
};

void GuiTest::initTestCase()
{
    Installer installer{};
    installer.createEmptyMindForgerRepository(repository);
    stringToFile(
        repository + "/memory/ml.md",
        "# ML\n\nAbout.\n\n## RMSE\nSee [MAE](#mae).\n\n## MAE\nText.\n\n## R2\n"
        "Text.\n\n## Q&A\nText.\n");
    Configuration& config = Configuration::getInstance();
    config.setHtmlRenderingWebEngineBackend(true);
    config.setConfigFilePath("/tmp/mf-unit-gui/config.md");
    MarkdownRepositoryConfigurationRepresentation representation{};
    config.setActiveRepository(
        config.addRepository(RepositoryIndexer::getRepositoryForPath(repository)),
        representation);
    LookAndFeels::getInstance().init(qApp);
    LookAndFeels::getInstance().setTheme("light");
    window = new MainWindowView{LookAndFeels::getInstance()};
    mwp = new MainWindowPresenter{*window};
    window->resize(1400, 900);
    window->show();
    mwp->showInitialView();
    QVERIFY(outline());
    QVERIFY(note("RMSE") && note("MAE"));
}

void GuiTest::cleanupTestCase()
{
    mwp->doActionExit();
}

void GuiTest::tabOrderOfNewNote()
{
    // GIVEN
    NoteNewDialog dialog{mwp->getMind()->getOntology(), window};
    vector<Stencil*> stencils{};

    // WHEN
    dialog.show("", stencils, Repository::RepositoryType::MINDFORGER);
    QApplication::setActiveWindow(&dialog);
    const QStringList order = tabOrder(&dialog, 7);

    // THEN
    QCOMPARE(order[0], QString{"name"});
    QCOMPARE(order[1], QString{"Emojis"});
    QCOMPARE(order[2], QString{"tag"});
    QVERIFY2(
        order.indexOf("Shortcut Note >>>") > 2, qPrintable(order.join(", ")));
}

void GuiTest::tabOrderOfNewNotebook()
{
    // GIVEN
    OutlineNewDialog dialog{mwp->getMind()->getOntology(), window};
    vector<Stencil*> stencils{};

    // WHEN
    dialog.show("", stencils, Repository::RepositoryType::MINDFORGER);
    QApplication::setActiveWindow(&dialog);
    const QStringList order = tabOrder(&dialog, 7);

    // THEN
    QCOMPARE(order[0], QString{"name"});
    QCOMPARE(order[1], QString{"Emojis"});
    QCOMPARE(order[2], QString{"tag"});
}

void GuiTest::nodeIsChosenByArrows()
{
    // GIVEN a graph w/ Mind in the middle
    OrlojPresenter* orloj = mwp->getOrloj();
    NavigatorView* view = orloj->getNavigator()->getView();
    mwp->doActionViewOutlines();
    orloj->toggleFacetKnowledgeGraphNavigator();
    QTRY_VERIFY_WITH_TIMEOUT(view->isSettled(), 20000);
    QSignalSpy selected{view, SIGNAL(signalNodeSelected(const QString&))};

    // WHEN nothing or nothing anymore is chosen THEN Enter does nothing
    QTest::keyClick(view, Qt::Key_Return);
    QTest::keyClick(view, Qt::Key_Right);
    QTest::keyClick(view, Qt::Key_Escape);
    QTest::keyClick(view, Qt::Key_Return);
    QCOMPARE(selected.count(), 0);

    // WHEN a node is chosen by an arrow THEN Enter opens it
    for(int key:{Qt::Key_Right, Qt::Key_Left, Qt::Key_Down, Qt::Key_Up})
        QTest::keyClick(view, static_cast<Qt::Key>(key));
    QTest::keyClick(view, Qt::Key_Return);
    QTRY_COMPARE(selected.count(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(view->isSettled(), 20000);
    orloj->toggleFacetKnowledgeGraphNavigator();
}

void GuiTest::nodeWhichCannotBeFoundIsNotOffered()
{
    // GIVEN
    NavigatorView* view = mwp->getOrloj()->getNavigator()->getView();
    Semantics& semantics = mwp->getMind()->remind().getSemantics();
    KnowledgeGraphNode more{};
    more.type = KnowledgeGraphNodeType::MORE;
    more.cardinality = 7;
    NavigatorNode item{"more", view};

    // WHEN
    more.isReachable = true;
    item.setNode(more, false, semantics);
    const Qt::CursorShape reachable = item.cursor().shape();
    more.isReachable = false;
    item.setNode(more, false, semantics);

    // THEN
    QCOMPARE(reachable, Qt::PointingHandCursor);
    QCOMPARE(item.cursor().shape(), Qt::ArrowCursor);
}

void GuiTest::linkMovesTheGraph()
{
    // GIVEN the graph of a Note, its text is next to it
    OrlojPresenter* orloj = mwp->getOrloj();
    orloj->showFacetOutline(outline());
    orloj->showFacetNoteView(note("RMSE"));
    orloj->toggleFacetKnowledgeGraphNavigator();
    QVERIFY(orloj->isFacetActive(OrlojPresenterFacets::FACET_NAVIGATOR));

    // WHEN a link to another Note is clicked, and then the link back
    orloj->slotShowNoteNavigator(note("MAE"));
    const SemanticTarget there = orloj->getNavigator()->getLastShown();
    orloj->slotShowNoteNavigator(note("RMSE"));
    const SemanticTarget back = orloj->getNavigator()->getLastShown();

    // THEN the graph follows it both times
    QCOMPARE(there.note, note("MAE"));
    QCOMPARE(back.note, note("RMSE"));
    orloj->toggleFacetKnowledgeGraphNavigator();
}

void GuiTest::leavingTheGraphDoesNotCountRead()
{
    // GIVEN the graph of a Notebook where a Note was opened
    OrlojPresenter* orloj = mwp->getOrloj();
    orloj->showFacetOutline(outline());
    orloj->toggleFacetKnowledgeGraphNavigator();
    orloj->slotShowNoteNavigator(note("MAE"));
    const auto reads = note("MAE")->getReads();

    // WHEN
    orloj->toggleFacetKnowledgeGraphNavigator();
    QApplication::processEvents();

    // THEN the Note is viewed and its row is selected, but it is not another read
    QVERIFY(orloj->isFacetActive(OrlojPresenterFacets::FACET_VIEW_NOTE));
    QCOMPARE(orloj->getOutlineView()->getOutlineTree()->getCurrentNote(), note("MAE"));
    QCOMPARE(note("MAE")->getReads(), reads);

    // AND the next click on a row is not ignored
    orloj->getOutlineView()->selectRowByNote(note("R2"));
    QTRY_COMPARE(orloj->getNoteView()->getCurrentNote(), note("R2"));
}

void GuiTest::shelfIsShownNextToTheGraph()
{
    // GIVEN the graph of shelves, there is one w/ a Notebook
    OrlojPresenter* orloj = mwp->getOrloj();
    Mind* mind = mwp->getMind();
    NotebookTree* shelf = new NotebookTree{"Shelf", repository + "/mind/shelf.md"};
    Configuration::getInstance().getRepositoryConfiguration().addNotebookTree(shelf);
    Outline* tree = mind->notebookTreeNew(shelf->getKey(), shelf->getName());
    mind->notebookTreeAddOutline(tree, outline());
    mind->notebookTreeRemember(tree);
    mwp->doActionViewOutlines();
    orloj->toggleFacetKnowledgeGraphNavigator();
    orloj->getNavigator()->showInitialView(KnowledgeGraphNodeType::SHELVES);
    NavigatorView* graph = orloj->getNavigator()->getView();
    OutlinesMapView* map = orloj->getOutlinesMap()->getView();
    const QString key =
        QString::fromStdString(mind->getKnowledgeGraph()->getNode(shelf).getKey());

    // WHEN the shelf is clicked
    emit graph->signalNodeSelected(key);

    // THEN its outline is on the right of the graph
    QTRY_VERIFY(map->isVisible());
    QVERIFY(graph->isVisible());
    QVERIFY(graph->x() < map->x());
    QCOMPARE(map->model()->rowCount(), 1);

    // AND it can't be changed there
    map->selectRow(0);
    QTest::keyClick(map, Qt::Key_Delete);
    QCOMPARE(tree->getNotesCount(), size_t{1});

    // WHEN the graph is left THEN the shelf stays and it can be changed again
    orloj->toggleFacetKnowledgeGraphNavigator();
    QVERIFY(orloj->isFacetActive(OrlojPresenterFacets::FACET_MAP_OUTLINES));
    QVERIFY(map->isVisible() && !graph->isVisible());

    // WHEN a Notebook of the shelf is opened next to the graph
    orloj->toggleFacetKnowledgeGraphNavigator();
    orloj->getNavigator()->showInitialView(KnowledgeGraphNodeType::SHELVES);
    emit graph->signalNodeSelected(key);
    QTRY_VERIFY(map->isVisible());
    map->selectRow(0);
    QTest::keyClick(map, Qt::Key_Return);

    // THEN the graph follows it
    QVERIFY(orloj->isFacetActive(OrlojPresenterFacets::FACET_NAVIGATOR));
    QVERIFY(graph->isVisible() && !map->isVisible());
    QCOMPARE(orloj->getNavigator()->getLastShown().outline, outline());
    orloj->toggleFacetKnowledgeGraphNavigator();
}

void GuiTest::richTextOfTermWithAmpersand()
{
    // GIVEN a text w/o any tag
    const QString html = QString{"Q&A"}.toHtmlEscaped();

    // WHEN THEN Qt does not show its entities
    QVERIFY(!Qt::mightBeRichText(html));
    QVERIFY(Qt::mightBeRichText(TermLook::richText(html)));
}

void GuiTest::editorShowsIdBelowClaims()
{
    // GIVEN
    Mind* mind = mwp->getMind();
    const SemanticTarget target = SemanticTarget::of(note("RMSE"));
    const QString id = QString::fromStdString(
        mind->remind().getSemantics().getClaimId(target));
    ClaimsPanel panel{ClaimsPanel::Kind::ATTRIBUTES, true, nullptr};

    // WHEN
    panel.setTarget(&mind->remind().getSemantics(), target);
    panel.resize(900, 500);
    panel.show();
    QApplication::processEvents();

    // THEN ID w/o the name is the last line
    QLabel* line{nullptr};
    for(QLabel* l:panel.findChildren<QLabel*>()) if(l->text().contains(id)) line = l;
    QVERIFY(line);
    QCOMPARE(line->text(), "ID: " + id);
    const QRect advanced = panel.findChild<QCheckBox*>()->geometry();
    QVERIFY(line->y() > advanced.bottom());

    // AND the button which copies it is in the row of buttons
    QPushButton* copy{nullptr};
    for(QPushButton* b:panel.findChildren<QPushButton*>())
        if(b->text() == "Copy ID") copy = b;
    QVERIFY(copy && copy->isVisible());
    QVERIFY(copy->geometry().top() <= advanced.center().y());
    QVERIFY(copy->geometry().bottom() >= advanced.center().y());
}

void GuiTest::exampleOfAdvancedColumnsIsAccepted()
{
    // GIVEN the claim shown in Help
    const QString example{
        "height: 170 cm @src:passport #todo:verify @ 80% ; to be measured"};
    SemanticEditTabs tabs{new QWidget{}, nullptr};
    bool isInHelp{false};
    for(QTextBrowser* b:tabs.findChildren<QTextBrowser*>())
        isInHelp = isInHelp || b->toPlainText().contains(example);
    QVERIFY(isInHelp);
    ClaimsPanel panel{ClaimsPanel::Kind::ATTRIBUTES, true, nullptr};
    panel.setTarget(
        &mwp->getMind()->remind().getSemantics(), SemanticTarget::of(note("RMSE")));

    // WHEN it is written to the line at the top
    QLineEdit* quickAdd = panel.findChild<QLineEdit*>();
    quickAdd->setText(example);
    QTest::keyClick(quickAdd, Qt::Key_Return);

    // THEN every part is where Help says
    const vector<CaveClaim> claims = panel.getClaims();
    QCOMPARE(claims.size(), size_t{1});
    QCOMPARE(claims[0].value, string{"170 cm"});
    QCOMPARE(claims[0].contexts, vector<string>{"src:passport"});
    QCOMPARE(claims[0].tags, vector<string>{"todo:verify"});
    QCOMPARE(claims[0].confidence, 80);
    QCOMPARE(claims[0].comment, string{"to be measured"});
}

int main(int argc, char* argv[])
{
    // configuration and data of the user must not be read nor changed
    removeDirectoryRecursively("/tmp/mf-unit-gui");
    QDir{}.mkpath("/tmp/mf-unit-gui/home");
    qputenv("HOME", "/tmp/mf-unit-gui/home");
    qputenv("XDG_CONFIG_HOME", "/tmp/mf-unit-gui/home");
    qputenv("XDG_CACHE_HOME", "/tmp/mf-unit-gui/home");
    qputenv("XDG_DATA_HOME", "/tmp/mf-unit-gui/home");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QTWEBENGINE_DISABLE_SANDBOX", "1");
    int result{0};
    {
        QApplication application{argc, argv};
        GuiTest test{};
        result = QTest::qExec(&test, argc, argv);
    }
    removeDirectoryRecursively("/tmp/mf-unit-gui");
    return result;
}

#include "gui_test.moc"
